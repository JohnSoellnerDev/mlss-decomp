#ifndef GUARD_SCENE_SCENE_ENTRIES_H
#define GUARD_SCENE_SCENE_ENTRIES_H

#include "global.h"

struct Room;

/* Builds a scene object's entries from its object definition and block table. */

void room_build_entries(struct Room *obj, u32 def);
void room_build_blocks(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_ENTRIES_H */
