#ifndef GUARD_SCENE_PAIR_FRAME_H
#define GUARD_SCENE_PAIR_FRAME_H

#include "global.h"

struct FieldObj;
struct Room;
struct Room;

/* Puts the bros into a technique without its beginning (when a room is entered with it) and updates them
 * while they just walk. */

void bros_set_pair_move(struct Room *obj, u32 mode, u32 unstick);
void back_bro_update_slowdown(struct Room *pair);
void bros_update_exhausted(struct Room *pair);
void bros_step_walking(struct Room *room);
void bro_step_collisions(struct Room *room, struct FieldObj *bro);

#endif /* GUARD_SCENE_PAIR_FRAME_H */
