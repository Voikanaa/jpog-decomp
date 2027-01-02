"""Repository hygiene check: no game binaries/assets and no oversized files under version control, and
docs/original-bugs.md has the same flaws of the original as the comments in the code (Quirk `id`).

Usage:
  python tools/check_repo.py            check all tracked files (used by CI)
  python tools/check_repo.py --staged   check files staged for commit (used by .githooks/pre-commit)
"""

import os
import re
import subprocess
import sys

MAX_BYTES = 5 * 1024 * 1024
FORBIDDEN_EXTENSIONS = {
    ".exe",
    ".dll",
    ".iso",
    ".bik",
    ".mpg",
    ".dds",
    ".tga",
    ".ppm",
    ".wav",
    ".ogg",
    ".tmd",
    ".tml",
    ".tkl",
    ".fsm",
    ".inx",
    ".nwt",
    ".ttx",
    ".tto",
    ".mis",
    ".sav",
    ".s00",
    ".s01",
    ".s02",
    ".raw",
    ".hm",
    ".pdb",
    ".obj",
    ".lib",
    # Build outputs on Linux/macOS: vendored code in third_party/ is source only.
    ".so",
    ".dylib",
    ".a",
    ".o",
}
FORBIDDEN_PREFIXES = (
    "original_game/",
    "game_run/",
    "game_run.partial/",
    "build/",
    "analysis/",
    ".venv/",
    ".cache/",
    "JPOG/",
    "game/",  # the game folders' names until December 2026
)


def git_files(staged):
    cmd = (
        ["git", "diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z"] if staged else ["git", "ls-files", "-z"]
    )
    out = subprocess.run(cmd, capture_output=True, check=True).stdout.decode("utf-8")
    return [f for f in out.split("\0") if f]


def check_quirks():
    """The IDs in the list against those of the comments."""
    with open("docs/original-bugs.md", encoding="utf-8") as file:
        listed = re.findall(r"^\| `([a-z0-9-]+)` \|", file.read(), re.MULTILINE)
    commented = set()
    for folder, _, names in os.walk("src"):
        for name in names:
            if name.endswith((".cpp", ".h")):
                with open(os.path.join(folder, name), encoding="utf-8") as file:
                    # A comment can go on in the next line.
                    text = re.sub(r"\s*\n\s*//\s*", " ", file.read())
                for ids in re.findall(r"[Qq]uirks? ((?:`[a-z0-9-]+`(?:, | and )?)+)", text):
                    commented.update(re.findall(r"`([^`]+)`", ids))
    problems = [f"docs/original-bugs.md: `{i}` is there twice" for i in sorted(set(listed)) if listed.count(i) > 1]
    problems += [f"docs/original-bugs.md: `{i}` of a comment is missing" for i in sorted(commented - set(listed))]
    problems += [f"docs/original-bugs.md: no comment in src/ has `{i}`" for i in sorted(set(listed) - commented)]
    return problems


def main():
    staged = "--staged" in sys.argv[1:]
    problems = []
    for path in git_files(staged):
        if path.startswith(FORBIDDEN_PREFIXES):
            problems.append(f"{path}: path is excluded from version control")
        elif os.path.splitext(path)[1].lower() in FORBIDDEN_EXTENSIONS:
            problems.append(f"{path}: binary/game-asset file type")
        elif os.path.isfile(path) and os.path.getsize(path) > MAX_BYTES:
            problems.append(f"{path}: larger than {MAX_BYTES // (1024 * 1024)} MB")
    problems += check_quirks()
    for p in problems:
        print(f"check_repo: {p}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
