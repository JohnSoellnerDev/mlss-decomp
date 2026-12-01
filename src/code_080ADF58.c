#include "global.h"
#include "ram_routines.h"

struct HeroSprite
{
    u8 filler0[0x02];
    s16 ofsY;
    u8 filler4[0x0E - 0x04];
    u16 unkE;
    u8 filler10[0x11 - 0x10];
    u8 mirror;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 frame;
};

struct HeroSpriteBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct HeroLowFlagBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
};

struct HeroSpan
{
    s16 a;
    s16 b;
};

struct HeroData
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s8 *offsets;
    u8 filler0E8[0xEC - 0xE8];
    s16 poseIndex;
    u8 filler0EE[0xF4 - 0xEE];
    u8 count;
    u8 filler0F5[0xF6 - 0xF5];
    s16 unkF6;
    u8 filler0F8[0x110 - 0xF8];
    u8 unk110;
    u8 unk111;
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
};

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x24 - 0x1C];
    u16 count;
    u8 filler26[0x28 - 0x26];
    struct HeroData *data;
    struct HeroBody *partner;
    struct HeroBody *next;
    u8 filler34[0x38 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct HeroBody *);
    u32 unk50;
    u8 filler54[0x6C - 0x54];
    void *anim;
    u8 filler70[0x75 - 0x70];
    u8 order;
    u8 mode;
    u8 filler77[0x79 - 0x77];
    u8 flags;
    u16 rate;
    u16 frame;
    s16 progress;
    u8 filler80[0x84 - 0x80];
    struct HeroSpan span;
    u8 filler88[0x92 - 0x88];
    u16 height;
    u8 filler94[0x9C - 0x94];
    u32 place;
    s32 counter;
    u32 unkA4; /* partner roulette: cursor lit over a slot */
    s32 unkA8; /* partner roulette: 8.8 frames until the cursor blinks */
    s16 step;
    u16 timer;
    u8 filler0B0[0xB2 - 0xB0];
    u16 vel;
    u8 filler0B4[0xC3 - 0xB4];
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 filler0C6[0xCA - 0xC6];
    u16 scale;
    u8 cc;
};

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

struct World
{
    u8 filler0[0x0C];
    u8 flags;
    u8 filler0D[0x58 - 0x0D];
    struct Hero *slots[6];
    struct Hero *heroA;
    struct Hero *heroB;
    struct WorldLink *list;
    u8 filler7C[0x24C - 0x7C];
    void *trackedObj;
};

struct WorldLink
{
    struct WorldLink *next;
    u32 unk4;
    void *obj;
};

struct ObjFlags
{
    u8 filler0[0x20];
    u8 flags;
};

struct KeyState
{
    u8 filler0[0x3C];
    u16 held;
};

extern struct KeyState gSys;

extern struct World *gWorld;

void sprite_set_action(struct HeroBody *obj, u32 action, u32 arg, u32 extra);
void set_slot_value(u32 id, s32 value);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 z, struct HeroBody *owner);
void display_flush(void);
void obj_free_parts(struct HeroBody *body);
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y);
struct HeroSprite *find_lowest_order_pose(struct HeroBody *body);
void pair_action_b_follow_a(struct HeroBody *body);
void pair_action_b_follow_partner(struct HeroBody *body);
void pair_action_a_hold(struct HeroBody *body);
void pair_action_a_start(struct HeroBody *body);
struct HeroBody *obj_spawn_linked(struct HeroBody *parent, u32 kind, u32 value);
void hero_b_to_partner_slow(struct HeroBody *body);
void pair_action_pick_partner(struct HeroBody *body);
u32 mt19937_next(void);
s32 rand_below(s32 a, u32 b);
void obj_release(struct HeroBody *obj);
void hero_b_to_partner_fast(struct HeroBody *body);

static inline void copy_pose_offsets(struct HeroBody *src, struct HeroBody *dst)
{
    dst->x = src->x + (src->data->offsets[4] << 8);
    dst->y = src->y + (src->data->offsets[5] << 8);
    dst->z = src->z + (src->data->offsets[6] << 8) - 0xC00;
}

/* Regroups the heroes after a pair action: puts hero B where hero A's target is, resets the frame of every
 * hero in the chain and of every linked object, rebuilds the place order of the party slots, and starts
 * the pair's action on hero A. */
void pair_regroup(struct HeroBody *body)
{
    struct Hero *hero_a = gWorld->heroA;
    struct HeroBody *body_a = &hero_a->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    struct HeroBody *partner = body->partner;
    struct HeroBody *node;
    struct WorldLink *entry;
    struct HeroBody *spawned;
    struct HeroBody *slot;
    u32 last_place;
    u32 place;
    s32 mode;

    effect_spawn_at(0x2FBA, body_a->x / 0x100, body_a->y / 0x100, body_a->z / 0x100 + 8, body_a);
    body_b->x = body_a->targetX;
    body_b->y = body_a->targetY;
    body_b->z = body_a->targetZ;
    body_b->order = body_a->order - 1;
    if (gWorld->flags & 8)
    {
        for (node = body_a; node != NULL; node = node->next)
            node->frame = 0x100;
        for (node = body_b; node != NULL; node = node->next)
            node->frame = 0x100;
        for (node = partner; node != NULL; node = node->next)
            node->frame = 0x100;
        for (entry = gWorld->list; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    else
    {
        for (node = body_a; node != NULL; node = node->next)
            node->frame = 0x100;
        for (node = body_b; node != NULL; node = node->next)
            node->frame = 0x100;
        for (node = partner; node != NULL; node = node->next)
            node->frame = 0x100;
        for (entry = gWorld->list; entry != NULL; entry = entry->next)
        {
            if (entry->obj != NULL)
                ((struct ObjFlags *)entry->obj)->flags = 0x10;
        }
    }
    spawned = obj_spawn_linked(body_a, 0, 0);
    ((struct HeroLowFlagBits *)&spawned->flags)->bit0 = 1;
    ((struct HeroLowFlagBits *)&spawned->flags)->bit2 = 1;
    last_place = partner->data->count;
    place = last_place;
    body_a->place = last_place;
    body_a->counter = 0;
    for (;;)
    {
        if (++place == 6)
            place = 0;
        if (place == partner->data->count)
            break;
        slot = &gWorld->slots[place]->body;
        slot->place = -2;
        if ((slot->mode & 6) == 4 && !(slot->data->unk110 & 0x20))
        {
            gWorld->slots[last_place]->body.place = place;
            last_place = place;
            body_a->counter++;
        }
    }
    gWorld->slots[last_place]->body.place = -1;
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action(body_a, 2, 0x2032, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action(body_b, 2, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body_b->place = body_a->place;
    body_b->counter = 1;
    body_b->unkA4 = 1;
    body_b->unkA8 = 0x1400;
    body_a->partner = &gWorld->slots[body_b->place]->body;
    copy_pose_offsets(body_a->partner, body_a->next);
    sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 0 : 2, 0x2093, 0);
    body_a->next->sprite->unkE = find_lowest_order_pose(body_a->next)->unkE - 2;
    body->state = pair_action_a_start;
}

/*
 * First, slowest round of the partner roulette: the cursor blinks from slot to
 * slot (30 frames dark, 20 lit). Letting go of A stops it (on the lit slot, or a
 * miss when it's dark); after two laps both heroes take their next pose and the
 * faster round, pair_action_a_hold, takes over.
 */
void pair_action_a_start(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;

    if (((gSys.held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(body_a);
        if (body_b->unkA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = pair_action_b_follow_partner;
        return;
    }

    cursor_timer = &hero_b->body.unkA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flags & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->unkA8 > 0)
        return;

    /* blink off */
    if (body_b->unkA4 != 0)
    {
        body_b->unkA4 = 0;
        body_b->unkA8 = 0x1E00;
        sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->unkA4 = 1;
    body_b->unkA8 = 0x1400;
    sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->place = gWorld->slots[body_b->place]->body.place;
    if (body_b->place == -1)
    {
        body_b->counter--;
        body_b->place = body_a->place;
    }
    body_a->partner = &gWorld->slots[body_b->place]->body;
    copy_pose_offsets(body_a->partner, body_a->next);
    body_a->next->sprite->unkE = find_lowest_order_pose(body_a->next)->unkE - 2;
    if (body_b->counter > 0)
        return;

    /* out of laps: next pose for both heroes, then the faster round */
    set_slot_value(0x116, -1);
    mode = body_a->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action(body_a, 3, 0x2032, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    mode = body_b->mode & 6;
    if (mode == 2 || mode == 4)
    {
        sprite_set_action(body_b, 3, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body_b->counter = 2;
    body_b->unkA8 = 0xF00;
    body->state = pair_action_a_hold;
}

/* Pair action while hero A is the leader: releasing A drops both heroes into their poses and
   hands the body to the next pair state. While A is held, hero B's countdown timer runs down;
   each time it expires, B toggles between waiting and stepping to the next partner slot, and
   once B's counter runs out both heroes take their poses and the body moves to pair_action_pick_partner. */
void pair_action_a_hold(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 timer;
    s32 next_timer;
    s32 *cursor_timer;
    s32 mode;
    s8 pose_kind;

    if (((gSys.held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(body_a);
        if (body_b->unkA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = hero_b_to_partner_slow;
        return;
    }

    cursor_timer = &hero_b->body.unkA8;
    timer = *cursor_timer;
    next_timer = (gWorld->flags & 8) ? timer - 0xCC : timer - 0x100;
    *cursor_timer = next_timer;
    if (body_b->unkA8 > 0)
        return;

    if (body_b->unkA4 != 0)
    {
        body_b->unkA4 = 0;
        body_b->unkA8 = 0x1400;
        sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    body_b->unkA4 = 1;
    body_b->unkA8 = 0xF00;
    sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->place = gWorld->slots[body_b->place]->body.place;
    if (body_b->place == -1)
    {
        body_b->counter--;
        body_b->place = body_a->place;
    }
    body_a->partner = &gWorld->slots[body_b->place]->body;
    copy_pose_offsets(body_a->partner, body_a->next);
    body_a->next->sprite->unkE = find_lowest_order_pose(body_a->next)->unkE - 2;
    if (body_b->counter > 0)
        return;

    set_slot_value(0x116, -1);
    pose_kind = body_a->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action(body_a, 4, 0x2032, 0);
        ((struct HeroSpriteBits *)&body_a->sprite->flags)->mode = 0;
    }
    pose_kind = body_b->mode & 6;
    if (pose_kind == 2 || pose_kind == 4)
    {
        sprite_set_action(body_b, 4, 0x2061, 0);
        ((struct HeroSpriteBits *)&body_b->sprite->flags)->mode = 0;
    }
    body_a->order = body_b->order - 1;
    body_b->counter = 5;
    body_b->unkA8 = 0x700;
    body->state = pair_action_pick_partner;
}

/*
 * Last, slowest round of the partner roulette: the cursor blinks from slot to
 * slot. Letting go of A stops it (on the lit slot, or a miss when it's dark);
 * if A is held through every lap, a random occupied slot becomes the partner.
 */
void pair_action_pick_partner(struct HeroBody *body)
{
    struct HeroBody *body_a = &gWorld->heroA->body;
    struct Hero *hero_b = gWorld->heroB;
    struct HeroBody *body_b = &hero_b->body;
    s32 remaining;
    s32 next_remaining;
    s32 *cursor_timer;
    s32 mode;
    s32 occupied;
    s32 i;

    if (((gSys.held ^ A_BUTTON) & A_BUTTON) != 0)
    {
        display_flush();
        obj_free_parts(body_a);
        if (body_b->unkA4 != 0)
        {
            body_set_pose(6, body_a, 0x16, -0x28);
            mode = body->mode & 6;
            if (mode == 2 || mode == 4)
                body->state = pair_action_b_follow_a;
            return;
        }
        body_set_pose(1, body_a, 0x16, -0x28);
        mode = body->mode & 6;
        if (mode == 2 || mode == 4)
            body->state = hero_b_to_partner_fast;
        return;
    }

    cursor_timer = &hero_b->body.unkA8;
    remaining = *cursor_timer;
    next_remaining = (gWorld->flags & 8) ? remaining - 0xCC : remaining - 0x100;
    *cursor_timer = next_remaining;
    if (body_b->unkA8 > 0)
        return;

    /* blink off */
    if (body_b->unkA4 != 0)
    {
        body_b->unkA4 = 0;
        body_b->unkA8 = 0xA00;
        sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 1 : 3, 0x2093, 0);
        return;
    }

    /* blink on, over the next slot of the ring (-1 ends a lap) */
    body_b->unkA4 = 1;
    body_b->unkA8 = 0x700;
    sprite_set_action(body_a->next, (gWorld->flags & 0x10) ? 0 : 2, 0x2093, 0);
    body_b->place = gWorld->slots[body_b->place]->body.place;
    if (body_b->place == -1)
    {
        body_b->counter--;
        body_b->place = body_a->place;
    }
    body_a->partner = &gWorld->slots[body_b->place]->body;
    copy_pose_offsets(body_a->partner, body_a->next);
    body_a->next->sprite->unkE = find_lowest_order_pose(body_a->next)->unkE - 2;
    if (body_b->counter > 0)
        return;

    /* out of laps: pick an occupied slot at random (reservoir sampling) */
    obj_free_parts(body_a);
    display_flush();
    obj_release(body_a->next);
    occupied = 0;
    for (i = 0; i < 6; i++)
    {
        struct HeroBody *slot = &gWorld->slots[i]->body;
        if (slot->place != -2)
        {
            occupied++;
            if (rand_below(occupied, mt19937_next()) == 0)
                body_a->partner = slot;
        }
    }
    body->state = pair_action_b_follow_a;
}
