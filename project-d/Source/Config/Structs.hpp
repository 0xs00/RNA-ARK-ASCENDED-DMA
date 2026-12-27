#pragma once
#include "StructTypes.hpp"
#include "ShowFlagDefs.hpp"

namespace Structs
{
    struct KmboxConfig
    {
        bool              Enabled = false;
        std::string       Ip      = "";
        unsigned short    Port    = 0;
        std::string       Uuid    = "";
    };

    struct AimConfig
    {
        bool  Trigger          = false;
        int   TriggerKey       = 0;
        int   TriggerKeyMode   = 0;
        int   TriggerDelay     = 0;

        bool  Aimbot           = false;

        bool  DrawFov          = false;
        ImVec4 AimbotFovColor  = { 0.73f, 0.64f, 1.0f, 1.0f };

        bool  AimFriendly      = false;
        bool  AimVisible       = false;

        int   AimbotKey        = 0;
        int   AimbotKeyMode    = 0;
        float AimbotFov        = 30.0f;
        float AimbotSmooth     = 20.0f;
        int   AimBone          = 0;
    };

    struct VisualsConfig
    {
        bool  Enabled          = true;
        bool  VSync            = false;
        int   MaxFps           = 240;
        bool  TeamCheck        = true;
        bool  VisibleCheck     = false;

        bool  Background       = false;

        bool  Hitmarker        = false;
        ImVec4 HitmarkerColor  = { 1, 1, 1, 1 };

        bool  Watermark        = true;
        ImVec4 WatermarkColor  = { 1, 1, 1, 1 };

        bool  Name             = false;
        ImVec4 NameColor       = { 1, 1, 1, 1 };
        bool  Box              = false;
        ImVec4 BoxColor        = { 1, 1, 1, 1 };
        ImVec4 BoxColorVisible = { 0, 1, 0, 1 };
        bool  Health           = false;
        bool  Weapon           = false;
        ImVec4 WeaponColor     = { 1, 1, 1, 1 };
        bool  Bones            = false;
        ImVec4 BonesColor      = { 1, 1, 1, 1 };
    };

    struct ESPGroup
    {
        bool   Box           = true;
        ImVec4 BoxColor      = { 1.0f, 0.3f, 0.3f, 1.0f };
        bool   Name          = true;
        ImVec4 NameColor     = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool   Level         = true;
        bool   Distance      = true;
        ImVec4 DistanceColor = { 0.8f, 0.8f, 0.8f, 1.0f };
        bool   Health        = true;
        bool   Torpor        = false;
        ImVec4 TorporColor   = { 0.75f, 0.45f, 1.0f, 1.0f };
        bool   Skeleton      = false;
        ImVec4 SkeletonColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    };
    inline ESPGroup MakeGroup(ImVec4 box, bool torpor = false, bool skeleton = false,
                              ImVec4 skeletonColor = { 1.0f, 1.0f, 1.0f, 1.0f })
    {
        ESPGroup g;
        g.BoxColor      = box;
        g.Torpor        = torpor;
        g.Skeleton      = skeleton;
        g.SkeletonColor = skeletonColor;
        return g;
    }

    struct PlayerESPConfig
    {
        bool   Enabled             = true;
        bool   ShowEnemy           = true;
        bool   ShowTeam            = true;
        bool   ShowCorpses         = true;
        ImVec4 CorpseColor         = { 1.0f, 0.0f, 0.25f, 0.75f };
        ImVec4 HealthColorMax      = { 0.0f, 1.0f, 0.0f, 1.0f };
        ImVec4 HealthColorMin      = { 1.0f, 0.0f, 0.0f, 1.0f };
        float  MaxDistance         = 1000.0f;
        float  SkeletonMaxDistance = 300.0f;
        int    LabelStyle          = 1;
        bool   HealthPercent       = true;
        bool   TribeName           = true;
        bool   Armor               = true;
        ESPGroup Enemy = MakeGroup({ 1.0f, 0.3f, 0.3f, 1.0f }, false, true, { 1.0f, 1.0f, 1.0f, 1.0f });
        ESPGroup Team  = MakeGroup({ 0.3f, 0.7f, 1.0f, 1.0f }, false, true, { 0.55f, 0.85f, 1.0f, 1.0f });
    };

    inline ESPGroup DinoGroup(ImVec4 box, bool torpor = false)
    {
        ESPGroup g = MakeGroup(box, torpor);
        g.Box           = false;
        g.DistanceColor = { 1.0f, 0.78f, 0.25f, 1.0f };
        return g;
    }

    struct DinoESPConfig
    {
        bool   Enabled             = true;
        bool   ShowEnemy           = true;
        bool   ShowTeam            = true;
        bool   ShowWild            = false;
        bool   AlphaOnly           = false;
        ImVec4 AlphaColor          = { 1.0f, 0.4f, 0.1f, 1.0f };
        bool   ShowCorpses         = false;
        ImVec4 CorpseColor         = { 1.0f, 0.0f, 0.25f, 0.75f };
        bool   Sex                 = true;
        bool   Growth              = true;
        bool   Species             = false;
        int    LabelStyle          = 1;
        bool   HealthPercent       = true;
        bool   TribeName           = true;
        bool   Aggression          = true;
        ImVec4 HealthColorMax      = { 0.0f, 1.0f, 0.0f, 1.0f };
        ImVec4 HealthColorMin      = { 1.0f, 0.0f, 0.0f, 1.0f };
        float  MaxDistance         = 1000.0f;

        char   NameFilter[128]     = "";
        bool   EnableLevelFilter   = false;
        int    MinLevel            = 1;
        int    MaxLevel            = 450;

        ESPGroup Wild  = DinoGroup({ 0.6f, 1.0f, 0.6f, 1.0f }, true);
        ESPGroup Enemy = DinoGroup({ 1.0f, 0.55f, 0.2f, 1.0f });
        ESPGroup Team  = DinoGroup({ 0.3f, 0.7f, 1.0f, 1.0f });
    };

    struct ContainerESPConfig
    {
        bool   Enabled           = true;
        bool   ShowEnemy         = true;
        bool   ShowTeam          = true;
        bool   ShowDistance      = true;
        bool   ShowItemCount     = true;
        bool   ShowAmmo          = true;
        bool   ShowState         = true;
        bool   HideEmpty         = false;
        bool   HideUnpowered     = false;
        bool   TeamColorOverride = false;
        ImVec4 TeamColor         = { 0.3f, 0.7f, 1.0f, 1.0f };
        float  MaxDistance       = 1000.0f;
    };

    struct WorldESPConfig
    {
        bool   Enabled      = false;
        bool   ShowDistance = true;
        float  MaxDistance  = 1000.0f;
    };

    struct StructureTypesConfig
    {
        int                   LabelStyle = 1;
        StructTypes::Settings Types      = StructTypes::DefaultSettings();
    };

    struct GlobalESPConfig
    {
        float TextSize = 16.0f;
    };

    struct MiscConfig
    {
        bool  LongArms         = false;
        bool  InfiniteWeight   = false;
        bool  InstantTurn      = false;
        bool  ShowFlagsOverride = false;
        ShowFlagDefs::Settings HideFlags = ShowFlagDefs::DefaultSettings();
        bool  Ghost            = false;
        int   GhostKey         = 3;
        float GhostSpeed       = 15.0f;
        bool  NoRecoil         = false;
        bool  NoSway           = false;
        bool  NoOverheat       = false;
    };

    struct MenuThemeConfig
    {
        ImVec4 Accent     = { 0.56f, 0.53f, 0.96f, 1.0f };
        ImVec4 Background = { 0.043f, 0.043f, 0.051f, 0.98f };
        ImVec4 Sidebar    = { 0.027f, 0.027f, 0.031f, 1.0f };
        ImVec4 Panel      = { 0.071f, 0.071f, 0.082f, 1.0f };
        ImVec4 Control    = { 0.122f, 0.122f, 0.137f, 1.0f };
        ImVec4 Border     = { 0.133f, 0.133f, 0.149f, 1.0f };
        ImVec4 Text       = { 0.92f, 0.92f, 0.94f, 1.0f };
        ImVec4 TextDim    = { 0.50f, 0.50f, 0.54f, 1.0f };
        float  Rounding   = 6.0f;
    };

    struct ThemePreset { const char* name; MenuThemeConfig theme; };

    inline MenuThemeConfig DarkTheme(ImVec4 accent)
    {
        MenuThemeConfig t;
        t.Accent = accent;
        return t;
    }

    inline const ThemePreset ThemePresets[] = {
        { "Violet",  DarkTheme({ 0.56f, 0.53f, 0.96f, 1.0f }) },
        { "Ocean",   DarkTheme({ 0.25f, 0.62f, 1.00f, 1.0f }) },
        { "Crimson", DarkTheme({ 0.93f, 0.27f, 0.33f, 1.0f }) },
        { "Emerald", DarkTheme({ 0.22f, 0.82f, 0.52f, 1.0f }) },
        { "Amber",   DarkTheme({ 1.00f, 0.70f, 0.22f, 1.0f }) },
        { "Rose",    DarkTheme({ 0.96f, 0.45f, 0.72f, 1.0f }) },
        { "Mono",    DarkTheme({ 0.85f, 0.85f, 0.88f, 1.0f }) },
        { "Light",   MenuThemeConfig{
            { 0.36f, 0.33f, 0.90f, 1.0f },
            { 0.95f, 0.95f, 0.96f, 0.98f },
            { 0.90f, 0.90f, 0.92f, 1.0f },
            { 1.00f, 1.00f, 1.00f, 1.0f },
            { 0.86f, 0.86f, 0.89f, 1.0f },
            { 0.82f, 0.82f, 0.85f, 1.0f },
            { 0.10f, 0.10f, 0.12f, 1.0f },
            { 0.42f, 0.42f, 0.46f, 1.0f },
            6.0f } },
    };
}
