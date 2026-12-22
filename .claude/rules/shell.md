---
paths:
  - "src/shell/**"
  - "tools/fetch_ffmpeg.py"
---
# Portable shell `jpog` (not x86)

- SDL3 (window/input/paths), bgfx (D3D12/Vulkan/Metal; `shaderc`, DXC fetched to `.cache/` for DXIL),
  Dear ImGui dev menu (F1), miniaudio (for FMOD 3), stb_image_write, Tracy (`JPOG_TRACY`).
- `FFmpeg.cpp`: FFmpeg 9 loaded at run time for Bink videos (`tools/fetch_ffmpeg.py`).
- Command line: `--smoke` (the ctest smoke test), `--help` for the rest.
