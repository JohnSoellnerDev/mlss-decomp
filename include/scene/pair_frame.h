#ifndef GUARD_SCENE_PAIR_FRAME_H
#define GUARD_SCENE_PAIR_FRAME_H

#include "global.h"

struct FieldObj;
struct Room;
struct Room;

/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-object. */

void bros_set_pair_move(struct Room *obj, u32 mode, u32 flag);
void back_bro_update_slowdown(struct Room *pair);
void bros_update_exhausted(struct Room *pair);
void bros_step_walking(struct Room *room);
void bro_step_collisions(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_SCENE_PAIR_FRAME_H */
