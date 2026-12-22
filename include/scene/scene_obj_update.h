#ifndef GUARD_SCENE_SCENE_OBJ_UPDATE_H
#define GUARD_SCENE_SCENE_OBJ_UPDATE_H

#include "global.h"

struct Room;

/* Per-frame update of the scene object, and the save and restore of its state. */

void room_update(struct Room *obj);
void room_save_backup(struct Room *obj);
void room_restore_backup(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_UPDATE_H */
