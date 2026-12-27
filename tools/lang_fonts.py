#!/usr/bin/env python3
"""(fob) assets/fonts/NotoSansCJK: the Korean, Japanese and Chinese characters the menu's translations use.

The whole Noto Sans KR / JP / SC fonts are 38 MB; the menu needs a few hundred characters of each. This reads
assets/lang/<code>.txt, takes the characters Noto Sans (assets/fonts/NotoSans) lacks out of Google's variable fonts, and
writes them as plain fonts in the menu's three weights:

    <code>-Regular.ttf, <code>-SemiBold.ttf, <code>-Bold.ttf     ko, ja, zh-s
    names-*.ttf                                                  the languages' own names, for the other languages' menus

Run it again after changing one of those three translations:

    python tools/lang_fonts.py --src <folder> [--check]

<folder> holds NotoSansKR.ttf, NotoSansJP.ttf and NotoSansSC.ttf, the variable fonts ("...[wght].ttf") from
https://github.com/google/fonts/tree/main/ofl (notosanskr, notosansjp, notosanssc). --check only says which characters
of the translations the present files lack (no source fonts needed); exit 1 when there are any.

Only the standard library is used.
"""
import argparse
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANG = ROOT / "assets" / "lang"
OUT = ROOT / "assets" / "fonts" / "NotoSansCJK"
LATIN = ROOT / "assets" / "fonts" / "NotoSans" / "NotoSans-Regular.ttf"
WEIGHTS = {"Regular": 400, "SemiBold": 600, "Bold": 700}
SOURCE = {"ko": "NotoSansKR.ttf", "ja": "NotoSansJP.ttf", "zh-s": "NotoSansSC.ttf"}
NAMES = {"ko": "\ud55c\uad6d\uc5b4", "ja": "\u65e5\u672c\u8a9e", "zh-s": "\u7b80\u4f53\u4e2d\u6587"}


def u16(b, o): return struct.unpack_from(">H", b, o)[0]
def i16(b, o): return struct.unpack_from(">h", b, o)[0]
def u32(b, o): return struct.unpack_from(">I", b, o)[0]


class Font:
    """The tables of a TrueType font this needs."""

    def __init__(self, path):
        self.b = b = Path(path).read_bytes()
        self.t = {}
        for i in range(u16(b, 4)):
            tag, _, off, length = struct.unpack_from(">4sIII", b, 12 + 16 * i)
            self.t[tag.decode("latin-1")] = b[off:off + length]
        self.upem = u16(self.t["head"], 18)
        self.n = u16(self.t["maxp"], 4)
        long_loca = i16(self.t["head"], 50)
        lo = self.t["loca"]
        self.loca = [u32(lo, 4 * i) if long_loca else 2 * u16(lo, 2 * i) for i in range(self.n + 1)]
        self.nh = u16(self.t["hhea"], 34)
        self.cmap = self._cmap()
        self.gvar = "gvar" in self.t and self._gvar_head()

    def _cmap(self):
        c = self.t["cmap"]
        best = {}
        for i in range(u16(c, 2)):
            o = u32(c, 8 + 8 * i)
            f = u16(c, o)
            m = {}
            if f == 12:
                for k in range(u32(c, o + 12)):
                    a, z, g = struct.unpack_from(">III", c, o + 16 + 12 * k)
                    for cp in range(a, z + 1):
                        m[cp] = g + cp - a
            elif f == 4:
                n = u16(c, o + 6) // 2
                for k in range(n):
                    end, start = u16(c, o + 14 + 2 * k), u16(c, o + 16 + 2 * n + 2 * k)
                    delta = u16(c, o + 16 + 4 * n + 2 * k)
                    ra = o + 16 + 6 * n + 2 * k
                    r = u16(c, ra)
                    for cp in range(start, end + 1):
                        if cp == 0xFFFF:
                            continue
                        g = (cp + delta) & 0xFFFF if not r else u16(c, ra + r + 2 * (cp - start))
                        if r and g:
                            g = (g + delta) & 0xFFFF
                        if g:
                            m[cp] = g
            if len(m) > len(best):
                best = m
        return best

    def hmtx(self, g):
        h = self.t["hmtx"]
        if g < self.nh:
            return u16(h, 4 * g), i16(h, 4 * g + 2)
        return u16(h, 4 * (self.nh - 1)), i16(h, 4 * self.nh + 2 * (g - self.nh))

    # ---- outlines ----
    def glyph(self, g):
        """None (empty), ("s", contour ends, [x, y], [on]) or ("c", [(flags, glyph, dx, dy, the scale's bytes)])"""
        d = self.t["glyf"][self.loca[g]:self.loca[g + 1]]
        if len(d) < 10:
            return None
        nc, p = i16(d, 0), 10
        if nc >= 0:
            ends = [u16(d, p + 2 * i) for i in range(nc)]
            p += 2 * nc
            p += 2 + u16(d, p)
            n = ends[-1] + 1 if ends else 0
            fl = []
            while len(fl) < n:
                f = d[p]
                p += 1
                fl.append(f)
                if f & 8:
                    fl += [f] * d[p]
                    p += 1
            axes = []
            for short, same in ((2, 16), (4, 32)):
                v, out = 0, []
                for f in fl:
                    if f & short:
                        v += d[p] if f & same else -d[p]
                        p += 1
                    elif not f & same:
                        v += i16(d, p)
                        p += 2
                    out.append(v)
                axes.append(out)
            return "s", ends, [list(q) for q in zip(*axes)], [f & 1 for f in fl]
        parts = []
        while True:
            f, gi = u16(d, p), u16(d, p + 2)
            p += 4
            if not f & 2:
                raise SystemExit("a composite placed by points: not handled")
            if f & 1:
                dx, dy = i16(d, p), i16(d, p + 2)
                p += 4
            else:
                dx, dy = struct.unpack_from(">bb", d, p)
                p += 2
            ns = 2 if f & 8 else 4 if f & 0x40 else 8 if f & 0x80 else 0
            parts.append([f, gi, dx, dy, d[p:p + ns]])
            p += ns
            if not f & 0x20:
                return "c", parts

    # ---- the weight ----
    def norm(self, wght):
        f = self.t["fvar"]
        o = u16(f, 4)
        lo, de, hi = (struct.unpack_from(">i", f, o + 4 + 4 * k)[0] / 65536 for k in range(3))
        if u16(f, 8) != 1:
            raise SystemExit("one axis (wght) expected")
        w = min(max(wght, lo), hi)
        v = 0.0 if w == de else (w - de) / (hi - de) if w > de else (w - de) / (de - lo)
        a = self.t.get("avar")
        if a:
            pts = [(i16(a, 10 + 4 * k) / 16384, i16(a, 12 + 4 * k) / 16384) for k in range(u16(a, 8))]
            for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
                if x0 <= v <= x1 and x1 > x0:
                    return y0 + (y1 - y0) * (v - x0) / (x1 - x0)
        return v

    def _gvar_head(self):
        g = self.t["gvar"]
        ax, ns, so, _, fl, do = struct.unpack_from(">HHIHHI", g, 4)
        self.shared = [i16(g, so + 2 * k) / 16384 for k in range(ns * ax)]
        off = [u32(g, 20 + 4 * i) if fl & 1 else 2 * u16(g, 20 + 2 * i) for i in range(self.n + 1)]
        return do, off

    @staticmethod
    def _points(d, p):
        n = d[p]
        p += 1
        if n & 0x80:
            n = (n & 0x7F) << 8 | d[p]
            p += 1
        if not n:
            return None, p
        out, v = [], 0
        while len(out) < n:
            c = d[p]
            p += 1
            for _ in range((c & 0x7F) + 1):
                if c & 0x80:
                    v += u16(d, p)
                    p += 2
                else:
                    v += d[p]
                    p += 1
                out.append(v)
        return out, p

    @staticmethod
    def _deltas(d, p, n):
        out = []
        while len(out) < n:
            c = d[p]
            p += 1
            k = (c & 0x3F) + 1
            if c & 0x80:
                out += [0] * k
            elif c & 0x40:
                out += [i16(d, p + 2 * i) for i in range(k)]
                p += 2 * k
            else:
                out += list(struct.unpack_from(">%db" % k, d, p))
                p += k
        return out, p

    def vary(self, g, pts, ends, w):
        """pts ([x, y], the four phantom points last) moved to the weight w"""
        do, off = self.gvar
        d = self.t["gvar"][do + off[g]:do + off[g + 1]]
        move = [[0.0, 0.0] for _ in pts]
        if len(d) < 4:
            return move
        cnt, data = u16(d, 0), u16(d, 2)
        p, q, common = 4, data, None
        if cnt & 0x8000:
            common, q = self._points(d, q)
        for _ in range(cnt & 0xFFF):
            size, ti = u16(d, p), u16(d, p + 2)
            p += 4
            if ti & 0x8000:
                peak = i16(d, p) / 16384
                p += 2
            else:
                peak = self.shared[ti & 0xFFF]
            lo, hi = min(peak, 0.0), max(peak, 0.0)
            if ti & 0x4000:
                lo, hi = i16(d, p) / 16384, i16(d, p + 2) / 16384
                p += 4
            if not peak or w == peak:
                k = 1.0
            elif w <= lo or w >= hi:
                k = 0.0
            else:
                k = (w - lo) / (peak - lo) if w < peak else (hi - w) / (hi - peak)
            if k:
                r = q
                which = common
                if ti & 0x2000:
                    which, r = self._points(d, r)
                n = len(pts) if which is None else len(which)
                dx, r = self._deltas(d, r, n)
                dy, r = self._deltas(d, r, n)
                if which is None:
                    mv = list(zip(dx, dy))
                else:
                    mv = self._fill(pts, ends, dict(zip(which, zip(dx, dy))))
                for m, (x, y) in zip(move, mv):
                    m[0] += k * x
                    m[1] += k * y
            q += size
        return move

    @staticmethod
    def _fill(pts, ends, got):
        """the points without a delta take one from their neighbours on the contour"""
        out = [got.get(i, (0, 0)) for i in range(len(pts))]
        start = 0
        for e in ends:
            has = [i for i in range(start, e + 1) if i in got]
            if has and len(has) < e + 1 - start:
                for k, a in enumerate(has):
                    b = has[(k + 1) % len(has)]
                    i = a + 1 if a < e else start
                    while i != b:
                        v = []
                        for ax in (0, 1):
                            c, ca, cb, da, db = pts[i][ax], pts[a][ax], pts[b][ax], got[a][ax], got[b][ax]
                            if ca > cb:
                                ca, cb, da, db = cb, ca, db, da
                            if ca == cb:
                                v.append(da if da == db else 0)
                            elif c <= ca:
                                v.append(da)
                            elif c >= cb:
                                v.append(db)
                            else:
                                v.append(da + (db - da) * (c - ca) / (cb - ca))
                        out[i] = tuple(v)
                        i = i + 1 if i < e else start
            start = e + 1
        return out

    def at(self, g, w):
        """the glyph at the weight w: (outline as glyph() has it, advance)"""
        o = self.glyph(g)
        adv, _ = self.hmtx(g)
        pts = [] if o is None else [list(q) for q in o[2]] if o[0] == "s" else [[c[2], c[3]] for c in o[1]]
        ends = o[1] if o and o[0] == "s" else []
        n = len(pts)
        pts += [[0, 0], [adv, 0], [0, 0], [0, 0]]
        mv = self.vary(g, pts, ends, w)
        new = [[round(a + b) for a, b in zip(q, m)] for q, m in zip(pts, mv)]
        adv = new[n + 1][0] - new[n][0]
        if o is None:
            return None, adv
        if o[0] == "s":
            return ("s", ends, new[:n], o[3]), adv
        return ("c", [[c[0], c[1], x, y, c[4]] for c, (x, y) in zip(o[1], new)]), adv


# ---- writing -----------------------------------------------------------------
def flat(font, g, w, depth=0):
    """a composite as one outline (every scale is applied): contour ends, points, on-curve"""
    o, _ = font.at(g, w)
    if o is None or depth > 5:
        return [], [], []
    if o[0] == "s":
        return list(o[1]), [list(q) for q in o[2]], list(o[3])
    ends, pts, on = [], [], []
    for f, gi, dx, dy, sc in o[1]:
        e, p, c = flat(font, gi, w, depth + 1)
        s = [i16(sc, 2 * i) / 16384 for i in range(len(sc) // 2)]
        a, b, cc, d = (1, 0, 0, 1) if not s else (s[0], 0, 0, s[0]) if len(s) == 1 else (s[0], 0, 0, s[1]) if len(s) == 2 else s
        base = len(pts)
        ends += [base + i for i in e]
        pts += [[round(a * x + cc * y + dx), round(b * x + d * y + dy)] for x, y in p]
        on += c
    return ends, pts, on


def outline(ends, pts, on):
    if not pts:
        return b"", 0
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    out = struct.pack(">hhhhh", len(ends), min(xs), min(ys), max(xs), max(ys))
    out += struct.pack(">%dH" % len(ends), *ends) + b"\0\0"
    fl, bx, by, px, py = [], b"", b"", 0, 0
    for (x, y), o in zip(pts, on):
        f = 1 if o else 0
        dx, dy = x - px, y - py
        if not dx: f |= 16
        elif -256 < dx < 256: f |= 2 | (16 if dx > 0 else 0); bx += bytes([abs(dx)])
        else: bx += struct.pack(">h", dx)
        if not dy: f |= 32
        elif -256 < dy < 256: f |= 4 | (32 if dy > 0 else 0); by += bytes([abs(dy)])
        else: by += struct.pack(">h", dy)
        fl.append(f)
        px, py = x, y
    i = 0
    while i < len(fl):
        k = 1
        while i + k < len(fl) and fl[i + k] == fl[i] and k < 256: k += 1
        out += bytes([fl[i] | 8, k - 1]) if k > 1 else bytes([fl[i]])
        i += k
    out += bx + by
    return out + b"\0" * (-len(out) % 4), min(xs)


def build(chars, weight, wname, family, path):
    """chars: {code point: Font}"""
    cps = sorted(chars)
    norm = {}
    glyf, loca, hm, box, mxp, mxc = b"", [0], [], [], 0, 0
    first = chars[cps[0]]
    for cp in [None] + cps:
        f = first if cp is None else chars[cp]
        if id(f) not in norm:
            norm[id(f)] = f.norm(weight)
        w = norm[id(f)]
        g = 0 if cp is None else f.cmap[cp]
        k = 1000 / f.upem
        adv = f.at(g, w)[1]
        e, p, c = flat(f, g, w)
        if k != 1: p = [[round(x * k), round(y * k)] for x, y in p]
        d, lsb = outline(e, p, c)
        glyf += d
        loca.append(len(glyf))
        hm.append((round(adv * k), lsb))
        mxp, mxc = max(mxp, len(p)), max(mxc, len(e))
        if p: box.append((min(q[0] for q in p), min(q[1] for q in p), max(q[0] for q in p), max(q[1] for q in p)))
    n = len(hm)
    bb = (min(b[0] for b in box), min(b[1] for b in box), max(b[2] for b in box), max(b[3] for b in box))
    t = {}
    head = bytearray(first.t["head"][:54])
    struct.pack_into(">I", head, 8, 0)
    struct.pack_into(">H", head, 18, 1000)
    struct.pack_into(">hhhh", head, 36, *bb)
    struct.pack_into(">H", head, 44, 1 if weight >= 700 else 0)
    struct.pack_into(">h", head, 50, 1)
    # Noto Sans' own line (1069 / -293), so both are drawn at one size
    t["hhea"] = struct.pack(">HHhhhHhhhhhhhhhhhH", 1, 0, 1069, -293, 0, max(a for a, _ in hm), bb[0], 0, bb[2], 1, 0, 0, 0, 0, 0, 0, 0, n)
    t["maxp"] = struct.pack(">IHHHHHHHHHHHHHH", 0x10000, n, mxp, mxc, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0)
    t["hmtx"] = b"".join(struct.pack(">Hh", *h) for h in hm)
    t["loca"] = struct.pack(">%dI" % (n + 1), *loca)
    t["glyf"] = glyf
    groups = []
    for i, cp in enumerate(cps):
        if groups and groups[-1][1] == cp - 1: groups[-1][1] = cp
        else: groups.append([cp, cp, i + 1])
    f12 = struct.pack(">HHIII", 12, 0, 16 + 12 * len(groups), 0, len(groups)) + b"".join(struct.pack(">III", *g) for g in groups)
    bmp = [g for g in groups if g[1] < 0xFFFF] + [[0xFFFF, 0xFFFF, 0]]
    m, r = len(bmp), 1
    while r * 2 <= m: r *= 2
    f4 = struct.pack(">HHHH", 2 * m, 2 * r, r.bit_length() - 1, 2 * m - 2 * r) + b"".join(struct.pack(">H", g[1]) for g in bmp) + b"\0\0"
    f4 += b"".join(struct.pack(">H", g[0]) for g in bmp) + b"".join(struct.pack(">H", (g[2] - g[0]) & 0xFFFF if g[2] else 1) for g in bmp) + b"\0\0" * m
    f4 = struct.pack(">HHH", 4, 6 + len(f4), 0) + f4
    t["cmap"] = struct.pack(">HHHHIHHI", 0, 2, 3, 1, 20, 3, 10, 20 + len(f4)) + f4 + f12
    os2 = bytearray(first.t["OS/2"])
    struct.pack_into(">H", os2, 4, weight)
    struct.pack_into(">H", os2, 62, 0x20 if weight >= 700 else 0x40)
    struct.pack_into(">HHhhhHH", os2, 64, cps[0], min(cps[-1], 0xFFFF), 1069, -293, 0, 1069, 293)
    t["OS/2"] = bytes(os2)
    t["post"] = struct.pack(">IIhhIIIII", 0x30000, 0, -100, 50, 0, 0, 0, 0, 0)
    lic = "This Font Software is licensed under the SIL Open Font License, Version 1.1. https://openfontlicense.org"
    names = {0: "Copyright 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name 'Source'", 1: family if wname != "SemiBold" else family + " SemiBold",
             2: "Bold" if weight >= 700 else "Regular", 3: family + " " + wname + " (subset)", 4: family + " " + wname, 5: "Version 1.0",
             6: family.replace(" ", "") + "-" + wname, 10: "A subset for this port's menu, made by tools/lang_fonts.py.", 13: lic, 14: "https://openfontlicense.org"}
    rec, st = b"", b""
    for i, v in sorted(names.items()):
        e = v.encode("utf-16-be")
        rec += struct.pack(">HHHHHH", 3, 1, 0x409, i, len(e), len(st))
        st += e
    t["name"] = struct.pack(">HHH", 0, len(names), 6 + len(rec)) + rec + st
    t["head"] = bytes(head)
    # the file
    def total(b):
        b += b"\0" * (-len(b) % 4)
        return sum(struct.unpack(">%dI" % (len(b) // 4), b)) & 0xFFFFFFFF
    tags = sorted(t)
    r = 1
    while r * 2 <= len(tags): r *= 2
    off = 12 + 16 * len(tags)
    dirs, body = struct.pack(">IHHHH", 0x10000, len(tags), 16 * r, r.bit_length() - 1, 16 * (len(tags) - r)), b""
    at = {}
    for tag in tags:
        at[tag] = off + len(body)
        dirs += struct.pack(">4sIII", tag.encode(), total(t[tag]), at[tag], len(t[tag]))
        body += t[tag] + b"\0" * (-len(t[tag]) % 4)
    whole = bytearray(dirs + body)
    struct.pack_into(">I", whole, at["head"] + 8, (0xB1B0AFBA - total(bytes(whole))) & 0xFFFFFFFF)
    path.write_bytes(whole)
    print("%-22s %4d characters, %6.1f KB" % (path.name, n - 1, len(whole) / 1024))


def used(code):
    """the characters of assets/lang/<code>.txt's translations"""
    s, want = set(), False
    for l in (LANG / (code + ".txt")).read_text(encoding="utf-8-sig").splitlines():
        l = l.strip()
        if l.startswith("#") or not l:
            continue
        if l.startswith("="):
            want = True
        elif want:
            s |= set(map(ord, l))
            want = False
    return s


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--src")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    latin = set(Font(LATIN).cmap)
    need = {c: (used(c) | {ord(x) for x in NAMES[c]}) - latin for c in SOURCE if (LANG / (c + ".txt")).is_file()}
    others = [p.stem for p in sorted(LANG.glob("*.txt")) if p.stem not in SOURCE]
    if a.check or not a.src:
        bad = 0
        for c in others:
            miss = {x for x in used(c) - latin if x > 32}
            if miss: bad += 1; print("%s: not in Noto Sans: %s" % (c, "".join(map(chr, sorted(miss)))))
        for c, s in need.items():
            for w in WEIGHTS:
                p = OUT / ("%s-%s.ttf" % (c, w))
                miss = s - set(Font(p).cmap) if p.is_file() else s
                if miss: bad += 1; print("%s: missing %d: %s" % (p.name, len(miss), "".join(map(chr, sorted(miss)))[:80]))
        print("fonts: %s" % ("run tools/lang_fonts.py --src <folder>" if bad else "every character is there"))
        return 1 if bad else 0
    src = {c: Font(Path(a.src) / f) for c, f in SOURCE.items()}
    OUT.mkdir(parents=True, exist_ok=True)
    names = {ord(x): src[c] for c, s in NAMES.items() for x in s}
    for c, s in list(need.items()) + [("names", set())]:
        chars = dict(names)
        lost = [x for x in s if x not in src[c].cmap] if s else []
        if lost: raise SystemExit("%s: %s has no %s" % (c, SOURCE[c], "".join(map(chr, lost))))
        chars.update({x: src[c] for x in s})
        for w, v in WEIGHTS.items():
            fam = {"ko": "Noto Sans KR", "ja": "Noto Sans JP", "zh-s": "Noto Sans SC", "names": "Noto Sans CJK Names"}[c]
            build(chars, v, w, fam, OUT / ("%s-%s.ttf" % (c, w)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
