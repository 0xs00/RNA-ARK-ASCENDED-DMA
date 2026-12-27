#pragma once
#include <cctype>
#include <cstdint>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include "FName.hpp"
#include "Memory/Memory.h"


namespace ASA::PropertyWalker
{
    struct Prop
    {
        std::string name;
        int32_t     offset;
        int32_t     elementSize;
        int32_t     arrayDim;
    };

    struct Layout { uintptr_t next, name, arrayDim, elemSize, offset; };
    inline constexpr Layout kLayouts[] = {
        { 0x18, 0x20, 0x30, 0x34, 0x44 },
        { 0x20, 0x28, 0x38, 0x3C, 0x4C },
    };
    inline int g_layout = -1;

    inline bool LooksLikeName(const std::string& s)
    {
        if (s.empty() || s.size() > 96 || s == "None") return false;
        for (char c : s)
            if (!(std::isalnum((unsigned char)c) || c == '_')) return false;
        return true;
    }

    inline void Calibrate(uint64_t firstField)
    {
        for (int L = 0; L < (int)std::size(kLayouts) && g_layout < 0; ++L)
        {
            const auto& lay = kLayouts[L];
            uint64_t f = firstField;
            int good = 0, seen = 0;
            for (; f && seen < 6; ++seen)
            {
                const std::string nm = FName::Resolve(mem.Read<uint32_t>(f + lay.name));
                const int32_t es = mem.Read<int32_t>(f + lay.elemSize);
                if (LooksLikeName(nm) && es > 0 && es <= 0x10000) ++good;
                const uint64_t nx = mem.Read<uint64_t>(f + lay.next);
                if (nx == f) break;
                f = nx;
            }
            if (seen > 0 && good == seen) g_layout = L;
        }
    }

    inline std::vector<Prop> Walk(uint64_t cls, int maxSuper = 6, int maxPerLevel = 400)
    {
        constexpr uintptr_t STRUCT_SUPER     = 0x40;
        constexpr uintptr_t STRUCT_CHILDPROP = 0x50;

        std::vector<Prop> out;
        out.reserve(64);

        uint64_t cur = cls;
        for (int lvl = 0; lvl < maxSuper && cur; ++lvl)
        {
            uint64_t fld = 0;
            if (!mem.Read(cur + STRUCT_CHILDPROP, &fld, sizeof(fld))) break;
            if (fld && g_layout < 0) Calibrate(fld);
            if (g_layout < 0) { if (fld) break; }
            const Layout& lay = kLayouts[g_layout < 0 ? 0 : g_layout];
            int counter = 0;
            while (fld && counter < maxPerLevel)
            {
                uint32_t nameIdx = 0;
                mem.Read(fld + lay.name, &nameIdx, sizeof(nameIdx));
                int32_t off = 0, elemSize = 0, arrDim = 0;
                mem.Read(fld + lay.offset,   &off,      sizeof(off));
                mem.Read(fld + lay.elemSize, &elemSize, sizeof(elemSize));
                mem.Read(fld + lay.arrayDim, &arrDim,   sizeof(arrDim));

                std::string nm = FName::Resolve(nameIdx);
                if (LooksLikeName(nm))
                    out.push_back({ std::move(nm), off, elemSize, arrDim });

                uint64_t nx = 0;
                mem.Read(fld + lay.next, &nx, sizeof(nx));
                if (nx == fld) break;
                fld = nx;
                ++counter;
            }
            uint64_t super = 0;
            if (!mem.Read(cur + STRUCT_SUPER, &super, sizeof(super))) break;
            if (!super || super == cur) break;
            cur = super;
        }
        return out;
    }
}
