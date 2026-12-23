/* Attacks of the Eeker: it lobs drops at the hero, or lunges at it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/eeker.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

#define SPRITE_EEKER_BALL 0x40A5

void eeker_lob_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(24), obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = eeker_lob_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void eeker_lob_charge(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        play_sound(SE_SPIN, -1);
        obj->work.eeker.step = 0;
        sprite_set_action(obj, 5, 0, 0);
        child = actor_spawn(obj->part, SPRITE_EEKER_BALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        child->flags.attached = 1;
        obj->sprite->animSpeed = obj->work.eeker.animSpeed;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->state = eeker_lob_charge_on;
    }
}

void eeker_lob_charge_on(struct Actor *obj)
{
    struct Actor *child;

    if (obj->work.eeker.step == 1)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->work.eeker.step++;
    }
    if (obj->sprite->flags.animDone)
    {
        actor_release(obj->child);
        obj->work.eeker.step |= 0x10;
        sprite_set_action(obj, 6, 0, 0);
        child = actor_spawn(obj->part, SPRITE_EEKER_BALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        child->flags.attached = 1;
        obj->state = eeker_lob_step_back;
    }
}

void eeker_lob_step_back(struct Actor *obj)
{
    struct Actor *child;

    if (obj->work.eeker.step == 0x11)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = eeker_hit_by_hammer;
        obj->work.eeker.step++;
    }
    if (obj->sprite->flags.animDone)
    {
        actor_release(obj->child);
        contact_list_remove(obj);
        sprite_set_action(obj, 7, 0, 0);
        obj->sprite->animSpeed = 0x10;
        child = actor_spawn(obj->part, SPRITE_EEKER_BALL, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                            TO_PIXELS(obj->baseZ), obj->sprite->oam.flipX, 1);
        obj->child = child;
        child->flags.noShadow = 1;
        child->flags.attached = 1;
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(48), obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = eeker_lob_ready;
    }
}

void eeker_spawn_drop(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *walk;
    s32 offsetX;
    s32 frames;
    s32 curve;

    child = actor_spawn(obj->part, 0x40A4, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ) + 0x20, obj->sprite->oam.flipX, 1);
    /* walks to the end of the child list (the result is unused) */
    for (walk = obj->child; walk != NULL; walk = walk->child)
    {
    }
    obj_child_flags(obj, child, 1);
    SEND_SHOT(child, obj);
    child->handlers[CONTACT_HAMMER] = eeker_drop_hit_by_hammer;
    child->drawGroup = obj->drawGroup;
    child->targetX = obj->target->part->homeX;
    child->u.dx = TO_PIXELS(child->baseX);
    child->dh = TO_PIXELS(child->baseZ);
    offsetX = PIXELS(child->u.dx) - child->targetX;
    frames = offsetX / 0x200;
    curve = 0x3000 / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;
    child->work.arc.curve = -curve;
    child->work.arc.frames = frames;
    child->work.arc.dx = -offsetX;
    child->timer = 0;
    child->state = eeker_drop_fly;
}

/* work.eeker.step while it charges: which step it is, and how often it was hit in it */
#define EEKER_STEP_MASK 0xF0
#define EEKER_HITS_MASK 0x0F
#define EEKER_CHARGE 0x00
#define EEKER_CHARGE_ON 0x10

/* After a hit it takes up the step it was in again; the second hit in the same step sends it home. */
void eeker_hit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        switch (obj->work.eeker.step & EEKER_STEP_MASK)
        {
        case EEKER_CHARGE:
            if ((obj->work.eeker.step & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, 5, 0, 0);
                obj->work.eeker.step++;
                obj->state = eeker_lob_charge_on;
            }
            else
            {
                sprite_set_action(obj, 0xC, 0, 0);
                obj->state = enemy_go_home_when_there;
            }
            break;
        case EEKER_CHARGE_ON:
            if ((obj->work.eeker.step & EEKER_HITS_MASK) == 0)
            {
                sprite_set_action(obj, 6, 0, 0);
                obj->work.eeker.step++;
                obj->state = eeker_lob_step_back;
            }
            else
            {
                sprite_set_action(obj, 0xC, 0, 0);
                obj->state = enemy_go_home_when_there;
            }
            break;
        default:
            sprite_set_action(obj, 0xC, 0, 0);
            obj->sprite->animSpeed = 0x10;
            obj->state = enemy_go_home_when_there;
            break;
        }
    }
}

void eeker_drop_fly(struct Actor *obj)
{
    s32 fromPeak;

    obj->posX = obj->work.arc.dx * obj->timer / obj->work.arc.frames + PIXELS(obj->u.dx);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    obj->posZ = (fromPeak * fromPeak) * obj->work.arc.curve + PIXELS(48) + PIXELS(obj->dh);
    obj->timer++;
    if (obj->posZ <= PIXELS(8))
    {
        effect_spawn_at(0x113D, BASE_PX(obj), obj);
        actor_release(obj);
    }
}

void eeker_lunge_approach(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + PIXELS(48), obj->target->part->homeY, obj->baseZ, 0x180);
        obj->state = eeker_lunge_arrive;
        play_sound(SE_ENEMY_RUN, -1);
    }
}

void eeker_lunge_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        obj->timer = obj->work.eeker.count;
        obj->state = eeker_lunge_threaten;
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(SE_SWING, -1);
    }
}

s32 eeker_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return smash_shot(obj, partner, kind, 0x113D);
}

s32 eeker_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = enemy_hit_by_hammer(obj, partner, kind);

    if (result != 0)
        return result;
    if (obj->child != NULL)
        actor_release(obj->child);
    sprite_set_action(obj, 1, 0, 0);
    obj->timer = 8;
    obj->state = eeker_hit_wait;
    return 0;
}

void eeker_lob_ready(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_release(obj->child);
        obj->timer = 3;
        obj->state = eeker_lob_aim;
    }
}

void eeker_lob_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = eeker_lob_charge;
        sound_stop_song(SE_ENEMY_RUN);
    }
}

/* The argument says how often it threatens before it strikes (0: twice). */
s32 eeker_lunge(struct Actor *obj)
{
    if (obj->work.eeker.step == 0)
        obj->work.eeker.step = 2;
    obj->work.eeker.count = obj->work.eeker.step;
    obj->state = eeker_lunge_start;
    return 1;
}

/* The arguments: how many drops (0: 3) and the speed of the charging animation. */
s32 eeker_lob(struct Actor *obj)
{
    if (obj->work.eeker.step == 0)
    {
        obj->work.eeker.step = 3;
        obj->work.eeker.speed = 0x20;
    }
    obj->work.eeker.animSpeed = obj->work.eeker.speed;
    obj->work.eeker.count = obj->work.eeker.step;
    obj->state = eeker_lob_start;
    return 1;
}

void eeker_lunge_threaten(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(SE_SWING, -1);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
            obj->timer = obj->work.eeker.count - 1;
            obj->state = eeker_lunge_threaten_on;
            play_sound(SE_APPARITION, -1);
        }
    }
}

void eeker_lunge_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = eeker_lunge_approach;
    }
}

void eeker_lob_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->timer = obj->work.eeker.count;
        obj->state = eeker_lob_throw;
    }
}

void eeker_lob_start(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->sprite->animSpeed = 0x10;
    obj->state = eeker_lob_approach;
}

void eeker_lunge_threaten_on(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
        {
            play_sound(SE_APPARITION, -1);
        }
        else
        {
            sprite_set_action(obj, 0xB, 0, 0);
            contact_list_add_enemy(obj);
            obj->state = eeker_lunge_strike;
        }
    }
}

void eeker_lob_throw(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0x112B, BASE_PX(obj), obj);
        eeker_spawn_drop(obj);
        play_sound(SE_FIRE_BALL, -1);
        obj->state = eeker_lob_next;
    }
}

void eeker_lunge_strike(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + PIXELS(8), obj->target->part->homeY, obj->baseZ, 0x200);
    obj->state = eeker_lunge_hit;
}

void eeker_lob_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, 0x10, 0, 0);
            obj->work.eeker.step = 4;
            obj->state = eeker_lob_wait_next;
        }
        else
        {
            sprite_set_action(obj, 0x11, 0, 0);
            obj->state = eeker_lob_done;
        }
    }
}

void eeker_lunge_hit(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x14;
        obj->state = eeker_lunge_end;
    }
}

void eeker_lob_done(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = eeker_lob_wait_drops;
}

void eeker_lob_wait_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->work.eeker.step <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = eeker_lob_throw;
    }
}

void eeker_lunge_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, 0xF, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void eeker_lob_wait_drops(struct Actor *obj)
{
    u8 childCount = 0;
    struct Actor *child;

    for (child = obj->child; child != NULL; child = child->child)
        childCount++;
    if (childCount == 0)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
