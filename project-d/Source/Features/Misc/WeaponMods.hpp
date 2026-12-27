#pragma once
#include <SDK.hpp>
#include "ASA/PropertyWalker.hpp"
#include <cmath>
#include <thread>
#include <chrono>
#include <unordered_map>

namespace WeaponMods
{
    inline std::atomic<uint64_t> Weapon{ 0 };
    inline std::atomic<bool>     HasHeat{ false };
    inline std::atomic<float>    Heat{ 0.f };

    struct HeatOffsets { int32_t perShot = 0, amount = 0, local = 0, replicated = 0; };

    inline HeatOffsets FindHeat(uint64_t cls)
    {
        HeatOffsets h;
        for (const auto& p : ASA::PropertyWalker::Walk(cls, 1))
        {
            if (p.elementSize != 8) continue;
            if (p.name == "OverheatAmountPerShot")           h.perShot    = p.offset;
            else if (p.name == "OverheatingAmount")          h.amount     = p.offset;
            else if (p.name == "LocalOverheatingAmount")     h.local      = p.offset;
            else if (p.name == "LastReplicatedOverheatingAmount") h.replicated = p.offset;
        }
        return h;
    }

    struct Field { uintptr_t off; bool recoil; };
    inline constexpr Field kFields[] = {
        { ASA::Offsets::AShooterWeapon::GlobalFireCameraShakeScale,          true  },
        { ASA::Offsets::AShooterWeapon::GlobalFireCameraShakeScaleTargeting, true  },
        { ASA::Offsets::AShooterWeapon::FiringSpreadIncrement,               true  },
        { ASA::Offsets::AShooterWeapon::CurrentFiringSpread,                 true  },
        { ASA::Offsets::AShooterWeapon::AimDriftYawAngle,                    false },
        { ASA::Offsets::AShooterWeapon::AimDriftPitchAngle,                  false },
    };
    inline constexpr size_t kCount = sizeof(kFields) / sizeof(kFields[0]);

    inline void Loop()
    {
        uint64_t wpn = 0;
        float    orig[kCount]{};
        bool     written[kCount]{};

        std::unordered_map<uint64_t, HeatOffsets> heatByClass;
        HeatOffsets heat;
        double   origPerShot = 0.0;
        bool     perShotWritten = false;

        auto sane = [](float v) { return std::isfinite(v) && v >= 0.f && v <= 1000.f; };
        auto saneD = [](double v) { return std::isfinite(v) && v >= 0.0 && v <= 100000.0; };
        auto restoreField = [&](size_t i) {
            if (written[i] && wpn) mem.Write<float>(wpn + kFields[i].off, orig[i]);
            written[i] = false;
        };
        auto restorePerShot = [&] {
            if (perShotWritten && wpn && heat.perShot) mem.Write<double>(wpn + heat.perShot, origPerShot);
            perShotWritten = false;
        };

        uint32_t idleTick = 0;
        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!ProcInfo::DmaInitialized) continue;
            {
                const auto& M0 = config.Misc;
                bool ours = perShotWritten;
                for (size_t i = 0; i < kCount; ++i) ours = ours || written[i];
                if (!M0.NoRecoil && !M0.NoSway && !M0.NoOverheat && !ours && (++idleTick % 10) != 0) continue;
            }

            const uint64_t pc   = sdk.LocalPC.Address;
            const uint64_t pawn = pc ? mem.Read<uint64_t>(pc + ASA::Offsets::APlayerController::AcknowledgedPawn) : 0;
            const uint64_t cur  = pawn ? mem.Read<uint64_t>(pawn + ASA::Offsets::AShooterCharacter::CurrentWeapon) : 0;
            if (cur != wpn)
            {
                wpn = cur;
                for (size_t i = 0; i < kCount; ++i) written[i] = false;
                perShotWritten = false;
                heat = {};
                if (wpn)
                {
                    const uint64_t cls = mem.Read<uint64_t>(wpn + ASA::Offsets::UObject::Class);
                    auto it = heatByClass.find(cls);
                    if (it == heatByClass.end() && cls)
                    {
                        it = heatByClass.emplace(cls, FindHeat(cls)).first;
                        if (it->second.perShot)
                            LOG_INFO("WeaponMods: overheat vars perShot=+0x{:X} amount=+0x{:X} local=+0x{:X} repl=+0x{:X}",
                                it->second.perShot, it->second.amount, it->second.local, it->second.replicated);
                    }
                    if (it != heatByClass.end()) heat = it->second;
                }
            }
            Weapon = wpn;
            HasHeat = heat.perShot != 0;
            if (!wpn) continue;

            const auto& M = config.Misc;
            if (heat.amount) Heat = float(mem.Read<double>(wpn + heat.amount));
            if (heat.perShot)
            {
                if (M.NoOverheat)
                {
                    const double ps = mem.Read<double>(wpn + heat.perShot);
                    if (saneD(ps))
                    {
                        if (!perShotWritten) { origPerShot = ps; perShotWritten = true; }
                        if (ps != 0.0) mem.Write<double>(wpn + heat.perShot, 0.0);
                        for (int32_t off : { heat.amount, heat.local, heat.replicated })
                        {
                            if (!off) continue;
                            const double v = mem.Read<double>(wpn + off);
                            if (saneD(v) && v != 0.0) mem.Write<double>(wpn + off, 0.0);
                        }
                    }
                }
                else restorePerShot();
            }
            for (size_t i = 0; i < kCount; ++i)
            {
                const bool want = kFields[i].recoil ? M.NoRecoil : M.NoSway;
                if (!want) { restoreField(i); continue; }
                const float v = mem.Read<float>(wpn + kFields[i].off);
                if (!sane(v)) continue;
                if (!written[i]) { orig[i] = v; written[i] = true; }
                if (v != 0.f) mem.Write<float>(wpn + kFields[i].off, 0.f);
            }
        }
        for (size_t i = 0; i < kCount; ++i) restoreField(i);
        restorePerShot();
    }
}
