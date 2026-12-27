#include <Pch.hpp>

#include <Features.hpp>
#include <Overlay.hpp>
#include <Launcher/Launcher.hpp>
#include <Misc/PreviewScene.hpp>
#include "spdlog/sinks/basic_file_sink.h"
#include <io.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

int main(int argc, char** argv)
{
    timeBeginPeriod(1);

    bool previewMode = false, previewNoMenu = false;
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--preview") == 0 || strcmp(argv[i], "-p") == 0)
            previewMode = true;
        if (strcmp(argv[i], "--nomenu") == 0)
            previewNoMenu = true;
        if (strcmp(argv[i], "--page") == 0 && i + 1 < argc)
            Overlay::m_iSelectedPage = atoi(argv[++i]);
    }

    if (HWND console = GetConsoleWindow())
        ShowWindow(console, SW_HIDE);

    SetConsoleTitleA("RNA - Debug");
    spdlog::set_level(spdlog::level::trace);

    try
    {
        std::filesystem::create_directory("logs");
        auto now = std::time(nullptr); std::tm tm{}; localtime_s(&tm, &now);
        char ts[32]; std::strftime(ts, sizeof(ts), "%Y-%m-%d_%H-%M-%S", &tm);
        std::string path = std::string("logs/all_") + ts + ".log";

        FILE* fp = nullptr;
        if (freopen_s(&fp, path.c_str(), "w", stdout) == 0 && fp)
        {
            setvbuf(stdout, nullptr, _IOLBF, 1024);
            _dup2(_fileno(stdout), _fileno(stderr));
            setvbuf(stderr, nullptr, _IONBF, 0);
        }
    }
    catch (...) { /* non-fatal */ }

    Launcher::AttachLogSink();

    cout << "RNA ASA\n";
    LOG_INFO("=== RNA ASA starting ===");

    if (!c_exception_handler::setup())
    {
        LOG_ERROR("Failed to setup Exception Handler");
        this_thread::sleep_for(chrono::seconds(5));
        return 1;
    }

    if (!config.Init())
    {
        LOG_ERROR("Failed to initialize Config");
        this_thread::sleep_for(chrono::seconds(5));
        return 1;
    }

    if (previewMode)
    {
        LOG_INFO("Preview mode: menu + fake ESP scene (no DMA / game)");
        if (!overlay.Create())
        {
            LOG_ERROR("Preview: overlay failed");
            return 1;
        }
        Overlay::SetMenuOpen(!previewNoMenu);
        PreviewScene::SetupCamera();
        PreviewScene::ShowEverything();
        {
            auto actors = PreviewScene::BuildActors();
            esp.SetPreviewSkeletons(PreviewScene::BuildSkeletons(actors));
            esp.SetPreview(std::move(actors));
        }
        while (overlay.shouldRun)
        {
            overlay.StartRender();
            if (overlay.shouldRenderMenu)
                overlay.RenderMenu();
            if (ImDrawList* bg = overlay.GetBackgroundDrawList())
            {
                PreviewScene::DrawBackdrop(bg);
                esp.Update(bg);
            }
            overlay.EndRender();
            if (Input::Pressed(VK_END))
                break;
        }
        overlay.Destroy();
        Globals::Running = false;
        ExitProcess(0);
    }

    for (;;)
    {
        if (!Launcher::Prompt())
            return 0;

        bool deviceFailed = false;
        const bool found = Launcher::WaitFor(GAME_NAME, 60, [&]
        {
            if (!mem.Init(GAME_NAME))
            {
                deviceFailed = !Memory::DeviceReady();
                return deviceFailed;
            }
            return mem.GetBaseDaddy(CLIENT_DLL) != 0;
        });
        if (deviceFailed)
        {
            LOG_ERROR("DMA failed");
            Launcher::Fail("DMA failed");
            return 1;
        }
        if (found)
            break;

        LOG_WARN("{} not found in 60 s", GAME_NAME);
        Launcher::Rearm("ArkAscended.exe not found (60s)");
    }

    auto fail = [](const char* step)
    {
        LOG_ERROR("{}", step);
        Launcher::Fail(step);
    };

    Launcher::SetProgress(0.10f, "Kmbox");
    if (config.Kmbox.Enabled)
    {
        if (Kmbox.InitDevice(config.Kmbox.Ip, config.Kmbox.Port, config.Kmbox.Uuid) != 0)
        {
            fail("Kmbox failed");
            return 1;
        }
        ProcInfo::KmboxInitialized = true;
    }
    else
    {
        ProcInfo::KmboxInitialized = false;
    }

    Launcher::SetProgress(0.25f, "DMA");
    if (!dma.Init())
    {
        fail("DMA failed");
        return 1;
    }

    Launcher::SetProgress(0.55f, "SDK");
    if (!sdk.Init())
    {
        fail("SDK failed");
        return 1;
    }

    Launcher::SetProgress(0.75f, "Features");
    if (!features.Init())
    {
        fail("Features failed");
        return 1;
    }

    Launcher::SetProgress(0.90f, "Overlay");
    if (!overlay.Create())
    {
        fail("Overlay failed");
        return 1;
    }

    Launcher::SetProgress(1.00f, "Ready");
    Launcher::Close();

    LOG_INFO("Initialization complete! Press INSERT to toggle the menu");

    while (overlay.shouldRun)
    {
        TIMER("Global render");

        overlay.StartRender();

        if (overlay.shouldRenderMenu)
            overlay.RenderMenu();

        if (ImDrawList* drawList = overlay.GetBackgroundDrawList())
            esp.Update(drawList);

        overlay.EndRender();
    }

    overlay.Destroy();

    Globals::Running = false;
    ExitProcess(0);
    return 0;
}
