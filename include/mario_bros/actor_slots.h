#ifndef GUARD_MARIO_BROS_ACTOR_SLOTS_H
#define GUARD_MARIO_BROS_ACTOR_SLOTS_H

#include "global.h"

struct MbActor;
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

u16 mb_slot_alloc(u16 kind, s32 x, s32 y);
void mb_slot_reset_all(void);
void mb_slot_pool_free(void);
u16 mb_slot_find_key(u16 kind);
void mb_effect_pool_free(void);
void mb_add_score(u8 player, u8 points);
u16 mb_slot_alloc(u16 kind, s32 x, s32 y);
void mb_slot_reset_one(struct MbActor *actor);
u8 mb_actor_slide_y(struct MbActor *actor, s16 x, s32 y, u8 kind);
void mb_obj_integrate(struct MbActor *actor);
struct MbPlayer *mb_rec_hit_test(struct MbActor *actor);
u8 mb_slot_kind_at(s16 x, s16 y);
void mb_block_place(u8 cell, s16 x, s16 y);
u16 mb_effect_alloc(u16 kind, s32 x, s32 y);
void mb_effect_pool_init(void);
void mb_effect_update_all(void);

#endif /* GUARD_MARIO_BROS_ACTOR_SLOTS_H */
