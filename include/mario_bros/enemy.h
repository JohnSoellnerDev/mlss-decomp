#ifndef GUARD_MARIO_BROS_ENEMY_H
#define GUARD_MARIO_BROS_ENEMY_H

#include "global.h"
#include "mario_bros/actor.h"

#define ENEMY_GRAVITY 0x18
#define NO_ACTOR 0xFF

/* From this level on enemies stay only half as long on their back. */
#define LEVEL_SHORT_REST 24

/* x wraps around at both ends of the field, 8 pixels beyond the screen */
#define FIELD_MARGIN 8
#define X_LEAVES_FIELD(x) ((u32)((x) + (FIELD_MARGIN << 8)) > FIELD_WIDTH << 8)

void mb_enemy_state12_timer(struct MbActor *actor);
void mb_enemy_set_spawn_pos(struct MbActor *actor);
void mb_enemy_state1_ready(struct MbActor *actor);
u8 mb_enemy_hit_check(struct MbActor *actor);
s32 mb_wrap_x(s32 x, s32 vx);
void mb_enemy_score_at_feet(struct MbActor *actor, u8 points);
void mb_spawn_hit_effect(s32 x, s32 y, u8 points);
void mb_enemy_drop_fx(struct MbActor *actor);
u8 mb_enemy_find_overlap(struct MbActor *actor);
void mb_enemy_on_event(struct MbActor *actor, u8 player);
void mb_actor_fall_out(struct MbActor *actor, u8 nextState);
void mb_actor_advance_step(struct MbActor *actor);
void mb_actor_draw(struct MbActor *actor);
void mb_mover_tick_noop(struct MbActor *actor);
u8 mb_actor_should_turn(struct MbActor *actor);
u8 mb_actor_rise_step(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_ENEMY_H */
