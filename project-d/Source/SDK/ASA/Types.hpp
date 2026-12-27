#pragma once
#include "Offsets.hpp"
#include "Memory/Memory.h"


namespace ASA
{
	struct FVector
	{
		double X, Y, Z;

		Vector3 ToFloat() const { return { (float)X, (float)Y, (float)Z }; }
		float DistTo(const FVector& o) const
		{
			double dx = X - o.X, dy = Y - o.Y, dz = Z - o.Z;
			return (float)std::sqrt(dx*dx + dy*dy + dz*dz);
		}
	};

	struct FRotator
	{
		double Pitch, Yaw, Roll;
	};

	template<typename T>
	struct TArray
	{
		uint64_t Data;
		int32_t  Num;
		int32_t  Max;

		static TArray Read(uint64_t addr)
		{
			TArray a{};
			mem.Read(addr, &a, sizeof(a));
			return a;
		}

		template<typename E>
		E ReadElem(int32_t i) const
		{
			if (i < 0 || i >= Num || !Data) return E{};
			return mem.Read<E>(Data + i * sizeof(E));
		}
	};

	class UObject
	{
	public:
		uint64_t Address = 0;
		UObject() = default;
		explicit UObject(uint64_t a) : Address(a) {}
		operator bool() const { return Address != 0; }

		uint64_t Class() const { return mem.Read<uint64_t>(Address + Offsets::UObject::Class); }
		uint32_t NameIndex() const { return mem.Read<uint32_t>(Address + Offsets::UObject::Name); }
	};

	class AActor : public UObject
	{
	public:
		using UObject::UObject;

		uint64_t RootComponent() const
		{
			return mem.Read<uint64_t>(Address + Offsets::AActor::RootComponent);
		}

		FVector GetActorLocation() const
		{
			FVector v{};
			uint64_t root = RootComponent();
			if (!root) return v;
			mem.Read(root + Offsets::USceneComponent::RelativeLocation, &v, sizeof(v));
			return v;
		}
	};

	class APawn : public AActor
	{
	public:
		using AActor::AActor;
		uint64_t PlayerState() const { return mem.Read<uint64_t>(Address + Offsets::APawn::PlayerState); }
		uint64_t Controller()  const { return mem.Read<uint64_t>(Address + Offsets::APawn::Controller); }
	};

	class APlayerController : public AActor
	{
	public:
		using AActor::AActor;
		uint64_t AcknowledgedPawn() const
		{
			return mem.Read<uint64_t>(Address + Offsets::APlayerController::AcknowledgedPawn);
		}
		uint64_t PlayerCameraManager() const
		{
			return mem.Read<uint64_t>(Address + Offsets::APlayerController::PlayerCameraManager);
		}
	};

	class APlayerCameraManager : public AActor
	{
	public:
		using AActor::AActor;

		FVector   Location() const { FVector v{}; mem.Read(Address + Offsets::APlayerCameraManager::PovLocation, &v, sizeof(v)); return v; }
		FRotator  Rotation() const { FRotator r{}; mem.Read(Address + Offsets::APlayerCameraManager::PovRotation, &r, sizeof(r)); return r; }
		float     FOV() const      { return mem.Read<float>(Address + Offsets::APlayerCameraManager::PovFOV); }
	};

	class APrimalCharacter : public APawn
	{
	public:
		using APawn::APawn;

		int32_t TargetingTeam() const
		{
			return mem.Read<int32_t>(Address + Offsets::APrimalCharacter::TargetingTeam);
		}
		uint64_t StatusComponent() const
		{
			return mem.Read<uint64_t>(Address + Offsets::APrimalCharacter::CharacterStatusComp);
		}
		uint64_t Mesh() const
		{
			return mem.Read<uint64_t>(Address + Offsets::APrimalCharacter::Mesh);
		}
		bool IsDead() const
		{
			return (mem.Read<uint8_t>(Address + Offsets::APrimalCharacter::bIsDead) & 0x1) != 0;
		}

		float CurrentHealth() const
		{
			uint64_t sc = StatusComponent();
			if (!sc) return 0.f;
			return mem.Read<float>(sc + Offsets::UPrimalCharacterStatusComponent::CurrentHealth);
		}
		float MaxHealth() const
		{
			uint64_t sc = StatusComponent();
			if (!sc) return 0.f;
			return mem.Read<float>(sc + Offsets::UPrimalCharacterStatusComponent::MaxHealth);
		}
		float CurrentTorpidity() const
		{
			uint64_t sc = StatusComponent();
			if (!sc) return 0.f;
			return mem.Read<float>(sc + Offsets::UPrimalCharacterStatusComponent::CurrentTorpidity);
		}
		float MaxTorpidity() const
		{
			uint64_t sc = StatusComponent();
			if (!sc) return 0.f;
			return mem.Read<float>(sc + Offsets::UPrimalCharacterStatusComponent::MaxTorpidity);
		}
	};

	class ULevel
	{
	public:
		uint64_t Address = 0;
		ULevel() = default;
		explicit ULevel(uint64_t a) : Address(a) {}
		operator bool() const { return Address != 0; }

		TArray<uint64_t> Actors() const
		{
			return TArray<uint64_t>::Read(Address + Offsets::ULevel::Actors);
		}
	};

	class UWorld
	{
	public:
		uint64_t Address = 0;
		UWorld() = default;
		explicit UWorld(uint64_t a) : Address(a) {}
		operator bool() const { return Address != 0; }

		uint64_t PersistentLevel() const
		{
			return mem.Read<uint64_t>(Address + Offsets::UWorld::PersistentLevel);
		}
		uint64_t GameState() const
		{
			return mem.Read<uint64_t>(Address + Offsets::UWorld::GameState);
		}
		uint64_t OwningGameInstance() const
		{
			return mem.Read<uint64_t>(Address + Offsets::UWorld::OwningGameInstance);
		}

		uint64_t GetLocalPlayerController() const
		{
			uint64_t gi = OwningGameInstance();
			if (!gi) return 0;
			TArray<uint64_t> lps = TArray<uint64_t>::Read(gi + Offsets::UGameInstance::LocalPlayers);
			if (lps.Num <= 0 || !lps.Data) return 0;
			uint64_t localPlayer = mem.Read<uint64_t>(lps.Data);
			if (!localPlayer) return 0;
			return mem.Read<uint64_t>(localPlayer + Offsets::ULocalPlayer::PlayerController);
		}
	};
}
