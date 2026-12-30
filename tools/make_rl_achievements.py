"""The game's trophies as a Recomp Achievements list (RecompLauncher), from your own copy.

RecompLauncher hosts one list per recomp (its SDK's docs/SPEC.md, format 1). For a PS3 game
that is a "native" list: the port reports each trophy unlock with its trophy id (the
engine's libs/misc/ps3_recomp_achievements.c), and the list says what each id is called
and is worth. The names and descriptions are the game's, so this repository does not carry
them: this tool reads them from your copy's TROPHY.TRP and writes the list.

    python -I tools/make_rl_achievements.py <game folder (NPUA80657 / NPEA00322), or TROPHY.TRP> [-o list.json]
        [--game <RecompLauncher id>] [--versions ">=1.3.0"] [--lang TROP_01.SFM]

What is decided here (ours, not the game's): the points by grade (bronze 5, silver 10, gold 25),
the trophy left out because it needs the game's online service (gone: 20 user-made missions; the
engine leaves it out too, sceNpTrophy.c trophy_left_out), and the "win" one (Beaten: the last boss).
Festival of Blood has no platinum: its trophy 0 is an ordinary one, the gold for the end of the story.
RecompLauncher's site drops ID 0 (elsewhere the platinum), so the list calls it 14 and gives the
game's own ID in "native", which the launcher looks up when the port reports trophy 0.
"""
import argparse
import json
import os
import re
import struct
import sys

GAME_ID = "infamous-festival-of-blood-port"   # RecompLauncher's id for this recomp
COPIES = ["NPUA80657", "NPEA00322"]   # USA and Europe, both 01.00: the same trophies
POINTS = {"B": 5, "S": 10, "G": 25}  # their 5/10/25/50 scale by grade
ONLINE_ONLY = {13}                   # 20 user-made missions: the servers are gone
WIN = {0}                            # the last boss: Beaten
LIST_ID = {0: 14}                    # game ID -> the list's own (the game uses 0-13)
# The trophy pictures, uploaded to RecompLauncher's site (List Builder, "Upload Your Own"): game ID -> its path.
# A list can only point to a picture uploaded there; the same picture gets the same path.
ICON_DIR = "/media/ach/" + GAME_ID + "/"
ICONS = {0: "969dbdf78f55c506", 1: "807343c867f1269f", 2: "34363177d08b871f", 3: "73f394cea0dea430", 4: "610e6be3d3b84675",
         5: "610e6be3d3b84675", 6: "73f394cea0dea430", 7: "aa2085810c734ad2", 8: "b4d6dd7119d59be5",
         9: "3a62ce608f56814b", 10: "28e82caf30d9cefa", 11: "7174bd672a7dda53", 12: "610e6be3d3b84675"}
MISSABLE = set()
COMM_ID = "NPWR02654_00"


def trp_entries(path):
    with open(path, "rb") as f:
        d = f.read()
    magic, _ver, _size, count, esz = struct.unpack_from(">IIQII", d, 0)
    if magic != 0xDCA24D00:
        raise SystemExit("%s is not a TROPHY.TRP" % path)
    out = {}
    for i in range(count):
        e = d[0x40 + i * esz:0x40 + i * esz + 48]
        name = e[:32].rstrip(b"\0").decode("ascii", "replace")
        off, size = struct.unpack_from(">QQ", e, 32)
        out[name] = d[off:off + size]
    return out


def unescape(s):
    s = re.sub(r"&#x([0-9a-fA-F]+);", lambda m: chr(int(m.group(1), 16)), s)
    s = re.sub(r"&#([0-9]+);", lambda m: chr(int(m.group(1))), s)
    return (s.replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", '"')
             .replace("&apos;", "'").replace("&amp;", "&")).strip()


def trophies(sfm):
    x = sfm.decode("utf-8", "replace")
    title = re.search(r"<title-name>(.*?)</title-name>", x, re.S)
    out = []
    for m in re.finditer(r'<trophy\s([^>]*?)(/?)>(.*?)(?:</trophy>|(?=<trophy\s)|$)', x, re.S):
        attrs = dict(re.findall(r'(\w[\w-]*)="([^"]*)"', m.group(1)))
        body = m.group(3) if not m.group(2) else ""
        name = re.search(r"<name>(.*?)</name>", body, re.S)
        detail = re.search(r"<detail>(.*?)</detail>", body, re.S)
        out.append({"id": int(attrs.get("id", "-1")), "grade": attrs.get("ttype", "B")[:1],
                    "name": unescape(name.group(1)) if name else "",
                    "detail": unescape(detail.group(1)) if detail else ""})
    return (unescape(title.group(1)) if title else ""), out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("source", help="the game folder (the one with TROPDIR) or its TROPHY.TRP")
    ap.add_argument("-o", "--out", help="the list to write (default: print it)")
    ap.add_argument("--game", default=GAME_ID)
    ap.add_argument("--versions", default=">=1.3.0")
    ap.add_argument("--lang", default="TROP_01.SFM", help="the text file to take names from (English)")
    a = ap.parse_args()
    trp = a.source
    if os.path.isdir(trp):
        trp = os.path.join(trp, "TROPDIR", COMM_ID, "TROPHY.TRP")
    files = trp_entries(trp)
    text = files.get(a.lang) or files.get("TROP.SFM")
    if not text:
        raise SystemExit("no %s or TROP.SFM in %s" % (a.lang, trp))
    title, tl = trophies(text)
    achievements, left_out = [], []
    for t in sorted(tl, key=lambda t: t["id"]):
        if t["grade"] == "P":
            continue
        if t["id"] in ONLINE_ONLY:
            left_out.append(t)
            continue
        e = {"id": LIST_ID.get(t["id"], t["id"])}
        if t["id"] in LIST_ID:
            e["native"] = t["id"]
        e.update({"title": t["name"], "description": t["detail"], "points": POINTS.get(t["grade"], 5)})
        if t["id"] in ICONS and a.game == GAME_ID:
            e["icon"] = ICON_DIR + ICONS[t["id"]] + ".png"
        if t["id"] in WIN:
            e["type"] = "win"
        elif t["id"] in MISSABLE:
            e["type"] = "missable"
        achievements.append(e)
    doc = {"format": 1, "game": a.game, "source": "native", "console": "ps3", "copies": COPIES,
           "versions": a.versions, "achievements": achievements}
    s = json.dumps(doc, indent=2, ensure_ascii=False) + "\n"
    if a.out:
        with open(a.out, "w", encoding="utf-8", newline="\n") as f:
            f.write(s)
    else:
        sys.stdout.write(s)
    total = sum(e["points"] for e in achievements)
    print("%s: %d achievements, %d points (left out, online only: %s)"
          % (title, len(achievements), total, ", ".join("%03d %s" % (t["id"], t["name"]) for t in left_out)),
          file=sys.stderr)


if __name__ == "__main__":
    main()
