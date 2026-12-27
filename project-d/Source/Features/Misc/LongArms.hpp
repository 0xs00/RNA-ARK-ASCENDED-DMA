#pragma once
#include <SDK.hpp>
#include <cmath>
#include <thread>
#include <chrono>
#include <algorithm>

namespace LongArms
{
    constexpr float REACH_METERS = 3.3f;

    inline void Loop()
    {
        namespace SPC = ASA::Offsets::AShooterPlayerController;
        uint64_t pcAddr   = 0;
        float    original = 0.f;
        bool     written  = false;

        auto sane = [](float v) { return std::isfinite(v) && v >= 10.f && v <= 100000.f; };
        auto restore = [&] {
            if (written && pcAddr && original > 0.f)
            {
                mem.Write<float>(pcAddr + SPC::MaxUseDistance, original);
                LOG_INFO("LongArms: restored MaxUseDistance={:.0f}", original);
            }
            written = false;
        };

        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (!ProcInfo::DmaInitialized) continue;
            if (!config.Misc.LongArms && !written) continue;

            const uint64_t pc = sdk.LocalPC.Address;
            if (pc != pcAddr)
            {
                pcAddr = pc; original = 0.f; written = false;
            }
            if (!pc) continue;

            const float cur = mem.Read<float>(pc + SPC::MaxUseDistance);
            if (!sane(cur)) continue;
            if (!written) original = cur;

            const auto& M = config.Misc;
            if (M.LongArms && original > 0.f)
            {
                const float desired = REACH_METERS * 100.f;
                if (std::fabs(cur - desired) > 0.5f)
                {
                    mem.Write<float>(pc + SPC::MaxUseDistance, desired);
                    if (!written) LOG_INFO("LongArms: MaxUseDistance {:.0f} -> {:.0f}", original, desired);
                    written = true;
                }
            }
            else if (written)
                restore();
        }
        restore();
    }
}
