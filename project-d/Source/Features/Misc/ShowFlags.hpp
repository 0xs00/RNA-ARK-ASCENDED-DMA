#pragma once
#include <SDK.hpp>
#include <Config/ShowFlagDefs.hpp>
#include <array>
#include <vector>
#include <thread>
#include <chrono>
#include <cstring>

namespace ShowFlags
{
    constexpr size_t FLAGS_SIZE = 32;
    constexpr size_t SCAN_FROM  = 0x30;
    constexpr size_t SCAN_SIZE  = 0x1000;

    using Block = std::array<uint8_t, FLAGS_SIZE>;

    inline bool Bit(const uint8_t* p, int bit) { return (p[bit >> 3] >> (bit & 7)) & 1; }

    inline bool LooksLikeShowFlags(const uint8_t* p)
    {
        static constexpr int on[]  = { 139 /*Game*/, 153 /*Rendering*/, 111 /*Lighting*/,
                                       114 /*DeferredLighting*/, 98 /*LOD*/ };
        static constexpr int off[] = { 27, 28, 30, 31 /*Visualize Nanite/Lumen/Substrate/Groom*/,
                                       32 /*VisualizeVirtualShadowMap*/, 40 /*VisualizeColorGrading*/,
                                       45 /*CompositeDebugPrimitives*/,
                                       155 /*HMDDistortion*/, 156 /*StereoRendering*/,
                                       200 /*PathTracing*/, 206, 207, 208 /*Calibration*/ };
        for (int b : on)  if (!Bit(p, b)) return false;
        for (int b : off) if (Bit(p, b))  return false;
        return true;
    }

    inline uint64_t ViewportClient()
    {
        const uint64_t world = sdk.World.Address;
        if (!world) return 0;
        const uint64_t gi = mem.Read<uint64_t>(world + ASA::Offsets::UWorld::OwningGameInstance);
        if (!gi) return 0;
        const auto lps = ASA::TArray<uint64_t>::Read(gi + ASA::Offsets::UGameInstance::LocalPlayers);
        if (lps.Num <= 0 || !lps.Data) return 0;
        const uint64_t lp = mem.Read<uint64_t>(lps.Data);
        if (!lp) return 0;
        return mem.Read<uint64_t>(lp + ASA::Offsets::ULocalPlayer::ViewportClient);
    }

    inline std::vector<size_t> FindCandidates(uint64_t vc)
    {
        std::vector<size_t> out;
        if (!vc) return out;
        std::vector<uint8_t> buf(SCAN_SIZE, 0);
        if (!mem.Read(vc, buf.data(), buf.size())) return out;
        for (size_t o = SCAN_FROM; o + FLAGS_SIZE <= SCAN_SIZE; o += 4)
            if (LooksLikeShowFlags(buf.data() + o)) out.push_back(o);
        return out;
    }

    inline void Loop()
    {
        uint64_t vcAddr    = 0;
        size_t   flagsOff  = 0;
        int      scanTries = 0;
        Block    forced{};
        Block    saved{};

        auto flagsAddr = [&] { return vcAddr + flagsOff; };

        auto giveBack = [&](const ShowFlagDefs::Def& d) {
            return d.userSetting ? Bit(saved.data(), d.bit) : true;
        };
        auto anyForced = [&] { for (uint8_t b : forced) if (b) return true; return false; };

        auto restore = [&] {
            if (!anyForced() || !vcAddr || !flagsOff) return;
            Block cur{};
            if (!mem.Read(flagsAddr(), cur.data(), cur.size()) || !LooksLikeShowFlags(cur.data())) return;
            Block want = cur;
            for (const auto& d : ShowFlagDefs::Defs)
            {
                const size_t  by = size_t(d.bit >> 3);
                const uint8_t m  = uint8_t(1u << (d.bit & 7));
                if (!(forced[by] & m)) continue;
                want[by] = uint8_t(giveBack(d) ? (want[by] | m) : (want[by] & ~m));
            }
            for (size_t b = 0; b < FLAGS_SIZE; ++b)
                if (want[b] != cur[b]) mem.Write<uint8_t>(flagsAddr() + b, want[b]);
            forced.fill(0);
            LOG_INFO("ShowFlags: restored game show flags");
        };

        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (!ProcInfo::DmaInitialized) continue;

            const auto& M = config.Misc;
            if (!M.ShowFlagsOverride && !anyForced()) continue;
            const uint64_t vc = ViewportClient();
            if (!vc) continue;
            if (vc != vcAddr)
            {
                vcAddr = vc; flagsOff = 0; scanTries = 0; forced.fill(0);
            }

            if (!M.ShowFlagsOverride)
            {
                restore();
                continue;
            }

            if (!flagsOff)
            {
                if (scanTries >= 5) continue;
                ++scanTries;
                const auto hits = FindCandidates(vc);
                if (hits.size() != 1)
                {
                    LOG_WARN("ShowFlags: {} candidates in ViewportClient 0x{:X}, not writing (try {}/5)",
                             hits.size(), vc, scanTries);
                    continue;
                }
                flagsOff = hits[0];
                LOG_INFO("ShowFlags: EngineShowFlags at ViewportClient+0x{:X}", flagsOff);
            }

            Block cur{};
            if (!mem.Read(flagsAddr(), cur.data(), cur.size())) continue;
            if (!LooksLikeShowFlags(cur.data()))
            {
                LOG_WARN("ShowFlags: block at +0x{:X} no longer matches, skipping", flagsOff);
                continue;
            }

            Block want = cur;
            for (int i = 0; i < ShowFlagDefs::Count; ++i)
            {
                const int     bit = ShowFlagDefs::Defs[i].bit;
                const size_t  by  = size_t(bit >> 3);
                const uint8_t m   = uint8_t(1u << (bit & 7));
                if (M.HideFlags[i])
                {
                    if (!(forced[by] & m))
                    {
                        saved[by] = uint8_t((saved[by] & ~m) | (cur[by] & m));
                        forced[by] |= m;
                    }
                    want[by] &= uint8_t(~m);
                }
                else if (forced[by] & m)
                {
                    const bool back = giveBack(ShowFlagDefs::Defs[i]);
                    want[by] = uint8_t(back ? (want[by] | m) : (want[by] & ~m));
                    forced[by] &= uint8_t(~m);
                }
            }

            for (size_t b = 0; b < FLAGS_SIZE; ++b)
                if (want[b] != cur[b])
                    mem.Write<uint8_t>(flagsAddr() + b, want[b]);
        }
        restore();
    }
}
