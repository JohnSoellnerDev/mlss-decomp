#ifndef GUARD_FIELD_OBJ_TILE_COLLIDE_H
#define GUARD_FIELD_OBJ_TILE_COLLIDE_H

#include "global.h"

struct StepObj;
struct TileObj;

/* Tile collision for objects: stepping toward the target height against the map, corner checks and snapping to tile edges. */

void obj_step_tile_collide(struct StepObj *obj, u8 cellStep, u8 force);
s32 obj_on_tile_18(struct TileObj *obj);
u32 obj_tile_corners_check(struct TileObj *obj);
s32 snap_to_tile_edge(struct TileObj *obj);

#endif /* GUARD_FIELD_OBJ_TILE_COLLIDE_H */
