#ifndef GUARD_SCENE_CHAR_WALKER_H
#define GUARD_SCENE_CHAR_WALKER_H

#include "global.h"

struct CartObj;

/* Walker object that follows hero A through its walk and jump states, and a tracker that matches the
 * hero's speed. */

void cart_guide_animate(struct CartObj *obj);
void cart_guide_follow_mario(struct CartObj *obj);

#endif /* GUARD_SCENE_CHAR_WALKER_H */
