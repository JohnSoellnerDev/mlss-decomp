#ifndef GUARD_SCENE_ENTITY_UPDATE_H
#define GUARD_SCENE_ENTITY_UPDATE_H

#include "global.h"

struct EntObj;
struct Room;

/* Entity update for a scene object: per-entity steps, collision masks, the key test and the
 * button-sequence check. */

void obj_update_entities(struct EntObj *obj);
void process_obj_entries(struct EntObj *obj);
u32 obj_collision_mask(struct Room *owner, u32 idx);
u8 obj_test_mode(struct Room *obj, u32 mode);
u32 obj_sequence_step(struct Room *obj);

#endif /* GUARD_SCENE_ENTITY_UPDATE_H */
