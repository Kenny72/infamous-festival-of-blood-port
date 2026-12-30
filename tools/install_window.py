"""The Linux installer's own window (tools/install_gui.sh): the port's colours, the same on every desktop.

    install_window.py progress      reads lines on stdin, "<percent>\\t<phase 0-5>\\t<detail>\\t<time left>\\t<so far>",
                                    until stdin ends; Cancel or closing the window ends it (exit 1)
    install_window.py intro <folder> <download> <time> <space> [<tick box>]
                                    the first screen: exit 0 = Install (prints "ticked" when the box is), 1 = Cancel
    install_window.py ask <heading> <text> <yes> [<no>]     exit 0 = yes, 1 = no or closed
    install_window.py menu <heading> <text> <tag> <label> [<tag> <label> ...]
                                    a button each: prints the chosen tag, exit 1 = closed
    install_window.py check         exit 0 when this desktop can show it

Runs on setup's own Python (tools-cache/python), whose Tk has no smooth fonts of its own: the text is drawn from the
port's Noto Sans files (assets/fonts) as SVG outlines, which Tk 9 renders. Without a display, or with an older Tk, the
installer keeps to zenity / kdialog.
"""
import os
import queue
import struct
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(os.path.dirname(HERE), "assets", "fonts", "NotoSans")
BG, PANEL, LINE = "#08090c", "#101318", "#232831"
TEXT, DIM, FAINT, RED, DARK_RED = "#eef1f4", "#9aa5b1", "#5d6874", "#c02626", "#5a1518"
PHASES = ("Check your PC and your game", "Download the build tools (2 GB)", "Copy and unlock your game",
          "Prepare graphics and sound", "Build the game", "Finish")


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


class Window:
    W, H = 780, 470

    def __init__(self):
        import tkinter as tk
        if tk.TkVersion < 9:
            raise RuntimeError("Tk 9 is needed (it renders SVG)")
        self.tk = tk
        self.fonts = {n: Font(os.path.join(FONTS, "NotoSans-%s.ttf" % n)) for n in ("Regular", "SemiBold", "Bold")}
        r = self.root = tk.Tk(className="festival-of-blood-setup")
        r.title("Festival of Blood Setup")
        sw, sh = r.winfo_screenwidth(), r.winfo_screenheight()
        s = max(1.0, min(3.0, r.winfo_fpixels("1i") / 96))             # the desktop's scale
        s = self.s = max(0.6, min(s, 0.92 * sw / self.W, 0.85 * sh / self.H))
        w, h = int(self.W * s), int(self.H * s)
        r.geometry("%dx%d+%d+%d" % (w, h, (sw - w) // 2, (sh - h) // 2))
        r.resizable(False, False)
        r.configure(bg=BG)
        self.c = tk.Canvas(r, width=w, height=h, bg=BG, highlightthickness=0)
        self.c.pack()
        self.code, self.slots, self.images = 1, {}, {}
        r.protocol("WM_DELETE_WINDOW", lambda: self.end(1))
        self.rect(0, 0, self.W, 4, RED)
        self.text("t1", 36, 26, "inFAMOUS", 15, DIM, "SemiBold")
        self.text("t2", 36, 44, "FESTIVAL OF BLOOD", 30, TEXT, "Bold")

    def end(self, code):
        self.code = code
        self.root.destroy()

    def rect(self, x, y, w, h, fill, **kw):
        s = self.s
        return self.c.create_rectangle(x * s, y * s, (x + w) * s, (y + h) * s, fill=fill, width=0, **kw)

    def fit(self, text, size, width, face):
        f = self.fonts[face]
        if f.width(text, size) <= width:
            return text
        while text and f.width(text + "…", size) > width:
            text = text[:-1]
        return text.rstrip() + "…"

    def text(self, slot, x, y, text, size, color, face="Regular", anchor="nw", width=None):
        """one line of text in its slot; drawn again only when it changed"""
        if width:
            text = self.fit(text, size, width, face)
        key = (text, size, color, face)
        old = self.slots.get(slot)
        if old and old[0] == key:
            return
        img = self.images.get(key)
        if img is None:
            img = self.tk.PhotoImage(master=self.root, format="svg", data=self.fonts[face].svg(text, size * self.s, color))
        if old:
            self.c.delete(old[1])
        item = self.c.create_image(x * self.s, y * self.s, image=img, anchor=anchor)
        self.slots[slot] = (key, item, img)

    def button(self, name, x, y, w, label, color, over, code):
        tag = "b_" + name
        r = self.rect(x, y, w, 38, color, tags=tag)
        self.text(tag, x + w / 2, y + 19, label, 14, TEXT, "SemiBold", "center")
        self.c.addtag_withtag(tag, self.slots[tag][1])
        self.c.tag_bind(tag, "<Enter>", lambda e: self.c.itemconfigure(r, fill=over))
        self.c.tag_bind(tag, "<Leave>", lambda e: self.c.itemconfigure(r, fill=color))
        self.c.tag_bind(tag, "<ButtonRelease-1>", lambda e: self.end(code))


class Progress(Window):
    def __init__(self):
        super().__init__()
        self.rect(36, 104, 290, 230, PANEL)
        self.bar_x, self.bar_w = 36, self.W - 72
        self.rect(self.bar_x, 356, self.bar_w, 10, LINE)
        self.bar = self.rect(self.bar_x, 356, 0, 10, RED)
        self.shown, self.want, self.phase = 0.0, 0.0, -1
        self.text("note1", 36, 404, "You can keep using this PC while it works.", 12.5, FAINT)
        self.text("note2", 36, 422, "Your own copy of the game is never changed.", 12.5, FAINT)
        self.button("cancel", self.W - 36 - 120, 404, 120, "Cancel", LINE, DARK_RED, 1)
        self.set(0, 0, "Starting", "", "")
        self.q = queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()
        self.root.after(50, self.tick)

    def read(self):
        for line in sys.stdin:
            self.q.put(line.rstrip("\n"))
        self.q.put(None)

    def set(self, pct, phase, detail, left, so_far):
        self.want = max(0.0, min(100.0, pct))
        if phase != self.phase:
            self.phase = phase
            for i, name in enumerate(PHASES):
                y, now = 118 + 35 * i, i == phase
                if ("dot", i) not in self.slots:
                    self.slots["dot", i] = (None, self.rect(52, y + 5, 10, 10, LINE), None)
                self.c.itemconfigure(self.slots["dot", i][1], fill=RED if now else DARK_RED if i < phase else LINE)
                self.text(("phase", i), 76, y, name, 14, TEXT if now else DIM if i < phase else FAINT,
                          "SemiBold" if now else "Regular", width=242)
            self.text("now", 356, 200, PHASES[phase], 17, TEXT, "SemiBold", width=388)
        rows, room = [""], 388          # the detail, on up to three lines
        for word in detail.split():
            if self.fonts["Regular"].width((rows[-1] + " " + word).strip(), 13.5) > room and len(rows) < 3:
                rows.append("")
            rows[-1] = (rows[-1] + " " + word).strip()
        for i in range(3):
            self.text(("detail", i), 356, 230 + 21 * i, rows[i] if i < len(rows) else "", 13.5, DIM, width=room)
        self.text("left", 36, 374, left or "Working out the time left", 13.5, TEXT, "SemiBold")
        self.text("sofar", self.W - 36, 374, so_far, 13.5, DIM, anchor="ne")

    def tick(self):
        try:
            while True:
                line = self.q.get_nowait()
                if line is None:
                    return self.end(0)
                p = (line.split("\t") + [""] * 5)[:5]
                try:
                    self.set(float(p[0]), max(0, min(len(PHASES) - 1, int(p[1]))), p[2], p[3], p[4])
                except ValueError:
                    pass
        except queue.Empty:
            pass
        self.shown += (self.want - self.shown) * 0.2
        s = self.s
        self.c.coords(self.bar, self.bar_x * s, 356 * s, (self.bar_x + self.bar_w * self.shown / 100) * s, 366 * s)
        self.text("pct", 356, 112, "%d%%" % round(self.shown), 58, TEXT, "Bold")
        self.root.after(50, self.tick)


class Page(Window):
    """a heading, some text, buttons"""
    def __init__(self, heading, height=262):
        super().__init__()
        self.rect(36, 104, self.W - 72, height, PANEL)
        self.text("ok", 60, 122, heading, 26, TEXT, "Bold", width=self.W - 120)
        self.root.bind("<Return>", lambda e: self.end(0))
        self.root.bind("<Escape>", lambda e: self.end(1))

    def wrap(self, text, size, room):
        rows = []
        for para in text.split("\n"):
            row = ""
            for word in para.split():
                while self.fonts["Regular"].width(word, size) > room:     # a long path: cut where the row ends
                    if row:
                        rows.append(row)
                        row = ""
                    n = len(word)
                    while self.fonts["Regular"].width(word[:n], size) > room:
                        n -= 1
                    rows.append(word[:n])
                    word = word[n:]
                if row and self.fonts["Regular"].width(row + " " + word, size) > room:
                    rows.append(row)
                    row = ""
                row = (row + " " + word).strip()
            rows.append(row)
        return rows

    def body(self, text, y, bottom, x=60, room=None):
        """wrapped text between y and bottom, smaller when there is much of it; returns where it ends"""
        room = room or self.W - 120
        for size in (14, 13, 12, 11, 10):
            rows, step = self.wrap(text, size, room), size * 1.6
            if y + step * len(rows) <= bottom:
                break
        for row in rows:
            self.text(("row", x, y), x, y, row, size, DIM, width=room)
            y += step
        return y


class Intro(Page):
    def __init__(self, folder, download, time, space, tick=""):
        super().__init__("Install from your own copy")
        self.body("Builds the game for this PC. Your copy is never changed, and nothing is installed on the system.", 166, 200)
        rows = [("Download", download), ("Time", time), ("Disk space", space), ("Folder", folder)]
        for size in (14, 13, 12, 11, 10):      # the largest size all of it fits in
            wrapped = [(name, self.wrap(text, size, self.W - 230)) for name, text in rows]
            if 202 + sum(len(w) * size * 1.6 + 5 for n, w in wrapped) <= 354:
                break
        y = 202
        for name, lines in wrapped:
            self.text(("name", name), 60, y, name, size, TEXT, "SemiBold")
            for line in lines:
                self.text(("row", y), 170, y, line, size, DIM, width=self.W - 230)
                y += size * 1.6
            y += 5
        self.ticked = False
        if tick:
            self.rect(36, 412, 22, 22, LINE, tags="tick")
            self.mark = self.rect(41, 417, 12, 12, RED, tags="tick")
            lines = self.wrap(tick, 12.5, 370)[:3]
            for i, line in enumerate(lines):
                self.text(("tick", i), 70, 423 + 19 * (i - (len(lines) - 1) / 2), line, 12.5, TEXT, anchor="w", width=370)
                self.c.addtag_withtag("tick", self.slots["tick", i][1])
            self.c.tag_bind("tick", "<ButtonRelease-1>", self.toggle)
            self.root.bind("<space>", self.toggle)
            self.ticked = True
        self.button("no", self.W - 36 - 270, 404, 120, "Cancel", LINE, "#333a45", 1)
        self.button("yes", self.W - 36 - 140, 404, 140, "Install", RED, "#d93636", 0)

    def toggle(self, event):
        self.ticked = not self.ticked
        self.c.itemconfigure(self.mark, fill=RED if self.ticked else LINE)


class Ask(Page):
    def __init__(self, heading, text, yes, no=""):
        super().__init__(heading)
        self.body(text, 170, 356)
        x = self.W - 36
        for name, label, code, color, over in (("yes", yes, 0, RED, "#d93636"), ("no", no, 1, LINE, "#333a45")):
            if label:
                w = max(120, self.fonts["SemiBold"].width(label, 14) + 44)
                self.button(name, x - w, 404, w, label, color, over, code)
                x -= w + 10


class Menu(Page):
    def __init__(self, heading, text, *items):
        self.tags = items[0::2]
        super().__init__(heading, 134)
        self.body(text, 166, 232)
        for i, label in enumerate(items[1::2]):
            self.button("m%d" % i, 36, 252 + 48 * i, self.W - 72, label, LINE if i else RED, "#333a45" if i else "#d93636", 10 + i)
        self.root.bind("<Return>", lambda e: self.end(10))


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ""
    try:
        if what == "check":
            w = Window()
            w.root.update()
            w.end(0)
        elif what == "progress":
            w = Progress()
        elif what in ("intro", "ask", "menu"):
            w = {"intro": Intro, "ask": Ask, "menu": Menu}[what](*sys.argv[2:])
        else:
            raise SystemExit(__doc__)
    except Exception as e:      # no display, no Tk: the installer's other windows are used
        print("install_window: %s" % e, file=sys.stderr)
        return 3
    if what != "check":
        w.root.mainloop()
    if what == "intro" and w.code == 0 and w.ticked:
        print("ticked")
    if what == "menu" and w.code >= 10:
        print(w.tags[w.code - 10])
        return 0
    return w.code


if __name__ == "__main__":
    sys.exit(main())
