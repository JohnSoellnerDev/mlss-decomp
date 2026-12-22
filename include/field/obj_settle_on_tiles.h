#ifndef GUARD_FIELD_OBJ_SETTLE_ON_TILES_H
#define GUARD_FIELD_OBJ_SETTLE_ON_TILES_H

#include "global.h"

struct MapTile;

struct FieldObj;
struct FieldObj;

/* Settles a field object on map tiles, with the height and ledge probes and its timed link sequence. */

void obj_settle_on_tiles(struct FieldObj *obj, u8 cellStep);
struct MapTile *obj_probe_tile_heights(struct FieldObj *obj, s32 x, s32 y, s32 *baseZ, s32 *midZ, s32 *topZ);
u8 obj_probe_ledge(struct FieldObj *obj);
void obj_step_sequence(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_SETTLE_ON_TILES_H */
