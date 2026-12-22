#ifndef GUARD_SCENE_CHAR_WALKER_H
#define GUARD_SCENE_CHAR_WALKER_H

#include "global.h"

struct StateObj;
struct CharTracker;

/* Walker object that follows hero A through its walk and jump states, and a tracker that matches the
 * hero's speed. */

void obj_state_load_step(struct StateObj *obj);
void obj_track_char_a(struct CharTracker *obj);

#endif /* GUARD_SCENE_CHAR_WALKER_H */
