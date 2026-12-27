#pragma once
#include <SDK.hpp>
#include <cmath>
#include <thread>
#include <chrono>
#include <algorithm>

namespace Ghost
{
    struct Key { const char* name; int vk; };
    inline constexpr Key Keys[] = {
        { "None (on while enabled)", 0 }, { "F5", VK_F5 }, { "F6", VK_F6 }, { "F7", VK_F7 }, { "F8", VK_F8 },
        { "Mouse 4", VK_XBUTTON1 }, { "Mouse 5", VK_XBUTTON2 }, { "Caps Lock", VK_CAPITAL },
        { "Home", VK_HOME }, { "Numpad 0", VK_NUMPAD0 },
    };
    inline constexpr int KeyCount = int(sizeof(Keys) / sizeof(Keys[0]));

    inline std::atomic<bool> Active{ false };
    inline std::atomic<bool>  KeyDown{ false };
    inline std::atomic<bool>  Want{ false };
    inline std::atomic<int>   Mode{ -1 };
    inline std::atomic<float> FlySpeed{ 0.f };
    inline std::atomic<int>   Collision{ -1 };
    inline std::atomic<int>   CheatFly{ -1 };
    inline std::atomic<int>   ReplMove{ -1 };

    inline void Loop()
    {
        namespace CMC = ASA::Offsets::UCharacterMovementComponent;
        namespace AB  = ASA::Offsets::AActorBits;

        uint64_t pawnAddr   = 0;
        uint64_t cmcAddr    = 0;
        bool     on         = false;
        bool     keyWasDown = false;
        uint8_t  origCollision = AB::bActorEnableCollision;
        uint8_t  origCheatFly  = 0;
        uint8_t  origReplMove  = AB::bReplicateMovement;
        float    origFlySpeed  = 0.f;
        uint32_t idleTick      = 0;

        auto release = [&] {
            if (on && pawnAddr && cmcAddr)
            {
                const uint8_t ab = mem.Read<uint8_t>(pawnAddr + AB::CollisionByte);
                mem.Write<uint8_t>(pawnAddr + AB::CollisionByte, uint8_t((ab & ~AB::bActorEnableCollision) | origCollision));
                const uint8_t rb = mem.Read<uint8_t>(pawnAddr + AB::ReplMoveByte);
                mem.Write<uint8_t>(pawnAddr + AB::ReplMoveByte, uint8_t((rb & ~AB::bReplicateMovement) | origReplMove));
                const uint8_t fb = mem.Read<uint8_t>(cmcAddr + CMC::FlagsByte);
                mem.Write<uint8_t>(cmcAddr + CMC::FlagsByte, uint8_t((fb & ~CMC::bCheatFlying) | origCheatFly));
                if (origFlySpeed > 0.f) mem.Write<float>(cmcAddr + CMC::MaxFlySpeed, origFlySpeed);
                if (mem.Read<uint8_t>(cmcAddr + CMC::MovementMode) == CMC::MOVE_Flying)
                    mem.Write<uint8_t>(cmcAddr + CMC::MovementMode, CMC::MOVE_Falling);
                LOG_INFO("Ghost: off, collision / flying / replication restored");
            }
            on = false;
            Active = false;
        };

        while (Globals::Running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            if (!ProcInfo::DmaInitialized) continue;

            auto& M = config.Misc;
            const int ki = std::clamp(M.GhostKey, 0, KeyCount - 1);
            const bool down = Keys[ki].vk && Input::Down(Keys[ki].vk);
            if (down && !keyWasDown)
            {
                M.Ghost = !M.Ghost;
                LOG_INFO("Ghost: key {} -> {}", Keys[ki].name, M.Ghost ? "ON" : "OFF");
            }
            keyWasDown = down;
            KeyDown = down;
            const bool want = M.Ghost;
            Want = want;
            if (!want && !on && (++idleTick % 20) != 0) continue;

            const uint64_t pawn = sdk.LocalPC.Address
                ? mem.Read<uint64_t>(sdk.LocalPC.Address + ASA::Offsets::APlayerController::AcknowledgedPawn) : 0;
            const uint64_t cmc = pawn ? mem.Read<uint64_t>(pawn + ASA::Offsets::ACharacter::CharacterMovement) : 0;
            if (pawn != pawnAddr || cmc != cmcAddr)
            {
                on = false; Active = false; M.Ghost = false;
                pawnAddr = pawn; cmcAddr = cmc;
            }
            if (!pawn || !cmc) { Mode = -1; Collision = -1; CheatFly = -1; ReplMove = -1; continue; }

            {
                const uint8_t ab0 = mem.Read<uint8_t>(pawn + AB::CollisionByte);
                const uint8_t fb0 = mem.Read<uint8_t>(cmc + CMC::FlagsByte);
                const uint8_t rb0 = mem.Read<uint8_t>(pawn + AB::ReplMoveByte);
                Mode      = mem.Read<uint8_t>(cmc + CMC::MovementMode);
                FlySpeed  = mem.Read<float>(cmc + CMC::MaxFlySpeed);
                Collision = (ab0 & AB::bActorEnableCollision) ? 1 : 0;
                CheatFly  = (fb0 & CMC::bCheatFlying) ? 1 : 0;
                ReplMove  = (rb0 & AB::bReplicateMovement) ? 1 : 0;
            }

            if (!want)
            {
                if (on) release();
                continue;
            }

            const uint8_t mode = mem.Read<uint8_t>(cmc + CMC::MovementMode);
            const float   fly  = mem.Read<float>(cmc + CMC::MaxFlySpeed);
            if (mode > 6 || !std::isfinite(fly) || fly < 0.f || fly > 100000.f) continue;

            const uint8_t ab = mem.Read<uint8_t>(pawn + AB::CollisionByte);
            const uint8_t fb = mem.Read<uint8_t>(cmc + CMC::FlagsByte);
            const uint8_t rb = mem.Read<uint8_t>(pawn + AB::ReplMoveByte);
            if (!on)
            {
                origCollision = ab & AB::bActorEnableCollision;
                origCheatFly  = fb & CMC::bCheatFlying;
                origReplMove  = rb & AB::bReplicateMovement;
                origFlySpeed  = fly;
                on = true; Active = true;
                LOG_INFO("Ghost: on (mode {} fly {:.0f} collision {} replMove {})",
                         mode, fly, origCollision ? 1 : 0, origReplMove ? 1 : 0);
            }

            if (ab & AB::bActorEnableCollision)
                mem.Write<uint8_t>(pawn + AB::CollisionByte, uint8_t(ab & ~AB::bActorEnableCollision));
            if (rb & AB::bReplicateMovement)
                mem.Write<uint8_t>(pawn + AB::ReplMoveByte, uint8_t(rb & ~AB::bReplicateMovement));
            if (!(fb & CMC::bCheatFlying))
                mem.Write<uint8_t>(cmc + CMC::FlagsByte, uint8_t(fb | CMC::bCheatFlying));
            if (mode != CMC::MOVE_Flying)
                mem.Write<uint8_t>(cmc + CMC::MovementMode, CMC::MOVE_Flying);
            const float speed = std::clamp(M.GhostSpeed, 1.f, 200.f) * 100.f;
            if (std::fabs(fly - speed) > 0.5f)
                mem.Write<float>(cmc + CMC::MaxFlySpeed, speed);
        }
        release();
    }
}
