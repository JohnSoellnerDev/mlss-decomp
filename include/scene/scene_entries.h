#ifndef GUARD_SCENE_SCENE_ENTRIES_H
#define GUARD_SCENE_SCENE_ENTRIES_H

#include "global.h"

struct Obj;
struct SceneObj;

/* Builds a scene object's entries from its object definition and block table. */

void build_scene_children(struct SceneObj *obj, u32 def);
void build_object_table(struct Obj *obj);

#endif /* GUARD_SCENE_SCENE_ENTRIES_H */
