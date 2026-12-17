#ifndef GUARD_FIELD_OBJ_BOXES_H
#define GUARD_FIELD_OBJ_BOXES_H

#include "global.h"

struct BoxObj;
struct UnitObj;

/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset, overlap test and push-out. */

void sync_levels_with_list(struct UnitObj *obj, struct UnitObj **list, s32 count);
u8 *find_table_entry(struct UnitObj *obj, u8 *boxTable);
void obj_reset_anim_code(struct UnitObj *unit);
void obj_resolve_entry_contacts(struct UnitObj *obj, struct UnitObj **list, s32 count, u8 flag);
u32 obj_push_out(struct BoxObj *obj, struct BoxObj *other);
u32 objects_overlap(struct BoxObj *obj, struct BoxObj *other);

#endif /* GUARD_FIELD_OBJ_BOXES_H */
