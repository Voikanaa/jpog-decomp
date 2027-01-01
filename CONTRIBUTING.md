# Contributing

## Quick start
```
git clone https://github.com/Voikanaa/jpog-decomp.git
cd jpog-decomp
python tools/setup.py      # once: checks your tools and says what is missing
python tools/build.py      # builds and runs the tests
```
(`python3` on Linux and macOS. On Windows a build takes about a minute; the first one on Linux and
macOS takes longer, because it includes bgfx's shader compiler.)

1. Pick an issue, for example a
   [good first issue](https://github.com/Voikanaa/jpog-decomp/issues?q=is%3Aopen+label%3A%22good+first+issue%22),
   and say in it that you are working on it. Questions are welcome there too.
2. Make your change on a branch, with tests.
3. Open a pull request. CI builds it on Windows and Linux (and on macOS after the merge), so one
   build on your own machine is enough.

**With or without the game?** Copy your installed game folder to `original_game/` to compare our code
with the original (Windows only). The PC version was never patched, so every copy is version 1.0.
Without the game you can still build everything, run the other tests, and work on the portable
`jpog`, the tools and the docs.

AI coding tools find their instructions in [AGENTS.md](AGENTS.md).

## Ground rules
- **No game files in git.** Never commit binaries, assets, saves or the ISO. CI and the pre-commit
  hook enforce this.
- **No copy-protection material.** The retail `SimJP.exe` is SecuROM-protected. Never add,
  document or distribute a way around it, and never use a cracked or no-CD executable.
- **New third-party dependencies need explicit approval.** This covers libraries, tools and
  GitHub Actions beyond `actions/checkout`. Approved libraries are vendored pinned and unmodified
  in `third_party/`, with version, license, upstream and hash in its README. Build tools whose
  license forbids redistribution (the DirectX Shader Compiler) are downloaded by CMake instead.
- **Other projects: facts only.** Cite and verify findings from OpenJPOG, modding tools etc.,
  but never copy, translate or port their code. Credit new sources in [CREDITS.md](CREDITS.md).

- **Same behaviour as the original, bugs included.** Mark every known flaw with a comment (``Quirk `id`: ...``) and
  a row with that ID in [docs/original-bugs.md](docs/original-bugs.md); `tools/check_repo.py` compares them. Fixes and
  new features come as an optional layer ([#179](https://github.com/Voikanaa/jpog-decomp/issues/179)).

## Reimplementing a function
Every original function is reimplemented. These steps are for corrections and for more tests
([#42](https://github.com/Voikanaa/jpog-decomp/issues/42)).

1. Look at the original in Ghidra (`tools/ghidra_export.py` output, or REA). Findings about the
   binaries go in [modules.md](docs/modules.md), about file formats in
   [docs/formats/](docs/formats/README.md).
2. Write clean C++ under `src/`, in the module directory that matches the original DLL.
3. Add a differential test in `tests/` that calls the original export (`Original<Fn>("<mangled name>")`
   from `tests/support/Differential.h`) and our function on the same inputs. Floats must match
   exactly unless a comment justifies a tolerance. Take the evaluation order of float code from
   `tools/x87_expr.py`, not from Ghidra, which does not preserve the association of x87 sums.
4. Build and test `x86-debug`, the default on Windows.
5. Run `python tools/coverage.py`. It updates the coverage table, the README badge and the progress
   cards; CI checks they are current.

Credit new sources in `CREDITS.md`. The maintainer updates the progress log, the roadmap, `CLAUDE.md`,
`AGENTS.md` and `.claude/rules/`, so leave those alone: it avoids merge conflicts.

## Builds and options
`python tools/build.py <preset>`: `x86-debug`, `x64-debug` and `x64-release` on Windows;
`linux-debug`, `linux-release` and `linux-asan` on Linux; `macos-debug` and `macos-release` on macOS.
Without a preset it builds `x86-debug` or your system's debug build.

- The portable `jpog` ends up in `build/<preset>/src/shell/`; `jpog --help` lists its options.
  It asks once where the game is installed; the F1 menu changes it, `--data <folder>` overrides it.
- The first x86 build copies `original_game/` to `game_run/`. Every build installs `jpog.exe` and
  our finished engine DLLs there, and the game runs from that folder. Delete
  it to start with a fresh copy; `original_game/` itself is never changed.
  `"-DJPOG_REPLACE_KERNEL=OFF"` restores the original kernel, and `"-DJPOG_REPLACE_<MODULE>=OFF"` another
  original DLL, for example `JPOG_REPLACE_PPROPERTYPARSER`.
- Differential tests load the original DLLs from `original_game/` and are skipped without the game,
  as in CI. `-DJPOG_ORIGINAL_DIR=<folder>` uses a game installed somewhere else.
- The portable `jpog` renders with Direct3D 12 on Windows, Vulkan on Linux and Metal on macOS by
  default. Windows x64 builds download the pinned DirectX Shader Compiler into `.cache/` for the
  Direct3D 12 shaders; `"-DJPOG_DXC=OFF"` builds offline with DXBC shaders instead.
- Most of a clean portable build is bgfx's shader compiler. `python tools/build_shaderc.py` builds it
  once; pass `-DJPOG_SHADERC=.cache/shaderc/shaderc` (`shaderc.exe` on Windows) to reuse it.
- Videos need FFmpeg 9: `python tools/fetch_ffmpeg.py --install build/x64-debug/src/shell` (Windows
  x64, Linux) or Homebrew's `ffmpeg` on macOS. Without it, `jpog` runs and skips the videos.
- Editors that use [clangd](https://clangd.llvm.org/) work without setup after the first build:
  `tools/build.py` writes `build/compile_commands.json`.
- CI builds with `"-DJPOG_WERROR=ON"`; pass it locally to match.

## Issues and pull requests
- Reference the issue in the pull request (`Refs #12`, or `Fixes #12` to close it). If there is none
  for your change, open one, or just explain the change in the pull request.
- Pull requests are always merged with **squash and merge** (`gh pr merge --squash`), never with a
  merge commit or rebase. CI must be green first.

## Commits
- Keep commits small and logical, and make each one build.
- Subject line: imperative and at most about 72 characters, optionally prefixed with an area
  (`Kernel: implement TCString`, `Docs: ...`, `Tools: ...`, `CI: ...`).
- The body explains *why* and anything non-obvious, such as original addresses or quirks
  reproduced on purpose.

## Code style
- **Write clean, modern C++20 that follows the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)**
  (Bjarne Stroustrup and Herb Sutter): resources owned by objects (RAII, `std::unique_ptr`, no bare `new`/`delete`),
  `std::span` and containers instead of a pointer with a length, `enum class`, `constexpr`, `const` by default,
  `override`, `nullptr`, no C-style casts, small functions with clear names.
  - **Preserving the original is the top priority;** modern C++20 is for wherever that allows it. The original's
    signatures, class layouts, virtual function order, ownership across DLLs, order of float operations and behaviour
    must stay, even where a guideline says otherwise. Keep such code at the boundary, and write what is inside our
    functions, and all new code, in the modern way.
  - Improve old code when you change it anyway; no rewrites only for style.
  - CI checks a part of it with clang-tidy (`.clang-tidy`).
- Formatted by `.clang-format` (tabs, Allman braces, 120 columns). Run
  `python tools/format.py` before committing; it uses the pinned clang-format 20.1.8, and CI and
  the pre-commit hook reject unformatted code. Code must build warning-free (`JPOG_WERROR=ON`).
- Names follow the original symbols (`Toshi::TCString`, `AUnitDinosaur::...`), and member
  variables keep the original's `m_` prefix where known.
- Signatures must match the original exports exactly, including quirks such as non-const
  parameters or `const float* const` (MSVC mangles top-level pointer `const`).
  `tools/coverage.py --check` fails on any `Toshi::` symbol that matches no original export.
  Class declarations follow the vtable order in `symbols/vtables.csv`.
- Define members out of line (not inline in the header), so every function exists as a symbol
  that coverage can count.
- Code must be portable: follow the "Code rules" in [docs/plan.md](docs/plan.md).
- Python tools target Python 3.10+ with PEP 8 style and a 120-column limit, use only the standard
  library unless a dependency is approved, and must pass `ruff check tools` (pinned ruff 0.17.1).

## License
By contributing you agree that your contribution is licensed under the project license,
GPL-3.0-or-later (see `LICENSE`). New dependencies must be GPLv3-compatible (MIT, BSD, zlib,
Apache-2.0, LGPL). LGPL libraries that we ship as binaries or load at run time are linked dynamically;
libmspack (LGPL-2.1, which allows use under the GPL) is built from source and linked statically.
