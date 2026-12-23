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
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    EFFECT_MAGIKOOPA_CASTS = 0x12E2 /* small stars */
};

#define SE_MAGIKOOPA_RING 0x110

/* ActorWork.pick.variant */
enum MagikoopaRing
{
    RING_FALLING = 0,
    RING_SWEEPING = 1,
    RING_LOOPING = 2
};

#define FIRE_RING_RADIUS 34 /* pixels */
#define RING_FALLING_TILT 56 /* how far it leans over (256 for a full turn) */

extern u8 gRingAction;
extern u8 gRingNextAction;

/* Lets the ring go; its halves see the flag and go by themselves */
static inline void ring_release(struct Actor *ring)
{
    struct Actor *shadow = ring->child;
    struct Actor *half = shadow->child;

    half->work.ringHalf.released = 1;
    half->child->work.ringHalf.released = 1;
    actor_release(shadow);
    actor_release(ring);
}

/* Puts the ring with this radius around its target position */
#define RING_MOVE(obj, radius, tilt)                                                                 \
    {                                                                                                \
        ring_place(obj, (obj)->targetX, (obj)->targetY, (obj)->targetZ, radius, (obj)->timer, tilt); \
        ring_place_halves(obj, (obj)->targetX, (obj)->targetY, (obj)->targetZ, radius);              \
    }

/* One of the two halves of the ring; half is 0 or 1. */
#define RING_HALF_CREATE(obj, parent, piece, half)                                            \
    {                                                                                         \
        piece = actor_spawn((parent)->part, SPRITE_RING_HALF, TO_PIXELS((obj)->baseX) - 0x10, \
                            TO_PIXELS((obj)->baseY) + 2, TO_PIXELS((obj)->baseZ) + 0x30,      \
                            (obj)->sprite->oam.flipX, 1);                                     \
        (parent)->child = piece;                                                              \
        (piece)->flags.noShadow = 1;                                                          \
        pass_hit_flags(piece, obj);                                                           \
        SEND_SHOT(piece, obj);                                                                \
        (piece)->drawGroup = (obj)->drawGroup;                                                \
        (piece)->work.ringHalf.released = 0;                                                  \
        (piece)->u.dx = TO_PIXELS((obj)->baseX) - 0x10;                                       \
        (piece)->dy = TO_PIXELS((obj)->baseY) + 2;                                            \
        (piece)->dh = TO_PIXELS((obj)->baseZ) + 0x30;                                         \
        (piece)->timer = half;                                                                \
        (piece)->state = ring_half_follow;                                                    \
    }

/* The ring starts at the tip of the wand; it keeps the place in pixels. */
static inline void ring_start_at_wand(struct Actor *head, struct Actor *obj)
{
    head->u.dx = TO_PIXELS(obj->baseX) - 0x10;
    head->dy = TO_PIXELS(obj->baseY) + 2;
    head->dh = TO_PIXELS(obj->baseZ) + 0x30;
    head->targetX = PIXELS(head->u.dx);
    head->targetY = PIXELS(head->dy);
    head->targetZ = PIXELS(head->dh);
}

/* The ring flies to the place dx in front of the hero. (ringLoop has it in the same fields.) */
static inline void ring_goal_set(struct Actor *head, struct Actor *obj, s32 dx)
{
    s32 *x = &head->work.ringSweep.x;
    struct ActorPart *home = obj->target->part;

    *x = home->homeX + dx;
    head->work.ringSweep.y = home->homeY;
}

/* Makes the ring: 12 flames (the head and its nodes) turn around the middle, the last one on top of the first.
 * Its shadow follows it. What hits are two halves without a picture (ring_place_halves). */
void magikoopa_cast_release(struct Actor *obj)
{
    struct Actor *head;
    struct Actor *shadow;
    struct Actor *piece0;
    struct Actor *piece1;
    struct DrawNode *node;
    struct SpriteNode *tail;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_LOWERS_WAND, 0, 0);
        effect_spawn_at(EFFECT_MAGIKOOPA_CASTS, BASE_PX(obj), obj);
        head =
            actor_spawn(obj->part, SPRITE_RING_FLAME, TO_PIXELS(obj->baseX) - 0x10, TO_PIXELS(obj->baseY) + 2,
                        TO_PIXELS(obj->baseZ) + 0x30, obj->sprite->oam.flipX, 1);
        sprite_set_action(head, RING_FLAME_FLARES_UP, 0, 0);
        gRingAction = RING_FLAME_FLARES_UP;
        gRingNextAction = RING_FLAME_BURNS;
        obj->child = head;
        head->flags.noShadow = 1;
        pass_hit_flags(head, obj);
        head->onEnd = actor_end_attack;
        share_attack(head, obj);
        head->drawGroup = obj->drawGroup;

        switch (obj->work.pick.variant)
        {
        case RING_FALLING:
            head->targetX = obj->baseX - PIXELS(16);
            head->targetY = obj->baseY + PIXELS(2);
            head->targetZ = obj->baseZ + PIXELS(48);
            head->timer = 0;
            head->work.ringFall.tilt = 0;
            head->work.ringFall.direction =
                arc_tan2(TO_PIXELS(PIXELS(64) - head->targetX), TO_PIXELS(PIXELS(64) - head->targetY)) >> 8;
            head->work.ringFall.speed = 0x200;
            head->state = ring_fall_rise;
            break;
        case RING_SWEEPING:
            ring_start_at_wand(head, obj);
            ring_goal_set(head, obj, PIXELS(48));
            head->work.ringSweep.tilt = 0xC;
            head->work.ringSweep.speed = 0x180;
            head->timer = 0;
            head->state = ring_sweep_approach;
            break;
        case RING_LOOPING:
            ring_start_at_wand(head, obj);
            ring_goal_set(head, obj, PIXELS(40));
            head->work.ringLoop.tilt = ANGLE_TO_SPIN(16);
            head->work.ringLoop.turn = 0x160;
            head->timer = 0;
            head->state = ring_loop_approach;
            break;
        }

        tail = ACTOR_NODE(head);
        DRAW_AT_NODES(head);
        for (i = 0; i < 11; i++)
        {
            tail->next = sprite_node_alloc(head->posX, head->posY, head->posZ);
            tail = tail->next;
        }
        tail->next = NULL;

        shadow = actor_spawn(head->part, SPRITE_SHADOW + 2, TO_PIXELS(obj->baseX) - 0x10,
                             TO_PIXELS(obj->baseY) + 2, 0, obj->sprite->oam.flipX, 1);
        head->child = shadow;
        shadow->flags.noShadow = 1;
        shadow->drawGroup = obj->drawGroup;
        shadow->drawDepth = 0x7F;
        shadow->state = NULL;

        RING_HALF_CREATE(obj, shadow, piece0, 0);
        RING_HALF_CREATE(obj, piece0, piece1, 1);

        obj->state = magikoopa_cast_end;
        play_sound(SE_MAGIKOOPA_RING, -1);
    }
}

/* Flies to the upper left corner while it leans over. */
void ring_fall_rise(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringFall.tilt);
    obj->targetX +=
        obj->work.ringFall.speed / 0x100 * (gCosineTable[obj->work.ringFall.direction & 0xFF] / 0x40);
    obj->targetY +=
        obj->work.ringFall.speed / 0x100 * (gSineTable[obj->work.ringFall.direction & 0xFF] / 0x40);
    if (obj->work.ringFall.tilt < RING_FALLING_TILT)
        obj->work.ringFall.tilt++;
    obj->timer += 2;
    obj->timer &= 0xFF;
    if (obj->targetX <= PIXELS(64) && obj->targetY <= PIXELS(64))
    {
        obj->targetX = PIXELS(64);
        obj->targetY = PIXELS(64);
        obj->work.ringFall.wait = 0;
        obj->state = ring_fall_aim;
    }
}

void ring_fall_aim(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringFall.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->work.ringFall.tilt < RING_FALLING_TILT)
        obj->work.ringFall.tilt++;
    if (--obj->work.ringFall.wait <= 0)
    {
        obj->state = ring_fall_wind_up;
        obj->work.ringFall.direction =
            arc_tan2(TO_PIXELS(0 - obj->targetX), TO_PIXELS(PIXELS(240) - obj->targetY)) >> 8;
        obj->work.ringFall.speed = 0x180;
        obj->timer = 0;
    }
}

void ring_fall_wind_up(struct Actor *obj)
{
    s32 phase;

    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringFall.tilt);
    phase = ((u16)obj->timer + 4) & 0xFF;
    phase--;
    obj->timer = phase;
    if (phase <= 0)
    {
        obj->state = ring_fall_drop;
        play_sound(SE_WHIRR, -1);
    }
}

/* Down across the field and off the screen. */
void ring_fall_drop(struct Actor *obj)
{
    s32 *speedPtr;
    s32 *anglePtr;
    const s16 *cosTable;
    s32 speed;
    s32 mask;
    s32 delta;

    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringFall.tilt);
    speedPtr = &obj->work.ringFall.speed;
    speed = *speedPtr / 0x100;
    cosTable = gCosineTable;
    anglePtr = &obj->work.ringFall.direction;
    mask = 0xFF;
    delta = speed * (cosTable[(u8)*anglePtr] / 0x40);
    obj->targetX += delta;
    delta = (*speedPtr / 0x100) * (gSineTable[*anglePtr & mask] / 0x40);
    obj->targetY += delta;
    obj->timer = (obj->timer + 4) & mask;
    if (obj->targetY > PIXELS(240))
        ring_release(obj);
}

/* The ring flies on a straight line from its start (u.dx, dy) to its goal: the y that belongs to its x */
static inline void ring_sweep_keep_line(struct Actor *obj)
{
    s32 startX = PIXELS(obj->u.dx);
    s32 travelled = startX - obj->targetX;
    s32 spanX = startX - obj->work.ringSweep.x;
    s32 startY = PIXELS(obj->dy);
    s32 spanY = startY - obj->work.ringSweep.y;

    obj->targetY = startY - spanY * travelled / spanX;
}

/* Stops in front of the hero. */
void ring_sweep_approach(struct Actor *obj)
{
    obj->targetX -= 0x180;
    ring_sweep_keep_line(obj);
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->work.ringSweep.x)
    {
        obj->work.ringSweep.x -= 0x30;
        obj->dy = 0;
        obj->state = ring_sweep_hold;
    }
}

void ring_sweep_hold(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dy <= 0)
    {
        obj->dy = 0;
        obj->state = ring_sweep_wind_up;
    }
}

void ring_sweep_wind_up(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dy <= 0)
    {
        obj->dy = TO_PIXELS(obj->work.ringSweep.y);
        obj->state = ring_sweep_pass;
        play_sound(SE_WHIRR, -1);
    }
}

/* Over the hero to the other side. */
void ring_sweep_pass(struct Actor *obj)
{
    DAMP(obj->work.ringSweep.speed, 0x100);
    obj->targetX -= obj->work.ringSweep.speed;
    ring_sweep_keep_line(obj);
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX < obj->target->part->homeX - PIXELS(48))
    {
        obj->state = ring_sweep_hold_behind;
        obj->dh = 0x30;
    }
}

void ring_sweep_hold_behind(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_wind_up_behind;
        obj->dh = 0;
    }
}

void ring_sweep_wind_up_behind(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_return;
        obj->dh = FIRE_RING_RADIUS;
        obj->work.ringSweep.speed = 0x180;
        play_sound(SE_WHIRR, -1);
    }
}

/* Back over the hero to the Magikoopa, where it shrinks away; dh is the radius now. */
void ring_sweep_return(struct Actor *obj)
{
    s32 endX;
    s32 endY;
    s32 remX;
    s32 span;
    s32 lift;

    DAMP(obj->work.ringSweep.speed, 0x100);
    obj->targetX += obj->work.ringSweep.speed;
    endX = PIXELS(obj->u.dx);
    remX = endX - obj->targetX;
    span = endX - obj->work.ringSweep.x;
    endY = PIXELS(obj->dy);
    lift = endY - obj->work.ringSweep.y;
    obj->targetY = endY - ((lift * remX) / span);
    RING_MOVE(obj, obj->dh, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX > PIXELS(obj->u.dx - 0x18))
    {
        gRingNextAction = RING_FLAME_SHRINKS;
        obj->targetZ -= 0x120;
        if (obj->dh > 0)
            obj->dh--;
        else
            ring_release(obj);
    }
    if (obj->targetX > PIXELS(obj->u.dx))
        ring_release(obj);
}

void ring_loop_approach(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 doneX;
    s32 spanX;
    s32 spanY;

    obj->targetX -= 0x280;
    startX = PIXELS(obj->u.dx);
    doneX = startX - obj->targetX;
    spanX = startX - obj->work.ringLoop.x;
    startY = PIXELS(obj->dy);
    spanY = startY - obj->work.ringLoop.y;
    obj->targetY = startY - ((spanY * doneX) / spanX);
    RING_MOVE(obj, FIRE_RING_RADIUS, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->work.ringLoop.x)
    {
        obj->targetX = obj->work.ringLoop.x;
        obj->targetY = obj->work.ringLoop.y;
        obj->dh = 0x96;
        obj->state = ring_loop_hold;
    }
}

void ring_loop_hold(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->dh = 0;
        obj->state = ring_loop_wind_up;
    }
}

/* The other hero is 32 pixels above or below: works out how far the ring turns per frame on the way there, half
 * a turn in all. ringLoop.y is what is left of that way from now on, u.dx the speed and dy the radius. */
void ring_loop_wind_up(struct Actor *obj)
{
    RING_MOVE(obj, FIRE_RING_RADIUS, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dh <= 0)
    {
        if (obj->targetY < PIXELS(96))
            obj->work.ringLoop.y = PIXELS(32);
        else
            obj->work.ringLoop.y = -PIXELS(32);
        obj->work.ringLoop.turn = ANGLE_TO_SPIN(128) * ONE_PIXEL / obj->work.ringLoop.y;
        obj->u.dx = 0x160;
        obj->dy = FIRE_RING_RADIUS;
        obj->state = ring_loop_pass;
        play_sound(SE_WHIRR, -1);
    }
}

void ring_loop_pass(struct Actor *obj)
{
    DAMP(obj->u.dx, 0x100);
    obj->targetX -= obj->u.dx;
    RING_MOVE(obj, FIRE_RING_RADIUS, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX < PIXELS(8))
        obj->state = ring_loop_turn;
}

/* Turns around to the row of the other hero. */
void ring_loop_turn(struct Actor *obj)
{
    if (obj->work.ringLoop.y >= 0)
    {
        obj->targetY += ONE_PIXEL;
        obj->work.ringLoop.tilt += obj->work.ringLoop.turn;
        obj->work.ringLoop.y -= ONE_PIXEL;
        if (obj->work.ringLoop.y <= 0)
            obj->state = ring_loop_return;
    }
    else
    {
        obj->targetY -= ONE_PIXEL;
        obj->work.ringLoop.tilt += obj->work.ringLoop.turn;
        obj->work.ringLoop.y += ONE_PIXEL;
        if (obj->work.ringLoop.y >= 0)
            obj->state = ring_loop_return;
    }
    RING_MOVE(obj, FIRE_RING_RADIUS, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->u.dx = 0x160;
    play_sound(SE_WHIRR, -1);
}

/* Back over the other hero to the Magikoopa, where it shrinks away. */
void ring_loop_return(struct Actor *obj)
{
    DAMP(obj->u.dx, 0x100);
    obj->targetX += obj->u.dx;
    RING_MOVE(obj, obj->dy, SPIN_TO_ANGLE(obj->work.ringLoop.tilt));
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX > obj->work.ringLoop.x - PIXELS(48))
    {
        gRingNextAction = RING_FLAME_SHRINKS;
        if (obj->dy > 0)
            obj->dy--;
        else
            ring_release(obj);
    }
    if (obj->targetX > obj->work.ringLoop.x)
        ring_release(obj);
}

/* Puts the flames on a circle around (cx, cy, ch): angle is the first one's place on it, tilt turns the
 * circle around the upright axis (both 256 for a full turn). Switches the action of the flames once the one
 * under way is over. */
void ring_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt)
{
    s32 screen[3];
    struct SpriteNode *node;
    s32 i;
    s32 spread;
    s32 ringY;
    s32 nodeX;
    s32 nodeY;
    s32 nodeH;

    if (obj->sprite->flags.animDone && gRingAction != gRingNextAction)
    {
        sprite_set_action(obj, gRingNextAction, 0, 0);
        if ((gRingAction = gRingNextAction) == RING_FLAME_SHRINKS)
            obj->sprite->flags.mode = ANIM_HOLD_LAST;
    }
    spread = (gCosineTable[angle & 0xFF] / 0x40) * radius;
    ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
    obj->posX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
    obj->posY = ringY + cy;
    obj->posZ = (gSineTable[angle & 0xFF] / 0x40) * radius + ch;
    get_screen_pos(obj, screen);
    obj->child->posX = cx;
    obj->child->posY = cy;
    obj->child->posZ = 0;
    for (node = ACTOR_NODE(obj), i = 0; node != NULL; node = node->next, i++)
    {
        s32 nodeAngle = (angle + (i << 8) / 11) & 0xFF;

        spread = (gCosineTable[nodeAngle] / 0x40) * radius;
        ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
        nodeX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
        nodeY = ringY + cy;
        nodeH = (gSineTable[nodeAngle] / 0x40) * radius + ch;
        node->x = nodeX;
        node->y = nodeY;
        node->z = nodeH;
    }
}

/* Goes where ring_place_halves tells it, until the ring is let go. */
void ring_half_follow(struct Actor *obj)
{
    s32 screenPos[3];

    obj->posX = PIXELS(obj->u.dx);
    obj->posY = PIXELS(obj->dy);
    obj->posZ = PIXELS(obj->dh);
    get_screen_pos(obj, screenPos);
    if (obj->work.ringHalf.released != 0)
        actor_release(obj);
}

/* Seems meant for the two halves, which would hit at the top and at the bottom. But the first child of the
 * ring is its shadow, which makes no use of this: only the first half goes along, at the bottom, and the
 * second one stays where the ring came from. */
void ring_place_halves(struct Actor *obj, s32 x, s32 y, s32 h, s32 radius)
{
    struct Actor *shadow = obj->child;
    struct Actor *half = shadow->child;

    shadow->u.dx = half->u.dx = TO_PIXELS(x);
    shadow->dy = half->dy = TO_PIXELS(y);
    shadow->dh = TO_PIXELS(h) + radius;
    half->dh = TO_PIXELS(h) - radius;
}

void magikoopa_cast_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_STANDS, 0, 0);
        if (obj->work.pick.variant == RING_FALLING)
        {
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            if (obj->work.pick.variant == RING_SWEEPING)
                obj->work.pick.frame = 0;
            else
                obj->work.pick.frame = 0x96;
            obj->state = magikoopa_cast_end_wait;
        }
    }
}

/* The ring goes over one hero, turns and comes back over the other. */
s32 magikoopa_cast_looping_ring(struct Actor *obj)
{
    obj->work.pick.variant = RING_LOOPING;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring goes over the hero and comes back. */
s32 magikoopa_cast_sweeping_ring(struct Actor *obj)
{
    obj->work.pick.variant = RING_SWEEPING;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring comes from the upper left. */
s32 magikoopa_cast_falling_ring(struct Actor *obj)
{
    obj->work.pick.variant = RING_FALLING;
    obj->state = magikoopa_cast_start;
    return 1;
}

void magikoopa_cast_end_wait(struct Actor *obj)
{
    if (--obj->work.pick.frame < 0)
        obj->state = enemy_go_home_when_there;
}

void magikoopa_cast_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, MAGIKOOPA_LIFTS_WAND, 0, 0);
        play_sound(SE_CAST, -1);
        obj->state = magikoopa_cast_raise_wand;
    }
}

void magikoopa_cast_raise_wand(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_CHARGES_WAND, 0, 0);
        effect_spawn_at(EFFECT_MAGIKOOPA_CHARGES, BASE_PX(obj), obj);
        obj->state = magikoopa_cast_charge;
    }
}

void magikoopa_cast_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MAGIKOOPA_POINTS_WAND, 0, 0);
        obj->state = magikoopa_cast_release;
    }
}
