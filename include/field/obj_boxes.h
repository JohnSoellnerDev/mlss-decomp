#ifndef GUARD_FIELD_OBJ_BOXES_H
#define GUARD_FIELD_OBJ_BOXES_H

#include "global.h"
#include "stack_arg.h"

struct FieldObj;
struct FieldObj;
struct ZoneEntry;

/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset, overlap test
 * and push-out. */

void sync_levels_with_list(struct FieldObj *obj, struct FieldObj **list, s32 count);
u8 *find_table_entry(struct FieldObj *obj, u8 *boxTable);
struct ZoneEntry *find_zone_offset(struct FieldObj *obj, struct ZoneEntry *e, s32 *outX, s32 *outY,
                                   ByteArg groundedArg, ByteArg useDirArg);
void obj_reset_anim_code(struct FieldObj *unit);
void obj_resolve_entry_contacts(struct FieldObj *obj, struct FieldObj **list, s32 count, u8 flag);
u8 obj_push_out(struct FieldObj *obj, struct FieldObj *other);
u8 objects_overlap(struct FieldObj *obj, struct FieldObj *other);

#endif /* GUARD_FIELD_OBJ_BOXES_H */
