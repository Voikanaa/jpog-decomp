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
  `SDL_GetPrefPath`, or in `--user FOLDER`), else a question with SDL's picker; the kernel's `local` file system then points there. Only
  read it: anything the game saves must go to the user folder. `--smoke` never asks or remembers.
- `GameImport.cpp`: a game disc (ISO, or the folder of a disc) is unpacked to `game/` in the user folder: `DiscFiles.cpp` finds the
  files (ISO 9660), `InstallerPaths.cpp` reads the folders from the `.msi`, libmspack unpacks the cabinet. compoundfilereader only checks where
  an entry begins: give it data padded to whole sectors. **Only `Data/`, never a
  program.** Test runs by hand: always with `--user`, in `build/`. Against the real disc: `jpog_tests --no-skip --test-case="*the real disc*"`.
- `jpog.manifest` makes UTF-8 the code page, so `src/platform/win32` opens SDL's UTF-8 paths.
- Command line: `--smoke` (the ctest smoke test), `--help` for the rest.
