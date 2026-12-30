"""The Linux game launcher: the Windows launcher's window (tools/setup_exe/Launcher.cs, LauncherSettings.cs) for Linux.

    launcher_window.py [--page <n>]      (tools/launcher.sh starts it, on setup's own Python: tools-cache/python)

The same window as on Windows: the sidebar (the game's name, Repair / update, the notes, Play) and the settings' pages
(tabs, one row a setting, Reset page to defaults), with the window's language at the top right. The settings are lines of
settings.ini in the port's folder (settings-fob.ini where there is one, as tools/play.sh), the same KEY=value lines the
game's F2 menu writes; the player's other lines are kept. The pages come from the F2 menu's own table,
tools/setup_exe/settings_table.json (tools/check_settings_parity.py makes it), and the words from assets/lang (the same
files and the same lookup as Lang.cs), so the launcher, Setup.exe and the F2 menu cannot drift apart.
  - Play: bash tools/play.sh (in its own session: it outlives this window); the window closes once the game's process is there.
  - Repair / update: tools/install_gui.sh (the installer: repair, rebuild, Add to Steam).
  - The language: PS3_MENU_LANG in settings.ini, as Setup.exe and the F2 menu write it ("Automatic" = none: the system's,
    LC_ALL / LC_MESSAGES / LANG, as the game reads it).
The text is the port's Noto Sans (assets/fonts) drawn as SVG outlines (Tk 9, as tools/install_window.py); with an older
Tk, Tk's own fonts. Escape closes it. --page <n> (or PORT_LAUNCHER_PAGE): open on that page (tests).
"""
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from ui_font import Font  # noqa: E402  (glyph outlines as SVG: this folder's own file)

# Look.cs's palette
SIDE, BG, CARD, CARDHI, LINE = "#101114", "#191a1e", "#24262c", "#30333a", "#3e414a"
TEXT, DIM, RED, REDHOT, REDDOWN = "#ecedf0", "#a2a6b0", "#bc2622", "#d0322c", "#9c1c1a"
LINK, LINKHI, OFF, ROWLINE, WHITE = "#7eacff", "#aac8ff", "#464850", "#292b31", "#ffffff"

# the design's size (Launcher.cs): everything is drawn in it, scaled by s. LW: the sidebar's width
W, H, LW = 880, 640, 340
TAB_TOP, TAB_H, TAB_GAP, ROW_H, RX0, RX1, FOOT_Y, MAX_ROWS = 96, 28, 4, 24, 368, 852, 606, 18
PLAY_R = (30, 558, 280, 52)
INTRO = "Built from your own game and ready to play."
IDLE = "Point at a setting to see what it does. Click changes it; right click goes back."
KEY = "PS3_MENU_LANG"
CODES = ["en", "fr", "de", "it", "es-es", "es-419", "pt-pt", "pt-br", "nl", "pl", "ru", "ko", "ja", "zh-s"]
NATIVE = ["English", "Français", "Deutsch", "Italiano", "Español (España)", "Español (Latinoamérica)",
          "Português (Portugal)", "Português (Brasil)", "Nederlands", "Polski", "Русский", "한국어", "日本語", "简体中文"]


# ------------------------------------------------------------------ the words (Lang.cs)

class Lang:
    """assets/lang/<code>.txt: "= English" lines, each followed by its translation. The lookup is Lang.cs's: the text
    itself (also with or without its full stop, or begun with a capital), a line with places ({0}), else its sentences
    (or its parts between "·") each by itself."""

    def __init__(self, root):
        self.root, self.cur, self.checked = root, 0, False
        self.exact, self.cache, self.tpls = {}, {}, []

    @property
    def code(self):
        return CODES[self.cur]

    @property
    def cjk(self):
        return self.code in ("ko", "ja", "zh-s")

    @staticmethod
    def find(code):
        for i, c in enumerate(CODES):
            if code and c.lower() == code.strip().lower():
                return i
        return -1

    @staticmethod
    def of_system():
        """the system's language when it is one of these, else English (the game's rule: LC_ALL, LC_MESSAGES, LANG)"""
        for var in ("LC_ALL", "LC_MESSAGES", "LANG"):
            loc = os.environ.get(var, "")
            if not loc or loc in ("C", "POSIX") or loc.startswith("C."):
                continue
            n = re.split(r"[.@]", loc)[0].replace("_", "-").lower()
            if n.startswith("fr"):
                return Lang.find("fr")
            for c in ("de", "it", "nl", "pl", "ru", "ko", "ja"):
                if n == c or n.startswith(c + "-"):
                    return Lang.find(c)
            if n.startswith("es"):
                return Lang.find("es-es" if n == "es-es" else "es-419")
            if n.startswith("pt"):
                return Lang.find("pt-br" if n in ("pt-br", "pt") else "pt-pt")
            if n in ("zh-cn", "zh-sg") or n.startswith("zh-hans"):
                return Lang.find("zh-s")
            return 0
        return 0

    def start(self, ini):
        i = self.find(ini.get(KEY) or "")
        self.select(i if i >= 0 else self.of_system())

    def select(self, i):
        if i < 0 or i >= len(CODES):
            i = 0
        self.exact, self.cache, self.tpls, self.checked = {}, {}, [], False
        self.cur = i
        if i == 0:
            return
        try:
            with open(os.path.join(self.root, "assets", "lang", CODES[i] + ".txt"), encoding="utf-8-sig") as f:
                self.read(f.read().splitlines())
        except OSError:
            pass
        if not self.exact:
            self.cur = 0

    def read(self, lines):
        en = None
        for line in lines:
            line = line.strip(" \t\r")
            if not line:
                en = None
                continue
            if line[0] == "#":
                continue
            if line[0] == "=":
                en = line[1:].strip(" \t").replace("\\n", "\n")
                continue
            if en:
                self.add_line(en, line.replace("\\n", "\n"))
                en = None
                continue
            if line.startswith("checked:"):
                self.checked = line[8:].strip() == "yes"

    @staticmethod
    def place_at(s, i):
        if s[i] != "{":
            return -1, 0
        k, n = i + 1, 0
        while k < len(s) and "0" <= s[k] <= "9" and k < i + 3:
            n = n * 10 + ord(s[k]) - 48
            k += 1
        if k == i + 1 or k >= len(s) or s[k] != "}":
            return -1, 0
        return n, k + 1 - i

    def add_line(self, en, tr):
        lit, arg, piece, weight, i = [], [], "", 0, 0
        while i < len(en):
            n, ln = self.place_at(en, i)
            if n < 0:
                piece += en[i]
                weight += 1
                i += 1
                continue
            lit.append(piece)
            piece = ""
            arg.append(n)
            i += ln
        if not arg:
            self.exact[en] = tr
            return
        lit.append(piece)
        self.tpls = [t for t in self.tpls if not (t[3] == weight and t[0] == lit)]
        self.tpls.append((lit, arg, tr, weight))

    @staticmethod
    def fits(t, s):
        lit, arg, _, weight = t
        n = len(arg)
        if len(s) < weight + n or not s.startswith(lit[0]) or not s.endswith(lit[n]):
            return None
        at, got = len(lit[0]), []
        for k in range(n):
            if k + 1 == n:
                e = len(s) - len(lit[n])
            else:
                e = s.find(lit[k + 1], at + 1) if at + 1 <= len(s) else -1
            if e <= at:
                return None
            a = s[at:e]
            if " · " in a:
                return None
            got.append(a)
            at = e + len(lit[k + 1])
        return got

    def stop(self):
        return "。" if self.code in ("ja", "zh-s") else "."

    @staticmethod
    def capital(s):
        return s[0].isupper() and not s[1].isupper()

    def placed(self, s, depth):
        best = got = None
        for t in self.tpls:
            if best is None or t[3] > best[3]:
                g = self.fits(t, s)
                if g is not None:
                    best, got = t, g
        if best is None:
            return None
        out, i, o = [], 0, best[2]
        while i < len(o):
            n, ln = self.place_at(o, i)
            if n < 0:
                out.append(o[i])
                i += 1
                continue
            if n in best[1]:
                a = got[best[1].index(n)]
                out.append(self.look(a, depth + 1) or a)
            i += ln
        return "".join(out)

    def by_place(self, s, depth):
        o = self.placed(s, depth)
        if o is not None or len(s) < 3:
            return o
        cap, dot = self.capital(s), s[-1] == "." and s[-2] != "."
        low = s[0].lower() + s[1:]
        if cap:
            o = self.placed(low, depth)
            if o:
                return o[0].upper() + o[1:]
        if not dot:
            return None
        o = self.placed(s[:-1], depth)
        if o is not None:
            return o + self.stop()
        if cap:
            o = self.placed(low[:-1], depth)
            if o:
                return o[0].upper() + o[1:] + self.stop()
        return None

    def exact_of(self, s):
        if s in self.exact:
            return self.exact[s]
        if len(s) < 3:
            return None
        stop = self.stop()
        if s[-1] == "." and s[-2] != "." and s[:-1] in self.exact:
            return self.exact[s[:-1]] + stop
        if s + "." in self.exact:
            o = self.exact[s + "."]
            return o[:-len(stop)] if o.endswith(stop) else o
        if self.capital(s):
            low = s[0].lower() + s[1:]
            o, dot = self.exact.get(low), False
            if o is None and low[-1] == "." and low[:-1] in self.exact:
                o, dot = self.exact[low[:-1]], True
            if o:
                return o[0].upper() + o[1:] + (stop if dot else "")
        return None

    def look(self, s, depth):
        if not s or depth > 8:
            return None
        o = self.exact_of(s)
        if o is not None:
            return o
        if s[0] == " " or s[-1] == " ":
            mid = s.strip(" ")
            a = self.look(mid, depth + 1) if mid else None
            if a is None:
                return None
            lead = len(s) - len(s.lstrip(" "))
            return s[:lead] + a + s[lead + len(mid):]
        head = self.by_place(s, depth)
        whole = head is not None
        if whole and ". " not in s:
            return head
        for i in range(len(s) - 1, 0, -1):      # the longest beginning that is known, then the rest
            if not (s[i] == " " and s[i - 1] in ".!?:") and s[i] != "\n":
                continue
            if i + 1 >= len(s):
                continue
            first, rest = s[:i], s[i + 1:]
            a = self.exact_of(first)
            if a is None and not whole:
                a = self.by_place(first, depth)
            if a is None:
                continue
            b = self.look(rest, depth + 1)
            if whole and b is None:
                continue
            known = b is not None
            if not known:
                b = rest
            wide = a and a[-1] in "。！？：）"
            return a + ("\n" if s[i] == "\n" else "" if wide and known else " ") + b
        if whole:
            return head
        d = s.find(" · ")
        if d >= 0:
            l, r = s[:d], s[d + 3:]
            a, b = self.look(l, depth + 1), self.look(r, depth + 1)
            if a is None and b is None:
                return None
            return (a or l) + " · " + (b or r)
        for sep in (", ", ": "):               # a list or a pair whose every part is known
            if sep in s:
                ps = [self.look(p, depth + 1) for p in s.split(sep)]
                if all(p is not None for p in ps):
                    return sep.join(ps)
        for i in range(1, len(s) - 1):          # the first sentence is not known, a later one may be
            if (s[i] == " " and s[i - 1] in ".!?") or s[i] == "\n":
                b = self.look(s[i + 1:], depth + 1)
                return None if b is None else s[:i + 1] + b
        return None

    def t(self, s):
        """the text in the chosen language; one that has no translation stays as it is"""
        if self.cur == 0 or not s:
            return s
        if s not in self.cache:
            if len(self.cache) > 3000:
                self.cache = {}
            o = self.look(s, 0)
            self.cache[s] = s if o is None else o
        return self.cache[s]

    def f(self, s, *a):
        out = self.t(s)
        for i, v in enumerate(a):
            out = out.replace("{%d}" % i, str(v))
        return out

    def notice(self):
        return "" if self.cur == 0 or self.checked else self.t("Machine translation. Found a mistake? Tell us on GitHub.")


# ------------------------------------------------------------------ settings.ini

class SettingsIni:
    """KEY=value lines (the F2 menu's file). A change rewrites only its own line; every other line stays as it was."""

    def __init__(self, root):
        fob = os.path.join(root, "settings-fob.ini")
        self.path = fob if os.path.isfile(fob) else os.path.join(root, "settings.ini")

    def lines(self):
        try:
            with open(self.path, encoding="utf-8-sig") as f:
                return f.read().splitlines()
        except OSError:
            return []

    def save(self, lines):
        try:
            tmp = self.path + ".tmp"
            with open(tmp, "w", encoding="utf-8", newline="\n") as f:
                f.write("".join(line + "\n" for line in lines))
            os.replace(tmp, self.path)
            return True
        except OSError:
            return False

    def get(self, key):
        for line in self.lines():
            t = line.strip()
            if t.startswith(key + "="):
                return t[len(key) + 1:].strip().strip('"')
        return None

    def set(self, key, value):
        lines, done = self.lines(), False
        for i, line in enumerate(lines):
            if line.lstrip().startswith(key + "="):
                lines[i], done = key + "=" + value, True
        if not done:
            lines.append(key + "=" + value)
        return self.save(lines)

    def remove(self, keys):
        """Reset to defaults: the keys' lines go, so the game's (and tools/play.sh's) defaults apply again"""
        lines = self.lines()
        keep = [l for l in lines if not ("=" in l.lstrip() and l.lstrip().split("=", 1)[0].rstrip() in keys and l.lstrip().index("=") > 0)]
        return len(keep) == len(lines) or self.save(keep)


# ------------------------------------------------------------------ the pages, from the F2 menu's table (LauncherSettings.cs)

# vk_overlay.cpp kLang: the setting's name (PS3_VOICE_LANG / PS3_TEXT_LANG), PS3_LANG's code, the menu's word
LANGS = [("english", "en", "English"), ("british", "en-gb", "UK English"), ("french", "fr", "French"),
         ("german", "de", "German"), ("italian", "it", "Italian"), ("spanish", "es-es", "Spanish (Spain)"),
         ("latino", "es-419", "Latin-American Spanish"), ("portuguese", "pt-pt", "Portuguese (Portugal)"),
         ("brazilian", "pt-br", "Brazilian Portuguese"), ("dutch", "nl", "Dutch"), ("polish", "pl", "Polish"),
         ("russian", "ru", "Russian"), ("turkish", "tr", "Turkish"), ("finnish", "fi", "Finnish"),
         ("swedish", "sv", "Swedish"), ("danish", "da", "Danish"), ("norwegian", "no", "Norwegian"),
         ("japanese", "ja", "Japanese"), ("korean", "ko", "Korean"), ("chinese", "zh-t", "Chinese (traditional)"),
         ("chinese_s", "zh-s", "Chinese (simplified)")]
# names some settings also take (the engine reads them; the menu writes the numbers)
ALIAS = {
    "PS3RECOMP_DETAIL_DISTANCE": {"low": "0.70", "normal": "1.00", "high": "1.50", "ultra": "2.50"},
    "PS3RECOMP_RENDER_SCALE": {"720p": "1", "native": "1", "1080p": "1.5", "1440p": "2", "4k": "3", "2160p": "3"},
    "PS3RECOMP_UPSCALE_MODE": {"native": "100", "dlaa": "100", "off": "quality", "0": "quality"},
    "PS3RECOMP_UPSCALER": {"fsr": "fsr1", "fsr2": "fsr3", "0": "auto", "1": "fsr1", "2": "fsr3", "3": "dlss", "4": "xess"},
    "PS3RECOMP_AA": {"3": "smaat", "2": "smaa", "1": "fxaa", "0": "off", "": "off"},
    "PS3RECOMP_MSAA": {"0": "off", "": "off", "2x": "2", "4x": "4"},
    "PS3RECOMP_DOF": {"gameplay": "play", "2": "play"},
    "PS3_OVERLAY_THEME": {"1": "infamous", "red": "infamous", "0": "hero"},
    "PS3_MOUSE_MODE": {"1": "direct", "0": "stick"},
}
# a row that is greyed while another is off (F2's .off()): the row, the other row's setting, the value that turns it off
DIM_RULES = [("upmode", "PS3RECOMP_UPSCALER", "off"), ("rumbleS", "PS3_RUMBLE", "0"), ("aim", "PS3_MOUSE_MODE", "stick")]


class SRow:
    def __init__(self, r):
        self.key, self.page, self.label = r.get("key"), r.get("page"), r.get("label") or ""
        self.kind, self.hint, self.dynamic = r.get("kind"), r.get("hint") or "", r.get("dynamic")
        self.game_only, self.preset = bool(r.get("game_only")), bool(r.get("preset"))
        ini = r.get("ini")
        self.ini = [ini] if isinstance(ini, str) else [str(x) for x in ini] if isinstance(ini, list) else []
        self.choices = [(c.get("label"), {k: ("" if v is None else str(v)) for k, v in (c.get("writes") or {}).items()})
                        for c in r.get("choices") or []]
        self.on, self.off, self.writes = (r.get(k) or {} for k in ("on", "off", "writes"))
        d = r.get("default")
        self.default = {self.ini[0]: d} if isinstance(d, str) and self.ini else dict(d) if isinstance(d, dict) else {}
        self.min, self.max = float(r.get("min", 0) or 0), float(r.get("max", 100) if r.get("max") is not None else 100)
        self.step, self.scale = float(r.get("step", 1) or 1), float(r.get("scale", 1) or 1)
        self.format = r.get("format") or "%d"


class LRow:
    """one settings row: its label and one-line help (the F2 menu's words), the pill's text, and what a click does"""
    def __init__(self, label="", help_=""):
        self.label, self.help = label, help_
        self.value = lambda: ""
        self.step = self.click = self.dim = self.help_now = None
        self.keys, self.heading, self.info, self.game_only = [], False, False, False


class Settings:
    def __init__(self, root, ini, lang, say, repair, pick_lang):
        self.root, self.ini, self.lang, self.say, self.repair, self.pick_lang = root, ini, lang, say, repair, pick_lang
        self.rows, self.pages, self.preset = {}, [], None
        try:
            with open(os.path.join(root, "tools", "setup_exe", "settings_table.json"), encoding="utf-8") as f:
                t = json.load(f)
        except (OSError, ValueError):
            t = {}
        for r in t.get("rows", []):
            if "kind" in r and r.get("key") not in self.rows:     # (no kind: a second place for a row, its "also_on")
                self.rows[r["key"]] = SRow(r)
        p = t.get("preset")
        if isinstance(p, dict) and p.get("levels"):
            self.preset = {"ini": p.get("ini", "PS3_QUALITY_PRESET"), "custom": p.get("custom", "custom"),
                           "levels": list(p["levels"]), "rows": p.get("rows") or {}}
        for pg in t.get("pages", []):
            rows = []
            if pg.get("game_only"):
                r = LRow("In the game's own menu", "These need the running game: press F2 there.")
                r.info, r.value = True, lambda: "IN GAME (F2)"
                rows.append(r)
            else:
                for sec in pg.get("sections", []):
                    built = [b for b in (self.build(self.rows[k]) for k in sec.get("rows", []) if k in self.rows) if b]
                    if built and sec.get("heading"):
                        h = LRow(sec["heading"])
                        h.heading = True
                        rows.append(h)
                    rows += built
            self.pages.append((pg.get("name", ""), bool(pg.get("game_only")), rows))

    # the value the game uses for a key: the file's line, else the table's default for it
    def cur(self, r, key):
        v = self.ini.get(key)
        if not v and key == "PS3RECOMP_UPSCALER":     # a file of 1.3 or before: no Upscaler line
            m = (self.ini.get("PS3RECOMP_UPSCALE_MODE") or "").strip().lower()
            if m not in ("", "off", "0"):
                return "auto"
        if v is None:
            v = r.default.get(key) if r else None
        if v is None:
            v = self.toml(key)
        return v

    def toml(self, key):
        """input.toml's [mouse] lines: what the game uses when settings.ini has no PS3_MOUSE_* line (cellPad.c)"""
        tk = {"PS3_MOUSE_SENS": "sensitivity", "PS3_MOUSE_AIM_SENS": "aim_sensitivity", "PS3_MOUSE_INVERT_Y": "invert_y",
              "PS3_MOUSE_MODE": "mouse_mode"}.get(key)
        if not tk:
            return None
        try:
            with open(os.path.join(self.root, "input.toml"), encoding="utf-8") as f:
                in_mouse = False
                for line in f:
                    t = line.split("#", 1)[0].strip()
                    if t.startswith("["):
                        in_mouse = t == "[mouse]"
                    elif in_mouse and "=" in t and t.split("=", 1)[0].strip() == tk:
                        v = t.split("=", 1)[1].strip().strip('"').lower()
                        return {"true": "1", "false": "0"}.get(v, v)
        except OSError:
            pass
        return None

    @staticmethod
    def norm(key, v):
        if v is None:
            return ""
        t = v.strip()
        return ALIAS.get(key, {}).get(t.lower(), t)

    def same(self, key, a, b):
        a, b = self.norm(key, a), self.norm(key, b)
        try:
            return abs(float(a) - float(b)) < 1e-6
        except ValueError:
            return a.lower() == b.lower()

    def matches(self, r, writes):
        return bool(writes) and all(k == "label" or self.same(k, self.cur(r, k), v) for k, v in writes.items())

    def write(self, writes):
        for k, v in writes.items():
            if k != "label":
                self.ini.set(k, "" if v is None else str(v))

    def by_hand(self, sr):
        """a quality row changed by hand: the preset says Custom (F2's rule)"""
        if sr.preset and self.preset:
            self.ini.set(self.preset["ini"], self.preset["custom"])

    def row_for(self, key):
        return next((s for s in self.rows.values() if key in s.ini), None)

    def build(self, sr):
        if sr.kind in ("info", "list"):          # the About lines, the game's own lists
            return None
        r = LRow(sr.label or ("What's new" if sr.key == "notes" else sr.key), sr.hint)
        r.keys = list(sr.ini)
        if sr.game_only or (sr.kind == "action" and not self.action(sr, r)):
            r.game_only, r.value, r.keys = True, (lambda: "IN GAME (F2)"), []
            r.help = sr.hint + " (Only while the game runs: F2 there.)"
            return r
        if sr.kind == "action":
            return r
        if sr.ini == [KEY]:
            r.help_now = lambda: self.lang.t(sr.hint) + ("\n" + self.lang.notice() if self.lang.notice() else "")
            r.value = lambda: NATIVE[self.lang.cur]
            r.step = lambda d: self.pick_lang((self.lang.cur + d) % len(CODES))
            return r
        if self.preset and sr.ini == [self.preset["ini"]]:
            return self.preset_row(sr, r)
        if sr.dynamic is not None:
            self.dynamic_choices(sr)
        if sr.kind == "choice":
            def value():
                i = self.choice_index(sr)
                if i >= 0:
                    return sr.choices[i][0]
                v = self.cur(sr, sr.ini[0]) if sr.ini else None
                return (v or "?") + " (custom)"

            def step(d):
                n = len(sr.choices)
                if not n:
                    return
                i = self.choice_index(sr)
                i = 0 if i < 0 else (i + d) % n
                self.write(sr.choices[i][1])
                # as F2: another language or voice also turns the game's own "Always play English audio" off
                if sr.ini and sr.ini[0] in ("PS3_LANG", "PS3_VOICE_LANG"):
                    self.ini.set("PS3_ENGLISH_AUDIO_OFF", "1")
                self.by_hand(sr)
            r.value, r.step = value, step
        elif sr.kind == "toggle":
            r.value = lambda: "On" if self.toggle_on(sr) else "Off"
            r.step = lambda d: (self.write(sr.off if self.toggle_on(sr) else sr.on), self.by_hand(sr))
        elif sr.kind == "slider":
            r.value = lambda: self.slider_text(sr, self.slider_now(sr))

            def step(d):
                x = slider_next(self.slider_now(sr), d, int(sr.min), int(sr.max), max(1, int(sr.step)))
                v = x * sr.scale
                self.ini.set(sr.ini[0], str(int(round(v))) if sr.format == "%d" else "%.2f" % v)
                self.by_hand(sr)
            r.step = step
        else:
            return None
        for row, key, off in DIM_RULES:
            if row == sr.key:
                r.dim = (lambda key=key, off=off: self.same(key, self.cur(self.row_for(key), key) if self.row_for(key)
                                                            else self.ini.get(key), off))
        return r

    def choice_index(self, sr):
        return next((i for i, c in enumerate(sr.choices) if self.matches(sr, c[1])), -1)

    def toggle_on(self, sr):
        if not sr.ini:
            return False
        k = sr.ini[0]
        v = self.cur(sr, k)
        if not v:
            return False
        off = sr.off.get(k)
        if off is not None and self.same(k, v, str(off)):
            return False
        return v != "0" and v.lower() != "off"

    def slider_now(self, sr):
        try:
            v = float(self.norm(sr.ini[0], self.cur(sr, sr.ini[0])))
        except ValueError:
            v = sr.min * sr.scale
        return max(int(sr.min), min(int(sr.max), int(round(v / sr.scale))))

    @staticmethod
    def slider_text(sr, x):
        if sr.min < 0:
            return "Off" if x == 0 else ("+" if x > 0 else "") + str(x)     # the tone sliders
        if x == 0 and sr.key == "sharpen":
            return "Off"
        return "%d%%" % x

    def action(self, sr, r):
        """what a launcher can do for an action row; False = only in the game"""
        if sr.writes:
            r.value, r.keys = (lambda: "RESET"), list(sr.writes)

            def click():
                self.write(sr.writes)
                self.say(self.lang.f("{0}: done. The game uses it when it starts.", self.lang.t(sr.label)))
            r.click = click
            return True
        if sr.key == "folder":
            r.value = lambda: "OPEN"
            r.click = self.open_mods
            return True
        if sr.key == "scan":
            r.value = lambda: "AT START"
            r.click = lambda: self.say("The game reads the mods folder each time it starts: nothing to do here.")
            return True
        if sr.key == "check":
            r.value, r.click = (lambda: "OPEN SETUP"), self.repair
            return True
        return False

    def open_mods(self):
        d = os.path.join(self.root, "mods")
        try:
            os.makedirs(d, exist_ok=True)
            subprocess.Popen(["xdg-open", d], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                             stderr=subprocess.DEVNULL, start_new_session=True)
            self.say("Mods: put them in this folder; turn them on and off in the game with F2 > Mods.")
        except OSError as e:
            self.say("Could not open the mods folder: " + str(e))

    # Quality preset: Low / Medium / High / Ultra set the [P] rows; Custom as soon as one of them differs (or the player
    # changed one by hand: PS3_QUALITY_PRESET=custom). Nothing saved: the level the rows match, else Custom.
    def preset_row(self, sr, r):
        ps = self.preset
        r.keys = [ps["ini"]]

        def level():
            saved = self.ini.get(ps["ini"])
            if saved is not None:
                i = next((i for i, l in enumerate(ps["levels"]) if l.lower() == saved.lower()), -1)
                return i if i >= 0 and self.preset_matches(ps["levels"][i]) else -1
            return next((i for i, l in enumerate(ps["levels"]) if self.preset_matches(l)), -1)

        def value():
            i = level()
            return sr.choices[i][0] if 0 <= i < len(sr.choices) else "Custom"

        def help_now():
            i = level()
            lv = ps["levels"][i] if i >= 0 else ps["levels"][min(2, len(ps["levels"]) - 1)]
            parts = []
            for key, by_level in ps["rows"].items():
                w = by_level.get(lv) or {}
                if key in self.rows and "label" in w:
                    parts.append(self.lang.t(self.rows[key].label) + " " + self.lang.t(w["label"]))
            return self.lang.t(sr.hint) + "\n" + self.lang.f("Now: {0}." if i >= 0 else "High sets: {0}.", ", ".join(parts))

        def step(d):
            n, i = len(ps["levels"]), level()
            i = (0 if d > 0 else n - 1) if i < 0 else (i + d) % n
            lv = ps["levels"][i]
            for by_level in ps["rows"].values():
                if lv in by_level:
                    self.write(by_level[lv])
            self.ini.set(ps["ini"], lv)
        r.value, r.help_now, r.step = value, help_now, step
        return r

    def preset_matches(self, lv):
        for key, by_level in self.preset["rows"].items():
            if key in self.rows and lv in by_level and not self.matches(self.rows[key], by_level[lv]):
                return False
        return True

    def dynamic_choices(self, sr):
        """the lists F2 makes at run time: this copy's languages (USRDIR/cache_fob/psarc: <name>(fob)_text.psarc, the
        dubs' <name>(fob).psarc beside it) and the texture packs (the game's texpacks folder)"""
        key = sr.ini[0] if sr.ini else ""
        sr.choices = []
        add = lambda label, value: sr.choices.append((label, {key: value}))
        if key == "PS3_MODS":
            add("Off", "")
            exe_dir = os.path.join(self.root, "work", "port", "build")
            for c in (os.path.join(exe_dir, "texpacks"), os.path.join(self.root, "work", "texpacks")):
                if os.path.isdir(c):
                    for n in sorted(os.listdir(c)):
                        if os.path.isdir(os.path.join(c, n)) and not n.startswith((".", "_")):
                            add(n, n)
                    break
            return
        text, voice = [], []
        disc = os.path.join(self.root, "game", "disc")
        if os.path.isdir(os.path.join(disc, "PS3_GAME")):
            disc = os.path.join(disc, "PS3_GAME")
        d = os.path.join(disc, "USRDIR", "cache_fob", "psarc")
        try:
            for f in sorted(os.listdir(d)):
                if f.endswith("_text.psarc"):
                    n = f[:-len("_text.psarc")]
                    plain = n[:n.index("(")] if n.find("(") > 0 else n
                    if plain.lower() not in (x.lower() for x in text):
                        text.append(plain)
                    if os.path.isfile(os.path.join(d, n + ".psarc")) and plain.lower() not in (x.lower() for x in voice):
                        voice.append(plain)
        except OSError:
            pass
        has = lambda l, s: s.lower() in (x.lower() for x in l)
        if key == "PS3_LANG":
            add("Automatic", "auto")
            for name, code, word in LANGS:
                if not text or has(text, name):
                    add(word, code)
            return
        have = voice if key == "PS3_VOICE_LANG" else text
        add("As game", "same")
        known = []
        for name, code, word in LANGS:
            if has(have, name):
                add(word, name)
                known.append(name)
        for h in have:
            if not has(known, h):
                add(h, h)


def slider_next(cur, d, lo, hi, step):
    import math
    x = (math.floor((cur - lo) / step) * step + lo + step) if d > 0 else (math.ceil((cur - lo) / step) * step + lo - step)
    return max(lo, min(hi, x))


# ------------------------------------------------------------------ drawing: SVG outlines (Tk 9) or Tk's fonts

class Painter:
    def __init__(self, tk, root, canvas, s, lang):
        self.tk, self.root, self.c, self.s, self.lang = tk, root, canvas, s, lang
        self.svg = tk.TkVersion >= 9
        self.images, self.tkfonts = {}, {}
        fonts = os.path.join(ROOT, "assets", "fonts")
        if self.svg:
            self.latin = {n: Font(os.path.join(fonts, "NotoSans", "NotoSans-%s.ttf" % n)) for n in ("Regular", "SemiBold", "Bold")}
            self.cjk_fonts, self.names = {}, {}
            for n in ("Regular", "SemiBold", "Bold"):
                try:
                    self.names[n] = Font(os.path.join(fonts, "NotoSansCJK", "names-%s.ttf" % n))
                except OSError:
                    pass

    def chain(self, face):
        out = [self.latin[face]]
        if self.lang.cjk:
            key = (self.lang.code, face)
            if key not in self.cjk_fonts:
                try:
                    self.cjk_fonts[key] = Font(os.path.join(ROOT, "assets", "fonts", "NotoSansCJK", "%s-%s.ttf" % (self.lang.code, face)))
                except OSError:
                    self.cjk_fonts[key] = None
            if self.cjk_fonts[key]:
                out.append(self.cjk_fonts[key])
        if face in self.names:
            out.append(self.names[face])
        return out

    def pick(self, ch, chain):
        for f in chain:
            if ord(ch) in f.map:
                return f
        return chain[0]

    def tkfont(self, size, face):
        key = (size, face)
        if key not in self.tkfonts:
            import tkinter.font as tkf
            fams = set(tkf.families(self.root))
            fam = next((f for f in ("Noto Sans", "Segoe UI", "DejaVu Sans") if f in fams), "TkDefaultFont")
            self.tkfonts[key] = tkf.Font(self.root, family=fam, size=-max(1, int(round(size * self.s))),
                                         weight="normal" if face == "Regular" else "bold")
        return self.tkfonts[key]

    def measure(self, text, size, face="Regular"):
        """the text's width, in design pixels"""
        if not self.svg:
            return self.tkfont(size, face).measure(text) / self.s
        chain = self.chain(face)
        w = 0.0
        for ch in text:
            f = self.pick(ch, chain)
            w += f.glyph(ch)[1] * size / f.em
        return w

    def text(self, x, y, text, size, color, face="Regular", anchor="nw", width=None):
        if width and self.measure(text, size, face) > width:
            while text and self.measure(text + "…", size, face) > width:
                text = text[:-1]
            text = text.rstrip() + "…"
        if not text:
            return
        s = self.s
        if not self.svg:
            return self.c.create_text(x * s, y * s, text=text, fill=color, font=self.tkfont(size, face), anchor=anchor)
        key = ("t", text, size, color, face, self.lang.code)
        img = self.images.get(key)
        if img is None:
            if len(self.images) > 2500:
                self.images = {}
            img = self.images[key] = self.tk.PhotoImage(master=self.root, format="svg", data=self.svg_text(text, size * s, color, face))
        return self.c.create_image(x * s, y * s, image=img, anchor=anchor)

    def svg_text(self, text, size, color, face):
        chain = self.chain(face)
        used = [self.pick(ch, chain) for ch in text]
        base = max(f.asc * size / f.em for f in set(used))
        h = max((f.asc - f.desc) * size / f.em for f in set(used))
        x, d = 1.0, []
        for ch, f in zip(text, used):
            k = size / f.em
            cmds, adv = f.glyph(ch)
            for op, p in cmds:
                d.append(op + " ".join("%.2f" % (x + v * k if i % 2 == 0 else base - v * k) for i, v in enumerate(p)))
            x += adv * k
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d"><path fill="%s" d="%s"/></svg>'
                % (int(x + 2), int(h + 1), color, "".join(d) or "M0 0Z"))

    def shape(self, x, y, w, h, svg_body, fallback):
        """an SVG shape (smooth edges) at x, y, w x h design pixels; fallback() draws it with the canvas"""
        s = self.s
        if not self.svg:
            return fallback()
        pw, ph = max(1, int(round(w * s))), max(1, int(round(h * s)))
        key = ("s", pw, ph, svg_body)
        img = self.images.get(key)
        if img is None:
            body = svg_body.replace("$W", "%.2f" % pw).replace("$H", "%.2f" % ph).replace("$S", "%.3f" % s)
            img = self.images[key] = self.tk.PhotoImage(
                master=self.root, format="svg",
                data='<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d">%s</svg>' % (pw, ph, body))
        return self.c.create_image(int(round(x * s)), int(round(y * s)), image=img, anchor="nw")

    def rect(self, x, y, w, h, fill):
        s = self.s
        return self.c.create_rectangle(x * s, y * s, (x + w) * s, (y + h) * s, fill=fill, width=0)

    def rrect(self, x, y, w, h, r, fill, outline=None):
        def fb():
            s, rr = self.s, r * self.s
            x0, y0, x1, y1 = x * s, y * s, (x + w) * s, (y + h) * s
            pts = [x0 + rr, y0, x1 - rr, y0, x1, y0, x1, y0 + rr, x1, y1 - rr, x1, y1, x1 - rr, y1, x0 + rr, y1,
                   x0, y1, x0, y1 - rr, x0, y0 + rr, x0, y0]
            return self.c.create_polygon(pts, smooth=True, fill=fill, outline=outline or "", width=1 if outline else 0)
        o = 0.5 if outline else 0
        body = ('<rect x="%s" y="%s" width="%s" height="%s" rx="%.2f" fill="%s"%s/>'
                % ("%.2f" % o, "%.2f" % o, "%.2f" % max(1, w * self.s - 2 * o), "%.2f" % max(1, h * self.s - 2 * o),
                   r * self.s, fill, ' stroke="%s" stroke-width="1"' % outline if outline else ""))
        return self.shape(x, y, w, h, body, fb)

    def triangle(self, pts, fill):
        xs, ys = pts[0::2], pts[1::2]
        x0, y0 = min(xs) - 1, min(ys) - 1
        w, h = max(xs) - x0 + 1, max(ys) - y0 + 1
        s = self.s
        body = '<polygon fill="%s" points="%s"/>' % (fill, " ".join("%.2f" % ((v - (x0 if i % 2 == 0 else y0)) * s)
                                                                    for i, v in enumerate(pts)))
        return self.shape(x0, y0, w, h, body, lambda: self.c.create_polygon([v * s for v in pts], fill=fill, outline=""))

    def globe(self, x, y, color):
        """the language button's globe, 14 x 14 design pixels"""
        s = self.s
        body = ('<g fill="none" stroke="%s" stroke-width="%.2f"><circle cx="%.2f" cy="%.2f" r="%.2f"/>'
                '<ellipse cx="%.2f" cy="%.2f" rx="%.2f" ry="%.2f"/><path d="M%.2f %.2fH%.2f"/></g>'
                % (color, 1.2 * s, 7 * s, 7 * s, 6 * s, 7 * s, 7 * s, 2.6 * s, 6 * s, 1 * s, 7 * s, 13 * s))

        def fb():
            self.c.create_oval((x + 1) * s, (y + 1) * s, (x + 13) * s, (y + 13) * s, outline=color)
            self.c.create_oval((x + 4.4) * s, (y + 1) * s, (x + 9.6) * s, (y + 13) * s, outline=color)
            return self.c.create_line((x + 1) * s, (y + 7) * s, (x + 13) * s, (y + 7) * s, fill=color)
        return self.shape(x, y, 14, 14, body, fb)

    def wrap(self, text, size, room, face="Regular"):
        """lines of at most room design pixels (words; Chinese and Japanese between any two characters, but never a
        line that begins with a closing mark; Korean has spaces between its words)"""
        out = []
        cjk = "\u3000-\u9fff\uff00-\uffef"
        for para in text.split("\n"):
            tokens = []
            for tok in re.findall(r"[%s]|[^\s%s]+|\s+" % (cjk, cjk), para):
                if tokens and tok in "、。，．！？）」』】：；ー…・" and not tokens[-1].isspace():
                    tokens[-1] += tok
                else:
                    tokens.append(tok)
            row = ""
            for tok in tokens:
                if not row and tok.isspace():
                    continue
                if row and self.measure((row + tok).rstrip(), size, face) > room:
                    out.append(row.rstrip())
                    row = "" if tok.isspace() else tok
                else:
                    row += tok
                while row and self.measure(row, size, face) > room:   # a long word (a path): cut where the row ends
                    n = len(row)
                    while n > 1 and self.measure(row[:n], size, face) > room:
                        n -= 1
                    out.append(row[:n])
                    row = row[n:]
            out.append(row.rstrip())
        return out


# ------------------------------------------------------------------ the window

class Launcher:
    def __init__(self, page=0):
        import tkinter as tk
        self.tk = tk
        self.ini = SettingsIni(ROOT)
        self.lang = Lang(ROOT)
        self.lang.start(self.ini)
        r = self.root = tk.Tk(className="festival-of-blood-launcher")
        r.title("inFAMOUS: Festival of Blood")
        sw, sh = r.winfo_screenwidth(), r.winfo_screenheight()
        s = max(1.0, min(3.0, r.winfo_fpixels("1i") / 96))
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
        self.settings = Settings(ROOT, self.ini, self.lang, self.say, self.repair, self.pick_lang)
        self.pages = self.settings.pages or [("Display", False, [])]
        self.page = page if 0 <= page < len(self.pages) else 0
        self.hover_row = self.key_row = self.press_row = self.hover_tab = self.hover_lang_item = -1
        self.hover = None        # "play", "link", "reset", "lang", "prev"
        self.press = None
        self.lang_open = False
        self.status, self.status_until, self.reset_armed = None, 0.0, 0.0
        self.starting, self.play_proc, self.start_at, self.games_before, self.bar_t = False, None, 0.0, set(), 0.0
        self.tab_r, self.prev_r, self.link_r, self.reset_r, self.lang_r, self.lang_items = [], {}, None, None, None, []
        self.make_tabs()
        c = self.c
        c.bind("<Motion>", self.motion)
        c.bind("<Leave>", lambda e: self.motion(None))
        c.bind("<ButtonPress-1>", lambda e: self.down(e, 1))
        c.bind("<ButtonRelease-1>", lambda e: self.up(e, 1))
        c.bind("<ButtonPress-3>", lambda e: self.down(e, -1))
        c.bind("<ButtonRelease-3>", lambda e: self.up(e, -1))
        c.bind("<MouseWheel>", lambda e: self.wheel(e, 1 if e.delta > 0 else -1))
        c.bind("<Button-4>", lambda e: self.wheel(e, 1))
        c.bind("<Button-5>", lambda e: self.wheel(e, -1))
        r.bind("<Key>", self.key)
        r.protocol("WM_DELETE_WINDOW", r.destroy)
        self.draw()
        r.after(500, self.tick)

    # ---------------------------------------------------------- state
    @property
    def rows(self):
        return self.pages[self.page][2]

    def t(self, s):
        return self.lang.t(s)

    def say(self, text, seconds=5):
        self.status = self.t(text)
        self.status_until = time.time() + seconds if seconds > 0 else 0
        self.draw()

    def pick_lang(self, i):
        self.lang.select(i)
        self.ini.set(KEY, self.lang.code)
        self.lang_open = False
        self.make_tabs()
        if not self.starting:
            self.status = None
        self.draw()

    def make_tabs(self):
        """the tabs in rows across the page, each row filled out to the page's width"""
        room = RX1 - RX0 + 6
        rows, cur, used = [], [], 0.0
        for i, (name, _, _) in enumerate(self.pages):
            w = self.p.measure(self.t(name), 13, "SemiBold") + 26
            if cur and used + w > room:
                rows.append(cur)
                cur, used = [], 0.0
            cur.append([i, w])
            used += w
        if cur:
            rows.append(cur)
        self.tab_r = [None] * len(self.pages)
        for n, items in enumerate(rows):
            extra = (room - sum(w for _, w in items)) / len(items)
            if n == len(rows) - 1 and len(rows) > 1:
                extra = min(extra, 40)
            x = RX0 - 6
            for i, w in items:
                self.tab_r[i] = (x, TAB_TOP + n * (TAB_H + TAB_GAP), w + extra, TAB_H)
                x += w + extra
        self.row_top = TAB_TOP + len(rows) * (TAB_H + TAB_GAP) + 8

    def live(self, i):
        rs = self.rows
        return 0 <= i < len(rs) and not rs[i].heading and not rs[i].info and not rs[i].game_only

    # ---------------------------------------------------------- drawing
    def draw(self):
        c, p, t = self.c, self.p, self.t
        c.delete("all")
        # the sidebar
        p.rect(0, 0, LW, H, SIDE)
        p.text(30, 34, "Festival of Blood", 28, TEXT, "Bold")
        p.text(31, 80, t("PC port"), 15, DIM)
        lt = t("Repair / update")
        lw = p.measure(lt, 13.5)
        self.link_r = (26, 110, lw + 8, 26)
        p.text(30, 114, lt, 13.5, LINKHI if self.hover == "link" else LINK)
        if self.hover == "link":
            p.rect(30, 132, lw, 1, LINKHI)
        hi = self.hover_row if self.hover_row >= 0 else self.key_row
        rs = self.rows
        if 0 <= hi < len(rs):
            t1 = rs[hi].help_now() if rs[hi].help_now else t(rs[hi].help)
        else:
            t1 = t(INTRO)
        t2 = self.status or t(IDLE)
        l1, l2 = p.wrap(t1, 14, 280), p.wrap(t2, 14, 280)
        step = 14 * 1.45
        y2 = PLAY_R[1] - 24 - (18 if self.starting else 0) - step * len(l2)
        y1 = y2 - 16 - step * len(l1)
        for i, line in enumerate(l1):
            p.text(30, y1 + i * step, line, 14, TEXT)
        for i, line in enumerate(l2):
            p.text(30, y2 + i * step, line, 14, DIM)
        if self.starting:      # a bar that runs while the game starts
            by = y2 + step * len(l2) + 10
            p.rrect(30, by, 280, 8, 4, CARD)
            k = (time.time() - self.start_at) % 1.6 / 1.6
            x0, x1 = max(30, 30 + 280 * (k * 1.4 - 0.4)), min(310, 30 + 280 * k * 1.4)
            if x1 - x0 > 8:
                p.rrect(x0, by, x1 - x0, 8, 4, RED)
        x, y, w, h = PLAY_R
        fill = OFF if self.starting else REDDOWN if self.press == "play" else REDHOT if self.hover == "play" else RED
        p.rrect(x, y, w, h, 6, fill)
        p.text(x + w / 2, y + h / 2, t("Starting..." if self.starting else "Play"), 18, WHITE, "SemiBold", "center")
        p.rect(LW - 1, 0, 1, H, LINE)
        # the page
        p.text(RX0 - 1, 40, t("Your settings"), 26, TEXT, "Bold", width=RX1 - RX0 - 150)
        for i, (name, _, _) in enumerate(self.pages):
            tx, ty, tw, th = self.tab_r[i]
            on, hov = i == self.page, i == self.hover_tab and i != self.page
            if on or hov:
                p.rrect(tx, ty, tw, th, 6, CARDHI if on else CARD)
            p.text(tx + tw / 2, ty + th / 2, t(name), 13, TEXT if on or hov else DIM, "SemiBold", "center", width=tw - 6)
        self.prev_r = {}
        for i in range(min(len(rs), MAX_ROWS)):
            self.draw_row(i, i == hi)
        self.draw_footer()
        self.draw_lang_button()
        if self.lang_open:
            self.draw_lang_menu()

    def draw_row(self, i, hi):
        p, t, r = self.p, self.t, self.rows[i]
        y = self.row_top + i * ROW_H
        mid = y + ROW_H / 2 - 1
        if r.heading:      # "Advanced": a sub-heading over a rule
            ht = t(r.label).upper()
            hw = p.measure(ht, 13, "SemiBold")
            p.text(RX0, y + ROW_H - 4, ht, 13, DIM, "SemiBold", "sw")
            p.rect(RX0 + hw + 10, y + ROW_H - 11, RX1 - RX0 - hw - 10, 1, LINE)
            return
        dim = r.game_only or (r.dim is not None and r.dim())
        if hi:
            p.rrect(RX0 - 6, y + 1, RX1 - RX0 + 12, ROW_H - 2, 5, CARD)
        val = t(r.value())
        vw = p.measure(val, 13, "SemiBold")
        pw, ph = vw + 18, 20
        px, py = RX1 - 14 - pw, mid - ph / 2 + 1
        p.text(RX0, mid, t(r.label), 13.5, DIM if dim else TEXT, anchor="w", width=px - 28 - RX0)
        live = hi and not r.info and not dim
        p.rrect(px, py, pw, ph, 5, REDDOWN if self.press_row == i else RED if live else CARDHI if hi else CARD)
        p.text(px + 9, py + ph / 2, val, 13, WHITE if live else DIM if dim else TEXT, "SemiBold", "w")
        if hi and r.step is not None and self.live(i):
            p.triangle([px - 6, mid - 4, px - 6, mid + 6, px - 12, mid + 1], TEXT if self.hover == "prev" else DIM)
            p.triangle([RX1 - 8, mid - 4, RX1 - 8, mid + 6, RX1 - 2, mid + 1],
                       TEXT if self.hover != "prev" and self.hover_row == i else DIM)
            self.prev_r[i] = (px - 18, y, 16, ROW_H)
        if not hi:
            p.rect(RX0, y + ROW_H - 1, RX1 - RX0, 1, ROWLINE)

    def draw_footer(self):
        p, t = self.p, self.t
        if self.pages[self.page][1]:
            self.reset_r = None
            return
        armed = self.reset_armed > time.time()
        rt = t("Click again to reset" if armed else "Reset page to defaults")
        # (one width for both texts: the second click lands where the first did)
        rw = max(p.measure(t("Click again to reset"), 12), p.measure(t("Reset page to defaults"), 12))
        self.reset_r = (RX1 - rw - 20, FOOT_Y - 2, rw + 20, 26)
        x, y, w, h = self.reset_r
        p.rrect(x, y, w, h, 6, RED if armed else CARDHI if self.hover == "reset" else CARD, None if armed else LINE)
        p.text(x + 10, y + h / 2, rt, 12, WHITE if armed else TEXT if self.hover == "reset" else DIM, anchor="w")
        p.text(RX0, y + h / 2, t("Click: next value   Right click: back   Wheel: both"), 12, DIM, anchor="w", width=x - RX0 - 12)

    def draw_lang_button(self):
        p = self.p
        name = NATIVE[self.lang.cur]
        w = 46 + p.measure(name, 13)
        self.lang_r = (RX1 - w, 8, w, 24)
        x, y, w, h = self.lang_r
        on = self.hover == "lang" or self.lang_open
        p.rrect(x, y, w, h, 6, CARDHI if on else BG, LINE)
        p.globe(x + 8, y + 5, TEXT if on else DIM)
        p.text(x + 27, y + h / 2, name, 13, TEXT, anchor="w")
        cx, cy = x + w - 12, y + h / 2
        p.c.create_line((cx - 3.5) * p.s, (cy - 1.5) * p.s, cx * p.s, (cy + 2) * p.s, (cx + 3.5) * p.s, (cy - 1.5) * p.s,
                        fill=TEXT if on else DIM, width=max(1, 1.3 * p.s))

    def draw_lang_menu(self):
        p = self.p
        w = max(p.measure(n, 13) for n in NATIVE) + 44
        x, y = RX1 - w, 36
        p.rrect(x, y, w, 8 + 24 * len(NATIVE), 6, CARD, LINE)
        self.lang_items = []
        for i, n in enumerate(NATIVE):
            iy = y + 4 + 24 * i
            self.lang_items.append((x, iy, w, 24))
            if i == self.hover_lang_item:
                p.rrect(x + 4, iy, w - 8, 24, 4, CARDHI)
            if i == self.lang.cur:
                p.rect(x + 10, iy + 8, 3, 8, RED)
            p.text(x + 22, iy + 12, n, 13, TEXT if i in (self.lang.cur, self.hover_lang_item) else DIM, anchor="w")

    # ---------------------------------------------------------- the mouse and the keys
    def at(self, e):
        return (e.x / self.s, e.y / self.s) if e is not None else (-1, -1)

    @staticmethod
    def inside(r, pt):
        return r is not None and r[0] <= pt[0] < r[0] + r[2] and r[1] <= pt[1] < r[1] + r[3]

    def row_at(self, pt):
        if pt[0] < RX0 - 8 or pt[0] > RX1 + 8 or pt[1] < self.row_top:
            return -1
        i = int((pt[1] - self.row_top) // ROW_H)
        return i if i < len(self.rows) and i < MAX_ROWS and not self.rows[i].heading else -1

    def motion(self, e):
        pt = self.at(e)
        old = (self.hover, self.hover_row, self.hover_tab, self.hover_lang_item)
        self.hover, self.hover_row, self.hover_tab, self.hover_lang_item = None, -1, -1, -1
        if self.lang_open:
            self.hover_lang_item = next((i for i, r in enumerate(self.lang_items) if self.inside(r, pt)), -1)
            if self.inside(self.lang_r, pt):
                self.hover = "lang"
        else:
            if self.inside(PLAY_R, pt):
                self.hover = "play"
            elif self.inside(self.link_r, pt):
                self.hover = "link"
            elif self.inside(self.reset_r, pt):
                self.hover = "reset"
            elif self.inside(self.lang_r, pt):
                self.hover = "lang"
            self.hover_tab = next((i for i, r in enumerate(self.tab_r) if self.inside(r, pt)), -1)
            self.hover_row = self.row_at(pt)
            if self.hover_row >= 0:
                self.key_row = -1
                if self.inside(self.prev_r.get(self.hover_row), pt):
                    self.hover = "prev"
        if (self.hover, self.hover_row, self.hover_tab, self.hover_lang_item) != old:
            self.draw()

    def down(self, e, d):
        self.motion(e)
        if d > 0 and self.hover == "play" and not self.starting:
            self.press = "play"
        elif self.hover_row >= 0 and self.live(self.hover_row):
            self.press_row = self.hover_row
        self.draw()

    def up(self, e, d):
        self.motion(e)
        pressed, self.press, row = self.press, None, self.press_row
        self.press_row = -1
        if self.lang_open:
            if self.hover_lang_item >= 0:
                self.pick_lang(self.hover_lang_item)
            else:
                self.lang_open = False
                self.draw()
            return
        if d > 0:
            if self.hover == "play" and pressed == "play":
                return self.play()
            if self.hover == "link":
                return self.repair()
            if self.hover == "reset":
                return self.reset()
            if self.hover == "lang":
                self.lang_open = True
                return self.draw()
            if self.hover_tab >= 0:
                return self.show_page(self.hover_tab)
        if self.hover_row >= 0 and self.hover_row == row:
            self.activate(row, -1 if d < 0 or self.hover == "prev" else 1)
            return
        self.draw()

    def wheel(self, e, d):
        pt = self.at(e)
        if self.lang_open:
            return
        if any(self.inside(r, pt) for r in self.tab_r):
            return self.show_page(self.page - d)
        row = self.row_at(pt)
        if self.live(row) and self.rows[row].step:
            self.rows[row].step(d)
            self.changed(row)

    def key(self, e):
        k, hi = e.keysym, (self.hover_row if self.hover_row >= 0 else self.key_row)
        shift = bool(e.state & 1)
        if k == "Escape":
            if self.lang_open:
                self.lang_open = False
                return self.draw()
            return self.root.destroy()
        if k in ("Up", "Down"):
            n, d = len(self.rows), (-1 if k == "Up" else 1)
            if not n:
                return
            j = (-1 if d > 0 else n) if hi < 0 else hi
            for _ in range(n):
                j = (j + d) % n
                if not self.rows[j].heading:
                    break
            self.key_row, self.hover_row = j, -1
            return self.draw()
        if k in ("Tab", "ISO_Left_Tab", "Next", "Prior"):
            return self.show_page(self.page + (-1 if k in ("Prior", "ISO_Left_Tab") or shift else 1))
        if k in ("Left", "Right") and hi >= 0:
            if self.live(hi) and self.rows[hi].step:
                self.rows[hi].step(-1 if k == "Left" else 1)
                self.changed(hi)
            return
        if k in ("space", "Return", "KP_Enter"):
            if hi >= 0:
                return self.activate(hi, 1)
            if k != "space":
                return self.play()
        if len(k) == 1 and "1" <= k <= "9" and int(k) <= len(self.pages):
            self.show_page(int(k) - 1)

    def show_page(self, n):
        n %= len(self.pages)
        if n == self.page:
            return
        self.page, self.hover_row, self.key_row, self.press_row, self.reset_armed = n, -1, -1, -1, 0.0
        self.draw()

    def activate(self, i, d):
        if not self.live(i):
            return self.draw()
        r = self.rows[i]
        if r.click:
            r.click()
            return self.draw()
        if r.step:
            r.step(d)
            self.changed(i)

    def changed(self, i):
        if i < len(self.rows):
            r = self.rows[i]
            self.say(self.lang.f("Saved: {0}. The game uses it when it starts.", self.t(r.label) + " " + self.t(r.value())), 4)

    def reset(self):
        """Reset to defaults: this page's lines out of settings.ini, after a second click within 4 s"""
        name = self.t(self.pages[self.page][0])
        if self.reset_armed < time.time():
            self.reset_armed = time.time() + 4
            return self.say(self.lang.f("Click again to put every setting on this page back to its default: {0}.", name), 4)
        self.reset_armed = 0.0
        keys = set(k for r in self.rows for k in r.keys)
        if self.ini.remove(keys):
            if KEY in keys:
                self.lang.start(self.ini)
                self.make_tabs()
            self.say(self.lang.f("{0}: every setting is back to its default.", name), 5)
        else:
            self.say("Could not write settings.ini (is it read-only?).", 6)

    # ---------------------------------------------------------- the actions
    @staticmethod
    def games():
        """the game's processes (their name: FestivalOfBlood)"""
        out = set()
        try:
            for pid in os.listdir("/proc"):
                if pid.isdigit():
                    try:
                        with open("/proc/%s/comm" % pid) as f:
                            if f.read().strip() == "FestivalOfBlood":
                                out.add(int(pid))
                    except OSError:
                        pass
        except OSError:
            pass
        return out

    def play(self):
        """as "Play Festival of Blood": bash tools/play.sh, in its own session (it outlives this window)"""
        if self.starting:
            return
        script = os.path.join(ROOT, "tools", "play.sh")
        if not os.path.isfile(script):
            return self.say("tools/play.sh is missing here: use Repair / update.", 0)
        self.games_before = self.games()
        if self.games_before:    # (tools/play.sh starts one copy at a time)
            return self.say("The game is already running.", 6)
        try:
            self.play_proc = subprocess.Popen(["bash", script], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                              stderr=subprocess.DEVNULL, start_new_session=True)
        except OSError as e:
            return self.say("Could not start the game: " + str(e), 0)
        self.starting, self.start_at, self.press = True, time.time(), None
        self.say("Here we go! Starting the game...", 0)
        self.animate()

    def animate(self):
        if self.starting:
            self.draw()
            self.root.after(50, self.animate)

    def repair(self):
        """Repair / update: the installer (repair, rebuild, Add to Steam), for this folder"""
        try:
            subprocess.Popen(["bash", os.path.join(ROOT, "tools", "install_gui.sh")], cwd=ROOT, stdin=subprocess.DEVNULL,
                             start_new_session=True)
            self.root.destroy()
        except OSError as e:
            self.say("Could not open Setup: " + str(e))

    def tick(self):
        try:
            if self.status and self.status_until and time.time() > self.status_until:
                self.status, self.status_until = None, 0
                self.draw()
            if self.reset_armed and time.time() > self.reset_armed:
                self.reset_armed = 0.0
                self.draw()
            if self.starting:
                if self.games() - self.games_before:         # the game is there: the launcher's work is done
                    return self.root.destroy()
                if self.play_proc.poll() is not None:
                    self.starting = False
                    self.say("The game did not start: its start script ended (its log is in the play folder). "
                             "Press PLAY to try again, or Repair / update.", 0)
                elif time.time() - self.start_at > 120:     # still starting: play.sh carries on alone
                    return self.root.destroy()
            self.root.after(500, self.tick)
        except self.tk.TclError:
            pass


def main():
    page = int(os.environ.get("PORT_LAUNCHER_PAGE", "0") or 0)
    if "--page" in sys.argv:
        page = int(sys.argv[sys.argv.index("--page") + 1])
    try:
        w = Launcher(page)
    except Exception as e:   # no display, no Tk: tools/launcher.sh starts the game instead
        print("launcher_window: %s" % e, file=sys.stderr)
        return 3
    w.root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
