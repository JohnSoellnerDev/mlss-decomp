/* Attack of the Sniper Bill: a shot, then itself as a bullet. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/sniper_bill.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* The sights on the hero tell which of the two shots comes. */
void sniper_bill_fire_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x3A, -1);
        if (obj->dy == 0)
            effect_spawn_at(0xDCE, HOME_PX(obj->target->part), obj);
        else
            effect_spawn_at(0xE1F, HOME_PX(obj->target->part), obj);
        obj->state = sniper_bill_fire_shoot;
    }
}

/* The shot flies along the line from the muzzle to the hero. */
void sniper_bill_fire_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0xE64, BASE_PX(obj), obj);
        shot = actor_spawn(obj->part, 0x4132, obj->baseX / 0x100 - 0x20, obj->baseY / 0x100 + 2,
                           obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 2);
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_JUMP] = sniper_shot_hit_by_jump;
        shot->handlers[CONTACT_HAMMER] = sniper_shot_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        shot->work.line.homeX = obj->work.line.homeX;
        shot->work.line.homeY = obj->work.line.homeY;
        shot->work.line.x = obj->baseX - 0x2000;
        shot->work.line.y = obj->baseY;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;
        if (obj->dy == 0)
        {
            shot->state = sniper_shot_fly_fast;
            shot->u.dx = 0x40;
        }
        else
        {
            shot->state = sniper_shot_fly_slow;
            shot->u.dx = 2;
        }
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = sniper_bill_fire_lean;
    }
}

/* Now the Bill itself takes off; the flame behind it is an actor of its own. */
void sniper_bill_fire_launch(struct Actor *obj)
{
    struct Actor *effect;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->dh = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = sniper_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = sniper_bill_hit_by_jump;
        obj->touchFlags.bits.skipHurt = 1;
        effect = actor_spawn(obj->part, 0x4131, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
        effect->flags.bits.noShadow = 1;
        pass_hit_flags(effect, obj);
        effect->onEnd = actor_end_attack;
        share_attack(effect, obj);
        effect->drawGroup = obj->drawGroup;
        effect->state = sniper_bill_flame_wait;
        obj->timer = 0;
        play_sound(0x86, -1);
        obj->state = sniper_bill_fire_fly;
    }
}

/* Past the hero and off the left edge, then in again from the right. */
void sniper_bill_fire_fly(struct Actor *obj)
{
    s32 lineDX = obj->work.line.homeX - obj->targetX;
    s32 lineDY = obj->work.line.homeY - obj->targetY;

    if (obj->dy != 0)
        obj->u.dx += 0x10;
    else
        obj->u.dx += 0x13;
    obj->posX -= obj->u.dx;
    obj->posY = (obj->posX - obj->work.line.homeX) * lineDY / lineDX + obj->work.line.homeY;
    if (++obj->timer > 7)
    {
        obj->timer = 0;
        effect_spawn_at(0xE72, BASE_PX(obj), obj);
    }
    if (obj->posX < -0x20)
    {
        contact_list_remove(obj);
        obj->posX = 0x11000;
        obj->posY = obj->work.line.homeY;
        obj->state = sniper_bill_fire_return;
    }
}

/* x speeds up, y follows the line. */
#define SNIPER_SHOT_FLY(obj, accel)                                                      \
    {                                                                                    \
        s32 screen[3];                                                                   \
        s32 lineDX = obj->work.line.x - obj->targetX;                                    \
        s32 lineDY = obj->work.line.y - obj->targetY;                                    \
                                                                                         \
        obj->u.dx += accel;                                                              \
        obj->posX -= obj->u.dx;                                                          \
        obj->posY = (obj->posX - obj->work.line.x) * lineDY / lineDX + obj->work.line.y; \
        get_screen_pos(obj, screen);                                                     \
        if (++obj->timer > 0xB)                                                          \
        {                                                                                \
            obj->timer = 0;                                                              \
            effect_spawn_at(0xE7A, BASE_PX(obj), obj);                                   \
        }                                                                                \
        if (screen[0] < -0x20)                                                           \
        {                                                                                \
            actor_release(obj);                                                          \
        }                                                                                \
    }

void sniper_shot_fly_fast(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 0xC);
}

void sniper_shot_fly_slow(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 4);
}

s32 sniper_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    s32 contact = jump_contact_check(obj, other, kind);

    if (contact != 0)
        return contact;
    obj->u.dx /= 2;
    obj->dy = 0;
    obj->dh = 0;
    sprite_set_action(obj, 1, 0, 0);
    obj->state = sniper_shot_fall;
    return 0;
}

/* A jump on the flying Bill sends it home at once. */
s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 missed = jump_contact_check(obj);

    if (missed != 0)
        return missed;
    contact_list_remove(obj);
    obj->sprite->oam.bits.flipX = 0;
    obj->targetX = obj->work.line.homeX;
    obj->targetY = obj->work.line.homeY;
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = 0x300;
    obj->motionStart = missed;
    start_motion(obj);
    sprite_set_action(obj, 7, 0, 0);
    obj->state = sniper_bill_fire_stomped;
    return 0;
}

/* Burns until the Bill is back (its dh is the flag). */
void sniper_bill_flame_wait(struct Actor *obj)
{
    if (obj->part->body.dh == 0)
        actor_release(obj);
}

void sniper_bill_fire_return(struct Actor *obj)
{
    if (obj->dy != 0)
        obj->u.dx += 0x10;
    else
        obj->u.dx += 0x13;
    obj->posX -= obj->u.dx;
    if (obj->posX < obj->work.line.homeX)
    {
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_lean(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = sniper_bill_fire_launch;
    }
}

/* dy tells the two attacks apart: 0 the fast shot, 1 the slow one. line.home is where the Bill stands. */
s32 sniper_bill_fire_slow(struct Actor *obj)
{
    obj->u.dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = 1;
    obj->state = sniper_bill_fire_start;
    return 1;
}

s32 sniper_bill_fire_fast(struct Actor *obj)
{
    obj->u.dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = 0;
    obj->state = sniper_bill_fire_start;
    return 1;
}

void sniper_shot_fall(struct Actor *obj)
{
    shot_drop(obj);
}

void sniper_bill_fire_stomped(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->sprite->oam.bits.flipX = 1;
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        sprite_set_action(obj, 8, 0, 0);
        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        void (*onArrive)(struct Actor *) = obj->onEnd;

        if (onArrive != NULL)
            onArrive(obj);
        obj->attack = NULL;
    }
}

void sniper_bill_fire_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = sniper_bill_fire_aim;
    }
}
