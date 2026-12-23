#ifndef GUARD_FIELD_OBJ_FLOOR_H
#define GUARD_FIELD_OBJ_FLOOR_H

#include "global.h"

struct FieldObj;
struct MapTile;

void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep);
struct MapTile *obj_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                 s32 *blockTop);
bool bro_in_low_passage(struct FieldObj *bro);
void obj_step_blink(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_FLOOR_H */
