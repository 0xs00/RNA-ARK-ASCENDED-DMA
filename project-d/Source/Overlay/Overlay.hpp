#pragma once
#include <d3d11.h>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"
#include "imgui/IconsLucide.h"

#include "Render/Renderer.hpp"

enum eMenuPage_ : int
{
	MenuPage_Aim,
	MenuPage_Players,
	MenuPage_Dinos,
	MenuPage_Structures,
	MenuPage_World,
	MenuPage_Misc,
	MenuPage_Theme,
	MenuPage_Settings,

	MenuPage_COUNT
};

class Overlay {
public:
	Renderer render;

	static bool CreateDevice();
	static void DestroyDevice();

	static bool CreateOverlay();
	static void DestroyOverlay();

	static bool CreateImGui();
	static void DestroyImGui();

	static void StartRender();
	static void EndRender();

	static void InitStyle();

	static void RenderMenu();
	static void SetMenuOpen(bool open);

	static bool Create();
	static void Destroy();

	static HWND overlay;
	static WNDCLASSEX wc;

	static bool IsWindowInForeground(HWND window) { return GetForegroundWindow() == window; }
	static bool BringToForeground(HWND window) { return SetForegroundWindow(window); }

	static void SetForeground(HWND window);

	static ImDrawList* GetBackgroundDrawList() { return ImGui::GetBackgroundDrawList(); }

	static ID3D11Device* device;
	static ID3D11DeviceContext* device_context;
	static IDXGISwapChain* swap_chain;
	static ID3D11RenderTargetView* render_targetview;

	inline static bool shouldRenderMenu;
	inline static bool shouldRun;

	inline static int  m_iSelectedPage = 0;
};

inline Overlay overlay;
