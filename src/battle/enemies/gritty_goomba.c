/* Attack of the Gritty Goomba: a charge through the sand. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/damage.h"
#include "battle/enemies/gritty_goomba.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum GrittyGoombaAction
{
    GRITTY_GOOMBA_DUCKS = 2, /* and shakes itself */
    GRITTY_GOOMBA_THREATENS = 3, /* stands up tall */
    GRITTY_GOOMBA_WALKS = 4,
    GRITTY_GOOMBA_SHOWS_MARIO = 5, /* runs on the spot, like the next three */
    GRITTY_GOOMBA_READY_FOR_MARIO = 6,
    GRITTY_GOOMBA_SHOWS_LUIGI = 7,
    GRITTY_GOOMBA_READY_FOR_LUIGI = 8,
    GRITTY_GOOMBA_CHARGES = 9,
    GRITTY_GOOMBA_WALKS_HOME = 10
};

enum GrittyGoombaEffect
{
    EFFECT_GRITTY_GOOMBA_THREATENS = 0xE92, /* the screen gets dark and a picture scrolls over it */
    EFFECT_CHARGE_DUST = 0xED2
};

void gritty_goomba_charge_run(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = gritty_goomba_touch;
        obj->handlers[CONTACT_HAMMER] = gritty_goomba_hit_by_hammer;
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->baseZ, 0x199);
        sprite_set_action(obj, GRITTY_GOOMBA_CHARGES, 0, 0);
        effect_spawn_at(EFFECT_CHARGE_DUST, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->state = gritty_goomba_charge_dust;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void gritty_goomba_charge_dust(struct Actor *obj)
{
    if (++obj->timer > 15)
    {
        effect_spawn_at(EFFECT_CHARGE_DUST, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        obj->timer = 8;
        obj->state = gritty_goomba_charge_end;
    }
}

s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 missed = hammer_contact_check(obj, partner, face);

    if (missed != CONTACT_PARRIED)
        return missed;
    sound_stop_song(SE_ENEMY_RUN);
    bro_attack_hit(partner, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(partner) | HIT_HAMMER | HIT_COUNTER);
    obj->state = enemy_go_home_when_there;
    return CONTACT_PARRIED;
}

s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = enemy_go_home_when_there;
    return 0;
}

void gritty_goomba_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GRITTY_GOOMBA_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The Gritty Goomba's attack: walks to the middle, shows who it is after and runs into that hero. */
u32 gritty_goomba_charge(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = gritty_goomba_charge_start;
    return 1;
}

void gritty_goomba_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, GRITTY_GOOMBA_DUCKS, 0, 0);
        obj->state = gritty_goomba_charge_dig_out;
    }
}

void gritty_goomba_charge_dig_out(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        effect_spawn_at(EFFECT_GRITTY_GOOMBA_THREATENS, BASE_PX(obj), obj);
        sprite_set_action(obj, GRITTY_GOOMBA_THREATENS, 0, 0);
        obj->state = gritty_goomba_charge_approach;
        play_sound(SE_INHALE, -1);
    }
}

void gritty_goomba_charge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        MOVE_TO(obj, PIXELS(104), PIXELS(obj->work.place.y), obj->baseZ, 0x200);
        sprite_set_action(obj, GRITTY_GOOMBA_WALKS, 0, 0);
        obj->state = gritty_goomba_charge_show_target;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void gritty_goomba_charge_show_target(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, GRITTY_GOOMBA_SHOWS_MARIO, 0, 0);
        else
            sprite_set_action(obj, GRITTY_GOOMBA_SHOWS_LUIGI, 0, 0);
        obj->timer = 4;
        obj->state = gritty_goomba_charge_wind_up;
    }
}

void gritty_goomba_charge_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer < 0)
    {
        if (obj->work.aim.hero == PARTY_MARIO)
            sprite_set_action(obj, GRITTY_GOOMBA_READY_FOR_MARIO, 0, 0);
        else
            sprite_set_action(obj, GRITTY_GOOMBA_READY_FOR_LUIGI, 0, 0);
        obj->state = gritty_goomba_charge_run;
    }
}
