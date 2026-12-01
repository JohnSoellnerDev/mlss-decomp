#include "global.h"
#include "ram_routines.h"

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

// A byte stack argument whose slot address is formed before the value: a BLKmode one-byte
// aggregate (the zero-length array keeps it out of a register), stored straight into the slot.
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

struct Flags8
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Mode3
{
    u8 mode : 3;
    u8 rest : 5;
};

struct Mode2
{
    u8 low : 2;
    u8 mode : 2;
    u8 rest : 4;
};

struct Sprite
{
    u8 filler0[0x11];
    u8 unk11;
    u8 unk12;
    u8 filler13[0x20 - 0x13];
    s8 unk20;
    u8 unk21;
    u8 filler22[0x23 - 0x22];
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
    s16 unk2C;
};

struct Record
{
    u8 filler0[0x14];
    u16 unk14[3];
    u16 unk1A;
    u8 filler1C[0x2E - 0x1C];
    u16 unk2E;
    u16 unk30;
    u16 unk32;
    u16 unk34;
    u16 speeds[4];
    u8 unk3E;
};

struct Partner
{
    u8 filler0[4];
    s16 unk4;
    u8 filler6[0xC - 6];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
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

void obj_set_active(struct Enemy *ent, u32 zero);
void obj_set_sprite_link(struct Enemy *ent, u32 zero);
void enemy_move_checked(void);
void enemy_check_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
u8 find_active_entry(struct Owner *owner, u8 *idx);
void load_box_oriented(s16 *box, struct Enemy *ent, u32 a, u32 b);
u32 boxes_overlap_oriented(s16 *box, struct Enemy *ent, void *entry, s32 zAbove, s32 zBelow);
void reset_record_fields(struct Enemy *ent);
void run_state_handler(void);
void enemy_collide_settle(void);
void enemy_start_bump(void);
void enemy_hop_3d(void);
void tick_store(void);
u8 step_pos_xyz(struct Enemy *ent);
u8 z_approach(struct Enemy *ent);
void enemy_deactivate_body(struct Enemy *body);
void enemy_zone_pick(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
s8 zone_point_code(struct Owner *owner, struct Enemy *ent, u32 zero);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void enemy_jump_partner(void);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void enemy_follow_or_hop(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void behavior_fall_step(void);
void enemy_update_landing(void);
void enemy_move_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_hop_to_partner(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_fall_landing_step(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void start_move_to_3d(struct Enemy *obj, s32 x, s32 y, s32 z, u16 speed, ByteArg flag);
extern u8 *gMathRoutines;
void wander_to_edge(void *obj, u32 a, s32 b);
void start_move_2d(struct Enemy *obj, s32 x, s32 y, u16 frames, ByteArg flag);
void walk_step_z_plain(void);
void walk_step_z(void);
void advance_and_step_z(void);
void advance_and_step_z_alt(void);
void start_axis_move(struct Enemy *ent, s32 a, s32 b, s32 c);
void obj_set_cell_coord(void *ent, u32 cell, u32 arg);
void collide_react(struct Owner *owner, struct Enemy *ent, void *bro, u32 kick, u32 speed, s32 offX, s32 offY, u32 a, u32 b);
void set_box_flag_1d8(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_aim_at_entry(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_seek_partner_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void start_axis_wander_alt(void);
void sprite_step_e6a0(void *spr);
extern const u8 gFrameAttrTable[];
void obj_set_or_add_pos(void *obj, s32 a, s32 b, s32 c, u32 d, u32 e);
void start_handler_acfd(void);
void fall_landing_active(void);
void fall_landing(void);
u8 point_in_box(s16 *bounds, struct Partner *obj, s32 zMaxIn, s32 zMinIn);

/* One frame of a bump-attack enemy's 3D move: the position orbits its base point on the two
   angle-driven ellipses (amplitude unk2F0/unk2F4, angles unk328/unk32C), the amplitude and angle
   speeds grow by the record's rise step, and when the height progress passes 0x13FFF the enemy is
   deactivated and settles. */
void bump_attack_enemy_move_3d_step(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Enemy *body;
    s32 cosScaled;
    s32 sinScaled;
    u16 riseStep;

    body = ent->body;
    cosScaled = gCosineTable[(body->unk32C / 0x100) & 0xFF] / 0x40;
    sinScaled = gSineTable[(body->unk328 / 0x100) & 0xFF] / 0x40;
    body->posX = body->unk2E4 + cosScaled * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body->unk2F4, 0x100);
    body->posY = body->unk2E8 + sinScaled * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(body->unk2F0, 0x100);
    riseStep = *(u16 *)(body->index * 2 + (u32)body->rec + 0x42);
    body->unk18 += riseStep;
    body->unk30A = riseStep;
    body->unk30C = riseStep + 0x80;
    body->unk2F4 += (s16)body->unk30A;
    if ((s32)body->unk2F4 < 0 || (s32)body->unk2F4 > riseStep + 0xC00)
    {
        body->unk2F4 = riseStep + 0xC00;
    }
    body->unk2F0 += (s16)body->unk30C;
    if ((s32)body->unk2F0 < 0 || (s32)body->unk2F0 > riseStep + 0xC00)
    {
        body->unk2F0 = riseStep + 0xC00;
    }
    body->unk32C += body->unk30E;
    if (body->unk32C > 0xFF00)
    {
        body->unk32C = 0;
    }
    body->unk328 += body->unk310;
    if (body->unk328 > 0xFF00)
    {
        body->unk328 = 0;
    }
    body->vx = body->posX - body->unk34;
    body->vy = body->posY - body->unk38;
    if (body->unk18 > 0x13FFF)
    {
        obj_set_active(body, 0);
        obj_set_sprite_link(body, 0);
        {
            u8 *p = &ent->unk20D;
            *p = *p | 4;
        }
        *stateOut = (u32)enemy_collide_settle;
    }
}

/* Puts the object `part` next to the enemy it is linked to (part->body), on the side that enemy
 * faces: gFrameAttrTable turns its facing (unk24 bits 0-2) into a quarter, 0 up, 1 right,
 * 2 down, 3 left. Up is part->unk276 above it; the heights are above the enemy's own (posZ +
 * unk18), 0x900 up/down, 0xF00 at the sides. */
void enemy_place_body_quadrant(struct Enemy *part)
{
    struct Enemy *carrier;
    u8 quarter;

    carrier = part->body;
    quarter = gFrameAttrTable[((((u32)carrier->unk216 << 28) >> 30) << 4) + (((u32)carrier->unk24 << 29) >> 29) + 8];
    switch (quarter)
    {
    case 0:
        obj_set_or_add_pos(part, carrier->posX, carrier->posY - part->unk276, carrier->posZ + carrier->unk18 + 0x900, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos(part, carrier->posX + 0xA00, carrier->posY + 0x500, carrier->posZ + carrier->unk18 + 0xF00, 1, 0);
        break;
    case 2:
        obj_set_or_add_pos(part, carrier->posX, carrier->posY + 0x300, carrier->posZ + carrier->unk18 + 0x900, 1, 0);
        break;
    case 3:
        obj_set_or_add_pos(part, carrier->posX - 0xA00, carrier->posY + 0x500, carrier->posZ + carrier->unk18 + 0xF00, 1, 0);
        break;
    }
}

/* Returns 1 when the enemy's oriented hit box overlaps the owner's active companion (the entry
   find_active_entry picks), 0 when there is no active companion or they don't overlap. */
u32 enemy_touches_companion_oriented(struct Owner *owner, struct Enemy *ent)
{
    s16 box[8];
    u8 activeIdx;
    struct Partner *partner;
    u32 touching;

    if (find_active_entry(owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    load_box_oriented(box, ent, 0x11, 0x1C);
    touching = boxes_overlap_oriented(box, ent, partner, box[4], box[5]);
    if ((u8)touching)
    {
        touching = 1;
    }
    return touching;
}

/* Puts the enemy to sleep: marks it dormant, clears the body's active bit, resets its record,
 * deactivates the body, and installs the idle state (run_state_handler, enemy_collide_settle). */
void enemy_go_dormant_b(struct Owner *owner, struct Enemy *ent)
{
    struct Enemy *body;

    {
        u8 *p = &ent->unk33E;
        *p = *p | 0x10;
    }
    body = ent->body;
    ((struct Flags8 *)&body->unk20D)->bit2 = 0;
    reset_record_fields(ent);
    enemy_deactivate_body(ent->body);
    ent->unk1D4 = 0;
    {
        u8 *p = &ent->unk33D;
        *p = *p | 8;
    }
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_collide_settle;
}

/* Returns 1 when the enemy's hit box overlaps the active companion's box, 0 otherwise (or when no
   companion is active). */
u8 enemy_companion_hit(struct Owner *owner, struct Enemy *ent)
{
    s16 box[8];
    u8 activeIdx;
    struct Partner *partner;

    if (find_active_entry(owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    load_box_oriented(box, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(box, ent, partner, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* Falls the enemy home in 3D, one step per frame. When its last step is done it sets the landing
 * height (posZ + unk18), clears unk2F4, loads the wait timer (unk1D2) from the record's byte table
 * at rec + index + 0x52, then hands over to tick_store, which runs the timer out before
 * enemy_start_bump. */
void enemy_z_fall_step(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Record *rec;
    u8 moving;

    rec = ent->rec;
    moving = step_pos_xyz(ent);
    if (moving == 0)
    {
        ent->unk2EC = ent->posZ + ent->unk18;
        ent->unk2F4 = 0;
        ent->unk1D2 = *(u8 *)(ent->index + (u32)rec + 0x52);
        stateOut[0] = (u32)tick_store;
        stateOut[3] = (u32)enemy_start_bump;
    }
}

/* Falling state: moves the enemy by its velocity (vx, vy) each frame while z_approach brings it down
 * to its height. Then the hover centre (unk2EC) becomes posZ + unk18, the bob phase (unk2F4) is
 * cleared, and the enemy goes on to enemy_hop_3d. */
void enemy_fall_pos(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    u8 done;

    ent->posX = ent->posX + ent->vx;
    ent->posY = ent->posY + ent->vy;
    done = z_approach(ent);
    if (done == 0)
    {
        ent->unk2EC = ent->posZ + ent->unk18;
        ent->unk2F4 = 0;
        stateOut[0] = (u32)enemy_hop_3d;
    }
}

/* Ends a bump attack: sets bit 4 of unk33E, resets the enemy's record, sets its landing height to just
 * above its current z (posZ + unk18), clears unk2F4 and unk1D4, sets unk2F8 to 0x10, and switches it
 * to enemy_update_landing with enemy_start_bump as the sub-state. */
void bump_attack_enemy_reset_idle(struct Owner *owner, struct Enemy *ent)
{
    {
        u8 *flags = &ent->unk33E;
        *flags = *flags | 0x10;
    }
    reset_record_fields(ent);
    ent->unk2EC = ent->posZ + ent->unk18;
    ent->unk2F4 = 0;
    {
        u16 timer = 0x10;
        ent->unk2F8 = timer;
    }
    ent->unk1D4 = 0;
    ent->unk198 = enemy_update_landing;
    ent->unk1A0[0] = enemy_start_bump;
}

/* Clears the body's motion flags: bit 3 of unk20D, bits 5-7 of unk20C and bit 2 of unk20F. */
void clear_obj_flags(struct Enemy *body)
{
    ((struct Flags8 *)&body->unk20D)->bit3 = 0;
    ((struct Flags8 *)&body->unk20C)->bit6 = 0;
    ((struct Flags8 *)&body->unk20C)->bit7 = 0;
    ((struct Flags8 *)&body->unk20C)->bit5 = 0;
    ((struct Flags8 *)&body->unk20F)->bit2 = 0;
}

struct Mode2At1
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* Ends a fall: the enemy goes to mode 4, the sprite's mode bits are cleared,
 * its vertical speed is set from the record's first speed, and the next state is enemy_check_axis. */
void enemy_fall_end_state(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    ((struct Mode2At1 *)&ent->sprite->unk12)->mode = 0;
    ent->zspeed = ent->rec->speeds[0];
    *stateOut = (u32)enemy_check_axis;
}

/* Enemy state while it falls: drops the height (unk18) by zspeed each frame, copies the body's unk52 into
   the body's unk1BA, and adds the gravity (unk1D2) to zspeed. When the height reaches the floor it is set
   to 0 and the state moves on to enemy_fall_end_state. */
void enemy_fall_decay(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Enemy *body;

    ent->unk18 = ent->unk18 - ent->zspeed;
    body = ent->body;
    body->unk1BA = body->unk52;
    ent->zspeed += ent->unk1D2;
    if (ent->unk18 <= 0)
    {
        ent->unk18 = 0;
        *stateOut = (u32)enemy_fall_end_state;
    }
}

/* Counts an enemy body's wait timer (unk1D4) up one frame and sets its unk23B to 0xF0. Once the count passes 0x3B, the body is deactivated, loses its sprite link, and the enemy's state becomes enemy_move_checked. */
void enemy_timer_expire(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    struct Enemy *body;
    s32 frames;

    body = ent->body;
    body->unk23B = 0xF0;
    frames = body->unk1D4 + 1;
    body->unk1D4 = frames;
    if ((u16)frames > 0x3B)
    {
        obj_set_active(ent->body, 0);
        obj_set_sprite_link(ent->body, 0);
        *stateOut = (u32)enemy_move_checked;
    }
}

/* When the enemy is in its zone (zone_point_code finds it, code not -1), picks one of the record's four entries at
 * random, takes its value as unk1D2, and sets the enemy to jump to its partner (mode 0). */
void enemy_zone_pick(struct Owner *owner, struct Enemy *ent, u32 *stateOut)
{
    s8 zoneHit;
    u8 pick;

    zoneHit = zone_point_code(owner, ent, 0);
    if (zoneHit != -1)
    {
        pick = rand_below(4, mt19937_next());
        ent->unk1D2 = *(u8 *)(pick + (u32)ent->rec + 0x2A);
        ent->index = pick;
        ((struct Mode3 *)&ent->unk214)->mode = 0;
        *stateOut = (u32)enemy_jump_partner;
    }
}

// Puts an enemy body to sleep: it goes inactive and unlinks from its sprite, its
// movement flags are cleared, and its sprite is reloaded with record 0xF.
void enemy_deactivate_body(struct Enemy *body)
{
    obj_set_active(body, 0);
    obj_set_sprite_link(body, 0);
    ((struct Flags8 *)&body->unk20D)->bit5 = 0;
    ((struct Flags8 *)&body->unk20D)->bit6 = 0;
    ((struct Flags8 *)&body->unk20D)->bit3 = 1;
    {
        u8 *flags20E = &body->unk20E;
        *flags20E = *flags20E | 4;
    }
    *(u32 *)((u8 *)body + 0x20C) = (*(u32 *)((u8 *)body + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        u8 *flags20F = &body->unk20F;
        *flags20F = *flags20F | 4;
    }
    obj_load_record(body->sprite, 0xF, -1, 0, 0);
}

// Raises the enemy by its vertical speed. When its offset (unk52) falls below its height
// (unk283), it lands: flags are cleared, the sprite link is dropped and the state moves to
// enemy_zone_pick. owner is unused here.
void enemy_check_axis(struct Owner *owner, struct Enemy *enemy, u32 *nextState)
{
    s32 offY;

    enemy->unk18 = enemy->unk18 + enemy->zspeed;
    offY = *(s16 *)&enemy->unk52;
    if (offY < -enemy->unk283)
    {
        ((struct Flags8 *)&enemy->unk20C)->bit7 = 0;
        ((struct Flags8 *)&enemy->unk20C)->bit6 = 0;
        ((struct Flags8 *)&enemy->unk20C)->bit5 = 0;
        obj_set_sprite_link(enemy, 0);
        ((struct Flags8 *)&enemy->unk20F)->bit2 = 0;
        *nextState = (u32)enemy_zone_pick;
    }
}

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
    if (find_active_entry(owner, &activeIdx) != 0)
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
    obj_set_cell_coord(ent, 0, 2);
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ((struct Mode3 *)&ent->unk24)->mode = 0;
    /* ai + 0x178 is ent->index */
    ent->sprite->unk20 = *(u16 *)(params + *(u16 *)(ai + 0x178) * 2 + 8);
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
        if (ent->sprite->unk23 > 1)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        moving = step_pos_xyz(ent);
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
        if (((struct Flags8 *)&ent->sprite->unk12)->bit3)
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

NONMATCH("asm/code_08149500/enemy_hop_to_partner.s", void enemy_hop_to_partner(struct Owner *owner, struct Enemy *ent, u32 *stateOut))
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
    if (find_active_entry(owner, &activeIdx) != 0)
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
    if (find_active_entry(owner, &activeIdx) != 0)
        bro = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    else
        bro = *(struct Partner **)((u8 *)owner + ((((u32)owner->unk208) << 30) >> 31) * 4 + 0x28);
    start_move_to_3d(ent, dx, dy, z, speed, (ByteArg)(u8)1);
    obj_set_cell_coord(ent, 0, 2);
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ((struct Mode3 *)&ent->unk24)->mode = 0;
    /* ai + 0x178 is ent->index */
    ent->sprite->unk20 = *(u16 *)(params + *(u16 *)(ai + 0x178) * 2 + 8);
    ((struct Flags8 *)(ai + 0x17E))->bit0 = 0;
    *stateOut = (u32)enemy_move_axis;
}
END_NONMATCH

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
        if (ent->sprite->unk23 > 1)
        {
            ((struct Mode3 *)&ent->unk214)->mode = 0;
        }
        moving = step_pos_xyz(ent);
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
        if (((struct Flags8 *)&ent->sprite->unk12)->bit3)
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
    sprite->unk20 = (*flags << 30) >> 31 ? 0x40 : 0x20;
    set_box_flag_1d8(owner, ent, (u32 *)ent->unk1A0);
    if ((((*flags << 29) >> 31) == 0 && ((*flags << 30) >> 31) == 0 && owner->party[0]->unk4 == 4) || owner->party[1]->unk4 == 4)
    {
        if (find_active_entry(owner, &broIdx) != 0)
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
    if (find_active_entry(owner, &activeSlot) == 0)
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
        if (point_in_box(box, partner, 0x7FFF, 0) == 0)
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
            && find_active_entry(owner, &broIdx) != 0)
        {
            *stateOut = (u32)enemy_seek_partner_axis;
            return;
        }
        *stateOut = (u32)start_axis_wander_alt;
        return;
    }
    if (find_active_entry(owner, &broIdx) == 0)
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

NONMATCH("asm/code_08149500/enemy_seek_partner_axis.s", void enemy_seek_partner_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut))
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 one = 1;
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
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
        dx = (dx / scale) * 160;
        dy = (dy / scale) * 160;
        zTarget = partner->posZ + partner->unk18 + 0x2000;
        start_move_2d(ent, dx, dy, 0x28, one);
        start_axis_move(ent, zTarget, 0x28, 1);
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
        ((struct Flags8 *)&ent->unk1D8)->bit2 = 1;
        *stateOut = (u32)advance_and_step_z_alt;
    }
}
END_NONMATCH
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
    sprite->unk20 = (s32)((u32)*flags << 30) < 0 ? 0x40 : 0x20;
    set_box_flag_1d8(owner, ent, (u32 *)ent->unk1A0);
    if (((s32)((u32)*flags << 29) >= 0 && (s32)((u32)*flags << 30) >= 0 && owner->party[0]->unk4 == 4)
        || owner->party[1]->unk4 == 4)
    {
        if (find_active_entry(owner, &slot) != 0)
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
            if ((u8)point_in_box(box, partner, 0x7FFF, 0))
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

NONMATCH("asm/code_08149500/enemy_seek_partner_axis_alt.s", void enemy_seek_partner_axis_alt(struct Owner *owner, struct Enemy *ent, u32 *stateOut))
{
    s32 wanderDist = 0x200;
    u8 one = 1;
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
    {
        wander_to_edge(ent, 0x40, wanderDist);
        start_axis_move(ent, 0x6C00, 0, 1);
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
        *stateOut = (u32)walk_step_z;
    }
    else
    {
        struct Partner *partner;
        s32 dy;
        s32 dx;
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
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 1;
        ((struct Flags8 *)&ent->unk1D8)->bit2 = 1;
        *stateOut = (u32)advance_and_step_z;
    }
}
END_NONMATCH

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
    if (find_active_entry(owner, &slot) == 0)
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
    return (u8)point_in_box(box, member, 0x7FFF, 0) == 1;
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
    obj_set_sprite_link(ent, 1);
    ((struct Mode2At1 *)&ent->sprite->unk12)->mode = 1;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    obj_load_record(ent->sprite, 1, -1, 0, 0);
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
        if (((struct Flags8 *)&ent->sprite->unk12)->bit3)
        {
            if (find_active_entry(owner, &activeIndex) != 0)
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
            obj_set_or_add_pos(ent, *(s32 *)(ai + 0x184), *(s32 *)(ai + 0x188), *(s32 *)(ai + 0x18C) + *(s32 *)(ai + 0x190), 1, 0);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
            dz = partner->posZ + ((u16)sensor[5] << 8) - (ent->posZ + ent->unk18);
            /* ai + 0x178 is ent->index */
            speed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x10);
            dx = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            dy = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
            start_move_to_3d(ent, dx, dy, dz, *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 8), (u8)1);
            obj_load_record(ent->sprite, 0, 2, 0, 0);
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
    if (find_active_entry(owner, &activeIdx) != 0)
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
void step_xyz_or_set_handler(void);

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
    if (find_active_entry(owner, &activeIdx) != 0)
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
