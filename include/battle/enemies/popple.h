#ifndef GUARD_BATTLE_ENEMIES_POPPLE_H
#define GUARD_BATTLE_ENEMIES_POPPLE_H

#include "global.h"

struct Actor;

/* Actions of Popple's sprite */
enum PoppleAction
{
    POPPLE_STANDS = 0,
    POPPLE_WALKS = 2,
    POPPLE_AIMS_AT_MARIO = 4, /* runs on the spot */
    POPPLE_AIMS_AT_LUIGI = 6, /* the same with his face turned to him */
    POPPLE_DASHES = 7,
    POPPLE_SEARCHES_POCKETS = 8, /* grins to the left and to the right */
    POPPLE_SHOWS_LOOT = 9, /* with raised hands */
    POPPLE_REACHES_BACK = 10,
    POPPLE_SWINGS_ARM = 11,
    POPPLE_HAS_THROWN = 12,
    POPPLE_RUSH_WALKS = 13, /* the attack popple_rush has its own set of the same pictures */
    POPPLE_RUSH_AIMS_AT_MARIO = 15,
    POPPLE_RUSH_AIMS_AT_LUIGI = 17,
    POPPLE_RUSHES = 18,
    POPPLE_FINDS_NOTHING = 19, /* his grin fades */
    POPPLE_BECKONS = 47, /* waves Rookie nearer */
    POPPLE_WAITS_FOR_ROOKIE = 48 /* turned to him */
};

void popple_steal_walk_up(struct Actor *obj);
void popple_steal_dash(struct Actor *obj);
void popple_steal_step_back(struct Actor *obj);
void popple_steal_show_loot(struct Actor *obj);
void popple_steal_walk_home(struct Actor *obj);
s32 popple_steal_touch(struct Actor *obj, struct Actor *hit, s32 kind);
void actor_toss_used_item(struct Actor *obj);
void used_item_fly(struct Actor *item);
void popple_throw_item_release(struct Actor *obj);
void thrown_item_fly(struct Actor *obj);
void popple_rush_walk_up(struct Actor *obj);
void popple_rush_dash(struct Actor *obj);
void popple_rush_step_back(struct Actor *obj);
void popple_rush_end(struct Actor *obj);
s32 popple_rush_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 popple_rush_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_rush_wind_up(struct Actor *obj);
s32 thrown_item_caught(struct Actor *obj, struct Actor *partner, s32 kind);
void thrown_item_start(struct Actor *obj);
void popple_throw_item_end(struct Actor *obj);
void hero_robbed_sink(struct Actor *obj);
void popple_steal_end(struct Actor *obj);
void popple_steal_dash_end(struct Actor *obj);
s32 popple_steal_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void popple_steal_wind_up(struct Actor *obj);
s32 popple_rush(struct Actor *obj);
s32 popple_throw_item(struct Actor *obj);
s32 popple_use_item(struct Actor *obj);
s32 popple_steal(struct Actor *obj);
s32 popple_random_attack(struct Actor *obj);
void popple_rush_wait(struct Actor *obj);
void thrown_item_remove(struct Actor *obj);
void popple_throw_item_take(struct Actor *obj);
void popple_use_item_take(struct Actor *obj);
void popple_steal_wait(struct Actor *obj);
void popple_throw_item_wind_up(struct Actor *obj);
void popple_use_item_wind_up(struct Actor *obj);
void popple_throw_item_swing(struct Actor *obj);
void popple_use_item_swing(struct Actor *obj);
void popple_use_item_toss(struct Actor *obj);
void popple_use_item_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_POPPLE_H */
