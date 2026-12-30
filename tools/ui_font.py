"""Glyph outlines of a TrueType file as SVG path data: how the Linux installer's and launcher's windows
(tools/install_window.py, tools/launcher_window.py) draw the port's Noto Sans text on setup's own Python, whose Tk has
no smooth fonts of its own (Tk 9 renders SVG)."""
import struct


class Font:
    """glyph outlines of a TrueType file (glyf), as SVG path data"""
    def __init__(self, path):
        with open(path, "rb") as f:
            self.b = b = f.read()
        n = struct.unpack_from(">H", b, 4)[0]
        self.t = {b[12 + 16 * i:16 + 16 * i]: struct.unpack_from(">I", b, 20 + 16 * i)[0] for i in range(n)}
        self.em = struct.unpack_from(">H", b, self.t[b"head"] + 18)[0]
        self.long = struct.unpack_from(">h", b, self.t[b"head"] + 50)[0]
        self.asc, self.desc = struct.unpack_from(">hh", b, self.t[b"hhea"] + 4)
        self.nh = struct.unpack_from(">H", b, self.t[b"hhea"] + 34)[0]
        self.map = self.cmap()
        self.seen = {}

    def cmap(self):
        b, o, m = self.b, self.t[b"cmap"], {}
        for i in range(struct.unpack_from(">H", b, o + 2)[0]):
            s = o + struct.unpack_from(">I", b, o + 8 + 8 * i)[0]
            if struct.unpack_from(">H", b, s)[0] != 4:
                continue
            n = struct.unpack_from(">H", b, s + 6)[0] // 2
            end, start, delta, rng = s + 14, s + 16 + 2 * n, s + 16 + 4 * n, s + 16 + 6 * n
            for k in range(n):
                e, a = (struct.unpack_from(">H", b, x + 2 * k)[0] for x in (end, start))
                d, r = (struct.unpack_from(">H", b, x + 2 * k)[0] for x in (delta, rng))
                for c in range(a, min(e, 0xFFFE) + 1):
                    g = c if not r else struct.unpack_from(">H", b, rng + 2 * k + r + 2 * (c - a))[0]
                    if g or not r:
                        m[c] = (g + d) & 0xFFFF
        return m

    def advance(self, g):
        return struct.unpack_from(">H", self.b, self.t[b"hmtx"] + 4 * min(g, self.nh - 1))[0]

    def contours(self, g, depth=0):
        """[[(x, y, on the curve), ...], ...]"""
        b, l = self.b, self.t[b"loca"]
        a, e = (struct.unpack_from(">II", b, l + 4 * g) if self.long else
                (2 * v for v in struct.unpack_from(">HH", b, l + 2 * g)))
        if a == e or depth > 5:
            return []
        o = self.t[b"glyf"] + a
        nc = struct.unpack_from(">h", b, o)[0]
        o += 10
        if nc < 0:   # made of other glyphs
            out = []
            while True:
                fl, sub = struct.unpack_from(">HH", b, o)
                dx, dy = struct.unpack_from(">hh" if fl & 1 else ">bb", b, o + 4)
                o += 8 if fl & 1 else 6
                xx, xy, yx, yy = 1.0, 0.0, 0.0, 1.0
                if fl & 8:
                    xx = yy = struct.unpack_from(">h", b, o)[0] / 16384; o += 2
                elif fl & 0x40:
                    xx, yy = (v / 16384 for v in struct.unpack_from(">hh", b, o)); o += 4
                elif fl & 0x80:
                    xx, xy, yx, yy = (v / 16384 for v in struct.unpack_from(">hhhh", b, o)); o += 8
                if not fl & 2:
                    dx = dy = 0
                out += [[(x * xx + y * yx + dx, x * xy + y * yy + dy, on) for x, y, on in c]
                        for c in self.contours(sub, depth + 1)]
                if not fl & 0x20:
                    return out
        ends = struct.unpack_from(">%dH" % nc, b, o)
        o += 2 * nc
        o += 2 + struct.unpack_from(">H", b, o)[0]
        n, flags = ends[-1] + 1, []
        while len(flags) < n:
            f = b[o]; o += 1
            flags.append(f)
            if f & 8:
                flags += [f] * b[o]; o += 1
        axes = []
        for short, same in ((2, 16), (4, 32)):
            v, vals = 0, []
            for f in flags[:n]:
                if f & short:
                    v += b[o] if f & same else -b[o]; o += 1
                elif not f & same:
                    v += struct.unpack_from(">h", b, o)[0]; o += 2
                vals.append(v)
            axes.append(vals)
        pts = [(x, y, bool(f & 1)) for x, y, f in zip(axes[0], axes[1], flags)]
        return [pts[s:e + 1] for s, e in zip((0,) + tuple(e + 1 for e in ends[:-1]), ends)]

    def glyph(self, ch):
        """(path pieces, advance): each piece a command and its points, y up, in font units"""
        if ch in self.seen:
            return self.seen[ch]
        g = self.map.get(ord(ch), self.map.get(0x3F, 0))
        out = []
        for c in self.contours(g):
            full = []   # the points between two off-curve ones, written out
            for i, p in enumerate(c):
                q = c[(i + 1) % len(c)]
                full.append(p)
                if not p[2] and not q[2]:
                    full.append(((p[0] + q[0]) / 2, (p[1] + q[1]) / 2, True))
            k = next((i for i, p in enumerate(full) if p[2]), None)
            if k is None:
                continue
            full = full[k:] + full[:k + 1]
            out.append(("M", full[0][:2]))
            i = 1
            while i < len(full):
                if full[i][2]:
                    out.append(("L", full[i][:2])); i += 1
                else:
                    out.append(("Q", full[i][:2] + full[i + 1][:2])); i += 2
            out.append(("Z", ()))
        self.seen[ch] = out, self.advance(g)
        return self.seen[ch]

    def width(self, text, size):
        return sum(self.glyph(c)[1] for c in text) * size / self.em

    def svg(self, text, size, color):
        k, x, d = size / self.em, 1.0, []
        base = self.asc * k
        for ch in text:
            cmds, adv = self.glyph(ch)
            for op, p in cmds:
                d.append(op + " ".join("%.2f" % (x + v * k if i % 2 == 0 else base - v * k) for i, v in enumerate(p)))
            x += adv * k
        w, h = int(x + 2), int((self.asc - self.desc) * k + 1)
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d"><path fill="%s" d="%s"/></svg>'
                % (w, h, color, "".join(d) or "M0 0Z"))
