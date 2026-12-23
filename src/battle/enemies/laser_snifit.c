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
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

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

#define LASER_FULL_SIZE 0x140 /* 8.8 */

/* Sends out the front and the back half of the beam. They grow until the timer of the Snifit, then fly
 * off. */
void laser_snifit_beam_shoot(struct Actor *obj)
{
    struct Actor *front;
    struct Actor *back;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_SHOOTS, 0, 0);
        effect_spawn_at(EFFECT_LASER_SNIFIT_SHOOTS, BASE_PX(obj), obj);
        obj->state = laser_snifit_beam_end;
        front = actor_spawn(obj->part, SPRITE_LASER_FRONT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 1,
                            TO_PIXELS(obj->baseZ) + obj->work.laser.height, obj->sprite->oam.flipX, 1);
        obj->child = front;
        obj_child_flags(obj, front, 2);
        front->state = laser_beam_grow;
        SEND_SHOT(front, obj);
        front->u.dx = 0x100;
        front->timer = 0;
        pass_work(front, obj);
        front->drawGroup = obj->drawGroup;
        front->sprite->scaleX = 0x10;
        front->sprite->scaleY = 0x10;
        back = actor_spawn(obj->part, SPRITE_LASER_BACK, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 1,
                           TO_PIXELS(obj->baseZ) + obj->work.laser.height, obj->sprite->oam.flipX, 1);
        front->child = back;
        obj_child_flags(obj, back, 2);
        back->state = laser_beam_grow;
        SEND_SHOT(back, obj);
        back->u.dx = 0x100;
        back->timer = 0;
        pass_work(back, obj);
        back->drawGroup = obj->drawGroup;
        back->sprite->scaleX = 0x10;
        back->sprite->scaleY = 0x10;
        play_sound(SE_LASER_SNIFIT_SHOOTS, -1);
    }
}

void laser_beam_grow(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    if (obj->sprite->scaleX < LASER_FULL_SIZE)
    {
        obj->sprite->scaleX += 0xC;
        obj->sprite->scaleY += 0xC;
        obj->posX = obj->baseX - 0x80;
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

void laser_beam_fly(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->u.dx += 0x14;
    obj->posX = obj->baseX - obj->u.dx;
    screenX = TO_PIXELS(obj->posX);
    screenY = TO_PIXELS(obj->posY);
    screenH = TO_PIXELS(obj->posZ);
    world_to_screen(&screenX, &screenY, &screenH, 0);
    if (screenX < -0x10)
        actor_release(obj);
}

void laser_snifit_beam_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_WALKS, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The Laser Snifit's attack: stands in front of the hero, charges and shoots a beam at work.laser.height. */
u32 laser_snifit_beam(struct Actor *obj)
{
    obj->state = laser_snifit_beam_approach;
    return 1;
}

void laser_snifit_beam_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + PIXELS(obj->work.laser.x), target->part->homeY, target->part->homeZ,
            0x200);
    sprite_set_action(obj, LASER_SNIFIT_WALKS, 0, 0);
    obj->state = laser_snifit_beam_arrive;
    play_sound(SE_ENEMY_WALK, -1);
}

void laser_snifit_beam_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = laser_snifit_beam_ready;
        sound_stop_song(SE_ENEMY_WALK);
    }
}

void laser_snifit_beam_ready(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, LASER_SNIFIT_GETS_READY, 0, 0);
        obj->state = laser_snifit_beam_charge;
    }
}

void laser_snifit_beam_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, LASER_SNIFIT_CHARGES, 0, 0);
        obj->timer = obj->work.laser.charge;
        obj->state = laser_snifit_beam_charge_wait;
        effect_spawn_at(EFFECT_LASER_SNIFIT_CHARGES, BASE_PX(obj), obj);
        play_sound(SE_CHARGE_UP, -1);
    }
}

void laser_snifit_beam_charge_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, LASER_SNIFIT_DRAWS_BACK, 0, 0);
        obj->state = laser_snifit_beam_shoot;
    }
}
