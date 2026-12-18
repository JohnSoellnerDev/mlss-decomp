/* Floating parts: five linked parts above a body with their pair animations and falls, and the
 * hero helper attachments. */

#include "global.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/mode_bits.h"
#include "struct/byte_bit7.h"
#include "struct/sys.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "actor/float_parts.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"

extern struct World *gWorld;

static inline void *world_focus(struct World *world)
{
    return world->focus24C;
}


/* Pushes a new sprite part, placed at the body's target, onto the front of its part list. */
static inline void body_push_part(struct Actor *body)
{
    struct SpriteNode *node = sprite_node_alloc(body->baseX, body->baseY, body->baseZ);
    struct SpriteNode *head = body->nodes;
    node->next = head;
    body->nodes = node;
}
extern const s8 gChildChainOffsetTable[];

/* Spawns the five linked parts of this actor (object types 0x40EA-0x40EE, in order), each with
 * flags bits 0 and 3 set and an index 1 to 5 below the actor's own. */
void spawn_five_children(struct Actor *body)
{
    struct Actor *part;

    part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40EA, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->drawDepth = body->drawDepth - 1;
    part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40EB, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->drawDepth = body->drawDepth - 2;
    part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40EC, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->drawDepth = body->drawDepth - 3;
    part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40ED, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->drawDepth = body->drawDepth - 4;
    part = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40EE, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->drawDepth = body->drawDepth - 5;
}

/*
 * Starts a chain of children hanging off a body: once the body's sprite is flagged, it either starts its
 * own start pose (no child) or walks down the child list to the first child with no child of its own (or
 * whose child is idle), nudges that child's position by the chain offset table, spawns the effect there,
 * gives it the body's partner and timing values, and hands it the place_beside_partner state. The body then
 * waits for the sprite to go idle.
 */
void start_child_chain(struct Actor *body)
{
    struct Actor *child;
    const s8 *table;
    const s8 *cursor;
    const s8 *row1;
    s32 offset;
    s32 b1;
    s32 b2;
    s32 b3;
    s32 x;
    s32 y;
    s32 z;
    u32 *srcTime;
    u32 *srcA0;
    u32 *srcA4;
    u8 *bits;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        if (body->child == NULL)
        {
            body->state = (void (*))enter_start_pose_4;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 3, -1, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            apply_pose_to_parts((struct SpriteObj *)body);
            child = body->child;
            srcTime = &body->param9C;
            srcA0 = &body->paramA0;
            srcA4 = &body->paramA4;
            table = gChildChainOffsetTable;
            cursor = table;
            offset = 0;
            for (;;)
            {
                if (child->child == NULL || (void (*))(child->child)->state != NULL)
                {
                    b1 = cursor[0];
                    row1 = table + 1;
                    b2 = *(const s8 *)(offset + (u32)row1);
                    b3 = cursor[2];
                    x = child->posX + (b1 << 8);
                    child->posX = x;
                    y = child->posY + (b2 << 8);
                    child->posY = y;
                    z = child->posZ + (b3 << 8);
                    child->posZ = z;
                    effect_spawn_at(0xE82, x / 0x100, y / 0x100, z / 0x100, child);
                    set_slot_value(0x86, -1);
                    ((struct ActorFlagByte *)&child->flags)->bit3 = 0;
                    sprite_set_action((struct SpriteObj *)child, 0, 0x40EF, 0);
                    ((struct SpriteFlagBits *)&((struct ActorSprite *)child->sprite)->flags)->mode = 0;
                    child->owner = body->owner;
                    child->param9C = *srcTime;
                    child->paramA0 = *srcA0;
                    child->paramA4 = *srcA4;
                    child->anim = body->anim;
                    ((struct ActorFlagByte *)&child->flags)->bit0 = 0;
                    bits = &child->flags78;
                    *bits = (*bits & 0x1F) | 0x40;
                    child->savedState = 0;
                    child->state = (void (*))place_beside_partner;
                    child->motionSpeed = 0x100;
                    body->state = (void (*))clear_state_if_sprite_active;
                    return;
                }
                cursor += 3;
                offset += 3;
                child = child->child;
            }
        }
    }
}

/* State after place_beside_partner: runs the body's motion, dropping effect 0xE89 at its position
   every 7 frames (link counts them). Once the motion is done (flags bit 5) it joins the object
   list with approach_contact / approach_slot as handlers and vspeed 0xFE00; if its data has an
   effect it then moves on to the world focus's x (same row and height) at speed 0x100. Goes on
   to draw_while_group_busy. */
void float_above_focus(struct Actor *body)
{
    s32 focusX;
    s32 destX;
    s32 toFocus;

    step_motion(body);
    if (body->paramA8++ > 5)
    {
        body->paramA8 = 0;
        effect_spawn_at(0xE89, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    }
    if (body->flags & 0x20)
    {
        obj_list_push_default((struct SpriteObj *)body);
        body->handler5C = (void (*))approach_contact;
        body->handler60 = (void (*))approach_slot;
        body->dx = 0xFE00;
        if (body->part->hp != 0)
        {
            /* positions are 24.8 fixed point */
            focusX = (s16)obj_last_x(world_focus(gWorld));
            toFocus = focusX - body->baseX / 0x100;
            destX = body->baseX / 0x100 + toFocus;
            place_targets(body, destX, body->baseY / 0x100, body->baseZ / 0x100, -1);
            set_motion_speed_aux(body, 0x100, 0xC);
        }
        body->state = (void (*))draw_while_group_busy;
    }
}

/* Runs a member of an effect group. Each step moves it and drops effect 0xE89 at its position every
   7 frames. Once its flags bit 5 is set it stays until every other member of the group has gone idle
   (state 0), then resets the group's sprite to action 0 and releases this body. */
void draw_while_group_busy(struct Actor *body)
{
    struct Actor *member;

    step_motion_scaled(body);
    if (body->paramA8++ > 5)
    {
        body->paramA8 = 0;
        effect_spawn_at(0xE89, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    }
    if (body->flags & 0x20)
    {
        member = body->part->body.child;
        while (1)
        {
            if (member == 0)
            {
                sprite_set_action((struct SpriteObj *)((u8 *)body->part + 8), 0, 0, 0);
                break;
            }
            if (member != body && (void (*))member->state != 0)
            {
                break;
            }
            member = member->child;
        }
        obj_release((struct PoolObj *)body);
    }
}

/* Enters the start_pose_4 state. Nothing else happens here: start_pose_4 does the work on its first run. */
void enter_start_pose_4(struct Actor *body)
{
    body->state = (void (*))start_pose_4;
}

/* Waits for the body's child to be gone. While a child is still out, returns 0 and the body keeps
 * waiting. Once it is gone, moves the body to enter_start_pose_4 and returns 1. */
u32 check_child_gone(struct Actor *body)
{
    if (body->child != 0)
    {
        return 0;
    }
    body->state = (void (*))enter_start_pose_4;
    return 1;
}

/* If the body's data has its effect flag set, places the body beside its partner (48 to the right of
 * the partner's x, the same y) and starts it moving at speed 0x200. Then clears link and hands the
 * body over to float_above_focus. */
void place_beside_partner(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (body->part->hp != 0)
    {
        place_targets(body, partner->baseX / 0x100 + 0x48, partner->baseY / 0x100, 0x14, -1);
        set_motion_start(body, 0x200);
    }
    body->paramA8 = 0;
    body->state = (void (*))float_above_focus;
}

/* Drops the body's state once its sprite's animation has ended (sprite flags bit 3), so the next step can take over. */
void clear_state_if_sprite_active(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        body->state = 0;
    }
}

/* Enter step: switches the body to start_pose_2, which sets sprite action 2 on the next frame. Returns 1 (step done). */
u32 enter_start_pose_2(struct Actor *body)
{
    body->state = (void (*))start_pose_2;
    return 1;
}

/* Part step: resets the body's sub-state (unk50) and its progress speed (unk7C, 0x100 = one step a frame),
   then starts place_beside_partner. Returns 1. */
u32 enter_place_beside_partner(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))place_beside_partner;
    body->motionSpeed = 0x100;
    return 1;
}

/* Sets the body's state handler to stop_after_index_bump, which runs on later frames. */
void enter_stop_after_index_bump(struct Actor *body)
{
    body->handler54 = stop_after_index_bump;
}

/* Starts pose 4 of the body: spawns its five child parts, plays sprite action 4 (argument -1 for no value), sets
   sprite mode 1, applies the pose to the parts, clears slot 0x122 to -1, and waits in anim_stop_if_sprite_active. */
void start_pose_4(struct Actor *body)
{
    s32 minusOne;

    spawn_five_children(body);
    minusOne = -1;
    sprite_set_action((struct SpriteObj *)body, 4, minusOne, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    apply_pose_to_parts((struct SpriteObj *)body);
    set_slot_value(0x122, minusOne);
    body->state = (void (*))anim_stop_if_sprite_active;
}

/* Starts pose 2 of the body: plays sprite action 2 (argument -1 for no value), sets sprite mode 1,
   and hands over to start_child_chain. */
void start_pose_2(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, -1, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    body->state = (void (*))start_child_chain;
}

/* Moves body->index on by 5, spawns the five child parts that spawn_five_children numbers below it, then plays sprite action 0 and clears the state so the body stops here. */
void stop_after_index_bump(struct Actor *body)
{
    body->drawDepth += 5;
    spawn_five_children(body);
    sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    body->state = 0;
}

void anim_stop_if_sprite_active(struct Actor *body)
{
    /* Waits for the sprite's animation to end (bit 3, "visible" in the pose flags); then stops the action and clears the state. */
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        body->state = 0;
    }
}

/* Once the sprite's animation flag (bit 3) is set: plays sounds 0x8B and 0x8C, switches to action 7,
   spawns effect 0x1E47 at the target, and spawns a child (art 0x410C) just left of it that is
   pushed onto the body's child list, gets its own sprite node, the body's partner and five parts,
   and starts falling (orbit_parts_falling). The body itself goes on to pose_update_b. */
void float_parts_spawn_part_child(struct Actor *body)
{
    struct Actor *child;

    if (((struct ActorSprite *)body->sprite)->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        child = (struct Actor *)obj_spawn((struct PoolObj *)body->part, 0x410C, body->baseX / 0x100 - 0x15, body->baseY / 0x100 + 1, body->baseZ / 0x100, 1, 1);
        child->child = body->child;
        body->child = child;
        *((u8 *)child + 0x79) |= 1; /* child->flags */
        child->param9C = 0;
        child->node = sprite_node_take();
        child->node->callback = (void (*))child->sprite;
        child->node->unk8 = &child->nodes;
        child->anim = body->anim;
        child->owner = body->owner;
        child->targetX = child->posX;
        child->targetY = child->posY;
        child->dx = 0x14;
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        child->state = (void (*))orbit_parts_falling;
        body->state = (void (*))pose_update_b;
    }
}

extern struct Sys gSys;

#define ACTOR_SPRITE_ANIM_DONE 8 // ActorSprite.flags: the current animation has finished

struct PartNode
{
    struct PartNode *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

typedef void (*BodyFunc)(struct Actor *body);

/* Actor.mode bits 1-2 == 1: the hero is standing on the field */
#define HERO_ON_FIELD(mode) ((6 & (mode)) == 2)

/* ActorData.poseOfs is -1 for the hero driven by the A button, else the B button */
#define HERO_BUTTON(data) (((data)->slot == -1) ? A_BUTTON : B_BUTTON)

/* Float parts falling: the parts sit on a ring around the body's base, the ring's radius being the body's height,
 * which falls under gravity. Parts that reach the ground are released from the list; a part on screen keeps the
 * body alive, and when the heroes' link is due at this height the partner (or its candidate) is linked to it. */
void orbit_parts_falling(struct Actor *body)
{
    struct PartNode *part;
    struct PartNode *prev;
    struct Actor *partner;
    struct Actor *cand;
    struct ActorPart *cand_data;
    s32 on_screen;
    s32 part_index;
    s32 height_px;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 x;
    s32 y;

    body->dx += 0x23;
    body->param9C += body->dx;
    height_px = (s32)body->param9C / 0x100;
    part = (struct PartNode *)&body->nodes;
    prev = part;
    on_screen = 0;
    part_index = 0;
    while (part != 0)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 6) + 0x50;
        x = body->targetX + height_px * (gCosineTable[angle & 0xFF] / 0x40);
        y = body->targetY + (height_px * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if ((((s16)obj_last_x(gWorld->focus24C) << 8) - 0x1000) < x
            && (((s16)obj_last_x(gWorld->focus24C) << 8) + 0x10000) > x
            && ((s16)obj_last_y(gWorld->focus24C) << 8) < y
            && (((s16)obj_last_y(gWorld->focus24C) << 8) + 0xC000) > y)
        {
            on_screen |= 1;
        }
        part->x = x;
        part->y = y;
        if (y > 0x9600)
        {
            ((struct ByteBit7 *)&part->flags1B)->bit7 = 1;
        }
        // Landed on the floor: cut the list here and release the rest of the parts.
        if (part->y <= 0x4000)
        {
            prev->next = 0;
            if (part != 0)
            {
                do
                {
                    part = (struct PartNode *)sprite_node_release((struct SpriteNode *)part);
                } while (part != 0);
            }
            break;
        }
        part_index++;
        prev = part;
        part = part->next;
    }
    partner = body->owner;
    dx = (partner->baseX - body->targetX) / 0x100;
    dy = (partner->baseY - body->targetY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->baseZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand_data = (struct ActorPart *)active_candidate((struct Rec *)partner->part);
    if (cand_data != 0)
    {
        cand = (struct Actor *)((u8 *)cand_data + 8);
        dx = (cand->baseX - body->targetX) / 0x100;
        dy = (cand->baseY - body->targetY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->baseZ <= 0x7FF && (cand->mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)cand, 0xFF);
        }
    }
    if (on_screen == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

static inline void push_node_part(struct Actor *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->baseX, child->baseY, child->baseZ);
    node->next = child->nodes;
    child->nodes = node;
}

/* Once the current animation is done: queues sounds 0x8B and 0x8C, plays action 7, spawns effect
   0x1E47 at the body's target point and an orbit object (0x403D) 21 px left of it, put at the head
   of the body's child chain. The orbit draws its own sprite plus a trail of 3 sprite nodes, circles
   slowly (vspeed 2) around where it was spawned (orbit_parts_gentle) and shares the body's unk6C and
   partner. The body then waits for the end of its animation (pose_update_a). */
void spawn_small_child(struct Actor *body)
{
    struct Actor *orbit;
    s32 minusOne;

    if ((((struct ActorSprite *)body->sprite)->flags & 8) != 0)
    {
        minusOne = -1;
        set_slot_value(0x8B, minusOne);
        set_slot_value(0x8C, minusOne);
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        orbit = (struct Actor *)obj_spawn((struct PoolObj *)body->part, 0x403D, body->baseX / 0x100 - 0x15, body->baseY / 0x100 + 1,
                          body->baseZ / 0x100, 1, 1);
        orbit->child = body->child;
        body->child = orbit;
        ((struct ByteBit0 *)&orbit->flags)->bit0 = 1;
        orbit->param9C = 0;
        orbit->node = sprite_node_take();
        orbit->node->callback = (void (*))orbit->sprite;
        orbit->node->unk8 = &orbit->nodes;
        orbit->anim = body->anim;
        orbit->owner = body->owner;
        orbit->targetX = orbit->posX;
        orbit->targetY = orbit->posY;
        orbit->dx = 2;
        push_node_part(orbit);
        push_node_part(orbit);
        push_node_part(orbit);
        orbit->state = (void (*))orbit_parts_gentle;
        body->state = (void (*))pose_update_a;
    }
}

/* Swings the body's parts around its base at a height that rises each frame, drops parts that
   fall below the screen's top limit, links the body with its partner (or a candidate) when they
   meet, and releases the body once no part is on the focus screen. */
void orbit_parts_gentle(struct Actor *body)
{
    struct PartNode *node;
    struct PartNode *prev;
    struct Actor *partner;
    struct Actor *cand;
    struct ActorPart *candData;
    s32 on_screen;
    s32 part_index;
    s32 height_px;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 x;
    s32 y;

    body->dx += 5;
    body->param9C += body->dx;
    height_px = (s32)body->param9C / 0x100;
    node = (struct PartNode *)&body->nodes;
    prev = node;
    on_screen = 0;
    part_index = 0;
    for (; node != 0; part_index++, prev = node, node = node->next)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 4) + 0x50;
        x = body->targetX + (gCosineTable[angle & 0xFF] / 0x40) * height_px;
        y = body->targetY + ((gSineTable[angle & 0xFF] / 0x40) * height_px) / 2;
        if ((((s16)obj_last_x(gWorld->focus24C) << 8) - 0x1000) < x
            && (((s16)obj_last_x(gWorld->focus24C) << 8) + 0x10000) > x
            && ((s16)obj_last_y(gWorld->focus24C) << 8) < y
            && (((s16)obj_last_y(gWorld->focus24C) << 8) + 0xC000) > y)
        {
            on_screen |= 1;
        }
        node->x = x;
        node->y = y;
        if (y > 0x9600)
        {
            ((struct ByteBit7 *)&node->flags1B)->bit7 = 1;
        }
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = (struct PartNode *)sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
            break;
        }
    }
    partner = body->owner;
    dx = (partner->baseX - body->targetX) / 0x100;
    dy = (partner->baseY - body->targetY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->baseZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    candData = (struct ActorPart *)active_candidate((struct Rec *)partner->part);
    if (candData != 0)
    {
        cand = (struct Actor *)((u8 *)candData + 8);
        dx = (cand->baseX - body->targetX) / 0x100;
        dy = (cand->baseY - body->targetY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->baseZ <= 0x7FF && (candData->body.mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)cand, 0xFF);
        }
    }
    if (on_screen == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Waits for the actor's sprite animation to finish (ACTOR_SPRITE_ANIM_DONE), then hands the body to on_arrive. */
void pose_update_a(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step handler: switch the body to start_anim4_fx_a, which starts animation 4
 * and its effect. Returns 1 so the step runs once. */
s32 enter_start_anim4_fx_a(struct Actor *body)
{
    body->state = (void (*))start_anim4_fx_a;
    return 1;
}

/* Arrival check for a body: once its sprite's current animation has finished, run on_arrive. */
void pose_update_b(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive(body);
    }
}

/* Step: switches the body to start_anim4_fx_b (its next state) and returns 1. */
s32 enter_start_anim4_fx_b(struct Actor *body)
{
    body->state = (void (*))start_anim4_fx_b;
    return 1;
}

/* Sets the body's sub-state to spawn_child_and_stop, which spawns the child and then stops. */
void set_sub_state_spawn_child(struct Actor *body)
{
    body->handler54 = spawn_child_and_stop;
}

/* Clears sound slot 0xAF, starts action 4, spawns effect 0x1E3D at the body's target
   position, and moves the body on to start_pair_anims_a. */
void start_anim4_fx_a(struct Actor *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
    body->state = (void (*)(struct Actor *))start_pair_anims_a;
}

/* Plays the anim-4 burst effect at the body's target point (targets are 8.8 fixed point,
 * so /0x100 gives pixels), then hands the body to start_pair_anims_b. The _a variant does the
 * same and hands over to start_pair_anims_a. */
void start_anim4_fx_b(struct Actor *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
    body->state = (void (*)(struct Actor *))start_pair_anims_b;
}

/* Spawns the 0x4109 animation child of body, sets its flags 1 and 8, and marks it with index 0xFF. Then
   body goes back to action 0 and clears its state. */
void spawn_child_and_stop(struct Actor *body)
{
    struct Actor *child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x4109, (struct PoolObj *)0);
    u8 *flagsPtr;
    s32 flags;

    flagsPtr = &child->flags;
    flags = *flagsPtr;
    flags |= 1;
    flags |= 8;
    *flagsPtr = flags;
    child->drawDepth = 0xFF;
    sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    body->state = 0;
}

/* Starts the pair's animations once the body's sprite has finished (flag bit 3): animation 0x410A on the body and 0x410B on its child, both with their mode bits cleared, then waits 50 frames before pair_wait_then_spawn_small. */
void start_pair_anims_a(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x410A, 0);
        sprite_set_action((struct SpriteObj *)body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        ((struct SpriteFlagBits *)&((struct ActorSprite *)(body->child)->sprite)->flags)->mode = 0;
        body->timer = 0x32;
        body->state = (void (*))pair_wait_then_spawn_small;
    }
}

/* Once the body's sprite has its flag 8 set, starts the pair's animations (0x410A on the body, 0x410B
   on its child), clears the mode bits of both sprites and moves on to pair_wait_then_spawn_part with
   no wait. start_pair_anims_a does the same with a 0x32-frame wait before spawning the small child. */
void start_pair_anims_b(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x410A, 0);
        sprite_set_action((struct SpriteObj *)body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
        ((struct SpriteFlagBits *)&((struct ActorSprite *)(body->child)->sprite)->flags)->mode = 0;
        body->timer = 0;
        body->state = (void (*))pair_wait_then_spawn_part;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, starts the 0x4108 animation on the body and 0x4109 on its child, then switches to spawn_small_child. */
void pair_wait_then_spawn_small(struct Actor *body)
{
    u16 frames = body->timer;

    if ((s16)body->timer > 0)
    {
        body->timer = frames - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x4108, 0);
        sprite_set_action((struct SpriteObj *)body->child, 6, 0x4109, 0);
        body->state = (void (*))spawn_small_child;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, sets the body and its child's
   sprite actions and switches to float_parts_spawn_part_child. */
void pair_wait_then_spawn_part(struct Actor *body)
{
    u16 wait = body->timer;

    if ((s16)body->timer > 0)
    {
        body->timer = wait - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x4108, 0);
        sprite_set_action((struct SpriteObj *)body->child, 6, 0x4109, 0);
        body->state = (void (*))float_parts_spawn_part_child;
    }
}

/* Plays action 8 and starts a move to 0x38 px right of the partner, at the y of the hero
 * standing on the field (halfway between both when both are), then plays slot 0x99 and
 * goes on to step_then_effect. */
void place_by_heroes(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *partner;
    s32 y;
    s32 sumY;

    heroA = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
    heroB = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
    sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
    if (!HERO_ON_FIELD(heroA->mode))
    {
        y = heroB->baseY / 0x100;
    }
    else if (!HERO_ON_FIELD(heroB->mode))
    {
        y = heroA->baseY / 0x100;
    }
    else
    {
        /* the midpoint, in pixels */
        sumY = heroA->baseY + heroB->baseY;
        if (sumY < 0)
        {
            sumY += 0x1FF;
        }
        y = sumY >> 9;
    }
    partner = body->owner;
    place_targets(body, partner->baseX / 0x100 + 0x38, y, 0, 0x100);
    set_motion_start(body, 0x180);
    set_slot_value(0x99, -1);
    body->state = (void (*))step_then_effect;
}

/* Counts down body->wait. When it runs out, every hero on the field gets a linked
 * helper child (0x208E) that slides in and settles; then it waits 0x82 frames and
 * hands over to hero_pair_link. A special-sprite exit (kind 9) is reset first. */
void hero_helper_spawn(struct Actor *body)
{
    struct Actor *hero;
    struct Actor *child;
    u8 *flagsPtr;
    s32 flags;
    s32 waitTicks;
    s32 slot;

    if ((((struct ActorSprite *)body->sprite)->flags & 8) != 0 && ((struct ActorSprite *)body->sprite)->kind == 9)
    {
        sprite_set_action((struct SpriteObj *)body, 10, 0, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
    }
    waitTicks = body->timer;
    waitTicks--;
    body->timer = waitTicks;
    if ((s16)waitTicks <= 0)
    {
        for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
        {
            hero = (struct Actor *)((u8 *)gWorld->slots[slot] + 8);
            if (HERO_ON_FIELD(hero->mode))
            {
                child = (struct Actor *)obj_spawn_linked((struct PoolObj *)hero, 0x208E, (struct PoolObj *)0);
                flagsPtr = &child->flags;
                flags = *flagsPtr;
                flags |= 1;
                *flagsPtr = flags;
                child->drawDepth = hero->drawDepth - 1;
                ((struct ActorSprite *)child->sprite)->scale = 2;
                child->state = (void (*))slide_and_settle;
            }
        }
        body->timer = 0x82;
        body->state = (void (*))hero_pair_link;
    }
}

/*
 * Waits until the timer runs out, or until every on-field hero's attachment (spawned by
 * hero_helper_spawn) has finished growing, then removes those attachments with a burst
 * effect. A fully grown one (scale 0x100) also links to its hero via partner_link_update.
 */
void hero_pair_link(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *hero;
    struct Actor *attachment;
    s32 timer;
    s32 slot;

    timer = body->timer;
    timer--;
    body->timer = timer;
    if ((s16)timer > 0)
    {
        heroA = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        heroB = (struct Actor *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
        /* keep waiting while an attachment is still growing */
        if (HERO_ON_FIELD(heroA->mode) && (BodyFunc)(void (*))(heroA->child)->state != 0)
        {
            return;
        }
        if (HERO_ON_FIELD(heroB->mode) && (BodyFunc)(void (*))(heroB->child)->state != 0)
        {
            return;
        }
    }
    sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct Actor *)((u8 *)gWorld->slots[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 0;
            attachment = hero->child;
            if (attachment != 0)
            {
                if (((struct ActorSprite *)attachment->sprite)->scale == 0x100)
                {
                    effect_spawn_at(0xE8, attachment->baseX / 0x100, attachment->baseY / 0x100, attachment->baseZ / 0x100, hero);
                    partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)hero, 0xFF);
                }
                else
                {
                    effect_spawn_at(0xDF, attachment->baseX / 0x100, attachment->baseY / 0x100, attachment->baseZ / 0x100, hero);
                }
                if (hero->child != 0)
                {
                    obj_release((struct PoolObj *)hero->child);
                }
            }
        }
    }
    body->state = (void (*))(void (*))wait_for_index;
}

/*
 * Attachment grow state: a hero's attachment (spawned by hero_helper_spawn) follows the hero and
 * grows by 4 a frame until full size, then stops. Each press of that hero's button (while
 * flags11E & 0x300 is clear) shrinks it by 0x18 with a puff effect and makes the hero hop;
 * lower_height_then_slide lands the hero and comes back here.
 */
void slide_and_settle(struct Actor *body)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    body->posX = body->part->body.posX;
    body->posY = body->part->body.posY;
    body->posZ = body->part->body.posZ;
    ((struct ActorSprite *)body->sprite)->scale += 4;
    scale = ((struct ActorSprite *)body->sprite)->scale;
    if ((s16)((struct ActorSprite *)body->sprite)->scale > (fullScale = 0x100))
    {
        ((struct ActorSprite *)body->sprite)->scale = fullScale;
        body->state = 0;
        return;
    }
    hero = body->part;
    button = HERO_BUTTON(hero);
    if ((gSys.keys[1].pressed & button) == 0)
    {
        return;
    }
    if ((hero->unk11E & 0x300) != 0)
    {
        return;
    }
    ((struct ActorSprite *)body->sprite)->scale = scale - 0x18;
    if ((s16)((struct ActorSprite *)body->sprite)->scale <= 0)
    {
        ((struct ActorSprite *)body->sprite)->scale = 2;
    }
    effect_spawn_at(0xDF, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
    place_targets(body, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, fullScale);
    /* the hero hops: action 5, lifted by 2 pixels */
    ((struct ModeBits *)&body->part->body.mode)->mode = 0;
    sprite_set_action((struct SpriteObj *)((u8 *)body->part + 8), 5, 0, 0);
    ((struct ModeBits *)&body->part->body.mode)->mode = 1;
    body->part->body.posZ = (body->posZ += 0x200);
    body->state = (void (*))lower_height_then_slide;
}
/* Drops the body by 0xCC per frame, never below the ground (z 0), and keeps its data's z in step. On
 * landing, the data's mode is cleared, action 0 is started on the sprite at +8 of the data, the mode is
 * set back to 1, and the body moves on to slide_and_settle. */
void lower_height_then_slide(struct Actor *body)
{
    s32 height;
    struct ActorPart *data;

    height = body->posZ - 0xCC;
    if (height < 0)
        height = 0;
    data = body->part;
    body->posZ = height;
    data->body.posZ = height;
    if (height == 0)
    {
        ((struct ModeBits *)&data->body.mode)->mode = 0;
        sprite_set_action((struct SpriteObj *)((u8 *)body->part + 8), 0, 0, 0);
        ((struct ModeBits *)&body->part->body.mode)->mode = 1;
        body->state = (void (*))slide_and_settle;
    }
}

/* A helper that has finished its move to the target: when step_motion reports it done, plays action 9,
 * sets the two slot values 0x118 and 0x127 to -1, spawns landing effect 0x1E8A at the target and waits 150
 * frames before hero_helper_spawn takes over. */
void step_then_effect(struct Actor *body)
{
    if ((u8)step_motion(body) == 0)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
        set_slot_value(0x118, -1);
        set_slot_value(0x127, -1);
        effect_spawn_at(0x1E8A, body->baseX / 0x100, body->baseY / 0x100, body->baseZ / 0x100, body);
        body->timer = 0x96;
        body->state = (void (*)(struct Actor *))hero_helper_spawn;
    }
}

/* Puts each hero that is standing on the field back into mode 1 (standing), then hands the
 * body over to place_by_heroes. */
u32 reset_heroes_mode(struct Actor *body)
{
    struct Actor *hero;
    s32 slot;

    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct Actor *)((u8 *)gWorld->slots[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 1;
        }
    }
    body->state = (void (*))place_by_heroes;
}
