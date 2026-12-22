#ifndef GUARD_FIELD_OBJ_TILE_COLLIDE_H
#define GUARD_FIELD_OBJ_TILE_COLLIDE_H

#include "global.h"

struct FieldObj;
struct FieldObj;
struct WaterShot;

/* Tile collision for objects: stepping toward the target height against the map, corner checks and
 * snapping to tile edges. */

void obj_step_tile_collide(struct FieldObj *obj, u8 cellStep, u8 force);
u8 obj_on_tile_18(struct FieldObj *obj);
u8 obj_tile_corners_check(struct FieldObj *obj);
s32 snap_to_tile_edge(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_TILE_COLLIDE_H */
