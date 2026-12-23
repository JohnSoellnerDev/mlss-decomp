/* Attacks of the Malibut: while it sleeps, bubbles from its nose to jump on or to burst; once it is awake, its
 * pillow in a high arc. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/malibut.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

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

/* The bubble leaves the nose; the big one comes from higher up. */
#define BUBBLE_CREATE(obj, shot, up, scale)                                                    \
    {                                                                                          \
        shot = actor_spawn((obj)->part, SPRITE_MALIBUT_BUBBLE, TO_PIXELS((obj)->baseX) - 0x10, \
                           TO_PIXELS((obj)->baseY) + 2, TO_PIXELS((obj)->baseZ) + up,          \
                           (obj)->sprite->oam.flipX, 1);                                       \
        (shot)->sprite->scaleX = scale;                                                        \
        (shot)->sprite->scaleY = scale;                                                        \
        (obj)->child = shot;                                                                   \
        obj_child_flags(obj, shot, 1);                                                         \
        SEND_SHOT(shot, obj);                                                                  \
    }

/* The small bubble can be jumped on, the big one has to be burst with the hammer. */
void malibut_bubble_blow(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, MALIBUT_FLICKS_BUBBLE);
        effect_spawn_at(EFFECT_MALIBUT_BLOWS, BASE_PX(obj), obj);
        if (obj->work.bubble.big == 0)
        {
            play_sound(SE_MALIBUT_SMALL_BUBBLE, -1);
            BUBBLE_CREATE(obj, shot, 0xA, 0x80);
            shot->handlers[CONTACT_JUMP] = malibut_bubble_hit_by_jump;
        }
        else
        {
            play_sound(SE_LAUNCH, -1);
            BUBBLE_CREATE(obj, shot, 0x10, 0x100);
            shot->handlers[CONTACT_HAMMER] = malibut_bubble_hit_by_hammer;
        }
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        sprite_set_action(shot, MALIBUT_BUBBLE_GROWS, 0, 0);
        shot->u.dx = 1; /* still grows */
        shot->targetX = obj->target->part->homeX - shot->baseX;
        shot->targetY = obj->target->part->homeY - shot->baseY;
        shot->work.bubble.big = obj->work.bubble.big;
        shot->work.bubble.x = shot->baseX;
        shot->work.bubble.y = shot->baseY;
        shot->state = malibut_bubble_fly;
        obj->state = malibut_bubble_recover;
    }
}

/* On a line through the hero and off the screen. */
void malibut_bubble_fly(struct Actor *obj)
{
    s32 offsetX;

    if (obj->sprite->flags.animDone && obj->u.dx != 0)
    {
        sprite_set_action(obj, MALIBUT_BUBBLE_FLIES, 0, 0);
        obj->u.dx = 0;
    }
    if (obj->work.bubble.big == 0)
        obj->posX -= 0x219;
    else
        obj->posX -= 0x133;
    offsetX = obj->baseX - obj->work.bubble.x;
    obj->posY = obj->work.bubble.y + offsetX * obj->targetY / obj->targetX;
    if (TO_PIXELS(obj->posX) < -0x20)
        actor_release(obj);
}

void malibut_toss_throw(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MALIBUT_THROWS_PILLOW, 0, 0);
        shot = actor_spawn(obj->part, SPRITE_MALIBUT_PILLOW, TO_PIXELS(obj->baseX) - 9, TO_PIXELS(obj->baseY),
                           TO_PIXELS(obj->baseZ) + 0xF, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        SEND_SHOT(shot, obj);
        shot->handlers[CONTACT_HAMMER] = malibut_pillow_hit_by_hammer;
        shot->drawGroup = obj->drawGroup;

        shot->targetX = obj->target->part->homeX + PIXELS(8);
        shot->targetY = obj->target->part->homeY;
        shot->targetZ = shot->baseZ;
        ARC_FROM_BASE(shot);
        START_ARC(shot, PIXELS(64), 0x100);
        shot->timer = 0;
        shot->state = malibut_pillow_fly;
        play_sound(SE_ITEM_THROWN, -1);
        obj->state = malibut_toss_end;
    }
}

void malibut_pillow_fly(struct Actor *shot)
{
    shot->sprite->rotation += ANGLE_TO_SPIN(4);
    FLY_ARC(shot, PIXELS(64));
    if (shot->posZ <= 0)
        actor_release(shot);
}

s32 malibut_pillow_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;
    sprite_set_action(obj, PILLOW_UPSIDE_DOWN, 0, 0);
    obj->state = malibut_pillow_knocked_away;
    return CONTACT_PARRIED;
}

void malibut_toss_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MALIBUT_SLEEPS, 0, 0);
        obj->state = NULL;
    }
}

s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = jump_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;
    obj->state = malibut_bubble_sink;
    return CONTACT_PARRIED;
}

s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;
    obj->state = malibut_bubble_burst;
    return CONTACT_PARRIED;
}

void malibut_bubble_recover(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MALIBUT_SLEEPS, 0, 0);
        obj->state = malibut_bubble_end;
    }
}

u32 malibut_gesture(struct Actor *obj)
{
    obj->state = malibut_gesture_start;
    return 1;
}

/* Only the start of the attack; the enemy's script goes on with malibut_bubble_small. */
u32 malibut_breathe_in(struct Actor *obj)
{
    obj->work.bubble.big = 0;
    obj->state = malibut_bubble_start;
    return 1;
}

u32 malibut_toss(struct Actor *obj)
{
    obj->state = malibut_toss_start;
    return 1;
}

u32 malibut_bubble_big(struct Actor *obj)
{
    obj->work.bubble.big = 1;
    obj->state = malibut_bubble_start;
    return 1;
}

u32 malibut_bubble_small(struct Actor *obj)
{
    obj->work.bubble.big = 0;
    obj->state = malibut_bubble_ready;
    return 1;
}

void malibut_pillow_knocked_away(struct Actor *obj)
{
    obj->posX += PIXELS(2);
    obj->posZ -= 0x380;
    if (obj->posZ <= 0)
        actor_release(obj);
}

void malibut_toss_start(struct Actor *obj)
{
    sprite_set_action(obj, MALIBUT_SWINGS_PILLOW, 0, 0);
    obj->state = malibut_toss_throw;
}

void malibut_gesture_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        PLAY_ONCE(obj, MALIBUT_WAKES_UP);
        effect_spawn_at(EFFECT_MALIBUT_WAKES_UP, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->state = malibut_gesture_wait;
    }
}

void malibut_bubble_sink(struct Actor *obj)
{
    obj->posX -= 0x219;
    obj->posZ -= ONE_PIXEL;
    if (TO_PIXELS(obj->posX) <= -0x20 || TO_PIXELS(obj->posZ) <= 0)
        actor_release(obj);
}

void malibut_bubble_burst(struct Actor *obj)
{
    effect_spawn_at(EFFECT_MALIBUT_BUBBLE_BURSTS, BASE_PX(obj), obj);
    actor_release(obj);
}

void malibut_bubble_end(struct Actor *obj)
{
    obj->state = NULL;
}

void malibut_bubble_ready(struct Actor *obj)
{
    sprite_set_action(obj, MALIBUT_RAISES_FIN, 0, 0);
    obj->state = malibut_bubble_blow;
}

void malibut_bubble_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        PLAY_ONCE(obj, MALIBUT_ROLLS_OVER);
        if (obj->work.bubble.big == 0)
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

void malibut_gesture_wait(struct Actor *obj)
{
    if (++obj->timer == 0xF)
        play_sound(SE_MALIBUT_WAKES_UP, -1);
    if (obj->sprite->flags.animDone)
        obj->state = NULL;
}

void malibut_bubble_breathe_out(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MALIBUT_RAISES_FIN, 0, 0);
        obj->state = malibut_bubble_blow;
    }
}

void malibut_breathe_in_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = NULL;
}
