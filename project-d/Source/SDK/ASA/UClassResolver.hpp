#pragma once
#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "ClassMap.hpp"
#include "FName.hpp"
#include "Memory/Memory.h"


namespace ASA::UClassResolver
{
    inline std::mutex                                     s_mx;
    inline std::unordered_map<uint64_t, std::string>      s_runtimeToName;
    inline std::atomic<bool>                              s_ready{false};
    inline std::atomic<int>                               s_resolvedCount{0};

    inline bool Resolve()
    {
        if (!Globals::ClientBase) return false;

        constexpr size_t N = g_UClassRegistryCount;
        if (N == 0) return false;

        std::vector<uint64_t> values(N, 0);

        auto h = mem.CreateScatterHandle();
        if (!h) return false;
        for (size_t i = 0; i < N; ++i)
        {
            const uint64_t slot = Globals::ClientBase + g_UClassRegistry[i].rva;
            mem.AddScatterReadRequest(h, slot, &values[i], sizeof(uint64_t));
        }
        mem.ExecuteReadScatter(h);
        mem.CloseScatterHandle(h);

        std::unordered_map<uint64_t, std::string> map;
        map.reserve(N);
        int resolved = 0;
        for (size_t i = 0; i < N; ++i)
        {
            uint64_t cls = values[i];
            if (cls < 0x10000ull || cls >= 0x7FFF'FFFF'FFFFull) continue;
            if (map.emplace(cls, g_UClassRegistry[i].name).second) ++resolved;
        }

        {
            std::lock_guard lk(s_mx);
            s_runtimeToName = std::move(map);
        }
        s_resolvedCount = resolved;
        s_ready = true;
        return resolved > 0;
    }

    inline std::string Lookup(uint64_t cls)
    {
        if (!s_ready || !cls) return {};
        std::lock_guard lk(s_mx);
        auto it = s_runtimeToName.find(cls);
        return (it == s_runtimeToName.end()) ? std::string{} : it->second;
    }

    inline void Prewarm(const std::vector<uint64_t>& classes)
    {
        if (!s_ready || classes.empty()) return;

        constexpr int      MAX_DEPTH    = 10;
        constexpr uint64_t SUPER_OFFSET = 0x40;
        constexpr uint64_t NAME_OFFSET  = 0x18;

        std::vector<uint64_t> roots;
        roots.reserve(classes.size());
        {
            std::lock_guard lk(s_mx);
            std::vector<uint64_t> uniq = classes;
            std::sort(uniq.begin(), uniq.end());
            uniq.erase(std::unique(uniq.begin(), uniq.end()), uniq.end());
            for (uint64_t c : uniq)
                if (c && !s_runtimeToName.count(c)) roots.push_back(c);
        }
        if (roots.empty()) return;

        std::vector<uint32_t> nameIndices(roots.size(), 0);
        if (Globals::GNames)
        {
            auto h = mem.CreateScatterHandle();
            if (h)
            {
                for (size_t i = 0; i < roots.size(); ++i)
                    mem.AddScatterReadRequest(h, roots[i] + NAME_OFFSET,
                                              &nameIndices[i], sizeof(uint32_t));
                mem.ExecuteReadScatter(h);
                mem.CloseScatterHandle(h);
            }
        }

        std::vector<uint64_t> unresolved;
        unresolved.reserve(roots.size());
        for (size_t i = 0; i < roots.size(); ++i)
        {
            std::string nm;
            if (nameIndices[i]) nm = ASA::FName::Resolve(nameIndices[i]);
            if (!nm.empty() && nm != "None")
            {
                std::lock_guard lk(s_mx);
                s_runtimeToName[roots[i]] = std::move(nm);
            }
            else
            {
                unresolved.push_back(roots[i]);
            }
        }
        if (unresolved.empty()) return;

        std::vector<uint64_t> probe = unresolved;
        std::vector<uint64_t> current = unresolved;
        for (int depth = 0; depth < MAX_DEPTH && !probe.empty(); ++depth)
        {
            std::vector<size_t> survivors;
            survivors.reserve(probe.size());
            {
                std::lock_guard lk(s_mx);
                for (size_t i = 0; i < probe.size(); ++i)
                {
                    auto it = s_runtimeToName.find(probe[i]);
                    if (it != s_runtimeToName.end() && !it->second.empty())
                        s_runtimeToName[current[i]] = it->second;
                    else
                        survivors.push_back(i);
                }
            }
            if (survivors.empty()) break;

            std::vector<uint64_t> supers(survivors.size(), 0);
            auto h = mem.CreateScatterHandle();
            if (!h) break;
            for (size_t k = 0; k < survivors.size(); ++k)
                mem.AddScatterReadRequest(h, probe[survivors[k]] + SUPER_OFFSET,
                                          &supers[k], sizeof(uint64_t));
            mem.ExecuteReadScatter(h);
            mem.CloseScatterHandle(h);

            std::vector<uint64_t> nextProbe, nextRoots;
            nextProbe.reserve(survivors.size());
            nextRoots.reserve(survivors.size());
            for (size_t k = 0; k < survivors.size(); ++k)
            {
                const uint64_t s = supers[k];
                if (s < 0x10000ull || s >= 0x7FFF'FFFF'FFFFull) continue;
                if (s == probe[survivors[k]]) continue;
                nextProbe.push_back(s);
                nextRoots.push_back(current[survivors[k]]);
            }
            probe = std::move(nextProbe);
            current = std::move(nextRoots);
        }

        std::lock_guard lk(s_mx);
        for (uint64_t r : current)
            s_runtimeToName.emplace(r, std::string{});
    }

    inline uint64_t FindNative(std::string_view name)
    {
        if (!Globals::ClientBase) return 0;
        for (size_t i = 0; i < g_UClassRegistryCount; ++i)
            if (name == g_UClassRegistry[i].name)
                return mem.Read<uint64_t>(Globals::ClientBase + g_UClassRegistry[i].rva);
        return 0;
    }

    inline int ResolvedCount() { return s_resolvedCount.load(); }
    inline bool Ready()        { return s_ready.load();        }
}
