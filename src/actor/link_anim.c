/* Attacks of Cackletta's soul: she stops the heroes and shoots a lightning bolt at each, sends a helper that
 * shoots in fans or strikes himself, drops a dark ball that shrinks under hammer blows, or attacks with
 * phantoms. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/sprite_node.h"
#include "actor/link_anim.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"
#include "actor/actor_inline.h"

/* Which bolts fly over their hero; any other value: both strike the ground. */
enum LightningPattern
{
    LIGHTNING_OVER_MARIO = 0,
    LIGHTNING_OVER_LUIGI = 1,
    LIGHTNING_OVER_BOTH = 2,
};

/* where each bolt ends (8.8) */
extern s32 gLightningTargetX[];
extern s32 gLightningTargetY[];
extern s32 gLightningTargetH[];

/* Sets the target to one of the helper's two spots. */
#define HELPER_TO_SPOT(obj, spot, height) \
    if ((spot) == 0)                      \
    {                                     \
        (obj)->targetX = 0x7800;          \
        (obj)->targetY = 0x8000;          \
        (obj)->targetZ = (height);        \
    }                                     \
    else                                  \
    {                                     \
        (obj)->targetX = 0x7000;          \
        (obj)->targetY = 0x6000;          \
        (obj)->targetZ = (height);        \
    }

/* Creates one of the bolts at a place given relative to the soul, in pixels. */
#define ADD_BOLT(shot, prev, id, ofsX, ofsY, ofsZ)                                                \
    shot = actor_spawn(obj->part, 0x4025, obj->posX / 0x100 + (ofsX), obj->posY / 0x100 + (ofsY), \
                       obj->posZ / 0x100 + (ofsZ), obj->sprite->oam.bits.flipX, 1);               \
    prev->child = shot;                                                                           \
    shot->u.dx = 0;                                                                               \
    shot->flags.bits.noShadow = 1;                                                                \
    shot->targetX = shot->baseX;                                                                  \
    shot->targetY = shot->baseY;                                                                  \
    shot->targetZ = shot->baseZ;                                                                  \
    shot->drawGroup = 0;                                                                          \
    shot->mode.bits.side = SIDE_OUT;                                                              \
    shot->target = obj->target;                                                                   \
    attach_sprite(shot, ACTOR_NODE(shot));                                                        \
    last = ACTOR_NODE(shot);                                                                      \
    for (i = 0; i < 11; i++)                                                                      \
    {                                                                                             \
        node = alloc_node_at(shot);                                                               \
        last->next = node;                                                                        \
        last = node;                                                                              \
    }                                                                                             \
    last->next = NULL;                                                                            \
    shot->work.bolt.index = (id);                                                                 \
    shot->work.bolt.over = obj->work.pick.variant;                                                \
    shot->state = lightning_strike;

/* Aims a bolt at its hero, or over them at the left edge of the screen. */
#define AIM_BOLT_AT(id, hero)                    \
    gLightningTargetX[id] = (hero)->part->homeX; \
    gLightningTargetY[id] = (hero)->part->homeY; \
    gLightningTargetH[id] = (hero)->part->homeZ;

#define AIM_BOLT_OVER(id, y, height) \
    gLightningTargetX[id] = -0x1000; \
    gLightningTargetY[id] = (y);     \
    gLightningTargetH[id] = (height);

void soul_lightning_raise_arms(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        play_sound(0x89, -1);
        effect_spawn_at(0x2983, BASE_PX(obj), obj);
        obj->timer = 0x3C;
        obj->state = soul_lightning_freeze;
    }
}

/* what the heroes and the actors they carry (16 at most) did when they were stopped */
extern void *gFrozenMarioState;
extern void *gFrozenLuigiState;
extern void *gFrozenMarioChildStates[];
extern void *gFrozenLuigiChildStates[];
extern u8 gFrozenMarioChildCount;
extern u8 gFrozenLuigiChildCount;
/* the direction of each bolt, as OAM affine parameters */
extern s16 gLightningCos[];
extern s16 gLightningSin[];

static inline struct SpriteNode *alloc_node_at(struct Actor *obj)
{
    return sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
}

/* The heroes stand still in mid-air until the bolts are gone; their states and those of all they carry are kept
 * meanwhile. */
void soul_lightning_freeze(struct Actor *obj)
{
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xC, 0, 0);
    }
    if (--obj->timer <= 0)
    {
        obj->timer = 0x20;
        bodyA = &gWorld->slots[SLOT_MARIO]->body;
        bodyB = &gWorld->slots[SLOT_LUIGI]->body;
        bodyA->mode.bits.hurt = 0;
        bodyB->mode.bits.hurt = 0;
        gFrozenMarioState = bodyA->state;
        gFrozenLuigiState = bodyB->state;
        bodyA->sprite->flags.bits.hold = 1;
        bodyB->sprite->flags.bits.hold = 1;
        bodyA->state = hero_frozen;
        bodyB->state = hero_frozen;
        gFrozenMarioChildCount = 0;
        gFrozenLuigiChildCount = 0;

        for (child = bodyA->child; child != NULL; child = child->child)
        {
            child->sprite->flags.bits.hold = 1;
            gFrozenMarioChildStates[gFrozenMarioChildCount++] = child->state;
            child->state = hero_frozen;
        }

        for (child = bodyB->child; child != NULL; child = child->child)
        {
            child->sprite->flags.bits.hold = 1;
            gFrozenLuigiChildStates[gFrozenLuigiChildCount++] = child->state;
            child->state = hero_frozen;
        }

        music_set_volume(1, 0, 0);
        play_sound(0x54, -1);
        gWorld->battleMap->animLock = 1;
        obj->u.dx = 0xA;
        obj->state = soul_lightning_gather;
    }
}

void soul_lightning_gather(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(0x54, -1);
        obj->u.dx = 0xA;
    }
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0x11, 0, 0);
        obj->timer = 0x64;
        obj->state = soul_lightning_shoot;
    }
}

/* Draws the actor's sprite at every point of the list. */
static inline void attach_sprite(struct Actor *child, struct SpriteNode *list)
{
    struct DrawNode *draw = draw_node_take();

    child->node = draw;
    draw->sprite = child->sprite;
    draw->chain = list;
    draw->layer = gWorld->affine.bits.affineNext--;
}

/* A bolt is a chain of 13 points between the hand and gLightningTargetX. One that flies over its hero ends at
 * the left edge of the screen. */
void soul_lightning_shoot(struct Actor *obj)
{
    struct Actor *muzzleA;
    struct Actor *muzzleB;
    struct Actor *shotA;
    struct Actor *shotB;
    struct Actor *heroA;
    struct Actor *heroB;
    struct SpriteNode *node;
    struct SpriteNode *last;
    s32 originX;
    s32 originY;
    s32 edgeYA;
    s32 edgeYB;
    s32 i;

    if (--obj->u.dx <= 0)
    {
        play_sound(0x54, -1);
        obj->u.dx = 10;
    }
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        play_sound(0x10B, -1);
        effect_spawn_at(0x29CA, BASE_PX(obj), obj);

        muzzleA = actor_spawn(obj->part, 0x4026, obj->posX / 0x100 - 0x1A, obj->posY / 0x100 + 4,
                              obj->posZ / 0x100 + 0x57, obj->sprite->oam.bits.flipX, 1);
        muzzleB = actor_spawn(obj->part, 0x4026, obj->posX / 0x100 - 0xE, obj->posY / 0x100 + 5,
                              obj->posZ / 0x100 + 0x5A, obj->sprite->oam.bits.flipX, 1);
        obj->child = muzzleA;
        muzzleA->child = muzzleB;
        muzzleA->flags.bits.noShadow = 1;
        muzzleA->drawGroup = 0;
        muzzleB->flags.bits.noShadow = 1;
        muzzleB->drawGroup = 0;
        muzzleA->state = lightning_hand_glow;
        muzzleB->state = lightning_hand_glow;

        heroA = &gWorld->slots[SLOT_MARIO]->body;
        heroB = &gWorld->slots[SLOT_LUIGI]->body;
        /* where the lines from her hand to the heroes meet the left edge */
        originX = obj->posX - 0x1A00;
        originY = obj->posY + 0x500;
        edgeYA =
            (heroA->part->homeY - originY) * (-0x1000 - originX) / (heroA->part->homeX - originX) + originY;
        edgeYB =
            (heroB->part->homeY - originY) * (-0x1000 - originX) / (heroB->part->homeX - originX) + originY;

        switch (obj->work.pick.variant)
        {
        case LIGHTNING_OVER_MARIO:
            AIM_BOLT_OVER(0, edgeYA, 0x800);
            AIM_BOLT_AT(1, heroB);
            break;
        case LIGHTNING_OVER_LUIGI:
            AIM_BOLT_AT(0, heroA);
            AIM_BOLT_OVER(1, edgeYB, 0x1000);
            break;
        case LIGHTNING_OVER_BOTH:
            AIM_BOLT_OVER(0, edgeYA, 0x800);
            AIM_BOLT_OVER(1, edgeYB, 0x1000);
            break;
        default:
            AIM_BOLT_AT(0, heroA);
            AIM_BOLT_AT(1, heroB);
            break;
        }

        ADD_BOLT(shotA, muzzleB, 0, -0x1A, 5, 0x57);
        ADD_BOLT(shotB, shotA, 1, -0xE, 6, 0x5A);

        gLightningCos[1] = 0;
        gLightningCos[0] = 0;
        gLightningSin[1] = 0;
        gLightningSin[0] = 0;
        obj->state = soul_lightning_shooting;
    }
}

extern u8 gSoulHelperTurns;
extern u32 gSoulHelperSpot;
extern u8 gPhantomHammerHero;
extern struct Actor *gPhantomTarget;
extern struct Actor *gPhantomHitter;
extern s32 gPhantomTargetDx[];
extern s32 gPhantomTargetDh[];

void soul_lightning_unfreeze(struct Actor *shot)
{
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *child;
    u32 zero;

    zero = 0;
    if (--shot->u.dx <= 0)
    {
        play_sound(0x54, -1);
        shot->u.dx = 0xA;
    }
    if (shot->child != NULL)
        return;
    music_set_volume(1, 0xFF, 0);
    gWorld->battleMap->animLock = zero;
    bodyA = &gWorld->slots[SLOT_MARIO]->body;
    bodyB = &gWorld->slots[SLOT_LUIGI]->body;
    if (bodyA->state == hero_frozen)
    {
        bodyA->state = gFrozenMarioState;
        bodyA->sprite->flags.bits.hold = 0;
    }
    if (bodyB->state == hero_frozen)
    {
        bodyB->state = gFrozenLuigiState;
        bodyB->sprite->flags.bits.hold = 0;
    }
    gFrozenMarioChildCount = zero;
    gFrozenLuigiChildCount = zero;
    for (child = bodyA->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->flags.bits.hold = 0;
            child->state = gFrozenMarioChildStates[gFrozenMarioChildCount++];
        }
    }
    for (child = bodyB->child; child != NULL; child = child->child)
    {
        if (child->state == hero_frozen)
        {
            child->sprite->flags.bits.hold = 0;
            child->state = gFrozenLuigiChildStates[gFrozenLuigiChildCount++];
        }
    }
    shot->state = NULL;
}

void lightning_strike(struct Actor *obj)
{
    struct ActorPart *parent;
    struct Actor *parentBody;
    struct Actor *hitCheck;

    obj->u.dx += 0x400;
    lightning_stretch(obj);
    parent = obj->part;
    parentBody = &parent->body;
    hitCheck = actor_spawn(parent, 0x4025, gLightningTargetX[obj->work.bolt.index] / 0x100,
                           gLightningTargetY[obj->work.bolt.index] / 0x100,
                           gLightningTargetH[obj->work.bolt.index] / 0x100, 0, 1);
    sprite_set_action(hitCheck, 1, 0, 0);
    hitCheck->drawGroup = 0xFF;
    hitCheck->flags.bits.noShadow = 1;
    hitCheck->mode.bits.side = SIDE_OUT;
    hitCheck->target = parentBody->target;
    hitCheck->attack = parentBody->attack;
    pass_hit_flags(hitCheck, obj);
    hitCheck->sprite->flags.bits.mode = ANIM_LOOP;
    hitCheck->state = lightning_impact;
    hitCheck->timer = 30;
    hitCheck->child = obj->child;
    hitCheck->work.bolt.index = obj->work.bolt.index;
    hitCheck->work.bolt.over = obj->work.bolt.over;
    hitCheck->child = obj->child;
    obj->child = hitCheck;
    obj->timer = 40;
    if (obj->work.bolt.index == 0)
    {
        if (obj->work.bolt.over == LIGHTNING_OVER_MARIO || obj->work.bolt.over == LIGHTNING_OVER_BOTH)
            hitCheck->posX = 0x10000;
    }
    else
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            hitCheck->posX = 0x10000;
            break;
        }
    }
    obj->state = lightning_fade;
}

static inline s32 scale_by_18(s32 h)
{
    return ((h << 3) + h) << 1;
}

/* In the last 18 frames the bolt gets thinner. */
void lightning_fade(struct Actor *obj)
{
    s32 pa;
    s32 pb;
    struct OamAffineParams *affine;

    lightning_stretch(obj);
    if (--obj->timer <= 18)
    {
        pa = DIV(scale_by_18(gLightningCos[obj->work.bolt.index]), obj->timer);
        pb = DIV(scale_by_18(gLightningSin[obj->work.bolt.index]), obj->timer);
        affine = OAM_AFFINE(obj->node->layer);
        affine->pa = pa;
        affine->pb = pb;
        affine->pc = -pb;
        affine->pd = pa;
        if (obj->timer == 1)
            actor_release(obj);
    }
}

/* A low bolt hits a hero on the ground, a high one a hero who is more than 16 pixels up. */
void lightning_impact(struct Actor *obj)
{
    struct Actor *bodyA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *bodyB = &gWorld->slots[SLOT_LUIGI]->body;

    if (obj->work.bolt.index == 0)
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_MARIO:
        case LIGHTNING_OVER_BOTH:
            if (!bodyA->mode.bits.hurt && bodyA->posZ > 0x1000)
                partner_link_update(obj, bodyA, 0xFF);
            break;
        default:
            if (!bodyA->mode.bits.hurt && bodyA->posZ == 0)
                partner_link_update(obj, bodyA, 0xFF);
            break;
        }
    }
    else
    {
        switch (obj->work.bolt.over)
        {
        case LIGHTNING_OVER_LUIGI:
        case LIGHTNING_OVER_BOTH:
            if (!bodyB->mode.bits.hurt && bodyB->posZ > 0x1000)
                partner_link_update(obj, bodyB, 0xFF);
            break;
        default:
            if (!bodyB->mode.bits.hurt && bodyB->posZ == 0)
                partner_link_update(obj, bodyB, 0xFF);
            break;
        }
    }
    if (obj->timer-- <= 0)
        actor_release(obj);
}

s32 lightning_stretch(struct Actor *obj)
{
    struct SpriteNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 cosScaled;
    s32 sinScaled;
    struct OamAffineParams *affine;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 weight;
    s32 endX;
    s32 endY;
    s32 endH;
    s32 ofsX;
    s32 ofsY;
    s32 ofsH;

    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetZ / 0x100;
    if (obj->child != NULL)
    {
        toX = gLightningTargetX[obj->work.bolt.index] / 0x100;
        toY = gLightningTargetY[obj->work.bolt.index] / 0x100;
        toH = gLightningTargetH[obj->work.bolt.index] / 0x100;
    }
    else
    {
        toX = gLightningTargetX[obj->work.bolt.index] / 0x100;
        toY = gLightningTargetY[obj->work.bolt.index] / 0x100;
        toH = gLightningTargetH[obj->work.bolt.index] / 0x100;
    }
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    dist = SQRT(dx * dx + dy * dy);
    cosScaled = DIV(dx << 8, dist);
    sinScaled = DIV(dy << 8, dist);
    gLightningCos[obj->work.bolt.index] = cosScaled;
    gLightningSin[obj->work.bolt.index] = sinScaled;
    affine = OAM_AFFINE(obj->node->layer);
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;
    endX = gLightningTargetX[obj->work.bolt.index];
    endY = gLightningTargetY[obj->work.bolt.index];
    endH = gLightningTargetH[obj->work.bolt.index];
    ofsX = endX - startX;
    ofsY = endY - startY;
    ofsH = endH - startH;
    for (node = ACTOR_NODE(obj), weight = 1; node != NULL; node = node->next, weight += 2)
    {
        node->x = startX + DIV(ofsX * weight, 0x1A);
        node->y = startY + DIV(ofsY * weight, 0x1A);
        node->z = startH + DIV(ofsH * weight, 0x1A);
        if (node->x / 0x100 < -8)
            node->x = 0x10000;
    }
    return pathLength;
}

void soul_dark_ball_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x14, 0, 0);
        effect_spawn_at(0x29DB, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x402B, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                            obj->baseZ / 0x100 + 0x50, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->showFlags.bits.shadow = 4;
        child->touchFlags.bits.hitOnce = 0;
        child->touchFlags.bits.skipHurt = 0;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        contact_list_add_enemy(child);
        child->handlers[0] = dark_ball_touch;
        child->handlers[2] = dark_ball_hit_by_hammer;
        MOVE_TO(child, obj->target->part->homeX, obj->target->part->homeY, 0xC000, 0x200);
        child->drawGroup = obj->drawGroup;
        child->state = dark_ball_above_hero;
        child->u.dx = 0;
        play_sound(0x86, -1);
        obj->state = soul_dark_ball_end;
    }
}

/* Every blow takes 51/256 off the damage. */
void dark_ball_sink(struct Actor *shot)
{
    s32 cut;

    shot->targetZ -= 1;
    if (shot->targetZ <= 0)
    {
        effect_spawn_at(0x29E8, shot->baseX / 0x100, shot->baseY / 0x100, 0, shot);
        shot->targetZ = 0x10;
    }
    shot->work.fall.speed += 0x4C;
    if (shot->work.fall.speed > 0x200)
    {
        shot->work.fall.speed = 0x200;
    }
    shot->posZ -= shot->work.fall.speed;
    if (shot->posZ <= 0x2000)
    {
        contact_list_remove(shot);
        cut = shot->dh * 3;
        cut += cut << 4;
        if (cut <= 0x100)
        {
            shot->part->onceScale = 0x100 - cut;
        }
        else
        {
            shot->part->onceScale = 0;
        }
        partner_link_update(shot, shot->target, 0xFF);
        play_sound(0x3B, -1);
        shot->part->onceScale = 0x100;
        effect_spawn_at(0x2A0C, BASE_PX(shot), shot);
        shot->state = dark_ball_remove;
    }
}

/* Flies up again and gets smaller; the fourth time it bursts. */
s32 dark_ball_hit_by_hammer(struct Actor *shot, struct Actor *hero, s32 kind)
{
    s32 result;

    result = hammer_contact_check(shot, hero, kind);
    if (result != 0)
        return result;
    if (--shot->timer <= 0)
    {
        shot->timer = 1;
        shot->dh++;
        switch (shot->u.dx)
        {
        case 0:
            sprite_set_action(shot, 0, 0x402C, 0);
            effect_spawn_at(0x29F1, BASE_PX(shot), shot);
            break;
        case 1:
            sprite_set_action(shot, 0, 0x402D, 0);
            effect_spawn_at(0x29F1, BASE_PX(shot), shot);
            break;
        case 2:
            sprite_set_action(shot, 0, 0x402E, 0);
            effect_spawn_at(0x29F1, BASE_PX(shot), shot);
            break;
        default:
            effect_spawn_at(0x2A32, BASE_PX(shot), shot);
            actor_release(shot);
            play_sound(0x3B, -1);
            return 0;
        }
        shot->u.dx++;
    }
    else
    {
        effect_spawn_at(0x29F1, BASE_PX(shot), shot);
    }
    shot->work.fall.speed = -0x700;
    shot->state = dark_ball_sink;
    return -1;
}

/* Actor.dh of the phantoms and of their trails */
#define PHANTOM_BODY 0x1111
#define PHANTOM_TRAIL 0x2222

/* Five phantoms, 80 frames apart. */
void soul_phantoms_send(struct Actor *obj)
{
    struct Actor *child;

    obj->work.turn.time -= 1;
    if (obj->work.turn.time <= 0)
    {
        obj->work.turn.time = 0x50;
        if (--obj->timer >= 0)
        {
            play_sound(0xD5, -1);
            effect_spawn_at(0x2A61, BASE_PX(obj), obj);
            child = actor_spawn(obj->part, 0x402F, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                                obj->baseZ / 0x100 + 0x30, obj->sprite->oam.bits.flipX, 1);
            child->child = obj->child;
            obj->child = child;
            child->showFlags.bits.shadow = 1;
            child->touchFlags.bits.hitOnce = 0;
            child->touchFlags.bits.skipHurt = 0;
            child->handler68 = actor_end_attack;
            share_attack(child, obj);
            child->drawGroup = obj->drawGroup;
            child->state = phantom_appear;
            child->dh = PHANTOM_BODY;
            child->timer = 3;
        }
        else
        {
            sprite_set_action(obj, 0x17, 0, 0);
            obj->state = soul_phantoms_end;
        }
    }
}

/* Turns up at two places first and then beside one of the heroes. */
void phantom_vanish(struct Actor *obj)
{
    u8 tries;
    u8 hero;

    if (--obj->work.turn.time <= 0)
    {
        if (--obj->timer > 0)
        {
            sprite_set_action(obj, 2, 0, 0);
            obj->state = phantom_move_on;
        }
        else
        {
            tries = 0;
            hero = mt19937_next() & 1;
            do
            {
                tries++;
                hero++;
                hero &= 1;
            } while (gWorld->slots[hero + SLOT_MARIO]->body.part->hp == 0 && tries <= 2);
            if (tries > 2)
                hero = 0;
            obj->work.turn.side = hero;
            sprite_set_action(obj, hero + 3, 0, 0);
            obj->state = phantom_face_hero;
        }
        play_sound(0x119, -1);
    }
}

/* A trail of four sprites goes with it, a child with dh PHANTOM_TRAIL. */
void phantom_dash_start(struct Actor *obj)
{
    struct Actor *child;
    struct DrawNode *node;
    struct SpriteNode *slot;
    s32 i;

    if (--obj->timer <= 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[0] = phantom_touch;
        obj->handlers[2] = phantom_hit_by_hammer;
        child = actor_spawn(obj->part, 0x4030, obj->baseX / 0x100, obj->baseY / 0x100 - 2, obj->baseZ / 0x100,
                            obj->sprite->oam.bits.flipX, 1);
        sprite_set_action(child, obj->work.turn.side, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = phantom_trail_dash;
        child->dh = PHANTOM_TRAIL;
        slot = ACTOR_NODE(child);
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = slot;
        child->node->layer = gWorld->affine.bits.affineNext--;
        for (i = 0; i < 3; i++)
        {
            slot->next = sprite_node_alloc(child->posX, child->posY, child->posZ);
            slot = slot->next;
        }
        slot->next = NULL;
        obj->state = phantom_dash;
    }
}

/* It flies to the soul or one of her other parts, by chance, and hurts it. */
s32 phantom_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    u32 found;
    s32 i;
    s32 pick;
    s32 slotBase;
    s32 walkSlot;
    u8 idx;
    struct Actor *child;
    struct ActorPart *walk;

    found = hammer_contact_check(obj, other, kind);
    if (found != 0)
        return found;
    gPhantomHitter = other;
    if (other->part->id == PART_ID_MARIO)
        gPhantomHammerHero = found;
    else
        gPhantomHammerHero = 1;
    child = obj->part->body.child;
    while (child != NULL)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
        child = child->child;
    }
    effect_spawn_at(0x2A6E, BASE_PX(obj), obj);
    pick = mt19937_next() & 3;
    gPhantomTarget = NULL;
    walk = obj->part->link;
    slotBase = obj->part->id;
    for (i = 0; i < pick + 1; i++)
    {
        do
        {
            walk = walk->link;
            walkSlot = walk->id;
        } while (walk->hp == 0 || walkSlot == slotBase + 1);
    }
    gPhantomTarget = &walk->body;
    idx = (u8)(walkSlot - slotBase);
    MOVE_TO(obj, obj->part->homeX + (gPhantomTargetDx[idx] << 8), obj->part->homeY,
            obj->part->homeZ + (gPhantomTargetDh[idx] << 8), 0x200);
    obj->timer = 8;
    obj->state = phantom_fly_back;
    return 0;
}

void phantom_fly_back(struct Actor *obj)
{
    struct Actor *shooter;

    if (--obj->timer <= 0)
    {
        effect_spawn_at(0x2A86, BASE_PX(obj), obj);
        obj->timer = 8;
    }
    obj->sprite->rotation += 0x1200;
    if (obj->motionLeft == 0)
    {
        shooter = &gWorld->slots[gPhantomHammerHero + SLOT_MARIO]->body;
        if (gPhantomTarget != NULL)
        {
            resolve_contact_action(shooter, gPhantomTarget, gPhantomTarget->posX / 0x100,
                                   gPhantomTarget->posZ / 0x100, HIT_BY(shooter) | HIT_HAMMER | HIT_COUNTER);
        }
        play_sound(0xCC, -1);
        effect_spawn_at(0x2A76, BASE_PX(obj), obj);
        obj->state = phantom_remove;
    }
}

/* He hovers at one of two spots. */
void soul_helper_call_send(struct Actor *obj)
{
    struct Actor *child;
    u32 side;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        play_sound(0x114, -1);
        effect_spawn_at(0x2A94, BASE_PX(obj), obj);
        child = actor_spawn(obj->part, 0x4028, obj->baseX / 0x100 - 16, obj->baseY / 0x100 + 2,
                            obj->baseZ / 0x100 + 64, obj->sprite->oam.bits.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.bits.noShadow = 1;
        child->drawGroup = obj->drawGroup;
        child->state = helper_take_shape;
        child->touchFlags.bits.hitOnce = 0;
        child->touchFlags.bits.skipHurt = 0;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        side = mt19937_next() & 1;
        gSoulHelperSpot = side;
        HELPER_TO_SPOT(child, side, 0x2800);
        START_MOVE(child, 0x300);
        obj->state = soul_helper_call_end;
    }
}

void helper_take_shape(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        effect_spawn_at(0x2A9D, BASE_PX(obj), obj);
        sprite_set_action(obj, 0, 0x4029, 0);
        obj->flags.bits.noShadow = 0;
        obj->showFlags.bits.shadow = 1;
        if (gSoulHelperSpot == 0)
            obj->posZ = 0x1800;
        else
            obj->posZ = 0x1800;
        obj->state = NULL;
        gSoulHelperTurns = 1;
        play_sound(0x55, -1);
    }
}

void helper_shoot_change_spot(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0x4029, 0);
        obj->work.helper.fans -= 1;
        if (obj->work.helper.fans > 0)
        {
            obj->work.helper.spot = (obj->work.helper.spot + 1) & 1;
            HELPER_TO_SPOT(obj, obj->work.helper.spot, 0x1800);
            obj->flags.bits.absTarget = 1;
            obj->motionSpeed = 0x300;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = helper_shoot_arrive;
            play_sound(0xD7, -1);
        }
        else
        {
            obj->state = NULL;
        }
    }
}

/* Six shots along a line across the heroes' places, from the far end if he hovers at the other spot. */
void helper_shoot_add_shot(struct Actor *obj)
{
    s32 stepX;
    s32 stepY;
    s32 spot;
    s32 destX;
    s32 destY;
    struct Actor *child;

    spot = obj->work.helper.shot;
    if (gSoulHelperSpot != 0)
    {
        spot = 5 - spot;
    }
    stepX = -0x4CC;
    stepY = 0xB33;
    destX = stepX * spot + 0x4000;
    destY = spot;
    destY = destY * stepY + 0x5000;
    child = actor_spawn(obj->part, 0x4059, (obj->baseX / 0x100) - 16, (obj->baseY / 0x100) + 4,
                        (obj->baseZ / 0x100) + 56, obj->sprite->oam.bits.flipX, 1);
    child->child = obj->child;
    obj->child = child;
    child->showFlags.bits.shadow = 1;
    child->drawGroup = obj->drawGroup;
    child->state = helper_shot_land;
    MOVE_TO(child, destX, destY, 0, 0x400);
    child->touchFlags.bits.hitOnce = 0;
    child->touchFlags.bits.skipHurt = 0;
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    contact_list_add_enemy(child);
}

void soul_helper_strike_order(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x11, 0, 0);
        obj->state = soul_helper_strike_watch;
        obj->work.helperWatch.outcome = 0;
        if (obj->child == NULL)
        {
            obj->state = NULL;
        }
        else
        {
            struct Actor *child = obj->child;

            MOVE_TO(child, obj->target->part->homeX + 0x1C00, obj->target->part->homeY, 0, 0x300);
            if (obj->target->part->id == PART_ID_MARIO)
                child->u.dx = 0;
            else
                child->u.dx = 1;
            child->state = helper_strike_wind_up;
        }
    }
}

void helper_strike_go_back(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, 0, 0, 0);
        HELPER_TO_SPOT(obj, gSoulHelperSpot, 0x1800);
        obj->flags.bits.absTarget = 1;
        obj->motionSpeed = 0x300;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = helper_strike_end;
    }
}

void helper_strike_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct ActorPart *mainObj;

        obj->state = NULL;
        mainObj = obj->part;
        mainObj->body.work.helperWatch.outcome = 2;
        mainObj->enemyState = 2;
    }
}

void helper_strike_wind_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 4, 0x4029, 0);
        play_sound(0xE6, -1);
        obj->timer = 4;
        obj->state = helper_strike_go_back;
        contact_list_add_enemy(obj);
        obj->handlers[2] = helper_strike_hit_by_hammer;
    }
}

void soul_helper_strike_watch(struct Actor *obj)
{
    if (obj->work.helperWatch.outcome != 0)
    {
        if (obj->work.helperWatch.outcome == 1)
            gSoulHelperTurns = 0;
        else
            gSoulHelperTurns++;
        obj->state = NULL;
    }
}

void helper_shot_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->state = helper_shot_burst;
        play_sound(0xAD, -1);
    }
}

void helper_shoot_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = helper_shoot_turn;
    }
}

void helper_shoot_turn(struct Actor *obj)
{
    if (gSoulHelperSpot == 0)
        sprite_set_action(obj, 2, 0x4029, 0);
    else
        sprite_set_action(obj, 7, 0x4029, 0);
    obj->state = helper_shoot_charge;
}

void soul_helper_call_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void phantom_remove(struct Actor *obj)
{
    actor_release(obj);
}

s32 phantom_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *child;

    effect_spawn_at(0x2A7E, BASE_PX(obj), obj);
    partner_link_update(obj, partner, 0xFF);
    contact_list_remove(obj);
    actor_release(obj);
    for (child = obj->part->body.child; child != NULL; child = child->child)
    {
        if (child->dh == PHANTOM_TRAIL)
            actor_release(child);
    }
    return 0;
}

void phantom_trail_dash(struct Actor *obj)
{
    struct SpriteNode *node;
    s32 carry = obj->posX;

    obj->posX = carry - 0x280;
    for (node = obj->nodes; node != NULL; node = node->next)
    {
        s32 prev = node->x;

        node->x = carry;
        carry = prev;
    }
    if (obj->posX / 0x100 <= -0x28)
        actor_release(obj);
}

void phantom_dash(struct Actor *obj)
{
    obj->posX -= 0x280;
    if (obj->posX / 0x100 <= -0x20)
    {
        actor_release(obj);
    }
}

void phantom_face_hero(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *hero = gWorld->slots[obj->work.turn.side + SLOT_MARIO]->body.part;

        obj->posX = hero->homeX + 0x3800;
        obj->posY = hero->homeY + 0x200;
        obj->posZ = hero->homeZ;
        sprite_set_action(obj, obj->work.turn.side + 8, 0, 0);
        obj->state = phantom_aim;
    }
}

void phantom_move_on(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        s32 spawnX;
        s32 spawnY;
        s32 spawnH;
        s32 keepSearching = 1;

        do
        {
            spawnX = ((mt19937_next() % 7) + 1) << 13;
            spawnY = ((mt19937_next() & 7) + 4) << 12;
            spawnH = ((mt19937_next() & 3) + 2) << 12;
            if (spawnX > 0x5800)
                break;
            if (spawnH > spawnY - 0x3000)
                keepSearching = 0;
        } while (keepSearching);
        obj->posX = spawnX;
        obj->posY = spawnY;
        obj->posZ = spawnH;
        sprite_set_action(obj, 0, 0, 0);
        obj->state = phantom_appear;
    }
}

void phantom_appear(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->work.turn.time = 4;
        obj->state = phantom_vanish;
    }
}

void soul_phantoms_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 dark_ball_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return -1;
}

void dark_ball_remove(struct Actor *obj)
{
    actor_release(obj);
}

void dark_ball_above_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->work.fall.speed = 0x100;
        obj->targetZ = 0x10;
        obj->timer = 1;
        obj->dh = 0;
        obj->state = dark_ball_sink;
        play_sound(0x9C, -1);
    }
}

void soul_dark_ball_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void soul_lightning_shooting(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(0x54, -1);
        obj->u.dx = 0xA;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = soul_lightning_lower_arms;
    }
}

void lightning_hand_glow(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        actor_release(obj);
    }
}

void hero_frozen(struct Actor *obj)
{
}

u32 soul_phantoms(struct Actor *obj)
{
    obj->state = soul_phantoms_charge;
    return 1;
}

u32 soul_dark_ball(struct Actor *obj)
{
    obj->state = soul_dark_ball_charge;
    return 1;
}

u32 soul_helper_strike(struct Actor *obj)
{
    obj->state = soul_helper_strike_order;
    return 1;
}

u32 soul_helper_dismiss(struct Actor *obj)
{
    obj->state = soul_helper_remove;
    return 1;
}

/* The argument is the number of fans he shoots; he changes his spot in between. */
u32 soul_helper_shoot(struct Actor *obj)
{
    obj->state = soul_helper_shoot_order;
    return 1;
}

u32 soul_helper_call(struct Actor *obj)
{
    obj->state = soul_helper_call_charge;
    return 1;
}

u32 soul_lightning(struct Actor *obj)
{
    obj->state = soul_lightning_show;
    return 1;
}

/* That is his end. */
s32 helper_strike_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct ActorPart *part;
    u32 result;

    result = hammer_contact_check(obj, partner, kind);
    if (result != 0)
    {
        return result;
    }
    contact_list_remove(obj);
    play_sound(0xE3, -1);
    effect_spawn_at(0x2AA6, BASE_PX(obj), obj);
    actor_release(obj);
    part = obj->part;
    part->body.work.helperWatch.outcome = 1;
    part->enemyState = 1;
    return -1;
}

void soul_helper_remove(struct Actor *obj)
{
    struct Actor *child = obj->child;

    effect_spawn_at(0x2AA6, BASE_PX(child), child);
    actor_release(obj->child);
    obj->state = NULL;
    play_sound(0x55, -1);
    gSoulHelperTurns = 0;
}

void helper_shot_burst(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

void helper_shoot_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (gSoulHelperSpot == 0)
        {
            sprite_set_action(obj, 3, 0x4029, 0);
        }
        else
        {
            sprite_set_action(obj, 8, 0x4029, 0);
        }
        obj->timer = 6;
        obj->state = helper_shoot_open;
    }
}

void soul_helper_shoot_order(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->state = NULL;
    }
    else
    {
        struct Actor *child;

        sprite_set_action(obj, 0x11, 0, 0);
        obj->state = soul_helper_shoot_watch;
        child = obj->child;
        child->work.helper.fans = obj->work.target.count;
        child->state = helper_shoot_turn;
    }
}

void soul_helper_call_charge(struct Actor *obj)
{
    sprite_set_action(obj, 0xF, 0, 0);
    effect_spawn_at(0x2A8B, BASE_PX(obj), obj);
    play_sound(0x119, -1);
    obj->state = soul_helper_call_send;
}

void phantom_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, obj->work.turn.side + 5, 0, 0);
        obj->timer = 0x14;
        obj->state = phantom_dash_start;
    }
}

void soul_phantoms_charge(struct Actor *obj)
{
    sprite_set_action(obj, 0x15, 0, 0);
    effect_spawn_at(0x2A58, BASE_PX(obj), obj);
    obj->state = soul_phantoms_start;
}

void soul_dark_ball_charge(struct Actor *obj)
{
    sprite_set_action(obj, 0x13, 0, 0);
    effect_spawn_at(0x29D2, BASE_PX(obj), obj);
    play_sound(0x10C, -1);
    obj->state = soul_dark_ball_throw;
}

void soul_lightning_lower_arms(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        play_sound(0x54, -1);
        obj->u.dx = 0xA;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = soul_lightning_unfreeze;
    }
}

/* The pose tells which bolts will fly over their hero, who then must not jump. */
void soul_lightning_show(struct Actor *obj)
{
    s32 mode;

    obj->work.pick.variant = mode = mt19937_next() & 3;
    switch (mode)
    {
    case 0:
        sprite_set_action(obj, 7, 0, 0);
        break;
    case 1:
        sprite_set_action(obj, 8, 0, 0);
        break;
    case 2:
        sprite_set_action(obj, 9, 0, 0);
        break;
    default:
        sprite_set_action(obj, 0xA, 0, 0);
        break;
    }
    obj->state = soul_lightning_raise_arms;
    obj->timer = 4;
    play_sound(0x42, -1);
}

void helper_shoot_open(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        if (gSoulHelperSpot == 0)
        {
            sprite_set_action(obj, 5, 0x4029, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0x4029, 0);
        }
        obj->state = helper_shoot_start;
    }
}

void soul_helper_shoot_watch(struct Actor *obj)
{
    if (obj->child->state == NULL)
    {
        sprite_set_action(obj, 0x12, 0, 0);
        obj->state = soul_helper_shoot_end;
    }
}

void soul_phantoms_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x16, 0, 0);
        obj->timer = 6;
        obj->work.turn.time = 0;
        obj->state = soul_phantoms_send;
    }
}

void helper_shoot_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xD, 0x4029, 0);
        obj->state = helper_shoot_begin_fan;
    }
}

void soul_helper_shoot_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
        gSoulHelperTurns++;
    }
}

void helper_shoot_begin_fan(struct Actor *obj)
{
    sprite_set_action(obj, 0xD, 0x4029, 0);
    obj->state = helper_shoot_fan;
    obj->work.helper.pause = 0;
    obj->work.helper.shot = 0;
}

void helper_shoot_fan(struct Actor *obj)
{
    obj->work.helper.pause -= 1;
    if (obj->work.helper.pause <= 0)
    {
        helper_shoot_add_shot(obj);
        play_sound(0x86, -1);
        obj->work.helper.pause = 6;
        obj->work.helper.shot += 1;
        if (obj->work.helper.shot > 5 && obj->sprite->flags.bits.animDone)
        {
            if (gSoulHelperSpot == 0)
            {
                sprite_set_action(obj, 6, 0x4029, 0);
            }
            else
            {
                sprite_set_action(obj, 0xA, 0x4029, 0);
            }
            obj->state = helper_shoot_change_spot;
        }
    }
}
