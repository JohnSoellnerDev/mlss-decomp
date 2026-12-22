#ifndef GUARD_SCENE_SCENE_OBJ_H
#define GUARD_SCENE_SCENE_OBJ_H

#include "global.h"
#include "struct/stack_arg.h"

struct Room;

/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

void sprites_free(void);
struct Room *room_init(struct Room *obj, u8 kind, const u8 *tag, u32 speed, ByteArg arg5, ByteArg arg6);
void room_destroy(struct Room *obj, u32 flags);
void room_step(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_H */
