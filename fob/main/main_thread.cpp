/* The game's main-thread functions that are PC code, and how they get into the game.
 *
 * (fob) From inFAMOUS 2's port (natives/main/main_thread.cpp, v0.7.0, MIT, Copyright (c) Sami Enazi and contributors):
 * its small leaves, the functions found in Festival of Blood for certain, at this game's addresses.
 *
 * The translated game has a slot at the entry of every function listed in fob/hooks.txt ([main]); the table below
 * fills them when the module is loaded. Off: PS3_PC_MAIN1=0 (the translated functions run), or a group: kGroups.
 * One at a time: PS3_PC_MAIN1_OFF=<address>[,<address>...] keeps those translated (to find a fault).
 * PS3_PC_MAIN1_CHECK=1 runs both versions of every call on the same input, compares what they return and write, times
 * them and prints a table every 10 seconds (2 = made-up input with special values first). The game then goes on with
 * the PC version's results.
 * PS3_PC_MAIN2_NANCHECK=1: the float results are looked at for NaN and infinity (nan_check.h). */
#include <stdio.h>
#include <stdlib.h>

#include "math3d.h"
#include "scene_nodes.h"
#include "game_functions.h"
#include "math_leaves.h"
#include "small_leaves.h"
#include "nan_check.h"

extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);      /* a translated function that ends with a jump leaves the target here */

namespace game {

PC_INLINE void finishJumps(ppu_context* c)
{
    while (__builtin_expect(g_trampoline_fn != 0, 0)) {
        void (*next)(void*) = g_trampoline_fn;
        g_trampoline_fn = 0;
        next(c);
    }
}
void call(ppu_context* c, Method m, uint32_t returnAddress)
{
    const uint64_t toc = c->gpr[2];
    c->gpr[2] = m.toc;
    c->ctr = m.code;
    c->lr = returnAddress;
    const uint64_t e = __atomic_load_n(&g_ppu_icall_tbl[(m.code >> 2) & 8191u], __ATOMIC_RELAXED);
    if (__builtin_expect((uint32_t)(e >> 32) == m.code, 1))
        ((void (*)(ppu_context*))(void*)((const char*)(const void*)function_table + (int32_t)(uint32_t)e))(c);
    else
        ps3_indirect_call(c);
    finishJumps(c);
    c->gpr[2] = toc;
}
/* the game's own version, from its hook */
static void runGame(ppu_context* c, ppu_hook_body body)
{
    body(c);
    finishJumps(c);
}

/* What a function gives back, for the check: r3, v2, f1, and memory at (argument register + offset).
 * IF_NONZERO: the memory is written only when r3 comes back nonzero. BLOCK: a check of its own (checkCopy).
 * XYZ: v2 is a point or a move; its w is the caller's own word carried through. */
enum : uint32_t { RET_INT = 1, RET_VEC = 2, RET_FLOAT = 4, BLOCK = 16, INTS = 256, IF_NONZERO = 131072, XYZ = 524288 };
struct Output { uint8_t reg; uint16_t offset, bytes; };          /* bytes 0 = none */
struct PcFunction {
    uint32_t address;
    void (*pc)(ppu_context*);
    const char* name;
    uint32_t returns;
    Output out[3];
    bool (*attempt)(ppu_context*);                               /* instead of pc: false = this call is the game's own */
    uint8_t group;                                               /* its switch: kGroups */
};
/* the groups, each with a switch of its own (0 = its functions run translated) */
static const char* const kGroups[] = {"PS3_PC_NODES", "PS3_PC_MATH2", "PS3_PC_LEAVES2", "PS3_PC_MEMCOPY"};

static const PcFunction kFunctions[] = {
#define M(reg, offset, bytes) {reg, offset, bytes}
    {0x004DC340, node_get_local_matrix,       "node_get_local_matrix",       0,                       {M(3, 0, 64)},                   0, 0},
    {0x004DBD18, node_get_world_matrix,       "node_get_world_matrix",       0,                       {M(3, 0, 64)},                   0, 0},
    {0x004DBE54, node_update_world_matrix,    "node_update_world_matrix",    0,                       {M(3, 0xB0, 64)},                0, 0},
    {0x004DB6E4, node_get_position,           "node_get_position",           RET_VEC,                 {},                              0, 0},
    {0x004DF504, node_change_space,           "node_change_space",           RET_VEC,                 {},                              0, 0},
    {0x004D7830, body_get_motion,             "body_get_motion",             0,                       {M(3, 0, 64)},                   0, 0},
    {0x004DC1F4, node_get_motion,             "node_get_motion",             0,                       {M(3, 0, 64)},                   0, 0},
    {0x004DE500, node_spin_of_motion,         "node_spin_of_motion",         RET_VEC,                 {},                              0, 0},
    {0x004DD354, node_get_spin,               "node_get_spin",               RET_VEC,                 {},                              0, 0},
    {0x004DB8A4, node_get_velocity,           "node_get_velocity",           RET_VEC,                 {},                              0, 0},
    {0x004DD7A0, node_get_parent_rotation,    "node_get_parent_rotation",    0,                       {M(3, 0, 64)},                   0, 0},
    {0x004D8324, body_move,                   "body_move",                   0,                       {M(3, 0x40, 16), M(3, 0x60, 16)}, 0, 0},
    {0x004D7DAC, body_turn,                   "body_turn",                   0,                       {M(3, 0x50, 16), M(3, 0x70, 16)}, 0, 0},
    {0x004D9C50, body_step_free,              "body_step_free",              0,                       {M(4, 0x40, 64)},                0, 0},
    {0x0051B67C, matrix_orthonormalize,       "matrix_orthonormalize",       0,                       {M(3, 0, 64)},                   0, 0},
    {0x0051B458, matrix_is_rotation,          "matrix_is_rotation",          RET_INT,                 {},                              0, 0},
    {0x0051CAA0, matrix_decompose,            "matrix_decompose",            0,                       {M(4, 0, 16), M(5, 0, 64), M(6, 0, 16)}, 0, 0},
    {0x005211E0, quat_from_rotation_vector,   "quat_from_rotation_vector",   RET_VEC,                 {},                              0, 0},
    {0x0051BC58, matrix_from_rotation_vector, "matrix_from_rotation_vector", 0,                       {M(3, 0, 64)},                   0, 0},
    {0x0051B9E4, matrix_from_axis_angle,      "matrix_from_axis_angle",      0,                       {M(3, 0, 64)},                   0, 0},
    {0x0065AC10, 0,                           "memory_copy",                 BLOCK,                   {},                              memory_copy, 3},
    {0x00656B40, 0,                           "fmod_float",                  RET_FLOAT,               {},                              fmod_float, 1},
    {0x006565B0, atan2_float,                 "atan2_float",                 RET_FLOAT,               {},                              0, 1},
    {0x00656AC0, floor_float,                 "floor_float",                 RET_FLOAT,               {},                              0, 1},
    {0x0065831C, float_drop_fraction,         "float_drop_fraction",         RET_INT,                 {M(3, 0, 4)},                    0, 1},
    {0x005243F0, float_to_half,               "float_to_half",               RET_INT,                 {},                              0, 1},
    {0x00525218, sin_cos_clamped,             "sin_cos_clamped",             RET_FLOAT,               {M(4, 0, 4), M(5, 0, 4)},        0, 1},
    {0x00525324, quadratic_roots,             "quadratic_roots",             RET_INT | IF_NONZERO,    {M(6, 0, 8)},                    0, 1},
    {0x005253C4, 0,                           "travel_with_accel",           RET_FLOAT,               {M(9, 0, 4)},                    travel_with_accel, 1},
    {0x00521568, 0,                           "move_toward_point",           RET_VEC | XYZ,           {},                              move_toward_point, 1},
    {0x00516760, triangle_plane,              "triangle_plane",              RET_INT | IF_NONZERO,    {M(3, 0, 16)},                   0, 1},
    {0x00516924, plane_through_points,        "plane_through_points",        RET_INT | IF_NONZERO,    {M(9, 0, 16)},                   0, 1},
    {0x00522C7C, closest_point_on_line_xy,    "closest_point_on_line_xy",    0,                       {M(10, 0, 4), M(9, 0, 16)},      0, 1},
    {0x00521708, closest_point_on_segment_xy, "closest_point_on_segment_xy", 0,                       {M(10, 0, 4), M(9, 0, 16)},      0, 1},
    {0x0052197C, circle_tangent_point_xy,     "circle_tangent_point_xy",     RET_INT | IF_NONZERO,    {M(9, 0, 16)},                   0, 1},
    {0x0060A448, log10_fast,                  "log10_fast",                  RET_FLOAT,               {},                              0, 2},
    {0x000336EC, matrix_inverse_from_columns, "matrix_inverse_from_columns", RET_INT,                 {M(3, 0, 64)},                   0, 2},
    {0x005B3BFC, curve_table_sample,          "curve_table_sample",          RET_FLOAT,               {},                              0, 2},
    {0x00524B80, remap_clamped,               "remap_clamped",               RET_FLOAT,               {},                              0, 2},
    {0x0051B044, matrix_longest_axis,         "matrix_longest_axis",         RET_FLOAT,               {},                              0, 2},
    {0x0051F830, closest_point_on_segment,    "closest_point_on_segment",    0,                       {M(10, 0, 4), M(9, 0, 16)},      0, 2},
    {0x0051FD30, closest_point_on_line,       "closest_point_on_line",       0,                       {M(10, 0, 4), M(9, 0, 16)},      0, 2},
    {0x0065854C, 0,                           "float_exp_scaled",            RET_INT | RET_FLOAT,     {M(3, 0, 4)},                    float_exp_scaled, 2},
    {0x0051B1BC, matrices_close,              "matrices_close",              RET_INT,                 {},                              0, 2},
    {0x004B2EC4, 0,                           "box_in_plane_tree",           RET_INT,                 {},                              box_in_plane_tree, 2},
    {0x005818A8, job_array_size_kb,           "job_array_get_size_kb",       RET_INT,                 {},                              0, 0},
#undef M
};
enum { kCount = (int)(sizeof kFunctions / sizeof kFunctions[0]) };

/* ---- the check ------------------------------------------------------------------------------------------- */
struct Tally {
    uint64_t calls, off, beyond, nans, ticksGame, ticksPc;
    double worst;
    int shown;
};
static Tally s_tally[kCount];
static uint64_t s_nextReport;
static __thread int s_inside;      /* 1 / 2 = inside the check of a call, its translated / its PC pass: calls made there follow */

static uint32_t s_random = 2463534242u;
static uint32_t rnd() { s_random ^= s_random << 13; s_random ^= s_random >> 17; s_random ^= s_random << 5; return s_random; }

/* the memory a call writes: the table's, and what hangs on a pointer */
struct Region { Addr at; uint32_t bytes; };
struct Results { uint32_t bytes; uint64_t r3; uint8_t v2[16]; double f1; uint8_t mem[1024]; };
static Results s_before, s_game, s_pc;                          /* one check at a time (s_busy) */
static int s_busy;

static int regions(const PcFunction& f, const ppu_context* at, Region* r)
{
    int n = 0;
    for (const Output& o : f.out)
        if (const Addr base = o.bytes ? (Addr)at->gpr[o.reg] : 0) r[n++] = Region{base + o.offset, o.bytes};
    return n;
}
static void keep(const Region* r, int n, const ppu_context* after, Results* k)
{
    k->bytes = 0;
    for (int i = 0; i < n; i++)
        if (k->bytes + r[i].bytes <= sizeof k->mem) { memcpy(k->mem + k->bytes, vm_base + r[i].at, r[i].bytes); k->bytes += r[i].bytes; }
    k->r3 = after->gpr[3];
    memcpy(k->v2, &after->vr[2], 16);
    k->f1 = after->fpr[1];
}
static void putBack(const Region* r, int n, const Results& k)
{
    uint32_t p = 0;
    for (int i = 0; i < n; i++)
        if (p + r[i].bytes <= sizeof k.mem) { memcpy(vm_base + r[i].at, k.mem + p, r[i].bytes); p += r[i].bytes; }
}
static float hostFloat(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); v = __builtin_bswap32(v); float x; memcpy(&x, &v, 4); return x; }

/* one vector: the largest difference against the vector's own size (at least 0.01) */
static void compareVec(const uint8_t* a, const uint8_t* b, double* worst, int* nan, int lanes = 4)
{
    double size = 0.01, diff = 0;
    for (int i = 0; i < lanes; i++) {
        const float x = hostFloat(a + 4 * i), y = hostFloat(b + 4 * i);
        const bool nx = __builtin_isnan(x) || __builtin_isinf(x), ny = __builtin_isnan(y) || __builtin_isinf(y);
        if (nx || ny) { if (nx != ny) *nan = 1; continue; }
        const double ax = __builtin_fabs((double)x), d = __builtin_fabs((double)x - (double)y);
        if (ax > size) size = ax;
        if (d > diff) diff = d;
    }
    if (diff / size > *worst) *worst = diff / size;
}

/* How far does the translated function itself move when its input changes in the last bit? Speeds come out of the
 * small difference of large numbers (places far from the origin, two palettes 1/60 s apart), so both versions round
 * a different way there. A difference well above this one would be a mistake ("beyond"). */
static void wobble(Addr a, uint32_t bytes)
{
    for (uint32_t p = 0; p < bytes; p += 4) {
        const uint32_t v = load32(a + p), e = (v >> 23) & 0xFFu;
        if (e && e != 0xFFu) store32(a + p, v + (rnd() % 3u) - 1u);
    }
}
static int inputs(const PcFunction& f, const ppu_context* at, Region* r)
{
    int n = 0;
    const bool fourth = f.address == 0x004DC1F4 || f.address == 0x004DC340 || f.address == 0x004DBD18 || f.address == 0x004DD7A0;
    const Addr nodes[2] = {(Addr)at->gpr[fourth ? 4 : 3], f.address == 0x004DF504 ? (Addr)at->gpr[4] : 0};
    for (Addr node : nodes) {
        for (int up = 0; node && up < 3; up++, node = load32(node + 0x1C)) {
            r[n++] = Region{node + 0x70, 128};
            if (const Addr body = load32(node + 0xF4)) r[n++] = Region{body + 0x10, 32};
            if (const Addr joint = Node{node}.parentJointMatrix()) r[n++] = Region{joint, 64};
        }
    }
    return n;
}
static double sensitivity(const PcFunction& f, const ppu_context& entry, ppu_context* at, ppu_hook_body body, const Region* where, int n, const Results& before, const Results& game)
{
    static Results kept, moved;
    Region in[48];
    double most = 0;
    const bool node = f.address == 0x004DF504 || (f.address >= 0x004DA7BC && f.address < 0x004DE7BC);
    if (!node) return 0;                                         /* the others have no such differences */
    for (int go = 0; go < 12; go++) {
        ppu_context& c = *at;                                    /* the real context, not a copy: game_memory.h, "check passes" */
        c = entry;
        putBack(where, n, before);
        const int m = inputs(f, &entry, in);
        keep(in, m, &entry, &kept);
        for (int k = 0; k < m; k++) wobble(in[k].at, in[k].bytes);
        if (f.address == 0x004DF504) {                           /* the place it takes is in v2 */
            const Addr spare = ((Addr)entry.gpr[1] - 0x4000u) & ~15u;
            storeVec(spare, argVec(&entry, 2));
            wobble(spare, 12);
            returnVec(&c, loadVec(spare));
        }
        s_inside = 1;
        body(&c);
        s_inside = 0;
        keep(where, n, &c, &moved);
        putBack(in, m, kept);
        int nan = 0;
        for (uint32_t w = 0; w + 16 <= game.bytes; w += 16) compareVec(game.mem + w, moved.mem + w, &most, &nan);
        if (f.returns & RET_VEC) compareVec(game.v2, moved.v2, &most, &nan);
    }
    return most;
}

static void report()
{
    fprintf(stderr, "[main1-check] %-28s %10s %8s %8s %8s %10s %9s %9s\n", "function", "calls", "off", "beyond", "nan", "worst", "game ns", "pc ns");
    for (int i = 0; i < kCount; i++) {
        const Tally& t = s_tally[i];
        if (!t.calls) continue;
        const double n = (double)t.calls * 3.5;                 /* about: ticks of a 3.5 GHz clock */
        fprintf(stderr, "[main1-check] %-28s %10llu %8llu %8llu %8llu %10.2e %9.1f %9.1f\n", kFunctions[i].name, (unsigned long long)t.calls,
                (unsigned long long)t.off, (unsigned long long)t.beyond, (unsigned long long)t.nans, t.worst, (double)t.ticksGame / n, (double)t.ticksPc / n);
    }
    fflush(stderr);
}
static void run(const PcFunction& f, ppu_context* c, ppu_hook_body body)
{
    if (f.attempt) { if (!f.attempt(c)) runGame(c, body); } else f.pc(c);
}

/* Runs the translated and the PC version on the same input and compares; c ends up as the PC version leaves it */
static void runBoth(int i, ppu_context* c, ppu_hook_body body, Tally& t, bool print)
{
    const PcFunction& f = kFunctions[i];
    const ppu_context entry = *c;
    const uint32_t serial = load32(kTransformSerial);
    Region where[8];
    const int n = regions(f, &entry, where);
    Results &before = s_before, &game = s_game, &pc = s_pc;
    keep(where, n, c, &before);
    const bool pcFirst = t.calls & 1;                            /* the second one finds the data in the cache: take turns */
    uint64_t t0, t1;
    for (int pass = 0; pass < 2; pass++) {
        const bool runPc = pcFirst ? pass == 0 : pass == 1;
        if (pass) { *c = entry; putBack(where, n, before); store32(kTransformSerial, serial); }
        s_inside = runPc ? 2 : 1;
        t0 = __rdtsc();
        if (runPc) run(f, c, body); else runGame(c, body);
        t1 = __rdtsc();
        s_inside = 0;
        keep(where, n, c, runPc ? &pc : &game);
        if (runPc) t.ticksPc += t1 - t0; else t.ticksGame += t1 - t0;
    }
    double worst = 0;
    int nan = 0;
    if (f.returns & INTS) { if (memcmp(game.mem, pc.mem, game.bytes)) worst = 1; }
    else for (uint32_t w = 0; w + 4 <= game.bytes; w += 16) compareVec(game.mem + w, pc.mem + w, &worst, &nan, game.bytes - w >= 16 ? 4 : (int)(game.bytes - w) / 4);
    if (f.returns & RET_VEC) compareVec(game.v2, pc.v2, &worst, &nan);
    const uint32_t serialAfter = load32(kTransformSerial);
    double own = 0;
    if (worst > 1e-4) { const ppu_context last = *c; own = sensitivity(f, entry, c, body, where, n, before, game); *c = last; }
    const bool off = worst > 1e-4;
    store32(kTransformSerial, serialAfter);
    if (pcFirst || off) {                                        /* go on with the PC version's results */
        putBack(where, n, pc);
        c->gpr[3] = pc.r3; memcpy(&c->vr[2], pc.v2, 16); c->fpr[1] = pc.f1;
    }
    if ((f.returns & RET_INT) && (uint32_t)game.r3 != (uint32_t)pc.r3) worst = 1;
    if ((f.returns & RET_FLOAT)) {
        const double d = __builtin_fabs(game.f1 - pc.f1), x = __builtin_fabs(game.f1);
        if (d / (x > 0.01 ? x : 0.01) > worst) worst = d / (x > 0.01 ? x : 0.01);
    }
    t.calls++;
    if (nan) t.nans++;
    const bool beyond = worst > 1e-4 && worst > 6 * own;
    if (worst > 1e-4) t.off++;
    if (beyond) t.beyond++;
    if (worst > t.worst) t.worst = worst;
    if (!print || !(nan || beyond) || t.shown >= 6) return;
    t.shown++;
    fprintf(stderr, "[main1-check] %s(%08X, %08X, %08X) from %08X: off by %.2e (its own last-bit noise %.2e)%s\n", f.name, (uint32_t)entry.gpr[3], (uint32_t)entry.gpr[4],
            (uint32_t)entry.gpr[5], (uint32_t)entry.lr, worst, own, nan ? ", NaN on one side" : "");
    for (uint32_t w = 0; w + 16 <= game.bytes; w += 16) {
        double d = 0;
        int x = 0;
        compareVec(game.mem + w, pc.mem + w, &d, &x);
        if (d > 1e-4 || x || game.bytes <= 64)
            fprintf(stderr, "    +%04X game %12.5g %12.5g %12.5g %12.5g   pc %12.5g %12.5g %12.5g %12.5g\n", w, hostFloat(game.mem + w), hostFloat(game.mem + w + 4),
                    hostFloat(game.mem + w + 8), hostFloat(game.mem + w + 12), hostFloat(pc.mem + w), hostFloat(pc.mem + w + 4), hostFloat(pc.mem + w + 8), hostFloat(pc.mem + w + 12));
    }
    if (f.returns & RET_VEC)
        fprintf(stderr, "    game v2 %12.5g %12.5g %12.5g %12.5g   pc %12.5g %12.5g %12.5g %12.5g\n", hostFloat(game.v2), hostFloat(game.v2 + 4),
                hostFloat(game.v2 + 8), hostFloat(game.v2 + 12), hostFloat(pc.v2), hostFloat(pc.v2 + 4), hostFloat(pc.v2 + 8), hostFloat(pc.v2 + 12));
}

/* ---- made-up input (PS3_PC_MAIN1_CHECK=2): a node with a parent, a pivot and a body, filled at random and with
 * the values that break math: 0, -0, denormals, NaN, infinity, huge and tiny numbers; output = input where a
 * function takes both. Runs for all functions at the first call of one, below the caller's stack. */
static float between(float lo, float hi) { return lo + (hi - lo) * (float)(rnd() & 0xFFFFFFu) / 16777215.0f; }
static Vec randomVec(float size) { return _mm_setr_ps(between(-size, size), between(-size, size), between(-size, size), between(-1, 1)); }
static void breakVec(Addr a)                                     /* one number of the vector becomes a special one */
{
    static const uint32_t special[] = {0, 0x80000000u, 1, 0x00400000u, 0x807FFFFFu, 0x7FC00000u, 0x7F800000u, 0xFF800000u, 0x7F000000u, 0x00800000u, 0x1E3CE508u};
    store32(a + 4 * (rnd() & 3), special[rnd() % (sizeof special / 4)]);
    if (!(rnd() & 3)) storeVec(a, zero());
}
static void selfTest(int i, ppu_context* real, ppu_hook_body body)
{
    const PcFunction& f = kFunctions[i];
    if (f.group || (f.returns & BLOCK)) return;
    const ppu_context saved = *real, *from = &saved;
    ppu_context& c = *real;                                      /* the real context, put back at the end: game_memory.h, "check passes" */
    const Addr base = ((Addr)from->gpr[1] - 0x3000u) & ~0xFFu;
    const Addr node = base, pivot = base + 0x200, parent = base + 0x300, joints = base + 0x500, body1 = base + 0x700, out = base + 0x800,
               table = base + 0x900, codes = base + 0xA00, in = base + 0xB00;
    for (int special = 0; special < 2; special++) {
        Tally t = Tally();
        for (int n = 0; n < 20000; n++) {
            for (Addr a = base; a < base + 0xC00; a += 16) storeVec(a, zero());
            store32(codes, 0x004DC340); store32(codes + 4, (uint32_t)from->gpr[2]);
            store32(codes + 8, 0x004DC1F4); store32(codes + 12, (uint32_t)from->gpr[2]);
            store32(table + 0x54, codes); store32(table + 0x64, codes + 8);
            for (int which = 0; which < 2; which++) {
                const Addr a = which ? parent : node;
                const Vec q = normalize4(randomVec(1));
                store32(a, table);
                store32(a + 0x14, pivot);
                storeVec(a + 0x70, _mm_setr_ps(between(0.2f, 3), between(0.2f, 3), between(0.2f, 3), 0));
                storeVec(a + 0x80, q);
                storeVec(a + 0x90, randomVec(2000));
            }
            storeVec(pivot + 0x70, randomVec(50)); storeVec(pivot + 0x80, randomVec(50));
            for (int j = 0; j < 4; j++) {
                Mat4 m = rotationScale(normalize4(randomVec(1)), _mm_set1_ps(between(0.5f, 2)));
                if (rnd() & 1) m = orthonormalize(m);
                m.pos = w1(randomVec(20000));
                storeMat4(joints + 64u * (uint32_t)j, m);
            }
            storeMat4(in, loadMat4(joints + 64));
            if (rnd() & 1) storeVec(in + 16, add(loadVec(in + 16), mul(loadVec(in), splat(between(-1, 1)))));   /* a skewed one */
            store32(parent + 0xF8, joints);
            if (rnd() & 3) { store32(node + 0x1C, parent); vm_base[node + 0x64] = (rnd() & 3) != 0; }
            store32(node + 0x60, (rnd() % 4u) - 1u);
            store32(node + 0xF4, rnd() & 1 ? body1 : 0);
            store32(body1 + 4, node);
            for (Addr a = body1 + 0x10; a <= body1 + 0x20; a += 16) storeVec(a, randomVec(30));
            c = *from;
            c.gpr[1] = base - 0x100;
            Vec v = rnd() & 7 ? randomVec(rnd() & 1 ? 3 : 0.001f) : zero();
            if (f.address == 0x0051B9E4) v = normalize3(v);
            returnVec(&c, v);                                    /* v2 is the argument, too */
            c.fpr[1] = between(-7, 7);
            if (special) {
                static const uint16_t at[] = {0x70, 0x80, 0x90, 0x270, 0x280, 0x500, 0x510, 0x520, 0x530, 0x540, 0x550, 0x560, 0x570, 0x710, 0x720, 0xB00, 0xB10, 0xB20, 0xB30};
                for (uint32_t k = rnd() % 3u; k < 3; k++) breakVec(base + at[rnd() % (sizeof at / 2)]);
                const Addr tmp = base + 0xB80;
                storeVec(tmp, v);
                if (rnd() & 1) breakVec(tmp);
                returnVec(&c, loadVec(tmp));
            }
            c.gpr[3] = out; c.gpr[4] = node; c.gpr[5] = 0; c.gpr[6] = 0;
            switch (f.address) {
            case 0x004DBE54: case 0x004DB6E4: case 0x004DD354: case 0x004DB8A4: c.gpr[3] = node; break;
            case 0x004DF504: c.gpr[3] = rnd() & 3 ? node : 0; c.gpr[4] = rnd() & 3 ? parent : 0; break;   /* (fob) two nodes, or the world */
            case 0x004D7830: c.gpr[4] = body1; break;
            case 0x004DE500: c.gpr[3] = node; c.gpr[4] = in; break;
            case 0x004D8324: case 0x004D7DAC: c.gpr[3] = body1; break;
            case 0x004D9C50: c.gpr[4] = body1; break;
            case 0x0051B67C: c.gpr[3] = rnd() & 1 ? in : out; c.gpr[4] = in; break;
            case 0x0051B458: c.gpr[3] = rnd() & 1 ? in : joints; break;
            case 0x0051CAA0: c.gpr[3] = in; c.gpr[4] = rnd() & 1 ? out : 0; c.gpr[5] = rnd() & 3 ? out + 0x10 : 0; c.gpr[6] = rnd() & 1 ? out + 0x50 : 0; break;
            default: break;
            }
            runBoth(i, &c, body, t, true);
        }
        fprintf(stderr, "[main1-test] %-28s %-15s %6llu cases, off %llu, beyond its last-bit noise %llu, NaN on one side %llu, worst %.2e\n", f.name, special ? "special values" : "random", (unsigned long long)t.calls,
                (unsigned long long)t.off, (unsigned long long)t.beyond, (unsigned long long)t.nans, t.worst);
    }
    *real = saved;
}

/* ---- copies: every byte, and that nothing beside them is touched ---- */
static void checkCopy(int i, ppu_context* c, ppu_hook_body body)
{
    const PcFunction& f = kFunctions[i];
    Tally& t = s_tally[i];
    static uint8_t before[4096 + 32], pc[4096 + 32];
    const Addr to = (Addr)c->gpr[3];
    const uint32_t n = (uint32_t)c->gpr[5] + 32;
    const ppu_context entry = *c;
    t.calls++;
    if (c->gpr[5] > 4096 || to < 0x10010) { t.nans++; run(f, c, body); return; }
    memcpy(before, vm_base + to - 16, n);
    static uint8_t source[4096];
    memcpy(source, vm_base + entry.gpr[4], n - 32);
    uint64_t t0 = __rdtsc();
    const bool taken = f.attempt(c);
    uint64_t t1 = __rdtsc();
    if (!taken) { t.nans++; runGame(c, body); return; }
    t.ticksPc += t1 - t0;
    const uint64_t r3 = c->gpr[3];
    memcpy(pc, vm_base + to - 16, n);
    memcpy(vm_base + to, before + 16, n - 32);
    *c = entry;
    t0 = __rdtsc();
    runGame(c, body);
    t1 = __rdtsc();
    t.ticksGame += t1 - t0;
    if (r3 != c->gpr[3] || memcmp(pc + 16, vm_base + to, n - 32) || memcmp(pc, before, 16) || memcmp(pc + n - 16, before + n - 16, 16)) {
        /* another thread may write there, too; the PC version is right if it gave what it read */
        const bool right = !memcmp(pc + 16, source, n - 32);
        t.off++; if (!right) t.beyond++;
        uint32_t at = 0;
        while (at < n && pc[at] == vm_base[to - 16 + at]) at++;
        if (t.shown < 12) { t.shown++; fprintf(stderr, "[main1-check] %s(%08X, %08X, %u): not the same bytes from %d on; the PC version %s\n", f.name, to, (uint32_t)entry.gpr[4], n - 32, (int)at - 16, right ? "copied what was there" : "did NOT copy what was there"); }
    }
}


static int s_mode;                                               /* PS3_PC_MAIN1_CHECK */
/* the hooks: one small function per entry of the table */
template <int I> static void hookPc(ppu_context* c, ppu_hook_body body) { run(kFunctions[I], c, body); }
static ppu_hook_body* s_fetch;                                   /* selfTestAll: a hook called for its translated body only */
template <int I> static void hookCheck(ppu_context* c, ppu_hook_body body);
template <int I> struct Fetch {
    static void run(ppu_context* c)
    {
        ppu_hook_body body = 0;
        const ppu_context at = *c;
        s_fetch = &body;
        call(c, Method{kFunctions[I].address, (uint32_t)c->gpr[2]}, 0);
        s_fetch = 0;
        *c = at;
        if (body) selfTest(I, c, body);
        Fetch<I + 1>::run(c);
    }
};
template <> struct Fetch<kCount> { static void run(ppu_context*) {} };

static void checked(int i, ppu_context* c, ppu_hook_body body)
{
    const PcFunction& f = kFunctions[i];
    if (s_fetch) { *s_fetch = body; return; }
    if (s_inside) { if (s_inside == 2) run(f, c, body); else runGame(c, body); return; }
    if (__atomic_exchange_n(&s_busy, 1, __ATOMIC_ACQUIRE)) { run(f, c, body); return; }
    static bool tested;
    if (s_mode == 2 && !tested) { tested = true; Fetch<0>::run(c); }
    if (f.returns & BLOCK) checkCopy(i, c, body);
    else runBoth(i, c, body, s_tally[i], true);
    const uint64_t now = __rdtsc();
    if (now > s_nextReport) {
        if (s_nextReport) report();
        s_nextReport = now + 35000000000ull;
    }
    __atomic_store_n(&s_busy, 0, __ATOMIC_RELEASE);
}
template <int I> static void hookCheck(ppu_context* c, ppu_hook_body body) { checked(I, c, body); }

bool g_nanCheck;
void nanHitAt(int group, const char* fn, const char* field, Addr at, uint32_t bits)
{
    static int shown;
    if (__atomic_fetch_add(&shown, 1, __ATOMIC_RELAXED) < 60) fprintf(stderr, "[main2-nan] group %d %s: %s = %08X at %08X\n", group, fn, field, bits, at);
}

template <int I> struct Install {
    static int run(const char* off, const bool* groups)
    {
        bool skip = !groups[kFunctions[I].group];
        for (const char* p = off; p && *p;) {                    /* addresses without leading zeros count too */
            if (strtoul(p, 0, 16) == kFunctions[I].address) skip = true;
            while (*p && *p != ',') p++;
            if (*p) p++;
        }
        if (!skip) ppu_hook_set(kFunctions[I].address, s_mode ? hookCheck<I> : hookPc<I>);
        return !skip + Install<I + 1>::run(off, groups);
    }
};
template <> struct Install<kCount> { static int run(const char*, const bool*) { return 0; } };

static int install()
{
    const char* on = getenv("PS3_PC_MAIN1");
    if (on && on[0] == '0') return 0;
    const char* ck = getenv("PS3_PC_MAIN1_CHECK");
    s_mode = ck ? atoi(ck) : 0;
    const char* nc = getenv("PS3_PC_MAIN2_NANCHECK");
    g_nanCheck = nc && nc[0] == '1';
    bool groups[sizeof kGroups / sizeof kGroups[0]];
    for (unsigned g = 0; g < sizeof kGroups / sizeof kGroups[0]; g++) {
        const char* e = getenv(kGroups[g]);
        groups[g] = !(e && e[0] == '0');
    }
    const int n = Install<0>::run(getenv("PS3_PC_MAIN1_OFF"), groups);
    fprintf(stderr, "[main1] %d of the game's main-thread functions run as PC code%s\n", n, s_mode ? ", checked against the translated ones" : "");
    return 1;
}
static const int s_installed = install();

}   /* namespace game */
