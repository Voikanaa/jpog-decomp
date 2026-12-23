---
paths:
  - "tests/**"
---
# Tests

- doctest suite `jpog_tests` (ctest; `kernel/ input/ application/ ppropertyparser/ game/ support/`;
  `lsan.supp`: leaks the original has).
- `support/OriginalModule` loads the original DLLs from `original_game/` (CMake option
  `JPOG_ORIGINAL_DIR`) for differential tests (x86 only, skipped without the game).
- `support/Differential.h`: `Same`, `Original<Fn>`/`OriginalPP<Fn>`, `KernelMissing`,
  `OriginalObject<Fake>` (an object of the original whose virtual calls go to a test class).
- Code on a Windows API (DirectInput): run both versions on the same scripted fake and compare the
  recorded calls and events (`input/TInputDXInterfaceTests.cpp`).
  `support/FloatCompare.h`: ULP compare + `InputGenerator`.
- Call `__thiscall` originals via `Method<R, Args...>`; by-value class returns pass the hidden
  result pointer first.
