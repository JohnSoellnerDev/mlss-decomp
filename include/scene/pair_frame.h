#ifndef GUARD_SCENE_PAIR_FRAME_H
#define GUARD_SCENE_PAIR_FRAME_H

#include "global.h"

struct FieldObj;
struct Room;
struct Room;

/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-object. */

void pair_set_mode(struct Room *obj, u32 mode, u32 flag);
void sync_mode_353(struct Room *pair);
void update_sub_objects(struct Room *pair);
void pair_frame_update(struct Room *room);
void update_sub_frame(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_SCENE_PAIR_FRAME_H */
