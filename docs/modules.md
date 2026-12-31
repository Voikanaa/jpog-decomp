# Original binaries

All modules are 32-bit PE files. The engine and game DLLs were compiled with **Intel C++ 5.0.1** (build 020125Z) in
its Visual C++ 6 mode and linked with Microsoft's linker 6.0. They contain their command lines, for example
`-Qvc6 -nologo -Gz -MD -W3 -vmg -vmm -Zi -O2` (`-Gz`: `__stdcall` is the default; `-vmg -vmm`: general pointers to
members, for up to multiple inheritance). `SimJP.exe` has no such text, but Intel's libmmd and its many 80-bit
spills point to the same compiler. Every engine/game module exports its C++ API by mangled name.
Full tables, regenerated with `python tools/dump_exports.py`, are in `symbols/<module>.exports.csv` /
`.imports.csv`, and the per-class summary is in `symbols/classes.csv` (923 classes). Reimplementation status
per module is in [progress.md](progress.md), the game's data files in [formats/](formats/README.md).

| Module | Exports | Role | Depends on |
|---|---:|---|---|
| TKernelInterface.dll | 1745 | Toshi core: tmalloc/tfree, strings, math, TClass RTTI, containers, files, events, scheduler, timers, lexer | libmmd, msvcrt |
| TApplication.dll | 17 | TApplication main loop | Kernel, winmm |
| TInputInterface.dll | 103 | Abstract input devices/events | Kernel |
| TInputDXInterface.dll | 111 | DirectInput 8 backend | Input, Kernel, dinput8 |
| TRenderInterface.dll | 1115 | Abstract renderer: resources, materials, meshes, skeletons, animation | Kernel |
| TRenderD3DInterface.dll | 345 | Direct3D 8 backend, TMSWindow, order tables | Render, Kernel, d3d8 |
| TTerrainInterface.dll | 234 | Terrain sections/LOD | Render, Kernel |
| PPropertyParser.dll | 266 | PProperties text/value parser | Kernel |
| TGuiInterface.dll | 1294 | TGUIWidget tree, GUI deserialisation | PProperty, Input, Kernel |
| PGUICore.dll | 938 | Game GUI widgets (menus, tables) | TGui, PProperty |
| PGUIRenderer.dll | 152 | GUI texture/font factories on TRender | TGui, Render |
| SimJPTerrain.dll | 327 | ASimJPTerrain, height field, Perlin noise | TTerrain |
| Units.dll | 233 | Unit definitions/UI glue | many |
| Shaders/D3D/T{Line,Skin,Sprite,Sys,Terrain}ShaderD3D.dll | 59–316 | D3D8 shader plugins | Render, RenderD3D |
| SimJP.exe | 15439 | The game (A* classes: AUnit, AMission, AParkManager, AVisitorInterface, …) | everything |
| fmod.dll (FMOD 3, UPX), binkw32.dll (Bink 1), libmmd.dll (Intel libm) | – | third-party | – |

The PC version never received an official patch, so these are the files of version 1.0, the only one.

## Copy protection
The retail `SimJP.exe` is protected by SecuROM and needs the original physical disc.

This project does not contain, document or distribute any way of circumventing the protection.
Analysis is static, plus differential tests against the unprotected engine DLLs. In-game
testing of the original needs the physical disc. The final reimplementation does not use the
original executable at all.

Facts relevant to the reimplementation:
- The game's own import table (IAT) is at `0x739000` in `.rdata`.

## Game startup (WinMain, 0x484330)
- Creates the mutex "JPOPERATIONGENESIS" and exits if another instance is running.
- Checks for the game disc and exits without it. The reimplementation has no such check.
- Parses `-fullscreen` (clears byte `0x83D700`) and `-nonexclusiveinput` (clears byte
  `0x83D704`), then calls `TApplication::Create(ecx=0x8B8580, "Jurassic Park: Operation Genesis -
  (c) Blue Tongue Software", argc, argv)`.

## Largest game classes (exported members)
AActiveUnit 478, AMission 248, AVisitorInterface 204, AMiniGameState 197, AUnit 169,
AUnitDinosaur 163, ASafariSteer 154, AParkManager 150, AUnitBuilding 149, ASteer 144.
