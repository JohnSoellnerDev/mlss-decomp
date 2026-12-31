/* Attacks of the Magikoopa: a ring of flames that the hero has to jump through. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/magikoopa.h"
#include "battle/enemies/shot.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* the ring of a Magikoopa: tilt is the angle it stands at (256 for a full turn; ringLoop: 8.8) */
enum RingFallWork
{
    RING_FALL_TILT,
    RING_FALL_SPEED, /* 8.8 */
    RING_FALL_WAIT,
    RING_FALL_DIRECTION /* 256 for a full turn */
};

enum RingSweepWork
{
    RING_SWEEP_TILT,
    RING_SWEEP_X, /* the place in front of the hero (8.8) */
    RING_SWEEP_Y,
    RING_SWEEP_SPEED
};

enum RingLoopWork
{
    RING_LOOP_TILT,
    RING_LOOP_X,
    RING_LOOP_Y,
    RING_LOOP_TURN /* added to tilt every frame */
};

/* half of a Magikoopa's ring */
enum RingHalfWork
{
    RING_HALF_RELEASED
};

enum MagikoopaAction
{
    MAGIKOOPA_STANDS = 0,
    MAGIKOOPA_LIFTS_WAND = 2,
    MAGIKOOPA_CHARGES_WAND = 3,
    MAGIKOOPA_POINTS_WAND = 4,
    MAGIKOOPA_LOWERS_WAND = 5
};

enum RingFlameAction
{
    RING_FLAME_BURNS = 0,
    RING_FLAME_FLARES_UP = 1,
    RING_FLAME_SHRINKS = 2
};

enum MagikoopaSprite
{
    SPRITE_RING_FLAME = 0x412E,
    SPRITE_RING_HALF = 0x412F /* has no picture, it only hits */
};

enum MagikoopaEffect
{
    EFFECT_MAGIKOOPA_CHARGES = 0x12D5, /* a glow */
    EFFECT_MAGIKOOPA_CASTS = 0x12E2    /* small stars */
};

#define SE_MAGIKOOPA_RING 0x110

/* work[PICK_VARIANT] */
enum MagikoopaRing
{
    RING_FALLING = 0,
    RING_SWEEPING = 1,
    RING_LOOPING = 2
};

#define FIRE_RING_RADIUS  34 /* pixels */
#define RING_FALLING_TILT 56 /* how far it leans over (256 for a full turn) */

extern u8 gRingAction;
extern u8 gRingNextAction;

static void ring_fall_rise(struct Actor *obj);
static void ring_fall_aim(struct Actor *obj);
static void ring_fall_wind_up(struct Actor *obj);
static void ring_fall_drop(struct Actor *obj);
static void ring_sweep_approach(struct Actor *obj);
static void ring_sweep_hold(struct Actor *obj);
static void ring_sweep_wind_up(struct Actor *obj);
static void ring_sweep_pass(struct Actor *obj);
static void ring_sweep_hold_behind(struct Actor *obj);
static void ring_sweep_wind_up_behind(struct Actor *obj);
static void ring_sweep_return(struct Actor *obj);
static void ring_loop_approach(struct Actor *obj);
static void ring_loop_hold(struct Actor *obj);
static void ring_loop_wind_up(struct Actor *obj);
static void ring_loop_pass(struct Actor *obj);
static void ring_loop_turn(struct Actor *obj);
static void ring_loop_return(struct Actor *obj);
static void ring_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt);
static void magikoopa_cast_start(struct Actor *obj);
static void magikoopa_cast_raise_wand(struct Actor *obj);
static void magikoopa_cast_charge(struct Actor *obj);
static void magikoopa_cast_end(struct Actor *obj);
static void magikoopa_cast_end_wait(struct Actor *obj);
static void ring_place_halves(struct Actor *obj, s32 x, s32 y, s32 h, s32 radius);
static void ring_half_follow(struct Actor *obj);

/* The place a ring flies to, ofs in front of the hero */
static void ring_aim(s32 *pos, struct ActorPart *hero, s32 ofs)
{
    *pos++ = hero->homeX + ofs;
    *pos = hero->homeY;
}

/* Makes the ring: 12 flames (the head and its nodes) turn around the middle, the last one on top of the
 * first. Its shadow follows it. What hits are two halves without a picture (ring_place_halves). */
static void magikoopa_cast_release(struct Actor *obj)
{
    struct Actor *head;
    struct Actor *shadow;
    struct Actor *piece0;
    struct Actor *piece1;
    struct SpriteNode *tail;
    s32 i;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_LOWERS_WAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_MAGIKOOPA_CASTS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);

        head = actor_spawn(obj->part, SPRITE_RING_FLAME, TO_PIXELS(obj->baseX) - 16,
                           TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 48, obj->sprite->flipX, 1);
        sprite_set_action(head, RING_FLAME_FLARES_UP, SAME_SPRITE, 0);

        gRingAction = RING_FLAME_FLARES_UP;
        gRingNextAction = RING_FLAME_BURNS;
        obj->child = head;
        head->noShadow = 1;

        head->hitOnce = obj->hitOnce;
        head->skipHurt = obj->skipHurt;
        head->onEnd = actor_end_attack;
        head->attack = obj->attack;
        head->target = obj->target;

        head->drawGroup = obj->drawGroup;

        switch (obj->work[PICK_VARIANT])
        {
        case RING_FALLING:
            head->targetX = obj->baseX - PIXELS(16);
            head->targetY = obj->baseY + PIXELS(2);
            head->targetZ = obj->baseZ + PIXELS(48);

            head->timer = 0;
            head->work[RING_FALL_TILT] = 0;
            head->work[RING_FALL_DIRECTION] =
                arc_tan2(TO_PIXELS(PIXELS(64) - head->targetX), TO_PIXELS(PIXELS(64) - head->targetY)) >> 8;
            head->work[RING_FALL_SPEED] = FIXED(2);

            head->state = ring_fall_rise;
            break;

        case RING_SWEEPING:

            /* The ring starts at the tip of the wand; it keeps the place in pixels. */
            head->dx = TO_PIXELS(obj->baseX) - 16;
            head->dy = TO_PIXELS(obj->baseY) + 2;
            head->dh = TO_PIXELS(obj->baseZ) + 48;
            head->targetX = PIXELS(head->dx);
            head->targetY = PIXELS(head->dy);
            head->targetZ = PIXELS(head->dh);

            ring_aim(&head->work[RING_SWEEP_X], obj->target->part, PIXELS(48));

            head->work[RING_SWEEP_TILT] = 12;
            head->work[RING_SWEEP_SPEED] = FIXED(1.5);
            head->timer = 0;

            head->state = ring_sweep_approach;
            break;

        case RING_LOOPING:

            /* The ring starts at the tip of the wand; it keeps the place in pixels. */
            head->dx = TO_PIXELS(obj->baseX) - 16;
            head->dy = TO_PIXELS(obj->baseY) + 2;
            head->dh = TO_PIXELS(obj->baseZ) + 48;
            head->targetX = PIXELS(head->dx);
            head->targetY = PIXELS(head->dy);
            head->targetZ = PIXELS(head->dh);

            ring_aim(&head->work[RING_LOOP_X], obj->target->part, PIXELS(40));

            head->work[RING_LOOP_TILT] = ANGLE_TO_SPIN(16);
            head->work[RING_LOOP_TURN] = 352;
            head->timer = 0;

            head->state = ring_loop_approach;
            break;
        }

        tail = (struct SpriteNode *)&head->nodes;

        head->node = draw_node_take();
        head->node->sprite = head->sprite;
        head->node->chain = (struct SpriteNode *)&head->nodes;

        for (i = 0; i < 11; i++)
        {
            tail->next = sprite_node_alloc(head->posX, head->posY, head->posZ);
            tail = tail->next;
        }

        tail->next = NULL;

        shadow = actor_spawn(head->part, SPRITE_SHADOW + 2, TO_PIXELS(obj->baseX) - 16,
                             TO_PIXELS(obj->baseY) + 2, 0, obj->sprite->flipX, 1);
        head->child = shadow;
        shadow->noShadow = 1;
        shadow->drawGroup = obj->drawGroup;
        shadow->drawDepth = 127;
        shadow->state = NULL;

        piece0 = actor_spawn(shadow->part, SPRITE_RING_HALF, TO_PIXELS(obj->baseX) - 16,
                             TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 48, obj->sprite->flipX, 1);
        shadow->child = piece0;
        piece0->noShadow = 1;

        piece0->hitOnce = obj->hitOnce;
        piece0->skipHurt = obj->skipHurt;
        piece0->onEnd = actor_end_attack;
        piece0->attack = obj->attack;
        piece0->target = obj->target;

        contact_list_add_enemy(piece0);

        piece0->drawGroup = obj->drawGroup;
        piece0->work[RING_HALF_RELEASED] = 0;
        piece0->dx = TO_PIXELS(obj->baseX) - 16;
        piece0->dy = TO_PIXELS(obj->baseY) + 2;
        piece0->dh = TO_PIXELS(obj->baseZ) + 48;
        piece0->timer = 0;
        piece0->state = ring_half_follow;

        piece1 = actor_spawn(piece0->part, SPRITE_RING_HALF, TO_PIXELS(obj->baseX) - 16,
                             TO_PIXELS(obj->baseY) + 2, TO_PIXELS(obj->baseZ) + 48, obj->sprite->flipX, 1);
        piece0->child = piece1;
        piece1->noShadow = 1;

        piece1->hitOnce = obj->hitOnce;
        piece1->skipHurt = obj->skipHurt;
        piece1->onEnd = actor_end_attack;
        piece1->attack = obj->attack;
        piece1->target = obj->target;

        contact_list_add_enemy(piece1);

        piece1->drawGroup = obj->drawGroup;
        piece1->work[RING_HALF_RELEASED] = 0;
        piece1->dx = TO_PIXELS(obj->baseX) - 16;
        piece1->dy = TO_PIXELS(obj->baseY) + 2;
        piece1->dh = TO_PIXELS(obj->baseZ) + 48;
        piece1->timer = 1;
        piece1->state = ring_half_follow;

        obj->state = magikoopa_cast_end;
        play_sound(SE_MAGIKOOPA_RING, -1);
    }
}

/* Flies to the upper left corner while it leans over. */
static void ring_fall_rise(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_FALL_TILT]);
    ring_place_halves(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS);

    obj->targetX += obj->work[RING_FALL_SPEED] / 256 * COSINE(obj->work[RING_FALL_DIRECTION]);
    obj->targetY += obj->work[RING_FALL_SPEED] / 256 * SINE(obj->work[RING_FALL_DIRECTION]);

    if (obj->work[RING_FALL_TILT] < RING_FALLING_TILT)
        obj->work[RING_FALL_TILT]++;

    obj->timer += 2;
    obj->timer &= 0xFF;

    if (obj->targetX <= PIXELS(64) && obj->targetY <= PIXELS(64))
    {
        obj->targetX = PIXELS(64);
        obj->targetY = PIXELS(64);
        obj->work[RING_FALL_WAIT] = 0;
        obj->state = ring_fall_aim;
    }
}

/* The two halves of the ring turn on. */
static void ring_spin(struct Actor *obj, s32 speed)
{
    ring_place_halves(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS);
    obj->timer = (obj->timer + speed) & 0xFF;
}

static void ring_fall_aim(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_FALL_TILT]);
    ring_spin(obj, 2);
    if (obj->work[RING_FALL_TILT] < RING_FALLING_TILT)
        obj->work[RING_FALL_TILT]++;

    if (--obj->work[RING_FALL_WAIT] <= 0)
    {
        obj->state = ring_fall_wind_up;
        obj->work[RING_FALL_DIRECTION] =
            arc_tan2(TO_PIXELS(0 - obj->targetX), TO_PIXELS(PIXELS(240) - obj->targetY)) >> 8;
        obj->work[RING_FALL_SPEED] = FIXED(1.5);
        obj->timer = 0;
    }
}

static void ring_fall_wind_up(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_FALL_TILT]);
    ring_spin(obj, 4);
    if (--obj->timer <= 0)
    {
        obj->state = ring_fall_drop;
        play_sound(SE_WHIRR, -1);
    }
}

/* The ring is gone with its shadow, the halves go on alone. */
static void ring_release(struct Actor *obj)
{
    struct Actor *shadow = obj->child;
    struct Actor *half = shadow->child;
    half->work[RING_HALF_RELEASED] = 1;
    half->child->work[RING_HALF_RELEASED] = 1;
    actor_release(shadow);
    actor_release(obj);
}

/* Down across the field and off the screen. */
static void ring_fall_drop(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_FALL_TILT]);
    ring_place_halves(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS);

    s32 step = TO_PIXELS(obj->work[RING_FALL_SPEED]) * COSINE((u16)obj->work[RING_FALL_DIRECTION]);
    obj->targetX += step;
    step = TO_PIXELS(obj->work[RING_FALL_SPEED]) * SINE(obj->work[RING_FALL_DIRECTION]);
    obj->targetY += step;
    obj->timer += 4;
    obj->timer &= 0xFF;

    if (obj->targetY > PIXELS(240))
    {
        ring_release(obj);
    }
}

/* The ring keeps on the line to the place it aims at. */
static void ring_sweep_follow_line(struct Actor *obj)
{
    s32 startX = PIXELS(obj->dx);
    s32 travelled = startX - obj->targetX;
    s32 spanX = startX - obj->work[RING_SWEEP_X];
    s32 startY = PIXELS(obj->dy);
    s32 spanY = startY - obj->work[RING_SWEEP_Y];
    obj->targetY = startY - spanY * travelled / spanX;
}

/* Stops in front of the hero. */
static void ring_sweep_approach(struct Actor *obj)
{
    obj->targetX -= FIXED(1.5);

    /* The ring flies on a straight line from its start (u.dx, dy) to its goal: the y that belongs to its x */
    ring_sweep_follow_line(obj);

    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 2);

    if (obj->targetX < obj->work[RING_SWEEP_X])
    {
        obj->work[RING_SWEEP_X] -= 48; /* a bug: PIXELS(48) is meant, this is less than one */
        obj->dy = 0;
        obj->state = ring_sweep_hold;
    }
}

static void ring_sweep_hold(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 2);

    if (--obj->dy <= 0)
    {
        obj->dy = 0;
        obj->state = ring_sweep_wind_up;
    }
}

static void ring_sweep_wind_up(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 4);

    if (--obj->dy <= 0)
    {
        obj->dy = TO_PIXELS(obj->work[RING_SWEEP_Y]);
        obj->state = ring_sweep_pass;
        play_sound(SE_WHIRR, -1);
    }
}

/* Over the hero to the other side. */
static void ring_sweep_pass(struct Actor *obj)
{
    obj->work[RING_SWEEP_SPEED] = obj->work[RING_SWEEP_SPEED] * FIXED(1) / 256;
    obj->targetX -= obj->work[RING_SWEEP_SPEED];

    /* The ring flies on a straight line from its start (u.dx, dy) to its goal: the y that belongs to its x */
    ring_sweep_follow_line(obj);

    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 4);

    if (obj->targetX < obj->target->part->homeX - PIXELS(48))
    {
        obj->state = ring_sweep_hold_behind;
        obj->dh = 48; /* frames */
    }
}

static void ring_sweep_hold_behind(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 2);

    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_wind_up_behind;
        obj->dh = 0;
    }
}

static void ring_sweep_wind_up_behind(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_spin(obj, 4);

    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_return;
        obj->dh = FIRE_RING_RADIUS;
        obj->work[RING_SWEEP_SPEED] = FIXED(1.5);
        play_sound(SE_WHIRR, -1);
    }
}

/* Back over the hero to the Magikoopa, where it shrinks away; dh is the radius now. */
static void ring_sweep_return(struct Actor *obj)
{
    obj->work[RING_SWEEP_SPEED] = obj->work[RING_SWEEP_SPEED] * FIXED(1) / 256;
    obj->targetX += obj->work[RING_SWEEP_SPEED];

    /* The ring flies on a straight line from its start (u.dx, dy) to its goal: the y that belongs to its x */
    ring_sweep_follow_line(obj);

    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dh, obj->timer,
               obj->work[RING_SWEEP_TILT]);
    ring_place_halves(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dh);

    obj->timer = (obj->timer + 4) & 0xFF;

    if (obj->targetX > PIXELS(obj->dx - 24))
    {
        gRingNextAction = RING_FLAME_SHRINKS;
        obj->targetZ -= 288;

        if (obj->dh > 0)
            obj->dh--;
        else
        {
            ring_release(obj);
        }
    }

    if (obj->targetX > PIXELS(obj->dx))
    {
        ring_release(obj);
    }
}

static void ring_loop_approach(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 doneX;
    s32 spanX;
    s32 spanY;

    obj->targetX -= FIXED(2.5);
    startX = PIXELS(obj->dx);
    doneX = startX - obj->targetX;
    spanX = startX - obj->work[RING_LOOP_X];
    startY = PIXELS(obj->dy);
    spanY = startY - obj->work[RING_LOOP_Y];
    obj->targetY = startY - ((spanY * doneX) / spanX);
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_spin(obj, 2);

    if (obj->targetX < obj->work[RING_LOOP_X])
    {
        obj->targetX = obj->work[RING_LOOP_X];
        obj->targetY = obj->work[RING_LOOP_Y];
        obj->dh = 150;
        obj->state = ring_loop_hold;
    }
}

static void ring_loop_hold(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_spin(obj, 2);

    if (--obj->dh <= 0)
    {
        obj->dh = 0;
        obj->state = ring_loop_wind_up;
    }
}

/* The other hero is 32 pixels above or below: works out how far the ring turns per frame on the way there,
 * half a turn in all. ringLoop.y is what is left of that way from now on, u.dx the speed and dy the
 * radius. */
static void ring_loop_wind_up(struct Actor *obj)
{
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_spin(obj, 4);

    if (--obj->dh <= 0)
    {
        if (obj->targetY < PIXELS(96))
            obj->work[RING_LOOP_Y] = PIXELS(32);
        else
            obj->work[RING_LOOP_Y] = -PIXELS(32);

        obj->work[RING_LOOP_TURN] = ANGLE_TO_SPIN(128) * ONE_PIXEL / obj->work[RING_LOOP_Y];
        obj->dx = FIXED(1.375);
        obj->dy = FIRE_RING_RADIUS;
        obj->state = ring_loop_pass;
        play_sound(SE_WHIRR, -1);
    }
}

static void ring_loop_pass(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->targetX -= obj->dx;
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_spin(obj, 4);

    if (obj->targetX < PIXELS(8))
        obj->state = ring_loop_turn;
}

/* Turns around to the row of the other hero. */
static void ring_loop_turn(struct Actor *obj)
{
    if (obj->work[RING_LOOP_Y] >= 0)
    {
        obj->targetY += ONE_PIXEL;
        obj->work[RING_LOOP_TILT] += obj->work[RING_LOOP_TURN];
        obj->work[RING_LOOP_Y] -= ONE_PIXEL;
        if (obj->work[RING_LOOP_Y] <= 0)
            obj->state = ring_loop_return;
    }
    else
    {
        obj->targetY -= ONE_PIXEL;
        obj->work[RING_LOOP_TILT] += obj->work[RING_LOOP_TURN];
        obj->work[RING_LOOP_Y] += ONE_PIXEL;
        if (obj->work[RING_LOOP_Y] >= 0)
            obj->state = ring_loop_return;
    }

    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, FIRE_RING_RADIUS, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_spin(obj, 2);
    obj->dx = FIXED(1.375);
    play_sound(SE_WHIRR, -1);
}

/* Back over the other hero to the Magikoopa, where it shrinks away. */
static void ring_loop_return(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->targetX += obj->dx;
    ring_place(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dy, obj->timer,
               SPIN_TO_ANGLE(obj->work[RING_LOOP_TILT]));
    ring_place_halves(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dy);

    obj->timer = (obj->timer + 2) & 0xFF;

    if (obj->targetX > obj->work[RING_LOOP_X] - PIXELS(48))
    {
        gRingNextAction = RING_FLAME_SHRINKS;
        if (obj->dy > 0)
            obj->dy--;
        else
        {
            ring_release(obj);
        }
    }

    if (obj->targetX > obj->work[RING_LOOP_X])
    {
        ring_release(obj);
    }
}

/* Puts the flames on a circle around (cx, cy, ch): angle is the first one's place on it, tilt turns the
 * circle around the upright axis (both 256 for a full turn). Switches the action of the flames once the one
 * under way is over. */
static void ring_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt)
{
    s32 screen[3];
    struct SpriteNode *node;
    s32 i;
    s32 spread;
    s32 ringY;
    s32 nodeX;
    s32 nodeY;
    s32 nodeH;

    if (obj->sprite->animDone && gRingAction != gRingNextAction)
    {
        sprite_set_action(obj, gRingNextAction, SAME_SPRITE, 0);
        gRingAction = gRingNextAction;
        if (gRingAction == RING_FLAME_SHRINKS)
            obj->sprite->endMode = ANIM_HOLD_LAST;
    }

    spread = COSINE(angle) * radius;
    ringY = COSINE(tilt) * (spread / 256);
    obj->posX = SINE(tilt) * (spread / 256) + cx;
    obj->posY = ringY + cy;
    obj->posZ = SINE(angle) * radius + ch;

    screen[0] = TO_PIXELS(obj->posX);
    screen[1] = TO_PIXELS(obj->posY);
    screen[2] = TO_PIXELS(obj->posZ);
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    obj->child->posX = cx;
    obj->child->posY = cy;
    obj->child->posZ = 0;

    for (node = (struct SpriteNode *)&obj->nodes, i = 0; node != NULL; node = node->next, i++)
    {
        s32 nodeAngle = (angle + (i << 8) / 11);

        spread = COSINE(nodeAngle) * radius;
        ringY = COSINE(tilt) * (spread / 256);
        nodeX = SINE(tilt) * (spread / 256) + cx;
        nodeY = ringY + cy;
        nodeH = SINE(nodeAngle) * radius + ch;
        node->x = nodeX;
        node->y = nodeY;
        node->z = nodeH;
    }
}

/* The ring comes from the upper left. */
s32 magikoopa_cast_falling_ring(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = RING_FALLING;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring goes over the hero and comes back. */
s32 magikoopa_cast_sweeping_ring(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = RING_SWEEPING;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring goes over one hero, turns and comes back over the other. */
s32 magikoopa_cast_looping_ring(struct Actor *obj)
{
    obj->work[PICK_VARIANT] = RING_LOOPING;
    obj->state = magikoopa_cast_start;
    return 1;
}

static void magikoopa_cast_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, MAGIKOOPA_LIFTS_WAND, SAME_SPRITE, 0);
        play_sound(SE_CAST, -1);
        obj->state = magikoopa_cast_raise_wand;
    }
}

static void magikoopa_cast_raise_wand(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_CHARGES_WAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_MAGIKOOPA_CHARGES, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->state = magikoopa_cast_charge;
    }
}

static void magikoopa_cast_charge(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_POINTS_WAND, SAME_SPRITE, 0);
        obj->state = magikoopa_cast_release;
    }
}

static void magikoopa_cast_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_STANDS, SAME_SPRITE, 0);
        if (obj->work[PICK_VARIANT] == RING_FALLING)
        {
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            if (obj->work[PICK_VARIANT] == RING_SWEEPING)
                obj->work[PICK_FRAME] = 0;
            else
                obj->work[PICK_FRAME] = 150;

            obj->state = magikoopa_cast_end_wait;
        }
    }
}

static void magikoopa_cast_end_wait(struct Actor *obj)
{
    if (--obj->work[PICK_FRAME] < 0)
        obj->state = enemy_go_home_when_there;
}

/* Seems meant for the two halves, which would hit at the top and at the bottom. But the first child of the
 * ring is its shadow, which makes no use of this: only the first half goes along, at the bottom, and the
 * second one stays where the ring came from. */
static void ring_place_halves(struct Actor *obj, s32 x, s32 y, s32 h, s32 radius)
{
    struct Actor *shadow = obj->child;
    struct Actor *half = shadow->child;

    shadow->dx = half->dx = TO_PIXELS(x);
    shadow->dy = half->dy = TO_PIXELS(y);
    shadow->dh = TO_PIXELS(h) + radius;
    half->dh = TO_PIXELS(h) - radius;
}

/* Goes where ring_place_halves tells it, until the ring is let go. */
static void ring_half_follow(struct Actor *obj)
{
    s32 screenPos[3];

    obj->posX = PIXELS(obj->dx);
    obj->posY = PIXELS(obj->dy);
    obj->posZ = PIXELS(obj->dh);

    s32 *screen = screenPos;
    screen[0] = TO_PIXELS(obj->posX);
    screen[1] = TO_PIXELS(obj->posY);
    screen[2] = TO_PIXELS(obj->posZ);
    world_to_screen(&screen[0], &screen[1], &screen[2], 0);

    if (obj->work[RING_HALF_RELEASED] != 0)
        actor_release(obj);
}
