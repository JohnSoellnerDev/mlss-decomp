#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_span.h"
#include "struct/obj_flags.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_regroup.h"
#include "system/agb_main.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct HeroLowFlagBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
};


extern struct World *gWorld;

struct Sprite;
struct Actor;
struct Sprite *find_lowest_order_pose(struct Actor *obj);
u32 mt19937_next(void);
s32 rand_below(s32 a, u32 b);

static inline void copy_pose_offsets(struct Actor *src, struct Actor *dst)
{
    dst->posX = src->posX + (((s8 *)src->part->ext)[4] << 8);
    dst->posY = src->posY + (((s8 *)src->part->ext)[5] << 8);
    dst->posZ = src->posZ + (((s8 *)src->part->ext)[6] << 8) - 0xC00;
}

/* Regroups the heroes after a pair action: puts hero B where hero A's target is, resets the frame of every
 * hero in the chain and of every linked object, rebuilds the place order of the party slots, and starts
 * the pair's action on hero A. */
void pair_regroup(struct Actor *body)
{
    struct ActorPart *hero_a = gWorld->slots[HERO_SLOT_A];
    struct Actor *body_a = &hero_a->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    struct Actor *partner = body->owner;
    struct Actor *node;
    struct WorldLink *entry;
    struct Actor *spawned;
    struct Actor *slot;
    u32 last_place;
    u32 place;
    s32 mode;

    effect_spawn_at(0x2FBA, body_a->posX / 0x100, body_a->posY / 0x100, body_a->posZ / 0x100 + 8, body_a);
    body_b->posX = body_a->baseX;
    body_b->posY = body_a->baseY;
    body_b->posZ = body_a->baseZ;
    body_b->drawDepth = body_a->drawDepth - 1;
    if (gWorld->flagsC.byte & 8)
    {
        for (node = body_a; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = body_b; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = partner; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = (struct WorldLink *)gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    else
    {
        for (node = body_a; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = body_b; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (node = partner; node != NULL; node = node->child)
            node->motionSpeed = 0x100;
        for (entry = (struct WorldLink *)gWorld->layers; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    spawned = (struct Actor *)obj_spawn_linked((struct PoolObj *)body_a, 0, (struct PoolObj *)0);
    ((struct HeroLowFlagBits *)&spawned->flags)->bit0 = 1;
    ((struct HeroLowFlagBits *)&spawned->flags)->bit2 = 1;
    last_place = partner->part->counter;
    place = last_place;
    body_a->param9C = last_place;
    body_a->paramA0 = 0;
    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == partner->part->counter)
            break;
        slot = &gWorld->slots[place]->body;
        slot->param9C = -2;
        if ((slot->mode & 6) == 4 && !(slot->part->flags110 & 0x20))
        {
            gWorld->slots[last_place]->body.param9C = place;
            last_place = place;
            body_a->paramA0++;
        }
    }
    gWorld->slots[last_place]->body.param9C = -1;
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 2, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 2, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_b->param9C = body_a->param9C;
    body_b->paramA0 = 1;
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x1400;
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    body->state = (void (*)(struct Actor *))pair_action_a_start;
}

/*
 * First, slowest round of the partner roulette: the cursor blinks from slot to
 * slot (30 frames dark, 20 lit). Letting go of A stops it (on the lit slot, or a
 * miss when it's dark); after two laps both heroes take their next pose and the
 * faster round, pair_action_a_hold, takes over.
 */
void pair_action_a_start(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))pair_action_b_follow_partner;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flagsC.byte & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->paramA8 > 0)
        return;

    /* blink off */
    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0x1E00;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x1400;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    /* out of laps: next pose for both heroes, then the faster round */
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 3, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 3, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_b->paramA0 = 2;
    body_b->paramA8 = 0xF00;
    body->state = (void (*)(struct Actor *))pair_action_a_hold;
}

/* Pair action while hero A is the leader: releasing A drops both heroes into their poses and
   hands the body to the next pair state. While A is held, hero B's countdown timer runs down;
   each time it expires, B toggles between waiting and stepping to the next partner slot, and
   once B's counter runs out both heroes take their poses and the body moves to pair_action_pick_partner. */
void pair_action_a_hold(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 timer;
    s32 next_timer;
    s32 *cursor_timer;
    s32 mode;
    s8 pose_kind;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))hero_b_to_partner_slow;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    timer = *cursor_timer;
    next_timer = (gWorld->flagsC.byte & 8) ? timer - 0xCC : timer - 0x100;
    *cursor_timer = next_timer;
    if (body_b->paramA8 > 0)
        return;

    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0x1400;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    body_b->paramA4 = 1;
    body_b->paramA8 = 0xF00;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    set_slot_value(0x116, -1);
    pose_kind = body_a->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action((struct SpriteObj *)body_a, 4, 0x2032, 0);
        body_a->sprite->flags.bits.mode = 0;
    }
    pose_kind = body_b->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action((struct SpriteObj *)body_b, 4, 0x2061, 0);
        body_b->sprite->flags.bits.mode = 0;
    }
    body_a->drawDepth = body_b->drawDepth - 1;
    body_b->paramA0 = 5;
    body_b->paramA8 = 0x700;
    body->state = (void (*)(struct Actor *))pair_action_pick_partner;
}

/*
 * Last, slowest round of the partner roulette: the cursor blinks from slot to
 * slot. Letting go of A stops it (on the lit slot, or a miss when it's dark);
 * if A is held through every lap, a random occupied slot becomes the partner.
 */
void pair_action_pick_partner(struct Actor *body)
{
    struct Actor *body_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct ActorPart *hero_b = gWorld->slots[HERO_SLOT_B];
    struct Actor *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;
    s32 occupied;
    s32 i;

    if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts((struct SpriteObj *)body_a);
        if ((u32)body_b->paramA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = (void (*)(struct Actor *))hero_b_to_partner_fast;
        return;
    }

    cursor_timer = &hero_b->body.paramA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flagsC.byte & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->paramA8 > 0)
        return;

    /* blink off */
    if ((u32)body_b->paramA4 != 0)
    {
        body_b->paramA4 = 0;
        body_b->paramA8 = 0xA00;
        sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->paramA4 = 1;
    body_b->paramA8 = 0x700;
    sprite_set_action((struct SpriteObj *)body_a->child, (gWorld->flagsC.byte & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->param9C = gWorld->slots[body_b->param9C]->body.param9C;
    if (body_b->param9C == -1)
    {
        body_b->paramA0--;
        body_b->param9C = body_a->param9C;
    }
    body_a->owner = (&gWorld->slots[body_b->param9C]->body);
    copy_pose_offsets(body_a->owner, body_a->child);
    (body_a->child)->sprite->unkE = find_lowest_order_pose(body_a->child)->unkE - 2;
    if (body_b->paramA0 > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    obj_free_parts((struct SpriteObj *)body_a);
    display_flush();
    obj_release((struct PoolObj *)body_a->child);
    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct Actor *slot = &gWorld->slots[i]->body;
        if (slot->param9C != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                body_a->owner = slot;
        }
    }
    body->state = (void (*)(struct Actor *))pair_action_b_follow_a;
}
