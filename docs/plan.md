# Roadmap

A living document: update it whenever a phase advances or a decision changes. Findings go in
[modules.md](modules.md) and `docs/formats/`; function-level progress goes in
[progress.md](progress.md).

## Goal
A modern, native, cross-platform build of *Jurassic Park: Operation Genesis* (Windows x64,
Linux x64, macOS arm64 and x64) that runs the original `Data/`, built from a reimplementation of
the game and its Toshi engine.

## Decisions
| Topic | Decision |
|---|---|
| Strategy | Incremental reimplementation. Our x86 `jpog.exe` runs on the engine DLLs (linked through generated import libraries), and all of them are replaced by drop-in DLLs built from our code; every function is verified by differential tests against its original export. An x86 hook DLL for in-game A/B testing is deferred until a runnable original exists. The same source builds the portable game (see Build families). |
| Names | Taken from the exported mangled symbols (`symbols/`, 923 classes); class declarations follow the recovered vtable order (`symbols/vtables.csv`). |
| Memory | `TMemory` keeps its public API and observable behaviour (minimum size 8, alignment, zeroing, failure cases, `Realloc` returning null as in the original) on the C runtime heap instead of the original 32-bit packed heap, which cannot work on x64 and whose layout no other module uses. `TFreeList` is exact. In the hybrid x86 launch our kernel is not linked into `jpog.exe`, so the two heaps never mix; the switch happens when the whole kernel DLL is replaced. |
| Platform | SDL3: window, event loop, keyboard/mouse/gamepad input (replaces DirectInput 8), user paths (`SDL_GetPrefPath` for saves and options). |
| Renderer | bgfx replaces D3D8 and the five `Shaders/D3D` DLLs: each platform's current API by default: Direct3D 12 on Windows, Vulkan on Linux, Metal on macOS, with bgfx falling back to Direct3D 11 or OpenGL 4.3 where they are missing (all selectable with `--renderer`). Shaders are rewritten as bgfx `.sc` files and compiled by bgfx `shaderc` at build time to DXIL (Shader Model 6, for D3D12), DXBC (D3D11), SPIR-V, GLSL and Metal. DXIL uses Microsoft's DirectX Shader Compiler, which Windows builds download (pinned, SHA-256) instead of vendoring; `JPOG_DXC=OFF` falls back to DXBC for D3D12. |
| Audio | miniaudio replaces FMOD 3. |
| Video | FFmpeg (libavformat/libavcodec, which decode Bink 1) replaces Bink. Loaded at run time (`src/shell/FFmpeg.cpp`), never linked or shipped: the FFmpeg 9.1 headers are vendored and only libraries of the same major versions are used, first next to `jpog` (a pinned LGPL shared build from `tools/fetch_ffmpeg.py`, Windows x64 and Linux), then from the system (distribution packages, Homebrew on macOS). Without FFmpeg, videos are skipped. |
| Dev menu | Dear ImGui (SDL3 platform backend plus a small bgfx renderer backend of our own), in development builds. |
| Profiling | Tracy, behind `JPOG_TRACY` (default OFF), wired into `TProfiler` and frame markers. |
| Image output | stb_image_write for screenshots and texture dumps (dev menu, format tools). |
| Dependencies | Vendored in `third_party/`: pinned, unmodified (a documented subset of files is allowed), with version, license, upstream and hash in its README. Each library is added only after the user approves it. |
| Toolchains | Windows: MSVC (VS 2022+ via vswhere) for the x86 verification build and x64. Linux: GCC and Clang. macOS: AppleClang. CMake presets + Ninja, Python 3 tools, Ghidra 12 via REA. |
| CI | GitHub Actions on Windows, Linux and macOS (macOS after a merge, twice a week and by hand, because GitHub is often out of Macs); an ASan/UBSan job (Linux Clang), clang-tidy (portability/bugprone checks) and sccache for faster rebuilds. |

## Build families
- **x86 verification build** (Windows, MSVC): the hybrid `jpog.exe` on the original engine DLLs,
  our drop-in DLLs, and the differential tests against the original exports. It stays as the
  reference that our code is verified with.
- **Portable build** (Windows x64, Linux x64, macOS arm64/x64): our code as static libraries
  linked into a standalone `jpog`, with the platform layer above. Kernel, format and game code
  are shared with the x86 build; only the platform layer differs.

The kernel stays free of SDL: its OS calls (`TThread`, `TMutex`, `TNativeFile`, `THPTimer`,
`TDLL`, `TLocale`, `TProfiler`, `TKernelInterface`) go through a thin `src/platform/` layer
(Win32 and POSIX backends, standard C++ where the semantics allow), so the x86 drop-in DLL gains no
dependencies.

## Code rules
- Code must be portable: no pointer↔int casts, no `sizeof(void*) == 4` assumptions, and explicit
  serialisation for every file format (never cast file bytes onto structs that contain pointers).
- Fixed-width integer types for anything with size semantics: `long` is 64 bits on Linux and
  macOS (LP64) but 32 bits on Windows.
- Game wide strings are UTF-16 (`unsigned short`). `wchar_t` is 32 bits outside Windows, so the
  CRT `wcs*` calls in `TWString` and `TSystem` need our own UTF-16 routines there.
- Paths in the game data use `\` and are case-insensitive: the file layer resolves them against
  the real names on case-sensitive file systems (cached directory index).
- Compiler-specific code goes behind macros in `src/common/` (`TSTDCALL`, `TIMPORT_DATA`, …);
  compiler flags are set per compiler in CMake.
- In the x86 build, `static_assert` class layouts against the original
  (`src/common/layout.h`).
- **Float precision (gameplay):** the renderer creates its D3D8 device without
  `D3DCREATE_FPU_PRESERVE`, so during gameplay the x87 FPU runs at 24-bit precision and every
  `+ - * /` and `sqrt` rounds to float. Use plain `float` arithmetic, in the same operation order.
  The exceptions are the x87 transcendentals (fsin/fcos/fptan/fpatan) and CRT calls
  (pow/log/exp/...): compute those in `double` and round once. Kernel functions such as
  `TMath::ACos` return their double result on the x87 stack, so a caller that uses the value
  directly sees a double, not a float. Differential tests run the original inside
  `GamePrecisionScope` and must match bit for bit. Never build with fast-math, and disable FMA
  contraction (`-ffp-contract=off` on GCC/Clang; Clang contracts by default on arm64).
- Every reimplemented function gets a differential test against the original export (x86).
- Write clean, modern C++20 after the C++ Core Guidelines (see "Code style" in [CONTRIBUTING.md](../CONTRIBUTING.md)),
  not Ghidra transliteration. Cite the original symbol or address only
  where it helps re-verification.

## Phases and milestones
Each milestone has a matching GitHub milestone, with an issue for every work item.

| # | Phase | Exit criterion | Status |
|---|---|---|---|
| 0 | Foundations: symbols, build skeleton, repo/CI | Symbols dumped, skeleton builds in CI | **Done** |
| 0b | A runnable original for in-game testing | The retail exe runs with the physical disc | Blocked: no physical disc available; not required for engine work |
| 1 | Hook framework (x86) | **M1:** the game boots with the hook DLL and zero hooks | Deferred: needs a legitimately runnable original (0b) |
| L1 | Launch: our exe on the engine DLLs | `jpog.exe` opens the game window | **Done**, also on our `TKernelInterface.dll` and `PPropertyParser.dll`, with a clean exit |
| L2 | Launch: front end | Intro and main menu render from the original data | **Done** on our `TKernelInterface.dll` and `PPropertyParser.dll`: licences, intro movie, title and main menu, with video, music, sound, mouse and keyboard (#21). The other screens follow |
| P | Portable foundation (parallel to phases 2–5) | **P1:** kernel, PPropertyParser and the unit tests build and pass on Windows x64, Linux and macOS in CI (`src/platform/`, multi-compiler CMake, presets). **P2:** the portable shell `jpog` opens an SDL3 window with bgfx, the ImGui dev menu, miniaudio and the run-time FFmpeg loader, and passes a headless smoke run in CI | P1 done: `src/platform/` (Win32, POSIX), GCC/Clang/AppleClang presets, CI on Windows, Linux (GCC, Clang, ASan/UBSan, clang-tidy) and macOS. Dependencies vendored. P2 done on Windows, smoke-tested on Linux and macOS (#37): `src/shell/` opens an SDL3 window with bgfx (D3D11, D3D12, Vulkan, OpenGL checked on Windows), the ImGui developer menu, miniaudio and the FFmpeg loader; `jpog --smoke` runs headless in CI. **Done:** FFmpeg 9.0 headers vendored, `tools/fetch_ffmpeg.py` for the pinned libraries, Bink decoders detected at run time (#36) |
| 2 | TKernelInterface (memory → strings → math → RTTI → containers → files → events → scheduler → timers → lexer) | **M2:** the game boots with the kernel fully replaced | **Done:** every export reimplemented and verified (heap internals superseded); L2 runs on our `TKernelInterface.dll` |
| 3 | File formats (tmd/tml/tkl, fsm/inx/nwt, ttx/tto, gui, strpool, saves) | Parsers load every file of each type in `Data/` | Catalogue of every `Data/` format in [formats/](formats/README.md); `.ini`, `.tml`, `.tkl` and the files of saved games are verified, `.tmd` except for its meshes. The game code reads the others, but they aren't documented yet |
| 4 | Remaining engine modules (render, property parser, GUI, input, terrain, PGUI, SimJPTerrain, Units) | **M3:** a mission loads through our render and resource code | `PPropertyParser`, `TApplication`, input, `TRenderInterface`, `TRenderD3DInterface`, `TLineShaderD3D`, `TSysShaderD3D`, `TSpriteShaderD3D`, `TSkinShaderD3D`, `TTerrainShaderD3D`, `PGUIRenderer`, `TGuiInterface`, `PGUICore`, `SimJPTerrain` and `TTerrainInterface` done (100%, drop-in DLLs), and `Units` (linked into `jpog_units`). The portable renderer on bgfx is part of phase 6 |
| 5 | Game code (SimJP.exe), subsystem by subsystem | **M4:** the full game is playable on our code | Every original function is reimplemented (#116). A new park runs in `jpog.exe`; missions and saved games still have to be tested in the game. The known flaws of the original are in [original-bugs.md](original-bugs.md); fixes for them come as an optional layer (#179) |
| 6 | Platform swap and portable builds | **M5:** the portable build reaches the menu on Windows, Linux and macOS. **M6:** it plays a full mission and loads/saves original saves on all three | Not started |

## Verification strategy
- **Per function:** a differential test calls the original export and our implementation with
  the same inputs from the x86 test harness (`tests/`) and requires a bit-exact match. When the
  decompiler's operand order is ambiguous, the disassembly decides.
- **Per module:** `jpog.exe` keeps running on the mix of original and reimplemented modules. Once
  a runnable original exists, the hook DLL adds per-function A/B toggles in the real game.
- **Per format:** the parser must handle every matching file in `Data/` (a tool script runs over
  the whole folder).
- **Portable:** the unit tests (everything but the differential tests) run on all three OSes;
  sanitizers on Linux; a headless smoke run of `jpog` (bgfx Noop renderer).
- **Continuous:** CI builds the Windows and Linux presets and runs the repository checks on every pull
  request, and adds macOS on `main`.
