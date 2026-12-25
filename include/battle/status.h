#ifndef GUARD_BATTLE_STATUS_H
#define GUARD_BATTLE_STATUS_H

#include "global.h"

struct ActorPart;
struct TaskNode;

bool status_inflict(struct ActorPart *battler, u32 mask, s32 value, u32 extra);
void status_copy(struct ActorPart *src, struct ActorPart *dst);
s32 status_try_poison_short(struct ActorPart *battler, s32 chance);
s32 status_try_poison(struct ActorPart *battler, s32 chance);
bool status_try_down(struct ActorPart *battler, s32 value);
bool status_try_tripped(struct ActorPart *battler, s32 chance);
s32 status_try_heavy(struct ActorPart *battler, s32 chance);
s32 status_try_light(struct ActorPart *battler, s32 chance);

s32 status_change_pow(struct ActorPart *battler, u16 factor, s32 chance);
s32 status_change_def(struct ActorPart *battler, u16 factor, s32 chance);
s32 status_change_speed(struct ActorPart *battler, u16 factor, s32 chance);
void status_end_down(struct ActorPart *battler);
void status_end_weight(struct ActorPart *battler);

void bro_get_up_finish(struct TaskNode *task);
void bro_get_up_start(struct TaskNode *task);
void bro_cured_finish(struct TaskNode *task);
void bro_cured_wait(struct TaskNode *task);
void bro_cured_start(struct TaskNode *task);
void bro_cured_load(struct TaskNode *task);

void status_end_speed_down(struct ActorPart *battler);
void status_end_def_down(struct ActorPart *battler);
void status_end_pow_down(struct ActorPart *battler);
void status_end_sealed(struct ActorPart *battler);
void status_end_poison(struct ActorPart *battler);

s32 status_try_no_items(struct ActorPart *battler, s32 chance);
s32 status_try_no_hand(struct ActorPart *battler, s32 chance);
s32 status_try_no_hammer(struct ActorPart *battler, s32 chance);
s32 status_try_no_jump(struct ActorPart *battler, s32 chance);
void part_cache_front_sprite(struct ActorPart *battler);
void status_end_stats(struct ActorPart *battler, u32 mask);

#endif /* GUARD_BATTLE_STATUS_H */
