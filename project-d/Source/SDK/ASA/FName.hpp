#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>

#include "Globals.hpp"
#include "Memory/Memory.h"


namespace ASA::FName
{
    inline std::mutex                                    s_mx;
    inline std::unordered_map<uint32_t, std::string>     s_cache;
    inline std::unordered_map<uint32_t, uint64_t>        s_blockPtrs;
    inline std::atomic<bool>                             s_ready{false};

    inline uint64_t BlockPtr(uint32_t block_idx)
    {
        {
            std::lock_guard lk(s_mx);
            auto it = s_blockPtrs.find(block_idx);
            if (it != s_blockPtrs.end()) return it->second;
        }
        if (!Globals::GNames) return 0;
        uint64_t bp = 0;
        if (!mem.Read(Globals::GNames + 0x10 + uint64_t(block_idx) * 8, &bp, sizeof(bp))) return 0;
        if (bp < 0x10000ull || bp >= 0x7FFF'FFFF'FFFFull) return 0;
        s_ready.store(true);
        std::lock_guard lk(s_mx);
        s_blockPtrs.emplace(block_idx, bp);
        return bp;
    }

    inline std::string Resolve(uint32_t comparisonIndex)
    {
        if (!comparisonIndex) return "None";
        {
            std::lock_guard lk(s_mx);
            auto it = s_cache.find(comparisonIndex);
            if (it != s_cache.end()) return it->second;
        }
        const uint32_t idx       = comparisonIndex & 0x1FFFFFFFu;
        const uint32_t block_idx = (idx >> 16) & 0x1FFFu;
        const uint32_t offset_in_block = idx & 0xFFFFu;

        const uint64_t block_ptr = BlockPtr(block_idx);
        if (!block_ptr) return {};

        const uint64_t entry_addr = block_ptr + uint64_t(offset_in_block) * 2;

        uint16_t header = 0;
        if (!mem.Read(entry_addr, &header, sizeof(header))) return {};
        const bool     is_wide = (header & 1) != 0;
        const uint32_t len     = header >> 6;
        if (len == 0 || len > 1024) return {};

        std::string out;
        if (is_wide)
        {
            wchar_t wbuf[1024]{};
            if (!mem.Read(entry_addr + 2, wbuf, len * sizeof(wchar_t))) return {};
            int bytes = WideCharToMultiByte(CP_UTF8, 0, wbuf, (int)len, nullptr, 0, nullptr, nullptr);
            if (bytes <= 0) return {};
            out.resize((size_t)bytes);
            WideCharToMultiByte(CP_UTF8, 0, wbuf, (int)len, out.data(), bytes, nullptr, nullptr);
        }
        else
        {
            char buf[1024]{};
            if (!mem.Read(entry_addr + 2, buf, len)) return {};
            out.assign(buf, len);
        }

        std::lock_guard lk(s_mx);
        s_cache.emplace(comparisonIndex, out);
        return out;
    }

    inline bool Ready() { return s_ready.load(); }
}
