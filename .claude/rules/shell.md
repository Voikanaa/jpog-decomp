---
paths:
  - "src/shell/**"
  - "tools/fetch_ffmpeg.py"
---
# Portable shell `jpog` (not x86)

- SDL3 (window/input/paths), bgfx (D3D12/Vulkan/Metal; `shaderc`, DXC fetched to `.cache/` for DXIL),
  Dear ImGui dev menu (F1), miniaudio (for FMOD 3), stb_image_write, Tracy (`JPOG_TRACY`).
- `FFmpeg.cpp`: FFmpeg 9 loaded at run time for Bink videos (`tools/fetch_ffmpeg.py`).
- `GameData.cpp`: the user's game folder: `--data`, else the remembered one (`game_folder.txt` in
  `SDL_GetPrefPath`), else SDL's folder picker; the kernel's `local` file system then points there. Only
  read it: anything the game saves must go to the user folder. `--smoke` never asks or remembers.
- `jpog.manifest` makes UTF-8 the code page, so `src/platform/win32` opens SDL's UTF-8 paths.
- Command line: `--smoke` (the ctest smoke test), `--help` for the rest.
