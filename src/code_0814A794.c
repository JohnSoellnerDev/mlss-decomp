#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/flags8.h"
#include "struct/partner.h"
#include "struct/mode3.h"
#include "struct/record.h"
#include "struct/sprite.h"
#include "actor/companion_ai.h"
#include "enemy/enemy_ai_states.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_flags.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "scene/zone_hits.h"

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

struct Mode2
{
    u8 low : 2;
    u8 mode : 2;
    u8 rest : 4;
};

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

void load_box_oriented(s16 *box, struct Enemy *ent, u32 a, u32 b);
void reset_record_fields(struct Enemy *ent);
void run_state_handler(void);
void tick_store(void);
u8 step_pos_xyz(struct Enemy *ent);
u8 z_approach(struct Enemy *ent);
s8 zone_point_code(struct Owner *owner, struct Enemy *ent, u32 zero);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void start_move_to_3d(struct Enemy *obj, s32 x, s32 y, s32 z, u16 speed, SlotFlagArg flag);
extern u8 *gMathRoutines;
void wander_to_edge(void *obj, u32 a, s32 b);
void start_move_2d(struct Enemy *obj, s32 x, s32 y, u16 frames, ByteArg flag);
void start_axis_move(struct Enemy *ent, s32 a, s32 b, s32 c);
void collide_react(struct Owner *owner, struct Enemy *ent, void *bro, u32 kick, u32 speed, s32 offX, s32 offY, u32 a, u32 b);
extern const u8 gFrameAttrTable[];

struct Mode2At1
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

void enemy_seek_partner_axis_alt(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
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
    if ((((u32)*(u8 *)&ent->unk1D8) << 31) == 0) /* bit 0 clear */
    {
        return 0;
    }
    if (find_active_entry((u8 *)owner, &slot) == 0)
    {
        return 0;
    }
    if ((s32)(((u32)*(u8 *)&ent->unk1D8) << 30) >= 0) /* bit 1 clear */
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
    ((struct Mode2At1 *)&ent->sprite->flags)->mode = 1;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    obj_load_record((struct RecObj *)ent->sprite, 1, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->unk20 = *((u8 *)rec + ent->index);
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
        if (((struct Flags8 *)&ent->sprite->flags)->bit3)
        {
            if (find_active_entry((u8 *)owner, &activeIndex) != 0)
            {
                partyIndex = activeIndex;
            }
            else
            {
                partyIndex = (((u32)owner->unk208) << 30) >> 31;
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
            start_move_to_3d(ent, dx, dy, dz, *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 8), (u8)1);
            obj_load_record((struct RecObj *)ent->sprite, 0, 2, (void (*)(void *, s32))0, 0);
            sprite_step_e6a0(ent->sprite);
            ent->sprite->unk20 = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 4);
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
        if (step_pos_xyz(ent) == 0)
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
        broIdx = (((u32)owner->unk208) << 30) >> 31;
    }
    /* owner->party[broIdx] */
    bro = *(struct Partner **)((u8 *)owner + broIdx * 4 + 0x28);
    ent->unk2C4 = ent->posZ + ent->unk18;
    aboveBro = (u16)sensor[4];
    ent->unk2D4 = bro->posZ + (aboveBro << 8);
    /* ai + 0x178 is ent->index */
    ent->zspeed = *(u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2 + 0x14);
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
        partner = *(struct Partner **)((u8 *)owner + ((((u32)owner->unk208) << 30) >> 31) * 4 + 0x28);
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
        start_move_to_3d(ent, partner->posX, partner->posY, partner->posZ + rise, frames, (u8)0);
    }
    else
    {
        start_move_to_3d(ent, dx, dy, dz, frames, (u8)1);
    }
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    ent->sprite->unk20 = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x1C);
    *stateOut = (u32)step_xyz_or_set_handler;
}
