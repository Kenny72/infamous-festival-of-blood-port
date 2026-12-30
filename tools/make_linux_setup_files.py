"""Every file the Linux setup downloads, gathered for the Linux release zip (its setup-files/dl folder).

RecompLauncher's rule "Everything is in the release file": a release's setup may download only what players bring
themselves (their game, Sony's system software) and vendor SDKs; so the Linux zip carries the build tools that
tools/setup.sh and tools/buildenv.sh otherwise download, and setup takes them from setup-files/dl (tools/setup.sh:
"setup-files"). The list is read from those two scripts (their pinned URLs and SHA-256s), so it cannot drift from them:

  - LLVM 22.1.8 (the 1.9 GB release): only what setup unpacks from it, as LLVM-22.1.8-Linux-X64-slim.tar.xz (same top
    folder and paths; the editor and analysis tools clang-tidy, clangd, clang-format ... left out)
  - CMake 3.31.3, Ninja 1.11.1, Python 3.14 (python-build-standalone), pycryptodome's wheel
  - the Ubuntu 22.04 packages of the sysroot and of SDL3's development files
  - the sources of SDL3 3.4.22, Vulkan-Headers and glslang (GitHub tag archives: pinned here by their SHA-256)

    python -I tools/make_linux_setup_files.py [--out work/linux-setup-files] [--cache work/linux/dl]

Downloads go into --cache first (kept for the next run) and are checked against their SHA-256. --out gets dl/<file>
under the names setup looks for, and SHA256SUMS. make_release_zip_linux.py --setup-files <out> puts them in the zip.
"""
import argparse
import hashlib
import io
import os
import re
import shutil
import sys
import tarfile
import urllib.request

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UA = "FestivalOfBlood-port-setup"
UBUNTU = "https://archive.ubuntu.com/ubuntu/pool"
LAUNCHPAD = "https://launchpad.net/ubuntu/+archive/primary/+files"
# GitHub's tag archives (setup's repo_tgz takes them without a SHA-256): pinned here, as downloaded 2026-12-30 (a
# mismatch later means GitHub made the archive again: check its contents, then pin the new one)
TAG_SHA = {"KhronosGroup/Vulkan-Headers": "e204e0b3c19f622d197df945737f5db913d6621830999b8578d34e80a7c90585",
           "KhronosGroup/glslang": "4bdcd8cdb330313f0d4deed7be527b0ac1c115ff272e492853a6e98add61b4bc"}
# what setup.sh unpacks from LLVM (its lparts), less the tools no build runs
LLVM_DROP = re.compile(r"/bin/clang-(tidy|format|doc|repl|check|query|include-cleaner|include-fixer|move|reorder-fields|"
                       r"change-namespace|apply-replacements|refactor|rename|pseudo|extdef-mapping|installapi|tblgen|"
                       r"nvlink-wrapper|offload-[a-z-]+|linker-wrapper|sycl-linker)$|/bin/clangd(-[a-z-]+)?$|/bin/clang-format-diff")


def text(p):
    with open(os.path.join(REPO, p), encoding="utf-8") as h:
        return h.read()


def urlenc(s):
    return s.replace("+", "%2B").replace("~", "%7E")


def table(src, fn):
    m = re.search(fn + r"\(\) \{\n    cat <<'EOF'\n(.*?)\nEOF", src, re.S)
    if not m:
        sys.exit(f"tools/buildenv.sh: no {fn} table")
    return [l.split() for l in m.group(1).splitlines() if l.strip()]


def files():
    """[(name in setup-files/dl, [urls], sha256 or None)] as tools/setup.sh and tools/buildenv.sh download them"""
    be, st = text("tools/buildenv.sh"), text("tools/setup.sh")
    out = []
    py_tag = re.search(r'^BE_PY_TAG=(\S+)', be, re.M).group(1)
    py_file = re.search(r'^BE_PY_FILE="([^"]+)"', be, re.M).group(1)
    py_sha = re.search(r'^BE_PY_SHA=(\w{64})', be, re.M).group(1)
    out.append((py_file, [f"https://github.com/astral-sh/python-build-standalone/releases/download/{py_tag}/{urlenc(py_file)}"], py_sha))
    for name, ver, sha, pool in table(be, "be_sysroot_table"):
        f = f"{name}_{ver}_amd64.deb"
        out.append((f, [f"{UBUNTU}/{pool}/{urlenc(f)}", f"{LAUNCHPAD}/{urlenc(f)}"], sha))
    for row in table(be, "be_sdl3_dev_table"):
        name, ver, sha, pool = row[:4]
        arch = row[4] if len(row) > 4 else "amd64"
        f = f"{name}_{ver.split(':', 1)[-1]}_{arch}.deb"
        out.append((f, [f"{UBUNTU}/{pool}/{urlenc(f)}", f"{LAUNCHPAD}/{urlenc(f)}"], sha))
    # tools/setup.sh: download "<url>" "$dl/<name>" \ <sha> (the LLVM line names its file through $LLVM_TOP)
    top = re.search(r'^LLVM_TOP=(\S+)', st, re.M).group(1)
    for url, name, sha in re.findall(r'download "?(https://\S+?)"? "\$dl/([^"]+)" \\\n\s+(\w{64})', st):
        url, name = url.replace("$LLVM_TOP", top), name.replace("$LLVM_TOP", top)
        if "$" in url + name:
            sdlver = re.search(r'^sdlver=(\S+)', st, re.M).group(1)
            url, name = url.replace("$sdlver", sdlver), name.replace("$sdlver", sdlver)
        out.append((name, [url], sha))
    m = re.search(r'whl="([^"]+)"\n\s+if lh_get "[^"]+" (\w{64}) "\$dl/\$whl" \\\n\s+"(https://\S+?)/\$whl"', st)
    out.append((m.group(1), [f"{m.group(3)}/{m.group(1)}"], m.group(2)))
    for repo, tag, d in re.findall(r'^repo_tgz (\S+) (\S+) "\$deps/([^"]+)"', st, re.M):
        out.append((f"{d}-{tag}.tar.gz", [f"https://codeload.github.com/{repo}/tar.gz/refs/tags/{tag}"], TAG_SHA.get(repo)))
    names = [n for n, _, _ in out]
    want = ["LLVM-", "cmake.tar.gz", "ninja-linux.zip", "SDL3-", "pycryptodome", "Vulkan-Headers-", "glslang-src-", "cpython-"]
    for w in want:
        if not any(n.startswith(w) for n in names):
            sys.exit(f"not found in tools/setup.sh / buildenv.sh: {w}... (the scripts changed: update this tool)")
    if len(set(names)) != len(names):
        sys.exit("a file name twice")
    return out, top


def sha256(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def fetch(name, urls, sha, cache):
    p = os.path.join(cache, name)
    if os.path.isfile(p) and (not sha or sha256(p) == sha):
        return p
    for u in urls:
        print(f"  downloading {name} ({u.split('/')[2]})", flush=True)
        try:
            req = urllib.request.Request(u, headers={"User-Agent": UA})
            with urllib.request.urlopen(req, timeout=60) as r, open(p + ".part", "wb") as f:
                shutil.copyfileobj(r, f, 1 << 20)
        except OSError as e:
            print(f"    failed: {e}")
            continue
        got = sha256(p + ".part")
        if sha and got != sha:
            print(f"    wrong SHA-256 ({got})")
            os.remove(p + ".part")
            continue
        os.replace(p + ".part", p)
        return p
    sys.exit(f"could not download {name}")


def slim_llvm(src, dst, top):
    """the parts setup.sh unpacks (its lparts), less LLVM_DROP, as a tar.xz with the same paths"""
    keep = re.compile(rf"^{re.escape(top)}/(bin/(clang[^/]*|lld|ld\.lld|llvm-profdata|llvm-ar|llvm-ranlib|llvm-symbolizer)|lib/clang/.*)$")
    n = size = 0
    with tarfile.open(src, "r:xz") as t, tarfile.open(dst + ".part", "w:xz", preset=9) as o:
        for m in t:
            name = m.name.lstrip("./")
            if not keep.match(name) or LLVM_DROP.search(name):
                continue
            m.name = name
            f = t.extractfile(m) if m.isfile() else None
            o.addfile(m, f)
            n += 1
            size += m.size
            if m.isfile() and "/bin/" in name:
                print(f"    {name} ({m.size // 1048576} MB)", flush=True)
    os.replace(dst + ".part", dst)
    print(f"  {os.path.basename(dst)}: {n} entries, {size // 1048576} MB unpacked, {os.path.getsize(dst) // 1048576} MB")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(REPO, "work", "linux-setup-files"))
    ap.add_argument("--cache", default=os.path.join(REPO, "work", "linux", "dl"))
    ap.add_argument("--list", action="store_true", help="only print the list")
    a = ap.parse_args()
    lst, top = files()
    if a.list:
        for n, u, s in lst:
            print(f"{n}\t{s or '(no SHA-256 in setup: pinned here once downloaded)'}\t{u[0]}")
        return
    os.makedirs(a.cache, exist_ok=True)
    dl = os.path.join(a.out, "dl")
    os.makedirs(dl, exist_ok=True)
    sums = []
    for name, urls, sha in lst:
        p = fetch(name, urls, sha, a.cache)
        if name.startswith("LLVM-") and name.endswith(".tar.xz"):
            slim = os.path.join(dl, name.replace(".tar.xz", "-slim.tar.xz"))
            if not os.path.isfile(slim) or os.path.getmtime(slim) < os.path.getmtime(p):
                print(f"  making {os.path.basename(slim)} (a few minutes)", flush=True)
                slim_llvm(p, slim, top)
            sums.append((sha256(slim), os.path.basename(slim)))
            continue
        d = os.path.join(dl, name)
        if not os.path.isfile(d) or os.path.getsize(d) != os.path.getsize(p):
            shutil.copyfile(p, d)
        sums.append((sha or sha256(d), name))
    for f in os.listdir(dl):   # (left from an older list)
        if f not in {n for _, n in sums}:
            os.remove(os.path.join(dl, f))
    with open(os.path.join(a.out, "SHA256SUMS"), "w", encoding="utf-8", newline="\n") as h:
        for s, n in sums:
            h.write(f"{s}  dl/{n}\n")
    total = sum(os.path.getsize(os.path.join(dl, n)) for _, n in sums)
    print(f"{a.out}: {len(sums)} files, {total // 1048576} MB")


if __name__ == "__main__":
    main()
