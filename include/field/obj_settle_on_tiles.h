#ifndef GUARD_FIELD_OBJ_SETTLE_ON_TILES_H
#define GUARD_FIELD_OBJ_SETTLE_ON_TILES_H

#include "global.h"

struct LedgeObj;
struct SettleObj;

/* Settles a field object on map tiles, with the height and ledge probes and its timed link sequence. */

void obj_settle_on_tiles(struct SettleObj *obj, u8 cellStep);
u8 *obj_probe_tile_heights(struct LedgeObj *obj, s32 x, s32 y, s32 *baseZ, s32 *midZ, s32 *topZ);
s32 obj_probe_ledge(struct LedgeObj *obj);
void obj_step_sequence(struct LedgeObj *obj);

#endif /* GUARD_FIELD_OBJ_SETTLE_ON_TILES_H */
