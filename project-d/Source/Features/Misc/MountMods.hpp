#pragma once
#include <SDK.hpp>
#include "ASA/ClassFilter.hpp"
#include <array>
#include <cmath>
#include <thread>
#include <chrono>

namespace MountMods
{
    constexpr float TURN_RATE_MULT = 10.0f;

    constexpr std::array<uintptr_t, 5> kRotModOffsets = {
        ASA::Offsets::APrimalDinoCharacter::RiderRotationRateModifier,
        ASA::Offsets::APrimalDinoCharacter::WalkingRotationRateModifier,
        ASA::Offsets::APrimalDinoCharacter::TamedRunningRotationRateModifier,
        ASA::Offsets::APrimalDinoCharacter::FlyingForceRotationRateModifier,
        ASA::Offsets::APrimalDinoCharacter::SwimmingRotationRateModifier,
    };

    inline bool PawnIsMountedDino(uint64_t pawn)
    {
        if (!pawn) return false;
        return ASA::ClassFilter::LooksLikeDinoChain(mem.Read<uint64_t>(pawn + ASA::Offsets::UObject::Class));
    }

    inline void Loop()
    {
        namespace DO = ASA::Offsets::APrimalDinoCharacter;

        uint64_t cachedDino = 0;
        std::array<float, kRotModOffsets.size()> origMults{};
        uint8_t  origPrevByte = 0;
        bool     written     = false;

        auto saneSnap = [](float v) { return std::isfinite(v) && v >= 0.f && v < 10000.f; };

        auto restore = [&] {
            if (!written || !cachedDino) { written = false; return; }
            for (size_t k = 0; k < kRotModOffsets.size(); ++k)
                if (saneSnap(origMults[k]))
                    mem.Write<float>(cachedDino + kRotModOffsets[k], origMults[k]);
            mem.Write<uint8_t>(cachedDino + DO::bPreventRotationRateModifierByte, origPrevByte);
            LOG_INFO("InstantTurn: restored on 0x{:X} Rider={:.2f} Walk={:.2f} Run={:.2f} Fly={:.2f} Swim={:.2f}",
                     cachedDino, origMults[0], origMults[1], origMults[2], origMults[3], origMults[4]);
            written = false;
        };

        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (!ProcInfo::DmaInitialized) continue;
            if (!config.Misc.InstantTurn && !written) continue;

            const uint64_t pawn = sdk.LocalChar.Address;
            if (!pawn)
            {
                if (written) { LOG_INFO("InstantTurn: localChar=0 — restoring."); restore(); }
                cachedDino = 0;
                continue;
            }

            if (!PawnIsMountedDino(pawn))
            {
                if (written) { LOG_INFO("InstantTurn: dismounted — restoring."); restore(); }
                cachedDino = 0;
                continue;
            }

            if (cachedDino != pawn)
            {
                restore();
                cachedDino = pawn;
            }

            if (!config.Misc.InstantTurn)
            {
                if (written) restore();
                continue;
            }

            if (!written)
            {
                for (size_t k = 0; k < kRotModOffsets.size(); ++k)
                    origMults[k] = mem.Read<float>(cachedDino + kRotModOffsets[k]);
                origPrevByte = mem.Read<uint8_t>(cachedDino + DO::bPreventRotationRateModifierByte);
                bool allSane = true;
                for (size_t k = 0; k < kRotModOffsets.size(); ++k)
                    if (!saneSnap(origMults[k])) { allSane = false; break; }
                if (!allSane)
                {
                    LOG_INFO("InstantTurn: refused — insane snapshot on 0x{:X}", cachedDino);
                    cachedDino = 0;
                    continue;
                }
            }

            for (size_t k = 0; k < kRotModOffsets.size(); ++k)
                mem.Write<float>(cachedDino + kRotModOffsets[k], TURN_RATE_MULT);
            if (origPrevByte & DO::bPreventRotationRateModifierMask)
            {
                const uint8_t cleared = (uint8_t)(origPrevByte & ~DO::bPreventRotationRateModifierMask);
                mem.Write<uint8_t>(cachedDino + DO::bPreventRotationRateModifierByte, cleared);
            }
            if (!written)
                LOG_INFO("InstantTurn: wrote {:.1f}x on dino 0x{:X} orig Rider={:.2f} preventByte=0x{:02X}",
                         TURN_RATE_MULT, cachedDino, origMults[0], origPrevByte);
            written = true;
        }
        restore();
    }
}
