#ifndef GUARD_MARIO_BROS_BUMPED_FLOOR_H
#define GUARD_MARIO_BROS_BUMPED_FLOOR_H

#include "global.h"

struct MbActor;
struct MbPlayer;

#define BUMP_FRAMES 6 /* the last one is the floor at rest */

extern const u16 gBumpedFloorTiles[2][BUMP_FRAMES][2 * 3]; /* floor and ice, two rows with three columns */

void mb_floor_bump(u8 cell, struct MbPlayer *player);
void mb_bumped_floor_draw_column(u16 mapOffset, u16 frame, u16 column, u8 cell);
u8 mb_actor_misses_box(struct MbActor *actor, s32 x, s32 y, s32 halfWidth, s32 halfHeight);
u8 mb_bumped_floor_find_coin(struct MbActor *actor, u8 first);
u16 mb_next_map_column(u16 mapOffset);
void mb_bumped_floor_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_BUMPED_FLOOR_H */
