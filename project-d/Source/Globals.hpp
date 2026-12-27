#pragma once

#define GAME_NAME "ArkAscended.exe"
#define CLIENT_DLL "ArkAscended.exe"

#define DISABLE_TIMERS 1
#define USE_LOCALHOST 1

inline const Vector3 Screen = {
	GetSystemMetrics(SM_CXSCREEN),
	GetSystemMetrics(SM_CYSCREEN)
};

inline const Vector3 ScreenCenter = {
	Screen.x / 2.f,
	Screen.y / 2.f
};

namespace Globals
{
	inline bool Running = false;
	inline uint64_t ClientBase = NULL;

	inline uint64_t GWorld = 0;
	inline uint64_t GNames = 0;
	inline uint64_t GObjects = 0;

	inline uint64_t ProcessEvent    = 0;
	inline uint64_t AppendString    = 0;
	inline uint64_t GetNameEntry    = 0;

	inline Matrix ViewMatrix;
	inline Vector3 CameraLocation;
	inline Vector3 CameraRotation;
	inline float CameraFov = 90.f;
};

namespace ProcInfo
{
	inline bool DmaInitialized = NULL;
	inline bool KmboxInitialized = NULL;
	inline bool MainKeyboard    = false;
};
