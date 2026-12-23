---
paths:
  - "src/toshi/kernel/**"
  - "src/platform/**"
  - "src/ppropertyparser/**"
  - "tests/kernel/**"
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
- `src/ppropertyparser/`: lib `ppropertyparser` + drop-in DLL, complete.
- x86 builds `TKernelInterface.dll` and `PPropertyParser.dll` (exports from
  `tools/make_module_def.py`) and installs them into `game_run/` (`JPOG_REPLACE_KERNEL` /
  `JPOG_REPLACE_PPROPERTYPARSER`, default ON; `=OFF` restores the original).
- Drop-in DLLs other than the kernel import it: kernel data they use must be `TIMPORT_DATA`
  (`JPOG_IMPORT_ENGINE_DATA`).
