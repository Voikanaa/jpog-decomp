---
paths:
  - "src/toshi/kernel/**"
  - "src/platform/**"
  - "src/ppropertyparser/**"
  - "src/toshi/input/**"
  - "src/toshi/application/**"
  - "src/toshi/inputdx/**"
  - "cmake/DropInDll.cmake"
  - "tests/kernel/**"
  - "tests/input/**"
  - "tests/application/**"
  - "tests/ppropertyparser/**"
  - "tools/make_module_def.py"
---
# Kernel, platform layer and drop-in DLLs

- `src/toshi/kernel/` (lib `toshi_kernel`): every TKernelInterface export except the superseded heap
  internals. Core classes at its root, the rest in `math/ containers/ strings/ file/ memory/ thread/
  time/`, mirrored by `tests/kernel/`. Global `operator new`/`delete` route to `tmalloc`/`tfree` (as
  the original, also in jpog.exe).
- The kernel stays SDL-free: every OS call goes through `src/platform/` (`Thread.h`, `System.h`,
  `CRuntime.h` UTF-16/MSVC-compatible CRT; `win32/`, `posix/` backends).
- `src/ppropertyparser/` (lib `ppropertyparser`), `src/toshi/input/` (`toshi_input`),
  `src/toshi/application/` (`toshi_application`) and `src/toshi/inputdx/` (`toshi_inputdx`,
  DirectInput, x86 only): complete, with drop-in DLLs.
- x86 builds the drop-in DLLs (exports from `tools/make_module_def.py`) and installs them into
  `game_run/`: the kernel (`JPOG_REPLACE_KERNEL`) and the others through
  `jpog_drop_in_dll()` in `cmake/DropInDll.cmake` (`JPOG_REPLACE_<MODULE>`). Default ON; `=OFF`
  restores the original.
- Drop-in DLLs other than the kernel import it: kernel data they use must be `TIMPORT_DATA`
  (`JPOG_IMPORT_ENGINE_DATA`). Their own data gets a macro like `TINPUT_DATA` (`common/abi.h`).
