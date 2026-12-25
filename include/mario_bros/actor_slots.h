#ifndef GUARD_MARIO_BROS_ACTOR_SLOTS_H
#define GUARD_MARIO_BROS_ACTOR_SLOTS_H

#include "global.h"

struct MbActor;
struct MbEffect;
struct MbPlayer;

/* What mb_add_score adds: index into gScorePointsTable */
enum MbPoints
{
    POINTS_0 = 0,
    POINTS_10 = 1,
    POINTS_200 = 2,
    POINTS_500 = 3,
    POINTS_800 = 4,
    POINTS_1000 = 5,
    POINTS_1600 = 6,
    POINTS_2400 = 7,
    POINTS_3200 = 8,
    POINTS_1UP = 9 /* 3200 points and another life */
};

extern const u32 gScorePointsTable[10]; /* enum MbPoints */

u16 mb_actor_spawn(u16 kind, s32 x, s32 y);
void mb_actor_remove(struct MbActor *actor);
void mb_actors_remove_all(void);
void mb_actors_free(void);

u16 mb_effect_spawn(u16 kind, s32 x, s32 y);
void mb_effect_remove(struct MbEffect *effect);
void mb_effects_free(void);

u16 mb_actor_find_kind(u16 kind);
u8 mb_actor_lift_out(struct MbActor *actor, s16 x, s32 y, u8 cell);
void mb_cell_set_block(u8 cell, s16 x, s16 y);
void mb_actor_move(struct MbActor *actor);
struct MbPlayer *mb_actor_find_player(struct MbActor *actor);

void mb_add_score(u8 player, u8 points);
u8 mb_bumped_floor_find(s16 x, s16 y);
u8 mb_bumped_floor_player(s16 x, s16 y);

void mb_effects_init(void);
void mb_effects_update(void);

#endif /* GUARD_MARIO_BROS_ACTOR_SLOTS_H */
