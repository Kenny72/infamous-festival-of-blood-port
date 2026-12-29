#!/usr/bin/env python3
"""(fob) Festival of Blood's copies of the native SPU routines (natives/spu), made at build time.

inFAMOUS 2's routines name its job modules, image numbers and local-store addresses. The code of the jobs below is the
same in Festival of Blood, at other addresses, so the files are not edited: this writes converted copies into one
folder, which tools/rebuild_win.py compiles (spu_rewrites) after the jobs are lifted. Upstream's fixes to natives/spu
keep merging, and every number of this game stands in the tables below and in fob/natives.txt.

  python -E -s tools/fob_natives.py <natives/spu> <the lift's spu folder> <out folder> <fob/natives.txt>

Only the files whose modules natives.txt lists are written.

It stops (exit 1), and nothing is written, when a file no longer has the text a rule names, when a lifted function that
a routine calls is not in this game's lift, or when a constant is not in this game's job module where the table says."""
import os
import re
import subprocess
import sys

# inFAMOUS 2's module -> (this game's module, inFAMOUS 2's image number, this game's image number)
# (this game's modules are numbered from 200 in their files' order; engine/libs/spurs/wws_runner.c mod_number)
MOD = {
    "223": ("jobmod_d0d15ec83992_ea2a0", "jobmod_74219ef27a4b_ea2d0", 211),
    "216": ("jobmod_9cb47b0cc0eb_e60c0", "jobmod_d208a7759a00_e60c0", 222),
    "213": ("jobmod_8fd02a060da4_ef430", "jobmod_6438a56f59a3_ef238", 210),
    "211": ("jobmod_87926738de5c_e4640", "jobmod_87926738de5c_e4640", 217),
    "212": ("jobmod_87c8e5f63136_e2f28", "jobmod_87c8e5f63136_e2f28", 218),
    "210": ("jobmod_867e5d2348b3_e2898", "jobmod_867e5d2348b3_e2898", 216),
    "218": ("jobmod_ab654d30fd90_efe70", "jobmod_db1f4c51136a_efe60", 224),
    "217": ("jobmod_a8878f357356_e58a0", "jobmod_19c5402db405_e58d0", 203),
    "201": ("jobmod_14e77a6441c8_e6ce0", "jobmod_019347b41096_e6c00", 201),
}

# inFAMOUS 2's local-store address -> this game's, per module (functions a routine replaces or calls)
A218 = {0x16320: 0x16310, 0x17780: 0x17770, 0x18B80: 0x18B70, 0x13FC0: 0x13FB0, 0x1D8E8: 0x1D8D8, 0x1DAC0: 0x1DAB0,
        0x179C0: 0x179B0, 0x18EC0: 0x18EB0, 0x5814: 0x5814, 0xA420: 0xA418, 0xA828: 0xA818, 0xBE58: 0xBE48,
        0x11330: 0x11320, 0x4160: 0x4160, 0xF328: 0xF318, 0xF758: 0xF748, 0x7220: 0x7218, 0xB258: 0xB248,
        0x6810: 0x6810, 0xB2D0: 0xB2C0, 0x6CE0: 0x6CD8, 0xEFD0: 0xEFC0}
ADDR = {
    "223": {0xD0A8: 0xD0E0, 0xA3C8: 0xA400, 0xA798: 0xA7D0, 0x4448: 0x4448, 0xC7B8: 0xC7F0, 0x99E8: 0x9A20},
    "216": {},                         # every address the same
    "213": {0xFC80: 0xFA78},           # -0x208
    "218": A218,
    "217": {0x46D0: 0x46D0, 0x6740: 0x6738, 0x5E58: 0x5E50},
    "201": {0x9D98: 0x9CC0},
}

# file -> (inFAMOUS 2's images it serves, [(what the text must be, what it becomes, how many times)], modules whose names and addresses it holds)
FILES = {
    "edge223_native.c": (("223",), [
        ("#define EDGE_IMAGE 223", "#define EDGE_IMAGE 211", 1),
        ("#define DEC_TAB 0xF380u", "#define DEC_TAB 0xF3B0u", 1),
        ("#define IDX_TAB_LO 0xEB70u", "#define IDX_TAB_LO 0xEBA0u", 1),
        ("#define IDX_TAB_HI 0xF000u", "#define IDX_TAB_HI 0xF030u", 1),
        ("0x4000, 0xF6B0", "0x4000, 0xF750", 3),         # the module's end in the local store
        ("lq(ls, 0xE910)", "lq(ls, 0xE940)", 1),
        ("lq(ls, 0xE920)", "lq(ls, 0xE950)", 1),
        ("lq(ls, 0xE930)", "lq(ls, 0xE960)", 1),
        # characters are skinned here, on the CPU: the file that decides otherwise (edge223_lists_native.c) is not used
        ("int edge_gskin_default(void);", "static int edge_gskin_default(void) { return 0; }", 1)], ["223"]),
    "job216_bsp_native.c": (("216",), [("#define J220_IMAGE 216", "#define J220_IMAGE 222", 1)], ["216"]),
    "job216_lift_native.c": (("216", "213"), [
        ("#define J216L_IMAGE 216", "#define J216L_IMAGE 222", 1),
        ("#define J213_IMAGE  213", "#define J213_IMAGE  210", 1),
        # its plane test word for word as the game computes it (the other form differs in the last bit): 1.5 changes no result
        ('s_9df8_exact = e && e[0] == \'1\';', 's_9df8_exact = !(e && e[0] == \'0\');', 1),
        # 0x103B8 / 0x10C88 are off by default in inFAMOUS 2 too (exact, but slower than the lifted code): left out
        ('#include "job216_lift_gen213.inc"\n', "", 1),
        ("    { J213_IMAGE,  0x103B8u,", "    // { J213_IMAGE,  0x103B8u,", 1),
        ("    { J213_IMAGE,  0x10C88u,", "    // { J213_IMAGE,  0x10C88u,", 1),
        ("void jobmod_8fd02a060da4_ef430_spu_func_000103B8", "// void jobmod_8fd02a060da4_ef430_spu_func_000103B8", 1),
        ("void jobmod_8fd02a060da4_ef430_spu_func_00010C88", "// void jobmod_8fd02a060da4_ef430_spu_func_00010C88", 1),
        ("static int e103b8(", "// static int e103b8(", 1),
        ("static int e10c88(", "// static int e10c88(", 1),
        ("    spu_native_register(J213_IMAGE, 0x103B8u", "    // spu_native_register(J213_IMAGE, 0x103B8u", 1),
        ("    spu_native_register(J213_IMAGE, 0x10C88u", "    // spu_native_register(J213_IMAGE, 0x10C88u", 1)], ["216", "213"]),
    "job216_lift_gen216.inc": (("216",), [], ["216"]),
    "nx_job211_native.c": (("211",), [("#define J211_IMAGE 211", "#define J211_IMAGE 217", 1)], []),
    "nx_job212_native.c": (("212", "210"), [("{ { 212, 0x701Cu }, { 210, 0x698Cu } }", "{ { 218, 0x701Cu }, { 216, 0x698Cu } }", 1)], []),

    "job201_noise_native.c": (("201",), [
        ("const uint32_t P = 0xB1D0u;", "const uint32_t P = 0xB0F0u;", 1),      # the data 0xE0 lower
        ("0xB710u + 16u", "0xB630u + 16u", 1),
        ("ls + 0xB0C0", "ls + 0xAFE0", 1)], ["201"]),
    "job218_native.c": (("218",), [
        ("#define J218_IMAGE  218", "#define J218_IMAGE  224", 1),
        ("LDQ(ls, 0x1E250u)", "LDQ(ls, 0x1E240u)", 1)], ["218"]),
    "job218_clip_native.c": (("218",), [("spu_native_register(218,", "spu_native_register(224,", 1)], ["218"]),
    "job218_ops_native.c": (("218",), [("#define J218_IMAGE 218", "#define J218_IMAGE 224", 1)], ["218"]),
    "native_218.c": (("218",), [("#define ANIM_IMAGE 218", "#define ANIM_IMAGE 224", 1)], ["218"]),
    "job217_lift_native.c": (("217",), [("#define J217_IMAGE 217", "#define J217_IMAGE 203", 1)], ["217"]),
}
HEADERS = ("nat_v2.h", "native_float.h", "spu_avx2.h", "spu_trace_c.h", "job218_ops_c.h", "job217_vec.inc")

# bytes a routine relies on, in this game's module: (module, address, bytes)
CONST = [
    ("216", 0xA440, bytes(range(4, 20))),
    ("216", 0xA450, bytes(range(8, 24))),
    ("216", 0xA5A0, bytes([4, 5, 6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 0, 1, 2, 3])),
    ("223", 0xE940, bytes.fromhex("FFFFFFFBFFFFFFFE0000000000000000")),
    ("218", 0x1E240, bytes.fromhex("0000000000000000000000003f800000")),
    ("201", 0xAFE0, bytes.fromhex("bf800000000000000000000000000000")),
]


def fail(msg):
    sys.exit("fob_natives: " + msg)


def convert(name, text, rules, mods):
    for old, new, n in rules:
        if text.count(old) != n:
            fail("%s: %d of %d places with %r: the shared file changed" % (name, text.count(old), n, old))
        text = text.replace(old, new)
    for m in mods:
        old, new, _ = MOD[m]
        table = ADDR[m]

        def sym(x):
            a = int(x.group(1), 16)
            return "%s_spu_func_%08X" % (new, table.get(a, a))
        text = re.sub(old + r"_spu_func_([0-9A-F]{8})\b", sym, text)
        if m == "218":       # job218_ops_native.c pastes the address into the name: LIFTED(0000A420), LF(0000A420)
            text = re.sub(r"\b(LIFTED|LF)\(([0-9A-F]{8})\)",
                          lambda x: "%s(%08X)" % (x[1], table.get(int(x[2], 16), int(x[2], 16))), text)
            text = text.replace(old + "_spu_func_##a", new + "_spu_func_##a")
        # addresses as numbers: `0x4D80u` with the suffix, code lines only (comments keep inFAMOUS 2's); once each,
        # so a new address that equals another old one is not converted twice
        if table:
            pat = re.compile(r"\b0x(%s)u\b" % "|".join("%X" % a for a in table))
            text = "\n".join(ln if ln.lstrip().startswith(("*", "/*")) else
                             pat.sub(lambda x: "0x%Xu" % table[int(x[1], 16)], ln) for ln in text.split("\n"))
    return "/* made by tools/fob_natives.py from natives/spu/%s for Festival of Blood: do not edit */\n%s" % (name, text)


def main(argv):
    if len(argv) != 5:
        fail("usage: fob_natives.py <natives/spu> <lift's spu folder> <out> <natives.txt>")
    src, spu, out = (os.path.abspath(a) for a in argv[1:4])
    lifted = {}
    hooks = {}                       # this game's module -> the addresses natives.txt hooks
    with open(argv[4], encoding="utf-8") as f:
        for ln in f:
            w = ln.split("#")[0].split()
            if w:
                hooks.setdefault(w[0], []).extend(w[1:])
    used = {m for m, (_, mod, _) in MOD.items() if mod in hooks}
    odd = set(hooks) - {MOD[m][1] for m in used}
    if odd:
        fail("natives.txt names a module without a row in MOD: " + ", ".join(sorted(odd)))

    def funcs(mod):
        if mod not in lifted:
            with open(os.path.join(spu, mod, "spu_recomp.c"), encoding="utf-8", errors="replace") as f:
                lifted[mod] = set(re.findall(r"^void (%s_spu_func_[0-9A-F]{8})\(" % mod, f.read(), re.M))
        return lifted[mod]

    for m, a, want in CONST:
        if m not in used:
            continue
        with open(os.path.join(spu, "jobmods", MOD[m][1] + ".bin"), "rb") as f:
            f.seek(a - 0x4000)
            if f.read(len(want)) != want:
                fail("job module %s: other data at 0x%X" % (m, a))
    done = {}
    for name, (serves, rules, mods) in FILES.items():
        if not used & set(serves):
            continue
        with open(os.path.join(src, name), encoding="utf-8") as f:
            text = convert(name, f.read(), rules, mods)
        done[name] = text.replace('#include "simde-0.8.2/', '#include "%s/simde-0.8.2/' % src.replace("\\", "/"))
    if "217" in used:        # image 217's code is the lift's own with its small callees inlined: from this game's lift
        # (its group-entry lines left out: a call to the start of a function always has ctx->grp_entry == 0, and an entry in
        # the middle is taken in the lifted function before its native hook is asked)
        os.makedirs(out, exist_ok=True)
        lift = os.path.join(out, "lift217.tmp")
        with open(os.path.join(spu, MOD["217"][1], "spu_recomp.c"), encoding="utf-8", errors="replace") as f, \
                open(lift, "w", encoding="utf-8", newline="\n") as g:
            g.writelines(ln for ln in f if "if (__builtin_expect(ctx->grp_entry != 0, 0))" not in ln)
        parts = []
        for addr, cname, inl in INLINE_217:
            p = subprocess.run([sys.executable, "-I", os.path.join(src, "gen", "inline_lift.py"), lift, MOD["217"][1],
                                "%X" % addr, cname, ",".join("%X" % x for x in inl)], capture_output=True, text=True)
            if p.returncode:
                fail("inline_lift.py 0x%X: %s" % (addr, p.stderr.strip()))
            parts.append(p.stdout)
        os.remove(lift)
        done["job217_lift_gen.inc"] = "".join(parts)
    names = set(re.findall(r"\b(jobmod_[0-9a-f]+_e[0-9a-f]+_spu_func_[0-9A-F]{8})\b",
                           "\n".join(re.sub(r"/\*.*?\*/|//[^\n]*", "", t, flags=re.S) for t in done.values())))
    for n in sorted(names):
        if n not in funcs(n.split("_spu_func_")[0]):
            fail("no lifted function " + n)
    for mod, addrs in hooks.items():
        for a in addrs:              # <address>:<continuation> = a place inside a function: nothing to look up
            if ":" not in a and "%s_spu_func_%08X" % (mod, int(a, 16)) not in funcs(mod):
                fail("natives.txt: no lifted function %s in %s" % (a, mod))
    os.makedirs(out, exist_ok=True)
    for h in HEADERS:
        p = os.path.join(src, h)
        if os.path.isfile(p):
            with open(p, encoding="utf-8") as f:
                done[h] = f.read().replace('#include "simde-0.8.2/', '#include "%s/simde-0.8.2/' % src.replace("\\", "/"))
    for n in os.listdir(out):
        if n.endswith((".c", ".h", ".inc")) and n not in done:      # a module taken off the list again
            os.remove(os.path.join(out, n))
    for n, t in done.items():
        p = os.path.join(out, n)
        if not os.path.isfile(p) or open(p, encoding="utf-8").read() != t:     # untouched files keep their time
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(t)
    print("  native SPU routines for Festival of Blood (%s): %d files" % (", ".join(sorted(used)), len(done)))


# image 217: (this game's address, C name, callees to inline); inFAMOUS 2's list in natives/spu/job217_lift_gen.inc
INLINE_217 = [
    (0x46D0, "p46d0", (0x9340, 0x9198, 0x94A8, 0x97F0, 0x9830, 0x9860, 0x9AA8, 0x9BF8)),
    (0x6738, "p6740", (0x4078, 0x97F0, 0x9830, 0x9AA8, 0x9BF8)),
    (0x5E50, "p5e58", (0x4150, 0x9668)),
]
if __name__ == "__main__":
    main(sys.argv)
