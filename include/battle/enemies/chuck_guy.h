#ifndef GUARD_BATTLE_ENEMIES_CHUCK_GUY_H
#define GUARD_BATTLE_ENEMIES_CHUCK_GUY_H

#include "global.h"

struct Actor;

void chuck_guy_hop_down(struct Actor *obj);
void chuck_guy_ram_run(struct Actor *obj);
void chuck_guy_ram_return(struct Actor *obj);
void chuck_guy_ram_end(struct Actor *obj);
void chuck_guy_arrive(struct Actor *obj);

u32 chuck_guy_stab(struct Actor *obj);
u32 chuck_guy_ram(struct Actor *obj);
void chuck_guy_wait(struct Actor *obj);
void chuck_guy_attack_start(struct Actor *obj);
void chuck_guy_set_off(struct Actor *obj);
s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 face);
s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);

void chuck_guy_stab_run(struct Actor *obj);
void chuck_guy_ram_stop(struct Actor *obj);
void chuck_guy_stab_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHUCK_GUY_H */
