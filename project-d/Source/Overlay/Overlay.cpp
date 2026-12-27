#include <Pch.hpp>
#include <SDK.hpp>
#include <atomic>

#include "Overlay.hpp"
#include "OverlayInput.hpp"
#include "RemoteKeyboard.hpp"
#include "imgui/font.h"
#include "imgui/fonts/Montserrat-Bold.h"
#include "imgui/fonts/Montserrat-Medium.h"
#include "SigmaUI.hpp"
#include <Misc/LongArms.hpp>
#include <Misc/WeaponMods.hpp>
#include <Misc/Ghost.hpp>

ID3D11Device*            Overlay::device            = nullptr;
ID3D11DeviceContext*     Overlay::device_context    = nullptr;
IDXGISwapChain*          Overlay::swap_chain        = nullptr;
ID3D11RenderTargetView*  Overlay::render_targetview = nullptr;

HWND        Overlay::overlay = nullptr;
WNDCLASSEX  Overlay::wc      = {};

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT CALLBACK window_procedure(HWND window, UINT msg, WPARAM wParam, LPARAM lParam)
{
	const bool interactive = Overlay::shouldRenderMenu && GetForegroundWindow() == window;
	if (msg == WM_MOUSEACTIVATE && !Overlay::shouldRenderMenu)
		return MA_NOACTIVATE;
	if (OverlayInput::Handle(window, msg, wParam, lParam, interactive))
		return true;

	switch (msg)
	{
	case WM_SYSCOMMAND:
		if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
		break;
	case WM_DESTROY:
	case WM_CLOSE:
		Globals::Running = false;
		Overlay::shouldRun = false;
		PostQuitMessage(0);
		TerminateProcess(GetCurrentProcess(), 0);
		return 0;
	}
	return DefWindowProc(window, msg, wParam, lParam);
}

bool Overlay::CreateDevice()
{
	DXGI_SWAP_CHAIN_DESC sd{};
	sd.BufferCount                        = 2;
	sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator   = 60;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow                       = overlay;
	sd.SampleDesc.Count                   = 1;
	sd.Windowed                           = TRUE;
	sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

	D3D_FEATURE_LEVEL featureLevel;
	const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

	HRESULT result = D3D11CreateDeviceAndSwapChain(
		nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0U,
		featureLevelArray, 2, D3D11_SDK_VERSION, &sd,
		&swap_chain, &device, &featureLevel, &device_context);

	if (result == DXGI_ERROR_UNSUPPORTED)
	{
		result = D3D11CreateDeviceAndSwapChain(
			nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0U,
			featureLevelArray, 2, D3D11_SDK_VERSION, &sd,
			&swap_chain, &device, &featureLevel, &device_context);
		LOG_WARN("Created with D3D_DRIVER_TYPE_WARP");
	}

	if (result != S_OK) { LOG_ERROR("Device not supported"); return false; }

	ID3D11Texture2D* back_buffer{ nullptr };
	swap_chain->GetBuffer(0U, IID_PPV_ARGS(&back_buffer));
	if (back_buffer)
	{
		device->CreateRenderTargetView(back_buffer, nullptr, &render_targetview);
		back_buffer->Release();
		return true;
	}
	LOG_ERROR("Failed to create device");
	return false;
}

void Overlay::DestroyDevice()
{
	if (device) { device->Release(); device_context->Release(); swap_chain->Release(); render_targetview->Release(); device = nullptr; }
}

bool Overlay::CreateOverlay()
{
	wc.cbSize        = sizeof(wc);
	wc.style         = CS_CLASSDC;
	wc.lpfnWndProc   = window_procedure;
	wc.hInstance     = GetModuleHandleA(0);
	wc.lpszClassName = L"RNA";

	RegisterClassEx(&wc);

	overlay = CreateWindowEx(
		WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_APPWINDOW,
		wc.lpszClassName, L"RNA", WS_POPUP, 0, 0,
		GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
		NULL, NULL, wc.hInstance, NULL);

	if (!overlay) { LOG_ERROR("Failed to create overlay"); return false; }

	SetLayeredWindowAttributes(overlay, RGB(0, 0, 0), BYTE(255), LWA_ALPHA);

	RECT client_area{}, window_area{};
	GetClientRect(overlay, &client_area);
	GetWindowRect(overlay, &window_area);
	POINT diff{};
	ClientToScreen(overlay, &diff);
	const MARGINS margins{
		window_area.left + (diff.x - window_area.left),
		window_area.top  + (diff.y - window_area.top),
		client_area.right, client_area.bottom
	};
	DwmExtendFrameIntoClientArea(overlay, &margins);
	ShowWindow(overlay, SW_SHOW);
	UpdateWindow(overlay);
	return true;
}

void Overlay::DestroyOverlay()
{
	DestroyWindow(overlay);
	UnregisterClass(wc.lpszClassName, wc.hInstance);
}

bool Overlay::CreateImGui()
{
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

	ImFontConfig font_cfg;
	font_cfg.OversampleH = 2;
	font_cfg.OversampleV = 2;
	io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 16.0f, &font_cfg);

	ImFontConfig icons_config;
	icons_config.MergeMode          = true;
	icons_config.PixelSnapH         = true;
	icons_config.OversampleH        = 2;
	icons_config.OversampleV        = 2;
	icons_config.FontDataOwnedByAtlas = false;
	static const ImWchar icons_ranges[] = { ICON_MIN_LC, ICON_MAX_16_LC, 0 };
	io.Fonts->AddFontFromMemoryTTF((void*)font_data, font_data_length, 22.0f, &icons_config, icons_ranges);

	ImFontConfig menu_cfg;
	menu_cfg.OversampleH          = 2;
	menu_cfg.OversampleV          = 2;
	menu_cfg.FontDataOwnedByAtlas = false;
	SigmaUI::TextFont  = io.Fonts->AddFontFromMemoryTTF(medium, sizeof(medium), 14.0f, &menu_cfg);
	SigmaUI::TitleFont = io.Fonts->AddFontFromMemoryTTF(bold,   sizeof(bold),   14.0f, &menu_cfg);

	ImFontConfig menu_icons_cfg = menu_cfg;
	menu_icons_cfg.PixelSnapH = true;
	SigmaUI::IconFont = io.Fonts->AddFontFromMemoryTTF((void*)font_data, font_data_length, 16.0f, &menu_icons_cfg, icons_ranges);

	if (!ImGui_ImplWin32_Init(overlay)) { LOG_ERROR("ImGui_ImplWin32_Init failed"); return false; }
	if (!ImGui_ImplDX11_Init(device, device_context)) { LOG_ERROR("ImGui_ImplDX11_Init failed"); return false; }

	InitStyle();
	return true;
}

void Overlay::DestroyImGui()
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

void Overlay::SetForeground(HWND window)
{
	if (!IsWindowInForeground(window))
		BringToForeground(window);
}

static void ApplyThemeColors()
{
	const auto& t = config.Menu;
	const auto fade = [](ImVec4 v, float a) { v.w *= a; return v; };
	const ImVec4 clear(0, 0, 0, 0);
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* c = style.Colors;

	c[ImGuiCol_Text]                 = t.Text;
	c[ImGuiCol_TextDisabled]         = t.TextDim;
	c[ImGuiCol_WindowBg]             = t.Background;
	c[ImGuiCol_ChildBg]              = clear;
	c[ImGuiCol_PopupBg]              = ImLerp(t.Panel, t.Control, 0.35f);
	c[ImGuiCol_Border]               = t.Border;
	c[ImGuiCol_FrameBg]              = t.Control;
	c[ImGuiCol_FrameBgHovered]       = ImLerp(t.Control, t.Text, 0.05f);
	c[ImGuiCol_FrameBgActive]        = ImLerp(t.Control, t.Text, 0.09f);
	c[ImGuiCol_Button]               = t.Control;
	c[ImGuiCol_ButtonHovered]        = ImLerp(t.Control, t.Text, 0.07f);
	c[ImGuiCol_ButtonActive]         = ImLerp(t.Control, t.Text, 0.12f);
	c[ImGuiCol_Header]               = fade(t.Accent, 0.16f);
	c[ImGuiCol_HeaderHovered]        = fade(t.Text, 0.06f);
	c[ImGuiCol_HeaderActive]         = fade(t.Accent, 0.28f);
	c[ImGuiCol_TextSelectedBg]       = fade(t.Accent, 0.35f);
	c[ImGuiCol_NavCursor]            = clear;
	c[ImGuiCol_SliderGrab]           = t.Accent;
	c[ImGuiCol_SliderGrabActive]     = t.Accent;
	c[ImGuiCol_CheckMark]            = t.Accent;
	c[ImGuiCol_ScrollbarBg]          = clear;
	c[ImGuiCol_ScrollbarGrab]        = t.Border;
	c[ImGuiCol_ScrollbarGrabHovered] = ImLerp(t.Border, t.Text, 0.2f);
	c[ImGuiCol_ScrollbarGrabActive]  = t.Accent;

	const float r = ImMin(t.Rounding, 4.0f);
	style.FrameRounding = style.PopupRounding = style.GrabRounding = r;
}

void Overlay::InitStyle()
{
	ImGuiStyle& style = ImGui::GetStyle();
	style.WindowRounding    = 6.0f;
	style.ChildRounding     = 4.0f;
	style.WindowPadding     = ImVec2(0, 0);
	style.WindowBorderSize  = 0.0f;
	style.FramePadding      = ImVec2(6, 4);
	style.ItemSpacing       = ImVec2(0, 0);
	style.ScrollbarSize     = 4.0f;
	style.ScrollbarRounding = 2.0f;
	ApplyThemeColors();
}

void Overlay::StartRender()
{
	MSG msg;
	while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
	{
		if (msg.message == WM_QUIT) { shouldRun = false; return; }
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	if (Input::Pressed(VK_INSERT))
		SetMenuOpen(!shouldRenderMenu);

	const bool interactive = shouldRenderMenu && GetForegroundWindow() == overlay;
	OverlayInput::Configure(interactive);
	RemoteKeyboard::Update(ProcInfo::MainKeyboard && interactive,
		[](int vk) { return Input::RemoteDown(vk); });
}

void Overlay::EndRender()
{
	ImGui::Render();

	float clear[4];
	if (config.Visuals.Background) { clear[0]=0; clear[1]=0; clear[2]=0; clear[3]=1; }
	else                           { clear[0]=0; clear[1]=0; clear[2]=0; clear[3]=0; }

	device_context->OMSetRenderTargets(1, &render_targetview, nullptr);
	device_context->ClearRenderTargetView(render_targetview, clear);
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	swap_chain->Present(config.Visuals.VSync ? 1U : 0U, 0U);

	using Clock = std::chrono::steady_clock;
	static Clock::time_point next = Clock::now();
	const int maxFps = config.Visuals.MaxFps;
	if (config.Visuals.VSync || maxFps <= 0) { next = Clock::now(); return; }
	next += std::chrono::nanoseconds(1'000'000'000LL / std::clamp(maxFps, 30, 1000));
	const auto now = Clock::now();
	if (next > now) std::this_thread::sleep_until(next);
	else            next = now;
}

void Overlay::SetMenuOpen(bool open)
{
	shouldRenderMenu = open;
	if (open)
	{
		SetWindowLong(overlay, GWL_EXSTYLE, WS_EX_APPWINDOW);
		SetForegroundWindow(overlay);
	}
	else
		SetWindowLong(overlay, GWL_EXSTYLE, WS_EX_APPWINDOW | WS_EX_TRANSPARENT | WS_EX_LAYERED);
}

bool Overlay::Create()
{
	shouldRun        = true;
	shouldRenderMenu = false;

	if (!CreateOverlay()) return false;
	if (!CreateDevice())  return false;
	if (!CreateImGui())   return false;

	SetForeground(GetConsoleWindow());
	return true;
}

void Overlay::Destroy()
{
	DestroyImGui();
	DestroyDevice();
	DestroyOverlay();
}

namespace Pages
{
	using namespace SigmaUI;

	constexpr float kColGap = 12.0f;

	struct Column
	{
		explicit Column(int index)
		{
			ImGui::SetCursorPos(ImVec2(index * (CardW + kColGap), 0.0f));
			ImGui::BeginGroup();
		}
		~Column() { ImGui::EndGroup(); }
	};

	struct Dim
	{
		float saved;
		explicit Dim(bool on) : saved(Alpha) { if (!on) Alpha *= 0.4f; }
		~Dim() { Alpha = saved; }
	};

	ImU32 Good() { return C(110, 210, 135); }
	ImU32 Bad()  { return C(240, 95, 95); }
	ImU32 Warn() { return C(240, 175, 85); }

	void Aim()
	{
		auto& A = config.Aim;
		{
			Column col(0);
			BeginCard(ICON_LC_CROSSHAIR, "Aimbot");
			Toggle("Enable", &A.Aimbot);
			{
				auto s = BeginChildren(A.Aimbot);
				Toggle("Visible Only", &A.AimVisible);
				Toggle("Target Team",  &A.AimFriendly);
				static const char* bones[] = { "Head", "Neck", "Chest", "Pelvis" };
				Combo("Bone", &A.AimBone, bones, IM_ARRAYSIZE(bones));
				SliderF("FOV",        &A.AimbotFov,    1.0f, 180.0f, "%.1f");
				SliderF("Smoothness", &A.AimbotSmooth, 0.0f, 100.0f, "%.1f");
				Toggle("Draw FOV", &A.DrawFov, &A.AimbotFovColor);
				EndChildren(s);
			}
			EndCard();
		}
		{
			Column col(1);
			BeginCard(ICON_LC_MOUSE_POINTER_CLICK, "Triggerbot");
			Toggle("Enable", &A.Trigger);
			{
				auto s = BeginChildren(A.Trigger);
				SliderI("Delay", &A.TriggerDelay, 0, 250, "%.0f ms");
				EndChildren(s);
			}
			EndCard();

			if (!ProcInfo::KmboxInitialized)
			{
				BeginCard(ICON_LC_INFO, "KMBOX");
				Note("KMBOX not connected.", Bad());
				EndCard();
			}
		}
	}

	void GroupCard(const char* icon, const char* title, Structs::ESPGroup& g, bool shown, bool player)
	{
		Dim dim(shown);
		BeginCard(icon, title);
		if (player) Toggle("Box", &g.Box, &g.BoxColor);
		Toggle("Name",       &g.Name,     &g.NameColor);
		Toggle("Level",      &g.Level);
		Toggle("Distance",   &g.Distance, &g.DistanceColor);
		Toggle("Health Bar", &g.Health);
		Toggle("Torpor Bar", &g.Torpor, &g.TorporColor);
		if (player) Toggle("Skeleton", &g.Skeleton, &g.SkeletonColor);
		EndCard();
	}

	void TypeCard(const char* icon, const char* title, StructTypes::Category cat, bool shown, bool default_open)
	{
		auto& T = config.StructureTypes.Types;
		int on = 0, total = 0;
		for (int i = 0; i < StructTypes::Count; ++i)
			if (StructTypes::Defs[i].cat == cat) { ++total; on += T[i].Enabled ? 1 : 0; }
		char badge[16];
		ImFormatString(badge, sizeof(badge), "%d/%d", on, total);

		Dim dim(shown);
		if (BeginCard(icon, title, badge, true, default_open))
		{
			for (int i = 0; i < StructTypes::Count; ++i)
				if (StructTypes::Defs[i].cat == cat)
					Toggle(StructTypes::Defs[i].label, &T[i].Enabled, &T[i].Color);
			const int pick = Buttons("all_none", { "All", "None", "Reset" }, true, false);
			for (int i = 0; i < StructTypes::Count; ++i)
			{
				if (StructTypes::Defs[i].cat != cat) continue;
				if (pick == 0) T[i].Enabled = true;
				if (pick == 1) T[i].Enabled = false;
				if (pick == 2) T[i] = { StructTypes::Defs[i].on, StructTypes::Defs[i].color };
			}
		}
		EndCard();
	}

	void NameStyleCombo()
	{
		static const char* styles[] = { "Class Name", "Type Name" };
		Combo("Name Style", &config.StructureTypes.LabelStyle, styles, IM_ARRAYSIZE(styles));
	}

	void Players()
	{
		auto& P = config.PlayerESP;
		{
			Column col(0);
			BeginCard(ICON_LC_USER, "Player ESP");
			Toggle("Enable", &P.Enabled);
			{
				auto s = BeginChildren(P.Enabled);
				Toggle("Show Enemies", &P.ShowEnemy);
				Toggle("Show Team",    &P.ShowTeam);
				Toggle("Show Corpses", &P.ShowCorpses, &P.CorpseColor);
				SliderF("Max Distance",      &P.MaxDistance,         50.0f, 10000.0f, "%.0f m");
				SliderF("Skeleton Distance", &P.SkeletonMaxDistance, 10.0f, 1000.0f,  "%.0f m");
				SubHeader("LABEL");
				static const char* styles[] = { "Above Box", "Below Box" };
				Combo("Layout", &P.LabelStyle, styles, IM_ARRAYSIZE(styles));
				Toggle("Health %",   &P.HealthPercent);
				Toggle("Tribe Name", &P.TribeName);
				Toggle("Armor",      &P.Armor);
				ColorRow("Full Health", &P.HealthColorMax);
				ColorRow("Low Health",  &P.HealthColorMin);
				EndChildren(s);
			}
			EndCard();
		}
		{
			Column col(1);
			GroupCard(ICON_LC_SWORDS, "Enemies", P.Enemy, P.Enabled && P.ShowEnemy, true);
			GroupCard(ICON_LC_SHIELD, "Team",    P.Team,  P.Enabled && P.ShowTeam,  true);
		}
	}

	void Dinos()
	{
		auto& D = config.DinoESP;
		{
			Column col(0);
			BeginCard(ICON_LC_PAW_PRINT, "Dino ESP");
			Toggle("Enable", &D.Enabled);
			{
				auto s = BeginChildren(D.Enabled);
				Toggle("Show Enemies", &D.ShowEnemy);
				Toggle("Show Team",    &D.ShowTeam);
				Toggle("Show Wild",    &D.ShowWild);
				Toggle("Show Corpses", &D.ShowCorpses, &D.CorpseColor);
				SliderF("Max Distance", &D.MaxDistance, 50.0f, 10000.0f, "%.0f m");
				SubHeader("LABEL");
				static const char* styles[] = { "One Line", "Stacked" };
				Combo("Layout", &D.LabelStyle, styles, IM_ARRAYSIZE(styles));
				Toggle("Species Name", &D.Species);
				Toggle("Sex",          &D.Sex);
				Toggle("Baby Growth",  &D.Growth);
				Toggle("Health %",     &D.HealthPercent);
				Toggle("Tribe Name",   &D.TribeName);
				Toggle("Aggression",   &D.Aggression);
				ColorRow("Full Health", &D.HealthColorMax);
				ColorRow("Low Health",  &D.HealthColorMin);
				EndChildren(s);
			}
			EndCard();

			{
				Dim dim(D.Enabled && D.ShowWild);
				BeginCard(ICON_LC_FILTER, "Wild Filters");
				Note("Wild dinos only. Comma-separated, any part of the name, case ignored. Empty = show all.");
				TextInput("##d_nf", "rex, ptero, giga", D.NameFilter, IM_ARRAYSIZE(D.NameFilter));
				Toggle("Alpha Only", &D.AlphaOnly, &D.AlphaColor);
				Toggle("Level Range", &D.EnableLevelFilter);
				{
					auto s = BeginChildren(D.EnableLevelFilter);
					if (SliderI("Min Level", &D.MinLevel, 1, 450) && D.MinLevel > D.MaxLevel) D.MaxLevel = D.MinLevel;
					if (SliderI("Max Level", &D.MaxLevel, 1, 450) && D.MaxLevel < D.MinLevel) D.MinLevel = D.MaxLevel;
					EndChildren(s);
				}
				EndCard();
			}
		}
		{
			Column col(1);
			GroupCard(ICON_LC_BONE,   "Wild",    D.Wild,  D.Enabled && D.ShowWild,  false);
			GroupCard(ICON_LC_SWORDS, "Enemies", D.Enemy, D.Enabled && D.ShowEnemy, false);
			GroupCard(ICON_LC_SHIELD, "Team",    D.Team,  D.Enabled && D.ShowTeam,  false);
		}
	}

	void Structures()
	{
		auto& S = config.ContainerESP;
		{
			Column col(0);
			BeginCard(ICON_LC_PACKAGE, "Structure ESP");
			Toggle("Enable", &S.Enabled);
			{
				auto s = BeginChildren(S.Enabled);
				Toggle("Show Enemies", &S.ShowEnemy);
				Toggle("Show Team",    &S.ShowTeam);
				Toggle("Team Color",   &S.TeamColorOverride, &S.TeamColor);
				SliderF("Max Distance", &S.MaxDistance, 50.0f, 10000.0f, "%.0f m");
				SubHeader("LABEL");
				NameStyleCombo();
				Toggle("Distance",       &S.ShowDistance);
				Toggle("Item Count",     &S.ShowItemCount);
				Toggle("Turret Ammo",    &S.ShowAmmo);
				Toggle("ON / OFF State", &S.ShowState);
				SubHeader("HIDE");
				Toggle("Empty Containers", &S.HideEmpty);
				Toggle("Unpowered",        &S.HideUnpowered);
				EndChildren(s);
			}
			EndCard();
		}
		{
			Column col(1);
			TypeCard(ICON_LC_TARGET,   "Turrets",    StructTypes::Turrets,    S.Enabled, true);
			TypeCard(ICON_LC_DATABASE, "Storage",    StructTypes::Storage,    S.Enabled, false);
			TypeCard(ICON_LC_FLAME,    "Production", StructTypes::Production, S.Enabled, false);
			TypeCard(ICON_LC_ZAP,      "Utilities",  StructTypes::Utilities,  S.Enabled, false);
			TypeCard(ICON_LC_CASTLE,   "Base",       StructTypes::Base,       S.Enabled, false);
		}
	}

	void World()
	{
		auto& W = config.WorldESP;
		{
			Column col(0);
			BeginCard(ICON_LC_GLOBE, "World ESP");
			Toggle("Enable", &W.Enabled);
			{
				auto s = BeginChildren(W.Enabled);
				SliderF("Max Distance", &W.MaxDistance, 50.0f, 10000.0f, "%.0f m");
				NameStyleCombo();
				Toggle("Distance", &W.ShowDistance);
				EndChildren(s);
			}
			EndCard();
		}
		{
			Column col(1);
			TypeCard(ICON_LC_SPARKLES, "Objects", StructTypes::World, W.Enabled, true);
		}
	}

	void ShowFlagCard(const char* icon, const char* title, ShowFlagDefs::Tab tab, bool shown, bool default_open = true)
	{
		auto& F = config.Misc.HideFlags;
		int on = 0, total = 0;
		for (int i = 0; i < ShowFlagDefs::Count; ++i)
			if (ShowFlagDefs::Defs[i].tab == tab) { ++total; on += F[i] ? 1 : 0; }
		char badge[16];
		ImFormatString(badge, sizeof(badge), "%d/%d", on, total);

		Dim dim(shown);
		if (BeginCard(icon, title, badge, true, default_open))
		{
			for (int i = 0; i < ShowFlagDefs::Count; ++i)
				if (ShowFlagDefs::Defs[i].tab == tab)
					Toggle(ShowFlagDefs::Defs[i].label, &F[i]);
		}
		EndCard();
	}

	void Misc()
	{
		auto& M = config.Misc;
		{
		Column col(0);
		BeginCard(ICON_LC_HAND_GRAB, "Interaction");
		Toggle("Long Arms", &M.LongArms);
		EndCard();

		BeginCard(ICON_LC_WEIGHT, "Character");
		Toggle("Infinite Weight", &M.InfiniteWeight);
		Toggle("Instant Turn", &M.InstantTurn);
		EndCard();

		BeginCard(ICON_LC_CROSSHAIR, "Weapon");
		Toggle("No Recoil", &M.NoRecoil);
		Toggle("No Sway", &M.NoSway);
		Toggle("No Overheat", &M.NoOverheat);
		if (M.NoRecoil || M.NoSway || M.NoOverheat)
		{
			char wd[96];
			if (WeaponMods::HasHeat)
				ImFormatString(wd, sizeof(wd), "weapon 0x%llX | heat %.2f", (unsigned long long)WeaponMods::Weapon.load(), WeaponMods::Heat.load());
			else
				ImFormatString(wd, sizeof(wd), "weapon 0x%llX | no overheat vars", (unsigned long long)WeaponMods::Weapon.load());
			Note(wd, C(200, 180, 90));
		}
		EndCard();

		BeginCard(ICON_LC_GHOST, "Ghost Mode");
		Toggle("Enable", &M.Ghost);
		{
			auto s = BeginChildren(M.Ghost);
			static const char* keyNames[Ghost::KeyCount];
			for (int i = 0; i < Ghost::KeyCount; ++i) keyNames[i] = Ghost::Keys[i].name;
			Combo("Toggle Key", &M.GhostKey, keyNames, Ghost::KeyCount);
			SliderF("Fly Speed", &M.GhostSpeed, 1.0f, 100.0f, "%.0f m/s");
			EndChildren(s);
		}
		EndCard();

		BeginCard(ICON_LC_MONITOR_COG, "INI Mode");
		Toggle("Override Show Flags", &M.ShowFlagsOverride);
		EndCard();
		}
		{
			Column col(1);
			ShowFlagCard(ICON_LC_SPARKLES, "Post FX",   ShowFlagDefs::PostFX,    M.ShowFlagsOverride);
			ShowFlagCard(ICON_LC_MOUNTAIN, "World",     ShowFlagDefs::World,     M.ShowFlagsOverride, false);
			ShowFlagCard(ICON_LC_LAYERS,   "Rendering", ShowFlagDefs::Rendering, M.ShowFlagsOverride, false);
		}
	}

	void Theme()
	{
		auto& T = config.Menu;
		constexpr size_t kColorBytes = offsetof(Structs::MenuThemeConfig, Rounding);
		{
			Column col(0);
			BeginCard(ICON_LC_SWATCH_BOOK, "Presets");
			for (const auto& pr : Structs::ThemePresets)
				if (ListItem(pr.name, memcmp(&T, &pr.theme, kColorBytes) == 0, &pr.theme.Accent))
				{
					const float r = T.Rounding;
					T = pr.theme;
					T.Rounding = r;
				}
			EndCard();

			BeginCard(ICON_LC_SLIDERS_HORIZONTAL, "Shape");
			SliderF("Corner Rounding", &T.Rounding, 0.0f, 12.0f, "%.0f px");
			EndCard();
		}
		{
			Column col(1);
			BeginCard(ICON_LC_PALETTE, "Colors");
			ColorRow("Accent", &T.Accent);
			SubHeader("SURFACES");
			ColorRow("Background", &T.Background);
			ColorRow("Sidebar",    &T.Sidebar);
			ColorRow("Cards",      &T.Panel);
			ColorRow("Controls",   &T.Control);
			ColorRow("Borders",    &T.Border);
			SubHeader("TEXT");
			ColorRow("Text",     &T.Text);
			ColorRow("Dim Text", &T.TextDim);
			Spacer(4.0f);
			if (Buttons("reset", { "Reset Colors" }, true, false) == 0)
			{
				const float r = T.Rounding;
				T = Structs::MenuThemeConfig{};
				T.Rounding = r;
			}
			Note("Saved with the config (Settings > Save).");
			EndCard();
		}
	}

	void Settings()
	{
		static char configName[128] = "config.json";
		static std::vector<std::string> configFiles;
		static bool listed = false;
		if (!listed) { configFiles = config.ListConfigs("configs/"); listed = true; }

		{
			Column col(0);
			BeginCard(ICON_LC_FOLDER, "Configs");
			if (configFiles.empty())
				Note("No configs found.");
			for (const auto& file : configFiles)
				if (ListItem(file.c_str(), file == configName))
					strcpy_s(configName, file.c_str());
			Spacer(6.0f);
			TextInput("##cfg_name", "config name", configName, IM_ARRAYSIZE(configName));
			const std::string path = "configs/" + std::string(configName);
			switch (Buttons("cfg", { "Load", "Save", "Delete" }))
			{
			case 0: if (!config.LoadFromFile(path)) LOG_ERROR("load failed: {}", path); break;
			case 1: if (!config.SaveToFile(path)) LOG_ERROR("save failed: {}", path); else configFiles = config.ListConfigs("configs/"); break;
			case 2: if (config.DeleteConfigFile(path)) configFiles = config.ListConfigs("configs/"); break;
			}
			switch (Buttons("cfg2", { "Refresh", "Open Folder" }, true, false))
			{
			case 0: configFiles = config.ListConfigs("configs/"); break;
			case 1: ShellExecuteA(nullptr, "open", "explorer.exe", ".\\", nullptr, SW_SHOW); break;
			}
			EndCard();

			auto& V = config.Visuals;
			BeginCard(ICON_LC_MONITOR, "Overlay");
			Toggle("Hitmarker", &V.Hitmarker, &V.HitmarkerColor);
			Toggle("Watermark", &V.Watermark, &V.WatermarkColor);
			SliderF("ESP Text Size", &config.GlobalESP.TextSize, 10.0f, 28.0f, "%.0f px");
			SubHeader("RENDER");
			Toggle("VSync",            &V.VSync);
			if (!V.VSync)
				SliderI("FPS Limit (0 = off)", &V.MaxFps, 0, 500, "%.0f fps");
			Toggle("Black Background", &V.Background);
			EndCard();
		}
		{
			Column col(1);
			BeginCard(ICON_LC_ACTIVITY, "Status");
			InfoRow("DMA",        ProcInfo::DmaInitialized   ? "Connected" : "Disconnected", ProcInfo::DmaInitialized   ? Good() : Bad());
			InfoRow("KMBOX",      ProcInfo::KmboxInitialized ? "Connected" : "Disconnected", ProcInfo::KmboxInitialized ? Good() : Bad());
			InfoRow("Main-PC KB", ProcInfo::MainKeyboard     ? "Connected" : "Not ready",    ProcInfo::MainKeyboard     ? Good() : Warn());
			char fps[32];
			ImFormatString(fps, sizeof(fps), "%.1f", ImGui::GetIO().Framerate);
			InfoRow("Overlay FPS", fps, C(Th().Text));
			EndCard();

			BeginCard(ICON_LC_CPU, "Game", nullptr, true, false);
			{
				char buf[32];
				const ImU32 dim = C(Th().TextDim);
				ImFormatString(buf, sizeof(buf), "0x%llX", Globals::ClientBase); InfoRow("Client",   buf, dim);
				ImFormatString(buf, sizeof(buf), "0x%llX", Globals::GWorld);     InfoRow("GWorld",   buf, dim);
				ImFormatString(buf, sizeof(buf), "0x%llX", Globals::GNames);     InfoRow("GNames",   buf, dim);
				ImFormatString(buf, sizeof(buf), "0x%llX", Globals::GObjects);   InfoRow("GObjects", buf, dim);
			}
			EndCard();

			BeginCard(ICON_LC_LOG_OUT, "Session");
			if (Buttons("unload", { "Unload" }, true, false) == 0)
			{
				Globals::Running = false;
				Overlay::shouldRun = false;
				TerminateProcess(GetCurrentProcess(), 0);
			}
			EndCard();
		}
	}
}

void Overlay::RenderMenu()
{
	using namespace SigmaUI;
	ApplyThemeColors();

	struct Nav { int page; const char* icon; const char* label; };
	static const Nav nav[] = {
		{ -1, nullptr, "COMBAT" },
		{ MenuPage_Aim,        ICON_LC_CROSSHAIR,  "Aimbot" },
		{ -1, nullptr, "VISUALS" },
		{ MenuPage_Players,    ICON_LC_USER,       "Players" },
		{ MenuPage_Dinos,      ICON_LC_PAW_PRINT,  "Dinos" },
		{ MenuPage_Structures, ICON_LC_CASTLE,     "Structures" },
		{ MenuPage_World,      ICON_LC_GLOBE,      "World" },
		{ -1, nullptr, "GENERAL" },
		{ MenuPage_Misc,       ICON_LC_GAMEPAD_2,  "Misc" },
		{ MenuPage_Theme,      ICON_LC_PALETTE,    "Theme" },
		{ MenuPage_Settings,   ICON_LC_SETTINGS,   "Settings" },
	};

	static float sel_anim[MenuPage_COUNT] = {}, hover_anim[MenuPage_COUNT] = {};
	static float content_fade = 0.0f;
	static int   last_page = -1;

	constexpr float kW = 780.0f, kH = 560.0f, kSide = 172.0f, kGap = 16.0f;
	const ImVec2 size(kW, kH);
	const ImGuiViewport* vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + (vp->Size.x - kW) * 0.5f, vp->Pos.y + (vp->Size.y - kH) * 0.5f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(size, ImGuiCond_Always);
	ImGui::Begin("##rna_menu", nullptr,
		ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
		ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings);

	const auto& t = Th();
	const ImVec2 o = ImGui::GetWindowPos();
	const auto P = [&](float x, float y) { return ImVec2(o.x + x, o.y + y); };
	ImDrawList* dl = ImGui::GetWindowDrawList();
	Alpha = 1.0f;

	const float R = t.Rounding + 2.0f;
	dl->AddRectFilled(o, P(kW, kH), C(t.Background), R);
	dl->AddRectFilled(o, P(kSide, kH), C(t.Sidebar), R, ImDrawFlags_RoundCornersLeft);
	dl->AddRectFilled(P(kSide - 1.0f, 0.0f), P(kSide, kH), C(t.Border));
	dl->AddRect(o, P(kW, kH), C(t.Border), R, 0, 1.0f);

	{
		const ImVec2 ws = TextSize(Title(), 16.0f, "rna");
		dl->AddText(Title(), 16.0f, P(22.0f, 20.0f), C(t.Text), "rna");
		dl->AddText(Title(), 16.0f, P(22.0f + ws.x, 20.0f), C(t.Accent), ".dma");
	}

	int& page = m_iSelectedPage;
	if (page < 0 || page >= MenuPage_COUNT) page = 0;
	float y = 52.0f;
	for (const Nav& n : nav)
	{
		if (n.page < 0)
		{
			y += 10.0f;
			dl->AddText(Title(), 10.5f, P(22.0f, y), C(t.TextDim), n.label);
			y += 20.0f;
			continue;
		}
		const ImRect r(P(10.0f, y), P(kSide - 10.0f, y + 32.0f));
		ImGui::SetCursorScreenPos(r.Min);
		ImGui::PushID(n.page);
		if (ImGui::InvisibleButton("##nav", r.GetSize())) page = n.page;
		const bool hovered = ImGui::IsItemHovered();
		ImGui::PopID();
		if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

		Approach(sel_anim[n.page],   page == n.page ? 1.0f : 0.0f, 12.0f);
		Approach(hover_anim[n.page], hovered ? 1.0f : 0.0f, 12.0f);
		const float e = Smooth(sel_anim[n.page]), h = Smooth(hover_anim[n.page]);
		if (h * (1.0f - e) > 0.01f)
			dl->AddRectFilled(r.Min, r.Max, C(Fade(t.Text, 0.04f * h * (1.0f - e))), SmallRound());
		if (e > 0.01f)
		{
			dl->AddRectFilled(r.Min, r.Max, C(Fade(t.Accent, 0.14f * e)), SmallRound());
			dl->AddRectFilled(ImVec2(r.Min.x, r.Min.y + 8.0f), ImVec2(r.Min.x + 3.0f, r.Max.y - 8.0f), C(Fade(t.Accent, e)), 1.5f);
		}
		const float cy = r.Min.y + 16.0f;
		const ImVec2 is = TextSize(Icons(), 15.0f, n.icon);
		dl->AddText(Icons(), 15.0f, ImVec2(r.Min.x + 14.0f + (16.0f - is.x) * 0.5f, cy - is.y * 0.5f),
			C(Mix(Mix(t.TextDim, t.Text, h * 0.6f), t.Accent, e)), n.icon);
		const ImVec2 ls = TextSize(Text(), 13.5f, n.label);
		dl->AddText(Text(), 13.5f, ImVec2(r.Min.x + 40.0f, cy - ls.y * 0.5f), C(Mix(t.TextDim, t.Text, ImMax(e, h * 0.7f))), n.label);
		y += 34.0f;
	}

	{
		const bool up = ProcInfo::DmaInitialized;
		const char* label = up ? "DMA connected" : "DMA offline";
		const float sy = kH - 30.0f;
		dl->AddCircleFilled(P(26.0f, sy), 4.0f, up ? C(110, 210, 135) : C(240, 95, 95), 12);
		const ImVec2 ls = TextSize(Text(), 12.5f, label);
		dl->AddText(Text(), 12.5f, P(38.0f, sy - ls.y * 0.5f), C(t.TextDim), label);
	}

	const bool switched = page != last_page;
	if (switched) { content_fade = 0.0f; last_page = page; }
	Approach(content_fade, 1.0f, 12.0f);

	const ImVec2 csize(kW - kSide - 2.0f * kGap, kH - 2.0f * kGap);
	ImGui::SetCursorScreenPos(P(kSide + kGap, kGap));
	if (switched) ImGui::SetNextWindowScroll(ImVec2(0.0f, 0.0f));
	ImGui::BeginChild("##content", csize, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
	CardW = floorf((csize.x - 8.0f - Pages::kColGap) * 0.5f);
	Alpha = Smooth(content_fade);
	ImGui::PushID(page);

	switch (page)
	{
	case MenuPage_Aim:        Pages::Aim();        break;
	case MenuPage_Players:    Pages::Players();    break;
	case MenuPage_Dinos:      Pages::Dinos();      break;
	case MenuPage_Structures: Pages::Structures(); break;
	case MenuPage_World:      Pages::World();      break;
	case MenuPage_Misc:       Pages::Misc();       break;
	case MenuPage_Theme:      Pages::Theme();      break;
	case MenuPage_Settings:   Pages::Settings();   break;
	}

	ImGui::PopID();
	ImGui::EndChild();
	Alpha = 1.0f;
	ImGui::End();
}
