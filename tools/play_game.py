#!/usr/bin/env python3
"""Plays the real game by itself to find crashes (tests/play/PlayGame.cpp, x86-debug build).

Usage: python tools/play_game.py [scenario ...] [--jobs N] [--seeds N] [--asan | --ubsan | --functions]

Every scenario is a program of its own in a copy of the game's folder, without sound of the user's games or saves
being touched. After a crash or a hang the scenario starts again without the step that failed, so one run finds
more than one crash. Needs the game; not part of CI. The results are in build/play/.

--asan takes the x86-asan build, which also finds wrong use of memory that doesn't crash at once (slower, results in
build/play-asan/).
--ubsan takes the x86-ubsan build (Clang), which logs undefined behaviour and plays on. It lists the places at the end.
--functions takes the x86-functions build, which also lists the functions of src/game/ that never ran
(build/play-functions/never-ran.txt): what the scenarios leave out.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

import play_functions
import play_undefined

ROOT = Path(__file__).resolve().parent.parent
MISSIONS = [*range(1, 20), 22]  # 0 is the script of every park, 20 and 21 have no files, 22 is Site B
SCENARIOS = [
    "menus", "commands", "dialogs", "buildings", "units", "tools", "events",
    "vehicles", "park", "saves", "gamemenus", "settings", "science", "rides", "views", "menuclicks",
    "visitors", "driving", "fences", "windows", "keys", "health", "labs", "demolish", "messages", "digsites",
    "choices", "mainmenu",
    *(f"clicks{i}" for i in range(6)),
    # The same on Site B, which the last mission opens.
    "siteb-dialogs", "siteb-buildings", "siteb-units", "siteb-tools", "siteb-windows", "siteb-gamemenus", "siteb-saves",
    "siteb-menuclicks", "siteb-keys", "siteb-demolish", "siteb-random",
]  # fmt: skip
SILENCE = 400  # seconds without a new line in the log; the program itself notices a hang after 60
MAX_RESTARTS = 25
# What a program writes to or what is different for each of them; the rest are links to the one copy.
OWN_FILES = {"options.ini", "crashes", "data"}
OWN_DATA = {"savegame", "photos"}


class Build:
    def __init__(self, variant):
        self.folder = ROOT / "build" / (f"x86-{variant}" if variant else "x86-debug")
        self.output = ROOT / "build" / (f"play-{variant}" if variant else "play")
        cache = (self.folder / "CMakeCache.txt").read_text(encoding="utf-8", errors="replace")
        self.game = Path(re.search(r"^JPOG_GAME_DIR:\w+=(.+)$", cache, re.M).group(1))
        self.programs = [self.folder / "tests" / "play_game.exe"]
        if variant == "asan":
            compiler = Path(re.search(r"^CMAKE_CXX_COMPILER:\w+=(.+)$", cache, re.M).group(1))
            self.programs.append(compiler.parent / "clang_rt.asan_dynamic-i386.dll")


def link(source, target):
    """A hard link for a file, a junction for a folder: neither needs rights or space."""
    if source.is_dir():
        subprocess.run(["cmd", "/c", "mklink", "/J", str(target), str(source)], check=True, stdout=subprocess.DEVNULL)
    else:
        os.link(source, target)


def remove_folder(folder):
    for path in [folder, folder / "Data"]:
        for entry in path.iterdir() if path.is_dir() else []:
            if entry.is_junction():
                entry.rmdir()  # only the link
    shutil.rmtree(folder, ignore_errors=True)


def make_folder(build, folder):
    game = build.game
    remove_folder(folder)
    (folder / "Data").mkdir(parents=True)
    for source, target, own in [(game, folder, OWN_FILES), (game / "Data", folder / "Data", OWN_DATA)]:
        for entry in source.iterdir():
            if entry.name.lower() not in own:
                link(entry, target / entry.name)
    (folder / "Data" / "SaveGame").mkdir()
    options = (game / "Options.ini").read_text(encoding="latin-1") if (game / "Options.ini").exists() else ""
    for name, value in {
        "ScreenWindowed": "true",
        "ScreenWidth": "0x00000320u",
        "ScreenHeight": "0x00000258u",
        "SFXVolume": "0f",
        "AmbientVolume": "0f",
        "VoiceVolume": "0f",
        "MusicVolume": "0f",
    }.items():
        options = re.sub(rf"^{name} = .*\n", "", options, flags=re.M) + f"{name} = {value};\n"
    (folder / "Options.ini").write_text(options, encoding="latin-1", newline="\n")
    for program in build.programs:
        shutil.copy2(program, folder)


def crash_place(folder):
    """What happened and the first functions of the newest report, of the game or AddressSanitizer."""
    reports = [*(folder / "crashes").glob("*.log"), *folder.glob("asan.*")]
    reports.sort(key=lambda path: path.stat().st_mtime)
    if not reports:
        return "no crash report"
    lines = reports[-1].read_text(encoding="utf-8", errors="replace").splitlines()
    exception = next((i for i, line in enumerate(lines) if line.startswith("Exception") or "ERROR: " in line), 0)
    return f"{reports[-1]}\n" + "\n".join("      " + line for line in lines[exception : exception + 16] if line)


def last_duration(run, build):
    """In seconds; new games count as long ones."""
    log = build.output / f"{run[0]}-{run[1]}" / "play.log"
    return log.stat().st_mtime - log.stat().st_birthtime if log.exists() else float("inf")


def play(scenario, seed, build):
    folder = build.output / f"{scenario}-{seed}"
    make_folder(build, folder)
    log = folder / "play.log"
    skipped, failures = [], []
    for _ in range(MAX_RESTARTS):
        log.write_text("", encoding="utf-8")
        program = subprocess.Popen(
            [folder / "play_game.exe", scenario, str(log), str(seed), ",".join(skipped)],
            cwd=folder,
            env={
                **os.environ,
                "ASAN_OPTIONS": "log_path=asan",
                "JPOG_FUNCTION_LOG": "functions.bin",
                "JPOG_UNDEFINED_LOG": "undefined.txt",
            },  # fmt: skip
        )
        size, last_change = 0, time.monotonic()
        while program.poll() is None:
            time.sleep(0.5)
            if log.stat().st_size != size:
                size, last_change = log.stat().st_size, time.monotonic()
            elif time.monotonic() - last_change > SILENCE:
                program.kill()
                program.wait()
                break
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        shutil.copy2(log, folder / f"play-{len(skipped)}.log")
        failures += [(line, "") for line in lines if line.startswith("fail ") and (line, "") not in failures]
        if lines and lines[-1].startswith("finish "):
            if lines[-1] != "finish done":
                failures.append((lines[-1], ""))
            elif program.returncode != 0:
                failures.append((f"crash while the program ends ({program.returncode:#x})", crash_place(folder)))
            return scenario, seed, failures
        hangs = time.monotonic() - last_change > SILENCE
        step = next((line[6:] for line in reversed(lines) if line.startswith("begin ")), "")
        after = lines[-1] if lines else "nothing"
        failures.append((f"{'hang' if hangs else 'crash'} in '{step}' after '{after}'",
                         "" if hangs else crash_place(folder)))  # fmt: skip
        if not step or step in skipped or step == "the program starts":
            break
        skipped.append(step)
    return scenario, seed, failures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scenario", nargs="*", help="default: all")
    parser.add_argument("--jobs", type=int, default=os.cpu_count(), help="games at the same time")
    parser.add_argument("--seeds", type=int, help="how often, with other random numbers (4 for random, else 1)")
    variants = parser.add_mutually_exclusive_group()
    variants.add_argument("--asan", action="store_true", help="also find wrong use of memory (x86-asan build)")
    variants.add_argument("--ubsan", action="store_true", help="also find undefined behaviour (x86-ubsan build)")
    variants.add_argument("--functions", action="store_true", help="also list what never ran (x86-functions build)")
    arguments = parser.parse_args()
    build = Build(next((name for name in ("asan", "ubsan", "functions") if getattr(arguments, name)), ""))
    scenarios = arguments.scenario or [*SCENARIOS, *(f"mission{i}" for i in MISSIONS), "random"]
    runs = [(s, seed) for s in scenarios for seed in range(1, (arguments.seeds or (4 if s == "random" else 1)) + 1)]
    runs.sort(key=lambda run: last_duration(run, build), reverse=True)  # so that no long game runs alone at the end
    failed = 0
    start = time.monotonic()
    with ThreadPoolExecutor(arguments.jobs) as pool:
        for future in as_completed([pool.submit(play, *run, build) for run in runs]):
            scenario, seed, failures = future.result()
            failed += bool(failures)
            print(f"{'FAILED' if failures else 'ok    '} {scenario} {seed}", flush=True)
            for what, where in failures:
                print(f"  {what}" + (f"\n    {where}" if where else ""), flush=True)
    print(f"{len(runs) - failed} of {len(runs)} passed in {time.monotonic() - start:.0f} s")
    if arguments.functions:
        logs = [build.output / f"{scenario}-{seed}" / "functions.bin" for scenario, seed in runs]
        missing = build.output / "never-ran.txt"
        ran, count = play_functions.report(build.programs[0], ROOT / "src" / "game", logs, missing)
        print(f"{ran} of {count} functions ran ({ran / count:.1%}); the others are in {missing}")
    if arguments.ubsan:
        logs = [build.output / f"{scenario}-{seed}" / "undefined.txt" for scenario, seed in runs]
        cache = (build.folder / "CMakeCache.txt").read_text(encoding="utf-8", errors="replace")
        compiler = Path(re.search(r"^CMAKE_CXX_COMPILER:\w+=(.+)$", cache, re.M).group(1))
        places = build.output / "undefined.txt"
        found = play_undefined.report(logs, build.folder, compiler.parent / "llvm-symbolizer.exe", ROOT, places)
        print("\n".join(found))
        print(f"{len(found)} places with undefined behaviour; their callers are in {places}")
        failed = failed or found
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
