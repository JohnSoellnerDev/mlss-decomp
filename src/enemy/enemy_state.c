/* Enemy random-pose and wander choices and the first enemy state handlers. */

#include "global.h"
#include "struct/bit6_byte.h"
#include "struct/sprite.h"
#include "struct/enemy.h"
#include "struct/owner.h"
#include "structs.h"
#include "enemy/enemy_state.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "enemy/enemy_motion.h"
#include "ram_routines.h"
#include "field/obj_flags.h"
#include "text/text_window.h"

struct Bit01Byte
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

u32 mt19937_next(void);
u32 rand_below(u32 n, u32 r);
void advance_handler_slot(void);
void move_handler_timed_callback(void);
extern const u8 gFrameAttrTable[];

/* Picks one of the enemy's 4 moves at random and sets its speed, palette and pose. Then it steps
 * along its route to the next point (the direction alternates; at the path's end it wraps, bounces
 * or stops, as route->lo2 says) and starts a quarter-tile move to that point. The move's handler
 * goes to out[0]. */
void obj_random_pose(void *ctx, struct Enemy *obj, u32 *out)
{
    u8 *back;
    struct EnemyRoute *route;
    u32 roll;
    u16 pick;
    struct Sprite *sprite;
    u16 palette;
    s16 *backX;
    s16 *backY;
    s16 value;
    s32 height;
    u32 seed;

    back = (u8 *)obj + 0x58;
    route = (struct EnemyRoute *)obj->wanderDist;
    roll = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    pick = roll;
    palette = route->palette[pick];
    obj->unk239 = palette;
    sprite->animSpeed = palette;
    obj->unk23E = route->speed[pick];
    obj->index = pick;
    route->bit3 ^= 1;
    if ((route->bit3 == 0 && route->bit2 == 0)
        || (route->bit2 && (seed = mt19937_next(), rand_below(10000, seed) < 5000)))
    {
        if (++route->next == route->count)
        {
            switch (route->lo2)
            {
            case 0:
                route->next = 0;
                break;
            case 1:
                route->bit3 = 1;
                route->next -= 2;
                break;
            case 2:
                route->next = route->count - 1;
                break;
            }
        }
    }
    else
    {
        if (--route->next < 0)
        {
            switch (route->lo2)
            {
            case 0:
                route->next = route->count - 1;
                break;
            case 1:
                route->bit3 = 0;
                route->next += 2;
                break;
            case 2:
                route->next = 0;
                route->bit2 = 0;
                break;
            }
        }
    }
    route->cur = route->next;
    value = route->x[route->cur];
    backX = (s16 *)(back + 0x160);
    *backX = value;
    value = route->y[route->cur];
    backY = (s16 *)(back + 0x162);
    *backY = value;
    height = (obj->posZ + obj->unk18) / 256;
    *(s16 *)(back + 0x164) = height;
    obj_start_move_quarter(obj, 0, *backX << 8, *backY << 8);
    obj_move_interp(obj);
    out[0] = (u32)move_handler_timed_callback;
}

/*
 * Enemy state step: moves the enemy on (advance_move_step, and the hop landing while unk2B5 bit 3
 * is set). Once the move is over it picks one of its 4 waits (unk128) at random: a wait takes
 * pose unk137 & 7 and counts down in tick_store; no wait goes straight on to handlers[1].
 * handlers[0] is the enemy's next state handler.
 */
void obj_pick_next_state(void *ctx, struct Enemy *obj, u32 *handlers)
{
    u8 done;
    u32 seed;
    u32 pick;
    u32 next;

    done = 0;
    if (advance_move_step(ctx, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
    }
    else
    {
        u8 stopped = 0;
        if (obj->unk1BE == 0)
        {
            stopped = 1;
        }
        done = stopped;
    }
    if (obj->unk2B5 & 8)
    {
        obj_hop_landing_step(obj);
    }
    else
    {
        done = (done | *(u8 *)((u8 *)obj + 0x1BE)) & 0xFF;
    }
    if (done != 0)
    {
        seed = mt19937_next();
        pick = rand_below(4, seed);
        obj->unk1D2 = obj->unk128[pick];
        if (obj->unk1D2 != 0)
        {
            obj_set_state((struct FieldObj *)obj, ((u32)obj->unk137 << 29) >> 29);
            next = (u32)tick_store;
        }
        else
        {
            next = handlers[1];
        }
        handlers[0] = next;
    }
}

/*
 * Enemy state step: lines the enemy up with the active member of ctx's pair
 * (find_active_entry, else ctx byte 0x208 bit 2). Along the axis its frame
 * attribute picks (kinds 0, 2: x; others: y) it starts moving toward that
 * member and sets the next state to obj_move_to_target (unk1D6 bit 1 = moving).
 * Already level with it: unk1D6 bit 0 = lined up, and the state goes on to
 * out[1].
 */
void obj_find_active_state(void *ctx, struct Enemy *obj, u32 *out)
{
    u8 member;
    struct Enemy *target;
    u8 *base58; /* obj + 0x58; base58 + 0x17E is obj->unk1D6 */
    u8 axis;

    base58 = (u8 *)obj + 0x58;
    if (find_active_entry(ctx, &member) == 0)
    {
        member = ((u32)((u8 *)ctx)[0x208] << 29) >> 31;
    }
    target = (struct Enemy *)((u32 *)((u8 *)ctx + 0x28))[member];
    axis = gFrameAttrTable[(((u32)obj->unk216 << 28) >> 30 << 4) + (((u32)obj->unk24 << 29) >> 29) + 8];
    switch (axis)
    {
    case 0:
    case 2:
        if (obj->posX > target->posX)
        {
            obj_start_move_to_target(obj, 1, 0x80000000, 0); /* left */
        }
        else if (obj->posX < target->posX)
        {
            obj_start_move_to_target(obj, 1, 0xFFFFF, 0); /* right */
        }
        else
        {
            ((struct Bit01Byte *)(base58 + 0x17E))->bit1 = 0;
            ((struct Bit01Byte *)(base58 + 0x17E))->bit0 = 1;
            out[0] = out[1];
            return;
        }
        break;
    case 1:
    default:
        if (obj->posY > target->posY)
        {
            obj_start_move_to_target(obj, 1, 0, 0x80000000); /* up */
        }
        else if (obj->posY >= target->posY)
        {
            ((struct Bit01Byte *)(base58 + 0x17E))->bit1 = 0;
            ((struct Bit01Byte *)(base58 + 0x17E))->bit0 = 1;
            out[0] = out[1];
            return;
        }
        else
        {
            obj_start_move_to_target(obj, 1, 0, 0xFFFFF); /* down */
        }
        break;
    }
    obj_step_toward_target_08138FDC(obj);
    out[0] = (u32)obj_move_to_target;
    ((struct Bit01Byte *)(base58 + 0x17E))->bit1 = 1;
    ((struct Bit01Byte *)(base58 + 0x17E))->bit0 = 0;
}

static inline void set_bit6_flag(struct Sprite *spr, u32 v)
{
    ((struct Bit6Byte *)&spr->mirror)->bit6 = v;
}

/* Starts an enemy glide: state 1, sub-slot 0, cell from the sprite's unk21 + 4, and the sprite's bit 6
   is kept. Then one of the 4 waits (unk128) is picked at random. With a wait, handlers[0] is tick_fire
   and the handler to go on to after the wait (unk1AC) is advance_handler_slot; unk1D6 bit 1 is set.
   With no wait, unk1D6 bit 0 is set and unkF8 bit 10 is cleared. */
void obj_begin_glide(void *ctx, struct Enemy *obj, u32 *handlers)
{
    struct Sprite *sprite;
    u32 bit6;
    s32 clearBit0Mask;
    s32 clearBit1Mask;

    clearBit0Mask = -2;
    clearBit1Mask = -3;
    sprite = obj->sprite;
    bit6 = ((u32)sprite->mirror << 25) >> 31;
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    obj_set_cell_coord((struct FieldObj *)obj, sprite->anim + 4, 0);
    set_bit6_flag(sprite, bit6);
    obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
    if (obj->unk1D2 != 0)
    {
        handlers[0] = (u32)tick_fire;
        obj->unk1AC = (void (*)())(u32)advance_handler_slot;
        obj->unk1D6 = (obj->unk1D6 | 2) & clearBit0Mask;
    }
    else
    {
        obj->unk1D6 = (obj->unk1D6 & clearBit1Mask) | 1;
        obj->unkF8 &= 0xFBFF;
    }
}

struct Bits1D6
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

/* obj + 0x138: the area the enemy stays in (unk138-unk13E), at route + 0x38. */
struct EnemyArea
{
    u8 filler0[0x38];
    s16 top;
    s16 bottom;
    s16 left;
    s16 right;
};

/* The sides of the area, in the order obj_random_offset tries them. */
enum Side
{
    SIDE_UP,
    SIDE_DOWN,
    SIDE_LEFT,
    SIDE_RIGHT
};

/* obj + 0x58: the point the enemy moves back to (unk1B8/unk1BA, unk1BC) and the speed pick (unk1D0). */
struct MoveBack
{
    u8 filler0[0x160];
    s16 backX;
    s16 backY;
    u16 unk164;
    u8 filler166[0x178 - 0x166];
    u16 pick;
};

/* The 8-way facing in the low 3 bits of unk24, clockwise from up (screen y grows downwards). */
enum Dir8
{
    DIR8_UP,
    DIR8_UP_RIGHT,
    DIR8_RIGHT,
    DIR8_DOWN_RIGHT,
    DIR8_DOWN,
    DIR8_DOWN_LEFT,
    DIR8_LEFT,
    DIR8_UP_LEFT
};
u32 rand_below(u32 range, u32 rnd);
void move_step_handler(void);

/* Picks a random entry for the enemy and a random wait from its table (unk128). A non-zero wait
 * makes the enemy busy: the next handler is tick_store, and the one after the wait (next[1]) is
 * kept in unk1AC. With no wait, bit 0 of unk1D6 is set, bit 1 cleared and unkF8 bit 10 too. */
void obj_random_target_b(struct Owner *owner, struct Enemy *obj, u32 *next)
{
    s32 moveFlags;

    obj_pick_random_entry(obj);
    obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
    moveFlags = (obj->unk1D6 | 2) & -2;
    obj->unk1D6 = moveFlags;
    if (obj->unk1D2 != 0)
    {
        next[0] = (u32)tick_store;
        obj->unk1AC = (void (*)())next[1];
    }
    else
    {
        s32 bits = -3;
        bits &= moveFlags;
        obj->unk1D6 = bits | 1;
        obj->unkF8 &= 0xFBFF;
    }
}
/* Move handler: steps the object toward its move target and stops it where it lines up with the
   hero it follows (the active one, else the leader) on the axis it walks along (gFrameAttrTable by
   facing: 0/2 = x, 1 = y). The stop is the hero's coordinate when it lies within one step of
   unk34/unk38, else one step short of that. When the move is over (advance_move_step != 1), sets
   unk1D6 bit 0, clears bit 1 and continues with the next handler (out[1]). */
void obj_move_to_target(struct Owner *owner, struct Enemy *obj, u32 *out)
{
    u8 heroSlot;
    struct Enemy *hero;
    s32 pos;
    s32 heroPos;
    s32 step;

    if (advance_move_step(owner, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
        if (find_active_entry((u8 *)owner, &heroSlot) == 0)
            heroSlot = ((u32)owner->flags208 << 29) >> 31;
        hero = *(struct Enemy **)((u8 *)owner + heroSlot * 4 + 0x28);
        switch (gFrameAttrTable[(((u32)obj->unk216 << 28) >> 30 << 4) + (((u32)obj->unk24 << 29) >> 29) + 8])
        {
        case 0:
        case 2:
            /* walking along x: wait until it has reached or passed the hero */
            if (obj->unk2D8 >= 0)
            {
                pos = obj->posX;
                heroPos = hero->posX;
                if (pos < heroPos)
                    return;
                step = obj->unk2D8;
            }
            else
            {
                pos = obj->posX;
                heroPos = hero->posX;
                if (pos >= heroPos)
                    return;
                step = -obj->unk2D8;
            }
            if (obj->unk34 - step < heroPos && obj->unk34 + step > heroPos)
                obj->targetX = heroPos;
            else
                obj->targetX = obj->unk34 - obj->unk2D8;
            obj->posX = obj->targetX;
            obj->targetY = obj->posY;
            break;
        case 1:
        default:
            /* walking along y */
            if (obj->unk2DA >= 0)
            {
                pos = obj->posY;
                heroPos = hero->posY;
                if (pos < heroPos)
                    return;
                step = obj->unk2DA;
            }
            else
            {
                pos = obj->posY;
                heroPos = hero->posY;
                if (pos >= heroPos)
                    return;
                step = -obj->unk2DA;
            }
            if (obj->unk38 - step < heroPos && obj->unk38 + step > heroPos)
                obj->targetY = heroPos;
            else
                obj->targetY = obj->unk38 - obj->unk2DA;
            obj->targetX = obj->posX;
            obj->posY = obj->targetY;
            break;
        }
    }
    else
    {
        ((struct Bits1D6 *)&obj->unk1D6)->bit0 = 1;
        ((struct Bits1D6 *)&obj->unk1D6)->bit1 = 0;
        out[0] = out[1];
    }
}

/* Move handler: heads straight back to where the last move started (unk1C4/unk1C6, kept in
 * unk1B8/unk1BA) at a random one of the four speeds in unk100, with its palette from unk108 on the
 * sprite and in unk239. Plays the move's first frame, marks it moving (unk1D6 bit 1) and continues
 * with move_step_handler. */
void obj_random_pose_short(struct Owner *owner, struct Enemy *obj, u32 *out)
{
    s16 *backX;
    u16 *speed;
    s16 *backY;
    struct Sprite *sprite;
    u32 pick;
    u16 palette;
    u16 startPos;

    speed = obj->wanderDist;
    startPos = obj->unk1C4;
    backX = &obj->vecX;
    *backX = startPos;
    startPos = obj->unk1C6;
    backY = &obj->vecY;
    *backY = startPos;
    pick = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    palette = obj->unk108[(u16)pick];
    obj->unk239 = palette;
    sprite->animSpeed = palette;
    speed += (u16)pick;
    obj->unk23E = *speed;
    obj_start_move_quarter(obj, 0, *backX << 8, *backY << 8);
    obj_move_interp(obj);
    ((struct Bits1D6 *)&obj->unk1D6)->bit0 = 0;
    ((struct Bits1D6 *)&obj->unk1D6)->bit1 = 1;
    out[0] = (u32)move_step_handler;
}

/* Shows and activates `anchor` and puts it on top of `obj`, unless it is hidden (unk20C bit 0) or
   busy (unk33C bits 1-2). Returns whether it did. */
static inline u32 obj_try_link_anchor(struct Enemy *anchor, struct Enemy *obj)
{
    u32 lock;

    if ((anchor->unk20C & 1) != 0)
    {
        return 0;
    }
    lock = anchor->unk33C & 6;
    if (lock != 0)
    {
        return 0;
    }
    obj_set_sprite_link((struct FieldObj *)anchor, 1);
    obj_set_active((struct FieldObj *)anchor, 1);
    obj_set_or_add_pos((struct FieldObj *)anchor, obj->posX, obj->posY + 0x100, obj->posZ + obj->unk18 + 0x1000, 1, lock);
    return 1;
}

/*
 * State: once the sprite signals its event (flags12 bit 3), apply state A, continue with
 * start_linked_state and bring out the first free of the two objects in the owner's slots after
 * this one's (owner->anchors[unk54], then [unk54 + 1]): it is shown, activated and placed on top
 * of this object (1 px lower on the screen, 16 px above its height). Then waits 120 frames
 * (unk1D2).
 */
void obj_link_sprites(struct Owner *owner, struct Enemy *obj)
{
    u8 *fields58; /* obj + 0x58, kept from the start: the timer store goes through it */

    fields58 = (u8 *)obj + 0x58;
    if ((obj->sprite->flags.byte & 8) != 0)
    {
        obj_apply_state_a((struct FieldObj *)obj);
        obj->unk198 = start_linked_state;
        if (!obj_try_link_anchor(*(struct Enemy **)((u8 *)owner + (obj->unk54 * 4) + 0x2C), obj))
        {
            obj_try_link_anchor(*(struct Enemy **)((u8 *)owner + (obj->unk54 * 4) + 0x30), obj);
        }
        *(u16 *)(fields58 + 0x17A) = 120; /* obj->unk1D2 */
    }
}

/* Picks a random move for obj: a length from unk130, a speed and palette from unk100/unk108, and the
 * point it moves back to (unk1B8/unk1BA). side 0-3 is that side of the area; a larger value picks one
 * of the sides that still has room for the move. */
void obj_random_offset(struct Enemy *obj, u16 side)
{
    struct MoveBack *moveBack;
    struct EnemyRoute *route;
    s32 x;
    s32 y;
    u16 moveLen;
    s16 margin;
    u32 openSides[4];
    u32 pick;
    struct Sprite *sprite;
    u16 palette;
    u16 zero;

    moveBack = (struct MoveBack *)((u8 *)obj + 0x58);
    route = (struct EnemyRoute *)obj->wanderDist;
    x = obj->posX / 0x100;
    y = obj->posY / 0x100;
    moveLen = obj->unk130[rand_below(2, mt19937_next())];
    if (side > SIDE_RIGHT)
    {
        margin = (obj->unk136 & 1) * (s16)moveLen;
        side = 0;
        if (y - margin > ((struct EnemyArea *)route)->top)
            openSides[side++] = SIDE_UP;
        if (y + margin < ((struct EnemyArea *)route)->bottom)
            openSides[side++] = SIDE_DOWN;
        if (x - margin > ((struct EnemyArea *)route)->left)
            openSides[side++] = SIDE_LEFT;
        if (x + margin < ((struct EnemyArea *)route)->right)
            openSides[side++] = SIDE_RIGHT;
        if (side == 0)
            return;
        side = openSides[rand_below(side, mt19937_next())];
    }
    /* Only the move's own axis is kept: x for up/down moves is 0, y for left/right is 0. */
    x *= side >> 1;
    if (side >> 1)
        y = 0;
    switch (side)
    {
    case SIDE_UP:
        if (y - (s16)moveLen < ((struct EnemyArea *)route)->top)
            y = ((struct EnemyArea *)route)->top - y;
        else
            y = -(s16)moveLen;
        break;
    case SIDE_DOWN:
        if (y + (s16)moveLen > ((struct EnemyArea *)route)->bottom)
            y = ((struct EnemyArea *)route)->bottom - y;
        else
            y = (s16)moveLen;
        break;
    case SIDE_LEFT:
        if (x - (s16)moveLen < ((struct EnemyArea *)route)->left)
            x = ((struct EnemyArea *)route)->left - x;
        else
            x = -(s16)moveLen;
        break;
    case SIDE_RIGHT:
        if (x + (s16)moveLen > ((struct EnemyArea *)route)->right)
            x = ((struct EnemyArea *)route)->right - x;
        else
            x = (s16)moveLen;
        break;
    }
    pick = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    side = pick;
    palette = route->palette[side];
    obj->unk239 = palette;
    zero = 0;
    sprite->animSpeed = palette;
    obj->unk23E = route->speed[side];
    moveBack->pick = side;
    moveBack->backX = x;
    moveBack->backY = y;
    moveBack->unk164 = zero;
}

/* Picks one of the enemy's four moves at random (speed, palette, start point), then steps the route
   one point along its path: forward or back, and the path's end follows lo2. */
void obj_random_offset_step(struct Enemy *obj)
{
    struct EnemyRoute *route;
    u32 roll;
    u16 pick;
    struct Sprite *sprite;
    u16 palette;
    u32 seed;

    route = (struct EnemyRoute *)obj->wanderDist;
    roll = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    pick = roll;
    palette = route->palette[pick];
    obj->unk239 = palette;
    sprite->animSpeed = palette;
    obj->unk23E = route->speed[pick];
    obj->index = pick;
    route->next = route->cur;
    obj->vecX = route->x[route->cur];
    obj->vecY = route->y[route->cur];
    obj->unk1BC = (obj->posZ + obj->unk18) / 256;
    ((struct Bits1D6 *)&obj->unk1D6)->bit0 = 0;
    if ((route->bit3 == 0 && route->bit2 == 0)
        || (route->bit2 && (seed = mt19937_next(), rand_below(10000, seed) < 5000)))
    {
        if (++route->cur == route->count)
        {
            switch (route->lo2)
            {
            case 0:
                route->cur = 0;
                break;
            case 1:
                route->bit3 = 1;
                route->cur -= 2;
                break;
            case 2:
                route->cur = route->count - 1;
                ((struct Bits1D6 *)&obj->unk1D6)->bit0 = 1;
                break;
            }
        }
    }
    else
    {
        if (--route->cur < 0)
        {
            switch (route->lo2)
            {
            case 0:
                route->cur = route->count - 1;
                break;
            case 1:
                route->bit3 = 0;
                route->cur += 2;
                break;
            case 2:
                route->cur = 0;
                route->bit2 = 0;
                break;
            }
        }
    }
}

/*
 * Picks a random move: a length from unk130, a speed (and its palette) from unk100/unk108, and a new
 * facing at right angles to the current one (up or down when facing sideways, else left or right).
 * The move target is the current position moved to the area's edge in the new facing.
 */
void obj_random_facing_target(struct Enemy *obj)
{
    u8 turns[2];
    u16 *speeds;
    u16 pick;
    u32 rnd;
    u32 facing;
    struct Sprite *sprite;
    u16 palette;

    speeds = obj->wanderDist;
    obj->moveFrames = (s32)obj->unk130[rand_below(2, mt19937_next())] << 8;
    rnd = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    pick = rnd;
    palette = obj->unk108[pick];
    sprite->animSpeed = palette;
    obj->unk239 = palette;
    obj->unk23E = *(u16 *)((u8 *)speeds + (pick << 1));
    obj->index = pick;

    facing = ((u32)obj->unk24 << 29) >> 29;
    if ((facing & 2) != 0)
    {
        turns[0] = DIR8_UP;
        turns[1] = DIR8_DOWN;
    }
    else
    {
        turns[0] = DIR8_RIGHT;
        turns[1] = DIR8_LEFT;
    }
    obj_set_stage((struct FieldObj *)obj, turns[rand_below(2, mt19937_next())]);
    obj->targetX = obj->posX;
    obj->targetY = obj->posY;

    /* the edges unk138-unk13E, read through the speed table's pointer */
    switch (((u32)obj->unk24 << 29) >> 29)
    {
    case DIR8_UP:
        obj->targetY = (s32)*(s16 *)((u8 *)speeds + 0x38) << 8;
        break;
    case DIR8_RIGHT:
        obj->targetX = (s32)*(s16 *)((u8 *)speeds + 0x3E) << 8;
        break;
    case DIR8_DOWN:
        obj->targetY = (s32)*(s16 *)((u8 *)speeds + 0x3A) << 8;
        break;
    case DIR8_LEFT:
        obj->targetX = (s32)*(s16 *)((u8 *)speeds + 0x3C) << 8;
        break;
    }
}

/* Picks a random move for obj that keeps it inside the area around center: a length from unk130, a
   direction among the sides that still have room, and a speed and palette from unk100/unk108. */
void obj_pick_move_vector(struct Enemy *obj, struct Enemy *center)
{
    struct Fields58
    {
        u8 filler0[0x160];
        s16 unk160;
        s16 unk162;
        s16 unk164;
        u8 filler166[0x178 - 0x166];
        u16 unk178;
    } *fields58;
    struct EnemyRoute *route;
    s32 x;
    s32 y;
    s32 seed;
    u16 top;
    u16 bottom;
    u16 left;
    u16 right;
    u16 len;
    s32 margin;
    u16 dir;
    u32 dirs[4];
    u32 r;
    struct Sprite *sprite;
    u16 palette;
    u16 zero;

    fields58 = (struct Fields58 *)((u8 *)obj + 0x58);
    route = (struct EnemyRoute *)obj->wanderDist;
    x = obj->posX / 0x100;
    y = obj->posY / 0x100;
    top = center->posY / 0x100 - ((struct EnemyArea *)route)->top;
    bottom = ((struct EnemyArea *)route)->bottom + center->posY / 0x100;
    left = center->posX / 0x100 - ((struct EnemyArea *)route)->left;
    right = ((struct EnemyArea *)route)->right + center->posX / 0x100;
    seed = mt19937_next();
    len = obj->unk130[rand_below(2, seed)];
    margin = (*((u8 *)obj + 0x136) & 1) * (s16)len;
    dir = 0;
    if (y - (s16)margin > (s16)top)
        dirs[dir++] = 0;
    if (y + (s16)margin < (s16)bottom)
        dirs[dir++] = 1;
    if (x - (s16)margin > (s16)left)
        dirs[dir++] = 2;
    if (x + (s16)margin < (s16)right)
        dirs[dir++] = 3;
    if (dir == 0)
        return;
    dir = dirs[rand_below(dir, mt19937_next())];
    x *= dir >> 1;
    if (dir >> 1)
        y = 0;
    switch (dir)
    {
    case 0:
        if (y - (s16)len < (s16)top)
            y = (s16)top - y;
        else
            y = -(s16)len;
        break;
    case 1:
        if (y + (s16)len > (s16)bottom)
            y = (s16)bottom - y;
        else
            y = (s16)len;
        break;
    case 2:
        if (x - (s16)len < (s16)left)
            x = (s16)left - x;
        else
            x = -(s16)len;
        break;
    case 3:
        if (x + (s16)len > (s16)right)
            x = (s16)right - x;
        else
            x = (s16)len;
        break;
    }
    r = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    dir = r;
    palette = route->palette[dir];
    obj->unk239 = palette;
    zero = 0;
    sprite->animSpeed = palette;
    obj->unk23E = route->speed[dir];
    fields58->unk178 = dir;
    fields58->unk160 = x;
    fields58->unk162 = y;
    fields58->unk164 = zero;
}

/* Puts obj's move-back point on a random spot of a circle around center. The angle is
   picked with the eight sector weights, the radius from the four radii, and the move
   speed, sprite palette and speed pick from one random entry of the enemy's table. */
void obj_random_orbit_offset(struct Enemy *obj, struct Enemy *center)
{
    struct MoveBack *moveBack;
    u16 *moveSpeeds;
    s16 *sectorWeights;
    s16 *w;
    s16 sector;
    s32 total;
    s32 cur;
    s32 radiusX;
    s32 radiusY;
    s32 speed;
    s16 pick;
    struct Sprite *sprite;
    u16 palette;
    u16 *palettes;
    s16 *radii;

    moveBack = (struct MoveBack *)((u8 *)obj + 0x58);
    moveSpeeds = obj->wanderDist;
    sectorWeights = (s16 *)((u8 *)obj + 0x146);
    w = sectorWeights;
    sector = 8;
    total = 0;
    do
    {
        total += *w++;
    } while (--sector > 0);
    sector = 0;
    total = rand_below(total, mt19937_next());
    cur = *sectorWeights;
    radii = (s16 *)((u8 *)moveSpeeds + 0x3E);
    palettes = moveSpeeds + 4;
    while (total > cur)
    {
        total -= cur;
        sectorWeights++;
        sector++;
        cur = *sectorWeights;
    }
    total = (u8)(sector * 32 - 0x40 + center->unk2 + rand_below(0x20, mt19937_next()) - 0x10);
    radiusX = *(s16 *)((u8 *)radii + (rand_below(4, mt19937_next()) << 1)) << 4;
    radiusY = radiusX;
    moveBack->backX = center->posX / 0x100 + (gCosineTable[total & 0xFF] * radiusX) / 0x4000;
    moveBack->backY = center->posY / 0x100 + (gSineTable[total & 0xFF] * radiusY) / 0x4000;
    moveBack->unk164 = obj->posZ / 0x100;
    pick = moveBack->pick = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    palette = *(u16 *)((u8 *)palettes + (pick << 1));
    obj->unk239 = palette;
    sprite->animSpeed = palette;
    speed = *(s16 *)((u8 *)moveSpeeds + (pick << 1));
    obj->unk23E = speed << 4;
}

/* Starts a straight move at unk23E speed towards (targetX, targetY), relative to the current position
 * when mode is 1: records the start and target, sets the per-axis velocity (+-speed or 0), the heading
 * (0xFF when not moving), the move's length, and the moving flag 0x800 in unkF8. */
void obj_start_move_to_target(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 *base;
    u8 **routines;
    u16 *flagp;
    u16 flagValue;
    s32 vx;
    s32 vy;
    s32 dx;
    s32 dy;

    base = (u8 *)obj + 0x58;
    obj->unk1C4 = obj->posX / 0x100;
    obj->unk1C6 = obj->posY / 0x100;
    obj->unk1C8 = (obj->posZ + obj->unk18) / 0x100;

    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->startX = obj->posX;
    obj->startY = obj->posY;
    obj->targetX = targetX;
    obj->targetY = targetY;

    if (targetX > obj->posX)
    {
        vx = obj->unk23E;
    }
    else if (targetX < obj->posX)
    {
        vx = -obj->unk23E;
    }
    else
    {
        vx = 0;
    }
    obj->vx = vx;
    obj->unk2D8 = vx;

    if (targetY > obj->posY)
    {
        vy = obj->unk23E;
    }
    else if (targetY < obj->posY)
    {
        vy = -obj->unk23E;
    }
    else
    {
        vy = 0;
    }
    obj->vy = vy;
    obj->unk2DA = vy;
    obj->steps = 0;

    {
        u16 stepX;
        u16 stepY;

        stepX = *(u16 *)&obj->unk2D8;
        stepY = *(u16 *)&obj->unk2DA;
        if ((stepX | stepY) != 0)
        {
            obj->unk2 = (u32)((u16)angle_of_vector16(obj->unk2D8, obj->unk2DA) + 0x10) >> 8;
        }
        else
        {
            obj->unk2 = 0xFF;
        }
    }

    /* moveFrames = iwram_sqrt(dx * dx + dy * dy); unkF8 |= 0x800 */
    routines = &gMathRoutines;
    *(s32 *)(base + 0x174) = ((s32 (*)(s32))*routines)((obj->targetX - obj->startX) * (obj->targetX - obj->startX) + (obj->targetY - obj->startY) * (obj->targetY - obj->startY));
    flagp = (u16 *)(base + 0xA0);
    flagValue = *flagp | 0x800;
    *flagp = flagValue;
}

// Starts a straight move of obj to (targetX, targetY), an offset from its position when mode
// is 1, that obj_move_interp then plays out: stores the start and target, the distance in
// quarters (kept small for the interpolation's multiply), the move's length, its duration at
// obj's speed, turns obj along the move (0xFF when it doesn't move) and sets the moving flag.
void obj_start_move_quarter(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY)
{
    u8 *base58;
    u8 **routines;
    u16 *moveFlags;
    u16 flagValue;
    s16 *velX;
    s16 *velY;
    s32 len;
    s32 quarterX;
    s32 quarterY;
    u16 rawVelX;
    u16 rawVelY;

    base58 = (u8 *)obj + 0x58;
    obj->unk1C4 = obj->posX / 0x100;
    obj->unk1C6 = obj->posY / 0x100;
    obj->unk1C8 = (obj->posZ + obj->unk18) / 0x100;
    if (mode == 1)
    {
        targetX += obj->posX;
        targetY += obj->posY;
    }
    obj->startX = obj->posX;
    obj->startY = obj->posY;
    obj->targetX = targetX;
    obj->targetY = targetY;

    quarterX = (targetX - obj->posX) / 4;
    velX = (s16 *)&obj->vx;
    *velX = quarterX;
    obj->unk2D8 = quarterX;
    quarterY = (targetY - obj->posY) / 4;
    velY = (s16 *)&obj->vy;
    *velY = quarterY;
    obj->unk2DA = quarterY;

    // length = sqrt(x * x + y * y); duration = length / speed, both scaled back up by 4
    routines = &gMathRoutines;
    len = ((s32 (*)(s32))*routines)(*velX * *velX + *velY * *velY);
    obj->unk2E0 = ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(len, (s16)obj->unk23E) << 2;
    obj->moveFrames = len << 2;
    obj->steps = 0;
    rawVelX = *(u16 *)velX;
    rawVelY = *(u16 *)velY;
    if ((rawVelX | rawVelY) != 0)
    {
        obj->unk2 = (u32)((u16)angle_of_vector16(*velX, *velY) + 0x10) >> 8;
    }
    else
    {
        obj->unk2 = 0xFF;
    }
    moveFlags = (u16 *)(base58 + 0xA0); // &obj->unkF8
    flagValue = *moveFlags | 0x800;
    *moveFlags = flagValue;
}
