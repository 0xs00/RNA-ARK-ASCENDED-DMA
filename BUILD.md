# Build & Dependencies

## Requirements

### Hardware
- Second PC for the cheat (ARK runs on the first).
- DMA device supported by MemProcFS — any FPGA board (Squirrel, 35T, 75T, CaptainDMA, etc.).
- Optional: KMBOX (Net or B-Pro) for mouse / keyboard injection.

### Software
- Windows 10 / 11 (x64).
- Visual Studio 2022 or 2026, workload **Desktop development with C++**.
- Windows 10 SDK (10.0.x).
- Platform toolset **v143**.
- C++ standard **C++20**.

## Build

### Visual Studio
1. Open `project-d.sln`.
2. Pick `Release` + `x64`.
3. Build Solution (F7). Output → `Out/Release/project-d.exe`.

### CLI (MSBuild)
```bat
"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe" ^
    project-d.sln /p:Configuration=Release /p:Platform=x64 /m
```

## Run

### Preview the menu (no DMA, no game)
```
project-d.exe --preview
```
`INSERT` toggles the menu, `END` quits.

### Normal use
Run `project-d.exe` from `Out/Release/`. The launcher waits for `ArkAscended.exe` on the target PC, initialises the DMA device, then injects the overlay.

The following files must live next to the exe at runtime (MSBuild copies them from `DMALibrary/libs/` to `Out/Release/`):
- `leechcore.dll`
- `vmm.dll`
- `FTD3XX.dll` (for FTDI-based FPGAs)
- `info.db` (symbol cache for MemProcFS)

---

## Bundled dependencies

Everything the project needs is in the repo. No package manager or external download required.

| Library | Version | Path | License |
|---|---|---|---|
| [MemProcFS / VMM](https://github.com/ufrisk/MemProcFS) | shipped `.lib` / `.dll` | `DMALibrary/libs/` | AGPL-3.0 |
| DMALibrary wrapper | — | `DMALibrary/` | — |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.92.8 | `project-d/External/imgui/` | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.11.2 | `project-d/External/json.hpp` | MIT |
| [spdlog](https://github.com/gabime/spdlog) | 1.14.1 | `project-d/External/spdlog/` | MIT |
| [Lucide](https://lucide.dev) icon font | — | `project-d/External/imgui/font.h` | ISC |
| Montserrat font | — | `project-d/External/imgui/fonts/` | SIL Open Font License 1.1 |

Backends used from ImGui: `imgui_impl_dx11`, `imgui_impl_win32`. Other backends (dx9/dx10/dx12) are not included.

## Project layout

```
RNA-ARK-ASA/
├── DMALibrary/              VMM wrapper (Memory, scatter, patterns, Kmbox)
│   ├── libs/                vmm + leechcore libs/headers + info.db
│   ├── Memory/              Memory.h/.cpp, Scatter, InputManager
│   └── nt/                  Windows NT structs
├── project-d/
│   ├── Source/
│   │   ├── Config/          Config (json) + Structs + StructTypes + ShowFlagDefs
│   │   ├── Dma/             DMA init glue
│   │   ├── Features/
│   │   │   ├── Aimbot/      not implemented
│   │   │   ├── ESP/         background worker + skeleton thread + draw
│   │   │   └── Misc/        LongArms, InfiniteWeight, MountMods (Instant Turn),
│   │   │                    WeaponMods, Ghost, ShowFlags
│   │   ├── Kmbox/           KMBOX client
│   │   ├── Launcher/        pre-launch window
│   │   ├── Math/
│   │   ├── Misc/            PreviewScene, Animation, Timer, Exception
│   │   ├── Overlay/         DX11 overlay, SigmaUI, fonts, remote keyboard
│   │   ├── Pch/             precompiled header
│   │   ├── SDK/             Unreal Engine 5 reflection (FName, GObjects,
│   │   │                    PatternScan, ClassFilter, PropertyWalker, Offsets)
│   │   └── main.cpp
│   ├── External/            imgui, json, spdlog
│   └── Resources/           AppIcon + armor piece icons
└── project-d.sln
```