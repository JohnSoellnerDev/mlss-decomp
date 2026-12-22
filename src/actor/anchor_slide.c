/* Anchor-slide actors: dives to the owner, orbiting chains, the rotating duo and the spawn of
 * linked child chains. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/draw_node.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anchor_slide.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "structs.h"
#include "battle/battle_display.h"
#include "system/mt19937.h"
#include "globals.h"
#include "actor/actor_inline.h"

#define EFFECT_SLIDE_TRAIL 0x2276 /* effect_spawn_at type left behind every 5 frames of a dive */

extern u16 gChainNodeProgressA[];
extern u16 gChainNodeProgressB[];

/* State: once the current animation is over (pose flag 8), plays action 3, spawns effect 0x2266 at the
   obj's base and a 0x4144 child 0x20 above it, facing the same way. The child keeps the obj's flags,
   owner and group, moves (speed 0x400) to the obj's position raised by 0x80 pixels and then settles on
   its owner's data (settle_to_owner_data). Plays sound 0x10B; the obj goes on to pose_action0_then_idle. */
void spawn_child_at_base(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x2266, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        /* the last argument but one: the pose's mirror bit (bit 6 of unk11) */
        child = obj_spawn(obj->part, 0x4144, obj->baseX / 0x100, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0x20, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags78.bits.shadow = 3;
        pass_hit_flags(child, obj);
        child->handler68 = on_arrive;
        child->attack = obj->attack;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handlers[0] = notify_effect_unlink_finish;
        child->handlers[2] = lookup_then_notify;
        /* move to the obj's position, 0x80 pixels higher */
        child->targetX = obj->posX;
        child->targetY = obj->posY;
        child->targetZ = obj->posZ + 0x8000;
        child->flags.bits.absTarget = 1;
        child->motionSpeed = 0x400;
        child->motionStart = 0;
        start_motion(child);
        child->drawGroup = obj->drawGroup;
        child->state = settle_to_owner_data;
        set_slot_value(0x10B, -1);
        obj->state = pose_action0_then_idle;
    }
}

/* Counts the timer down; when it runs out, takes the owner's part position as the target, starts
   the dive motion (speed 0x280) with the trail flag set, and moves on to finish_when_index_zero. */
void timer_then_target_from_owner(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        struct ActorPart *ownerPart;

        sprite_set_action(obj, 1, 0, 0);
        obj->targetX = (ownerPart = obj->owner->part)->homeX;
        obj->targetY = ownerPart->homeY;
        obj->targetZ = ownerPart->homeZ;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x280;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = finish_when_index_zero;
    }
}

/* Plays action 2 and sets up a jump from the obj's base (dx, dy, dh) to its part's target for
   slide_step: one step per 4 pixels of ground distance, and a height arc factor that peaks 0x30
   pixels above the start halfway through (at least 2 in size). */
void prepare_slide_timing(struct Actor *obj)
{
    s32 distX;
    s32 distY;
    s32 dist;
    s32 steps;
    s32 halfSteps;
    s32 arcFactor;

    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->u.dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseZ / 0x100;
    distX = obj->targetX - (obj->u.dx << 8);
    distY = obj->targetY - (obj->dy << 8);
    dist = SQRT(distX * distX + distY * distY);
    if (dist < 0)
    {
        dist += 0x3FF;
    }
    steps = dist >> 10; /* 4 px (0x400 in 1/256 px) per step */
    halfSteps = steps / 2;
    arcFactor = 0x3000 / (halfSteps * halfSteps);
    if (arcFactor == 1)
    {
        arcFactor = 2;
    }
    obj->work.arc.curve = -arcFactor;
    obj->work.arc.frames = steps;
    obj->work.arc.dx = distX;
    obj->work.arc.dy = distY;
    obj->timer = 0;
    obj->state = slide_step;
}

/* State set by prepare_slide_timing: spins the pose and moves the obj one step along a jump arc
   from its start (dx, dy, dh) to its part's target, peaking 0x30 pixels above the start. After the
   last step: plays sound 0xCC, spawns effect 0x226E at the part's target, makes the part's object
   react to the hit (contact action 0x13, or 0x12 when its owner's part has id == -1) and play
   action 1, then moves the obj off screen and waits 30 frames (wait_counter_then_finish). */
void slide_step(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *hitObj;
    struct Actor *hitOwner;
    s32 fromMid;
    s32 arc;
    s32 base;

    obj->sprite->rotation += 0x400;
    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    fromMid = obj->timer - obj->work.arc.frames / 2;
    arc = fromMid * fromMid * obj->work.arc.curve;
    base = obj->dh << 8;
    base += 0x3000;
    obj->posZ = arc + base;
    obj->timer++;
    if (obj->timer > obj->work.arc.frames)
    {
        set_slot_value(0xCC, -1);
        part = obj->part;
        effect_spawn_at(0x226E, part->homeX / 0x100, part->homeY / 0x100, part->homeZ / 0x100, obj);
        /* the object the part embeds at +8 */
        hitObj = &obj->part->body;
        hitOwner = hitObj->owner;
        resolve_contact_action(hitOwner, hitObj, hitObj->posX / 0x100, hitObj->posZ / 0x100,
                               hitOwner->part->id != PART_ID_MARIO ? 0x13 : 0x12);
        sprite_set_action(hitObj, 1, 0, 0);
        obj->targetX = 30; /* frames for wait_counter_then_finish */
        obj->state = wait_counter_then_finish;
        obj->posX = 300 << 8; /* off screen */
    }
}

/* Counts the actor's timer down while its pose is ready (pose flag 8). When it runs out, the actor
   goes to action 4, sets its target to its own position lifted 0x80 px, starts the settle motion
   (flags79 bit 5, speed 0x400) and waits for its index to reach zero (notify_when_index_zero). */
void wait_timer_then_settle(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 4, 0, 0);
            obj->targetX = obj->posX;
            obj->targetY = obj->posY;
            obj->targetZ = obj->posZ + 0x8000;
            obj->flags.bits.absTarget = 1;
            obj->motionSpeed = 0x400;
            obj->motionStart = 0;
            start_motion(obj);
            set_slot_value(0xD3, -1);
            obj->state = notify_when_index_zero;
        }
    }
}

/* Plays action 5 and sets up a dive from the obj's base (dx, dy, dh) down to its owner's part target:
   one step per 3 pixels of ground distance, with a height arc factor that brings the height from dh to 0
   over those steps (at least 2). Keeps vars[0] in targetH until the dive ends, clears flags77 bits 5-6,
   puts the obj back on the default list (handler60 = lookup_then_slide) and goes on to
   slide_step_with_pose, with targetX as its 5-frame trail-effect countdown. */
void start_slide_to_owner(struct Actor *obj)
{
    struct ActorPart *part;
    s32 distX;
    s32 distY;
    s32 steps;
    s32 arcFactor;

    sprite_set_action(obj, 5, 0, 0);
    obj->targetZ = obj->work.vars[0];
    obj->u.dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->dh = obj->baseZ / 0x100;
    part = obj->owner->part;
    distX = part->homeX - (obj->u.dx << 8);
    distY = part->homeY - (obj->dy << 8);
    steps = SQRT(distX * distX + distY * distY) / 0x300;
    arcFactor = (obj->dh << 8) / (steps * steps);
    if (arcFactor == 1)
    {
        arcFactor = 2;
    }
    obj->work.arc.curve = arcFactor;
    obj->work.arc.frames = steps;
    obj->work.arc.dx = distX;
    obj->work.arc.dy = distY;
    obj->timer = 0;
    obj->flags77.bits.hitOnce = 0;
    obj->flags77.bits.skipHurt = 0;
    obj_list_push_default(obj);
    obj->handlers[2] = lookup_then_slide;
    obj->state = slide_step_with_pose;
    obj->targetX = 5;
}

/* One step of the dive start_slide_to_owner set up: leaves a trail effect every 5 frames, turns the
 * pose by up to a quarter turn, moves X and Y linearly and the height along a parabola down to 0.
 * After the last step it restores vars[0] from targetH and goes on to hover_bob_step at angle
 * 0xC000. */
void slide_step_with_pose(struct Actor *obj)
{
    s32 stepsLeft;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->targetX = 5;
    }
    obj->sprite->rotation = (-(obj->timer << 14)) / obj->work.arc.frames;
    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    stepsLeft = obj->timer - obj->work.arc.frames;
    obj->posZ = (stepsLeft * stepsLeft) * obj->work.arc.curve;
    obj->timer++;
    if (obj->timer > obj->work.arc.frames)
    {
        obj->timer = 0xC000;
        obj->work.arc.frames = 0;
        obj->work.vars[0] = obj->targetZ;
        obj->state = hover_bob_step;
    }
}

static inline void set_hover_phase(struct Actor *obj, const u16 *phase)
{
    obj->timer = *phase;
    obj->sprite->rotation = *phase;
}

/* Orbit the parent until the angle wraps into the first quadrant. */
void hover_bob_step(struct Actor *obj)
{
    struct ActorPart *part;
    s32 tgtX;
    s32 tgtY;
    s32 tgtH;
    s32 none;
    s32 reset;
    u16 phase[1];
    u16 now;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(0x2276, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->targetX = 5;
    }
    phase[0] = obj->timer - 0x180;
    reset = 0;
    none = -1;
    set_hover_phase(obj, phase);
    part = obj->owner->part;
    tgtX = part->homeX;
    tgtY = part->homeY;
    tgtH = part->homeZ + 0x4800;
    obj->posY = tgtY;
    obj->posX = tgtX + (gCosineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 144;
    obj->posZ = tgtH + (gSineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 72;
    now = obj->timer;
    if (now > 0x8000)
    {
        obj->work.vars[1] = 1;
    }
    if (now <= 0x3FFF && obj->work.vars[1] != 0)
    {
        if (obj->owner->mode.bits.side != SIDE_HERO)
        {
            set_slot_value(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->sprite->rotation = reset;
        }
        else
        {
            obj->work.vars[1] = reset;
            if (--obj->work.vars[0] > 0)
            {
                set_slot_value(0x10E, none);
                return;
            }
            set_slot_value(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->sprite->rotation = reset;
        }
        obj->state = wait_for_index;
    }
}

/* State: spins the pose (angle pose->unkC += 0x800 a frame) until index drops to 0, then plays
   action 1 at a half turn (0x8000), moves (speed 0x500) to 0x20 px above its part's target, plays
   sound 0x8B and goes on to link_owner_then_wait. */
void settle_to_data_target(struct Actor *obj)
{
    struct ActorPart *part;
    s32 index;

    obj->timer += 0x800;
    obj->sprite->rotation = obj->timer;
    index = obj->motionLeft;
    if (index == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->sprite->rotation = 0x8000;
        obj->targetX = (part = obj->part)->homeX;
        obj->targetY = part->homeY;
        obj->targetZ = part->homeZ + 0x2000;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x500;
        obj->motionStart = index;
        start_motion(obj);
        set_slot_value(0x8B, -1);
        obj->state = link_owner_then_wait;
    }
}

/* Moves obj's chain of sprite nodes (the list at +0x0C) along the line from its target to
   (dx, dy, dh + 8) px. Node i sits at gChainNodeProgressA[i] / 256 of the way and advances 12/256 a
   frame; past the end its progress goes back to 0 and obj->timer is set to 1. Nodes with no
   progress are parked off screen (0x100 px). */
void step_child_chain(struct Actor *obj)
{
    struct SpriteNode *node = (struct SpriteNode *)&obj->nodes;
    s32 dX = (obj->u.dx << 8) - obj->targetX;
    s32 dY = (obj->dy << 8) - obj->targetY;
    s32 dH = ((obj->dh + 8) << 8) - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        if (gChainNodeProgressA[i] != 0)
        {
            s32 progress;

            node->x = obj->targetX + (gChainNodeProgressA[i] * dX) / unit;
            node->y = obj->targetY + (gChainNodeProgressA[i] * dY) / unit;
            node->z = obj->targetZ + (gChainNodeProgressA[i] * dH) / unit;
            progress = gChainNodeProgressA[i] + 0xC;
            gChainNodeProgressA[i] = progress;
            if ((u16)progress > 0xFF)
            {
                gChainNodeProgressA[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            node->x = 0x10000;
            node->y = 0x10000;
            node->z = 0x10000;
        }
        node = node->next;
        i++;
    }
}

/* Like step_child_chain, with the second progress table: moves obj's chain of sprite nodes (the
   list at +0x0C) along the line from its target to (dx, dy, dh + 8) px. Node i sits at
   gChainNodeProgressB[i] / 256 of the way and advances 12/256 a frame; past the end its progress goes
   back to 0 and obj->timer is set to 1. Nodes with no progress are parked off screen (0x100 px). */
void step_child_chain_b(struct Actor *obj)
{
    struct SpriteNode *node = (struct SpriteNode *)&obj->nodes;
    s32 dX = (obj->u.dx << 8) - obj->targetX;
    s32 dY = (obj->dy << 8) - obj->targetY;
    s32 dH = ((obj->dh + 8) << 8) - obj->targetZ;
    s32 unit = 0x100;
    s32 i = 0;

    while (node != NULL)
    {
        if (gChainNodeProgressB[i] != 0)
        {
            s32 progress;

            node->x = obj->targetX + (gChainNodeProgressB[i] * dX) / unit;
            node->y = obj->targetY + (gChainNodeProgressB[i] * dY) / unit;
            node->z = obj->targetZ + (gChainNodeProgressB[i] * dH) / unit;
            progress = gChainNodeProgressB[i] + 0xC;
            gChainNodeProgressB[i] = progress;
            if ((u16)progress > 0xFF)
            {
                gChainNodeProgressB[i] = 0;
                obj->timer = 1;
            }
        }
        else
        {
            node->x = 0x10000;
            node->y = 0x10000;
            node->z = 0x10000;
        }
        node = node->next;
        i++;
    }
}

void spawn_orbit_chain(struct Actor *obj)
{
    struct Actor *a;
    struct Actor *b;
    struct Actor *c;
    struct Actor *d;
    struct Actor *e;
    struct Actor *f;
    struct SpriteNode **link;
    struct SpriteNode *node;
    s32 i;
    s32 j;
    s32 *cScale;
    s32 *cParamA0;
    s32 *cParamA4;
    s32 *cCount;

    struct ModeLowBits
    {
        u8 b0 : 1;
        u8 mode : 2;
        u8 rest : 5;
    }; /* Actor.mode bits 1-2 */

    if (!obj->sprite->flags.bits.animDone)
        return;

    sprite_set_action(obj, 3, 0, 0);
    obj->state = rotate_duo_step;
    effect_spawn_at(0x22D4, obj->part->homeX / 0x100, obj->part->homeY / 0x100, obj->part->homeZ / 0x100,
                    obj);

    a = obj_spawn(obj->part, 0x414D, obj->posX / 0x100 - 8, obj->posY / 0x100, obj->posZ / 0x100 + 0x24,
                  obj->sprite->oam.bits.flipX, 1);
    obj->child = a;
    a->drawGroup = obj->drawGroup;
    a->flags.bits.noShadow = 1;
    a->state = NULL;

    b = obj_spawn(obj->part, 0x414D, obj->posX / 0x100 - 0x1C, obj->posY / 0x100, obj->posZ / 0x100 + 0x28,
                  obj->sprite->oam.bits.flipX, 1);
    a->child = b;
    b->drawGroup = obj->drawGroup;
    b->flags.bits.noShadow = 1;
    b->state = NULL;

    c = obj_spawn(obj->part, 0x414B, obj->posX / 0x100 - 8, obj->posY / 0x100, obj->posZ / 0x100 + 0x24,
                  obj->sprite->oam.bits.flipX, 1);
    b->child = c;
    c->flags78.bits.shadow = 1;
    c->work.ring.angle = 0;
    c->targetX = c->baseX;
    c->targetY = c->baseY;
    c->targetZ = c->baseZ;
    c->u.dx = 0;
    c->dy = 0;
    c->dh = 0;
    c->drawGroup = obj->drawGroup;
    c->mode.bits.side = SIDE_OUT;
    c->owner = obj->owner;
    link = &c->nodes;
    c->node = sprite_node_take();
    c->node->sprite = c->sprite;
    c->node->chain = link;
    for (i = 0; i < 11; i++)
    {
        node = sprite_node_alloc(c->posX, c->posY, c->posZ);
        *link = node;
        link = &node->next;
        gChainNodeProgressA[i] = 0;
    }
    node->next = NULL;
    c->state = NULL;
    c->timer = 0;

    d = obj_spawn(obj->part, 0x414B, obj->posX / 0x100 - 0x1C, obj->posY / 0x100 - 8,
                  obj->posZ / 0x100 + 0x24, obj->sprite->oam.bits.flipX, 1);
    c->child = d;
    d->flags78.bits.shadow = 1;
    d->work.ring.angle = 0;
    d->targetX = d->baseX;
    d->targetY = d->baseY;
    d->targetZ = d->baseZ;
    d->u.dx = 0;
    d->dy = 0;
    d->dh = 0;
    d->drawGroup = obj->drawGroup;
    d->mode.bits.side = SIDE_OUT;
    d->owner = obj->owner;
    link = &d->nodes;
    d->node = sprite_node_take();
    d->node->sprite = d->sprite;
    d->node->chain = link;
    cScale = &c->work.ring.angle;
    cParamA0 = &c->work.ring.radius;
    cParamA4 = &c->work.ring.centerX;
    cCount = &c->work.ring.centerY;
    for (j = 0; j < 11; j++)
    {
        node = sprite_node_alloc(d->posX, d->posY, d->posZ);
        *link = node;
        link = &node->next;
        gChainNodeProgressB[j] = 0;
    }
    node->next = NULL;
    d->state = NULL;
    d->timer = 0;
    obj->timer = 0;

    e = obj_spawn(obj->part, 0x414C, 0x100, 0x100, 0x100, obj->sprite->oam.bits.flipX, 1);
    d->child = e;
    e->flags78.bits.shadow = 1;
    e->drawGroup = obj->drawGroup;
    e->owner = obj->owner;
    e->flags77.bits.hitOnce = 0;
    e->flags77.bits.skipHurt = 0;
    e->handler68 = on_arrive;
    e->attack = obj->attack;

    f = obj_spawn(obj->part, 0x414C, 0x100, 0x100, 0x100, obj->sprite->oam.bits.flipX, 1);
    e->child = f;
    f->flags78.bits.shadow = 1;
    f->drawGroup = obj->drawGroup;
    f->owner = obj->owner;
    f->flags77.bits.hitOnce = 0;
    f->flags77.bits.skipHurt = 0;
    f->handler68 = on_arrive;
    f->attack = obj->attack;

    switch (obj->work.vars[0])
    {
    case 0:
        d->work.ring.angle = 0x4000;
        *cScale = 0xB600;
        d->work.ring.radius = 0x7C;
        *cParamA0 = 0x7C;
        d->work.ring.centerX = 0x84;
        *cParamA4 = 0xA0;
        d->work.ring.centerY = 0xCC;
        *cCount = 0x1E;
        break;
    case 1:
        d->work.ring.angle = 0x5000;
        *cScale = 0x8E00;
        d->work.ring.radius = 0x3C;
        *cParamA0 = 0x3C;
        d->work.ring.centerX = 0x61;
        *cParamA4 = 0x61;
        d->work.ring.centerY = 0x81;
        *cCount = 0x81;
        break;
    case 2:
        d->work.ring.angle = 0x6E00;
        *cScale = 0x6E00;
        d->work.ring.radius = 0x3C;
        *cParamA0 = 0x3C;
        d->work.ring.centerX = 0x61;
        *cParamA4 = 0x61;
        d->work.ring.centerY = 0x81;
        *cCount = 0x81;
        break;
    default:
        d->work.ring.angle = 0x6E00;
        *cScale = 0x6E00;
        d->work.ring.radius = 0x3C;
        *cParamA0 = 0x3C;
        d->work.ring.centerX = 0x61;
        *cParamA4 = 0x61;
        d->work.ring.centerY = 0x81;
        *cCount = 0x81;
        break;
    }
    obj->targetX = 0x1E;
    set_slot_value(0x5E, -1);
}

/* One step of the rotating duo: two arms (obj->child->child->child and its child) orbit on the sine and
   cosine of their scale, their markers follow them, and the arms grow or shrink with the
   duo's mode (obj->scale). When the arms reach the end of their travel the duo releases its
   children and waits for its counters; the default mode counts down and starts the next cycle. */
void rotate_duo_step(struct Actor *obj)
{
    struct Actor *armA = obj->child->child->child;
    struct Actor *armB = armA->child;
    struct Actor *markA = armB->child;
    struct Actor *markB = markA->child;
    struct Actor *first;
    struct Actor *second;
    s32 i;

    armA->u.dx = armA->work.ring.centerX +
                 gCosineTable[(armA->work.ring.angle / 0x100) & 0xFF] / 64 * armA->work.ring.radius / 256;
    armA->dy = armA->work.ring.centerY -
               gSineTable[(armA->work.ring.angle / 0x100) & 0xFF] / 64 * armA->work.ring.radius / 256;
    armB->u.dx = armB->work.ring.centerX +
                 gCosineTable[(armB->work.ring.angle / 0x100) & 0xFF] / 64 * armB->work.ring.radius / 256;
    armB->dy = armB->work.ring.centerY -
               gSineTable[(armB->work.ring.angle / 0x100) & 0xFF] / 64 * armB->work.ring.radius / 256;
    if (armB->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work.vars[0])
            {
            case 0:
                armB->work.ring.angle += 0x100;
                break;
            case 1:
                armB->work.ring.angle += 0x180;
                break;
            case 2:
                armB->work.ring.angle -= 0x100;
                break;
            case 3:
                armB->work.ring.angle -= 0x100;
                break;
            }
        }
        markB->posX = armB->u.dx << 8;
        markB->posY = armB->dy << 8;
        markB->posZ = armB->dh << 8;
    }
    if (armA->timer != 0)
    {
        if (obj->targetX <= 0)
        {
            switch (obj->work.vars[0])
            {
            case 0:
                armA->work.ring.angle -= 0x100;
                break;
            case 1:
                armA->work.ring.angle -= 0x180;
                break;
            case 2:
                armA->work.ring.angle += 0x100;
                break;
            case 3:
                armA->work.ring.angle += 0x100;
                break;
            }
        }
        markA->posX = armA->u.dx << 8;
        markA->posY = armA->dy << 8;
        markA->posZ = armA->dh << 8;
        if (obj->targetX > 0)
        {
            if (--obj->targetX == 8)
            {
                sprite_set_action(armA, 1, 0, 0);
                sprite_set_action(armB, 1, 0, 0);
            }
            if (obj->targetX <= 0)
            {
                obj_list_push_default(markA);
                obj_list_push_default(markB);
                sprite_set_action(armA, 0, 0, 0);
                sprite_set_action(armB, 0, 0, 0);
            }
        }
    }
    obj->timer++;
    if ((obj->timer & 1) == 0)
    {
        for (i = 0; gChainNodeProgressA[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gChainNodeProgressA[i] = 1;
        for (i = 0; gChainNodeProgressB[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gChainNodeProgressB[i] = 1;
    }
    step_child_chain(armA);
    step_child_chain_b(armB);
    first = obj->child;
    second = first->child;
    switch (obj->work.vars[0])
    {
    case 0:
        if (armB->work.ring.angle > 0x6C00)
        {
            obj_release(first);
            obj_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = chain_then_wait_counters;
        }
        break;
    case 1:
        if (armB->work.ring.angle > 0x8E00)
        {
            obj_release(first);
            obj_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = chain_then_wait_counters;
        }
        break;
    case 2:
        if (armB->work.ring.angle < 0x5000)
        {
            obj_release(first);
            obj_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = chain_then_wait_counters;
        }
        break;
    case 3:
        if (armB->work.ring.angle < 0x5000)
        {
            obj->work.vars[0] = 4;
            obj->u.dx = 0x3C;
        }
        break;
    default:
        if (--obj->u.dx <= 0)
        {
            sprite_set_action(armA, 0, 0, 0);
            sprite_set_action(armB, 0, 0, 0);
            armB->work.ring.angle = 0x5A00;
            armA->work.ring.angle = 0x8400;
            armB->work.ring.radius = 0x3C;
            armA->work.ring.radius = 0x3C;
            armB->work.ring.centerX = 0x61;
            armA->work.ring.centerX = 0x61;
            armB->work.ring.centerY = 0x81;
            armA->work.ring.centerY = 0x81;
            obj->work.vars[0] = 1;
        }
        else if (obj->u.dx == 8)
        {
            sprite_set_action(armA, 1, 0, 0);
            sprite_set_action(armB, 1, 0, 0);
        }
        break;
    }
}

/*
 * State: once the pose has finished (flag 8), switch to action 5, spawn
 * effect 0x22E8 at the part's target and build a linked chain of obj->scale
 * orbiting children (type 0x414E) 10 pixels above the base, each one's
 * phase spread evenly around the circle; then count 0x30 frames.
 */
void spawn_child_chain(struct Actor *obj)
{
    struct Actor *link;
    struct Actor *next;
    s32 *chainLen;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        set_slot_value(0x116, -1);
        set_slot_value(0xD5, -1);
        effect_spawn_at(0x22E8, obj->part->homeX / 0x100, obj->part->homeY / 0x100, obj->part->homeZ / 0x100,
                        obj);
        chainLen = &obj->work.vars[0];

        /* first link: hangs off obj */
        link = obj_spawn(obj->part, 0x414E, obj->baseX / 0x100, obj->baseY / 0x100 - 0xA, obj->baseZ / 0x100,
                         obj->sprite->oam.bits.flipX, 1);
        obj->child = link;
        link->flags78.bits.shadow = 1;
        link->drawGroup = obj->drawGroup;
        link->owner = obj->owner;
        link->flags77.bits.hitOnce = 0;
        link->flags77.bits.skipHurt = 0;
        link->handler68 = on_arrive;
        link->attack = obj->attack;
        link->work.vars[0] = 0;
        link->work.vars[2] = 0;
        obj_list_push_default(link);
        link->state = orbit_step_action1;
        link->handlers[2] = lookup_then_finish;
        link->targetX = obj->baseX;
        link->targetY = obj->baseY - 0xA00;

        /* the rest: each hangs off the previous link */
        for (i = 1; i < *chainLen; i++)
        {
            next = obj_spawn(obj->part, 0x414E, obj->baseX / 0x100, obj->baseY / 0x100 - 0xA,
                             obj->baseZ / 0x100, obj->sprite->oam.bits.flipX, 1);
            link->child = next;
            link = next;
            link->flags78.bits.shadow = 1; /* kind = 1 */
            link->drawGroup = obj->drawGroup;
            link->owner = obj->owner;
            link->flags77.bits.hitOnce = 0;
            link->flags77.bits.skipHurt = 0;
            link->handler68 = on_arrive;
            link->attack = obj->attack;
            link->work.vars[0] = i;
            link->work.vars[2] = ((i << 8) / *chainLen) << 8;
            obj_list_push_default(link);
            link->state = orbit_step_action1;
            link->handlers[2] = lookup_then_finish;
            link->targetX = obj->baseX;
            link->targetY = obj->baseY - 0xA00;
        }
        link->child = NULL;
        obj->work.vars[1] = 0;
        obj->work.vars[3] = 0x30;
        obj->state = count_frames_then_timer;
    }
}

/* Waits until neither hero is on its side (SIDE_HERO) any more.
 * While either one is still in it the timer counts down; once both are free the timer is
 * zeroed, so the object moves on. When it runs out, it counts down its 60-frame wait in
 * timer_down_then_step. */
void wait_scene_objects_then_timer(struct Actor *obj)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];

    if (heroA->body.mode.bits.side != SIDE_HERO && heroB->body.mode.bits.side != SIDE_HERO)
        obj->timer = 0;
    if (--obj->timer <= 0)
    {
        obj->work.vars[3] = 0;
        obj->timer = 0x3C;
        obj->state = timer_down_then_step;
    }
}

/*
 * State of an orbiting chain link (spawn_child_chain): circles its centre (targetX/targetY) on a
 * flattened ellipse, part->radiusB0 wide and a third of that high. vars[2] is the angle in 1/256
 * steps of a 256-step turn; it goes on by one step a frame while part->countA8 is set, else by
 * 0xE0. Once the pose has finished (flag 8) it takes action 1 and orbit_step_action2 takes over.
 */
void orbit_step_action1(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    s32 radius = part->body.work.vars[3];
    s32 *centerX = &obj->targetX;
    s16 *table = gCosineTable;
    s32 *angle = &obj->work.vars[2];
    s32 *centerY;
    s32 step;
    s32 value;
    s32 nextAngle;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posX = *centerX + (value >> 6) * radius;
    centerY = &obj->targetY;
    table = gSineTable;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posY = *centerY - (value >> 6) * (radius / 3);
    if (part->body.work.vars[1] != 0)
    {
        nextAngle = *angle + 0x100;
    }
    else
    {
        nextAngle = *angle + 0xE0;
    }
    *angle = nextAngle;
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->state = orbit_step_action2;
    }
}

/*
 * State of an orbiting chain link after orbit_step_action1: keeps circling its centre
 * (targetX/targetY) on the same flattened ellipse, part->radiusB0 wide and a third of that high,
 * the angle (vars[2]) going on by 0x100 a frame while part->countA8 is set, else by 0xE0. Once
 * the part's radius is down to 0 it takes action 2 and orbit_step_finish takes over.
 */
void orbit_step_action2(struct Actor *obj)
{
    struct ActorPart *part = obj->part;
    s32 radius = part->body.work.vars[3];
    s32 *centerX = &obj->targetX;
    s16 *table = gCosineTable;
    s32 *angle = &obj->work.vars[2];
    s32 *centerY;
    s32 step;
    s32 value;
    s32 nextAngle;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posX = *centerX + (value >> 6) * radius;
    centerY = &obj->targetY;
    table = gSineTable;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posY = *centerY - (value >> 6) * (radius / 3);
    if (part->body.work.vars[1] != 0)
    {
        nextAngle = *angle + 0x100;
    }
    else
    {
        nextAngle = *angle + 0xE0;
    }
    *angle = nextAngle;
    if (obj->part->body.work.vars[3] == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = orbit_step_finish;
    }
}

/*
 * Last state of an orbiting chain link (after orbit_step_action2, action 2): circles its centre
 * (targetX/targetY) on a fixed ellipse 0x90 wide and 0x30 high, the angle (vars[2]) going on by
 * 0x100 a frame while part->countA8 is set, else by 0xE0. Once the pose has finished (flag 8) the
 * link is released.
 */
void orbit_step_finish(struct Actor *obj)
{
    s32 *centerX = &obj->targetX;
    s16 *table = gCosineTable;
    s32 *angle = &obj->work.vars[2];
    s32 *centerY;
    s32 step;
    s32 value;
    s32 radiusX;
    s32 radiusY;
    s32 nextAngle;
    radiusX = 0x90;
    radiusY = 0x30;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posX = *centerX + (value >> 6) * radiusX;
    centerY = &obj->targetY;
    table = gSineTable;
    step = *angle;
    if (step < 0)
    {
        step += 0xFF;
    }
    step >>= 8;
    value = table[step & 0xFF];
    if (value < 0)
    {
        value += 0x3F;
    }
    obj->posY = *centerY - (value >> 6) * radiusY;
    if (obj->part->body.work.vars[1] != 0)
    {
        nextAngle = *angle + 0x100;
    }
    else
    {
        nextAngle = *angle + 0xE0;
    }
    *angle = nextAngle;
    if (obj->sprite->flags.bits.animDone)
    {
        obj_release(obj);
    }
}

/* Per-frame handler of an orbit link: looks up its slot. When lookup_slot returns 0 (the link
 * has reached its slot), spawns effect 0x22F0 at its base, releases the object and returns 0.
 * Otherwise the lookup result (1 or -1) is returned unchanged. */
s32 lookup_then_finish(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = lookup_slot(obj, partner, kind);
    if (found == 0)
    {
        effect_spawn_at(0x22F0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj_release(obj);
        return 0;
    }
    return found;
}

/* Counts the object's timer down one frame. When it runs out, the object moves on to action6_effect_event. */
void timer_down_then_step(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = action6_effect_event;
    }
}

/* Counts frames in obj->count. After 0x71 frames it holds the count at 0x72, sets the timer to
 * 0x12C (0x72 + 0xBA) and moves on to wait_child_then_next. */
void count_frames_then_timer(struct Actor *obj)
{
    s32 n = obj->work.vars[3] + 1;
    obj->work.vars[3] = n;
    if (n > 0x71)
    {
        obj->work.vars[3] = 0x72;
        obj->timer = 0x72 + 0xBA;
        obj->state = wait_child_then_next;
    }
}

/* Steps both child chains (gChainNodeProgressA / gChainNodeProgressB hold each node's progress, 0 = idle);
 * once every progress counter in both chains has run out, the object moves to finish_child_chain. */
void chain_then_wait_counters(struct Actor *obj)
{
    struct Actor *chainB = obj->child->child;
    u8 activeCount;
    s32 i;

    step_child_chain(obj->child);
    step_child_chain_b(chainB);

    activeCount = 0;
    for (i = 0; i < 12; i++)
    {
        if (gChainNodeProgressA[i] != 0)
            activeCount++;
        if (gChainNodeProgressB[i] != 0)
            activeCount++;
    }
    if (activeCount == 0)
        obj->state = finish_child_chain;
}

/* For the first actor (index 0): records its link index in the pose, reports the
 * contact to its owner (0x13 when the owner has a part slot, else 0x12), snaps
 * the height to the part's target, plays action 1 and waits 30 frames before
 * moving to wait_timer_then_stop. */
void link_owner_then_wait(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    struct Actor *owner;

    if (index == 0)
    {
        obj->sprite->rotation = index;
        owner = obj->owner;
        resolve_contact_action(owner, obj, obj->posX / 0x100, obj->posZ / 0x100,
                               owner->part->id != PART_ID_MARIO ? 0x13 : 0x12);
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 0x1E;
        obj->state = wait_timer_then_stop;
    }
}

/* Looks the actor up with lookup_slot. If that returns 0, starts the slide to its part's target
 * (height 0xC000) and moves to the settle state; otherwise returns the lookup result unchanged. */
s32 lookup_then_slide(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 lookup = lookup_slot(obj, partner, kind);
    u32 result;
    if (lookup == 0)
    {
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = 0xC000;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x500;
        obj->motionStart = lookup;
        start_motion(obj);
        obj->timer = lookup;
        set_slot_value(0xA7, -1);
        obj->state = settle_to_data_target;
        result = 0;
    }
    else
    {
        result = lookup;
    }
    return result;
}

/* Once the object's index is 0, sets sound slot 0x10E (-1 keeps its volume) and moves to
 * start_slide_to_owner. */
void notify_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        set_slot_value(0x10E, -1);
        obj->state = start_slide_to_owner;
    }
}

/* Returns lookup_slot's result. When nothing is found (0), the object moves to prepare_slide_timing and
 * slot 0xAD is set to -1 to signal it. */
s32 lookup_then_notify(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = lookup_slot(obj, partner, kind);

    if (found == 0)
    {
        obj->state = prepare_slide_timing;
        set_slot_value(0xAD, -1);
        return 0;
    }
    return found;
}

// Finishes an unlinked effect: sets sound 0xAD's volume (-1: the current song), spawns effect 0x226E
// at the owner's part, drops the link to the owner, clears the state and releases the object.
s32 notify_effect_unlink_finish(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct ActorPart *part;
    set_slot_value(0xAD, -1);
    part = obj->owner->part;
    effect_spawn_at(0x226E, part->homeX / 0x100, part->homeY / 0x100, part->homeZ / 0x100, obj);
    partner_link_update(obj, obj->owner, 0xFF);
    obj->state = NULL;
    obj_release(obj);
    return 0;
}

/* Counts the wait down one frame (targetX holds the frames left); when it runs out, clears the state and
 * releases the object. */
void wait_counter_then_finish(struct Actor *obj)
{
    s32 framesLeft = obj->targetX - 1;
    obj->targetX = framesLeft;
    if (framesLeft <= 0)
    {
        obj->state = NULL;
        obj_release(obj);
    }
}

/* Releases the object once its index reaches 0; until then it does nothing. */
void finish_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj_release(obj);
    }
}

/* At index 0, takes the owner part's target position (height raised by 0x8000), sets flag b5 and speed
 * 0x300, starts the move and moves on to wait_index_then_timer. */
void settle_to_owner_data(struct Actor *obj)
{
    s32 index = obj->motionLeft;
    if (index == 0)
    {
        s32 *targetX = &obj->targetX;
        struct ActorPart *part = obj->owner->part;
        *targetX = part->homeX;
        obj->targetY = part->homeY;
        obj->targetZ = part->homeZ + 0x8000;
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = index;
        start_motion(obj);
        obj->state = wait_index_then_timer;
    }
}

/* Once the current pose's animation has finished (flags bit 3), resets the sprite to action 0 and
 * puts the object back in state 0 (idle). */
void pose_action0_then_idle(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* Sets the object's state to action4_effect_then_chain (plays sprite action 4 and effect 0x22DC on the
 * next step); returns 1. */
u32 step_goto_action4_chain(struct Actor *obj)
{
    obj->state = action4_effect_then_chain;
    return 1;
}

/* Picks a random scale (0-3) the first time through, then moves on to obj_place_part_then_step.
 * Always returns 1. */
u32 random_scale_then_next(struct Actor *obj)
{
    if (obj->work.vars[0] == 0)
    {
        obj->work.vars[0] = mt19937_next() & 3;
    }
    obj->state = obj_place_part_then_step;
    return 1;
}

/* Starts a chain: sets its link count (obj->scale, 5 when unset) and moves on to
 * action_by_owner_slot_then_wait. Returns 1. */
u32 init_counter_then_next(struct Actor *obj)
{
    if (obj->work.vars[0] == 0)
    {
        obj->work.vars[0] = 5;
    }
    obj->state = action_by_owner_slot_then_wait;
    return 1;
}

/* Step that moves the object on to action2_then_spawn_child. Returns 1 (step done). */
u32 step_goto_action2_spawn(struct Actor *obj)
{
    obj->state = action2_then_spawn_child;
    return 1;
}

/* Plays sprite action 6 and the effect 0x22E2 at the object's base position, stops song 0x116, then moves the
 * object on to stop_when_pose_active. */
void action6_effect_event(struct Actor *obj)
{
    sprite_set_action(obj, 6, 0, 0);
    effect_spawn_at(0x22E2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    sound_stop_song(0x116);
    obj->state = stop_when_pose_active;
}

/* Waits for the child object to finish. With no child left, stops song 0xD5 and moves on to action6_effect_event.
   Otherwise counts the timer down; when it runs out, sets slot state 1, then waits 0xB4 frames in timer_then_wait_child. */
void wait_child_then_next(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(0xD5);
        obj->state = action6_effect_event;
        return;
    }
    if (--obj->timer <= 0)
    {
        set_slot_state(1);
        obj->work.vars[1] = 1;
        obj->timer = 0xB4;
        obj->state = timer_then_wait_child;
    }
}

/* Sets action 4, plays effect 0x22DC at the part's target point (in whole
   pixels, hence the /0x100), then moves the actor on to spawn_child_chain. */
void action4_effect_then_chain(struct Actor *obj)
{
    sprite_set_action(obj, 4, 0, 0);
    effect_spawn_at(0x22DC, obj->part->homeX / 0x100, obj->part->homeY / 0x100, obj->part->homeZ / 0x100,
                    obj);
    obj->state = spawn_child_chain;
}

/* Releases the whole child chain of obj (four objects, each the child of the one before), stops the
   chain's song 0x5E and clears the object's state, which ends it. */
void finish_child_chain(struct Actor *obj)
{
    struct Actor *child1 = obj->child;
    struct Actor *child2 = child1->child;
    struct Actor *child3 = child2->child;
    obj_release(child3->child);
    obj_release(child3);
    obj_release(child2);
    obj_release(child1);
    sound_stop_song(0x5E);
    obj->state = NULL;
}

/* Plays sprite action 2 and effect 0x22C0 at the object's base position, then hands over to
 * spawn_orbit_chain. */
void obj_place_part_then_step(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    effect_spawn_at(0x22C0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = spawn_orbit_chain;
}

/* Counts obj->timer down one frame. When it runs out, obj's state is cleared (stop). */
void wait_timer_then_stop(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = NULL;
    }
}

/* Picks action 0xC when the owner's part has no slot (slot -1), else action 0xD, sets the
   timer to 4 and moves on to wait_timer_then_settle. */
void action_by_owner_slot_then_wait(struct Actor *obj)
{
    u16 *timer;
    if (obj->owner->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = wait_timer_then_settle;
    }
    else
    {
        sprite_set_action(obj, 0xD, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = wait_timer_then_settle;
    }
}

/* Waiting state for the index-0 object: once it is picked, it starts a 16-frame timer and moves on
 * to timer_then_target_from_owner. Other objects stay put. */
void wait_index_then_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x10;
        obj->state = timer_then_target_from_owner;
    }
}

/* Plays sprite action 2, then moves the object to spawn_child_at_base. */
void action2_then_spawn_child(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = spawn_child_at_base;
}

/* Once the object's pose has its active flag (bit 8) set, puts the object back to idle: action 0, then
 * state 0. */
void stop_when_pose_active(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* Counts the actor's timer down one frame; once it reaches zero, the actor moves to
 * wait_child_then_count (which counts frames once its child object is gone). */
void timer_then_wait_child(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = wait_child_then_count;
    }
}

// Waits for the child object to finish, counting frames in count. With no child left it moves on to
// action6_effect_event; after more than 0x8F counted frames it sets a 0x12C-frame timer and moves on.
void wait_child_then_count(struct Actor *obj)
{
    s32 frames;

    if (obj->child == NULL)
    {
        obj->state = action6_effect_event;
        return;
    }
    frames = obj->work.vars[3] + 1;
    obj->work.vars[3] = frames;
    if (frames > 0x8F)
    {
        obj->timer = 0x12C;
        obj->state = wait_scene_objects_then_timer;
    }
}
