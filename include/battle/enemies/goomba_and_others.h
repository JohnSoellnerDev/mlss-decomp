#ifndef GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H
#define GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H

#include "global.h"

struct Actor;

/* Of the Beanie and of the Gold Beanie, which differ only in their colours */
enum BeanieAction
{
    BEANIE_WALKS = 2,
    BEANIE_RUNS_ON_THE_SPOT = 3,
    BEANIE_RUNS = 4,
    BEANIE_SOMERSAULTS = 5 /* backwards */
};

void attack_ram_fly(struct Actor *obj);

void attack_ram_return(struct Actor *obj);
void goomba_charge_run(struct Actor *obj);
void goomba_charge_back_off(struct Actor *obj);
void bill_blaster_fire_shoot(struct Actor *obj);
void beanie_rush_run(struct Actor *obj);
void beanie_rush_back_off(struct Actor *obj);
void beanie_feint_hop_back(struct Actor *obj);
void beanie_feint_run(struct Actor *obj);
void beanie_feint_back_off(struct Actor *obj);

void dry_bones_throw_approach(struct Actor *obj);
void dry_bones_throw_release(struct Actor *obj);
void dry_bones_head_fly(struct Actor *obj);
s32 dry_bones_head_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
s32 dry_bones_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
void dry_bones_head_fly_back(struct Actor *obj);
void rex_charge_run(struct Actor *obj);
void rex_charge_back_off(struct Actor *obj);

void fighter_fly_hop_approach_fly(struct Actor *obj);
void fighter_fly_hop_halfway(struct Actor *obj);
void fighter_fly_hop_halfway_fly(struct Actor *obj);
void fighter_fly_hop_at_hero(struct Actor *obj);
void fighter_fly_hop_at_hero_fly(struct Actor *obj);
void fighter_fly_hop_end(struct Actor *obj);
void fighter_fly_hop_in_place(struct Actor *obj);

s32 fighter_fly_hop(struct Actor *obj);
s32 rex_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 rex_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 rex_touch(struct Actor *obj, struct Actor *partner, s32 face);
s32 rex_charge(struct Actor *obj);
void dry_bones_head_return(struct Actor *obj);
void dry_bones_head_knocked_back(struct Actor *obj);
void dry_bones_throw_end(struct Actor *obj);
void dry_bones_throw_wind_up(struct Actor *obj);
s32 dry_bones_throw_head(struct Actor *obj);

s32 beanie_feint(struct Actor *obj);
s32 beanie_rush(struct Actor *obj);
s32 bullet_bill_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
s32 bullet_bill_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
void bullet_bill_start(struct Actor *obj);
void bill_blaster_fire_end(struct Actor *obj);
s32 bill_blaster_fire(struct Actor *obj);
s32 goomba_charge(struct Actor *obj);
s32 attack_ram(struct Actor *obj);
s32 attack_end(struct Actor *obj);
s32 attack_wait(struct Actor *obj);
s32 attack_touch(struct Actor *obj);

void fighter_fly_hop_approach(struct Actor *obj);
void rex_charge_approach(struct Actor *obj);
void dry_bones_throw_swing(struct Actor *obj);
void beanie_feint_approach(struct Actor *obj);
void beanie_rush_approach(struct Actor *obj);
void bullet_bill_fall(struct Actor *obj);
void bullet_bill_fly(struct Actor *obj);
void goomba_charge_approach(struct Actor *obj);

void attack_ram_start(struct Actor *obj);
void attack_end_state(struct Actor *obj);
void attack_wait_state(struct Actor *obj);
void attack_touch_start(struct Actor *obj);
void rex_charge_wind_up(struct Actor *obj);
void beanie_feint_wind_up(struct Actor *obj);
void beanie_rush_wind_up(struct Actor *obj);
s32 beanie_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 beanie_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 beanie_touch(struct Actor *obj, struct Actor *partner, s32 face);
void goomba_charge_wind_up(struct Actor *obj);
void attack_touch_state(struct Actor *obj);
void beanie_feint_first_run(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_GOOMBA_AND_OTHERS_H */
