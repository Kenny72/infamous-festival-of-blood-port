/* (fob) From inFAMOUS 2's port (natives/main/math_leaves.h, v0.7.0, MIT, Copyright (c) Sami Enazi and contributors):
 * the same code in Festival of Blood, at this game's addresses. */
/* Small math functions of the game's main thread (leaves: they call nothing of the game), as PC code.
 * math_leaves.cpp; main_thread.cpp lists them with their addresses. A bool function may leave a call to the
 * game's own version (false: it has touched nothing). */
#pragma once
#include "game_memory.h"

namespace game {

bool fmod_float(ppu_context*);                    /* 00656B40 */
void atan2_float(ppu_context*);                   /* 006565B0 */
float atan2_scalar(float y, float x);             /* it without registers */
void floor_float(ppu_context*);                   /* 00656AC0 */
void float_drop_fraction(ppu_context*);           /* 0065831C */
void float_to_half(ppu_context*);                 /* 005243F0 */
void sin_cos_clamped(ppu_context*);               /* 00525218 */
void sin_cos_scalar(float angle, float* sine, float* cosine);   /* its sine and cosine without registers or stores */
void quadratic_roots(ppu_context*);               /* 00525324 */
bool travel_with_accel(ppu_context*);             /* 005253C4 */
bool travel_step(__m128 profile, float from, float to, float limit, float* place);   /* its new place without registers (kept when the profile has no rise); false = left to the game */
bool move_toward_point(ppu_context*);             /* 00521568 */
void triangle_plane(ppu_context*);                /* 00516760 */
void plane_through_points(ppu_context*);          /* 00516924 */
void closest_point_on_line_xy(ppu_context*);      /* 00522C7C */
void closest_point_on_segment_xy(ppu_context*);   /* 00521708 */
void circle_tangent_point_xy(ppu_context*);       /* 0052197C */
/* fmodf, exact (the game's 0x656B40 for finite x and a non-zero y; an infinite y or x = +-0: x). The callers keep
 * NaN, an infinite x and a zero y for themselves (the game raises its math error there). The module has no fmodf. */
float exact_fmodf(float x, float y);

}   /* namespace game */
