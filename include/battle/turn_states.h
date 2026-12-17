#ifndef GUARD_BATTLE_TURN_STATES_H
#define GUARD_BATTLE_TURN_STATES_H

#include "global.h"

struct FigObj;
struct MenuOwner;
struct StateOwner;

/* Battle turn state machine: choosing the acting bro, joint moves, hero select and the hero menu. */

void world_begin_scene(u32 *task);
void state_prepare_world(u32 *task);
void world_objects_tick(u32 *owner);
void state_select_target(u32 *task);
void state_start(struct StateOwner *owner);
void state_ready_check(struct StateOwner *owner);
void state_move(struct StateOwner *owner);
void state_wait_menu(struct StateOwner *owner);
void state_update_bits(struct StateOwner *owner);
void state_camera(struct StateOwner *owner);
void state_message(struct StateOwner *owner);
void state_setup_menu(struct StateOwner *owner);
void figure_sync_step(struct FigObj *obj);
void figure_pair_begin(struct StateOwner *owner);
void figure_pair_place(struct StateOwner *owner);
void figure_pair_step(struct FigObj *obj);
void state_select_targets(struct FigObj *obj);
void figure_vectors_setup(struct StateOwner *owner);
void figure_status_enter(struct StateOwner *owner);
void hero_select_begin(struct StateOwner *owner);
void hero_select_step(struct MenuOwner *owner);
void hero_select_target(void);
void hero_select_cursor(struct MenuOwner *owner);
void hero_select_pick_step(struct MenuOwner *owner);
void hero_select_frame(struct MenuOwner *owner);
void hero_marker_sync(void);
void hero_marker_create(struct MenuOwner *owner);
void state_hero_menu_plain(struct MenuOwner *owner);
void state_hero_menu_marker(struct StateOwner *owner);

#endif /* GUARD_BATTLE_TURN_STATES_H */
