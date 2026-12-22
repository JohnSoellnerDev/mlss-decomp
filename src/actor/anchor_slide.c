/* Four attacks of Fawful: an energy ball that drops on a hero's head, a dive that circles the hero, two beams
 * that sweep over the ground, and a ring of energy balls that grows around him. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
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
#include "battle/battle_display.h"
#include "system/mt19937.h"
#include "globals.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"

#define EFFECT_SLIDE_TRAIL 0x2276 /* effect_spawn_at type left behind every 5 frames of a dive */

extern u16 gFawfulBeamLinks1[];
extern u16 gFawfulBeamLinks2[];

void fawful_ball_shoot(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x2266, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x4144, obj->baseX / 0x100, obj->baseY / 0x100,
                            obj->baseZ / 0x100 + 0x20, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 3);
        SEND_SHOT(child, obj);
        child->handlers[0] = fawful_ball_touch;
        child->handlers[2] = fawful_ball_hit_by_hammer;
        MOVE_TO(child, obj->posX, obj->posY, obj->posZ + 0x8000, 0x400);
        child->drawGroup = obj->drawGroup;
        child->state = fawful_ball_rise;
        play_sound(0x10B, -1);
        obj->state = fawful_ball_end;
    }
}

void fawful_ball_drop(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x280);
        obj->state = fawful_ball_missed;
    }
}

void fawful_ball_thrown_back(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    ARC_FROM_BASE(obj);
    START_ARC(obj, 0x3000, 0x400);
    obj->timer = 0;
    obj->state = fawful_ball_fly_back;
}

void fawful_ball_fly_back(struct Actor *obj)
{
    struct Actor *hitObj;
    struct Actor *hitOwner;
    s32 arc;

    obj->sprite->rotation += 0x400;
    FLY_ARC(obj, 0x3000);
    if (obj->timer > obj->work.arc.frames)
    {
        play_sound(0xCC, -1);
        effect_spawn_at(0x226E, HOME_PX(obj->part), obj);
        hitObj = &obj->part->body;
        hitOwner = hitObj->target;
        bro_attack_hit(hitOwner, hitObj, hitObj->posX / 0x100, hitObj->posZ / 0x100,
                       HIT_BY(hitOwner) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(hitObj, 1, 0, 0);
        obj->targetX = 30;
        obj->state = fawful_ball_vanish;
        obj->posX = 0x12C00; /* off screen */
    }
}

void fawful_dive_take_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->posX, obj->posY, obj->posZ + 0x8000, 0x400);
        play_sound(0xD3, -1);
        obj->state = fawful_dive_in_air;
    }
}

void fawful_dive_start(struct Actor *obj)
{
    struct ActorPart *part;
    s32 distX;
    s32 distY;
    s32 steps;
    s32 arcFactor;

    sprite_set_action(obj, 5, 0, 0);
    obj->targetZ = obj->work.rounds.left;
    ARC_FROM_BASE(obj);
    part = obj->target->part;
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
    obj->touchFlags.bits.hitOnce = 0;
    obj->touchFlags.bits.skipHurt = 0;
    contact_list_add_enemy(obj);
    obj->handlers[2] = fawful_dive_hit_by_hammer;
    obj->state = fawful_dive_down;
    obj->targetX = 5;
}

/* The lower half of an arc, from above Fawful to the hero's feet. */
void fawful_dive_down(struct Actor *obj)
{
    s32 stepsLeft;

    if (--obj->targetX <= 0)
    {
        effect_spawn_at(EFFECT_SLIDE_TRAIL, BASE_PX(obj), obj);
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
        obj->work.rounds.left = obj->targetZ;
        obj->state = fawful_dive_circle;
    }
}

static inline void set_hover_phase(struct Actor *obj, const u16 *phase)
{
    obj->timer = *phase;
    obj->sprite->rotation = *phase;
}

/* Rounds on an ellipse, 144 pixels wide, that touches the ground where the hero stands. */
void fawful_dive_circle(struct Actor *obj)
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
        effect_spawn_at(EFFECT_SLIDE_TRAIL, BASE_PX(obj), obj);
        obj->targetX = 5;
    }
    phase[0] = obj->timer - 0x180;
    reset = 0;
    none = -1;
    set_hover_phase(obj, phase);
    part = obj->target->part;
    tgtX = part->homeX;
    tgtY = part->homeY;
    tgtH = part->homeZ + 0x4800;
    obj->posY = tgtY;
    obj->posX = tgtX + (gCosineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 144;
    obj->posZ = tgtH + (gSineTable[(obj->timer / 0x100) & 0xFF] / 0x40) * 72;
    now = obj->timer;
    if (now > 0x8000)
    {
        obj->work.rounds.halfway = 1;
    }
    if (now <= 0x3FFF && obj->work.rounds.halfway != 0)
    {
        if (obj->target->mode.bits.side != SIDE_HERO)
        {
            play_sound(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->sprite->rotation = reset;
        }
        else
        {
            obj->work.rounds.halfway = reset;
            if (--obj->work.rounds.left > 0)
            {
                play_sound(0x10E, none);
                return;
            }
            play_sound(0xD3, none);
            sprite_set_action(obj, 4, 0, 0);
            obj->sprite->rotation = reset;
        }
        obj->state = enemy_go_home_when_there;
    }
}

void fawful_dive_knocked_up(struct Actor *obj)
{
    obj->timer += 0x800;
    obj->sprite->rotation = obj->timer;
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->sprite->rotation = 0x8000;
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ + 0x2000, 0x500);
        play_sound(0x8B, -1);
        obj->state = fawful_dive_crash;
    }
}

/* Every link runs from the headgear to the ground; links[] is how far each has come, 0: it waits. */
#define BEAM_FLOW(obj, links)                                    \
    {                                                            \
        struct SpriteNode *node = ACTOR_NODE(obj);               \
        s32 dX = (obj->u.dx << 8) - obj->targetX;                \
        s32 dY = (obj->dy << 8) - obj->targetY;                  \
        s32 dH = ((obj->dh + 8) << 8) - obj->targetZ;            \
        s32 unit = 0x100;                                        \
        s32 i = 0;                                               \
                                                                 \
        while (node != NULL)                                     \
        {                                                        \
            if (links[i] != 0)                                   \
            {                                                    \
                s32 progress;                                    \
                                                                 \
                node->x = obj->targetX + (links[i] * dX) / unit; \
                node->y = obj->targetY + (links[i] * dY) / unit; \
                node->z = obj->targetZ + (links[i] * dH) / unit; \
                progress = links[i] + 0xC;                       \
                links[i] = progress;                             \
                if ((u16)progress > 0xFF)                        \
                {                                                \
                    links[i] = 0;                                \
                    obj->timer = 1;                              \
                }                                                \
            }                                                    \
            else                                                 \
            {                                                    \
                node->x = 0x10000;                               \
                node->y = 0x10000;                               \
                node->z = 0x10000;                               \
            }                                                    \
            node = node->next;                                   \
            i++;                                                 \
        }                                                        \
    }

void fawful_beam_flow(struct Actor *obj)
{
    BEAM_FLOW(obj, gFawfulBeamLinks1);
}

/* The same for the other beam. */
void fawful_beam_flow_2(struct Actor *obj)
{
    BEAM_FLOW(obj, gFawfulBeamLinks2);
}

/* Creates a flash and a beam for each eye of the headgear and the two spots on the ground, which do the harm. A
 * beam's ring is the circle its end moves on. */
void fawful_beams_shoot(struct Actor *obj)
{
    struct Actor *a;
    struct Actor *b;
    struct Actor *c;
    struct Actor *d;
    struct Actor *e;
    struct Actor *f;
    struct SpriteNode *link;
    struct SpriteNode *node;
    s32 i;
    s32 j;
    s32 *cScale;
    s32 *cParamA0;
    s32 *cParamA4;
    s32 *cCount;

    if (!obj->sprite->flags.bits.animDone)
        return;

    sprite_set_action(obj, 3, 0, 0);
    obj->state = fawful_beams_sweep;
    effect_spawn_at(0x22D4, HOME_PX(obj->part), obj);

    a = actor_spawn(obj->part, 0x414D, obj->posX / 0x100 - 8, obj->posY / 0x100, obj->posZ / 0x100 + 0x24,
                    obj->sprite->oam.bits.flipX, 1);
    obj->child = a;
    a->drawGroup = obj->drawGroup;
    a->flags.bits.noShadow = 1;
    a->state = NULL;

    b = actor_spawn(obj->part, 0x414D, obj->posX / 0x100 - 0x1C, obj->posY / 0x100, obj->posZ / 0x100 + 0x28,
                    obj->sprite->oam.bits.flipX, 1);
    a->child = b;
    b->drawGroup = obj->drawGroup;
    b->flags.bits.noShadow = 1;
    b->state = NULL;

    c = actor_spawn(obj->part, 0x414B, obj->posX / 0x100 - 8, obj->posY / 0x100, obj->posZ / 0x100 + 0x24,
                    obj->sprite->oam.bits.flipX, 1);
    b->child = c;
    c->showFlags.bits.shadow = 1;
    c->work.ring.angle = 0;
    c->targetX = c->baseX;
    c->targetY = c->baseY;
    c->targetZ = c->baseZ;
    c->u.dx = 0;
    c->dy = 0;
    c->dh = 0;
    c->drawGroup = obj->drawGroup;
    c->mode.bits.side = SIDE_OUT;
    c->target = obj->target;
    link = ACTOR_NODE(c);
    c->node = draw_node_take();
    c->node->sprite = c->sprite;
    c->node->chain = link;
    for (i = 0; i < 11; i++)
    {
        node = sprite_node_alloc(c->posX, c->posY, c->posZ);
        link->next = node;
        link = node;
        gFawfulBeamLinks1[i] = 0;
    }
    node->next = NULL;
    c->state = NULL;
    c->timer = 0;

    d = actor_spawn(obj->part, 0x414B, obj->posX / 0x100 - 0x1C, obj->posY / 0x100 - 8,
                    obj->posZ / 0x100 + 0x24, obj->sprite->oam.bits.flipX, 1);
    c->child = d;
    d->showFlags.bits.shadow = 1;
    d->work.ring.angle = 0;
    d->targetX = d->baseX;
    d->targetY = d->baseY;
    d->targetZ = d->baseZ;
    d->u.dx = 0;
    d->dy = 0;
    d->dh = 0;
    d->drawGroup = obj->drawGroup;
    d->mode.bits.side = SIDE_OUT;
    d->target = obj->target;
    link = ACTOR_NODE(d);
    d->node = draw_node_take();
    d->node->sprite = d->sprite;
    d->node->chain = link;
    cScale = &c->work.ring.angle;
    cParamA0 = &c->work.ring.radius;
    cParamA4 = &c->work.ring.centerX;
    cCount = &c->work.ring.centerY;
    for (j = 0; j < 11; j++)
    {
        node = sprite_node_alloc(d->posX, d->posY, d->posZ);
        link->next = node;
        link = node;
        gFawfulBeamLinks2[j] = 0;
    }
    node->next = NULL;
    d->state = NULL;
    d->timer = 0;
    obj->timer = 0;

    e = actor_spawn(obj->part, 0x414C, 0x100, 0x100, 0x100, obj->sprite->oam.bits.flipX, 1);
    d->child = e;
    e->showFlags.bits.shadow = 1;
    e->drawGroup = obj->drawGroup;
    e->target = obj->target;
    e->touchFlags.bits.hitOnce = 0;
    e->touchFlags.bits.skipHurt = 0;
    e->onEnd = actor_end_attack;
    e->attack = obj->attack;

    f = actor_spawn(obj->part, 0x414C, 0x100, 0x100, 0x100, obj->sprite->oam.bits.flipX, 1);
    e->child = f;
    f->showFlags.bits.shadow = 1;
    f->drawGroup = obj->drawGroup;
    f->target = obj->target;
    f->touchFlags.bits.hitOnce = 0;
    f->touchFlags.bits.skipHurt = 0;
    f->onEnd = actor_end_attack;
    f->attack = obj->attack;

    switch (obj->work.beams.way)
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
    play_sound(0x5E, -1);
}

/* Sweep 3 is 2 followed by 1. */
void fawful_beams_sweep(struct Actor *obj)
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
            switch (obj->work.beams.way)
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
            switch (obj->work.beams.way)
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
                contact_list_add_enemy(markA);
                contact_list_add_enemy(markB);
                sprite_set_action(armA, 0, 0, 0);
                sprite_set_action(armB, 0, 0, 0);
            }
        }
    }
    obj->timer++;
    if ((obj->timer & 1) == 0)
    {
        for (i = 0; gFawfulBeamLinks1[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gFawfulBeamLinks1[i] = 1;
        for (i = 0; gFawfulBeamLinks2[i] != 0 && i < 12; i++)
            ;
        if (i < 12)
            gFawfulBeamLinks2[i] = 1;
    }
    fawful_beam_flow(armA);
    fawful_beam_flow_2(armB);
    first = obj->child;
    second = first->child;
    switch (obj->work.beams.way)
    {
    case 0:
        if (armB->work.ring.angle > 0x6C00)
        {
            actor_release(first);
            actor_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = fawful_beams_run_out;
        }
        break;
    case 1:
        if (armB->work.ring.angle > 0x8E00)
        {
            actor_release(first);
            actor_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = fawful_beams_run_out;
        }
        break;
    case 2:
        if (armB->work.ring.angle < 0x5000)
        {
            actor_release(first);
            actor_release(second);
            sprite_set_action(obj, 0, 0, 0);
            obj->state = fawful_beams_run_out;
        }
        break;
    case 3:
        if (armB->work.ring.angle < 0x5000)
        {
            obj->work.beams.way = 4;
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
            obj->work.beams.way = 1;
        }
        else if (obj->u.dx == 8)
        {
            sprite_set_action(armA, 1, 0, 0);
            sprite_set_action(armB, 1, 0, 0);
        }
        break;
    }
}

void fawful_ring_create(struct Actor *obj)
{
    struct Actor *link;
    s32 *chainLen;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        play_sound(0x116, -1);
        play_sound(0xD5, -1);
        effect_spawn_at(0x22E8, HOME_PX(obj->part), obj);
        chainLen = &obj->work.orbs.count;

        link = actor_spawn(obj->part, 0x414E, obj->baseX / 0x100, obj->baseY / 0x100 - 0xA,
                           obj->baseZ / 0x100, obj->sprite->oam.bits.flipX, 1);
        obj->child = link;
        link->showFlags.bits.shadow = 1;
        link->drawGroup = obj->drawGroup;
        link->target = obj->target;
        link->touchFlags.bits.hitOnce = 0;
        link->touchFlags.bits.skipHurt = 0;
        link->onEnd = actor_end_attack;
        link->attack = obj->attack;
        link->work.orbs.count = 0;
        link->work.orbs.angle = 0;
        contact_list_add_enemy(link);
        link->state = ring_ball_appear;
        link->handlers[2] = ring_ball_hit_by_hammer;
        link->targetX = obj->baseX;
        link->targetY = obj->baseY - 0xA00;

        for (i = 1; i < *chainLen; i++)
        {
            link->child = actor_spawn(obj->part, 0x414E, obj->baseX / 0x100, obj->baseY / 0x100 - 0xA,
                                      obj->baseZ / 0x100, obj->sprite->oam.bits.flipX, 1);
            link = link->child;
            link->showFlags.bits.shadow = 1;
            link->drawGroup = obj->drawGroup;
            link->target = obj->target;
            link->touchFlags.bits.hitOnce = 0;
            link->touchFlags.bits.skipHurt = 0;
            link->onEnd = actor_end_attack;
            link->attack = obj->attack;
            link->work.orbs.count = i;
            link->work.orbs.angle = ((i << 8) / *chainLen) << 8;
            contact_list_add_enemy(link);
            link->state = ring_ball_appear;
            link->handlers[2] = ring_ball_hit_by_hammer;
            link->targetX = obj->baseX;
            link->targetY = obj->baseY - 0xA00;
        }
        link->child = NULL;
        obj->work.orbs.faster = 0;
        obj->work.orbs.radius = 0x30;
        obj->state = fawful_ring_grow;
    }
}

void fawful_ring_wait(struct Actor *obj)
{
    struct ActorPart *heroA = gWorld->slots[SLOT_MARIO];
    struct ActorPart *heroB = gWorld->slots[SLOT_LUIGI];

    if (heroA->body.mode.bits.side != SIDE_HERO && heroB->body.mode.bits.side != SIDE_HERO)
        obj->timer = 0;
    if (--obj->timer <= 0)
    {
        obj->work.orbs.radius = 0;
        obj->timer = 0x3C;
        obj->state = fawful_ring_close;
    }
}

/* A ball of the ring goes on around its middle */
#define RING_BALL_MOVE(obj)                                                \
    {                                                                      \
        struct ActorPart *part = obj->part;                                \
        s32 radius = part->body.work.orbs.radius;                          \
        s32 *centerX = &obj->targetX;                                      \
        s16 *table = gCosineTable;                                         \
        s32 *angle = &obj->work.orbs.angle;                                \
        s32 *centerY;                                                      \
        s32 step;                                                          \
        s32 nextAngle;                                                     \
        step = *angle / 0x100;                                             \
        obj->posX = *centerX + (table[step & 0xFF] / 0x40) * radius;       \
        centerY = &obj->targetY;                                           \
        table = gSineTable;                                                \
        step = *angle / 0x100;                                             \
        obj->posY = *centerY - (table[step & 0xFF] / 0x40) * (radius / 3); \
        if (part->body.work.orbs.faster != 0)                              \
        {                                                                  \
            nextAngle = *angle + 0x100;                                    \
        }                                                                  \
        else                                                               \
        {                                                                  \
            nextAngle = *angle + 0xE0;                                     \
        }                                                                  \
        *angle = nextAngle;                                                \
    }

void ring_ball_appear(struct Actor *obj)
{
    RING_BALL_MOVE(obj);
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->state = ring_ball_circle;
    }
}

void ring_ball_circle(struct Actor *obj)
{
    RING_BALL_MOVE(obj);
    if (obj->part->body.work.orbs.radius == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = ring_ball_vanish;
    }
}

void ring_ball_vanish(struct Actor *obj)
{
    s32 *centerX = &obj->targetX;
    s16 *table = gCosineTable;
    s32 *angle = &obj->work.orbs.angle;
    s32 *centerY;
    s32 step;
    s32 radiusX;
    s32 radiusY;
    s32 nextAngle;
    radiusX = 0x90;
    radiusY = 0x30;
    step = *angle / 0x100;
    obj->posX = *centerX + (table[step & 0xFF] / 0x40) * radiusX;
    centerY = &obj->targetY;
    table = gSineTable;
    step = *angle / 0x100;
    obj->posY = *centerY - (table[step & 0xFF] / 0x40) * radiusY;
    if (obj->part->body.work.orbs.faster != 0)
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
        actor_release(obj);
    }
}

s32 ring_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return smash_shot(obj, partner, kind, 0x22F0);
}

void fawful_ring_close(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = fawful_ring_stop;
    }
}

void fawful_ring_grow(struct Actor *obj)
{
    obj->work.orbs.radius += 1;
    if (obj->work.orbs.radius > 0x71)
    {
        obj->work.orbs.radius = 0x72;
        obj->timer = 0x72 + 0xBA;
        obj->state = fawful_ring_turn;
    }
}

void fawful_beams_run_out(struct Actor *obj)
{
    struct Actor *chainB = obj->child->child;
    u8 activeCount;
    s32 i;

    fawful_beam_flow(obj->child);
    fawful_beam_flow_2(chainB);

    activeCount = 0;
    for (i = 0; i < 12; i++)
    {
        if (gFawfulBeamLinks1[i] != 0)
            activeCount++;
        if (gFawfulBeamLinks2[i] != 0)
            activeCount++;
    }
    if (activeCount == 0)
        obj->state = fawful_beams_end;
}

void fawful_dive_crash(struct Actor *obj)
{
    struct Actor *target;

    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;
        target = obj->target;
        bro_attack_hit(target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                       HIT_BY(target) | HIT_HAMMER | HIT_COUNTER);
        obj->posZ = obj->part->homeZ;
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 0x1E;
        obj->state = fawful_dive_lie;
    }
}

s32 fawful_dive_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 lookup = hammer_contact_check(obj, partner, kind);
    u32 result;
    if (lookup == 0)
    {
        MOVE_TO(obj, obj->part->homeX, obj->part->homeY, 0xC000, 0x500);
        obj->timer = 0;
        play_sound(0xA7, -1);
        obj->state = fawful_dive_knocked_up;
        result = 0;
    }
    else
    {
        result = lookup;
    }
    return result;
}

void fawful_dive_in_air(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(0x10E, -1);
        obj->state = fawful_dive_start;
    }
}

s32 fawful_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found != 0)
    {
        return found;
    }
    obj->state = fawful_ball_thrown_back;
    play_sound(0xAD, -1);
    return 0;
}

s32 fawful_ball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    play_sound(0xAD, -1);
    effect_spawn_at(0x226E, HOME_PX(obj->target->part), obj);
    enemy_attack_hit(obj, obj->target, 0xFF);
    obj->state = NULL;
    actor_release(obj);
    return 0;
}

void fawful_ball_vanish(struct Actor *obj)
{
    obj->targetX -= 1;
    if (obj->targetX <= 0)
    {
        obj->state = NULL;
        actor_release(obj);
    }
}

void fawful_ball_missed(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_release(obj);
    }
}

void fawful_ball_rise(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        s32 *targetX = &obj->targetX;
        struct ActorPart *part = obj->target->part;
        *targetX = part->homeX;
        obj->targetY = part->homeY;
        obj->targetZ = part->homeZ + 0x8000;
        START_MOVE(obj, 0x300);
        obj->state = fawful_ball_above_hero;
    }
}

void fawful_ball_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

u32 fawful_ring(struct Actor *obj)
{
    obj->state = fawful_ring_charge;
    return 1;
}

/* The argument picks how they sweep (0: by chance). */
u32 fawful_beams(struct Actor *obj)
{
    if (obj->work.beams.way == 0)
    {
        obj->work.beams.way = mt19937_next() & 3;
    }
    obj->state = fawful_beams_charge;
    return 1;
}

/* The argument is the number of rounds (0: 5). */
u32 fawful_dive(struct Actor *obj)
{
    if (obj->work.rounds.left == 0)
    {
        obj->work.rounds.left = 5;
    }
    obj->state = fawful_dive_crouch;
    return 1;
}

u32 fawful_ball(struct Actor *obj)
{
    obj->state = fawful_ball_charge;
    return 1;
}

void fawful_ring_stop(struct Actor *obj)
{
    sprite_set_action(obj, 6, 0, 0);
    effect_spawn_at(0x22E2, BASE_PX(obj), obj);
    sound_stop_song(0x116);
    obj->state = fawful_ring_end;
}

void fawful_ring_turn(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(0xD5);
        obj->state = fawful_ring_stop;
        return;
    }
    if (--obj->timer <= 0)
    {
        dodge_signs_show(1);
        obj->work.orbs.faster = 1;
        obj->timer = 0xB4;
        obj->state = fawful_ring_faster;
    }
}

void fawful_ring_charge(struct Actor *obj)
{
    sprite_set_action(obj, 4, 0, 0);
    effect_spawn_at(0x22DC, HOME_PX(obj->part), obj);
    obj->state = fawful_ring_create;
}

void fawful_beams_end(struct Actor *obj)
{
    struct Actor *child1 = obj->child;
    struct Actor *child2 = child1->child;
    struct Actor *child3 = child2->child;
    actor_release(child3->child);
    actor_release(child3);
    actor_release(child2);
    actor_release(child1);
    sound_stop_song(0x5E);
    obj->state = NULL;
}

void fawful_beams_charge(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    effect_spawn_at(0x22C0, BASE_PX(obj), obj);
    obj->state = fawful_beams_shoot;
}

void fawful_dive_lie(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = NULL;
    }
}

void fawful_dive_crouch(struct Actor *obj)
{
    u16 *timer;
    if (obj->target->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = fawful_dive_take_off;
    }
    else
    {
        sprite_set_action(obj, 0xD, 0, 0);
        timer = &obj->timer;
        *timer = 4;
        obj->state = fawful_dive_take_off;
    }
}

void fawful_ball_above_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x10;
        obj->state = fawful_ball_drop;
    }
}

void fawful_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->state = fawful_ball_shoot;
}

void fawful_ring_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void fawful_ring_faster(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->state = fawful_ring_grow_more;
    }
}

void fawful_ring_grow_more(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = fawful_ring_stop;
        return;
    }
    obj->work.orbs.radius += 1;
    if (obj->work.orbs.radius > 0x8F)
    {
        obj->timer = 0x12C;
        obj->state = fawful_ring_wait;
    }
}
