#ifndef GUARD_SCENE_SCENE_OBJ_H
#define GUARD_SCENE_SCENE_OBJ_H

#include "global.h"
#include "stack_arg.h"

struct SceneObj;

/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

void run_pending_obj_callbacks(void);
struct SceneObj *init_scene_obj(struct SceneObj *obj, u8 kind, const u8 *tag, u32 speed, ByteArg arg5, ByteArg arg6);
void obj_teardown_subs(struct SceneObj *obj, u32 flags);
void scene_obj_state_dispatch(struct SceneObj *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_H */
