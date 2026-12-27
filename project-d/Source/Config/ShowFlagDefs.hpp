#pragma once
#include <cstdint>
#include <array>

namespace ShowFlagDefs
{
    enum Tab : uint8_t { PostFX = 0, World = 1, Rendering = 2 };

    struct Def
    {
        const char* key;
        const char* label;
        uint16_t    bit;
        Tab         tab;
        bool        userSetting = false;
    };

    inline constexpr Def Defs[] = {
        { "PostProcessing",         "Post Processing",        0,   PostFX },
        { "Bloom",                  "Bloom",                  1,   PostFX, true },
        { "EyeAdaptation",          "Eye Adaptation",         7,   PostFX },
        { "LocalExposure",          "Local Exposure",         2,   PostFX },
        { "Vignette",               "Vignette",               15,  PostFX },
        { "DepthOfField",           "Depth of Field",         42,  PostFX },
        { "MotionBlur",             "Motion Blur",            44,  PostFX, true },
        { "LightShafts",            "Light Shafts",           145, PostFX, true },
        { "AntiAliasing",           "Anti-Aliasing",          4,   PostFX },
        { "Fog",                    "Fog",                    137, World },
        { "VolumetricFog",          "Volumetric Fog",         174, World },
        { "Atmosphere",             "Atmosphere",             147, World },
        { "Cloud",                  "Clouds",                 149, World },
        { "InstancedFoliage",       "Foliage",                85,  World },
        { "InstancedGrass",         "Grass",                  89,  World },
        { "Landscape",              "Landscape",              135, World },
        { "SkyLighting",            "Sky Lighting",           160, World },
        { "StaticMeshes",           "Static Meshes",          134, Rendering },
        { "InstancedStaticMeshes",  "Instanced Meshes",       84,  Rendering },
        { "SkeletalMeshes",         "Skeletal Meshes",        94,  Rendering },
        { "Decals",                 "Decals",                 18,  Rendering },
        { "DynamicShadows",         "Dynamic Shadows",        90,  Rendering },
        { "ContactShadows",         "Contact Shadows",        71,  Rendering },
        { "AmbientOcclusion",       "Ambient Occlusion",      17,  Rendering },
        { "GlobalIllumination",     "Global Illumination",    14,  Rendering },
        { "ScreenSpaceReflections", "Screen Space Reflections", 69, Rendering },
        { "Particles",              "Particles",              91,  Rendering },
        { "Translucency",           "Translucency",           96,  Rendering },
    };

    inline constexpr int Count = int(sizeof(Defs) / sizeof(Defs[0]));

    using Settings = std::array<bool, Count>;
    inline Settings DefaultSettings() { Settings s{}; s.fill(false); return s; }
}
