"""Build bgfx's shader compiler, shaderc, on its own, to reuse it across builds.

Usage: python tools/build_shaderc.py

shaderc is about 90% of the compile time of a portable build, and changes only when bgfx does. This
builds an optimised one for the host in build/shaderc and copies it to .cache/shaderc/. Pass it to a
build with -DJPOG_SHADERC=.cache/shaderc/shaderc (shaderc.exe on Windows); CI caches it this way.
Run it again after updating bgfx.
"""

import os
import platform
import shutil
import subprocess
import sys

import build

PRESETS = {"Windows": "x64-release", "Linux": "linux-release", "Darwin": "macos-release"}


def main():
    system = platform.system()
    build_dir = os.path.join(build.ROOT, "build", "shaderc")
    name = "shaderc.exe" if system == "Windows" else "shaderc"
    options = [
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=" + os.path.join(build_dir, "bin").replace("\\", "/"),
        "-DJPOG_BUILD_TESTS=OFF",
        "-DJPOG_DXC=OFF",  # only used when shaderc runs
        "-DJPOG_SHADERC=",
    ]
    if system == "Darwin":
        options.append("-DCMAKE_OSX_ARCHITECTURES=" + platform.machine())  # runs on this machine only
    env = build.msvc_environment("x64") if system == "Windows" else None
    try:
        build.run(["cmake", "--preset", PRESETS[system], "-B", build_dir, *options], env)
        build.run(["cmake", "--build", build_dir, "--target", "shaderc"], env)
    except subprocess.CalledProcessError as error:
        return error.returncode
    destination = os.path.join(build.ROOT, ".cache", "shaderc")
    os.makedirs(destination, exist_ok=True)
    print("installed", shutil.copy2(os.path.join(build_dir, "bin", name), destination))
    return 0


if __name__ == "__main__":
    sys.exit(main())
