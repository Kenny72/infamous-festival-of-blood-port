"""The Linux installer's own window (tools/install_gui.sh): Windows' Setup.exe window (tools/setup_exe/SetupWizard.cs)
for Linux. The same frame: the sidebar (the game's name, what is going on, the main button) and the page (its heading,
the choices), the window's language at the top right, in the port's colours (Look.cs) and words (assets/lang, the same
files and lookup as Setup.exe: tools/launcher_window.py's Lang).

    install_window.py progress      reads lines on stdin, "<percent>\\t<phase 0-5>\\t<detail>\\t<time left>\\t<so far>",
                                    until stdin ends; Cancel or closing the window ends it (exit 1)
    install_window.py intro <folder> <download> <time> <space> [<tick box>]
                                    the first screen: exit 0 = Install (prints "ticked" when the box is), 1 = Cancel
    install_window.py ask <heading> <text> <yes> [<no>]     exit 0 = yes, 1 = no or closed
    install_window.py menu <heading> <text> <tag> <label> [<tag> <label> ...]
                                    a button each: prints the chosen tag, exit 1 = closed
    install_window.py check         exit 0 when this desktop can show it
    install_window.py tr <text>     prints the text in the chosen language (the installer's other dialogs: zenity...)

install_gui.sh hands over English; every text is put into the chosen language here. The language: PS3_MENU_LANG in
settings.ini, as Setup.exe, the launcher and the game's F2 menu keep it (none: the system's); a pick in the menu at the
top right is saved at once, so the next window, the launcher and the game have it too.

Runs on setup's own Python (tools-cache/python), whose Tk has no smooth fonts of its own: the text is drawn from the
port's Noto Sans files (assets/fonts) as SVG outlines, which Tk 9 renders. Without a display, or with an older Tk, the
installer keeps to zenity / kdialog. (PORT_TEST_TK8=1: Tk's own fonts on an older Tk, for tests.)
"""
import os
import queue
import re
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from launcher_window import (ROOT, KEY, NATIVE, Lang, SettingsIni, Painter,  # noqa: E402  (this folder's own file)
                             SIDE, BG, CARD, CARDHI, LINE, TEXT, DIM, RED, REDHOT, REDDOWN, WHITE)

# Setup.exe's frame (MainForm: BaseW, BaseH, SideW), in design pixels, scaled by s
W, H, SW = 840, 640, 340
PX0, PX1 = SW + 30, W - 30          # the page
BIG = (30, 558, 280, 52)            # the main button
FOOT_Y = 594
TITLE = "Festival of Blood PC port - Setup"
WIDE = "。！？：）」』"          # a sentence that ends with one of these needs no space after it (Chinese, Japanese)


def tr(lang, text):
    """install_gui.sh's text in the chosen language: each line by itself, and in a line each sentence by itself (also a
    run of sentences that is one text in assets/lang). A text with a place ({0}: a path, a name) cannot then reach past
    its own sentence, nor a blank line keep the next one English."""
    if lang.cur == 0 or not text:
        return text
    out = []
    for line in text.split("\n"):
        o = lang.exact_of(line) if line.strip() else line
        if o is None:
            parts = re.split(r"(?<=[.?!])\s+(?=\S)", line.strip())
            got, i = [], 0
            while i < len(parts):
                for j in range(i + 1, len(parts) + 1):     # the shortest run of sentences that is a whole text
                    run = " ".join(parts[i:j])
                    o = lang.exact_of(run)
                    if o is None:
                        o = lang.by_place(run, 0)
                    if o is not None:
                        break
                else:
                    j, o = i + 1, lang.t(parts[i])
                got.append(o)
                i = j
            o = got[0]
            for g in got[1:]:
                o += ("" if o and o[-1] in WIDE else " ") + g
        out.append(o)
    return "\n".join(out)
PHASES = ("Check your PC and your game", "Get the build tools", "Copy and unlock your game",
          "Prepare graphics and sound", "Build the game", "Finish")


class Window:
    def __init__(self):
        import tkinter as tk
        if tk.TkVersion < 9 and not os.environ.get("PORT_TEST_TK8"):
            raise RuntimeError("Tk 9 is needed (it renders SVG)")
        self.tk = tk
        self.ini = SettingsIni(ROOT)
        self.lang = Lang(ROOT)
        self.lang.start(self.ini)
        r = self.root = tk.Tk(className="festival-of-blood-setup")
        sw, sh = r.winfo_screenwidth(), r.winfo_screenheight()
        s = max(1.0, min(3.0, r.winfo_fpixels("1i") / 96))             # the desktop's scale
        if os.environ.get("PORT_TEST_SCALE"):
            s = float(os.environ["PORT_TEST_SCALE"])
        s = self.s = max(0.5, min(s, (sw - 24) / W, (sh - 72) / H))
        w, h = int(round(W * s)), int(round(H * s))
        r.geometry("%dx%d+%d+%d" % (w, h, max(0, (sw - w) // 2), max(0, (sh - h) // 2 - 20)))
        r.resizable(False, False)
        r.configure(bg=SIDE)
        self.c = tk.Canvas(r, width=w, height=h, bg=BG, highlightthickness=0)
        self.c.pack()
        self.p = Painter(tk, r, self.c, s, self.lang)
        self.code = 1
        self.hover = self.press = None
        self.hits = []                  # (name, (x, y, w, h), action): what the mouse can press, drawn last = on top
        self.lang_open = False
        self.side_line = self.side_note = ""
        c = self.c
        c.bind("<Motion>", self.motion)
        c.bind("<Leave>", lambda e: self.motion(None))
        c.bind("<ButtonPress-1>", self.down)
        c.bind("<ButtonRelease-1>", self.up)
        r.bind("<Return>", lambda e: self.on_return())
        r.bind("<KP_Enter>", lambda e: self.on_return())
        r.bind("<Escape>", lambda e: self.on_escape())
        r.protocol("WM_DELETE_WINDOW", lambda: self.end(1))

    # ---------------------------------------------------------- state
    def t(self, s):
        return tr(self.lang, s)

    def end(self, code):
        self.code = code
        self.root.destroy()

    def on_return(self):
        pass

    def on_escape(self):
        if self.lang_open:
            self.lang_open = False
            self.draw()
        else:
            self.end(1)

    def title(self):
        return self.t(TITLE)

    def pick_lang(self, i):
        self.lang.select(i)
        self.ini.set(KEY, self.lang.code)
        self.lang_open = False
        self.draw()

    # ---------------------------------------------------------- drawing
    def draw(self):
        p, t = self.p, self.t
        self.c.delete("all")
        self.hits = []
        self.root.title(self.title())
        p.rect(0, 0, SW, H, SIDE)
        p.text(30, 34, "Festival of Blood", 28, TEXT, "Bold")
        p.text(31, 80, t("PC port"), 15, DIM)
        big = self.page()               # the page; it says what the main button is: (label, action) or None
        bottom = BIG[1] - 24 if big else H - 30
        bottom = self.side_extra(bottom)
        step = 14 * 1.45
        for text, color in ((self.side_note, DIM), (self.side_line, TEXT)):    # from the bottom up, as Setup's notes
            if text:
                text = t(text)
                rows = p.wrap(text, 14, 280)
                y = bottom - step * len(rows)
                for i, row in enumerate(rows):
                    p.text(30, y + i * step, row, 14, color)
                bottom = y - 16
        if big:
            x, y, w, h = BIG
            p.rrect(x, y, w, h, 6, REDDOWN if self.press == "big" else REDHOT if self.hover == "big" else RED)
            p.text(x + w / 2, y + h / 2, big[0], 18, WHITE, "SemiBold", "center", width=w - 20)
            self.hits.append(("big", BIG, big[1]))
        p.rect(SW - 1, 0, 1, H, LINE)
        self.draw_lang_button()
        note = self.lang.notice()
        if note:
            p.text(PX0, 84, note, 12, DIM, width=PX1 - PX0)
        if self.lang_open:
            self.draw_lang_menu()

    def page(self):
        return None

    def side_extra(self, bottom):
        """what the sidebar shows above the main button besides the notes (Progress: the bar); returns its top"""
        return bottom

    def heading(self, text):
        self.p.text(PX0 - 1, 40, self.t(text), 26, TEXT, "Bold", width=PX1 - PX0)

    def section(self, text, y):
        """a section's name: small quiet capitals beside a rule (Setup's SectionTag)"""
        p = self.p
        tt = self.t(text).upper()
        w = p.measure(tt, 12, "SemiBold")
        p.text(PX0, y, tt, 12, DIM, "SemiBold", anchor="w")
        p.rect(PX0 + w + 10, y, PX1 - PX0 - w - 10, 1, LINE)

    def body(self, text, x, y, room, bottom, color=DIM, sizes=(14, 13, 12, 11, 10)):
        """wrapped text between y and bottom, smaller when there is much of it; returns where it ends"""
        p = self.p
        for size in sizes:
            rows, step = p.wrap(text, size, room), size * 1.5
            if y + step * len(rows) <= bottom:
                break
        for row in rows:
            p.text(x, y, row, size, color, width=room)
            y += step
        return y

    def button(self, name, x, y, w, h, label, primary, action, size=14):
        p = self.p
        hov, down = self.hover == name, self.press == name
        if primary:
            p.rrect(x, y, w, h, 6, REDDOWN if down else REDHOT if hov else RED)
        else:
            p.rrect(x, y, w, h, 6, LINE if down else CARDHI if hov else CARD, LINE)
        while size > 11 and p.measure(label, size, "SemiBold") > w - 20:     # a long label: smaller, then cut
            size -= 0.5
        p.text(x + w / 2, y + h / 2, label, size, WHITE if primary else TEXT, "SemiBold", "center", width=w - 16)
        self.hits.append((name, (x, y, w, h), action))

    def foot_button(self, name, label, action, right=PX1):
        """a quiet button at the page's foot, right-aligned; returns its left edge"""
        w = max(110, self.p.measure(label, 13.5, "SemiBold") + 36)
        self.button(name, right - w, FOOT_Y - 4, w, 34, label, False, action, 13.5)
        return right - w

    def draw_lang_button(self):
        p = self.p
        name = NATIVE[self.lang.cur]
        w = 46 + p.measure(name, 13)
        x, y, h = PX1 - w, 8, 24
        on = self.hover == "lang" or self.lang_open
        p.rrect(x, y, w, h, 6, CARDHI if on else BG, LINE)
        p.globe(x + 8, y + 5, TEXT if on else DIM)
        p.text(x + 27, y + h / 2, name, 13, TEXT, anchor="w")
        cx, cy = x + w - 12, y + h / 2
        p.c.create_line((cx - 3.5) * p.s, (cy - 1.5) * p.s, cx * p.s, (cy + 2) * p.s, (cx + 3.5) * p.s, (cy - 1.5) * p.s,
                        fill=TEXT if on else DIM, width=max(1, 1.3 * p.s))
        self.hits.append(("lang", (x, y, w, h), self.toggle_lang))

    def toggle_lang(self):
        self.lang_open = not self.lang_open
        self.draw()

    def draw_lang_menu(self):
        p = self.p
        w = max(p.measure(n, 13) for n in NATIVE) + 44
        x, y = PX1 - w, 36
        self.hits.append(("menu", (0, 0, W, H), self.toggle_lang))     # a click beside the menu closes it
        p.rrect(x, y, w, 8 + 24 * len(NATIVE), 6, CARD, LINE)
        self.hits.append(("menubox", (x, y, w, 8 + 24 * len(NATIVE)), lambda: None))
        for i, n in enumerate(NATIVE):
            iy = y + 4 + 24 * i
            hov = self.hover == ("item", i)
            if hov:
                p.rrect(x + 4, iy, w - 8, 24, 4, CARDHI)
            if i == self.lang.cur:
                p.rect(x + 10, iy + 8, 3, 8, RED)
            p.text(x + 22, iy + 12, n, 13, TEXT if hov or i == self.lang.cur else DIM, anchor="w")
            self.hits.append((("item", i), (x, iy, w, 24), lambda i=i: self.pick_lang(i)))

    # ---------------------------------------------------------- the mouse
    def at(self, e):
        if e is None:
            return None
        x, y = e.x / self.s, e.y / self.s
        for name, (hx, hy, hw, hh), action in reversed(self.hits):
            if hx <= x < hx + hw and hy <= y < hy + hh:
                return name, action
        return None

    def motion(self, e):
        h = self.at(e)
        name = h[0] if h and h[0] not in ("menu", "menubox") else None
        if name != self.hover:
            self.hover = name
            self.c.configure(cursor="hand2" if name else "")
            self.draw()

    def down(self, e):
        h = self.at(e)
        self.press = h[0] if h else None
        self.draw()

    def up(self, e):
        h = self.at(e)
        was, self.press = self.press, None
        if h and h[0] == was:
            h[1]()
            if self.root.winfo_exists():
                self.draw()
        else:
            self.draw()


class Progress(Window):
    def __init__(self):
        super().__init__()
        self.shown, self.want, self.phase = 0.0, 0.0, 0
        self.detail, self.left, self.so_far = "Starting", "", ""
        self.q = queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()
        self.draw()
        self.root.after(50, self.tick)

    def title(self):
        return "%d%% - %s" % (round(self.shown), self.t(TITLE))

    def read(self):
        for line in sys.stdin:
            self.q.put(line.rstrip("\n"))
        self.q.put(None)

    def page(self):
        p, t = self.p, self.t
        self.heading("Building your game")
        p.text(PX0 - 3, 104, "%d%%" % round(self.shown), 58, TEXT, "Bold")
        for i, name in enumerate(PHASES):
            y, now = 214 + 38 * i, i == self.phase
            p.rrect(PX0 + 2, y - 5, 10, 10, 5, RED if now else REDDOWN if i < self.phase else LINE)
            p.text(PX0 + 26, y, t(name), 15, TEXT if now else DIM if i < self.phase else "#6c707a",
                   "SemiBold" if now else "Regular", anchor="w", width=PX1 - PX0 - 26)
        x = self.foot_button("cancel", t("Cancel"), lambda: self.end(1))
        p.text(PX0, FOOT_Y - 6, t("You can keep using this PC while it works."), 12.5, DIM, width=x - PX0 - 16)
        p.text(PX0, FOOT_Y + 13, t("Your own copy of the game is never changed."), 12.5, DIM, width=x - PX0 - 16)
        return None

    def side_extra(self, bottom):
        p, t = self.p, self.t
        y = bottom - 20
        p.text(30, y, t(self.left or "Working out the time left"), 13.5, TEXT, "SemiBold", width=170)
        if self.so_far:
            p.text(310, y, t(self.so_far), 13.5, DIM, anchor="ne", width=110)
        y -= 20
        p.rrect(30, y, 280, 8, 4, CARD)
        if self.shown >= 1:
            p.rrect(30, y, max(8, 280 * self.shown / 100), 8, 4, RED)
        rows = p.wrap(t(self.detail), 13.5, 280)[:3] if self.detail else []
        y -= 14 + 20 * len(rows)
        for i, row in enumerate(rows):
            p.text(30, y + 20 * i, row, 13.5, DIM, width=280)
        y -= 26
        p.text(30, y, t(PHASES[self.phase]), 15, TEXT, "SemiBold", width=280)
        return y - 10

    def tick(self):
        changed = False
        try:
            while True:
                line = self.q.get_nowait()
                if line is None:
                    return self.end(0)
                f = (line.split("\t") + [""] * 5)[:5]
                try:
                    want, phase = max(0.0, min(100.0, float(f[0]))), max(0, min(len(PHASES) - 1, int(f[1])))
                except ValueError:
                    continue
                new = (want, phase, f[2] or self.detail, f[3], f[4])
                if new != (self.want, self.phase, self.detail, self.left, self.so_far):
                    self.want, self.phase, self.detail, self.left, self.so_far = new
                    changed = True
        except queue.Empty:
            pass
        old = round(self.shown * 2.8)                 # (the bar's width in design pixels)
        self.shown += (self.want - self.shown) * 0.2
        if changed or round(self.shown * 2.8) != old:
            self.draw()
        self.root.after(50, self.tick)


class Intro(Window):
    def __init__(self, folder, download, time, space, tick=""):
        super().__init__()
        self.rows = [("Download", download), ("Time", time), ("Disk space", space), ("Folder", folder)]
        self.tick_text, self.ticked = tick, bool(tick)
        self.side_line = "Builds the game from your copy. Nothing is installed on the system."
        self.side_note = ("Your game is copied into this folder, so it plays without your copy afterwards. "
                          "Your own copy is never changed.")
        self.root.bind("<space>", lambda e: self.toggle())
        self.draw()

    def toggle(self):
        if self.tick_text:
            self.ticked = not self.ticked
            self.draw()

    def on_return(self):
        self.end(0)

    def page(self):
        p, t = self.p, self.t
        self.heading("Built from your own game")
        self.section("What it needs", 126)
        names = [t(n) for n, _ in self.rows]
        vx = PX0 + 16 + max(p.measure(n, 13.5, "SemiBold") for n in names) + 18
        room = PX1 - vx
        bottom = 470 if self.tick_text else 570
        for size in (13.5, 13, 12, 11, 10):      # the largest size all of it fits in
            wrapped = [p.wrap(v if n == "Folder" else t(v), size, room) for n, v in self.rows]
            if 150 + sum(len(w) * size * 1.5 + 8 for w in wrapped) <= bottom:
                break
        y = 150
        for name, lines in zip(names, wrapped):
            p.text(PX0 + 16, y, name, size, TEXT, "SemiBold")
            for line in lines:
                p.text(vx, y, line, size, DIM, width=room)
                y += size * 1.5
            y += 8
        if self.tick_text:
            y = max(y + 20, 400)
            self.section("Options", y)
            y += 24
            hov = self.hover == "tick"
            p.rrect(PX0 + 16, y, 18, 18, 4, CARDHI if hov else CARD, DIM)
            if self.ticked:
                p.rrect(PX0 + 20, y + 4, 10, 10, 2, RED)
            rows = p.wrap(t(self.tick_text), 13.5, PX1 - PX0 - 48)[:4]
            for i, row in enumerate(rows):
                p.text(PX0 + 46, y + 9 + 20 * i, row, 13.5, TEXT, anchor="w")
            self.hits.append(("tick", (PX0 + 10, y - 4, PX1 - PX0 - 10, 20 * len(rows) + 8), self.toggle))
        self.foot_button("no", t("Cancel"), lambda: self.end(1))
        return t("Install"), lambda: self.end(0)


class Ask(Window):
    def __init__(self, heading, text, yes, no=""):
        super().__init__()
        self.head, self.text, self.yes, self.no = heading, text, yes, no
        self.draw()

    def on_return(self):
        self.end(0)

    def page(self):
        t = self.t
        self.heading(self.head)
        self.body(t(self.text), PX0, 116, PX1 - PX0, FOOT_Y - 24)
        if self.no:
            self.foot_button("no", t(self.no), lambda: self.end(1))
        return t(self.yes), lambda: self.end(0)


class Menu(Window):
    """the choices as buttons on the page (the first one red); "play" first: Play is the main button, as on Setup's
    Ready page"""
    def __init__(self, heading, text, *items):
        super().__init__()
        self.head, self.text = heading, text
        self.items = list(zip(items[0::2], items[1::2]))
        self.tags = [tag for tag, _ in self.items]
        if self.tags[:1] == ["play"]:
            self.side_line = "Built from your own game and ready to play."
        self.draw()

    def on_return(self):
        self.end(10)

    def page(self):
        t = self.t
        self.heading(self.head)
        big = None
        rest = list(enumerate(self.items))
        if rest and rest[0][1][0] == "play":
            big = (t(rest[0][1][1]), lambda: self.end(10))
            rest = rest[1:]
        top = FOOT_Y + 30 - 54 * len(rest)
        self.body(t(self.text), PX0, 116, PX1 - PX0, top - 20)
        for k, (i, (tag, label)) in enumerate(rest):
            self.button("m%d" % i, PX0, top + 54 * k, PX1 - PX0, 44, t(label), big is None and k == 0,
                        lambda i=i: self.end(10 + i), 14)
        return big


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ""
    if what == "tr":
        lang = Lang(ROOT)
        lang.start(SettingsIni(ROOT))
        print(tr(lang, " ".join(sys.argv[2:])))
        return 0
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
    except SystemExit:
        raise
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
