"""The Linux zip of a release, FestivalOfBlood-port-v<version>-Linux-x64.zip, for launchers such as Quiver that pick a
release's file by "linux" in its name: the port at one commit (git archive: committed files only, LF line ends),
setup.sh at the top (it does everything: finds the game, builds it once, plays), and port-version.txt. Scripts keep
their executable bit (Unix modes in the zip). It never holds a game file, firmware or a PGO profile (refused if one is found).
Also at the top: the double-click programs "Install Festival of Blood", "Play Festival of Blood" and "Festival of Blood Launcher" (tools/launcher/launcher.c, compiled
here three times: static, no C library, the same files for every x86-64 Linux; their SHA-256 is printed) and "How to install on
Linux.txt". Left out: the Windows starters at the top (Setup.cmd, Play Festival of Blood.cmd), so the folder has one of each.
    python -I tools/make_release_zip_linux.py --version 0.5.4 --repo <clone of Kenny72/infamous-festival-of-blood-port>
                                              [--commit HEAD] [--out <folder>] [--llvm <LLVM folder>]
                                              --module-profile <FestivalOfBloodGame-module-profile.proftext.gz>
--module-profile: the release's speed profile for the game module (tools/make_slim_assets.py makes it beside the engine
package); it goes in as tools/<its name>, where tools/setup.sh looks first. Its size and SHA-256 must be the ones the
commit's tools/slim_assets.json names ("module_profile"). It is not in git: one copy per release would grow the
repository. --no-module-profile makes a zip without it (the game is then compiled without the profile: slower).
--llvm: the clang to compile the launcher with (default: PORT_LLVM, else tools-cache/llvm of the repo or of this
script's folder, else clang on PATH); linked with its lld, else with the GNU linker (ld.bfd).
--setup-files: the folder tools/make_linux_setup_files.py made (dl/ + SHA256SUMS): every file setup downloads otherwise
(the build tools, LLVM as only the parts setup keeps), as setup-files/dl/<file>, checked against SHA256SUMS; tools/setup.sh
takes them from there (RecompLauncher: everything but the player's own files in the release file). Without it, setup
downloads them (about 2 GB).
--tar: also FestivalOfBlood-port-v<version>-Linux-x64.tar.xz, the same files and modes (RecompLauncher's guide asks Linux
releases for a tarball; the zip stays for Quiver and the double-click installer).
"""
import argparse
import io
import os
import re
import struct
import json
import subprocess
import sys
import tarfile
import time
import zipfile

ap = argparse.ArgumentParser()
ap.add_argument("--version", required=True)
ap.add_argument("--repo", required=True)
ap.add_argument("--commit", default="HEAD")
ap.add_argument("--out", default=".")
ap.add_argument("--llvm", default="")
ap.add_argument("--module-profile", default="")
ap.add_argument("--no-module-profile", action="store_true")
ap.add_argument("--setup-files", default="", help="tools/make_linux_setup_files.py's folder: the build tools in the zip")
ap.add_argument("--tar", action="store_true",
                help="also <name>.tar.xz with the same files and modes (RecompLauncher's guide asks Linux releases for a tarball)")
a = ap.parse_args()
if not a.module_profile and not a.no_module_profile:
    sys.exit("give --module-profile <FestivalOfBloodGame-module-profile.proftext.gz> (or --no-module-profile)")

sha = subprocess.run(["git", "-C", a.repo, "rev-parse", a.commit], capture_output=True, text=True, check=True).stdout.strip()
tar_bytes = subprocess.run(["git", "-C", a.repo, "-c", "core.autocrlf=false", "archive", "--format=tar", sha],
                           capture_output=True, check=True).stdout
name = f"FestivalOfBlood-port-v{a.version}-Linux-x64"
out = os.path.join(a.out, name + ".zip")

GAME = re.compile(r"\.(elf|self|sprx|prx|pkg|rap|edat|sdat|pup|iso)$|\.psarc|(^|/)(EBOOT\.BIN|PARAM\.SFO|TROPHY\.TRP|TROPUSR\.DAT"
                  r"|TROPCONF\.SFM)$|(^|/)TROP_?\d*\.SFM$|(^|/)recomp_achievements[^/]*\.json$|(^|/)keys/|disc_?keys|\.keys$", re.I)
# A PGO profile ("Optimise for this PC", tools/pgo_train.py) comes from running the game: it never leaves the player's PC
PROFILE = re.compile(r"\.(profdata|profraw)$|^work/", re.I)
# The example key files: left out. tools/ps3tool.py stays in, as in the Windows zip (fob 1.3: fetching it stopped an
# install when GitHub answered 503, and RecompLauncher wants everything the setup step needs in the release file)
OWN = re.compile(r"^tools/(ps3tool\.keys\.example|keys/disc_keys\.example\.json)$", re.I)
# Windows' starters at the top ("Play Festival of Blood.cmd" beside the program "Play Festival of Blood" was one more thing to choose)
WINDOWS = re.compile(r"^[^/]+\.(cmd|bat|exe)$", re.I)
# every entry dated 26 hours ago (GitHub #21/#22: a ZIP's times have no time zone; a future time stalls the build).
# These times are older than the objects of an install this zip is unpacked over, so the build must not trust them:
# tools/engine_fresh.py (called by rebuild_win.py's step_engine_linux) dates now the engine files whose bytes changed
# since the last build (GitHub #95: an update had linked the previous release's engine); the port's own files get
# fresh times in rebuild_win.py's step_inputs.
stamp = time.localtime(time.time() - 26 * 3600)[:6]

# the double-click programs: name -> the compiler's extra flags (tools/launcher/launcher.c)
LAUNCHERS = {"Install Festival of Blood": [], "Play Festival of Blood": ["-DPLAY"],
             "Festival of Blood Launcher": ["-DPLAY", "-DSETTINGS"]}
HOWTO = """inFAMOUS: Festival of Blood (PC port) for Linux and the Steam Deck: how to install

The same on every 64-bit Linux (SteamOS, Bazzite, Ubuntu, Fedora, Arch, ...): nothing to install, no password.
Everything the build needs is in this zip. The one download: Sony's PS3 system software (about 200 MB, from Sony),
and only when RPCS3 on this PC has none.

1. Unpack this zip where you want the game (about 20 GB of free space while it builds; the Deck: Desktop Mode).
2. Double-click "Install Festival of Blood" in this folder. If the desktop asks whether to run it, choose Execute / Run.
   GNOME (Ubuntu, Fedora Workstation): if the file manager opens it as a file or says it cannot open it, right-click
   it and choose "Run as a Program", or open a terminal in this folder and type:  bash tools/install_gui.sh
3. Follow the windows: pick your game (the PSN version, USA or Europe): its NPUA80657 or NPEA00322 folder, or the folder
   with its .pkg. The build takes 15-60 minutes. It needs your license (USA: UP9000-NPUA80657_00-BLOODSHP10041043.rap,
   Europe: EP9000-NPEA00322_00-....rap): keep it next to the game (or
   the .pkg), or choose it when the installer asks.

Then play: double-click "Play Festival of Blood" in this folder (or start it from Steam with Add to Steam), or
"Festival of Blood Launcher" (also in the application menu) to change the settings and the language first. Before the
game is built, both start the installer.
In a terminal, ./setup.sh does the same (./setup.sh --help).
"""


def build_launcher(src_text, work, defs):
    """a launcher's static binary (bytes) and how it was linked; compiled from the commit's own source"""
    import shutil
    cands = [a.llvm, os.environ.get("PORT_LLVM", ""), os.path.join(a.repo, "tools-cache", "llvm"),
             os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools-cache", "llvm")]
    cc = next((os.path.join(c, "bin", "clang") for c in cands if c and os.path.isfile(os.path.join(c, "bin", "clang"))), None)
    cc = cc or shutil.which("clang")
    if not cc:
        sys.exit("no clang to compile the launcher with: give --llvm <LLVM folder> (setup's tools-cache/llvm)")
    src = os.path.join(work, "launcher.c")
    with open(src, "w", encoding="utf-8") as f:
        f.write(src_text)
    exe = os.path.join(work, "launcher")
    flags = ["--no-default-config", "--target=x86_64-linux-gnu", "-Os", "-static", "-nostdlib", "-ffreestanding", "-fno-pic",
             "-fno-stack-protector", "-fno-asynchronous-unwind-tables", "-fno-unwind-tables", "-fcf-protection=none",
             "-fno-ident", "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra",
             "-Wl,--gc-sections", "-Wl,--build-id=none", "-Wl,-z,noexecstack", "-Wl,-z,norelro", "-Wl,-s"]
    errs = []
    for ld in ("lld", "bfd"):   # (an LLVM whose lld cannot start here: libxml2.so.2, see tools/setup.sh)
        p = subprocess.run([cc] + flags + defs + ["-fuse-ld=" + ld, "-o", exe, src], capture_output=True, text=True)
        if p.returncode == 0 and os.path.isfile(exe):
            data = open(exe, "rb").read()
            # static: an ELF executable with no program interpreter and no dynamic section
            phoff, = struct.unpack_from("<Q", data, 0x20)
            phentsize, phnum = struct.unpack_from("<HH", data, 0x36)
            kinds = {struct.unpack_from("<I", data, phoff + i * phentsize)[0] for i in range(phnum)}
            if data[:4] != b"\x7fELF" or struct.unpack_from("<H", data, 0x10)[0] != 2 or 2 in kinds or 3 in kinds:
                sys.exit("the launcher came out dynamic or not an executable: " + exe)
            return data, f"{os.path.basename(cc)} + {ld}"
        errs.append(f"{ld}: {(p.stdout + p.stderr).strip()[-600:]}")
    sys.exit("compiling the launcher failed:\n" + "\n".join(errs))


# the release's speed profile: exactly the one the commit's tools/slim_assets.json names
mpe, mpdata = {}, b""
if a.module_profile:
    import hashlib as _hp
    with tarfile.open(fileobj=io.BytesIO(tar_bytes)) as t:
        mpe = json.loads(t.extractfile("tools/slim_assets.json").read().decode("utf-8")).get("module_profile") or {}
    mpdata = open(a.module_profile, "rb").read()
    if (mpe.get("name") != os.path.basename(a.module_profile) or mpe.get("size") != len(mpdata)
            or str(mpe.get("sha256", "")).lower() != _hp.sha256(mpdata).hexdigest()):
        sys.exit(f"{a.module_profile} is not the profile tools/slim_assets.json names ({mpe.get('name')}, {mpe.get('size')} bytes)")

files, bad = 0, []
os.makedirs(a.out, exist_ok=True)
tmp = out + ".part"
with tarfile.open(fileobj=io.BytesIO(tar_bytes)) as t, zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    names = []
    for m in t.getmembers():
        if not m.isfile():
            continue
        if OWN.search(m.name):
            print("  left out (an example):", m.name)
            continue
        if WINDOWS.search(m.name):
            print("  left out (Windows):", m.name)
            continue
        if GAME.search(m.name) or PROFILE.search(m.name):
            bad.append(m.name)
            continue
        zi = zipfile.ZipInfo(m.name, date_time=stamp)
        zi.compress_type = zipfile.ZIP_DEFLATED
        zi.create_system = 3                                  # Unix: the modes below are used on extract
        zi.external_attr = ((0o100755 if m.mode & 0o111 else 0o100644) & 0xFFFF) << 16
        z.writestr(zi, t.extractfile(m).read())
        names.append(m.name)
        files += 1
    if mpdata:
        mi = zipfile.ZipInfo("tools/" + mpe["name"], date_time=stamp)
        mi.compress_type = zipfile.ZIP_STORED        # gzip already
        mi.create_system = 3
        mi.external_attr = 0o100644 << 16
        z.writestr(mi, mpdata)
        files += 1
        print(f"  tools/{mpe['name']}: the speed profile, {len(mpdata)} bytes, as tools/slim_assets.json names it")
    if a.setup_files:
        import hashlib as _hs
        sums = [l.split("  ", 1) for l in open(os.path.join(a.setup_files, "SHA256SUMS"), encoding="utf-8").read().splitlines() if l.strip()]
        sz = 0
        for want, rel in sums:
            data = open(os.path.join(a.setup_files, rel), "rb").read()
            if _hs.sha256(data).hexdigest() != want:
                os.remove(tmp)
                sys.exit(f"{rel}: not the file SHA256SUMS names")
            si = zipfile.ZipInfo("setup-files/" + rel, date_time=stamp)
            si.compress_type = zipfile.ZIP_STORED        # compressed already (.deb, .tar.gz/.xz, .zip, .whl)
            si.create_system = 3
            si.external_attr = 0o100644 << 16
            z.writestr(si, data)
            files += 1
            sz += len(data)
        si = zipfile.ZipInfo("setup-files/SHA256SUMS", date_time=stamp)
        si.create_system = 3
        si.external_attr = 0o100644 << 16
        z.writestr(si, "".join(f"{w}  {r}\n" for w, r in sums))
        files += 1
        print(f"  setup-files/: {len(sums)} build tool files, {sz // 1048576} MB (setup downloads none of them)")
    import tempfile
    src_text = t.extractfile("tools/launcher/launcher.c").read().decode("utf-8")
    import hashlib as _h
    for lname, defs in LAUNCHERS.items():
        with tempfile.TemporaryDirectory() as work:
            launcher, how = build_launcher(src_text, work, defs)
        li = zipfile.ZipInfo(lname, date_time=stamp)
        li.compress_type = zipfile.ZIP_DEFLATED
        li.create_system = 3
        li.external_attr = 0o100755 << 16
        z.writestr(li, launcher)
        files += 1
        print(f"  {lname}: {len(launcher)} bytes, static ({how}), sha256 {_h.sha256(launcher).hexdigest()}")
    hi = zipfile.ZipInfo("How to install on Linux.txt", date_time=stamp)
    hi.compress_type = zipfile.ZIP_DEFLATED
    hi.create_system = 3
    hi.external_attr = 0o100644 << 16
    z.writestr(hi, HOWTO)
    files += 1
    pv = zipfile.ZipInfo("port-version.txt", date_time=stamp)
    pv.create_system = 3
    pv.external_attr = 0o100644 << 16
    z.writestr(pv, f"Release v{a.version} ({name}.zip)\nKenny72/infamous-festival-of-blood-port {sha}\n")
    files += 1
if bad:
    os.remove(tmp)
    for b in bad:
        print("  GAME FILE OR PROFILE:", b)
    sys.exit("game files or PGO profiles in the commit: nothing made")
with zipfile.ZipFile(tmp) as z:
    top = {n.split("/")[0] for n in z.namelist()}
    for need in ("setup.sh", "port-version.txt", "tools/setup.sh", "tools/play.sh", "tools/install_gui.sh", *LAUNCHERS):
        if need not in z.namelist():
            os.remove(tmp)
            sys.exit(f"{need} is not in the zip")
    mode = (z.getinfo("setup.sh").external_attr >> 16) & 0o777
    if not mode & 0o100:
        os.remove(tmp)
        sys.exit("setup.sh is not executable in the zip (git update-index --chmod=+x setup.sh)")
    for lname in LAUNCHERS:
        if not (z.getinfo(lname).external_attr >> 16) & 0o100:
            os.remove(tmp)
            sys.exit(lname + " is not executable in the zip")
    extra = sorted(n for n in z.namelist() if "/" not in n and n.lower().endswith((".desktop", ".cmd", ".bat", ".exe")))
    if extra:
        os.remove(tmp)
        sys.exit("starters other than the two programs at the top: " + ", ".join(extra))
os.replace(tmp, out)
import hashlib
h = hashlib.sha256(open(out, "rb").read()).hexdigest()
print(f"{out}\n  the port: {sha}\n  {files} files, {os.path.getsize(out) / 1e6:.1f} MB, setup.sh mode {oct(mode)}\n  sha256 {h}")
if a.tar:
    # the same entries, modes and times as the zip, packed as a tarball (for a launcher that takes .tar.xz on Linux)
    tout = os.path.join(a.out, name + ".tar.xz")
    with zipfile.ZipFile(out) as z, tarfile.open(tout + ".part", "w:xz", format=tarfile.PAX_FORMAT) as tz:
        for zi in z.infolist():
            data = z.read(zi)
            ti = tarfile.TarInfo(zi.filename)
            ti.size, ti.mode = len(data), ((zi.external_attr >> 16) & 0o777) or 0o644
            ti.mtime = int(time.mktime(zi.date_time + (0, 0, -1)))
            tz.addfile(ti, io.BytesIO(data))
    os.replace(tout + ".part", tout)
    th = hashlib.sha256(open(tout, "rb").read()).hexdigest()
    print(f"{tout}\n  {os.path.getsize(tout) / 1e6:.1f} MB\n  sha256 {th}")
