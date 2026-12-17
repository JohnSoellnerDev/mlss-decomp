/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-
 * frame draw flags. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/partner.h"
#include "struct/mode3.h"
#include "struct/record.h"
#include "struct/sprite.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/companion_ai.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

struct Owner
{
    u8 filler0[0x28];
    struct Partner *party[4];
    u8 filler38[0x200 - 0x38];
    struct Partner *unk200[2];
    u8 unk208;
};

struct Enemy
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 filler25[0x34 - 0x25];
    s32 unk34;
    s32 unk38;
    u8 filler3C[0x52 - 0x3C];
    u16 unk52;
    u8 filler54[0x100 - 0x54];
    u16 wanderDist[4];
    u8 filler108[0x130 - 0x108];
    u16 wanderSteps[2];
    u8 filler134[0x198 - 0x134];
    void *unk198;
    void *unk19C;
    void *unk1A0[2];
    u8 filler1A8[0x1B0 - 0x1A8];
    struct Record *rec;
    s16 *sensor;
    u8 filler1B8[0x1BA - 0x1B8];
    u16 unk1BA;
    u8 filler1BC[0x1D0 - 0x1BC];
    u16 index;
    u16 unk1D2;
    u16 unk1D4;
    u8 unk1D6;
    u8 filler1D7[0x1D8 - 0x1D7];
    u16 unk1D8;
    u8 filler1DA[0x1DC - 0x1DA];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x20C - 0x1EC];
    u8 unk20C;
    u8 unk20D;
    u8 unk20E;
    u8 unk20F;
    u8 unk210;
    u8 filler211[0x214 - 0x211];
    u8 unk214;
    u8 filler215[0x216 - 0x215];
    u8 unk216;
    u8 filler217[0x23B - 0x217];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 unk23E;
    u8 filler240[0x242 - 0x240];
    s16 vx;
    s16 vy;
    u8 filler246[0x276 - 0x246];
    u16 unk276;
    u8 filler278[0x27A - 0x278];
    u16 unk27A;
    u8 filler27C[0x283 - 0x27C];
    u8 unk283;
    u8 filler284[0x294 - 0x284];
    struct Sprite *sprite;
    u8 filler298[0x2B6 - 0x298];
    u8 unk2B6;
    u8 filler2B7[0x2C4 - 0x2B7];
    s32 unk2C4;
    u8 filler2C8[0x2D4 - 0x2C8];
    s32 unk2D4;
    u8 filler2D8[0x2DC - 0x2D8];
    s16 zspeed;
    u16 runLeft;
    u8 filler2E0[0x2E4 - 0x2E0];
    s32 unk2E4;
    s32 unk2E8;
    s32 unk2EC;
    u32 unk2F0;
    u32 unk2F4;
    s16 unk2F8;
    u8 filler2FA[0x30A - 0x2FA];
    u16 unk30A;
    u16 unk30C;
    s16 unk30E;
    s16 unk310;
    u8 filler312[0x328 - 0x312];
    s32 unk328;
    s32 unk32C;
    u8 filler330[0x338 - 0x330];
    void *unk338;
    u8 filler33C[0x33D - 0x33C];
    u8 unk33D;
    u8 unk33E;
    u8 filler33F[0x344 - 0x33F];
    struct Enemy *body;
};
struct Obj;
u8 step_pos_xyz(struct Obj *obj);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void start_move_to_3d(struct Enemy *obj, s32 x, s32 y, s32 z, u16 speed, SlotFlagArg flag);
extern u8 *gMathRoutines;
void wander_to_edge(void *obj, u32 a, s32 b);
void start_move_2d(struct Enemy *obj, s32 x, s32 y, u16 frames, ByteArg flag);
void start_axis_move(struct Enemy *ent, s32 a, s32 b, s32 c);
void collide_react(struct Owner *owner, struct Enemy *ent, void *bro, u32 kick, u32 speed, s32 offX, s32 offY, u32 a, u32 b);

/*
 * Enemy state: lunges at a bro. Picks a random entry (0-3) of the enemy's parameter table at +0x100
 * for the speed and one of the two values at +0x130 for the kick, aims at the active bro (or the one
 * owner->unk208 bit 1 names) through collide_react with the table's x/y offsets at +0x140, rises by
 * sensor[5] pixels along z, takes the entry's sprite value from +0x108, clears the landing flag
 * (+0x1D6 bit 0) and moves on to enemy_fall_landing_step.
 */
void enemy_move_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai;
    u8 *params;
    s16 *sensor;
    u32 speed;
    u32 kick;
    u32 rise;
    u8 activeIdx;
    u8 broIdx;
    struct Partner *bro;

    ai = (u8 *)ent + 0x58;
    params = (u8 *)ent + 0x100;
    sensor = ent->sensor;
    ent->index = rand_below(4, mt19937_next());
    speed = *(u16 *)(params + ent->index * 2);
    kick = *(u16 *)(params + rand_below(2, mt19937_next()) * 2 + 0x30);
    rise = (u16)sensor[5];
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        broIdx = activeIdx;
    }
    else
    {
        broIdx = (((u32)owner->unk208) << 30) >> 31;
    }
    /* owner->party[broIdx] */
    bro = *(struct Partner **)((u8 *)owner + broIdx * 4 + 0x28);
    collide_react(owner, ent, bro, kick, speed, (s8)params[0x40], (s8)params[0x41], 0x22, 0);
    start_axis_move(ent, ent->posZ + (rise << 8), ent->runLeft, 0);
    obj_set_cell_coord((struct FieldObj *)ent, 0, 2);
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ((struct Mode3 *)&ent->unk24)->mode = 0;
    /* ai + 0x178 is ent->index */
    ent->sprite->animSpeed = *(u16 *)(params + *(u16 *)(ai + 0x178) * 2 + 8);
    ((struct Flags8 *)(ai + 0x17E))->bit0 = 0;
    *stateOut = (u32)enemy_fall_landing_step;
}

/*
 * Enemy state after enemy_move_axis: until the landing flag (+0x1D6 bit 0) is set, steps the lunge
 * (step_pos_xyz); when it ends, sets the floor height (sensor[4] pixels) and the fall speed (the
 * picked entry's u16 at params + 0x28) and sets the flag. Then drops the height unk18 by zspeed
 * each frame; on reaching the floor it either lunges again or hops to its partner, at random.
 */
void enemy_fall_landing_step(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *params;
    s16 *sensor;
    u8 moving;

    params = (u8 *)ent + 0x100;
    sensor = ent->sensor;
    if (((struct Flags8 *)&ent->unk1D6)->bit0 == 0)
    {
        if (ent->sprite->frame > 1)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        moving = step_pos_xyz((struct Obj *)ent);
        if (moving == 0)
        {
            /* unk2D4: floor height, 24.8 fixed point */
            ent->unk2D4 = (u16)sensor[4] << 8;
            ent->zspeed = *(u16 *)(params + ent->index * 2 + 0x28);
            ((struct Mode3 *)&ent->unk214)->mode = 1;
            ((struct Mode3 *)&ent->unk24)->mode = 0;
            ((struct Flags8 *)&ent->unk1D6)->bit0 = 1;
        }
    }
    else
    {
        if (ent->sprite->flags.bits.animDone)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        ent->unk18 = ent->unk18 - ent->zspeed;
        if (ent->unk18 <= ent->unk2D4)
        {
            ent->unk18 = ent->unk2D4;
            if (rand_below(0x64, mt19937_next()) & 1)
            {
                *stateOut = (u32)enemy_move_axis;
            }
            else
            {
                *stateOut = (u32)enemy_hop_to_partner;
            }
        }
    }
}

void enemy_hop_to_partner(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai;
    u8 *params;
    struct Record *rec;
    s16 *sensor;
    u32 speed;
    u32 scale;
    u32 rise;
    u8 activeIdx;
    struct Partner *bro;
    s32 dx;
    s32 dy;
    s32 len;
    s32 z;

    ai = (u8 *)ent + 0x58;
    params = (u8 *)ent + 0x100;
    rec = ent->rec;
    sensor = ent->sensor;
    ent->index = rand_below(4, mt19937_next());
    speed = *(u16 *)(ent->index * 2 + (u32)rec + 0x26);
    scale = *(u8 *)(ent->index + (u32)rec + 0x2E);
    rise = (u16)sensor[5];
    /* owner->party[...] */
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
        bro = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    else
        bro = *(struct Partner **)((u8 *)owner + ((((u32)owner->unk208) << 30) >> 31) * 4 + 0x28);
    dx = bro->posX - ent->posX;
    dy = bro->posY - ent->posY;
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, 0x10);
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, 0x10);
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy) << 4;
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, len) * scale;
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, len) * scale;
    z = bro->posZ + (rise << 8) - (ent->posZ + ent->unk18);
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
        bro = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    else
        bro = *(struct Partner **)((u8 *)owner + ((((u32)owner->unk208) << 30) >> 31) * 4 + 0x28);
    start_move_to_3d(ent, dx, dy, z, speed, (u8)1);
    obj_set_cell_coord((struct FieldObj *)ent, 0, 2);
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ((struct Mode3 *)&ent->unk24)->mode = 0;
    /* ai + 0x178 is ent->index */
    ent->sprite->animSpeed = *(u16 *)(params + *(u16 *)(ai + 0x178) * 2 + 8);
    ((struct Flags8 *)(ai + 0x17E))->bit0 = 0;
    *stateOut = (u32)enemy_move_axis;
}

/*
 * Enemy state: like enemy_fall_landing_step, but the fall speed comes from the record
 * (rec + 0x32, one u16 per index) and it always goes back to enemy_move_axis. Until the
 * landing flag (+0x1D6 bit 0) is set, steps the lunge (step_pos_xyz); when it ends, sets the
 * floor height (sensor[4] pixels) and the fall speed and sets the flag. Then drops the height
 * unk18 by zspeed each frame until it reaches the floor.
 */
void enemy_state_step_xyz(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Record *rec;
    s16 *sensor;
    u8 moving;

    rec = ent->rec;
    sensor = ent->sensor;
    if (((struct Flags8 *)&ent->unk1D6)->bit0 == 0)
    {
        if (ent->sprite->frame > 1)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        moving = step_pos_xyz((struct Obj *)ent);
        if (moving == 0)
        {
            /* unk2D4: floor height, 24.8 fixed point */
            ent->unk2D4 = (u16)sensor[4] << 8;
            ent->zspeed = *(u16 *)((u8 *)rec + ent->index * 2 + 0x32);
            ((struct Mode3 *)&ent->unk214)->mode = 1;
            ((struct Mode3 *)&ent->unk24)->mode = 0;
            ((struct Flags8 *)&ent->unk1D6)->bit0 = 1;
        }
    }
    else
    {
        if (ent->sprite->flags.bits.animDone)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        ent->unk18 = ent->unk18 - ent->zspeed;
        if (ent->unk18 <= ent->unk2D4)
        {
            ent->unk18 = ent->unk2D4;
            *stateOut = (u32)enemy_move_axis;
        }
    }
}

/* Per-frame enemy update: draws the sprite with 0x40 while unk1D8 bit 1 is set (0x20 otherwise),
 * refreshes the "bro inside the enemy's box" bit 0 (set_box_flag_1d8), sets bit 1 when a bro has
 * state 4 (bro 0 only while bits 1 and 2 are clear) and a bro is active, clears it again once both
 * bros are at height 0, then runs the current state handler (unk1A0[0], the Ai's slot 0x148). */
void enemy_update_draw_flags(struct Owner *owner, struct Enemy *ent)
{
    u8 *ai;
    struct Sprite *sprite;
    u8 *flags;
    u8 broIdx;
    u8 *stateSlot;

    ai = (u8 *)ent + 0x58;
    sprite = ent->sprite;
    flags = (u8 *)&ent->unk1D8;
    sprite->animSpeed = (*flags << 30) >> 31 ? 0x40 : 0x20;
    set_box_flag_1d8(owner, ent, (u32 *)ent->unk1A0);
    if ((((*flags << 29) >> 31) == 0 && ((*flags << 30) >> 31) == 0 && owner->party[0]->unk4 == 4) || owner->party[1]->unk4 == 4)
    {
        if (find_active_entry((u8 *)owner, &broIdx) != 0)
        {
            /* ai + 0x180 is ent->unk1D8 */
            ((struct Flags8 *)(ai + 0x180))->bit1 = 1;
        }
    }
    if (owner->unk200[0]->unk18 == 0 && owner->unk200[1]->unk18 == 0)
    {
        ((struct Flags8 *)(ai + 0x180))->bit1 = 0;
    }
    stateSlot = ai + 0x148;
    ((void (*)(struct Owner *, struct Enemy *, u8 *))(*(void **)stateSlot))(owner, ent, stateSlot);
}

/* Sets bit 0 of the enemy's flags at 0x1D8 while the owner's active partner stands inside the
 * enemy's sensor box (ent->sensor, in 16-px tiles, grown by 0x20 px on each side); clears it
 * when there is no active partner or it is outside. */
void set_box_flag_1d8(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    s16 *sensor;
    s16 box[8];
    u8 activeSlot;
    struct Partner *partner;

    sensor = ent->sensor;
    if (find_active_entry((u8 *)owner, &activeSlot) == 0)
    {
        ((struct Flags8 *)&ent->unk1D8)->bit0 = 0;
    }
    else
    {
        partner = *(struct Partner **)((u8 *)owner + activeSlot * 4 + 0x28);
        box[0] = *sensor * 0x10 - 0x20;
        sensor++;
        box[3] = *sensor * 0x10 - 0x20;
        sensor++;
        box[1] = *sensor * 0x10 + 0x20;
        box[2] = sensor[1] * 0x10 + 0x20;
        if (point_in_box(box, (struct SceneObj *)partner, 0x7FFF, 0) == 0)
        {
            ((struct Flags8 *)&ent->unk1D8)->bit0 = 0;
        }
        else
        {
            ((struct Flags8 *)&ent->unk1D8)->bit0 = 1;
        }
    }
}

/* Enemy state: starts a slow fall (1 px a frame, sprite mode 4). It remembers its current height
   (posZ + unk18) in unk2C4 and picks where the fall ends (unk2D4, compared with posZ + unk18): with
   a 3% chance at height 0x1800, otherwise 0x2400 (36 px) below where it is now. Clears the landing
   flag (+0x1D6 bit 0), sets bit 1 and goes on in fall_landing_active. */
void enemy_start_fall(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 chance[2];
    u8 *roll;
    s32 percent;

    ent->unk2C4 = ent->posZ + ent->unk18;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = rand_below(100, mt19937_next());
    percent = (s8)*(volatile u8 *)chance;
    if ((s8)*(volatile u8 *)roll - percent < 0)
        ent->unk2D4 = 0x1800;
    else
        ent->unk2D4 = ent->posZ + ent->unk18 - 0x2400;
    ent->zspeed = 0x100;
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    /* ai + 0x17E is ent->unk1D6 */
    ((struct Flags8 *)(ai + 0x17E))->bit0 = 0;
    ((struct Flags8 *)(ai + 0x17E))->bit1 = 1;
    *stateOut = (u32)fall_landing_active;
}

/* Enemy state: drop the height by zspeed each frame. When the enemy touches something
 * (unk24 bits 15-16), or comes within 0x2D00 of the active bro's height, pick the next state:
 * chase that bro (enemy_seek_partner_axis) if unk1D8 bit 0 (the bro is inside the enemy's box,
 * see set_box_flag_1d8) and bit 1 are both set, otherwise wander (start_axis_wander_alt).
 * With no active bro the in-box flag is cleared and the fall goes on. */
void fall_landing_pick_1d8(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 broIdx;
    struct Partner *bro;

    ent->unk18 = ent->unk18 - ent->zspeed;
    if ((*(u32 *)&ent->unk24 & 0x18000) != 0)
    {
        if ((((u32)*(u8 *)&ent->unk1D8) << 31) != 0 && (s32)(((u32)*(u8 *)&ent->unk1D8) << 30) < 0
            && find_active_entry((u8 *)owner, &broIdx) != 0)
        {
            *stateOut = (u32)enemy_seek_partner_axis;
            return;
        }
        *stateOut = (u32)start_axis_wander_alt;
        return;
    }
    if (find_active_entry((u8 *)owner, &broIdx) == 0)
    {
        ((struct Flags8 *)&ent->unk1D8)->bit0 = 0;
        return;
    }
    /* owner->party[broIdx] */
    bro = *(struct Partner **)((u8 *)owner + broIdx * 4 + 0x28);
    if (ent->posZ + ent->unk18 > bro->posZ + bro->unk18 + 0x2D00)
    {
        return;
    }
    if ((((u32)*(u8 *)&ent->unk1D8) << 31) != 0 && (s32)(((u32)*(u8 *)&ent->unk1D8) << 30) < 0)
    {
        *stateOut = (u32)enemy_seek_partner_axis;
    }
    else
    {
        *stateOut = (u32)start_axis_wander_alt;
    }
}

void enemy_seek_partner_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 one = 1;
    u8 idx;

    if (find_active_entry((u8 *)owner, &idx) == 0)
    {
        wander_to_edge(ent, 0x40, wanderDist);
        start_axis_move(ent, height, 0, 1);
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
        *stateOut = (u32)walk_step_z_plain;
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
        *stateOut = (u32)advance_and_step_z_alt;
    }
}
/* Sensor check for one enemy: its facing size is set from the flags, and while the owner has an
   active party member in its sensor box, bit 1 of the enemy's AI block (ai + 0x180) is set. The bit is
   cleared once both of the owner's unk200 partners are idle. Then the enemy's state handler (ai + 0x148)
   runs with the owner, the enemy and its slot. */
void enemy_check_owner_box(struct Owner *owner, struct Enemy *ent)
{
    u8 *ai;
    u8 *flags;
    s16 *sensor;
    struct Sprite *sprite;
    s16 box[8];
    u8 slot;
    struct Partner *partner;
    s16 pixX;
    s16 pixY;
    u8 *handler;

    ai = (u8 *)ent + 0x58;
    sensor = (s16 *)((u8 *)ent->sensor + 8);
    sprite = ent->sprite;
    flags = (u8 *)&ent->unk1D8;
    sprite->animSpeed = (s32)((u32)*flags << 30) < 0 ? 0x40 : 0x20;
    set_box_flag_1d8(owner, ent, (u32 *)ent->unk1A0);
    if (((s32)((u32)*flags << 29) >= 0 && (s32)((u32)*flags << 30) >= 0 && owner->party[0]->unk4 == 4)
        || owner->party[1]->unk4 == 4)
    {
        if (find_active_entry((u8 *)owner, &slot) != 0)
        {
            partner = *(struct Partner **)((u8 *)owner + slot * 4 + 0x28);
            pixX = ent->posX / 0x100;
            pixY = ent->posY / 0x100;
            box[0] = pixX - sensor[0] * 0x10;
            sensor++;
            box[3] = pixY - sensor[0] * 0x10;
            sensor++;
            box[1] = pixX + sensor[0] * 0x10;
            box[2] = pixY + sensor[1] * 0x10;
            if ((u8)point_in_box(box, (struct SceneObj *)partner, 0x7FFF, 0))
            {
                ((struct Flags8 *)(ai + 0x180))->bit1 = 1;
            }
        }
    }
    if (owner->unk200[0]->unk18 == 0 && owner->unk200[1]->unk18 == 0)
    {
        ((struct Flags8 *)(ai + 0x180))->bit1 = 0;
    }
    handler = ai + 0x148;
    ((void (*)(struct Owner *, struct Enemy *, u8 *))(*(void **)handler))(owner, ent, handler);
}

/* Enemy state: enemy_start_fall, but the fall goes on in fall_landing. Starts a slow fall (1 px a
   frame, sprite mode 4), remembers its current height (posZ + unk18) in unk2C4 and picks where the
   fall ends (unk2D4): with a 3% chance at height 0x1800, otherwise 0x2400 (36 px) below where it is
   now. Clears the landing flag (+0x1D6 bit 0) and sets bit 1. */
void enemy_start_fall_alt(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 chance[2];
    u8 *roll;
    s32 percent;

    ent->unk2C4 = ent->posZ + ent->unk18;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = rand_below(100, mt19937_next());
    percent = (s8)*(volatile u8 *)chance;
    if ((s8)*(volatile u8 *)roll - percent < 0)
        ent->unk2D4 = 0x1800;
    else
        ent->unk2D4 = ent->posZ + ent->unk18 - 0x2400;
    ent->zspeed = 0x100;
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    /* ai + 0x17E is ent->unk1D6 */
    ((struct Flags8 *)(ai + 0x17E))->bit0 = 0;
    ((struct Flags8 *)(ai + 0x17E))->bit1 = 1;
    *stateOut = (u32)fall_landing;
}
