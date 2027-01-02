"""Which functions of src/game/ ran while tools/play_game.py --functions played the game.

The program writes one bit for each function that ran (src/game/FunctionLog.cpp); the .pdb file has their names.
"""

import ctypes
from collections import defaultdict
from ctypes import wintypes
from pathlib import Path

BASE = 0x10000000
SYMBOL_IS_FUNCTION = 5  # SymTagFunction


class SymbolInfo(ctypes.Structure):
    _fields_ = [
        ("SizeOfStruct", wintypes.ULONG), ("TypeIndex", wintypes.ULONG), ("Reserved", ctypes.c_uint64 * 2),
        ("Index", wintypes.ULONG), ("Size", wintypes.ULONG), ("ModBase", ctypes.c_uint64), ("Flags", wintypes.ULONG),
        ("Value", ctypes.c_uint64), ("Address", ctypes.c_uint64), ("Register", wintypes.ULONG),
        ("Scope", wintypes.ULONG), ("Tag", wintypes.ULONG), ("NameLen", wintypes.ULONG), ("MaxNameLen", wintypes.ULONG),
        ("Name", ctypes.c_char * 1),
    ]  # fmt: skip


class Line(ctypes.Structure):
    _fields_ = [
        ("SizeOfStruct", wintypes.DWORD), ("Key", ctypes.c_void_p), ("LineNumber", wintypes.DWORD),
        ("FileName", ctypes.c_char_p), ("Address", ctypes.c_uint64),
    ]  # fmt: skip


def read_functions(program, folder):
    """{offset in the program: (file, line, name)} of the functions whose source is in the folder."""
    dbghelp = ctypes.WinDLL("dbghelp", use_last_error=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, ctypes.POINTER(SymbolInfo), wintypes.ULONG, ctypes.c_void_p)
    dbghelp.SymInitialize.argtypes = [wintypes.HANDLE, ctypes.c_char_p, wintypes.BOOL]
    dbghelp.SymLoadModuleEx.argtypes = [wintypes.HANDLE, wintypes.HANDLE, ctypes.c_char_p, ctypes.c_char_p,
                                        ctypes.c_uint64, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD]  # fmt: skip
    dbghelp.SymLoadModuleEx.restype = ctypes.c_uint64
    dbghelp.SymEnumSymbols.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.c_char_p, callback_type,
                                       ctypes.c_void_p]  # fmt: skip
    dbghelp.SymGetLineFromAddr64.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.POINTER(wintypes.DWORD),
                                             ctypes.POINTER(Line)]  # fmt: skip
    dbghelp.SymCleanup.argtypes = [wintypes.HANDLE]
    session = wintypes.HANDLE(0x4A50)
    dbghelp.SymSetOptions(0x2 | 0x10)  # names without parameters, with lines
    if not dbghelp.SymInitialize(session, str(program.parent).encode(), False):
        raise ctypes.WinError(ctypes.get_last_error())
    if not dbghelp.SymLoadModuleEx(session, None, str(program).encode(), None, BASE, 0, None, 0):
        raise ctypes.WinError(ctypes.get_last_error())
    found = {}

    def remember(symbol, _size, _context):
        info = symbol.contents
        if info.Tag == SYMBOL_IS_FUNCTION:
            name = ctypes.string_at(ctypes.addressof(info) + SymbolInfo.Name.offset, info.NameLen)
            found[info.Address] = name.decode(errors="replace")
        return True

    dbghelp.SymEnumSymbols(session, BASE, b"*", callback_type(remember), None)
    functions = {}
    for address, name in found.items():
        line, distance = Line(SizeOfStruct=ctypes.sizeof(Line)), wintypes.DWORD()
        if dbghelp.SymGetLineFromAddr64(session, address, ctypes.byref(distance), ctypes.byref(line)):
            file = Path(line.FileName.decode(errors="replace"))
            if file.is_relative_to(folder) and "`" not in name:
                functions[address - BASE] = (file.relative_to(folder).as_posix(), line.LineNumber, name)
    dbghelp.SymCleanup(session)
    return functions


def report(program, folder, logs, output):
    """Writes the functions that never ran to the output, and returns how many ran and how many there are."""
    bits = 0
    for log in logs:
        bits |= int.from_bytes(log.read_bytes(), "little")
    ran = bits.to_bytes((bits.bit_length() + 7) // 8, "little")
    functions = read_functions(program, folder)
    missed = defaultdict(list)
    for offset, (file, line, name) in functions.items():
        if offset // 8 >= len(ran) or not ran[offset // 8] >> offset % 8 & 1:
            missed[file].append((line, name))
    with output.open("w", encoding="utf-8", newline="\n") as text:
        for file in sorted(missed):
            total = sum(1 for other, _, _ in functions.values() if other == file)
            text.write(f"{file}: {len(missed[file])} of {total} never ran\n")
            text.writelines(f"  {line} {name}\n" for line, name in sorted(missed[file]))
    return len(functions) - sum(map(len, missed.values())), len(functions)
