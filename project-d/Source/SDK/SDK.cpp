#include <Pch.hpp>
#include <SDK.hpp>
#include "ASA/UClassResolver.hpp"

bool SDK::Init()
{
	Globals::Running = true;

	if (!ASA::PatternScan::Initialize())
	{
		LOG_ERROR("Failed to resolve GWorld pattern. Verify ArkAscended.exe build or supply offsets manually.");
		return false;
	}

	if (ASA::UClassResolver::Resolve())
		LOG_INFO("UClassResolver: {} classes resolved from {} slots",
			ASA::UClassResolver::ResolvedCount(), (int)ASA::g_UClassRegistryCount);
	else
		LOG_WARN("UClassResolver: initial resolve failed — World ESP labels will be generic");

	InitUpdateSdk();
	return true;
}

namespace
{
	namespace CM = ASA::Offsets::APlayerCameraManager;
	struct PovRaw { double loc[3]; double rot[3]; float fov; };
	static_assert(offsetof(PovRaw, rot) == CM::PovRotation - CM::PovLocation);
	static_assert(offsetof(PovRaw, fov) == CM::PovFOV - CM::PovLocation);
}

void SDK::InitUpdateSdk()
{
	thread([this]()
	{
		using Clock = chrono::steady_clock;
		constexpr auto CHAIN_REFRESH = chrono::milliseconds(50);
		Clock::time_point nextChain{};

		while (Globals::Running)
		{
			this_thread::sleep_for(chrono::milliseconds(2));

			const auto now = Clock::now();
			if (now >= nextChain)
			{
				nextChain = now + CHAIN_REFRESH;

				uint64_t worldPtr = Globals::GWorld ? mem.Read<uint64_t>(Globals::GWorld) : 0;
				if (!worldPtr)
				{
					World     = ASA::UWorld{0};
					LocalPC   = ASA::APlayerController{0};
					LocalChar = ASA::APrimalCharacter{0};
					CameraManager = ASA::APlayerCameraManager{0};
					continue;
				}
				World = ASA::UWorld{worldPtr};

				uint64_t pc = World.GetLocalPlayerController();
				if (!pc)
				{
					LocalPC   = ASA::APlayerController{0};
					LocalChar = ASA::APrimalCharacter{0};
					CameraManager = ASA::APlayerCameraManager{0};
					continue;
				}
				LocalPC = ASA::APlayerController{pc};
				LocalChar = ASA::APrimalCharacter{LocalPC.AcknowledgedPawn()};
				CameraManager = ASA::APlayerCameraManager{LocalPC.PlayerCameraManager()};
			}

			const uint64_t cam = CameraManager.Address;
			if (!cam) continue;

			PovRaw pov{};
			const bool readOk = mem.Read(cam + CM::PovLocation, &pov, sizeof(pov));
			const bool camOk = readOk && pov.fov >= 30.f && pov.fov <= 170.f &&
				std::isfinite(pov.loc[0]) && std::abs(pov.loc[0]) < 1'000'000.0 &&
				std::isfinite(pov.loc[1]) && std::abs(pov.loc[1]) < 1'000'000.0;

			if (camOk)
			{
				Globals::CameraLocation = { (float)pov.loc[0], (float)pov.loc[1], (float)pov.loc[2] };
				Globals::CameraRotation = { (float)pov.rot[0], (float)pov.rot[1], (float)pov.rot[2] };
				Globals::CameraFov      = pov.fov;
				continue;
			}

			nextChain = std::min(nextChain, now + chrono::milliseconds(10));
			if (LocalChar)
			{
				auto p = LocalChar.GetActorLocation();
				Globals::CameraLocation = { (float)p.X, (float)p.Y, (float)p.Z + 150.f };
				Globals::CameraFov      = 90.f;
			}
		}
	}).detach();
}

bool SDK::WorldToScreen(const ASA::FVector& W, Vector2& Screen)
{
	const Vector3 camLoc = Globals::CameraLocation;
	const Vector3 camRot = Globals::CameraRotation;
	const float   fov    = Globals::CameraFov;
	if (fov <= 0.f) return false;

	constexpr float DEG = 3.14159265f / 180.f;

	float sp = std::sin(camRot.x * DEG), cp = std::cos(camRot.x * DEG);
	float sy = std::sin(camRot.y * DEG), cy = std::cos(camRot.y * DEG);
	float sr = std::sin(camRot.z * DEG), cr = std::cos(camRot.z * DEG);

	Vector3 forward = { cp * cy,                 cp * sy,                 sp };
	Vector3 right   = { cy * sp * sr - sy * cr,  sy * sp * sr + cy * cr,  -cp * sr };
	Vector3 up      = { -(cy * sp * cr + sy * sr), -(sy * sp * cr - cy * sr), cp * cr };

	Vector3 d = { (float)(W.X - camLoc.x), (float)(W.Y - camLoc.y), (float)(W.Z - camLoc.z) };

	float x = d.x * right.x   + d.y * right.y   + d.z * right.z;
	float y = d.x * up.x      + d.y * up.y      + d.z * up.z;
	float z = d.x * forward.x + d.y * forward.y + d.z * forward.z;

	if (z < 1.f) return false;

	const float screenW = ::Screen.x;
	const float screenH = ::Screen.y;
	const float focal = (screenW * 0.5f) / std::tan(fov * 0.5f * DEG);

	Screen.x = (screenW * 0.5f) + (x / z) * focal;
	Screen.y = (screenH * 0.5f) - (y / z) * focal;
	return true;
}

bool SDK::WorldToScreen(const Vector3& WorldPos, Vector2& ScreenPos, const Matrix& Matrix)
{
	float w = Matrix[3][0] * WorldPos.x + Matrix[3][1] * WorldPos.y + Matrix[3][2] * WorldPos.z + Matrix[3][3];
	if (w < 0.001f) return false;

	float inv_w = 1.0f / w;
	float ndc_x = (Matrix[0][0] * WorldPos.x + Matrix[0][1] * WorldPos.y + Matrix[0][2] * WorldPos.z + Matrix[0][3]) * inv_w;
	float ndc_y = (Matrix[1][0] * WorldPos.x + Matrix[1][1] * WorldPos.y + Matrix[1][2] * WorldPos.z + Matrix[1][3]) * inv_w;

	ScreenPos.x = ScreenCenter.x + (ndc_x * ScreenCenter.x);
	ScreenPos.y = ScreenCenter.y - (ndc_y * ScreenCenter.y);
	return true;
}
