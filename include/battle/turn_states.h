#ifndef GUARD_BATTLE_TURN_STATES_H
#define GUARD_BATTLE_TURN_STATES_H

#include "global.h"

struct TaskNode;
struct TaskNode;

/* Battle turn state machine: choosing the acting bro, joint moves, hero select and the hero menu. */

void world_begin_scene(struct TaskNode *task);
void state_prepare_world(struct TaskNode *task);
void world_objects_tick(struct TaskNode *owner);
void state_select_target(struct TaskNode *task);
void state_start(struct TaskNode *owner);
void state_ready_check(struct TaskNode *owner);
void state_move(struct TaskNode *owner);
void state_wait_menu(struct TaskNode *owner);
void state_update_bits(struct TaskNode *owner);
void state_camera(struct TaskNode *owner);
void state_message(struct TaskNode *owner);
void state_setup_menu(struct TaskNode *owner);
void figure_sync_step(struct TaskNode *obj);
void figure_pair_begin(struct TaskNode *owner);
void figure_pair_place(struct TaskNode *owner);
void figure_pair_step(struct TaskNode *obj);
void state_select_targets(struct TaskNode *obj);
void figure_vectors_setup(struct TaskNode *owner);
void figure_status_enter(struct TaskNode *owner);
void hero_select_begin(struct TaskNode *owner);
void hero_select_step(struct TaskNode *owner);
void hero_select_target(void);
void hero_select_cursor(struct TaskNode *owner);
void hero_select_pick_step(struct TaskNode *owner);
void hero_select_frame(struct TaskNode *owner);
void hero_marker_sync(void);
void hero_marker_create(struct TaskNode *owner);
void state_hero_menu_plain(struct TaskNode *owner);
void state_hero_menu_marker(struct TaskNode *owner);

#endif /* GUARD_BATTLE_TURN_STATES_H */
