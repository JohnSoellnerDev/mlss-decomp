#ifndef GUARD_FIELD_OBJ_TILE_COLLIDE_H
#define GUARD_FIELD_OBJ_TILE_COLLIDE_H

#include "global.h"

struct FieldObj;
struct FieldObj;

/* Tile collision for objects: stepping toward the target height against the map, corner checks and
 * snapping to tile edges. */

void bro_settle_on_tiles(struct FieldObj *obj, u8 cellStep, u8 force);
u8 bro_in_mini_passage(struct FieldObj *obj);
u8 bro_hits_tile(struct FieldObj *obj);
s32 bro_slip_around_corner(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_TILE_COLLIDE_H */
