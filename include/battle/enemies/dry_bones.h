#ifndef GUARD_BATTLE_ENEMIES_DRY_BONES_H
#define GUARD_BATTLE_ENEMIES_DRY_BONES_H

#include "global.h"

struct Actor;

void dry_bones_toss_head_approach(struct Actor *obj);
void dry_bones_toss_head_release(struct Actor *obj);
void thrown_head_fly(struct Actor *obj);
s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 kind);
s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
void thrown_head_wait(struct Actor *obj);
void thrown_head_return(struct Actor *obj);
void thrown_head_stop(struct Actor *obj);
void dry_bones_toss_head_end(struct Actor *obj);
void dry_bones_toss_head_aim(struct Actor *obj);
s32 dry_bones_toss_head(struct Actor *obj);
void dry_bones_toss_head_swing(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_DRY_BONES_H */
