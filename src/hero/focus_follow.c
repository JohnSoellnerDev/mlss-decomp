/* Hero focus follow: the orbit-node and animation chain around the focus, and the walk toward
 * the partner with its focus drops. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/entry.h"
#include "struct/orbit_node.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/model_ctx.h"
#include "struct/actor_flags77_byte.h"
#include "struct/trail_node.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/focus_follow.h"
#include "system/agb_main.h"

extern struct Sys gSys;

extern struct World *gWorld;

/* sprite flags: the current animation has finished */
#define POSE_FLAG_ANIM_DONE 0x08

struct TileNode
{
    struct TileNode *next;
    s32 x;
    s32 y;
    s32 z;
};

struct HeroData
{
    struct ActorPart *first;
    u8 filler4[0xD8 - 0x04];
    s32 unkD8; /* drop_to_focus: the x it flies back in to and stops at */
    s32 unkDC; /* drop_to_focus: the y it flies back in at */
    u8 filler0E0[0x106 - 0xE0];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x110 - 0x10A];
    u8 unk110 : 5;
    u8 unk110_5 : 3;
};

struct ChildNode
{
    struct ChildNode *next;
};

struct ChildList
{
    u8 filler0[0x04];
    struct Sprite *sprite;
    struct ChildNode *head;
};

struct HeroFlag0Bits
{
    u8 bit0 : 1;
    u8 unk1 : 7;
};

struct Flags77Packed
{
    u8 unk0 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
} __attribute__((packed));

struct OrbitFlags
{
    u8 unk0 : 7;
    u8 bit7 : 1;
};

struct HeroFlags77Bits
{
    u8 unk0 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct Part
{
    u8 filler0[0x14];
    u16 flags; /* bit n set: OBJ palette n belongs to this part */
};

/* The task begin_tile_update starts for update_layer_tiles. */
struct LayerTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct Actor *owner;
};

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];
extern u8 gUnk_02000280[];         /* OBJ palette shadow: 16 palettes of 0x20 bytes */
extern const u16 gTileHalfTable[]; /* archive entry numbers of the pictures in gUnk_089F46B0 */
extern const u8 gUnk_089F46B0[];   /* picture archive: u32 offsets (from its start) to its entries */

static inline void push_sprite_node(struct Actor *child)
{
    struct ChildNode *node = (struct ChildNode *)sprite_node_alloc(child->baseX, child->baseY, child->baseZ);

    node->next = (struct ChildNode *)child->nodes;
    child->nodes = (struct SpriteNode *)node;
}

/* Once action 0x13 (anim_13_fx_then_spawn) is done: sets slots 0x8B and 0x8C, plays action 0x14,
   spawns effect 0x28DF at the body's target point and an orbit object (0x403D) 50 px left of it.
   The orbit draws its own sprite plus a trail of 4 sprite nodes (taken from the node pool, all
   starting at its target point), circles around where it was spawned (orbit_nodes_a) and shares
   the body's anim and partner. The body then waits for the end of its animation
   (pose_update_if_active_a). Variant b (0x403C, 8 nodes) is focus_follow_spawn_orbit_child_b. */
void focus_follow_spawn_orbit_child_a(struct Actor *body)
{
    struct Actor *orbit;

    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action((struct SpriteObj *)body, 0x14, 0, 0);
        effect_spawn_at(0x28DF, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        orbit = (struct Actor *)obj_spawn((struct PoolObj *)(struct HeroData *)body->part, 0x403D, body->baseX / 0x100 - 0x32, body->baseY / 0x100, body->baseZ / 0x100, 1, 1);
        body->child = orbit;
        ((struct HeroFlag0Bits *)&orbit->flags)->bit0 = 1;
        orbit->param9C = 0;
        orbit->node = (struct SpriteNode *)(struct ChildList *)sprite_node_take();
        ((struct ChildList *)orbit->node)->sprite = orbit->sprite;
        ((struct ChildList *)orbit->node)->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = (const u8 *)body->anim;
        orbit->owner = body->owner;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        HERO_WORK(orbit)->timing = 0;
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        push_sprite_node(orbit);
        orbit->state = (void (*)(struct Actor *))orbit_nodes_a;
        body->state = (void (*)(struct Actor *))pose_update_if_active_a;
    }
}

/* Angle of node i on an orbit of `count` nodes: 0x60/count apart, starting at 0x50. */
static inline s32 orbit_node_angle(s32 i, s32 count)
{
    return MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, count) + 0x50;
}

/* Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/5 apart.
   A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner (mode
   bit 7 clear) and the active candidate (mode & 0x86 == 2) each link to the body when they sit on the
   ring's band, and the body releases once the radius passes 0xC7. */
void orbit_nodes_a(struct Actor *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &HERO_WORK(body)->timing;
    *timer += 0xC;
    body->param9C += *(s16 *)&HERO_WORK(body)->timing;
    radius = body->param9C / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->targetX;
    cy = &body->targetY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 5);
        cosT = gCosineTable[angle & 0xFF];
        node->unk4 = body->targetX + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->unk1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->owner;
    dx = partner->baseX - *cx;
    dxp = dx / 0x100;
    dy = partner->baseY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand = (struct ActorPart *)active_candidate((struct Rec *)(struct HeroData *)partner->part);
    if (cand != 0)
    {
        partner = &cand->body;
        dxp = (partner->baseX - *cx) / 0x100;
        dyp = (partner->baseY - *cy) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Waits for the sprite's current animation to finish (POSE_FLAG_ANIM_DONE), then hands the body to on_arrive. */
void pose_update_if_active_a(struct Actor *body)
{
    if (body->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Entry step: moves the hero into the set_anim_12 state, which plays sprite action 0x12. */
u32 enter_set_anim_12(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))set_anim_12;
    return 1;
}

/* Plays sprite action 0x12 on body, then moves it on to anim_13_fx_then_spawn. */
void set_anim_12(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0x12, 0, 0);
    body->state = (void (*)(struct Actor *))anim_13_fx_then_spawn;
}

/* Once the previous animation (action 0x12, set_anim_12) has ended: starts action 0x13, spawns effect
 * 0x2841 at the body's target point, sets slot 0x10C, and moves on to focus_follow_spawn_orbit_child_a,
 * which waits for action 0x13 to end. */
void anim_13_fx_then_spawn(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0x13, 0, 0);
        effect_spawn_at(0x2841, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = (void (*)(struct Actor *))focus_follow_spawn_orbit_child_a;
    }
}

/* Once action 0x10 (anim_10_fx_then_child) is done: queues sounds 0x8B and 0x8C, plays action 0x11,
   spawns effect 0x28C6 at the body's target point and an orbit object (0x403C) 50 px left of it.
   The orbit draws its own sprite plus a trail of 8 sprite nodes from the node pool, circles around
   where it was spawned (orbit_nodes_b) and shares the body's anim and partner. The body then waits
   for the end of its animation (pose_update_if_active_b). Variant a: focus_follow_spawn_orbit_child_a. */
void focus_follow_spawn_orbit_child_b(struct Actor *body)
{
    struct Actor *orbit;
    s32 i;

    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action((struct SpriteObj *)body, 0x11, 0, 0);
        effect_spawn_at(0x28C6, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        orbit = (struct Actor *)obj_spawn((struct PoolObj *)(struct HeroData *)body->part, 0x403C, body->baseX / 0x100 - 0x32, body->baseY / 0x100, body->baseZ / 0x100, 1, 1);
        body->child = orbit;
        orbit->param9C = 0;
        orbit->node = (struct SpriteNode *)(struct ChildList *)sprite_node_take();
        ((struct ChildList *)orbit->node)->sprite = orbit->sprite;
        ((struct ChildList *)orbit->node)->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = (const u8 *)body->anim;
        orbit->owner = body->owner;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        HERO_WORK(orbit)->timing = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = (void (*)(struct Actor *))orbit_nodes_b;
        body->state = (void (*)(struct Actor *))pose_update_if_active_b;
    }
}

// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_b(struct Actor *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 *base;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &HERO_WORK(body)->timing;
    *timer += 0x19;
    body->param9C += *(s16 *)&HERO_WORK(body)->timing;
    radius = body->param9C / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->targetX;
    cy = &body->targetY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 9);
        cosT = gCosineTable[angle & 0xFF];
        base = &body->targetX;
        node->unk4 = *base + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->unk1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->owner;
    dx = partner->baseX - *cx;
    dxp = dx / 0x100;
    dy = partner->baseY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand = (struct ActorPart *)active_candidate((struct Rec *)(struct HeroData *)partner->part);
    if (cand != 0)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Hero step: once the hero's sprite has finished its animation (flag 8), the hero arrives. */
void pose_update_if_active_b(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        on_arrive(body);
    }
}

/* Switches the hero to set_anim_0f (plays sprite action 0xF on the next step); returns 1. */
u32 enter_set_anim_0f(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))set_anim_0f;
    return 1;
}

/* Plays sprite action 0xF on body, then moves body on to anim_10_fx_then_child. */
void set_anim_0f(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0xF, 0, 0);
    body->state = (void (*)(struct Actor *))anim_10_fx_then_child;
}

/* Once the sprite's animation has finished (pose flag 8): starts action 0x10, spawns effect 0x2829 at the
 * body's target position, plays sound 0x10C and moves on to focus_follow_spawn_orbit_child_b. */
void anim_10_fx_then_child(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0x10, 0, 0);
        effect_spawn_at(0x2829, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = (void (*)(struct Actor *))focus_follow_spawn_orbit_child_b;
    }
}

/* Once action 0xD (anim_0d_fx_then_spawn_c) is done: sets slots 0x8B and 0x8C, plays action 0xE,
   spawns effect 0x28AD at the body's target point and an orbit object (0x403C) 50 px left of it,
   with a trail of 8 sprite nodes starting at its target point. The orbit circles around where it
   was spawned (orbit_nodes_c) and shares the body's anim and partner; the body then waits for the
   end of its animation (pose_update_if_active_c). */
void focus_follow_spawn_orbit_child_c(struct Actor *body)
{
    struct Actor *orbit;
    s32 i;

    if (body->sprite->flags.byte & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action((struct SpriteObj *)body, 0xE, 0, 0);
        effect_spawn_at(0x28AD, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        orbit = (struct Actor *)obj_spawn((struct PoolObj *)(struct HeroData *)body->part, 0x403C, body->baseX / 0x100 - 0x32, body->baseY / 0x100, body->baseZ / 0x100, 1, 1);
        body->child = orbit;
        orbit->param9C = 0;
        orbit->node = (struct SpriteNode *)(struct ChildList *)sprite_node_take();
        ((struct ChildList *)orbit->node)->sprite = orbit->sprite;
        ((struct ChildList *)orbit->node)->head = (struct ChildNode *)&orbit->nodes;
        orbit->anim = (const u8 *)body->anim;
        orbit->owner = body->owner;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        HERO_WORK(orbit)->timing = 0;
        for (i = 0; i < 8; i++)
            push_sprite_node(orbit);
        orbit->state = (void (*)(struct Actor *))orbit_nodes_c;
        body->state = (void (*)(struct Actor *))pose_update_if_active_c;
    }
}

// Advances the body's orbit and places its nodes on a ring around the centre, spaced 0x60/9 apart.
// A node that falls to 0x4000 or lower ends the chain and releases the rest. Then the partner, or the
// active candidate, links to the body when it sits on the ring's band and the body releases once the
// radius passes 0xC7.
void orbit_nodes_c(struct Actor *body)
{
    struct OrbitNode *node;
    struct OrbitNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 *base;
    s32 *cx;
    s32 *cy;
    s32 radius;
    s32 i;
    s32 angle;
    s32 cosT;
    s32 sinT;
    s32 prod;
    s32 dx;
    s32 dy;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *timer;

    timer = &HERO_WORK(body)->timing;
    *timer += 0x19;
    body->param9C += *(s16 *)&HERO_WORK(body)->timing;
    radius = body->param9C / 0x100;
    node = (struct OrbitNode *)&body->nodes;
    prev = node;
    cx = &body->targetX;
    cy = &body->targetY;
    i = 0;
    while (node != 0)
    {
        angle = orbit_node_angle(i, 9);
        cosT = gCosineTable[angle & 0xFF];
        base = &body->targetX;
        node->unk4 = *base + radius * (cosT / 0x40);
        sinT = gSineTable[angle & 0xFF];
        prod = radius * (sinT / 0x40);
        node->y = *cy + prod / 2;
        if (node->y > 0x8C00)
        {
            ((struct OrbitFlags *)&node->unk1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct OrbitNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->owner;
    dx = partner->baseX - *cx;
    dxp = dx / 0x100;
    dy = partner->baseY - *cy;
    dyp = dy / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x80) == 0)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand = (struct ActorPart *)active_candidate((struct Rec *)(struct HeroData *)partner->part);
    if (cand != 0)
    {
        partner = &cand->body;
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF && (partner->mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Once the sprite's animation has finished, the hero body arrives (on_arrive). */
void pose_update_if_active_c(struct Actor *body)
{
    if (body->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step handler: switch the hero to set_anim_0c, which plays the animation
 * for this state. Returns 1 so the step runs once. */
u32 enter_set_anim_0c(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))set_anim_0c;
    return 1;
}

/* Plays sprite action 0xC on the hero body, then hands it to anim_0d_fx_then_spawn_c. */
void set_anim_0c(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0xC, 0, 0);
    body->state = (void (*)(struct Actor *))anim_0d_fx_then_spawn_c;
}

/* Once the sprite's flag 8 is set (animation reached its hit frame), plays action 0xD, spawns effect
   0x2811 at the body's target position, silences slot 0x10C, and moves on to focus_follow_spawn_orbit_child_c. */
void anim_0d_fx_then_spawn_c(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xD, 0, 0);
        effect_spawn_at(0x2811, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        set_slot_value(0x10C, -1);
        body->state = (void (*)(struct Actor *))focus_follow_spawn_orbit_child_c;
    }
}

// Moves the body from 0x50 px left of its center toward its partner's target, 0x80 further
// each frame (step_vector gives the offset in quarter units and the distance). On arrival it
// plays sound 0xD5 and action 3, snaps 0x50 px right of the partner's target and goes on to
// start_parts_after_32.
void focus_follow_step_toward_partner(struct Actor *body)
{
    u16 *step = (u16 *)&HERO_WORK(body)->step;
    s16 offset[2];
    s16 *offsetY;
    struct Actor *partner;
    s32 startX;
    s32 dist;
    s32 dx;
    s32 dy;

    *step += 1;
    offsetY = &offset[1];
    partner = body->owner;
    startX = body->targetX - 0x5000;
    dx = partner->baseX - startX;
    dy = partner->baseY - body->targetY;
    dist = step_vector((u16 *)&offset[0], (u16 *)offsetY, dx, dy, (s16)*step << 7);
    body->posX = body->targetX + (offset[0] << 2);
    body->posY = body->targetY + (*offsetY << 2);
    if (((s16)*step << 7) >= dist)
    {
        set_slot_value(0xD5, -1);
        sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
        *step = 0;
        partner = body->owner;
        body->posX = partner->baseX + 0x5000;
        body->posY = partner->baseY;
        body->state = (void (*)(struct Actor *))start_parts_after_32;
    }
}

/* After 32 steps, starts every part of the hero chain from the lead body's animation
 * and flags, then moves the lead body on to drop_to_focus. */
void start_parts_after_32(struct Actor *body)
{
    struct ActorPart *entry;
    struct Actor *part;

    if (++HERO_WORK(body)->step > 0x1F)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        set_slot_value(0x11A, -1);
        entry = ((struct HeroData *)body->part)->first;
        while (1)
        {
            part = &entry->body;
            find_frame_entry((struct FrameObj *)part, 0);
            part->owner = body->owner;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit3 = 0;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit4 = 0;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit6 = ((struct Flags77Packed *)&body->flags77.byte)->bit6;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit5 = ((struct Flags77Packed *)&body->flags77.byte)->bit5;
            part->anim = (const u8 *)body->anim;
            ((struct HeroData *)part->part)->unk110 = ((struct HeroData *)body->part)->unk110;
            part->param9C = body->param9C;
            part->paramA0 = body->paramA0;
            part->paramA4 = body->paramA4;
            obj_list_push_default((struct SpriteObj *)part);
            part->handler5C = (void (*)(struct Actor *))lookup_part_or_wait;
            part->handler60 = 0;
            if ((void *)entry == (void *)(struct HeroData *)body->part)
                break;
            entry = entry->link;
        }
        HERO_WORK(body)->step = 0;
        body->state = (void (*)(struct Actor *))drop_to_focus;
    }
}

/* Flies the body left (0x2CC a frame) with effect 0xD1D every 6 frames. Once its sprite is past
 * the screen's left edge (x < -0x30) it jumps to 0x120 right of the focus object at y data->unkDC
 * and lets go of all its parts (off the update list, mode bit 6, partner and anim cleared). When
 * it is back at data->unkD8 it stops there, stops sound 0x11A and ends (state NULL). */
void drop_to_focus(struct Actor *body)
{
    struct ActorPart *node;
    struct Actor *part;
    u16 *counter;
    s32 stopX;
    s32 mode;
    s32 clear;
    s32 zero;

    body->posX -= 0x2CC;
    counter = (u16 *)&HERO_WORK(body)->step;
    *counter += 1;
    if ((s16)*counter > 5)
    {
        *counter = 0;
        effect_spawn_at(0xD1D, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
    }
    if ((s16)body->sprite->x < -0x30)
    {
        body->posX = ((s32)(s16)obj_last_x(gWorld->focus24C) << 8) + (0x120 << 8);
        body->posY = ((struct HeroData *)body->part)->unkDC;
        /* the parts form a ring that ends at the body's own record */
        node = ((struct HeroData *)body->part)->first;
        zero = 0;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            obj_list_remove((struct SpriteObj *)part);
            mode = part->mode;
            mode &= clear;
            part->mode = mode;
            part->owner = (struct Actor *)zero;
            part->anim = (const u8 *)(void *)zero;
            if ((void *)node == (void *)(struct HeroData *)body->part)
            {
                break;
            }
            node = node->link;
        }
    }
    if (body->baseX >= ((struct HeroData *)body->part)->unkD8)
    {
        stopX = ((struct HeroData *)body->part)->unkD8;
        if (stopX >= body->posX)
        {
            body->posX = stopX;
            sprite_set_action((struct SpriteObj *)body, -1, 0, 0);
            sound_stop_song(0x11A);
            body->state = 0;
        }
    }
}

/* Loads picture gTileHalfTable[picture] (the next one when gSys.linkMode is set) as a 16-colour palette
 * into OBJ palette (first palette of entry `entry`'s part) + entry, and marks that palette dirty
 * in gSys.objPalDirty. */
void unknown_code_08099f58(s32 entry, s32 picture)
{
    s32 paletteMask;
    s32 palette;
    u16 archiveEntry;
    u8 *src;
    void (*copy)(u8 *, u8 *, u32);

    paletteMask = ((struct Entry *)gWorld->slots[entry])->part->flags;
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;
    palette += entry;
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    archiveEntry = gTileHalfTable[gSys.linkMode != 0 ? picture + 1 : picture];
    src = (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (archiveEntry << 2));
    copy(src, gUnk_02000280 + (palette << 5), 0x20);
    gSys.objPalDirty |= 1 << palette;
}

/* approach_partner stops this far to the right of its partner's target. */
#define PARTNER_SIDE_OFFSET 0x5000
#define SE_PARTNER_ARRIVE 0xD5

/* State: walks the body from its start (centerX, centerY) in a straight line, 0x200 position units
 * further each frame, to the spot PARTNER_SIDE_OFFSET right of its partner's target. On arrival it
 * plays the arrival sound, switches to action 3, snaps there and goes on to start_parts_after_16. */
void approach_partner(struct Actor *body)
{
    u16 *frame = (u16 *)&HERO_WORK(body)->step;
    s16 offset[2];
    s16 *offsetY;
    struct Actor *partner;
    s32 fromX;
    s32 distance;
    s32 dx;
    s32 dy;

    *frame += 1;
    offsetY = &offset[1];
    partner = body->owner;
    fromX = body->targetX - PARTNER_SIDE_OFFSET;
    dx = partner->baseX - fromX;
    dy = partner->baseY - body->targetY;
    /* step_vector works in quarter units: offset and distance are 1/4 of the real ones */
    distance = step_vector((u16 *)&offset[0], (u16 *)offsetY, dx, dy, (s16)*frame << 7);
    body->posX = body->targetX + (offset[0] << 2);
    body->posY = body->targetY + (*offsetY << 2);
    if (((s16)*frame << 7) >= distance)
    {
        set_slot_value(SE_PARTNER_ARRIVE, -1);
        sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
        *frame = 0;
        partner = body->owner;
        body->posX = partner->baseX + PARTNER_SIDE_OFFSET;
        body->posY = partner->baseY;
        body->state = (void (*)(struct Actor *))start_parts_after_16;
    }
}

/* Called each step of a hero's drop. After 16 steps the drop is over: the action is set to 5, the 0x11A slot is
   cleared, and every hero in the chain (from data->first to data) takes over its body part from this body: the
   part copies the body's partner, flags, animation and timing, joins the object list, and runs the lookup on
   each step. Then the body moves on to drop_to_focus_b. */
void start_parts_after_16(struct Actor *body)
{
    struct ActorPart *hero;
    struct Actor *part;

    if (++HERO_WORK(body)->step > 0x0F)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        set_slot_value(0x11A, -1);
        hero = ((struct HeroData *)body->part)->first;
        while (1)
        {
            part = &hero->body;
            find_frame_entry((struct FrameObj *)part, 0);
            part->owner = body->owner;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit3 = 0;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit4 = 0;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit6 = ((struct Flags77Packed *)&body->flags77.byte)->bit6;
            ((struct HeroFlags77Bits *)&part->flags77.byte)->bit5 = ((struct Flags77Packed *)&body->flags77.byte)->bit5;
            part->anim = (const u8 *)body->anim;
            ((struct HeroData *)part->part)->unk110 = ((struct HeroData *)body->part)->unk110;
            part->param9C = body->param9C;
            part->paramA0 = body->paramA0;
            part->paramA4 = body->paramA4;
            obj_list_push_default((struct SpriteObj *)part);
            part->handler5C = (void (*)(struct Actor *))lookup_part_or_wait;
            part->handler60 = 0;
            if ((void *)hero == (void *)(struct HeroData *)body->part)
                break;
            hero = hero->link;
        }
        HERO_WORK(body)->step = 0;
        body->state = (void (*)(struct Actor *))drop_to_focus_b;
    }
}

/* The same as drop_to_focus, for the second sequence: flies the body left (0x2CC a frame) with
 * effect 0xD1D every 6 frames; once its sprite is past the screen's left edge (x < -0x30) it jumps
 * to 0x120 right of the focus object at y data->unkDC and lets go of all its parts. When it is
 * back at data->unkD8 it stops there, stops sound 0x11A and ends (state NULL). */
void drop_to_focus_b(struct Actor *body)
{
    struct ActorPart *node;
    struct Actor *part;
    u16 *counter;
    s32 stopX;
    s32 mode;
    s32 clear;
    s32 zero;

    body->posX -= 0x2CC;
    counter = (u16 *)&HERO_WORK(body)->step;
    *counter += 1;
    if ((s16)*counter > 5)
    {
        *counter = 0;
        effect_spawn_at(0xD1D, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
    }
    if ((s16)body->sprite->x < -0x30)
    {
        body->posX = ((s32)(s16)obj_last_x(gWorld->focus24C) << 8) + (0x120 << 8);
        body->posY = ((struct HeroData *)body->part)->unkDC;
        /* the parts form a ring that ends at the body's own record */
        node = ((struct HeroData *)body->part)->first;
        zero = 0;
        clear = ~0x40;
        for (;;)
        {
            part = &node->body;
            obj_list_remove((struct SpriteObj *)part);
            mode = part->mode;
            mode &= clear;
            part->mode = mode;
            part->owner = (struct Actor *)zero;
            part->anim = (const u8 *)(void *)zero;
            if ((void *)node == (void *)(struct HeroData *)body->part)
            {
                break;
            }
            node = node->link;
        }
    }
    if (body->baseX >= ((struct HeroData *)body->part)->unkD8)
    {
        stopX = ((struct HeroData *)body->part)->unkD8;
        if (stopX >= body->posX)
        {
            body->posX = stopX;
            sprite_set_action((struct SpriteObj *)body, -1, 0, 0);
            sound_stop_song(0x11A);
            body->state = (void (*)(struct Actor *))NULL;
        }
    }
}

/*
 * Task started by begin_tile_update. While the owner has its trail object (owner->child),
 * redraws the background under the trail object and under each of its trail nodes as
 * sprites (place_layer_tile, two tiles each from tile 0x200). Once the trail is gone, it
 * restores OBJ palette 15 (gUnk_02000460, saved in gWorkBuf + 0x3CD0) and the palette
 * owners begin_tile_update changed, frees the palettes place_layer_tile borrowed, and ends.
 */
void update_layer_tiles(struct LayerTileTask *task)
{
    struct Actor *owner = task->owner;
    struct TileNode *node;
    u32 tile;
    s32 i;

    if (owner->child != 0)
    {
        refresh_slot_flags();
        tile = 0x200;
        /* the trail object itself starts like a node (its nodes, then its position) */
        node = (struct TileNode *)&(owner->child)->nodes;
        while (node != 0)
        {
            place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 0, tile);
            tile += 2;
            node = node->next;
        }
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3CD0, gUnk_02000460, 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->cells[15] = gModelCtx->cells[14];
        gModelCtx->cells[14] = gModelCtx->cells[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->cells[i] == 0x1FFF)
            {
                gModelCtx->cells[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}

typedef void (*BodyFunc)(struct Actor *);

/* Once the sprite's animation flag (bit 3) is set: switches to action 0xB, spawns effect 0xD5F at
   the target and a trail child up and to the left of it that gets the body's partner and 19
   sprite parts and follows the partner (trail_follow_partner). The body goes on to
   begin_tile_update, and sound 0x8C plays. */
void spawn_trail_part(struct Actor *body)
{
    struct Actor *trail;
    void **node;
    void *head;
    s32 i;

    if (body->sprite->flags.byte & 0x8) {
        sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
        effect_spawn_at(0xD5F, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        trail = (struct Actor *)obj_spawn((struct PoolObj *)body->part, 0, body->baseX / 0x100 - 0x14, body->baseY / 0x100 - 8,
                          body->baseZ / 0x100, 1, 1);
        body->child = trail;
        trail->param9C = 0;
        trail->anim = (const u8 *)(u32)body->anim;
        trail->owner = body->owner;
        trail->targetX = trail->posX;
        trail->targetY = trail->posY;
        trail->dx = 0;
        for (i = 0; i < 19; i++)
        {
            node = (void **)sprite_node_alloc(trail->baseX, trail->baseY, trail->baseZ);
            head = (void **)trail->nodes;
            *node = head;
            trail->nodes = (struct SpriteNode *)node;
        }
        trail->state = (void (*)(struct Actor *))trail_follow_partner;
        body->state = (void (*)(struct Actor *))begin_tile_update;
        set_slot_value(0x8C, -1); /* plays sound 0x8C */
    }
}

/* One frame of a trail's orbit around its start point: the radius (unk9C, 8.8) grows by its speed
   (unkAE, +0x14 a frame), and the trail nodes are laid out on an ellipse around the start, trimmed
   where a node's y reaches 0x4000. The body links to its partner (or the partner's active candidate)
   when the radius reaches the partner's distance, and is released once the radius passes 0xC7. */
void trail_follow_partner(struct Actor *body)
{
    struct TrailNode *node;
    struct TrailNode *prev;
    struct Actor *partner;
    struct ActorPart *cand;
    s32 *centerX;
    s32 *centerY;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *radiusSpeed;

    radiusSpeed = (u16 *)&body->dx;
    *radiusSpeed += 0x14;
    body->param9C += body->dx;
    radius = body->param9C / 0x100;
    node = (struct TrailNode *)&body->nodes;
    prev = node;
    centerX = &body->targetX;
    centerY = &body->targetY;
    i = 0;
    while (node != 0)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, 0x14) + 0x50;
        node->x = body->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = *centerY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct TrailNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = body->owner;
    dxp = (partner->baseX - *centerX) / 0x100;
    dyp = (partner->baseY - *centerY) / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF
        && (partner->mode & 0x80) == 0)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand = (struct ActorPart *)active_candidate((struct Rec *)partner->part);
    if (cand != 0)
    {
        partner = &cand->body;
        dxp = (partner->baseX - *centerX) / 0x100;
        dyp = (partner->baseY - *centerY) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseZ >= 0 && partner->baseZ <= 0x7FF
            && (cand->body.mode & 0x80) == 0)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
    }
    if (radius > 0xC7)
    {
        sound_stop_song(0x8C);
        obj_release((struct PoolObj *)body);
    }
}

/* Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves the
 * model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, starts update_layer_tiles
 * to put them back when the owner's trail ends, and moves the body on to update_pose_if_shown. */
void begin_tile_update(struct Actor *body)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->cells[14] = gModelCtx->cells[15];
    gModelCtx->cells[15] |= 0xFFFF;
    task_create_list_48(update_layer_tiles, body);
    body->state = (void (*)(struct Actor *))update_pose_if_shown;
}

/* Saves the hero's current state as its sub-state, then looks up the part. If nothing is found, the hero waits in
   run_sub_state, which keeps running the saved sub-state until the state changes. Returns the lookup result. */
u32 lookup_part_or_wait(struct Actor *body, struct Actor *arg1, u32 arg2)
{
    u32 found;

    body->savedState = (void (*)(struct Actor *))(BodyFunc)body->state;
    found = lookup_part(body, arg1, arg2);
    if (found == 0)
        body->state = (void (*)(struct Actor *))run_sub_state;
    return found;
}

/* Step that moves the hero body on to start_anim6_then_effect (sprite action 6, then its effect). Returns 1 (step done). */
u32 unknown_part_steps_0809a7dc(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))start_anim6_then_effect;
    return 1;
}

/* Hero step: switches the body to start_approach_anim2, which starts the approach animation (action 2) and then hands over to approach_partner; returns 1 (step done). */
u32 sub_0809A7E8(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))start_approach_anim2;
    return 1;
}

/* Entry step: moves the hero into reset_anim2_then_9c85, which plays sprite action 2 and resets the counter. */
u32 sub_0809A7F4(struct Actor *body)
{
    body->state = (void (*)(struct Actor *))reset_anim2_then_9c85;
    return 1;
}

/* Hero step: once the hero's sprite has finished its animation (flag 8), the hero arrives. */
void update_pose_if_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
        on_arrive(body);
}

/* Plays sprite action 6 on the body, then waits in effect_0d26_then_wait until the sprite is shown and spawns effect 0xD26. */
void start_anim6_then_effect(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 6, 0, 0);
    body->state = (void (*)(struct Actor *))effect_0d26_then_wait;
}

/* Starts approach_partner: plays action 2, resets the step counter and takes the body's current target
 * as the start of the walk. */
void start_approach_anim2(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->timer = 0;
    body->targetX = body->baseX;
    body->targetY = body->baseY;
    body->state = (void (*)(struct Actor *))approach_partner;
}

/* Runs the body's sub-state once a frame. When the body's state changes during that call, the new
   state becomes the sub-state and this function stays as the state. When the sprite's unk21 runs
   out, plays action 5 and hands control to the sub-state. */
void run_sub_state(struct Actor *body)
{
    BodyFunc prevState = (BodyFunc)body->state;

    if ((BodyFunc)body->savedState != 0)
        ((BodyFunc)body->savedState)(body);
    if (prevState != (BodyFunc)body->state)
    {
        body->savedState = (void (*)(struct Actor *))(BodyFunc)body->state;
        body->state = (void (*)(struct Actor *))run_sub_state;
    }
    if (body->sprite->anim == 0)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0, 0);
        body->state = (void (*)(struct Actor *))(BodyFunc)body->savedState;
    }
}

/* Starts the approach animation (sprite action 2): the counter restarts, the start position is set
   to the target, and the state moves on to focus_follow_step_toward_partner. Same as start_approach_anim2. */
void reset_anim2_then_9c85(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    body->timer = 0;
    body->targetX = body->baseX;
    body->targetY = body->baseY;
    body->state = (void (*)(struct Actor *))focus_follow_step_toward_partner;
}

/* Once the sprite's flag 8 is set: plays action 7, spawns effect 0xD26 at the body's target position and waits in anim8_when_shown. */
void effect_0d26_then_wait(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0xD26, body->baseX / 0x100, body->baseY / 0x100,
                        body->baseZ / 0x100, body);
        body->state = (void (*)(struct Actor *))anim8_when_shown;
    }
}

/* Waits until the body's sprite shows its pose (flag 8), then plays action 8 and moves on to
   anim9_when_shown. */
void anim8_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
        body->state = (void (*)(struct Actor *))anim9_when_shown;
    }
}

/* Once the sprite's flag 8 is set (shown): plays action 9 and waits in anim10_when_shown. */
void anim9_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
        body->state = (void (*)(struct Actor *))anim10_when_shown;
    }
}

/* Once the sprite has flag 8 (its animation has been shown), plays action 0xA of the launch
 * sequence (after anim9_when_shown) and hands over to spawn_trail_part. */
void anim10_when_shown(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xA, 0, 0);
        body->state = (void (*)(struct Actor *))spawn_trail_part;
    }
}
