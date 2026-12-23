---
paths:
  - "src/game/**"
  - "src/toshi/{application,render,renderd3d,gui,input,terrain}/**"
  - "src/pgui{core,renderer}/**"
  - "tests/game/**"
  - "cmake/OriginalModules.cmake"
  - "tools/make_import_lib.py"
---
# jpog.exe on the original engine (x86)

- `src/game/` (**jpog.exe**): WinMain, `AApplication` with the original task tree,
  `ARootTask`/`ARenderer` skeletons, `AMaterialLibraryFiles` (which `.tml` to load),
  `AGUISystem` (screen and scenes; no input or menus yet, #53), `AOptions`/`AOptionLogic`
  (`Options.ini`, display mode), `AConstants` (`Constant.ini`), `ALocale`, `CrashHandler`.
- Declarations only: `src/toshi/application/`, `render/`, `renderd3d/`, `gui/`, `input/`, `terrain/`,
  `src/pguicore/` and `src/pguirenderer/`. They must match the original signatures and vtable order.
- **Hybrid launch:** `jpog.exe` links the engine DLLs via import libs generated from `symbols/`
  (`tools/make_import_lib.py`, `cmake/OriginalModules.cmake`, `jpog_original_module(Name)`).
  Configuring copies `original_game/` to `game_run/` if that is missing; each build installs
  `jpog.exe` there, and it must run there. Crashes write `game_run/jpog_crash.log`.
- Launch 1 (window + D3D8 device) is reached, also on **our DLLs**.
- The engine cannot delete its renderer (teardown frees the display texture before `DestroyDisplay`
  uses it, #20): `AApplication` keeps it alive until process exit; fix this in our own
  `TRenderD3DInterface`.
- No hook DLL yet (deferred, #2).
