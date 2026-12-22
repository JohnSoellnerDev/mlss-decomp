#ifndef GUARD_FIELD_OBJ_TILE_COLLIDE_H
#define GUARD_FIELD_OBJ_TILE_COLLIDE_H

#include "global.h"

struct FieldObj;
struct FieldObj;

/* How the walls of the map stop a bro, push him around their corners and when he fits only as mini Mario. */

void bro_settle_on_tiles(struct FieldObj *obj, u8 cellStep, u8 force);
u8 bro_in_mini_passage(struct FieldObj *obj);
u8 bro_hits_tile(struct FieldObj *obj);
s32 bro_slip_around_corner(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_TILE_COLLIDE_H */
