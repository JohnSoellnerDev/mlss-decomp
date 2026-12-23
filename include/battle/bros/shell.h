#ifndef GUARD_BATTLE_BROS_SHELL_H
#define GUARD_BATTLE_BROS_SHELL_H

#include "global.h"

struct Actor;

u32 shell_start_bouncing(struct Actor *self);
void shell_kick_at_enemy(struct Actor *self);
void shell_fly_to_enemy(struct Actor *self);
void shell_fly_to_bro(struct Actor *self);
void shell_wait(struct Actor *self);
s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 kind);
s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 kind);
void shell_withdraw(struct Actor *self);
void shell_spin(struct Actor *self);
void shell_spin_wait(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_SHELL_H */
