#ifndef GUARD_BATTLE_STATUS_MARKS_H
#define GUARD_BATTLE_STATUS_MARKS_H

#include "global.h"

struct ActorPart;

void status_marks_update(void);
void status_mark_down(struct ActorPart *obj);
void status_mark_poison_short(struct ActorPart *obj);
void status_mark_poison(struct ActorPart *obj);
void status_mark_stats(struct ActorPart *obj);
void status_mark_heavy(struct ActorPart *obj);
void status_mark_light(struct ActorPart *obj);

#endif /* GUARD_BATTLE_STATUS_MARKS_H */
