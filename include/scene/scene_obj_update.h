#ifndef GUARD_SCENE_SCENE_OBJ_UPDATE_H
#define GUARD_SCENE_SCENE_OBJ_UPDATE_H

#include "global.h"

struct PackObj;
struct SceneObj;

/* Per-frame update of the scene object, and the save and restore of its state. */

void scene_obj_update(struct SceneObj *obj);
void scene_obj_return_copy(struct PackObj *obj);
void obj_pack_attrs(struct PackObj *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_UPDATE_H */
