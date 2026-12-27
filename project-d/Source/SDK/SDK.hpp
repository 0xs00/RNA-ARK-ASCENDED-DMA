#pragma once
#include <Overlay/Overlay.hpp>
#include "ASA/Offsets.hpp"
#include "ASA/Types.hpp"
#include "ASA/PatternScan.hpp"

class SDK
{
public:
	bool Init();

	static SDK& Get()
	{
		static SDK instance;
		return instance;
	}

	void InitUpdateSdk();

	bool WorldToScreen(const ASA::FVector& World, Vector2& Screen);

	bool WorldToScreen(const Vector3& WorldPos, Vector2& ScreenPos, const Matrix& Matrix = Globals::ViewMatrix);

	ASA::UWorld              World;
	ASA::APlayerController   LocalPC;
	ASA::APrimalCharacter    LocalChar;
	ASA::APlayerCameraManager CameraManager;
};

inline SDK& sdk = SDK::Get();
