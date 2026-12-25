#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H

#include "global.h"

struct Actor;

/* Actions of the soul; all its parts play them together. */
enum SoulAction
{
    SOUL_STANDS = 0,

    /* A light flashes in each of its eyes: high for a bolt that will fly over its hero, low for one that will
     * strike the ground. */
    SOUL_SIGNALS_OVER_MARIO = 7,
    SOUL_SIGNALS_OVER_LUIGI = 8,
    SOUL_SIGNALS_OVER_BOTH = 9,
    SOUL_SIGNALS_STRIKES = 10,
    SOUL_RAISES_ARMS = 11,
    SOUL_HOLDS_ARMS_UP = 12,
    SOUL_SHOOTS_LIGHTNING = 13,

    SOUL_CALLS_HELPER = 15,
    SOUL_SENDS_HELPER = 16,
    SOUL_OPENS_MOUTH = 17, /* gathers lightning, or gives the helper an order */
    SOUL_CLOSES_MOUTH = 18,

    SOUL_CHARGES_BALL = 19,
    SOUL_THROWS_BALL = 20,
    SOUL_CALLS_PHANTOMS = 21,
    SOUL_SENDS_PHANTOMS = 22,
    SOUL_ENDS_PHANTOMS = 23,
    SOUL_DRAWS_ARMS_IN = 24,

    SOUL_WITHOUT_ARMS = 25,
    SOUL_POINTS_UP = 32, /* with the left arm */
    SOUL_LOWERS_ARM = 33,
    SOUL_LOOKS_UP = 39, /* without arms; its eyes flash */
    SOUL_LOOKS_DOWN = 40
};

void soul_lightning_raise_arms(struct Actor *obj);
void soul_lightning_freeze(struct Actor *obj);
void soul_lightning_gather(struct Actor *obj);
void soul_lightning_shoot(struct Actor *obj);
void soul_lightning_unfreeze(struct Actor *obj);

void lightning_strike(struct Actor *obj);
void lightning_fade(struct Actor *obj);
void lightning_impact(struct Actor *obj);
s32 lightning_stretch(struct Actor *obj);

void soul_dark_ball_throw(struct Actor *obj);
void dark_ball_sink(struct Actor *shot);
s32 dark_ball_hit_by_hammer(struct Actor *shot, struct Actor *hero, s32 face);

void soul_phantoms_send(struct Actor *obj);
void phantom_vanish(struct Actor *obj);
void phantom_dash_start(struct Actor *obj);
s32 phantom_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
void phantom_fly_back(struct Actor *obj);

void soul_helper_call_send(struct Actor *obj);
void helper_take_shape(struct Actor *obj);
void helper_shoot_change_spot(struct Actor *obj);
void helper_shoot_add_shot(struct Actor *obj);
void soul_helper_strike_order(struct Actor *obj);
void helper_strike_go_back(struct Actor *obj);
void helper_strike_end(struct Actor *obj);
void helper_strike_wind_up(struct Actor *obj);
void soul_helper_strike_watch(struct Actor *obj);
void helper_shot_land(struct Actor *obj);
void helper_shoot_arrive(struct Actor *obj);
void helper_shoot_turn(struct Actor *obj);
void soul_helper_call_end(struct Actor *obj);

void phantom_remove(struct Actor *obj);
s32 phantom_touch(struct Actor *obj, struct Actor *partner, s32 face);
void phantom_trail_dash(struct Actor *obj);
void phantom_dash(struct Actor *obj);
void phantom_face_hero(struct Actor *obj);
void phantom_move_on(struct Actor *obj);
void phantom_appear(struct Actor *obj);
void soul_phantoms_end(struct Actor *obj);
s32 dark_ball_touch(struct Actor *obj, struct Actor *partner, s32 face);
void dark_ball_remove(struct Actor *obj);
void dark_ball_above_hero(struct Actor *obj);
void soul_dark_ball_end(struct Actor *obj);
void soul_lightning_shooting(struct Actor *obj);
void lightning_hand_glow(struct Actor *obj);
void hero_frozen(struct Actor *obj);

u32 soul_phantoms(struct Actor *obj);
u32 soul_dark_ball(struct Actor *obj);
u32 soul_helper_strike(struct Actor *obj);
u32 soul_helper_dismiss(struct Actor *obj);
u32 soul_helper_shoot(struct Actor *obj);
u32 soul_helper_call(struct Actor *obj);
u32 soul_lightning(struct Actor *obj);
s32 helper_strike_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void soul_helper_remove(struct Actor *obj);
void helper_shot_burst(struct Actor *obj);
void helper_shoot_charge(struct Actor *obj);
void soul_helper_shoot_order(struct Actor *obj);
void soul_helper_call_charge(struct Actor *obj);

void phantom_aim(struct Actor *obj);
void soul_phantoms_charge(struct Actor *obj);
void soul_dark_ball_charge(struct Actor *obj);
void soul_lightning_lower_arms(struct Actor *obj);
void soul_lightning_show(struct Actor *obj);
void helper_shoot_open(struct Actor *obj);
void soul_helper_shoot_watch(struct Actor *obj);
void soul_phantoms_start(struct Actor *obj);
void helper_shoot_start(struct Actor *obj);
void soul_helper_shoot_end(struct Actor *obj);
void helper_shoot_begin_fan(struct Actor *obj);
void helper_shoot_fan(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_H */
