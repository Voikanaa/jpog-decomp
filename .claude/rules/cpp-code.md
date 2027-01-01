---
paths:
  - "src/**/*.{cpp,h}"
  - "tests/**/*.{cpp,h}"
---
# C++ code

- **Clean, modern C++20 after the official C++ Core Guidelines** (Stroustrup, Sutter; the user's rule). What that means here,
  and where the original's ABI and behaviour come first: "Code style" in `CONTRIBUTING.md`.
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
- `TNodeList::Begin()` is a pointer to the first object: go on with `it = it->Next()`. `++it` compiles and reads what lies behind it
  in memory. (`TQList`, `TMap` and the property classes have iterators.)
