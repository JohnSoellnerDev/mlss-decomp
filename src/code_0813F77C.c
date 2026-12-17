#include "global.h"
#include "ram_routines.h"
#include "struct/owner.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/bit5.h"
#include "struct/bit3.h"
#include "struct/bit6.h"
#include "struct/bit2.h"
#include "struct/bit4.h"
#include "struct/sprite.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_flags.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_state.h"
#include "enemy/enemy_motion.h"
#include "text/text_window.h"

struct Enemy;

struct DirBits
{
    u8 dir : 3;
    u8 rest : 5;
};

typedef void (*EnemyFn)(void);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

struct Enemy
{
    u8 filler0[0x2 - 0x0];
    u8 heading; // 256-step direction it moves in (0xFF: none)
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 posZ;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 unk25;
    u8 filler26[0x34 - 0x26];
    s32 prevX;
    s32 prevY;
    u8 filler3C[0x54 - 0x3C];
    u8 unk54; // its own index in Owner.party
    u8 filler55[0xF8 - 0x55];
    u16 unkF8;
    u8 fillerFA[0x100 - 0xFA];
    u16 wanderDist[4];
    u16 unk108[4];
    u16 unk110[4];
    u16 unk118[4];
    u8 filler120[0x128 - 0x120];
    u16 unk128[4]; /* wait times, one picked at random */
    u16 wanderSteps[2];
    u16 linkIndex;
    u8 filler136[0x138 - 0x136];
    s16 hitBottom;
    s16 hitTop;
    s16 hitLeft;
    s16 hitRight;
    u8 unk140;
    u8 unk141;
    u8 filler142[0x198 - 0x142];
    EnemyFn unk198;
    EnemyFn unk19C;
    EnemyFn unk1A0[2];
    u8 filler1A8[0x1AC - 0x1A8];
    EnemyFn unk1AC;
    struct Record *rec;
    s16 *box;
    s16 vecX;
    s16 vecY;
    u8 filler1BC[0x1BE - 0x1BC];
    s16 hopValue;
    u32 hopDist;
    u8 filler1C4[0x1D0 - 0x1C4];
    u16 index;
    u16 unk1D2;
    u16 unk1D4; /* countdown in frames: a wait, a hold or a seek (Behavior.holdTimer) */
    u8 unk1D6;
    u8 filler1D7;
    u16 unk1D8;
    u8 filler1DA[0x1DC - 0x1DA];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x20C - 0x1EC];
    u8 unk20C; // bit 0: active (obj_set_active)
    u8 unk20D;
    u8 unk20E;
    u8 unk20F; // bit 1: sprite linked (obj_set_sprite_link)
    u8 unk210;
    u8 filler211[0x213 - 0x211];
    u8 unk213;
    u8 unk214;
    u8 filler215;
    u8 unk216;
    u8 filler217[0x239 - 0x217];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    u16 unk23E;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    s32 accel;
    u32 hopZ0;
    u8 filler250[0x254 - 0x250];
    u32 hopSpeed0;
    s32 jumpVz;
    s32 jumpFrames;
    u8 filler260[0x272 - 0x260];
    u16 width; /* 8.8 fixed point */
    u16 unk274;
    u16 height; /* 8.8 fixed point */
    u16 width_2;
    u8 filler27A[0x27C - 0x27A];
    u16 height_2;
    u8 filler27E[0x290 - 0x27E];
    u8 *map;
    struct Sprite *sprite;
    u8 filler298[0x2B5 - 0x298];
    u8 unk2B5;
    u8 unk2B6;
    u8 filler2B7[0x2BC - 0x2B7];
    s32 orbitCenX;
    s32 orbitCenY;
    u8 filler2C4[0x2C8 - 0x2C4];
    s32 orbitCenZ;
    s32 orbitRadX;
    s32 orbitRadY;
    u32 tgtZ;
    u16 unk2D8;
    u16 unk2DA;
    u16 zspeed;
    u16 unk2DE;
    u8 filler2E0[0x2EC - 0x2E0];
    s32 unk2EC; /* hover: z the bob centres on (24.8), drifts towards posZ + Record.unk24 * 16 px */
    u8 filler2F0[0x2F4 - 0x2F0];
    u32 unk2F4; /* phase angle (0-0xFF) of the orbit / bobbing (gSineTable index) */
    s16 unk2F8; /* phase step: how far unk2F4 turns per frame */
    u8 filler2FA[0x338 - 0x2FA];
    u8 *methods; // +0x68: s16 this offset, +0x6C: u32 (*)(void *) tile test
    u8 filler33C;
    u8 unk33D;
    u8 unk33E;
    u8 filler33F[0x344 - 0x33F];
    struct Enemy *body;
};

/* Enemy's timers seen from ent + 0x58, as some of the original's functions address them. */
struct Enemy58
{
    u8 filler0[0x158];
    u8 *moveTable;  /* Enemy+0xB0: u16 speeds, one per index, at +0x3C */
    u8 filler15C[0x178 - 0x15C];
    u16 index;  /* Enemy.index */
    u16 timerB; /* Enemy.timerB */
    u16 timer;  /* Enemy.timer */
    u8 filler17E[0x18C - 0x17E];
    s32 hopStartZ;  /* Enemy+0xE4 */
    s32 hopStartDz; /* Enemy+0xE8 */
};

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 value);
void enemy_run_move(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
void enemy_run_until_contact(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
void start_move_to(struct Enemy *ent, s32 x, s32 y, u32 speed, ByteArg zero);
void start_move_to_3d(struct Enemy *obj, s32 x, s32 y, s32 z, u16 speed, ByteArg flag);
extern const u8 gFrameAttrTable[];

u8 find_active_entry(struct Owner *owner, u8 *idx);

/* The party member an enemy goes for: the active one, or the one flags208 bit 1 selects. */
static inline struct Enemy *enemy_target_partner(struct Owner *owner)
{
    u8 found;

    if (find_active_entry(owner, &found) != 0)
        return *(struct Enemy **)((u8 *)owner + found * 4 + 0x28);
    return *(struct Enemy **)((u8 *)owner + (((u32)owner->flags208 << 30) >> 31) * 4 + 0x28);
}
u8 point_in_box(s16 *bounds, struct Enemy *obj, s32 zMaxIn, s32 zMinIn);
void enemy_kick_after_probe(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, ByteArg adjust, ByteArg flag);
u8 boxes_overlap_oriented(s16 *box, struct Enemy *a, struct Enemy *b, s32 zAbove, s32 zBelow);


void enemy_hop_fall_to_tile(u32 r0, struct Enemy *ent, EnemyFn *out);
void enemy_hop_land_next(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
/* Starts a hop from ent toward the partner it goes for: it aims 16 frames ahead of the partner's
   velocity, lands at the partner's height and turns ent to face the target. If ent is already level
   with or past the partner (by height, or by the side it faces), it falls to the tile instead. */
void enemy_hop_land_on_partner(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    struct Enemy58 *hop = (struct Enemy58 *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->rec;
    struct Enemy *partner;
    s32 (*div)(s32, s32);
    u16 speed;
    u8 flag;

    flag = 0;
    partner = enemy_target_partner(owner);
    hop->hopStartZ = ent->posZ;
    hop->hopStartDz = ent->dz;
    if (ent->posZ + ent->dz <= partner->posZ + partner->dz)
    {
        *out = (EnemyFn)enemy_hop_fall_to_tile;
        return;
    }
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    switch (div(((u32)ent->unk24 << 29) >> 29, 2))
    {
    case 0:
        if (ent->y <= partner->y)
        {
            *out = (EnemyFn)enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 1:
        if (ent->x >= partner->x)
        {
            *out = (EnemyFn)enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 2:
        if (ent->y >= partner->y)
        {
            *out = (EnemyFn)enemy_hop_fall_to_tile;
            return;
        }
        break;
    case 3:
        if (ent->x <= partner->x)
        {
            *out = (EnemyFn)enemy_hop_fall_to_tile;
            return;
        }
        break;
    }
    speed = *(u16 *)(hop->index * 2 + hop->moveTable + 0x3C);
    {
        s32 tx = partner->x + partner->vx * 16;
        s32 ty = partner->y + partner->vy * 16;
        s32 dx;
        s32 dy;
        s32 adx;
        s32 ady;

        start_move_to(ent, tx, ty, speed, flag);
        ent->vx /= 2;
        ent->vy /= 2;
        start_z_move((struct Obj *)ent, partner->posZ + partner->dz, speed, 0, hop->hopStartZ + hop->hopStartDz);
        dx = tx - ent->x;
        adx = dx < 0 ? -dx : dx;
        dy = ty - ent->y;
        ady = dy < 0 ? -dy : dy;
        if (adx > ady)
        {
            if (dx >= 0)
                ((struct DirBits *)&ent->unk24)->dir = 2;
            else
                ((struct DirBits *)&ent->unk24)->dir = 6;
        }
        else
        {
            if (dy >= 0)
                ((struct DirBits *)&ent->unk24)->dir = 4;
            else
                ((struct DirBits *)&ent->unk24)->dir = 0;
        }
    }
    obj_set_cell_coord((struct FieldObj *)ent, ((u32)ent->unk24 << 29) >> 30, 0);
    ent->sprite->animSpeed = rec[hop->index + 0x38];
    *out = (EnemyFn)enemy_hop_land_next;
}

void enemy_hop_prepare_fall(u32 owner, struct Enemy *ent, EnemyFn *out);
void enemy_hop_land_next(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    s32 h0;
    s32 h1;
    s32 h2;
    u8 *tile;
    u32 dir;

    if (z_approach((struct Obj *)ent) == 0)
    {
        ent->unk2F4 = 0;
        ent->unk2EC = ent->posZ + ent->dz;
        *out = (EnemyFn)enemy_hop_fall_to_tile;
        return;
    }
    ent->x += ent->vx;
    ent->y += ent->vy;
    dir = ((u32)ent->unk24 << 29) >> 29;
    switch (dir)
    {
    case 0:
    {
        struct VtSlot *entry = (struct VtSlot *)(ent->methods + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 1) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);

            y--;
            tile = obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->unk124 == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->y > 0x274FF)
                    return;
                if (ent->x <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->unk124 == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->x <= 0x8000)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->posZ + ent->dz <= 0x2000)
                break;
            if (ent->y > 0x26BFF && ent->posZ + ent->dz <= 0x2000)
                break;
            if (ent->x > 0x19BFF && ent->posZ + ent->dz <= 0x3000)
                break;
        }
        else if (owner->unk124 == 0x157 || owner->unk124 == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->dz <= 0x800)
                break;
            if (owner->unk124 == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->dz <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->unk124 == 0x165 || owner->unk124 == 0x170 || owner->unk124 == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->dz <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->unk124 == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    case 2:
    {
        struct VtSlot *entry = (struct VtSlot *)(ent->methods + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 2) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y;

            x++;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);
            tile = obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->unk124 == 0x7A && ent->x > 0x2C3FF)
            return;
        if (owner->unk124 == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->y > 0x274FF)
                    return;
                if (ent->x <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->unk124 == 0x83)
        {
            if (ent->x > 0x19BFF && ent->posZ + ent->dz <= 0x3000)
                break;
        }
        else if (owner->unk124 == 0x157 || owner->unk124 == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->dz <= 0x800)
                break;
            if (owner->unk124 == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->dz <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->unk124 == 0x165 || owner->unk124 == 0x170 || owner->unk124 == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->dz <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->unk124 == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    case 4:
    {
        struct VtSlot *entry = (struct VtSlot *)(ent->methods + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 4) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);

            y++;
            tile = obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->unk124 == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->y > 0x274FF)
                    return;
                if (ent->x <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->unk124 == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (ent->y > 0x26BFF && ent->posZ + ent->dz <= 0x2000)
                break;
            if (ent->x > 0x19BFF && ent->posZ + ent->dz <= 0x3000)
                break;
        }
        else if (owner->unk124 == 0x157 || owner->unk124 == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->dz <= 0x800)
                break;
            if (owner->unk124 == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->dz <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->unk124 == 0x165 || owner->unk124 == 0x170 || owner->unk124 == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->dz <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->unk124 == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y;

            x--;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);
            y++;
            obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y;

            x++;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);
            y++;
            obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            return;
        break;
    }
    case 6:
    {
        struct VtSlot *entry = (struct VtSlot *)(ent->methods + 0x68);

        if ((((u32 (*)())entry->fn)((u8 *)ent + entry->offset) & 8) == 0)
            return;
        {
            s32 x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->x, 0x1000);
            s32 y;

            x--;
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->y, 0x1000);
            tile = obj_probe_tile_heights((struct LedgeObj *)ent, x, y, &h0, &h1, &h2);
        }
        if (owner->unk124 == 0x81)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
            {
                if (ent->y > 0x274FF)
                    return;
                if (ent->x <= 0xA00)
                    return;
            }
            if (*tile & 0x80)
                break;
        }
        if (owner->unk124 == 0x83)
        {
            if ((u8)enemy_edge_limit_check((u32)owner, ent, h0, h1, h2) == 0)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->x <= 0x5000)
                    break;
                if (ent->y > 0x26BFF && ent->posZ + ent->dz <= 0x2000)
                    break;
                if (ent->x > 0x19BFF && ent->posZ + ent->dz <= 0x3000)
                    break;
            }
        }
        else if (owner->unk124 == 0x157 || owner->unk124 == 0x16D)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF && ent->dz <= 0x800)
                break;
            if (owner->unk124 == 0x16D && h0 >= 0 && h1 == -1 && h2 == -1)
            {
                if (ent->dz <= 0xC00)
                    break;
                return;
            }
        }
        else if (owner->unk124 == 0x165 || owner->unk124 == 0x170 || owner->unk124 == 0x171)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
            {
                if (ent->dz <= 0x3000)
                    break;
            }
            else if (h0 == 0x4000 && h1 == 0x4000 && h2 == 0x7FFFFFFF)
                break;
        }
        else if (owner->unk124 == 0x16B)
        {
            if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == -1)
                return;
            if (h0 == 0xE000 && h1 == 0xE000 && h2 == 0x7FFFFFFF)
                break;
        }
        if (!(((h0 != 0 && h1 != 0) || (h0 == 0 && h1 == 0)) && h2 == 0x7FFFFFFF))
            break;
        return;
    }
    default:
        return;
    }
    out[0] = (EnemyFn)enemy_hop_prepare_fall;
    out[1] = (EnemyFn)enemy_hop_fall_to_tile;
}

// Starts the enemy's fall after a hop: movement mode 1 with its falling cell (the movement cell
// + 4), the falling flag (0x33E bit 3), the record's sprite value for its index (rec + 0x44), a
// fall time picked at random from the record's 4 (rec + 0x48), the record's starting fall speed
// (rec + 0x4C) and acceleration (rec + 0x54); then falls in enemy_hop_fall_then_next.
void enemy_hop_prepare_fall(u32 owner, struct Enemy *ent, EnemyFn *out)
{
    u8 *rec;
    struct Sprite *sprite;
    u32 cell;
    s32 pick;

    rec = (u8 *)ent->rec;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    cell = gFrameAttrTable[((((u32)ent->unk216 << 28) >> 30) << 4) + (((u32)ent->unk24 << 29) >> 29) + 8] + 4;
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    ((struct Bit3 *)&ent->unk33E)->bit3 = 1;
    sprite = ent->sprite;
    sprite->animSpeed = rec[ent->index + 0x44];
    pick = rand_below(4, mt19937_next());
    ent->unk1D2 = ((u8 *)ent->rec)[pick + 0x48];
    ent->zspeed = *(u16 *)((u8 *)ent->rec + 0x4C);
    ent->accel = ((u8 *)ent->rec)[0x54];
    *out = (EnemyFn)enemy_hop_fall_then_next;
}

// Starts the enemy moving straight up or down to 0x3000 above the floor of the tile it is on (the
// tile's upper floor when it has one), at one of the record's 4 speeds (rec + 0x58, picked at
// random), with movement mode 4 and its movement cell; then goes on to enemy_after_fall_check_box.
void enemy_hop_fall_to_tile(u32 r0, struct Enemy *ent, EnemyFn *out)
{
    u8 zero = 0;
    s32 floorH;
    s32 layerTop;
    s32 upperFloorH;
    s32 pick;
    u16 speed;
    u32 cell;

    obj_probe_tile_heights((struct LedgeObj *)ent, ent->x / 0x1000, ent->y / 0x1000, &floorH, &layerTop, &upperFloorH);
    if (upperFloorH != -1)
    {
        floorH = upperFloorH;
    }
    pick = rand_below(4, mt19937_next());
    speed = ((u16 *)((u8 *)ent->rec + 0x58))[pick];
    start_move_to_3d(ent, ent->x, ent->y, floorH + 0x3000, speed, zero);
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    cell = gFrameAttrTable[((((u32)ent->unk216 << 28) >> 30) << 4) + (((u32)ent->unk24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    *out = (EnemyFn)enemy_after_fall_check_box;
}

// Turns the enemy toward its home (0xFF when it is already there) and starts moving it home at
// one of the record's 4 speeds (rec + 0x64, picked at random), with movement mode 4, its
// movement cell and the record's sprite value for its index; then waits in enemy_wait_after_step_c.
void enemy_hop_return_home(u32 r0, struct Enemy *ent, EnemyFn *out)
{
    // rec, index and homeX/homeY read through ent + 0x58, as the original does.
    u8 *base58 = (u8 *)ent + 0x58;
    u8 *rec;
    s32 dx;
    s32 dy;
    u32 facing;
    s32 pick;
    u16 speed;
    u8 zero;
    u32 cell;

    rec = (u8 *)ent->rec;
    dx = ent->homeX - ent->x;
    dy = ent->homeY - ent->y;
    if ((dx | dy) != 0)
    {
        facing = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        facing = 0xFF;
    }
    zero = 0;
    ent->heading = facing;
    pick = rand_below(4, mt19937_next());
    speed = ((u16 *)(*(u8 **)(base58 + 0x158) + 0x64))[pick];
    start_move_to(ent, *(s32 *)(base58 + 0x184), *(s32 *)(base58 + 0x188), speed, zero);
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    cell = gFrameAttrTable[((((u32)ent->unk216 << 28) >> 30) << 4) + (((u32)ent->unk24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    ent->sprite->animSpeed = rec[*(u16 *)(base58 + 0x178) + 0x60];
    *out = (EnemyFn)enemy_wait_after_step_c;
}

/*
 * Returns 1 when the enemy's sensor box overlaps its active partner, unless the
 * enemy's sensor[4] flag is set and the partner lies in its inner box (0x12).
 * Returns 0 when there is no active partner.
 */
u8 enemy_partner_in_sensor(struct Owner *owner, struct Enemy *ent)
{
    u8 partnerIndex;
    s16 sensorBox[8];
    struct Enemy *partner;

    if (find_active_entry(owner, &partnerIndex) == 0)
    {
        return 0;
    }
    partner = *(struct Enemy **)((u8 *)owner + partnerIndex * 4 + 0x28);
    if (((u16 *)ent->box)[4] != 0)
    {
        obj_box_to_stack(sensorBox, ent, 0x12, 0);
        if (point_in_box(sensorBox, partner, 0x7FFF, 0) != 0)
        {
            return 0;
        }
    }
    load_box_oriented(sensorBox, ent, 0x11, 0x1C);
    if (boxes_overlap_oriented(sensorBox, ent, partner, sensorBox[4], sensorBox[5]) != 0)
    {
        return 1;
    }
    return 0;
}

/* Returns 1 if the enemy may land on the floor its probe found, 0 at a ledge or past the
 * left map limit (x <= 0x5000). owner is unused. h0..h2 are the probe heights from
 * obj_probe_tile_heights; 0x7FFFFFFF and -1 mark the sentinel values for "no floor". */
u32 enemy_edge_limit_check(u32 owner, struct Enemy *ent, s32 h0, s32 h1, s32 h2)
{
    u32 dir = ((u32)ent->unk24 << 29) >> 29;

    switch (dir)
    {
    case 2:
        if (h0 != 0 || h1 != 0 || h2 != 0x7FFFFFFF)
        {
            return 1;
        }
    no_floor:
        return 0;
    case 0:
    case 4:
        goto check_floor;
    case 6:
        if (h0 == 0x7FFFFFFF && h1 == -1 && h2 == h1)
        {
            goto no_floor;
        }
        goto check_floor;
    default:
        return 1;
    }
check_floor:
    if (h0 == 0 && h1 == 0 && h2 == 0x7FFFFFFF)
    {
        goto no_floor;
    }
    if (h0 != 0x2000 || h1 != -1 || h2 != h1)
    {
        return 1;
    }
    if (ent->x <= 0x5000)
    {
        goto no_floor;
    }
    return 1;
}

// Starts a hop toward the partner: picks the active party member (or, if none is active, the one
// flags208 bit 1 selects), turns the enemy's cell to the quarter of the 8-way direction toward it,
// sets the rise target to the record's hop height (rec + 0x24, whole units) above the current
// height, and hands over to enemy_fall_step with movement mode 1.
void enemy_hop_face_partner(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    u8 *rec = (u8 *)ent->rec;
    u8 activeIdx;
    struct Enemy *partner;
    s32 (*divide)(s32, s32);
    s32 dx;
    s32 dy;
    s32 dir8;

    // The party slots are indexed by byte offset, as the original does.
    if (find_active_entry(owner, &activeIdx) != 0)
        partner = *(struct Enemy **)((u8 *)owner + activeIdx * 4 + 0x28);
    else
        partner = *(struct Enemy **)((u8 *)owner + (((u32)owner->flags208 << 30) >> 31) * 4 + 0x28);
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    dx = partner->x - ent->x;
    dy = partner->y - ent->y;
    if (dx | dy)
        dir8 = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    else
        dir8 = -1;
    obj_set_cell_coord((struct FieldObj *)ent, (u8)divide(dir8, 2), 0);
    ent->tgtZ = ent->posZ + ent->dz + (*(u16 *)(rec + 0x24) << 12);
    ent->sprite->animSpeed = 0x10;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    *out = (EnemyFn)enemy_fall_step;
}

// Sets an enemy up to jump off its sibling, the party member its sensor names (signed byte 0xA:
// an offset from the enemy's own party index). It clears 0x33E bit 4 and unlinks its sprite. With
// the sibling inactive the enemy is switched off too; otherwise it sets 0x20F bit 2, clears 0x20D
// bit 2 and waits (enemy_sibling_noop_state) to run its jump in enemy_run_move.
void enemy_group_sibling_setup(struct Owner *owner, struct Enemy *ent)
{
    struct Enemy *sibling;
    u16 *sensor;
    u32 selfIdx;
    s32 siblingOffset;

    ((struct Bit4 *)&ent->unk33E)->bit4 = 0;
    sensor = (u16 *)ent->box;
    selfIdx = ent->unk54;
    siblingOffset = (s8)((u8 *)sensor)[0xA];
    // owner->party[selfIdx + siblingOffset]
    sibling = *(struct Enemy **)((siblingOffset << 2) + ((selfIdx << 2) + (u32)owner) + 0x28);
    if ((sibling->unk20C & 1) == 0)
    {
        obj_set_sprite_link((struct FieldObj *)ent, 0);
        obj_set_active((struct FieldObj *)ent, 0);
    }
    else
    {
        ((struct Bit2 *)&ent->unk20F)->bit2 = 1;
        obj_set_sprite_link((struct FieldObj *)ent, 0);
        ((struct Bit2 *)&ent->unk20D)->bit2 = 0;
        ent->unk198 = enemy_sibling_noop_state;
        ent->unk1A0[1] = (EnemyFn)enemy_run_move;
    }
}

// Run step of an enemy jumping off its sibling. While it still has frames to run, a step that
// would carry it into one of its sensor's blocking boxes (sensor byte 0xB of them) is taken
// back and the run stops. The run also stops on a blocking tile (flag 0x80) at its leading
// corner. It then moves in X/Y and in Z (z_approach); once it has landed, it goes back to
// cell 0 and enemy_kick_after_probe picks what comes next.
void enemy_run_move(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    ByteArg zero = { 0 };
    ByteArg one = { 1 };
    s16 box[8];
    u8 k;
    u16 *sensor;
    s32 tileA;
    s32 tileB;
    s32 tileC;
    s32 nextX;
    s32 nextY;
    s32 (*div)(s32, s32);
    s32 halfWidth;
    s32 cornerDx;
    s32 cornerDy;
    s32 cornerX;
    s32 cornerY;
    u8 *tile;
    u8 stillMoving;
    u16 vxBits;

    sensor = (u16 *)ent->box;
    nextX = ent->x + ent->vx;
    nextY = ent->y + ent->vy;
    if (ent->unk2DE != 0)
    {
        // Box k: [0] left, [1] right, [2] bottom, [3] top, in whole units.
        for (k = 0; k < ((u8 *)sensor)[0xB]; k++)
        {
            obj_box_to_stack(box, ent, 0x22, (((u32)k << 19) + 0xC0000) >> 16);
            if (!(ent->x >= (box[0] << 8) && ent->x <= (box[1] << 8) && ent->y >= (box[3] << 8) && ent->y <= (box[2] << 8)))
            {
                if (nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) && nextY <= (box[2] << 8))
                {
                    ent->x -= ent->vx;
                    ent->y -= ent->vy;
                    ent->unk2DE = 0;
                }
            }
        }
    }

    // The corner of the collision box that leads in the direction of motion.
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    halfWidth = div(ent->width, 2);
    if (ent->vx <= 0)
    {
        cornerDx = 0;
        if (ent->vx < 0)
        {
            cornerDx = -halfWidth;
        }
    }
    else
    {
        cornerDx = halfWidth;
    }
    if (ent->vy <= 0)
    {
        cornerDy = -ent->height;
    }
    else
    {
        cornerDy = 0;
    }
    cornerX = ent->x + ent->vx + cornerDx;
    cornerY = ent->y + ent->vy + cornerDy;
    vxBits = *(u16 *)&ent->vx;
    if ((vxBits | *(u16 *)&ent->vy) != 0)
    {
        tile = tile_query(ent->map, cornerX, cornerY, &tileA, &tileB, &tileC, zero, one);
        if ((*tile & 0x80) != 0)
        {
            ent->vx = 0;
            ent->vy = 0;
        }
    }
    step_pos_xy_plain((struct Obj *)ent);
    stillMoving = z_approach((struct Obj *)ent);
    if (stillMoving == 0)
    {
        ((struct Bit6 *)&ent->unk20D)->bit6 = 1;
        ((struct Bit2 *)&ent->unk20E)->bit2 = 0;
        obj_set_cell_coord((struct FieldObj *)ent, 0, 0);
        enemy_kick_after_probe(owner, ent, out);
    }
}

/* Enemy state after its floor probe: on a blocked tile (bit 7) it only sets the flag in unk1D6
 * and stops. Otherwise it switches to mode 4, picks a partner from the party and a random
 * strength and offset from its kick table (at +0x100), collides with it, and moves on to
 * enemy_run_until_contact. */
void enemy_kick_after_probe(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    u8 partyIdx;
    s32 h0;
    s32 h1;
    s32 h2;
    u8 *tile;
    u8 *table;
    struct Enemy *partner;
    s32 pick;
    u16 strength;
    u16 offset;

    table = (u8 *)ent + 0x100;
    tile = obj_probe_tile_heights((struct LedgeObj *)ent, ent->x / 0x1000, ent->y / 0x1000, &h0, &h1, &h2);
    if ((*tile & 0x80) != 0)
    {
        ((struct Bit5 *)&ent->unk1D6)->bit5 = 1;
        return;
    }
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    if (find_active_entry(owner, &partyIdx) != 0)
        partner = *(struct Enemy **)((u8 *)owner + partyIdx * 4 + 0x28);
    else
        partner = *(struct Enemy **)((u8 *)owner + (((u32)owner->flags208 << 30) >> 31) * 4 + 0x28);
    pick = rand_below(4, mt19937_next());
    strength = ((u16 *)table)[pick];
    pick = rand_below(2, mt19937_next());
    offset = ((u16 *)table)[pick + 0x18];
    collide_react((u32)owner, (struct Obj *)ent, (struct Obj *)partner, offset, strength, (s8)table[0x40], (s8)table[0x41], 0x22, 0);
    *out = (EnemyFn)enemy_run_until_contact;
}



void enemy_start_approach(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
/* Runs an enemy forward until it reaches its next move: it bounces off a sensor box it
 * would enter, starts its approach when the partner is in reach, or otherwise counts down
 * its wait timer and picks a random kick timing when its step is blocked. Sets the next
 * state function in out[]. */
void enemy_run_until_contact(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    struct Enemy58 *wait = (struct Enemy58 *)((u8 *)ent + 0x58);
    u8 *timer_table = (u8 *)ent + 0x100;
    u8 *rec = (u8 *)ent->rec;
    u16 *sensor = (u16 *)ent->box;
    s16 box[8];
    u8 probe;
    s32 nextX;
    s32 nextY;
    s32 (*div)(s32, s32);
    s32 halfWidth;
    struct Enemy *partner;
    s32 pick;

    if (sensor[4] != 0)
    {
        nextX = ent->x + ent->vx;
        nextY = ent->y + ent->vy;
        div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        halfWidth = div(ent->width, 2);
        for (probe = 0; probe < ((u8 *)sensor)[0xB]; probe++)
        {
            obj_box_to_stack(box, ent, 0x22, (((u32)probe << 19) + 0xC0000) >> 16);
            if (nextX >= (box[0] << 8) && nextX <= (box[1] << 8) && nextY >= (box[3] << 8) && nextY <= (box[2] << 8))
            {
                ent->x -= ent->vx;
                ent->y -= ent->vy;
                ent->vx = -ent->vx;
                ent->vy = -ent->vy;
                *out = (EnemyFn)enemy_kick_after_probe;
                return;
            }
        }
    }
    partner = enemy_target_partner(owner);
    if (wait->timer == 0)
    {
        load_box_oriented(box, ent, 0x11, 0x1C);
        if (boxes_overlap_oriented(box, ent, partner, box[4], box[5]) != 0)
        {
            if (sensor[4] != 0 && enemy_sensor_hit((struct Actor *)ent, (struct Actor *)partner) != 0)
            {
                pick = rand_below(4, mt19937_next());
                wait->timerB = ((u16 *)timer_table)[pick + 0x14];
                out[0] = (EnemyFn)tick_store;
                out[3] = (EnemyFn)enemy_kick_after_probe;
                return;
            }
            *out = (EnemyFn)enemy_start_approach;
            return;
        }
        wait->timer = *(u16 *)(rec + 0x1A);
    }
    else
    {
        wait->timer--;
    }
    if (step_pos_xy((struct Obj *)ent) == 0)
    {
        pick = rand_below(4, mt19937_next());
        wait->timerB = ((u16 *)timer_table)[pick + 0x14];
        out[0] = (EnemyFn)tick_store;
        out[3] = (EnemyFn)enemy_kick_after_probe;
    }
}

// Starts an enemy's approach on its partner: picks one of the record's four rise heights and
// speeds at random and starts the Z move, turns to face the active party member (or the leader
// when none is active), and hands over to enemy_approach_partner.
void enemy_start_approach(struct Owner *owner, struct Enemy *ent, EnemyFn *out)
{
    u8 found;
    u16 choice;
    u8 *rec;
    u32 partnerIdx;
    u8 *entry;
    u16 speed;
    s32 z;
    struct Enemy *partner;
    s32 dx;
    s32 dy;
    s32 dir;
    s32 cell;

    ((struct Bit4 *)&ent->unk1D6)->bit4 = 0;
    ((struct Bit6 *)&ent->unk20D)->bit6 = 0;
    ((struct Bit2 *)&ent->unk20F)->bit2 = 1;
    ent->index = rand_below(4, mt19937_next());
    choice = ent->index;
    rec = (u8 *)ent->rec;
    // rec + 0x22: u16 rise heights[4], rec + 0x2A: u16 rise speeds[4].
    entry = (u8 *)((u32)(choice * 2) + (u32)rec);
    speed = *(u16 *)(entry + 0x2A);
    z = ent->posZ + ent->dz + *(u16 *)(entry + 0x22);
    start_z_move((struct Obj *)ent, z, speed, 0, 0);
    if (find_active_entry(owner, &found) != 0)
    {
        partnerIdx = found;
    }
    else
    {
        partnerIdx = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(struct Enemy **)((u8 *)owner + partnerIdx * 4 + 0x28);
    dx = partner->x - ent->x;
    dy = partner->y - ent->y;
    if ((dx | dy) != 0)
    {
        dir = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
        cell = dir >> 1;
    }
    else
    {
        cell = 0;
    }
    obj_set_cell_coord((struct FieldObj *)ent, cell, 7);
    ((struct Mode3 *)&ent->unk214)->mode = 0;
    *out = (EnemyFn)enemy_approach_partner;
}
