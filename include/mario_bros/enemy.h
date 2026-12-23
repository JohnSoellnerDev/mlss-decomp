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

extern const s32 gPipeStartX[2]; /* where an actor waits in the left or right pipe */
extern const s32 gPipeStartXWide[2]; /* a coin and a Freezie */

void mb_enemy_gone(struct MbActor *actor);
void mb_enemy_set_spawn_pos(struct MbActor *actor);
void mb_enemy_wait_pipe(struct MbActor *actor);
u8 mb_enemy_leave_pipe(struct MbActor *actor);
s32 mb_wrap_x(s32 x, s32 vx);
void mb_enemy_give_points(struct MbActor *actor, u8 points);
void mb_show_points(s32 x, s32 y, u16 points, u8 player);
void mb_enemy_splash(struct MbActor *actor);
u8 mb_enemy_find_overlap(struct MbActor *actor);
void mb_actor_pow(struct MbActor *actor, u8 player);
void mb_enemy_catch_player(struct MbPlayer *player, struct MbActor *actor);
void mb_enemy_kick(u8 index, u8 toRight);
void mb_actor_fall_out(struct MbActor *actor, u8 nextState);
void mb_actor_spin(struct MbActor *actor);
void mb_actor_draw_spinning(struct MbActor *actor);
void mb_actor_no_step(struct MbActor *actor);
u8 mb_enemy_at_lower_pipe(struct MbActor *actor);
u8 mb_enemy_enter_pipe(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_ENEMY_H */
