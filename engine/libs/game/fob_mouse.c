/*
 * fob_mouse.c -- the mouse camera's direct mode for inFAMOUS: Festival of Blood (NPUA80657 1.00).
 *
 * A port of the inFAMOUS 2 port's [mouse] hooks (cheats/cheats.cpp, MIT; their notes: cheats/NOTES.md "Mouse
 * camera, direct mode", GitHub #5, #27, #59). The mouse turns the camera by how far it moved (no stick in
 * between: no speed cap, no stick acceleration); everything else the camera does stays the game's. The mouse also
 * stays the right stick for the rest of the game ("the tee", cellPad provider 2), so the opening's "look up / look
 * left" tutorial still sees a stick while the camera turns by the motion.
 *
 * Festival of Blood's camera code is inFAMOUS 2's, compiled again and moved (checked 2026-12-19 in the EBOOT,
 * scripts in the session's scratchpad; inFAMOUS 2 1.04 addresses in brackets):
 *   free camera input step  0x0007F954 [0x0007E0A4]  same size (0x2040); the right-stick read through the pad
 *                                                    vtable +0x38 with r4 = 1 at 0x7FDE8 [0x7E538]; its call of the
 *                                                    rates at 0x7FFC4 [0x7E714]; the manual branch's angle store at
 *                                                    0x8022C [0x7E97C] (D+0x1C0 / +0x1D0): +0x18B0 throughout
 *   free camera driver frame 0x00084214 [0x00082964]  calls the step at 0x84AC4
 *   aim camera step         0x0009A374 [0x00098A00]  its stick read (the loop over both sticks) at 0x9A620
 *                                                    [0x98CAC]; its rates at 0x9AD5C [0x993E8]; A+0x254/0x258
 *                                                    yaw/pitch, +0x274/0x278 their rates (as in inFAMOUS 2)
 *   stick -> target rates   0x0008F2E8 [0x0008D7C8]  called from exactly those three places (free, aim, the move
 *                                                    camera 0x99968)
 *   the pad's camera stick  0x001A6008 [0x0019609C]  reads the invert options G+0x640 / +0x641,
 *                                                    G = [0x9F69A4 - 0x7FFC] = 0x00AB3A70 [0x00A64E20]
 *   free pitch limits       0x00782F40 [0x007442B0]  -1.4137 / 1.4137 (the tuning table 0x782EA0 + 0xA0)
 *   view speed vector       0x00783040 [0x007443B0]  5, 5, 1000 (rad/s, rad/s, units/s)
 * The move camera (finishers, stuns; inFAMOUS 2 GitHub #98) is left as the stick: its code here is laid out
 * differently. Checked at install: the two tables' values and the G pointer; any mismatch = off, logged.
 *
 * Switches: PS3_MOUSE_CAM_HOOK=0 off (the mouse is a stick, as before); PS3_MOUSE_VIEW_LIMIT=1 the game's view
 * speed (the carried turn); PS3_MOUSE_TUTORIAL_INVERT=1 (invert_guard); PS3_MOUSE_LOG=1 a "[mouse] log" line per camera frame the mouse moved.
 * Hook slots: fob/hooks.txt (the five functions above).
 */
#include "../../include/ps3emu/ppu_hooks.h"
#include "../../include/ps3emu/ps3_mouse_camera.h"
#include "../../include/ps3emu/ps3_title_view.h"   /* (fob) the free / aim camera = gameplay: Depth of field "Cutscenes" */
unsigned long long ps3_ms_now(void);
#include "../../runtime/ppu/ppu_context.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

extern uint8_t* vm_base;

enum {
    FN_FREE_CAM = 0x0007F954u, FN_FREE_FRAME = 0x00084214u, FN_AIM_CAM = 0x0009A374u,
    FN_CAM_RATE = 0x0008F2E8u, FN_CAM_STICK = 0x001A6008u,
    LR_FREE_RATE = 0x0007FFC8u, LR_AIM_RATE = 0x0009AD60u, LR_FREE_STICK = 0x0007FDECu, LR_AIM_STICK = 0x0009A624u,
    FREE_PITCH_LIMITS = 0x00782F40u, VIEW_RATE = 0x00783040u,
    G_PTR_WORD = 0x009EE9A8u, G_BASE = 0x00AB3A70u,
    D_YAW = 0x1C0, D_PITCH = 0x1C4, D_MANUAL = 0x1A8, D_VIEW_YAW = 0x180, D_VIEW_PITCH = 0x184, D_AXES_OFF = 0x270,
    A_YAW = 0x254, A_PITCH = 0x258, A_PITCH_MIN = 0x150, A_PITCH_MAX = 0x154,
};
#define RAD_PER_COUNT 0.0008f                      /* ~0.046 deg a count at sensitivity 1 (inFAMOUS 2's) */
#define AIM_VIEW_RATIO (0.2553f / 0.4831f)         /* aiming: tan(fov/2) aiming / free, the crosshair's pace */
#define STICK_EPS 1e-6f
#define FREE_HOLD 45                               /* frames the manual branch is kept after motion */
#define LEAD 0.19f                                 /* the carried way's lead on the view (the game clamps at 0.2) */
#define VIEW_RATE_FAST 1.0e6f

enum { CAM_NONE, CAM_FREE, CAM_AIM };

static int s_on, s_fast = 1, s_log;
static int s_mt_cam, s_mt_mask, s_mt_rate, s_mt_eps, s_aim_manual;
static float s_mt_dx, s_mt_dy, s_owe_yaw, s_owe_pitch, s_eps_dx = 1.0f, s_eps_dy;
static int s_free_hold, s_in_free_frame, s_rate_lifted;
static uint32_t s_rate_saved[3];
static double now_s(void);
void ps3_hud_world_ticked(void);   /* rsx_draw_engine.c: the HUD scale applies only while the game world runs */
void fob_fov_begin(uint32_t mode, uint32_t cam_override);   /* fob_fov.c: the field of view round the gameplay modes */
void fob_fov_end(void);
static long long s_frames, s_turns, s_aim_turns, s_epsn;
static volatile long long s_free_reads;      /* the free camera's right-stick reads (0x7FDEC) */
static volatile double s_free_read_t, s_t0;
/* inf2_movie_skip.c (the intro fast-forward): seconds since the free camera last read the stick, -1 = never */
/* inf2_movie_skip.c (the intro fast-forward): free camera frames so far, -1 = the hook is not installed */
long long fob_mouse_free_frames(void) { return s_on ? s_frames : -1; }
double fob_mouse_free_read_age(void) { return s_free_reads ? now_s() - s_free_read_t : -1.0; }
static struct { int on, fast, manual; float dx, dy, ty, tp, vy0, vp0; } s_ml;

static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
static float rdf(uint32_t a) { uint32_t u = rd32(a); float f; memcpy(&f, &u, 4); return f; }
static void wrf(uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); wr32(a, u); }
static uint8_t rd8(uint32_t a) { return vm_base[a]; }
static int gptr(uint32_t a) { return a >= 0x10000u && a < 0xF0000000u; }
static double now_s(void)
{
#ifdef _WIN32
    static LARGE_INTEGER f; LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9;
#endif
}

/* The opening's "look left" prompt takes the way the player pushes for his idea of left: pushed right, the game turns its
 * own left/right invert option on (a script calls 0x4F7F8). Made for a stick; with a mouse any swipe to the right did it,
 * and the camera stayed inverted from then on. So a left/right option that goes on while the player's camera runs without
 * a break and the mouse moves sideways goes off again. Not touched: up / down, a controller, the game's Options menu (the
 * camera stands still while it is open), this port's menu (fob_mouse_set_game_invert) and what a save brings with it.
 * PS3_MOUSE_TUTORIAL_INVERT=1: the game's way. Called at the start of every free camera frame. */
static volatile int s_inv_known = -1;   /* the option as last seen, or set by the port's menu */
static double s_mouse_x_t = -100.0;     /* when the mouse last moved the camera sideways */
static void invert_guard(void)
{
    static double last;
    static int run, off = -1;
    if (off < 0) { const char* e = getenv("PS3_MOUSE_TUTORIAL_INVERT"); off = e && e[0] == '1'; }
    const double t = now_s();
    run = t - last < 0.25 ? run + 1 : 0;
    last = t;
    if (cellPad_host_mouse_stick_axes() & 1) s_mouse_x_t = t;
    const uint32_t g = rd32(G_PTR_WORD);
    if (off || !gptr(g)) return;
    int x = rd8(g + 0x640u) != 0;
    if (x && s_inv_known == 0 && run >= 30 && t - s_mouse_x_t < 3.0) {
        vm_base[g + 0x640u] = 0;
        x = 0;
        fprintf(stderr, "[mouse] the \"look left\" prompt turned the camera's left / right invert on after a swipe of the mouse: off again\n");
    }
    s_inv_known = x;
}

/* this camera frame's motion (the player's invert settings, then the game's own); 0 = not the camera's now */
static int mouse_take(float* sens, float* aim)
{
    float dx, dy;
    s_mt_dx = s_mt_dy = 0.0f;
    if (!cellPad_host_mouse_direct_take(&dx, &dy, sens, aim)) return 0;
    /* G as func_001A6008 finds it on every call: [0x9EE9A8] (0x00AB3A70 in the EBOOT's data) */
    const uint32_t g = rd32(G_PTR_WORD);
    const int ix = gptr(g) ? rd8(g + 0x640u) : 0, iy = gptr(g) ? rd8(g + 0x641u) : 0;
    static int s_inv = -1;
    if (((ix ? 1 : 0) | (iy ? 2 : 0) | (g != G_BASE ? 4 : 0)) != s_inv) {
        s_inv = (ix ? 1 : 0) | (iy ? 2 : 0) | (g != G_BASE ? 4 : 0);
        fprintf(stderr, "[mouse] the game's camera invert options: x %d, y %d (G %08X): the mouse follows them, as the stick does\n", ix, iy, g);
    }
    if (ix) dx = -dx;
    if (iy) dy = -dy;
    s_mt_dx = dx; s_mt_dy = dy;
    return 1;
}

static void summary(void)
{
    static double last;
    const double t = now_s();
    if (t - last < 60.0) return;
    last = t;
    fprintf(stderr, "[mouse] summary: %lld free camera frames, %lld turned by the mouse, %lld aim turns, %lld with the epsilon "
                    "stick, mode %s\n", s_frames, s_turns, s_aim_turns, s_epsn, cellPad_host_mouse_mode() ? "direct" : "stick");
}

/* 0x0007F954, the free camera's input step (r3 = camera driver D, r7 = the angles it hands the solver) */
static void hook_free_cam(ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t d = (uint32_t)ctx->gpr[3];
    ps3_title_view_mark(1, ps3_ms_now());   /* the player's camera runs (cutscenes run neither of these) */
    float sens = 1.0f, aim = 1.0f;
    invert_guard();
    const int on = gptr(d) && mouse_take(&sens, &aim);
    const int moved = on && (s_mt_dx != 0.0f || s_mt_dy != 0.0f);
    const float vy0 = gptr(d) ? rdf(d + D_VIEW_YAW) : 0.0f, vp0 = gptr(d) ? rdf(d + D_VIEW_PITCH) : 0.0f;
    if (cellPad_host_mouse_direct_ready() != 2) {
        cellPad_host_mouse_direct_provider(2);
        fprintf(stderr, "[mouse] direct mouse camera: the free camera hook runs; the mouse stays the right stick for the rest of the game\n");
    }
    if (moved) {
        const float k = RAD_PER_COUNT * sens;
        s_owe_yaw += -s_mt_dx * k;
        s_owe_pitch += s_mt_dy * k;
        s_free_hold = FREE_HOLD;
        s_eps_dx = s_mt_dx; s_eps_dy = s_mt_dy;
    }
    const int keep = on && (s_owe_yaw != 0.0f || s_owe_pitch != 0.0f || s_free_hold > 0);
    if (s_free_hold > 0) s_free_hold--;
    const int fast = s_fast && s_in_free_frame && on && gptr(d) && rdf(VIEW_RATE) > 0.0f;
    const uint32_t out = (uint32_t)ctx->gpr[7];
    float ty = 0.0f, tp = 0.0f;
    s_mt_cam = keep ? CAM_FREE : CAM_NONE;
    s_mt_mask = on ? CAM_FREE : CAM_NONE;   /* the motion is this camera's: not its stick too (the tee) */
    s_mt_rate = s_mt_eps = 0;
    s_aim_manual = 0;
    ppu_hook_call(ctx, body);
    s_mt_cam = CAM_NONE;
    s_mt_mask = CAM_NONE;
    if (!gptr(d)) return;
    const float y1 = rdf(d + D_YAW), p1 = rdf(d + D_PITCH);
    const int manual = keep && s_mt_rate && rd32(d + D_MANUAL) == 1;
    if (manual) {   /* an axis the game switched off (the tutorial's camera locks) does not turn by the mouse either */
        const uint32_t off = rd32(d + D_AXES_OFF);
        if (off & 1u) s_owe_yaw = 0.0f;
        if (off & 2u) s_owe_pitch = 0.0f;
    }
    const float lo = rdf(FREE_PITCH_LIMITS), hi = rdf(FREE_PITCH_LIMITS + 4);
    if (!manual) {
        s_owe_yaw = s_owe_pitch = 0.0f;
        s_free_hold = 0;
    } else if ((s_owe_yaw != 0.0f || s_owe_pitch != 0.0f) && fast && gptr(out) &&
               rd32(out) == rd32(d + D_YAW) && rd32(out + 4) == rd32(d + D_PITCH)) {
        float y = y1, p = p1;   /* all of it, into the target and the solver's copy of it */
        ps3_mouse_turn_whole(&s_owe_yaw, &s_owe_pitch, 0, lo, hi, &y, &p);
        ty = ps3_mouse_wrap_pi(y - y1); tp = p - p1;
        wrf(d + D_YAW, y); wrf(d + D_PITCH, p);
        wrf(out, y); wrf(out + 4, p);
        s_free_hold = FREE_HOLD;
        s_turns++;
    } else if (s_owe_yaw != 0.0f || s_owe_pitch != 0.0f) {
        float y = y1, p = p1;   /* the carried way: within LEAD of the view */
        ps3_mouse_turn_lead(&s_owe_yaw, &s_owe_pitch, rdf(d + D_VIEW_YAW), rdf(d + D_VIEW_PITCH), LEAD, lo, hi, &y, &p);
        ty = ps3_mouse_wrap_pi(y - y1); tp = p - p1;
        wrf(d + D_YAW, y); wrf(d + D_PITCH, p);
        s_free_hold = FREE_HOLD;
        s_turns++;
    }
    /* the view follows at once: no view speed limit for the rest of this driver frame (put back by hook_free_frame) */
    if (fast && manual && (ty != 0.0f || tp != 0.0f) && !s_rate_lifted) {
        for (int i = 0; i < 3; i++) { s_rate_saved[i] = rd32(VIEW_RATE + 4u * i); wrf(VIEW_RATE + 4u * i, VIEW_RATE_FAST); }
        s_rate_lifted = 1;
    }
    s_ml.on = on; s_ml.fast = fast; s_ml.manual = manual; s_ml.dx = s_mt_dx; s_ml.dy = s_mt_dy;
    s_ml.ty = ty; s_ml.tp = tp; s_ml.vy0 = vy0; s_ml.vp0 = vp0;
    s_frames++;
    if (s_mt_eps) s_epsn++;
    if (s_log >= 3) {   /* PS3_MOUSE_LOG=3: free camera frames per second (a timeline of when it runs) */
        static long sec = -1; static int n;
        const long s = (long)(now_s() - s_t0);
        if (s != sec) { if (sec >= 0) fprintf(stderr, "[mouse] t=%ld s: %d free camera frames\n", sec, n); sec = s; n = 0; }
        n++;
    }
    summary();
}

/* 0x00084214, the free camera driver's frame (r3 = D): the step, the solver, the view; the lifted speed limit back */
static void hook_free_frame(ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t d = (uint32_t)ctx->gpr[3];
    ps3_hud_world_ticked();   /* (fob) the game world runs: the engine's HUD scale and HUD edges apply (inFAMOUS 2's
                               * cheats hook said so there; its hooks are off in this build) */
    s_in_free_frame = 1;
    s_ml.on = 0; s_ml.dx = s_ml.dy = s_ml.ty = s_ml.tp = 0.0f;
    fob_fov_begin(d, 0);
    ppu_hook_call(ctx, body);
    fob_fov_end();
    s_in_free_frame = 0;
    if (s_rate_lifted) {
        for (int i = 0; i < 3; i++) wr32(VIEW_RATE + 4u * i, s_rate_saved[i]);
        s_rate_lifted = 0;
    }
    if (s_log > 0 && gptr(d) && s_ml.on) {
        const float vy = rdf(d + D_VIEW_YAW), vp = rdf(d + D_VIEW_PITCH);
        if (s_ml.dx != 0.0f || s_ml.dy != 0.0f || s_ml.ty != 0.0f || s_ml.tp != 0.0f ||
            fabsf(ps3_mouse_wrap_pi(vy - s_ml.vy0)) > 1e-4f || fabsf(vp - s_ml.vp0) > 1e-4f)
            fprintf(stderr, "[mouse] log t=%.4f free in=(%g,%g) counts, turn (%+.5f,%+.5f) rad, left (%+.5f,%+.5f), view yaw %.5f -> %.5f "
                            "pitch %.5f -> %.5f, manual=%d limit=%s\n", now_s(), (double)s_ml.dx, (double)s_ml.dy, (double)s_ml.ty,
                    (double)s_ml.tp, (double)s_owe_yaw, (double)s_owe_pitch, (double)s_ml.vy0, (double)vy, (double)s_ml.vp0,
                    (double)vp, s_ml.manual, s_ml.fast ? "off" : "game");
    }
}

/* 0x0009A374, the aim camera (r3 = A), once a frame while aiming: the turn goes in before the game's step (it makes
 * the aim from A+0x254/0x258 later in the same call), once its manual path ran in its previous frame */
static void hook_aim_cam(ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t a = (uint32_t)ctx->gpr[3];
    ps3_hud_world_ticked();   /* (fob) aiming: the game world runs too */
    ps3_title_view_mark(1, ps3_ms_now());
    float sens = 1.0f, aim = 1.0f;
    const int on = gptr(a) && mouse_take(&sens, &aim);
    const int moved = on && (s_mt_dx != 0.0f || s_mt_dy != 0.0f);
    s_owe_yaw = s_owe_pitch = 0.0f;
    s_free_hold = 0;
    if (!gptr(a)) { ppu_hook_call(ctx, body); return; }
    fob_fov_begin(a, 0);
    const float y0 = rdf(a + A_YAW), p0 = rdf(a + A_PITCH);
    if (moved && s_aim_manual) {
        const float k = RAD_PER_COUNT * AIM_VIEW_RATIO * aim;
        float lo = rdf(a + A_PITCH_MIN), hi = rdf(a + A_PITCH_MAX);
        if (!(lo < hi) || lo < -3.2f || hi > 3.2f) { lo = -1.5f; hi = 1.4f; }   /* (inFAMOUS 2's values, if not readable) */
        wrf(a + A_YAW, ps3_mouse_wrap_pi(y0 - s_mt_dx * k));
        wrf(a + A_PITCH, ps3_mouse_clampf(p0 - s_mt_dy * k, lo, hi));
        s_aim_turns++;
    }
    s_mt_cam = CAM_AIM;
    s_mt_mask = on ? CAM_AIM : CAM_NONE;
    s_mt_rate = s_mt_eps = 0;
    ppu_hook_call(ctx, body);
    fob_fov_end();
    s_mt_cam = CAM_NONE;
    s_mt_mask = CAM_NONE;
    s_aim_manual = s_mt_rate;
    if (s_log > 0 && moved)
        fprintf(stderr, "[mouse] log t=%.4f aim  in=(%g,%g) counts, yaw %.5f -> %.5f pitch %.5f -> %.5f, manual=%d\n", now_s(),
                (double)s_mt_dx, (double)s_mt_dy, (double)y0, (double)rdf(a + A_YAW), (double)p0, (double)rdf(a + A_PITCH), s_aim_manual);
}

/* 0x0008F2E8 (stick -> target turn rates): called by a camera's manual path only */
static void hook_cam_rate(ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t lr = (uint32_t)ctx->lr;
    ppu_hook_call(ctx, body);
    if ((s_mt_cam == CAM_FREE && lr == LR_FREE_RATE) || (s_mt_cam == CAM_AIM && lr == LR_AIM_RATE)) s_mt_rate = 1;
}

/* 0x001A6008, the pad's camera stick (r4 = 1 the right stick; r5, r6 = where x|x|, y|y| go) */
static void hook_cam_stick(ppu_context* ctx, ppu_hook_body body)
{
    const uint32_t lr = (uint32_t)ctx->lr, which = (uint32_t)ctx->gpr[4];
    const uint32_t px = (uint32_t)ctx->gpr[5], py = (uint32_t)ctx->gpr[6];
    ppu_hook_call(ctx, body);
    {   /* each (caller, stick, camera) the first time it is seen, at most 24 lines a run (on by default since
         * 2026-12-20: which code reads the stick in Shadow Swarm, whose camera turns the wrong way with the mouse;
         * PS3_MOUSE_LOG=-1 none) */
        static uint32_t seen[24]; static int nseen;
        const uint32_t key = (lr & 0x00FFFFFFu) | (which << 24) | ((uint32_t)s_mt_mask << 28);
        int i = 0;
        while (i < nseen && seen[i] != key) i++;
        if (s_log >= 0 && i == nseen && nseen < 24) {
            seen[nseen++] = key;
            fprintf(stderr, "[mouse] camera stick read from %08X, stick %u, camera %d, x %g y %g\n", lr, which, s_mt_mask,
                    gptr(px) ? (double)rdf(px) : 0.0, gptr(py) ? (double)rdf(py) : 0.0);
        }
    }
    if (lr == LR_FREE_STICK && which == 1) {   /* the player's free camera reads the stick: gameplay */
        if (!s_free_reads++) fprintf(stderr, "[mouse] the free camera reads the stick (first time, t=%.1f s)\n", now_s() - s_t0);
        s_free_read_t = now_s();
    }
    if (which != 1 || !gptr(px) || !gptr(py)) return;
    /* the tee: the camera that turns by the mouse itself does not get it as stick deflection too */
    if ((s_mt_mask == CAM_FREE && lr == LR_FREE_STICK) || (s_mt_mask == CAM_AIM && lr == LR_AIM_STICK)) {
        const int ax = cellPad_host_mouse_stick_axes();
        if (ax & 1) wrf(px, 0.0f);
        if (ax & 2) wrf(py, 0.0f);
    }
    /* the stick is centred while a mouse turn is owed: a tiny stick pointing where the mouse moved, so the game
     * takes its manual branch (and its axis snap marks the axes turned) as for a stick */
    if (s_mt_cam == CAM_FREE && lr == LR_FREE_STICK && rdf(px) == 0.0f && rdf(py) == 0.0f) {
        const float n = sqrtf(s_eps_dx * s_eps_dx + s_eps_dy * s_eps_dy);
        wrf(px, n > 0.0f ? STICK_EPS * s_eps_dx / n : STICK_EPS);
        wrf(py, n > 0.0f ? STICK_EPS * s_eps_dy / n : 0.0f);
        s_mt_eps = 1;
    }
}

void fob_mouse_install(void)
{
    s_t0 = now_s();
    const char* e = getenv("PS3_MOUSE_CAM_HOOK");
    if (e && e[0] == '0') { fprintf(stderr, "[mouse] direct camera off (PS3_MOUSE_CAM_HOOK=0): the mouse is a stick\n"); return; }
    if ((e = getenv("PS3_MOUSE_VIEW_LIMIT"))) s_fast = e[0] == '0';
    if ((e = getenv("PS3_MOUSE_LOG"))) s_log = atoi(e);
    static const uint32_t fns[5] = { FN_FREE_CAM, FN_FREE_FRAME, FN_AIM_CAM, FN_CAM_RATE, FN_CAM_STICK };
    for (int i = 0; i < 5; i++)
        if (!ppu_hook_exists(fns[i])) {
            fprintf(stderr, "[mouse] direct camera off: this build's lift has no hook at 0x%08X (fob/hooks.txt); the mouse is a stick\n", fns[i]);
            return;
        }
    const float lo = rdf(FREE_PITCH_LIMITS), hi = rdf(FREE_PITCH_LIMITS + 4);
    const float v0 = rdf(VIEW_RATE), v1 = rdf(VIEW_RATE + 4), v2 = rdf(VIEW_RATE + 8);
    const uint32_t g = rd32(G_PTR_WORD);
    if (fabsf(lo + 1.4137167f) > 1e-4f || fabsf(hi - 1.4137167f) > 1e-4f || v0 != 5.0f || v1 != 5.0f || v2 != 1000.0f ||
        g != G_BASE) {   /* [0x9F69A4 - 0x7FFC] = G, as func_001A6008 finds it */
        fprintf(stderr, "[mouse] direct camera off: not the EBOOT this was made for (pitch limits %g/%g, view rate %g/%g/%g, "
                        "G word %08X); the mouse is a stick\n", (double)lo, (double)hi, (double)v0, (double)v1, (double)v2, g);
        return;
    }
    ppu_hook_set(FN_FREE_CAM, hook_free_cam);
    ppu_hook_set(FN_FREE_FRAME, hook_free_frame);
    ppu_hook_set(FN_AIM_CAM, hook_aim_cam);
    ppu_hook_set(FN_CAM_RATE, hook_cam_rate);
    ppu_hook_set(FN_CAM_STICK, hook_cam_stick);
    cellPad_host_mouse_direct_provider(2);
    s_on = 1;
    fprintf(stderr, "[mouse] direct camera hooks on (free 0x%X, aim 0x%X, frame 0x%X); view speed limit %s; PS3_MOUSE_LOG=%d\n",
            FN_FREE_CAM, FN_AIM_CAM, FN_FREE_FRAME, s_fast ? "lifted while the mouse turns" : "the game's", s_log);
}

/* The game's own camera invert options (its Controls menu, kept in the save): G+0x640 left/right, +0x641 up/down,
 * through the word the game reads them by. The settings menu (vk_overlay_menu.inc) shows and sets these, so its
 * invert rows and the game's are the same setting. 0 = not reachable (no hook, or not FoB). */
int fob_mouse_game_invert(int* x, int* y)
{
    if (!s_on || !vm_base) return 0;
    const uint32_t g = rd32(G_PTR_WORD);
    if (!gptr(g)) return 0;
    *x = rd8(g + 0x640u) != 0; *y = rd8(g + 0x641u) != 0;
    return 1;
}
int fob_mouse_set_game_invert(int x, int y)
{
    if (!s_on || !vm_base) return 0;
    const uint32_t g = rd32(G_PTR_WORD);
    if (!gptr(g)) return 0;
    if (x >= 0) { s_inv_known = x != 0; vm_base[g + 0x640u] = x ? 1 : 0; }   /* (known first: invert_guard leaves it) */
    if (y >= 0) vm_base[g + 0x641u] = y ? 1 : 0;
    return 1;
}
