#ifndef GUARD_SCENE_SCENE_OBJ_H
#define GUARD_SCENE_SCENE_OBJ_H

#include "global.h"
#include "struct/stack_arg.h"

struct Room;

/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

void run_pending_obj_callbacks(void);
struct Room *init_scene_obj(struct Room *obj, u8 kind, const u8 *tag, u32 speed, ByteArg arg5, ByteArg arg6);
void obj_teardown_subs(struct Room *obj, u32 flags);
void scene_obj_state_dispatch(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_H */
