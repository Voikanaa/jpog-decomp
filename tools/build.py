"""Configure, build and test a CMake preset.

Usage: python tools/build.py [preset] [--keep-going] [-DOPTION=VALUE ...]

Presets (CMakePresets.json): x86-debug, x64-debug, x64-release on Windows; linux-debug,
linux-release, linux-asan on Linux; macos-debug, macos-release on macOS. The default is
x86-debug on Windows and <os>-debug elsewhere. On Windows the MSVC environment is set up from
the newest Visual Studio 2022+ install (found with vswhere), so no developer prompt is needed.
--keep-going builds every target it can after an error, to report all failures at once (CI).
"""

import functools
import glob
import json
import os
import platform
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def default_preset():
    system = platform.system()
    if system == "Windows":
        return "x86-debug"
    return "macos-debug" if system == "Darwin" else "linux-debug"


@functools.cache
def msvc_environment(arch):
    """The environment vcvarsall.bat sets up for `arch` (x64 or x64_x86)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import msvc

    vcvars = os.path.join(msvc.vs_install_dir(), "VC", "Auxiliary", "Build", "vcvarsall.bat")
    out = subprocess.run(
        f'"{vcvars}" {arch} >nul && set', shell=True, capture_output=True, text=True, check=True
    ).stdout
    env = {}
    for line in out.splitlines():
        name, sep, value = line.partition("=")
        if sep:
            env[name] = value
    return env


def run(args, env):
    print("+", " ".join(args), flush=True)
    # Windows looks programs up in our own PATH, not the one passed in env.
    path = next((value for name, value in env.items() if name.upper() == "PATH"), None) if env else None
    executable = shutil.which(args[0], path=path) or args[0]
    subprocess.run([executable, *args[1:]], cwd=ROOT, env=env, check=True)


def write_compile_commands(preset):
    """Write build/compile_commands.json, where clangd (code navigation in editors) looks for it.

    It lists the files of the preset just configured, then those only other presets build.
    """
    others = sorted(glob.glob(os.path.join(ROOT, "build", "*", "compile_commands.json")))
    current = os.path.join(ROOT, "build", preset, "compile_commands.json")
    commands = {}
    for path in [current, *(p for p in others if p != current)]:
        with open(path, encoding="utf-8") as f:
            for entry in json.load(f):
                if os.path.basename(os.path.dirname(path)).startswith("x86"):
                    entry["command"] += " -m32"  # clangd takes every cl.exe for a 64-bit compiler
                commands.setdefault(entry["file"], entry)
    with open(os.path.join(ROOT, "build", "compile_commands.json"), "w", encoding="utf-8") as f:
        json.dump(list(commands.values()), f, indent=1)


def main(argv):
    preset = argv[0] if argv and not argv[0].startswith("-") else default_preset()
    options = argv[1:] if argv and not argv[0].startswith("-") else argv
    keep_going = "--keep-going" in options
    options = [o for o in options if o != "--keep-going"]
    env = None
    if platform.system() == "Windows":
        try:
            env = msvc_environment("x64_x86" if preset.startswith("x86") else "x64")
        except FileNotFoundError as error:
            print(f"{error}\nRun `python tools/setup.py` to check what else is needed.", file=sys.stderr)
            return 1
    try:
        run(["cmake", "--preset", preset, *options], env)
        write_compile_commands(preset)
        run(["cmake", "--build", "--preset", preset, *(["--", "-k", "0"] if keep_going else [])], env)
        run(
            [
                "ctest",
                "--test-dir",
                os.path.join("build", preset),
                "--output-on-failure",
                "--parallel",
                str(os.cpu_count() or 1),
            ],
            env,
        )
    except subprocess.CalledProcessError as error:
        return error.returncode
    except FileNotFoundError as error:
        print(f"{error.filename} not found. Run `python tools/setup.py` to check what is needed.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
