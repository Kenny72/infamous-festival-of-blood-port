/* (fob) From inFAMOUS 2's port (natives/main/small_leaves.h, v0.7.0, MIT, Copyright (c) Sami Enazi and contributors):
 * the same code in Festival of Blood, at this game's addresses. */
#pragma once
#include "game_memory.h"

namespace game {

void log10_fast(ppu_context*);                    /* 0060A448 (map: fast_log2_approx) */
void matrix_inverse_from_columns(ppu_context*);   /* 000336EC (map: mat4_inverse_altivec) */
void curve_table_sample(ppu_context*);            /* 005B3BFC */
void remap_clamped(ppu_context*);                 /* 00524B80 (map: curve_linear_eval) */
void matrix_longest_axis(ppu_context*);           /* 0051B044 (map: mat4_square_lengths) */
void closest_point_on_segment(ppu_context*);      /* 0051F830 (map: ray_sphere_intersect_clamped) */
void closest_point_on_line(ppu_context*);         /* 0051FD30 (map: ray_sphere_intersect_unclamped) */
bool float_exp_scaled(ppu_context*);              /* 0065854C (map: exp_float_alt) */
void job_array_size_kb(ppu_context*);             /* 005818A8 */
void matrices_close(ppu_context*);                /* 0051B1BC (map: aabb_overlap_test) */
bool box_in_plane_tree(ppu_context*);             /* 004B2EC4 (map: frustum_cull_node) */

}   /* namespace game */
