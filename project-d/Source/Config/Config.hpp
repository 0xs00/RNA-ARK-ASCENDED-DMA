#pragma once
#include "Structs.hpp"

namespace Config
{
    inline nlohmann::json VecToJson(const ImVec4& v) { return { v.x, v.y, v.z, v.w }; }
    inline ImVec4 JsonToVec(const nlohmann::json& j, ImVec4 fallback = {1,1,1,1})
    {
        if (!j.is_array() || j.size() < 4) return fallback;
        try { return ImVec4(j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>()); }
        catch (...) { return fallback; }
    }
    template<typename T>
    T JsonGet(const nlohmann::json& j, const char* key, T fallback)
    {
        if (!j.contains(key)) return fallback;
        try { return j[key].get<T>(); } catch (...) { return fallback; }
    }

    struct JsonWriter
    {
        nlohmann::json& j;
        JsonWriter child(const char* k) { return JsonWriter{ j[k] }; }
        template<typename T> void operator()(const char* k, T& v) { j[k] = v; }
        void operator()(const char* k, ImVec4& v) { j[k] = VecToJson(v); }
        template<size_t N> void operator()(const char* k, char (&v)[N]) { j[k] = std::string(v); }
    };

    struct JsonReader
    {
        const nlohmann::json& j;
        JsonReader child(const char* k)
        {
            static const nlohmann::json empty = nlohmann::json::object();
            return JsonReader{ (j.is_object() && j.contains(k)) ? j.at(k) : empty };
        }
        template<typename T> void operator()(const char* k, T& v) { if (j.is_object()) v = JsonGet(j, k, v); }
        void operator()(const char* k, ImVec4& v) { if (j.is_object() && j.contains(k)) v = JsonToVec(j.at(k), v); }
        template<size_t N> void operator()(const char* k, char (&v)[N])
        {
            if (j.is_object() && j.contains(k) && j.at(k).is_string())
                strncpy_s(v, j.at(k).get<std::string>().c_str(), _TRUNCATE);
        }
    };

    template<class F> void Visit(Structs::AimConfig& c, F& f)
    {
        f("Trigger", c.Trigger);           f("TriggerKey", c.TriggerKey);
        f("TriggerKeyMode", c.TriggerKeyMode); f("TriggerDelay", c.TriggerDelay);
        f("Aimbot", c.Aimbot);             f("DrawFov", c.DrawFov);
        f("AimbotFovColor", c.AimbotFovColor);
        f("AimFriendly", c.AimFriendly);   f("AimVisible", c.AimVisible);
        f("AimbotKey", c.AimbotKey);       f("AimbotKeyMode", c.AimbotKeyMode);
        f("AimbotFov", c.AimbotFov);       f("AimbotSmooth", c.AimbotSmooth);
        f("AimBone", c.AimBone);
    }

    template<class F> void Visit(Structs::KmboxConfig& c, F& f)
    {
        f("Enabled", c.Enabled); f("Ip", c.Ip); f("Port", c.Port); f("Uuid", c.Uuid);
    }

    template<class F> void Visit(Structs::VisualsConfig& c, F& f)
    {
        f("Enabled", c.Enabled);           f("VSync", c.VSync);
        f("MaxFps", c.MaxFps);
        f("TeamCheck", c.TeamCheck);       f("VisibleCheck", c.VisibleCheck);
        f("Background", c.Background);
        f("Hitmarker", c.Hitmarker);       f("HitmarkerColor", c.HitmarkerColor);
        f("Watermark", c.Watermark);       f("WatermarkColor", c.WatermarkColor);
    }

    template<class F> void Visit(Structs::ESPGroup& g, F& f)
    {
        f("Box", g.Box);                   f("BoxColor", g.BoxColor);
        f("Name", g.Name);                 f("NameColor", g.NameColor);
        f("Level", g.Level);
        f("Distance", g.Distance);         f("DistanceColor", g.DistanceColor);
        f("Health", g.Health);
        f("Torpor", g.Torpor);             f("TorporColor", g.TorporColor);
        f("Skeleton", g.Skeleton);         f("SkeletonColor", g.SkeletonColor);
    }

    template<class F> void Visit(Structs::PlayerESPConfig& c, F& f)
    {
        f("Enabled", c.Enabled);           f("ShowEnemy", c.ShowEnemy);
        f("ShowTeam", c.ShowTeam);         f("ShowCorpses", c.ShowCorpses);
        f("CorpseColor", c.CorpseColor);
        f("HealthColorMax", c.HealthColorMax); f("HealthColorMin", c.HealthColorMin);
        f("MaxDistance", c.MaxDistance);   f("SkeletonMaxDistance", c.SkeletonMaxDistance);
        f("LabelStyle", c.LabelStyle);     f("HealthPercent", c.HealthPercent);
        f("TribeName", c.TribeName);       f("Armor", c.Armor);
        { auto s = f.child("Enemy"); Visit(c.Enemy, s); }
        { auto s = f.child("Team");  Visit(c.Team,  s); }
    }

    template<class F> void Visit(Structs::DinoESPConfig& c, F& f)
    {
        f("Enabled", c.Enabled);           f("ShowEnemy", c.ShowEnemy);
        f("ShowTeam", c.ShowTeam);         f("ShowWild", c.ShowWild);
        f("AlphaOnly", c.AlphaOnly);       f("AlphaColor", c.AlphaColor);
        f("ShowCorpses", c.ShowCorpses);   f("CorpseColor", c.CorpseColor);
        f("Sex", c.Sex);                   f("Growth", c.Growth);
        f("Species", c.Species);
        f("LabelStyle", c.LabelStyle);     f("HealthPercent", c.HealthPercent);
        f("TribeName", c.TribeName);       f("Aggression", c.Aggression);
        f("HealthColorMax", c.HealthColorMax); f("HealthColorMin", c.HealthColorMin);
        f("MaxDistance", c.MaxDistance);
        f("NameFilter", c.NameFilter);     f("EnableLevelFilter", c.EnableLevelFilter);
        f("MinLevel", c.MinLevel);         f("MaxLevel", c.MaxLevel);
        { auto s = f.child("Wild");  Visit(c.Wild,  s); }
        { auto s = f.child("Enemy"); Visit(c.Enemy, s); }
        { auto s = f.child("Team");  Visit(c.Team,  s); }
    }

    template<class F> void Visit(Structs::ContainerESPConfig& c, F& f)
    {
        f("Enabled", c.Enabled);           f("ShowEnemy", c.ShowEnemy);
        f("ShowTeam", c.ShowTeam);         f("ShowDistance", c.ShowDistance);
        f("ShowItemCount", c.ShowItemCount); f("ShowAmmo", c.ShowAmmo);
        f("ShowState", c.ShowState);       f("HideEmpty", c.HideEmpty);
        f("HideUnpowered", c.HideUnpowered);
        f("TeamColorOverride", c.TeamColorOverride); f("TeamColor", c.TeamColor);
        f("MaxDistance", c.MaxDistance);
    }

    template<class F> void Visit(Structs::WorldESPConfig& c, F& f)
    {
        f("Enabled", c.Enabled);           f("ShowDistance", c.ShowDistance);
        f("MaxDistance", c.MaxDistance);
    }

    template<class F> void Visit(Structs::StructureTypesConfig& c, F& f)
    {
        f("LabelStyle", c.LabelStyle);
        auto types = f.child("Types");
        for (int i = 0; i < StructTypes::Count; ++i)
        {
            auto t = types.child(StructTypes::Defs[i].key);
            t("Enabled", c.Types[i].Enabled);
            t("Color", c.Types[i].Color);
        }
    }

    template<class F> void Visit(Structs::GlobalESPConfig& c, F& f)
    {
        f("TextSize", c.TextSize);
    }

    template<class F> void Visit(Structs::MiscConfig& c, F& f)
    {
        f("LongArms", c.LongArms);         f("InfiniteWeight", c.InfiniteWeight);
        f("InstantTurn", c.InstantTurn);
        f("ShowFlagsOverride", c.ShowFlagsOverride);
        f("Ghost", c.Ghost);               f("GhostKey", c.GhostKey);
        f("GhostSpeed", c.GhostSpeed);
        f("NoRecoil", c.NoRecoil);         f("NoSway", c.NoSway);
        f("NoOverheat", c.NoOverheat);
        auto flags = f.child("HideFlags");
        for (int i = 0; i < ShowFlagDefs::Count; ++i)
            flags(ShowFlagDefs::Defs[i].key, c.HideFlags[i]);
    }

    template<class F> void Visit(Structs::MenuThemeConfig& c, F& f)
    {
        f("Accent", c.Accent);             f("Background", c.Background);
        f("Sidebar", c.Sidebar);           f("Panel", c.Panel);
        f("Control", c.Control);           f("Border", c.Border);
        f("Text", c.Text);                 f("TextDim", c.TextDim);
        f("Rounding", c.Rounding);
    }

    struct AppConfig
    {
        Structs::AimConfig            Aim;
        Structs::KmboxConfig          Kmbox;
        Structs::VisualsConfig        Visuals;
        Structs::PlayerESPConfig      PlayerESP;
        Structs::DinoESPConfig        DinoESP;
        Structs::WorldESPConfig       WorldESP;
        Structs::ContainerESPConfig   ContainerESP;
        Structs::StructureTypesConfig StructureTypes;
        Structs::GlobalESPConfig      GlobalESP;
        Structs::MiscConfig           Misc;
        Structs::MenuThemeConfig      Menu;

        static AppConfig& Get()
        {
            static AppConfig instance;
            return instance;
        }

        template<class F> void VisitAll(F& f)
        {
            { auto s = f.child("Aim");            Visit(Aim, s); }
            { auto s = f.child("Kmbox");          Visit(Kmbox, s); }
            { auto s = f.child("Visuals");        Visit(Visuals, s); }
            { auto s = f.child("PlayerESP");      Visit(PlayerESP, s); }
            { auto s = f.child("DinoESP");        Visit(DinoESP, s); }
            { auto s = f.child("WorldESP");       Visit(WorldESP, s); }
            { auto s = f.child("ContainerESP");   Visit(ContainerESP, s); }
            { auto s = f.child("StructureTypes"); Visit(StructureTypes, s); }
            { auto s = f.child("GlobalESP");      Visit(GlobalESP, s); }
            { auto s = f.child("Misc");           Visit(Misc, s); }
            { auto s = f.child("Menu");           Visit(Menu, s); }
        }

        bool Init(const std::string& configFile = "config.json")
        {
            std::string configDir = "configs";
            if (!std::filesystem::exists(configDir))
            {
                if (!std::filesystem::create_directory(configDir))
                {
                    LOG_ERROR("Could not create config directory: {}", configDir);
                    return false;
                }
            }
            std::string fullPath = configDir + "/" + configFile;
            if (!std::filesystem::exists(fullPath))
            {
                if (!SaveToFile(fullPath))
                {
                    LOG_ERROR("Could not create default config: {}", fullPath);
                    return false;
                }
                LOG_WARN("Created default config file: {}", fullPath);
            }
            return LoadFromFile(fullPath);
        }

        bool SaveToFile(const std::string& fullPath)
        {
            nlohmann::json j;
            JsonWriter w{ j };
            VisitAll(w);

            std::ofstream file(fullPath);
            if (!file.is_open())
            {
                LOG_ERROR("Failed to open file for saving: {}", fullPath);
                return false;
            }
            file << j.dump(4);
            LOG_INFO("Config saved to {}", fullPath);
            return true;
        }

        bool LoadFromFile(const std::string& filename)
        {
            std::ifstream file(filename);
            if (!file.is_open())
            {
                LOG_ERROR("Could not open config file: {}", filename);
                return false;
            }
            nlohmann::json j;
            try { file >> j; }
            catch (nlohmann::json::parse_error& e) {
                LOG_ERROR("JSON parse error: {}", e.what());
                return false;
            }

            JsonReader r{ j };
            VisitAll(r);
            LOG_INFO("Loaded config: {}", filename);
            return true;
        }

        bool DeleteConfigFile(const std::string& filename)
        {
            if (std::filesystem::remove(filename))
            {
                LOG_INFO("Config file deleted: {}", filename);
                return true;
            }
            LOG_ERROR("Failed to delete config file: {}", filename);
            return false;
        }

        std::vector<std::string> ListConfigs(const std::string& directory)
        {
            std::vector<std::string> configs;
            if (!std::filesystem::exists(directory)) return configs;
            for (const auto& entry : std::filesystem::directory_iterator(directory))
            {
                if (entry.is_regular_file() && entry.path().extension() == ".json")
                    configs.push_back(entry.path().filename().string());
            }
            return configs;
        }
    };
}

inline Config::AppConfig& config = Config::AppConfig::Get();
