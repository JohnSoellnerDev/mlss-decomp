/* Floating parts: five linked parts above a body with their pair animations and falls, and the
 * hero helper attachments. */

#include "global.h"
#include "struct/sprite_flag_bits.h"
#include "struct/world.h"
#include "struct/sprite_node.h"
#include "struct/actor_body.h"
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
#include "ram_routines.h"
#include "battle/partner_contact.h"

extern struct World *gWorld;

static inline void *world_focus(struct World *world)
{
    return world->focus24C;
}


/* Pushes a new sprite part, placed at the body's target, onto the front of its part list. */
static inline void body_push_part(struct ActorBody *body)
{
    struct SpriteNode *node = sprite_node_alloc(body->targetX, body->targetY, body->targetZ);
    struct SpriteNode *head = body->parts;
    node->next = head;
    body->parts = node;
}
extern const s8 gChildChainOffsetTable[];

/* Spawns the five linked parts of this actor (object types 0x40EA-0x40EE, in order), each with
 * flags bits 0 and 3 set and an index 1 to 5 below the actor's own. */
void spawn_five_children(struct ActorBody *body)
{
    struct ActorBody *part;

    part = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x40EA, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 1;
    part = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x40EB, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 2;
    part = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x40EC, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 3;
    part = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x40ED, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 4;
    part = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x40EE, NULL);
    part->flags |= 1;
    part->flags |= 8;
    part->index = body->index - 5;
}

/*
 * Starts a chain of children hanging off a body: once the body's sprite is flagged, it either starts its
 * own start pose (no child) or walks down the child list to the first child with no child of its own (or
 * whose child is idle), nudges that child's position by the chain offset table, spawns the effect there,
 * gives it the body's partner and timing values, and hands it the place_beside_partner state. The body then
 * waits for the sprite to go idle.
 */
void start_child_chain(struct ActorBody *body)
{
    struct ActorBody *child;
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

    if (body->sprite->flags & 0x8)
    {
        if (body->child == NULL)
        {
            body->state = enter_start_pose_4;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 3, -1, 0);
            ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
            apply_pose_to_parts((struct SpriteObj *)body);
            child = body->child;
            srcTime = &body->timeLink;
            srcA0 = &body->unkA0;
            srcA4 = &body->unkA4;
            table = gChildChainOffsetTable;
            cursor = table;
            offset = 0;
            for (;;)
            {
                if (child->child == NULL || child->child->state != NULL)
                {
                    b1 = cursor[0];
                    row1 = table + 1;
                    b2 = *(const s8 *)(offset + (u32)row1);
                    b3 = cursor[2];
                    x = child->x + (b1 << 8);
                    child->x = x;
                    y = child->y + (b2 << 8);
                    child->y = y;
                    z = child->z + (b3 << 8);
                    child->z = z;
                    effect_spawn_at(0xE82, x / 0x100, y / 0x100, z / 0x100, (struct ActorObj *)child);
                    set_slot_value(0x86, -1);
                    ((struct ActorFlagByte *)&child->flags)->bit3 = 0;
                    sprite_set_action((struct SpriteObj *)child, 0, 0x40EF, 0);
                    ((struct SpriteFlagBits *)&child->sprite->flags)->mode = 0;
                    child->partner = body->partner;
                    child->timeLink = *srcTime;
                    child->unkA0 = *srcA0;
                    child->unkA4 = *srcA4;
                    child->unk6C = body->unk6C;
                    ((struct ActorFlagByte *)&child->flags)->bit0 = 0;
                    bits = &child->unk78;
                    *bits = (*bits & 0x1F) | 0x40;
                    child->unk50 = 0;
                    child->state = place_beside_partner;
                    child->unk7C = 0x100;
                    body->state = clear_state_if_sprite_active;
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
void float_above_focus(struct ActorBody *body)
{
    s32 focusX;
    s32 destX;
    s32 toFocus;

    step_motion((struct Actor *)body);
    if (body->tick++ > 5)
    {
        body->tick = 0;
        effect_spawn_at(0xE89, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
    }
    if (body->flags & 0x20)
    {
        obj_list_push_default((struct SpriteObj *)body);
        body->unk5C = (void (*)(struct ActorBody *))approach_contact;
        body->unk60 = (void (*)(struct ActorBody *))approach_slot;
        body->vspeed = 0xFE00;
        if (body->data->hp != 0)
        {
            /* positions are 24.8 fixed point */
            focusX = (s16)obj_last_x(world_focus(gWorld));
            toFocus = focusX - body->targetX / 0x100;
            destX = body->targetX / 0x100 + toFocus;
            place_targets((struct Actor *)body, destX, body->targetY / 0x100, body->targetZ / 0x100, -1);
            set_motion_speed_aux((struct Actor *)body, 0x100, 0xC);
        }
        body->state = draw_while_group_busy;
    }
}

/* Runs a member of an effect group. Each step moves it and drops effect 0xE89 at its position every
   7 frames. Once its flags bit 5 is set it stays until every other member of the group has gone idle
   (state 0), then resets the group's sprite to action 0 and releases this body. */
void draw_while_group_busy(struct ActorBody *body)
{
    struct ActorBody *member;

    step_motion_scaled((struct Actor *)body);
    if (body->tick++ > 5)
    {
        body->tick = 0;
        effect_spawn_at(0xE89, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
    }
    if (body->flags & 0x20)
    {
        member = (struct ActorBody *)body->data->sub8.child;
        while (1)
        {
            if (member == 0)
            {
                sprite_set_action((struct SpriteObj *)((u8 *)body->data + 8), 0, 0, 0);
                break;
            }
            if (member != body && member->state != 0)
            {
                break;
            }
            member = member->child;
        }
        obj_release((struct PoolObj *)body);
    }
}

/* Enters the start_pose_4 state. Nothing else happens here: start_pose_4 does the work on its first run. */
void enter_start_pose_4(struct ActorBody *body)
{
    body->state = start_pose_4;
}

/* Waits for the body's child to be gone. While a child is still out, returns 0 and the body keeps
 * waiting. Once it is gone, moves the body to enter_start_pose_4 and returns 1. */
u32 check_child_gone(struct ActorBody *body)
{
    if (body->child != 0)
    {
        return 0;
    }
    body->state = enter_start_pose_4;
    return 1;
}

/* If the body's data has its effect flag set, places the body beside its partner (48 to the right of
 * the partner's x, the same y) and starts it moving at speed 0x200. Then clears link and hands the
 * body over to float_above_focus. */
void place_beside_partner(struct ActorBody *body)
{
    struct ActorBody *partner = body->partner;

    if (body->data->hp != 0)
    {
        place_targets((struct Actor *)body, partner->targetX / 0x100 + 0x48, partner->targetY / 0x100, 0x14, -1);
        set_motion_start((struct Actor *)body, 0x200);
    }
    body->tick = 0;
    body->state = float_above_focus;
}

/* Drops the body's state once its sprite's animation has ended (sprite flags bit 3), so the next step can take over. */
void clear_state_if_sprite_active(struct ActorBody *body)
{
    if (body->sprite->flags & 0x8)
    {
        body->state = 0;
    }
}

/* Enter step: switches the body to start_pose_2, which sets sprite action 2 on the next frame. Returns 1 (step done). */
u32 enter_start_pose_2(struct ActorBody *body)
{
    body->state = start_pose_2;
    return 1;
}

/* Part step: resets the body's sub-state (unk50) and its progress speed (unk7C, 0x100 = one step a frame),
   then starts place_beside_partner. Returns 1. */
u32 enter_place_beside_partner(struct ActorBody *body)
{
    body->unk50 = 0;
    body->state = place_beside_partner;
    body->unk7C = 0x100;
    return 1;
}

/* Sets the body's state handler to stop_after_index_bump, which runs on later frames. */
void enter_stop_after_index_bump(struct ActorBody *body)
{
    body->unk54 = stop_after_index_bump;
}

/* Starts pose 4 of the body: spawns its five child parts, plays sprite action 4 (argument -1 for no value), sets
   sprite mode 1, applies the pose to the parts, clears slot 0x122 to -1, and waits in anim_stop_if_sprite_active. */
void start_pose_4(struct ActorBody *body)
{
    s32 minusOne;

    spawn_five_children(body);
    minusOne = -1;
    sprite_set_action((struct SpriteObj *)body, 4, minusOne, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    apply_pose_to_parts((struct SpriteObj *)body);
    set_slot_value(0x122, minusOne);
    body->state = anim_stop_if_sprite_active;
}

/* Starts pose 2 of the body: plays sprite action 2 (argument -1 for no value), sets sprite mode 1,
   and hands over to start_child_chain. */
void start_pose_2(struct ActorBody *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, -1, 0);
    ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 1;
    body->state = start_child_chain;
}

/* Moves body->index on by 5, spawns the five child parts that spawn_five_children numbers below it, then plays sprite action 0 and clears the state so the body stops here. */
void stop_after_index_bump(struct ActorBody *body)
{
    body->index += 5;
    spawn_five_children(body);
    sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    body->state = 0;
}

void anim_stop_if_sprite_active(struct ActorBody *body)
{
    /* Waits for the sprite's animation to end (bit 3, "visible" in the pose flags); then stops the action and clears the state. */
    if (body->sprite->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        body->state = 0;
    }
}

/* Once the sprite's animation flag (bit 3) is set: plays sounds 0x8B and 0x8C, switches to action 7,
   spawns effect 0x1E47 at the target, and spawns a child (art 0x410C) just left of it that is
   pushed onto the body's child list, gets its own sprite node, the body's partner and five parts,
   and starts falling (orbit_parts_falling). The body itself goes on to pose_update_b. */
void float_parts_spawn_part_child(struct ActorBody *body)
{
    struct ActorBody *child;

    if (body->sprite->flags & 8)
    {
        set_slot_value(0x8B, -1);
        set_slot_value(0x8C, -1);
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
        child = (struct ActorBody *)obj_spawn((struct PoolObj *)body->data, 0x410C, body->targetX / 0x100 - 0x15, body->targetY / 0x100 + 1, body->targetZ / 0x100, 1, 1);
        child->child = body->child;
        body->child = child;
        *((u8 *)child + 0x79) |= 1; /* child->flags */
        child->timeLink = 0;
        child->node = sprite_node_take();
        child->node->callback = (void (*))child->sprite;
        child->node->unk8 = &child->parts;
        child->unk6C = body->unk6C;
        child->partner = body->partner;
        child->baseX = child->x;
        child->baseY = child->y;
        child->vspeed = 0x14;
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        body_push_part(child);
        child->state = orbit_parts_falling;
        body->state = pose_update_b;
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

typedef void (*BodyFunc)(struct ActorBody *body);

/* ActorBody.mode bits 1-2 == 1: the hero is standing on the field */
#define HERO_ON_FIELD(mode) ((6 & (mode)) == 2)

/* ActorData.poseOfs is -1 for the hero driven by the A button, else the B button */
#define HERO_BUTTON(data) (((data)->slot == -1) ? A_BUTTON : B_BUTTON)

/* Float parts falling: the parts sit on a ring around the body's base, the ring's radius being the body's height,
 * which falls under gravity. Parts that reach the ground are released from the list; a part on screen keeps the
 * body alive, and when the heroes' link is due at this height the partner (or its candidate) is linked to it. */
void orbit_parts_falling(struct ActorBody *body)
{
    struct PartNode *part;
    struct PartNode *prev;
    struct ActorBody *partner;
    struct ActorBody *cand;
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

    body->vspeed += 0x23;
    body->timeLink += body->vspeed;
    height_px = (s32)body->timeLink / 0x100;
    part = (struct PartNode *)&body->parts;
    prev = part;
    on_screen = 0;
    part_index = 0;
    while (part != 0)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 6) + 0x50;
        x = body->baseX + height_px * (gCosineTable[angle & 0xFF] / 0x40);
        y = body->baseY + (height_px * (gSineTable[angle & 0xFF] / 0x40)) / 2;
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
    partner = body->partner;
    dx = (partner->targetX - body->baseX) / 0x100;
    dy = (partner->targetY - body->baseY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    cand_data = (struct ActorPart *)active_candidate((struct Rec *)partner->data);
    if (cand_data != 0)
    {
        cand = (struct ActorBody *)((u8 *)cand_data + 8);
        dx = (cand->targetX - body->baseX) / 0x100;
        dy = (cand->targetY - body->baseY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->targetZ <= 0x7FF && (cand->mode & 0x86) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)cand, 0xFF);
        }
    }
    if (on_screen == 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

static inline void push_node_part(struct ActorBody *child)
{
    struct SpriteNode *node;

    node = sprite_node_alloc(child->targetX, child->targetY, child->targetZ);
    node->next = child->parts;
    child->parts = node;
}

/* Once the current animation is done: queues sounds 0x8B and 0x8C, plays action 7, spawns effect
   0x1E47 at the body's target point and an orbit object (0x403D) 21 px left of it, put at the head
   of the body's child chain. The orbit draws its own sprite plus a trail of 3 sprite nodes, circles
   slowly (vspeed 2) around where it was spawned (orbit_parts_gentle) and shares the body's unk6C and
   partner. The body then waits for the end of its animation (pose_update_a). */
void spawn_small_child(struct ActorBody *body)
{
    struct ActorBody *orbit;
    s32 minusOne;

    if ((body->sprite->flags & 8) != 0)
    {
        minusOne = -1;
        set_slot_value(0x8B, minusOne);
        set_slot_value(0x8C, minusOne);
        sprite_set_action((struct SpriteObj *)body, 7, 0, 0);
        effect_spawn_at(0x1E47, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
        orbit = (struct ActorBody *)obj_spawn((struct PoolObj *)body->data, 0x403D, body->targetX / 0x100 - 0x15, body->targetY / 0x100 + 1,
                          body->targetZ / 0x100, 1, 1);
        orbit->child = body->child;
        body->child = orbit;
        ((struct ByteBit0 *)&orbit->flags)->bit0 = 1;
        orbit->timeLink = 0;
        orbit->node = sprite_node_take();
        orbit->node->callback = (void (*))orbit->sprite;
        orbit->node->unk8 = &orbit->parts;
        orbit->unk6C = body->unk6C;
        orbit->partner = body->partner;
        orbit->baseX = orbit->x;
        orbit->baseY = orbit->y;
        orbit->vspeed = 2;
        push_node_part(orbit);
        push_node_part(orbit);
        push_node_part(orbit);
        orbit->state = orbit_parts_gentle;
        body->state = pose_update_a;
    }
}

/* Swings the body's parts around its base at a height that rises each frame, drops parts that
   fall below the screen's top limit, links the body with its partner (or a candidate) when they
   meet, and releases the body once no part is on the focus screen. */
void orbit_parts_gentle(struct ActorBody *body)
{
    struct PartNode *node;
    struct PartNode *prev;
    struct ActorBody *partner;
    struct ActorBody *cand;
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

    body->vspeed += 5;
    body->timeLink += body->vspeed;
    height_px = (s32)body->timeLink / 0x100;
    node = (struct PartNode *)&body->parts;
    prev = node;
    on_screen = 0;
    part_index = 0;
    for (; node != 0; part_index++, prev = node, node = node->next)
    {
        angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((part_index * 3) << 5, 4) + 0x50;
        x = body->baseX + (gCosineTable[angle & 0xFF] / 0x40) * height_px;
        y = body->baseY + ((gSineTable[angle & 0xFF] / 0x40) * height_px) / 2;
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
    partner = body->partner;
    dx = (partner->targetX - body->baseX) / 0x100;
    dy = (partner->targetY - body->baseY) / 0x100;
    dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
    if (dist - 8 < height_px && height_px < dist + 8 && partner->targetZ <= 0x7FF && (partner->mode & 0x86) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    candData = (struct ActorPart *)active_candidate((struct Rec *)partner->data);
    if (candData != 0)
    {
        cand = (struct ActorBody *)((u8 *)candData + 8);
        dx = (cand->targetX - body->baseX) / 0x100;
        dy = (cand->targetY - body->baseY) / 0x100;
        dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * (dy * 4));
        if (dist - 8 < height_px && height_px < dist + 8 && cand->targetZ <= 0x7FF && (candData->sub8.mode & 0x86) == 2)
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
void pose_update_a(struct ActorBody *body)
{
    if (body->sprite->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive((struct Actor *)body);
    }
}

/* Step handler: switch the body to start_anim4_fx_a, which starts animation 4
 * and its effect. Returns 1 so the step runs once. */
s32 enter_start_anim4_fx_a(struct ActorBody *body)
{
    body->state = start_anim4_fx_a;
    return 1;
}

/* Arrival check for a body: once its sprite's current animation has finished, run on_arrive. */
void pose_update_b(struct ActorBody *body)
{
    if (body->sprite->flags & ACTOR_SPRITE_ANIM_DONE)
    {
        on_arrive((struct Actor *)body);
    }
}

/* Step: switches the body to start_anim4_fx_b (its next state) and returns 1. */
s32 enter_start_anim4_fx_b(struct ActorBody *body)
{
    body->state = start_anim4_fx_b;
    return 1;
}

/* Sets the body's sub-state to spawn_child_and_stop, which spawns the child and then stops. */
void set_sub_state_spawn_child(struct ActorBody *body)
{
    body->unk54 = spawn_child_and_stop;
}

/* Clears sound slot 0xAF, starts action 4, spawns effect 0x1E3D at the body's target
   position, and moves the body on to start_pair_anims_a. */
void start_anim4_fx_a(struct ActorBody *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
    body->state = start_pair_anims_a;
}

/* Plays the anim-4 burst effect at the body's target point (targets are 8.8 fixed point,
 * so /0x100 gives pixels), then hands the body to start_pair_anims_b. The _a variant does the
 * same and hands over to start_pair_anims_a. */
void start_anim4_fx_b(struct ActorBody *body)
{
    set_slot_value(0xAF, -1);
    sprite_set_action((struct SpriteObj *)body, 4, 0, 0);
    effect_spawn_at(0x1E3D, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
    body->state = start_pair_anims_b;
}

/* Spawns the 0x4109 animation child of body, sets its flags 1 and 8, and marks it with index 0xFF. Then
   body goes back to action 0 and clears its state. */
void spawn_child_and_stop(struct ActorBody *body)
{
    struct ActorBody *child = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)body, 0x4109, (struct PoolObj *)0);
    u8 *flagsPtr;
    s32 flags;

    flagsPtr = &child->flags;
    flags = *flagsPtr;
    flags |= 1;
    flags |= 8;
    *flagsPtr = flags;
    child->index = 0xFF;
    sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    body->state = 0;
}

/* Starts the pair's animations once the body's sprite has finished (flag bit 3): animation 0x410A on the body and 0x410B on its child, both with their mode bits cleared, then waits 50 frames before pair_wait_then_spawn_small. */
void start_pair_anims_a(struct ActorBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x410A, 0);
        sprite_set_action((struct SpriteObj *)body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        ((struct SpriteFlagBits *)&body->child->sprite->flags)->mode = 0;
        body->wait = 0x32;
        body->state = pair_wait_then_spawn_small;
    }
}

/* Once the body's sprite has its flag 8 set, starts the pair's animations (0x410A on the body, 0x410B
   on its child), clears the mode bits of both sprites and moves on to pair_wait_then_spawn_part with
   no wait. start_pair_anims_a does the same with a 0x32-frame wait before spawning the small child. */
void start_pair_anims_b(struct ActorBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x410A, 0);
        sprite_set_action((struct SpriteObj *)body->child, 0, 0x410B, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
        ((struct SpriteFlagBits *)&body->child->sprite->flags)->mode = 0;
        body->wait = 0;
        body->state = pair_wait_then_spawn_part;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, starts the 0x4108 animation on the body and 0x4109 on its child, then switches to spawn_small_child. */
void pair_wait_then_spawn_small(struct ActorBody *body)
{
    u16 frames = body->wait;

    if ((s16)body->wait > 0)
    {
        body->wait = frames - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x4108, 0);
        sprite_set_action((struct SpriteObj *)body->child, 6, 0x4109, 0);
        body->state = spawn_small_child;
    }
}

/* Counts body->wait down one frame at a time. When it runs out, sets the body and its child's
   sprite actions and switches to float_parts_spawn_part_child. */
void pair_wait_then_spawn_part(struct ActorBody *body)
{
    u16 wait = body->wait;

    if ((s16)body->wait > 0)
    {
        body->wait = wait - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x4108, 0);
        sprite_set_action((struct SpriteObj *)body->child, 6, 0x4109, 0);
        body->state = float_parts_spawn_part_child;
    }
}

/* Plays action 8 and starts a move to 0x38 px right of the partner, at the y of the hero
 * standing on the field (halfway between both when both are), then plays slot 0x99 and
 * goes on to step_then_effect. */
void place_by_heroes(struct ActorBody *body)
{
    struct ActorBody *heroA;
    struct ActorBody *heroB;
    struct ActorBody *partner;
    s32 y;
    s32 sumY;

    heroA = (struct ActorBody *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
    heroB = (struct ActorBody *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
    sprite_set_action((struct SpriteObj *)body, 8, 0, 0);
    if (!HERO_ON_FIELD(heroA->mode))
    {
        y = heroB->targetY / 0x100;
    }
    else if (!HERO_ON_FIELD(heroB->mode))
    {
        y = heroA->targetY / 0x100;
    }
    else
    {
        /* the midpoint, in pixels */
        sumY = heroA->targetY + heroB->targetY;
        if (sumY < 0)
        {
            sumY += 0x1FF;
        }
        y = sumY >> 9;
    }
    partner = body->partner;
    place_targets((struct Actor *)body, partner->targetX / 0x100 + 0x38, y, 0, 0x100);
    set_motion_start((struct Actor *)body, 0x180);
    set_slot_value(0x99, -1);
    body->state = step_then_effect;
}

/* Counts down body->wait. When it runs out, every hero on the field gets a linked
 * helper child (0x208E) that slides in and settles; then it waits 0x82 frames and
 * hands over to hero_pair_link. A special-sprite exit (kind 9) is reset first. */
void hero_helper_spawn(struct ActorBody *body)
{
    struct ActorBody *hero;
    struct ActorBody *child;
    u8 *flagsPtr;
    s32 flags;
    s32 waitTicks;
    s32 slot;

    if ((body->sprite->flags & 8) != 0 && body->sprite->kind == 9)
    {
        sprite_set_action((struct SpriteObj *)body, 10, 0, 0);
        ((struct SpriteFlagBits *)&body->sprite->flags)->mode = 0;
    }
    waitTicks = body->wait;
    waitTicks--;
    body->wait = waitTicks;
    if ((s16)waitTicks <= 0)
    {
        for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
        {
            hero = (struct ActorBody *)((u8 *)gWorld->slots[slot] + 8);
            if (HERO_ON_FIELD(hero->mode))
            {
                child = (struct ActorBody *)obj_spawn_linked((struct PoolObj *)hero, 0x208E, (struct PoolObj *)0);
                flagsPtr = &child->flags;
                flags = *flagsPtr;
                flags |= 1;
                *flagsPtr = flags;
                child->index = hero->index - 1;
                child->sprite->scale = 2;
                child->state = slide_and_settle;
            }
        }
        body->wait = 0x82;
        body->state = hero_pair_link;
    }
}

/*
 * Waits until the timer runs out, or until every on-field hero's attachment (spawned by
 * hero_helper_spawn) has finished growing, then removes those attachments with a burst
 * effect. A fully grown one (scale 0x100) also links to its hero via partner_link_update.
 */
void hero_pair_link(struct ActorBody *body)
{
    struct ActorBody *heroA;
    struct ActorBody *heroB;
    struct ActorBody *hero;
    struct ActorBody *attachment;
    s32 timer;
    s32 slot;

    timer = body->wait;
    timer--;
    body->wait = timer;
    if ((s16)timer > 0)
    {
        heroA = (struct ActorBody *)((u8 *)gWorld->slots[HERO_SLOT_A] + 8);
        heroB = (struct ActorBody *)((u8 *)gWorld->slots[HERO_SLOT_B] + 8);
        /* keep waiting while an attachment is still growing */
        if (HERO_ON_FIELD(heroA->mode) && (BodyFunc)heroA->child->state != 0)
        {
            return;
        }
        if (HERO_ON_FIELD(heroB->mode) && (BodyFunc)heroB->child->state != 0)
        {
            return;
        }
    }
    sprite_set_action((struct SpriteObj *)body, 0xB, 0, 0);
    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct ActorBody *)((u8 *)gWorld->slots[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 0;
            attachment = hero->child;
            if (attachment != 0)
            {
                if (attachment->sprite->scale == 0x100)
                {
                    effect_spawn_at(0xE8, attachment->targetX / 0x100, attachment->targetY / 0x100, attachment->targetZ / 0x100, (struct ActorObj *)hero);
                    partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)hero, 0xFF);
                }
                else
                {
                    effect_spawn_at(0xDF, attachment->targetX / 0x100, attachment->targetY / 0x100, attachment->targetZ / 0x100, (struct ActorObj *)hero);
                }
                if (hero->child != 0)
                {
                    obj_release((struct PoolObj *)hero->child);
                }
            }
        }
    }
    body->state = (void (*)(struct ActorBody *))wait_for_index;
}

/*
 * Attachment grow state: a hero's attachment (spawned by hero_helper_spawn) follows the hero and
 * grows by 4 a frame until full size, then stops. Each press of that hero's button (while
 * flags11E & 0x300 is clear) shrinks it by 0x18 with a puff effect and makes the hero hop;
 * lower_height_then_slide lands the hero and comes back here.
 */
void slide_and_settle(struct ActorBody *body)
{
    struct ActorPart *hero;
    u16 scale;
    s32 fullScale;
    u32 button;

    body->x = body->data->sub8.posX;
    body->y = body->data->sub8.posY;
    body->z = body->data->sub8.posH;
    body->sprite->scale += 4;
    scale = body->sprite->scale;
    if ((s16)body->sprite->scale > (fullScale = 0x100))
    {
        body->sprite->scale = fullScale;
        body->state = 0;
        return;
    }
    hero = body->data;
    button = HERO_BUTTON(hero);
    if ((gSys.keys[1].pressed & button) == 0)
    {
        return;
    }
    if ((hero->unk11E & 0x300) != 0)
    {
        return;
    }
    body->sprite->scale = scale - 0x18;
    if ((s16)body->sprite->scale <= 0)
    {
        body->sprite->scale = 2;
    }
    effect_spawn_at(0xDF, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
    place_targets((struct Actor *)body, body->x / 0x100, body->y / 0x100, body->z / 0x100, fullScale);
    /* the hero hops: action 5, lifted by 2 pixels */
    ((struct ModeBits *)&body->data->sub8.mode)->mode = 0;
    sprite_set_action((struct SpriteObj *)((u8 *)body->data + 8), 5, 0, 0);
    ((struct ModeBits *)&body->data->sub8.mode)->mode = 1;
    body->data->sub8.posH = (body->z += 0x200);
    body->state = lower_height_then_slide;
}
/* Drops the body by 0xCC per frame, never below the ground (z 0), and keeps its data's z in step. On
 * landing, the data's mode is cleared, action 0 is started on the sprite at +8 of the data, the mode is
 * set back to 1, and the body moves on to slide_and_settle. */
void lower_height_then_slide(struct ActorBody *body)
{
    s32 height;
    struct ActorPart *data;

    height = body->z - 0xCC;
    if (height < 0)
        height = 0;
    data = body->data;
    body->z = height;
    data->sub8.posH = height;
    if (height == 0)
    {
        ((struct ModeBits *)&data->sub8.mode)->mode = 0;
        sprite_set_action((struct SpriteObj *)((u8 *)body->data + 8), 0, 0, 0);
        ((struct ModeBits *)&body->data->sub8.mode)->mode = 1;
        body->state = slide_and_settle;
    }
}

/* A helper that has finished its move to the target: when step_motion reports it done, plays action 9,
 * sets the two slot values 0x118 and 0x127 to -1, spawns landing effect 0x1E8A at the target and waits 150
 * frames before hero_helper_spawn takes over. */
void step_then_effect(struct ActorBody *body)
{
    if ((u8)step_motion((struct Actor *)body) == 0)
    {
        sprite_set_action((struct SpriteObj *)body, 9, 0, 0);
        set_slot_value(0x118, -1);
        set_slot_value(0x127, -1);
        effect_spawn_at(0x1E8A, body->targetX / 0x100, body->targetY / 0x100, body->targetZ / 0x100, (struct ActorObj *)body);
        body->wait = 0x96;
        body->state = hero_helper_spawn;
    }
}

/* Puts each hero that is standing on the field back into mode 1 (standing), then hands the
 * body over to place_by_heroes. */
u32 reset_heroes_mode(struct ActorBody *body)
{
    struct ActorBody *hero;
    s32 slot;

    for (slot = HERO_SLOT_A; slot <= HERO_SLOT_B; slot++)
    {
        hero = (struct ActorBody *)((u8 *)gWorld->slots[slot] + 8);
        if (HERO_ON_FIELD(hero->mode))
        {
            ((struct ModeBits *)&hero->mode)->mode = 1;
        }
    }
    body->state = place_by_heroes;
}
