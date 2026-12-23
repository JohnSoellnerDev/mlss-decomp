#ifndef GUARD_FIELD_ROOM_H
#define GUARD_FIELD_ROOM_H

#include "global.h"
#include "struct/stack_arg.h"

struct Room;

struct Room *room_init(struct Room *room, u8 prio, const u8 *tag, u32 id, BoolArg runsEnterScript,
                       BoolArg unusedArg);
void room_destroy(struct Room *room, u32 flags);
void room_step(struct Room *room);

#endif /* GUARD_FIELD_ROOM_H */
