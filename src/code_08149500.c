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
        obj_set_active((struct FieldObj *)body, 0);
        obj_set_sprite_link((struct FieldObj *)body, 0);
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
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX, carrier->posY - part->unk276, carrier->posZ + carrier->unk18 + 0x900, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX + 0xA00, carrier->posY + 0x500, carrier->posZ + carrier->unk18 + 0xF00, 1, 0);
        break;
    case 2:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX, carrier->posY + 0x300, carrier->posZ + carrier->unk18 + 0x900, 1, 0);
        break;
    case 3:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX - 0xA00, carrier->posY + 0x500, carrier->posZ + carrier->unk18 + 0xF00, 1, 0);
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

    if (find_active_entry((u8 *)owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    load_box_oriented(box, ent, 0x11, 0x1C);
    touching = boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)partner, box[4], box[5]);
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

    if (find_active_entry((u8 *)owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(struct Partner **)((u8 *)owner + activeIdx * 4 + 0x28);
    load_box_oriented(box, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)partner, box[4], box[5]))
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
    ((struct Mode2At1 *)&ent->sprite->flags)->mode = 0;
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
        obj_set_active((struct FieldObj *)ent->body, 0);
        obj_set_sprite_link((struct FieldObj *)ent->body, 0);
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
    obj_set_active((struct FieldObj *)body, 0);
    obj_set_sprite_link((struct FieldObj *)body, 0);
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
    obj_load_record((struct RecObj *)body->sprite, 0xF, -1, (void (*)(void *, s32))0, 0);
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
        obj_set_sprite_link((struct FieldObj *)enemy, 0);
        ((struct Flags8 *)&enemy->unk20F)->bit2 = 0;
        *nextState = (u32)enemy_zone_pick;
    }
}

u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, SlotFlagArg flag);
