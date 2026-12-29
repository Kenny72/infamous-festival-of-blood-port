/* fob_city.c -- the static city drawn by the graphics card (PS3_PC_CITY), the game's side for Festival of Blood
 * (NPUA80657 01.00). After inFAMOUS 2's pc_city_game.c and pc_walk.c (inFAMOUS 2 port v0.7.0, Sami Enazi, MIT); the
 * registry and the drawing are libs/video/pc_city*.
 *
 * 1. WHAT IS THE CITY. A cell of the scene keeps the instances that never move in a list of their own (cell +0x48: {array,
 * count, .., capacity}). What goes on that list is handed to the registry; it is taken back before it comes off or its
 * memory is freed. The writers of what an instance shows (hidden, shown, another material) tell the registry to look again;
 * any other writer is found by the registry's own guard, which compares every entry about once in two seconds.
 *
 * 2. WHO DRAWS IT. One decision per view and frame, made when the game asks for the view's culling: does the city draw in
 * this view, and as of which generation of the registry. Two things follow from it and from nothing else: what the culling
 * jobs 210 / 208 leave out (g_wws_cull_owned), and the city's place in the view's command stream, a token written where the
 * pass has its surface, bound and cleared (the picture: behind render group 1's opening; a sun-shadow cascade: in front of
 * its draw list). So a draw is made by exactly one of the two. A view without a decision is the game's, whole.
 *
 * PS3_PC_CITY=<0|1>, live from the F2 menu (pc_city_set_live); PS3_PC_CITY_SHADOW=0: the shadow maps stay the game's;
 * PS3_PC_WALK_LOG=0: no line of counts every 10 s. Not with the render thread's overlap (PS3_PC_RTHREAD=2): the next frame's
 * decisions would be made while this one's views are drawn. */
#include "../../runtime/ppu/ppu_context.h"
#include "../../include/ps3emu/ppu_hooks.h"
#include "../../include/ps3emu/ps3_settings.h"
#include "../spurs/wws_njob.h"
#include "../video/pc_city.h"
#include "../video/pc_city_cull.h"
#include "pc_walk_views.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef uint32_t u32;
typedef uint8_t u8;

extern uint8_t* vm_base;
extern unsigned char g_ppu_st_pmap[1u << 20];
void  ppu_store_pm_recheck(uint32_t ea, uint32_t n);
void  ppu_lean_st32(uint32_t ea, uint32_t v);
int   inf2_rthread_overlap(void);           /* inf2_rthread.c */
void* ps3_module_ppu_fn(uint32_t guest_addr);
void  rsx_draw_engine_city_mark(const struct city_cull_view* v);
void  fob_city_mark_run(u32 id);

/* ---- the game (inFAMOUS 2 v1.04 in brackets; fob/addresses.txt) ---- */
#define FN_ADD         0x00303428u  /* (2EC3F4) cell_add_static: r3 cell, r4 instance */
#define FN_REMOVE      0x003030A4u  /* (2EC070) cell_remove_static */
#define FN_CLEAR       0x003038E0u  /* (2EC8AC) cell_clear: unlinked or destroyed with what is still on its lists */
#define FN_GONE        0x0013F830u  /* (138288) an instance's destructor */
#define FN_HIDE        0x0013F530u  /* (137F88) the whole instance hidden */
#define FN_SHOW        0x0013F520u  /* (137F78) .. shown */
#define FN_HIDE_LIST   0x0013FC80u  /* (138668) entries by a list of numbers */
#define FN_SHOW_LIST   0x0013FCD4u  /* (13840C) */
#define FN_HIDE_MESH   0x0013FE40u  /* (138778) the entries of one mesh */
#define FN_SHOW_MESH   0x0013FF0Cu  /* (1387F0) */
#define FN_HIDE_ALL    0x0013F940u  /* (13886C) */
#define FN_HIDE_RANGE  0x0013FEB8u  /* (1388C8) */
#define FN_SHOW_RANGE  0x0013FDE8u  /* (13891C) */
#define FN_MATERIAL    0x0013FA58u  /* (1385D8) an entry's material: r3 instance, r4 entry */
#define FN_PLANES      0x00305240u  /* (2EE4F0) a view's border planes: r4 = view + 0x800 */
#define FN_KICKS       0x00304040u  /* (2ED354) a view's cull kicks: r3 light manager, r4 view, r5 type */
#define FN_GROUP1      0x000DBF98u  /* (D7404) render group 1 opens: the picture's surface, cleared */
#define FN_LIST        0x000D30A8u  /* (CE35C) an ungrouped draw list: r3 = view + 0x380 */
#define VT_CASCADE     0x009859B8u  /* (9449D0) the views' vtables: a sun-shadow cascade */
#define VT_MAIN        0x00995628u  /* (953BE8) the main view */
#define D_GCM_CONTEXT  0x009FE1D0u  /* (9AA764) -> gCellGcmCurrentContext: where the game writes its commands just now */
#define D_LIST_STATE   0x009EB58Cu  /* (9A1AE0) -> +0x30: the view whose draw list is being drawn */
#define D_RADII        0x00A27284u  /* (9DB384) the detail bands' radii */
#define D_HSCALE       0x00A22F60u  /* (9D7210) the height factor of a distance */
#define D_WORLD        0x00A22F74u  /* (9D7224) 20 bytes a world, +12: factor of the smallest size by distance */
#define D_WORLD_NOW    0x00ABD520u  /* (A6E1F0 + 0x6D0) the world the game is in */
#define D_VIEW_LIMITS  0x00789148u  /* (74A0F8) by view number + 1: how many near bands it leaves out; +0x14 its smallest size */

#define MAX_PLANES 16u
#define MARKS      64u              /* tokens on their way: one per decided view and frame */
#define TOKEN      0x43495459u      /* 'CITY': the token's first word (cellGcmSys.c) */
#define KEY(gen, pass) ((gen) << 1 | (pass))

typedef uint32_t __attribute__((aligned(1))) u32u;
static inline u32 R32(u32 ea) { return __builtin_bswap32(*(volatile const u32u*)(vm_base + ea)); }
static inline u32 r32(const u8* p) { u32 v; memcpy(&v, p, 4); return __builtin_bswap32(v); }
static inline float rf(const u8* p) { const u32 v = r32(p); float f; memcpy(&f, &v, 4); return f; }
static inline int sane(float f) { return f > -1.0e12f && f < 1.0e12f; }      /* (false for a NaN) */
static inline int gptr(u32 a) { return a >= 0x10000u && a < 0xC0000000u; }
static inline int pm_fast(u32 ea) { return __atomic_load_n(&g_ppu_st_pmap[ea >> 12], __ATOMIC_RELAXED) == 1u; }
static inline void W32(u32 ea, u32 v)       /* a guest store as the lean lift makes it (inf2_shadowcache.c) */
{
    if (__builtin_expect(pm_fast(ea), 1)) {
        *(volatile u32u*)(vm_base + ea) = __builtin_bswap32(v);
        __atomic_signal_fence(__ATOMIC_SEQ_CST);
        if (__builtin_expect(!pm_fast(ea), 0)) ppu_store_pm_recheck(ea, 4);
        return;
    }
    ppu_lean_st32(ea, v);
}
static int gf(u32 ea, float* f) { const u8* p = wws_pc_read(ea, 4); if (!p) return 0; *f = rf(p); return 1; }

/* ==== 1. what is the city ============================================================================================ */
enum { H_ADD, H_REMOVE, H_CLEAR, H_GONE, H_HIDE, H_SHOW, H_HIDE_LIST, H_SHOW_LIST, H_HIDE_MESH, H_SHOW_MESH, H_HIDE_ALL,
       H_HIDE_RANGE, H_SHOW_RANGE, H_MATERIAL, H_COUNT };
static ppu_hook_fn s_was[H_COUNT];
static void go_on(int h, ppu_context* c, ppu_hook_body body) { if (s_was[h]) s_was[h](c, body); else ppu_hook_call(c, body); }

static void hook_add(ppu_context* c, ppu_hook_body body)
{
    const u32 inst = (u32)c->gpr[4];
    go_on(H_ADD, c, body);
    if (gptr(inst)) pc_city_src_attach(inst);
}
static void hook_remove(ppu_context* c, ppu_hook_body body) { pc_city_src_detach((u32)c->gpr[4]); go_on(H_REMOVE, c, body); }
static void hook_clear(ppu_context* c, ppu_hook_body body)
{
    const u32 cell = (u32)c->gpr[3];
    if (gptr(cell)) {
        const u32 a = R32(cell + 0x48u), n = R32(cell + 0x4Cu);
        if (gptr(a) && n <= 65536u && gptr(a + 4u * n)) for (u32 i = 0; i < n; i++) pc_city_src_detach(R32(a + 4u * i));
    }
    go_on(H_CLEAR, c, body);
}
static void hook_gone(ppu_context* c, ppu_hook_body body) { pc_city_src_detach((u32)c->gpr[3]); go_on(H_GONE, c, body); }

/* what moves is never registered: its byte +0x58 answers for the many calls that are not about the city */
static inline void changed(u32 inst) { if (gptr(inst) && vm_base[inst + 0x58u] == 1u) pc_city_src_touch(inst); }
#define WRITER(name, h) static void name(ppu_context* c, ppu_hook_body body) { const u32 i = (u32)c->gpr[3]; go_on(h, c, body); changed(i); }
WRITER(hook_hide, H_HIDE)
WRITER(hook_show, H_SHOW)
WRITER(hook_hide_list, H_HIDE_LIST)
WRITER(hook_show_list, H_SHOW_LIST)
WRITER(hook_hide_mesh, H_HIDE_MESH)
WRITER(hook_show_mesh, H_SHOW_MESH)
WRITER(hook_hide_all, H_HIDE_ALL)
WRITER(hook_hide_range, H_HIDE_RANGE)
WRITER(hook_show_range, H_SHOW_RANGE)
WRITER(hook_material, H_MATERIAL)

/* ==== 2. who draws it ================================================================================================= */
typedef struct { u32 view, n; int good; float p[MAX_PLANES][4]; } planes_t;
typedef struct { volatile u32 id; struct city_cull_view v; } mark_t;
typedef struct { float cam[3], hscale, minsize2, ratio; } limits_t;
static struct {
    ppu_hook_fn prev_planes, prev_kicks, prev_group1, prev_list;
    int log, shadows;
    planes_t pl[16]; u32 pl_next;
    u32 views[2][16], nviews[2], gen[2];    /* gen: the registry's generation this frame's views are built for */
    pwv_table dec;                          /* the views with a decision */
    mark_t mark[MARKS]; u32 mark_id;
    volatile u32 n_lost, n_run;
    u32 calls, n_views, n_marks, n_nomark, n_game, n_noplanes;
    time_t t_last;
} S;

static int city_owns(u32 entry, u32 key) { return pc_city_owns_at(entry, key & 1u, key >> 1); }
static u32 key_of_view(u32 view) { return pwv_key(&S.dec, view); }          /* the culling jobs' threads */

/* ---- the view's border planes ---- *
 * P = view + 0x800: count at +0x2C, from +0x90 nodes of 32 bytes {plane, back, front}: a chain, back 0 (outside), front 1
 * (the next one). A job writes the whole occluder tree over them later, so they are copied before it is kicked. */
static planes_t* planes_of(u32 view)
{
    for (u32 i = 0; i < 16u; i++) if (S.pl[i].view == view) return &S.pl[i];
    return NULL;
}
static void planes_read(u32 view)
{
    planes_t* t = planes_of(view);
    if (!t) { t = &S.pl[S.pl_next++ & 15u]; t->view = view; }
    t->good = 0;
    const u32 P = view + 0x800u;
    const u8* h = wws_pc_read(P, 0x30u);
    const u32 n = h ? r32(h + 0x2C) : 0;
    if (!n || n > MAX_PLANES) return;
    const u8* p = wws_pc_read(P + 0x90u, 32u * n);
    if (!p) return;
    for (u32 i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) t->p[i][k] = rf(p + 32u * i + 4 * k);
        const float* q = t->p[i];
        const float len = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
        if (!(len > 0.96f && len < 1.04f) || !sane(q[3]) || r32(p + 32u * i + 16u) || (i + 1u < n && r32(p + 32u * i + 20u) != 1u)) return;
    }
    t->n = n; t->good = 1;
}
static void hook_planes(ppu_context* c, ppu_hook_body b)
{
    const u32 P = (u32)c->gpr[4];
    if (c->thread_id == 1 && gptr(P)) planes_read(P - 0x800u);
    if (S.prev_planes) S.prev_planes(c, b); else ppu_hook_call(c, b);
}

/* ---- the view, as the game puts it into its culling jobs' headers ---- *
 * fade: the view's factor on the detail radii. *exact: the city's culling can say all of this view's rules */
extern uint32_t g_j210_shadow_lod_k;        /* job210.c: PS3RECOMP_SHADOW_LOD, float bits, 0 = not read yet */
static int view_read(u32 view, u32 type, limits_t* o, float* fade, float* fade_zero, int* exact)
{
    /* idx: -1 .. 3 (the cascades'); the game's two tables have five entries, the first one for -1 */
    const u8* w = wws_pc_read(view + 0x284u, 0x70u);
    if (!w) return 0;
    const u32 idx = r32(w), eye = r32(w + 0x2F0 - 0x284);
    if (!gptr(eye) || idx + 1u > 4u) return 0;
    const u8* cam = wws_pc_read(eye + 0x89F0u, 16), *radii = wws_pc_read(D_RADII, 28), *lim = wws_pc_read(D_VIEW_LIMITS + 4u * (idx + 1u), 0x18), *now = wws_pc_read(D_WORLD_NOW, 4);
    const float tan_ = rf(w + 0x2A8 - 0x284);
    float wide, a;
    if (!cam || !radii || !lim || !now || !gf(eye + 0x2B0u, &wide) || !gf(D_HSCALE, &o->hscale)) return 0;
    const u32 world = r32(now);
    const float size = rf(lim + 0x14);
    if (world > 15u || !gf(D_WORLD + 20u * world + 12u, &a)) return 0;
    for (int k = 0; k < 3; k++) { o->cam[k] = rf(cam + 4 * k); if (!sane(o->cam[k])) return 0; }
    if (!(wide > 0.f && wide < 1e6f)) return 0;                 /* (a NaN radius would hide everything) */
    if (!(o->hscale >= 0.f && o->hscale < 1e6f) || !(size >= 0.f && size < 1e9f) || !(tan_ > -1e6f && tan_ < 1e6f) || !(a > -1e6f && a < 1e6f)) return 0;
    o->minsize2 = size * size;
    o->ratio = (a * tan_) * (a * tan_);
    /* the city's culling has a rule for the radii, all of them scaled alike, for the smallest object and for the detail bands
     * a far shadow map leaves out. It has none for the ratio. (inFAMOUS 2's port narrows the cascades' radii again when
     * Detail distance is above normal; the jobs here do not, see fob/addresses.txt 009449D0, so the city does not either) */
    const int32_t skip = (int32_t)r32(lim);
    *fade = wide; *fade_zero = 0.f; *exact = o->ratio <= 0.f;
    if (skip >= 7) *exact = 0; else if (skip > 0) *fade_zero = rf(radii + 4 * skip);
    if (!sane(*fade_zero)) return 0;
    if (type == 2u) {                                           /* Far shadow detail (PS3RECOMP_SHADOW_LOD), as job 210 */
        const u32 v = __atomic_load_n(&g_j210_shadow_lod_k, __ATOMIC_ACQUIRE); float k; memcpy(&k, &v, 4);
        if (v && k > 1.f && k < 1e6f) o->minsize2 *= k;
    }
    return 1;
}
/* the view as the city's culling takes it. The pass's matrix and camera: what job 204 gets, view + 0x480 / + 0x4C0 */
static int mark_view(u32 view, u32 pass, u32 key, const limits_t* w, const planes_t* t, float fade, float fade_zero, struct city_cull_view* v)
{
    memset(v, 0, sizeof *v);
    const u8* m = wws_pc_read(view + 0x480u, 0x50u);
    if (!m) return 0;
    for (int k = 0; k < 16; k++) { v->vp[k] = rf(m + 4 * k); if (!sane(v->vp[k])) return 0; }
    for (int k = 0; k < 3; k++) { v->cam[k] = rf(m + 0x40 + 4 * k); v->eye[k] = w->cam[k]; if (!sane(v->cam[k])) return 0; }
    v->hscale = w->hscale; v->fade_scale = fade;
    v->min_size = sqrtf(w->minsize2 > 0.f ? w->minsize2 : 0.f); v->fade_zero = fade_zero;
    v->pass = pass;
    v->flags = pass == CITY_PASS_MAIN ? CITY_VIEW_OCCLUSION | CITY_VIEW_STENCIL : CITY_VIEW_NODEPTHCUT;     /* (casters in front of a map are clamped) */
    if (pass == CITY_PASS_SHADOW && t)                          /* its border is narrower than its map; any few of the planes are right */
        for (; v->nplane < t->n && v->nplane < CITY_VIEW_PLANES; v->nplane++) {
            const float* q = t->p[v->nplane];
            for (int k = 0; k < 3; k++) v->plane[v->nplane][k] = q[k];
            v->plane[v->nplane][3] = -q[3];
        }
    v->offset_factor = 1.f; v->offset_units = 2000.f;
    v->generation = key >> 1;
    return 1;
}

/* ---- the token ---- *
 * n words into the game's command buffer, as its own setters write them: no room -> the context's callback makes some */
typedef void (*guest_fn)(ppu_context*);
static int put_words(ppu_context* c, const u32* w, u32 n)
{
    static u32 cb_opd; static guest_fn cb;
    const u32 pc = R32(D_GCM_CONTEXT), ctx = gptr(pc) ? R32(pc) : 0;
    if (!gptr(ctx)) return 0;
    for (int t = 0; t < 4; t++) {
        const u32 cur = R32(ctx + 8u), end = R32(ctx + 4u);
        if (!gptr(cur)) return 0;
        if (cur + 4u * n <= end) {
            for (u32 i = 0; i < n; i++) W32(cur + 4u * i, w[i]);
            W32(ctx + 8u, cur + 4u * n);
            return 1;
        }
        const u32 opd = R32(ctx + 0xCu);
        if (!gptr(opd)) return 0;
        if (opd != cb_opd) { cb_opd = opd; cb = (guest_fn)ps3_module_ppu_fn(R32(opd)); fprintf(stderr, "[city] the command buffer's callback: %08X, %s\n", R32(opd), cb ? "called for room" : "not callable"); }
        if (!cb) return 0;
        u64 g[13]; double f[14]; const u32 cr = c->cr; const u64 lr = c->lr;
        memcpy(g, c->gpr, sizeof g); memcpy(f, c->fpr, sizeof f);
        c->gpr[3] = ctx; c->gpr[4] = n; c->gpr[2] = R32(opd + 4u);
        ppu_hook_call(c, (ppu_hook_body)cb);
        const u32 r = (u32)c->gpr[3];
        memcpy(c->gpr, g, sizeof g); memcpy(c->fpr, f, sizeof f); c->cr = cr; c->lr = lr;
        if (r) return 0;
    }
    return 0;
}
static void mark_send(ppu_context* c, u32 view, u32 vt)
{
    decision_t* d = pwv_find(&S.dec, view);
    if (!d || !d->armed || R32(view) != vt) return;
    d->armed = 0;
    if (!++S.mark_id) S.mark_id = 1;
    mark_t* m = &S.mark[S.mark_id % MARKS];
    __atomic_store_n(&m->id, 0u, __ATOMIC_RELEASE);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    m->v = d->v;
    __atomic_store_n(&m->id, S.mark_id, __ATOMIC_RELEASE);
    const u32 w[3] = { 0x00080100u, TOKEN, S.mark_id };         /* NO_OPERATION with two words */
    if (put_words(c, w, 3)) { S.n_marks++; return; }
    if (S.n_nomark++ < 4u) fprintf(stderr, "[city] no room for the city's token: this frame's %s has no city\n", vt == VT_MAIN ? "picture" : "shadow map");
}
/* the draw engine's thread, in stream order (cellGcmSys.c) */
void fob_city_mark_run(u32 id)
{
    const mark_t* m = &S.mark[id % MARKS];
    struct city_cull_view v;
    if (id && __atomic_load_n(&m->id, __ATOMIC_ACQUIRE) == id) {
        v = m->v;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&m->id, __ATOMIC_RELAXED) == id) { S.n_run++; rsx_draw_engine_city_mark(&v); return; }
    }
    S.n_lost++;
}
static void hook_group1(ppu_context* c, ppu_hook_body b)
{
    if (S.prev_group1) S.prev_group1(c, b); else ppu_hook_call(c, b);
    const u32 st = R32(D_LIST_STATE), view = gptr(st) ? R32(st + 0x30u) : 0;
    if (gptr(view)) mark_send(c, view, VT_MAIN);
}
static void hook_list(ppu_context* c, ppu_hook_body b)
{
    const u32 view = (u32)c->gpr[3] - 0x380u;
    if (gptr(view)) mark_send(c, view, VT_CASCADE);
    if (S.prev_list) S.prev_list(c, b); else ppu_hook_call(c, b);
}

/* ---- a view's cull kicks: the decision ---- */
static void log_line(void)
{
    if (!S.log || (S.calls & 63u)) return;
    const time_t now = time(NULL);
    if (!S.t_last) { S.t_last = now; return; }
    if (now - S.t_last < 10) return;
    S.t_last = now;
    fprintf(stderr, "[city-views] %u views with the city, %u of them without border planes, %u the game's; %u tokens sent, %u met, %u lost, %u without room; "
            "views: %u in use of %u places, %u took an old one's, %u turned away\n",
            S.n_views, S.n_noplanes, S.n_game, S.n_marks, S.n_run, S.n_lost, S.n_nomark, pwv_in_use(&S.dec), PWV_MAX, S.dec.reused, S.dec.full);
    S.n_marks = S.n_run = S.n_lost = S.n_game = S.n_views = S.n_noplanes = 0;
}
static void say_view(u32 type, u32 vt)                          /* each kind of view once: what the game's views are */
{
    static u32 had[16][2], n;
    for (u32 i = 0; i < n; i++) if (had[i][0] == type && had[i][1] == vt) return;
    if (n < 16u) { had[n][0] = type; had[n++][1] = vt; fprintf(stderr, "[city-views] a view of type %u, vtable %08X%s\n", type, vt, vt == VT_MAIN ? ": the picture" : vt == VT_CASCADE ? ": a sun-shadow map" : ""); }
}
static void hook_kicks(ppu_context* c, ppu_hook_body b)
{
    const u32 view = (u32)c->gpr[4], type = (u32)c->gpr[5];
    decision_t* d = c->thread_id == 1 ? pwv_ask(&S.dec, view) : pwv_find(&S.dec, view);
    if (d) { d->armed = 0; __atomic_store_n(&d->key, 0u, __ATOMIC_RELEASE); }   /* the game's, until decided below */
    u32 pass = CITY_PASS_COUNT, vt = 0;
    if (c->thread_id == 1 && gptr(view)) {
        vt = R32(view);
        say_view(type, vt);
        pass = type == 0u && vt == VT_MAIN ? CITY_PASS_MAIN : type == 2u && vt == VT_CASCADE && S.shadows ? CITY_PASS_SHADOW : CITY_PASS_COUNT;
    }
    if (pass != CITY_PASS_COUNT) {
        planes_t* t = planes_of(view);
        const int planes = t && t->good;
        if (t) t->good = 0;                                     /* (this frame's only) */
        S.calls++;
        /* a view that comes again: the next frame */
        u32 i = 0;
        while (i < S.nviews[pass] && S.views[pass][i] != view) i++;
        if (i < S.nviews[pass] || S.nviews[pass] == 16u) S.nviews[pass] = 0;
        if (!S.nviews[pass]) S.gen[pass] = pc_city_cull_take(pass);
        S.views[pass][S.nviews[pass]++] = view;
        /* tokens go out before the city owns anything: the first one drawn is what makes it own */
        limits_t w; float fade = 1.f, zero = 0.f; int exact = 0;
        const u32 key = KEY(S.gen[pass], pass);
        if (!d) d = pwv_add(&S.dec, view);
        if (d && S.gen[pass] && !pc_city_cull_refused(pass) && view_read(view, type, &w, &fade, &zero, &exact) && exact &&
            mark_view(view, pass, key, &w, planes ? t : NULL, fade, zero, &d->v)) {
            d->armed = 1;
            __atomic_store_n(&d->key, key, __ATOMIC_RELEASE);
            S.n_views++; S.n_noplanes += !planes;
        } else S.n_game++;
        log_line();
    }
    if (S.prev_kicks) S.prev_kicks(c, b); else ppu_hook_call(c, b);
}

static int city_apply(const char* v) { pc_city_set_live(!(v && *v == '0')); return 1; }      /* the F2 menu's row */

/* ==== install (inf2_dlogic.c, after inf2_shadowcache_install) ========================================================== */
void fob_city_install(void)
{
    static int done;
    if (done || !pc_city_on()) return;
    done = 1;
    static const struct { u32 at; ppu_hook_fn fn; } H[H_COUNT] = {
        [H_ADD] = { FN_ADD, hook_add },                     [H_REMOVE] = { FN_REMOVE, hook_remove },
        [H_CLEAR] = { FN_CLEAR, hook_clear },               [H_GONE] = { FN_GONE, hook_gone },
        [H_HIDE] = { FN_HIDE, hook_hide },                  [H_SHOW] = { FN_SHOW, hook_show },
        [H_HIDE_LIST] = { FN_HIDE_LIST, hook_hide_list },   [H_SHOW_LIST] = { FN_SHOW_LIST, hook_show_list },
        [H_HIDE_MESH] = { FN_HIDE_MESH, hook_hide_mesh },   [H_SHOW_MESH] = { FN_SHOW_MESH, hook_show_mesh },
        [H_HIDE_ALL] = { FN_HIDE_ALL, hook_hide_all },      [H_HIDE_RANGE] = { FN_HIDE_RANGE, hook_hide_range },
        [H_SHOW_RANGE] = { FN_SHOW_RANGE, hook_show_range }, [H_MATERIAL] = { FN_MATERIAL, hook_material },
    };
    static const struct { u32 at; ppu_hook_fn fn; ppu_hook_fn* prev; } V[4] = {
        { FN_PLANES, hook_planes, &S.prev_planes }, { FN_KICKS, hook_kicks, &S.prev_kicks },
        { FN_GROUP1, hook_group1, &S.prev_group1 }, { FN_LIST, hook_list, &S.prev_list },
    };
    const char* why = inf2_rthread_overlap() ? "the render thread overlap (PS3_PC_RTHREAD=2) is on" : NULL;
    for (int i = 0; i < H_COUNT && !why; i++) if (!ppu_hook_exists(H[i].at)) why = "this lift has no hook slots for it";
    for (int i = 0; i < 4 && !why; i++) if (!ppu_hook_exists(V[i].at)) why = "this lift has no hook slots for it";
    if (why) { fprintf(stderr, "[city] the city stays with the game's own path: %s\n", why); return; }
    const char* e = getenv("PS3_PC_WALK_LOG"); S.log = !(e && *e == '0');
    e = getenv("PS3_PC_CITY_SHADOW"); S.shadows = !(e && *e == '0');
    for (int i = 0; i < H_COUNT; i++) { s_was[i] = ppu_hook_get(H[i].at); ppu_hook_set(H[i].at, H[i].fn); }
    ps3_setting_register("PS3_PC_CITY", city_apply);
    g_wws_cull_owned = city_owns;       /* the culling jobs leave out what the city draws in the views decided here */
    g_wws_cull_owned_view = key_of_view;
    for (int i = 0; i < 4; i++) { *V[i].prev = ppu_hook_get(V[i].at); ppu_hook_set(V[i].at, V[i].fn); }
    fprintf(stderr, "[city] the static city is the graphics card's: pictures, %s (PS3_PC_CITY=0: off)\n", S.shadows ? "shadow maps" : "not the shadow maps");
}
