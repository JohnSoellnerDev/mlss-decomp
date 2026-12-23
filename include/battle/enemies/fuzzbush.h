#ifndef GUARD_BATTLE_ENEMIES_FUZZBUSH_H
#define GUARD_BATTLE_ENEMIES_FUZZBUSH_H

#include "global.h"

struct Actor;

void fuzzbush_throw_release(struct Actor *obj);
void burr_fly(struct Actor *obj);
s32 burr_touch(struct Actor *obj, struct Actor *other, s32 face);
void fuzzbush_throw_recover(struct Actor *obj);
u32 fuzzbush_throw_other_first(struct Actor *obj);
u32 fuzzbush_throw(struct Actor *obj);
void fuzzbush_throw_next(struct Actor *obj);
void fuzzbush_throw_start(struct Actor *obj);
void fuzzbush_throw_end(struct Actor *obj);
void fuzzbush_throw_walk(struct Actor *obj);
void fuzzbush_throw_arrive(struct Actor *obj);
void fuzzbush_throw_shake(struct Actor *obj);
void fuzzbush_throw_raise(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_FUZZBUSH_H */
