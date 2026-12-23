#ifndef GUARD_FIELD_BROS_BRO_WALLS_H
#define GUARD_FIELD_BROS_BRO_WALLS_H

#include "global.h"

struct FieldObj;

void bro_settle_on_tiles(struct FieldObj *bro, u8 cellStep, u8 force);
u8 bro_in_mini_passage(struct FieldObj *bro);
u8 bro_hits_tile(struct FieldObj *bro);
s32 bro_slip_around_corner(struct FieldObj *bro);

#endif /* GUARD_FIELD_BROS_BRO_WALLS_H */
