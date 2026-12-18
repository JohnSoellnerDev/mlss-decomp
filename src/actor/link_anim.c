/* Link-animation actors: the pair-link shots and their hit handlers, plus the sprite callbacks
 * that drive them. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/byte_bit7.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/obj_flags77.h"
#include "struct/flags79_bits.h"
#include "struct/sys.h"
#include "struct/link_shot.h"
#include "struct/sprite_entry.h"
#include "actor/link_anim.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "pair_shot.h"
#include "gfx/sprite_list.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"

// Spawns effect `id` at the object's base position (each axis divided by 0x100).
static inline void place_effect_at_base(struct Actor *obj, u32 id)
{
    effect_spawn_at(id, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
}

/* Once the pose's animation is over (flag 8), counts obj->wait down. When it runs out: takes
   action 0xB, sets slot 0x89 to -1, places effect 0x2983 at the base, waits 0x3C more and moves
   on to link_actor_pair_start. */
void countdown_set_anim_0b_place_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
            set_slot_value(0x89, -1);
            place_effect_at_base(obj, 0x2983);
            obj->timer = 0x3C;
            obj->state = (void (*)(struct Actor *))link_actor_pair_start;
        }
    }
}

struct SpriteNode
{
    struct SpriteNode *next;
    void *unk4;
    void *unk8;
    u8 lo5 : 5;
    u8 hi3 : 3;
    u8 fillerD[0x10 - 0xD];
};

struct LinkBlock
{
    u8 filler0[0x7E];
    u8 flags;
};

// While link_actor_pair_start holds both heroes (until unlink_actor_pair): the states of hero
// A and hero B, the states of their child chains (16 each), and how many of those are saved.
extern void *gBodyACallbackSave;
extern void *gBodyBCallbackSave;
extern void *gChildCallbackStackA[];
extern void *gChildCallbackStackB[];
extern u8 gChildCallbackCountA;
extern u8 gChildCallbackCountB;
// Per shot: OAM affine PA/PD and PB/-PC bases of its impact sprite
// (see ramp_values_then_remove).
extern s16 gShotDirCos[];
extern s16 gShotDirSin[];

static inline struct SpriteNode *alloc_node_at(struct Actor *obj)
{
    return sprite_node_alloc(obj->posX, obj->posY, obj->posZ);
}


// Plays action 0xC once the pose allows it; when the 0x20-frame wait runs out it holds both
// heroes and every object in their child chains: saves each one's state, sets the hold bit in
// its pose flags and parks it in the empty actor_link_anim_steps state (unlink_actor_pair puts
// them back). Then plays sound 0x54, marks the hold in the tracked object (+0x770) and moves on
// to countdown_phase_then_wait.
void link_actor_pair_start(struct Actor *obj)
{
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        obj->timer = 0x20;
        heroA = gWorld->slots[HERO_SLOT_A];
        bodyA = &heroA->body;
        heroB = gWorld->slots[HERO_SLOT_B];
        bodyB = &heroB->body;
        ((struct ByteBit7 *)&((struct LinkBlock *)heroA)->flags)->bit7 = 0;
        ((struct ByteBit7 *)&((struct LinkBlock *)heroB)->flags)->bit7 = 0;
        gBodyACallbackSave = bodyA->state;
        gBodyBCallbackSave = bodyB->state;
        bodyA->sprite->flags.bits.bit4 = 1;
        bodyB->sprite->flags.bits.bit4 = 1;
        bodyA->state = (void (*)(struct Actor *))(void (*)(struct Actor *))actor_link_anim_steps;
        bodyB->state = (void (*)(struct Actor *))(void (*)(struct Actor *))actor_link_anim_steps;
        gChildCallbackCountA = 0;
        gChildCallbackCountB = 0;

        child = bodyA->child;
        if (child != NULL)
        {
            do
            {
                child->sprite->flags.bits.bit4 = 1;
                gChildCallbackStackA[gChildCallbackCountA++] = child->state;
                child->state = (void (*)(struct Actor *))(void (*)(struct Actor *))actor_link_anim_steps;
                child = child->child;
            } while (child != NULL);
        }

        child = bodyB->child;
        if (child != NULL)
        {
            do
            {
                child->sprite->flags.bits.bit4 = 1;
                gChildCallbackStackB[gChildCallbackCountB++] = child->state;
                child->state = (void (*)(struct Actor *))(void (*)(struct Actor *))actor_link_anim_steps;
                child = child->child;
            } while (child != NULL);
        }

        set_slot_fields(1, 0, 0);
        set_slot_value(0x54, -1);
        *((u8 *)gWorld->focus24C + 0x770) = 1;
        obj->dx = 0xA;
        obj->state = (void (*)(struct Actor *))countdown_phase_then_wait;
    }
}

/* One frame of the countdown: phase ticks down and at 0 clears slot 0x54 and restarts at 10. Then wait
 * ticks down, and at 0 the object plays action 0x11, restarts wait at 100 and hands over to
 * countdown_spawn_pair_link, which fires the linked shots. */
void countdown_phase_then_wait(struct Actor *obj)
{
    obj->dx--;
    if (obj->dx <= 0)
    {
        set_slot_value(0x54, -1);
        obj->dx = 0xA;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
        obj->timer = 0x64;
        obj->state = (void (*)(struct Actor *))countdown_spawn_pair_link;
    }
}

struct Bf8_1_2
{
    u8 lo : 1;
    u8 f : 2;
    u8 hi : 5;
};

struct Bf8_0_1
{
    u8 f : 1;
    u8 hi : 7;
};

// Takes a sprite node from the pool for `child` and gives it the next pool index.
static inline void attach_sprite(struct Actor *child, struct SpriteNode **list)
{
    struct SpriteNode *sprite = sprite_node_take();

    child->node = sprite;
    sprite->unk4 = child->sprite;
    sprite->unk8 = list;
    sprite->lo5 = gWorld->affine.bits.affineNext--;
}

// Counts down to the attack (sound 0x54 every 10 frames). Then fires two linked shots,
// one at each hero: two 0x4026 muzzle parts, and two 0x4025 shots with an 11-node
// trail each, whose targets go into gPairShotTargetX/EB8/EC0; param9C (PairShotPattern)
// picks which shots fly past their hero instead of hitting.
void countdown_spawn_pair_link(struct Actor *obj)
{
    struct Actor *muzzleA;
    struct Actor *muzzleB;
    struct Actor *shotA;
    struct Actor *shotB;
    struct Actor *heroA;
    struct Actor *heroB;
    struct SpriteNode *node;
    struct SpriteNode *prev;
    s32 originX;
    s32 originY;
    s32 edgeYA;
    s32 edgeYB;
    s32 i;

    obj->dx--;
    if (obj->dx <= 0)
    {
        set_slot_value(0x54, -1);
        obj->dx = 10;
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        set_slot_value(0x10B, -1);
        place_effect_at_base(obj, 0x29CA);

        muzzleA = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4026, obj->posX / 0x100 - 0x1A, obj->posY / 0x100 + 4,
                            obj->posZ / 0x100 + 0x57, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        muzzleB = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4026, obj->posX / 0x100 - 0xE, obj->posY / 0x100 + 5,
                            obj->posZ / 0x100 + 0x5A, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = muzzleA;
        muzzleA->child = muzzleB;
        ((struct Bf8_0_1 *)&muzzleA->flags)->f = 1;
        muzzleA->drawGroup = 0;
        ((struct Bf8_0_1 *)&muzzleB->flags)->f = 1;
        muzzleB->drawGroup = 0;
        muzzleA->state = (void (*)(struct Actor *))(void (*)(struct Actor *))remove_if_no_child;
        muzzleB->state = (void (*)(struct Actor *))(void (*)(struct Actor *))remove_if_no_child;

        heroA = &gWorld->slots[HERO_SLOT_A]->body;
        heroB = &gWorld->slots[HERO_SLOT_B]->body;
        // Where the lines from the muzzle to each hero cross the left edge x = -0x1000.
        originX = obj->posX - 0x1A00;
        originY = obj->posY + 0x500;
        edgeYA = (heroA->part->targetY - originY) * (-0x1000 - originX) / (heroA->part->targetX - originX) + originY;
        edgeYB = (heroB->part->targetY - originY) * (-0x1000 - originX) / (heroB->part->targetX - originX) + originY;

        switch (obj->param9C)
        {
        case PAIR_SHOT_PAST_A:
            gPairShotTargetX[0] = -0x1000;
            gPairShotTargetY[0] = edgeYA;
            gPairShotTargetH[0] = 0x800;
            gPairShotTargetX[1] = heroB->part->targetX;
            gPairShotTargetY[1] = heroB->part->targetY;
            gPairShotTargetH[1] = heroB->part->targetH;
            break;
        case PAIR_SHOT_PAST_B:
            gPairShotTargetX[0] = heroA->part->targetX;
            gPairShotTargetY[0] = heroA->part->targetY;
            gPairShotTargetH[0] = heroA->part->targetH;
            gPairShotTargetX[1] = -0x1000;
            gPairShotTargetY[1] = edgeYB;
            gPairShotTargetH[1] = 0x1000;
            break;
        case PAIR_SHOT_PAST_BOTH:
            gPairShotTargetX[0] = -0x1000;
            gPairShotTargetY[0] = edgeYA;
            gPairShotTargetH[0] = 0x800;
            gPairShotTargetX[1] = -0x1000;
            gPairShotTargetY[1] = edgeYB;
            gPairShotTargetH[1] = 0x1000;
            break;
        default:
            gPairShotTargetX[0] = heroA->part->targetX;
            gPairShotTargetY[0] = heroA->part->targetY;
            gPairShotTargetH[0] = heroA->part->targetH;
            gPairShotTargetX[1] = heroB->part->targetX;
            gPairShotTargetY[1] = heroB->part->targetY;
            gPairShotTargetH[1] = heroB->part->targetH;
            break;
        }

        shotA = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4025, obj->posX / 0x100 - 0x1A, obj->posY / 0x100 + 5,
                          obj->posZ / 0x100 + 0x57, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        muzzleB->child = shotA;
        shotA->dx = 0;
        ((struct Bf8_0_1 *)&shotA->flags)->f = 1;
        shotA->targetX = shotA->baseX;
        shotA->targetY = shotA->baseY;
        shotA->targetZ = shotA->baseZ;
        shotA->drawGroup = 0;
        ((struct Bf8_1_2 *)&shotA->mode)->f = 3;
        shotA->owner = obj->owner;
        attach_sprite(shotA, &shotA->nodes);
        prev = (struct SpriteNode *)&shotA->nodes;
        for (i = 0; i < 11; i++)
        {
            node = alloc_node_at(shotA);
            prev->next = node;
            prev = node;
        }
        prev->next = NULL;
        shotA->param9C = 0;
        shotA->paramA0 = obj->param9C;
        shotA->state = (void (*)(struct Actor *))spawn_child_4025_adopt;

        shotB = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4025, obj->posX / 0x100 - 0xE, obj->posY / 0x100 + 6,
                          obj->posZ / 0x100 + 0x5A, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        shotA->child = shotB;
        shotB->dx = 0;
        ((struct Bf8_0_1 *)&shotB->flags)->f = 1;
        shotB->targetX = shotB->baseX;
        shotB->targetY = shotB->baseY;
        shotB->targetZ = shotB->baseZ;
        shotB->drawGroup = 0;
        ((struct Bf8_1_2 *)&shotB->mode)->f = 3;
        shotB->owner = obj->owner;
        attach_sprite(shotB, &shotB->nodes);
        prev = (struct SpriteNode *)&shotB->nodes;
        for (i = 0; i < 11; i++)
        {
            node = alloc_node_at(shotB);
            prev->next = node;
            prev = node;
        }
        prev->next = NULL;
        shotB->param9C = 1;
        shotB->paramA0 = obj->param9C;
        shotB->state = (void (*)(struct Actor *))spawn_child_4025_adopt;

        gShotDirCos[1] = 0;
        gShotDirCos[0] = 0;
        gShotDirSin[1] = 0;
        gShotDirSin[0] = 0;
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))timer2_anim_d;
    }
}


struct Actor;

struct ScrollNode
{
    struct ScrollNode *next;
    s32 value;
};

struct SpriteDesc
{
    u8 filler0[0xC];
    u8 order;
};


struct EntryBits12
{
    u8 b0 : 1;
    u8 b12 : 2;
    u8 rest : 5;
};

struct EntryBit4
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 high3 : 3;
};

extern u8 gModeCounter;
extern u32 gSpotSide;
extern u8 gPartnerSlotIndex;
extern struct LinkShot *gLinkShotTarget;
extern u32 gPartnerShotPtr;
extern s32 gLinkOffsetX[];
extern s32 gLinkOffsetH[];



/* Ends a pair link (see link_actor_pair_start). Counts down the shot's link timer; when it runs out, the
   shot's timer is reset and the link is held until the shot has no child. Then restores the saved states of
   both heroes and their child chains and clears the shot's callback. */
void unlink_actor_pair(struct LinkShot *shot)
{
    s32 timeLeft;
    u16 *linkTimer;
    struct LinkShot *bodyA;
    struct LinkShot *bodyB;
    struct LinkShot *child;
    register u32 zero asm("r6");

    linkTimer = &shot->timer2;
    timeLeft = *linkTimer - 1;
    zero = 0;
    *linkTimer = timeLeft;
    if ((s16)timeLeft <= 0)
    {
        set_slot_value(0x54, -1);
        *linkTimer = 0xA;
    }
    if (shot->child != 0)
        return;
    set_slot_fields(1, 0xFF, 0);
    ((u8 *)((s32 *)gWorld->focus24C))[0x770] = zero;
    bodyA = (struct LinkShot *)((u8 *)((struct LinkShot *)gWorld->slots[HERO_SLOT_A]) + 8);
    bodyB = (struct LinkShot *)((u8 *)((struct LinkShot *)gWorld->slots[HERO_SLOT_B]) + 8);
    if (bodyA->callback == actor_link_anim_steps)
    {
        bodyA->callback = gBodyACallbackSave;
        ((struct EntryBit4 *)&bodyA->entry->flags)->bit4 = 0;
    }
    if (bodyB->callback == actor_link_anim_steps)
    {
        bodyB->callback = gBodyBCallbackSave;
        ((struct EntryBit4 *)&bodyB->entry->flags)->bit4 = 0;
    }
    gChildCallbackCountA = zero;
    gChildCallbackCountB = zero;
    child = bodyA->child;
    while (child != 0)
    {
        if (child->callback == actor_link_anim_steps)
        {
            ((struct EntryBit4 *)&child->entry->flags)->bit4 = 0;
            child->callback = gChildCallbackStackA[gChildCallbackCountA++];
        }
        child = child->child;
    }
    child = bodyB->child;
    while (child != 0)
    {
        if (child->callback == actor_link_anim_steps)
        {
            ((struct EntryBit4 *)&child->entry->flags)->bit4 = 0;
            child->callback = gChildCallbackStackB[gChildCallbackCountB++];
        }
        child = child->child;
    }
    shot->callback = 0;
}

// State of a fired pair shot (mode: which hero it flies at, unkA0: the PairShotPattern): moves
// it on, then spawns a second 0x4025 at the shot's target that takes over the shot's index,
// pattern, owner and child list and checks for 30 frames whether its hero is hit
// (link_actor_if_free); for a shot that flies past its hero, it sets the new object's unk10 to
// 0x10000. The shot then runs ramp_values_then_remove for 40 frames.
void spawn_child_4025_adopt(struct LinkShot *obj)
{
    struct ActorPart *parent;
    struct LinkShot *parentBody;
    struct LinkShot *hitCheck;

    obj->timer2 += 0x400;
    update_positions_to_target(obj);
    parent = obj->mainObj;
    parentBody = (struct LinkShot *)&parent->body;
    hitCheck = (struct LinkShot *)obj_spawn((struct PoolObj *)parent, 0x4025, gPairShotTargetX[obj->mode] / 0x100, gPairShotTargetY[obj->mode] / 0x100,
                         gPairShotTargetH[obj->mode] / 0x100, 0, 1);
    sprite_set_action((struct SpriteObj *)hitCheck, 1, 0, 0);
    hitCheck->unk74 = 0xFF;
    {
        u32 flags = hitCheck->flags79;

        hitCheck->flags79 = flags | 1;
    }
    {
        u32 flags = hitCheck->flags76;

        hitCheck->flags76 = flags | 6;
    }
    hitCheck->owner = parentBody->owner;
    hitCheck->unk6C = parentBody->unk6C;
    ((struct ObjFlags77 *)hitCheck)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)hitCheck)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
    ((struct EntryBits12 *)&hitCheck->entry->flags)->b12 = 0;
    hitCheck->callback = link_actor_if_free;
    hitCheck->timer = 30;
    hitCheck->child = obj->child;
    hitCheck->mode = obj->mode;
    hitCheck->unkA0 = obj->unkA0;
    hitCheck->child = obj->child;
    obj->child = hitCheck;
    obj->timer = 40;
    if (obj->mode == 0)
    {
        if (obj->unkA0 == PAIR_SHOT_PAST_A || obj->unkA0 == PAIR_SHOT_PAST_BOTH)
            hitCheck->unk10 = 0x10000;
    }
    else
    {
        switch (obj->unkA0)
        {
        case PAIR_SHOT_PAST_B:
        case PAIR_SHOT_PAST_BOTH:
            hitCheck->unk10 = 0x10000;
            break;
        }
    }
    obj->callback = ramp_values_then_remove;
}

static inline s32 scale_by_18(s32 h)
{
    return ((h << 3) + h) << 1;
}

/* State of a pair shot after it hit: keeps moving it on and counts its timer down; over the last
 * 18 frames it shrinks the impact sprite to nothing by writing its OAM affine matrix (in the
 * current half of the shadow OAM at gSys + 0x80) as the shot's base matrix (gShotDirCos:
 * PA/PD, gShotDirSin: PB/-PC) times 18 / timer, and releases the shot on its last frame. */
void ramp_values_then_remove(struct LinkShot *obj)
{
    s32 left;
    s32 pa;
    s32 pb;
    u32 bufOffset;
    u16 *oam;
    s32 pc;

    update_positions_to_target(obj);
    left = obj->timer - 1;
    obj->timer = left;
    if ((s16)left <= 18)
    {
        pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scale_by_18(gShotDirCos[obj->mode]), (s16)obj->timer);
        pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scale_by_18(gShotDirSin[obj->mode]), (s16)obj->timer);
        /* gSys[0x888] bit 3 picks the shadow OAM half; each affine group is 0x20 bytes */
        bufOffset = gSys.oamBank << 10;
        oam = (u16 *)(((u8 *)&gSys) + 0x80 + bufOffset + (((u32)obj->desc->order << 27) >> 22));
        (void)*(volatile u16 *)&oam[3];
        oam[3] = pa;
        (void)*(volatile u16 *)&oam[7];
        oam[7] = pb;
        pc = -pb;
        (void)*(volatile u16 *)&oam[11];
        oam[11] = pc;
        (void)*(volatile u16 *)&oam[15];
        oam[15] = pa;
        if ((s16)obj->timer == 1)
            obj_release((struct PoolObj *)obj);
    }
}
/* State of the hit check a pair shot spawns (spawn_child_4025_adopt), for `timer` frames: hits
 * its hero (world slot 6 for mode 0, slot 7 for mode 1) through partner_link_update unless the
 * hero body's mode bit 7 is set. A shot that flies past its hero (PairShotPattern) hits only a hero
 * higher than 0x1000 (jumped into it), any other shot only a hero on the ground (height 0).
 * Releases itself once the timer runs out. */
void link_actor_if_free(struct LinkShot *obj)
{
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct LinkShot *bodyA;
    struct LinkShot *bodyB;
    s32 pattern;
    s32 left;

    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = (struct LinkShot *)&heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = (struct LinkShot *)&heroB->body;
    if (obj->mode == 0)
    {
        pattern = obj->unkA0;
        if (pattern == PAIR_SHOT_PAST_A || pattern == PAIR_SHOT_PAST_BOTH)
        {
            if ((heroA->body.mode & 0x80) || bodyA->unk18 <= 0x1000)
                goto count_down;
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)bodyA, 0xFF);
            goto count_down;
        }
        if ((heroA->body.mode & 0x80) || bodyA->unk18 != 0)
            goto count_down;
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)bodyA, 0xFF);
        goto count_down;
    }
    pattern = obj->unkA0;
    switch (pattern)
    {
    case PAIR_SHOT_PAST_B:
    case PAIR_SHOT_PAST_BOTH:
        if ((heroB->body.mode & 0x80) || bodyB->unk18 <= 0x1000)
            goto count_down;
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)bodyB, 0xFF);
        goto count_down;
    default:
        goto hits_on_ground;
    }
hits_on_ground:
    if (!(bodyB->flags76 & 0x80) && bodyB->unk18 == 0)
        partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)bodyB, 0xFF);
count_down:
    left = obj->timer;
    obj->timer = left - 1;
    if ((s16)left <= 0)
        obj_release((struct PoolObj *)obj);
}

/* Aims a pair shot at its target (gPairShotTargetX/EB8/EC0, 1/256 px, indexed by mode): stores the unit
 * direction to it (cos and sin scaled by 256) in gShotDirCos/ECC and in the shot's affine group in
 * the shadow OAM, then spreads the shot's path nodes evenly along the line to the target. A node
 * left of the screen edge (x < -8 px) is parked at x = 0x10000. The return value is never set. */
s32 update_positions_to_target(struct LinkShot *obj)
{
    struct PathNode *node;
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
    s32 negSin;
    u16 *oam;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 weight;

    fromX = obj->unk84 / 0x100;
    fromY = obj->unk88 / 0x100;
    fromH = obj->unk8C / 0x100;
    if (obj->child != NULL)
    {
        toX = gPairShotTargetX[obj->mode] / 0x100;
        toY = gPairShotTargetY[obj->mode] / 0x100;
        toH = gPairShotTargetH[obj->mode] / 0x100;
    }
    else
    {
        toX = gPairShotTargetX[obj->mode] / 0x100;
        toY = gPairShotTargetY[obj->mode] / 0x100;
        toH = gPairShotTargetH[obj->mode] / 0x100;
    }
    offset_three_words_camera(&fromX, &fromY, &fromH, 0);
    offset_three_words_camera(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 8, dist);
    sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 8, dist);
    gShotDirCos[obj->mode] = cosScaled;
    gShotDirSin[obj->mode] = sinScaled;
    oam = (u16 *)(((u8 *)&gSys) + 0x80 + (gSys.oamBank << 10) + (((u32)obj->desc->order << 27) >> 22));
    (void)*(volatile u16 *)&oam[3];
    oam[3] = cosScaled;
    (void)*(volatile u16 *)&oam[7];
    oam[7] = sinScaled;
    negSin = -sinScaled;
    (void)*(volatile u16 *)&oam[11];
    oam[11] = negSin;
    (void)*(volatile u16 *)&oam[15];
    oam[15] = cosScaled;

    startX = obj->unk84;
    startY = obj->unk88;
    startH = obj->unk8C;
    {
        s32 endX = gPairShotTargetX[obj->mode];
        s32 endY = gPairShotTargetY[obj->mode];
        s32 endH = gPairShotTargetH[obj->mode];
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        /* the object's own position (unk10, unk14, unk18) is the list head; the nodes follow in obj->list */
        for (node = (struct PathNode *)&obj->list, weight = 1; node != NULL; node = node->next, weight += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsX * weight, 0x1A);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsY * weight, 0x1A);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsH * weight, 0x1A);
            if (node->x / 0x100 < -8)
                node->x = 0x10000;
        }
    }
    return pathLength;
}

/* Once the object's animation is done (entry flag 8): starts action 0x14, spawns effect 0x29DB at
 * it and spawns child 0x402B (0x10 to the left, 2 below and 0x50 above it, mirrored like it). The
 * child starts moving (speed 0x200) to the owner's main object's target (0xD8/0xDC) at height
 * 0xC000 and goes on with init_timer_slot; then sets slot 0x86 and goes on with
 * anim0_clear_cb_if_active_c. */
void set_anim_14_spawn_child(struct LinkShot *obj)
{
    struct LinkShot *child;

    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x14, 0, 0);
        /* unk38/unk3C/unk40: position, 24.8 fixed point; entry->unk11 bit 6: mirrored */
        effect_spawn_at(0x29DB, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        child = (struct LinkShot *)obj_spawn((struct PoolObj *)obj->mainObj, 0x402B, obj->unk38 / 0x100 - 0x10, obj->unk3C / 0x100 + 2,
                          obj->unk40 / 0x100 + 0x50, ((struct PoseBits6 *)&obj->entry->unk11)->bit6, 1);
        obj->child = child;
        ((struct EntryBit4 *)&child->flags78)->high3 = 4;
        ((struct ObjFlags77 *)child)->bit6 = 0;
        ((struct ObjFlags77 *)child)->bit5 = 0;
        child->unk68 = (void (*)(struct LinkShot *))on_arrive;
        child->unk6C = obj->unk6C;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->unk58 = (void *)actor_link_anim_minus1;
        child->unk60 = (void (*)(struct LinkShot *))slot_step_or_remove;
        /* where the child flies to */
        child->unk84 = obj->owner->mainObj->targetX;
        child->unk88 = obj->owner->mainObj->targetY;
        child->unk8C = 0xC000;
        ((struct Flags79Bits *)&child->flags79)->bit5 = 1;
        child->unk7C = 0x200;
        child->unk7A = 0;
        start_motion((struct MotionObj *)child);
        child->unk74 = obj->unk74;
        child->callback = init_timer_slot;
        child->timer2 = 0;
        set_slot_value(0x86, -1);
        obj->callback = anim0_clear_cb_if_active_c;
    }
}

/* Falling state of the shot set_anim_14_spawn_child spawns: every 16 frames (unk8C) puts effect
 * 0x29E8 on the ground below it, speeds its fall (mode, +0x4C a frame up to 0x200) and lowers it
 * (unk18). Once it is down to 0x20 it hits: the owner's partner link is applied with the main
 * object's unk124 cut by 51/256 for each time it was knocked back (unkB2, at least 0), then
 * unk124 goes back to 0x100, sound 0x3B and effect 0x2A0C play and it is removed next frame. */
void tick_mode_and_remove_when_low(struct LinkShot *shot)
{
    s32 count;
    s32 cut;

    count = shot->unk8C - 1;
    shot->unk8C = count;
    if (count <= 0)
    {
        effect_spawn_at(0x29E8, shot->unk38 / 0x100, shot->unk3C / 0x100, 0, (struct Actor *)shot);
        shot->unk8C = 0x10;
    }
    shot->mode += 0x4C;
    if ((s32)shot->mode > 0x200)
    {
        shot->mode = 0x200;
    }
    shot->unk18 = shot->unk18 - shot->mode;
    if ((s32)shot->unk18 <= 0x2000)
    {
        obj_list_remove((struct SpriteObj *)shot);
        /* cut = hits * 51 */
        cut = ((s32)shot->unkB2 << 1) + shot->unkB2;
        cut = cut + (cut << 4);
        if (cut <= 0x100)
        {
            shot->mainObj->unk124 = 0x100 - cut;
        }
        else
        {
            shot->mainObj->unk124 = 0;
        }
        partner_link_update((struct PartnerObj *)shot, (struct PartnerObj *)shot->owner, 0xFF);
        set_slot_value(0x3B, -1);
        shot->mainObj->unk124 = 0x100;
        effect_spawn_at(0x2A0C, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
        shot->callback = remove_object_b;
    }
}

/*
 * Hit handler (unk60) of the shot set_anim_14_spawn_child spawns. lookup_slot decides whether the
 * hero that touched it faces it; if not, its result (1 or -1) is returned unchanged. Otherwise the
 * hero knocks the shot back up (vertical speed -0x700, falling in tick_mode_and_remove_when_low)
 * with spark 0x29F1. Once the hit timer has run out, each hit also counts in unkB2 and shrinks the
 * shot (sprites 0x402C, 0x402D, 0x402E); the fourth one bursts it (effect 0x2A32, sound 0x3B)
 * and releases it, returning 0. Returns -1 while it lives on.
 */
s32 slot_step_or_remove(struct LinkShot *shot, struct Actor *hero)
{
    s32 result;
    s32 t;

    result = lookup_slot(shot, hero);
    if (result != 0)
        return result;
    t = shot->timer - 1;
    shot->timer = t;
    if ((s16)t <= 0)
    {
        shot->timer = 1;
        shot->unkB2++;
        switch ((s16)shot->timer2)
        {
        case 0:
            sprite_set_action((struct SpriteObj *)shot, 0, 0x402C, 0);
            effect_spawn_at(0x29F1, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
            break;
        case 1:
            sprite_set_action((struct SpriteObj *)shot, 0, 0x402D, 0);
            effect_spawn_at(0x29F1, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
            break;
        case 2:
            sprite_set_action((struct SpriteObj *)shot, 0, 0x402E, 0);
            effect_spawn_at(0x29F1, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
            break;
        default:
            effect_spawn_at(0x2A32, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
            obj_release((struct PoolObj *)shot);
            set_slot_value(0x3B, -1);
            return 0;
        }
        shot->timer2++;
    }
    else
    {
        effect_spawn_at(0x29F1, shot->unk38 / 0x100, shot->unk3C / 0x100, shot->unk40 / 0x100, (struct Actor *)shot);
    }
    shot->mode = -0x700;
    shot->callback = tick_mode_and_remove_when_low;
    return -1;
}

/* Every 0x50 frames (mode counts the frames down) while volleys are left (timer, set to 6 by
 * anim16_timer6_mode0): plays sound 0xD5, spawns effect 0x2A61 at the object and spawns child
 * 0x402F (0x10 to the left, 2 below and 0x30 above it, mirrored like it), pushed onto the object's
 * child list, which goes on with set_anim1_mode4. With none left: starts action 0x17 and goes on
 * with anim0_clear_cb_if_active_b. */
void timer_spawn_child_402f(struct LinkShot *obj)
{
    s32 t;
    struct LinkShot *child;

    t = obj->mode - 1;
    obj->mode = t;
    if (t <= 0)
    {
        obj->mode = 0x50;
        t = obj->timer - 1;
        obj->timer = t;
        if ((s16)t >= 0)
        {
            set_slot_value(0xD5, -1);
            /* unk38/unk3C/unk40: position, 24.8 fixed point; entry->unk11 bit 6: mirrored */
            effect_spawn_at(0x2A61, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
            child = (struct LinkShot *)obj_spawn((struct PoolObj *)obj->mainObj, 0x402F, obj->unk38 / 0x100 - 0x10, obj->unk3C / 0x100 + 2,
                              obj->unk40 / 0x100 + 0x30, ((struct PoseBits6 *)&obj->entry->unk11)->bit6, 1);
            child->child = obj->child;
            obj->child = child;
            ((struct EntryBit4 *)&child->flags78)->high3 = 1;
            ((struct ObjFlags77 *)child)->bit6 = 0;
            ((struct ObjFlags77 *)child)->bit5 = 0;
            child->unk68 = (void (*)(struct LinkShot *))on_arrive;
            child->unk6C = obj->unk6C;
            child->owner = obj->owner;
            child->unk74 = obj->unk74;
            child->callback = set_anim1_mode4;
            child->unkB2 = 0x1111;
            child->timer = 3;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0x17, 0, 0);
            obj->callback = anim0_clear_cb_if_active_b;
        }
    }
}

// Counts mode down. At zero: while timer is left, plays action 2 and picks a new random spot
// (random_spawn_pos); when timer runs out, picks one of the two heroes (world slots 6/7), starting
// at a random one and taking the first whose body's part has hp left (hero 0 if none in 3 tries),
// plays action 3 + hero and snaps to that hero (snap_to_world_slot). Plays sound slot 0x119 either way.
void pick_side_random_then_anim(struct LinkShot *obj)
{
    u8 tries;
    u8 hero;

    if ((s32)--obj->mode <= 0)
    {
        obj->timer--;
        if ((s16)obj->timer > 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->callback = random_spawn_pos;
        }
        else
        {
            tries = 0;
            hero = mt19937_next() & 1;
            do
            {
                tries = (u8)(tries + 1);
                hero = (u8)(hero + 1);
                hero &= 1;
            } while (gWorld->slots[hero + 6]->body.part->hp == 0 && tries <= 2);
            if (tries > 2)
                hero = 0;
            obj->phase = hero;
            sprite_set_action((struct SpriteObj *)obj, hero + 3, 0, 0);
            obj->callback = snap_to_world_slot;
        }
        set_slot_value(0x119, -1);
    }
}
/* Counts the object's timer down; when it runs out, the object becomes a scroll sprite: it spawns
 * child sprite 0x4030 at its position (2 pixels above it), links the child into its child list, and
 * gives the child a sprite node and three scroll nodes. */
void spawn_child_4030_with_nodes(struct LinkShot *obj)
{
    s32 remaining;
    u16 *wait;
    struct LinkShot *child;
    struct SpriteNode *node;
    struct ScrollNode **slot;
    s32 i;

    wait = &obj->timer;
    remaining = *wait - 1;
    *wait = remaining;
    if ((s16)remaining <= 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->unk58 = (void *)destroy_sprite_entry;
        obj->unk60 = (void (*)(struct LinkShot *))slot_place_and_move;
        child = (struct LinkShot *)obj_spawn((struct PoolObj *)obj->mainObj, 0x4030, obj->unk38 / 0x100, obj->unk3C / 0x100 - 2,
                          obj->unk40 / 0x100, ((struct PoseBits6 *)&obj->entry->unk11)->bit6, 1);
        sprite_set_action((struct SpriteObj *)child, obj->phase, 0, 0);
        child->child = obj->child;
        obj->child = child;
        ((struct Flags79Bit0 *)&child->flags79)->bit0 = 1;
        child->unk74 = obj->unk74;
        child->callback = scroll_queue_and_cull;
        child->unkB2 = 0x2222;
        slot = (struct ScrollNode **)&child->list;
        node = sprite_node_take();
        child->desc = (struct SpriteDesc *)node;
        node->unk4 = child->entry;
        node->unk8 = slot;
        node->lo5 = gWorld->affine.bits.affineNext--;
        for (i = 0; i < 3; i++)
        {
            *slot = (struct ScrollNode *)sprite_node_alloc(child->unk10, child->unk14, child->unk18);
            slot = &(*slot)->next;
        }
        *slot = 0;
        obj->callback = scroll_and_cull;
    }
}

/* Starts a link shot from obj: once the shot is in the list (lookup_slot), it's removed from the
   previous shot's children, placed at the main object's position and aimed at a sprite picked at
   random from the other slots (gLinkShotTarget). Its callback flies it there. */
u32 slot_place_and_move(struct LinkShot *obj, u32 other)
{
    s32 speed = 0x200;
    u32 found;
    u32 rnd;
    s32 i;
    s32 pick;
    s32 slotBase;
    s32 walkSlot;
    s32 walkActive;
    s32 idx;
    s32 zero;
    struct ActorPart *part;
    struct LinkShot *child;
    struct ActorPart *walk;
    s32 *posX;
    s32 *posY;
    u8 *flags79;
    u16 *velY;
    u16 *velX;
    s32 *posH;
    u16 *wait;

    found = lookup_slot(obj, (struct Actor *)other);
    if (found != 0)
        return found;
    gPartnerShotPtr = other;
    if (((struct LinkShot *)other)->mainObj->slot == -1)
        gPartnerSlotIndex = found;
    else
        gPartnerSlotIndex = 1;
    child = (struct LinkShot *)obj->mainObj->body.child;
    posX = &obj->unk84;
    posY = &obj->unk88;
    posH = &obj->unk8C;
    flags79 = &obj->flags79;
    velX = &obj->unk7C;
    velY = &obj->unk7A;
    wait = &obj->timer;
    while (child != 0)
    {
        if (child->unkB2 == 0x2222)
            obj_release((struct PoolObj *)child);
        child = child->child;
    }
    effect_spawn_at(0x2A6E, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    rnd = mt19937_next();
    pick = rnd & 3;
    gLinkShotTarget = 0;
    walk = obj->mainObj->link;
    slotBase = obj->mainObj->slot;
    for (i = 0; i < pick + 1; i++)
    {
        do
        {
            walk = walk->link;
            walkSlot = walk->slot;
            walkActive = walk->hp;
        } while (walkActive == 0 || walkSlot == slotBase + 1);
    }
    gLinkShotTarget = (struct LinkShot *)&walk->body;
    idx = ((u32)(walkSlot - slotBase) << 24) >> 22;
    part = obj->mainObj;
    *posX = part->targetX + (gLinkOffsetX[idx >> 2] << 8);
    *posY = part->targetY;
    *posH = part->targetH + (gLinkOffsetH[idx >> 2] << 8);
    *flags79 |= 0x20;
    zero = 0;
    *velX = speed;
    *velY = zero;
    start_motion((struct MotionObj *)obj);
    *wait = 8;
    obj->callback = set_pose_halfword_and_link;
    return 0;
}

/*
 * Each frame of the shot's flight (slot_place_and_move aimed it at gLinkShotTarget): leaves trail
 * effect 0x2A86 every 8 frames and spins the sprite. When the move ends it hits the target
 * (resolve_contact_action, code 0x13 or 0x12 depending on the shooter's slot), plays sound 0xCC,
 * spawns impact effect 0x2A76 and removes itself.
 */
void set_pose_halfword_and_link(struct LinkShot *obj)
{
    struct LinkShot *target;
    u8 *shooter;

    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        effect_spawn_at(0x2A86, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        obj->timer = 8;
    }
    obj->entry->rotation += 0x1200;
    if (obj->target == 0)
    {
        shooter = (u8 *)gWorld->slots[gPartnerSlotIndex + 6] + 8;
        if (gLinkShotTarget != NULL)
        {
            target = gLinkShotTarget;
            resolve_contact_action((struct PartnerObj *)shooter, (struct PartnerObj *)target, target->unk10 / 0x100, target->unk18 / 0x100,
                                   (((struct LinkShot *)shooter)->mainObj->slot != -1) ? 0x13 : 0x12);
        }
        set_slot_value(0xCC, -1);
        effect_spawn_at(0x2A76, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        obj->callback = remove_object;
    }
}

/*
 * Once the current animation ends (entry flag 8): action 0x10, sound 0x114 and effect 0x2A94, then
 * spawns object 0x4028 16 px left of, 2 px behind and 64 px above this one as its first child. The
 * child moves (speed 0x300) to one of two spots picked at random; the pick stays in gSpotSide
 * (0: 120,128 / 1: 112,96, both at height 40) and chooses the animations that follow.
 */
void set_anim_10_spawn_child_random(struct LinkShot *obj)
{
    struct LinkShot *child;
    u32 side;

    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        set_slot_value(0x114, -1);
        effect_spawn_at(0x2A94, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        child = (struct LinkShot *)obj_spawn((struct PoolObj *)obj->mainObj, 0x4028, obj->unk38 / 0x100 - 16, obj->unk3C / 0x100 + 2,
                          obj->unk40 / 0x100 + 64, ((struct PoseBits6 *)&obj->entry->unk11)->bit6, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct Flags79Bit0 *)&child->flags79)->bit0 = 1;
        child->unk74 = obj->unk74;
        child->callback = finish_when_no_target;
        ((struct ObjFlags77 *)child)->bit6 = 0;
        ((struct ObjFlags77 *)child)->bit5 = 0;
        child->unk68 = (void (*)(struct LinkShot *))on_arrive;
        child->unk6C = obj->unk6C;
        child->owner = obj->owner;
        side = mt19937_next() & 1;
        gSpotSide = side;
        if (side == 0)
        {
            child->unk84 = 0x7800;
            child->unk88 = 0x8000;
            child->unk8C = 0x2800;
        }
        else
        {
            child->unk84 = 0x7000;
            child->unk88 = 0x6000;
            child->unk8C = 0x2800;
        }
        ((struct Flags79Bits *)&child->flags79)->bit5 = 1;
        child->unk7C = 0x300;
        child->unk7A = 0;
        start_motion((struct MotionObj *)child);
        obj->callback = anim0_clear_cb_if_active;
    }
}

/*
 * Once the object has lost its target (target == 0): plays effect 0x2A9D at its position,
 * switches to action 0 (sprite 0x4029) and clears its callback. Sets its height to 0x1800 (the
 * same on both sides of the gSpotSide spot check), sets the global gModeCounter (a mode
 * counter, see mode_counter_tick) to 1 and plays slot 0x55.
 */
void finish_when_no_target(struct LinkShot *obj)
{
    if (obj->target == 0)
    {
        effect_spawn_at(0x2A9D, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        sprite_set_action((struct SpriteObj *)obj, 0, 0x4029, 0);
        ((struct Flags79Bit0 *)&obj->flags79)->bit0 = 0;
        obj->flags78 = (obj->flags78 & 0x1F) | 0x20;
        if (gSpotSide == 0)
            obj->unk18 = 0x1800;
        else
            obj->unk18 = 0x1800;
        obj->callback = 0;
        gModeCounter = 1;
        set_slot_value(0x55, -1);
    }
}

/* Once the current animation has finished: back to action 0 (sprite 0x4029) and one hop fewer
 * (unkA0). While hops are left it switches sides (mode) and moves at speed 0x300 to that side's
 * point, 24 px up: side 0 (120, 128) px, side 1 (112, 96) px; sound 0xD7, then
 * set_cb_if_no_target waits for the arrival. With no hops left the object stops (no callback). */
void toggle_mode_until_timer_done(struct LinkShot *obj)
{
    s32 hopsLeft;

    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0x4029, 0);
        hopsLeft = obj->unkA0 - 1;
        obj->unkA0 = hopsLeft;
        if (hopsLeft > 0)
        {
            obj->mode = (obj->mode + 1) & 1;
            if (obj->mode == 0)
            {
                obj->unk84 = 0x7800;
                obj->unk88 = 0x8000;
                obj->unk8C = 0x1800;
            }
            else
            {
                obj->unk84 = 0x7000;
                obj->unk88 = 0x6000;
                obj->unk8C = 0x1800;
            }
            /* unk84/88/8C are an absolute point, not an offset */
            ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
            obj->unk7C = 0x300; /* speed */
            obj->unk7A = 0;
            start_motion((struct MotionObj *)obj);
            obj->callback = set_cb_if_no_target;
            set_slot_value(0xD7, -1);
        }
        else
        {
            obj->callback = 0;
        }
    }
}
/*
 * Spawns object 0x4059 16 px left of, 4 px behind and 56 px above this one as its first child and
 * sends it (speed 0x400) to the ground at spot `phase` of a line of spots from (64, 80) px, each
 * 4.8 px further left and 11.2 px further down; on side 1 (gSpotSide) the line runs backwards
 * (5 - phase). On arrival the child plays action 1 (start_anim1_if_no_target).
 */
void spawn_child_4059_moving(struct LinkShot *obj)
{
    s32 stepX;
    s32 stepY;
    s32 spot;
    s32 destX;
    s32 destY;
    struct LinkShot *child;

    spot = obj->phase;
    if (gSpotSide != 0)
    {
        spot = 5 - spot;
    }
    stepX = -0x4CC;
    stepY = 0xB33;
    destX = (stepX * spot) + 0x4000;
    destY = spot;
    destY = (destY * stepY) + 0x5000;
    child = (struct LinkShot *)obj_spawn((struct PoolObj *)obj->mainObj, 0x4059, (obj->unk38 / 0x100) - 16, (obj->unk3C / 0x100) + 4,
                      (obj->unk40 / 0x100) + 56, ((struct PoseBits6 *)&obj->entry->unk11)->bit6, 1);
    child->child = obj->child;
    obj->child = child;
    ((struct EntryBit4 *)&child->flags78)->high3 = 1;
    child->unk74 = obj->unk74;
    child->callback = start_anim1_if_no_target;
    child->unk84 = destX;
    child->unk88 = destY;
    child->unk8C = 0;
    ((struct Flags79Bits *)&child->flags79)->bit5 = 1;
    child->unk7C = 0x400;
    child->unk7A = 0;
    start_motion((struct MotionObj *)child);
    ((struct ObjFlags77 *)child)->bit6 = 0;
    ((struct ObjFlags77 *)child)->bit5 = 0;
    child->unk68 = (void (*)(struct LinkShot *))on_arrive;
    child->unk6C = obj->unk6C;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);
}

/*
 * Once the current animation ends: plays action 0x11 and waits in mode_counter_tick. Its child (if
 * any) flies at speed 0x300 to 28 px right of the owner's main object (unk84/88/8C: destination,
 * flags79 bit 5: moving); timer2 says whether that object has a slot (slot != -1), and on arrival
 * the child goes on with start_timer_anim4. With no child the callback is cleared.
 */
void start_child_at_main(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
        obj->callback = mode_counter_tick;
        obj->mode = 0;
        if (obj->child == 0)
        {
            obj->callback = 0;
        }
        else
        {
            struct LinkShot *child = obj->child;
            struct ActorPart *mainObj;

            child->unk84 = (mainObj = obj->owner->mainObj)->targetX + 0x1C00;
            child->unk88 = mainObj->targetY;
            child->unk8C = 0;
            {
                u32 flags = child->flags79;

                child->flags79 = flags | 0x20;
            }
            child->unk7C = 0x300;
            child->unk7A = 0;
            start_motion((struct MotionObj *)child);
            if (obj->owner->mainObj->slot == -1)
                child->timer2 = 0;
            else
                child->timer2 = 1;
            child->callback = start_timer_anim4;
        }
    }
}

/* After `timer` more animation loops at the owner's main object: leaves the active object list,
 * goes back to action 0 and flies (speed 0x300) back to the side spot it came from, 24 px up
 * (side gSpotSide: 0 = (120, 128) px, 1 = (112, 96) px); end_without_target waits for the arrival. */
void timer_reset_pos_and_cb(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            obj_list_remove((struct SpriteObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            if (gSpotSide == 0)
            {
                obj->unk84 = 0x7800;
                obj->unk88 = 0x8000;
                obj->unk8C = 0x1800;
            }
            else
            {
                obj->unk84 = 0x7000;
                obj->unk88 = 0x6000;
                obj->unk8C = 0x1800;
            }
            /* unk84/88/8C are an absolute point, not an offset */
            ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
            obj->unk7C = 0x300; /* speed */
            obj->unk7A = 0;
            start_motion((struct MotionObj *)obj);
            obj->callback = end_without_target;
        }
    }
}

/* Callback set by the shot's approach (see its caller): with no target left, the object stops calling
 * itself and sets its main object's body param9C to 2 and its heldItem byte to 2. */
void end_without_target(struct LinkShot *obj)
{
    if (obj->target == 0)
    {
        struct ActorPart *mainObj;

        obj->callback = 0;
        mainObj = obj->mainObj;
        mainObj->body.param9C = 2;
        mainObj->heldItem = 2;
    }
}

/* For an object with no target: plays sprite action 4 (0x4029), queues sound 0xE6, runs a 4-frame timer
 * that ends in timer_reset_pos_and_cb, joins the default object list, and sets check_and_place as its hook. */
void start_timer_anim4(struct LinkShot *obj)
{
    if (obj->target == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0x4029, 0);
        set_slot_value(0xE6, -1);
        obj->timer = 4;
        obj->callback = timer_reset_pos_and_cb;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->unk60 = (void (*)(struct LinkShot *))check_and_place;
    }
}

/* While the object's mode is set, advances the mode counter gModeCounter: mode 1 resets it to 0,
   any other mode counts it up. Then the object's callback is cleared. */
void mode_counter_tick(struct LinkShot *obj)
{
    if (obj->mode != 0)
    {
        if (obj->mode == 1)
            gModeCounter = 0;
        else
            gModeCounter++;
        obj->callback = 0;
    }
}

/* Called when a spawned child lands (spawn_child_4059_moving sets it as the callback). If the child is
 * not attached to a target, it plays action 1, hands over to remove_if_active and plays sound 0xAD. */
void start_anim1_if_no_target(struct LinkShot *obj)
{
    if (obj->target == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->callback = remove_if_active;
        set_slot_value(0xAD, -1);
    }
}

/* Callback while the object moves to its next hop: once it has reached its target (target 0),
 * it switches to set_anim_by_alt_flag for the side's animation. */
void set_cb_if_no_target(struct LinkShot *obj)
{
    if (obj->target == 0)
    {
        obj->callback = set_anim_by_alt_flag;
    }
}

/* Picks the animation by the side gSpotSide (chosen at random): action 2 on side 0, action 7 on
 * side 1, both with sprite 0x4029. Then set_anim_3_or_8 runs as the callback. */
void set_anim_by_alt_flag(struct LinkShot *obj)
{
    if (gSpotSide == 0)
        sprite_set_action((struct SpriteObj *)obj, 2, 0x4029, 0);
    else
        sprite_set_action((struct SpriteObj *)obj, 7, 0x4029, 0);
    obj->callback = set_anim_3_or_8;
}

/* Callback for a sprite that is done with its animation: once the entry's flag 8 is set (the sprite has
   finished), it plays action 0 and clears the callback. Does nothing while the flag is clear. */
void anim0_clear_cb_if_active(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = 0;
    }
}

/* Removes a sprite object from the active object list by releasing it. */
void remove_object(struct LinkShot *obj)
{
    obj_release((struct PoolObj *)obj);
}

/* Destroys a sprite entry: spawns effect 0x2A7E at its position (in whole pixels), links it to partner with
 * flag 0xFF, takes it off the list and releases it, then releases every child of its owner marked 0x2222.
 * Returns 0. */
u32 destroy_sprite_entry(struct LinkShot *obj, void *partner)
{
    struct LinkShot *child;

    effect_spawn_at(0x2A7E, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    partner_link_update((struct PartnerObj *)obj, partner, 0xFF);
    obj_list_remove((struct SpriteObj *)obj);
    obj_release((struct PoolObj *)obj);
    child = (struct LinkShot *)obj->mainObj->body.child;
    while (child != 0)
    {
        if (child->unkB2 == 0x2222)
            obj_release((struct PoolObj *)child);
        child = child->child;
    }
    return 0;
}

/* Scrolls the sprite up by 2.5 px and shifts its trail along: each node takes the y the node before it had
 * (the first takes the old y). Releases the sprite once its y reaches -40 px. */
void scroll_queue_and_cull(struct LinkShot *obj)
{
    struct ScrollNode *node;
    s32 carry = obj->unk10;

    obj->unk10 = carry - 0x280;
    node = obj->list;
    if (node != 0)
    {
        do
        {
            s32 prev = node->value;

            node->value = carry;
            carry = prev;
            node = node->next;
        } while (node != 0);
    }
    {
        s32 y = obj->unk10;

        if (y < 0)
            y += 0xFF;
        y >>= 8;
        if (y <= -0x28)
            obj_release((struct PoolObj *)obj);
    }
}

/* Scrolls the sprite 0x280 units left (8.8 fixed point) and releases it once its pixel x is -32 or less. */
void scroll_and_cull(struct LinkShot *obj)
{
    s32 posX = obj->unk10 + -0x280;

    obj->unk10 = posX;
    if (posX / 0x100 <= -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* For sprites whose entry has flag 8, places obj at an offset from its hero's
 * child body (heroes live in world slots 6 and 7), starts the animation for
 * the next phase and sets anim_from_phase_plus5 as its callback. */
void snap_to_world_slot(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        struct ActorPart *hero = gWorld->slots[obj->phase + 6]->body.part;

        obj->unk10 = hero->targetX + 0x3800;
        obj->unk14 = hero->targetY + 0x200;
        obj->unk18 = hero->targetH;
        sprite_set_action((struct SpriteObj *)obj, obj->phase + 8, 0, 0);
        obj->callback = anim_from_phase_plus5;
    }
}

/* If the sprite's entry has flag 8, draws a random position for it (X 32-224 px, Y 16-44 px, height 8-20 px,
 * in 8.8 fixed point), plays action 0 and sets its callback to set_anim1_mode4. */
void random_spawn_pos(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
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
        obj->unk10 = spawnX;
        obj->unk14 = spawnY;
        obj->unk18 = spawnH;
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = set_anim1_mode4;
    }
}

/* Once the entry's flag bit 8 is set, switches the sprite to action 1, sets its mode to 4 and hands
   over to pick_side_random_then_anim. */
void set_anim1_mode4(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->mode = 4;
        obj->callback = pick_side_random_then_anim;
    }
}

/* Once the sprite entry's animation has finished (its flags bit 0x08), plays sprite action 0 and clears
 * the callback, so the object stops running its per-frame callback. */
void anim0_clear_cb_if_active_b(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = 0;
    }
}

/* Callback that always returns -1. Set as the linked child's unk58 handler, where -1 means no animation. */
s32 actor_link_anim_minus1(void)
{
    return -1;
}

/* Releases a sprite object through obj_release; used as the shot's callback to remove it when it's done. */
void remove_object_b(struct LinkShot *obj)
{
    obj_release((struct PoolObj *)obj);
}

/* Timer hand-off, once the shot's target is 0: sets its mode and timer, then lets
 * tick_mode_and_remove_when_low run the countdown and remove it when it runs out. */
void init_timer_slot(struct LinkShot *obj)
{
    u32 target = obj->target;

    if (target == 0)
    {
        obj->mode = 0x100;
        obj->unk8C = 0x10;
        obj->timer = 1;
        obj->unkB2 = target;
        obj->callback = tick_mode_and_remove_when_low;
        set_slot_value(0x9C, -1);
    }
}

/* Once the entry's flag 8 is set, plays sprite action 0 and clears the callback so the sprite stops running it. */
void anim0_clear_cb_if_active_c(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = NULL;
    }
}

/* Counts down timer2; each time it runs out, sets slot 0x54 to -1 and reloads it with 10. If the sprite's
 * entry has flag 8, switches to action 0xD and hands over to timer2_anim0. */
void timer2_anim_d(struct LinkShot *obj)
{
    s32 remaining;

    remaining = obj->timer2 - 1;
    obj->timer2 = remaining;
    if ((remaining << 16) <= 0)
    {
        set_slot_value(0x54, -1);
        obj->timer2 = 0xA;
    }
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
        obj->callback = timer2_anim0;
    }
}

/* State handler for a muzzle object: releases it once its child object is gone. */
void remove_if_no_child(struct LinkShot *obj)
{
    if (obj->child == NULL)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* Empty state for linked actors: the link is already dropped, so the object's update does nothing. */
void actor_link_anim_steps(struct LinkShot *obj)
{
}

/* Hands the sprite over to anim_15_place_2a58 as its callback. Returns 1. */
u32 shot_set_cb_anim15(struct LinkShot *obj)
{
    obj->callback = anim_15_place_2a58;
    return 1;
}

/* Hands the sprite over to anim_13_place_29d2 as its callback. Returns 1. */
u32 shot_set_cb_anim13(struct LinkShot *obj)
{
    obj->callback = anim_13_place_29d2;
    return 1;
}

/* Arms the state that starts the child at the main sprite (start_child_at_main); returns 1 (done). */
u32 shot_set_cb_start_child(struct LinkShot *obj)
{
    obj->callback = start_child_at_main;
    return 1;
}

/* Sets the sprite's callback to place_child_and_clear, which places the child's effect and releases it on the next run; returns 1. */
u32 shot_set_cb_clear_child(struct LinkShot *obj)
{
    obj->callback = place_child_and_clear;
    return 1;
}

/* Part step: hands the sprite to wait_child_then_pass_mode (wait for its child, then pass on the mode) and reports the step done (1). */
u32 shot_set_cb_wait_child(struct LinkShot *obj)
{
    obj->callback = wait_child_then_pass_mode;
    return 1;
}

/* Hands the sprite over to set_anim_f_place as its callback (plays the place animation); returns 1. */
u32 shot_set_cb_anim_f(struct LinkShot *obj)
{
    obj->callback = set_anim_f_place;
    return 1;
}

/* Hands the sprite over to random_anim_by_mode as its callback. Returns 1. */
u32 set_cb_random_anim_mode(struct LinkShot *obj)
{
    obj->callback = random_anim_by_mode;
    return 1;
}

/* Tries to find a free slot for obj with lookup_slot. If none is found, takes obj off its list, clears
 * slot 0xE3, spawns effect 0x2AA6 at obj's position (pixels), releases obj, and sets its main object's
 * phase timer to 1 and unk113 to 1. Returns -1 in that case, else the slot lookup's result. */
u32 check_and_place(struct LinkShot *obj, struct Actor *slot)
{
    u32 result;

    result = lookup_slot(obj, slot);
    if (result != 0)
    {
        return result;
    }
    obj_list_remove((struct SpriteObj *)obj);
    set_slot_value(0xE3, -1);
    effect_spawn_at(0x2AA6, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    obj_release((struct PoolObj *)obj);
    obj->mainObj->body.param9C = 1;
    obj->mainObj->heldItem = 1;
    return -1;
}

/* Plays effect 0x2AA6 at the child's position, releases the child, clears the object's callback, plays slot 0x55 off, and clears the mode counter gModeCounter (see mode_counter_tick). */
void place_child_and_clear(struct LinkShot *obj)
{
    struct LinkShot *child = obj->child;

    effect_spawn_at(0x2AA6, child->unk38 / 0x100, child->unk3C / 0x100, child->unk40 / 0x100, (struct Actor *)child);
    obj_release((struct PoolObj *)obj->child);
    obj->callback = NULL;
    set_slot_value(0x55, -1);
    gModeCounter = 0;
}

/* Releases the sprite object when its entry has flag 8 (active); otherwise leaves it alone. */
void remove_if_active(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        obj_release((struct PoolObj *)obj);
    }
}

/* If the sprite's entry has flag 8, start its animation for the side picked at random
 * (gSpotSide: 0 gives animation 3, 1 gives animation 8), with a 6-frame timer after which
 * timer_anim_5_or_9 chooses the next animation. */
void set_anim_3_or_8(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        if (gSpotSide == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 3, 0x4029, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 8, 0x4029, 0);
        }
        obj->timer = 6;
        obj->callback = timer_anim_5_or_9;
    }
}

/* Without a child, drops the callback. Otherwise takes action 0x11 and hands the object's mode to
   the child, whose callback then sets its animation from the alt flag. */
void wait_child_then_pass_mode(struct LinkShot *obj)
{
    if (obj->child == NULL)
    {
        obj->callback = NULL;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 0x11, 0, 0);
        obj->callback = wait_child_anim12;
        obj->child->unkA0 = obj->mode;
        obj->child->callback = set_anim_by_alt_flag;
    }
}

/* Plays the place animation (action 0xF), spawns effect 0x2A8B at the object's position,
   clears sound slot 0x119, and hands the object on to set_anim_10_spawn_child_random. */
void set_anim_f_place(struct LinkShot *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
    effect_spawn_at(0x2A8B, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    set_slot_value(0x119, -1);
    obj->callback = set_anim_10_spawn_child_random;
}

/* Animation step for a sprite whose entry has flag 0x08: plays the action after its current phase
   (phase + 5), waits 20 frames, then hands over to spawn_child_4030_with_nodes. */
void anim_from_phase_plus5(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, (u32)obj->phase + 5, 0, 0);
        obj->timer = 0x14;
        obj->callback = spawn_child_4030_with_nodes;
    }
}

/* Starts the place animation (action 0x15), spawns effect 0x2A58 at the object's position (in whole
   units, /0x100), and hands the object on to anim16_timer6_mode0. */
void anim_15_place_2a58(struct LinkShot *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0x15, 0, 0);
    effect_spawn_at(0x2A58, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    obj->callback = anim16_timer6_mode0;
}

/* Starts sprite action 0x13, spawns effect 0x29D2 at the object's position (in whole pixels), sets
 * slot 0x10C, and hands the object to set_anim_14_spawn_child as its callback. */
void anim_13_place_29d2(struct LinkShot *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0x13, 0, 0);
    effect_spawn_at(0x29D2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    set_slot_value(0x10C, -1);
    obj->callback = set_anim_14_spawn_child;
}

/* Counts timer2 down; each time it runs out it clears slot 0x54 and restarts it at 10 frames.
   Once the entry's pose reports flag 8, switches to sprite action 0 and unlinks the pair. */
void timer2_anim0(struct LinkShot *obj)
{
    s32 left;

    left = obj->timer2 - 1;
    obj->timer2 = left;
    if ((left << 16) <= 0)
    {
        set_slot_value(0x54, -1);
        obj->timer2 = 0xA;
    }
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = unlink_actor_pair;
    }
}

/* Picks a random mode (0-3), stores it in obj->mode and starts the sprite action for it
   (7, 8, 9 or 0xA). Then it arms a 4-frame countdown that places the part, and clears slot 0x42. */
void random_anim_by_mode(struct LinkShot *obj)
{
    s32 rnd;
    s32 mode;

    rnd = mt19937_next();
    obj->mode = mode = rnd & 3;
    switch (mode)
    {
    case 0:
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        break;
    case 1:
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        break;
    case 2:
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        break;
    default:
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        break;
    }
    obj->callback = (void (*)(struct LinkShot *))countdown_set_anim_0b_place_part;
    obj->timer = 4;
    set_slot_value(0x42, -1);
}

/* While the sprite's entry has flag 8 set, counts its timer down; when it runs out, switches the
   sprite to animation 9 if the side picked at random (gSpotSide, 0 or 1) is 1, else to animation 5,
   and hands over to anim_d_flagged. */
void timer_anim_5_or_9(struct LinkShot *obj)
{
    s32 timer;

    if (obj->entry->flags & 8)
    {
        timer = obj->timer - 1;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            if (gSpotSide == 0)
            {
                sprite_set_action((struct SpriteObj *)obj, 5, 0x4029, 0);
            }
            else
            {
                sprite_set_action((struct SpriteObj *)obj, 9, 0x4029, 0);
            }
            obj->callback = anim_d_flagged;
        }
    }
}

/* Waits until the child sprite has finished (its callback is cleared). Then this sprite plays
 * action 0x12 and switches to anim0_count. */
void wait_child_anim12(struct LinkShot *obj)
{
    if (obj->child->callback == NULL)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x12, 0, 0);
        obj->callback = anim0_count;
    }
}

/* Sprite callback after anim_15_place_2a58: once the entry's flag 8 is set, plays action 0x16,
   sets a 6-frame timer and the mode to 0, and hands the object to timer_spawn_child_402f. */
void anim16_timer6_mode0(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x16, 0, 0);
        obj->timer = 6;
        obj->mode = 0;
        obj->callback = timer_spawn_child_402f;
    }
}

/* Once the sprite's entry has flag 8 set, plays animation 0xD (with arg 0x4029) and hands over to
   start_phase_anim_d. */
void anim_d_flagged(struct LinkShot *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0x4029, 0);
        obj->callback = start_phase_anim_d;
    }
}

void anim0_count(struct LinkShot *obj)
{
    /* Once the entry's active flag is set, plays sprite action 0 and clears the callback.
       Also bumps the mode counter gModeCounter (see mode_counter_tick). */
    if (obj->entry->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->callback = NULL;
        gModeCounter++;
    }
}

/* Starts the phase animation (action 0xD, arg 0x4029) and hands the sprite over to phase_step,
 * with the phase timer and the phase count both reset to 0. */
void start_phase_anim_d(struct LinkShot *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xD, 0x4029, 0);
    obj->callback = phase_step;
    obj->phaseTimer = 0;
    obj->phase = 0;
}

/*
 * Callback of the phase animation (anim 0xD). phaseTimer counts down; each time it runs out, a moving
 * child is spawned, the sound slot 0x86 is set and phase advances. After the sixth phase a sprite
 * with entry flag 8 switches to toggle_mode_until_timer_done, using anim 0xA or 6 by the side in
 * gSpotSide.
 */
void phase_step(struct LinkShot *obj)
{
    s32 ticks;
    s32 nextPhase;

    ticks = obj->phaseTimer - 1;
    obj->phaseTimer = ticks;
    if (ticks <= 0)
    {
        spawn_child_4059_moving(obj);
        set_slot_value(0x86, -1);
        obj->phaseTimer = 6;
        nextPhase = (u32)obj->phase + 1;
        obj->phase = nextPhase;
        if (nextPhase > 5)
        {
            if (obj->entry->flags & 8)
            {
                if (gSpotSide == 0)
                {
                    sprite_set_action((struct SpriteObj *)obj, 6, 0x4029, 0);
                }
                else
                {
                    sprite_set_action((struct SpriteObj *)obj, 0xA, 0x4029, 0);
                }
                obj->callback = toggle_mode_until_timer_done;
            }
        }
    }
}
