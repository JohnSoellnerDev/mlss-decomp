#ifndef GUARD_BATTLE_STATUS_MARKERS_H
#define GUARD_BATTLE_STATUS_MARKERS_H

#include "global.h"

struct ActorPart;

/* Animates the status markers drawn over battle units. */

void update_world_objects(void);
void marker_flag100_update(struct ActorPart *obj);
void marker_flag1_update(struct ActorPart *obj);
void marker_flag2_update(struct ActorPart *obj);
void marker_cursor_update(struct ActorPart *obj);
void marker_flag400_update(struct ActorPart *obj);
void marker_flag800_update(struct ActorPart *obj);

#endif /* GUARD_BATTLE_STATUS_MARKERS_H */
