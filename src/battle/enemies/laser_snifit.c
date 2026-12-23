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

/* Sends out the front and the back half of the beam. They grow until the timer of the Snifit, then fly
 * off. */
void laser_snifit_beam_shoot(struct Actor *obj)
{
    struct Actor *upper;
    struct Actor *lower;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x10EE, BASE_PX(obj), obj);
        obj->state = laser_snifit_beam_end;
        upper = actor_spawn(obj->part, 0x408E, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 1,
                            TO_PIXELS(obj->baseZ) + obj->work.laser.height, obj->sprite->oam.flipX, 1);
        obj->child = upper;
        obj_child_flags(obj, upper, 2);
        upper->state = laser_beam_grow;
        SEND_SHOT(upper, obj);
        upper->u.dx = 0x100;
        upper->timer = 0;
        pass_work(upper, obj);
        upper->drawGroup = obj->drawGroup;
        upper->sprite->scaleX = 0x10;
        upper->sprite->scaleY = 0x10;
        lower = actor_spawn(obj->part, 0x408F, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) - 1,
                            TO_PIXELS(obj->baseZ) + obj->work.laser.height, obj->sprite->oam.flipX, 1);
        upper->child = lower;
        obj_child_flags(obj, lower, 2);
        lower->state = laser_beam_grow;
        SEND_SHOT(lower, obj);
        lower->u.dx = 0x100;
        lower->timer = 0;
        pass_work(lower, obj);
        lower->drawGroup = obj->drawGroup;
        lower->sprite->scaleX = 0x10;
        lower->sprite->scaleY = 0x10;
        play_sound(0xD3, -1);
    }
}

void laser_beam_grow(struct Actor *obj)
{
    s32 camX;
    s32 camY;
    s32 camH;

    if (obj->sprite->scaleX <= 0x13F)
    {
        obj->sprite->scaleX += 0xC;
        obj->sprite->scaleY += 0xC;
        obj->posX = obj->baseX - 0x80;
        camX = TO_PIXELS(obj->posX);
        camY = TO_PIXELS(obj->posY);
        camH = TO_PIXELS(obj->posZ);
        world_to_screen(&camX, &camY, &camH, 0);
    }
    else
    {
        obj->sprite->scaleX = 0x140;
        obj->sprite->scaleY = 0x140;
    }
    if (obj->part->body.timer == 0)
    {
        obj->sprite->scaleX = 0x140;
        obj->sprite->scaleY = 0x140;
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
        sprite_set_action(obj, 2, 0, 0);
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
    sprite_set_action(obj, 2, 0, 0);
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
        sprite_set_action(obj, 3, 0, 0);
        obj->state = laser_snifit_beam_charge;
    }
}

void laser_snifit_beam_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = obj->work.laser.charge;
        obj->state = laser_snifit_beam_charge_wait;
        effect_spawn_at(0x10E6, BASE_PX(obj), obj);
        play_sound(SE_CHARGE_UP, -1);
    }
}

void laser_snifit_beam_charge_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = laser_snifit_beam_shoot;
    }
}
