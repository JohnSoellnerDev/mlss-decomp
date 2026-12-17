#ifndef GUARD_SCENE_PAIR_FRAME_H
#define GUARD_SCENE_PAIR_FRAME_H

#include "global.h"

struct CtObj;
struct CtPair;
struct SceneObj;
struct SyncPair;

/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-object. */

void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag);
void sync_mode_353(struct SyncPair *pair);
void update_sub_objects(struct SyncPair *pair);
void pair_frame_update(struct CtPair *room);
void update_sub_frame(struct CtPair *room, struct CtObj *bro);

#endif /* GUARD_SCENE_PAIR_FRAME_H */
