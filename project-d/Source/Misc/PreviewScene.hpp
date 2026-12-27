#pragma once
#include <Pch.hpp>
#include <ESP/ESP.hpp>

namespace PreviewScene
{
    constexpr float GROUND_Z = -180.f;

    inline void ShowEverything()
    {
        config.DinoESP.Enabled     = true;
        config.DinoESP.ShowWild    = true;
        config.DinoESP.ShowCorpses = true;
        config.PlayerESP.Enabled   = true;
    }

    inline void SetupCamera()
    {
        Globals::CameraLocation = { 0.f, 0.f, 0.f };
        Globals::CameraRotation = { -6.f, 0.f, 0.f };
        Globals::CameraFov      = 90.f;
    }

    struct Fake
    {
        const char* species; const char* custom;
        float x, y;
        float ex, ey, ez;
        int   level; uint8_t sex;
        float hpPct, torPct;
        bool  player, team, wild, alpha, dead, baby; float babyAge;
        int32_t teamId;
    };

    inline std::vector<ESPCached> BuildActors()
    {
        static constexpr Fake fakes[] = {
            { "Dodo",         "",           700,  -200,   25,  25,  30,   9, 2, 1.00f, 0.0f, false,false,true, false,false,false,0.f, 1 },
            { "Raptor",       "",         1300,   350,   70,  70,  70,  30, 2, 1.00f, 0.0f, false,false,true, false,false,false,0.f, 1 },
            { "Triceratops",  "",         2000, -1100,  160, 160, 140,  75, 1, 0.85f, 0.6f, false,false,true, false,false,false,0.f, 2 },
            { "Rex",          "",         2600,  -350,  250, 250, 220, 145, 1, 0.70f, 0.0f, false,false,true, false,false,false,0.f, 1 },
            { "Alpha Rex",    "",         6000,  2500,  300, 300, 260, 225, 1, 1.00f, 0.0f, false,false,true, true, false,false,0.f, 1 },
            { "Pteranodon",   "",         3100,   900,  120, 120,  60,  40, 2, 0.00f, 0.0f, false,false,true, false,true, false,0.f, 1 },
            { "Parasaur",     "Pepe",     1200,  -800,   90,  90,  90,  52, 2, 0.95f, 0.0f, false,true, false,false,false,true, 0.58f, 1746881597 },
            { "Argentavis",   "Tormenta", 2300,  1400,  150, 150,  90, 260, 1, 0.60f, 0.0f, false,true, false,false,false,false,0.f, 1746881597 },
            { "Giganotosaurus","Godzilla",4600, -2600,  380, 380, 320, 300, 1, 0.40f, 0.0f, false,false,false,false,false,false,0.f, 123456789 },
            { "Survivor",     "Survivor42",2000,  1100,   35,  35,  90, 105, 0, 0.80f, 0.0f, true, false,false,false,false,false,0.f, 123456789 },
            { "Survivor",     "Amigo",    1500, -1050,   35,  35,  90,  98, 0, 1.00f, 0.0f, true, true, false,false,false,false,0.f, 1746881597 },
        };

        std::vector<ESPCached> out;
        for (const auto& f : fakes)
        {
            ESPCached e{};
            e.worldLoc   = { f.x, f.y, GROUND_Z + f.ez };
            e.extent     = { f.ex, f.ey, f.ez };
            e.maxHp      = f.player ? 500.f : 1000.f;
            e.hp         = e.maxHp * f.hpPct;
            e.maxTorpor  = 1000.f;
            e.torpor     = e.maxTorpor * f.torPct;
            e.distMeters = std::sqrt(f.x * f.x + f.y * f.y + (GROUND_Z + f.ez) * (GROUND_Z + f.ez)) * 0.01f;
            e.team       = f.teamId;
            e.isPlayer   = f.player;
            e.isTeam     = f.team;
            e.isDead     = f.dead;
            e.hpOk       = true;
            e.level      = f.level;
            e.sex        = f.sex;
            e.isBaby     = f.baby;
            e.babyAge    = f.babyAge;
            e.isWild     = f.wild;
            e.isAlpha    = f.alpha;
            e.isLocal    = false;
            e.species    = f.species;
            e.custom     = f.custom;
            e.actor      = 0x1000 + out.size();
            if (!f.player && !f.wild)
            {
                e.tribe      = f.team ? "tribe of human4" : "Los Raiders";
                e.aggression = f.team ? (f.baby ? 0 : 3) : 2;
            }
            if (f.player)
            {
                e.tribe = f.team ? "tribe of human4" : "Los Raiders";
                if (f.team)
                {
                    e.gear = { { 3, 60, 112, "ghillie_boots" }, { 2, 87, 120, "flak_pants" }, { 1, 98, 375, "riot_shirt" },
                               { 4, 0, 100, "flak_gloves" }, { 0, 120, 120, "flak_hat" }, { 8, 1250, 1250, "tek_shield" } };
                    e.held = "Pike";
                }
                else
                {
                    e.gear = { { 3, 98, 100, "flak_boots" }, { 2, 98, 100, "flak_pants" }, { 1, 99, 100, "flak_shirt" },
                               { 4, 98, 100, "flak_gloves" }, { 0, 98, 100, "flak_hat" }, { 8, 1250, 1250, "metal_shield" } };
                    e.held = "Fabricated Sniper Rifle";
                    e.ammo = 5;
                }
            }
            out.push_back(std::move(e));
        }
        return out;
    }

    inline SkelFrame BuildSkeletons(const std::vector<ESPCached>& actors)
    {
        struct P2 { float dy, dz; };
        static constexpr P2 pts[] = {
            { 0, 172 }, { 0, 150 }, { 0, 95 },
            { -20, 146 }, { -27, 116 }, { -29, 88 },
            {  20, 146 }, {  27, 116 }, {  29, 88 },
            { -10, 92 }, { -12, 50 }, { -15, 4 },
            {  10, 92 }, {  12, 50 }, {  15, 4 },
        };
        static constexpr int links[][2] = {
            { 0, 1 }, { 1, 2 }, { 1, 3 }, { 3, 4 }, { 4, 5 }, { 1, 6 }, { 6, 7 }, { 7, 8 },
            { 2, 9 }, { 9, 10 }, { 10, 11 }, { 2, 12 }, { 12, 13 }, { 13, 14 },
        };
        SkelFrame frame;
        for (const auto& a : actors)
        {
            if (!a.isPlayer || a.isDead) continue;
            SkelEntry e;
            e.isTeam = a.isTeam;
            const float gz = a.worldLoc.z - a.extent.z;
            auto P = [&](int i) { return Vector3{ a.worldLoc.x, a.worldLoc.y + pts[i].dy, gz + pts[i].dz }; };
            for (const auto& l : links) e.segs.push_back({ P(l[0]), P(l[1]) });
            frame.skels.emplace(a.actor, std::move(e));
        }
        return frame;
    }

    inline void DrawBackdrop(ImDrawList* dl)
    {
        const float w = Screen.x, h = Screen.y;
        const float focal = (w * 0.5f) / std::tan(Globals::CameraFov * 0.5f * 3.14159265f / 180.f);
        const float hz = h * 0.5f - std::tan(-Globals::CameraRotation.x * 3.14159265f / 180.f) * focal;
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(w, hz),
            IM_COL32(48, 70, 96, 255), IM_COL32(48, 70, 96, 255), IM_COL32(120, 140, 150, 255), IM_COL32(120, 140, 150, 255));
        dl->AddRectFilledMultiColor(ImVec2(0, hz), ImVec2(w, h),
            IM_COL32(70, 84, 52, 255), IM_COL32(70, 84, 52, 255), IM_COL32(38, 46, 28, 255), IM_COL32(38, 46, 28, 255));

        const char* info = "ESP PREVIEW  -  INSERT: menu   END: exit   (Show Wild / Show Corpses forced on here, in memory only)";
        dl->AddText(ImVec2(13, 13), IM_COL32(0, 0, 0, 200), info);
        dl->AddText(ImVec2(12, 12), IM_COL32(235, 235, 235, 255), info);
    }
}
