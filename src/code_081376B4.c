#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/task_obj.h"
#include "struct/mat4.h"
#include "struct/vec3.h"
#include "struct/fade.h"
#include "struct/bit6_byte.h"
#include "struct/sprite.h"
#include "struct/t3d_node.h"
#include "struct/t3d_l.h"
#include "struct/t3d_c.h"
#include "struct/t3d_f.h"
#include "struct/t3d_model.h"
#include "enemy/enemy_state.h"
#include "field/obj_state.h"
#include "math/matrix.h"
#include "menu/fade_prompt.h"
#include "scene/zone_hits.h"
#include "enemy/enemy_motion.h"
#include "system/agb_main.h"

struct Enemy
{
    u8 filler0[0x2];
    u8 heading;
    u8 filler3[0xC - 0x3];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 filler25[0x34 - 0x25];
    s32 unk34;
    s32 unk38;
    u8 filler3C[0x54 - 0x3C];
    u8 unk54;
    u8 filler55[0xF8 - 0x55];
    u16 unkF8;
    u8 fillerFA[0x100 - 0xFA];
    u16 unk100[4];
    u16 unk108[4];
    u16 unk110[4];
    u16 unk118[4];
    u16 unk120[4];
    u16 unk128[4];      /* the waits (frames) to pick from at random after a move; 0: no wait */
    u8 unk130;
    u8 unk131;
    u8 filler132[0x134 - 0x132];
    u8 filler134[0x137 - 0x134];
    u8 unk137;
    s16 unk138;
    s16 unk13A;
    s16 unk13C;
    s16 unk13E;
    u8 filler140[0x198 - 0x140];
    void *unk198;
    u8 filler19C[0x1AC - 0x19C];
    u32 unk1AC;         /* the handler to go on to once the wait (unk1D2) is over */
    u8 filler1B0[0x1B8 - 0x1B0];
    s16 unk1B8;
    s16 unk1BA;
    u16 unk1BC;
    s16 unk1BE;
    s32 unk1C0;
    u16 unk1C4;
    u16 unk1C6;
    u16 unk1C8;
    u8 filler1CA[0x1CC - 0x1CA];
    s32 unk1CC;
    u16 unk1D0;
    u16 unk1D2;         /* wait timer: tick_store counts it down, then goes on to unk1AC */
    u8 filler1D4[0x1D6 - 0x1D4];
    u8 unk1D6;
    u8 filler1D7[0x20C - 0x1D7];
    u8 unk20C;
    u8 unk20D;
    u8 filler20E[0x216 - 0x20E];
    u8 unk216;
    u8 filler217[0x239 - 0x217];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    u16 unk23E;
    u8 filler240[0x242 - 0x240];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x248 - 0x246];
    s32 unk248;
    s32 unk24C;
    s32 unk250;
    s32 unk254;
    s32 unk258;
    s32 unk25C;
    u8 filler260[0x294 - 0x260];
    struct Sprite *sprite;
    u8 filler298[0x2B5 - 0x298];
    u8 unk2B5;
    u8 unk2B6;
    u8 filler2B7[0x2BC - 0x2B7];
    s32 unk2BC;
    s32 unk2C0;
    u8 filler2C4[0x2CC - 0x2C4];
    s32 unk2CC;
    s32 unk2D0;
    u8 filler2D4[0x2D8 - 0x2D4];
    s16 unk2D8;
    s16 unk2DA;
    u8 filler2DC[0x2DE - 0x2DC];
    u16 unk2DE;
    u16 unk2E0;
    u8 filler2E2[0x33C - 0x2E2];
    u8 unk33C;
};

struct Bit01Byte
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

extern u16 gUnk_02000050[];
extern u16 gUnk_02000054;
extern u16 gSys[];
extern const u8 gAppearCallback10Class[];
extern const u8 gAppearCallback40Class[];
extern const u8 gFadeClass[];
extern const u8 gTaskRemoveClass[];
extern const u8 gHeapTagHdrw[];
extern const u8 gHeapTagHasd[];
extern const u8 gHeapTagT3dc[];
extern const u8 gHeapTagT3dl[];
extern const u8 gHeapTagT3df[];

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
    route = (struct EnemyRoute *)obj->unk100;
    roll = rand_below(4, mt19937_next());
    sprite = obj->sprite;
    pick = roll;
    palette = route->palette[pick];
    obj->unk239 = palette;
    sprite->unk20 = palette;
    obj->unk23E = route->speed[pick];
    obj->unk1D0 = pick;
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
    ((struct Bit6Byte *)&spr->unk11)->bit6 = v;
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
    bit6 = ((u32)sprite->unk11 << 25) >> 31;
    obj_set_state((struct FieldObj *)obj, 1);
    obj_sync_sub_slot((struct FieldObj *)obj, 0);
    obj_set_cell_coord((struct FieldObj *)obj, sprite->unk21 + 4, 0);
    set_bit6_flag(sprite, bit6);
    obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
    if (obj->unk1D2 != 0)
    {
        handlers[0] = (u32)tick_fire;
        obj->unk1AC = (u32)advance_handler_slot;
        obj->unk1D6 = (obj->unk1D6 | 2) & clearBit0Mask;
    }
    else
    {
        obj->unk1D6 = (obj->unk1D6 & clearBit1Mask) | 1;
        obj->unkF8 &= 0xFBFF;
    }
}
