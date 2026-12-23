#ifndef GUARD_FIELD_ROOM_H
#define GUARD_FIELD_ROOM_H

#include "global.h"
#include "struct/stack_arg.h"

struct Room;

struct Room *room_init(struct Room *obj, u8 kind, const u8 *tag, u32 room, ByteArg arg5, ByteArg arg6);
void room_destroy(struct Room *obj, u32 flags);
void room_step(struct Room *obj);

#endif /* GUARD_FIELD_ROOM_H */
