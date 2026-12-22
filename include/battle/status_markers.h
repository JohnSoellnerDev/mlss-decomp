#ifndef GUARD_BATTLE_STATUS_MARKERS_H
#define GUARD_BATTLE_STATUS_MARKERS_H

#include "global.h"

struct ActorPart;

/* The small pictures over a battler that show his statuses. Each is one or two OAM entries that are put in
 * front of the ones of his sprite, so they are drawn with it. */

void status_marks_update(void);
void status_mark_down(struct ActorPart *obj);
void status_mark_poison_short(struct ActorPart *obj);
void status_mark_poison(struct ActorPart *obj);
void status_mark_stats(struct ActorPart *obj);
void status_mark_heavy(struct ActorPart *obj);
void status_mark_light(struct ActorPart *obj);

#endif /* GUARD_BATTLE_STATUS_MARKERS_H */
