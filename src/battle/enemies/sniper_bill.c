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

/* Actor.dy of the Bill */
enum SniperShot
{
    SNIPER_SHOT_FAST = 0,
    SNIPER_SHOT_SLOW = 1
};

enum SniperBillAction
{
    SNIPER_BILL_TAKES_AIM = 2,
    SNIPER_BILL_AIMS = 3,
    SNIPER_BILL_SHOOTS = 4,     /* and recoils */
    SNIPER_BILL_SLIPS_OUT = 5,  /* its tail end comes out of the gun */
    SNIPER_BILL_FLIES = 6,      /* without the gun */
    SNIPER_BILL_WALKS_HOME = 7, /* on its feet */
    SNIPER_BILL_IS_BACK = 8     /* in its gun */
};

enum SniperShotAction
{
    SNIPER_SHOT_IS_HIT = 1 /* 0: flies */
};

enum SniperBillSprite
{
    SPRITE_SNIPER_BILL_GUN = 0x4131, /* what is left when the Bill is gone */
    SPRITE_SNIPER_SHOT = 0x4132      /* a small Bill */
};

enum SniperBillEffect
{
    EFFECT_SNIPER_BILL_AIMS_FAST = 0xDCE, /* the picture gets dark, a ring of light closes in on the hero */
    EFFECT_SNIPER_BILL_AIMS_SLOW = 0xE1F, /* the ring stays wider */
    EFFECT_SNIPER_BILL_SHOOTS = 0xE64,    /* smoke at the muzzle */
    EFFECT_SNIPER_BILL_TRAIL = 0xE72,     /* a big puff of smoke */
    EFFECT_SNIPER_SHOT_TRAIL = 0xE7A      /* a small one */
};

enum SniperBillSound
{
    SE_SNIPER_BILL_AIMS = 0x3A
};

/* The sights on the hero tell which of the two shots comes. */
void sniper_bill_fire_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SNIPER_BILL_AIMS);
        play_sound(SE_SNIPER_BILL_AIMS, -1);

        if (obj->dy == SNIPER_SHOT_FAST)
            effect_spawn_at(EFFECT_SNIPER_BILL_AIMS_FAST, HOME_PX(obj->target->part), obj);
        else
            effect_spawn_at(EFFECT_SNIPER_BILL_AIMS_SLOW, HOME_PX(obj->target->part), obj);

        obj->state = sniper_bill_fire_shoot;
    }
}

/* The shot flies along the line from the muzzle to the hero. */
void sniper_bill_fire_shoot(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SNIPER_BILL_SHOOTS);
        effect_spawn_at(EFFECT_SNIPER_BILL_SHOOTS, BASE_PX(obj), obj);

        shot = actor_spawn(obj->part, SPRITE_SNIPER_SHOT, TO_PIXELS(obj->baseX) - 32,
                           TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 16, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 2);
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_JUMP] = sniper_shot_hit_by_jump;
        shot->handlers[CONTACT_HAMMER] = sniper_shot_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;

        shot->work.line.homeX = obj->work.line.homeX;
        shot->work.line.homeY = obj->work.line.homeY;
        shot->work.line.x = obj->baseX - PIXELS(32);
        shot->work.line.y = obj->baseY;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;

        if (obj->dy == SNIPER_SHOT_FAST)
        {
            shot->state = sniper_shot_fly_fast;
            shot->u.dx = FIXED(0.25);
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

/* Now the Bill itself takes off; the gun it leaves behind is an actor of its own. dh: it is out of the gun */
void sniper_bill_fire_launch(struct Actor *obj)
{
    struct Actor *gun;

    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SNIPER_BILL_FLIES);
        obj->dh = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = sniper_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = sniper_bill_hit_by_jump;
        obj->touchFlags.skipHurt = 1;

        gun = actor_spawn(obj->part, SPRITE_SNIPER_BILL_GUN, BASE_PX(obj), obj->sprite->oam.flipX, 1);
        gun->flags.noShadow = 1;
        pass_hit_flags(gun, obj);
        gun->onEnd = actor_end_attack;
        share_attack(gun, obj);
        gun->drawGroup = obj->drawGroup;
        gun->state = sniper_bill_gun_wait;
        obj->timer = 0;
        play_sound(SE_ENEMY_FIRE, -1);

        obj->state = sniper_bill_fire_fly;
    }
}

/* Past the hero and off the left edge, then in again from the right. */
void sniper_bill_fire_fly(struct Actor *obj)
{
    s32 lineDX = obj->work.line.homeX - obj->targetX;
    s32 lineDY = obj->work.line.homeY - obj->targetY;

    if (obj->dy != SNIPER_SHOT_FAST)
        obj->u.dx += FIXED(0.0625);
    else
        obj->u.dx += 19;

    obj->posX -= obj->u.dx;
    obj->posY = (obj->posX - obj->work.line.homeX) * lineDY / lineDX + obj->work.line.homeY;

    if (++obj->timer > 7)
    {
        obj->timer = 0;
        effect_spawn_at(EFFECT_SNIPER_BILL_TRAIL, BASE_PX(obj), obj);
    }

    /* a position against a number of pixels: true as soon as it is at the left edge */
    if (obj->posX < -32)
    {
        contact_list_remove(obj);
        obj->posX = PIXELS(272);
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
                                                                                         \
        get_screen_pos(obj, screen);                                                     \
        if (++obj->timer > 11)                                                           \
        {                                                                                \
            obj->timer = 0;                                                              \
            effect_spawn_at(EFFECT_SNIPER_SHOT_TRAIL, BASE_PX(obj), obj);                \
        }                                                                                \
                                                                                         \
        if (screen[0] < -32)                                                             \
        {                                                                                \
            actor_release(obj);                                                          \
        }                                                                                \
    }

void sniper_shot_fly_fast(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 12);
}

void sniper_shot_fly_slow(struct Actor *obj)
{
    SNIPER_SHOT_FLY(obj, 4);
}

s32 sniper_shot_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face)
{
    s32 contact = jump_contact_check(obj, other, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->u.dx /= 2;
    obj->dy = 0;
    obj->dh = 0;
    PLAY(obj, SNIPER_SHOT_IS_HIT);

    obj->state = sniper_shot_fall;
    return CONTACT_PARRIED;
}

/* A jump on the flying Bill sends it home at once. */
s32 sniper_bill_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    s32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    contact_list_remove(obj);
    obj->sprite->oam.flipX = 0;
    obj->targetX = obj->work.line.homeX;
    obj->targetY = obj->work.line.homeY;
    obj->flags.absTarget = 1;
    obj->motionSpeed = FIXED(3);
    obj->motionStart = 0;
    start_motion(obj);
    PLAY(obj, SNIPER_BILL_WALKS_HOME);

    obj->state = sniper_bill_fire_stomped;
    return CONTACT_PARRIED;
}

/* The gun stands there until the Bill is back in it (its dh is 0 then). */
void sniper_bill_gun_wait(struct Actor *obj)
{
    if (obj->part->body.dh == 0)
        actor_release(obj);
}

void sniper_bill_fire_return(struct Actor *obj)
{
    if (obj->dy != SNIPER_SHOT_FAST)
        obj->u.dx += FIXED(0.0625);
    else
        obj->u.dx += 19;

    obj->posX -= obj->u.dx;
    if (obj->posX < obj->work.line.homeX)
    {
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        PLAY(obj, SNIPER_BILL_IS_BACK);
        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_lean(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SNIPER_BILL_SLIPS_OUT);
        obj->state = sniper_bill_fire_launch;
    }
}

/* dy tells the two attacks apart (enum SniperShot). line.home is where the Bill stands. */
s32 sniper_bill_fire_slow(struct Actor *obj)
{
    obj->u.dx = FIXED(1);
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = SNIPER_SHOT_SLOW;

    obj->state = sniper_bill_fire_start;
    return 1;
}

s32 sniper_bill_fire_fast(struct Actor *obj)
{
    obj->u.dx = FIXED(1);
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work.line.homeX = obj->posX;
    obj->work.line.homeY = obj->posY;
    obj->dy = SNIPER_SHOT_FAST;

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
        obj->sprite->oam.flipX = 1;
        obj->dh = 0;
        obj->posX = obj->work.line.homeX;
        PLAY(obj, SNIPER_BILL_IS_BACK);

        obj->state = sniper_bill_fire_end;
    }
}

void sniper_bill_fire_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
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
        PLAY(obj, SNIPER_BILL_TAKES_AIM);
        obj->state = sniper_bill_fire_aim;
    }
}
