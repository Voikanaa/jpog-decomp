---
paths:
  - "src/toshi/**/*.{cpp,h}"
  - "src/game/**/*.{cpp,h}"
  - "src/ppropertyparser/**/*.{cpp,h}"
  - "tests/**/*.{cpp,h}"
  - "tools/x87_expr.py"
---
# Floating point

- **FPU precision:** D3D8 is created without `D3DCREATE_FPU_PRESERVE`, so gameplay x87 runs at
  24-bit precision. Plain float ops reproduce it. Differential tests wrap originals in
  `GamePrecisionScope` and require 0 ULP.
- fsin/fcos/fpatan are not affected by precision control: emulate them in double and round
  only the following arithmetic. `TMath::ACos` etc. return their double result in ST0, so callers
  that use the value directly (e.g. `TQuaternion::Slerp`) see a double.
- Ghidra prints commutative operands in arbitrary order and reassociates x87 sums, so its sums are
  not reliable. Take the evaluation order of **all float code** from
  `tools/x87_expr.py <Module> <func|addr> [--args this,a] [--matrix] [--follow ADDR]`: symbolic x87
  execution of an original function that prints each store as a fully parenthesised expression
  (spills become `tN`).
- `(int)` in Ghidra's output says nothing about rounding: `fistp` truncates only between two `fldcw`, and rounds to
  nearest without them (`round(...)` in `x87_expr.py`). Use `TMath::RoundToInt` for those.
- **Comparisons with NaN:** after `fcom`/`fnstsw`/`sahf` the original's `jb`, `jbe` and `je` jump for NaN too, `ja`, `jae`
  and `jne` don't. In C++ every comparison except `!=` is false. Where a value can be NaN (`ACos`/`ASin` of slightly
  more than 1, `Normalise` of nothing), write what the jump does: `!(a >= b)` for a `jb`, not `a < b`. A NaN that gets
  through spreads to the animations and the camera and crashes much later (`tools/play_game.py` finds them).
