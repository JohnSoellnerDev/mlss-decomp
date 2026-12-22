#ifndef GUARD_FIELD_OBJ_BOXES_H
#define GUARD_FIELD_OBJ_BOXES_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct RoomExit;
struct RoomZone;
struct RoomZoneTable;

/* Hit boxes, zone levels and entry contacts: box table lookup, zone offsets, anim code reset, overlap test
 * and push-out. */

void sync_levels_with_list(struct FieldObj *obj, struct FieldObj **list, s32 count);
struct RoomZone *find_table_entry(struct FieldObj *obj, struct RoomZoneTable *table);
struct RoomExit *find_zone_offset(struct FieldObj *obj, struct RoomExit *e, s32 *outX, s32 *outY,
                                  ByteArg groundedArg, ByteArg useDirArg);
void obj_reset_anim_code(struct FieldObj *unit);
void obj_resolve_entry_contacts(struct FieldObj *obj, struct FieldObj **list, s32 count, u8 flag);
u8 obj_push_out(struct FieldObj *obj, struct FieldObj *other);
u8 objects_overlap(struct FieldObj *obj, struct FieldObj *other);

#endif /* GUARD_FIELD_OBJ_BOXES_H */
