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
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum GrittyGoombaAction
{
    GRITTY_GOOMBA_DUCKS = 2,     /* and shakes itself */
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

static void gritty_goomba_charge_dust(struct Actor *obj);
static void gritty_goomba_charge_start(struct Actor *obj);
static void gritty_goomba_charge_dig_out(struct Actor *obj);
static void gritty_goomba_charge_approach(struct Actor *obj);
static void gritty_goomba_charge_show_target(struct Actor *obj);
static void gritty_goomba_charge_wind_up(struct Actor *obj);
static void gritty_goomba_charge_end(struct Actor *obj);
static s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 face);
static s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

static void gritty_goomba_charge_run(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = gritty_goomba_touch;
        obj->handlers[CONTACT_HAMMER] = gritty_goomba_hit_by_hammer;

        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, GRITTY_GOOMBA_CHARGES, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_CHARGE_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
        obj->state = gritty_goomba_charge_dust;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

static void gritty_goomba_charge_dust(struct Actor *obj)
{
    if (++obj->timer >= 16)
    {
        effect_spawn_at(EFFECT_CHARGE_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
    }

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        obj->timer = 8;
        obj->state = gritty_goomba_charge_end;
    }
}

/* The Gritty Goomba's attack: walks to the middle, shows who it is after and runs into that hero. */
u32 gritty_goomba_charge(struct Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[AIM_HERO] = PARTY_MARIO;
    else
        obj->work[AIM_HERO] = PARTY_LUIGI;

    obj->state = gritty_goomba_charge_start;
    return 1;
}

static void gritty_goomba_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, GRITTY_GOOMBA_DUCKS, SAME_SPRITE, 0);
        obj->state = gritty_goomba_charge_dig_out;
    }
}

static void gritty_goomba_charge_dig_out(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        effect_spawn_at(EFFECT_GRITTY_GOOMBA_THREATENS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        sprite_set_action(obj, GRITTY_GOOMBA_THREATENS, SAME_SPRITE, 0);
        obj->state = gritty_goomba_charge_approach;
        play_sound(SE_INHALE, -1);
    }
}

static void gritty_goomba_charge_approach(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->targetX = 104 * ONE_PIXEL;
        obj->targetY = obj->work[PLACE_Y] * ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, GRITTY_GOOMBA_WALKS, SAME_SPRITE, 0);
        obj->state = gritty_goomba_charge_show_target;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

static void gritty_goomba_charge_show_target(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);

        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, GRITTY_GOOMBA_SHOWS_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, GRITTY_GOOMBA_SHOWS_LUIGI, SAME_SPRITE, 0);

        obj->timer = 4;
        obj->state = gritty_goomba_charge_wind_up;
    }
}

static void gritty_goomba_charge_wind_up(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer < 0)
    {
        if (obj->work[AIM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, GRITTY_GOOMBA_READY_FOR_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, GRITTY_GOOMBA_READY_FOR_LUIGI, SAME_SPRITE, 0);

        obj->state = gritty_goomba_charge_run;
    }
}

static void gritty_goomba_charge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, GRITTY_GOOMBA_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 gritty_goomba_touch(struct Actor *obj, struct Actor *partner, s32 face)
{
    sound_stop_song(SE_ENEMY_RUN);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    obj->state = enemy_go_home_when_there;

    return 0;
}

static s32 gritty_goomba_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    sound_stop_song(SE_ENEMY_RUN);
    bro_attack_hit(partner, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                   (partner->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER);
    obj->state = enemy_go_home_when_there;

    return CONTACT_PARRIED;
}
