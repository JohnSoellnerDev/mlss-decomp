#ifndef GUARD_ACTOR_COMPANION_AI_H
#define GUARD_ACTOR_COMPANION_AI_H

#include "global.h"
#include "struct/enemy_fn.h"

struct BoxVol;
struct FieldObj;
struct FieldObj;
struct Room;

/* Companion AI and the object behaviour state machine (set_state, timers, hops and falls), with the
 * companion's follow, chase, strike and dash states. */

void enemy_seek_partner_axis_alt(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
u8 entry_box_check(struct Room *owner, struct FieldObj *ent);
void enemy_pick_entry_sprite(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_follow_or_hop(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_aim_at_entry(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_tile_move(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_box_reset(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void enemy_pose_move(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void enemy_axis_limit_step(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void enemy_hop_phase(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void enemy_approach_target_step(struct Room *parent, struct FieldObj *obj);
void enemy_land_wait_sprite(struct Room *parent, struct FieldObj *obj);
void aim_ahead_step(struct Room *parent, struct FieldObj *obj);
void wait_then_box_check(struct Room *parent, struct FieldObj *obj);
void idle_wander(struct Room *parent, struct FieldObj *obj);
void chase_active_entry(struct Room *parent, struct FieldObj *obj);
void sidestep_drift(struct Room *parent, struct FieldObj *obj);
void hop_fall(struct Room *parent, struct FieldObj *obj);
void behavior_set_obj_state(struct Room *parent, struct FieldObj *obj, u8 state);
void state_change_hook(struct Room *parent, struct FieldObj *obj, u8 state);
void set_state_timers(struct Room *parent, struct FieldObj *obj, u8 state);
void set_state(struct Room *parent, struct FieldObj *obj, u8 state);
u32 target_in_box(struct Room *owner, struct FieldObj *other);
void vertical_step(struct Room *parent, struct FieldObj *obj);
void walk_step_or_restart(struct Room *parent, struct FieldObj *obj);
void save_home_and_wander(struct Room *parent, struct FieldObj *obj);
void set_idle_slot(struct Room *parent, struct FieldObj *obj, EnemyFn *handlers);
void start_vertical_move(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void start_drop_slot(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void behavior_fall_step(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void step_xyz_or_set_handler(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void start_handler_acfd(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut);
void reset_to_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void entity_mode_36(struct FieldObj *parent, struct FieldObj *obj);
void advance_and_step_z(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void fall_landing(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void walk_step_z(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void start_axis_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void setup_idle_handlers(struct FieldObj *parent, struct FieldObj *obj);
void advance_and_step_z_alt(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void fall_landing_active(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void walk_step_z_plain(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void start_axis_wander_alt(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void reset_phase_handlers(struct FieldObj *parent, struct FieldObj *obj);
void hit_active_entry(struct Room *owner, struct FieldObj *ent, EnemyFn *out);
void start_fall_to_target(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut);
void fall_landing_state(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState);
void start_fall_to_target_alt(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState);
void fall_landing_active_state(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState);
void fall_landing_check_1d8(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void fall_landing_entry(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void fall_landing_check_1d8_alt(struct Room *parent, struct FieldObj *ent, EnemyFn *stateOut);
void snap_to_linked(struct FieldObj *ent);
void random_cell_walk(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void entry_overlap_or_zone(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void aim_at_entry_move(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void entry_overlap_flags_zone(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void face_entry(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void ai_face_target_tick(struct Room *leader, struct FieldObj *obj, EnemyFn *nextAi);
void ai_start_dash(struct Room *unused, struct FieldObj *obj, EnemyFn *slot);
void ai_dash_step(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ai_start_hop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ai_airborne(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ai_leap_to_target(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ai_hop_fall(struct Room *unused, struct FieldObj *obj, EnemyFn *slot);
void obj_enter_ai(void *parent, struct FieldObj *obj);
void ai_seek_target(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ai_check_flags_c0(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ai_choose_move_target(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ai_move_or_return(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ai_aim_and_strike(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void ai_set_box_for_state(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void ai_hold_at_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void obj_load_anim_table(struct FieldObj *obj);
void ai_set_facing_from_velocity(struct Room *owner, struct FieldObj *obj);
void ai_reload_sprite_mirrored(struct Room *parent, struct FieldObj *obj);
void ai_set_anim_by_mode(struct FieldObj *obj, u8 mode);
void ai_wander_random(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState);
u32 obj_inside_area(struct FieldObj *obj);
void run_e93c_then_handler(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void step_xy_or_handler(struct Room *parent, struct FieldObj *obj, EnemyFn *next_handler);
void entity_mode_42_noop(void);
void setup_linked_d3cd(void *parent, struct FieldObj *obj);
void setup_linked_ced5(void *parent, struct FieldObj *obj);
void pick_next_handler(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void enter_owner_follow(struct Room *parent, struct FieldObj *obj);
void companion_chase_tick(struct Room *owner, struct FieldObj *companion);
void entry_switch_handler(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void random_pose(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void follow_entry_axis(struct Room *owner, struct FieldObj *obj, EnemyFn *handler);
void load_anim_tables(struct FieldObj *obj);
void enter_idle_wait(struct FieldObj *obj, EnemyFn *handlers);
void init_size_and_pose(struct FieldObj *obj);
void spawn_random_offset(struct FieldObj *obj, u8 kind);
u32 box_fx8_div_and_dispatch(void *self, struct FieldObj *obj, struct BoxVol *box);
u8 entry_within_reach(struct FieldObj *obj, struct FieldObj *other);

#endif /* GUARD_ACTOR_COMPANION_AI_H */
