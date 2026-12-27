#pragma once


namespace ASA::Offsets
{
	namespace UObject
	{
		constexpr uintptr_t VTable              = 0x00;
		constexpr uintptr_t ObjectFlags         = 0x08;
		constexpr uintptr_t InternalIndex       = 0x0C;
		constexpr uintptr_t Class               = 0x10;
		constexpr uintptr_t Name                = 0x18;
		constexpr uintptr_t Outer               = 0x20;
	}

	namespace UStruct
	{
		constexpr uintptr_t SuperStruct         = 0x40;
		constexpr uintptr_t Size                = 0x58;
	}

	namespace UClass
	{
		constexpr uintptr_t ClassDefaultObject  = 0x118;
	}

	namespace FName
	{
		constexpr uintptr_t ComparisonIndex     = 0x00;
		constexpr uintptr_t Number              = 0x04;
	}

	namespace GObjectArray
	{
		constexpr uintptr_t Objects             = 0x00;
		constexpr uintptr_t NumElements         = 0x08;
		constexpr uint32_t  ElementsPerChunk    = 0x10000;
	}
	namespace FUObjectItem
	{
		constexpr uintptr_t Flags               = 0x04;
		constexpr uintptr_t Object              = 0x08;
		constexpr uintptr_t SerialNumber        = 0x10;
		constexpr uintptr_t ItemSize            = 0x18;
		constexpr uint32_t  DeadFlags           = 0x10200000;
	}

	namespace UPrimalActor
	{
		constexpr uintptr_t LastEnterStasisTime  = 0x0160;
		constexpr uintptr_t LastExitStasisTime   = 0x0168;
		constexpr uintptr_t OriginalCreationTime = 0x0170;
		constexpr uintptr_t StasisByte           = 0x01E4;
		constexpr uint8_t   bStasised            = 0x08;
	}

	namespace AActor
	{
		constexpr uintptr_t RootComponent       = 0x03A8;
		constexpr uintptr_t TargetingTeam       = 0x01A8;
	}

	namespace USceneComponent
	{
		constexpr uintptr_t AttachChildren      = 0x0120;
		constexpr uintptr_t BoundsOrigin        = 0x0148;
		constexpr uintptr_t BoundsExtent        = 0x0160;
		constexpr uintptr_t RelativeLocation    = 0x0180;
		constexpr uintptr_t RelativeRotation    = 0x0198;
		constexpr uintptr_t RelativeScale3D     = 0x01B0;
		constexpr uintptr_t ComponentVelocity   = 0x01C8;
	}

	namespace ULevel
	{
		constexpr uintptr_t Actors              = 0x00A0;
		constexpr uintptr_t OwningWorld         = 0x01A8;
	}

	namespace UWorld
	{
		constexpr uintptr_t PersistentLevel     = 0x0300;
		constexpr uintptr_t NetDriver           = 0x0308;
		constexpr uintptr_t GameState           = 0x0480;
		constexpr uintptr_t Levels              = 0x0498;
		constexpr uintptr_t OwningGameInstance  = 0x04F8;
	}

	namespace UGameInstance
	{
		constexpr uintptr_t LocalPlayers        = 0x0038;
	}

	namespace UPlayer
	{
		constexpr uintptr_t PlayerController    = 0x0030;
	}

	namespace ULocalPlayer
	{
		constexpr uintptr_t PlayerController    = 0x0030;
		constexpr uintptr_t ViewportClient      = 0x0080;
		constexpr uintptr_t ViewportClientOverride = 0x02F0;
	}

	namespace APawn
	{
		constexpr uintptr_t PlayerState         = 0x04B8;
		constexpr uintptr_t Controller          = 0x04C8;
	}

	namespace APlayerController
	{
		constexpr uintptr_t AcknowledgedPawn    = 0x0550;
		constexpr uintptr_t PlayerCameraManager = 0x0568;
	}

	namespace APlayerCameraManager
	{
		constexpr uintptr_t DefaultFOV          = 0x04B0;
		constexpr uintptr_t CameraCachePrivate  = 0x1A20;
		constexpr uintptr_t PovLocation         = 0x1A30;
		constexpr uintptr_t PovRotation         = 0x1A48;
		constexpr uintptr_t PovFOV              = 0x1A60;
		constexpr uintptr_t PovDesiredFOV       = 0x1A64;
		constexpr uintptr_t PCOwner             = 0x0498;
		constexpr uintptr_t TransformComponent  = 0x04A0;
		constexpr uintptr_t ViewTarget          = 0x0530;
		constexpr uintptr_t PendingViewTarget   = 0x0F90;
		constexpr uintptr_t FreeCamDistance     = 0x2EE0;
		constexpr uintptr_t FreeCamOffset       = 0x2EE8;
		constexpr uintptr_t ViewTargetOffset    = 0x2F00;
		constexpr uintptr_t TPVCameraOffset     = 0x3028;
		constexpr uintptr_t CameraBits          = 0x2FF8;
		constexpr uint32_t  bClientSimulatingViewTarget = 0x80;
		constexpr uint32_t  bUseClientSideCameraUpdates = 0x100;
	}

	namespace AActorBits
	{
		constexpr uintptr_t CollisionByte       = 0x0235;
		constexpr uint8_t   bActorEnableCollision = 0x40;

		constexpr uintptr_t ReplMoveByte        = 0x0230;
		constexpr uint8_t   bReplicateMovement  = 0x10;
		constexpr uintptr_t ReplicatesByte      = 0x0233;
		constexpr uint8_t   bReplicates         = 0x80;

		constexpr uintptr_t RemoteRole          = 0x0239;
		constexpr uintptr_t Role                = 0x0350;
		constexpr uintptr_t NetDormancy         = 0x0351;
		constexpr uintptr_t NetUpdateFrequency  = 0x0370;
		constexpr uintptr_t LastReceiveTime     = 0x0240;
	}
	namespace UCharacterMovementComponent
	{
		constexpr uintptr_t GravityScale        = 0x01E0;
		constexpr uintptr_t MovementMode        = 0x0271;
		constexpr uintptr_t CustomMovementMode  = 0x0272;
		constexpr uintptr_t MaxFlySpeed         = 0x02C4;
		constexpr uintptr_t FlagsByte           = 0x05C9;
		constexpr uint8_t   bIgnoreClientMovementErrorChecksAndCorrection = 0x02;
		constexpr uint8_t   bServerAcceptClientAuthoritativePosition      = 0x08;
		constexpr uint8_t   bCheatFlying        = 0x20;
		constexpr uint8_t   MOVE_Walking = 1, MOVE_Falling = 3, MOVE_Flying = 5;
	}

	namespace AController
	{
		constexpr uintptr_t ControlRotation     = 0x0510;
	}

	namespace APlayerState
	{
		constexpr uintptr_t PlayerNamePrivate   = 0x0298;
		constexpr uintptr_t TeamIndex           = 0x02C0;
	}

	namespace ACharacter
	{
		constexpr uintptr_t Mesh                = 0x0550;
		constexpr uintptr_t CharacterMovement   = 0x0558;
		constexpr uintptr_t CapsuleComponent    = 0x0560;
	}

	namespace APrimalCharacter
	{
		constexpr uintptr_t Mesh                = ACharacter::Mesh;
		constexpr uintptr_t CharacterStatusComp = 0x1378;
		constexpr uintptr_t MyInventoryComp     = 0x1380;
		constexpr uintptr_t DescriptiveName     = 0x1028;
		constexpr uintptr_t TribeName           = 0x1018;
		constexpr uintptr_t TargetingTeam       = AActor::TargetingTeam;
		constexpr uintptr_t bIsDead             = 0x0860;
		constexpr uintptr_t bHasRagdolled       = 0x0864;
	}

	namespace UPrimalCharacterStatusComponent
	{
		constexpr uintptr_t MaxStatusValues              = 0x0100;
		constexpr uintptr_t CurrentStatusValues          = 0x08A8;
		constexpr uintptr_t ReplicatedCurrentStatusValues = 0x090C;
		constexpr uintptr_t ReplicatedGlobalMaxStatusValues = 0x093C;
		constexpr uintptr_t BaseCharacterLevel  = 0x0740;
		constexpr uintptr_t ReplicatedGlobalMaxStatusValuesArr = 0x093C;
		constexpr uintptr_t CheatMaxWeight          = 0x06EC;
		constexpr uintptr_t WeightSpeedDecreasePower = 0x07FC;
		constexpr uintptr_t WeightJumpDecreasePower = 0x0800;
		constexpr uintptr_t MinInventoryWeight      = 0x0844;
		constexpr int       WeightIndex             = 7;
		constexpr uintptr_t ExtraCharacterLevel = 0x0744;
		constexpr uintptr_t CurrentHealth       = CurrentStatusValues + (0 * sizeof(float));
		constexpr uintptr_t CurrentStamina      = CurrentStatusValues + (1 * sizeof(float));
		constexpr uintptr_t CurrentTorpidity    = CurrentStatusValues + (2 * sizeof(float));
		constexpr uintptr_t MaxHealth           = MaxStatusValues     + (0 * sizeof(float));
		constexpr uintptr_t MaxStamina          = MaxStatusValues     + (1 * sizeof(float));
		constexpr uintptr_t MaxTorpidity        = MaxStatusValues     + (2 * sizeof(float));
	}

	namespace AShooterCharacter
	{
		constexpr uintptr_t PlayerName          = 0x1EB0;
		constexpr uintptr_t CurrentWeapon       = 0x2268;
		constexpr uintptr_t MountedDino         = 0x11C8;
	}

	namespace AShooterPlayerController
	{
		constexpr uintptr_t MaxUseDistance      = 0x0F78;
		constexpr uintptr_t MaxUseCheckRadius   = 0x0F7C;
	}

	namespace UPrimalInventoryComponent
	{
		constexpr uintptr_t InventoryItems      = 0x0150;
		constexpr uintptr_t EquippedItems       = 0x0198;
		constexpr uintptr_t RemoteFlagsByte          = 0x0231;
		constexpr uint8_t   bAllowRemoteInventory    = 0x02;
		constexpr uint8_t   bAllowAddingToArkTribute = 0x08;
		constexpr uint8_t   bRemoteInventoryOnlyAllowSelf = 0x10;
		constexpr uintptr_t TributeInvByte           = 0x020E;
		constexpr uint8_t   bIsTributeInventory      = 0x40;
		constexpr uintptr_t TributePanelByte         = 0x06C8;
		constexpr uint8_t   bHideTributeUploadDinosPanel = 0x01;
	}

	namespace UPrimalItem
	{
		constexpr uintptr_t DescriptiveNameBase = 0x0590;
		constexpr uintptr_t CustomItemName      = 0x05D0;
		constexpr uintptr_t ItemRating          = 0x09F8;
		constexpr uintptr_t ItemDurability      = 0x0A04;
		constexpr uintptr_t WeaponClipAmmo      = 0x0A54;
		constexpr uintptr_t ItemQuantity        = 0x0A58;
		constexpr uintptr_t ItemStatValues      = 0x0ADE;
		constexpr uintptr_t MyItemType          = 0x0B00;
		constexpr uintptr_t MyEquipmentType     = 0x0B02;
		constexpr uintptr_t ItemQualityIndex    = 0x0B03;
		constexpr uintptr_t ItemStatInfos       = 0x0450;
	}

	namespace FItemStatInfo
	{
		constexpr uintptr_t Size                 = 0x24;
		constexpr uintptr_t StateModifierScale   = 0x08;
		constexpr uintptr_t InitialValueConstant = 0x0C;
		constexpr int       MaxDurabilityIndex   = 2;
	}

	namespace AShooterWeapon
	{
		constexpr uintptr_t AssociatedPrimalItem = 0x0720;
		constexpr uintptr_t WeaponAmmoItemTemplate = 0x09B0;
		constexpr uintptr_t CurrentAmmo         = 0x0D24;
		constexpr uintptr_t CurrentAmmoInClip   = 0x0D28;
		constexpr uintptr_t AimDriftYawAngle    = 0x0E04;
		constexpr uintptr_t AimDriftPitchAngle  = 0x0E08;
		constexpr uintptr_t GlobalFireCameraShakeScale          = 0x0E34;
		constexpr uintptr_t GlobalFireCameraShakeScaleTargeting = 0x0E44;
		constexpr uintptr_t InstantConfig       = 0x0F70;
		constexpr uintptr_t FiringSpreadIncrement = InstantConfig + 0x0C;
		constexpr uintptr_t CurrentFiringSpread = 0x0FA0;
	}

	namespace APrimalDinoCharacter
	{
		constexpr uintptr_t TamedName           = 0x2110;
		constexpr uintptr_t OwningPlayerName    = 0x2120;
		constexpr uintptr_t DinoNameTag         = 0x2208;
		constexpr uintptr_t BabyAge             = 0x27DC;
		constexpr uintptr_t TamingTeamID        = 0x2A1C;
		constexpr uintptr_t TamedAggressionLevel = 0x2A24;
		constexpr uintptr_t DinoID1             = 0x2AA4;
		constexpr uintptr_t DinoID2             = 0x2AA8;
		constexpr uintptr_t Rider                       = 0x23C0;
		constexpr uintptr_t RiderRotationRateModifier   = 0x2998;
		constexpr uintptr_t WalkingRotationRateModifier       = 0x2910;
		constexpr uintptr_t TamedRunningRotationRateModifier  = 0x2900;
		constexpr uintptr_t FlyingForceRotationRateModifier   = 0x27F8;
		constexpr uintptr_t SwimmingRotationRateModifier      = 0x27E8;
		constexpr uintptr_t bPreventRotationRateModifierByte = 0x2AF5;
		constexpr uint8_t   bPreventRotationRateModifierMask = 0x40;
		constexpr uintptr_t bIsFemaleByte       = 0x2AEB;
		constexpr uint8_t   bIsFemaleMask       = 0x08;
		constexpr uintptr_t bIsBabyByte         = 0x2AF1;
		constexpr uint8_t   bIsBabyMask         = 0x40;
	}

	namespace APrimalStructureItemContainer
	{
		constexpr uintptr_t MyInventoryComponent = 0x0D60;
		constexpr uintptr_t CurrentItemCount    = 0x0E9C;
		constexpr uintptr_t MaxItemCount        = 0x0EA4;
		constexpr uintptr_t ActivationByte      = 0x0D68;
		constexpr uint8_t   bCanToggleActivationMask = 0x10;
		constexpr uint8_t   bContainerActivatedMask  = 0x80;
		constexpr uintptr_t PowerByte           = 0x0DF5;
		constexpr uint8_t   bActiveRequiresPowerMask = 0x01;
		constexpr uint8_t   bIsPoweredMask           = 0x40;
	}

	namespace APrimalStructureTurret
	{
		constexpr uintptr_t NumBullets          = 0x1528;
	}

	namespace ADroppedItem
	{
		constexpr uintptr_t MyItem              = 0x0480;
	}

	namespace USceneComponentXf
	{
		constexpr uintptr_t ComponentToWorld    = 0x0230;
		constexpr uintptr_t FTransformSize      = 0x60;
		constexpr uintptr_t TransformTranslation = 0x20;
	}

	namespace USkinnedMeshComponent
	{
		constexpr uintptr_t SkinnedAsset        = 0x0728;
		constexpr uintptr_t SkeletalMesh        = 0x0730;
		constexpr uintptr_t LeaderPoseComponent = 0x0738;
		constexpr uintptr_t ComponentSpaceTransformsArray = 0x07A0;
		constexpr uintptr_t CurrentReadComponentTransforms = 0x0808;
		constexpr uintptr_t LeaderBoneMap       = 0x0830;
		constexpr uintptr_t GetRefSkeletonVfunc = 0x0358;
	}

	namespace FReferenceSkeleton
	{
		constexpr uintptr_t FinalRefBoneInfo    = 0x0020;
		constexpr uintptr_t BoneInfoSize        = 12;
		constexpr uintptr_t BoneInfoParent      = 8;
	}
}
