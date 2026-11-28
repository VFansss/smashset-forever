"""Local query CLI for the gitignored SmashSet.exe reverse-engineering cache (default: <repo>/_re_scratch/).

The cache itself is generated from a user-supplied SmashSet.exe by ExportSmashSetIndex.java (see README.md)
and must never be committed.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys
from typing import Any

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
BASE_DIR = REPO_ROOT / "_re_scratch"
INDEX_DIR = BASE_DIR / "index"
DECOMP_DIR = BASE_DIR / "decompiled"


def set_cache_dir(path: pathlib.Path) -> None:
    global BASE_DIR, INDEX_DIR, DECOMP_DIR
    BASE_DIR = path.resolve()
    INDEX_DIR = BASE_DIR / "index"
    DECOMP_DIR = BASE_DIR / "decompiled"


def load_json(path: pathlib.Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def normalize_addr(raw: str) -> str | None:
    s = raw.strip().lower()
    if s.startswith("0x"):
        s = s[2:]
    if not s or not all(ch in "0123456789abcdef" for ch in s):
        return None
    return f"0x{int(s, 16):08x}"


def build_func_map(functions: list[dict[str, Any]]) -> dict[str, dict[str, Any]]:
    return {f["address"]: f for f in functions}


def find_function(functions: list[dict[str, Any]], query: str) -> list[dict[str, Any]]:
    addr = normalize_addr(query)
    if addr is not None:
        return [f for f in functions if f["address"] == addr]
    q_low = query.lower()
    return [f for f in functions if q_low in f["name"].lower()]


def cmd_stats() -> int:
    manifest = load_json(DECOMP_DIR / "manifest.json")
    functions = load_json(INDEX_DIR / "functions.json")
    strings = load_json(INDEX_DIR / "strings.json")
    imports = load_json(INDEX_DIR / "imports.json")
    segments = load_json(INDEX_DIR / "segments.json")

    print("=== SmashSet Local RE Cache Stats ===")
    print(f"Program:            {manifest['program_name']} (SHA-256: {manifest['executable_sha256']})")
    print(f"Image base:         {manifest['image_base']}")
    print(f"Game range cached:  {manifest['game_range_start']} .. {manifest['game_range_end']}")
    print(f"Total functions:    {len(functions)}")
    print(f"Game-range funcs:   {manifest['game_range_functions']}")
    print(f"Decompiled OK:      {manifest['decompiled_ok']}")
    print(f"Decompiled failed:  {manifest['decompiled_failed']}")
    print(f"Defined strings:    {len(strings)}")
    print(f"External imports:   {len(imports)}")
    print(f"Memory segments:    {len(segments)}")
    return 0


def cmd_func(query: str, show: bool, limit: int) -> int:
    functions = load_json(INDEX_DIR / "functions.json")
    fmap = build_func_map(functions)
    matches = find_function(functions, query)
    if not matches:
        print(f"No function matched '{query}'.")
        return 1

    for f in matches[:limit]:
        print(f"=== {f['name']} @ {f['address']} ===")
        print(f"  Size:      {f['size']} bytes")
        print(f"  Signature: {f['signature']}")
        callers = [f"{a} ({fmap[a]['name']})" if a in fmap else a for a in f["callers"]]
        callees = [f"{a} ({fmap[a]['name']})" if a in fmap else a for a in f["callees"]]
        print(f"  Callers ({len(callers)}): {', '.join(callers[:20])}")
        print(f"  Callees ({len(callees)}): {', '.join(callees[:20])}")
        decomp_rel = f["decompiled_file"]
        print(f"  Cached C:  {BASE_DIR / decomp_rel if decomp_rel else '<none>'}")
        if show and decomp_rel:
            c_path = BASE_DIR / decomp_rel
            if c_path.exists():
                print("\n" + c_path.read_text(encoding="utf-8"))
            else:
                print("  [missing cached file on disk]")
    if len(matches) > limit:
        print(f"... ({len(matches) - limit} more matches omitted; increase --limit)")
    return 0


def cmd_graph(query: str, direction: str) -> int:
    functions = load_json(INDEX_DIR / "functions.json")
    fmap = build_func_map(functions)
    matches = find_function(functions, query)
    if not matches:
        print(f"No function matched '{query}'.")
        return 1
    f = matches[0]
    peers = f[direction]
    print(f"=== {direction.upper()} of {f['name']} @ {f['address']} ({len(peers)}) ===")
    for addr in peers:
        peer = fmap.get(addr)
        if peer:
            print(f"  {addr}  size={peer['size']:5d}  {peer['name']}")
        else:
            print(f"  {addr}")
    return 0


def cmd_string(substr: str, limit: int) -> int:
    strings = load_json(INDEX_DIR / "strings.json")
    functions = load_json(INDEX_DIR / "functions.json")
    fmap = build_func_map(functions)

    q_low = substr.lower()
    hits = [s for s in strings if q_low in s["value"].lower()]
    print(f"=== String matches for '{substr}': {len(hits)} ===")
    for s in hits[:limit]:
        xref_desc = []
        for xr in s["xrefs"]:
            fa = xr.get("func")
            fname = fmap[fa]["name"] if fa and fa in fmap else "?"
            xref_desc.append(f"{xr['from']} in {fa or '<none>'} ({fname})")
        print(f"  {s['address']} (len={s['length']}): {s['value']!r}")
        if xref_desc:
            print(f"      xrefs: {', '.join(xref_desc[:10])}")
    if len(hits) > limit:
        print(f"... ({len(hits) - limit} more matches omitted)")
    return 0


def cmd_grep(pattern: str, limit: int) -> int:
    rx = re.compile(pattern, re.IGNORECASE)
    game_dir = DECOMP_DIR / "game"
    if not game_dir.exists():
        print(f"Decompiled directory not found: {game_dir}")
        return 1

    match_count = 0
    for c_file in sorted(game_dir.glob("*.c")):
        lines = c_file.read_text(encoding="utf-8", errors="replace").splitlines()
        file_hits = []
        for idx, line in enumerate(lines, start=1):
            if rx.search(line):
                file_hits.append((idx, line.strip()))
        if file_hits:
            header = lines[0] if lines else c_file.stem
            print(f"=== {c_file.name} ({header}) ===")
            for ln, txt in file_hits[:8]:
                print(f"  L{ln}: {txt}")
            match_count += 1
            if match_count >= limit:
                print(f"... (stopped at --limit {limit} files)")
                break
    if match_count == 0:
        print(f"No cached decompiled files matched /{pattern}/i.")
    return 0


def cmd_imports(substr: str, limit: int) -> int:
    imports = load_json(INDEX_DIR / "imports.json")
    functions = load_json(INDEX_DIR / "functions.json")
    fmap = build_func_map(functions)

    q_low = substr.lower()
    hits = [
        imp for imp in imports
        if q_low in imp["library"].lower() or q_low in imp["name"].lower()
    ]
    print(f"=== Import matches for '{substr}': {len(hits)} ===")
    for imp in hits[:limit]:
        callers = [f"{a} ({fmap[a]['name']})" if a in fmap else a for a in imp["callers"]]
        print(f"  {imp['library']}!{imp['name']} @ {imp['address']} -> callers: {', '.join(callers[:8])}")
    return 0


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    parser = argparse.ArgumentParser(description="Query local SmashSet RE cache.")
    parser.add_argument("--stats", action="store_true", help="Show cache summary stats")
    parser.add_argument("--func", type=str, help="Lookup function by 0x address or name substring")
    parser.add_argument("--show", action="store_true", help="Print decompiled C when using --func")
    parser.add_argument("--callers", type=str, help="List callers of a function")
    parser.add_argument("--callees", type=str, help="List callees of a function")
    parser.add_argument("--string", type=str, help="Case-insensitive search over decoded strings")
    parser.add_argument("--grep", type=str, help="Regex search over cached decompiled C files")
    parser.add_argument("--imports", type=str, help="Search external imports by DLL/symbol")
    parser.add_argument("--limit", type=int, default=40, help="Maximum results to print")
    parser.add_argument(
        "--cache-dir", type=pathlib.Path, help="RE cache directory (default: <repo>/_re_scratch)"
    )

    args = parser.parse_args()
    if args.cache_dir is not None:
        set_cache_dir(args.cache_dir)
    if not INDEX_DIR.is_dir():
        print(f"RE cache not found at {BASE_DIR}; regenerate it per tools/re/README.md.")
        return 1

    if args.stats:
        return cmd_stats()
    if args.func:
        return cmd_func(args.func, args.show, args.limit)
    if args.callers:
        return cmd_graph(args.callers, "callers")
    if args.callees:
        return cmd_graph(args.callees, "callees")
    if args.string:
        return cmd_string(args.string, args.limit)
    if args.grep:
        return cmd_grep(args.grep, args.limit)
    if args.imports:
        return cmd_imports(args.imports, args.limit)

    parser.print_help()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
