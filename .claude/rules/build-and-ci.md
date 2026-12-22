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

- Presets: `x86-debug`, `x64-debug`, `x64-release`, `linux-debug`/`-release`/`-asan`,
  `macos-debug`/`-release` → `build/<preset>/`. `tools/build.py` finds VS via vswhere (`tools/msvc.py`)
  and runs CMake + Ninja + ctest; `build.bat` wraps it.
- `ci.yml` builds every preset with `JPOG_WERROR=ON`; docs-only changes skip the builds but its `CI`
  gate job still reports. `checks.yml` runs the hook's checks on every change; `codeql.yml` scans our
  code (results in `third_party/` dropped). Actions must be pinned to commit hashes (`# vX`;
  Dependabot bumps them monthly).
- The pre-commit hook (`.githooks/`) runs `check_repo.py --staged`, `format.py --check`,
  `ruff check tools`.
- `tools/coverage.py`: map new libs in its `MODULES` list; exports our design replaces go in its
  `SUPERSEDED` list (excluded from the percentage). The cards are drawn by `tools/progress_card.py`.
- `third_party/`: vendored, pinned, unmodified (README: versions/licenses/hashes); our warnings and
  sanitizers are dropped there. Nested upstream `.gitignore`s can hide files: check
  `git status --ignored third_party`, `git add -f`.
- Python: project `.venv/` from `uv sync` (`pyproject.toml`/`uv.lock`; this machine needs
  `--system-certs`): clang-format 20.1.8, ruff 0.17.1 (config in `pyproject.toml`). After dep changes:
  `uv lock` and regenerate the pip fallback with
  `uv export --only-group dev --no-hashes --no-header -o requirements-dev.txt`.
