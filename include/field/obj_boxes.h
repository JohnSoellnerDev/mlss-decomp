#ifndef GUARD_FIELD_OBJ_BOXES_H
#define GUARD_FIELD_OBJ_BOXES_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct RoomExit;
struct RoomZone;
struct RoomZoneTable;

/* What a bro touches: the zones and exits of the room, the objects he runs into, and the order in which
 * objects are drawn. */

void obj_sort_among(struct FieldObj *obj, struct FieldObj **list, s32 count);
struct RoomZone *bro_find_zone(struct FieldObj *bro, struct RoomZoneTable *table);
struct RoomExit *bro_find_exit(struct FieldObj *bro, struct RoomExit *exit, s32 *offsetX, s32 *offsetY,
                               ByteArg groundedArg, ByteArg useDirArg);
void bro_clear_contacts(struct FieldObj *bro);
void bro_resolve_contacts(struct FieldObj *bro, struct FieldObj **list, s32 count, u8 buried);
u8 bro_touches_obj(struct FieldObj *bro, struct FieldObj *other);
u8 bro_overlaps_obj(struct FieldObj *bro, struct FieldObj *other);

#endif /* GUARD_FIELD_OBJ_BOXES_H */
