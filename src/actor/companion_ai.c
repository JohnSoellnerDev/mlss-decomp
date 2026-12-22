/* Companion AI and the object behaviour state machine (set_state, timers, hops and falls), with
 * the companion's follow, chase, strike and dash states. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/field_obj.h"
#include "struct/mode3.h"
#include "struct/record.h"
#include "struct/owner.h"
#include "struct/sprite.h"
#include "struct/sensor.h"
#include "struct/mode_bits.h"
#include "struct/cell.h"
#include "struct/bit2_byte.h"
#include "struct/bits33_e.h"
#include "struct/byte_bits.h"
#include "struct/behavior.h"
#include "system/ram_routines.h"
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
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "actor/companion_zone.h"
#include "struct/room.h"

void enemy_seek_partner_axis_alt(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 one = 1;
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
    {
        wander_to_edge(ent, 0x40, wanderDist);
        start_axis_move(ent, height, 0, 1);
        ent->flags.bits.state = 4;
        ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 0;
        ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 1;
        *stateOut = (u32)walk_step_z;
    }
    else
    {
        struct FieldObj *partner;
        s32 dx;
        s32 dy;
        s32 scale;
        s32 zTarget;

        partner = *(owner->entries + idx);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        scale = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy + 0x2D900000) / 0x100;
        dx = ((dx / scale) * 5) << 5;
        dy = ((dy / scale) * 5) << 5;
        zTarget = partner->posZ + partner->zOffset + 0x2000;
        start_move_2d(ent, dx, dy, 0x28, one);
        start_axis_move(ent, zTarget, 0x28, 1);
        do
        {
            ent->flags.bits.state = 4;
            ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 0;
            ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 1;
            ((struct Flags8 *)&ent->unk1D8)->bit2 = 1;
        } while (0);
        *stateOut = (u32)advance_and_step_z;
    }
}

/* Returns whether the active party member is within the enemy's reach: needs unk1D8 bit 0 (a member
 * is in its zone, set_box_flag_1d8) and bit 1, then checks the member against a box around the
 * enemy reaching sensor[8]/[9]/[10]/[11] tiles left/up/right/down. */
u8 entry_box_check(struct Room *owner, struct FieldObj *ent)
{
    s16 *sensor;
    s16 box[8];
    u8 slot;
    struct FieldObj *member;
    s16 x;
    s16 y;

    sensor = ((s16 *)ent->ai.sensor);
    if ((ent->unk1D8 << 31) == 0) /* bit 0 clear */
    {
        return 0;
    }
    if (find_active_entry(owner, &slot) == 0)
    {
        return 0;
    }
    if ((ent->unk1D8 << 30) >= 0) /* bit 1 clear */
    {
        return 0;
    }
    member = *(owner->entries + slot);
    x = ent->posX / 0x100;
    y = ent->posY / 0x100;
    box[0] = x - sensor[8] * 0x10;  /* left */
    box[3] = y - sensor[9] * 0x10;  /* top */
    box[1] = x + sensor[10] * 0x10; /* right */
    box[2] = y + sensor[11] * 0x10; /* bottom */
    return point_in_box(box, member, 0x7FFF, 0) == 1;
}

/* Enemy state: the enemy appears. Picks one of its record's 4 variants (index 0-3) at random, links
 * and shows its sprite (sprite mode 1, movement mode 1) with animation record 1, stepped once, and
 * the variant's sprite value from the record's first 4 bytes; clears flags 0x20C bits 5-7, sets
 * 0x1D6 bit 4, and goes on to enemy_follow_or_hop with start_handler_acfd as its handler. */
void enemy_pick_entry_sprite(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    struct Record *rec;

    rec = ((struct Record *)ent->ai.rec);
    ent->ai.index = rand_below(4, mt19937_next());
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ent->sprite->flags.bits.mode = 1;
    ent->flags.bits.state = 1;
    obj_load_record(ent->sprite, 1, -1, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->animSpeed = *((u8 *)rec + ent->ai.index);
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit7 = 0;
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit6 = 0;
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit5 = 0;
    ((struct Flags8 *)&ent->ai.flags.byte)->bit4 = 1;
    stateOut[0] = (u32)enemy_follow_or_hop;
    stateOut[1] = (u32)start_handler_acfd;
}

/* An enemy in follow mode (unk1D6 bit 4) hops toward its owner's party member, the one it is
   following, once its sprite is in the follow pose (bit 3). It sets its home position, aims a
   jump at the partner at the record's speed, and switches its sprite to the hop animation.
   Outside follow mode it walks its path, and when the path ends it turns to aim. */
void enemy_follow_or_hop(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIndex;
    u8 partyIndex;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    u8 speed;

    ai = (u8 *)ent + 0x58;
    rec = ((struct Record *)ent->ai.rec);
    sensor = ((s16 *)ent->ai.sensor);
    if (((struct Flags8 *)&ent->ai.flags.byte)->bit4)
    {
        if (ent->sprite->flags.bits.animDone)
        {
            if (find_active_entry(owner, &activeIndex) != 0)
            {
                partyIndex = activeIndex;
            }
            else
            {
                partyIndex = (((u32)owner->flags208) << 30) >> 31;
            }
            /* owner->party[partyIndex] */
            partner = *(owner->entries + partyIndex);
            /* ai + 0x184.. is ent->homeX, homeY, homeZ, homeDZ */
            obj_set_or_add_pos((struct FieldObj *)ent, *(s32 *)(ai + 0x184), *(s32 *)(ai + 0x188),
                               *(s32 *)(ai + 0x18C) + *(s32 *)(ai + 0x190), 1, 0);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            dist = MATH_ROUTINE(s32 (*)(s32, s32),
                                iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
            dz = partner->posZ + ((u16)sensor[5] << 8) - (ent->posZ + ent->zOffset);
            /* ai + 0x178 is ent->index */
            speed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x10);
            dx = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            dy = speed * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
            start_move_to_3d(ent, dx, dy, dz, *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 8), (u8)1);
            obj_load_record(ent->sprite, 0, 2, NULL, 0);
            sprite_step_e6a0(ent->sprite);
            ent->sprite->animSpeed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 4);
            ((struct Flags8 *)&ent->flags.bytes.b20C)->bit7 = 1;
            ((struct Flags8 *)&ent->flags.bytes.b20C)->bit6 = 1;
            ((struct Flags8 *)&ent->flags.bytes.b20C)->bit5 = 1;
            /* ai + 0x17E is ent->unk1D6 */
            ((struct Flags8 *)(ai + 0x17E))->bit4 = 0;
        }
    }
    else
    {
        if (ent->sprite->animTime > 0xFF)
        {
            ent->flags.bits.state = 5;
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
void enemy_aim_at_entry(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIdx;
    u8 broIdx;
    u32 aboveBro;
    struct FieldObj *bro;

    ai = (u8 *)ent + 0x58;
    rec = ((struct Record *)ent->ai.rec);
    sensor = ((s16 *)ent->ai.sensor);
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        broIdx = activeIdx;
    }
    else
    {
        broIdx = (((u32)owner->flags208) << 30) >> 31;
    }
    /* owner->party[broIdx] */
    bro = *(owner->entries + broIdx);
    ent->moveStartZ = ent->posZ + ent->zOffset;
    aboveBro = (u16)sensor[4];
    ent->moveDestZ = bro->posZ + (aboveBro << 8);
    /* ai + 0x178 is ent->index */
    ent->moveStepZ = *(u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2 + 0x14);
    ent->flags.bits.state = 4;
    *stateOut = (u32)behavior_fall_step;
}

u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust,
               SlotFlagArg flag);

/* Starts a tile-by-tile move of enemy ent toward the active party member: a step of the record's speed along the
 * direction to him, or straight to him when the tile in front of the enemy is blocked. Sets the state to step
 * the move. */
void enemy_tile_move(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    u8 *ai;
    struct Record *rec;
    s16 *sensor;
    u8 activeIdx;
    struct FieldObj *partner;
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
    rec = ((struct Record *)ent->ai.rec);
    sensor = ((s16 *)ent->ai.sensor);
    /* owner->party[...] */
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        partner = *(owner->entries + activeIdx);
    }
    else
    {
        partner = *(struct FieldObj **)((u8 *)owner + ((((u32)owner->flags208) << 30) >> 31) * 4 + 0x28);
    }
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    dist = MATH_ROUTINE(s32 (*)(s32, s32),
                        iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
    rise = (u16)sensor[5] << 8;
    dz = partner->posZ + rise - (ent->posZ + ent->zOffset);
    /* ai + 0x178 is ent->index */
    speed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x28);
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist) * speed;
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist) * speed;
    frames = *(u16 *)(*(u16 *)(ai + 0x178) * 2 + (u32)rec + 0x20);
    if (*tile_query(owner->map304, ent->posX, ent->posY, &outA, &outB, &outC, (u8)0, (u8)1) & 0x80)
    {
        start_move_to_3d(ent, partner->posX, partner->posY, partner->posZ + rise, frames, (u8)0);
    }
    else
    {
        start_move_to_3d(ent, dx, dy, dz, frames, (u8)1);
    }
    ent->flags.bits.state = 4;
    ent->sprite->animSpeed = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x1C);
    *stateOut = (u32)step_xyz_or_set_handler;
}

typedef void (*StateFn)(struct Room *parent, struct FieldObj *obj, u32 *slot);

/* Resets an enemy to a fall: its z next is its z plus dz, its z speed comes from the table of
 * its ai entry, and it lands at the partner's height plus the sensor height. The first next
 * state is behavior_fall_step; the second is enemy_tile_move when a box probe of the enemy is
 * inside a point, enemy_pose_move otherwise. */
void enemy_box_reset(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    struct
    {
        s16 box[8];
        u8 idx;
    } probe;

    u8 *ai;
    u8 *tab;
    s16 *sensor;
    u8 ownerIdx;
    u32 height;
    struct FieldObj *partner;
    register struct Room *self asm("r0");
    register u8 *arg asm("r1");

    ai = (u8 *)obj + 0x58;
    tab = (u8 *)((struct Record *)obj->ai.rec);
    sensor = ((s16 *)obj->ai.sensor);
    self = parent;
    arg = (u8 *)&probe;
    arg += 16;
    if (find_active_entry(self, arg) != 0)
    {
        u8 *ip = &probe.idx;
        ownerIdx = *ip;
    }
    else
    {
        ownerIdx = ((u32)parent->flags208 << 30) >> 31;
    }
    partner = *(parent->entries + ownerIdx);
    obj->moveStartZ = obj->posZ + obj->zOffset;
    height = *(u16 *)(sensor + 4); /* unk8 and kind read as one halfword */
    obj->moveDestZ = partner->posZ + (height << 8);
    obj->moveStepZ = *(u16 *)(tab + *(u16 *)(ai + 0x178) * 2 + 0x2C);
    obj->flags.bits.state = 4;
    slot[0] = (u32)behavior_fall_step;
    obj_box_to_stack(probe.box, obj, 0x12, 0);
    if (point_in_box(probe.box, (struct FieldObj *)obj, 0x7FFF, 0) != 0)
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
void enemy_pose_move(struct Room *parent, struct FieldObj *obj, u32 *slot)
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
    rec = (u8 *)((struct Record *)obj->ai.rec);
    dx = obj->homeX - obj->posX;
    dy = obj->homeY - obj->posY;
    dist = MATH_ROUTINE(s32 (*)(s32, s32),
                        iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x100);
    stepLen = rec[obj->ai.index + 0x40];
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist) * stepLen;
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist) * stepLen;
    curZ = obj->posZ + obj->zOffset;
    homeZ = obj->homeZ + obj->homeZOffset;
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
    obj->flags.bits.state = 4;
    obj->sprite->animSpeed = rec[*indexSlot + 0x34];
    slot[0] = (u32)enemy_axis_limit_step;
    slot[1] = (u32)start_drop_slot;
}

/*
 * Steps the enemy along its move back home (enemy_pose_move started it). Once its
 * body (width x height, x centred, y at its feet) overlaps a 50 x 38 px box around the
 * home position, the state after the move becomes start_vertical_move (back to the
 * home height). When the move ends, the slot goes on to that next state.
 */
void enemy_axis_limit_step(struct Room *parent, struct FieldObj *obj, u32 *slot)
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
    homeX = pos >> 8;
    pos = obj->homeY;
    if (pos < 0)
    {
        pos += 0xff;
    }
    homeY = pos >> 8;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posX, 0x100);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posY, 0x100);
    halfWidth = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 0x200);
    if (obj->sprite->frame == 2)
    {
        /* mode bits 0-2 = 5 */
        obj->flags.bits.state = 5;
    }
    moving = step_pos_xyz(obj);
    homeBox[0] = homeX - 0x19;
    homeBox[3] = homeY - 0x13;
    homeBox[1] = homeX + 0x19;
    homeBox[2] = homeY + 0x13;
    if (slot[1] != (u32)start_vertical_move && x + halfWidth >= homeBox[0] && x - halfWidth <= homeBox[1] &&
        y >= homeBox[3] &&
        y - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxDepth, 0x100) <= homeBox[2])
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
void enemy_hop_phase(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    u8 *rec;
    struct Cell *sprite;
    StateFn next;
    s32 dz;

    rec = (u8 *)((struct Record *)obj->ai.rec);
    if (obj->ai.timer != 0)
    {
        dz = obj->zOffset - obj->moveStepZ;
        obj->zOffset = dz;
        if (obj->posZ + dz <= obj->moveDestZ)
        {
            /* mode bits 0-2 = 1, animation end mode = 1 (hold the last frame) */
            obj->flags.bits.state = 1;
            sprite = (struct Cell *)obj->sprite;
            *&sprite->unk12 = (*(s8 *)&sprite->unk12 & -7) | 2;
            obj_load_record(obj->sprite, 2, -1, NULL, 0);
            sprite_step_e6a0(obj->sprite);
            obj->sprite->animSpeed = rec[obj->ai.index + 0x4C];
            ((struct Flags8 *)&obj->flags.bytes.b20C)->bit7 = 0;
            ((struct Flags8 *)&obj->flags.bytes.b20C)->bit6 = 0;
            ((struct Flags8 *)&obj->flags.bytes.b20C)->bit5 = 0;
            obj->ai.timer = 0;
        }
    }
    else
    {
        if (obj->sprite->animTime > 0x84F)
        {
            obj->flags.bits.state = 0;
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
void enemy_approach_target_step(struct Room *parent, struct FieldObj *obj)
{
    u8 activeIdx;
    struct FieldObj *bro;
    u16 speed;
    s32 dx;
    s32 dy;
    u8 *ai;
    u8 *tab;
    u16 index;
    u32 heading;
    u8 zero;

    ai = (u8 *)obj + 0x58;
    if (find_active_entry(parent, &activeIdx) == 0 || zone_point_code((struct Room *)parent, obj, 0) == -1)
    {
        set_state(parent, obj, 0);
        return;
    }
    if (((s16 *)obj->ai.sensor)[4] != 0 && (u8)target_in_box(parent, obj) != 0)
    {
        if (((s16 *)parent->subA)[2] == 2 || ((s16 *)parent->subB)[2] == 2)
        {
            set_state(parent, obj, 2);
            return;
        }
    }
    bro = *(parent->entries + activeIdx);
    index = *(u16 *)(ai + 0x178);   /* obj->index */
    tab = *(u8 **)(ai + 0x158);     /* obj->rec */
    speed = *(u16 *)(tab + index * 2 + 0x28);
    dx = bro->posX - obj->posX;
    dy = bro->posY - obj->posY;
    if ((dx | dy) != 0)
    {
        heading = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    zero = 0;
    obj->heading = heading;
    start_move_to(obj, bro->posX, bro->posY, speed, zero);
    step_pos_xy_plain(obj);
}

/* State 2, the wind-up before the hop: plays out the sprite's animation. In phase 1 the unk20C
 * bits 5-7 are cleared from animation frame 9 on, and when frame 14 or later ends they are set
 * again, state hook 3 fires and phase 0 starts. In phase 0, once frame 2 or later ends, the object
 * goes to state 4 (the hop toward subA). */
void enemy_land_wait_sprite(struct Room *parent, struct FieldObj *obj)
{
    struct Cell *cell = (struct Cell *)obj->sprite;
    s8 *clearFlags;
    u8 *setFlags;

    if (obj->ai.timer != 0)
    {
        if (cell->unk23 > 8)
        {
            clearFlags = &obj->flags.bytes.b20C;
            *clearFlags &= ~0x20;
            *clearFlags &= 0x7F;
            *clearFlags &= ~0x40;
        }
        /* the frame ends this step */
        if (cell->unk23 > 13 && cell->unk2A - cell->unk20 <= 0)
        {
            setFlags = &obj->flags.bytes.b20C;
            *setFlags |= 0x20;
            *setFlags |= 0x80;
            *setFlags |= 0x40;
            state_change_hook(parent, obj, 3);
            obj->ai.timer = 0;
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
// drops by stepLen. Once falling: fire state hook 6 (once, unk1D6 bit 4), and on landing
// (dz <= 4 px) go to state 0xC when the spot is blocked, else state 7. Meanwhile x/y move by the
// object's own velocity plus a quarter of the target's, so it leads a moving target.
void aim_ahead_step(struct Room *parent, struct FieldObj *obj)
{
    s32 dir;
    s32 absDir;
    s32 rise;
    s32 target;
    s32 vx;
    s32 targetVx;
    s32 vy;
    s32 targetVy;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveDestZ - obj->moveStartZ, 4);
    if (dir != 0)
    {
        /* zspeed, signed toward zNextAdj */
        absDir = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dir * dir);
        rise = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * obj->moveStepZ, absDir);
        obj->zOffset += rise;
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0)
    {
        if (obj->ai.flags.byte & 0x10)
        {
            state_change_hook(parent, obj, 6);
            *(s8 *)&obj->ai.flags.byte &= ~0x10;
        }
        if (obj->zOffset <= 0x400)
        {
            /* landed */
            obj->zOffset = 0;
            *(s8 *)&obj->flags.bytes.b20F &= ~4;
            if ((u8)position_blocked(parent, obj, obj->posX, obj->posY, obj->posZ + obj->zOffset) != 0)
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
    vx = obj->speedX;
    target = (s32)parent->subA;
    targetVx = *(s16 *)(target + 0x242);
    if (targetVx < 0)
    {
        targetVx += 3;
    }
    obj->posX += vx + (targetVx >> 2);
    vy = obj->speedY;
    targetVy = *(s16 *)(target + 0x244);
    if (targetVy < 0)
    {
        targetVy += 3;
    }
    obj->posY += vy + (targetVy >> 2);
}

/* State 7, after a hop lands: plays out the landing animation. In phase 1 the unk20C bits 5-7
 * are cleared from animation frame 3 on, and when frame 4 or later ends the sprite is set up for
 * state 8 and phase 0 starts. In phase 0 the bits are set again from frame 1 on; when frame 3 or
 * later ends, the mode's low 3 bits are cleared and the object goes to state 0 (idle) if
 * point_in_box finds it in its 0x22 box, else to state 9 (walk back home). */
void wait_then_box_check(struct Room *parent, struct FieldObj *obj)
{
    s16 box[8];
    struct Cell *cell = (struct Cell *)obj->sprite;
    s8 *flags;
    s8 *mode;

    if (obj->ai.timer != 0)
    {
        if (cell->unk23 > 2)
        {
            flags = &obj->flags.bytes.b20C;
            *flags &= ~0x20;
            *flags &= 0x7F;
            *flags &= ~0x40;
        }
        /* the frame ends this step */
        if (cell->unk23 > 3 && cell->unk2A - cell->unk20 <= 0)
        {
            state_change_hook(parent, obj, 8);
            obj->ai.timer = 0;
        }
    }
    else
    {
        if (cell->unk23 != 0)
        {
            u8 *setFlags = &obj->flags.bytes.b20C;
            *setFlags |= 0x20;
            *setFlags |= 0x80;
            *setFlags |= 0x40;
        }
        if (cell->unk23 > 2 && cell->unk2A - cell->unk20 <= 0)
        {
            mode = &obj->flags.bytes.b214;
            *mode &= ~7;
            obj_box_to_stack(box, obj, 0x22, 0);
            if (point_in_box(box, (struct FieldObj *)obj, 0x7FFF, 0))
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
void idle_wander(struct Room *parent, struct FieldObj *obj)
{
    u16 *wanderTab = obj->ai.params.wander.speed;
    u16 *timer = &obj->ai.waitTimer;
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
void chase_active_entry(struct Room *parent, struct FieldObj *obj)
{
    s16 box[8];
    u8 heroSlot;
    u8 *ai;
    u8 *rec;
    u16 speedIdx;
    struct FieldObj *hero;
    u16 speed;
    s32 dx;
    s32 dy;
    u32 heading;
    u8 zero;

    ai = (u8 *)obj + 0x58;
    if (find_active_entry(parent, &heroSlot) != 0)
    {
        goto found;
    }
    obj_box_to_stack(box, obj, 0x22, 0);
    if (point_in_box(box, (struct FieldObj *)obj, 0x7FFF, 0) != 0)
    {
        goto to_idle;
    }
    goto to_wait;
found:
    obj_box_to_stack(box, obj, 0x22, 0);
    if (point_in_box(box, (struct FieldObj *)obj, 0x7FFF, 0) != 0)
    {
        goto chase;
    }
to_wait:
    set_state(parent, obj, 9);
    return;
chase:
    if (parent->state246.bits.mode != 3)
    {
        if (((s16 *)obj->ai.sensor)[4] != 0 && (u8)target_in_box(parent, obj) != 0)
        {
            set_state(parent, obj, 2);
            return;
        }
    }
    hero = *(parent->entries + heroSlot);
    speedIdx = *(u16 *)(ai + 0x178); /* obj->index */
    rec = *(u8 **)(ai + 0x158);      /* obj->rec */
    speed = *(u16 *)(rec + speedIdx * 2 + 0x28);
    dx = hero->posX - obj->posX;
    dy = hero->posY - obj->posY;
    if ((dx | dy) != 0)
    {
        heading = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    zero = 0;
    *((u8 *)obj + 2) = heading;
    start_move_to(obj, hero->posX, hero->posY, speed, zero);
    if ((u8)position_blocked(parent, obj, obj->posX + obj->speedX, obj->posY + obj->speedY,
                             obj->posZ + obj->zOffset) != 0)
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
 * Shakes the object sideways: every 4th frame it jumps 4 pixels right or left (bit 2 of unk1D6,
 * flipped each time) and counts the shake in phase. After 30 shakes it switches to state 0xD as soon
 * as its position isn't blocked.
 */
void sidestep_drift(struct Room *parent, struct FieldObj *obj)
{
    u8 *behavior;
    s32 frames;

    behavior = (u8 *)obj + 0x58;
    frames = obj->moveTime + 1;
    obj->moveTime = frames;
    if ((u16)frames > 3)
    {
        if (obj->ai.flags.byte & 4)
        {
            obj->posX += 0x400;
        }
        else
        {
            obj->posX -= 0x400;
        }
        obj->speedX = obj->posX - obj->prev.posX;
        obj->moveTime = 0;
        /* behavior + 0x17C is obj->unk1D4: the shake count, saturating */
        if (*(u16 *)(behavior + 0x17C) <= 0xFFFE)
        {
            (*(u16 *)(behavior + 0x17C))++;
        }
        /* behavior + 0x17E is obj->unk1D6: flip the shake direction */
        ((struct Flags8 *)(behavior + 0x17E))->bit2 = (behavior[0x17E] >> 2) ^ 1;
    }
    if (*(u16 *)(behavior + 0x17C) > 0x1D)
    {
        if ((u8)position_blocked(parent, obj, obj->posX, obj->posY, obj->posZ + obj->zOffset) == 0)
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
void hop_fall(struct Room *parent, struct FieldObj *obj)
{
    s32 q;
    s32 scale;
    s32 dzPart;

    if (obj->ai.timer == 0)
    {
        obj->moveDestZ = obj->posZ + 0xA00;
        obj->moveStartZ = obj->posZ + obj->zOffset;
        obj->ai.zSpan = obj->moveDestZ - obj->moveStartZ;
        obj->moveStepZ = 0x200;
        obj->moveSpeed = 0x200;
        q = hop_step_len(obj->ai.zSpan, 0x200, 0x40000);
        obj->gravity = -q;
        if (obj->gravity == 0)
        {
            obj->gravity = 1;
        }
        obj->ai.timer = 1;
        return;
    }
    if (obj->ai.timer != 1)
    {
        return;
    }
    scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveDestZ - obj->moveStartZ, 4);
    if (scale != 0)
    {
        dzPart = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(scale * scale);
        obj->zOffset += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(scale * obj->moveStepZ, dzPart);
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0 && obj->zOffset <= 0x400)
    {
        obj->zOffset = 0;
        ((struct Bit2Byte *)&obj->flags.bytes.b20F)->bit2 = 0;
        if ((u8)position_blocked(parent, obj, obj->posX, obj->posY, obj->posZ + obj->zOffset) != 0)
        {
            set_state(parent, obj, 0xC);
        }
        else
        {
            set_state(parent, obj, 7);
        }
    }
}

/* Switch a child object (obj, whose parent is parent) to behaviour `state`: set its per-state step
 * function, and for the moves that need it, its timer, speed, and a jump toward the parent's target. */
void behavior_set_obj_state(struct Room *parent, struct FieldObj *obj, u8 state)
{
    u16 *speeds;
    u16 speed;
    s32 z_sum;
    s32 step;
    u32 roll;
    u32 *target_ptr;
    struct FieldObj *target;

    speeds = obj->ai.params.wander.speed;
    if (state == 0)
    {
        obj->flags.bits.unk210_5 = 1;
        obj->ai.waitTimer = 0x50;
        speed = speeds[rand_below(4, mt19937_next())];
        wander_to_edge(obj, speeds[rand_below(2, mt19937_next()) + 0x18], speed);
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)idle_wander;
    }
    else if (state == 1)
    {
        obj->flags.bits.unk210_5 = 1;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)chase_active_entry;
    }
    else if (state == 2)
    {
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)enemy_land_wait_sprite;
    }
    else if (state == 4)
    {
        speed = 0x580;
        target_ptr = (u32 *)&parent->subA;
        start_move_to(obj, ((struct FieldObj *)*target_ptr)->posX, ((struct FieldObj *)*target_ptr)->posY,
                      speed, (u8)0);
        target = (struct FieldObj *)*target_ptr;
        obj->speedX = target->posX + target->speedX * 6 - obj->posX;
        obj->speedY = target->posY + target->speedY * 6 - obj->posY;
        distance_xy(obj, target);
        obj->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->speedX, 0x20);
        obj->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->speedY, 0x20);
        obj->moveDestZ = obj->posZ + obj->zOffset + 0x2800;
        obj->moveStartZ = obj->posZ + obj->zOffset;
        obj->ai.zSpan = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveDestZ - obj->moveStartZ, 1);
        obj->moveStepZ = speed;
        obj->moveSpeed = speed;
        z_sum = obj->ai.zSpan * 2 + speed;
        step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((z_sum >> 1) - 0x1E4000, z_sum);
        obj->gravity = -step;
        if (obj->gravity == 0)
        {
            obj->gravity = 1;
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
        obj->flags.bits.unk210_5 = 1;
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
        obj->ai.waitTimer = speeds[roll + 0x14];
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)tick_store;
        *(u32 *)((u8 *)obj + 0x1AC) = (u32)idle_wander;
    }
    else if (state == 0xB)
    {
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)vertical_step;
    }
    else if (state == 0xC)
    {
        obj->flags.bits.unk210_5 = 0;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)sidestep_drift;
    }
    else if (state == 0xD)
    {
        obj->flags.bits.unk210_5 = 0;
        *(u32 *)((u8 *)obj + 0x1A0) = (u32)hop_fall;
    }
}

/* Sets up obj's sprite (animation, facing, flip) for the state it has just entered; see set_state. */
void state_change_hook(struct Room *parent, struct FieldObj *obj, u8 state)
{
    u8 *base58 = (u8 *)obj + 0x58; /* homeX/homeY are read through this in state 9 */
    s32 facing4;
    s32 angle;
    s32 dx;
    s32 dy;
    u32 facing8;

    if (state == 0)
    {
        u16 *choices = obj->ai.params.wander.speed;
        s32 pick = rand_below(4, mt19937_next());

        obj->sprite->animSpeed = choices[pick + 4];
        obj->sprite->flags.bits.mode = 0;
        obj->flags.bits.state = 4;
    }
    else if (state == 1)
    {
        /* face the parent's target */
        struct FieldObj *target;
        s32 targetDx;
        s32 targetDy;

        obj->sprite->animSpeed = 0x30;
        obj->sprite->flags.bits.mode = 0;
        obj->flags.bits.state = 4;
        target = (struct FieldObj *)parent->subA;
        targetDx = target->posX - obj->posX;
        targetDy = target->posY - obj->posY;
        if ((targetDx | targetDy) != 0)
        {
            angle = angle_of_vector16(targetDx, targetDy) + 0x1000;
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
        obj->sprite->animSpeed = 0x31;
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 1;
        obj_load_record(obj->sprite, 3, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 3)
    {
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 1;
        if (obj->moveDestX >= obj->posX)
        {
            obj->sprite->oam.bits.flipX = 0;
        }
        else
        {
            obj->sprite->oam.bits.flipX = 1;
        }
        obj_load_record(obj->sprite, 4, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 4)
    {
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 0;
        obj_load_record(obj->sprite, 5, 0, NULL, 0);
        if (obj->moveDestX >= obj->posX)
        {
            obj->sprite->oam.bits.flipX = 0;
        }
        else
        {
            obj->sprite->oam.bits.flipX = 1;
        }
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 5)
    {
    }
    else if (state == 6)
    {
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 0;
        obj_load_record(obj->sprite, 7, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 7)
    {
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 1;
        obj_load_record(obj->sprite, 8, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 8)
    {
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 1;
        obj_load_record(obj->sprite, 9, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 9)
    {
        /* head and face back towards home */
        s32 homeDx = obj->homeX - obj->posX;
        s32 homeDy = obj->homeY - obj->posY;
        u32 heading;

        if ((homeDx | homeDy) != 0)
        {
            heading = ((u32)angle_of_vector16(homeDx, homeDy) + 0x10) >> 8;
        }
        else
        {
            heading = 0xFF;
        }
        obj->heading = heading;
        obj->sprite->flags.bits.mode = 0;
        obj->flags.bits.state = 4;
        dx = *(s32 *)(base58 + 0x184) - obj->posX;
        dy = *(s32 *)(base58 + 0x188) - obj->posY;
        if ((dx | dy) != 0)
        {
            angle = angle_of_vector16(dx, dy) + 0x1000;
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
        obj->sprite->flags.bits.mode = 0;
        obj->flags.bits.state = 1;
        if (obj->speedX | obj->speedY)
        {
            angle = angle_of_vector16(obj->speedX, obj->speedY) + 0x1000;
            facing8 = (angle >> 13) & 7;
        }
        else
        {
            facing8 = -1;
        }
        obj_load_record(obj->sprite, facing8, -1, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
    else if (state == 0xB)
    {
    }
    else if (state == 0xC)
    {
    }
    else if (state == 0xD)
    {
        obj->sprite->animSpeed = 0x11;
        obj->sprite->flags.bits.mode = 1;
        obj->flags.bits.state = 1;
        obj_load_record(obj->sprite, 5, 0, NULL, 0);
        sprite_step_e6a0(obj->sprite);
    }
}

/* Sets the timer or phase that goes with entering `state` (called from set_state before the behavior
   and state hook run). States 0 and 1 start a timer of 0x50 and 0x41 frames; 2 and 7 set the phase to 1,
   0xD sets it to 0; 4 sets the flag bit 0x10 in unk1D6. The other states have nothing to set. */
void set_state_timers(struct Room *parent, struct FieldObj *obj, u8 state)
{
    if (state == 0)
    {
        obj->ai.waitTimer = 0x50;
    }
    else if (state == 1)
    {
        obj->ai.waitTimer = 0x41;
    }
    else if (state == 2)
    {
        obj->ai.timer = 1;
    }
    else if (state == 3)
    {
    }
    else if (state == 4)
    {
        ((struct Flags8 *)&obj->ai.flags.byte)->bit4 = 1;
    }
    else if (state == 5)
    {
    }
    else if (state == 6)
    {
    }
    else if (state == 7)
    {
        obj->ai.timer = 1;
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
        obj->ai.timer = 0;
    }
}

/* Enters `state` on obj: sets its timer or phase for that state (set_state_timers), then runs the
 * behavior's state setup (behavior_set_obj_state) and the state change hook (state_change_hook). */
void set_state(struct Room *parent, struct FieldObj *obj, u8 state)
{
    set_state_timers(parent, obj, state);
    behavior_set_obj_state(parent, obj, state);
    state_change_hook(parent, obj, state);
}

/* Returns 1 when other's mirrored hit box (flags 0x24, index 0xA) overlaps the target owner's subA
 * object within 0x30 in z above and below, otherwise 0. */
u32 target_in_box(struct Room *owner, struct FieldObj *other)
{
    s16 box[8];
    u32 hit;

    obj_box_mirror_to_stack(box, other, 0x24, 0xA);
    hit = boxes_overlap(box, (struct FieldObj *)other, (struct FieldObj *)owner->subA, 0x30, 0x30);
    if ((hit << 24) != 0)
    {
        hit = 1;
    }
    return hit;
}

/* Hop straight up and down, one frame (behavior states 4 and 0xB; aim_ahead_step is the hop that also
 * moves x/y): the height (dz) moves by zspeed toward zNextAdj and zspeed drops by stepLen. Once it is
 * falling and back down on the ground (dz <= 0) it lands and goes to state 0xC. */
void vertical_step(struct Room *parent, struct FieldObj *obj)
{
    s32 dir;
    s32 absDir;

    dir = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->moveDestZ - obj->moveStartZ, 4);
    if (dir != 0)
    {
        /* zspeed, signed toward zNextAdj */
        absDir = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dir * dir);
        obj->zOffset += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dir * obj->moveStepZ, absDir);
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0 && obj->zOffset <= 0)
    {
        /* landed */
        obj->zOffset = 0;
        set_state(parent, obj, 0xC);
    }
}

// Walk state handler: moves the object one step along its velocity. When no steps are left, it sets the
// object back to state 0.
void walk_step_or_restart(struct Room *parent, struct FieldObj *obj)
{
    if (!step_pos_xy_plain(obj))
    {
        set_state(parent, obj, 0);
    }
}

/* Makes the enemy's current position its home and starts it wandering: sets flag bit 4, resets its
   record fields, clears unk20D bit 2, saves x/y/z/dz as home, sets state 0 and picks a random index. */
void save_home_and_wander(struct Room *parent, struct FieldObj *obj)
{
    u32 flags;

    flags = obj->u.enemy.flags.bytes.b33E;
    flags |= 0x10;
    obj->u.enemy.flags.bytes.b33E = flags;
    reset_record_fields(obj);
    obj->flags.bits.unk20D_2 = 0;
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->homeZ = obj->posZ;
    obj->homeZOffset = obj->zOffset;
    set_state(parent, obj, 0);
    obj->ai.state = run_state_handler;
    obj->ai.index = rand_below(4, mt19937_next());
}

/* Puts an enemy into its idle wait: the wait length comes from the box table entry for its index (byte
   0x50 of the table), its sprite link is cleared, and its handler slot gets tick_store to count the wait
   down. slot[3] keeps the handler that runs after the wait. */
void set_idle_slot(struct Room *parent, struct FieldObj *obj, u32 *handlers)
{
    u8 *box = (u8 *)((struct Record *)obj->ai.rec);

    obj->ai.waitTimer = box[obj->ai.index + 0x50];
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj->flags.bits.unk20E_2 = 0;
    handlers[0] = (u32)tick_store;
    handlers[3] = handlers[1];
}

/* Starts a vertical move back to the home height: the next z is its current z plus dz, the
 * target is the home z plus home dz, the speed comes from the box table entry for its index,
 * and the state becomes enemy_hop_phase. */
void start_vertical_move(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    u8 *boxTab;

    boxTab = (u8 *)((struct Record *)obj->ai.rec);
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = obj->homeZ + obj->homeZOffset;
    obj->moveStepZ = *(u16 *)(boxTab + obj->ai.index * 2 + 0x44);
    obj->ai.timer = 1;
    slot[0] = (u32)enemy_hop_phase;
}

/* Starts an enemy's drop: its z next is its z plus dz, the z speed comes from the
   table entry for its index, and it moves to the fall state, then the pose-move
   state, once that is done. */
void start_drop_slot(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    u8 *boxTab;

    boxTab = (u8 *)((struct Record *)obj->ai.rec);
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = obj->posZ + obj->zOffset - 0x3000;
    obj->moveStepZ = *(u16 *)(boxTab + obj->ai.index * 2 + 0x44);
    obj->flags.bits.state = 4;
    slot[0] = (u32)behavior_fall_step;
    slot[1] = (u32)enemy_pose_move;
}

/* Falling state step: when the sprite's animation has reached its end (cell unk12 bit 3), mode drops
   to 0. Then dz gets the gravity step (zspeed). Unless flags24 bit 15 or 16 is set, the object keeps
   falling while z + dz stays above zNextAdj; once it reaches that point, slot[0] takes the next state
   from slot[1]. */
void behavior_fall_step(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    s32 dz;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->flags.bits.state = 0;
    }
    dz = obj->zOffset - obj->moveStepZ;
    obj->zOffset = dz;
    if ((*(u32 *)&obj->touch.bytes.b24 & 0x18000) == 0)
    {
        if (obj->posZ + dz > obj->moveDestZ)
        {
            return;
        }
    }
    slot[0] = slot[1];
}

/* One step of an enemy's move in x, y and z. When the sprite is on frame 2 it sets the mode's low 3 bits to 5.
 * Once the move has ended (step_pos_xyz returns 0), the next state becomes enemy_box_reset. */
void step_xyz_or_set_handler(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    if (obj->sprite->frame == 2)
    {
        obj->flags.bits.state = 5;
    }
    if (!step_pos_xyz(obj))
    {
        slot[0] = (u32)enemy_box_reset;
    }
}

/* Enemy state handler (the one enemy_pick_entry_sprite sets): sets bit 2 of unk20E, makes enemy_tile_move
   the next state and runs it right away. */
void start_handler_acfd(struct Room *parent, struct FieldObj *obj, u32 *stateOut)
{
    StateFn fn;

    obj->flags.bits.unk20E_2 = 1;
    fn = enemy_tile_move;
    stateOut[0] = (u32)fn;
    fn(parent, obj, stateOut);
}

/*
 * Puts an enemy back at its home position once its hop is over: clears its mode,
 * takes it off its sprite link, moves it to its home x, y and z (z plus the home dz),
 * and makes hit_active_entry the next state.
 */
void reset_to_home(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    obj->flags.bits.state = 0;
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj_set_or_add_pos((struct FieldObj *)obj, obj->homeX, obj->homeY, obj->homeZ + obj->homeZOffset, 0, 0);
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
void entity_mode_36(struct FieldObj *parent, struct FieldObj *obj)
{
    ((struct Bits33E *)&obj->u.enemy.flags.bytes.b33E)->b4 = 0;
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->homeZ = obj->posZ;
    obj->homeZOffset = obj->zOffset;
    obj->ai.state = run_state_handler;
    obj->ai.handler[0] = reset_to_home;
    obj->ai.handler[1] = NULL;
}

/* One move step, then one z step. On a cell of type 2 the enemy's mode is set to 5 first. When the
   z step is finished, clears the 1D8 flag and hands the enemy to start_fall_to_target. */
void advance_and_step_z(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->flags.bits.state = 5;
    }
    advance_move(obj);
    if ((step_z(obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target;
    }
}

/* Falling enemy: applies one frame of gravity (dz loses unk2DC), clears the cell's flag bit when the cell
 * has it, and on the way down picks the next state: when a partner or entry box is set, seek it, otherwise
 * wander; once it reaches the ground (unk2D4), go to fall_landing_state. */
void fall_landing(struct Room *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    s32 unused[4];

    if (obj->sprite->flags.bits.animDone)
        obj->flags.bits.state = 0;
    obj->zOffset -= obj->moveStepZ;
    if (*(u32 *)&obj->touch.bytes.b24 & 0x18000)
    {
        if (entry_box_check(parent, obj))
            *handlerSlot = (u32)enemy_seek_partner_axis_alt;
        else
            *handlerSlot = (u32)start_axis_wander;
    }
    else if (obj->posZ + obj->zOffset <= obj->moveDestZ)
        *handlerSlot = (u32)fall_landing_state;
}

/* One walking step in x, y and z. On a type-2 cell whose counter (unk2A) has reached its limit (unk20), the
 * enemy's mode goes to 5. When the z step is finished, the handler switches to enemy_start_fall_alt. */
void walk_step_z(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        if (obj->sprite->frameTime <= obj->sprite->animSpeed)
        {
            obj->flags.bits.state = 5;
        }
    }
    step_pos_xy_c(obj);
    if ((step_z(obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall_alt;
    }
}

/* Starts a wander along one axis: the enemy wanders to the edge (0x40 steps, distance 0x200), starts an
 * axis move to height 0x6C00, sets its mode to 4, clears bit 0 and sets bit 1 of unk1D6, and then
 * hands over to walk_step_z. */
void start_axis_wander(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge(obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
    obj->flags.bits.state = 4;
    bits = (struct BitsFlag1D6 *)&obj->ai.flags.byte;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z;
}

/* Idle setup for a child enemy under parent: sets bit 4 of unk33E, loads record fields 0 and the
 * hit-box words, clears byte 0x23 and sets byte 0x20 (to 0x20) of the struct at unk294, then installs
 * enemy_check_owner_box and start_axis_wander as its handlers (0x198 and 0x1A0). */
void setup_idle_handlers(struct FieldObj *parent, struct FieldObj *obj)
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
void advance_and_step_z_alt(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->flags.bits.state = 5;
    }
    advance_move(obj);
    if ((step_z(obj) << 24) == 0)
    {
        ((struct Bits1D8 *)&obj->unk1D8)->b2 = 0;
        *handlerSlot = (u32)start_fall_to_target_alt;
    }
}

/* Fall sub-state: lowers the enemy's height by its fall speed (unk2DC) each frame. If it hits
 * something (unk24 bits 15-16), it seeks the active partner along an axis when unk1D8 bits 0 and 1
 * are both set and there is one, or else wanders again (start_axis_wander_alt). Otherwise, once it
 * reaches the landing height unk2D4, it lands (fall_landing_active_state). */
void fall_landing_active(struct Room *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    struct
    {
        s16 box[8];
        u8 idx;
    } local;

    s32 height;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->flags.bits.state = 0;
    }
    height = obj->zOffset - obj->moveStepZ;
    obj->zOffset = height;
    if (*(u32 *)&obj->touch.bytes.b24 & 0x18000)
    {
        if ((obj->unk1D8 << 31) != 0 && (obj->unk1D8 << 30) < 0 &&
            (find_active_entry(parent, &local.idx) << 24))
        {
            *handlerSlot = (u32)enemy_seek_partner_axis;
        }
        else
        {
            *handlerSlot = (u32)start_axis_wander_alt;
        }
    }
    else if (obj->posZ + height <= obj->moveDestZ)
    {
        *handlerSlot = (u32)fall_landing_active_state;
    }
}

/* One walking step in x, y and z. On a type-2 cell the enemy's mode goes to 5 first. When the z step
 * is finished, the handler switches to enemy_start_fall. Like walk_step_z, without the counter check. */
void walk_step_z_plain(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->flags.bits.state = 5;
    }
    step_pos_xy_c(obj);
    if ((step_z(obj) << 24) == 0)
    {
        *handlerSlot = (u32)enemy_start_fall;
    }
}

/* Alternate of start_axis_wander: wanders to a box edge, starts an axis move at
   speed 0x6C00, sets the enemy's mode to 4, sets flag bit 1 (clearing bit 0) and
   hands over to walk_step_z_plain. */
void start_axis_wander_alt(struct FieldObj *parent, struct FieldObj *obj, u32 *handlerSlot)
{
    struct BitsFlag1D6 *bits;

    wander_to_edge(obj, 0x40, 0x200);
    start_axis_move(obj, 0x6C00, 0, 1);
    obj->flags.bits.state = 4;
    bits = (struct BitsFlag1D6 *)&obj->ai.flags.byte;
    bits->b0 = 0;
    bits->b1 = 1;
    *handlerSlot = (u32)walk_step_z_plain;
}

/* Resets an enemy into the run state: sets bit 4 of unk33E, resets its record fields, clears unk1D4,
 * and installs run_state_handler with enemy_move_axis as the next-state slot. */
void reset_phase_handlers(struct FieldObj *parent, struct FieldObj *obj)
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

/* If owner has an active entry, builds ent's hit box (size 0x22) and checks whether that entry's
 * partner lies inside it, with the box's vertical band centred on ent's height (in 1/256 px, +-0x20).
 * On a hit, *out is set to enemy_pick_entry_sprite. */
void hit_active_entry(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *partner;
    s32 z;

    if (find_active_entry(owner, &idx))
    {
        partner = *(owner->entries + idx);
        obj_box_to_stack(box, ent, 0x22, 0);
        z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ent->posZ + ent->zOffset, 0x100);
        if (point_in_box(box, (struct FieldObj *)partner, (z * 0x10000 + 0x200000) >> 16,
                         (z * 0x10000 - 0x200000) >> 16))
        {
            *out = (u32)enemy_pick_entry_sprite;
        }
    }
}

/* Starts a fall: remembers the enemy's current height (posZ + dz) as the fall's start, aims it at the
 * parent's target height, sets the fall speed to 0x300 and the mode to 4, clears the 1D6 flag bits and
 * hands the next frame to fall_landing_check_1d8. */
void start_fall_to_target(struct Room *parent, struct FieldObj *obj, u32 *stateOut)
{
    struct BitsFlag1D6 *bits;

    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = parent->subA->posZ + parent->subA->zOffset;
    obj->moveStepZ = 0x300;
    obj->flags.bits.state = 4;
    bits = (struct BitsFlag1D6 *)&obj->ai.flags.byte;
    bits->b0 = 0;
    bits->b1 = 1;
    *stateOut = (u32)fall_landing_check_1d8;
}

/* Enemy state: clears "lined up" (unk1D6 bit 0), sets "moving" (bit 1), and makes fall_landing_entry
 * the next state. */
void fall_landing_state(struct FieldObj *parent, struct FieldObj *obj, u32 *nextState)
{
    struct BitsFlag1D6 *bits = (struct BitsFlag1D6 *)&obj->ai.flags.byte;

    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_entry;
}

// Starts a fall toward the parent's target: stores the start height (own posZ + dz) and the
// target's height (parent->unk200), sets the fall speed to 0x300, switches the mode to 4 and
// hands the state over to fall_landing_check_1d8_alt.
void start_fall_to_target_alt(struct Room *parent, struct FieldObj *ent, u32 *nextState)
{
    struct BitsFlag1D6 *bits;

    ent->moveStartZ = ent->posZ + ent->zOffset;
    ent->moveDestZ = parent->subA->posZ + parent->subA->zOffset;
    ent->moveStepZ = 0x300;
    ent->flags.bits.state = 4;
    bits = (struct BitsFlag1D6 *)&ent->ai.flags.byte;
    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_check_1d8_alt;
}

/* Landing is done: clears "lined up" (1D6 bit 0), sets "moving" (bit 1), and makes fall_landing_pick_1d8
 * the next state. */
void fall_landing_active_state(struct FieldObj *parent, struct FieldObj *ent, u32 *nextState)
{
    struct BitsFlag1D6 *bits = (struct BitsFlag1D6 *)&ent->ai.flags.byte;

    bits->b0 = 0;
    bits->b1 = 1;
    *nextState = (u32)fall_landing_pick_1d8;
}

/*
 * Falling step: applies the vertical speed (dz, minus unk2DC) and, unless the object is on the
 * ground (flags 0x18000 clear and posZ + dz still above unk2D4), picks its next function from the
 * low two bits of unk1D8: enemy_seek_partner_axis_alt when both are set, otherwise start_axis_wander.
 */
void fall_landing_check_1d8(struct FieldObj *parent, struct FieldObj *obj, u32 *slot)
{
    s32 dz;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->flags.bits.state = 0;
    }
    dz = obj->zOffset - obj->moveStepZ;
    obj->zOffset = dz;
    if (!(*(u32 *)&obj->touch.bytes.b24 & 0x18000) && obj->posZ + dz > obj->moveDestZ)
    {
        return;
    }
    if ((obj->unk1D8 << 31) != 0)
    {
        if ((obj->unk1D8 << 30) < 0)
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
void fall_landing_entry(struct Room *owner, struct FieldObj *obj, u32 *nextHandler)
{
    u8 heroIdx;
    struct FieldObj *hero;

    obj->zOffset = obj->zOffset - obj->moveStepZ;
    if (*(u32 *)&obj->touch.bytes.b24 & 0x18000)
    {
        if (entry_box_check(owner, obj))
        {
            *nextHandler = (u32)enemy_seek_partner_axis_alt;
        }
        else
        {
            *nextHandler = (u32)start_axis_wander;
        }
        return;
    }
    if (!find_active_entry(owner, &heroIdx))
    {
        ((struct Flags8 *)&obj->unk1D8)->bit0 = 0;
        return;
    }
    hero = *(owner->entries + heroIdx); /* owner->unk28[heroIdx] */
    if (obj->posZ + obj->zOffset > hero->posZ + hero->zOffset + 0x2D00)
    {
        return;
    }
    if (entry_box_check(owner, obj))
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
void fall_landing_check_1d8_alt(struct FieldObj *parent, struct FieldObj *ent, u32 *stateOut)
{
    s32 dz;

    if (ent->sprite->flags.bits.animDone)
    {
        ent->flags.bits.state = 0;
    }
    dz = ent->zOffset - ent->moveStepZ;
    ent->zOffset = dz;
    if (!(*(u32 *)&ent->touch.bytes.b24 & 0x18000) && ent->posZ + dz > ent->moveDestZ)
    {
        return;
    }
    if ((ent->unk1D8 << 31) != 0)
    {
        if ((ent->unk1D8 << 30) < 0)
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
void snap_to_linked(struct FieldObj *ent)
{
    struct FieldObj *linked;

    linked = ent->u.enemy.body;
    obj_set_or_add_pos((struct FieldObj *)linked, ent->posX, ent->posY, ent->posZ, 0, 0);
    linked->flags.bits.unk20E_2 = 0;
    linked->flags.bits.stoppedByTiles = 1;
    linked->flags.bits.unk20D_2 = 0;
    linked->flags.bits.airborne = 0;
    linked->flags.bits.unk20D_6 = 0;
    *(u32 *)((u8 *)linked + 0x20C) = (*(u32 *)((u8 *)linked + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        u8 *p = &linked->flags.bytes.b20F;
        *p = *p | 4;
    }
}

/* Enemy AI step: starts a random walk. wander_to_edge picks a direction that keeps the enemy inside its
   bounds, with a walk distance from the two at 0x130 and a speed from the four at 0x100; cell->unk20 gets
   one of the four values at 0x108. The sprite frame follows the facing (gFrameAttrTable), unk2 becomes
   the direction of travel (angle >> 8, 0xFF when standing still), and the next step is
   entry_overlap_or_zone. */
void random_cell_walk(struct FieldObj *parent, struct FieldObj *obj, u32 *slot)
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

        wander_to_edge(obj, distance, ((s16 *)params)[rand_below(4, mt19937_next())]);
    }
    obj->sprite->animSpeed = ((u16 *)(params + 8))[rand_below(4, mt19937_next())];
    /* facing (low 3 bits of unk24) and bits 2-3 of unk216 pick the frame */
    frame = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                            (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)obj, frame, 0);
    obj->flags.bits.state = 3;
    vx = &obj->speedX;
    vy = &obj->speedY;
    vxValue = *vx;
    if (vxValue | *vy)
    {
        angle = angle_of_vector16(obj->speedX, obj->speedY);
        obj->heading = (angle + 0x10) >> 8;
    }
    else
    {
        obj->heading = 0xFF;
    }
    *slot = (u32)entry_overlap_or_zone;
}

/* Enemy AI step while walking (set by random_cell_walk). If the owner's active entry (a hero)
   overlaps the enemy's reach box (six s8 values at rec + 0x28, in 16ths), the enemy turns to
   face it (face_entry). Otherwise, once the walk step is done (step_pos_xy_c returns 0), it aims
   at the entry if it is inside a zone, else picks a new random walk. */
void entry_overlap_or_zone(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *target;
    struct Record **paramsPtr;
    u8 *params;

    paramsPtr = (struct Record **)&obj->ai.rec;
    if (find_active_entry(owner, &idx))
    {
        target = *(owner->entries + idx);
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
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)obj, (struct FieldObj *)target, box[4],
                                       box[5]))
        {
            *slot = (u32)face_entry;
            return;
        }
    }
    if (step_pos_xy_c(obj))
    {
        return;
    }
    if (zone_point_code((struct Room *)owner, obj, 0) != -1)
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
void aim_at_entry_move(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    u8 *motion;
    u8 *params;
    u8 entryIdx;
    struct FieldObj *target;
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
    entryIdx = find_active_entry(owner, &entryIdx) ? entryIdx : ((u32)owner->flags208 << 30) >> 31;
    target = *(owner->entries + entryIdx);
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
    start_move_to(obj, aimX, aimY, ((u16 *)(*(u8 **)(motion + 0x158) + 0x22))[rand_below(2, mt19937_next())],
                  one);
    obj->sprite->animSpeed = ((u16 *)(params + 8))[rand_below(4, mt19937_next())];
    frame = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                            (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
    obj_set_cell_coord((struct FieldObj *)obj, frame, 0);
    obj->flags.bits.state = 3;
    vx = &obj->speedX;
    vy = &obj->speedY;
    vxValue = *vx;
    obj->heading = (vxValue | *vy) ? (angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8 : 0xFF;
    *slot = (u32)entry_overlap_flags_zone;
}

/* Enemy AI step while walking. If the owner's active entry (a hero) overlaps the enemy's reach box
   (six s8 values at rec + 0x28, in 16ths), it clears unk20D bit 2 and turns to face it
   (face_entry). Otherwise the collision bits at byte 0x4D (bits 3-6) are latched into unk1D6
   bits 2/3; either one set picks a new random walk. When the walk step is done
   (step_pos_xy_plain returns 0), it aims at the entry if it is inside a zone, else walks again. */
void entry_overlap_flags_zone(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *target;
    u8 *base; /* base + 0x17E is obj->unk1D6 */
    u8 *params;

    base = (u8 *)obj + 0x58;
    if (find_active_entry(owner, &idx))
    {
        target = *(owner->entries + idx);
        params = (u8 *)((struct Record *)obj->ai.rec);
        {
            s32 v = params[0x28];
            box[0] = (s8)v << 4;
        }
        box[2] = (s8)params[0x29] << 4;
        box[4] = (s8)params[0x2A] << 4;
        box[1] = (s8)params[0x2B] << 4;
        box[3] = (s8)params[0x2C] << 4;
        box[5] = (s8)params[0x2D] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)obj, (struct FieldObj *)target, box[4],
                                       box[5]))
        {
            obj->flags.bits.unk20D_2 = 0;
            *slot = (u32)face_entry;
            return;
        }
    }
    if ((((u32) * ((u8 *)obj + 0x4D) << 25) >> 28) & 0xA)
    {
        ((struct Flags8 *)(base + 0x17E))->bit2 = 1;
    }
    if ((((u32) * ((u8 *)obj + 0x4D) << 25) >> 28) & 5)
    {
        ((struct Flags8 *)(base + 0x17E))->bit3 = 1;
    }
    if (*(base + 0x17E) & 0xC)
    {
        *slot = (u32)random_cell_walk;
        return;
    }
    if (step_pos_xy_plain(obj))
    {
        return;
    }
    if (zone_point_code((struct Room *)owner, obj, 0) != -1)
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
void face_entry(struct Room *owner, struct FieldObj *obj, u32 *nextHandler)
{
    struct FieldObj *target;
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
    targetIdx = find_active_entry(owner, &targetIdx) ? targetIdx : ((u32)owner->flags208 << 30) >> 31;
    target = *(owner->entries + targetIdx);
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
        ((struct BitsMode *)&obj->touch.bytes.b24)->low = dir;
        facing = &obj->touch.bytes.b24;
    }
    else
    {
        dir = (~dy >> 31) & 4;
        ((struct BitsMode *)&obj->touch.bytes.b24)->low = dir;
        facing = &obj->touch.bytes.b24;
    }
    cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)*facing << 29) >> 29, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell + 4, 0);
    obj->flags.bits.state = 1;
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    obj->heading = (dx | dy) != 0 ? (angle_of_vector16(dx, dy) + 0x10) >> 8 : 0xFF;
    *(u16 *)(beh + 0x17A) = 6;
    *(u16 *)(beh + 0x17C) = 4;
    *nextHandler = (u32)ai_face_target_tick;
}

/*
 * AI step of an enemy that faces and chases its target. The target is the leader's active child
 * (leader->flags208), found through the leader's slot table. While the enemy is idle it turns to face
 * the target (the facing bits sit in its jump field, bit 2 for a vertical facing). When it is
 * ready to act it waits a random number of frames, rolls between a long and a short wait, then
 * either dashes or hops (*nextAi is set to the next AI step).
 */
void ai_face_target_tick(struct Room *leader, struct FieldObj *obj, u32 *nextAi)
{
    struct FieldObj *target;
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
    targetIdx = find_active_entry(leader, &targetIdx) ? targetIdx : ((u32)leader->flags208 << 30) >> 31;
    target = *(leader->entries + targetIdx);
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
            ((struct BitsMode *)&obj->touch.bytes.b24)->low = facing;
            facingBits = &obj->touch.bytes.b24;
        }
        else
        {
            facing = (~dy >> 31) & 4;
            ((struct BitsMode *)&obj->touch.bytes.b24)->low = facing;
            facingBits = &obj->touch.bytes.b24;
        }
        ((struct BitsMode *)((u8 *)obj + 0x4C))->low = (*facingBits << 29) >> 29;
    }
    if (*(u16 *)(ai + 0x17C) == 4 && obj->sprite->frame == 1 &&
        obj->sprite->frameTime <= obj->sprite->animSpeed)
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
        obj_set_cell_coord(
            (struct FieldObj *)obj,
            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)obj->touch.bytes.b24 << 29) >> 29, 2) + 8, 0);
        obj->sprite->animSpeed = (*(u8 **)(ai + 0x158) + 0x2E)[rand_below(2, mt19937_next())];
        *(u16 *)(ai + 0x17C) = 8;
    }
    else if (obj->sprite->flags.bits.animDone && *(u16 *)(ai + 0x17C) == 8)
    {
        if (--*(u16 *)(ai + 0x17A) == 0)
        {
            if (*(u16 *)(ai + 0x178) == (s8)(*(u8 **)(ai + 0x158))[0x37])
            {
                obj->sprite->anim = 0xC;
                obj_load_record(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                *(u16 *)(ai + 0x17C) = 0xC;
            }
            else
            {
                obj_set_cell_coord(
                    (struct FieldObj *)obj,
                    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)obj->touch.bytes.b24 << 29) >> 29, 2) +
                        0xC,
                    0);
                *(u16 *)(ai + 0x17C) = 0xC;
            }
        }
    }
    else if (obj->sprite->anim != 0xC && *(u16 *)(ai + 0x17C) == 0xC && obj->sprite->frame == 1 &&
             obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        obj->sprite->flags.bits.mode = 1;
        *nextAi = (u32)ai_start_dash;
    }
    else if (obj->sprite->anim == 0xC && *(u16 *)(ai + 0x17C) == 0xC && obj->sprite->frame == 2 &&
             obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        *nextAi = (u32)ai_start_hop;
    }
}

/* Launches obj's child object (obj->unk344) in obj's facing direction: gives it a speed picked at
 * random from obj's table, places it in front of obj, then hands over to ai_dash_step, which moves
 * it until it hits something. */
void ai_start_dash(struct FieldObj *unused, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *child;
    u8 dir;
    u16 speed;
    s32 pick;
    s32 x;
    s32 y;
    s32 z;
    s32 pad[4];

    child = obj->u.enemy.body;
    /* facing (low 3 bits of unk24) to one of four directions: 0 up, 1 right, 2 down, 3 left */
    dir = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                          (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
    pick = rand_below(2, mt19937_next());
    speed = (&((struct Record *)obj->ai.rec)->unk30)[pick];
    obj->flags.bits.unk20D_2 = 0;
    switch (dir)
    {
    case 0:
        child->speedX = dir;
        child->speedY = -speed;
        break;
    case 1:
        child->speedX = speed;
        child->speedY = 0;
        break;
    case 2:
        child->speedX = 0;
        child->speedY = speed;
        break;
    case 3:
        child->speedX = -speed;
        child->speedY = 0;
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
    z += obj->zOffset;
    obj_set_or_add_pos((struct FieldObj *)child, x, y, z, 1, 0);
    child->tileBoxWidth = 0x800;
    child->boxWidth = 0x800;
    child->tileBoxHeight = 0x800;
    child->boxHeight = 0x800;
    child->tileBoxDepth = 0x800;
    child->boxDepth = 0x800;
    obj_load_record(child->sprite, 0xD, -1, NULL, 0);
    obj->sprite->flags.bits.mode = 1;
    *slot = (u32)ai_dash_step;
}

/* AI state after ai_start_dash: moves obj's projectile (obj->unk344) by its speed each frame
 * (obj's state bits clear once obj's cell flags the end of its animation). When the projectile is
 * hidden, its hit check (method at +0x68 of its class) reports a hit, it is flagged in unk24 or it
 * leaves the active layers, it is hidden and unlinked, obj's unk20D bit 2 is set and the AI goes
 * on to the next state (slot[1]). */
void ai_dash_step(struct FieldObj *parent, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *shot;
    struct VtblEntry *method;
    u8 hit;

    shot = obj->u.enemy.body;
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->spriteWidth, 2); /* result unused */
    if (obj->sprite->flags.bits.animDone)
    {
        obj->flags.bits.state = 0;
    }
    shot->posX += shot->speedX;
    shot->posY += shot->speedY;
    if (!(shot->flags.bytes.b216 & 0x20))
    {
        method = (struct VtblEntry *)(((u8 *)shot->klass) + 0x68);
        hit = ((u8 (*)(void *))method->fn)((u8 *)shot + method->off);
        /* 0x20C: the layers it is on */
        if (!hit && !(*(u32 *)&shot->touch.bytes.b24 & 0x18000) &&
            (*(u32 *)((u8 *)shot + 0x20C) & (u32)gDispCntHiShadow) == (u32)gDispCntHiShadow)
        {
            return;
        }
    }
    obj->flags.bits.unk20D_2 = 1;
    obj_set_active((struct FieldObj *)shot, 0);
    obj_set_sprite_link((struct FieldObj *)shot, 0);
    *slot = slot[1];
}

/* AI state: launches obj's projectile (obj->unk344) straight up. It is shown and linked, placed 3 px
 * in front of obj (behind when obj's cell is flipped) and 0x19 above it, given a rise speed picked at
 * random from obj's parameter table (u16s at +0x38) and record 0xE; obj's cell plays mode 1 and
 * ai_airborne follows the projectile from there. */
void ai_start_hop(struct FieldObj *parent, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *shot;
    u8 *body;
    u8 *params;
    s32 roll;
    s32 offsetX;
    s32 x;
    s32 y;
    s32 z;

    body = (u8 *)obj + 0x58;
    shot = obj->u.enemy.body;
    obj->flags.bits.unk20D_2 = 0;
    obj_set_active((struct FieldObj *)shot, 1);
    obj_set_sprite_link((struct FieldObj *)shot, 1);
    if (obj->sprite->oam.bits.flipX)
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
    z += obj->zOffset;
    obj_set_or_add_pos((struct FieldObj *)shot, x, y, z, 1, 0);
    shot->tileBoxWidth = 0x1000;
    shot->boxWidth = 0x1000;
    shot->tileBoxHeight = 0xA00;
    shot->boxHeight = 0xA00;
    shot->tileBoxDepth = 0x800;
    shot->boxDepth = 0x800;
    roll = rand_below(2, mt19937_next());
    params = *(u8 **)(body + 0x158);
    shot->moveStepZ = ((u16 *)(params + 0x38))[roll];
    obj->sprite->flags.bits.mode = 1;
    obj_load_record(shot->sprite, 0xE, -1, NULL, 0);
    obj->flags.bits.unk20E_2 = 1;
    *slot = (u32)ai_airborne;
}

/* AI state after ai_start_hop: obj's projectile (obj->unk344) rises by its unk2DC each frame, and
 * obj's cell gets state 6 once its timer runs out. When the projectile is gone (hidden, flagged in
 * byte 0x25, off the active layers, 0xF0 above the higher of the two heroes, or off screen
 * vertically), it is unlinked, a random wait from obj's parameter table (u8s at +0x3C) is set, and
 * after the wait ai_leap_to_target drops it on a hero. */
void ai_airborne(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *shot;
    struct FieldObj *heroA;
    struct FieldObj *heroB;
    struct FieldObj *higher;
    struct Cell *cell;
    u8 *body;
    u8 *params;
    s32 heroAZ;
    s32 heroBZ;
    s32 timer;
    s32 roll;

    body = (u8 *)obj + 0x58;
    shot = obj->u.enemy.body;
    heroA = parent->subA;
    heroAZ = heroA->posZ + heroA->zOffset;
    heroB = parent->subB;
    heroBZ = heroB->posZ + heroB->zOffset;
    higher = heroB;
    if (heroAZ >= heroBZ)
    {
        higher = heroA;
    }
    shot->zOffset = shot->zOffset + shot->moveStepZ;
    cell = (struct Cell *)obj->sprite;
    if (cell->unk23 > 4)
    {
        timer = cell->unk2A - cell->unk20;
        if (timer <= 0)
        {
            cell->unk23 = 6;
            obj->flags.bits.state = 0;
        }
    }
    /* 0x20C: the layers it is on, 0x52: its screen y */
    if ((shot->flags.bytes.b216 & 0x20) || (((u8 *)shot)[0x25] & 0x78) ||
        (*(u32 *)((u8 *)shot + 0x20C) & (u32)gDispCntHiShadow) != (u32)gDispCntHiShadow ||
        shot->posZ + shot->zOffset >= higher->posZ + higher->zOffset + 0xF000 ||
        *(s16 *)((u8 *)shot + 0x52) < 0 || *(s16 *)((u8 *)shot + 0x52) > 0x9F)
    {
        obj_set_sprite_link((struct FieldObj *)shot, 0);
        roll = rand_below(2, mt19937_next());
        params = *(u8 **)(body + 0x158);
        timer = (params + 0x3C)[roll];
        *(u16 *)(body + 0x17A) = timer;
        obj->flags.bits.state = 0;
        *slot = (u32)tick_store;
        slot[3] = (u32)ai_leap_to_target;
    }
}

/* AI state: drop obj's projectile (obj->unk344) on the active hero. It starts 0xF0 above the spot
 * the hero will reach in 24 frames, or the spot 24 frames behind when there's no floor to land on
 * ahead; with no active hero, 0x20 to obj's right. Fall speed and gravity are picked at random
 * from obj's parameter table, then ai_hop_fall runs the fall. */
void ai_leap_to_target(struct Room *parent, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *shot;
    struct FieldObj *target;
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
    shot = obj->u.enemy.body;
    if (find_active_entry(parent, &idx))
    {
        target = *(parent->entries + idx);
        vxp = &target->speedX;
        aimX = target->posX + (((*vxp << 1) + *vxp) << 3);
        if (aimX < 0)
        {
            aimX += 0xFFF;
        }
        tileX = aimX >> 12;
        vyp = &target->speedY;
        aimY = target->posY + (((*vyp << 1) + *vyp) << 3);
        if (aimY < 0)
        {
            aimY += 0xFFF;
        }
        tileY = aimY >> 12;
        obj_probe_tile_heights((struct FieldObj *)obj, tileX, tileY, &floorZ, &lowZ, &highZ);
        if (floorZ == 0x7FFFFFFF || (lowZ != 0x7FFFFFFF && highZ == 0x7FFFFFFF))
        {
            shot->posX = target->posX - (((*vxp << 1) + *vxp) << 3);
            shot->posY = target->posY - (((*vyp << 1) + *vyp) << 3);
        }
        else
        {
            shot->posX = target->posX + (((target->speedX << 1) + target->speedX) << 3);
            shot->posY = target->posY + (((target->speedY << 1) + target->speedY) << 3);
        }
        shot->posZ = target->posZ;
        dz = 0xF000;
    }
    else
    {
        shot->posX = obj->posX + 0x2000;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        dz = obj->zOffset + 0xF000;
    }
    shot->zOffset = dz;
    obj_set_sprite_link((struct FieldObj *)shot, 1);
    roll = rand_below(2, mt19937_next());
    /* obj->unk1B0: u16 fall speeds at +0x3E, u8 gravities at +0x42 */
    shot->gravity = ((u16 *)(*(u8 **)(body + 0x158) + 0x3E))[roll];
    roll2 = rand_below(2, mt19937_next());
    params = *(u8 **)(body + 0x158);
    shot->moveStepZ = (params + 0x42)[roll2];
    *slot = (u32)ai_hop_fall;
}

/* AI state after ai_leap_to_target: while obj's projectile (obj->unk344) is shown, it falls by its
 * fall speed (unk248) each frame, the speed growing by its gravity (unk2DC); on reaching the
 * ground it is hidden and gets event 2 through its vtable's entry at +0x80. Once it is hidden and
 * its sequence (unk212 bits 7-8) has ended, it goes back to obj's position, is unlinked, and the
 * AI goes on to the state saved in slot[2]. */
void ai_hop_fall(u32 unused, struct FieldObj *obj, u32 *slot)
{
    struct FieldObj *shot;
    struct Vtbl80 *vt;
    u16 sequence;

    shot = obj->u.enemy.body;
    if (shot->flags.bytes.b20C & 1)
    {
        shot->zOffset = shot->zOffset - shot->gravity;
        shot->gravity += shot->moveStepZ;
        if (shot->zOffset > 0)
        {
            return;
        }
        shot->zOffset = 0;
        obj_set_active((struct FieldObj *)shot, 0);
        vt = (struct Vtbl80 *)(((u8 *)shot->klass) + 0x80);
        vt->fn((u8 *)shot + vt->off, 2);
    }
    else
    {
        sequence = *(u16 *)&shot->flags.bytes.b212 & 0x180;
        if (sequence != 0)
        {
            return;
        }
        obj->flags.bits.unk20D_2 = 1;
        shot->posX = obj->posX;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        shot->zOffset = obj->zOffset;
        ((struct Seq212 *)&shot->flags.bytes.b212)->active = 0;
        obj->moveStepZ = sequence;
        obj->flags.bits.unk20E_2 = 0;
        obj_set_sprite_link((struct FieldObj *)shot, 0);
        *slot = slot[2];
    }
}

typedef void (*ChaseHandler)(void *owner, struct FieldObj *obj, u32 *slot);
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

struct BoxVol
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
    s32 z;
    s32 dz;
};

struct Room;
struct FieldObj;

/* Starts the companion's seek AI: loads sprite record 9, eases both motion axes
 * (A and B) to 0x10 at speed 1, unlinks the sprite, clears its state flags and
 * installs ai_seek_target as the per-frame state handler. */
void obj_enter_ai(void *parent, struct FieldObj *obj)
{
    obj->u.enemy.flags.bits.unk33E_4 = 0;
    obj_load_anim_table(obj);
    obj_load_record(obj->sprite, 9, -1, NULL, 0);
    obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_set_motion_b((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_advance_axes((struct FieldObj *)obj);
    obj_clear_flags_2b5_30((struct FieldObj *)obj);
    obj_clear_flags_2b5_c0((struct FieldObj *)obj);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj->flags.bits.touchable = 0;
    obj->flags.bits.stoppedByBros = 0;
    obj->flags.bits.solidToBros = 0;
    obj->flags.bits.unk20D_2 = 0;
    obj->ai.state = (EnemyFn)(u32)run_state_handler;
    obj->ai.handler[0] = (void (*)())(u32)ai_seek_target;
}

/* Companion AI state: waits until the owner's active partner is inside the companion's box
 * (extent 0x22), then links its sprite and eases both motion axes (A and B) to 0x100 at a speed
 * picked at random from the parameter record's bytes +0x20..+0x23; next state ai_check_flags_c0. */
void ai_seek_target(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    u8 box[0x10];
    u8 activeIdx;
    struct FieldObj *partner;
    u8 *speedPtr;
    u16 speed;

    if (find_active_entry(owner, &activeIdx) != 0)
    {
        /* owner's entries start at word 10 (+0x28) */
        partner = *(owner->entries + activeIdx);
        obj_box_to_stack((s16 *)box, (struct FieldObj *)obj, 0x22, 0x10);
        if (point_in_box((s16 *)box, (struct FieldObj *)partner, 0x7FFF, 0) != 0)
        {
            u32 roll;
            u32 goal;

            obj_set_sprite_link((struct FieldObj *)obj, 1);
            roll = rand_below(4, mt19937_next());
            speedPtr = (u8 *)(roll + (u32)((u8 *)obj->ai.rec)) + 0x20;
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
void ai_check_flags_c0(void *parent, struct FieldObj *obj, u32 *slot)
{
    struct ByteBits *done;
    u8 moving;
    u8 doneFlags;
    u32 doneA;
    u32 doneB;

    moving = obj_flags_2b5_30_set((struct FieldObj *)obj);
    if (moving == 0)
    {
        obj_clear_flags_2b5_30((struct FieldObj *)obj);
        obj->ai.flags.bits.b2 = 1;
    }
    moving = obj_flags_2b5_c0_set((struct FieldObj *)obj);
    done = (struct ByteBits *)&obj->ai.flags.byte;
    if (moving == 0)
    {
        obj_clear_flags_2b5_c0((struct FieldObj *)obj);
        done->b3 = 1;
    }
    doneFlags = obj->ai.flags.byte;
    doneA = ((u32)doneFlags << 29) >> 31;
    doneB = ((u32)doneFlags << 28) >> 31;
    if (doneB & doneA)
    {
        obj->flags.bits.solidToBros = 1;
        obj->flags.bits.stoppedByBros = 1;
        obj->flags.bits.touchable = 1;
        obj->flags.bits.unk20D_2 = 1;
        done->b3 = 0;
        done->b2 = 0;
        obj->boxWidth = 0xE00;
        obj->boxHeight = 0x100;
        obj->boxDepth = 0x800;
        *slot = (u32)ai_choose_move_target;
    }
}

void ai_choose_move_target(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)obj + 0x58);
    s16 *tbl = ((s16 *)&obj->ai.params);
    struct FieldObj *target;
    s16 box[8];
    u8 chance;
    u32 seed;
    s32 dx;
    s32 dy;
    ByteArg zero1 = { 0 }; /* these calls pass start_move_to a ByteArg variable (value-first stack byte) */
    ByteArg zero2 = { 0 };
    ByteArg zero3 = { 0 };

    if ((((struct FieldObj *)owner->entries[0])->flags.bytes.b20C & 1) == 0 ||
        (((struct FieldObj *)owner->entries[1])->flags.bytes.b20C & 1) == 0)
    {
        obj_set_part_sizes((struct FieldObj *)obj, 0, 0xE, 2, 8);
        *slot = (u32)ai_wander_random;
        return;
    }
    switch (zone_point_code((struct Room *)owner, (struct FieldObj *)obj, 0))
    {
    case -1:
        target = (struct FieldObj *)owner->subA;
        obj_box_to_stack(box, (struct FieldObj *)obj, 0x28, 8);
        box[0] = -box[0];
        box[3] = -box[3];
        if ((u8)boxes_overlap(box, (struct FieldObj *)obj, (struct FieldObj *)target, 0x7FFF, 0) == 0)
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
    chance = ((u8 *)obj->ai.rec)[rand_below(2, mt19937_next()) + 0x24];
    seed = mt19937_next();
    if ((u32)rand_below(1001, seed) <= chance * 10)
    {
        ((void (*)(struct FieldObj *, s32, s32, s32, ByteArg))start_move_to)(
            (struct FieldObj *)obj, target->posX, target->posY, tbl[rand_below(4, mt19937_next())], zero1);
    }
    else
    {
        dx = obj->posX - target->posX;
        if (dx < 0)
            dx = -dx;
        dy = obj->posY - target->posY;
        if (dy < 0)
            dy = -dy;
        if (dx >= dy)
            ((void (*)(struct FieldObj *, s32, s32, s32, ByteArg))start_move_to)(
                (struct FieldObj *)obj, target->posX, obj->posY, tbl[rand_below(4, mt19937_next())], zero2);
        else
            ((void (*)(struct FieldObj *, s32, s32, s32, ByteArg))start_move_to)(
                (struct FieldObj *)obj, obj->posX, target->posY, tbl[rand_below(4, mt19937_next())], zero3);
    }
    ai->homeX = obj->posX;
    ai->homeY = obj->posY;
    ai_set_anim_by_mode(obj, 1);
    *slot = (u32)ai_move_or_return;
}

/*
 * AI state: with a small strike box (8 x 4 x 6 px, 8.8 fixed point) swapped in for the
 * check, if the object overlaps either of the owner's targets it goes on to
 * ai_aim_and_strike. Otherwise it keeps stepping its current move; once that ends it
 * walks back home at a random one of its speeds tbl[4..7] (step_xy_or_handler) when
 * it's outside its area, or picks a new move target (ai_choose_move_target).
 */
void ai_move_or_return(struct Room *owner, struct FieldObj *obj, u32 *slot)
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
    tbl = ((s16 *)&obj->ai.params);
    savedSizeX = obj->boxWidth;
    savedSizeY = obj->boxHeight;
    savedSizeZ = obj->boxDepth;
    obj->boxWidth = 0x800;
    obj->boxHeight = 0x400;
    obj->boxDepth = 0x600;
    if ((widths_overlap_x((struct FieldObj *)obj, (struct FieldObj *)owner->subA) != 0 &&
         heights_overlap_y((struct FieldObj *)obj, (struct FieldObj *)owner->subA) != 0) ||
        (widths_overlap_x((struct FieldObj *)obj, (struct FieldObj *)owner->subB) != 0 &&
         heights_overlap_y((struct FieldObj *)obj, (struct FieldObj *)owner->subB) != 0))
    {
        obj->boxWidth = savedSizeX;
        obj->boxHeight = savedSizeY;
        obj->boxDepth = savedSizeZ;
        *slot = (u32)ai_aim_and_strike;
    }
    else
    {
        obj->boxWidth = savedSizeX;
        obj->boxHeight = savedSizeY;
        obj->boxDepth = savedSizeZ;
        if (step_pos_xy_plain((struct FieldObj *)obj) == 0)
        {
            if ((u8)obj_inside_area(obj) == 0)
            {
                roll = rand_below(4, mt19937_next());
                speed = tbl[roll + 4];
                start_move_to((struct FieldObj *)obj, ai->homeX, ai->homeY, speed, (u8)0);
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
void ai_aim_and_strike(struct Room *owner, struct FieldObj *obj, u32 *nextHandler)
{
    u16 *animTable;
    u8 targetIdx;
    u8 *targetIdxp;
    u32 pick;
    struct FieldObj *target;
    s32 dx;
    s32 dy;
    u32 facingDir;
    u32 cell;
    u32 vecAngle;
    u32 roll;
    u32 angle;

    ai_set_facing_from_velocity(owner, obj);
    animTable = ((s16 *)&obj->ai.params);
    targetIdxp = &targetIdx;
    if (find_active_entry(owner, targetIdxp) == 0)
        pick = ((u32)owner->flags208 << 30) >> 31;
    else
        pick = targetIdx;
    *targetIdxp = pick;
    target = *(owner->entries + targetIdx);
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        facingDir = (((u16)vecAngle + 0x1000) >> 13) & 7;
    }
    else
        facingDir = -1;
    obj->touch.bits.dir = facingDir;
    cell = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->touch.bits.dir, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    obj->flags.bits.state = 1;
    obj->sprite->flags.bits.mode = 1;
    roll = rand_below(4, mt19937_next());
    obj->sprite->animSpeed = animTable[roll + 20];
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        angle = (vecAngle + 0x10) >> 8;
    }
    else
        angle = 0xFF;
    obj->heading = angle;
    *nextHandler = (u32)ai_set_box_for_state;
}

/* Sizes the companion's collision box from its sprite's state (state 0 keeps the box it had). When the
   sprite has flag 8 set, the object's state bits are cleared and it hands over to run_e93c_then_handler. */
void ai_set_box_for_state(void *parent, struct FieldObj *obj, u32 *nextHandler)
{
    u8 spriteState;

    spriteState = obj->sprite->frame;
    if (spriteState > 1)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0xC00;
        obj->boxDepth = 0x800;
    }
    else if (spriteState != 0)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x800;
        obj->boxDepth = 0x800;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        obj->flags.bits.state = 0;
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
void ai_hold_at_home(void *parent, struct FieldObj *obj, u32 *slot)
{
    s16 *tbl;
    struct Behavior *ai;
    struct Sprite **sprp;
    s32 timer;
    s32 step;
    s32 speed;
    u32 roll;

    ai = (struct Behavior *)((u8 *)obj + 0x58);
    tbl = ((s16 *)&obj->ai.params);
    if (obj->sprite->frame == 0)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x600;
        obj->boxDepth = 0x800;
    }
    else
    {
        if (obj->sprite->frame > 1)
            return;
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x800;
        obj->boxDepth = 0x800;
    }
    sprp = &obj->sprite;
    if ((*sprp)->frame > 1)
        return;
    timer = (*sprp)->frameTime;
    step = (*sprp)->animSpeed;
    if (step < 0)
        step = -step;
    if (timer > step)
        return;
    obj->flags.bits.state = 0;
    obj_load_record((*sprp), 9, -1, NULL, 0);
    obj->boxWidth = 0xE00;
    obj->boxHeight = 0x100;
    obj->boxDepth = 0x800;
    if ((u8)obj_inside_area(obj) == 0)
    {
        roll = rand_below(4, mt19937_next());
        speed = tbl[roll + 4];
        start_move_to((struct FieldObj *)obj, ai->homeX, ai->homeY, speed, (u8)0);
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
void obj_load_anim_table(struct FieldObj *obj)
{
    s16 *params;
    s8 *src;

    params = ((s16 *)&obj->ai.params);
    src = ((u8 *)obj->ai.rec);
    cpu_set(src, params, 4); /* 4 halfwords */
    src += 8;
    cpu_set(src, (s16 *)&obj->ai.params.wander.animSpeed[0], 4);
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
void ai_set_facing_from_velocity(struct Room *owner, struct FieldObj *obj)
{
    s16 *params;
    s16 *vyp;
    s16 *vxp;
    u8 targetIdx;
    u8 *targetIdxp;
    u32 pick;
    struct FieldObj *target;
    s32 dx;
    s32 dy;
    s32 dir;
    u32 cell;
    u32 vecAngle;
    u32 roll;
    u32 angle;

    params = ((s16 *)&obj->ai.params);
    targetIdxp = &targetIdx;
    if (find_active_entry(owner, targetIdxp) == 0)
        pick = ((u32)owner->flags208 << 30) >> 31;
    else
        pick = targetIdx;
    *targetIdxp = pick;
    /* owner->entries[targetIdx] */
    target = *(owner->entries + targetIdx);
    obj->flags.bits.state = 1;
    vxp = &obj->speedX;
    vyp = &obj->speedY;
    {
        u32 vx = (u16)vxp[0];
        if ((vx | (u16)vyp[0]) != 0)
        {
            vecAngle = angle_of_vector16(vxp[0], vyp[0]);
            /* nearest of 8 directions (0x2000 of the 0x10000 circle each) */
            dir = (((u16)vecAngle + 0x1000) >> 13) & 7;
        }
        else
            dir = -1;
    }
    obj->touch.bits.dir = dir;
    cell = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->touch.bits.dir, 2);
    obj_set_cell_coord((struct FieldObj *)obj, cell, 0);
    roll = rand_below(4, mt19937_next());
    obj->sprite->animSpeed = params[roll + 20];
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    if ((dx | dy) != 0)
    {
        vecAngle = angle_of_vector16(dx, dy);
        angle = (vecAngle + 0x10) >> 8;
    }
    else
        angle = 0xFF;
    obj->heading = angle;
}

/* Mirrored sprite reload: loads obj's sprite again from record 5 (using the sprite's own record
   id), sets obj's state low3 to 1 and the sprite's flags mode to 1, and negates the sprite's anim. */
void ai_reload_sprite_mirrored(void *parent, struct FieldObj *obj)
{
    struct Sprite **sprp;
    u32 zero;

    sprp = &obj->sprite;
    zero = 0;
    obj_load_record((*sprp), (*sprp)->anim, 5, NULL, zero);
    obj->flags.bits.state = 1;
    (*sprp)->flags.bits.mode = 1;
    (*sprp)->animSpeed = -(*sprp)->animSpeed;
}

/* Reloads the sprite with record 9, puts the object in AI state 4 and sets the sprite's anim value
 * to a random one of its parameters (obj_load_anim_table): tbl[8..11] for mode 0 (before a new move
 * target), tbl[12..13] for mode 1, tbl[18..19] for mode 2 (walking back home; the record is reloaded
 * once more first). */
void ai_set_anim_by_mode(struct FieldObj *obj, u8 mode)
{
    u16 *params;
    u32 roll;

    params = ((s16 *)&obj->ai.params);
    obj_load_record(obj->sprite, 9, -1, NULL, 0);
    sprite_step_e6a0(obj->sprite);
    obj->flags.bits.state = 4;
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
        obj_load_record(obj->sprite, 9, -1, NULL, 0);
        sprite_step_e6a0(obj->sprite);
        roll = rand_below(2, mt19937_next());
        obj->sprite->animSpeed = params[roll + 18];
        break;
    }
}

/* Wander state: walks toward a random edge of the roaming box or a random diagonal (50/50), sets the
 * state bits to 1 and hands the next frame to pick_next_handler. */
void ai_wander_random(void *parent, struct FieldObj *obj, u32 *nextState)
{
    if ((rand_below(100, mt19937_next()) & 1) != 0)
        wander_to_edge((struct FieldObj *)obj, 0x10, 0x100);
    else
        wander_diag((struct FieldObj *)obj, 0x10, 0x100);
    obj->flags.bits.state = 1;
    *nextState = (u32)pick_next_handler;
}

/* Returns 1 when the object's point lies inside its area box (flags 0x22, index 0), else 0. */
u32 obj_inside_area(struct FieldObj *obj)
{
    u8 box[0x10];
    u32 inside;

    obj_box_to_stack((s16 *)box, (struct FieldObj *)obj, 0x22, 0);
    /* the whole return register */
    inside = ((u32 (*)(s16 *, struct FieldObj *, s32, s32))point_in_box)((s16 *)box, (struct FieldObj *)obj,
                                                                         0x7FFF, 0);
    if ((u8)inside != 0)
        inside = 1;
    return inside;
}

/* Strike finished: reloads the companion's sprite mirrored (ai_reload_sprite_mirrored), then
   makes ai_hold_at_home the object's next handler. */
void run_e93c_then_handler(void *parent, struct FieldObj *obj, u32 *nextHandler)
{
    ai_reload_sprite_mirrored(parent, obj);
    *nextHandler = (u32)ai_hold_at_home;
}

/* Move handler for walking home: when the companion's step ends (step_pos_xy_plain returns 0),
 * the next handler becomes ai_choose_move_target. */
void step_xy_or_handler(void *parent, struct FieldObj *obj, u32 *next_handler)
{
    if (step_pos_xy_plain((struct FieldObj *)obj) == 0)
        *next_handler = (u32)ai_choose_move_target;
}

/* Entity mode 42 (the mode table's entry for it) does nothing. */
void entity_mode_42_noop(void)
{
}

/* Sets up a companion that follows its parent (the linked form of setup_linked_ced5): clears its
   record fields, snaps it to the linked spot, and points its state and face handlers at
   run_state_handler and face_entry. `parent` is not used here. */
void setup_linked_d3cd(void *parent, struct FieldObj *obj)
{
    obj->u.enemy.flags.bits.unk33E_4 = 1;
    reset_record_fields((struct FieldObj *)obj);
    obj->u.enemy.flags.bits.unk33D_3 = 1;
    snap_to_linked((struct FieldObj *)obj);
    obj->ai.state = (EnemyFn)(u32)run_state_handler;
    obj->ai.handler[0] = (void (*)())(u32)face_entry;
    obj->ai.handler[1] = (void (*)())(u32)face_entry;
    obj->ai.prep = (EnemyFn)(u32)face_entry;
}

/* Sets up a companion as a linked random walker (the walking sibling of setup_linked_d3cd): sets flags33E
 * bit 4, clears its record fields, sets flags33D bit 3, snaps it to the linked spot, and points its
 * state handler at run_state_handler and its two face handlers at random_cell_walk. `parent` is not used
 * here. */
void setup_linked_ced5(void *parent, struct FieldObj *obj)
{
    obj->u.enemy.flags.bits.unk33E_4 = 1;
    reset_record_fields((struct FieldObj *)obj);
    obj->u.enemy.flags.bits.unk33D_3 = 1;
    snap_to_linked((struct FieldObj *)obj);
    obj->ai.state = (EnemyFn)(u32)run_state_handler;
    obj->ai.handler[0] = (void (*)())(u32)random_cell_walk;
    obj->ai.handler[1] = (void (*)())(u32)random_cell_walk;
    obj->ai.prep = (EnemyFn)(u32)random_cell_walk;
}

/* Chooses the companion's next handler, written to *nextHandler: when both entries of parent are
 * active (flags20C bit 0) it is ai_choose_move_target; otherwise, if obj has no step to take
 * (step_pos_xy_c returns 0), it is ai_wander_random. */
void pick_next_handler(struct Room *parent, struct FieldObj *obj, u32 *nextHandler)
{
    if ((((struct FieldObj *)parent->entries[0])->flags.bytes.b20C & 1) != 0 &&
        (((struct FieldObj *)parent->entries[1])->flags.bytes.b20C & 1) != 0)
        *nextHandler = (u32)ai_choose_move_target;
    else if (step_pos_xy_c((struct FieldObj *)obj) == 0)
        *nextHandler = (u32)ai_wander_random;
}

static inline void clear_child_handler(struct FieldObj *c)
{
    c->ai.handler[0] = 0;
}

/* Puts a companion into follow mode: record 1 gets size 0xA00 x 0x1000 x 0xA00, its animation
 * tables and pose are loaded, it faces the way its sensor says, remembers its current position as
 * home and picks a random index 0-3. It then chases (companion_chase_tick) under
 * entry_switch_handler; under owner kind 0x197 it first waits 15 frames (tick_store). */
void enter_owner_follow(struct Room *parent, struct FieldObj *obj)
{
    struct Sprite **sprp;
    struct FieldObj *child;
    s32 facing;
    struct Sprite *spr;

    child = obj->u.enemy.body;
    obj->u.enemy.flags.bits.unk33E_4 = 1;
    sprp = &obj->sprite;
    if ((*sprp)->anim == 1)
    {
        obj->boxWidth = 0xA00;
        obj->boxHeight = 0x1000;
        obj->boxDepth = 0xA00;
    }
    load_anim_tables(obj);
    obj->flags.bits.state = 1;
    obj->u.enemy.flags.bits.unk33D_3 = 1;
    init_size_and_pose(child);
    spr = obj->sprite;
    facing = (s8)((struct Sensor *)obj->ai.sensor)->unk8;
    spr->oam.bits.flipX = facing;
    obj->ai.hopHeight = (*sprp)->anim;
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->ai.index = rand_below(4, mt19937_next());
    clear_child_handler(child);
    obj->ai.state = (EnemyFn)(u32)companion_chase_tick;
    obj->ai.handler[0] = (void (*)())(u32)entry_switch_handler;
    if (parent->room == 0x197)
    {
        obj->ai.waitTimer = 0xF;
        obj->ai.handler[0] = (void (*)())(u32)tick_store;
        obj->ai.nextHandler = (EnemyFn)(u32)entry_switch_handler;
    }
}

/* Ticks a companion that chases its owner: runs the companion's own handler and then the handler of its
   body (child). When the body's move method reports done and the probe allows it, the body is
   deactivated and the companion goes back to idle wait. */
void companion_chase_tick(void *owner, struct FieldObj *companion)
{
    struct FieldObj *body;
    struct AiBlock *bodyAi;
    struct AiBlock *companionAi;
    struct MethodSlot *method;
    u8 moveResult;
    u8 locked;

    body = companion->u.enemy.body;
    companionAi = (struct AiBlock *)((u8 *)companion + 0x58);
    bodyAi = (struct AiBlock *)((u8 *)body + 0x58);
    ((ChaseHandler)companionAi->callback)(owner, companion, &companionAi->callback);
    if (bodyAi->callback == 0)
        return;
    ((ChaseHandler)bodyAi->callback)(owner, body, &bodyAi->callback);
    method = (struct MethodSlot *)(((u8 *)body->klass) + 0x68);
    moveResult = ((u8 (*)(void *))method->fn)((u8 *)body + method->offset);
    if (moveResult == 0)
    {
        locked = body->flags.bytes.b216 & 0x20;
        if (locked == 0 && (body->flags.bytes.b20C & 1) != 0)
        {
            if (probe_body_hit(owner, (struct FieldObj *)body, body->posX, body->posY,
                               body->posZ + body->zOffset, 1, (u16 *)(u32)locked) == 0)
                return;
        }
    }
    bodyAi->callback = 0;
    {
        body->flags.bits.stoppedByTiles = 1;
    }
    obj_deactivate((struct FieldObj *)body);
    enter_idle_wait(companion, &companionAi->callback);
}

/* Companion handler while it follows: once the lead brother (find_active_entry), or else the other one
 * when it is active and has flags352 bit 3 set, is within reach, goes on to obj_load_kind_record;
 * otherwise, when the companion's child has no handler left, picks a random pose (random_pose).
 * The brothers are owner->entries[0] and [1]. */
void entry_switch_handler(struct Room *owner, struct FieldObj *obj, u32 *slot)
{
    u8 unused[0x10];
    u8 broIdx;
    u8 *idxp;
    struct FieldObj *bro;

    idxp = &broIdx;
    if (find_active_entry(owner, idxp) != 0)
    {
        bro = *(owner->entries + *idxp);
        if (entry_within_reach(obj, bro) != 0)
        {
            *slot = (u32)obj_load_kind_record;
            return;
        }
        /* the other brother */
        *idxp = !*idxp;
        bro = *(owner->entries + *idxp);
        if ((((u32)bro->flags.bytes.b20C << 31) >> 31) & (((u32)bro->u.bro.touch.bytes.b352 << 28) >> 31))
        {
            if (entry_within_reach(obj, bro) != 0)
            {
                *slot = (u32)obj_load_kind_record;
                return;
            }
        }
        if (((u32)obj->u.enemy.body->ai.handler[0]) == 0)
            *slot = (u32)random_pose;
    }
}

/* Gives obj a random pose: its sprite (mode 1) takes one of the four animations in tbl[4..7], loads
   record 4 (variant 0) or 5 (variant 1) and steps once; a random index 0-3 goes to index1D0 and the
   handler goes on to obj_roll_spawn. */
void random_pose(void *owner, struct FieldObj *obj, u32 *slot)
{
    struct Sprite **spritePtr;
    struct Behavior *ai;
    s16 *tbl;

    ai = (struct Behavior *)((u8 *)obj + 0x58);
    tbl = ((s16 *)&obj->ai.params);
    spritePtr = &obj->sprite;
    (*spritePtr)->flags.bits.mode = 1;
    (*spritePtr)->animSpeed = tbl[rand_below(4, mt19937_next()) + 4];
    switch (obj->ai.hopHeight)
    {
    case 0:
        obj_load_record((*spritePtr), 4, -1, NULL, 0);
        break;
    case 1:
        obj_load_record((*spritePtr), 5, -1, NULL, 0);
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
void follow_entry_axis(struct Room *owner, struct FieldObj *obj, u32 *handler)
{
    u8 unused[0x10];
    u8 partnerIdx;
    struct Behavior *behavior;
    u16 *speeds;
    u8 *idxp;
    struct FieldObj *partner;

    behavior = (struct Behavior *)((u8 *)obj + 0x58);
    speeds = ((s16 *)&obj->ai.params);
    idxp = &partnerIdx;
    if (find_active_entry(owner, idxp) == 0)
    {
        *handler = (u32)entry_switch_handler;
        return;
    }
    partner = *(owner->entries + *idxp);
    switch (obj->ai.hopHeight)
    {
    case 0:
        if (entry_within_reach(obj, partner) == 0)
        {
            *idxp = !*idxp;
            partner = *(owner->entries + *idxp);
            if (!((((u32)partner->flags.bytes.b20C << 31) >> 31) &
                  (((u32)partner->u.bro.touch.bytes.b352 << 28) >> 31)))
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
            if (entry_within_reach(obj, partner) == 0)
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
        }
        break;
    case 1:
        if (entry_within_reach(obj, partner) == 0)
        {
            *idxp = !*idxp;
            partner = *(owner->entries + *idxp);
            if (!((((u32)partner->flags.bytes.b20C << 31) >> 31) &
                  (((u32)partner->u.bro.touch.bytes.b352 << 28) >> 31)))
            {
                *handler = (u32)entry_switch_handler;
                return;
            }
            if (entry_within_reach(obj, partner) == 0)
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
        if (obj->posY <= partner->posY)
            obj->speedY = speeds[behavior->index];
        else
            obj->speedY = -speeds[behavior->index];
        obj->posY += obj->speedY;
        break;
    case 1:
        if (partner->posY > obj->posY)
        {
            if (obj->posX <= partner->posX)
                obj->speedX = speeds[behavior->index];
            else
                obj->speedX = -speeds[behavior->index];
            obj->posX += obj->speedX;
        }
        break;
    }
}

/* Copies obj's animation record (obj->animTable) into the tables: 8-byte blocks fill
 * obj->tbl[0..3], the child's tbl[0..3], tbl[12..15] and tbl[16..19]; single bytes fill
 * obj->tbl[4..7] and tbl[20..23]. */
void load_anim_tables(struct FieldObj *obj)
{
    register s16 *objTbl asm("r4");
    register void *arg1 asm("r1");
    struct FieldObj *child;
    s16 *childTbl;
    register s8 *rec asm("r6");

    if (obj == arg1)
        childTbl = NULL;
    objTbl = ((s16 *)&obj->ai.params);
    child = obj->u.enemy.body;
    if (child == NULL && obj == NULL)
        childTbl = NULL;
    childTbl = ((s16 *)&child->ai.params);
    rec = ((u8 *)obj->ai.rec);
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
    cpu_set(rec, (s16 *)&child->ai.params.wander.jumpGravity[0], 4);
    rec += 8;
    cpu_set(rec, (s16 *)&child->ai.params.wander.hopHeight[0], 4);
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
void enter_idle_wait(struct FieldObj *obj, u32 *handlers)
{
    struct Sprite **sprp;
    s16 *timers;

    timers = ((s16 *)&obj->ai.params);
    obj->flags.bits.unk20D_2 = 1;
    sprp = &obj->sprite;
    (*sprp)->flags.bits.mode = 0;
    obj->flags.bits.state = 1;
    obj_load_record((*sprp), obj->ai.hopHeight, -1, NULL, 0);
    sprite_step_e6a0(*sprp);
    obj->ai.waitTimer = timers[rand_below(4, mt19937_next()) + 20];
    *handlers = (u32)tick_store;
    handlers[3] = (u32)entry_switch_handler;
}

/* Puts a companion's child in AI state 4 with sprite anim 0x10, reloads its sprite with record 8,
 * gives both of its size triples (size272-276 and size278-27C) 0x800 x 0x600 x 0x600, and sets
 * flags20D bit 3 and flags20F bit 2 while clearing flags20D bits 2 and 5 and flags20E bit 2. */
void init_size_and_pose(struct FieldObj *obj)
{
    struct Sprite **sprp;

    obj->flags.bits.state = 4;
    sprp = &obj->sprite;
    (*sprp)->animSpeed = 0x10;
    obj_load_record((*sprp), 8, -1, NULL, 0);
    sprite_step_e6a0(*sprp);
    obj->tileBoxWidth = 0x800;
    obj->boxWidth = 0x800;
    obj->tileBoxHeight = 0x600;
    obj->boxHeight = 0x600;
    obj->tileBoxDepth = 0x600;
    obj->boxDepth = 0x600;
    obj->flags.bits.stoppedByTiles = 1;
    obj->flags.bits.airborne = 0;
    obj->flags.bits.unk20D_2 = 0;
    obj->flags.bits.unk20E_2 = 0;
    obj->flags.bits.fixedPriority = 1;
}

/* Launch obj from its parent (obj->child): 0x14 pixels in front of it and 0xB above when the
 * parent faces sideways (variant 0), 8 pixels below it when it faces down (variant 1), with a
 * speed picked at random from obj->tbl. Small shots (kind 0) also pick a random travel length;
 * big ones (kind 1) take their speed from another row of the table. */
void spawn_random_offset(struct FieldObj *obj, u8 kind)
{
    u16 *tbl;
    u8 *parentBody;
    struct FieldObj *parent;
    s32 variant;
    u32 speed;
    u32 length;
    u32 pick;
    u32 *lengthCopy;
    u32 *lengthLeft;
    s32 zOff;

    parentBody = (u8 *)obj->u.enemy.body + 0x58;
    tbl = ((s16 *)&obj->ai.params);
    if (kind == 0)
    {
        pick = rand_below(4, mt19937_next());
        lengthLeft = (u32 *)&obj->moveStartOffset;
        lengthCopy = (u32 *)&obj->gravity;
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
        parent = obj->u.enemy.body;
        if (parent->sprite->oam.bits.flipX)
        {
            obj_set_or_add_pos((struct FieldObj *)obj, parent->posX - 0x1400, parent->posY,
                               parent->posZ + parent->zOffset + 0xB00, 1, variant);
            obj->speedX = -speed;
            obj->speedY = variant;
        }
        else
        {
            zOff = 0xB00;
            obj_set_or_add_pos((struct FieldObj *)obj, parent->posX + 0x1400, parent->posY,
                               parent->posZ + zOff + parent->zOffset, 1, variant);
            obj->speedX = speed;
            obj->speedY = variant;
        }
        break;
    case 1:
        zOff = 0xB00;
        obj_set_or_add_pos((struct FieldObj *)obj, obj->u.enemy.body->posX, obj->u.enemy.body->posY + 0x800,
                           obj->u.enemy.body->posZ + zOff + obj->u.enemy.body->zOffset, variant, 0);
        obj->speedX = 0;
        obj->speedY = speed;
        break;
    }
    obj->sprite->animSpeed = 0x10;
    obj->flags.bits.state = 1;
    obj_set_active((struct FieldObj *)obj, 1);
    obj_set_sprite_link((struct FieldObj *)obj, 1);
}

/* Tests whether the companion's hit volume (its position and reach, per variant) overlaps the box.
   The six iwram_div calls are kept for the original's timing; their results are not used. */
u32 box_fx8_div_and_dispatch(void *self, struct FieldObj *obj, struct BoxVol *box)
{
    s32 xMinus;
    s32 xPlus;
    s32 yMinus;
    s32 yPlus;
    s32 zUp;
    s32 zDown;

    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posX, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posY, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->posZ + obj->zOffset, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->x, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->y, 0x100);
    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(box->z + box->dz, 0x100);
    switch (obj->ai.hopHeight)
    {
    case 0:
        if (obj->sprite->oam.bits.flipX)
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
    if (obj->posX + xPlus >= box->x && obj->posX - xMinus <= box->x && obj->posY + yPlus >= box->y &&
        obj->posY - yMinus <= box->y && obj->posZ + obj->zOffset + zUp >= box->z + box->dz &&
        obj->posZ + obj->zOffset - zDown <= box->z + box->dz)
        return 1;
    return 0;
}

/* Tells whether `other` is inside obj's sensor. Variant 0 looks sideways: other's x must lie
 * within half of size278 either side of obj's x. Variant 1 looks up: other's y must lie between
 * obj's y and size27C above it. Both need a sensor of kind 1. Returns 1 if it is, else 0. */
u8 entry_within_reach(struct FieldObj *obj, struct FieldObj *other)
{
    struct Sensor *sensor = (struct Sensor *)obj->ai.sensor;

    if (obj->ai.hopHeight == 0)
    {
        if (sensor->kind == 1)
        {
            u16 half = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->tileBoxWidth, 2);

            if (obj->posX - half <= other->posX && obj->posX + half >= other->posX)
                return 1;
        }
    }
    else if (obj->ai.hopHeight == 1 && sensor->kind == 1)
    {
        if (obj->posY >= other->posY && obj->posY - obj->tileBoxDepth <= other->posY)
            return 1;
    }
    return 0;
}
