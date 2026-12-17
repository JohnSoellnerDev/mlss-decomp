/* Companion AI and the object behaviour state machine (set_state, timers, hops and falls), with
 * the companion's follow, chase, strike and dash states. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/partner.h"
#include "struct/mode3.h"
#include "struct/record.h"
#include "struct/enemy.h"
#include "struct/owner.h"
#include "struct/sprite.h"
#include "struct/sensor.h"
#include "struct/mode_bits.h"
#include "struct/cell.h"
#include "struct/bit2_byte.h"
#include "struct/bits33_e.h"
#include "struct/flag_bits.h"
#include "struct/behavior.h"
#include "struct/state_bits.h"
#include "ram_routines.h"
#include "actor/companion_ai.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "scene/zone_hits.h"
#include "enemy/enemy_motion.h"
#include "stack_arg.h"
#include "field/obj_state.h"
#include "text/text_window.h"
#include "structs.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_motion.h"
#include "field/obj_tweens.h"

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern u8 *gMathRoutines;
void start_move_2d(struct Enemy *obj, s32 x, s32 y, u16 frames, ByteArg flag);

void enemy_seek_partner_axis_alt(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 one = 1;
    u8 idx;

    if (find_active_entry((u8 *)owner, &idx) == 0)
    {
        wander_to_edge((struct Obj *)ent, 0x40, wanderDist);
        start_axis_move(ent, height, 0, 1);
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
        *stateOut = (u32)walk_step_z;
    }
    else
    {
        struct Partner *partner;
        s32 dx;
        s32 dy;
        s32 scale;
        s32 zTarget;

        partner = *(struct Partner **)((u8 *)owner + idx * 4 + 0x28);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        scale = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy + 0x2D900000) / 0x100;
        dx = ((dx / scale) * 5) << 5;
        dy = ((dy / scale) * 5) << 5;
        zTarget = partner->posZ + partner->unk18 + 0x2000;
        start_move_2d(ent, dx, dy, 0x28, one);
        start_axis_move(ent, zTarget, 0x28, 1);
        do
        {
            ((struct Mode3 *)&ent->unk214)->mode = 4;
            ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
            ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
            ((struct Flags8 *)&ent->unk1D8)->bit2 = 1;
        } while (0);
        *stateOut = (u32)advance_and_step_z;
    }
}

/* Returns whether the active party member is within the enemy's reach: needs unk1D8 bit 0 (a member
 * is in its zone, set_box_flag_1d8) and bit 1, then checks the member against a box around the
 * enemy reaching sensor[8]/[9]/[10]/[11] tiles left/up/right/down. */
u8 entry_box_check(struct Owner *owner, struct Enemy *ent)
{
    s16 *sensor;
    s16 box[8];
    u8 slot;
    struct Partner *member;
    s16 x;
    s16 y;

    sensor = ent->sensor;
    if ((((u32)ent->unk1D8) << 31) == 0) /* bit 0 clear */
    {
        return 0;
    }
    if (find_active_entry((u8 *)owner, &slot) == 0)
    {
        return 0;
    }
    if ((s32)(((u32)ent->unk1D8) << 30) >= 0) /* bit 1 clear */
    {
        return 0;
    }
    member = *(struct Partner **)((u8 *)owner + slot * 4 + 0x28); /* owner->party[slot] */
    x = ent->posX / 0x100;
    y = ent->posY / 0x100;
    box[0] = x - sensor[8] * 0x10;  /* left */
    box[3] = y - sensor[9] * 0x10;  /* top */
    box[1] = x + sensor[10] * 0x10; /* right */
    box[2] = y + sensor[11] * 0x10; /* bottom */
    return (u8)point_in_box(box, (struct SceneObj *)member, 0x7FFF, 0) == 1;
}

/* Enemy state: the enemy appears. Picks one of its record's 4 variants (index 0-3) at random, links
 * and shows its sprite (sprite mode 1, movement mode 1) with animation record 1, stepped once, and
 * the variant's sprite value from the record's first 4 bytes; clears flags 0x20C bits 5-7, sets
 * 0x1D6 bit 4, and goes on to enemy_follow_or_hop with start_handler_acfd as its handler. */
void enemy_pick_entry_sprite(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Record *rec;

    rec = ent->rec;
    ent->index = rand_below(4, mt19937_next());
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ent->sprite->flags.bits.mode = 1;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    obj_load_record((struct RecObj *)ent->sprite, 1, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->animSpeed = *((u8 *)rec + ent->index);
    ((struct Flags8 *)&ent->unk20C)->bit7 = 0;
    ((struct Flags8 *)&ent->unk20C)->bit6 = 0;
    ((struct Flags8 *)&ent->unk20C)->bit5 = 0;
    ((struct Flags8 *)&ent->unk1D6)->bit4 = 1;
    stateOut[0] = (u32)enemy_follow_or_hop;
    stateOut[1] = (u32)start_handler_acfd;
}

/* An enemy in follow mode (unk1D6 bit 4) hops toward its owner's party member, the one it is
   following, once its sprite is in the follow pose (bit 3). It sets its home position, aims a
   jump at the partner at the record's speed, and switches its sprite to the hop animation.
   Outside follow mode it walks its path, and when the path ends it turns to aim. */
void enemy_follow_or_hop(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIndex;
    u8 partyIndex;
    struct Partner *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    u8 speed;

    ai = (u8 *)ent + 0x58;
    rec = ent->rec;
    sensor = ent->sensor;
    if (((struct Flags8 *)&ent->unk1D6)->bit4)
    {
        if (ent->sprite->flags.bits.animDone)
        {
            if (find_active_entry((u8 *)owner, &activeIndex) != 0)
            {
                partyIndex = activeIndex;
            }
            else
            {
                partyIndex = (((u32)owner->flags208) << 30) >> 31;
            }
            /* owner->party[partyIndex] */
            partner = *(struct Partner **)((u8 *)owner + partyIndex * 4 + 0x28);
            /* ai + 0x184.. is ent->homeX, homeY, homeZ, homeDZ */
            obj_set_or_add_pos((struct FieldObj *)ent, *(s32 *)(ai + 0x184), *(s32 *)(ai + 0x188), *(s32 *)(ai + 0x18C) + *(s32 *)(ai + 0x190), 1, 0);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
            dz = partner->posZ + ((u16)sensor[5] << 8) - (ent->posZ + ent->unk18);
            /* ai + 0x178 is ent->index */
            speed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x10);
            dx = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            dy = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
            start_move_to_3d((struct Obj *)ent, dx, dy, dz, *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 8), (u8)1);
            obj_load_record((struct RecObj *)ent->sprite, 0, 2, (void (*)(void *, s32))0, 0);
            sprite_step_e6a0(ent->sprite);
            ent->sprite->animSpeed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 4);
            ((struct Flags8 *)&ent->unk20C)->bit7 = 1;
            ((struct Flags8 *)&ent->unk20C)->bit6 = 1;
            ((struct Flags8 *)&ent->unk20C)->bit5 = 1;
            /* ai + 0x17E is ent->unk1D6 */
            ((struct Flags8 *)(ai + 0x17E))->bit4 = 0;
        }
    }
    else
    {
        if (ent->sprite->unk2C > 0xFF)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 5;
        }
        if (step_pos_xyz((struct Obj *)ent) == 0)
        {
            *stateOut = (u32)enemy_aim_at_entry;
        }
    }
}

/* Enemy state: start a fall onto a bro. Takes the active bro (or the one owner->unk208 bit 1
 * names), remembers the enemy's current height (posZ + unk18) in unk2C4, aims the fall at sensor[4]
 * pixels above that bro's posZ (unk2D4), takes the fall speed from the picked variant's u16 at
 * rec + 0x14, sets movement mode 4 and goes on to behavior_fall_step. */
void enemy_aim_at_entry(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIdx;
    u8 broIdx;
    u32 aboveBro;
    struct Partner *bro;

    ai = (u8 *)ent + 0x58;
    rec = ent->rec;
    sensor = ent->sensor;
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        broIdx = activeIdx;
    }
    else
    {
        broIdx = (((u32)owner->flags208) << 30) >> 31;
    }
    /* owner->party[broIdx] */
    bro = *(struct Partner **)((u8 *)owner + broIdx * 4 + 0x28);
    ent->unk2C4 = ent->posZ + ent->unk18;
    aboveBro = (u16)sensor[4];
    ent->unk2D4 = bro->posZ + (aboveBro << 8);
    /* ai + 0x178 is ent->index */
    ent->unk2DC = *(u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2 + 0x14);
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    *stateOut = (u32)behavior_fall_step;
}

u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, SlotFlagArg flag);

/* Starts a tile-by-tile move of enemy ent toward the active party member: a step of the record's speed along the
 * direction to him, or straight to him when the tile in front of the enemy is blocked. Sets the state to step
 * the move. */
void enemy_tile_move(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIdx;
    struct Partner *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    s32 rise;
    u8 speed;
    u16 frames;
    s32 outA;
    s32 outB;
    s32 outC;

    ai = (u8 *)ent + 0x58;
    rec = ent->rec;
    sensor = ent->sensor;
    /* owner->party[...] */
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        partner = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    }
    else
    {
        partner = *(struct Partner **)((u8 *)owner + ((((u32)owner->flags208) << 30) >> 31) * 4 + 0x28);
    }
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
    rise = (u16)sensor[5] << 8;
    dz = partner->posZ + rise - (ent->posZ + ent->unk18);
    /* ai + 0x178 is ent->index */
    speed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x28);
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist) * speed;
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist) * speed;
    frames = *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 0x20);
    if (*tile_query(*(u8 **)((u8 *)owner + 0x304), ent->posX, ent->posY, &outA, &outB, &outC, (u8)0, (u8)1) & 0x80)
    {
        start_move_to_3d((struct Obj *)ent, partner->posX, partner->posY, partner->posZ + rise, frames, (u8)0);
    }
    else
    {
        start_move_to_3d((struct Obj *)ent, dx, dy, dz, frames, (u8)1);
    }
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    ent->sprite->animSpeed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x1C);
    *stateOut = (u32)step_xyz_or_set_handler;
}


struct Obj
{
    u8 filler0[0x2];
    u8 heading;         /* facing, 0-255 */
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u32 flags24;
    struct Obj *entries[3];
    s32 unk34;
    u8 filler38[0x198 - 0x38];
    u32 altHandler;
    u8 filler19C[0x1B0 - 0x19C];
    u8 *boxTab;
    struct Sensor *sensor;
    u8 filler1B8[0x1C0 - 0x1B8];
    s32 zScale;
    u8 filler1C4[0x1D0 - 0x1C4];
    u16 index;
    u16 timer;
    u16 phase;
    u8 flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x200 - 0x1EC];
    u32 tgtA;
    u32 tgtB;
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u8 mode;
    u8 filler215[0x23E - 0x215];
    u16 speed2;
    u8 filler240[0x242 - 0x240];
    u16 vx;
    u16 vy;
    u8 filler246[0x248 - 0x246];
    u32 stepLen;
    u8 filler24C[0x278 - 0x24C];
    u16 width;          /* body size, 8.8 fixed point */
    u8 filler27A[0x27C - 0x27A];
    u16 height;
    u8 filler27E[0x294 - 0x27E];
    struct Cell *cell;
    u8 filler298[0x2C4 - 0x298];
    s32 zNext;
    u8 filler2C8[0x2CC - 0x2C8];
    s32 moveTargetX;    /* where the current straight-line move ends */
    u8 filler2D0[0x2D4 - 0x2D0];
    s32 zNextAdj;
    u8 filler2D8[0x2DC - 0x2D8];
    u16 zspeed;
    u16 counter2DE;
    u8 filler2E0[0x33E - 0x2E0];
    u8 flags33E;
};

struct CellBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

typedef void (*StateFn)(struct Obj *parent, struct Obj *obj, u32 *slot);
s32 rand_below(s32 range, u32 seed);

/* Resets an enemy to a fall: its z next is its z plus dz, its z speed comes from the table of
 * its ai entry, and it lands at the partner's height plus the sensor height. The first next
 * state is behavior_fall_step; the second is enemy_tile_move when a box probe of the enemy is
 * inside a point, enemy_pose_move otherwise. */
void enemy_box_reset(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    struct {
        s16 box[8];
        u8 idx;
    } probe;
    u8 *ai;
    u8 *tab;
    struct Sensor *sensor;
    u8 ownerIdx;
    u32 height;
    struct Obj *partner;
    register struct Obj *self asm("r0");
    register u8 *arg asm("r1");

    ai = (u8 *)obj + 0x58;
    tab = obj->boxTab;
    sensor = obj->sensor;
    self = parent;
    arg = (u8 *)&probe;
    arg += 16;
    if (find_active_entry((u8 *)self, arg) != 0)
    {
        u8 *ip = &probe.idx;
        ownerIdx = *ip;
    }
    else
    {
        ownerIdx = ((u32)parent->flags208 << 30) >> 31;
    }
    partner = *(struct Obj **)((u8 *)parent + ownerIdx * 4 + 0x28);
    obj->zNext = obj->z + obj->dz;
    height = *(u16 *)&sensor->unk8; /* unk8 and kind read as one halfword */
    obj->zNextAdj = partner->z + (height << 8);
    obj->zspeed = *(u16 *)(tab + *(u16 *)(ai + 0x178) * 2 + 0x2C);
    ((struct ModeBits *)&obj->mode)->low3 = 4;
    slot[0] = (u32)behavior_fall_step;
    obj_box_to_stack(probe.box, (struct Enemy *)obj, 0x12, 0);
    if ((u8)point_in_box(probe.box, (struct SceneObj *)obj, 0x7FFF, 0) != 0)
    {
        slot[1] = (u32)enemy_tile_move;
    }
    else
    {
        slot[1] = (u32)enemy_pose_move;
    }
}

/* Starts the move back to the enemy's home position: a step of stepLen along the direction to home
 * (in the record's speed for its index), rising or sinking to the home height with a hover offset,
 * then queues the next two steps. */
void enemy_pose_move(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    u8 *ai;
    u8 *rec;
    u16 *indexSlot;
    s32 dy;
    s32 dx;
    s32 dist;
    s32 curZ;
    s32 homeZ;
    s32 zTarget;
    u8 stepLen;
    u16 speed;
    u8 one;
    s32 hoverOffset;

    hoverOffset = -0x2000;
    one = 1;
    ai = (u8 *)obj + 0x58;
    rec = obj->boxTab;
    dx = obj->homeX - obj->x;
    dy = obj->homeY - obj->y;
    dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
    stepLen = rec[obj->index + 0x40];
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist) * stepLen;
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist) * stepLen;
    curZ = obj->z + obj->dz;
    homeZ = obj->homeZ + obj->homeDZ;
    if (curZ > homeZ)
    {
        zTarget = 0x2000;
    }
    else
    {
        zTarget = homeZ - (curZ + hoverOffset);
    }
    indexSlot = (u16 *)(ai + 0x178);
    speed = *(u16 *)(rec + *indexSlot * 2 + 0x38);
    start_move_to_3d(obj, dx, dy, zTarget, speed, one);
    ((struct ModeBits *)&obj->mode)->low3 = 4;
    obj->cell->unk20 = rec[*indexSlot + 0x34];
    slot[0] = (u32)enemy_axis_limit_step;
    slot[1] = (u32)start_drop_slot;
}
/*
 * Steps the enemy along its move back home (enemy_pose_move started it). Once its
 * body (width x height, x centred, y at its feet) overlaps a 50 x 38 px box around the
 * home position, the state after the move becomes start_vertical_move (back to the
 * home height). When the move ends, the slot goes on to that next state.
 */
void enemy_axis_limit_step(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    s16 homeBox[8]; /* [0] left, [1] right, [2] bottom, [3] top, in pixels */
    s16 homeY;
    s16 homeX;
    u8 moving;
    s16 x;
    s16 y;
    u16 halfWidth;
    s32 pos;

    pos = obj->homeX;
    if (pos < 0)
    {
        pos += 0xff;
    }
    homeX = (u32)pos >> 8;
    pos = obj->homeY;
    if (pos < 0)
    {
        pos += 0xff;
    }
    homeY = (u32)pos >> 8;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->x, 0x100);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->y, 0x100);
    halfWidth = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->width, 0x200);
    if (obj->cell->unk23 == 2)
    {
        /* mode bits 0-2 = 5 */
        *(s8 *)&obj->mode = (*(s8 *)&obj->mode & -8) | 5;
    }
    moving = step_pos_xyz(obj);
    homeBox[0] = homeX - 0x19;
    homeBox[3] = homeY - 0x13;
    homeBox[1] = homeX + 0x19;
    homeBox[2] = homeY + 0x13;
    if (slot[1] != (u32)start_vertical_move
        && x + halfWidth >= homeBox[0]
        && x - halfWidth <= homeBox[1]
        && y >= homeBox[3]
        && y - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->height, 0x100) <= homeBox[2])
    {
        slot[1] = (u32)start_vertical_move;
    }
    if (moving == 0)
    {
        slot[0] = slot[1];
    }
}
/*
 * Phase 1 (from start_vertical_move): sinks the enemy by zspeed each frame until it is back at
 * its home height, then plays the landing animation (record 2, hold the last frame) and goes to
 * phase 0. Phase 0: once the landing animation has run long enough, waits (set_idle_slot) and
 * then puts the enemy back home (reset_to_home).
 */
void enemy_hop_phase(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    u8 *rec;
    struct Cell *sprite;
    StateFn next;
    s32 dz;

    rec = obj->boxTab;
    if (obj->phase != 0)
    {
        dz = obj->dz - (s16)obj->zspeed;
        obj->dz = dz;
        if (obj->z + dz <= obj->zNextAdj)
        {
            /* mode bits 0-2 = 1, animation end mode = 1 (hold the last frame) */
            *(s8 *)&obj->mode = (*(s8 *)&obj->mode & -8) | 1;
            sprite = obj->cell;
            *(s8 *)&sprite->unk12 = (*(s8 *)&sprite->unk12 & -7) | 2;
            obj_load_record((struct RecObj *)obj->cell, 2, -1, (void (*)(void *, s32))0, 0);
            sprite_step_e6a0(obj->cell);
            obj->cell->unk20 = rec[obj->index + 0x4C];
            ((struct Flags8 *)&obj->flags20C)->bit7 = 0;
            ((struct Flags8 *)&obj->flags20C)->bit6 = 0;
            ((struct Flags8 *)&obj->flags20C)->bit5 = 0;
            obj->phase = 0;
        }
    }
    else
    {
        if (obj->cell->unk2C > 0x84F)
        {
            *(s8 *)&obj->mode &= -8;
            next = set_idle_slot;
            slot[0] = (u32)next;
            slot[1] = (u32)reset_to_home;
            next(parent, obj, slot);
        }
    }
}

/*
 * Walks the enemy toward the active brother. Gives up (state 0) when there is no
 * active brother or neither brother is in the enemy's zone; goes to state 2 when the
 * zone is armed, the target is in reach and either target is in state 2.
 */
void enemy_approach_target_step(struct Obj *parent, struct Obj *obj)
{
    u8 activeIdx;
    struct Obj *bro;
    u16 speed;
    s32 dx;
    s32 dy;
    u8 *ai;
    u8 *tab;
    u16 index;
    u32 heading;
    u8 zero;

    ai = (u8 *)obj + 0x58;
    if (find_active_entry((u8 *)parent, &activeIdx) == 0 || (s8)zone_point_code(parent, obj, 0) == -1)
    {
        set_state(parent, obj, 0);
        return;
    }
    if (*(s16 *)&obj->sensor->unk8 != 0 && (u8)target_in_box(parent, obj) != 0)
    {
        if (((s16 *)parent->tgtA)[2] == 2 || ((s16 *)parent->tgtB)[2] == 2)
        {
            set_state(parent, obj, 2);
            return;
        }
    }
    bro = *(struct Obj **)((u8 *)parent + activeIdx * 4 + 0x28);
    index = *(u16 *)(ai + 0x178);   /* obj->index */
    tab = *(u8 **)(ai + 0x158);     /* obj->boxTab */
    speed = *(u16 *)(tab + index * 2 + 0x28);
    dx = bro->x - obj->x;
    dy = bro->y - obj->y;
    if ((dx | dy) != 0)
    {
        heading = ((u32)(u16)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    zero = 0;
    obj->heading = heading;
    start_move_to(obj, bro->x, bro->y, speed, zero);
    step_pos_xy_plain(obj);
}

/* State 2, the wind-up before the hop: plays out the sprite's animation. In phase 1 the flags20C
 * bits 5-7 are cleared from animation frame 9 on, and when frame 14 or later ends they are set
 * again, state hook 3 fires and phase 0 starts. In phase 0, once frame 2 or later ends, the object
 * goes to state 4 (the hop toward tgtA). */
void enemy_land_wait_sprite(struct Obj *parent, struct Obj *obj)
{
    struct Cell *cell = obj->cell;
    s8 *clearFlags;
    u8 *setFlags;

    if (obj->phase != 0)
    {
        if (cell->unk23 > 8)
        {
            clearFlags = (s8 *)&obj->flags20C;
            *clearFlags &= ~0x20;
            *clearFlags &= 0x7F;
            *clearFlags &= ~0x40;
        }
        /* the frame ends this step */
        if (cell->unk23 > 13 && cell->unk2A - cell->unk20 <= 0)
        {
            setFlags = &obj->flags20C;
            *setFlags |= 0x20;
            *setFlags |= 0x80;
            *setFlags |= 0x40;
            state_change_hook(parent, obj, 3);
            obj->phase = 0;
        }
    }
    else
    {
        if (cell->unk23 > 1 && cell->unk2A - cell->unk20 <= 0)
        {
            set_state(parent, obj, 4);
        }
    }
}

// Hop toward the target, one frame: the height (dz) moves by zspeed toward zNextAdj and zspeed
// drops by stepLen. Once falling: fire state hook 6 (once, flags1D6 bit 4), and on landing
// (dz <= 4 px) go to state 0xC when the spot is blocked, else state 7. Meanwhile x/y move by the
// object's own velocity plus a quarter of the target's, so it leads a moving target.
void aim_ahead_step(struct Obj *parent, struct Obj *obj)
{
    s32 dir;
    s32 absDir;
    s32 rise;
    s32 target;
    s32 vx;
    s32 targetVx;
    s32 vy;
    s32 targetVy;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zNextAdj - obj->zNext, 4);
    if (dir != 0)
    {
        /* zspeed, signed toward zNextAdj */
        absDir = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dir * dir);
        rise = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * (s16)obj->zspeed, absDir);
        obj->dz += rise;
    }
    obj->zspeed -= obj->stepLen;
    if ((s16)obj->zspeed < 0)
    {
        if (obj->flags1D6 & 0x10)
        {
            state_change_hook(parent, obj, 6);
            *(s8 *)&obj->flags1D6 &= ~0x10;
        }
        if (obj->dz <= 0x400)
        {
            /* landed */
            obj->dz = 0;
            *(s8 *)&obj->flags20F &= ~4;
            if ((u8)position_blocked((struct Owner *)parent, (struct Enemy *)obj, obj->x, obj->y, obj->z + obj->dz) != 0)
            {
                set_state(parent, obj, 0xC);
            }
            else
            {
                set_state(parent, obj, 7);
            }
            return;
        }
    }
    vx = *(s16 *)((u8 *)obj + 0x242);
    target = parent->tgtA;
    targetVx = *(s16 *)((u8 *)target + 0x242);
    if (targetVx < 0)
    {
        targetVx += 3;
    }
    obj->x += vx + (targetVx >> 2);
    vy = *(s16 *)((u8 *)obj + 0x244);
    targetVy = *(s16 *)((u8 *)target + 0x244);
    if (targetVy < 0)
    {
        targetVy += 3;
    }
    obj->y += vy + (targetVy >> 2);
}

/* State 7, after a hop lands: plays out the landing animation. In phase 1 the flags20C bits 5-7
 * are cleared from animation frame 3 on, and when frame 4 or later ends the sprite is set up for
 * state 8 and phase 0 starts. In phase 0 the bits are set again from frame 1 on; when frame 3 or
 * later ends, the mode's low 3 bits are cleared and the object goes to state 0 (idle) if
 * point_in_box finds it in its 0x22 box, else to state 9 (walk back home). */
void wait_then_box_check(struct Obj *parent, struct Obj *obj)
{
    s16 box[8];
    struct Cell *cell = obj->cell;
    s8 *flags;
    s8 *mode;

    if (obj->phase != 0)
    {
        if (cell->unk23 > 2)
        {
            flags = (s8 *)&obj->flags20C;
            *flags &= ~0x20;
            *flags &= 0x7F;
            *flags &= ~0x40;
        }
        /* the frame ends this step */
        if (cell->unk23 > 3 && cell->unk2A - cell->unk20 <= 0)
        {
            state_change_hook(parent, obj, 8);
            obj->phase = 0;
        }
    }
    else
    {
        if (cell->unk23 != 0)
        {
            u8 *setFlags = &obj->flags20C;
            *setFlags |= 0x20;
            *setFlags |= 0x80;
            *setFlags |= 0x40;
        }
        if (cell->unk23 > 2 && cell->unk2A - cell->unk20 <= 0)
        {
            mode = (s8 *)&obj->mode;
            *mode &= ~7;
            obj_box_to_stack(box, (struct Enemy *)obj, 0x22, 0);
            if ((u8)point_in_box(box, (struct SceneObj *)obj, 0x7FFF, 0))
            {
                set_state(parent, obj, 0);
            }
            else
            {
                set_state(parent, obj, 9);
            }
        }
    }
}

/* Idle state: when the wait timer runs out, switches to state 1 if the target is in the box, otherwise
 * waits 0x28 frames and picks a random new wander move (speed and direction from the object's wander table at +0x100). */
void idle_wander(struct Obj *parent, struct Obj *obj)
{
    u16 *wanderTab = (u16 *)((u8 *)obj + 0x100);
    u16 *timer = &obj->timer;
    u16 speed;

    if (*timer == 0)
    {
        if ((u8)target_in_box(parent, obj))
        {
            set_state(parent, obj, 1);
            return;
        }
        *timer = 0x28;
    }
    else
    {
        (*timer)--;
    }
    if (!step_pos_xy_c(obj))
    {
        speed = wanderTab[rand_below(2, mt19937_next()) + 0x18];
        wander_to_edge(obj, speed, ((s16 *)wanderTab)[rand_below(4, mt19937_next())]);
    }
}

/* Chase state: while the object stays inside its territory (the box sensor record 0 gives, in
   pixels) it heads for the active hero at its record's speed for obj->index, going to state 2 when
   the hero is in its sensor box (sensor->unk8 set, not while the owner's byte 0x246 mode is 3) and
   to state 0 when the next step is blocked. Outside the territory it goes to state 9; with no
   active hero, to state 0 inside it. */
void chase_active_entry(struct Obj *parent, struct Obj *obj)
{
    s16 box[8];
    u8 heroSlot;
    u8 *ai;
    u8 *rec;
    u16 speedIdx;
    struct Obj *hero;
    u16 speed;
    s32 dx;
    s32 dy;
    u32 heading;
    u8 zero;

    ai = (u8 *)obj + 0x58;
    if (find_active_entry((u8 *)parent, &heroSlot) != 0)
    {
        goto found;
    }
    obj_box_to_stack(box, (struct Enemy *)obj, 0x22, 0);
    if ((u8)point_in_box(box, (struct SceneObj *)obj, 0x7FFF, 0) != 0)
    {
        goto to_idle;
    }
    goto to_wait;
found:
    obj_box_to_stack(box, (struct Enemy *)obj, 0x22, 0);
    if ((u8)point_in_box(box, (struct SceneObj *)obj, 0x7FFF, 0) != 0)
    {
        goto chase;
    }
to_wait:
    set_state(parent, obj, 9);
    return;
chase:
    if ((*((u8 *)parent + 0x246) & 0x1C) != 0x0C)
    {
        if (*(s16 *)&obj->sensor->unk8 != 0 && (u8)target_in_box(parent, obj) != 0)
        {
            set_state(parent, obj, 2);
            return;
        }
    }
    hero = *(struct Obj **)((u8 *)parent + heroSlot * 4 + 0x28);
    speedIdx = *(u16 *)(ai + 0x178); /* obj->index */
    rec = *(u8 **)(ai + 0x158);      /* obj->boxTab */
    speed = *(u16 *)(rec + speedIdx * 2 + 0x28);
    dx = hero->x - obj->x;
    dy = hero->y - obj->y;
    if ((dx | dy) != 0)
    {
        heading = ((u32)(u16)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    zero = 0;
    *((u8 *)obj + 2) = heading;
    start_move_to(obj, hero->x, hero->y, speed, zero);
    if ((u8)position_blocked((struct Owner *)parent, (struct Enemy *)obj, obj->x + *(s16 *)((u8 *)obj + 0x242),
                             obj->y + *(s16 *)((u8 *)obj + 0x244), obj->z + obj->dz) != 0)
    {
to_idle:
        set_state(parent, obj, 0);
    }
    else
    {
        step_pos_xy_plain(obj);
    }
}
/*
 * Shakes the object sideways: every 4th frame it jumps 4 pixels right or left (bit 2 of flags1D6,
 * flipped each time) and counts the shake in phase. After 30 shakes it switches to state 0xD as soon
 * as its position isn't blocked.
 */
void sidestep_drift(struct Obj *parent, struct Obj *obj)
{
    u8 *behavior;
    s32 frames;

    behavior = (u8 *)obj + 0x58;
    frames = obj->counter2DE + 1;
    obj->counter2DE = frames;
    if ((u16)frames > 3)
    {
        if (obj->flags1D6 & 4)
        {
            obj->x += 0x400;
        }
        else
        {
            obj->x -= 0x400;
        }
        obj->vx = obj->x - obj->unk34;
        obj->counter2DE = 0;
        /* behavior + 0x17C is obj->phase: the shake count, saturating */
        if (*(u16 *)(behavior + 0x17C) <= 0xFFFE)
        {
            (*(u16 *)(behavior + 0x17C))++;
        }
        /* behavior + 0x17E is obj->flags1D6: flip the shake direction */
        ((struct Flags8 *)(behavior + 0x17E))->bit2 = (behavior[0x17E] >> 2) ^ 1;
    }
    if (*(u16 *)(behavior + 0x17C) > 0x1D)
    {
        if ((u8)position_blocked((struct Owner *)parent, (struct Enemy *)obj, obj->x, obj->y, obj->z + obj->dz) == 0)
        {
            set_state(parent, obj, 0xD);
        }
    }
}

/* Step length of a hop: the per-frame speed decrease that brings a jump started at `speed` back
   down after rising `height`, for the given gravity term. */
static inline s32 hop_step_len(s32 height, s32 speed, s32 gravity)
{
    s32 sum = height * 2 + speed;

    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((sum >> 1) - gravity, sum);
}

/* Hop: phase 0 sets the hop up (heights, speed 0x200 on both speed fields, step length); phase 1
   moves dz along the arc and, once falling with dz at most 0x400, lands and goes to state 0xC if
   the spot is blocked, else to state 7. */
void hop_fall(struct Obj *parent, struct Obj *obj)
{
    s32 q;
    s32 scale;
    s32 dzPart;

    if (obj->phase == 0)
    {
        obj->zNextAdj = obj->z + 0xA00;
        obj->zNext = obj->z + obj->dz;
        obj->zScale = obj->zNextAdj - obj->zNext;
        obj->zspeed = 0x200;
        obj->speed2 = 0x200;
        q = hop_step_len(obj->zScale, 0x200, 0x40000);
        obj->stepLen = -q;
        if (obj->stepLen == 0)
        {
            obj->stepLen = 1;
        }
        obj->phase = 1;
        return;
    }
    if (obj->phase != 1)
    {
        return;
    }
    scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zNextAdj - obj->zNext, 4);
    if (scale != 0)
    {
        dzPart = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(scale * scale);
        obj->dz += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scale * (s16)obj->zspeed, dzPart);
    }
    obj->zspeed -= obj->stepLen;
    if ((s16)obj->zspeed < 0 && obj->dz <= 0x400)
    {
        obj->dz = 0;
        ((struct Bit2Byte *)&obj->flags20F)->bit2 = 0;
        if ((u8)position_blocked((struct Owner *)parent, (struct Enemy *)obj, obj->x, obj->y, obj->z + obj->dz) != 0)
        {
            set_state(parent, obj, 0xC);
        }
        else
        {
            set_state(parent, obj, 7);
        }
    }
}

/* Switch a child object (obj, whose parent is parent) to behaviour `state`: set its per-state step function, and for the moves that need it, its timer, speed, and a jump toward the parent's target. */
void behavior_set_obj_state(struct Obj *parent, struct Obj *obj, u8 state)
{
    u16 *speeds;
    u16 speed;
    s32 z_sum;
    s32 step;
    u32 roll;
    u32 *target_ptr;
    struct Obj *target;

    speeds = (u16 *)((u8 *)obj + 0x100);
    if (state == 0)
    {
        *((u8 *)obj + 0x210) |= 0x20;
        obj->timer = 0x50;
        speed = speeds[rand_below(4, mt19937_next())];
        wander_to_edge(obj, speeds[rand_below(2, mt19937_next()) + 0x18], speed);
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)idle_wander;
    }
    else if (state == 1)
    {
        *((u8 *)obj + 0x210) |= 0x20;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)chase_active_entry;
    }
    else if (state == 2)
    {
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)enemy_land_wait_sprite;
    }
    else if (state == 4)
    {
        speed = 0x580;
        target_ptr = &parent->tgtA;
        start_move_to(obj, ((struct Obj *)*target_ptr)->x, ((struct Obj *)*target_ptr)->y, speed, (u8)0);
        target = (struct Obj *)*target_ptr;
        obj->vx = target->x + (s16)target->vx * 6 - obj->x;
        obj->vy = target->y + (s16)target->vy * 6 - obj->y;
        distance_xy(obj, target);
        obj->vx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((s16)obj->vx, 0x20);
        obj->vy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((s16)obj->vy, 0x20);
        obj->zNextAdj = obj->z + obj->dz + 0x2800;
        obj->zNext = obj->z + obj->dz;
        obj->zScale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zNextAdj - obj->zNext, 1);
        obj->zspeed = speed;
        obj->speed2 = speed;
        z_sum = obj->zScale * 2 + speed;
        step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((z_sum >> 1) - 0x1E4000, z_sum);
        obj->stepLen = -step;
        if (obj->stepLen == 0)
        {
            obj->stepLen = 1;
        }
        *((u8 *)obj + 0x20F) |= 4;
        state_change_hook(parent, obj, 4);
        roll = rand_below(0x64, mt19937_next());
        if (roll > 0x13)
        {
            *(u32 *)((u8 *)obj + 0x1A0) = (u32)aim_ahead_step;
        }
        else
        {
            *(u32 *)((u8 *)obj + 0x1A0) = (u32)vertical_step;
        }
    }
    else if (state == 7)
    {
        *((u8 *)obj + 0x210) |= 0x20;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)wait_then_box_check;
    }
    else if (state == 9)
    {
        roll = rand_below(4, mt19937_next());
        speed = speeds[roll];
        start_move_to(obj, obj->homeX, obj->homeY, speed, (u8)0);
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)walk_step_or_restart;
    }
    else if (state == 0xA)
    {
        roll = rand_below(4, mt19937_next());
        obj->timer = speeds[roll + 0x14];
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)tick_store;
        *(u32 *)((u8 *)obj + 0x1AC) = (u32)idle_wander;
    }
    else if (state == 0xB)
    {
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)vertical_step;
    }
    else if (state == 0xC)
    {
        *((s8 *)obj + 0x210) &= -0x21;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)sidestep_drift;
    }
    else if (state == 0xD)
    {
        *((s8 *)obj + 0x210) &= -0x21;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)hop_fall;
    }
}

/* Sets up obj's sprite (animation, facing, flip) for the state it has just entered; see set_state. */
void state_change_hook(struct Obj *parent, struct Obj *obj, u8 state)
{
    u8 *base58 = (u8 *)obj + 0x58; /* homeX/homeY are read through this in state 9 */
    s32 facing4;
    s32 angle;
    s32 dx;
    s32 dy;
    u32 facing8;

    if (state == 0)
    {
        u16 *choices = (u16 *)((u8 *)obj + 0x100);
        s32 pick = rand_below(4, mt19937_next());

        obj->cell->unk20 = choices[pick + 4];
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 0;
        ((struct ModeBits *)&obj->mode)->low3 = 4;
    }
    else if (state == 1)
    {
        /* face the parent's target */
        struct Obj *target;
        s32 targetDx;
        s32 targetDy;

        obj->cell->unk20 = 0x30;
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 0;
        ((struct ModeBits *)&obj->mode)->low3 = 4;
        target = (struct Obj *)parent->tgtA;
        targetDx = target->x - obj->x;
        targetDy = target->y - obj->y;
        if ((targetDx | targetDy) != 0)
        {
            angle = (u16)angle_of_vector16(targetDx, targetDy) + 0x1000;
            facing4 = ((angle >> 13) & 7) >> 1;
        }
        else
        {
            facing4 = 0;
        }
        obj_set_cell_coord((struct FieldObj *)obj, facing4, 0);
    }
    else if (state == 2)
    {
        obj->cell->unk20 = 0x31;
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        obj_load_record((struct RecObj *)obj->cell, 3, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 3)
    {
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        if (obj->moveTargetX >= obj->x)
        {
            ((struct Flags8 *)&obj->cell->flip)->bit6 = 0;
        }
        else
        {
            ((struct Flags8 *)&obj->cell->flip)->bit6 = 1;
        }
        obj_load_record((struct RecObj *)obj->cell, 4, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 4)
    {
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 0;
        obj_load_record((struct RecObj *)obj->cell, 5, 0, (void (*)(void *, s32))0, 0);
        if (obj->moveTargetX >= obj->x)
        {
            ((struct Flags8 *)&obj->cell->flip)->bit6 = 0;
        }
        else
        {
            ((struct Flags8 *)&obj->cell->flip)->bit6 = 1;
        }
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 5)
    {
    }
    else if (state == 6)
    {
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 0;
        obj_load_record((struct RecObj *)obj->cell, 7, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 7)
    {
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        obj_load_record((struct RecObj *)obj->cell, 8, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 8)
    {
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        obj_load_record((struct RecObj *)obj->cell, 9, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 9)
    {
        /* head and face back towards home */
        s32 homeDx = obj->homeX - obj->x;
        s32 homeDy = obj->homeY - obj->y;
        u32 heading;

        if ((homeDx | homeDy) != 0)
        {
            heading = ((u32)(u16)angle_of_vector16(homeDx, homeDy) + 0x10) >> 8;
        }
        else
        {
            heading = 0xFF;
        }
        obj->heading = heading;
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 0;
        ((struct ModeBits *)&obj->mode)->low3 = 4;
        dx = *(s32 *)(base58 + 0x184) - obj->x;
        dy = *(s32 *)(base58 + 0x188) - obj->y;
        if ((dx | dy) != 0)
        {
            angle = (u16)angle_of_vector16(dx, dy) + 0x1000;
            facing4 = ((angle >> 13) & 7) >> 1;
        }
        else
        {
            facing4 = 0;
        }
        obj_set_cell_coord((struct FieldObj *)obj, facing4, 0);
    }
    else if (state == 0xA)
    {
        /* walk animation in the direction of the velocity */
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 0;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        if ((s16)obj->vx | (s16)obj->vy)
        {
            angle = (u16)angle_of_vector16((s16)obj->vx, (s16)obj->vy) + 0x1000;
            facing8 = (angle >> 13) & 7;
        }
        else
        {
            facing8 = -1;
        }
        obj_load_record((struct RecObj *)obj->cell, facing8, -1, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
    else if (state == 0xB)
    {
    }
    else if (state == 0xC)
    {
    }
    else if (state == 0xD)
    {
        obj->cell->unk20 = 0x11;
        ((struct CellBits12 *)&obj->cell->unk12)->mode = 1;
        ((struct ModeBits *)&obj->mode)->low3 = 1;
        obj_load_record((struct RecObj *)obj->cell, 5, 0, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->cell);
    }
}

/* Sets the timer or phase that goes with entering `state` (called from set_state before the behavior
   and state hook run). States 0 and 1 start a timer of 0x50 and 0x41 frames; 2 and 7 set the phase to 1,
   0xD sets it to 0; 4 sets the flag bit 0x10 in flags1D6. The other states have nothing to set. */
void set_state_timers(struct Obj *parent, struct Obj *obj, u8 state)
{
    if (state == 0)
    {
        obj->timer = 0x50;
    }
    else if (state == 1)
    {
        obj->timer = 0x41;
    }
    else if (state == 2)
    {
        obj->phase = 1;
    }
    else if (state == 3)
    {
    }
    else if (state == 4)
    {
        ((struct Flags8 *)&obj->flags1D6)->bit4 = 1;
    }
    else if (state == 5)
    {
    }
    else if (state == 6)
    {
    }
    else if (state == 7)
    {
        obj->phase = 1;
    }
    else if (state == 8)
    {
    }
    else if (state == 9)
    {
    }
    else if (state == 10)
    {
    }
    else if (state == 11)
    {
    }
    else if (state == 12)
    {
    }
    else if (state == 0xD)
    {
        obj->phase = 0;
    }
}

/* Enters `state` on obj: sets its timer or phase for that state (set_state_timers), then runs the
 * behavior's state setup (behavior_set_obj_state) and the state change hook (state_change_hook). */
void set_state(struct Obj *parent, struct Obj *obj, u8 state)
{
    set_state_timers(parent, obj, state);
    behavior_set_obj_state(parent, obj, state);
    state_change_hook(parent, obj, state);
}

/* Returns 1 when other's mirrored hit box (flags 0x24, index 0xA) overlaps the target owner's tgtA
 * object within 0x30 in z above and below, otherwise 0. */
u32 target_in_box(struct Obj *owner, struct Obj *other)
{
    s16 box[8];
    u32 hit;

    obj_box_mirror_to_stack(box, (struct Enemy *)other, 0x24, 0xA);
    hit = boxes_overlap(box, (struct SceneObj *)other, (struct SceneObj *)owner->tgtA, 0x30, 0x30);
    if ((hit << 24) != 0)
    {
        hit = 1;
    }
    return hit;
}

/* Hop straight up and down, one frame (behavior states 4 and 0xB; aim_ahead_step is the hop that also
 * moves x/y): the height (dz) moves by zspeed toward zNextAdj and zspeed drops by stepLen. Once it is
 * falling and back down on the ground (dz <= 0) it lands and goes to state 0xC. */
void vertical_step(struct Obj *parent, struct Obj *obj)
{
    s32 dir;
    s32 absDir;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->zNextAdj - obj->zNext, 4);
    if (dir != 0)
    {
        /* zspeed, signed toward zNextAdj */
        absDir = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dir * dir);
        obj->dz += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * (s16)obj->zspeed, absDir);
    }
    obj->zspeed -= obj->stepLen;
    if ((s16)obj->zspeed < 0 && obj->dz <= 0)
    {
        /* landed */
        obj->dz = 0;
        set_state(parent, obj, 0xC);
    }
}

// Walk state handler: moves the object one step along its velocity. When no steps are left, it sets the
// object back to state 0.
void walk_step_or_restart(struct Obj *parent, struct Obj *obj)
{
    if (!step_pos_xy_plain(obj))
    {
        set_state(parent, obj, 0);
    }
}

/* Makes the enemy's current position its home and starts it wandering: sets flag bit 4, resets its
   record fields, clears flags20D bit 2, saves x/y/z/dz as home, sets state 0 and picks a random index. */
void save_home_and_wander(struct Obj *parent, struct Obj *obj)
{
    u32 flags;

    flags = obj->flags33E;
    flags |= 0x10;
    obj->flags33E = flags;
    reset_record_fields((struct Enemy *)obj);
    ((struct Bit2Byte *)&obj->flags20D)->bit2 = 0;
    obj->homeX = obj->x;
    obj->homeY = obj->y;
    obj->homeZ = obj->z;
    obj->homeDZ = obj->dz;
    set_state(parent, obj, 0);
    obj->altHandler = (u32)run_state_handler;
    obj->index = rand_below(4, mt19937_next());
}
/* Puts an enemy into its idle wait: the wait length comes from the box table entry for its index (byte
   0x50 of the table), its sprite link is cleared, and its handler slot gets tick_store to count the wait
   down. slot[3] keeps the handler that runs after the wait. */
void set_idle_slot(struct Obj *parent, struct Obj *obj, u32 *handlers)
{
    u8 *box = obj->boxTab;

    obj->timer = box[obj->index + 0x50];
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    ((struct Bit2Byte *)&obj->flags20E)->bit2 = 0;
    handlers[0] = (u32)tick_store;
    handlers[3] = handlers[1];
}

/* Starts a vertical move back to the home height: the next z is its current z plus dz, the
 * target is the home z plus home dz, the speed comes from the box table entry for its index,
 * and the state becomes enemy_hop_phase. */
void start_vertical_move(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    u8 *boxTab;

    boxTab = obj->boxTab;
    obj->zNext = obj->z + obj->dz;
    obj->zNextAdj = obj->homeZ + obj->homeDZ;
    obj->zspeed = *(u16 *)(boxTab + obj->index * 2 + 0x44);
    obj->phase = 1;
    slot[0] = (u32)enemy_hop_phase;
}

/* Starts an enemy's drop: its z next is its z plus dz, the z speed comes from the
   table entry for its index, and it moves to the fall state, then the pose-move
   state, once that is done. */
void start_drop_slot(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    u8 *boxTab;

    boxTab = obj->boxTab;
    obj->zNext = obj->z + obj->dz;
    obj->zNextAdj = obj->z + obj->dz - 0x3000;
    obj->zspeed = *(u16 *)(boxTab + obj->index * 2 + 0x44);
    ((struct ModeBits *)&obj->mode)->low3 = 4;
    slot[0] = (u32)behavior_fall_step;
    slot[1] = (u32)enemy_pose_move;
}

/* Falling state step: when the sprite's animation has reached its end (cell unk12 bit 3), mode drops
   to 0. Then dz gets the gravity step (zspeed). Unless flags24 bit 15 or 16 is set, the object keeps
   falling while z + dz stays above zNextAdj; once it reaches that point, slot[0] takes the next state
   from slot[1]. */
void behavior_fall_step(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    s32 dz;

    if (obj->cell->unk12 & 8)
    {
        ((struct ModeBits *)&obj->mode)->low3 = 0;
    }
    dz = obj->dz - (s16)obj->zspeed;
    obj->dz = dz;
    if ((obj->flags24 & 0x18000) == 0)
    {
        if (obj->z + dz > obj->zNextAdj)
        {
            return;
        }
    }
    slot[0] = slot[1];
}

/* One step of an enemy's move in x, y and z. When the sprite is on frame 2 it sets the mode's low 3 bits to 5.
 * Once the move has ended (step_pos_xyz returns 0), the next state becomes enemy_box_reset. */
void step_xyz_or_set_handler(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    if (obj->cell->unk23 == 2)
    {
        ((struct ModeBits *)&obj->mode)->low3 = 5;
    }
    if (!step_pos_xyz(obj))
    {
        slot[0] = (u32)enemy_box_reset;
    }
}

/* Enemy state handler (the one enemy_pick_entry_sprite sets): sets bit 2 of flags20E, makes enemy_tile_move
   the next state and runs it right away. */
void start_handler_acfd(struct Obj *parent, struct Obj *obj, u32 *stateOut)
{
    StateFn fn;
    u32 flags;

    flags = obj->flags20E;
    flags |= 4;
    obj->flags20E = flags;
    fn = (StateFn)enemy_tile_move;
    stateOut[0] = (u32)fn;
    fn(parent, obj, stateOut);
}

/*
 * Puts an enemy back at its home position once its hop is over: clears its mode,
 * takes it off its sprite link, moves it to its home x, y and z (z plus the home dz),
 * and makes hit_active_entry the next state.
 */
void reset_to_home(struct Obj *parent, struct Obj *obj, u32 *slot)
{
    ((struct ModeBits *)&obj->mode)->low3 = 0;
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj_set_or_add_pos((struct FieldObj *)obj, obj->homeX, obj->homeY, obj->homeZ + obj->homeDZ, 0, 0);
    slot[0] = (u32)hit_active_entry;
}

struct Bits1D8
{
    u8 lo : 2;
    u8 b2 : 1;
    u8 rest : 5;
};


/* Enemy mode 36: the enemy takes its current position as its home (homeX/Y/Z, and homeDZ from dz), clears bit 4 of
 * unk33E, and then runs with run_state_handler, its handler at 0x1A0 being reset_to_home (back to that home). */
void entity_mode_36(struct Enemy *parent, struct Enemy *obj)
{
    ((struct Bits33E *)&obj->unk33E)->b4 = 0;
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->homeZ = obj->posZ;
    obj->homeDZ = obj->unk18;
    obj->unk198 = (EnemyFn)run_state_handler;
    obj->unk1A0[0] = reset_to_home;
    obj->unk1A0[1] = 0;
}

/* One move step, then one z step. On a cell of type 2 the enemy's mode is set to 5 first. When the
   z step is finished, clears the 1D8 flag and hands the enemy to start_fall_to_target. */
void advance_and_step_z(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (((struct Cell *)obj->sprite)->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    advance_move((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target;
    }
}

/* Falling enemy: applies one frame of gravity (dz loses unk2DC), clears the cell's flag bit when the cell has it, and on the way down picks the next state: when a partner or entry box is set, seek it, otherwise wander; once it reaches the ground (unk2D4), go to fall_landing_state. */
void fall_landing(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    s32 unused[4];

    if (((struct Cell *)obj->sprite)->unk12 & 8)
        ((struct BitsMode *)&obj->unk214)->low = 0;
    obj->unk18 -= obj->unk2DC;
    if (*(u32 *)&obj->unk24 & 0x18000)
    {
        if (entry_box_check((struct Owner *)parent, obj))
            *handlerSlot = (u32)enemy_seek_partner_axis_alt;
        else
            *handlerSlot = (u32)start_axis_wander;
    }
    else if (obj->posZ + obj->unk18 <= obj->unk2D4)
        *handlerSlot = (u32)fall_landing_state;
}

/* One walking step in x, y and z. On a type-2 cell whose counter (unk2A) has reached its limit (unk20), the
 * enemy's mode goes to 5. When the z step is finished, the handler switches to enemy_start_fall_alt. */
void walk_step_z(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (((struct Cell *)obj->sprite)->unk23 == 2)
    {
        if (((struct Cell *)obj->sprite)->unk2A <= ((struct Cell *)obj->sprite)->unk20)
        {
            ((struct BitsMode *)&obj->unk214)->low = 5;
        }
    }
    step_pos_xy_c((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall_alt;
    }
}

/* Starts a wander along one axis: the enemy wanders to the edge (0x40 steps, distance 0x200), starts an
 * axis move to height 0x6C00, sets its mode to 4, clears bit 0 and sets bit 1 of unk1D6, and then
 * hands over to walk_step_z. */
void start_axis_wander(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge((struct Obj *)obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
    ((struct BitsMode *)&obj->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&obj->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z;
}

/* Idle setup for a child enemy under parent: sets bit 4 of unk33E, loads record fields 0 and the
 * hit-box words, clears byte 0x23 and sets byte 0x20 (to 0x20) of the struct at unk294, then installs
 * enemy_check_owner_box and start_axis_wander as its handlers (0x198 and 0x1A0). */
void setup_idle_handlers(struct Enemy *parent, struct Enemy *obj)
{
    u8 *p = (u8 *)obj;
    s32 flags;

    flags = *(p + 0x33E);
    flags |= 0x10;
    *(p + 0x33E) = flags;
    load_record_fields(obj, 0);
    load_hit_box_words(obj, 0);
    *(*(u8 **)(p + 0x294) + 0x23) = 0;
    *(*(u8 **)(p + 0x294) + 0x20) = 0x20;
    *(u32 *)(p + 0x198) = (u32)enemy_check_owner_box;
    *(u32 *)(p + 0x1A0) = (u32)start_axis_wander;
}

/* The advance_and_step_z walk state with the alt fall: on a type-2 cell its mode goes to 5, then it
 * advances and steps z. When the z step is done it clears bit 2 of unk1D8 and switches the handler
 * to start_fall_to_target_alt. */
void advance_and_step_z_alt(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (((struct Cell *)obj->sprite)->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    advance_move((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target_alt;
    }
}

/* Fall sub-state: lowers the enemy's height by its fall speed (unk2DC) each frame. If it hits
 * something (unk24 bits 15-16), it seeks the active partner along an axis when unk1D8 bits 0 and 1
 * are both set and there is one, or else wanders again (start_axis_wander_alt). Otherwise, once it
 * reaches the landing height unk2D4, it lands (fall_landing_active_state). */
void fall_landing_active(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct
    {
        s16 box[8];
        u8 idx;
    } local;
    s32 height;

    if (((struct Cell *)obj->sprite)->unk12 & 8)
    {
        ((struct BitsMode *)&obj->unk214)->low = 0;
    }
    height = obj->unk18 - obj->unk2DC;
    obj->unk18 = height;
    if (*(u32 *)&obj->unk24 & 0x18000)
    {
        if ((obj->unk1D8 << 31) != 0 && (s32)(obj->unk1D8 << 30) < 0
            && (find_active_entry((u8 *)parent, &local.idx) << 24))
        {
            *handlerSlot = (u32)enemy_seek_partner_axis;
        }
        else
        {
            *handlerSlot = (u32)start_axis_wander_alt;
        }
    }
    else if (obj->posZ + height <= obj->unk2D4)
    {
        *handlerSlot = (u32)fall_landing_active_state;
    }
}

/* One walking step in x, y and z. On a type-2 cell the enemy's mode goes to 5 first. When the z step
 * is finished, the handler switches to enemy_start_fall. Like walk_step_z, without the counter check. */
void walk_step_z_plain(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    if (((struct Cell *)obj->sprite)->unk23 == 2)
    {
        ((struct BitsMode *)&obj->unk214)->low = 5;
    }
    step_pos_xy_c((struct Obj *)obj);
    if ((step_z((struct Obj *)obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall;
    }
}

/* Alternate of start_axis_wander: wanders to a box edge, starts an axis move at
   speed 0x6C00, sets the enemy's mode to 4, sets flag bit 1 (clearing bit 0) and
   hands over to walk_step_z_plain. */
void start_axis_wander_alt(struct Enemy *parent, struct Enemy *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge((struct Obj *)obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
    ((struct BitsMode *)&obj->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&obj->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z_plain;
}

/* Resets an enemy into the run state: sets bit 4 of unk33E, resets its record fields, clears unk1D4,
 * and installs run_state_handler with enemy_move_axis as the next-state slot. */
void reset_phase_handlers(struct Enemy *parent, struct Enemy *obj)
{
    u8 *bytes = (u8 *)obj;
    s32 flags;

    flags = *(bytes + 0x33E);
    flags |= 0x10;
    *(bytes + 0x33E) = flags;
    reset_record_fields(obj);
    *(u16 *)(bytes + 0x1D4) = 0;
    *(u32 *)(bytes + 0x198) = (u32)run_state_handler;
    *(u32 *)(bytes + 0x1A0) = (u32)enemy_move_axis;
}

struct Seq212
{
    u16 lo7 : 7;
    u16 active : 2;
    u16 rest : 7;
};

struct VtblEntry
{
    s16 off;
    u8 filler2[2];
    u32 fn;
};

struct Vtbl80
{
    s16 off;
    u8 filler2[2];
    void (*fn)(void *, u32);
};

struct CellMode12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};
extern u8 gUnk_02000001[];

/* If owner has an active entry, builds ent's hit box (size 0x22) and checks whether that entry's
 * partner lies inside it, with the box's vertical band centred on ent's height (in 1/256 px, +-0x20).
 * On a hit, *out is set to enemy_pick_entry_sprite. */
void hit_active_entry(struct Enemy *owner, struct Enemy *ent, u32 *out)
{
    s16 box[8];
    u8 idx;
    struct Enemy *partner;
    s32 z;

    if ((u8)find_active_entry((u8 *)owner, &idx))
    {
        partner = *(struct Enemy **)((u8 *)owner + idx * 4 + 0x28);
        obj_box_to_stack(box, ent, 0x22, 0);
        z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posZ + ent->unk18, 0x100);
        if (point_in_box(box, (struct SceneObj *)partner, (z * 0x10000 + 0x200000) >> 16, (z * 0x10000 - 0x200000) >> 16))
        {
            *out = (u32)enemy_pick_entry_sprite;
        }
    }
}

/* Starts a fall: remembers the enemy's current height (posZ + dz) as the fall's start, aims it at the
 * parent's target height, sets the fall speed to 0x300 and the mode to 4, clears the 1D6 flag bits and
 * hands the next frame to fall_landing_check_1d8. */
void start_fall_to_target(struct Enemy *parent, struct Enemy *obj, u32 *stateOut)
{
    struct BitsFlag1D6 *bits;

    obj->unk2C4 = obj->posZ + obj->unk18;
    obj->unk2D4 = parent->unk200->posZ + parent->unk200->unk18;
    obj->unk2DC = 0x300;
    ((struct BitsMode *)&obj->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&obj->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *stateOut = (u32)fall_landing_check_1d8;
}

/* Enemy state: clears "lined up" (unk1D6 bit 0), sets "moving" (bit 1), and makes fall_landing_entry
 * the next state. */
void fall_landing_state(struct Enemy *parent, struct Enemy *obj, u32 *nextState)
{
    struct BitsFlag1D6 *bits = (struct BitsFlag1D6 *)&obj->unk1D6;

    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_entry;
}

// Starts a fall toward the parent's target: stores the start height (own posZ + dz) and the
// target's height (parent->unk200), sets the fall speed to 0x300, switches the mode to 4 and
// hands the state over to fall_landing_check_1d8_alt.
void start_fall_to_target_alt(struct Enemy *parent, struct Enemy *ent, u32 *nextState)
{
    struct BitsFlag1D6 *bits;

    ent->unk2C4 = ent->posZ + ent->unk18;
    ent->unk2D4 = parent->unk200->posZ + parent->unk200->unk18;
    ent->unk2DC = 0x300;
    ((struct BitsMode *)&ent->unk214)->low = 4;
    bits = (struct BitsFlag1D6 *)&ent->unk1D6;
    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_check_1d8_alt;
}

/* Landing is done: clears "lined up" (1D6 bit 0), sets "moving" (bit 1), and makes fall_landing_pick_1d8
 * the next state. */
void fall_landing_active_state(struct Enemy *parent, struct Enemy *ent, u32 *nextState)
{
    struct BitsFlag1D6 *bits = (struct BitsFlag1D6 *)&ent->unk1D6;

    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_pick_1d8;
}

/*
 * Falling step: applies the vertical speed (dz, minus unk2DC) and, unless the object is on the
 * ground (flags 0x18000 clear and posZ + dz still above unk2D4), picks its next function from the
 * low two bits of unk1D8: enemy_seek_partner_axis_alt when both are set, otherwise start_axis_wander.
 */
void fall_landing_check_1d8(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    s32 dz;

    if (((struct Cell *)obj->sprite)->unk12 & 8)
    {
        ((struct BitsMode *)&obj->unk214)->low = 0;
    }
    dz = obj->unk18 - obj->unk2DC;
    obj->unk18 = dz;
    if (!(*(u32 *)&obj->unk24 & 0x18000) && obj->posZ + dz > obj->unk2D4)
    {
        return;
    }
    if ((obj->unk1D8 << 31) != 0)
    {
        if ((s32)(obj->unk1D8 << 30) < 0)
        {
            *slot = (u32)enemy_seek_partner_axis_alt;
        }
        else
        {
            *slot = (u32)start_axis_wander;
        }
    }
    else
    {
        *slot = (u32)start_axis_wander;
    }
}

/* AI handler while the enemy falls (dz drops by unk2DC each frame). It lands once unk24 has a bit of
 * 0x18000 set, or once it is no more than 0x2D pixels above the owner's active hero; it then chases
 * that hero if it is in its sensor box (entry_box_check) or else wanders. With no active hero it
 * clears its hero-in-area flag (unk1D8 bit 0) and keeps falling. */
void fall_landing_entry(struct Enemy *owner, struct Enemy *obj, u32 *nextHandler)
{
    u8 heroIdx;
    struct Enemy *hero;

    obj->unk18 = obj->unk18 - obj->unk2DC;
    if (*(u32 *)&obj->unk24 & 0x18000)
    {
        if ((u8)entry_box_check((struct Owner *)owner, obj))
        {
            *nextHandler = (u32)enemy_seek_partner_axis_alt;
        }
        else
        {
            *nextHandler = (u32)start_axis_wander;
        }
        return;
    }
    if (!(u8)find_active_entry((u8 *)owner, &heroIdx))
    {
        ((struct Flags8 *)&obj->unk1D8)->bit0 = 0;
        return;
    }
    hero = *(struct Enemy **)((u8 *)owner + heroIdx * 4 + 0x28); /* owner->unk28[heroIdx] */
    if (obj->posZ + obj->unk18 > hero->posZ + hero->unk18 + 0x2D00)
    {
        return;
    }
    if ((u8)entry_box_check((struct Owner *)owner, obj))
    {
        *nextHandler = (u32)enemy_seek_partner_axis_alt;
    }
    else
    {
        *nextHandler = (u32)start_axis_wander;
    }
}

/* Landing check of a falling enemy (the _alt variant of fall_landing_check_1d8): applies one frame of
 * gravity (dz loses unk2DC) and clears the cell's flag bit when the cell has it. Once the enemy has
 * reached its floor (unk2D4), it picks the next state: chase its partner (enemy_seek_partner_axis) when
 * unk1D8 bits 0 and 1 are both set, otherwise wander (start_axis_wander_alt). */
void fall_landing_check_1d8_alt(struct Enemy *parent, struct Enemy *ent, u32 *stateOut)
{
    s32 dz;

    if (((struct Cell *)ent->sprite)->unk12 & 8)
    {
        ((struct BitsMode *)&ent->unk214)->low = 0;
    }
    dz = ent->unk18 - ent->unk2DC;
    ent->unk18 = dz;
    if (!(*(u32 *)&ent->unk24 & 0x18000) && ent->posZ + dz > ent->unk2D4)
    {
        return;
    }
    if ((ent->unk1D8 << 31) != 0)
    {
        if ((s32)(ent->unk1D8 << 30) < 0)
        {
            *stateOut = (u32)enemy_seek_partner_axis;
        }
        else
        {
            *stateOut = (u32)start_axis_wander_alt;
        }
    }
    else
    {
        *stateOut = (u32)start_axis_wander_alt;
    }
}

/* Snaps the object linked to ent (its unk344) onto ent's position, and sets the link flags it needs
   to be carried along with ent. */
void snap_to_linked(struct Enemy *ent)
{
    struct Enemy *linked;

    linked = ent->body;
    obj_set_or_add_pos((struct FieldObj *)linked, ent->posX, ent->posY, ent->posZ, 0, 0);
    ((struct Flags8 *)&linked->unk20E)->bit2 = 0;
    ((struct Flags8 *)&linked->unk20D)->bit3 = 1;
    ((struct Flags8 *)&linked->unk20D)->bit2 = 0;
    ((struct Flags8 *)&linked->unk20D)->bit5 = 0;
    ((struct Flags8 *)&linked->unk20D)->bit6 = 0;
    *(u32 *)((u8 *)linked + 0x20C) = (*(u32 *)((u8 *)linked + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        u8 *p = &linked->unk20F;
        *p = *p | 4;
    }
}

extern const u8 gFrameAttrTable[];
/* Enemy AI step: starts a random walk. wander_to_edge picks a direction that keeps the enemy inside its
   bounds, with a walk distance from the two at 0x130 and a speed from the four at 0x100; cell->unk20 gets
   one of the four values at 0x108. The sprite frame follows the facing (gFrameAttrTable), unk2 becomes
   the direction of travel (angle >> 8, 0xFF when standing still), and the next step is
   entry_overlap_or_zone. */
void random_cell_walk(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    u8 *params;
    u8 frame;
    u32 angle;
    u16 *vx;
    u16 *vy;
    u16 vxValue;

    params = (u8 *)obj + 0x100;
    {
        register u16 distance asm("r4") = ((u16 *)(params + 0x30))[rand_below(2, mt19937_next())];

        wander_to_edge((struct Obj *)obj, distance, ((s16 *)params)[rand_below(4, mt19937_next())]);
    }
    ((struct Cell *)obj->sprite)->unk20 = ((u16 *)(params + 8))[rand_below(4, mt19937_next())];
    /* facing (low 3 bits of unk24) and bits 2-3 of unk216 pick the frame */
    frame = gFrameAttrTable[((((u32)obj->unk216 << 28) >> 30) << 4) + (((u32)obj->unk24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)obj, frame, 0);
    ((struct BitsMode *)&obj->unk214)->low = 3;
    vx = &obj->vx;
    vy = &obj->vy;
    vxValue = *vx;
    if (vxValue | *vy)
    {
        angle = (u16)angle_of_vector16(obj->vx, obj->vy);
        obj->unk2 = (angle + 0x10) >> 8;
    }
    else
    {
        obj->unk2 = 0xFF;
    }
    *slot = (u32)entry_overlap_or_zone;
}

/* Enemy AI step while walking (set by random_cell_walk). If the owner's active entry (a hero)
   overlaps the enemy's reach box (six s8 values at rec + 0x28, in 16ths), the enemy turns to
   face it (face_entry). Otherwise, once the walk step is done (step_pos_xy_c returns 0), it aims
   at the entry if it is inside a zone, else picks a new random walk. */
void entry_overlap_or_zone(struct Enemy *owner, struct Enemy *obj, u32 *slot)
{
    s16 box[8];
    u8 idx;
    struct Enemy *target;
    struct Record **paramsPtr;
    u8 *params;

    paramsPtr = &obj->rec;
    if ((u8)find_active_entry((u8 *)owner, &idx))
    {
        target = *(struct Enemy **)((u8 *)owner + idx * 4 + 0x28);
        params = (u8 *)*paramsPtr;
        {
            s32 v = params[0x28];
            box[0] = (s8)v << 4;
        }
        box[2] = (s8)params[0x29] << 4;
        box[4] = (s8)params[0x2A] << 4;
        box[1] = (s8)params[0x2B] << 4;
        box[3] = (s8)params[0x2C] << 4;
        box[5] = (s8)params[0x2D] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)obj, (struct SceneObj *)target, box[4], box[5]))
        {
            *slot = (u32)face_entry;
            return;
        }
    }
    if ((u8)step_pos_xy_c((struct Obj *)obj))
    {
        return;
    }
    if (zone_point_code((struct Obj *)owner, (struct Obj *)obj, 0) != -1)
    {
        *slot = (u32)aim_at_entry_move;
    }
    else
    {
        *slot = (u32)random_cell_walk;
    }
}

/* Enemy AI step: aims the walk at the entry (the hero it is tracking). Unless the collision
 * flags at motion+0x17E (bits 2-3) make it pick an axis at random, it moves along the axis on
 * which the entry is farther away, halfway there. The walk speed comes from the table at
 * motion+0x158, the sprite frame and the direction of travel follow, and the next step is
 * entry_overlap_flags_zone. */
void aim_at_entry_move(struct Enemy *owner, struct Enemy *obj, u32 *slot)
{
    u8 *motion;
    u8 *params;
    u8 entryIdx;
    struct Enemy *target;
    s32 aimX;
    s32 aimY;
    s32 absDx;
    s32 absDy;
    u32 seed;
    u8 frame;
    u16 *vx;
    u16 *vy;
    u16 vxValue;
    u8 one = 1;

    motion = (u8 *)obj + 0x58;
    params = (u8 *)obj + 0x100;
    entryIdx = (u8)find_active_entry((u8 *)owner, &entryIdx) ? entryIdx : ((u32)owner->unk208 << 30) >> 31;
    target = *(struct Enemy **)((u8 *)owner + entryIdx * 4 + 0x28);
    if (*(motion + 0x17E) & 0xC)
    {
        seed = mt19937_next();
        if (rand_below(10000, seed) & 1)
        {
            aimX = obj->posX;
            aimY = target->posY;
        }
        else
        {
            aimX = target->posX;
            aimY = obj->posY;
        }
        aimX -= obj->posX;
        aimY -= obj->posY;
    }
    else
    {
        absDx = target->posX - obj->posX;
        if (absDx < 0)
        {
            absDx = -absDx;
        }
        absDy = target->posY - obj->posY;
        if (absDy < 0)
        {
            absDy = -absDy;
        }
        if (absDx >= absDy)
        {
            aimX = target->posX;
            aimY = obj->posY;
        }
        else
        {
            aimX = obj->posX;
            aimY = target->posY;
        }
        aimX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(aimX - obj->posX, 2);
        aimY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(aimY - obj->posY, 2);
    }
    ((struct Flags8 *)(motion + 0x17E))->bit2 = 0;
    ((struct Flags8 *)(motion + 0x17E))->bit3 = 0;
    start_move_to((struct Obj *)obj, aimX, aimY, ((u16 *)(*(u8 **)(motion + 0x158) + 0x22))[rand_below(2, mt19937_next())], one);
    ((struct Cell *)obj->sprite)->unk20 = ((u16 *)(params + 8))[rand_below(4, mt19937_next())];
    frame = gFrameAttrTable[((((u32)obj->unk216 << 28) >> 30) << 4) + (((u32)obj->unk24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)obj, frame, 0);
    ((struct BitsMode *)&obj->unk214)->low = 3;
    vx = (u16 *)&obj->vx;
    vy = (u16 *)&obj->vy;
    vxValue = *vx;
    obj->unk2 = (vxValue | *vy) ? ((u16)angle_of_vector16(obj->vx, obj->vy) + 0x10) >> 8 : 0xFF;
    *slot = (u32)entry_overlap_flags_zone;
}

/* Enemy AI step while walking. If the owner's active entry (a hero) overlaps the enemy's reach box
   (six s8 values at rec + 0x28, in 16ths), it clears unk20D bit 2 and turns to face it
   (face_entry). Otherwise the collision bits at byte 0x4D (bits 3-6) are latched into unk1D6
   bits 2/3; either one set picks a new random walk. When the walk step is done
   (step_pos_xy_plain returns 0), it aims at the entry if it is inside a zone, else walks again. */
void entry_overlap_flags_zone(struct Enemy *owner, struct Enemy *obj, u32 *slot)
{
    s16 box[8];
    u8 idx;
    struct Enemy *target;
    u8 *base; /* base + 0x17E is obj->unk1D6 */
    u8 *params;

    base = (u8 *)obj + 0x58;
    if ((u8)find_active_entry((u8 *)owner, &idx))
    {
        target = *(struct Enemy **)((u8 *)owner + idx * 4 + 0x28);
        params = (u8 *)obj->rec;
        {
            s32 v = params[0x28];
            box[0] = (s8)v << 4;
        }
        box[2] = (s8)params[0x29] << 4;
        box[4] = (s8)params[0x2A] << 4;
        box[1] = (s8)params[0x2B] << 4;
        box[3] = (s8)params[0x2C] << 4;
        box[5] = (s8)params[0x2D] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)obj, (struct SceneObj *)target, box[4], box[5]))
        {
            ((struct Flags8 *)&obj->unk20D)->bit2 = 0;
            *slot = (u32)face_entry;
            return;
        }
    }
    if ((((u32)*(u8 *)((u8 *)obj + 0x4D) << 25) >> 28) & 0xA)
    {
        ((struct Flags8 *)(base + 0x17E))->bit2 = 1;
    }
    if ((((u32)*(u8 *)((u8 *)obj + 0x4D) << 25) >> 28) & 5)
    {
        ((struct Flags8 *)(base + 0x17E))->bit3 = 1;
    }
    if (*(base + 0x17E) & 0xC)
    {
        *slot = (u32)random_cell_walk;
        return;
    }
    if ((u8)step_pos_xy_plain((struct Obj *)obj))
    {
        return;
    }
    if (zone_point_code((struct Obj *)owner, (struct Obj *)obj, 0) != -1)
    {
        *slot = (u32)aim_at_entry_move;
    }
    else
    {
        *slot = (u32)random_cell_walk;
    }
}

/* Makes obj face its target entry: the owner picks which entry to follow, the facing
 * is the larger axis of the offset to it (bits 0-2 of unk24), obj is centred on that
 * facing's cell, and its angle is set toward the target. Then the state machine moves to
 * ai_face_target_tick. */
void face_entry(struct Enemy *owner, struct Enemy *obj, u32 *nextHandler)
{
    struct Enemy *target;
    u8 *beh;
    u8 targetIdx;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    s32 dir;
    u8 *facing;
    u32 cell;

    beh = (u8 *)obj + 0x58;
    targetIdx = (u8)find_active_entry((u8 *)owner, &targetIdx) ? targetIdx : ((u32)owner->unk208 << 30) >> 31;
    target = *(struct Enemy **)((u8 *)owner + targetIdx * 4 + 0x28);
    flags_obj_set_mode((struct FieldObj *)obj, 0x28);
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    absDx = dx;
    if (absDx < 0)
    {
        absDx = -absDx;
    }
    absDy = dy;
    if (absDy < 0)
    {
        absDy = -absDy;
    }
    if (absDx > absDy)
    {
        dir = 2;
        if (dx < 0)
        {
            dir = 6;
        }
        ((struct BitsMode *)&obj->unk24)->low = dir;
        facing = (u8 *)&obj->unk24;
    }
    else
    {
        dir = (~dy >> 31) & 4;
        ((struct BitsMode *)&obj->unk24)->low = dir;
        facing = (u8 *)&obj->unk24;
    }
    cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)*facing << 29) >> 29, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell + 4, 0);
    ((struct BitsMode *)&obj->unk214)->low = 1;
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    obj->unk2 = (dx | dy) != 0 ? ((u16)angle_of_vector16(dx, dy) + 0x10) >> 8 : 0xFF;
    *(u16 *)(beh + 0x17A) = 6;
    *(u16 *)(beh + 0x17C) = 4;
    *nextHandler = (u32)ai_face_target_tick;
}

/*
 * AI step of an enemy that faces and chases its target. The target is the leader's active child
 * (leader->unk208), found through the leader's slot table. While the enemy is idle it turns to face
 * the target (the facing bits sit in its jump field, bit 2 for a vertical facing). When it is
 * ready to act it waits a random number of frames, rolls between a long and a short wait, then
 * either dashes or hops (*nextAi is set to the next AI step).
 */
void ai_face_target_tick(struct Enemy *leader, struct Enemy *obj, u32 *nextAi)
{
    struct Enemy *target;
    u8 *ai;
    u8 targetIdx;
    s32 dx;
    s32 dy;
    s32 adx;
    s32 ady;
    s32 facing;
    u8 *facingBits;
    u8 *aiParams;
    u32 roll;
    s32 wait;

    ai = (u8 *)obj + 0x58;
    targetIdx = (u8)find_active_entry((u8 *)leader, &targetIdx) ? targetIdx : ((u32)leader->unk208 << 30) >> 31;
    target = *(struct Enemy **)((u8 *)leader + targetIdx * 4 + 0x28);
    if (*(u16 *)(ai + 0x17C) != 0xC)
    {
        dx = target->posX - obj->posX;
        dy = target->posY - obj->posY;
        adx = dx;
        if (adx < 0)
        {
            adx = -adx;
        }
        ady = dy;
        if (ady < 0)
        {
            ady = -ady;
        }
        if (adx > ady)
        {
            facing = 2;
            if (dx < 0)
            {
                facing = 6;
            }
            ((struct BitsMode *)&obj->unk24)->low = facing;
            facingBits = (u8 *)&obj->unk24;
        }
        else
        {
            facing = (~dy >> 31) & 4;
            ((struct BitsMode *)&obj->unk24)->low = facing;
            facingBits = (u8 *)&obj->unk24;
        }
        ((struct BitsMode *)((u8 *)obj + 0x4C))->low = ((u32)*facingBits << 29) >> 29;
    }
    if (*(u16 *)(ai + 0x17C) == 4 && ((struct Cell *)obj->sprite)->unk23 == 1 && ((struct Cell *)obj->sprite)->unk2A <= ((struct Cell *)obj->sprite)->unk20)
    {
        roll = rand_below(100, mt19937_next());
        aiParams = *(u8 **)(ai + 0x158);
        if (roll < (s8)aiParams[0x34])
        {
            wait = (s8)aiParams[0x37];
            *(u16 *)(ai + 0x17A) = wait;
            *(u16 *)(ai + 0x178) = wait;
        }
        else
        {
            wait = (s8)aiParams[0x36];
            *(u16 *)(ai + 0x17A) = wait;
            *(u16 *)(ai + 0x178) = wait;
        }
        obj_set_cell_coord((struct FieldObj *)obj, MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)obj->unk24 << 29) >> 29, 2) + 8, 0);
        ((struct Cell *)obj->sprite)->unk20 = (*(u8 **)(ai + 0x158) + 0x2E)[rand_below(2, mt19937_next())];
        *(u16 *)(ai + 0x17C) = 8;
    }
    else if ((((struct Cell *)obj->sprite)->unk12 & 8) && *(u16 *)(ai + 0x17C) == 8)
    {
        if (--*(u16 *)(ai + 0x17A) == 0)
        {
            if (*(u16 *)(ai + 0x178) == (s8)(*(u8 **)(ai + 0x158))[0x37])
            {
                ((struct Cell *)obj->sprite)->unk21 = 0xC;
                obj_load_record((struct RecObj *)(struct Cell *)obj->sprite, ((struct Cell *)obj->sprite)->unk21, -1, (void (*)(void *, s32))0, 0);
                *(u16 *)(ai + 0x17C) = 0xC;
            }
            else
            {
                obj_set_cell_coord((struct FieldObj *)obj, MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)obj->unk24 << 29) >> 29, 2) + 0xC, 0);
                *(u16 *)(ai + 0x17C) = 0xC;
            }
        }
    }
    else if (((struct Cell *)obj->sprite)->unk21 != 0xC && *(u16 *)(ai + 0x17C) == 0xC && ((struct Cell *)obj->sprite)->unk23 == 1 && ((struct Cell *)obj->sprite)->unk2A <= ((struct Cell *)obj->sprite)->unk20)
    {
        ((struct CellMode12 *)&((struct Cell *)obj->sprite)->unk12)->mode = 1;
        *nextAi = (u32)ai_start_dash;
    }
    else if (((struct Cell *)obj->sprite)->unk21 == 0xC && *(u16 *)(ai + 0x17C) == 0xC && ((struct Cell *)obj->sprite)->unk23 == 2 && ((struct Cell *)obj->sprite)->unk2A <= ((struct Cell *)obj->sprite)->unk20)
    {
        *nextAi = (u32)ai_start_hop;
    }
}

/* Launches obj's child object (obj->unk344) in obj's facing direction: gives it a speed picked at
 * random from obj's table, places it in front of obj, then hands over to ai_dash_step, which moves
 * it until it hits something. */
void ai_start_dash(struct Enemy *unused, struct Enemy *obj, u32 *slot)
{
    struct Enemy *child;
    u8 dir;
    u16 speed;
    s32 pick;
    s32 x;
    s32 y;
    s32 z;
    s32 pad[4];

    child = obj->body;
    /* facing (low 3 bits of unk24) to one of four directions: 0 up, 1 right, 2 down, 3 left */
    dir = gFrameAttrTable[((((u32)obj->unk216 << 28) >> 30) << 4) + (((u32)obj->unk24 << 29) >> 29) + 8];
    pick = rand_below(2, mt19937_next());
    speed = ((u16 *)((u8 *)obj->rec + 0x30))[pick];
    ((struct Flags8 *)&obj->unk20D)->bit2 = 0;
    switch (dir)
    {
    case 0:
        child->vx = dir;
        child->vy = -speed;
        break;
    case 1:
        child->vx = speed;
        child->vy = 0;
        break;
    case 2:
        child->vx = 0;
        child->vy = speed;
        break;
    case 3:
        child->vx = -speed;
        child->vy = 0;
        break;
    default:
        return;
    }
    obj_set_active((struct FieldObj *)child, 1);
    obj_set_sprite_link((struct FieldObj *)child, 1);
    x = obj->posX;
    y = obj->posY;
    switch (dir)
    {
    case 0:
        y = y - 0x100;
        break;
    case 1:
        x = x + 0x1500;
        break;
    case 2:
        y = y + 0x800;
        break;
    case 3:
        x = x - 0x1500;
        break;
    }
    z = obj->posZ + 0x600;
    z += obj->unk18;
    obj_set_or_add_pos((struct FieldObj *)child, x, y, z, 1, 0);
    child->unk272[3] = 0x800;
    child->unk272[0] = 0x800;
    child->unk272[4] = 0x800;
    child->unk272[1] = 0x800;
    child->unk272[5] = 0x800;
    child->unk272[2] = 0x800;
    obj_load_record((struct RecObj *)(struct Cell *)child->sprite, 0xD, -1, (void (*)(void *, s32))0, 0);
    ((struct CellMode12 *)&((struct Cell *)obj->sprite)->unk12)->mode = 1;
    *slot = (u32)ai_dash_step;
}
/* AI state after ai_start_dash: moves obj's projectile (obj->unk344) by its speed each frame
 * (obj's state bits clear once obj's cell flags the end of its animation). When the projectile is
 * hidden, its hit check (method at +0x68 of its class) reports a hit, it is flagged in unk24 or it
 * leaves the active layers, it is hidden and unlinked, obj's unk20D bit 2 is set and the AI goes
 * on to the next state (slot[1]). */
void ai_dash_step(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    struct Enemy *shot;
    struct VtblEntry *method;
    u8 hit;

    shot = obj->body;
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unk282, 2); /* result unused */
    if (((struct Cell *)obj->sprite)->unk12 & 8)
    {
        ((struct BitsMode *)&obj->unk214)->low = 0;
    }
    shot->posX += shot->vx;
    shot->posY += shot->vy;
    if (!(shot->unk216 & 0x20))
    {
        method = (struct VtblEntry *)((u8 *)shot->methods + 0x68);
        hit = ((u8 (*)(void *))method->fn)((u8 *)shot + method->off);
        /* 0x20C: the layers it is on */
        if (!hit && !(*(u32 *)&shot->unk24 & 0x18000) && (*(u32 *)((u8 *)shot + 0x20C) & (u32)gUnk_02000001) == (u32)gUnk_02000001)
        {
            return;
        }
    }
    ((struct Flags8 *)&obj->unk20D)->bit2 = 1;
    obj_set_active((struct FieldObj *)shot, 0);
    obj_set_sprite_link((struct FieldObj *)shot, 0);
    *slot = slot[1];
}

/* AI state: launches obj's projectile (obj->unk344) straight up. It is shown and linked, placed 3 px
 * in front of obj (behind when obj's cell is flipped) and 0x19 above it, given a rise speed picked at
 * random from obj's parameter table (u16s at +0x38) and record 0xE; obj's cell plays mode 1 and
 * ai_airborne follows the projectile from there. */
void ai_start_hop(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    struct Enemy *shot;
    u8 *body;
    u8 *params;
    s32 roll;
    s32 offsetX;
    s32 x;
    s32 y;
    s32 z;

    body = (u8 *)obj + 0x58;
    shot = obj->body;
    ((struct Flags8 *)&obj->unk20D)->bit2 = 0;
    obj_set_active((struct FieldObj *)shot, 1);
    obj_set_sprite_link((struct FieldObj *)shot, 1);
    if (((struct Cell *)obj->sprite)->flip & 0x40)
    {
        offsetX = -0x300;
        x = obj->posX + offsetX;
    }
    else
    {
        offsetX = 0x300;
        x = obj->posX + offsetX;
    }
    y = obj->posY;
    z = obj->posZ + 0x1900;
    z += obj->unk18;
    obj_set_or_add_pos((struct FieldObj *)shot, x, y, z, 1, 0);
    shot->unk272[3] = 0x1000;
    shot->unk272[0] = 0x1000;
    shot->unk272[4] = 0xA00;
    shot->unk272[1] = 0xA00;
    shot->unk272[5] = 0x800;
    shot->unk272[2] = 0x800;
    roll = rand_below(2, mt19937_next());
    params = *(u8 **)(body + 0x158);
    shot->unk2DC = ((u16 *)(params + 0x38))[roll];
    ((struct CellMode12 *)&((struct Cell *)obj->sprite)->unk12)->mode = 1;
    obj_load_record((struct RecObj *)(struct Cell *)shot->sprite, 0xE, -1, (void (*)(void *, s32))0, 0);
    ((struct Flags8 *)&obj->unk20E)->bit2 = 1;
    *slot = (u32)ai_airborne;
}

/* AI state after ai_start_hop: obj's projectile (obj->unk344) rises by its unk2DC each frame, and
 * obj's cell gets state 6 once its timer runs out. When the projectile is gone (hidden, flagged in
 * byte 0x25, off the active layers, 0xF0 above the higher of the two heroes, or off screen
 * vertically), it is unlinked, a random wait from obj's parameter table (u8s at +0x3C) is set, and
 * after the wait ai_leap_to_target drops it on a hero. */
void ai_airborne(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    struct Enemy *shot;
    struct Enemy *heroA;
    struct Enemy *heroB;
    struct Enemy *higher;
    struct Cell *cell;
    u8 *body;
    u8 *params;
    s32 heroAZ;
    s32 heroBZ;
    s32 timer;
    s32 roll;

    body = (u8 *)obj + 0x58;
    shot = obj->body;
    heroA = parent->unk200;
    heroAZ = heroA->posZ + heroA->unk18;
    heroB = parent->unk204;
    heroBZ = heroB->posZ + heroB->unk18;
    higher = heroB;
    if (heroAZ >= heroBZ)
    {
        higher = heroA;
    }
    shot->unk18 = shot->unk18 + shot->unk2DC;
    cell = (struct Cell *)obj->sprite;
    if (cell->unk23 > 4)
    {
        timer = cell->unk2A - (s8)cell->unk20;
        if (timer <= 0)
        {
            cell->unk23 = 6;
            ((struct BitsMode *)&obj->unk214)->low = 0;
        }
    }
    /* 0x20C: the layers it is on, 0x52: its screen y */
    if ((shot->unk216 & 0x20)
        || (((u8 *)shot)[0x25] & 0x78)
        || (*(u32 *)((u8 *)shot + 0x20C) & (u32)gUnk_02000001) != (u32)gUnk_02000001
        || shot->posZ + shot->unk18 >= higher->posZ + higher->unk18 + 0xF000
        || *(s16 *)((u8 *)shot + 0x52) < 0
        || *(s16 *)((u8 *)shot + 0x52) > 0x9F)
    {
        obj_set_sprite_link((struct FieldObj *)shot, 0);
        roll = rand_below(2, mt19937_next());
        params = *(u8 **)(body + 0x158);
        timer = ((u8 *)(params + 0x3C))[roll];
        *(u16 *)(body + 0x17A) = timer;
        ((struct BitsMode *)&obj->unk214)->low = 0;
        *slot = (u32)tick_store;
        ((u32 *)slot)[3] = (u32)ai_leap_to_target;
    }
}

/* AI state: drop obj's projectile (obj->unk344) on the active hero. It starts 0xF0 above the spot
 * the hero will reach in 24 frames, or the spot 24 frames behind when there's no floor to land on
 * ahead; with no active hero, 0x20 to obj's right. Fall speed and gravity are picked at random
 * from obj's parameter table, then ai_hop_fall runs the fall. */
void ai_leap_to_target(struct Enemy *parent, struct Enemy *obj, u32 *slot)
{
    struct Enemy *shot;
    struct Enemy *target;
    s16 *vxp;
    s16 *vyp;
    u8 idx;
    s32 floorZ;
    s32 lowZ;
    s32 highZ;
    u8 *body;
    u8 *params;
    s32 tileX;
    s32 tileY;
    s32 aimX;
    s32 aimY;
    s32 dz;
    s32 roll;
    s32 roll2;

    body = (u8 *)obj + 0x58;
    shot = obj->body;
    if ((u8)find_active_entry((u8 *)parent, &idx))
    {
        target = *(struct Enemy **)((u8 *)parent + idx * 4 + 0x28);
        vxp = &target->vx;
        aimX = target->posX + (((*vxp << 1) + *vxp) << 3);
        if (aimX < 0)
        {
            aimX += 0xFFF;
        }
        tileX = aimX >> 12;
        vyp = &target->vy;
        aimY = target->posY + (((*vyp << 1) + *vyp) << 3);
        if (aimY < 0)
        {
            aimY += 0xFFF;
        }
        tileY = aimY >> 12;
        obj_probe_tile_heights((struct LedgeObj *)obj, tileX, tileY, &floorZ, &lowZ, &highZ);
        if (floorZ == 0x7FFFFFFF || (lowZ != 0x7FFFFFFF && highZ == 0x7FFFFFFF))
        {
            shot->posX = target->posX - (((*vxp << 1) + *vxp) << 3);
            shot->posY = target->posY - (((*vyp << 1) + *vyp) << 3);
        }
        else
        {
            shot->posX = target->posX + (((target->vx << 1) + target->vx) << 3);
            shot->posY = target->posY + (((target->vy << 1) + target->vy) << 3);
        }
        shot->posZ = target->posZ;
        dz = 0xF000;
    }
    else
    {
        shot->posX = obj->posX + 0x2000;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        dz = obj->unk18 + 0xF000;
    }
    shot->unk18 = dz;
    obj_set_sprite_link((struct FieldObj *)shot, 1);
    roll = rand_below(2, mt19937_next());
    /* obj->unk1B0: u16 fall speeds at +0x3E, u8 gravities at +0x42 */
    shot->unk248 = ((u16 *)(*(u8 **)(body + 0x158) + 0x3E))[roll];
    roll2 = rand_below(2, mt19937_next());
    params = *(u8 **)(body + 0x158);
    shot->unk2DC = ((u8 *)(params + 0x42))[roll2];
    *slot = (u32)ai_hop_fall;
}

/* AI state after ai_leap_to_target: while obj's projectile (obj->unk344) is shown, it falls by its
 * fall speed (unk248) each frame, the speed growing by its gravity (unk2DC); on reaching the
 * ground it is hidden and gets event 2 through its vtable's entry at +0x80. Once it is hidden and
 * its sequence (unk212 bits 7-8) has ended, it goes back to obj's position, is unlinked, and the
 * AI goes on to the state saved in slot[2]. */
void ai_hop_fall(u32 unused, struct Enemy *obj, u32 *slot)
{
    struct Enemy *shot;
    struct Vtbl80 *vt;
    u16 sequence;

    shot = obj->body;
    if (shot->unk20C & 1)
    {
        shot->unk18 = shot->unk18 - shot->unk248;
        shot->unk248 += shot->unk2DC;
        if (shot->unk18 > 0)
        {
            return;
        }
        shot->unk18 = 0;
        obj_set_active((struct FieldObj *)shot, 0);
        vt = (struct Vtbl80 *)((u8 *)shot->methods + 0x80);
        vt->fn((u8 *)shot + vt->off, 2);
    }
    else
    {
        sequence = *(u16 *)&shot->unk212 & 0x180;
        if (sequence != 0)
        {
            return;
        }
        ((struct Flags8 *)&obj->unk20D)->bit2 = 1;
        shot->posX = obj->posX;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        shot->unk18 = obj->unk18;
        ((struct Seq212 *)&shot->unk212)->active = 0;
        obj->unk2DC = sequence;
        ((struct Flags8 *)&obj->unk20E)->bit2 = 0;
        obj_set_sprite_link((struct FieldObj *)shot, 0);
        *slot = slot[2];
    }
}

struct FacingBits
{
    u8 dir : 3;
    u8 high5 : 5;
} __attribute__((packed));

struct MirrorBits
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct CompanionObj
{
    u8 filler0[0x2];
    u8 angle;
    u8 filler3[0xC - 0x3];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
    u8 filler1C[0x24 - 0x1C];
    u8 facing;
    u8 filler25[0x28 - 0x25];
    struct CompanionObj *entries[2];
    u8 filler30[0x100 - 0x30];
    s16 tbl[0x18];
    u8 filler130[0x198 - 0x130];
    u32 altHandler;
    u8 filler19C[0x1A0 - 0x19C];
    u32 handler;
    u32 handler1A4;
    u32 handler1A8;
    u32 nextHandler;
    u8 *animTable;
    struct Sensor *sensor;
    u8 filler1B8[0x1BE - 0x1B8];
    s16 variant;
    u8 filler1C0[0x1D0 - 0x1C0];
    u16 index1D0;
    u16 timer;
          u8 filler1D4[0x1D6 - 0x1D4];
    u8 flags1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 homeX;
    s32 homeY;
    u8 filler1E4[0x208 - 0x1E4];
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u8 state;
    u8 filler215;
    u8 flags216;
    u8 filler217[0x23E - 0x217];
    u16 speed23E;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x248 - 0x246];
    u32 stepLen;
    u8 filler24C[0x272 - 0x24C];
    u16 size272;
    u16 size274;
    u16 size276;
          u16 size278; /* sensor width: half of it either side of x (variant 0) */
    u16 size27A;
          u16 size27C; /* sensor height: how far above y it reaches (variant 1) */
    u8 filler27E[0x294 - 0x27E];
    struct Sprite *sprite;
    u8 filler298[0x2C8 - 0x298];
    u32 unk2C8;
    u8 filler2CC[0x2F8 - 0x2CC];
    u16 speed2F8;
    u8 filler2FA[0x338 - 0x2FA];
    u8 *methods;
    u8 filler33C[0x33D - 0x33C];
    u8 flags33D;
    u8 flags33E;
    u8 filler33F[0x344 - 0x33F];
    struct CompanionObj *child;
    u8 filler348[0x352 - 0x348];
    u8 flags352;
};

typedef void (*ChaseHandler)(void *owner, struct CompanionObj *obj, u32 *slot);
typedef u8 (*ChaseMethod)(void *self, void *fn, u32 zero);

struct AiBlock
{
    u8 filler0[0x148];
    u32 callback;
};

struct MethodSlot
{
    s16 offset;
    u16 unk2;
    ChaseMethod fn;
};

struct OwnerObj
{
    u8 filler0[0x28];
    struct CompanionObj *entries[2];
    u8 filler30[0x124 - 0x30];
    u16 kind;
    u8 filler126[0x200 - 0x126];
    u32 tgtA;
    u32 tgtB;
};

struct BoxVol
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
};


void obj_deactivate(struct CompanionObj *obj);
struct Obj;
u8 probe_body_hit(struct Obj *ctx, struct Obj *obj, s32 x, s32 y, s32 z, u8 dir, u16 *flags);
void start_move_to(struct Obj *obj, s32 x, s32 y, s32 speed, SlotFlagArg relative);
struct SceneObj;
u8 point_in_box(s16 *bounds, struct SceneObj *obj, s32 zMaxIn, s32 zMinIn);
struct Enemy;
void obj_box_to_stack(s16 *box, struct Enemy *obj, u16 flags, u16 index);
u8 step_pos_xy_plain(struct Obj *obj);
u8 step_pos_xy_c(struct Obj *obj);
s8 wander_to_edge(struct Obj *obj, u16 dist, s32 speed);
s8 wander_diag(struct Obj *obj, u16 dist, s32 speed);
void reset_record_fields(struct Enemy *obj);
struct State;
void run_state_handler(struct Obj *obj, struct State *state);
s8 zone_point_code(struct Obj *obj, struct Obj *zone, s32 margin);
u32 boxes_overlap(s16 *extents, struct SceneObj *self, struct SceneObj *other, s32 zAbove, s32 zBelow);
void tick_store(void *ctx, struct State *state, u32 *out);
void obj_roll_spawn(void);
u32 cpu_set(void *src, void *dst, u32 control);
u8 find_active_entry(u8 *pair, u8 *chosen);
void obj_load_kind_record(void);

/* Starts the companion's seek AI: loads sprite record 9, eases both motion axes
 * (A and B) to 0x10 at speed 1, unlinks the sprite, clears its state flags and
 * installs ai_seek_target as the per-frame state handler. */
void obj_enter_ai(void *parent, struct CompanionObj *obj)
{
    ((struct FlagBits *)&obj->flags33E)->bit4 = 0;
    obj_load_anim_table(obj);
    obj_load_record((struct RecObj *)obj->sprite, 9, -1, (void (*)(void *, s32))0, 0);
    obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_set_motion_b((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_advance_axes((struct FieldObj *)obj);
    obj_clear_flags_2b5_30((struct FieldObj *)obj);
    obj_clear_flags_2b5_c0((struct FieldObj *)obj);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    ((struct FlagBits *)&obj->flags20C)->bit7 = 0;
    ((struct FlagBits *)&obj->flags20C)->bit6 = 0;
    ((struct FlagBits *)&obj->flags20C)->bit5 = 0;
    ((struct FlagBits *)&obj->flags20D)->bit2 = 0;
    obj->altHandler = (u32)run_state_handler;
    obj->handler = (u32)ai_seek_target;
}

/* Companion AI state: waits until the owner's active partner is inside the companion's box
 * (extent 0x22), then links its sprite and eases both motion axes (A and B) to 0x100 at a speed
 * picked at random from the parameter record's bytes +0x20..+0x23; next state ai_check_flags_c0. */
void ai_seek_target(struct CompanionObj *owner, struct CompanionObj *obj, u32 *slot)
{
    u8 box[0x10];
    u8 activeIdx;
    struct CompanionObj *partner;
    u8 *speedPtr;
    u16 speed;

    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        /* owner's entries start at word 10 (+0x28) */
        partner = (struct CompanionObj *)((u32 *)owner)[activeIdx + 10];
        obj_box_to_stack((s16 *)box, (struct Enemy *)obj, 0x22, 0x10);
        if (point_in_box((s16 *)box, (struct SceneObj *)partner, 0x7FFF, 0) != 0)
        {
            u32 roll;
            u32 goal;

            obj_set_sprite_link((struct FieldObj *)obj, 1);
            roll = rand_below(4, mt19937_next());
            speedPtr = (u8 *)(roll + (u32)obj->animTable) + 0x20;
            goal = 0x100;
            speed = *(s8 *)speedPtr;
            obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, goal, speed);
            obj_set_motion_b((struct FieldObj *)obj, 2, 0, goal, speed);
            obj_advance_axes((struct FieldObj *)obj);
            *slot = (u32)ai_check_flags_c0;
        }
    }
}

/* AI state after ai_seek_target's jump: waits for both motions started with obj_set_motion_a/_b to
   end (flags 0x2B5 bits 4-5 and 6-7), noting each in flags1D6 bits 2 and 3. Once both are done the
   object turns its flags 0x20C bits 5-7 and 0x20D bit 2 back on, gets a 0xE00 x 0x100 x 0x800 box
   and goes on to ai_choose_move_target. */
void ai_check_flags_c0(void *parent, struct CompanionObj *obj, u32 *slot)
{
    struct FlagBits *done;
    u8 moving;
    u8 doneFlags;
    u32 doneA;
    u32 doneB;

    moving = obj_flags_2b5_30_set((struct FieldObj *)obj);
    if (moving == 0)
    {
        obj_clear_flags_2b5_30((struct FieldObj *)obj);
        ((struct FlagBits *)&obj->flags1D6)->bit2 = 1;
    }
    moving = obj_flags_2b5_c0_set((struct FieldObj *)obj);
    done = (struct FlagBits *)&obj->flags1D6;
    if (moving == 0)
    {
        obj_clear_flags_2b5_c0((struct FieldObj *)obj);
        done->bit3 = 1;
    }
    doneFlags = obj->flags1D6;
    doneA = ((u32)doneFlags << 29) >> 31;
    doneB = ((u32)doneFlags << 28) >> 31;
    if (doneB & doneA)
    {
        ((struct FlagBits *)&obj->flags20C)->bit5 = 1;
        ((struct FlagBits *)&obj->flags20C)->bit6 = 1;
        ((struct FlagBits *)&obj->flags20C)->bit7 = 1;
        ((struct FlagBits *)&obj->flags20D)->bit2 = 1;
        done->bit3 = 0;
        done->bit2 = 0;
        obj->size272 = 0xE00;
        obj->size274 = 0x100;
        obj->size276 = 0x800;
        *slot = (u32)ai_choose_move_target;
    }
}

void ai_choose_move_target(struct OwnerObj *owner, struct CompanionObj *obj, u32 *slot)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)obj + 0x58);
    s16 *tbl = obj->tbl;
    struct CompanionObj *target;
    s16 box[8];
    u8 chance;
    u32 seed;
    s32 dx;
    s32 dy;
    ByteArg zero1 = { 0 }; /* these calls pass start_move_to a ByteArg variable (value-first stack byte) */
    ByteArg zero2 = { 0 };
    ByteArg zero3 = { 0 };

    if ((owner->entries[0]->flags20C & 1) == 0 || (owner->entries[1]->flags20C & 1) == 0)
    {
        obj_set_part_sizes((struct ContactObj *)obj, 0, 0xE, 2, 8);
        *slot = (u32)ai_wander_random;
        return;
    }
    switch (zone_point_code((struct Obj *)owner, (struct Obj *)obj, 0))
    {
    case -1:
        target = (struct CompanionObj *)owner->tgtA;
        obj_box_to_stack(box, (struct Enemy *)obj, 0x28, 8);
        box[0] = -box[0];
        box[3] = -box[3];
        if ((u8)boxes_overlap(box, (struct SceneObj *)obj, (struct SceneObj *)target, 0x7FFF, 0) == 0)
            return;
        break;
    case 0:
    case 2:
        target = owner->entries[0];
        break;
    case 1:
        target = owner->entries[1];
        break;
    }
    chance = obj->animTable[rand_below(2, mt19937_next()) + 0x24];
    seed = mt19937_next();
    if ((u32)rand_below(1001, seed) <= chance * 10)
    {
        ((void (*)(struct Obj *, s32, s32, s32, ByteArg))start_move_to)((struct Obj *)obj, target->x, target->y, tbl[rand_below(4, mt19937_next())], zero1);
    }
    else
    {
        dx = obj->x - target->x;
        if (dx < 0)
            dx = -dx;
        dy = obj->y - target->y;
        if (dy < 0)
            dy = -dy;
        if (dx >= dy)
            ((void (*)(struct Obj *, s32, s32, s32, ByteArg))start_move_to)((struct Obj *)obj, target->x, obj->y, tbl[rand_below(4, mt19937_next())], zero2);
        else
            ((void (*)(struct Obj *, s32, s32, s32, ByteArg))start_move_to)((struct Obj *)obj, obj->x, target->y, tbl[rand_below(4, mt19937_next())], zero3);
    }
    ai->homeX = obj->x;
    ai->homeY = obj->y;
    ai_set_anim_by_mode(obj, 1);
    *slot = (u32)ai_move_or_return;
}

u8 widths_overlap_x(struct Enemy *a, struct Enemy *b);
u8 heights_overlap_y(struct Enemy *actor, struct Enemy *other);
/*
 * AI state: with a small strike box (8 x 4 x 6 px, 8.8 fixed point) swapped in for the
 * check, if the object overlaps either of the owner's targets it goes on to
 * ai_aim_and_strike. Otherwise it keeps stepping its current move; once that ends it
 * walks back home at a random one of its speeds tbl[4..7] (step_xy_or_handler) when
 * it's outside its area, or picks a new move target (ai_choose_move_target).
 */
void ai_move_or_return(struct OwnerObj *owner, struct CompanionObj *obj, u32 *slot)
{
    s32 unused[4];
    struct Behavior *ai;
    s16 *tbl;
    u16 savedSizeX;
    u16 savedSizeY;
    u16 savedSizeZ;
    s32 speed;
    u32 roll;

    ai = (struct Behavior *)((u8 *)obj + 0x58);
    tbl = obj->tbl;
    savedSizeX = obj->size272;
    savedSizeY = obj->size274;
    savedSizeZ = obj->size276;
    obj->size272 = 0x800;
    obj->size274 = 0x400;
    obj->size276 = 0x600;
    if (((u8)widths_overlap_x((struct Enemy *)obj, (struct Enemy *)owner->tgtA) != 0 && (u8)heights_overlap_y((struct Enemy *)obj, (struct Enemy *)owner->tgtA) != 0)
        || ((u8)widths_overlap_x((struct Enemy *)obj, (struct Enemy *)owner->tgtB) != 0 && (u8)heights_overlap_y((struct Enemy *)obj, (struct Enemy *)owner->tgtB) != 0))
    {
        obj->size272 = savedSizeX;
        obj->size274 = savedSizeY;
        obj->size276 = savedSizeZ;
        *slot = (u32)ai_aim_and_strike;
    }
    else
    {
        obj->size272 = savedSizeX;
        obj->size274 = savedSizeY;
        obj->size276 = savedSizeZ;
        if ((u8)step_pos_xy_plain((struct Obj *)obj) == 0)
        {
            if ((u8)obj_inside_area(obj) == 0)
            {
                roll = rand_below(4, mt19937_next());
                speed = tbl[roll + 4];
                start_move_to((struct Obj *)obj, ai->homeX, ai->homeY, speed, (u8)0);
                ai_set_anim_by_mode(obj, 2);
                *slot = (u32)step_xy_or_handler;
            }
            else
            {
                ai_set_anim_by_mode(obj, 0);
                *slot = (u32)ai_choose_move_target;
            }
        }
    }
}

/* Aims obj at its target: turns it to face the target, picks a random attack
   animation, moves it onto the cell in that direction, and hands the next
   frame to ai_set_box_for_state. */
void ai_aim_and_strike(struct CompanionObj *owner, struct CompanionObj *obj, u32 *nextHandler)
{
    u16 *animTable;
    u8 targetIdx;
    u8 *targetIdxp;
    u32 pick;
    struct CompanionObj *target;
    s32 dx;
    s32 dy;
    u32 facingDir;
    u32 cell;
    u32 vecAngle;
    u32 roll;
    u32 angle;

    ai_set_facing_from_velocity(owner, obj);
    animTable = (u16 *)obj->tbl;
    targetIdxp = &targetIdx;
    if (find_active_entry((u8 *)owner, targetIdxp) == 0)
        pick = ((u32)owner->flags208 << 30) >> 31;
    else
        pick = targetIdx;
    *targetIdxp = pick;
    target = (struct CompanionObj *)((u32 *)owner)[targetIdx + 10];
    dx = target->x - obj->x;
    dy = target->y - obj->y;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        facingDir = (((s32)((u16)vecAngle + 0x1000)) >> 13) & 7;
    }
    else
        facingDir = -1;
    ((struct FacingBits *)&obj->facing)->dir = facingDir;
    cell = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct FacingBits *)&obj->facing)->dir, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    ((struct StateBits *)&obj->state)->low3 = 1;
    obj->sprite->flags.bits.mode = 1;
    roll = rand_below(4, mt19937_next());
    obj->sprite->animSpeed = animTable[roll + 20];
    dx = target->x - obj->x;
    dy = target->y - obj->y;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        angle = ((u32)(u16)vecAngle + 0x10) >> 8;
    }
    else
        angle = 0xFF;
    obj->angle = angle;
    *nextHandler = (u32)ai_set_box_for_state;
}

/* Sizes the companion's collision box from its sprite's state (state 0 keeps the box it had). When the
   sprite has flag 8 set, the object's state bits are cleared and it hands over to run_e93c_then_handler. */
void ai_set_box_for_state(void *parent, struct CompanionObj *obj, u32 *nextHandler)
{
    u8 spriteState;

    spriteState = obj->sprite->frame;
    if (spriteState > 1)
    {
        obj->size272 = 0xC00;
        obj->size274 = 0xC00;
        obj->size276 = 0x800;
    }
    else if (spriteState != 0)
    {
        obj->size272 = 0xC00;
        obj->size274 = 0x800;
        obj->size276 = 0x800;
    }
    if ((obj->sprite->flags.byte & 8) != 0)
    {
        ((struct StateBits *)&obj->state)->low3 = 0;
        *nextHandler = (u32)run_e93c_then_handler;
    }
}

/*
 * AI state after a strike (set by run_e93c_then_handler, which plays the strike
 * animation backwards): keeps the strike box (12 x 6 x 8 px, then 12 x 8 x 8 px,
 * 8.8 fixed point) while the sprite is in state 0 or 1, and waits until the reversed
 * animation has wound back (timer <= |anim step|). Then it reloads the idle record,
 * restores the normal box (14 x 1 x 8 px) and walks home at a random one of its
 * speeds tbl[4..7] (step_xy_or_handler) when outside its area, or picks a new move
 * target (ai_choose_move_target).
 */
void ai_hold_at_home(void *parent, struct CompanionObj *obj, u32 *slot)
{
    s16 *tbl;
    struct Behavior *ai;
    struct Sprite **sprp;
    s32 timer;
    s32 step;
    s32 speed;
    u32 roll;

    ai = (struct Behavior *)((u8 *)obj + 0x58);
    tbl = obj->tbl;
    if (obj->sprite->frame == 0)
    {
        obj->size272 = 0xC00;
        obj->size274 = 0x600;
        obj->size276 = 0x800;
    }
    else
    {
        if (obj->sprite->frame > 1)
            return;
        obj->size272 = 0xC00;
        obj->size274 = 0x800;
        obj->size276 = 0x800;
    }
    sprp = &obj->sprite;
    if ((*sprp)->frame > 1)
        return;
    timer = (*sprp)->unk2A;
    step = (s8)(*sprp)->animSpeed;
    if (step < 0)
        step = -step;
    if (timer > step)
        return;
    ((struct StateBits *)&obj->state)->low3 = 0;
    obj_load_record((struct RecObj *)(*sprp), 9, -1, (void (*)(void *, s32))0, 0);
    obj->size272 = 0xE00;
    obj->size274 = 0x100;
    obj->size276 = 0x800;
    if ((u8)obj_inside_area(obj) == 0)
    {
        roll = rand_below(4, mt19937_next());
        speed = tbl[roll + 4];
        start_move_to((struct Obj *)obj, ai->homeX, ai->homeY, speed, (u8)0);
        *slot = (u32)step_xy_or_handler;
    }
    else
        *slot = (u32)ai_choose_move_target;
}

/*
 * Loads the object's AI parameters tbl[0..23] from its 0x20-byte parameter record (animTable):
 * two runs of 4 halfwords (tbl[0..3], and the walking speeds tbl[4..7]) copied as they are,
 * then 16 signed bytes widened to tbl[8..23] (the animation values ai_set_anim_by_mode and
 * ai_set_facing_from_velocity pick from).
 */
void obj_load_anim_table(struct CompanionObj *obj)
{
    s16 *params;
    s8 *src;

    params = obj->tbl;
    src = (s8 *)obj->animTable;
    cpu_set(src, params, 4); /* 4 halfwords */
    src += 8;
    cpu_set(src, &obj->tbl[4], 4);
    src += 8;
    params[8] = src[0];
    params[9] = src[1];
    src += 2;
    params[10] = src[0];
    src++;
    params[11] = src[0];
    src++;
    params[12] = src[0];
    src++;
    params[13] = src[0];
    src++;
    params[14] = src[0];
    src++;
    params[15] = src[0];
    src++;
    params[16] = src[0];
    src++;
    params[17] = src[0];
    src++;
    params[18] = src[0];
    src++;
    params[19] = src[0];
    src++;
    params[20] = src[0];
    src++;
    params[21] = src[0];
    src++;
    params[22] = src[0];
    src++;
    params[23] = src[0];
}

/* Puts the object in state 1 facing its velocity (one of 8 directions, -1 when it stands still),
   picks the sprite cell for that direction, plays a random one of the animations tbl[20..23] and
   aims obj->angle (256 steps, 0xFF when on top of it) at the owner's active target, or at entry
   (owner->flags208 bit 1) when none is active. */
void ai_set_facing_from_velocity(struct CompanionObj *owner, struct CompanionObj *obj)
{
    s16 *params;
    s16 *vyp;
    s16 *vxp;
    u8 targetIdx;
    u8 *targetIdxp;
    u32 pick;
    struct CompanionObj *target;
    s32 dx;
    s32 dy;
    s32 dir;
    u32 cell;
    u32 vecAngle;
    u32 roll;
    u32 angle;

    params = obj->tbl;
    targetIdxp = &targetIdx;
    if (find_active_entry((u8 *)owner, targetIdxp) == 0)
        pick = ((u32)owner->flags208 << 30) >> 31;
    else
        pick = targetIdx;
    *targetIdxp = pick;
    /* owner->entries[targetIdx] */
    target = (struct CompanionObj *)((u32 *)owner)[targetIdx + 10];
    ((struct StateBits *)&obj->state)->low3 = 1;
    vxp = &obj->vx;
    vyp = &obj->vy;
    {
        u32 vx = (u16)vxp[0];
    if ((vx | (u16)vyp[0]) != 0)
    {
        vecAngle = angle_of_vector16(vxp[0], vyp[0]);
        /* nearest of 8 directions (0x2000 of the 0x10000 circle each) */
        dir = (((s32)((u16)vecAngle + 0x1000)) >> 13) & 7;
    }
    else
        dir = -1;
    }
    ((struct FacingBits *)&obj->facing)->dir = dir;
    cell = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct FacingBits *)&obj->facing)->dir, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    roll = rand_below(4, mt19937_next());
    obj->sprite->animSpeed = params[roll + 20];
    dx = target->x - obj->x;
    dy = target->y - obj->y;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        angle = ((u32)(u16)vecAngle + 0x10) >> 8;
    }
    else
        angle = 0xFF;
    obj->angle = angle;
}



/* Mirrored sprite reload: loads obj's sprite again from record 5 (using the sprite's own record
   id), sets obj's state low3 to 1 and the sprite's flags mode to 1, and negates the sprite's anim. */
void ai_reload_sprite_mirrored(void *parent, struct CompanionObj *obj)
{
    struct Sprite **sprp;
    u32 zero;

    sprp = &obj->sprite;
    zero = 0;
    obj_load_record((struct RecObj *)(*sprp), (*sprp)->anim, 5, (void (*)(void *, s32))0, zero);
    ((struct StateBits *)&obj->state)->low3 = 1;
    (*sprp)->flags.bits.mode = 1;
    (*sprp)->animSpeed = -(*sprp)->animSpeed;
}

/* Reloads the sprite with record 9, puts the object in AI state 4 and sets the sprite's anim value
 * to a random one of its parameters (obj_load_anim_table): tbl[8..11] for mode 0 (before a new move
 * target), tbl[12..13] for mode 1, tbl[18..19] for mode 2 (walking back home; the record is reloaded
 * once more first). */
void ai_set_anim_by_mode(struct CompanionObj *obj, u8 mode)
{
    u16 *params;
    u32 roll;

    params = (u16 *)obj->tbl;
    obj_load_record((struct RecObj *)obj->sprite, 9, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(obj->sprite);
    ((struct StateBits *)&obj->state)->low3 = 4;
    obj->sprite->flags.bits.mode = 0;
    switch (mode)
    {
    case 0:
        roll = rand_below(4, mt19937_next());
        obj->sprite->animSpeed = params[roll + 8];
        break;
    case 1:
        roll = rand_below(2, mt19937_next());
        obj->sprite->animSpeed = params[roll + 12];
        break;
    case 2:
        obj_load_record((struct RecObj *)obj->sprite, 9, -1, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(obj->sprite);
        roll = rand_below(2, mt19937_next());
        obj->sprite->animSpeed = params[roll + 18];
        break;
    }
}
/* Wander state: walks toward a random edge of the roaming box or a random diagonal (50/50), sets the
 * state bits to 1 and hands the next frame to pick_next_handler. */
void ai_wander_random(void *parent, struct CompanionObj *obj, u32 *nextState)
{
    if ((rand_below(100, mt19937_next()) & 1) != 0)
        wander_to_edge((struct Obj *)obj, 0x10, 0x100);
    else
        wander_diag((struct Obj *)obj, 0x10, 0x100);
    ((struct StateBits *)&obj->state)->low3 = 1;
    *nextState = (u32)pick_next_handler;
}

/* Returns 1 when the object's point lies inside its area box (flags 0x22, index 0), else 0. */
u32 obj_inside_area(struct CompanionObj *obj)
{
    u8 box[0x10];
    u32 inside;

    obj_box_to_stack((s16 *)box, (struct Enemy *)obj, 0x22, 0);
    inside = ((u32 (*)(s16 *, struct SceneObj *, s32, s32))point_in_box)((s16 *)box, (struct SceneObj *)obj, 0x7FFF, 0); /* the whole return register */
    if ((u8)inside != 0)
        inside = 1;
    return inside;
}

/* Strike finished: reloads the companion's sprite mirrored (ai_reload_sprite_mirrored), then
   makes ai_hold_at_home the object's next handler. */
void run_e93c_then_handler(void *parent, struct CompanionObj *obj, u32 *nextHandler)
{
    ai_reload_sprite_mirrored(parent, obj);
    *nextHandler = (u32)ai_hold_at_home;
}

/* Move handler for walking home: when the companion's step ends (step_pos_xy_plain returns 0),
 * the next handler becomes ai_choose_move_target. */
void step_xy_or_handler(void *parent, struct CompanionObj *obj, u32 *next_handler)
{
    if (step_pos_xy_plain((struct Obj *)obj) == 0)
        *next_handler = (u32)ai_choose_move_target;
}

/* Entity mode 42 (the mode table's entry for it) does nothing. */
void entity_mode_42_noop(void)
{
}

/* Sets up a companion that follows its parent (the linked form of setup_linked_ced5): clears its
   record fields, snaps it to the linked spot, and points its state and face handlers at
   run_state_handler and face_entry. `parent` is not used here. */
void setup_linked_d3cd(void *parent, struct CompanionObj *obj)
{
    ((struct FlagBits *)&obj->flags33E)->bit4 = 1;
    reset_record_fields((struct Enemy *)obj);
    ((struct FlagBits *)&obj->flags33D)->bit3 = 1;
    snap_to_linked((struct Enemy *)obj);
    obj->altHandler = (u32)run_state_handler;
    obj->handler = (u32)face_entry;
    obj->handler1A4 = (u32)face_entry;
    obj->handler1A8 = (u32)face_entry;
}

/* Sets up a companion as a linked random walker (the walking sibling of setup_linked_d3cd): sets flags33E
 * bit 4, clears its record fields, sets flags33D bit 3, snaps it to the linked spot, and points its
 * state handler at run_state_handler and its two face handlers at random_cell_walk. `parent` is not used
 * here. */
void setup_linked_ced5(void *parent, struct CompanionObj *obj)
{
    ((struct FlagBits *)&obj->flags33E)->bit4 = 1;
    reset_record_fields((struct Enemy *)obj);
    ((struct FlagBits *)&obj->flags33D)->bit3 = 1;
    snap_to_linked((struct Enemy *)obj);
    obj->altHandler = (u32)run_state_handler;
    obj->handler = (u32)random_cell_walk;
    obj->handler1A4 = (u32)random_cell_walk;
    obj->handler1A8 = (u32)random_cell_walk;
}

/* Chooses the companion's next handler, written to *nextHandler: when both entries of parent are
 * active (flags20C bit 0) it is ai_choose_move_target; otherwise, if obj has no step to take
 * (step_pos_xy_c returns 0), it is ai_wander_random. */
void pick_next_handler(struct CompanionObj *parent, struct CompanionObj *obj, u32 *nextHandler)
{
    if ((parent->entries[0]->flags20C & 1) != 0 && (parent->entries[1]->flags20C & 1) != 0)
        *nextHandler = (u32)ai_choose_move_target;
    else if (step_pos_xy_c((struct Obj *)obj) == 0)
        *nextHandler = (u32)ai_wander_random;
}

static inline void clear_child_handler(struct CompanionObj *c)
{
    c->handler = 0;
}

/* Puts a companion into follow mode: record 1 gets size 0xA00 x 0x1000 x 0xA00, its animation
 * tables and pose are loaded, it faces the way its sensor says, remembers its current position as
 * home and picks a random index 0-3. It then chases (companion_chase_tick) under
 * entry_switch_handler; under owner kind 0x197 it first waits 15 frames (tick_store). */
void enter_owner_follow(void *parent, struct CompanionObj *obj)
{
    struct Sprite **sprp;
    struct CompanionObj *child;
    s32 facing;
    struct Sprite *spr;

    child = obj->child;
    ((struct FlagBits *)&obj->flags33E)->bit4 = 1;
    sprp = &obj->sprite;
    if ((*sprp)->anim == 1)
    {
        obj->size272 = 0xA00;
        obj->size274 = 0x1000;
        obj->size276 = 0xA00;
    }
    load_anim_tables(obj);
    ((struct StateBits *)&obj->state)->low3 = 1;
    ((struct FlagBits *)&obj->flags33D)->bit3 = 1;
    init_size_and_pose(child);
    spr = obj->sprite;
    facing = (s8)obj->sensor->unk8;
    ((struct MirrorBits *)&spr->mirror)->bit6 = facing & 1;
    obj->variant = (*sprp)->anim;
    obj->homeX = obj->x;
    obj->homeY = obj->y;
    obj->index1D0 = rand_below(4, mt19937_next());
    clear_child_handler(child);
    obj->altHandler = (u32)companion_chase_tick;
    obj->handler = (u32)entry_switch_handler;
    if (((struct OwnerObj *)parent)->kind == 0x197)
    {
        obj->timer = 0xF;
        obj->handler = (u32)tick_store;
        obj->nextHandler = (u32)entry_switch_handler;
    }
}


/* Ticks a companion that chases its owner: runs the companion's own handler and then the handler of its
   body (child). When the body's move method reports done and the probe allows it, the body is
   deactivated and the companion goes back to idle wait. */
void companion_chase_tick(void *owner, struct CompanionObj *companion)
{
    struct CompanionObj *body;
    struct AiBlock *bodyAi;
    struct AiBlock *companionAi;
    struct MethodSlot *method;
    u8 moveResult;
    u8 locked;

    body = companion->child;
    companionAi = (struct AiBlock *)((u8 *)companion + 0x58);
    bodyAi = (struct AiBlock *)((u8 *)body + 0x58);
    ((ChaseHandler)companionAi->callback)(owner, companion, &companionAi->callback);
    if (bodyAi->callback == 0)
        return;
    ((ChaseHandler)bodyAi->callback)(owner, body, &bodyAi->callback);
    method = (struct MethodSlot *)(body->methods + 0x68);
    moveResult = ((u8 (*)(void *))method->fn)((u8 *)body + method->offset);
    if (moveResult == 0)
    {
        locked = body->flags216 & 0x20;
        if (locked == 0 && (body->flags20C & 1) != 0)
        {
            if (probe_body_hit((struct Obj *)owner, (struct Obj *)body, body->x, body->y, body->z + body->dz, 1, (u16 *)(u32)locked) == 0)
                return;
        }
    }
    bodyAi->callback = 0;
    {
        s32 f = body->flags20D;
        f |= 8;
        body->flags20D = f;
    }
    obj_deactivate(body);
    enter_idle_wait(companion, &companionAi->callback);
}

/* Companion handler while it follows: once the lead brother (find_active_entry), or else the other one
 * when it is active and has flags352 bit 3 set, is within reach, goes on to obj_load_kind_record;
 * otherwise, when the companion's child has no handler left, picks a random pose (random_pose).
 * The brothers are owner->entries[0] and [1]. */
void entry_switch_handler(struct CompanionObj *owner, struct CompanionObj *obj, u32 *slot)
{
    u8 unused[0x10];
    u8 broIdx;
    u8 *idxp;
    struct CompanionObj *bro;

    idxp = &broIdx;
    if (find_active_entry((u8 *)owner, idxp) != 0)
    {
        bro = (struct CompanionObj *)((u32 *)owner)[*idxp + 10]; /* owner->entries[broIdx] */
        if ((u8)entry_within_reach(obj, bro) != 0)
        {
            *slot = (u32)obj_load_kind_record;
            return;
        }
        /* the other brother */
        *idxp = !*idxp;
        bro = (struct CompanionObj *)((u32 *)owner)[*idxp + 10];
        if ((((u32)bro->flags20C << 31) >> 31) & (((u32)bro->flags352 << 28) >> 31))
        {
            if ((u8)entry_within_reach(obj, bro) != 0)
            {
                *slot = (u32)obj_load_kind_record;
                return;
            }
        }
        if (obj->child->handler == 0)
            *slot = (u32)random_pose;
    }
}

/* Gives obj a random pose: its sprite (mode 1) takes one of the four animations in tbl[4..7], loads
   record 4 (variant 0) or 5 (variant 1) and steps once; a random index 0-3 goes to index1D0 and the
   handler goes on to obj_roll_spawn. */
void random_pose(void *owner, struct CompanionObj *obj, u32 *slot)
{
    struct Sprite **spritePtr;
    struct Behavior *ai;
    s16 *tbl;

    ai = (struct Behavior *)((u8 *)obj + 0x58);
    tbl = obj->tbl;
    spritePtr = &obj->sprite;
    (*spritePtr)->flags.bits.mode = 1;
    (*spritePtr)->animSpeed = ((u16 *)tbl)[rand_below(4, mt19937_next()) + 4];
    switch (obj->variant)
    {
    case 0:
        obj_load_record((struct RecObj *)(*spritePtr), 4, -1, (void (*)(void *, s32))0, 0);
        break;
    case 1:
        obj_load_record((struct RecObj *)(*spritePtr), 5, -1, (void (*)(void *, s32))0, 0);
        break;
    }
    sprite_step_e6a0(obj->sprite);
    ai->index = rand_below(4, mt19937_next()); /* obj->index1D0 */
    *slot = (u32)obj_roll_spawn;
}

/* Moves obj along one axis after its partner, the owner's other entry. If the partner is out of reach,
 * obj takes the other entry, and hands over to entry_switch_handler when that one cannot be followed
 * either. Variant 0 steps obj in y toward the partner; variant 1 steps it in x while the partner is
 * lower on screen. Each step is the speed at index178 of the speeds table. */
void follow_entry_axis(struct CompanionObj *owner, struct CompanionObj *obj, u32 *handler)
{
    u8 unused[0x10];
    u8 partnerIdx;
    struct Behavior *behavior;
    u16 *speeds;
    u8 *idxp;
    struct CompanionObj *partner;

    behavior = (struct Behavior *)((u8 *)obj + 0x58);
    speeds = (u16 *)obj->tbl;
    idxp = &partnerIdx;
    if (find_active_entry((u8 *)owner, idxp) == 0)
    {
        *handler = (u32)entry_switch_handler;
        return;
    }
    partner = (struct CompanionObj *)((u32 *)owner)[*idxp + 10];
    switch (obj->variant)
    {
    case 0:
        if ((u8)entry_within_reach(obj, partner) == 0)
        {
            *idxp = !*idxp;
            partner = (struct CompanionObj *)((u32 *)owner)[*idxp + 10];
            if (!((((u32)partner->flags20C << 31) >> 31) & (((u32)partner->flags352 << 28) >> 31)))
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
            if ((u8)entry_within_reach(obj, partner) == 0)
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
        }
        break;
    case 1:
        if ((u8)entry_within_reach(obj, partner) == 0)
        {
            *idxp = !*idxp;
            partner = (struct CompanionObj *)((u32 *)owner)[*idxp + 10];
            if (!((((u32)partner->flags20C << 31) >> 31) & (((u32)partner->flags352 << 28) >> 31)))
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
            if ((u8)entry_within_reach(obj, partner) == 0)
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
        }
        break;
    }
    switch (behavior->variant166)
    {
    case 0:
        if (obj->y <= partner->y)
            obj->vy = speeds[behavior->index];
        else
            obj->vy = -speeds[behavior->index];
        obj->y += obj->vy;
        break;
    case 1:
        if (partner->y > obj->y)
        {
            if (obj->x <= partner->x)
                obj->vx = speeds[behavior->index];
            else
                obj->vx = -speeds[behavior->index];
            obj->x += obj->vx;
        }
        break;
    }
}

/* Copies obj's animation record (obj->animTable) into the tables: 8-byte blocks fill
 * obj->tbl[0..3], the child's tbl[0..3], tbl[12..15] and tbl[16..19]; single bytes fill
 * obj->tbl[4..7] and tbl[20..23]. */
void load_anim_tables(struct CompanionObj *obj)
{
    register s16 *objTbl asm("r4");
    register void *arg1 asm("r1");
    struct CompanionObj *child;
    s16 *childTbl;
    register s8 *rec asm("r6");

    if (obj == arg1)
        childTbl = NULL;
    objTbl = obj->tbl;
    child = obj->child;
    if (child == NULL && obj == NULL)
        childTbl = NULL;
    childTbl = child->tbl;
    rec = (s8 *)obj->animTable;
    cpu_set(rec, objTbl, 4);
    rec += 8;
    objTbl[4] = rec[0];
    objTbl[5] = rec[1];
    rec += 2;
    objTbl[6] = rec[0];
    rec++;
    objTbl[7] = rec[0];
    rec++;
    cpu_set(rec, childTbl, 4);
    rec += 8;
    cpu_set(rec, &child->tbl[12], 4);
    rec += 8;
    cpu_set(rec, &child->tbl[16], 4);
    rec += 8;
    objTbl[20] = rec[0];
    objTbl[21] = rec[1];
    rec += 2;
    objTbl[22] = rec[0];
    objTbl[23] = rec[1];
}

/* Puts a companion into its idle wait: sets the idle state, reloads its sprite
 * record and picks a random wait time from tbl. handlers[0] becomes tick_store
 * and handlers[3] (nextHandler) entry_switch_handler. */
void enter_idle_wait(struct CompanionObj *obj, u32 *handlers)
{
    struct Sprite **sprp;
    s16 *timers;

    timers = obj->tbl;
    ((struct FlagBits *)&obj->flags20D)->bit2 = 1;
    sprp = &obj->sprite;
    (*sprp)->flags.bits.mode = 0;
    ((struct StateBits *)&obj->state)->low3 = 1;
    obj_load_record((struct RecObj *)(*sprp), obj->variant, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(*sprp);
    obj->timer = ((u16 *)timers)[rand_below(4, mt19937_next()) + 20];
    *handlers = (u32)tick_store;
    handlers[3] = (u32)entry_switch_handler;
}

/* Puts a companion's child in AI state 4 with sprite anim 0x10, reloads its sprite with record 8,
 * gives both of its size triples (size272-276 and size278-27C) 0x800 x 0x600 x 0x600, and sets
 * flags20D bit 3 and flags20F bit 2 while clearing flags20D bits 2 and 5 and flags20E bit 2. */
void init_size_and_pose(struct CompanionObj *obj)
{
    struct Sprite **sprp;

    ((struct StateBits *)&obj->state)->low3 = 4;
    sprp = &obj->sprite;
    (*sprp)->animSpeed = 0x10;
    obj_load_record((struct RecObj *)(*sprp), 8, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(*sprp);
    obj->size278 = 0x800;
    obj->size272 = 0x800;
    obj->size27A = 0x600;
    obj->size274 = 0x600;
    obj->size27C = 0x600;
    obj->size276 = 0x600;
    ((struct FlagBits *)&obj->flags20D)->bit3 = 1;
    ((struct FlagBits *)&obj->flags20D)->bit5 = 0;
    ((struct FlagBits *)&obj->flags20D)->bit2 = 0;
    ((struct FlagBits *)&obj->flags20E)->bit2 = 0;
    ((struct FlagBits *)&obj->flags20F)->bit2 = 1;
}

/* Launch obj from its parent (obj->child): 0x14 pixels in front of it and 0xB above when the
 * parent faces sideways (variant 0), 8 pixels below it when it faces down (variant 1), with a
 * speed picked at random from obj->tbl. Small shots (kind 0) also pick a random travel length;
 * big ones (kind 1) take their speed from another row of the table. */
void spawn_random_offset(struct CompanionObj *obj, u8 kind)
{
    u16 *tbl;
    u8 *parentBody;
    struct CompanionObj *parent;
    s32 variant;
    u32 speed;
    u32 length;
    u32 pick;
    u32 *lengthCopy;
    u32 *lengthLeft;
    s32 zOff;

    parentBody = (u8 *)obj->child + 0x58;
    tbl = (u16 *)obj->tbl;
    if (kind == 0)
    {
        pick = rand_below(4, mt19937_next());
        lengthLeft = &obj->unk2C8;
        lengthCopy = &obj->stepLen;
        length = tbl[pick + 12];
        *lengthCopy = length;
        *lengthLeft = length;
        speed = tbl[rand_below(4, mt19937_next()) + 16];
    }
    else if (kind == 1)
    {
        speed = tbl[rand_below(4, mt19937_next())];
    }
    /* the parent's variant, at +0x1BE */
    variant = *(s16 *)(parentBody + 0x166);
    switch (variant)
    {
    case 0:
        parent = obj->child;
        if ((parent->sprite->mirror & 0x40) != 0)
        {
            obj_set_or_add_pos((struct FieldObj *)obj, parent->x - 0x1400, parent->y, parent->z + parent->dz + 0xB00, 1, variant);
            obj->vx = -speed;
            obj->vy = variant;
        }
        else
        {
            zOff = 0xB00;
            obj_set_or_add_pos((struct FieldObj *)obj, parent->x + 0x1400, parent->y, parent->z + zOff + parent->dz, 1, variant);
            obj->vx = speed;
            obj->vy = variant;
        }
        break;
    case 1:
        zOff = 0xB00;
        obj_set_or_add_pos((struct FieldObj *)obj, obj->child->x, obj->child->y + 0x800, obj->child->z + zOff + obj->child->dz, variant, 0);
        obj->vx = 0;
        obj->vy = speed;
        break;
    }
    obj->sprite->animSpeed = 0x10;
    ((struct StateBits *)&obj->state)->low3 = 1;
    obj_set_active((struct FieldObj *)obj, 1);
    obj_set_sprite_link((struct FieldObj *)obj, 1);
}

/* Tests whether the companion's hit volume (its position and reach, per variant) overlaps the box.
   The six iwram_div calls are kept for the original's timing; their results are not used. */
u32 box_fx8_div_and_dispatch(void *self, struct CompanionObj *obj, struct BoxVol *box)
{
    s32 xMinus;
    s32 xPlus;
    s32 yMinus;
    s32 yPlus;
    s32 zUp;
    s32 zDown;

    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->x, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->y, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->z + obj->dz, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->x, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->y, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->z + box->dz, 0x100);
    switch (obj->variant)
    {
    case 0:
        if ((obj->sprite->mirror & 0x40) != 0)
        {
            xMinus = 0x6400;
            xPlus = 0;
            yMinus = 0x400;
            yPlus = yMinus;
            zUp = 0x400;
            zDown = 0;
        }
        else
        {
            xMinus = 0;
            xPlus = 0x6400;
            yMinus = 0x400;
            yPlus = yMinus;
            zUp = 0x400;
            zDown = 0;
        }
        break;
    case 1:
        xMinus = 0x400;
        xPlus = xMinus;
        yMinus = 0;
        yPlus = 0x6400;
        zUp = 0x400;
        zDown = 0;
        break;
    }
    if (obj->x + xPlus >= box->x && obj->x - xMinus <= box->x && obj->y + yPlus >= box->y
        && obj->y - yMinus <= box->y && obj->z + obj->dz + zUp >= box->z + box->dz
        && obj->z + obj->dz - zDown <= box->z + box->dz)
        return 1;
    return 0;
}

/* Tells whether `other` is inside obj's sensor. Variant 0 looks sideways: other's x must lie
 * within half of size278 either side of obj's x. Variant 1 looks up: other's y must lie between
 * obj's y and size27C above it. Both need a sensor of kind 1. Returns 1 if it is, else 0. */
u8 entry_within_reach(struct CompanionObj *obj, struct CompanionObj *other)
{
    struct Sensor *sensor = obj->sensor;

    if (obj->variant == 0)
    {
        if (sensor->kind == 1)
        {
            u16 half = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->size278, 2);

            if (obj->x - half <= other->x && obj->x + half >= other->x)
                return 1;
        }
    }
    else if (obj->variant == 1 && sensor->kind == 1)
    {
        if (obj->y >= other->y && obj->y - obj->size27C <= other->y)
            return 1;
    }
    return 0;
}
