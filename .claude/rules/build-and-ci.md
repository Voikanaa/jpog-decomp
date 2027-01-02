---
paths:
  - ".github/**"
  - ".githooks/**"
  - "**/CMakeLists.txt"
  - "CMakePresets.json"
  - "cmake/**"
  - "third_party/**"
  - "tools/*.py"
  - "pyproject.toml"
  - "uv.lock"
  - "requirements-dev.txt"
---
# Build, CI and dependencies

- Presets: `x86-debug`, `x86-ubsan` (clang-cl, see `testing.md`), `x64-debug`, `x64-release`, `linux-debug`/`-release`/`-asan`,
  `macos-debug`/`-release` → `build/<preset>/`. `tools/build.py` finds VS via vswhere (`tools/msvc.py`)
  and runs CMake + Ninja + ctest on all cores; `build.bat` wraps it. Different presets can build at the same time.
- `ci.yml` builds every preset with `JPOG_WERROR=ON`. Changes to files on its skip list (docs, analysis
  scripts, lint config, other workflows) skip the builds, but its `CI` gate job still reports: when a
  build, test or `coverage.py` starts reading such a file, take it off the list. Pull requests skip
  macOS (GitHub is often out of Macs): it is built on `main` after each merge, or on any branch with
  `gh workflow run ci.yml --ref <branch>`; do that for macOS-specific changes, and check `main` after a
  merge. In a pull request the first failed build cancels the others; `main` builds everything.
  `ci.yml` also runs on `main` every Monday and Thursday, to keep the caches alive and notice
  runner image changes. `checks.yml` runs the hook's checks on every change;
  `codeql.yml` scans our code (results in `third_party/` dropped). Actions must be pinned to commit hashes (`# vX`;
  Dependabot bumps them monthly).
- `shaderc` (bgfx's shader compiler) is about 90% of a portable build. CI caches one per runner image,
  keyed on `third_party/bgfx/`, `third_party/CMakeLists.txt` and `tools/build_shaderc.py`. Locally, run
  `tools/build_shaderc.py` once and pass `-DJPOG_SHADERC=.cache/shaderc/shaderc.exe`; run it again
  after a bgfx update.
- CI compiles through sccache with one `actions/cache` archive per job (`.cache/sccache`), not sccache's
  GitHub backend (one entry per object file, which hits the upload rate limit). `caches.yml` deletes
  outdated archives after each run (GitHub keeps 10 GB for the repository). CI turns precompiled
  headers off, because sccache can't cache them, and debug info too: it was most of the object files' size and pushed
  files that were still needed out of the cache (ASan keeps line numbers). To debug a CI failure, build locally.
  Exception: the tests with MSVC use one and no sccache (`tests/CMakeLists.txt`), as their headers were 80% of the
  build time; their own code isn't optimized in release builds either. Sccache "misses" about 200 files in every Linux run: CMake's checks for SDL, not our code.
- The pre-commit hook (`.githooks/`) runs `check_repo.py --staged`, `format.py --check`,
  `ruff check tools`.
- `tools/coverage.py`: map new libs in its `MODULES` list; exports our design replaces go in its
  `SUPERSEDED` list (excluded from the percentage). The cards are drawn by `tools/progress_card.py`.
- `third_party/`: vendored, pinned, unmodified (README: versions/licenses/hashes); our warnings and
  sanitizers are dropped there. Nested upstream `.gitignore`s can hide files: check
  `git status --ignored third_party`, `git add -f`.
- `tools/setup.py` sets up a clone (hooks, `.venv/`) and checks the build tools; the `linux-debug` CI job
  runs it. Linux packages for CI and contributors: `tools/linux-packages.txt`.
- `tools/build.py` writes `build/compile_commands.json` for clangd (all configured presets; x86 with `-m32`).
- Python: project `.venv/` from `uv sync` (`pyproject.toml`/`uv.lock`; this machine needs
  `--system-certs`): clang-format 20.1.8, ruff 0.17.1 (config in `pyproject.toml`). After dep changes:
  `uv lock` and regenerate the pip fallback with
  `uv export --only-group dev --no-hashes --no-header -o requirements-dev.txt`.
