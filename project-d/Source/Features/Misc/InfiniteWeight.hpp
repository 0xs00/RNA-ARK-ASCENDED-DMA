#pragma once
#include <SDK.hpp>
#include <cmath>
#include <thread>
#include <chrono>

namespace InfiniteWeight
{
    constexpr float WRITE_VALUE = 100000.f;

    inline void Loop()
    {
        namespace SC = ASA::Offsets::UPrimalCharacterStatusComponent;
        constexpr uintptr_t kMaxWeight = SC::MaxStatusValues + SC::WeightIndex * sizeof(float);

        uint64_t scAddr   = 0;
        float    original = 0.f;
        bool     written  = false;

        auto sane = [](float v) { return std::isfinite(v) && v >= 1.f && v <= 10'000'000.f; };
        auto restore = [&] {
            if (written && scAddr && original > 0.f)
            {
                mem.Write<float>(scAddr + kMaxWeight, original);
                LOG_INFO("InfiniteWeight: restored max weight = {:.1f}", original);
            }
            written = false;
        };

        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (!ProcInfo::DmaInitialized) continue;
            if (!config.Misc.InfiniteWeight && !written) continue;

            const uint64_t pawn = sdk.LocalChar.Address;
            const uint64_t sc = pawn ? mem.Read<uint64_t>(pawn + ASA::Offsets::APrimalCharacter::CharacterStatusComp) : 0;
            if (sc != scAddr)
            {
                scAddr = sc; original = 0.f; written = false;
            }
            if (!sc) continue;

            const float cur = mem.Read<float>(sc + kMaxWeight);
            if (!sane(cur)) continue;
            if (!written) original = cur;

            if (config.Misc.InfiniteWeight && original > 0.f)
            {
                if (std::fabs(cur - WRITE_VALUE) > 0.5f)
                {
                    if (written) original = cur;
                    mem.Write<float>(sc + kMaxWeight, WRITE_VALUE);
                    if (!written) LOG_INFO("InfiniteWeight: max weight {:.1f} -> {:.0f}", original, WRITE_VALUE);
                    written = true;
                }
            }
            else if (written)
                restore();
        }
        restore();
    }
}
