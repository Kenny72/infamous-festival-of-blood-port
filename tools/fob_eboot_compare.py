#!/usr/bin/env python3
"""(fob) Can another version of Festival of Blood use the port's addresses?

  python -E -s tools/fob_eboot_compare.py <USA program, unlocked> <the other program, unlocked>

Both are EBOOT.BIN files a player unlocked with their own license (tools/ps3tool.py decrypt; Setup leaves them in eboot\\).
Reads both, writes nothing. It says where they differ and ends with one verdict:
  same layout       every section has the same address and size, and no changed instruction moves code or data references
                    past what a constant does. The port's address lists hold; add the printed fingerprint to PPU_HASHES.
  other layout      the code moved: the addresses have to be found again (a large job).
Exit code 0 / 1. The output holds addresses and counts only, so a player can send it as it is."""
import hashlib
import re
import struct
import sys
from pathlib import Path

CODE_END = 0x77F4BC          # the end of .text in the USA program (tools/rebuild_win.py CODE_END)
ROOT = Path(__file__).resolve().parent.parent


def load(p):
    b = Path(p).read_bytes()
    if b[:4] == b"SCE\0":
        sys.exit("%s is still locked: unlock it with your license first (tools/ps3tool.py decrypt)" % Path(p).name)
    if b[:4] != b"\x7fELF":
        sys.exit("%s is not a PS3 program" % Path(p).name)
    ph, = struct.unpack_from(">Q", b, 0x20)
    es, n = struct.unpack_from(">HH", b, 0x36)
    segs = [struct.unpack_from(">IIQQQQQQ", b, ph + i * es) for i in range(n)]
    h = hashlib.sha1()
    for t, f, off, va, _, fs, ms, _ in segs:
        h.update(struct.pack(">II", t, f))
        if t == 1 and ms:
            h.update(struct.pack(">QQ", va, ms))
            h.update(b[off:off + fs])
    return b, segs, "PPU-" + h.hexdigest()


def ours():
    """Every address the port names: hook and patch lists, the engine's fob parts, the cheats."""
    out = {}
    files = [ROOT / "fob/hooks.txt", ROOT / "fob/patches.txt", ROOT / "fob/cheats/cheats.cpp"]
    files += sorted((ROOT / "engine/libs/game").glob("*.c"))
    for f in files:
        if f.is_file():
            for x in re.findall(r"\b(?:0x)?(00[0-9A-Fa-f]{6})\b", f.read_text(encoding="utf-8", errors="replace")):
                out.setdefault(int(x, 16) & ~3, f.name)
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    (a, sa, ha), (b, sb, hb) = load(sys.argv[1]), load(sys.argv[2])
    print("first program   %s  %d bytes\nsecond program  %s  %d bytes" % (ha, len(a), hb, len(b)))
    if [s[:1] + s[2:7] for s in sa] != [s[:1] + s[2:7] for s in sb] or a[0x18:0x20] != b[0x18:0x20]:
        print("the sections have other addresses or sizes\nverdict: other layout")
        return 1
    diff, moved = [], 0
    for t, _, off, va, _, fs, _, _ in sa:
        if t != 1 or not fs or a[off:off + fs] == b[off:off + fs]:
            continue
        for o in range(0, fs, 4):
            x, y = a[off + o:off + o + 4], b[off + o:off + o + 4]
            if x != y:
                diff.append((va + o, x, y))
    known = ours()
    code = [d for d in diff if d[0] < CODE_END]
    hit = [d for d in diff if d[0] in known]
    for ad, x, y in code:
        w, v = struct.unpack(">I", x)[0], struct.unpack(">I", y)[0]
        # the same instruction with another small number (li, cmpwi, addi ...) is a setting; anything else is other code
        if w >> 16 != v >> 16 or w >> 26 not in (7, 8, 10, 11, 12, 14, 15, 24, 25, 28):
            moved += 1
    print("different words: %d, in code %d (%d of them more than another number), at an address the port names %d"
          % (len(diff), len(code), moved, len(hit)))
    for ad, x, y in (code[:40] + [d for d in diff if d[0] >= CODE_END][:80]):
        print("  0x%08X  %s -> %s%s" % (ad, x.hex(), y.hex(), "  <- " + known[ad] if ad in known else ""))
    if len(diff) > 120:
        print("  ... (the list is cut)")
    ok = moved <= 16 and not hit         # (a handful of really changed instructions: read them before trusting it)
    print("verdict: " + ("same layout" + (": READ THE CHANGED INSTRUCTIONS FIRST" if moved else "") if ok else "other layout"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
