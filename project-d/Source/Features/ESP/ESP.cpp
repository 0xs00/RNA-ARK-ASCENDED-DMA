#include <Pch.hpp>
#include <SDK.hpp>
#include "ESP.hpp"
#include "ASA/ClassFilter.hpp"
#include "ASA/UClassResolver.hpp"
#include "ASA/FName.hpp"
#include "GearIcons.hpp"
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include <format>
#include <fstream>
#include <ranges>


namespace
{
    constexpr float UNITS_TO_METERS = 0.01f;
    constexpr int   MAX_ACTORS_SCAN = 8000;
    constexpr int   WORKER_INTERVAL_MS = 50;
    constexpr int   CHAR_KEEP_PASSES = 4;
    constexpr size_t FAST_POS_MAX    = 32;

    struct ScreenBox { float left, right, top, bottom; bool valid; };

    template<class Proj>
    ScreenBox MakeBox(const Vector3& center, const Vector3& ext, Proj&& proj)
    {
        ScreenBox out{ FLT_MAX, -FLT_MAX, FLT_MAX, -FLT_MAX, false };
        for (int i = 0; i < 8; ++i)
        {
            ASA::FVector p{
                (double)center.x + ((i & 1) ? ext.x : -ext.x),
                (double)center.y + ((i & 2) ? ext.y : -ext.y),
                (double)center.z + ((i & 4) ? ext.z : -ext.z) };
            Vector2 s;
            if (!proj(p, s)) return out;
            out.left   = std::min(out.left, s.x);
            out.right  = std::max(out.right, s.x);
            out.top    = std::min(out.top, s.y);
            out.bottom = std::max(out.bottom, s.y);
        }
        out.valid = true;
        return out;
    }

    bool SaneVec(const ASA::FVector& v, double limit)
    {
        return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z) &&
               std::abs(v.X) < limit && std::abs(v.Y) < limit && std::abs(v.Z) < limit;
    }

    bool Due(uint64_t key, uint32_t loop, uint32_t period)
    {
        key ^= key >> 33; key *= 0xff51afd7ed558ccdull; key ^= key >> 33;
        return (key + loop) % period == 0;
    }

    void EspDiag(const std::string& line)
    {
        static std::ofstream f;
        if (!f.is_open())
        {
            std::error_code ec;
            std::filesystem::create_directory("logs", ec);
            f.open("logs/esp_players.log", std::ios::app);
            if (!f) return;
        }
        f << line << '\n';
        f.flush();
    }

    bool SaneHp(float cur, float max)
    {
        return std::isfinite(cur) && std::isfinite(max) &&
               max > 0.f && max < 10'000'000.f && cur >= 0.f && cur <= max * 1.01f;
    }

    struct Candidate
    {
        uint64_t actor = 0;
        ASA::ClassFilter::Kind kind{};
        uint64_t root = 0, sc = 0, ps = 0;
        uint64_t ctrl = 0;
        int32_t  team = 0;
        uint8_t  deadBits = 0;
        ASA::FVector origin{}, extent{};
        float    cur[3]{}, max[3]{};
        int32_t  baseLevel = 0;
        uint16_t extraLevel = 0;
        uint8_t  femaleBits = 0, babyBits = 0;
        float    babyAge = 0.f;
        uint64_t mesh = 0;
        bool     isLocal = false;
        uint64_t inv = 0, weapon = 0;
        int32_t  aggression = -1;
        uint64_t dinoID = 0;
        uint32_t objIndex = 0;
        uint8_t  stasisByte = 0;
        double   created = 0.0;
        uint32_t itemFlags = 0;
        uint64_t itemObj = 0;
    };

    struct ObjArray
    {
        static constexpr int MAX_CHUNKS = 128;
        uint64_t chunks[MAX_CHUNKS]{};
        int32_t  num = 0;
        bool     ok = false;

        bool Load()
        {
            ok = false;
            if (!Globals::GObjects) return false;
            namespace GA = ASA::Offsets::GObjectArray;
            const uint64_t objs = mem.Read<uint64_t>(Globals::GObjects + GA::Objects);
            num = mem.Read<int32_t>(Globals::GObjects + GA::NumElements);
            if (!objs || num <= 0 || num > MAX_CHUNKS * (int32_t)GA::ElementsPerChunk) return false;
            const int n = (int)((num + GA::ElementsPerChunk - 1) / GA::ElementsPerChunk);
            ok = mem.Read(objs, chunks, n * sizeof(uint64_t));
            return ok;
        }
        uint64_t Item(uint32_t idx) const
        {
            if (!ok || (int32_t)idx < 0 || (int32_t)idx >= num) return 0;
            const uint64_t c = chunks[idx >> 16];
            return c ? c + (uint64_t)(idx & 0xFFFF) * ASA::Offsets::FUObjectItem::ItemSize : 0;
        }
        uint64_t ResolveWeak(uint64_t weak) const
        {
            const int32_t idx = (int32_t)(weak & 0xFFFFFFFFu);
            const int32_t ser = (int32_t)(weak >> 32);
            if (!ser || idx < 0) return 0;
            const uint64_t item = Item((uint32_t)idx);
            if (!item) return 0;
            struct { uint32_t pad, flags; uint64_t obj; int32_t serial; } it{};
            if (!mem.Read(item, &it, sizeof(it))) return 0;
            if (it.serial != ser || (it.flags & ASA::Offsets::FUObjectItem::DeadFlags)) return 0;
            return it.obj;
        }
    };

    bool TwinBetter(bool aStasis, double aCreated, float aDist, bool bStasis, double bCreated, float bDist)
    {
        if (aStasis != bStasis) return !aStasis;
        const bool times = std::isfinite(aCreated) && std::isfinite(bCreated) && aCreated > 0.0 && bCreated > 0.0;
        if (times && std::abs(aCreated - bCreated) > 0.5) return aCreated > bCreated;
        return aDist < bDist;
    }

    std::mutex              g_statsMx;
    ESPDebug::WorkerStats   g_stats;

    struct FStringRaw { uint64_t data; int32_t num; int32_t max; };

    constexpr int MAX_NAME_CHARS = 64;

    std::string WideToUtf8(const wchar_t* w, int len)
    {
        if (len <= 0) return {};
        int bytes = WideCharToMultiByte(CP_UTF8, 0, w, len, nullptr, 0, nullptr, nullptr);
        std::string out(bytes, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w, len, out.data(), bytes, nullptr, nullptr);
        return out;
    }

    struct NameInfo { std::string species, custom, tribe; uint32_t stamp = 0; };
    constexpr uint32_t NAME_REFRESH_LOOPS = 40;
    constexpr size_t   MAX_NAME_READS     = 96;

    void RefreshNames(VMMDLL_SCATTER_HANDLE h, const std::vector<Candidate>& cands,
                      std::unordered_map<uint64_t, NameInfo>& names, uint32_t loop)
    {
        struct Req
        {
            uint64_t actor; bool player;
            FStringRaw s{}, c{}, t{};
            wchar_t sw[MAX_NAME_CHARS]{}, cw[MAX_NAME_CHARS]{}, tw[MAX_NAME_CHARS]{};
        };
        std::vector<Req> reqs;
        for (const auto& c : cands)
        {
            auto it = names.find(c.actor);
            if (it != names.end() && loop - it->second.stamp < NAME_REFRESH_LOOPS) continue;
            reqs.push_back({ c.actor, c.kind == ASA::ClassFilter::Kind::Player });
            if (reqs.size() >= MAX_NAME_READS) break;
        }
        if (reqs.empty()) return;

        for (auto& r : reqs)
        {
            mem.AddScatterReadRequest(h, r.actor + ASA::Offsets::APrimalCharacter::DescriptiveName, &r.s, sizeof(r.s));
            uintptr_t customOff = r.player ? ASA::Offsets::AShooterCharacter::PlayerName
                                           : ASA::Offsets::APrimalDinoCharacter::TamedName;
            mem.AddScatterReadRequest(h, r.actor + customOff, &r.c, sizeof(r.c));
            mem.AddScatterReadRequest(h, r.actor + ASA::Offsets::APrimalCharacter::TribeName, &r.t, sizeof(r.t));
        }
        mem.ExecuteReadScatter(h);

        auto valid = [](const FStringRaw& f) { return f.data && f.num > 1 && f.num <= MAX_NAME_CHARS && f.max >= f.num; };
        bool any = false;
        for (auto& r : reqs)
        {
            if (valid(r.s)) { mem.AddScatterReadRequest(h, r.s.data, r.sw, r.s.num * sizeof(wchar_t)); any = true; }
            if (valid(r.c)) { mem.AddScatterReadRequest(h, r.c.data, r.cw, r.c.num * sizeof(wchar_t)); any = true; }
            if (valid(r.t)) { mem.AddScatterReadRequest(h, r.t.data, r.tw, r.t.num * sizeof(wchar_t)); any = true; }
        }
        if (any) mem.ExecuteReadScatter(h);

        for (auto& r : reqs)
        {
            NameInfo& ni = names[r.actor];
            ni.species = valid(r.s) ? WideToUtf8(r.sw, (int)wcsnlen(r.sw, r.s.num)) : std::string{};
            ni.custom  = valid(r.c) ? WideToUtf8(r.cw, (int)wcsnlen(r.cw, r.c.num)) : std::string{};
            ni.tribe   = valid(r.t) ? WideToUtf8(r.tw, (int)wcsnlen(r.tw, r.t.num)) : std::string{};
            ni.stamp   = loop;
        }
    }

    struct GearInfo
    {
        std::vector<GearPiece> gear;
        std::string held;
        int32_t     ammo = -1;
        uint32_t    stamp = 0;
    };
    constexpr uint32_t GEAR_REFRESH_LOOPS = 4;
    constexpr size_t   MAX_GEAR_READS     = 32;
    constexpr int32_t  MAX_EQUIPPED       = 24;

    int MaxDurability(float scale, float base, uint16_t statValue, int current)
    {
        if (!std::isfinite(scale) || !std::isfinite(base) || base <= 0.f || base > 100000.f || scale < 0.f || scale > 1.f)
            return 0;
        const float mx = base * (1.f + statValue * scale);
        if (!std::isfinite(mx) || mx > 1'000'000.f) return 0;
        return std::max((int)std::lround(mx), current);
    }

    bool PlausiblePtr(uint64_t p) { return p > 0x10000 && p < 0x7FFF'FFFF'FFFF && (p & 7) == 0; }

    void RefreshGear(VMMDLL_SCATTER_HANDLE h, const std::vector<Candidate*>& players,
                     std::unordered_map<uint64_t, GearInfo>& gearMap,
                     std::unordered_map<uint64_t, std::string>& itemNames, uint32_t loop)
    {
        namespace PI = ASA::Offsets::UPrimalItem;
        namespace SI = ASA::Offsets::FItemStatInfo;
        struct Item { uint64_t ptr = 0, cls = 0; uint8_t slot = 0xFF; float dur = 0.f; float statInfo[2]{}; uint16_t statValue = 0; };
        struct Req
        {
            Candidate* c;
            struct { uint64_t Data; int32_t Num; int32_t Max; } eq{};
            uint64_t ptrs[MAX_EQUIPPED]{};
            Item items[MAX_EQUIPPED];
            uint64_t heldItem = 0, heldCls = 0, ammoTemplate = 0;
            int32_t  clip = -1;
            FStringRaw name{};
            wchar_t  nameW[MAX_NAME_CHARS]{};
        };
        std::vector<Req> reqs;
        for (Candidate* c : players)
        {
            auto it = gearMap.find(c->actor);
            if (it != gearMap.end() && loop - it->second.stamp < GEAR_REFRESH_LOOPS) continue;
            reqs.push_back({ c });
            if (reqs.size() >= MAX_GEAR_READS) break;
        }
        if (reqs.empty()) return;

        bool any = false;
        for (auto& r : reqs)
        {
            if (PlausiblePtr(r.c->inv))
            { mem.AddScatterReadRequest(h, r.c->inv + ASA::Offsets::UPrimalInventoryComponent::EquippedItems, &r.eq, sizeof(r.eq)); any = true; }
            if (PlausiblePtr(r.c->weapon))
            {
                mem.AddScatterReadRequest(h, r.c->weapon + ASA::Offsets::AShooterWeapon::AssociatedPrimalItem, &r.heldItem, sizeof(r.heldItem));
                mem.AddScatterReadRequest(h, r.c->weapon + ASA::Offsets::AShooterWeapon::CurrentAmmoInClip, &r.clip, sizeof(r.clip));
                mem.AddScatterReadRequest(h, r.c->weapon + ASA::Offsets::AShooterWeapon::WeaponAmmoItemTemplate, &r.ammoTemplate, sizeof(r.ammoTemplate));
                any = true;
            }
        }
        if (!any) return;
        mem.ExecuteReadScatter(h);

        any = false;
        for (auto& r : reqs)
        {
            if (r.eq.Num < 0 || r.eq.Num > MAX_EQUIPPED || r.eq.Max < r.eq.Num || !PlausiblePtr((uint64_t)r.eq.Data)) r.eq.Num = 0;
            if (r.eq.Num > 0) { mem.AddScatterReadRequest(h, (uint64_t)r.eq.Data, r.ptrs, r.eq.Num * sizeof(uint64_t)); any = true; }
            if (PlausiblePtr(r.heldItem))
            {
                mem.AddScatterReadRequest(h, r.heldItem + ASA::Offsets::UObject::Class, &r.heldCls, sizeof(r.heldCls));
                mem.AddScatterReadRequest(h, r.heldItem + PI::DescriptiveNameBase, &r.name, sizeof(r.name));
                any = true;
            }
        }
        if (any) mem.ExecuteReadScatter(h);

        any = false;
        auto validStr = [](const FStringRaw& f) { return f.data && f.num > 1 && f.num <= MAX_NAME_CHARS && f.max >= f.num; };
        for (auto& r : reqs)
        {
            for (int i = 0; i < r.eq.Num; ++i)
            {
                Item& it = r.items[i];
                it.ptr = r.ptrs[i];
                if (!PlausiblePtr(it.ptr)) continue;
                mem.AddScatterReadRequest(h, it.ptr + ASA::Offsets::UObject::Class, &it.cls, sizeof(it.cls));
                mem.AddScatterReadRequest(h, it.ptr + PI::MyEquipmentType, &it.slot, sizeof(it.slot));
                mem.AddScatterReadRequest(h, it.ptr + PI::ItemDurability, &it.dur, sizeof(it.dur));
                mem.AddScatterReadRequest(h, it.ptr + PI::ItemStatInfos + SI::MaxDurabilityIndex * SI::Size + SI::StateModifierScale,
                                          it.statInfo, sizeof(it.statInfo));
                mem.AddScatterReadRequest(h, it.ptr + PI::ItemStatValues + SI::MaxDurabilityIndex * sizeof(uint16_t),
                                          &it.statValue, sizeof(it.statValue));
                any = true;
            }
            if (r.heldCls && !itemNames.count(r.heldCls) && validStr(r.name))
            { mem.AddScatterReadRequest(h, r.name.data, r.nameW, r.name.num * sizeof(wchar_t)); any = true; }
        }
        if (any) mem.ExecuteReadScatter(h);

        std::vector<uint64_t> classes;
        for (auto& r : reqs)
            for (int i = 0; i < r.eq.Num; ++i)
                if (PlausiblePtr(r.items[i].cls)) classes.push_back(r.items[i].cls);
        if (!classes.empty() && ASA::UClassResolver::Ready()) ASA::UClassResolver::Prewarm(classes);

        {
            struct NameReq { uint64_t cls, item; FStringRaw f{}; wchar_t w[MAX_NAME_CHARS]{}; };
            std::vector<NameReq> nr;
            for (auto& r : reqs)
                for (int i = 0; i < r.eq.Num; ++i)
                {
                    const Item& it = r.items[i];
                    if (!PlausiblePtr(it.cls) || itemNames.count(it.cls)) continue;
                    if (std::any_of(nr.begin(), nr.end(), [&](const NameReq& n) { return n.cls == it.cls; })) continue;
                    nr.push_back({ it.cls, it.ptr });
                }
            if (!nr.empty())
            {
                for (auto& n : nr) mem.AddScatterReadRequest(h, n.item + PI::DescriptiveNameBase, &n.f, sizeof(n.f));
                mem.ExecuteReadScatter(h);
                bool anyStr = false;
                for (auto& n : nr)
                    if (validStr(n.f)) { mem.AddScatterReadRequest(h, n.f.data, n.w, n.f.num * sizeof(wchar_t)); anyStr = true; }
                if (anyStr) mem.ExecuteReadScatter(h);
                for (auto& n : nr)
                    itemNames[n.cls] = validStr(n.f) ? WideToUtf8(n.w, (int)wcsnlen(n.w, n.f.num)) : std::string{};
            }
        }
        static std::unordered_map<uint64_t, bool> s_loggedClass;

        for (auto& r : reqs)
        {
            GearInfo& gi = gearMap[r.c->actor];
            gi.stamp = loop;
            gi.gear.clear();
            for (int i = 0; i < r.eq.Num; ++i)
            {
                const Item& it = r.items[i];
                if (!it.cls || GearIcons::SlotOrder(it.slot) < 0) continue;
                if (std::any_of(gi.gear.begin(), gi.gear.end(), [&](const GearPiece& g) { return g.slot == it.slot; })) continue;
                GearPiece g;
                g.slot = it.slot;
                g.durability = std::isfinite(it.dur) ? (int)std::lround(std::clamp(it.dur, 0.f, 100000.f)) : 0;
                const std::string clsName = ASA::UClassResolver::Lookup(it.cls);
                const auto nmIt = itemNames.find(it.cls);
                const std::string dispName = nmIt != itemNames.end() ? nmIt->second : std::string{};
                g.icon = GearIcons::IconName(clsName, it.slot);
                if (g.icon.empty()) g.icon = GearIcons::IconName(dispName, it.slot);
                if (!s_loggedClass[it.cls])
                {
                    s_loggedClass[it.cls] = true;
                    LOG_INFO("Gear item: class=\"{}\" name=\"{}\" slot={} dur={:.0f} -> icon \"{}\"",
                             clsName, dispName, it.slot, it.dur, g.icon);
                }
                g.maxDurability = MaxDurability(it.statInfo[0], it.statInfo[1], it.statValue, g.durability);
                gi.gear.push_back(std::move(g));
            }
            std::sort(gi.gear.begin(), gi.gear.end(),
                [](const GearPiece& a, const GearPiece& b) { return GearIcons::SlotOrder(a.slot) < GearIcons::SlotOrder(b.slot); });

            if (r.heldCls)
            {
                if (!itemNames.count(r.heldCls) && validStr(r.name))
                    itemNames[r.heldCls] = WideToUtf8(r.nameW, (int)wcsnlen(r.nameW, r.name.num));
                auto nm = itemNames.find(r.heldCls);
                gi.held = nm != itemNames.end() ? nm->second : std::string{};
            }
            else gi.held.clear();
            gi.ammo = (PlausiblePtr(r.c->weapon) && PlausiblePtr(r.ammoTemplate) && r.clip >= 0 && r.clip < 10000) ? r.clip : -1;
        }
    }

    ImU32 ImColFromVec4(const ImVec4& v, float alpha = 1.0f)
    {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(v.x, v.y, v.z, v.w * alpha));
    }

    void DrawBox(ImDrawList* dl, const ScreenBox& r, ImU32 color, float thickness = 1.0f)
    {
        if (!r.valid) return;
        ImU32 shadow = IM_COL32(0, 0, 0, 180);
        dl->AddRect(ImVec2(r.left - 1, r.top - 1), ImVec2(r.right + 1, r.bottom + 1), shadow, 0.0f, 0, thickness + 2.0f);
        dl->AddRect(ImVec2(r.left, r.top), ImVec2(r.right, r.bottom), color, 0.0f, 0, thickness);
    }

    void DrawHealthBar(ImDrawList* dl, const ScreenBox& r, float pct, const ImVec4& colMax, const ImVec4& colMin)
    {
        if (!r.valid) return;
        pct = std::clamp(pct, 0.0f, 1.0f);
        const float barW = 3.0f, margin = 4.0f;
        float left = r.left - margin - barW;
        float top  = r.top, bot = r.bottom;
        dl->AddRectFilled(ImVec2(left - 1, top - 1), ImVec2(left + barW + 1, bot + 1), IM_COL32(0, 0, 0, 200));
        ImVec4 col = {
            colMin.x + (colMax.x - colMin.x) * pct,
            colMin.y + (colMax.y - colMin.y) * pct,
            colMin.z + (colMax.z - colMin.z) * pct, 1.0f };
        float fillH = (bot - top) * pct;
        dl->AddRectFilled(ImVec2(left, bot - fillH), ImVec2(left + barW, bot), ImColFromVec4(col));
    }

    struct LabelRect { float x0, y0, x1, y1; };

    ImFont* g_font     = nullptr;
    float   g_fontSize = 16.0f;

    ImVec2 TextSz(const char* s) { return g_font->CalcTextSizeA(g_fontSize, FLT_MAX, 0.0f, s); }
    float  LineH() { return g_fontSize; }

    void ShadowTextSz(ImDrawList* dl, ImVec2 pos, ImU32 color, const std::string& txt, float size)
    {
        dl->AddText(g_font, size, ImVec2(pos.x + 1, pos.y + 1), IM_COL32(0, 0, 0, 220), txt.c_str());
        dl->AddText(g_font, size, pos, color, txt.c_str());
    }

    void ShadowText(ImDrawList* dl, ImVec2 pos, ImU32 color, const std::string& txt)
    {
        dl->AddText(g_font, g_fontSize, ImVec2(pos.x + 1, pos.y + 1), IM_COL32(0, 0, 0, 220), txt.c_str());
        dl->AddText(g_font, g_fontSize, pos, color, txt.c_str());
    }

    void DrawLabel(ImDrawList* dl, float cx, float bottomY,
                   const std::string& name, ImU32 nameCol, const std::string& dist, ImU32 distCol)
    {
        constexpr float GAP = 4.f;
        const float nameW = name.empty() ? 0.f : TextSz(name.c_str()).x;
        const float distW = dist.empty() ? 0.f : TextSz(dist.c_str()).x;
        const float lineH = LineH();
        const float w = nameW + distW + ((nameW > 0.f && distW > 0.f) ? GAP : 0.f);

        const LabelRect r{ cx - w * 0.5f, bottomY - lineH, cx + w * 0.5f, bottomY };

        if (!name.empty()) ShadowText(dl, ImVec2(r.x0, r.y0), nameCol, name);
        if (!dist.empty()) ShadowText(dl, ImVec2(r.x1 - distW, r.y0), distCol, dist);
    }

    struct FTransformD
    {
        double rot[4];
        double trans[3];
        double pad0;
        double scale[3];
        double pad1;
    };
    static_assert(sizeof(FTransformD) == ASA::Offsets::USceneComponentXf::FTransformSize);

    struct TArrayRaw { uint64_t data; int32_t num; int32_t max; };

    struct SkelDef
    {
        std::vector<std::pair<int, int>> links;
        std::vector<int> bones;
        bool ok = false;
    };

    bool IsMajorBone(std::string n)
    {
        std::transform(n.begin(), n.end(), n.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        static constexpr const char* skip[] = {
            "twist", "ik_", "_ik", "finger", "thumb", "index", "middle", "ring", "pinky", "toe",
            "eye", "jaw", "lip", "brow", "cheek", "tongue", "nose", "socket", "weapon", "attach",
            "camera", "roll", "corrective", "helper", "_end", "nub", "prop", "target", "pole",
            "dummy", "hair", "cloth", "strap", "bag", "holster", "armor", "saddle", "root",
            "vb ", "facial", "breast", "belly", "tear0",
        };
        for (auto s : skip) if (n.find(s) != std::string::npos) return false;
        static constexpr const char* keep[] = {
            "pelvis", "hip", "spine", "neck", "head", "clavicle", "shoulder", "upperarm",
            "lowerarm", "forearm", "elbow", "arm", "hand", "wrist", "thigh", "calf", "knee",
            "leg", "foot", "ankle", "tail",
        };
        for (auto k : keep) if (n.find(k) != std::string::npos) return true;
        return false;
    }

    bool RefSkeletonOffset(uint64_t asset, int64_t& disp)
    {
        uint64_t vtable = 0, fn = 0;
        if (!mem.Read(asset, &vtable, sizeof(vtable)) || !vtable) return false;
        if (!mem.Read(vtable + ASA::Offsets::USkinnedMeshComponent::GetRefSkeletonVfunc, &fn, sizeof(fn)) || !fn) return false;
        uint8_t code[8]{};
        if (!mem.Read(fn, code, sizeof(code))) return false;
        if (code[0] == 0x48 && code[1] == 0x8D && code[2] == 0x81 && code[7] == 0xC3)
        {
            int32_t d; std::memcpy(&d, code + 3, 4); disp = d; return true;
        }
        if (code[0] == 0x48 && code[1] == 0x8D && code[2] == 0x41 && code[4] == 0xC3)
        {
            disp = (int8_t)code[3]; return true;
        }
        LOG_WARN("ESP skeleton: GetRefSkeleton at 0x{:X} is not a lea getter ({:02X} {:02X} {:02X} {:02X})",
            fn, code[0], code[1], code[2], code[3]);
        return false;
    }

    constexpr const char* kHumanChains[][7] = {
        { "cnt_pelvis_000_jnt_skl", "cnt_spine_001_jnt_skl", "cnt_spine_002_jnt_skl", "cnt_spine_003_jnt_skl",
          "cnt_chest_000_jnt_skl", "cnt_neck_joint000_jnt_skl", "cnt_head_jnt_skl" },
        { "cnt_neck_joint000_jnt_skl", "lft_arm_001tear000_jnt_skl",
          "lft_arm_002tear000_jnt_skl", "lft_arm_002tear006_jnt_skl" },
        { "cnt_neck_joint000_jnt_skl", "rht_arm_001tear000_jnt_skl",
          "rht_arm_002tear000_jnt_skl", "rht_arm_002tear006_jnt_skl" },
        { "cnt_pelvis_000_jnt_skl", "lft_leg_001tear000_jnt_skl", "lft_leg_002tear000_jnt_skl",
          "lft_leg_002_jnt_skl", "lft_leg_003_jnt_skl" },
        { "cnt_pelvis_000_jnt_skl", "rht_leg_001tear000_jnt_skl", "rht_leg_002tear000_jnt_skl",
          "rht_leg_002_jnt_skl", "rht_leg_003_jnt_skl" },
    };

    std::vector<std::pair<int, int>> HumanLinks(const std::vector<std::string>& lowerNames)
    {
        std::unordered_map<std::string_view, int> idx;
        for (int i = 0; i < (int)lowerNames.size(); ++i) idx.emplace(lowerNames[i], i);
        if (!idx.count("cnt_pelvis_000_jnt_skl") || !idx.count("cnt_head_jnt_skl")) return {};
        std::vector<std::pair<int, int>> links;
        for (const auto& chain : kHumanChains)
        {
            int prev = -1;
            for (const char* n : chain)
            {
                if (!n) break;
                auto it = idx.find(n);
                if (it == idx.end()) continue;
                if (prev >= 0) links.push_back({ it->second, prev });
                prev = it->second;
            }
        }
        return links;
    }

    SkelDef BuildSkel(uint64_t asset)
    {
        SkelDef def;
        int64_t disp = 0;
        if (!RefSkeletonOffset(asset, disp)) return def;

        namespace RS = ASA::Offsets::FReferenceSkeleton;
        TArrayRaw arr{};
        if (!mem.Read(asset + disp + RS::FinalRefBoneInfo, &arr, sizeof(arr))) return def;
        if (!arr.data || arr.num <= 0 || arr.num > 1024) return def;

        std::vector<uint8_t> raw((size_t)arr.num * RS::BoneInfoSize);
        if (!mem.Read(arr.data, raw.data(), raw.size())) return def;

        std::vector<int>         parent(arr.num);
        std::vector<std::string> names(arr.num);
        for (int i = 0; i < arr.num; ++i)
        {
            uint32_t nameIdx; int32_t par;
            std::memcpy(&nameIdx, raw.data() + i * RS::BoneInfoSize, 4);
            std::memcpy(&par, raw.data() + i * RS::BoneInfoSize + RS::BoneInfoParent, 4);
            parent[i] = (par >= 0 && par < arr.num) ? par : -1;
            names[i]  = ASA::FName::Resolve(nameIdx);
            for (auto& ch : names[i]) ch = (char)std::tolower((unsigned char)ch);
        }
        def.links = HumanLinks(names);
        const bool human = !def.links.empty();
        if (!human)
        {
            std::vector<bool> kept(arr.num);
            for (int i = 0; i < arr.num; ++i) kept[i] = IsMajorBone(names[i]);
            for (int i = 0; i < arr.num; ++i)
            {
                if (!kept[i]) continue;
                int p = parent[i];
                for (int guard = 0; p >= 0 && !kept[p] && guard < 64; ++guard) p = parent[p];
                if (p >= 0 && kept[p]) def.links.push_back({ i, p });
            }
        }
        for (const auto& [a, b] : def.links) { def.bones.push_back(a); def.bones.push_back(b); }
        std::sort(def.bones.begin(), def.bones.end());
        def.bones.erase(std::unique(def.bones.begin(), def.bones.end()), def.bones.end());
        def.ok = def.links.size() >= 3;
        LOG_INFO("ESP skeleton: asset=0x{:X} refSkel=+0x{:X} bones={} links={} rig={}", asset, disp, arr.num,
            def.links.size(), human ? "human" : "generic");
        return def;
    }

    Vector3 BoneToWorld(const FTransformD& c2w, const double t[3])
    {
        const double v[3] = { t[0] * c2w.scale[0], t[1] * c2w.scale[1], t[2] * c2w.scale[2] };
        const double qx = c2w.rot[0], qy = c2w.rot[1], qz = c2w.rot[2], qw = c2w.rot[3];
        const double tx = 2.0 * (qy * v[2] - qz * v[1]);
        const double ty = 2.0 * (qz * v[0] - qx * v[2]);
        const double tz = 2.0 * (qx * v[1] - qy * v[0]);
        return {
            (float)(v[0] + qw * tx + (qy * tz - qz * ty) + c2w.trans[0]),
            (float)(v[1] + qw * ty + (qz * tx - qx * tz) + c2w.trans[1]),
            (float)(v[2] + qw * tz + (qx * ty - qy * tx) + c2w.trans[2]) };
    }

    std::vector<std::string> ParseFilter(const char* text)
    {
        std::vector<std::string> out;
        std::string cur;
        for (const char* p = text; ; ++p)
        {
            if (*p == ',' || *p == '\0')
            {
                while (!cur.empty() && cur.back() == ' ') cur.pop_back();
                if (!cur.empty()) out.push_back(cur);
                cur.clear();
                if (*p == '\0') break;
            }
            else if (!(cur.empty() && *p == ' '))
                cur.push_back((char)std::tolower((unsigned char)*p));
        }
        return out;
    }

    bool MatchesFilter(const ESPCached& c, const std::vector<std::string>& tokens)
    {
        auto lower = [](std::string s) { for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch); return s; };
        const std::string sp = lower(c.species), cu = lower(c.custom);
        for (const auto& t : tokens)
            if (sp.find(t) != std::string::npos || cu.find(t) != std::string::npos) return true;
        return false;
    }

    const Structs::ESPGroup* GroupFor(bool isPlayer, bool isTeam, bool isWild)
    {
        if (isPlayer)
        {
            const auto& P = config.PlayerESP;
            if (!P.Enabled) return nullptr;
            if (isTeam) return P.ShowTeam ? &P.Team : nullptr;
            return P.ShowEnemy ? &P.Enemy : nullptr;
        }
        const auto& D = config.DinoESP;
        if (!D.Enabled) return nullptr;
        if (isTeam) return D.ShowTeam ? &D.Team : nullptr;
        if (isWild) return D.ShowWild ? &D.Wild : nullptr;
        return D.ShowEnemy ? &D.Enemy : nullptr;
    }

    bool IsWildDino(const Candidate& c)
    {
        return c.kind == ASA::ClassFilter::Kind::Dino && c.team < 50000;
    }

    constexpr size_t MAX_SKELETONS       = 70;
    constexpr int    MAX_SKEL_BUILDS     = 4;

    std::vector<SkelTarget> ResolveSkeletons(VMMDLL_SCATTER_HANDLE h, std::vector<Candidate*>& want,
                                             std::unordered_map<uint64_t, SkelDef>& defs, uint32_t loop,
                                             int32_t localTeam)
    {
        namespace SK = ASA::Offsets::USkinnedMeshComponent;
        struct Req
        {
            Candidate* c;
            uint64_t   assets[2]{};
            int32_t    leader[2]{};
            TArrayRaw  xf[2]{};
            int32_t    curIdx = 0;
        };
        static_assert(SK::LeaderPoseComponent - SK::SkinnedAsset == 0x10);

        std::vector<Req> reqs;
        reqs.reserve(want.size());
        for (auto* c : want) reqs.push_back(Req{ c });
        for (auto& r : reqs)
        {
            mem.AddScatterReadRequest(h, r.c->mesh + SK::SkinnedAsset, r.assets, sizeof(r.assets));
            mem.AddScatterReadRequest(h, r.c->mesh + SK::LeaderPoseComponent, r.leader, sizeof(r.leader));
            mem.AddScatterReadRequest(h, r.c->mesh + SK::ComponentSpaceTransformsArray, r.xf, sizeof(r.xf));
            mem.AddScatterReadRequest(h, r.c->mesh + SK::CurrentReadComponentTransforms, &r.curIdx, sizeof(r.curIdx));
        }
        mem.ExecuteReadScatter(h);

        std::vector<SkelTarget> out;
        int builds = 0, leaderSkips = 0;
        for (auto& r : reqs)
        {
            if (r.leader[1] != 0) { ++leaderSkips; continue; }
            const uint64_t asset = r.assets[0] ? r.assets[0] : r.assets[1];
            if (!asset) continue;
            auto it = defs.find(asset);
            if (it == defs.end())
            {
                if (builds >= MAX_SKEL_BUILDS) continue;
                ++builds;
                it = defs.emplace(asset, BuildSkel(asset)).first;
            }
            const SkelDef& def = it->second;
            if (!def.ok) continue;
            const int cur = (r.curIdx == 1) ? 1 : 0;
            const TArrayRaw& arr = r.xf[cur];
            if (!arr.data || arr.num <= 0 || arr.num > 1024 || def.bones.back() >= arr.num) continue;

            SkelTarget t;
            t.actor   = r.c->actor;
            t.mesh    = r.c->mesh;
            t.isLocal = r.c->isLocal;
            t.isTeam  = localTeam != 0 && r.c->team == localTeam;
            t.data  = arr.data;
            t.reach = std::max({ (float)r.c->extent.X, (float)r.c->extent.Y, (float)r.c->extent.Z }) * 3.0f + 300.0f;
            t.bones = def.bones;
            for (const auto& [a, b] : def.links)
            {
                const int ia = (int)(std::lower_bound(def.bones.begin(), def.bones.end(), a) - def.bones.begin());
                const int ib = (int)(std::lower_bound(def.bones.begin(), def.bones.end(), b) - def.bones.begin());
                t.links.push_back({ ia, ib });
            }
            out.push_back(std::move(t));
        }
        if (leaderSkips && loop % 200 == 0)
            LOG_INFO("ESP skeleton: {} meshes follow a leader pose (skipped)", leaderSkips);
        return out;
    }
}

ESPDebug::WorkerStats ESPDebug::Stats()
{
    std::lock_guard lk(g_statsMx);
    return g_stats;
}

#if 0
std::vector<std::string> ESPDebug::CharsReport()
{
    std::vector<std::string> out;
    const auto st = Stats();
    out.push_back(std::format("  worker loop={} cands={} published={} invalid={} twins(dino={} player={}) carried={} carryBlocked={}",
        st.loop, st.cands, st.published, st.invalid, st.dinoTwins, st.playerTwins, st.carried, st.carryBlocked));
    out.push_back(std::format("  localPawn=0x{:X} mounted={} ownHuman=0x{:X} gobjects={}",
        st.localPawn, (int)st.mounted, st.ownHuman, st.objArrayOk ? "ok" : "FAIL"));

    const auto snap = esp.Snapshot();
    if (!snap || snap->empty()) { out.push_back("  (empty snapshot)"); return out; }
    const auto& v = *snap;

    out.push_back("  [drawn] idx kind actor key dist stasis created carried | species / name lvl team hp");
    for (size_t i = 0; i < v.size() && i < 150; ++i)
    {
        const auto& e = v[i];
        out.push_back(std::format("    [{:3}] {} 0x{:X} key=0x{:X} {:6.1f}m st={} t={:9.1f} c={} | \"{}\" \"{}\" lv{} team={} hp={:.0f}/{:.0f}{}{}",
            i, e.isLocal ? "L" : (e.isPlayer ? "P" : "D"), e.actor, e.key, e.distMeters,
            (int)e.stasised, e.created, (int)e.carried, e.species, e.custom, e.level, e.team,
            e.hp, e.maxHp, e.isDead ? " DEAD" : "", e.isWild ? " wild" : ""));
    }

    std::unordered_map<uint64_t, int> byActor, byKey;
    for (const auto& e : v)
    {
        ++byActor[e.actor];
        if (e.key) ++byKey[e.key ^ (e.isPlayer ? 0x8000000000000000ull : 0)];
    }
    int sameActor = 0, sameKey = 0, nearTwins = 0;
    for (const auto& [a, n] : byActor) if (n > 1) { ++sameActor; out.push_back(std::format("  !! SAME ACTOR x{}: 0x{:X}", n, a)); }
    for (const auto& [k, n] : byKey)   if (n > 1) { ++sameKey;   out.push_back(std::format("  !! SAME KEY x{}: 0x{:X}", n, k)); }
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t j = i + 1; j < v.size(); ++j)
        {
            const auto& a = v[i]; const auto& b = v[j];
            if (a.isPlayer != b.isPlayer || a.team != b.team || a.level != b.level || a.species != b.species) continue;
            const float dx = a.worldLoc.x - b.worldLoc.x, dy = a.worldLoc.y - b.worldLoc.y, dz = a.worldLoc.z - b.worldLoc.z;
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d > 300.f) continue;
            if (++nearTwins <= 30)
                out.push_back(std::format("  ~~ NEAR TWIN {:.2f}m: [{}] 0x{:X} key=0x{:X} st={} t={:.1f} c={}  vs  [{}] 0x{:X} key=0x{:X} st={} t={:.1f} c={}  \"{}\" lv{}",
                    d / 100.f, i, a.actor, a.key, (int)a.stasised, a.created, (int)a.carried,
                    j, b.actor, b.key, (int)b.stasised, b.created, (int)b.carried, a.species, a.level));
        }
    out.push_back(std::format("  summary: sameActor={} sameKey={} nearTwins(<3m, same species/lvl/team)={}", sameActor, sameKey, nearTwins));
    return out;
}

std::vector<std::string> ESPDebug::SkeletonReport(uint64_t mesh, double ax, double ay, double az)
{
    namespace SK = ASA::Offsets::USkinnedMeshComponent;
    namespace XF = ASA::Offsets::USceneComponentXf;
    namespace RS = ASA::Offsets::FReferenceSkeleton;
    std::vector<std::string> out;
    char b[256];
    auto L = [&](const char* fmt, auto... args) { std::snprintf(b, sizeof(b), fmt, args...); out.emplace_back(b); };

    if (!mesh) { L("  (no mesh)"); return out; }
    uint64_t assets[2]{}; int32_t leader[2]{}; TArrayRaw xf[2]{}; int32_t curIdx = -1; FTransformD c2w{};
    mem.Read(mesh + SK::SkinnedAsset, assets, sizeof(assets));
    mem.Read(mesh + SK::LeaderPoseComponent, leader, sizeof(leader));
    mem.Read(mesh + SK::ComponentSpaceTransformsArray, xf, sizeof(xf));
    mem.Read(mesh + SK::CurrentReadComponentTransforms, &curIdx, sizeof(curIdx));
    mem.Read(mesh + XF::ComponentToWorld, &c2w, sizeof(c2w));

    L("  Mesh component        = 0x%llX", mesh);
    L("  SkinnedAsset   (+0x%X) = 0x%llX", (unsigned)SK::SkinnedAsset, assets[0]);
    L("  SkeletalMesh   (+0x%X) = 0x%llX", (unsigned)SK::SkeletalMesh, assets[1]);
    L("  LeaderPose     (+0x%X) = index %d serial %d  %s", (unsigned)SK::LeaderPoseComponent, leader[0], leader[1],
      leader[1] ? "<- HAS LEADER (skeleton skipped)" : "(none, ok)");
    for (int i = 0; i < 2; ++i)
        L("  CompSpaceXf[%d] (+0x%X) = data 0x%llX num %d max %d", i,
          (unsigned)(SK::ComponentSpaceTransformsArray + i * 0x10), xf[i].data, xf[i].num, xf[i].max);
    L("  CurrentRead    (+0x%X) = %d", (unsigned)SK::CurrentReadComponentTransforms, curIdx);
    L("  ComponentToWorld (+0x%X):", (unsigned)XF::ComponentToWorld);
    L("    rot   = (%.4f, %.4f, %.4f, %.4f)", c2w.rot[0], c2w.rot[1], c2w.rot[2], c2w.rot[3]);
    L("    trans = (%.1f, %.1f, %.1f)   actor = (%.1f, %.1f, %.1f)   delta = %.1f cm",
      c2w.trans[0], c2w.trans[1], c2w.trans[2], ax, ay, az,
      std::sqrt((c2w.trans[0] - ax) * (c2w.trans[0] - ax) + (c2w.trans[1] - ay) * (c2w.trans[1] - ay) +
                (c2w.trans[2] - az) * (c2w.trans[2] - az)));
    L("    scale = (%.3f, %.3f, %.3f)", c2w.scale[0], c2w.scale[1], c2w.scale[2]);

    const uint64_t asset = assets[0] ? assets[0] : assets[1];
    if (!asset) { L("  (no skinned asset)"); return out; }

    uint64_t vtable = 0, fn = 0; uint8_t code[8]{};
    mem.Read(asset, &vtable, sizeof(vtable));
    if (vtable) mem.Read(vtable + SK::GetRefSkeletonVfunc, &fn, sizeof(fn));
    if (fn) mem.Read(fn, code, sizeof(code));
    L("  asset vtable 0x%llX, GetRefSkeleton (vt+0x%X) = 0x%llX bytes %02X %02X %02X %02X %02X %02X %02X %02X",
      vtable, (unsigned)SK::GetRefSkeletonVfunc, fn, code[0], code[1], code[2], code[3], code[4], code[5], code[6], code[7]);
    int64_t disp = 0;
    if (!RefSkeletonOffset(asset, disp)) { L("  RefSkeleton offset NOT decoded (expected 48 8D 81 xx xx xx xx C3)"); return out; }
    L("  RefSkeleton at asset+0x%llX", (unsigned long long)disp);

    TArrayRaw ref{};
    mem.Read(asset + disp + RS::FinalRefBoneInfo, &ref, sizeof(ref));
    L("  FinalRefBoneInfo = data 0x%llX num %d max %d", ref.data, ref.num, ref.max);
    if (!ref.data || ref.num <= 0 || ref.num > 1024) { L("  (bad bone array)"); return out; }

    std::vector<uint8_t> raw((size_t)ref.num * RS::BoneInfoSize);
    mem.Read(ref.data, raw.data(), raw.size());

    const int  cur   = (curIdx == 1) ? 1 : 0;
    const bool xfOk  = xf[cur].data && xf[cur].num >= ref.num;
    std::vector<FTransformD> bonesXf;
    if (xfOk)
    {
        bonesXf.resize(ref.num);
        mem.Read(xf[cur].data, bonesXf.data(), bonesXf.size() * sizeof(FTransformD));
    }
    else
        L("  CompSpaceXf[%d] not usable (num %d < bones %d)", cur, xf[cur].num, ref.num);

    const SkelDef def = BuildSkel(asset);
    L("  [bones]  * = used by the ESP   dist = world distance to the actor location");
    for (int i = 0; i < ref.num; ++i)
    {
        uint32_t nameIdx; int32_t parent;
        std::memcpy(&nameIdx, raw.data() + i * RS::BoneInfoSize, 4);
        std::memcpy(&parent, raw.data() + i * RS::BoneInfoSize + RS::BoneInfoParent, 4);
        const std::string name = ASA::FName::Resolve(nameIdx);
        const bool keep = std::binary_search(def.bones.begin(), def.bones.end(), i);
        if (xfOk)
        {
            const Vector3 w = BoneToWorld(c2w, bonesXf[i].trans);
            const double d = std::sqrt((w.x - ax) * (w.x - ax) + (w.y - ay) * (w.y - ay) + (w.z - az) * (w.z - az));
            L("   %c[%3d] parent %3d  %-32s cs (%7.1f %7.1f %7.1f)  dist %6.1f", keep ? '*' : ' ', i, parent,
              name.c_str(), bonesXf[i].trans[0], bonesXf[i].trans[1], bonesXf[i].trans[2], d);
        }
        else
            L("   %c[%3d] parent %3d  %s", keep ? '*' : ' ', i, parent, name.c_str());
    }
    L("  used bones %zu, links %zu -> %s", def.bones.size(), def.links.size(), def.ok ? "skeleton OK" : "too few links");
    for (const auto& [a, p] : def.links)
        L("    link %3d -> %3d", a, p);
    return out;
}
#endif

void ESP::StartBackground()
{
    if (running.exchange(true)) return;
    worker = std::thread([this]{ BackgroundLoop(); });
    worker.detach();
    skelWorker = std::thread([this]{ SkeletonLoop(); });
    skelWorker.detach();
}

void ESP::SkeletonLoop()
{
    namespace XF = ASA::Offsets::USceneComponentXf;
    namespace CM = ASA::Offsets::APlayerCameraManager;
    using Clock = std::chrono::steady_clock;
    constexpr auto HOLD = std::chrono::milliseconds(300);

    struct Held { SkelEntry entry; Clock::time_point at; };
    LOG_INFO("ESP skeleton thread started");
    std::vector<SkelTarget> targets;
    std::vector<FTransformD> c2w;
    std::vector<std::vector<std::array<double, 3>>> pos;
    std::unordered_map<uint64_t, Held> held;
    std::vector<PosTarget> ptargets;
    std::vector<ASA::FVector> porg;
    VMMDLL_SCATTER_HANDLE h = nullptr;
    while (Globals::Running)
    {
        {
            std::lock_guard lk(skelMx);
            targets  = skelTargets;
            ptargets = posTargets;
        }
        if ((targets.empty() && ptargets.empty()) || !ProcInfo::DmaInitialized)
        {
            held.clear();
            {
                std::lock_guard lk(skelCacheMx);
                skelCache.reset();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }
        if (!h) h = mem.CreateScatterHandle();
        if (!h) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); continue; }

        const uint64_t camMgr = sdk.CameraManager.Address;
        double camLoc[3]{}, camRot[3]{}; float camFov = 0.f;
        if (camMgr)
        {
            mem.AddScatterReadRequest(h, camMgr + CM::PovLocation, camLoc, sizeof(camLoc));
            mem.AddScatterReadRequest(h, camMgr + CM::PovRotation, camRot, sizeof(camRot));
            mem.AddScatterReadRequest(h, camMgr + CM::PovFOV, &camFov, sizeof(camFov));
        }
        porg.assign(ptargets.size(), ASA::FVector{});
        for (size_t i = 0; i < ptargets.size(); ++i)
            mem.AddScatterReadRequest(h, ptargets[i].root + ASA::Offsets::USceneComponent::BoundsOrigin, &porg[i], sizeof(ASA::FVector));
        c2w.assign(targets.size(), FTransformD{});
        pos.resize(targets.size());
        for (size_t t = 0; t < targets.size(); ++t)
        {
            const auto& T = targets[t];
            mem.AddScatterReadRequest(h, T.mesh + XF::ComponentToWorld, &c2w[t], sizeof(FTransformD));
            pos[t].assign(T.bones.size(), {});
            for (size_t i = 0; i < T.bones.size(); ++i)
                mem.AddScatterReadRequest(h, T.data + (uint64_t)T.bones[i] * XF::FTransformSize + XF::TransformTranslation,
                                          pos[t][i].data(), sizeof(double) * 3);
        }
        mem.ExecuteReadScatter(h);

        SkelFrame frame;
        frame.cam.ok = camMgr && camFov >= 30.f && camFov <= 170.f &&
            std::isfinite(camLoc[0]) && std::isfinite(camLoc[1]) && std::isfinite(camLoc[2]) &&
            std::abs(camLoc[0]) < 2'000'000.0 && std::abs(camLoc[1]) < 2'000'000.0 &&
            std::isfinite(camRot[0]) && std::isfinite(camRot[1]) && std::isfinite(camRot[2]) &&
            !(camLoc[0] == 0.0 && camLoc[1] == 0.0);
        if (frame.cam.ok)
        {
            std::copy(camLoc, camLoc + 3, frame.cam.loc);
            std::copy(camRot, camRot + 3, frame.cam.rot);
            frame.cam.fov = camFov;
        }

        const auto now = Clock::now();
        std::vector<Vector3> world;
        for (size_t t = 0; t < targets.size(); ++t)
        {
            const auto& T = targets[t];
            const auto& X = c2w[t];
            const double qn = X.rot[0] * X.rot[0] + X.rot[1] * X.rot[1] + X.rot[2] * X.rot[2] + X.rot[3] * X.rot[3];
            bool sane = qn > 0.9 && qn < 1.1 &&
                std::isfinite(X.trans[0]) && std::isfinite(X.trans[1]) && std::isfinite(X.trans[2]) &&
                std::abs(X.trans[0]) < 2'000'000.0 && std::abs(X.trans[1]) < 2'000'000.0 &&
                !(X.trans[0] == 0.0 && X.trans[1] == 0.0) &&
                X.scale[0] > 0.01 && X.scale[0] < 100.0 && X.scale[1] > 0.01 && X.scale[1] < 100.0 &&
                X.scale[2] > 0.01 && X.scale[2] < 100.0;
            world.resize(T.bones.size());
            int atOrigin = 0;
            for (size_t i = 0; i < T.bones.size() && sane; ++i)
            {
                const double* cs = pos[t][i].data();
                if (cs[0] == 0.0 && cs[1] == 0.0 && cs[2] == 0.0) ++atOrigin;
                const Vector3 w = BoneToWorld(X, cs);
                const double dx = w.x - X.trans[0], dy = w.y - X.trans[1], dz = w.z - X.trans[2];
                if (!std::isfinite(w.x) || !std::isfinite(w.y) || !std::isfinite(w.z) ||
                    dx * dx + dy * dy + dz * dz > (double)T.reach * T.reach)
                    sane = false;
                world[i] = w;
            }
            if (atOrigin > 1) sane = false;
            if (!sane) continue;

            Held& hd = held[T.actor];
            hd.at = now;
            hd.entry.isLocal = T.isLocal;
            hd.entry.isTeam  = T.isTeam;
            hd.entry.segs.clear();
            for (const auto& [a, b] : T.links) hd.entry.segs.push_back({ world[a], world[b] });
        }
        std::erase_if(held, [&](const auto& kv) {
            if (now - kv.second.at > HOLD) return true;
            return std::none_of(targets.begin(), targets.end(), [&](const SkelTarget& t) { return t.actor == kv.first; });
        });
        frame.pos.reserve(ptargets.size());
        for (size_t i = 0; i < ptargets.size(); ++i)
        {
            const auto& o = porg[i];
            if (!SaneVec(o, 2'000'000.0) || (std::abs(o.X) < 1.0 && std::abs(o.Y) < 1.0)) continue;
            frame.pos.emplace(ptargets[i].actor, Vector3{ (float)o.X, (float)o.Y, (float)o.Z });
        }
        frame.skels.reserve(held.size());
        for (const auto& [actor, hd] : held) frame.skels.emplace(actor, hd.entry);
        auto published = std::make_shared<const SkelFrame>(std::move(frame));
        {
            std::lock_guard lk(skelCacheMx);
            skelCache = std::move(published);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (h) mem.CloseScatterHandle(h);
    LOG_INFO("ESP skeleton thread stopped");
}

void ESP::BackgroundLoop()
{
    LOG_INFO("ESP worker thread started");
    std::vector<uint64_t>  actorPtrs, classPtrs;
    std::vector<Candidate> cands;
    std::unordered_map<uint64_t, NameInfo> names;
    std::unordered_map<uint64_t, GearInfo> gearMap;
    std::unordered_map<uint64_t, int> charMisses;
    struct StaleInfo { ASA::FVector origin; uint32_t lastMoveLoop; uint32_t lastSeenLoop; };
    std::unordered_map<uint64_t, StaleInfo> staleTrack;
    constexpr uint32_t STALE_DEAD_LOOPS = 60;
    std::unordered_map<uint64_t, std::string> itemNames;
    std::unordered_map<uint64_t, SkelDef>  skelDefs;
    auto lastChars = std::make_shared<const std::vector<ESPCached>>();
    std::unordered_map<uint64_t, uint32_t> recentDrop;
    constexpr uint32_t RECENT_DROP_PASSES = 20;
    ObjArray oa;
    uint64_t lastLocalCls = 0;
    bool     lastLocalIsDino = false;

    constexpr uint32_t CLASS_RECHECK_PASSES = 10;
    std::unordered_map<uint64_t, uint64_t> actorCls;
    std::vector<int32_t> clsFetch;

    constexpr uint32_t STRUCT_STATIC_PASSES = 20;
    constexpr uint32_t STRUCT_DYN_PASSES    = 6;
    constexpr uint32_t STRUCT_MOBILE_PASSES = 40;
    struct StructState
    {
        uint64_t root = 0; int32_t team = 0;
        ASA::FVector origin{}, extent{};
        uint8_t  actByte = 0, powByte = 0;
        int32_t  items = 0, maxItems = 0, ammo = 0;
        uint32_t lastSeen = 0, mobileUntil = 0;
        bool     haveStatic = false, haveDyn = false;
    };
    std::unordered_map<uint64_t, StructState> structState;

    struct ClassInfo { std::string name; int type = 0; bool notWorld = false; };
    std::unordered_map<uint64_t, ClassInfo> classInfo;
    uint64_t lastWorld = 0;
    uint32_t loop = 0;
    while (Globals::Running)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(WORKER_INTERVAL_MS));
        ++loop;

        if (!ProcInfo::DmaInitialized) continue;
        const bool wantChars   = config.PlayerESP.Enabled || config.DinoESP.Enabled;
        const bool wantStructs = config.ContainerESP.Enabled || config.WorldESP.Enabled;
        if (!wantChars && !wantStructs) continue;

        auto& world = sdk.World;
        auto& localPC = sdk.LocalPC;
        auto& localChar = sdk.LocalChar;
        if (!world || !localPC) continue;

        uint64_t pl = world.PersistentLevel();
        if (!pl) continue;

        ASA::ULevel level(pl);
        auto actors = level.Actors();
        if (actors.Num <= 0 || actors.Num > 50000 || !actors.Data) continue;

        if (world.Address != lastWorld)
        {
            ASA::ClassFilter::Reset();
            names.clear();
            gearMap.clear();
            itemNames.clear();
            skelDefs.clear();
            staleTrack.clear();
            actorCls.clear();
            structState.clear();
            classInfo.clear();
            recentDrop.clear();
            lastLocalCls = 0;
            lastWorld = world.Address;
        }

        const bool objOk = oa.Load();

        const uint64_t localCls = localChar ? mem.Read<uint64_t>(localChar.Address + ASA::Offsets::UObject::Class) : 0;
        if (localCls != lastLocalCls)
        {
            lastLocalCls    = localCls;
            lastLocalIsDino = ASA::ClassFilter::LooksLikeDinoChain(localCls);
        }
        const bool     mounted  = localCls && lastLocalIsDino;
        const uint64_t ownHuman = (mounted && objOk)
            ? oa.ResolveWeak(mem.Read<uint64_t>(localChar.Address + ASA::Offsets::APrimalDinoCharacter::Rider)) : 0;

        if (!ASA::ClassFilter::Learned())
        {
            if (!localChar) continue;
            if (!ASA::ClassFilter::containerClass)
            {
                ASA::ClassFilter::containerClass = ASA::UClassResolver::FindNative("PrimalStructureItemContainer");
                ASA::ClassFilter::turretClass    = ASA::UClassResolver::FindNative("PrimalStructureTurret");
                LOG_INFO("ESP struct classes: ItemContainer=0x{:X} Turret=0x{:X}",
                    ASA::ClassFilter::containerClass.load(), ASA::ClassFilter::turretClass.load());
            }
            const uint64_t learnCls = mounted
                ? (ownHuman ? mem.Read<uint64_t>(ownHuman + ASA::Offsets::UObject::Class) : 0)
                : localCls;
            if (!learnCls || !ASA::ClassFilter::Learn(learnCls)) continue;
            LOG_INFO("ESP class filter: APrimalCharacter=0x{:X} AShooterCharacter=0x{:X}{}",
                ASA::ClassFilter::primalCharClass.load(), ASA::ClassFilter::shooterClass.load(),
                mounted ? " (learned from rider)" : "");
        }
        else if (localCls && !mounted && ASA::ClassFilter::Classify(localCls) != ASA::ClassFilter::Kind::Player)
        {
            LOG_INFO("ESP class filter: local pawn classifies as non-Player on foot — resetting");
            ASA::ClassFilter::Reset();
            continue;
        }

        const Vector3 camLoc = Globals::CameraLocation;
        const ASA::FVector cam{ camLoc.x, camLoc.y, camLoc.z };
        const int32_t localTeam = localChar ? localChar.TargetingTeam() : 0;
        const uint64_t localPawnAddr = localChar.Address;
        const auto& PE = config.PlayerESP;

        const bool wantSkel =
            (PE.Enabled && ((PE.ShowEnemy && PE.Enemy.Skeleton) || (PE.ShowTeam && PE.Team.Skeleton)));
        const bool wantGear = PE.Enabled && PE.LabelStyle == 1 && PE.Armor;
        const float charMaxDist   = std::max(config.PlayerESP.MaxDistance, config.DinoESP.MaxDistance);
        const float structMaxDist = std::max(config.ContainerESP.MaxDistance, config.WorldESP.MaxDistance);
        const float maxDist       = std::max(charMaxDist, wantStructs ? structMaxDist : 0.f);

        const int32_t n = std::min<int32_t>(actors.Num, MAX_ACTORS_SCAN);
        actorPtrs.assign(n, 0);
        if (!mem.Read(actors.Data, actorPtrs.data(), n * sizeof(uint64_t))) continue;

        auto h = mem.CreateScatterHandle();
        if (!h) continue;

        classPtrs.assign(n, 0);
        clsFetch.clear();
        for (int32_t i = 0; i < n; ++i)
        {
            const uint64_t a = actorPtrs[i];
            if (!a || a == localPawnAddr || (ownHuman && a == ownHuman)) continue;
            if (auto it = actorCls.find(a); it != actorCls.end() && !Due(a, loop, CLASS_RECHECK_PASSES))
            {
                classPtrs[i] = it->second;
                continue;
            }
            clsFetch.push_back(i);
            mem.AddScatterReadRequest(h, a + ASA::Offsets::UObject::Class, &classPtrs[i], sizeof(uint64_t));
        }
        if (!clsFetch.empty()) mem.ExecuteReadScatter(h);
        for (int32_t i : clsFetch)
        {
            if (classPtrs[i]) actorCls[actorPtrs[i]] = classPtrs[i];
            else              actorCls.erase(actorPtrs[i]);
        }
        if (loop % 200 == 0)
        {
            std::unordered_set<uint64_t> live(actorPtrs.begin(), actorPtrs.end());
            std::erase_if(actorCls, [&](const auto& kv) { return !live.count(kv.first); });
        }

        cands.clear();
        struct StructCand
        {
            uint64_t actor; uint64_t root; int32_t team; ASA::FVector origin, extent; uint64_t cls;
            uint8_t  sflags = 0;
            uint8_t  actByte = 0, powByte = 0;
            int32_t  items = 0, maxItems = 0, ammo = 0;
        };
        std::vector<StructCand> sc;
        int countOther = 0;
        for (int32_t i = 0; i < n; ++i)
        {
            if (!classPtrs[i]) continue;
            const auto entry = ASA::ClassFilter::Lookup(classPtrs[i]);
            const auto kind  = entry.kind;
            if (kind != ASA::ClassFilter::Kind::Other)
            {
                if (!wantChars) continue;
                Candidate c; c.actor = actorPtrs[i]; c.kind = kind;
                cands.push_back(c);
            }
            else
            {
                ++countOther;
                if (wantStructs)
                    sc.push_back({ actorPtrs[i], 0, 0, {}, {}, classPtrs[i], entry.sflags });
            }
        }
        if (loop % 40 == 0 && wantStructs)
            LOG_INFO("ESP split: chars={} others={} queuedStructs={}", (int)cands.size(), countOther, (int)sc.size());

        if (wantStructs && !sc.empty() && ASA::UClassResolver::Ready())
        {
            std::vector<uint64_t> classes;
            for (const auto& s : sc)
                if (!classInfo.count(s.cls) && !classInfo.count(s.cls | 1)) classes.push_back(s.cls);
            ASA::UClassResolver::Prewarm(classes);
        }

        for (auto& c : cands)
        {
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::AActor::RootComponent, &c.root, sizeof(c.root));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalCharacter::CharacterStatusComp, &c.sc, sizeof(c.sc));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APawn::PlayerState, &c.ps, sizeof(c.ps));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::AActor::TargetingTeam, &c.team, sizeof(c.team));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalCharacter::bIsDead, &c.deadBits, sizeof(c.deadBits));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::UObject::InternalIndex, &c.objIndex, sizeof(c.objIndex));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::UPrimalActor::StasisByte, &c.stasisByte, sizeof(c.stasisByte));
            mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::UPrimalActor::OriginalCreationTime, &c.created, sizeof(c.created));
            if (c.kind == ASA::ClassFilter::Kind::Player)
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APawn::Controller, &c.ctrl, sizeof(c.ctrl));
            if (wantSkel && c.kind == ASA::ClassFilter::Kind::Player)
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::ACharacter::Mesh, &c.mesh, sizeof(c.mesh));
            if (wantGear && c.kind == ASA::ClassFilter::Kind::Player && !c.isLocal)
            {
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalCharacter::MyInventoryComp, &c.inv, sizeof(c.inv));
            }
            if (c.kind == ASA::ClassFilter::Kind::Dino)
            {
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalDinoCharacter::bIsFemaleByte, &c.femaleBits, sizeof(c.femaleBits));
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalDinoCharacter::bIsBabyByte, &c.babyBits, sizeof(c.babyBits));
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalDinoCharacter::BabyAge, &c.babyAge, sizeof(c.babyAge));
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalDinoCharacter::TamedAggressionLevel, &c.aggression, sizeof(c.aggression));
                mem.AddScatterReadRequest(h, c.actor + ASA::Offsets::APrimalDinoCharacter::DinoID1, &c.dinoID, sizeof(c.dinoID));
            }
        }
        if (!cands.empty()) mem.ExecuteReadScatter(h);

        bool any = false;
        for (auto& c : cands)
        {
            if (c.root)
            {
                mem.AddScatterReadRequest(h, c.root + ASA::Offsets::USceneComponent::BoundsOrigin, &c.origin, sizeof(c.origin));
                mem.AddScatterReadRequest(h, c.root + ASA::Offsets::USceneComponent::BoundsExtent, &c.extent, sizeof(c.extent));
                any = true;
            }
            if (c.objIndex)
                if (const uint64_t item = oa.Item(c.objIndex))
                {
                    mem.AddScatterReadRequest(h, item + ASA::Offsets::FUObjectItem::Flags, &c.itemFlags, sizeof(c.itemFlags));
                    mem.AddScatterReadRequest(h, item + ASA::Offsets::FUObjectItem::Object, &c.itemObj, sizeof(c.itemObj));
                    any = true;
                }
            if (c.sc)
            {
                mem.AddScatterReadRequest(h, c.sc + ASA::Offsets::UPrimalCharacterStatusComponent::CurrentStatusValues, c.cur, sizeof(c.cur));
                mem.AddScatterReadRequest(h, c.sc + ASA::Offsets::UPrimalCharacterStatusComponent::MaxStatusValues, c.max, sizeof(c.max));
                mem.AddScatterReadRequest(h, c.sc + ASA::Offsets::UPrimalCharacterStatusComponent::BaseCharacterLevel, &c.baseLevel, sizeof(c.baseLevel));
                mem.AddScatterReadRequest(h, c.sc + ASA::Offsets::UPrimalCharacterStatusComponent::ExtraCharacterLevel, &c.extraLevel, sizeof(c.extraLevel));
                any = true;
            }
        }
        if (any) mem.ExecuteReadScatter(h);

        RefreshNames(h, cands, names, loop);

        if (wantGear)
        {
            std::vector<Candidate*> players;
            for (auto& c : cands)
            {
                if (c.kind != ASA::ClassFilter::Kind::Player || c.isLocal || !c.root) continue;
                if (!PlausiblePtr(c.inv) && !PlausiblePtr(c.weapon)) continue;
                if (cam.DistTo(c.origin) * UNITS_TO_METERS > PE.MaxDistance) continue;
                players.push_back(&c);
            }
            std::sort(players.begin(), players.end(),
                [&](const Candidate* a, const Candidate* b) { return cam.DistTo(a->origin) < cam.DistTo(b->origin); });
            RefreshGear(h, players, gearMap, itemNames, loop);
        }

        if (wantSkel)
        {
            std::vector<Candidate*> want;
            for (auto& c : cands)
            {
                if (!c.mesh || !c.root || !SaneVec(c.origin, 2'000'000.0)) continue;
                if (c.cur[0] <= 0.f || (c.deadBits & 1)) continue;
                if (c.kind != ASA::ClassFilter::Kind::Player) continue;
                if (c.isLocal) { want.push_back(&c); continue; }
                if (localPC.Address && c.ctrl == localPC.Address) continue;
                const bool isTeam = localTeam != 0 && c.team == localTeam;
                const auto* g = GroupFor(true, isTeam, false);
                if (!g || !g->Skeleton) continue;
                if (cam.DistTo(c.origin) * UNITS_TO_METERS > PE.SkeletonMaxDistance) continue;
                want.push_back(&c);
            }
            if (want.size() > MAX_SKELETONS)
            {
                std::partial_sort(want.begin(), want.begin() + MAX_SKELETONS, want.end(),
                    [&](const Candidate* a, const Candidate* b) { return cam.DistTo(a->origin) < cam.DistTo(b->origin); });
                want.resize(MAX_SKELETONS);
            }
            auto targets = want.empty() ? std::vector<SkelTarget>{} : ResolveSkeletons(h, want, skelDefs, loop, localTeam);
            for (auto& t : targets) t.misses = 0;
            std::lock_guard lk(skelMx);
            for (auto& old : skelTargets)
            {
                const bool present = std::any_of(targets.begin(), targets.end(),
                    [&](const SkelTarget& t) { return t.actor == old.actor; });
                if (!present && old.misses < 6) { ++old.misses; targets.push_back(std::move(old)); }
            }
            skelTargets.swap(targets);
        }
        else
        {
            std::lock_guard lk(skelMx);
            skelTargets.clear();
        }

        if (wantStructs && !sc.empty())
        {
            namespace IC = ASA::Offsets::APrimalStructureItemContainer;
            std::vector<uint8_t> needStatic(sc.size(), 0), needDyn(sc.size(), 0);
            bool anyA = false;
            for (size_t i = 0; i < sc.size(); ++i)
            {
                auto& s  = sc[i];
                auto& st = structState[s.actor];
                st.lastSeen = loop;
                needStatic[i] = !st.haveStatic || loop < st.mobileUntil || Due(s.actor, loop, STRUCT_STATIC_PASSES);
                needDyn[i]    = (s.sflags & ASA::ClassFilter::SF_Container) &&
                                (!st.haveDyn || Due(s.actor ^ 0x5A5A, loop, STRUCT_DYN_PASSES));
                if (needStatic[i])
                {
                    mem.AddScatterReadRequest(h, s.actor + ASA::Offsets::AActor::RootComponent, &s.root, sizeof(s.root));
                    mem.AddScatterReadRequest(h, s.actor + ASA::Offsets::AActor::TargetingTeam, &s.team, sizeof(s.team));
                    anyA = true;
                }
                if (needDyn[i])
                {
                    mem.AddScatterReadRequest(h, s.actor + IC::ActivationByte, &s.actByte, sizeof(s.actByte));
                    mem.AddScatterReadRequest(h, s.actor + IC::PowerByte, &s.powByte, sizeof(s.powByte));
                    mem.AddScatterReadRequest(h, s.actor + IC::CurrentItemCount, &s.items, sizeof(s.items));
                    mem.AddScatterReadRequest(h, s.actor + IC::MaxItemCount, &s.maxItems, sizeof(s.maxItems));
                    if (s.sflags & ASA::ClassFilter::SF_Turret)
                        mem.AddScatterReadRequest(h, s.actor + ASA::Offsets::APrimalStructureTurret::NumBullets, &s.ammo, sizeof(s.ammo));
                    anyA = true;
                }
            }
            if (anyA) mem.ExecuteReadScatter(h);

            bool anyB = false;
            for (size_t i = 0; i < sc.size(); ++i)
            {
                auto& s = sc[i];
                if (!needStatic[i] || !s.root) continue;
                mem.AddScatterReadRequest(h, s.root + ASA::Offsets::USceneComponent::BoundsOrigin, &s.origin, sizeof(s.origin));
                mem.AddScatterReadRequest(h, s.root + ASA::Offsets::USceneComponent::BoundsExtent, &s.extent, sizeof(s.extent));
                anyB = true;
            }
            if (anyB) mem.ExecuteReadScatter(h);

            for (size_t i = 0; i < sc.size(); ++i)
            {
                auto& s  = sc[i];
                auto& st = structState[s.actor];
                const bool boundsOk = s.root && SaneVec(s.origin, 2'000'000.0) &&
                    !(std::abs(s.origin.X) < 1.0 && std::abs(s.origin.Y) < 1.0);
                if (needStatic[i] && boundsOk)
                {
                    const double dx = s.origin.X - st.origin.X, dy = s.origin.Y - st.origin.Y, dz = s.origin.Z - st.origin.Z;
                    if (st.haveStatic && dx * dx + dy * dy + dz * dz > 1.0)
                        st.mobileUntil = loop + STRUCT_MOBILE_PASSES;
                    st.root = s.root; st.team = s.team; st.origin = s.origin; st.extent = s.extent;
                    st.haveStatic = true;
                }
                if (needDyn[i])
                {
                    st.actByte = s.actByte; st.powByte = s.powByte;
                    st.items = s.items; st.maxItems = s.maxItems; st.ammo = s.ammo;
                    st.haveDyn = true;
                }
                s.root   = st.haveStatic ? st.root : 0;
                s.team   = st.team;
                s.origin = st.origin;
                s.extent = st.extent;
                s.actByte = st.actByte; s.powByte = st.powByte;
                s.items = st.items; s.maxItems = st.maxItems; s.ammo = st.ammo;
            }
            if (loop % 200 == 0)
                std::erase_if(structState, [&](const auto& kv) { return loop - kv.second.lastSeen > 100; });
        }

        mem.CloseScatterHandle(h);

        if (loop % 200 == 0)
        {
            std::erase_if(names, [&](const auto& kv) { return loop - kv.second.stamp > 10 * NAME_REFRESH_LOOPS; });
            std::erase_if(gearMap, [&](const auto& kv) { return loop - kv.second.stamp > 100; });
        }

        const uint64_t localPC_ = localPC.Address;
        const uint64_t psPawn   = mounted ? ownHuman : localPawnAddr;
        const uint64_t localPS  = psPawn
            ? mem.Read<uint64_t>(psPawn + ASA::Offsets::APawn::PlayerState) : 0;
        std::unordered_set<uint64_t> alivePS;
        if (localPS) alivePS.insert(localPS);
        for (const auto& c : cands)
            if (c.kind == ASA::ClassFilter::Kind::Player && !c.isLocal && c.ps &&
                SaneHp(c.cur[0], c.max[0]) && c.cur[0] > 0.f && !(c.deadBits & 1))
                alivePS.insert(c.ps);
        std::unordered_set<uint64_t> dropped;
        const bool logPass = loop % 40 == 0;
        if (logPass)
            EspDiag(std::format("--- loop {} localPawn=0x{:X} localPC=0x{:X} localPS=0x{:X} players={}",
                loop, localPawnAddr, localPC_, localPS,
                std::count_if(cands.begin(), cands.end(), [](const Candidate& c) { return c.kind == ASA::ClassFilter::Kind::Player; })));

        building.clear();
        building.reserve(cands.size());
        std::unordered_map<uint64_t, size_t> seenDinos, seenPlayers;
        uint32_t dinoTwins = 0, playerTwins = 0, invalidDrops = 0;
        std::unordered_set<uint64_t> invalidNow;
        std::unordered_set<uint64_t> readFailed;
        for (const auto& c : cands)
        {
            if (c.objIndex && c.itemObj &&
                (c.itemObj != c.actor || (c.itemFlags & ASA::Offsets::FUObjectItem::DeadFlags)))
            {
                invalidNow.insert(c.actor);
                dropped.insert(c.actor);
                ++invalidDrops;
                if (logPass && invalidDrops <= 10)
                    EspDiag(std::format("  invalid actor=0x{:X} idx={} itemObj=0x{:X} flags=0x{:08X}",
                        c.actor, c.objIndex, c.itemObj, c.itemFlags));
                continue;
            }
            if (!c.root || !SaneVec(c.origin, 2'000'000.0) || !SaneVec(c.extent, 20'000.0) ||
                (std::abs(c.origin.X) < 1.0 && std::abs(c.origin.Y) < 1.0))
            {
                readFailed.insert(c.actor);
                continue;
            }

            const float distMeters = cam.DistTo(c.origin) * UNITS_TO_METERS;
            if (distMeters > maxDist) continue;

            const bool hpOk = SaneHp(c.cur[0], c.max[0]);
            const bool isPlayerCand = c.kind == ASA::ClassFilter::Kind::Player;
            const bool isDeadCand   = hpOk ? (c.cur[0] <= 0.f || (c.deadBits & 1)) : false;

            if (isPlayerCand && !c.isLocal)
            {
                auto [it, inserted] = staleTrack.try_emplace(c.actor,
                    StaleInfo{ c.origin, loop, loop });
                auto& st = it->second;
                st.lastSeenLoop = loop;
                if (!isDeadCand || inserted)
                {
                    st.origin = c.origin;
                    st.lastMoveLoop = loop;
                }
                else
                {
                    const double dx = c.origin.X - st.origin.X;
                    const double dy = c.origin.Y - st.origin.Y;
                    const double dz = c.origin.Z - st.origin.Z;
                    if ((dx * dx + dy * dy + dz * dz) > 25.0)
                    {
                        st.origin = c.origin;
                        st.lastMoveLoop = loop;
                    }
                }
                const uint32_t frozen = loop - st.lastMoveLoop;

                const char* why = nullptr;
                if (localPC_ && c.ctrl == localPC_)
                    why = "own-pawn(controller)";
                else if (!isDeadCand && localPS && c.ps == localPS)
                    why = "own-pawn(playerstate)";
                else if (isDeadCand && c.ps && alivePS.count(c.ps))
                    why = "dead-dup(playerstate)";
                else if (isDeadCand && frozen >= STALE_DEAD_LOOPS)
                    why = "dead-frozen";

                if (logPass && (why || isDeadCand))
                    EspDiag(std::format("  actor=0x{:X} {} hp={:.0f}/{:.0f} hpOk={} deadBits=0x{:02X} ps=0x{:X} ctrl=0x{:X} "
                                        "org=({:.0f},{:.0f},{:.0f}) frozen={}",
                        c.actor, why ? why : "KEEP", c.cur[0], c.max[0], hpOk ? 1 : 0, c.deadBits,
                        c.ps, c.ctrl, c.origin.X, c.origin.Y, c.origin.Z, frozen));
                if (why)
                {
                    dropped.insert(c.actor);
                    continue;
                }
            }

            ESPCached e{};
            e.worldLoc   = { (float)c.origin.X, (float)c.origin.Y, (float)c.origin.Z };
            e.extent     = { (float)c.extent.X, (float)c.extent.Y, (float)c.extent.Z };
            e.hp         = c.cur[0];
            e.maxHp      = c.max[0];
            e.torpor     = c.cur[2];
            e.maxTorpor  = c.max[2];
            e.distMeters = distMeters;
            e.team       = c.team;
            e.isPlayer   = c.kind == ASA::ClassFilter::Kind::Player;
            e.isTeam     = localTeam != 0 && c.team == localTeam;
            e.isDead     = hpOk ? (c.cur[0] <= 0.f || (c.deadBits & 1)) : false;
            e.hpOk       = hpOk;
            if (c.kind == ASA::ClassFilter::Kind::Dino)
            {
                e.sex     = (c.femaleBits & ASA::Offsets::APrimalDinoCharacter::bIsFemaleMask) ? 2 : 1;
                e.isBaby  = (c.babyBits & ASA::Offsets::APrimalDinoCharacter::bIsBabyMask) != 0;
                e.babyAge = std::isfinite(c.babyAge) ? std::clamp(c.babyAge, 0.f, 1.f) : 0.f;
            }
            const int lvl = c.baseLevel + c.extraLevel;
            e.level      = (lvl > 0 && lvl < 100000) ? lvl : 0;
            if (auto it = names.find(c.actor); it != names.end())
            {
                e.species = it->second.species;
                e.custom  = it->second.custom;
                e.tribe   = it->second.tribe;
            }
            if (c.kind == ASA::ClassFilter::Kind::Dino && c.aggression >= 0 && c.aggression < 16)
                e.aggression = (uint8_t)c.aggression;
            if (wantGear && e.isPlayer)
                if (auto gt = gearMap.find(c.actor); gt != gearMap.end())
                {
                    e.gear = gt->second.gear;
                    e.held = gt->second.held;
                    e.ammo = gt->second.ammo;
                }
            e.isWild  = IsWildDino(c);
            e.isAlpha = !e.isPlayer && e.species.find("Alpha") != std::string::npos;
            e.actor    = c.actor;
            e.root     = c.root;
            e.isLocal  = c.isLocal;
            e.created  = std::isfinite(c.created) ? c.created : 0.0;
            e.stasised = (c.stasisByte & ASA::Offsets::UPrimalActor::bStasised) != 0;

            std::unordered_map<uint64_t, size_t>* seen = nullptr;
            if (c.kind == ASA::ClassFilter::Kind::Dino && c.dinoID)
            {
                e.key = c.dinoID; seen = &seenDinos;
            }
            else if (isPlayerCand && !c.isLocal && c.ps && !e.isDead)
            {
                e.key = c.ps; seen = &seenPlayers;
            }

            if (seen)
            {
                if (auto it = seen->find(e.key); it != seen->end())
                {
                    auto& prev = building[it->second];
                    const bool prefThis = TwinBetter(e.stasised, e.created, e.distMeters,
                                                     prev.stasised, prev.created, prev.distMeters);
                    const uint64_t killed = prefThis ? prev.actor : e.actor;
                    if (logPass)
                        EspDiag(std::format("  twin {} key=0x{:X} kept=0x{:X} dropped=0x{:X} "
                                            "this(st={} t={:.1f} {:.0f}m) prev(st={} t={:.1f} {:.0f}m) sp=\"{}\"",
                            seen == &seenDinos ? "dino" : "player", e.key,
                            prefThis ? e.actor : prev.actor, killed,
                            (int)e.stasised, e.created, e.distMeters,
                            (int)prev.stasised, prev.created, prev.distMeters,
                            e.species.empty() ? prev.species : e.species));
                    dropped.insert(killed);
                    if (prefThis) prev = std::move(e);
                    (seen == &seenDinos ? dinoTwins : playerTwins)++;
                    continue;
                }
                seen->emplace(e.key, building.size());
            }
            building.push_back(std::move(e));
        }
        if (logPass && (dinoTwins || playerTwins || invalidDrops))
            EspDiag(std::format("  twins: dino={} player={}  invalid={}", dinoTwins, playerTwins, invalidDrops));

        structBuilding.clear();
        if (wantStructs)
        {
            auto okExtent = [](double v) { v = std::abs(v); return v <= 5000.0; };
            auto isNotWorldObject = [](const std::string& n) -> bool {
                if (n.empty()) return false;
                static constexpr const char* bad[] = {
                    "Controller", "HUD", "GameState", "GameMode", "GameInstance",
                    "Manager", "Subsystem", "PlayerState", "AIController",
                    "CameraManager", "AnimInstance", "Component", "StatusComponent",
                    "ToolTipWidget", "Widget", "Settings", "DB", "Entry",
                    "Emitter", "PrimalBuff", "PointNote",
                };
                for (auto s : bad) if (n.find(s) != std::string::npos) return true;
                return false;
            };
            const auto& types = config.StructureTypes.Types;
            int kept = 0, dropRoot = 0, dropSane = 0, dropExt = 0, dropDist = 0, dropType = 0, dropKind = 0;
            std::array<int, StructTypes::Count> typeCount{};
            structBuilding.reserve(sc.size());
            std::unordered_map<uint64_t, int> unresolvedCount;
            for (const auto& s : sc)
            {
                if (!s.root) { ++dropRoot; continue; }
                if (!SaneVec(s.origin, 2'000'000.0) || !SaneVec(s.extent, 50'000.0)) { ++dropSane; continue; }
                if (std::abs(s.origin.X) < 1.0 && std::abs(s.origin.Y) < 1.0) { ++dropSane; continue; }
                if (!(okExtent(s.extent.X) && okExtent(s.extent.Y) && okExtent(s.extent.Z)))
                    { ++dropExt; continue; }
                const float distMeters = cam.DistTo(s.origin) * UNITS_TO_METERS;
                if (distMeters > structMaxDist) { ++dropDist; continue; }

                const uint64_t ciKey = s.cls | (s.team != 0 ? 1ull : 0ull);
                ClassInfo ciTmp;
                const ClassInfo* ci = nullptr;
                if (auto it = classInfo.find(ciKey); it != classInfo.end())
                    ci = &it->second;
                else
                {
                    ciTmp.name     = ASA::UClassResolver::Lookup(s.cls);
                    ciTmp.notWorld = isNotWorldObject(ciTmp.name);
                    ciTmp.type     = StructTypes::Classify(ciTmp.name,
                        (s.sflags & ASA::ClassFilter::SF_Container) != 0,
                        (s.sflags & ASA::ClassFilter::SF_Turret) != 0, s.team != 0);
                    ci = ASA::UClassResolver::Ready() ? &classInfo.emplace(ciKey, std::move(ciTmp)).first->second : &ciTmp;
                }
                if (ci->notWorld) { ++dropKind; continue; }
                if (ci->name.empty()) ++unresolvedCount[s.cls];
                const int type = ci->type;
                const bool contCat = StructTypes::IsStructureCategory(StructTypes::Defs[type].cat);
                const bool master  = contCat ? config.ContainerESP.Enabled : config.WorldESP.Enabled;
                if (!master || !types[type].Enabled) { ++dropType; continue; }
                if (distMeters > (contCat ? config.ContainerESP.MaxDistance : config.WorldESP.MaxDistance))
                    { ++dropDist; continue; }

                StructCached e{};
                e.type       = type;
                e.worldLoc   = { (float)s.origin.X, (float)s.origin.Y, (float)s.origin.Z };
                e.distMeters = distMeters;
                e.team       = s.team;
                e.isTeam     = localTeam != 0 && s.team == localTeam;
                e.className  = ci->name;
                if (s.sflags & ASA::ClassFilter::SF_Container)
                {
                    namespace IC = ASA::Offsets::APrimalStructureItemContainer;
                    e.isContainer = true;
                    e.isTurret    = (s.sflags & ASA::ClassFilter::SF_Turret) != 0;
                    e.canToggle   = (s.actByte & IC::bCanToggleActivationMask) != 0;
                    e.activated   = (s.actByte & IC::bContainerActivatedMask) != 0;
                    e.needsPower  = (s.powByte & IC::bActiveRequiresPowerMask) != 0;
                    e.powered     = (s.powByte & IC::bIsPoweredMask) != 0;
                    const bool countsOk = s.maxItems > 0 && s.maxItems < 100000 && s.items >= 0 && s.items <= s.maxItems;
                    e.items       = countsOk ? s.items : 0;
                    e.maxItems    = countsOk ? s.maxItems : 0;
                    e.ammo        = (s.ammo >= 0 && s.ammo < 1'000'000) ? s.ammo : 0;
                }
                ++typeCount[type];
                structBuilding.push_back(std::move(e));
                ++kept;
            }
            if (loop % 40 == 0)
            {
                LOG_INFO("ESP structs: scanned={} kept={} dropRoot={} dropSane={} dropExt={} dropType={} dropDist={} dropKind={} maxDist={:.0f}m",
                    (int)sc.size(), kept, dropRoot, dropSane, dropExt, dropType, dropDist, dropKind, structMaxDist);
                std::string types;
                for (int t = 0; t < StructTypes::Count; ++t)
                    if (typeCount[t]) types += std::string(" ") + StructTypes::Defs[t].key + "=" + std::to_string(typeCount[t]);
                LOG_INFO("ESP struct types kept:{}", types.empty() ? " (none)" : types);
                if (!unresolvedCount.empty())
                {
                    std::vector<std::pair<uint64_t, int>> ranked(unresolvedCount.begin(), unresolvedCount.end());
                    std::sort(ranked.begin(), ranked.end(), [](auto& a, auto& b){ return a.second > b.second; });
                    int cap = std::min<int>(10, (int)ranked.size());
                    for (int i = 0; i < cap; ++i)
                        LOG_INFO("ESP unresolved[{}]: cls=0x{:X} count={}", i, ranked[i].first, ranked[i].second);
                }
            }
        }

        uint32_t carriedNow = 0, carryBlocked = 0;
        {
            for (uint64_t a : dropped) recentDrop[a] = loop;
            auto recentlyDropped = [&](uint64_t a) {
                auto it = recentDrop.find(a);
                return it != recentDrop.end() && loop - it->second < RECENT_DROP_PASSES;
            };
            std::unordered_set<uint64_t> fresh;
            std::unordered_set<uint64_t> keys;
            auto keyOf = [](const ESPCached& e) { return e.key ? (e.key ^ (e.isPlayer ? 0x8000000000000000ull : 0)) : 0; };
            for (const auto& e : building)
            {
                fresh.insert(e.actor); charMisses.erase(e.actor);
                if (const uint64_t k = keyOf(e)) keys.insert(k);
            }
            for (uint64_t a : dropped) charMisses.erase(a);
            std::unordered_set<uint64_t> carriedSet;
            for (const auto& old : *lastChars)
            {
                if (!old.actor || fresh.count(old.actor)) continue;
                if (!readFailed.count(old.actor)) continue;
                const uint64_t k = keyOf(old);
                if (dropped.count(old.actor) || invalidNow.count(old.actor) ||
                    recentlyDropped(old.actor) || (k && keys.count(k)))
                {
                    ++carryBlocked;
                    continue;
                }
                int& m = charMisses[old.actor];
                if (m >= CHAR_KEEP_PASSES) continue;
                ++m;
                ESPCached kept = old;
                kept.carried = (uint8_t)m;
                if (k) keys.insert(k);
                carriedSet.insert(old.actor);
                building.push_back(std::move(kept));
                ++carriedNow;
            }
            std::erase_if(charMisses, [&](const auto& kv) { return !carriedSet.count(kv.first); });
            if (loop % 200 == 0)
                std::erase_if(recentDrop, [&](const auto& kv) { return loop - kv.second > 4 * RECENT_DROP_PASSES; });
        }
        {
            std::lock_guard lk(g_statsMx);
            g_stats.loop = loop;
            g_stats.cands = (uint32_t)cands.size();
            g_stats.published = (uint32_t)building.size();
            g_stats.invalid = invalidDrops;
            g_stats.dinoTwins = dinoTwins;
            g_stats.playerTwins = playerTwins;
            g_stats.carried = carriedNow;
            g_stats.carryBlocked = carryBlocked;
            g_stats.localPawn = localPawnAddr;
            g_stats.ownHuman = ownHuman;
            g_stats.mounted = mounted;
            g_stats.objArrayOk = objOk;
        }

        if (loop % 200 == 0 && !staleTrack.empty())
        {
            std::erase_if(staleTrack, [&](const auto& kv) {
                return loop - kv.second.lastSeenLoop > 200;
            });
        }

        std::sort(building.begin(), building.end(),
            [](const ESPCached& a, const ESPCached& b) { return a.distMeters < b.distMeters; });
        std::sort(structBuilding.begin(), structBuilding.end(),
            [](const StructCached& a, const StructCached& b) { return a.distMeters < b.distMeters; });
        {
            std::vector<PosTarget> pt;
            for (const auto& e : building)
            {
                if (pt.size() >= FAST_POS_MAX) break;
                if (!e.isLocal && e.root) pt.push_back({ e.actor, e.root });
            }
            std::lock_guard lk(skelMx);
            posTargets.swap(pt);
        }
        lastChars = std::make_shared<const std::vector<ESPCached>>(std::move(building));
        auto structsPub = std::make_shared<const std::vector<StructCached>>(std::move(structBuilding));
        building.clear();
        structBuilding.clear();
        {
            std::lock_guard lk(cacheMx);
            cache = lastChars;
            structCache = std::move(structsPub);
        }
    }
    LOG_INFO("ESP worker thread stopped");
}

namespace
{
    std::string PrettyClass(const std::string& n)
    {
        if (n.empty()) return "Structure";
        std::string t = n;
        if (t.size() > 2 && t.compare(t.size() - 2, 2, "_C") == 0)
            t.erase(t.size() - 2);
        for (size_t pos = 0; (pos = t.find("BP", pos)) != std::string::npos; )
        {
            const bool atStart = pos == 0, atEnd = pos + 2 == t.size();
            const bool okLeft  = atStart || t[pos - 1] == '_';
            const bool okRight = atEnd || t[pos + 2] == '_';
            if (okLeft && okRight)
            {
                size_t len = 2;
                if (!atEnd && t[pos + 2] == '_') ++len;
                else if (!atStart && t[pos - 1] == '_') { --pos; ++len; }
                t.erase(pos, len);
            }
            else ++pos;
        }
        static constexpr const char* prefs[] = {
            "PrimalStructureItemContainer", "PrimalStructure",
            "DroppedItem", "PrimalDinoCharacter", "PrimalItem",
            "PrimalPawn", "PrimalCharacter", "PrimalDino",
            "StructureTurretBase", "Structure",
            "Primal", "Shooter",
        };
        for (auto p : prefs)
        {
            const size_t L = std::char_traits<char>::length(p);
            if (t.size() >= L && t.compare(0, L, p) == 0) t.erase(0, L);
        }
        while (!t.empty() && t.front() == '_') t.erase(0, 1);
        while (!t.empty() && t.back() == '_') t.pop_back();
        if (t.empty())
        {
            if (n == "PrimalDinoCharacter") return "Dino";
            if (n == "PrimalCharacter")     return "Char";
            if (n == "DroppedItem")         return "Drop";
            if (n == "PrimalStructure")     return "Structure";
            return n;
        }
        return t;
    }

    bool IsGenericType(int t)
    {
        using namespace StructTypes;
        return t == OtherTurret || t == OtherContainer || t == OtherStructure || t == OtherWorld;
    }

    void DrawStructs(ImDrawList* dl, const std::vector<StructCached>& snap, float screenW, float screenH)
    {
        const auto& C = config.ContainerESP;
        const auto& W = config.WorldESP;
        const auto& T = config.StructureTypes;

        for (const auto& s : std::views::reverse(snap))
        {
            if (s.type < 0 || s.type >= StructTypes::Count) continue;
            const auto& def = StructTypes::Defs[s.type];
            const auto& set = T.Types[s.type];
            if (!set.Enabled) continue;

            const bool cont = StructTypes::IsStructureCategory(def.cat);
            if (cont ? !C.Enabled : !W.Enabled) continue;
            if (s.distMeters > (cont ? C.MaxDistance : W.MaxDistance)) continue;
            if (cont && s.team != 0 && (s.isTeam ? !C.ShowTeam : !C.ShowEnemy)) continue;

            const bool unpowered = s.needsPower && !s.powered;
            if (s.isContainer && cont)
            {
                if (C.HideEmpty && !s.isTurret && s.maxItems > 0 && s.items == 0) continue;
                if (C.HideUnpowered && unpowered) continue;
            }

            ASA::FVector p{ (double)s.worldLoc.x, (double)s.worldLoc.y, (double)s.worldLoc.z };
            Vector2 pt; if (!sdk.WorldToScreen(p, pt)) continue;
            if (pt.x < 0 || pt.x > screenW || pt.y < 0 || pt.y > screenH) continue;

            const char* shortName =
                s.type == StructTypes::AutoTurret  ? "AT" :
                s.type == StructTypes::HeavyTurret ? "HT" :
                s.type == StructTypes::TekTurret   ? "TT" : nullptr;
            const std::string name = shortName ? std::string(shortName)
                : (T.LabelStyle == 1 && !IsGenericType(s.type)) ? std::string(def.label) : PrettyClass(s.className);

            char buf[192];
            int len = std::snprintf(buf, sizeof(buf), "%s", name.c_str());
            auto append = [&](const char* fmt, auto... args) {
                if (len >= 0 && len < (int)sizeof(buf))
                    len += std::snprintf(buf + len, sizeof(buf) - len, fmt, args...);
            };
            if (s.isTurret && C.ShowAmmo)
                append(" Ammo %d", s.ammo);
            else if (s.isContainer && !s.isTurret && s.maxItems > 0 && C.ShowItemCount)
                append(" %d/%d", s.items, s.maxItems);
            if (C.ShowState)
            {
                if (s.canToggle) append(s.activated ? " ON" : " OFF");
                if (unpowered)   append(" NoPower");
            }
            if (cont ? C.ShowDistance : W.ShowDistance)
                append(" [%.0fm]", s.distMeters);

            const ImVec4& col = (cont && C.TeamColorOverride && s.isTeam) ? C.TeamColor : set.Color;
            const bool inactive = unpowered || (s.canToggle && !s.activated);
            const float tw = TextSz(buf).x, lh = LineH();
            LabelRect r{ pt.x - tw * 0.5f, pt.y - lh * 0.5f, pt.x + tw * 0.5f, pt.y + lh * 0.5f };
            ShadowText(dl, ImVec2(r.x0, r.y0), ImColFromVec4(col, inactive ? 0.55f : 1.0f), buf);
        }
    }

    bool ProjectWith(const SkelCamera& cam, const Vector3& w, Vector2& out)
    {
        constexpr double DEG = 3.14159265358979 / 180.0;
        const double sp = std::sin(cam.rot[0] * DEG), cp = std::cos(cam.rot[0] * DEG);
        const double sy = std::sin(cam.rot[1] * DEG), cy = std::cos(cam.rot[1] * DEG);
        const double sr = std::sin(cam.rot[2] * DEG), cr = std::cos(cam.rot[2] * DEG);
        const double fwd[3]   = { cp * cy, cp * sy, sp };
        const double right[3] = { cy * sp * sr - sy * cr, sy * sp * sr + cy * cr, -cp * sr };
        const double up[3]    = { -(cy * sp * cr + sy * sr), -(sy * sp * cr - cy * sr), cp * cr };
        const double d[3] = { w.x - cam.loc[0], w.y - cam.loc[1], w.z - cam.loc[2] };
        const double x = d[0] * right[0] + d[1] * right[1] + d[2] * right[2];
        const double y = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
        const double z = d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2];
        if (z < 1.0) return false;
        const double focal = (Screen.x * 0.5) / std::tan(cam.fov * 0.5 * DEG);
        out.x = (float)(Screen.x * 0.5 + (x / z) * focal);
        out.y = (float)(Screen.y * 0.5 - (y / z) * focal);
        return true;
    }

    void DrawSkeleton(ImDrawList* dl, const SkelSegments& bones, const SkelCamera& cam, ImU32 col)
    {
        for (const auto& [a, b] : bones)
        {
            Vector2 sa, sb;
            const bool ok = cam.ok
                ? (ProjectWith(cam, a, sa) && ProjectWith(cam, b, sb))
                : (sdk.WorldToScreen(ASA::FVector{ a.x, a.y, a.z }, sa) && sdk.WorldToScreen(ASA::FVector{ b.x, b.y, b.z }, sb));
            if (!ok) continue;
            dl->AddLine(ImVec2(sa.x, sa.y), ImVec2(sb.x, sb.y), IM_COL32(0, 0, 0, 150), 3.0f);
            dl->AddLine(ImVec2(sa.x, sa.y), ImVec2(sb.x, sb.y), col, 1.5f);
        }
    }

    void DrawSkeletons(ImDrawList* dl, const SkelFrame& frame)
    {
        for (const auto& [actor, e] : frame.skels)
        {
            if (e.isLocal) continue;
            const auto* g = GroupFor(true, e.isTeam, false);
            if (g && g->Skeleton) DrawSkeleton(dl, e.segs, frame.cam, ImColFromVec4(g->SkeletonColor));
        }
    }

    ImU32 LerpCol(const ImVec4& lo, const ImVec4& hi, float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return ImColFromVec4({ lo.x + (hi.x - lo.x) * t, lo.y + (hi.y - lo.y) * t, lo.z + (hi.z - lo.z) * t, 1.f });
    }

    struct TextSeg  { std::string text; ImU32 col; };
    struct TextLine { std::vector<TextSeg> segs; float size; };

    float LineWidth(const TextLine& l)
    {
        float w = 0.f;
        for (const auto& s : l.segs) w += g_font->CalcTextSizeA(l.size, FLT_MAX, 0.f, s.text.c_str()).x;
        return w;
    }

    void DrawLine(ImDrawList* dl, const TextLine& l, float cx, float y)
    {
        float x = cx - LineWidth(l) * 0.5f;
        for (const auto& s : l.segs)
        {
            ShadowTextSz(dl, ImVec2(x, y), s.col, s.text, l.size);
            x += g_font->CalcTextSizeA(l.size, FLT_MAX, 0.f, s.text.c_str()).x;
        }
    }

    struct StackOpts
    {
        bool  anchorTop  = false;
        bool  barsFirst  = false;
        float barWidth   = 0.f;
        const std::vector<GearPiece>* gear  = nullptr;
        const std::vector<TextLine>*  after = nullptr;
    };

    struct GearMetrics { float icon, gap, durSize, w, h; };

    GearMetrics MeasureGear(const std::vector<GearPiece>* gear)
    {
        GearMetrics m{};
        m.icon    = std::round(std::max(18.f, g_fontSize * 1.7f));
        m.gap     = 3.f;
        m.durSize = std::max(9.f, g_fontSize * 0.72f);
        if (!gear || gear->empty()) return m;
        const float n = (float)gear->size();
        m.w = n * m.icon + (n - 1.f) * m.gap;
        m.h = m.icon + m.durSize + 2.f;
        return m;
    }

    void DrawGearRow(ImDrawList* dl, const std::vector<GearPiece>& gear, const GearMetrics& m, float cx, float y)
    {
        float x = cx - m.w * 0.5f;
        for (const auto& g : gear)
        {
            const ImVec2 p0(x, y), p1(x + m.icon, y + m.icon);
            dl->AddRectFilled(ImVec2(p0.x - 1, p0.y - 1), ImVec2(p1.x + 1, p1.y + 1), IM_COL32(20, 20, 16, 200), 3.f);
            dl->AddRectFilled(p0, p1, IM_COL32(92, 92, 64, 215), 2.f);
            ImTextureID tex = GearIcons::Texture(g.icon);
            if (tex)
                dl->AddImage(tex, ImVec2(p0.x + 2, p0.y + 1), ImVec2(p1.x - 2, p1.y - 4));
            else
            {
                const char* letter = GearIcons::SlotLetter(g.slot);
                const ImVec2 ts = g_font->CalcTextSizeA(m.icon * 0.6f, FLT_MAX, 0.f, letter);
                ShadowTextSz(dl, ImVec2(x + (m.icon - ts.x) * 0.5f, y + (m.icon - ts.y) * 0.5f),
                             IM_COL32(200, 200, 200, 255), letter, m.icon * 0.6f);
            }
            {
                const float frac = g.maxDurability > 0 ? std::clamp((float)g.durability / g.maxDurability, 0.f, 1.f)
                                                       : (g.durability > 0 ? 1.f : 0.f);
                const float bx0 = p0.x + 2.f, bx1 = p1.x - 2.f, by0 = p1.y - 3.f, by1 = p1.y - 1.f;
                dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by1), IM_COL32(30, 30, 20, 220));
                if (frac > 0.f)
                    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + (bx1 - bx0) * frac, by1), IM_COL32(235, 225, 70, 255));
            }
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d", g.durability);
            const ImVec2 ds = g_font->CalcTextSizeA(m.durSize, FLT_MAX, 0.f, buf);
            const ImU32 dc = g.durability <= 0 ? IM_COL32(255, 70, 70, 255) : IM_COL32(235, 235, 235, 255);
            ShadowTextSz(dl, ImVec2(x + (m.icon - ds.x) * 0.5f, y + m.icon + 1.f), dc, buf, m.durSize);
            x += m.icon + m.gap;
        }
    }

    void DrawStacked(ImDrawList* dl, float cx, float anchorY,
                     const TextLine& head, float hpPct, ImU32 hpCol, float torPct, ImU32 torCol,
                     const std::vector<TextLine>& sub, const StackOpts& o = {})
    {
        constexpr float BAR_H = 2.f, GAP = 2.f;
        const float headW = head.segs.empty() ? 0.f : LineWidth(head);
        const int   bars  = (hpPct >= 0.f) + (torPct > 0.f);
        const float barW  = o.barWidth > 0.f ? std::max(o.barWidth, 30.f) : std::max(headW, 40.f);
        float W = barW, H = head.segs.empty() ? 0.f : head.size + 1.f;
        H += bars * (BAR_H + GAP + 1.f);
        for (const auto& l : sub) { W = std::max(W, LineWidth(l)); H += l.size; }
        const GearMetrics gm = MeasureGear(o.gear);
        if (gm.h > 0.f) { W = std::max(W, gm.w); H += gm.h + 2.f; }
        if (o.after) for (const auto& l : *o.after) { W = std::max(W, LineWidth(l)); H += l.size; }
        if (H <= 0.f) return;

        const LabelRect r = o.anchorTop ? LabelRect{ cx - W * 0.5f, anchorY, cx + W * 0.5f, anchorY + H }
                                        : LabelRect{ cx - W * 0.5f, anchorY - H, cx + W * 0.5f, anchorY };

        float y = r.y0 + (o.barsFirst ? 1.f : 0.f);
        auto headLine = [&] { if (!head.segs.empty()) { DrawLine(dl, head, cx, y); y += head.size + 1.f; } };
        if (!o.barsFirst) headLine();
        auto bar = [&](float pct, ImU32 col) {
            const float x0 = cx - barW * 0.5f, x1 = cx + barW * 0.5f;
            dl->AddRectFilled(ImVec2(x0 - 1, y - 1), ImVec2(x1 + 1, y + BAR_H + 1), IM_COL32(0, 0, 0, 190));
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + BAR_H), IM_COL32(170, 225, 240, 200));
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + (x1 - x0) * std::clamp(pct, 0.f, 1.f), y + BAR_H), col);
            y += BAR_H + GAP + 1.f;
        };
        if (hpPct >= 0.f) bar(hpPct, hpCol);
        if (torPct > 0.f) bar(torPct, torCol);
        if (o.barsFirst) headLine();
        for (const auto& l : sub) { DrawLine(dl, l, cx, y); y += l.size; }
        if (o.after) for (const auto& l : *o.after) { DrawLine(dl, l, cx, y); y += l.size; }
        if (gm.h > 0.f) { y += 2.f; DrawGearRow(dl, *o.gear, gm, cx, y); y += gm.h; }
    }

    const char* AggressionName(uint8_t a)
    {
        switch (a)
        {
        case 0: return "Passive";
        case 1: return "Neutral";
        case 2: return "Aggressive";
        case 3: return "Attack Your Target";
        case 4: return "Passive Flee";
        default: return nullptr;
        }
    }

    struct BoxMemo { float l, r, t, b; double time; };
    std::unordered_map<uint64_t, BoxMemo> g_boxMemo;

    bool SkeletonBox(const SkelEntry& e, const SkelCamera& cam, ScreenBox& out)
    {
        float x0 = FLT_MAX, y0 = FLT_MAX, x1 = -FLT_MAX, y1 = -FLT_MAX;
        int n = 0;
        auto add = [&](const Vector3& w) {
            Vector2 sp;
            const bool ok = cam.ok ? ProjectWith(cam, w, sp) : sdk.WorldToScreen(ASA::FVector{ w.x, w.y, w.z }, sp);
            if (!ok) return;
            x0 = std::min(x0, sp.x); x1 = std::max(x1, sp.x);
            y0 = std::min(y0, sp.y); y1 = std::max(y1, sp.y);
            ++n;
        };
        for (const auto& [a, b] : e.segs) { add(a); add(b); }
        if (n < 4) return false;
        const float h = y1 - y0;
        if (h < 4.f) return false;
        const float padTop = h * 0.10f, padBot = h * 0.03f, padSide = std::max(2.f, h * 0.06f);
        out = { x0 - padSide, x1 + padSide, y0 - padTop, y1 + padBot, true };
        return true;
    }

    void DrawChars(ImDrawList* dl, const std::vector<ESPCached>& snap, float screenW, float screenH, const SkelFrame* skel)
    {
        const auto& P = config.PlayerESP;
        const auto& D = config.DinoESP;

        static std::string lastFilter;
        static std::vector<std::string> tokens;
        if (lastFilter != D.NameFilter) { lastFilter = D.NameFilter; tokens = ParseFilter(D.NameFilter); }

        const SkelCamera* cam = (skel && skel->cam.ok) ? &skel->cam : nullptr;
        auto proj = [cam](const ASA::FVector& w, Vector2& out) {
            return cam ? ProjectWith(*cam, Vector3{ (float)w.X, (float)w.Y, (float)w.Z }, out)
                       : sdk.WorldToScreen(w, out);
        };


        const bool hasSexGlyphs = g_font->IsGlyphInFont(0x2640) && g_font->IsGlyphInFont(0x2642);

        if (g_boxMemo.size() > 256)
        {
            const double now = ImGui::GetTime();
            std::erase_if(g_boxMemo, [&](const auto& kv) { return now - kv.second.time > 5.0; });
        }

        for (const auto& c : std::views::reverse(snap))
        {
            if (c.isLocal) continue;
            const Structs::ESPGroup* g = GroupFor(c.isPlayer, c.isTeam, c.isWild);
            if (!g) continue;
            if (c.distMeters > (c.isPlayer ? P.MaxDistance : D.MaxDistance)) continue;
            if (c.isDead && !(c.isPlayer ? P.ShowCorpses : D.ShowCorpses)) continue;
            if (c.isWild)
            {
                if (D.AlphaOnly && !c.isAlpha) continue;
                if (!tokens.empty() && !MatchesFilter(c, tokens)) continue;
                if (D.EnableLevelFilter && c.level > 0 && (c.level < D.MinLevel || c.level > D.MaxLevel)) continue;
            }

            Vector3 loc = c.worldLoc;
            float   distM = c.distMeters;
            if (skel)
                if (auto pit = skel->pos.find(c.actor); pit != skel->pos.end())
                {
                    loc = pit->second;
                    if (cam)
                    {
                        const double dx = loc.x - cam->loc[0], dy = loc.y - cam->loc[1], dz = loc.z - cam->loc[2];
                        distM = (float)std::sqrt(dx * dx + dy * dy + dz * dz) * UNITS_TO_METERS;
                    }
                }

            ScreenBox box = MakeBox(loc, c.extent, proj);
            if (c.isPlayer && skel)
            {
                const double now = ImGui::GetTime();
                const float bw = box.right - box.left, bh = box.bottom - box.top;
                ScreenBox sb;
                auto it = skel->skels.find(c.actor);
                if (it != skel->skels.end() && SkeletonBox(it->second, skel->cam, sb))
                {
                    if (box.valid && bw > 1.f && bh > 1.f)
                        g_boxMemo[c.actor] = { (sb.left - box.left) / bw, (sb.right - box.left) / bw,
                                               (sb.top - box.top) / bh, (sb.bottom - box.top) / bh, now };
                    box = sb;
                }
                else if (auto m = g_boxMemo.find(c.actor); m != g_boxMemo.end() && box.valid && now - m->second.time < 1.5)
                {
                    const BoxMemo& r = m->second;
                    box = { box.left + r.l * bw, box.left + r.r * bw, box.top + r.t * bh, box.top + r.b * bh, true };
                }
            }
            if (!box.valid) continue;
            if (box.right < 0 || box.left > screenW || box.bottom < 0 || box.top > screenH) continue;
            if (box.bottom - box.top < 2.f) continue;

            ImVec4 boxCol  = g->BoxColor;
            ImVec4 nameCol = g->NameColor;
            if (c.isAlpha) boxCol = nameCol = D.AlphaColor;
            if (c.isDead)  boxCol = nameCol = (c.isPlayer ? P.CorpseColor : D.CorpseColor);

            if (g->Box && c.isPlayer) DrawBox(dl, box, ImColFromVec4(boxCol));

            if (!c.isPlayer && D.LabelStyle == 1)
            {
                const float headSize = g_fontSize, subSize = std::max(10.f, g_fontSize * 0.8f);
                TextLine head{ {}, headSize };
                std::string l1;
                if (g->Name)
                    l1 = !c.custom.empty()
                        ? ((D.Species && !c.species.empty()) ? c.custom + " (" + c.species + ")" : c.custom)
                        : (c.species.empty() ? "Dino" : c.species);
                if (g->Level && c.level > 0) l1 += (l1.empty() ? "Lv" : " Lv") + std::to_string(c.level);
                if (D.Sex && c.sex)          l1 += c.sex == 2 ? " F" : " M";
                if (D.Growth && c.isBaby)    l1 += " Baby";
                if (c.isDead && !l1.empty()) l1 += " (Dead)";
                if (!l1.empty()) head.segs.push_back({ l1, ImColFromVec4(nameCol) });

                const float hpFrac = c.hpOk ? std::clamp(c.hp / c.maxHp, 0.f, 1.f) : 0.f;
                const ImU32 hpCol  = LerpCol(D.HealthColorMin, D.HealthColorMax, hpFrac);
                std::vector<TextLine> sub;
                TextLine l2{ {}, subSize };
                char buf[48];
                if (g->Distance) { std::snprintf(buf, sizeof(buf), "[%.0fm]", distM); l2.segs.push_back({ buf, ImColFromVec4(g->DistanceColor) }); }
                if (D.HealthPercent && c.hpOk && !c.isDead)
                {
                    std::snprintf(buf, sizeof(buf), "%s%.0f%%", l2.segs.empty() ? "" : " ", 100.f * hpFrac);
                    l2.segs.push_back({ buf, hpCol });
                }
                if (D.Growth && c.isBaby)
                {
                    std::snprintf(buf, sizeof(buf), "%sgrowth %d%%", l2.segs.empty() ? "" : "  ", (int)(c.babyAge * 100.f));
                    l2.segs.push_back({ buf, IM_COL32(200, 200, 200, 255) });
                }
                if (!l2.segs.empty()) sub.push_back(std::move(l2));
                if (!c.isWild && !c.isDead)
                {
                    if (D.TribeName && !c.tribe.empty())
                        sub.push_back({ { { c.tribe, IM_COL32(235, 235, 235, 255) } }, subSize });
                    if (const char* ag = AggressionName(c.aggression); D.Aggression && ag)
                        sub.push_back({ { { ag, IM_COL32(235, 235, 235, 255) } }, subSize });
                }

                const float hpPct  = (g->Health && c.hpOk && !c.isDead) ? hpFrac : -1.f;
                const float torPct = (g->Torpor && !c.isDead && c.maxTorpor > 0.f && std::isfinite(c.torpor))
                                   ? std::clamp(c.torpor / c.maxTorpor, 0.f, 1.f) : 0.f;

                Vector2 top;
                const ASA::FVector topW{ loc.x, loc.y, loc.z + c.extent.z };
                const bool topOk = proj(topW, top);
                const float cx = topOk ? top.x : (box.left + box.right) * 0.5f;
                const float by = topOk ? top.y - 4.f : box.top - 3.f;
                DrawStacked(dl, cx, by, head, hpPct, hpCol, torPct, ImColFromVec4(g->TorporColor), sub);
                continue;
            }

            if (c.isPlayer && P.LabelStyle == 1)
            {
                const float headSize = g_fontSize, subSize = std::max(10.f, g_fontSize * 0.8f);
                TextLine head{ {}, headSize };
                std::string l1;
                if (g->Name) l1 = c.custom.empty() ? "Survivor" : c.custom;
                if (g->Level && c.level > 0) l1 += (l1.empty() ? "Lv" : " Lv") + std::to_string(c.level);
                if (c.isDead && !l1.empty()) l1 += " (Dead)";
                if (!l1.empty()) head.segs.push_back({ l1, ImColFromVec4(nameCol) });

                const float hpFrac = c.hpOk ? std::clamp(c.hp / c.maxHp, 0.f, 1.f) : 0.f;
                const ImU32 hpCol  = LerpCol(P.HealthColorMin, P.HealthColorMax, hpFrac);
                std::vector<TextLine> sub;
                TextLine l2{ {}, subSize };
                char buf[48];
                if (g->Distance) { std::snprintf(buf, sizeof(buf), "[%.0fm]", distM); l2.segs.push_back({ buf, ImColFromVec4(g->DistanceColor) }); }
                if (P.HealthPercent && c.hpOk && !c.isDead)
                {
                    std::snprintf(buf, sizeof(buf), "%s%.0f%%", l2.segs.empty() ? "" : " ", 100.f * hpFrac);
                    l2.segs.push_back({ buf, hpCol });
                }
                if (!l2.segs.empty()) sub.push_back(std::move(l2));
                if (P.TribeName && !c.tribe.empty())
                    sub.push_back({ { { c.tribe, IM_COL32(235, 235, 235, 255) } }, subSize });


                const float hpPct  = (g->Health && c.hpOk && !c.isDead) ? hpFrac : -1.f;
                const float torPct = (g->Torpor && !c.isDead && c.maxTorpor > 0.f && std::isfinite(c.torpor))
                                   ? std::clamp(c.torpor / c.maxTorpor, 0.f, 1.f) : 0.f;
                StackOpts o;
                if (P.Armor && !c.isDead && !c.gear.empty()) o.gear = &c.gear;
                o.anchorTop = true;
                o.barsFirst = true;
                o.barWidth  = box.right - box.left;
                DrawStacked(dl, (box.left + box.right) * 0.5f, box.bottom + 3.f,
                            head, hpPct, hpCol, torPct, ImColFromVec4(g->TorporColor), sub, o);
                continue;
            }

            if (g->Health && c.hpOk && !c.isDead)
                DrawHealthBar(dl, box, c.hp / c.maxHp,
                    c.isPlayer ? P.HealthColorMax : D.HealthColorMax,
                    c.isPlayer ? P.HealthColorMin : D.HealthColorMin);

            std::string label;
            if (g->Name)
            {
                if (c.isPlayer)
                    label = c.custom.empty() ? "Survivor" : c.custom;
                else if (!c.custom.empty())
                    label = (D.Species && !c.species.empty()) ? c.custom + " (" + c.species + ")" : c.custom;
                else
                    label = c.species.empty() ? "Dino" : c.species;
                if (!c.isPlayer && D.Sex && c.sex)
                {
                    if (hasSexGlyphs) label += c.sex == 2 ? " \xE2\x99\x80" : " \xE2\x99\x82";
                    else              label += c.sex == 2 ? " (F)" : " (M)";
                }
            }
            if (g->Level && c.level > 0)
                label += (label.empty() ? "Lv " : " Lv ") + std::to_string(c.level);
            if (!c.isPlayer && D.Growth && c.isBaby)
                label += (label.empty() ? "Baby " : " Baby ") + std::to_string((int)(c.babyAge * 100.f)) + "%";
            if (c.isDead && !label.empty())
                label += " (Dead)";

            std::string dist;
            if (g->Distance)
            {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "[%.0fm]", distM);
                dist = buf;
            }
            if (!label.empty() || !dist.empty())
                DrawLabel(dl, (box.left + box.right) * 0.5f, box.top - 2.f,
                          label, ImColFromVec4(nameCol), dist, ImColFromVec4(g->DistanceColor));

            if (g->Torpor && !c.isDead && c.maxTorpor > 0.f && c.torpor > 0.f && std::isfinite(c.torpor))
            {
                const float y = box.bottom + 2.f;
                const float pct = std::clamp(c.torpor / c.maxTorpor, 0.f, 1.f);
                dl->AddRectFilled(ImVec2(box.left - 1, y - 1), ImVec2(box.right + 1, y + 3), IM_COL32(0, 0, 0, 200));
                dl->AddRectFilled(ImVec2(box.left, y), ImVec2(box.left + (box.right - box.left) * pct, y + 2),
                                  ImColFromVec4(g->TorporColor));
            }
        }
    }
}

void ESP::SetPreviewSkeletons(SkelFrame frame)
{
    auto p = std::make_shared<const SkelFrame>(std::move(frame));
    std::lock_guard lk(skelCacheMx);
    skelCache = std::move(p);
}

void ESP::SetPreview(std::vector<ESPCached> chars)
{
    std::sort(chars.begin(), chars.end(),
        [](const ESPCached& a, const ESPCached& b) { return a.distMeters < b.distMeters; });
    auto p = std::make_shared<const std::vector<ESPCached>>(std::move(chars));
    std::lock_guard lk(cacheMx);
    cache = std::move(p);
    structCache.reset();
}

void ESP::Update(ImDrawList* drawList)
{
    if (!drawList) return;
    const bool drawChars   = config.PlayerESP.Enabled || config.DinoESP.Enabled;
    const bool drawStructs = config.ContainerESP.Enabled || config.WorldESP.Enabled;
    if (!drawChars && !drawStructs) return;

    std::shared_ptr<const std::vector<ESPCached>>    snap;
    std::shared_ptr<const std::vector<StructCached>> structSnap;
    {
        std::lock_guard lk(cacheMx);
        snap       = cache;
        structSnap = structCache;
    }

    ImGuiIO& io = ImGui::GetIO();
    g_font     = io.Fonts->Fonts.empty() ? ImGui::GetFont() : io.Fonts->Fonts[0];
    g_fontSize = std::clamp(config.GlobalESP.TextSize, 10.0f, 32.0f);
    if (!g_font) return;

    if (drawStructs && structSnap && !structSnap->empty()) DrawStructs(drawList, *structSnap, Screen.x, Screen.y);
    if (drawChars)
    {
        std::shared_ptr<const SkelFrame> skel;
        {
            std::lock_guard lk(skelCacheMx);
            skel = skelCache;
        }
        static const SkelFrame noSkel{};
        const SkelFrame& frame = skel ? *skel : noSkel;
        if (snap && !snap->empty()) DrawChars(drawList, *snap, Screen.x, Screen.y, &frame);
        if (!frame.skels.empty()) DrawSkeletons(drawList, frame);
    }
}
