# Third-party code

Every vendored dependency is pinned, unmodified and approved by the project owner.

| Library | Version | License | Files | Source | SHA-256 |
|---|---|---|---|---|---|
| doctest | 2.5.3 | MIT (`doctest/LICENSE.txt`) | `doctest/doctest/doctest.h` | https://github.com/doctest/doctest/tree/v2.5.3 | `174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331` |
| SDL3 | 3.4.22 | zlib (`sdl3/LICENSE.txt`) | `sdl3/` without test, examples, docs, IDE projects | https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22 (`SDL3-3.4.22.tar.gz`) | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` |
| bgfx.cmake (bgfx, bx, bimg) | v1.178.9699-627 | BSD-2 (bgfx/bx/bimg), CC0 (cmake), 3rdparty: BSD/MIT/Apache-2.0 | `bgfx/` without examples, bindings, docs, prebuilt tools, texture/geometry tools, l-smash, cgltf, iconfontheaders, bx tests | https://github.com/bkaradzic/bgfx.cmake/releases/tag/v1.178.9699-627 (`bgfx.cmake.v1.178.9699-627.tar.gz`) | `63bbf40b6ad155ea190bb56a4e871e90723fd47c2fb523be64dacbf9fea88aa3` |
| Dear ImGui | 1.93.1-docking | MIT (`imgui/LICENSE.txt`) | core sources, `backends/imgui_impl_sdl3.*` | https://github.com/ocornut/imgui/tree/v1.93.1-docking | `055a0b9023905e7ad9c0852706a7b19ca4cc8a34e56f4b25732edb9d8efda961` |
| miniaudio | 0.11.26 | MIT-0 / public domain (`miniaudio/LICENSE`) | `miniaudio.h`, `miniaudio.c` | https://github.com/mackron/miniaudio/tree/0.11.26 | `838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600` |
| Tracy | 0.15.1 | BSD-3 (`tracy/LICENSE`) | `public/` (client) | https://github.com/wolfpld/tracy/tree/v0.15.1 | `a76f40ad734dcbf1f0fcb9b010b20be7aa61799ccd1f0cfd9204d741055625a4` |
| stb | 2186693 (2026-12-11) | public domain / MIT (`stb/LICENSE`) | `stb_image_write.h` | https://github.com/nothings/stb/tree/21866938dc8288aec83f31bb02e655a0d3847cd7 | `53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c` |
| libmspack | 0.12alpha | LGPL-2.1 (`libmspack/COPYING.LGPLv2.1`, upstream `COPYING.LIB`) | `mspack/`: the cabinet reader (`cabd.c`, `lzxd.c`, `mszipd.c`, `qtmd.c`, `system.c` and their headers) | https://www.cabextract.org.uk/libmspack/libmspack-0.12alpha.tar.gz (same sources as tag `v1.12` of https://github.com/kyz/libmspack) | `1834d1079a6e8db9546fa95d3a1fc2cf676124a8a60bbdd7f30b2db4eb4ad683` |
| compoundfilereader | 4ddb060 (2025-04-14) | MIT (`compoundfilereader/LICENSE`) | `compoundfilereader.h` | https://github.com/microsoft/compoundfilereader/tree/4ddb0602600833bc925d76c0f0382ba88c1c9f60 | `a79467dee946c1a3979605c4f22494f3baed85c640b275a296300564d2f18fe5` |
| FFmpeg (headers only) | 9.1 | LGPL-2.1-or-later (`ffmpeg/COPYING.LGPLv2.1`, `ffmpeg/LICENSE.md`) | `ffmpeg/include/`: the installed public headers (each library's `HEADERS`) of libavutil, libavcodec, libavformat, libswscale, libswresample; `libavutil/avconfig.h` and `ffversion.h` written as `configure` writes them (little-endian, fast unaligned access: true for every target) | https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz (signature checked against the FFmpeg release key `FCF9 86EA 15E6 E293 A564 4F10 B432 2F04 D676 58D8`) | `1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433` |

Hashes are of the upstream archives (GitHub tag/commit tarballs or the named release asset).
FFmpeg is only headers: jpog loads the shared libraries at run time (`src/shell/FFmpeg.cpp`) and
accepts only the major versions of these headers.

## Downloaded build tools

Not in git and never distributed with the game; CMake downloads them, checks the hash and keeps
them in `.cache/` (gitignored).

| Tool | Version | License | Used for | Source | SHA-256 |
|---|---|---|---|---|---|
| DirectX Shader Compiler (`dxcompiler.dll`, `dxil.dll`) | 1.10.2611 | LLVM (Apache-2.0 with LLVM exception), MIT; `dxil.dll` under Microsoft's license (use on Windows, no redistribution) | DXIL shaders for Direct3D 12 (`JPOG_DXC`, Windows only) | https://github.com/microsoft/DirectXShaderCompiler/releases/tag/v1.10.2611 (`dxc_2026_11_26.zip`) | `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113` |

## Downloaded on request

`python tools/fetch_ffmpeg.py [--install DIR]` fetches the FFmpeg libraries jpog loads (not needed
to build; without them videos are skipped). Not in git, never distributed with the game; kept in
`.cache/ffmpeg/`.

| Build | Version | License | Targets | Source | SHA-256 |
|---|---|---|---|---|---|
| BtbN/FFmpeg-Builds LGPL shared | n9.1-70-g8012bd6348 (`autobuild-2026-12-31-12-43`, month-end, kept long-term) | LGPL-2.1-or-later | `win64` | https://github.com/BtbN/FFmpeg-Builds/releases/tag/autobuild-2026-12-31-12-43 | `c673ee8c24b61fcbbd7dba23e7f18a30dd4087f995c728b647ad2e4f2faab6bb` |
| | | | `linux64` | | `9f9098de76ce53ae4a7c6614fd15a6515ecac16a19dc0b72ee805fd2c9d09725` |
| | | | `linuxarm64` | | `2a24eb57f37254b6db79a261275cc491221bc1d38298572c7bf1b9181921f6ec` |

macOS has no pinned build: Homebrew's `ffmpeg` (9.x) is found in `/opt/homebrew/lib` or `/usr/local/lib`.
