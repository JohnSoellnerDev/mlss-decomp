#ifndef GUARD_SCENE_CHAR_WALKER_H
#define GUARD_SCENE_CHAR_WALKER_H

#include "global.h"

struct TransObj;

/* Walker object that follows hero A through its walk and jump states, and a tracker that matches the
 * hero's speed. */

void obj_state_load_step(struct TransObj *obj);
void obj_track_char_a(struct TransObj *obj);

#endif /* GUARD_SCENE_CHAR_WALKER_H */
