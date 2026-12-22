#ifndef GUARD_FIELD_OBJ_SETTLE_ON_TILES_H
#define GUARD_FIELD_OBJ_SETTLE_ON_TILES_H

#include "global.h"

struct FieldObj;
struct MapTile;

/* Puts an object onto the floor below it, and says where the ceiling is too low for a bro. */

void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep);
struct MapTile *obj_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                 s32 *blockTop);
u8 bro_in_low_passage(struct FieldObj *obj);
void obj_step_blink(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_SETTLE_ON_TILES_H */
