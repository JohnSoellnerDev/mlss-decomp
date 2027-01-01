/* Attack of the Sniper Bill: a shot, then itself as a bullet. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/sniper_bill.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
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

static void sniper_bill_fire_shoot(Actor *obj);
static void sniper_bill_fire_fly(Actor *obj);
static void sniper_shot_fly_fast(Actor *obj);
static void sniper_shot_fly_slow(Actor *obj);

static void sniper_bill_fire_start(Actor *obj);
static void sniper_bill_fire_lean(Actor *obj);
static void sniper_bill_fire_return(Actor *obj);
static void sniper_bill_fire_end(Actor *obj);
static void sniper_bill_gun_wait(Actor *obj);
static void sniper_bill_fire_stomped(Actor *obj);
static s32 sniper_shot_hit_by_jump(Actor *obj, Actor *other, s32 face);
static void sniper_shot_fall(Actor *obj);

/* The sights on the hero tell which of the two shots comes. */
static void sniper_bill_fire_aim(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SNIPER_BILL_AIMS, SAME_SPRITE, 0);
        play_sound(SE_SNIPER_BILL_AIMS, -1);

        if (obj->dy == SNIPER_SHOT_FAST)
            effect_spawn_at(EFFECT_SNIPER_BILL_AIMS_FAST, obj->target->part->homeX / ONE_PIXEL,
                            obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);
        else
            effect_spawn_at(EFFECT_SNIPER_BILL_AIMS_SLOW, obj->target->part->homeX / ONE_PIXEL,
                            obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);

        obj->state = sniper_bill_fire_shoot;
    }
}

/* The shot flies along the line from the muzzle to the hero. */
static void sniper_bill_fire_shoot(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* the sniper fires, and a muzzle flash shows */
        sprite_set_action(obj, SNIPER_BILL_SHOOTS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_SNIPER_BILL_SHOOTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the shot starts at the muzzle; it belongs to the sniper */
        Actor *shot =
            actor_spawn(obj->part, SPRITE_SNIPER_SHOT, obj->baseX / ONE_PIXEL - 32,
                        obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
        obj->child = shot;

        shot->shadow = 2;
        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        /* the shot can be jumped on or hit with the hammer */
        contact_list_add_enemy(shot);
        shot->handlers[CONTACT_JUMP] = sniper_shot_hit_by_jump;
        shot->handlers[CONTACT_HAMMER] = sniper_shot_hit_by_jump;
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;

        /* the line runs from the muzzle to the hero's home place */
        shot->work[LINE_HOME_X] = obj->work[LINE_HOME_X];
        shot->work[LINE_HOME_Y] = obj->work[LINE_HOME_Y];
        shot->work[LINE_X] = obj->baseX - 32 * ONE_PIXEL;
        shot->work[LINE_Y] = obj->baseY;
        shot->targetX = obj->target->part->homeX;
        shot->targetY = obj->target->part->homeY;

        /* this sniper fires either a fast shot or a slow one */
        if (obj->dy == SNIPER_SHOT_FAST)
        {
            shot->state = sniper_shot_fly_fast;
            shot->dx = 0x40;
        }
        else
        {
            shot->state = sniper_shot_fly_slow;
            shot->dx = 2;
        }

        /* the sound of the shot; then the sniper leans back */
        play_sound(SE_ENEMY_SHOOT, -1);
        obj->state = sniper_bill_fire_lean;
    }
}

/* Now the Bill itself takes off; the gun it leaves behind is an actor of its own. dh: it is out of the gun */
static void sniper_bill_fire_launch(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SNIPER_BILL_FLIES, SAME_SPRITE, 0);
        obj->dh = 1;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = sniper_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = sniper_bill_hit_by_jump;
        obj->skipHurt = 1;

        Actor *gun = actor_spawn(obj->part, SPRITE_SNIPER_BILL_GUN, obj->baseX / ONE_PIXEL,
                                 obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        gun->noShadow = 1;
        gun->hitOnce = obj->hitOnce;
        gun->skipHurt = obj->skipHurt;

        gun->onEnd = actor_end_attack;
        gun->attack = obj->attack;
        gun->target = obj->target;
        gun->drawGroup = obj->drawGroup;
        gun->state = sniper_bill_gun_wait;

        obj->timer = 0;
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = sniper_bill_fire_fly;
    }
}

/* Past the hero and off the left edge, then in again from the right. */
static void sniper_bill_fire_fly(Actor *obj)
{
    s32 lineDX = obj->work[LINE_HOME_X] - obj->targetX;
    s32 lineDY = obj->work[LINE_HOME_Y] - obj->targetY;

    if (obj->dy != SNIPER_SHOT_FAST)
        obj->dx += 0x10;
    else
        obj->dx += 19;

    obj->pos.x -= obj->dx;
    obj->pos.y = (obj->pos.x - obj->work[LINE_HOME_X]) * lineDY / lineDX + obj->work[LINE_HOME_Y];

    if (++obj->timer > 7)
    {
        obj->timer = 0;
        effect_spawn_at(EFFECT_SNIPER_BILL_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    /* a position against a number of pixels: true as soon as it is at the left edge */
    if (obj->pos.x < -32)
    {
        contact_list_remove(obj);
        obj->pos.x = 272 * ONE_PIXEL;
        obj->pos.y = obj->work[LINE_HOME_Y];
        obj->state = sniper_bill_fire_return;
    }
}

/* The fast shot flies from the muzzle to the hero and speeds up on the way. It is removed when it leaves
 * the screen on the left. */
static void sniper_shot_fly_fast(Actor *obj)
{
    /* x speeds up, y follows the line. */
    s32 screen[3];
    s32 lineDX = obj->work[LINE_X] - obj->targetX;
    s32 lineDY = obj->work[LINE_Y] - obj->targetY;

    obj->dx += 12;
    obj->pos.x -= obj->dx;
    obj->pos.y = (obj->pos.x - obj->work[LINE_X]) * lineDY / lineDX + obj->work[LINE_Y];

    /* where the shot is on the screen */
    screen[0] = obj->pos.x / ONE_PIXEL;
    screen[1] = obj->pos.y / ONE_PIXEL;
    screen[2] = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    /* a trail is left behind every 12 frames */
    if (++obj->timer > 11)
    {
        obj->timer = 0;
        effect_spawn_at(EFFECT_SNIPER_SHOT_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    /* the shot has left the screen on the left */
    if (screen[0] < -32)
    {
        actor_release(obj);
    }
}

/* The slow shot flies from the muzzle to the hero like the fast one, but it speeds up less. */
static void sniper_shot_fly_slow(Actor *obj)
{
    /* x speeds up, y follows the line. */
    s32 screen[3];
    s32 lineDX = obj->work[LINE_X] - obj->targetX;
    s32 lineDY = obj->work[LINE_Y] - obj->targetY;

    obj->dx += 4;
    obj->pos.x -= obj->dx;
    obj->pos.y = (obj->pos.x - obj->work[LINE_X]) * lineDY / lineDX + obj->work[LINE_Y];

    /* where the shot is on the screen */
    screen[0] = obj->pos.x / ONE_PIXEL;
    screen[1] = obj->pos.y / ONE_PIXEL;
    screen[2] = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    /* a trail is left behind every 12 frames */
    if (++obj->timer > 11)
    {
        obj->timer = 0;
        effect_spawn_at(EFFECT_SNIPER_SHOT_TRAIL, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    /* the shot has left the screen on the left */
    if (screen[0] < -32)
    {
        actor_release(obj);
    }
}

bool sniper_bill_fire_fast(Actor *obj)
{
    obj->dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work[LINE_HOME_X] = obj->pos.x;
    obj->work[LINE_HOME_Y] = obj->pos.y;
    obj->dy = SNIPER_SHOT_FAST;
    obj->state = sniper_bill_fire_start;
    return true;
}

/* dy tells the two attacks apart (enum SniperShot). line.home is where the Bill stands. */
bool sniper_bill_fire_slow(Actor *obj)
{
    obj->dx = 0x100;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->work[LINE_HOME_X] = obj->pos.x;
    obj->work[LINE_HOME_Y] = obj->pos.y;
    obj->dy = SNIPER_SHOT_SLOW;
    obj->state = sniper_bill_fire_start;
    return true;
}

static void sniper_bill_fire_start(Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, SNIPER_BILL_TAKES_AIM, SAME_SPRITE, 0);
        obj->state = sniper_bill_fire_aim;
    }
}

static void sniper_bill_fire_lean(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SNIPER_BILL_SLIPS_OUT, SAME_SPRITE, 0);
        obj->state = sniper_bill_fire_launch;
    }
}

static void sniper_bill_fire_return(Actor *obj)
{
    if (obj->dy != SNIPER_SHOT_FAST)
        obj->dx += 0x10;
    else
        obj->dx += 19;

    obj->pos.x -= obj->dx;

    if (obj->pos.x < obj->work[LINE_HOME_X])
    {
        obj->dh = 0;
        obj->pos.x = obj->work[LINE_HOME_X];
        sprite_set_action(obj, SNIPER_BILL_IS_BACK, SAME_SPRITE, 0);
        obj->state = sniper_bill_fire_end;
    }
}

static void sniper_bill_fire_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        void (*onArrive)(Actor *) = obj->onEnd;

        if (onArrive != NULL)
            onArrive(obj);

        obj->attack = NULL;
    }
}

/* The gun stands there until the Bill is back in it (its dh is 0 then). */
static void sniper_bill_gun_wait(Actor *obj)
{
    if (obj->part->body.dh == 0)
        actor_release(obj);
}

/* A jump on the flying Bill sends it home at once. */
s32 sniper_bill_hit_by_jump(Actor *obj, Actor *partner, s32 face)
{
    s32 contact = jump_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    contact_list_remove(obj);
    obj->sprite->flipX = 0;
    obj->targetX = obj->work[LINE_HOME_X];
    obj->targetY = obj->work[LINE_HOME_Y];
    obj->arrived = 1;
    obj->motionSpeed = 0x300;
    obj->motionStart = 0;
    start_motion(obj);

    sprite_set_action(obj, SNIPER_BILL_WALKS_HOME, SAME_SPRITE, 0);
    obj->state = sniper_bill_fire_stomped;
    return CONTACT_PARRIED;
}

static void sniper_bill_fire_stomped(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->sprite->flipX = 1;
        obj->dh = 0;
        obj->pos.x = obj->work[LINE_HOME_X];
        sprite_set_action(obj, SNIPER_BILL_IS_BACK, SAME_SPRITE, 0);
        obj->state = sniper_bill_fire_end;
    }
}

static s32 sniper_shot_hit_by_jump(Actor *obj, Actor *other, s32 face)
{
    s32 contact = jump_contact_check(obj, other, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->dx /= 2;
    obj->dy = 0;
    obj->dh = 0;
    sprite_set_action(obj, SNIPER_SHOT_IS_HIT, SAME_SPRITE, 0);
    obj->state = sniper_shot_fall;
    return CONTACT_PARRIED;
}

/* A shot drops off the screen; dh is how far it has fallen in this frame, dx its speed to the left. */
static void sniper_shot_fall(Actor *obj)
{
    obj->pos.x = obj->baseX - obj->dx;
    obj->pos.z = obj->baseZ - obj->dh;
    obj->dh += 32;

    s32 screenX = obj->pos.x / ONE_PIXEL;
    s32 screenY = obj->pos.y / ONE_PIXEL;
    s32 screenZ = obj->pos.z / ONE_PIXEL;
    world_to_screen(&screenX, &screenY, &screenZ, 0);

    if (screenY > 272)
        actor_release(obj);
    else if (screenX < -16)
        actor_release(obj);
}
