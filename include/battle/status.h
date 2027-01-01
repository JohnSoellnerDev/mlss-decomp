#ifndef GUARD_BATTLE_STATUS_H
#define GUARD_BATTLE_STATUS_H

#include "global.h"

struct ActorPart;
struct TaskNode;

bool status_inflict(ActorPart *battler, u32 mask, s32 value, u32 extra);
void status_copy(ActorPart *src, ActorPart *dst);
bool status_try_poison_short(ActorPart *battler, s32 chance);
bool status_try_down(ActorPart *battler, s32 value);
bool status_try_tripped(ActorPart *battler, s32 chance);
bool status_try_heavy(ActorPart *battler, s32 chance);
bool status_try_light(ActorPart *battler, s32 chance);

bool status_change_pow(ActorPart *battler, u16 factor, s32 chance);
bool status_change_def(ActorPart *battler, u16 factor, s32 chance);
bool status_change_speed(ActorPart *battler, u16 factor, s32 chance);
void status_end_down(ActorPart *battler);
void status_end_weight(ActorPart *battler);

void bro_get_up_finish(TaskNode *task);
void bro_cured_finish(TaskNode *task);
void bro_cured_wait(TaskNode *task);
void bro_cured_start(TaskNode *task);
void bro_cured_load(TaskNode *task);

void status_end_speed_down(ActorPart *battler);
void status_end_def_down(ActorPart *battler);
void status_end_pow_down(ActorPart *battler);
void status_end_sealed(ActorPart *battler);
void status_end_poison(ActorPart *battler);

void part_cache_front_sprite(ActorPart *battler);
void status_end_stats(ActorPart *battler, u32 mask);

#endif /* GUARD_BATTLE_STATUS_H */
