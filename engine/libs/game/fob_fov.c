/*
 * fob_fov.c -- the menu's field of view (PS3_FOV, percent, live) for inFAMOUS: Festival of Blood: the part of
 * inFAMOUS 2's cheats.cpp "dofov" this build needs (the FoB build does not compile cheats.cpp, whose hooks name
 * inFAMOUS 2's addresses). Same rules as there (see cheats.cpp, "Field of view"):
 *
 *   every gameplay camera (the free and the aim camera) is k times wider in tan(fov / 2),
 *   k = tan(p x 0.45) / tan(0.45), p = PS3_FOV / 100: the free camera's 0.9 rad becomes p% of 0.9, aiming keeps the
 *   game's zoom. While a gameplay mode's frame (or the aim camera's start) runs, its camera C's fov C+0x29C reads as
 *   the game's own value, and what the mode asks from inside (SetFovNow / SetFovTarget) is made k times wider; the
 *   true value goes back at the end unless the mode set a new one. So the modes' smoothing and limits run in the
 *   game's units and nothing compounds. Cutscene and scripted cameras are never changed.
 *
 * FoB addresses (EBOOT PPU-4f5ef92b; found 2026-12-19, the camera code sits 0x302C4 above inFAMOUS 2 v1.04's):
 *   SetFov        0x004ADAE4 [0x0047D820]   C+0x29C = f1, C+0x2AC = tan(f1 / 2), C+0x2A8 = that x C+0x2A4 (not hooked)
 *   SetFovNow     0x004ADB9C [0x0047D8D8]   C+0x2CC = f1, C+0x2D4 = 0, then SetFov (a tail jump)
 *   SetFovTarget  0x004AD2DC [0x0047D018]   C+0x2D0 = f2 (rate), C+0x2CC = f1 (the fov the camera's update moves to)
 *   aim start     0x0009B4DC [0x00099B68]   A+0x25C = C+0x29C (r4 = the camera it takes over)
 *   the frames: the free camera driver 0x00084214 and the aim camera 0x0009A374, hooked by fob_mouse.c, which calls
 *   fob_fov_begin / fob_fov_end round them (so PS3_MOUSE_CAM_HOOK=0 also leaves the field of view at 100%).
 * At 100% nothing is changed (the hooks only call the game's code).
 */
#include "../../include/ps3emu/ppu_hooks.h"
#include "../../include/ps3emu/ps3_settings.h"
#include "../../runtime/ppu/ppu_context.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint8_t* vm_base;

enum {
    FN_SET_FOV_NOW = 0x004ADB9Cu, FN_SET_FOV_TARGET = 0x004AD2DCu, FN_AIM_START = 0x0009B4DCu,
    CAM_FOV = 0x29Cu, MODE_CAM = 0x108u,
};
#define FOV_MIN_PCT 50
#define FOV_MAX_PCT 150

static volatile double s_k = 1.0;
static volatile int s_pct = 100, s_on;
static struct { int on; uint32_t cam, saved, temp; double k; } s_conj;   /* the guest's main thread only */
static long long s_mapped;

static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
static int gptr(uint32_t a) { return a >= 0x10000u && a < 0xF0000000u && !(a & 3u); }
static float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static double fov_map(double x, double k) { return (x > 0.0 && x < 3.1) ? 2.0 * atan(k * tan(x * 0.5)) : x; }
static double fov_unmap(double y, double k) { return (y > 0.0 && y < 3.1) ? 2.0 * atan(tan(y * 0.5) / k) : y; }

static void fov_set_pct(int pct)
{
    if (pct < FOV_MIN_PCT) pct = FOV_MIN_PCT;
    if (pct > FOV_MAX_PCT) pct = FOV_MAX_PCT;
    s_pct = pct;
    s_k = tan(0.45 * pct / 100.0) / tan(0.45);
}
static int fov_apply(const char* v)
{
    fov_set_pct(v && *v ? atoi(v) : 100);
    fprintf(stderr, "[fov] field of view %d%% (k %.3f)\n", s_pct, s_k);
    return 1;
}

/* (2026-12-21) the tan factor in force (1.0 = 100% or the hooks off): fob/cheats/cheats.cpp's Detail distance gives
 * the game's LOD rule the game's own field of view */
double fob_fov_k(void) { return s_on ? s_k : 1.0; }

/* A gameplay mode (mode = the free camera driver D or the aim camera A, both drive [mode + 0x108]) starts its frame:
 * its camera's fov reads as the game's own. cam_override != 0: that camera (a start's r4). */
void fob_fov_begin(uint32_t mode, uint32_t cam_override)
{
    s_conj.on = 0;
    if (!s_on || s_k == 1.0 || !vm_base) return;
    const uint32_t cam = cam_override ? cam_override : (gptr(mode) ? rd32(mode + MODE_CAM) : 0);
    if (!gptr(cam)) return;
    const uint32_t saved = rd32(cam + CAM_FOV);
    const double k = s_k;
    const uint32_t temp = f2u((float)fov_unmap((double)u2f(saved), k));
    wr32(cam + CAM_FOV, temp);
    s_conj.on = 1; s_conj.cam = cam; s_conj.saved = saved; s_conj.temp = temp; s_conj.k = k;
}
/* ... and ends: the true fov back, unless the mode set a new (already wider) one meanwhile */
void fob_fov_end(void)
{
    if (!s_conj.on) return;
    s_conj.on = 0;
    if (rd32(s_conj.cam + CAM_FOV) == s_conj.temp) wr32(s_conj.cam + CAM_FOV, s_conj.saved);
}

/* SetFovNow / SetFovTarget (r3 = the camera, f1 = the fov): asked from inside a gameplay mode for its camera, wider */
static void hook_fov_request(ppu_context* ctx, ppu_hook_body body)
{
    if (s_conj.on && (uint32_t)ctx->gpr[3] == s_conj.cam) {
        ctx->fpr[1] = (double)(float)fov_map(ctx->fpr[1], s_conj.k);
        s_mapped++;
    }
    ppu_hook_call(ctx, body);
}
/* the aim camera's start (r3 = A, r4 = the camera it takes over): it keeps C+0x29C as its own fov, in game units */
static void hook_aim_start(ppu_context* ctx, ppu_hook_body body)
{
    const int outer = s_conj.on;   /* (not expected inside a frame; then the frame's conjugation already holds) */
    if (!outer) fob_fov_begin((uint32_t)ctx->gpr[3], (uint32_t)ctx->gpr[4]);
    ppu_hook_call(ctx, body);
    if (!outer) fob_fov_end();
}

void fob_fov_install(void)
{
    const char* e = getenv("PS3_FOV_HOOK");
    if (e && e[0] == '0') { fprintf(stderr, "[fov] off (PS3_FOV_HOOK=0)\n"); return; }
    static const uint32_t fns[3] = { FN_SET_FOV_NOW, FN_SET_FOV_TARGET, FN_AIM_START };
    for (int i = 0; i < 3; i++)
        if (!ppu_hook_exists(fns[i])) {
            fprintf(stderr, "[fov] off: this build's lift has no hook at 0x%08X (fob/hooks.txt)\n", fns[i]);
            return;
        }
    /* the EBOOT this was made for: SetFovNow = mr r9,r3; SetFovTarget = stfs f2,0x2D0(r3); stfs f1,0x2CC(r3) */
    if (rd32(FN_SET_FOV_NOW) != 0x7C691B78u || rd32(FN_SET_FOV_TARGET) != 0xD04302D0u || rd32(FN_SET_FOV_TARGET + 4) != 0xD02302CCu) {
        fprintf(stderr, "[fov] off: not the EBOOT this was made for (%08X %08X)\n", rd32(FN_SET_FOV_NOW), rd32(FN_SET_FOV_TARGET));
        return;
    }
    ppu_hook_set(FN_SET_FOV_NOW, hook_fov_request);
    ppu_hook_set(FN_SET_FOV_TARGET, hook_fov_request);
    ppu_hook_set(FN_AIM_START, hook_aim_start);
    fov_set_pct((e = getenv("PS3_FOV")) && *e ? atoi(e) : 100);
    ps3_setting_register("PS3_FOV", fov_apply);   /* the menu's Display > Field of view, live */
    s_on = 1;
    fprintf(stderr, "[fov] field of view hooks on: %d%% (k %.3f); gameplay cameras only\n", s_pct, s_k);
}
