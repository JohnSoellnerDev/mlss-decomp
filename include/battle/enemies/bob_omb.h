#ifndef GUARD_BATTLE_ENEMIES_BOB_OMB_H
#define GUARD_BATTLE_ENEMIES_BOB_OMB_H

#include "global.h"

struct Actor;

void bob_omb_hop_down(struct Actor *obj);
void bob_omb_set_off(struct Actor *obj);
void bob_omb_run(struct Actor *obj);
void bob_omb_explode(struct Actor *obj);
void bob_omb_stumble(struct Actor *obj);
s32 bob_omb_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void bob_omb_gone(struct Actor *obj);
void bob_omb_arrive(struct Actor *obj);
u32 time_bob_omb_run_and_explode(struct Actor *obj);
u32 bob_omb_run_and_explode(struct Actor *obj);
void bob_omb_stumble_end(struct Actor *obj);
void bob_omb_hop_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_BOB_OMB_H */
