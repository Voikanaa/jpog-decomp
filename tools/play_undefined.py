"""Lists the undefined behaviour that tools/play_game.py --ubsan logged, with the names and lines of our code."""

import json
import subprocess


def resolve(addresses, folders, symbolizer):
    """ "DLL+0x12" -> "function (file:line)", from the debug files of the build."""
    files = {path.name.lower(): path for folder in folders for path in folder.rglob("*") if path.suffix == ".pdb"}
    result = {}
    by_module = {}
    for address in addresses:
        module, _, offset = address.rpartition("+")
        by_module.setdefault(module, []).append((address, offset))
    for module, entries in by_module.items():
        stem = module.rsplit(".", 1)[0]
        pdb = files.get(f"{stem.lower()}.pdb")
        program = pdb and next((p for p in (pdb.with_suffix(s) for s in (".exe", ".dll")) if p.exists()), None)
        if not program:
            continue  # not ours
        # The address after a call belongs to the instruction before it.
        text = "\n".join(hex(int(offset, 16) - 1) for _, offset in entries)
        output = subprocess.run([symbolizer, f"--obj={program}", "--relative-address", "--output-style=JSON"],
                                input=text, capture_output=True, text=True, check=True).stdout  # fmt: skip
        for (address, _), line in zip(entries, output.splitlines(), strict=True):
            symbols = json.loads(line).get("Symbol") or []
            if symbols and symbols[0]["FileName"]:
                names = [f"{s['FunctionName']} ({s['FileName']}:{s['Line']})" for s in symbols]
                result[address] = " in ".join(names)
    return result


def report(logs, build_folder, symbolizer, root, output):
    """Writes all places to `output` and returns how many there are, and the lines that say where."""
    found = {}  # a place -> its callers, and the games that came there
    for log in logs:
        for line in log.read_text(encoding="utf-8").splitlines() if log.exists() else []:
            kind, place, *calls = line.split()
            _, games = found.setdefault((kind, place), (calls, set()))
            games.add(log.parent.name)
    addresses = {a for (_, place), (calls, _) in found.items() for a in [place, *calls]}
    names = resolve(addresses, [build_folder], symbolizer)
    summary, text = [], []
    for (kind, place), (calls, games) in sorted(found.items(), key=lambda item: -len(item[1][1])):
        line = f"{kind}: {names.get(place, place)}".replace(f"{root}\\", "")
        summary.append(line)
        text.append(f"{line}\n  in {len(games)} games: {' '.join(sorted(games)[:5])}")
        text += [f"    {names.get(call, call)}".replace(f"{root}\\", "") for call in calls]
    output.write_text("\n".join(text) + "\n", encoding="utf-8")
    return summary
