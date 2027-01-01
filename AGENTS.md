# Instructions for coding agents

For AI coding tools working in this repository. People should start with [CONTRIBUTING.md](CONTRIBUTING.md).

**The project:** an open-source reimplementation of *Jurassic Park: Operation Genesis* (2003) in portable
C++20. Every original function is reimplemented and compared with the original where possible. Every player brings
their own copy of the game; none of it is in this repository.

## Where the rules are
This file is a summary. The details are written once, here:

| File | Read it |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | always: workflow, build options, commits, pull requests |
| [CLAUDE.md](CLAUDE.md) | always: current state, ground rules, folder layout, tools |
| [.claude/rules/](.claude/rules/) | before working on an area: `CLAUDE.md` ends with a table of which file covers what |

The rule files are plain Markdown and apply to every tool, not only Claude. Claude Code loads them by itself;
with other tools, open the ones that match the files you change.

## Commands
```
python tools/setup.py            # once: checks the tools and creates .venv
python tools/build.py            # configures, builds and tests (x86-debug on Windows)
python tools/format.py           # clang-format; run before committing
python tools/play_game.py        # after changes of game code: plays the whole game to find crashes
python tools/coverage.py         # after an x86 build: updates the coverage table, badge and cards
python tools/check_repo.py       # blocks game files and other things that must not be committed
```
Use `python3` on Linux and macOS.

## Never
- Commit game files, `.exe`/`.dll` files, studio logos or artwork.
- Add, describe or link ways around the game's copy protection, or use a cracked executable.
- Copy or port code from other JPOG or Toshi projects. Facts are fine, with credit in `CREDITS.md`.
- Add a dependency, download a tool or change the system outside this folder without asking first.
- Push to `main`: changes go through a pull request, merged with squash and merge.

## When writing code
- Clean, modern C++20 after the C++ Core Guidelines; `CONTRIBUTING.md` ("Code style") says where the original comes first.
- Keep the original's behaviour bit for bit, its bugs included. Mark each flaw (``Quirk `id`: …``) and list it in
  `docs/original-bugs.md`.
- It has to run on Windows, Linux and macOS, in 32 and 64 bits (`.claude/rules/cpp-code.md`).
- Class names, signatures and virtual function order must match `symbols/` exactly.
- Every reimplemented function needs a differential test. Floats must match bit for bit; take their evaluation
  order from `tools/x87_expr.py`, not from a decompiler (`.claude/rules/float-math.md`).
- Say plainly in the pull request what was tested and what was not.
