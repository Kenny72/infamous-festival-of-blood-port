/* (fob) The game's functions written as PC code (fob_main.cpp lists them with their addresses). From inFAMOUS 2's port
 * (natives/main/game_functions.h, v0.7.0, MIT, Copyright (c) Sami Enazi and contributors). */
#pragma once
#include "game_memory.h"

namespace game {

static const Addr kTransformSerial = 0x00AE0638;                /* the game's count of world matrices written */

/* scene_nodes.cpp */
void node_get_local_matrix(ppu_context*);
void node_get_world_matrix(ppu_context*);
void node_update_world_matrix(ppu_context*);
void node_get_position(ppu_context*);
void node_change_space(ppu_context*);
void body_get_motion(ppu_context*);
void node_get_motion(ppu_context*);
void node_spin_of_motion(ppu_context*);
void node_get_spin(ppu_context*);
void node_get_velocity(ppu_context*);
void node_get_parent_rotation(ppu_context*);
void body_move(ppu_context*);
void body_turn(ppu_context*);
void body_step_free(ppu_context*);
void matrix_orthonormalize(ppu_context*);
void matrix_is_rotation(ppu_context*);
void matrix_decompose(ppu_context*);
void quat_from_rotation_vector(ppu_context*);
void matrix_from_rotation_vector(ppu_context*);
void matrix_from_axis_angle(ppu_context*);

/* memory_blocks.cpp. false: this call is the game's own (it has touched nothing) */
bool memory_copy(ppu_context*);

}   /* namespace game */
