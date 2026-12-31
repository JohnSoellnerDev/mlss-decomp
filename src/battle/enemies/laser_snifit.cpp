/* Attack of the Laser Snifit: a beam in two halves. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/laser_snifit.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* the beam of a Laser Snifit */
enum LaserWork
{
    LASER_X, /* where the Snifit stands, in pixels from the hero */
    LASER_HEIGHT,
    LASER_CHARGE /* frames */
};

enum LaserSnifitAction
{
    LASER_SNIFIT_WALKS = 2,
    LASER_SNIFIT_GETS_READY = 3,
    LASER_SNIFIT_CHARGES = 4,
    LASER_SNIFIT_DRAWS_BACK = 5,
    LASER_SNIFIT_SHOOTS = 6
};

enum LaserSprite
{
    SPRITE_LASER_FRONT = 0x408E, /* the left half of an upright ring */
    SPRITE_LASER_BACK = 0x408F
};

enum LaserSnifitEffect
{
    EFFECT_LASER_SNIFIT_CHARGES = 0x10E6,
    EFFECT_LASER_SNIFIT_SHOOTS = 0x10EE /* small stars */
};

#define SE_LASER_SNIFIT_SHOOTS 0xD3
#define LASER_FULL_SIZE        0x140 /* 8.8 */

static void laser_beam_grow(struct Actor *obj);
static void laser_snifit_beam_approach(struct Actor *obj);
static void laser_snifit_beam_arrive(struct Actor *obj);
static void laser_snifit_beam_ready(struct Actor *obj);
static void laser_snifit_beam_charge(struct Actor *obj);
static void laser_snifit_beam_charge_wait(struct Actor *obj);
static void laser_snifit_beam_end(struct Actor *obj);
static void laser_beam_fly(struct Actor *obj);

/* A new half of the beam starts thin and grows */
static void beam_init(struct Actor *beam, struct Actor *obj)
{
    beam->state = laser_beam_grow;

    beam->onEnd = actor_end_attack;
    beam->attack = obj->attack;
    beam->target = obj->target;

    contact_list_add_enemy(beam);

    beam->dx = FIXED(1);
    beam->timer = 0;

    beam->work[0] = obj->work[0];
    beam->work[1] = obj->work[1];
    beam->work[2] = obj->work[2];
    beam->work[3] = obj->work[3];

    beam->drawGroup = obj->drawGroup;
    beam->sprite->scaleX = FIXED(0.0625);
}

/* Sends out the front and the back half of the beam. They grow until the timer of the Snifit, then fly
 * off. */
static void laser_snifit_beam_shoot(struct Actor *obj)
{
    struct Actor *front;
    struct Actor *back;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_SHOOTS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_LASER_SNIFIT_SHOOTS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->state = laser_snifit_beam_end;

        front = actor_spawn(obj->part, SPRITE_LASER_FRONT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 1,
                            TO_PIXELS(obj->baseZ) + obj->work[LASER_HEIGHT], obj->sprite->flipX, 1);
        obj->child = front;
        front->shadow = 2;
        front->hitOnce = obj->hitOnce;
        front->skipHurt = obj->skipHurt;

        beam_init(front, obj);
        front->sprite->scaleY = FIXED(0.0625);

        back = actor_spawn(obj->part, SPRITE_LASER_BACK, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 1,
                           TO_PIXELS(obj->baseZ) + obj->work[LASER_HEIGHT], obj->sprite->flipX, 1);
        front->child = back;
        back->shadow = 2;
        back->hitOnce = obj->hitOnce;
        back->skipHurt = obj->skipHurt;

        beam_init(back, obj);
        back->sprite->scaleY = FIXED(0.0625);

        play_sound(SE_LASER_SNIFIT_SHOOTS, -1);
    }
}

static void laser_beam_grow(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    if (obj->sprite->scaleX < LASER_FULL_SIZE)
    {
        obj->sprite->scaleX += FIXED(0.05);
        obj->sprite->scaleY += FIXED(0.05);

        obj->posX = obj->baseX - 128;
        screenX = TO_PIXELS(obj->posX);
        screenY = TO_PIXELS(obj->posY);
        screenH = TO_PIXELS(obj->posZ);
        world_to_screen(&screenX, &screenY, &screenH, 0);
    }
    else
    {
        obj->sprite->scaleX = LASER_FULL_SIZE;
        obj->sprite->scaleY = LASER_FULL_SIZE;
    }

    if (obj->part->body.timer == 0)
    {
        obj->sprite->scaleX = LASER_FULL_SIZE;
        obj->sprite->scaleY = LASER_FULL_SIZE;
        obj->state = laser_beam_fly;
    }
}

/* The Laser Snifit's attack: stands in front of the hero, charges and shoots a beam at work[LASER_HEIGHT]. */
u32 laser_snifit_beam(struct Actor *obj)
{
    obj->state = laser_snifit_beam_approach;
    return 1;
}

static void laser_snifit_beam_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    obj->targetX = target->part->homeX + PIXELS(obj->work[LASER_X]);
    obj->targetY = target->part->homeY;
    obj->targetZ = target->part->homeZ;

    obj->arrived = 1;
    obj->motionSpeed = FIXED(2);
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, LASER_SNIFIT_WALKS, SAME_SPRITE, 0);
    obj->state = laser_snifit_beam_arrive;
    play_sound(SE_ENEMY_WALK, -1);
}

static void laser_snifit_beam_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = laser_snifit_beam_ready;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

static void laser_snifit_beam_ready(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, LASER_SNIFIT_GETS_READY, SAME_SPRITE, 0);
        obj->state = laser_snifit_beam_charge;
    }
}

static void laser_snifit_beam_charge(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_CHARGES, SAME_SPRITE, 0);
        obj->timer = obj->work[LASER_CHARGE];
        obj->state = laser_snifit_beam_charge_wait;
        effect_spawn_at(EFFECT_LASER_SNIFIT_CHARGES, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        play_sound(SE_CHARGE_UP, -1);
    }
}

static void laser_snifit_beam_charge_wait(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, LASER_SNIFIT_DRAWS_BACK, SAME_SPRITE, 0);
        obj->state = laser_snifit_beam_shoot;
    }
}

static void laser_snifit_beam_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_WALKS, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void laser_beam_fly(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->dx += FIXED(0.08);
    obj->posX = obj->baseX - obj->dx;
    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenH = TO_PIXELS(obj->posZ);
    world_to_screen(&screenX, &screenY, &screenH, 0);
    if (screenX < -16)
        actor_release(obj);
}
