<div align="center">

# jpog-decomp

### A native, cross-platform reimplementation of *Jurassic Park: Operation Genesis* (2003)

<p>
<a href="https://github.com/Voikanaa/jpog-decomp/actions/workflows/ci.yml"><img alt="CI" src="https://img.shields.io/github/actions/workflow/status/Voikanaa/jpog-decomp/ci.yml?branch=main&label=CI&style=flat-square&logo=githubactions&logoColor=white"></a>
<a href="docs/progress.md"><!-- coverage-badge:begin --><img alt="Reimplemented" src="https://img.shields.io/badge/reimplemented-10.0%25-red?style=flat-square"><!-- coverage-badge:end --></a>
<a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue?style=flat-square"></a>
<img alt="Status: early development" src="https://img.shields.io/badge/status-early%20development-orange?style=flat-square">
<br>
<img alt="Platforms: Windows, Linux, macOS" src="https://img.shields.io/badge/target-Windows%20%C2%B7%20Linux%20%C2%B7%20macOS-0078D6?style=flat-square">
<img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white">
<img alt="CMake + Ninja" src="https://img.shields.io/badge/build-CMake%20%2B%20Ninja-064F8C?style=flat-square&logo=cmake&logoColor=white">
<img alt="SDL3 + bgfx" src="https://img.shields.io/badge/stack-SDL3%20%C2%B7%20bgfx-5C2D91?style=flat-square">
<img alt="Ghidra" src="https://img.shields.io/badge/analysis-Ghidra-C21325?style=flat-square">
</p>

[Roadmap](docs/plan.md) · [Progress](docs/progress.md) · [Binary map](docs/modules.md) · [File formats](docs/formats/README.md) · [Milestones](https://github.com/Voikanaa/jpog-decomp/milestones) · [Contributing](CONTRIBUTING.md) · [Credits](CREDITS.md)

</div>

---

*Jurassic Park: Operation Genesis* was built by Blue Tongue Entertainment on their in-house
**Toshi** engine; its PC version shipped as a 32-bit Windows game on Direct3D 8, FMOD 3, Bink
video and SecuROM, a stack that is increasingly hard to run today. **jpog-decomp** rebuilds the game and its engine in
modern, portable C++20, function by function, with the goal of a **native build for Windows,
Linux and macOS that plays the original game data unchanged.**

> [!IMPORTANT]
> This repository contains no game code, assets or binaries. You need your own legally obtained
> PC copy of the game.

## Highlights

- **Verified against the original.** Differential tests call the original DLL exports with the
  same inputs as ours and require identical results, down to the last floating-point bit. The
  suite runs over 3 million assertions.
- **Original names and ABI.** Nearly 23,000 exported symbols give us the original class and
  method names, signatures and virtual method order. Our code exports the same mangled names, so
  it drops straight into the original game.
- **Running from day one.** Our own `jpog.exe` already opens the game window on our Toshi kernel
  and `PPropertyParser.dll`, with the rest of the original engine DLLs still in place.
- **Built to outlive the original.** Portable code rules from the start (no 32-bit pointer
  assumptions, explicit file parsing, UTF-16 strings, case-insensitive paths), so the same source
  can become a standalone game on SDL3, bgfx, miniaudio and FFmpeg.

## Progress

<a href="docs/progress.md">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/progress-dark.svg">
    <img alt="Reimplementation progress per module" src="docs/progress-light.svg" width="100%">
  </picture>
</a>

<sub>Generated from the x86 build by <code>tools/coverage.py</code>: a function counts once our build defines
it under the original mangled name, which guarantees the same signature and calling convention.</sub>

### Roadmap

```mermaid
flowchart TB
    subgraph X86["Hybrid x86 build"]
        direction LR
        F["✅ Foundations<br/>symbols · build · CI"] --> L1["✅ Launch 1<br/>jpog.exe on our kernel"] --> M2["🚧 M2<br/>kernel replaced"] --> M3["M3<br/>a mission loads"] --> M4["M4<br/>playable on our code"]
    end
    subgraph PORT["Portable build"]
        direction LR
        P["✅ P<br/>portable foundation"] --> M5["M5<br/>main menu on all three"] --> M6["M6<br/>full mission + saves"]
    end
    X86 --> PORT
    classDef done fill:#1f883d,stroke:#116329,color:#ffffff
    classDef wip fill:#bf8700,stroke:#7d4e00,color:#ffffff
    classDef todo fill:#57606a,stroke:#424a53,color:#ffffff
    class F,L1,P done
    class M2 wip
    class M3,M4,M5,M6 todo
    style X86 fill:transparent,stroke:#8c959f,stroke-dasharray:4 3
    style PORT fill:transparent,stroke:#8c959f,stroke-dasharray:4 3
```

<details>
<summary><b>Milestone details</b></summary>

| | Milestone | Goal |
|:-:|---|---|
| ✅ | Foundations | Symbols, build system, CI, analysis tooling |
| ✅ | Launch 1 | Our `jpog.exe` opens the game window on our kernel and `PPropertyParser.dll` |
| 🚧 | **M2** | Kernel replaced: the game boots to the front end on our `TKernelInterface.dll` |
| ✅ | P | Portable foundation: kernel, tests and the portable `jpog` (SDL3 + bgfx, developer menu, FFmpeg loaded at run time) on Windows, Linux and macOS |
| ⏳ | M3 | A mission loads through our renderer and resource code |
| ⏳ | M4 | The full game is playable on our code |
| ⏳ | M5 | The portable build reaches the main menu on Windows, Linux and macOS |
| ⏳ | M6 | The portable build plays a full mission with original saves |
| ⏸️ | M1 | In-game A/B testing through a hook DLL (deferred: needs a runnable original) |

[Progress log](docs/progress.md) · [Roadmap](docs/plan.md) · [GitHub milestones](https://github.com/Voikanaa/jpog-decomp/milestones)

</details>

## Getting started

Two builds come from the same source. The 32-bit Windows build runs `jpog.exe` on the original
engine DLLs and verifies our code against them. The portable build (Windows x64, Linux, macOS)
produces the standalone `jpog`: today an SDL3 window rendered with bgfx, with the developer menu
(F1) showing the renderer, audio device and kernel state.

| Requirement | |
|---|---|
| Compiler | **Windows:** Visual Studio 2022+ or Build Tools with the C++ x86/x64 tools (found via `vswhere`). **Linux:** GCC or Clang with C++20, CMake 3.28+, Ninja. **macOS:** Xcode command line tools, CMake 3.28+, Ninja |
| Tools | Python 3.10+, Git, [uv](https://docs.astral.sh/uv/) (recommended) |
| Game | Your own PC copy of *Jurassic Park: Operation Genesis*, in `original_game/` (copy the installed game folder there) |
| Analysis (optional) | Ghidra 12.2 and JDK 21+ |

```bat
git clone https://github.com/Voikanaa/jpog-decomp.git
cd jpog-decomp
git config core.hooksPath .githooks   :: pre-commit checks
uv sync                               :: .venv with the pinned clang-format and ruff
:: without uv: python -m venv .venv && .venv\Scripts\pip install -r requirements-dev.txt

tools\build.bat x86-debug             :: 32-bit jpog.exe, our drop-in DLLs, all tests
tools\build.bat x64-debug             :: portable jpog, x64 libraries, portable tests
build\x64-debug\src\shell\jpog.exe    :: --renderer d3d12|d3d11|vulkan|opengl, --smoke, --help
```

On Linux and macOS: `python3 tools/build.py linux-debug` (or `linux-release`, `linux-asan`,
`macos-debug`, `macos-release`). Linux needs the X11, Wayland, OpenGL and audio development
headers for the vendored SDL3 and bgfx; the list is `LINUX_DEV_PACKAGES` in
[`.github/workflows/ci.yml`](.github/workflows/ci.yml).

- The first x86 build copies `original_game/` to `game_run/`. Every build installs `jpog.exe`,
  `TKernelInterface.dll` and `PPropertyParser.dll` there, and the game runs from that folder. Delete
  it to start with a fresh copy; `original_game/` itself is never changed.
  `"-DJPOG_REPLACE_KERNEL=OFF"` or `"-DJPOG_REPLACE_PPROPERTYPARSER=OFF"` restores an original DLL.
- Differential tests load the original DLLs from `original_game/` and are skipped without the game,
  as in CI. `-DJPOG_ORIGINAL_DIR=<folder>` uses a game installed somewhere else.
- The portable `jpog` renders with Direct3D 12 on Windows, Vulkan on Linux and Metal on macOS by
  default. Windows x64 builds download the pinned DirectX Shader Compiler into `.cache/` for the
  Direct3D 12 shaders; `"-DJPOG_DXC=OFF"` builds offline with DXBC shaders instead.
- Most of a clean portable build is bgfx's shader compiler. `python tools/build_shaderc.py` builds it
  once; pass `-DJPOG_SHADERC=.cache/shaderc/shaderc` (`shaderc.exe` on Windows) to reuse it.
- Videos need FFmpeg 9: `python tools/fetch_ffmpeg.py --install build/x64-debug/src/shell` (Windows
  x64, Linux) or Homebrew's `ffmpeg` on macOS. Without it, `jpog` runs and skips the videos.
- CI builds with `"-DJPOG_WERROR=ON"`; pass it locally to match.

## Repository layout

```
src/
  common/            ABI macros, layout checks
  platform/          OS layer under the kernel: threads, files, libraries, C runtime (Win32, POSIX)
  toshi/kernel/      TKernelInterface.dll (math, containers, strings, file, memory, thread, time)
  toshi/…            declarations of the other engine DLLs (application, render, renderd3d, gui)
  ppropertyparser/   PPropertyParser.dll
  game/              jpog.exe: WinMain, application task tree, options, crash handler
  shell/             portable jpog: SDL3 window, bgfx, Dear ImGui developer menu, miniaudio
tests/               doctest suite: unit and differential tests, original-DLL loader
symbols/             exports, imports, classes and vtables of every original module
docs/                roadmap, progress log, binary map, file-format catalogue
tools/               analysis, build and maintenance scripts
cmake/               import libraries for the original engine DLLs
third_party/         pinned, vendored dependencies
```

<details>
<summary><b>Tools</b></summary>

| Script | Purpose |
|---|---|
| `tools/build.py` | Configure, build and test a CMake preset on any OS (`-DOPTION=VALUE` arguments allowed; `tools\build.bat` wraps it) |
| `tools/build_shaderc.py` | Build bgfx's shader compiler once, to reuse it across portable builds (`JPOG_SHADERC`) |
| `tools/ghidra_export.py` | Headless Ghidra decompilation of the original modules into `analysis/` (gitignored) |
| `tools/decomp_show.py` | Look up decompiled functions by name or address |
| `tools/resolve_imports.py` | Name the engine calls in the game's decompilation |
| `tools/x87_expr.py` | Recover the exact floating-point evaluation order of an original function |
| `tools/dump_exports.py` | Regenerate `symbols/` from the original binaries |
| `tools/dump_vtables.py` | Recover the virtual method order of every exported class |
| `tools/fetch_ffmpeg.py` | Download the pinned FFmpeg 9.0 libraries for Bink videos and install them next to `jpog` (Windows x64, Linux) |
| `tools/coverage.py` | Measure coverage; regenerates [docs/progress.md](docs/progress.md), the badge and the progress card |
| `tools/make_import_lib.py` | Import libraries for the original engine DLLs (used by CMake) |
| `tools/make_module_def.py` | Export tables (`.def`) for our drop-in DLLs (used by CMake) |
| `tools/format.py` | Format all C++ with the pinned clang-format 20.1.8 |
| `tools/check_repo.py` | Hygiene check: no game files, nothing over 5 MB |
| `tools/msvc.py` | Locate the MSVC tools without hardcoded paths |

</details>

## Documentation

| | |
|---|---|
| [Roadmap](docs/plan.md) | Goal, technical decisions, code rules, phases and verification strategy |
| [Progress](docs/progress.md) | Per-module coverage table and the development log |
| [Binary map](docs/modules.md) | The original modules, their exports and dependencies |
| [File formats](docs/formats/README.md) | Every file type in `Data/`: structure, status and sources |
| [Contributing](CONTRIBUTING.md) | Ground rules, workflow, commits and code style |
| [Credits](CREDITS.md) | The community research this project builds on |
| [Security](SECURITY.md) | How to report a vulnerability privately |

## Credits

This project stands on more than twenty years of community research into *Operation Genesis* and
the Toshi engine. **We build on published facts, never on code:** findings are cited, checked
against the original binaries and data before we rely on them, and credited in full in
[CREDITS.md](CREDITS.md).

| | |
|---|---|
| **Decompilation** | [OpenJPOG](https://github.com/AdventureT/OpenJPOG) by AdventureT and InfiniteC0re · [OpenBarnyard](https://github.com/InfiniteC0re/OpenBarnyard) by InfiniteC0re · [OpenToshi](https://github.com/AdventureT/OpenToshi) by AdventureT |
| **File formats** | [The first JPOG format spec](https://www.trescom.org/hosted/andres_james/jpog/jpog_formats.html) by Andres James (2003) · [ojpog.io](https://github.com/OpenJPOG/org.equinoxscripts.ojpog.io) by equinox- · [jpog-blender](https://github.com/HENDRIX-ZT2/jpog-blender) and [convert-ppm](https://github.com/HENDRIX-ZT2/convert-ppm) by HENDRIX-ZT2 |
| **Modernisation** | [JPOG-Modernize](https://github.com/Newbie1337x/JPOG-Modernize) by Newbie1337x |
| **Community** | [Jurassic Mainframe](https://jurassicmainframe.forumotion.com/f17-jp-operation-genesis) · [Jurassic Mods](https://jurassicmods.darkbb.com) · [ModDB](https://www.moddb.com/games/jurassic-park-operation-genesis) · [Nexus Mods](https://www.nexusmods.com/jurassicparkopgen) · [JPOG Wiki](https://jpog.fandom.com) |
| **Original game** | Blue Tongue Entertainment, published by Universal Interactive (2003) |
| **Tools** | [Ghidra](https://github.com/NationalSecurityAgency/ghidra) · [doctest](https://github.com/doctest/doctest) · libraries of the portable build in [third_party/](third_party/README.md) |

<sub>Missing from the list, or got a detail wrong? Please [open an issue](https://github.com/Voikanaa/jpog-decomp/issues).</sub>

## License and legal

The project's own code, tools and documentation are licensed under the
[GNU General Public License v3.0 or later](LICENSE). Vendored libraries keep their own licenses
([third_party/README.md](third_party/README.md)).

*Jurassic Park*, *Jurassic Park: Operation Genesis* and their logos are trademarks of Universal
City Studios and Amblin Entertainment; the game and the Toshi engine belong to their respective
rights holders. This is an unofficial, non-commercial fan project, not affiliated with or
endorsed by them, and the license above does not cover the game, its assets, names or logos.
The repository contains only original code, tools and documentation, plus symbol names
extracted from the binaries for interoperability.
