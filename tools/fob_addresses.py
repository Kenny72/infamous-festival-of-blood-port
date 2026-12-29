#!/usr/bin/env python3
"""(fob) The USA program's addresses that the port names, for a port of another version of the game (first the European one).

  python -E -s tools/fob_addresses.py check                          is fob/addresses.txt complete? (run it after every change)
  python -E -s tools/fob_addresses.py find <other program> [--all]   where is each of them in another unlocked program?
  python -E -s tools/fob_addresses.py find work/EBOOT.elf            (a self test: everything must be found in place)

check: every number in the port's code that lies inside the USA program (comments left out), and every line of
fob/hooks.txt and fob/patches.txt, must have a line in fob/addresses.txt; a line no source uses any more is named too.
find: the program must be unlocked (tools/ps3tool.py decrypt). Code is found by its instructions with the parts that move
masked out, data by the instructions that load it, the job modules by their bytes. It prints addresses only, never code.
Neither writes anything. Exit code 0 = complete / all found."""
import bisect
import json
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIST = ROOT / "fob/addresses.txt"
ELF = ROOT / "work/EBOOT.elf"
FUNCS = ROOT / "work/port/out/EBOOT.functions.json"
MODS = ROOT / "work/port/spu/jobmods"
CODE_KINDS = ("func", "code")
KINDS = CODE_KINDS + ("data", "toc", "build", "lib", "other", "if2", "not", "skip")
LO, HI = 0x10200, 0xBFB000                       # the USA program in memory: code, data and zeroed data


class Elf:
    def __init__(self, path):
        self.b = b = Path(path).read_bytes()
        if b[:4] != b"\x7fELF":
            sys.exit("%s is not an unlocked PS3 program" % Path(path).name)
        ph, = struct.unpack_from(">Q", b, 0x20)
        es, n = struct.unpack_from(">HH", b, 0x36)
        s = [struct.unpack_from(">IIQQQQQQ", b, ph + i * es) for i in range(n)]
        self.segs = [(x[3], x[5], x[6], x[2]) for x in s if x[0] == 1 and x[6]]   # address, file size, size, offset
        self.entry, = struct.unpack_from(">Q", b, 0x18)
        self.toc = self.w(self.entry + 4)
        va, fs, _, off = self.segs[0]
        self.code_va, self.code = va, struct.unpack_from(">%dI" % (fs // 4), b, off)

    def w(self, a):
        for va, fs, _, off in self.segs:
            if va <= a and a + 4 <= va + fs:
                return struct.unpack_from(">I", self.b, off + a - va)[0]
        return None

    def inside(self, a):
        return any(va <= a < va + ms for va, _, ms, _ in self.segs)

    def words(self, a, n):
        i = (a - self.code_va) // 4
        return self.code[i:i + n]


def norm(w):
    """an instruction without what moves with the program: branch targets, 16-bit parts of addresses"""
    op = w >> 26
    if op == 18:
        return w & 0xFC000003
    if op in (14, 15, 24, 25) or 32 <= op <= 55:
        return w & 0xFFFF0000                    # addi, addis, ori, oris, loads and stores
    if op in (58, 62):
        return w & 0xFFFF0003
    return w


def read_list():
    rows, bad = [], []
    for n, ln in enumerate(LIST.read_text(encoding="utf-8").splitlines(), 1):
        body, _, note = ln.partition("#")
        f = body.split()
        if not f:
            continue
        if len(f) != 4 or f[1] not in KINDS:
            bad.append("line %d: not <address> <kind> <need> <files>" % n)
            continue
        rows.append(dict(line=n, addr=None if f[0] == "-" else int(f[0], 16), kind=f[1], need=f[2], files=f[3].split(","), note=note.strip()))
    return rows, bad


def code_of(path):
    """a C source without its comments and texts"""
    t = path.read_text(encoding="utf-8", errors="replace")
    if path.suffix == ".py":
        return re.sub(r"#[^\n]*", "", t)
    return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', lambda m: re.sub(r"[^\n]", " ", m[0]), t, flags=re.S)


def sources():
    out = []
    for d, pat in (("fob", "**/*"), ("engine/libs/game", "*"), ("engine/libs/spurs", "wws_*"), ("engine/libs/spurs/native_jobs", "*"),
                   ("base/infamous2-lle", "*")):
        out += [p for p in sorted((ROOT / d).glob(pat)) if p.suffix in (".c", ".cpp", ".h", ".inc")]
    return out + [ROOT / "engine/libs/input/cellPad.c", ROOT / "engine/libs/video/rsx_draw_engine.c", ROOT / "engine/libs/video/pc_city_src.c", ROOT / "tools/rebuild_win.py"]


def check():
    rows, bad = read_list()
    skip = {f for r in rows if r["kind"] == "skip" for f in r["files"]}
    named = defaultdict(set)
    for r in rows:
        if r["addr"] is not None:
            for f in r["files"]:
                named[r["addr"]].add(f)
    used = defaultdict(dict)
    for p in sources():
        if p.name in skip:
            continue
        for i, ln in enumerate(code_of(p).splitlines(), 1):
            for m in re.finditer(r"\b0x([0-9A-Fa-f]{5,8})[uUlL]*\b", ln):
                v = int(m[1], 16)
                if LO <= v < HI and v & 0xFFFF and v & (v + 1) and v & (v - 1):
                    used[v].setdefault(p.name, i)
    for name in ("hooks.txt", "patches.txt"):
        for i, ln in enumerate((ROOT / "fob" / name).read_text(encoding="utf-8").splitlines(), 1):
            m = re.match(r"([0-9A-F]{8})\s", ln)
            if m:
                used[int(m[1], 16)].setdefault(name, i)
    for v in sorted(used):
        for f, i in used[v].items():
            if f not in named.get(v, ()):
                bad.append("0x%08X in %s:%d has no line in fob/addresses.txt" % (v, f, i))
    for r in rows:
        if r["addr"] is None or r["kind"] in ("build", "toc"):
            continue
        for f in r["files"]:
            if f not in used.get(r["addr"], ()):
                bad.append("line %d: 0x%08X is not in %s any more" % (r["line"], r["addr"], f))
    n = Counter(r["kind"] for r in rows)
    print("fob/addresses.txt: %d lines (%s)" % (len(rows), ", ".join("%s %d" % (k, n[k]) for k in KINDS if n[k])))
    print("\n".join(bad) if bad else "complete: every address the port's code names has a line")
    return 1 if bad else 0


def references(elf, funcs, want):
    """address -> [(place of the instruction, True = through a table entry)] for the wanted addresses: constants followed
    from r2 through a function's straight reading order"""
    out = defaultdict(list)
    for start, end in funcs:
        reg = {2: elf.toc}
        for a, w in zip(range(start, end, 4), elf.words(start, (end - start) // 4)):
            op, rt, ra, d = w >> 26, w >> 21 & 31, w >> 16 & 31, (w & 0x7FFF) - (w & 0x8000)
            ea = None
            if op in (14, 15) or 32 <= op <= 55:
                base = 0 if ra == 0 else reg.get(ra)
                if base is not None:
                    ea = (base + (d << 16 if op == 15 else d)) & 0xFFFFFFFF
                    if ea in want:
                        out[ea].append((a, False))
            if op == 32:                         # lwz: a table entry's value
                v = elf.w(ea) if ea is not None else None
                if v is not None and v in want:
                    out[v].append((a, True))
                reg[rt] = v if v is not None and elf.inside(v) else None
            elif op in (14, 15):
                reg[rt] = ea
            elif op == 18 or op == 16 or op == 19:
                if w & 1:                        # a call: only what the callee keeps
                    reg = {r: v for r, v in reg.items() if r == 2 or r >= 14}
            elif op == 31 and w >> 1 & 1023 == 444 and rt == w >> 11 & 31:   # mr ra,rs
                reg[ra] = reg.get(rt)
            elif op == 31 or op in (20, 21, 23, 24, 25, 26, 27, 28, 29, 30):
                reg[ra] = reg[rt] = None
            elif op in (33, 34, 35, 40, 41, 42, 43, 58):
                reg[rt] = None
            if reg.get(2) is None:
                reg[2] = elf.toc
    return out


def target(elf, start, place, indirect):
    """the address the instruction at place uses, read from the function's start on"""
    seen = []

    class All:
        def __contains__(self, v):
            return True
    r = references(elf, [(start, place + 4)], All())
    for ea, at in r.items():
        seen += [ea for a, ind in at if a == place and ind == indirect]
    return seen[0] if len(seen) == 1 else None


def find(path, show_all):
    rows, bad = read_list()
    if bad:
        sys.exit("\n".join(bad))
    a, b = Elf(ELF), Elf(path)
    funcs = sorted((int(f["start"], 16), int(f["end"], 16)) for f in json.loads(FUNCS.read_text()))
    starts = [f[0] for f in funcs]
    same = [s[:3] for s in a.segs] == [s[:3] for s in b.segs]
    print("sections: %s; table of contents 0x%08X -> 0x%08X" % ("same addresses and sizes" if same else "other", a.toc, b.toc))
    nb = [norm(w) for w in b.code]
    index = defaultdict(list)
    for i in range(len(nb) - 3):
        if b.code[i]:
            index[(nb[i], nb[i + 1], nb[i + 2], nb[i + 3])].append(i)
    memo = {}

    def function_of(x):
        i = bisect.bisect_right(starts, x) - 1
        return funcs[i] if i >= 0 and x < funcs[i][1] else None

    def new_start(f):
        """(the function's start in the other program, how sure)"""
        if f in memo:
            return memo[f]
        na = [norm(w) for w in a.words(f[0], (f[1] - f[0]) // 4)]
        hits = []
        if len(na) < 8:                          # a thunk: with the code after it
            na = [norm(w) for w in a.words(f[0], 8)]
        if len(na) >= 4:
            hits = [i for i in index.get(tuple(na[:4]), ()) if nb[i:i + len(na)] == na]
        if len(hits) > 1:                        # twins: the one whose neighbours are the same too
            i0 = (f[0] - a.code_va) // 4
            for m in (16, 64, 256):
                lo, hi = [norm(w) for w in a.code[i0 - m:i0]], [norm(w) for w in a.code[i0 + len(na):i0 + len(na) + m]]
                near = [i for i in hits if nb[i - m:i] == lo or nb[i + len(na):i + len(na) + m] == hi]
                if len(near) == 1:
                    hits = near
                    break
        memo[f] = (b.code_va + 4 * hits[0], "") if len(hits) == 1 else (None, "%d places fit" % len(hits) if hits else "its code changed")
        return memo[f]

    def new_data(x):
        votes = Counter()
        for place, ind in refs.get(x, ())[:400]:
            f = function_of(place)
            s, _ = new_start(f) if f else (None, "")
            t = target(b, s, s + place - f[0], ind) if s else None
            if t is not None:
                votes[t] += 1
            if sum(votes.values()) >= 12:
                break
        top = votes.most_common(2)
        return top[0][0] if top and (len(top) == 1 or top[0][1] > 2 * top[1][1]) else None

    data = {r["addr"] for r in rows if r["kind"] in ("data", "toc")}
    near = {x + d for x in data for d in range(-0x400, 0x404, 4)}
    refs = references(a, funcs, near)
    result = []
    for r in rows:
        x, k = r["addr"], r["kind"]
        if k in CODE_KINDS:
            f = function_of(x) or function_of(x - 4)          # (a return address may be the function's end)
            if not f:
                result.append((r, None, "in no function of the USA program"))
                continue
            s, why = new_start(f)
            result.append((r, s + x - f[0] if s else None, why))
        elif k in ("data", "toc"):
            new, why = new_data(x), ""
            if new is None:                      # no code names it by itself: what lies beside it, on both sides
                side = []
                for step in (-4, 4):
                    for d in range(step, step * 257, step):
                        y = new_data(x + d) if x + d in refs else None
                        if y is not None:
                            side.append(y - d)
                            break
                if side and len(set(side)) == 1:
                    new, why = side[0], "by its neighbours%s:" % ("" if len(side) == 2 else " on one side")
            result.append((r, new, why or ("" if new is not None else "not found: see its note")))
        elif k == "lib":
            name = r["note"].split()[0]
            m = (MODS / (name + ".bin")).read_bytes()
            at = b.b.find(m)
            ea = next((va + at - off for va, fs, _, off in b.segs if off <= at < off + fs), None) if at >= 0 else None
            result.append((r, ea, "" if ea else "its bytes changed: every address inside it has to be checked"))
    moved, lost = 0, 0
    for r, new, why in result:
        if new is None:
            lost += 1
        elif r["addr"] is not None and new != r["addr"]:
            moved += 1
        if show_all or new is None or why or (r["addr"] is not None and new != r["addr"]):
            print("%-10s %-5s %-5s -> %-10s %s%s" % ("0x%08X" % r["addr"] if r["addr"] is not None else "-", r["kind"], r["need"],
                                                    "0x%08X" % new if new is not None else "?", why + "  " if why else "", r["note"][:70]))
    print("%d searched: %d at the same address, %d moved, %d to find by hand" % (len(result), len(result) - moved - lost, moved, lost))
    print("by hand in any case: the kinds build and other of fob/addresses.txt, and the fields inside the game's objects")
    return 1 if lost else 0


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "check":
        sys.exit(check())
    if len(sys.argv) in (3, 4) and sys.argv[1] == "find":
        sys.exit(find(sys.argv[2], "--all" in sys.argv))
    sys.exit(__doc__)
