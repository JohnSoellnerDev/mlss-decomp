#ifndef GUARD_FIELD_BROS_BRO_WALLS_H
#define GUARD_FIELD_BROS_BRO_WALLS_H

#include "global.h"

struct FieldObj;

void bro_settle_on_tiles(struct FieldObj *obj, u8 cellStep, u8 force);
bool bro_in_mini_passage(struct FieldObj *obj);
bool bro_hits_tile(struct FieldObj *obj);
s32 bro_slip_around_corner(struct FieldObj *obj);

#endif /* GUARD_FIELD_BROS_BRO_WALLS_H */
