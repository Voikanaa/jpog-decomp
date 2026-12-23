---
paths:
  - "src/**/*.{cpp,h}"
  - "tests/**/*.{cpp,h}"
---
# C++ code

- Portable code, everywhere: no pointer↔int casts, no 32-bit-pointer assumptions, fixed-width ints
  (`long` is 64-bit on Linux/macOS), UTF-16 game strings (`wchar_t` is 32-bit off Windows),
  case-insensitive `\` data paths, no fast-math or FMA contraction.
- Parse file formats explicitly: never cast file bytes onto structs with pointers.
- x86: `static_assert` layouts (`src/common/layout.h`); `JPOG_NO_SANITIZE_VPTR` and
  `JPOG_NO_SANITIZE_FUNCTION` mark original layout and callback tricks.
  `src/common/abi.h`: `TSTDCALL`, `TIMPORT_DATA` (data jpog.exe imports).
- Names and signatures come from the exported mangled symbols (`symbols/`) and must match them
  exactly. **Class declarations must follow the vtable order in `symbols/vtables.csv`.**
- Keep code warning-free (CI builds with `JPOG_WERROR=ON`). Style: `CONTRIBUTING.md`.
