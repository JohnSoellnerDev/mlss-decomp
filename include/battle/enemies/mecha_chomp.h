#ifndef GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H
#define GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H

#include "global.h"

struct Actor;

void mecha_chomp_launch_approach(struct Actor *obj);
void mecha_chomp_launch_shoot(struct Actor *obj);
void chomp_head_fly(struct Actor *obj);
void chomp_head_wait(struct Actor *obj);
void chomp_chain_follow(struct Actor *obj);
s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 face);
void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h);
void chomp_head_return(struct Actor *obj);
void chomp_head_arrive(struct Actor *obj);

void mecha_chomp_launch_wait(struct Actor *obj);
void mecha_chomp_launch_arrive(struct Actor *obj);
s32 mecha_chomp_launch_feint(struct Actor *obj);
s32 mecha_chomp_launch(struct Actor *obj);

void mecha_chomp_init(struct Actor *obj);
void mecha_chomp_launch_go_home(struct Actor *obj);
void mecha_chomp_launch_open(struct Actor *obj);
void mecha_chomp_launch_start(struct Actor *obj);
void mecha_chomp_add_part(struct Actor *obj);
void mecha_chomp_launch_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_CHOMP_H */
