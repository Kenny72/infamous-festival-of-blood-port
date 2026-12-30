"""What tools/play_fob.ps1 does with the settings file around a session, for Linux (tools/play.sh): two small rules.

    python3 -I tools/start_settings.py before --ini settings.ini --gamedata game/gamedata --note work/language.txt
    python3 -I tools/start_settings.py after  --ini settings.ini --note work/language.txt

before  1. the automatic preset (engine/libs/video/vk_overlay_autopreset.inc, Test-AutoPreset in play_fob.ps1): the game
           measures this PC only in the first session of a new install, and only when every setting is at its default
           (tools/setting_defaults.txt). The answer is the settings file's line PS3_AUTO_PRESET=run or =done.
        2. a language chosen outside the game (settings.ini by hand, a launcher) also turns the game's own "only English
           audio" option off (PS3_ENGLISH_AUDIO_OFF=1), as the F2 menu does. Chosen = other than at the end of the last
           session (the note), so turning that option on again in the game holds.
after   the note: the languages this session ended with.
"""
import argparse
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
LINE = re.compile(r'^\s*([^#;\[=\s][^=]*?)\s*=\s*"?(.*?)"?\s*$')
# lines that Setup or a start script writes by itself: not a choice of the player's
OWN = {"PS3_AUTO_PRESET", "PS3_ENGLISH_AUDIO_OFF", "PS3_DISCORD", "PS3_UPDATE_CHECK", "PS3_HDTEX"}


def lines_of(path):
    try:
        with open(path, encoding="utf-8-sig", errors="surrogateescape") as f:
            return f.read().splitlines()
    except FileNotFoundError:
        return []


def values(lines):
    return {m.group(1): m.group(2) for m in map(LINE.match, lines) if m}


def set_line(path, key, value):
    """the file with this one line replaced (or added at its end), written whole and then put in place"""
    keep = [l for l in lines_of(path) if not re.match(r"^\s*%s\s*=" % re.escape(key), l)]
    tmp = path + ".part"
    with open(tmp, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        f.write("\n".join(keep + ["%s=%s" % (key, value)]) + "\n")
    os.replace(tmp, path)


def same(a, b):
    if a == b:
        return True
    try:
        return abs(float(a) - float(b)) < 0.0001
    except ValueError:
        return False


def auto_preset(ini, gamedata):
    have = values(lines_of(ini))
    state = have.get("PS3_AUTO_PRESET", "")
    if state and state != "run":
        return                                      # done, or turned off
    why = ""
    saves = os.path.join(gamedata, "dev_hdd0", "home", "00000001", "savedata")
    # a save without a "run" line: a player from an earlier version, or an install that got its files from another one
    if not state and os.path.isdir(saves) and any(e.is_dir() for e in os.scandir(saves)):
        why = "there are saves already"
    table = os.path.join(HERE, "setting_defaults.txt")
    defaults = dict(l.split("=", 1) for l in lines_of(table) if "=" in l and not l.startswith("#"))
    if not defaults:
        why = why or "no list of the defaults"
    for key, value in have.items():
        if why:
            break
        if key in OWN or not value or (key in defaults and same(value, defaults[key])):
            continue
        why = key + " is not at its default"
    new = "done" if why else "run"
    if new != state:
        set_line(ini, "PS3_AUTO_PRESET", new)
    print("Automatic preset: not used (%s)" % why if why else
          "Automatic preset: every setting is at its default, the game measures this PC in the first play")


def languages(ini):
    v = values(lines_of(ini))
    return "%s %s" % (v.get("PS3_LANG", "auto"), v.get("PS3_VOICE_LANG", "same")), v.get("PS3_ENGLISH_AUDIO_OFF", "")


def language(ini, note):
    now, off = languages(ini)
    was = "".join(lines_of(note)).strip() or (now if off else "auto same")
    if now != was and off != "1":
        set_line(ini, "PS3_ENGLISH_AUDIO_OFF", "1")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("when", choices=("before", "after"))
    ap.add_argument("--ini", required=True)
    ap.add_argument("--note", required=True)
    ap.add_argument("--gamedata", default="")
    a = ap.parse_args()
    if a.when == "before":
        auto_preset(a.ini, a.gamedata)
        language(a.ini, a.note)
    else:
        os.makedirs(os.path.dirname(os.path.abspath(a.note)), exist_ok=True)
        with open(a.note, "w", encoding="utf-8") as f:
            f.write(languages(a.ini)[0] + "\n")


if __name__ == "__main__":
    main()
