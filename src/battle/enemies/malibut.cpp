/* Attacks of the Malibut: while it sleeps, bubbles from its nose to jump on or to burst; once it is awake,
 * its pillow in a high arc. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/malibut.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* a Malibut's bubble */
enum BubbleWork
{
    BUBBLE_BIG,
    BUBBLE_X, /* where it came from (8.8) */
    BUBBLE_Y
};

enum MalibutAction
{
    MALIBUT_SLEEPS = 0,
    MALIBUT_ROLLS_OVER = 2, /* in its sleep */
    MALIBUT_RAISES_FIN = 3,
    MALIBUT_FLICKS_BUBBLE = 4,
    MALIBUT_WAKES_UP = 5,
    MALIBUT_SWINGS_PILLOW = 6,
    MALIBUT_THROWS_PILLOW = 7
};

enum MalibutBubbleAction
{
    MALIBUT_BUBBLE_FLIES = 0,
    MALIBUT_BUBBLE_GROWS = 1
};

#define PILLOW_UPSIDE_DOWN 1 /* action: the hammer has hit it */

enum MalibutSprite
{
    SPRITE_MALIBUT_BUBBLE = 0x40F1,
    SPRITE_MALIBUT_PILLOW = 0x40F2
};

enum MalibutEffect
{
    EFFECT_MALIBUT_BLOWS = 0x1079,
    EFFECT_MALIBUT_BUBBLE_BURSTS = 0x1081,
    EFFECT_MALIBUT_WAKES_UP = 0x1089 /* specks fly in a ring */
};

enum MalibutSound
{
    SE_MALIBUT_WAKES_UP = 0xB5,
    SE_MALIBUT_SMALL_BUBBLE = 0x113
};

static void malibut_bubble_fly(struct Actor *obj);
static void malibut_pillow_fly(struct Actor *shot);
static void malibut_bubble_start(struct Actor *obj);
static void malibut_breathe_in_end(struct Actor *obj);
static void malibut_bubble_breathe_out(struct Actor *obj);
static void malibut_bubble_ready(struct Actor *obj);
static void malibut_bubble_recover(struct Actor *obj);
static void malibut_bubble_end(struct Actor *obj);
static s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void malibut_bubble_burst(struct Actor *obj);
static s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void malibut_bubble_sink(struct Actor *obj);
static void malibut_gesture_start(struct Actor *obj);
static void malibut_gesture_wait(struct Actor *obj);
static void malibut_toss_start(struct Actor *obj);
static void malibut_toss_end(struct Actor *obj);
static s32 malibut_pillow_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void malibut_pillow_knocked_away(struct Actor *obj);

/* The small bubble can be jumped on, the big one has to be burst with the hammer. */
static void malibut_bubble_blow(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MALIBUT_FLICKS_BUBBLE, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_MALIBUT_BLOWS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        if (obj->work[BUBBLE_BIG] == 0)
        {
            play_sound(SE_MALIBUT_SMALL_BUBBLE, -1);

            shot =
                actor_spawn(obj->part, SPRITE_MALIBUT_BUBBLE, obj->baseX / ONE_PIXEL - 16,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 10, obj->sprite->flipX, 1);
            shot->sprite->scaleX = 0x80;
            shot->sprite->scaleY = 0x80;
            obj->child = shot;
            shot->shadow = 1;

            shot->hitOnce = obj->hitOnce;
            shot->skipHurt = obj->skipHurt;
            shot->onEnd = actor_end_attack;
            shot->attack = obj->attack;
            shot->target = obj->target;

            contact_list_add_enemy(shot);

            shot->handlers[CONTACT_JUMP] = malibut_bubble_hit_by_jump;
        }
        else
        {
            play_sound(SE_LAUNCH, -1);

            shot =
                actor_spawn(obj->part, SPRITE_MALIBUT_BUBBLE, obj->baseX / ONE_PIXEL - 16,
                            obj->baseY / ONE_PIXEL + 2, obj->baseZ / ONE_PIXEL + 16, obj->sprite->flipX, 1);
            shot->sprite->scaleX = 0x100;
            shot->sprite->scaleY = 0x100;
            obj->child = shot;
            shot->shadow = 1;

            shot->hitOnce = obj->hitOnce;
            shot->skipHurt = obj->skipHurt;
            shot->onEnd = actor_end_attack;
            shot->attack = obj->attack;
            shot->target = obj->target;

            contact_list_add_enemy(shot);

            shot->handlers[CONTACT_HAMMER] = malibut_bubble_hit_by_hammer;
        }

        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        sprite_set_action(shot, MALIBUT_BUBBLE_GROWS, SAME_SPRITE, 0);
        shot->dx = 1; /* still grows */
        shot->targetX = obj->target->part->homeX - shot->baseX;
        shot->targetY = obj->target->part->homeY - shot->baseY;
        shot->work[BUBBLE_BIG] = obj->work[BUBBLE_BIG];
        shot->work[BUBBLE_X] = shot->baseX;
        shot->work[BUBBLE_Y] = shot->baseY;

        shot->state = malibut_bubble_fly;
        obj->state = malibut_bubble_recover;
    }
}

/* On a line through the hero and off the screen. */
static void malibut_bubble_fly(struct Actor *obj)
{
    s32 offsetX;

    if (obj->sprite->animDone && obj->dx != 0)
    {
        sprite_set_action(obj, MALIBUT_BUBBLE_FLIES, SAME_SPRITE, 0);
        obj->dx = 0;
    }

    if (obj->work[BUBBLE_BIG] == 0)
        obj->pos.x -= 0x219;
    else
        obj->pos.x -= 0x133;

    offsetX = obj->baseX - obj->work[BUBBLE_X];
    obj->pos.y = obj->work[BUBBLE_Y] + offsetX * obj->targetY / obj->targetX;
    if (obj->pos.x / ONE_PIXEL < -32)
        actor_release(obj);
}

u32 malibut_bubble_small(struct Actor *obj)
{
    obj->work[BUBBLE_BIG] = 0;
    obj->state = malibut_bubble_ready;
    return 1;
}

u32 malibut_bubble_big(struct Actor *obj)
{
    obj->work[BUBBLE_BIG] = 1;
    obj->state = malibut_bubble_start;
    return 1;
}

static void malibut_toss_throw(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MALIBUT_THROWS_PILLOW, SAME_SPRITE, 0);
        shot = actor_spawn(obj->part, SPRITE_MALIBUT_PILLOW, obj->baseX / ONE_PIXEL - 9,
                           obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL + 15, obj->sprite->flipX, 1);
        obj->child = shot;
        shot->shadow = 1;

        shot->hitOnce = obj->hitOnce;
        shot->skipHurt = obj->skipHurt;
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;

        contact_list_add_enemy(shot);

        shot->handlers[CONTACT_HAMMER] = malibut_pillow_hit_by_hammer;
        shot->drawGroup = obj->drawGroup;

        shot->targetX = obj->target->part->homeX + 8 * ONE_PIXEL;
        shot->targetY = obj->target->part->homeY;
        shot->targetZ = shot->baseZ;

        shot->dx = shot->baseX / ONE_PIXEL;
        shot->dy = shot->baseY / ONE_PIXEL;
        shot->dh = shot->baseZ / ONE_PIXEL;

        s32 distX = shot->targetX - shot->dx * ONE_PIXEL;
        s32 distY = shot->targetY - shot->dy * ONE_PIXEL;
        s32 frames = gSqrt(distX * distX + distY * distY) / 0x100;
        s32 curve = 64 * ONE_PIXEL / ((frames / 2) * (frames / 2));

        if (curve == 1)
            curve = 2;
        shot->work[ARC_CURVE] = -curve;
        shot->work[ARC_FRAMES] = frames;
        shot->work[ARC_DX] = distX;
        shot->work[ARC_DY] = distY;

        shot->timer = 0;
        shot->state = malibut_pillow_fly;
        play_sound(SE_ITEM_THROWN, -1);

        obj->state = malibut_toss_end;
    }
}

static void malibut_pillow_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x400;

    s32 fromMiddle;

    shot->pos.x = (shot->work[ARC_DX] * shot->timer) / shot->work[ARC_FRAMES] + shot->dx * ONE_PIXEL;
    shot->pos.y = (shot->work[ARC_DY] * shot->timer) / shot->work[ARC_FRAMES] + shot->dy * ONE_PIXEL;

    fromMiddle = shot->timer - shot->work[ARC_FRAMES] / 2;
    shot->pos.z = fromMiddle * fromMiddle * shot->work[ARC_CURVE] + 64 * ONE_PIXEL + shot->dh * ONE_PIXEL;

    shot->timer++;

    if (shot->pos.z <= 0)
        actor_release(shot);
}

u32 malibut_toss(struct Actor *obj)
{
    obj->state = malibut_toss_start;
    return 1;
}

/* Only the start of the attack; the enemy's script goes on with malibut_bubble_small. */
u32 malibut_breathe_in(struct Actor *obj)
{
    obj->work[BUBBLE_BIG] = 0;
    obj->state = malibut_bubble_start;
    return 1;
}

static void malibut_bubble_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, MALIBUT_ROLLS_OVER, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        if (obj->work[BUBBLE_BIG] == 0)
        {
            obj->state = malibut_breathe_in_end;
        }
        else
        {
            play_sound(SE_SWING, -1);
            obj->state = malibut_bubble_breathe_out;
        }
    }
}

static void malibut_breathe_in_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = NULL;
}

static void malibut_bubble_ready(struct Actor *obj)
{
    sprite_set_action(obj, MALIBUT_RAISES_FIN, SAME_SPRITE, 0);
    obj->state = malibut_bubble_blow;
}

static void malibut_bubble_breathe_out(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        malibut_bubble_ready(obj);
    }
}

u32 malibut_gesture(struct Actor *obj)
{
    obj->state = malibut_gesture_start;
    return 1;
}

static void malibut_bubble_recover(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MALIBUT_SLEEPS, SAME_SPRITE, 0);
        obj->state = malibut_bubble_end;
    }
}

static void malibut_bubble_end(struct Actor *obj)
{
    obj->state = NULL;
}

static s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    obj->state = malibut_bubble_burst;
    return CONTACT_PARRIED;
}

static void malibut_bubble_burst(struct Actor *obj)
{
    effect_spawn_at(EFFECT_MALIBUT_BUBBLE_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
}

static s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = jump_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    obj->state = malibut_bubble_sink;
    return CONTACT_PARRIED;
}

static void malibut_bubble_sink(struct Actor *obj)
{
    obj->pos.x -= 0x219;
    obj->pos.z -= ONE_PIXEL;
    if (obj->pos.x / ONE_PIXEL <= -0x20 || obj->pos.z / ONE_PIXEL <= 0)
        actor_release(obj);
}

static void malibut_gesture_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, MALIBUT_WAKES_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_MALIBUT_WAKES_UP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->timer = 0;
        obj->state = malibut_gesture_wait;
    }
}

static void malibut_gesture_wait(struct Actor *obj)
{
    if (++obj->timer == 15)
        play_sound(SE_MALIBUT_WAKES_UP, -1);
    malibut_breathe_in_end(obj);
}

static void malibut_toss_start(struct Actor *obj)
{
    sprite_set_action(obj, MALIBUT_SWINGS_PILLOW, SAME_SPRITE, 0);
    obj->state = malibut_toss_throw;
}

static void malibut_toss_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MALIBUT_SLEEPS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 malibut_pillow_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    sprite_set_action(obj, PILLOW_UPSIDE_DOWN, SAME_SPRITE, 0);
    obj->state = malibut_pillow_knocked_away;
    return CONTACT_PARRIED;
}

static void malibut_pillow_knocked_away(struct Actor *obj)
{
    obj->pos.x += 2 * ONE_PIXEL;
    obj->pos.z -= 0x380;
    if (obj->pos.z <= 0)
        actor_release(obj);
}
