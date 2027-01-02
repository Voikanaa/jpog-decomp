# JPOG Decompilation Project

Reverse engineering of *Jurassic Park: Operation Genesis* (2003, Blue Tongue / Vivendi).
**Goal:** a modern native cross-platform build (Windows x64, Linux x64, macOS arm64/x64) that
runs the original `Data/`. Full plan: `docs/plan.md`.

This file holds what applies everywhere. Domain rules live in `.claude/rules/` (table at the end)
and load when a matching file is read or edited.

## Strategy (agreed with the user)
- Incremental reimplementation (re3/OpenJPOG style): portable C++ replaces original functions one
  at a time, verified in the x86 Windows build; the same source builds the portable `jpog`.
- Order: TKernelInterface → file formats → other engine modules → SimJP game code → platform swap;
  the portable foundation (phase P: multi-OS CI, `src/platform/`, shell) runs in parallel.
- **Current state:** kernel, PPropertyParser, TApplication, TInputInterface, TInputDXInterface,
  TRenderInterface, TRenderD3DInterface, TLineShaderD3D, TSysShaderD3D, TSpriteShaderD3D, TSkinShaderD3D, TTerrainShaderD3D, TGuiInterface, PGUIRenderer, PGUICore, SimJPTerrain and TTerrainInterface 100% (drop-in DLLs), Units 100% (`jpog_units`); the game code of SimJP.exe 100% (`jpog_game`): **all original functions are reimplemented**. Next: `docs/original-bugs.md`, the fix layer (#179), the platform swap. M2 reached:
  `jpog.exe` boots to the main menu with video, audio, mouse and keyboard on our kernel (L2, #21). Phase P done: kernel, tests and the portable shell
  `jpog` pass on Windows, Linux (GCC, Clang, ASan/UBSan) and macOS in CI.
- Portable stack: SDL3, bgfx, miniaudio, FFmpeg (loaded at run time), Dear ImGui, Tracy,
  stb_image_write, libmspack and compoundfilereader (game disc), doctest. Vendored in `third_party/` (pinned, unmodified).
- Names come from the exported mangled symbols (`symbols/`). Findings go in `docs/`.
- Other JPOG/Toshi projects (OpenJPOG etc.): **facts only, never copy/port code** (licenses are
  non-commercial or absent). Credit every source in `CREDITS.md`.

## Ground rules (from the user — always follow)
1. **Never modify the system.** Only touch files inside this repo. No global installs, registry,
   env-var/PATH changes or writes to user/system dirs. Exceptions: session temp files and files
   tools write on their own (Ghidra settings in `%APPDATA%`, npm caches, temp).
2. **Ask before adding any external tool or dependency**, and before each download. Approved tools
   are listed under Tools and in the rules; Python packages may be added freely to `.venv/` with `uv`.
3. **Keep the Claude files and `AGENTS.md` current** in the same step as any structure/tool/finding/workflow change.
   `AGENTS.md` is the summary for other coding tools: it points here instead of repeating details.
   Global rules go here, domain-specific ones in the matching `.claude/rules/*.md`; state each rule
   once. **`CLAUDE.md` and `.claude/rules/*.md` stay under 200 lines, `SKILL.md` under 500**: move overflow into
   path-scoped `.claude/rules/` or `.claude/skills/` (detail to `docs/`), never delete existing rules to make room.
4. **Token budget:** at 90% of the context/token limit, stop and save: start no new work, commit
   and push verified work, note unfinished steps in the relevant issue, then end the task.
5. **Copy protection:** retail SimJP.exe is SecuROM-protected. Never add, document or distribute
   circumvention (tools, internals, patched/no-CD exes), and don't help run a cracked exe. There is
   no runnable original: verify with differential tests against the unprotected engine DLLs and
   static analysis.
6. **Stay 1:1 with the original:** same results bit for bit, same order of calls and side effects, its bugs included.
   Document every bug and flaw: a comment ``Quirk `id`: …`` in the code and a row with that ID in `docs/original-bugs.md` (`check_repo.py` compares them). Only where following it
   would crash or be undefined behaviour in C++ does our code differ, and the comment says how.

## License
GPL-3.0-or-later (`LICENSE`), covering our code/tools/docs only: not the game, its assets or
trademarks, or vendored third-party code. New deps must be GPLv3-compatible (MIT, BSD, zlib,
Apache-2.0, LGPL; libmspack, LGPL-2.1, is linked statically, as 2.1 allows use under the GPL).

## Version control and issues
- Remote `git@github.com:Voikanaa/jpog-decomp.git` (public), branch `main`.
- **Never commit** game files (`original_game/`, `game_run/`, ISO, any `.exe`/`.dll`/assets), `.venv/`, `.cache/`,
  `build/`, `analysis/`, `rea-ghidra-*/`, `.claude/settings.local.json`, `.mcp.json` (`git add -A --dry-run`).
  No studio logos, game artwork or film stills/GIFs in the repo or README (legal; the user's call).
- **Commit frequently** in small logical units once verified, push the branch. Update README (status,
  tools, layout, setup) and the Claude files in the same commit when they change.
- **`main` only changes through PRs** (ruleset "Protect main", no bypass, admins included):
  squash merge only (`gh pr merge --squash`), `CI` + `Repository checks` must pass, no force-push.
  Don't trigger extra CI runs: the PR run is enough.
- **Issues:** `gh -R Voikanaa/jpog-decomp`. Every work item has an issue;
  reference it (`Refs #n` / `Fixes #n`), tick checklists, open issues for new work, close finished
  ones with the hash. Milestones M0b–M6 mirror `docs/plan.md`.
- LF line endings except `.bat` (`.gitattributes`). The pre-commit hook (`.githooks/`) is enabled.

## Layout
- `original_game/` the user's installed game (never change it): `SimJP.exe`, engine DLLs
  (`T*Interface.dll`, `TApplication.dll`), game DLLs (`Units`, `SimJPTerrain`, `PGUI*`,
  `PPropertyParser`), third-party (`binkw32`, `fmod`, `libmmd`), `Data/`, `Shaders/D3D/`, ISO.
  `game_run/` = the copy the x86 build makes once and runs in; safe to delete. Both gitignored.
- `src/`: `common/` (ABI, layout checks), `platform/` (OS layer), `toshi/` (`kernel/`, `input/`, `inputdx/`, `application/` complete,
  `render/`, `lineshader/`, `sysshader/`, `spriteshader/`, `skinshader/`, `terrainshader/`, `renderd3d/`, `gui/`, `terrain/` complete), `ppropertyparser/`, `pguirenderer/`, `pguicore/` and `simjpterrain/`
  (complete), `game/` (`jpog_game`: portable game code; `units/`: `jpog_units`, the unit classes of Units.dll; **jpog.exe**, x86, on the engine DLLs), `shell/` (portable
  **jpog**: SDL3 + bgfx, not x86).
- `tests/` doctest suite: unit and differential tests. `symbols/` exports/imports, `classes.csv`,
  `vtables.csv` of every original module (generated). `docs/` roadmap, progress, binary map, formats, the original's flaws.
- `tools/` scripts, `cmake/`, `third_party/`. Gitignored: `analysis/decomp/` (Ghidra output), `build/`.

## Tools
- `tools/build.py <preset> [--keep-going] [-DOPT=VAL...]`: configure, build, test. Windows presets
  `x86-debug` (differential tests), `x64-debug`, `x64-release`; also `linux-*`, `macos-*`.
- `tools/format.py [--check]`: pinned clang-format over `src/`, `tests/`. **Run before committing.**
- `tools/play_game.py [scenarios] [--asan | --ubsan | --functions]`: plays the whole game by itself to find crashes (or what never ran); **run it after changes of game code**.
- `tools/coverage.py [--check]`: original exports ∩ our x86 symbols; regenerates the progress table,
  README badge and cards. `--check` (CI) also fails on unmatched `Toshi::` symbols (signature drift).
- **Always prefer the LSP tool** (clangd) for definitions, references, callers and symbols in our C++; grep only for plain text.
  It reads `build/compile_commands.json`, which `tools/build.py` generates: run that again after adding files.
- Original code: `tools/decomp_show.py <Module> <regex>` or grep `analysis/decomp/` first, REA MCP for
  targeted queries. **Float code: always `tools/x87_expr.py`**, never Ghidra's sums.
- Installed system-wide: VS Build Tools 2026 (MSVC 14.51, SDK 10.0.26100, CMake/Ninja), git,
  Python 3.15, JDK 25, gh 2.108.0 (user logs in once with `gh auth login`), Ghidra 12.2 (outside the
  repo), uv 0.14, ImHex, LLVM 23.1.7, WinDbg, WSL Ubuntu (Clang 21, GCC 15, CMake, Ninja: Linux builds and tests in its own folder), REA 7.2.0, clangd 23.1.0 (LSP tool:
  definitions, references; needs one `tools/build.py` run). Project `.venv/` from `uv sync` has clang-format and ruff.

## Domain rules (`.claude/rules/`)
Each file's `paths` frontmatter sets when it loads. If you work on a domain without opening a
matching file (e.g. only through shell commands), read its rule file first.

| File | Covers |
|---|---|
| `cpp-code.md` | Portability and ABI rules for all C++ |
| `float-math.md` | FPU precision, 0 ULP, x87 evaluation order |
| `reverse-engineering.md` | Ghidra exports, REA MCP, reading SimJP.exe |
| `kernel.md` | Kernel, `src/platform/`, PPropertyParser, drop-in DLLs |
| `game.md` | jpog.exe, hybrid launch, engine DLL declarations |
| `shell.md` | Portable shell and its libraries |
| `testing.md` | Differential test helpers |
| `build-and-ci.md` | Presets, CI, hooks, `third_party/`, Python environment |
| `docs-and-formats.md` | Generated docs, format catalogue, ImHex |
