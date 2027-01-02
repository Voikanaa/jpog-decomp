"""Set up a clone for development. Safe to run again.

Usage: python tools/setup.py

Turns on the commit checks (.githooks/), creates .venv with the pinned clang-format and ruff, and
checks the tools a build needs, listing what is missing and how to get it. It only changes this
clone and never installs system software.
"""

import os
import platform
import re
import shutil
import subprocess
import sys

import build
import msvc

ROOT = build.ROOT
VENV_BIN = os.path.join(ROOT, ".venv", "Scripts" if platform.system() == "Windows" else "bin")


def report(ok, text):
    print(f"  [{'ok' if ok else '!!'}] {text}", flush=True)
    return ok


def succeeds(args):
    print("  +", " ".join(args), flush=True)
    return subprocess.run(args, cwd=ROOT).returncode == 0


def output(args):
    return subprocess.run(args, cwd=ROOT, capture_output=True, text=True).stdout.strip()


def commit_checks():
    current = output(["git", "config", "core.hooksPath"])
    if not current:
        subprocess.run(["git", "config", "core.hooksPath", ".githooks"], cwd=ROOT, check=True)
    elif current != ".githooks":
        return report(False, f"commit checks: core.hooksPath is {current}; run `git config core.hooksPath .githooks`")
    return report(True, "commit checks (.githooks)")


def python_tools():
    if shutil.which("uv"):
        # --inexact keeps packages you added yourself. The second try is for networks whose
        # certificates only the system knows.
        sync = ["uv", "sync", "--locked", "--inexact"]
        done = succeeds(sync) or succeeds([*sync, "--system-certs"])
    else:
        done = (os.path.isdir(VENV_BIN) or succeeds([sys.executable, "-m", "venv", ".venv"])) and succeeds(
            [os.path.join(VENV_BIN, "python"), "-m", "pip", "install", "-q", "-r", "requirements-dev.txt"]
        )
    return report(done, ".venv with clang-format and ruff" if done else ".venv: the command above failed")


def cmake_is_new_enough(cmake):
    with open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8") as f:
        wanted = re.search(r"cmake_minimum_required\(VERSION ([\d.]+)", f.read()).group(1)
    found = re.search(r"version (\d+)\.(\d+)", output([cmake, "--version"]))
    ok = [int(n) for n in found.groups()] >= [int(n) for n in wanted.split(".")]
    return ok, wanted


def cmake_and_ninja(path, how_to_get):
    """CMake and Ninja on `path` (None: our own PATH)."""
    cmake = shutil.which("cmake", path=path)
    ok, wanted = cmake_is_new_enough(cmake) if cmake else (False, None)
    if cmake and not ok:
        report(False, f"CMake: {cmake} is older than {wanted}")
    else:
        report(ok, "CMake" if ok else f"CMake: {how_to_get}")
    ninja = shutil.which("ninja", path=path) is not None
    report(ninja, "Ninja" if ninja else f"Ninja: {how_to_get}")
    return ok and ninja


def windows_tools():
    workload = 'the "Desktop development with C++" workload'
    try:
        msvc.vs_install_dir()
    except FileNotFoundError:
        return report(
            False,
            "C++ compiler: install Visual Studio 2022 or newer, or its free Build Tools, with\n"
            f"       {workload} (https://visualstudio.microsoft.com/downloads/)",
        )
    report(True, "C++ compiler (Visual Studio)")
    # Visual Studio brings its own CMake and Ninja; they are usually not on PATH.
    env = build.msvc_environment("x64")
    path = next(value for name, value in env.items() if name.upper() == "PATH")
    return cmake_and_ninja(path, f"add {workload} in the Visual Studio Installer")


def linux_packages():
    with open(os.path.join(ROOT, "tools", "linux-packages.txt"), encoding="utf-8") as f:
        return [line.strip() for line in f if line.strip() and not line.startswith("#")]


def linux_tools():
    compiler = report(any(map(shutil.which, ("g++", "clang++"))), "C++ compiler (g++ or clang++)")
    programs = cmake_and_ninja(None, "install the package cmake or ninja-build")
    packages = linux_packages()
    if not shutil.which("dpkg-query"):
        print("  [??] libraries: install your distribution's versions of the packages in tools/linux-packages.txt")
        return compiler and programs
    installed = output(["dpkg-query", "-W", "-f", "${Package} ${db:Status-Status}\n", *packages]).splitlines()
    missing = [p for p in packages if f"{p} installed" not in installed]
    report(not missing, f"libraries: run `sudo apt-get install {' '.join(missing)}`" if missing else "libraries")
    return compiler and programs and not missing


def macos_tools():
    compiler = subprocess.run(["xcode-select", "-p"], capture_output=True).returncode == 0
    report(compiler, "C++ compiler (Xcode)" if compiler else "C++ compiler: run `xcode-select --install`")
    return cmake_and_ninja(None, "run `brew install cmake ninja`") and compiler


def original_game():
    if os.path.exists(os.path.join(ROOT, "original_game", "TKernelInterface.dll")):
        report(True, "original game (original_game/)")
    else:
        print(
            "  [--] original game: not in original_game/. You can build without it; the tests that compare\n"
            "       with the original are skipped. To run them, copy your installed game folder there."
        )


def main():
    print("Setting up this clone:")
    ok = commit_checks()
    ok = python_tools() and ok
    print("Checking the build tools:")
    ok = {"Windows": windows_tools, "Darwin": macos_tools}.get(platform.system(), linux_tools)() and ok
    original_game()
    if not ok:
        print("\nFix the lines marked !! and run this again.")
        return 1
    print("\nReady. Next: python tools/build.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
