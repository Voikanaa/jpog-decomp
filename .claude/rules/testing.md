---
paths:
  - "tests/**"
---
# Tests

- doctest suite `jpog_tests` (ctest; `kernel/ input/ application/ render/ renderd3d/ gui/ terrain/ ppropertyparser/ game/ platform/ shell/ support/`;
  `lsan.supp`: leaks the original has). Each `*Tests.cpp` is its own ctest test and runs in parallel with the
  others, so names of temporary folders must differ between files, and files that read the same game data
  need the `game_data` lock in `tests/CMakeLists.txt` (the original kernel opens files for itself alone, ours shares them for reading). One file: `jpog_tests -sf="*TMeshTests.cpp"`.
- `support/OriginalModule` loads the original DLLs from `original_game/` (CMake option
  `JPOG_ORIGINAL_DIR`) for differential tests (x86 only, skipped without the game).
- `support/Differential.h`: `Same`, `Original<Fn>`/`OriginalPP<Fn>`, `KernelMissing`,
  `OriginalObject<Fake>` (an object of the original whose virtual calls go to a test class).
- Code on a Windows API (DirectInput): run both versions on the same scripted fake and compare the
  recorded calls and events (`input/TInputDXInterfaceTests.cpp`).
- A class that is only partly reimplemented: let the original constructor build two objects and run
  its functions on one, ours on the other (`render/TResourceTests.cpp`; the layout must match).
- `render/FakeRenderer.h`: our renderer with fake shaders and textures that log their calls; the fakes work
  in the original renderer too. `render/GameFiles.h`: opens files of a folder in our and the original kernel.
  `render/SceneFixtures.h`: logs what a scene draws; `Side` calls the original's function or ours.
- A whole DLL: a small program linked to its import library runs the original or ours, whichever `PATH` finds first,
  and logs what happens (`gui/GuiComparison.cpp`, test `gui/GuiComparison`). Its kernel saves relative paths into the
  game folder: use `abs:` paths. `gui/GuiStandIns.h`: what the game and the renderer give the GUI;
  `gui/TestGui.h`: an interface with a screen, for tests with GUI files of their own; `gui/Player.h`: the input.
  `terrain/TerrainComparison.cpp` does the same for SimJPTerrain.dll; a line number as its last argument logs that line's
  numbers. It uses the original kernel: results that depend on the kernel's own flaws show up there.
- Before pushing, run the tests as CI does, without the game: copy `jpog_tests.exe` with the `original_game` in its
  path changed to a name of the same length. Differential suites must skip, the rest must pass.
- `support/FloatCompare.h`: ULP compare + `InputGenerator`.
- Call `__thiscall` originals via `Method<R, Args...>`; by-value class returns pass the hidden
  result pointer first.
- **The whole game:** `tools/play_game.py [scenarios] [--seeds N] [--jobs N]` plays it without a player to find crashes
  (`play/PlayGame.cpp`, x86, needs the game; not in ctest or CI; about 15 minutes for everything on 16 threads). Each run has its own
  folder in `build/play/` with its log and crash reports; the exit code is 1 if anything failed. Run it after changes of game code.
  A step that crashes is skipped the next time, so one run finds all crashes. Only do what a player can: no windows of units that
  aren't selectable, no saving during a camera flight. `--asan` uses the preset `x86-asan` (AddressSanitizer), which finds wrong use of
  memory that mostly doesn't crash: needs `tools/build.py x86-asan` and a copy of the game without links in `build/game-asan/`.
  Four tests can't pass in that preset (wrong on purpose, or the original DLLs' own errors). Don't rebuild while it runs, or its crash reports have no names.
  The scenarios are in `play/PlayGame.cpp` and `play/PlayFeatures.cpp`; new ones also go into `SCENARIOS` of `play_game.py`.
  `Send` answers messages through their buttons. Build things as a player does (the safari's depot is a part of a fence,
  `BuildSafariDepot`): `CreateUnit` puts buildings where no road or way reaches them. Say with `Check` what must have happened.
  `--ubsan` uses the preset `x86-ubsan` (Clang's UndefinedBehaviorSanitizer; needs LLVM in `C:/Program Files/LLVM`, and makes its copy of the
  game by itself). LLVM has no runtime of it for 32 bits, so `src/common/UndefinedBehaviourLog.cpp` logs each place to the file in
  `JPOG_UNDEFINED_LOG` and goes on; `play_game.py` names them with their callers in `build/play-ubsan/undefined.txt`. There must be none:
  mark what is meant to be so with `JPOG_NO_SANITIZE_...` (`src/common/layout.h`). The unit tests log their fakes too.
  The games are always silent (`MuteSound`), as the user wants.
  `siteb-<scenario>` plays any scenario on Site B. End a game as the player does (`LeaveForMenu`), and leave missions 0, 20 and 21 out:
  nobody can start them, so they have no terrain.
- **What the scenarios leave out:** `tools/play_game.py --functions` takes the preset `x86-functions` (`JPOG_LOG_FUNCTIONS`, `/Gh`),
  logs each function of `src/game/` that runs and lists the rest in `build/play-functions/never-ran.txt`. Much of it is dead code of the
  original: getters, debugging, and states that nothing creates.
