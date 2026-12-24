---
paths:
  - "src/toshi/**"
  - "src/game/**"
  - "src/ppropertyparser/**"
  - "symbols/**"
  - "analysis/**"
  - "docs/modules.md"
  - "tools/*.py"
  - "tools/ghidra/**"
---
# Reading the original binaries

- `tools/ghidra_export.py <dll>|--all` (script `tools/ghidra/ExportDecompilation.java`): headless
  decompilation to `analysis/decomp/<Module>.c`/`.tsv`. **Prefer grepping these over REA for bulk
  work**; `tools/decomp_show.py <Module> <regex>` prints functions. It finds Ghidra via `--ghidra`,
  else `GHIDRA_INSTALL_DIR`, else REA's user-scope config.
- `tools/resolve_imports.py` writes `SimJP.resolved.c` (IAT calls named; use it for game code;
  `--slots ADDR...` names IAT slots seen in disassembly).
- `tools/dump_vtables.py` → `symbols/vtables.csv`; `tools/dump_exports.py` → the other `symbols/` files.
- **REA MCP** (`rea-agents` 7.2.0, needs Ghidra 12.2+; skill `reverse-engineer-anything`) for targeted
  queries (xrefs, bytes, single functions). User-installed globally (npm) and registered at **user
  scope** in Claude Code with `GHIDRA_INSTALL_DIR`/`JAVA_HOME`; no project `.mcp.json` (it would
  shadow it). Usage: `open_binary` (absolute path) →
  `binary_overview`/`search_procedures`/`procedure_pseudo_code` → `close_binary`. It cannot rename
  items in the Ghidra database on Windows, so notes go in `docs/`.
- SimJP.exe: many calls go through one pointer Ghidra cannot resolve (`DAT_00d8cec0`) and its
  locals are often merged; infer those calls from context and read the assembly (REA
  `procedure_assembly`, jump tables from the file) for anything that matters.
- Static constants in the DLLs are BSS, initialised at runtime: verify them through the loaded
  module, not the file.
- The globals `0x8C49A0`-`0x8C54BF`, `0x8C54C0`-`0x8C573F` and from `0x8C5740` on in SimJP.exe are the float, int and vector values
  of `Constant.ini` (`AConstants`): the number of the constant in `AConstantNames.inl` is (address - start) / size.
