#include "global.h"
#include "ram_routines.h"

struct Sprite
{
    u8 filler0[0x11];
    u8 unk11;           // bit 6: flipped horizontally
    u8 unk12;           // bits 1-2: play mode, bit 3: the animation has ended
    u8 filler13[0x20 - 0x13];
    u8 unk20;
    u8 unk21;           // current animation (set by obj_load_record)
};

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

/* Mode3 as a one-byte value (copied whole, edited in a register) */
struct Mode3Byte
{
    u8 mode : 3;
    u8 rest : 5;
} __attribute__((packed));

struct Partner
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    u8 filler14[0x242 - 0x14];
    s16 unk242;         // x speed per frame
    s16 unk244;         // y speed per frame
};

struct Owner
{
    u8 filler0[0x28];
    struct Partner *party[4];
    u8 filler38[0x208 - 0x38];
    u8 unk208;
};

struct Field12
{
    u8 b0 : 1;
    u8 mid : 2;
    u8 rest : 5;
};

struct Sensor
{
    u8 filler0[0x8];
    u8 unk8;
    u8 unk9;
};

struct Ai
{
    u8 filler0[0xD0];
    u16 unkD0[4];
    u8 filler1D8[0x14C - 0xD8];
    void *handler_next;
    u8 filler150[0x178 - 0x150];
    /* the Ai view starts at enemy + 0x58: these are the enemy's unk1D0..unk1D6 */
    u16 unk178;
    u16 unk17A; /* = unk1D2: turn / step counter */
    u16 unk17C; /* = unk1D4: frame counter */
    u8 unk17E;  /* = unk1D6: bit 2 spotted (enemy_wait_scan), run direction (enemy_run_*) */
    u8 filler17F[0x184 - 0x17F];
    s32 unk184;
    s32 unk188;
};

struct StateOut
{
    void *state;
    void *unk4;
    void *unk8;
    void *unkC;
};

struct Enemy
{
    u8 filler0[0x2];
    u8 unk2;
    u8 filler3[0xC - 0x3];
    s32 unkC;           // x
    s32 unk10;          // y
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;           // bits 0-2: facing, 0-7 in 45 degree steps
    u8 unk25;
    u8 filler26[0x34 - 0x26];
    s32 unk34;          // spawn x
    s32 unk38;          // spawn y
    s32 unk3C;          // spawn unk14
    u8 filler40[0x58 - 0x40];
    u8 filler58[0x128 - 0x58];
    u16 unk128[4];      // wait times after a move (Ai.unkD0), one picked at random
    u8 filler130[0x198 - 0x130];
    void *unk198;       /* AI state run each frame (enemy_idle_runner here) */
    void *unk19C;       /* state to switch to once the current move is done */
    void *unk1A0[2];    /* the two sub-state slots (handler and handler_next) */
    u8 filler1A8[0x1B0 - 0x1A8];
    u8 *unk1B0;
    struct Sensor *unk1B4;
    u8 filler1B8[0x1D0 - 0x1B8];
    u16 unk1D0;         // random variant 0-3: indexes the record's per-variant bytes
    u16 unk1D2;         // turn / step counter
    u16 unk1D4;
    u8 unk1D6;
    u8 filler1D7[0x1DC - 0x1D7];
    s32 unk1DC;         // home x (enemy_begin_wait keeps unkC..unk18 here)
    s32 unk1E0;         // home y
    s32 unk1E4;         // home unk14
    s32 unk1E8;         // home unk18
    u8 filler1EC[0x20C - 0x1EC];
    u8 unk20C;
    u8 unk20D;
    u8 unk20E;
    u8 unk20F;
    u8 unk210;
    u8 filler211[0x214 - 0x211];
    u8 unk214;
    u8 unk215;
    u8 unk216;
    u8 filler217[0x242 - 0x217];
    s16 unk242;         // x speed per frame (set by start_move_to)
    s16 unk244;         // y speed per frame
    u8 filler246[0x290 - 0x246];
    u8 *layer290;       // map layer tile_query reads
    struct Sprite *sprite;
    u8 filler298[0x2B6 - 0x298];
    u8 unk2B6;
    u8 filler2B7[0x2DC - 0x2B7];
    u16 unk2DC;
    u16 unk2DE;
    u8 filler2E0[0x33D - 0x2E0];
    u8 unk33D;
    u8 unk33E;
    u8 filler33F[0x344 - 0x33F];
    struct Enemy *body;
};

void run_state_handler(void);
void enemy_push_by_mode(void);
void tick_store(void);
void start_z_move(struct Enemy *ent, s32 z, u32 a, u32 b, u32 c);
void obj_set_cell_coord(struct Enemy *ent, u32 cell, u32 arg);
void enemy_align_body_to_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_start_guard(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_wander_to_edge(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void obj_box_to_stack(s16 *box, struct Enemy *ent, u32 a, u32 b);
u8 point_in_box(s16 *box, void *entry, s32 a, s32 b);
void sprite_step_e6a0(void *sprite);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void enemy_idle_runner(struct Owner *owner, struct Enemy *ent);
void enemy_wait_b_runner(struct Owner *owner, struct Enemy *ent);
void obj_random_target_b(struct Owner *owner, struct Enemy *ent);
void setup_random_offset_state(struct Owner *owner, struct Enemy *ent);
void load_record_fields(struct Enemy *ent, u32 mode);
void load_record_fields_scaled(struct Enemy *ent, u32 mode);
void load_hit_box_words(struct Enemy *ent, u32 mode);
void set_timer_from_table(struct Enemy *ent, u32 index);
void reset_record_fields(struct Enemy *ent);
void obj_set_sprite_link(struct Enemy *ent, u32 zero);
void obj_set_active(struct Enemy *ent, u32 zero);
void obj_refresh_sub_attr(struct Enemy *ent);
u8 z_approach(struct Enemy *ent);
void obj_drift_with_cap_step(struct Enemy *ent);
u8 step_pos_xyz(struct Enemy *ent);
u8 step_pos_xy_b(struct Enemy *ent);
u8 step_pos_xy_c(struct Enemy *ent);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
u32 angle_of_vector16(s32 x, s32 y);
u8 find_active_entry(struct Owner *owner, u8 *idx);
/* Which of the owner's two targets box_hit_kind tests the hit box against (see code_0813AC90.c). */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,
    BOX_HIT_B = 2,
    BOX_HIT_EITHER = 3, /* one of the two */
    BOX_HIT_BOTH = 4
};
u8 box_hit_kind(struct Owner *owner, struct Enemy *ent, u32 boxFmt, u32 boxOffset, u32 kind);
// u8 stack argument the original passes unpromoted (strb/ldrb on the stack slot)
struct ByteArg
{
    u8 val;
} __attribute__((packed));

void start_move_to_3d(struct Enemy *ent, s32 x, s32 y, s32 z, u32 arg4, struct ByteArg arg5);
void start_move_to(struct Enemy *ent, s32 x, s32 y, u32 z, struct ByteArg arg4);
void obj_set_or_add_pos(struct Enemy *ent, s32 x, s32 y, s32 z, u32 arg5, u32 arg6);
// A byte the caller builds straight in its stack slot (slot address first, then the value):
// the zero-length array makes this one-byte union BLKmode, so it never goes through a register.
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, SlotFlagArg flag);
u8 probe_body_hit(struct Owner *owner, struct Enemy *body, s32 x, s32 y, s32 z, u32 a, u32 b);
void enemy_clear_body_flags(struct Enemy *ent);
void enemy_body_step(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);

static inline s32 abs_s32(s32 v)
{
    if (v < 0)
        v = -v;
    return v;
}

void enemy_wait_sense(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_pick_random_index(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_chase_companion(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_face_idle(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_face_companion(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_start_chase(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_start_wait(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_wait_count(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
u8 companion_in_sight(struct Owner *owner, struct Enemy *ent);
void enemy_start_move_3d(struct Enemy *ent, s32 x, s32 y, s32 z, u32 arg4, struct ByteArg arg5, struct StateOut *state_out, void *handler_next);
void enemy_approach_z(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void body_contact_enemy_reset_idle(struct Owner *owner, struct Enemy *ent);
void enemy_after_contact(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_run_body_handler(struct Owner *owner, struct Enemy *ent);
void enemy_setup_idle(struct Owner *owner, struct Enemy *ent);
void enemy_setup_wait_b(struct Owner *owner, struct Enemy *ent);
void enemy_stop_tracking_b(struct Owner *owner, struct Enemy *ent);
void body_contact_enemy_move_3d_step(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_seek_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_guard_aim(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_begin_wait(struct Owner *owner, struct Enemy *ent);
void enemy_move_to_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_wait_scan(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_start_run(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_run_step(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_chase_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_run_wait(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_face_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);
void enemy_align_body_to_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out);

/* Enemy state while it moves: once the move is done it waits one of its 4 wait times (unk128,
   picked at random; tick_store counts unk1D2 down), then goes on with enemy_push_by_mode. Every
   rec[0x1C] frames (counted in unk1D4) it checks the 0x11/0x1E box for either target: with one in
   it and in sight (companion_in_sight) it goes to enemy_pick_random_index to start the chase. */
void enemy_wait_sense(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *rec = ent->unk1B0;
    s32 unused[4];

    if (step_pos_xy_b(ent) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ent->unk1D2 = ((u16 *)(ai + 0xD0))[pick]; // ent->unk128[pick]
        state_out->state = tick_store;
        state_out->unkC = enemy_push_by_mode;
    }
    if (ent->unk1D4 == 0)
    {
        if (box_hit_kind(owner, ent, 0x11, 0x1E, BOX_HIT_EITHER) != 0)
        {
            if (companion_in_sight(owner, ent) == 0)
            {
                return;
            }
            state_out->state = enemy_pick_random_index;
        }
        ent->unk1D4 = *(u16 *)(rec + 0x1C); // sense interval
    }
    else
    {
        ent->unk1D4--;
    }
}

/* Picks one of the record's four variants at random (unk1D0), takes that variant's step count
 * from the record's per-variant bytes, puts the enemy in mode 4 on animation 4 and hands it to
 * enemy_chase_companion. */
void enemy_pick_random_index(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 *record = ent->unk1B0;

    ent->unk1D0 = rand_below(4, mt19937_next());
    ent->unk1D2 = record[ent->unk1D0 + 0x24];
    ((struct Mode3 *)&ent->unk214)->mode = 4;
    ent->sprite->unk21 = 4;
    obj_refresh_sub_attr(ent);
    ent->sprite->unk20 = 0x10;
    state_out->state = enemy_chase_companion;
}

/* While the enemy is in sight of its companion and its chase timer (unk1D2) runs, it steps toward the
   active party member, turns its facing and walk animation to the way it moves, and refreshes its
   sub-attributes if the animation changed. Out of sight it pushes by mode; with the timer done it idles. */
void enemy_chase_companion(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 memberIdx;
    struct Partner *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 toX;
    s32 toY;
    s32 facing;
    s32 quadrant;
    u8 prevAnim;

    if (companion_in_sight(owner, ent) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if (ent->unk1D2 != 0)
    {
        ent->unk1D2--;
        if (find_active_entry(owner, &memberIdx) == 0)
        {
            state_out->state = enemy_push_by_mode;
            return;
        }
        partner = *(struct Partner **)((u8 *)owner + memberIdx * 4 + 0x28); /* owner->party[memberIdx] */
        dx = partner->posX - ent->unkC;
        dy = partner->posY - ent->unk10;
        dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, 0x10);
        dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, 0x10);
        dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x10);
        ent->unk242 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 4, dist) / 2;
        ent->unk244 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 4, dist) / 2;
        ent->unkC += ent->unk242;
        ent->unk10 += ent->unk244;
        {
            s32 fx = partner->posX - ent->unkC;
            s32 fy = partner->posY - ent->unk10;

            if (fx | fy)
            {
                /* Round the angle to the nearest of 8 directions. */
                facing = ((s32)((u16)angle_of_vector16(fx, fy) + 0x1000) >> 13) & 7;
            }
            else
            {
                facing = -1;
            }
        }
        ((struct Mode3 *)&ent->unk24)->mode = facing;
        toX = partner->posX - ent->unkC;
        toY = partner->posY - ent->unk10;
        ent->unk2 = (toX | toY) ? ((u32)(u16)angle_of_vector16(toX, toY) + 0x10) >> 8 : 0xff;
        prevAnim = ent->sprite->unk21;
        ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 0;
        quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2);
        switch (quadrant)
        {
        case 0:
            ent->sprite->unk21 = 4;
            break;
        case 3:
            ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 1;
            /* fall through: the side animation, flipped */
        case 1:
            ent->sprite->unk21 = 7;
            break;
        case 2:
            ent->sprite->unk21 = 0xA;
            break;
        }
        if (prevAnim != ent->sprite->unk21)
        {
            obj_refresh_sub_attr(ent);
        }
    }
    else
    {
        state_out->state = enemy_face_idle;
    }
}

/* Enemy state: sets body mode 4, plays the idle animation for the way the enemy faces (4 down,
   7 side, 0xA up; the other side is the side one flipped) in play mode 1, then goes on with
   enemy_face_companion. */
void enemy_face_idle(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    s32 quadrant;

    ((struct Mode3 *)&ent->unk214)->mode = 4;
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->unk21 = 4;
        break;
    case 3:
        ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 1;
        // fall through: the side animation, flipped
    case 1:
        ent->sprite->unk21 = 7;
        break;
    case 2:
        ent->sprite->unk21 = 0xA;
        break;
    }
    ((struct Field12 *)&ent->sprite->unk12)->mid = 1;
    obj_refresh_sub_attr(ent);
    state_out->state = enemy_face_companion;
}

/* Enemy state: turns to face the active party member. Goes back to enemy_push_by_mode when that
   member is out of sight or gone; otherwise waits for the current animation to end. When the
   enemy is already in a facing animation (5, 8 or 0xB) it starts the chase, else it sets its
   facing to the direction of the member (8 directions) and plays the matching facing animation
   (down, side, up; the other side is the side one flipped). */
void enemy_face_companion(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 memberIndex;
    struct Partner *member;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 quadrant;

    if (companion_in_sight(owner, ent) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if (find_active_entry(owner, &memberIndex) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if ((ent->sprite->unk12 & 8) == 0)
    {
        return;
    }
    if (ent->sprite->unk21 == 5 || ent->sprite->unk21 == 8 || ent->sprite->unk21 == 0xB)
    {
        state_out->state = enemy_start_chase;
        ((struct Mode3 *)&ent->unk214)->mode = 0;
        return;
    }
    member = *(struct Partner **)((u8 *)owner + memberIndex * 4 + 0x28); // owner->party[memberIndex]
    dx = member->posX - ent->unkC;
    dy = member->posY - ent->unk10;
    if (dx | dy)
    {
        // Round the angle to the nearest of 8 directions.
        facing = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    ((struct Mode3 *)&ent->unk24)->mode = facing;
    ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 0;
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->unk21 = 5;
        break;
    case 3:
        ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 1;
        // fall through: the side animation, flipped
    case 1:
        ent->sprite->unk21 = 8;
        break;
    case 2:
        ent->sprite->unk21 = 0xB;
        break;
    }
    obj_refresh_sub_attr(ent);
    ((struct Field12 *)&ent->sprite->unk12)->mid = 1;
}

/* Enemy state after enemy_face_companion: leaps at the targeted party member (the active one,
   else the one bit 1 of the owner's unk208 picks), aiming where it will be in 6 frames, and up to
   the record's height for the leap index unk1D0 (the byte at 0x28 + index) above its own z, at
   the record's speed for that index (the u16 at 0x2C + index * 2). It faces the way it moves,
   remembers where it started (ai unk184/unk188) and goes on with enemy_approach_z. */
void enemy_start_chase(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)&ent->filler58; /* ai->unk178 is ent->unk1D0 */
    u8 *rec = ent->unk1B0;
    u8 activeIndex;
    u32 memberIndex;
    struct Partner *member;
    struct ByteArg zero = { 0 };
    u16 speed;
    u8 height;
    s32 targetZ;
    s32 offVX;
    s32 offVY;
    s32 targetX;
    s32 targetY;

    memberIndex = find_active_entry(owner, &activeIndex) ? activeIndex : ((u32)owner->unk208 << 30) >> 31;
    member = *(struct Partner **)((u8 *)owner + memberIndex * 4 + 0x28); /* owner->party[memberIndex] */
    speed = ((u16 *)(rec + 0x2C))[ai->unk178];
    /* the member's position 6 frames ahead (its speed is at 0x242/0x244) */
    offVX = 0x242;
    targetX = member->posX + *(s16 *)((u8 *)member + offVX) * 6;
    offVY = 0x244;
    targetY = member->posY + *(s16 *)((u8 *)member + offVY) * 6;
    start_move_to(ent, targetX, targetY, speed, zero);
    height = rec[ai->unk178 + 0x28];
    targetZ = ent->unk14 + ent->unk18 + (height << 8);
    start_z_move(ent, targetZ, speed, 0, 0);
    ((struct Mode3 *)&ent->unk214)->mode = 0;
    /* heading 0-255, rounded; 0xFF when it doesn't move */
    if ((ent->unk242 | ent->unk244) != 0)
    {
        ent->unk2 = ((u32)(u16)angle_of_vector16(ent->unk242, ent->unk244) + 0x10) >> 8;
    }
    else
    {
        ent->unk2 = 0xff;
    }
    ai->unk184 = ent->unkC;
    ai->unk188 = ent->unk10;
    ((struct Flags8 *)&ent->unk20F)->bit2 = 1;
    state_out->state = enemy_approach_z;
}

/* Enemy state: plays the standing animation for the way the enemy faces (its 8-way facing in the low
   3 bits of unk24, halved to 4 quadrants: 0 -> anim 3, 1 -> 6, 2 -> 9, 3 -> 6 mirrored), sets the
   wait timer (unk1D2) to 20 frames and goes on with enemy_wait_count. */
void enemy_start_wait(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai;
    s32 quadrant;

    ai = (struct Ai *)&ent->filler58;
    ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 0; /* not mirrored */
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->unk21 = 3;
        break;
    case 3:
        ((struct Flags8 *)&ent->sprite->unk11)->bit6 = 1;
        // fall through: the side animation, mirrored
    case 1:
        ent->sprite->unk21 = 6;
        break;
    case 2:
        ent->sprite->unk21 = 9;
        break;
    }
    obj_load_record(ent->sprite, ent->sprite->unk21, -1, 0, 0);
    sprite_step_e6a0(ent->sprite);
    ai->unk17A = 20; /* wait timer */
    state_out->state = enemy_wait_count;
}


/* Enemy state after enemy_start_wait: counts the wait timer unk1D2 down. When it runs out the
   enemy turns to its facing's cell, reloads the timer from its record (the byte at 0x40 + index
   unk1D0) and checks the 0x22 box in front of it: with something in it, it goes to tick_store;
   otherwise it moves back to (unk1DC, unk1E0) at the record's speed for that index (the u16 at
   0x38 + index * 2), with sprite byte 0x20 from the byte at 0x34 + index. */
void enemy_wait_count(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 *rec = ent->unk1B0;
    s16 box[8];
    u16 speed;
    struct ByteArg zero;

    ent->unk1D2--;
    if (ent->unk1D2 == 0)
    {
        ((struct Mode3 *)&ent->unk214)->mode = 4;
        obj_set_cell_coord(ent, MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2), 0);
        obj_box_to_stack(box, ent, 0x22, 0);
        ent->unk1D2 = rec[ent->unk1D0 + 0x40];
        if (point_in_box(box, ent, 0x7FFF, 0))
        {
            state_out->state = tick_store;
            state_out->unkC = enemy_push_by_mode;
        }
        else
        {
            speed = *(u16 *)(rec + ent->unk1D0 * 2 + 0x38);
            ent->sprite->unk20 = rec[ent->unk1D0 + 0x34];
            ((struct Mode3 *)&ent->unk214)->mode = 3;
            zero.val = 0;
            enemy_start_move_3d(ent, ent->unk1DC, ent->unk1E0, ent->unk14, speed, zero, state_out, tick_store);
            state_out->unkC = enemy_push_by_mode;
        }
    }
}

/* Whether enemy ent sees the active companion. An enemy with no sensor (sensor->unk8 == 0) always
 * sees it. Otherwise the sensor's unk9 bits say which side the companion must be on: bit 0 below
 * the enemy, bit 1 to its left, bit 2 above it, and bit 3 means it counts from any side. */
u8 companion_in_sight(struct Owner *owner, struct Enemy *ent)
{
    u8 activeIdx;
    struct Sensor *sensor = ent->unk1B4;
    struct Partner *companion;
    u8 sides;

    if (sensor->unk8 == 0)
    {
        return 1;
    }
    {
        u32 slot = find_active_entry(owner, &activeIdx) ? activeIdx : ((u32)owner->unk208 << 30) >> 31;
        companion = *(struct Partner **)((u8 *)owner + slot * 4 + 0x28);
    }
    sides = sensor->unk9;
    if (((sides ^ 1) & 1) != 0 && companion->posY - ent->unk10 <= 0)
    {
        return 0;
    }
    if ((sides & 2) == 0 && companion->posX - ent->unkC >= 0)
    {
        return 0;
    }
    if ((sides & 4) == 0 && companion->posY - ent->unk10 >= 0)
    {
        return 0;
    }
    if (sides & 8)
    {
        return 1;
    }
    if (companion->posX - ent->unkC > 0)
    {
        return 1;
    }
    return 0;
}

/* Starts a 3D move of the enemy to (x, y, z) and sets its facing from the move's speed vector
 * (unk242, unk244), or 0xFF when it has no speed. The move ends in body_contact_enemy_move_3d_step,
 * and handler_next is kept in the AI for when it does. */
void enemy_start_move_3d(struct Enemy *enemy, s32 x, s32 y, s32 z, u32 arg4, struct ByteArg arg5, struct StateOut *state_out, void *handler_next)
{
    struct Ai *ai;

    ai = (struct Ai *)&enemy->filler58;
    start_move_to_3d(enemy, x, y, z, arg4, arg5);
    if ((enemy->unk242 | enemy->unk244) != 0)
    {
        enemy->unk2 = ((u32)(u16)angle_of_vector16(enemy->unk242, enemy->unk244) + 0x10) >> 8;
    }
    else
    {
        enemy->unk2 = 0xff;
    }
    state_out->state = body_contact_enemy_move_3d_step;
    ai->handler_next = handler_next;
}

/* Moves the enemy one frame: adds its two per-frame steps (unk242 to unkC, unk244 to unk10), then
 * z_approach checks whether the approach has arrived. When it has, the enemy's flag bit 2 is
 * cleared and it goes to enemy_start_wait. */
void enemy_approach_z(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    s32 unused[4];

    ent->unkC += ent->unk242;
    ent->unk10 += ent->unk244;
    if (z_approach(ent) == 0)
    {
        ((struct Flags8 *)&ent->unk20F)->bit2 = 0;
        state_out->state = enemy_start_wait;
    }
}

/* Sends a body-contact enemy back to idle: sets flag bit 4 of unk33E, resets its record fields
 * and frame counter (unk1D4), and makes run_state_handler its state, with enemy_push_by_mode in
 * the first sub-state slot. */
void body_contact_enemy_reset_idle(struct Owner *owner, struct Enemy *ent)
{
    ((struct Flags8 *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk1D4 = 0;
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_push_by_mode;
}

/* After a contact: if the body's unk20C bit 0 is clear, reports state 0 and stops. Otherwise it clears the mode
   in unk214 when the body's sprite has unk12 bit 4 set. If unk216 bit 5 or unk25 bits 3-6 are set, it marks the
   enemy's unk20D bit 2, unlinks and deactivates the body and reports state 0; if not, it drifts the body one step. */
void enemy_after_contact(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Enemy *body = ent->body;

    if ((body->unk20C & 1) == 0)
    {
        state_out->state = 0;
        return;
    }
    if (body->sprite->unk12 & 0x10)
    {
        ((struct Mode3 *)&body->unk214)->mode = 0;
    }
    if ((((u32)body->unk216 << 26) >> 31 | ((u32)body->unk25 << 25) >> 28) != 0)
    {
        ((struct Flags8 *)&ent->unk20D)->bit2 = 1;
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        state_out->state = 0;
        return;
    }
    obj_drift_with_cap_step(body);
}

/* Runs the enemy body's current handler (slot 0 of its handler pair; the handler gets the pair
 * so it can queue the next one). When the sprite's animation has finished (unk12 bit 3), the
 * enemy goes to mode 3 and enemy_setup_wait_b. */
void enemy_run_body_handler(struct Owner *owner, struct Enemy *ent)
{
    void **handlers = ent->body->unk1A0;
    void (*handler)(struct Owner *, struct Enemy *, void **) = (void (*)(struct Owner *, struct Enemy *, void **))handlers[0];

    if (handler != NULL)
    {
        handler(owner, ent, handlers);
    }
    if (ent->sprite->unk12 & 8)
    {
        ((struct Mode3 *)&ent->unk214)->mode = 3;
        ent->unk198 = enemy_setup_wait_b;
    }
}

/* Enter the idle state: load the record's fields (mask 0xF), set enemy_idle_runner as the
   per-frame state, point both sub-state slots at obj_random_target_b, set mode 1, and run
   the new state once right away. */
void enemy_setup_idle(struct Owner *owner, struct Enemy *ent)
{
    void (*state)(struct Owner *, struct Enemy *);

    load_record_fields(ent, 0xF);
    ent->unk198 = enemy_idle_runner;
    ent->unk1A0[0] = obj_random_target_b;
    ent->unk1A0[1] = obj_random_target_b;
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    state = ent->unk198;
    state(owner, ent);
}

/* Starts the enemy's second wait state: loads its record (scaled), sets its hit box and wait timer,
 * points its state slots at enemy_wait_b_runner / setup_random_offset_state, and runs the wait once. */
void enemy_setup_wait_b(struct Owner *owner, struct Enemy *ent)
{
    void (*wait)(struct Owner *, struct Enemy *);

    load_record_fields_scaled(ent, 0);
    load_hit_box_words(ent, 0);
    set_timer_from_table(ent, 0xB);
    ent->unk198 = enemy_wait_b_runner;
    ent->unk1A0[0] = setup_random_offset_state;
    ent->unk1A0[1] = setup_random_offset_state;
    wait = enemy_wait_b_runner;
    wait(owner, ent);
}

/* Stops an enemy that was tracking its target (variant b): sets the rest flags (unk33E bit 4, unk33D
   bit 3), clears bit 2 of the body's 0x20D flags and its first AI state, sets bit 6 of unk2B6, then
   enters the wait state with enemy_setup_wait_b. */
void enemy_stop_tracking_b(struct Owner *owner, struct Enemy *ent)
{
    ((struct Flags8 *)&ent->unk33E)->bit4 = 1;
    ((struct Flags8 *)&ent->body->unk20D)->bit2 = 0;
    ((struct Flags8 *)&ent->unk2B6)->bit6 = 1;
    ent->body->unk1A0[0] = 0;
    ((struct Flags8 *)&ent->unk33D)->bit3 = 1;
    enemy_setup_wait_b(owner, ent);
}

/* State handler for a 3D move started by enemy_start_move_3d: steps the enemy's position each frame, and when the move ends (step_pos_xyz returns 0) the state becomes the handler kept in unk1A0[1]. */
void body_contact_enemy_move_3d_step(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    if (step_pos_xyz(ent) == 0)
    {
        state_out->state = ent->unk1A0[1];
    }
}

/* Enemy AI state: if the enemy is close to its partner (the active entry, or the companion when there is
   none), it starts to guard. Otherwise, when it has stopped moving, it picks a random wait from its
   wander table and goes to the edge. */
void enemy_seek_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *wanderDist = (u8 *)ent + 0x100;
    struct
    {
        s16 box[8];
        u8 idx;
    } scan;
    struct Partner *partner;

    if (*(u16 *)((u8 *)ent->unk1B4 + 8) != 0)
    {
        register struct Owner *self asm("r0");
        register u8 *arg asm("r1");
        u32 slot;

        self = owner;
        arg = (u8 *)&scan;
        arg += 16;
        if (find_active_entry(self, arg))
        {
            u8 *idxPtr = &scan.idx;
            slot = *idxPtr;
        }
        else
        {
            slot = ((u32)owner->unk208 << 30) >> 31;
        }
        partner = *(struct Partner **)((u8 *)owner + slot * 4 + 0x28);
        obj_box_to_stack(scan.box, ent, 0x22, 0xA);
        if (point_in_box(scan.box, partner, 0x7FFF, 0))
        {
            state_out->state = enemy_start_guard;
            return;
        }
    }
    else if (box_hit_kind(owner, ent, 0x11, 0x18, 3))
    {
        state_out->state = enemy_start_guard;
        return;
    }
    if (step_pos_xy_c(ent) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ai->unk17A = *(u16 *)(wanderDist + 0x28 + pick * 2);
        state_out->state = tick_store;
        state_out->unkC = enemy_wander_to_edge;
    }
}

/* AI state: hop in place facing the hero. Each time a hop has landed (bit 4 of unk1D6, set
 * here once z_approach ends) and hops are left (unk1D4, also seen as ai->unk17C), turn towards
 * the active hero (or the one owner->unk208 picks) and start another hop to a random height at
 * a random speed from the record. With no hops left, go on with enemy_move_to_partner. */
void enemy_guard_aim(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *rec = ent->unk1B0;
    u8 facing;
    u32 (*div)(u32, u32);
    u8 *facingOut;
    struct Partner *hero;
    s32 dx;
    s32 dy;
    s32 dir8;

    if ((ent->unk1D6 & 0x10) != 0)
    {
        if (ent->unk1D4 != 0)
        {
            u32 heroIndex = find_active_entry(owner, &facing) ? facing : ((u32)owner->unk208 << 30) >> 31;
            hero = *(struct Partner **)((u8 *)owner + heroIndex * 4 + 0x28);
            facingOut = &facing;
            div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
            /* unkC, unk10: ent's x and y */
            dx = hero->posX - ent->unkC;
            dy = hero->posY - ent->unk10;
            if (dx | dy)
            {
                /* one of 8 directions, each centred on its angle */
                dir8 = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
            }
            else
            {
                dir8 = -1;
            }
            *facingOut = div(dir8, 2);
            if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2) != facing)
            {
                obj_set_cell_coord(ent, facing, 0);
            }
            {
                u8 height = rec[rand_below(4, mt19937_next()) + 0x22];
                u16 speed = ((u16 *)rec)[rand_below(4, mt19937_next()) + 0x13];
                start_z_move(ent, height << 8, speed, 0, 0);
            }
            ai->unk17C--;
            ((struct Flags8 *)&ai->unk17E)->bit4 = 0;
        }
        else
        {
            ((struct Flags8 *)&ent->unk20F)->bit2 = 0;
            state_out->state = enemy_move_to_partner;
        }
    }
    else
    {
        if (z_approach(ent) == 0)
        {
            ((struct Flags8 *)&ent->unk1D6)->bit4 = 1;
        }
    }
}

/* Starts the enemy's waiting behaviour: remembers where it stands now as its home position,
 * picks a random variant 0-3 (its sprite takes the record's byte 6 + variant), clears the turn
 * timer and runs enemy_wait_scan through run_state_handler. */
void enemy_begin_wait(struct Owner *owner, struct Enemy *ent)
{
    ((struct Flags8 *)&ent->unk33E)->bit4 = 1;
    ent->unk1DC = ent->unkC;
    ent->unk1E0 = ent->unk10;
    ent->unk1E4 = ent->unk14;
    ent->unk1E8 = ent->unk18;
    ((struct Flags8 *)&ent->unk33D)->bit3 = 1;
    ent->unk1D0 = rand_below(4, mt19937_next());
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ent->sprite->unk20 = ent->unk1B0[ent->unk1D0 + 6];
    ent->unk1D2 = 0;
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_wait_scan;
}

/* AI state: stand and look around. Every 30 frames turn to a random one of the 8 directions (low
 * bits of unk24; the sprite shows dir / 2). When the hero is inside the sight box (box kind 0x11),
 * face the active hero (or the one owner->unk208 picks) and set the "spotted" bit 2 of unk1D6
 * (ai->unk17E is the same byte); the next frame sees it and starts the run, then the chase. */
void enemy_wait_scan(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 heroSlot;
    u8 facing;
    u32 randomFacing;
    u32 (*div)(u32, u32);
    struct Partner *hero;
    s32 dx;
    s32 dy;
    s32 dir8;
    u16 *turnTimer;

    if ((ent->unk1D6 & 4) != 0)
    {
        ((struct Flags8 *)&ent->unk1D6)->bit2 = 0;
        state_out->state = enemy_start_run;
        state_out->unk8 = enemy_chase_partner;
        return;
    }
    turnTimer = &ent->unk1D2;
    if (*turnTimer != 0)
    {
        *turnTimer = *turnTimer - 1;
    }
    else
    {
        ((struct Mode3Byte *)&ent->unk24)->mode = rand_below(8, mt19937_next());
        randomFacing = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct Mode3Byte *)&ent->unk24)->mode, 2);
        obj_set_cell_coord(ent, randomFacing, 0);
        *turnTimer = 30;
    }
    if (box_hit_kind(owner, ent, 0x11, 0, 3) != 0)
    {
        u32 heroIndex = find_active_entry(owner, &heroSlot) ? heroSlot : ((u32)owner->unk208 << 30) >> 31;
        hero = *(struct Partner **)((u8 *)owner + heroIndex * 4 + 0x28);
        div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
        /* unkC, unk10: ent's x and y */
        dx = hero->posX - ent->unkC;
        dy = hero->posY - ent->unk10;
        if (dx | dy)
        {
            /* one of 8 directions, each centred on its angle */
            dir8 = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
        }
        else
        {
            dir8 = -1;
        }
        facing = div(dir8, 2);
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2) != facing)
        {
            obj_set_cell_coord(ent, facing, 0);
        }
        ((struct Flags8 *)&ai->unk17E)->bit2 = 1;
    }
}

/* Starts a run for an enemy: picks one of the four random variants, takes its speed byte from the enemy's
 * record, clears the enemy's flag bits 5-7 and bit 4 of unk210 and bit 2 of unk20D, and hands the state
 * over to enemy_run_step. */
void enemy_start_run(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 *record = ent->unk1B0;
    s32 flags;
    u8 low;

    ent->unk2DC = 0x200;
    ent->unk1D0 = rand_below(4, mt19937_next());
    ent->unk2DE = record[ent->unk1D0 + 0xE];
    low = ent->unk20C;
    flags = -0x21;
    flags &= low;
    flags &= 0x7F;
    flags &= -0x41;
    ent->unk20C = flags;
    ((struct Flags8 *)&ent->unk210)->bit4 = 0;
    ((struct Flags8 *)&ent->unk20D)->bit2 = 0;
    state_out->state = enemy_run_step;
}

/*
 * State set by enemy_start_run: shakes the enemy on the spot like enemy_run_wait. Every second
 * frame it steps unk2DC (x speed) right while bit 2 of unk1D6 is set (sprite link 0) or left
 * otherwise (link 1), and flips that bit after every two steps. When the unk2DE frames picked by
 * enemy_start_run are over, it faces right again (link 0) and goes back to state_out->unk8.
 */
void enemy_run_step(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    s32 step;
    s32 frames;
    s32 left;

    frames = ent->unk1D4 + 1;
    ent->unk1D4 = frames;
    if ((u16)frames > 1)
    {
        ent->unk1D2++;
        if (ent->unk1D6 & 4)
        {
            obj_set_sprite_link(ent, 0);
            ent->unk242 = ent->unk2DC;
            step = ent->unk242;
        }
        else
        {
            obj_set_sprite_link(ent, 1);
            ent->unk242 = -ent->unk2DC;
            step = ent->unk242;
        }
        ent->unkC += step;
        /* after two steps one way, turn round */
        if (ai->unk17A > 1)
        {
            u8 *dirFlags = &ai->unk17E;
            u8 oldFlags = *dirFlags;
            s32 newFlags;

            if (oldFlags & 4)
            {
                newFlags = oldFlags & ~4;
            }
            else
            {
                newFlags = oldFlags | 4;
            }
            *dirFlags = newFlags;
            ai->unk17A = 0;
        }
        ai->unk17C = 0;
    }
    left = ent->unk2DE - 1;
    ent->unk2DE = left;
    if ((u16)left == 0)
    {
        obj_set_sprite_link(ent, 0);
        state_out->state = state_out->unk8;
    }
}

/* Chase the owner's active party member: try up to four spots beside it (the spot set depends on the partner's facing quadrant) and take the first one that is open and not blocked by a body. If none is, go back to the spawn point. */
void enemy_chase_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    u8 *record = ent->unk1B0;
    u8 active_slot;
    s32 surf;
    s32 lo;
    s32 hi;
    u32 party_idx;
    struct Enemy *partner;
    struct Enemy *anchor = 0;
    s32 attempt;
    u8 blocked;

    ((struct Flags8 *)&ent->unk20E)->bit2 = 1;
    ((struct Mode3 *)&ent->unk214)->mode = 0;
    obj_set_sprite_link(ent, 1);
    ent->unk2DE = record[ent->unk1D0 + 0xA];
    ent->unk2DC = 0x200;
    party_idx = find_active_entry(owner, &active_slot) ? active_slot : ((u32)owner->unk208 << 30) >> 31;
    partner = *(struct Enemy **)((u8 *)owner + party_idx * 4 + 0x28); /* owner->party[party_idx] */
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 quadrant = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)partner->unk24 << 29) >> 29, 2);

        anchor = partner;
        switch (quadrant)
        {
        case 0:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(ent, anchor->unkC, anchor->unk10 - 0x6000, anchor->unk14, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(ent, anchor->unkC + 0x2000, anchor->unk10 - 0x2000, anchor->unk14, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(ent, anchor->unkC, anchor->unk10 + 0x3000, anchor->unk14, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(ent, anchor->unkC - 0x2000, anchor->unk10 - 0x2000, anchor->unk14, 0, 0);
                break;
            }
            break;
        case 1:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(ent, anchor->unkC + 0x2000, anchor->unk10 - 0x2000, anchor->unk14, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(ent, anchor->unkC + 0x6000, anchor->unk10, anchor->unk14, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(ent, anchor->unkC + 0x2000, anchor->unk10 + 0x2000, anchor->unk14, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(ent, anchor->unkC - 0x3000, anchor->unk10, anchor->unk14, 0, 0);
                break;
            }
            break;
        case 2:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(ent, anchor->unkC, anchor->unk10 - 0x3000, anchor->unk14, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(ent, anchor->unkC + 0x2000, anchor->unk10 + 0x2000, anchor->unk14, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(ent, anchor->unkC, anchor->unk10 + 0x6000, anchor->unk14, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(ent, anchor->unkC - 0x2000, anchor->unk10 + 0x2000, anchor->unk14, 0, 0);
                break;
            }
            break;
        case 3:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(ent, anchor->unkC - 0x2000, anchor->unk10 - 0x2000, anchor->unk14, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(ent, anchor->unkC + 0x3000, anchor->unk10, anchor->unk14, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(ent, anchor->unkC - 0x2000, anchor->unk10 + 0x2000, anchor->unk14, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(ent, anchor->unkC - 0x6000, anchor->unk10, anchor->unk14, 0, 0);
                break;
            }
            break;
        }
        blocked = *tile_query(ent->layer290, ent->unkC, ent->unk10, &surf, &lo, &hi, (u8)0, (u8)1) & 0x80;
        if (blocked == 0 && probe_body_hit(owner, ent, ent->unkC, ent->unk10, ent->unk14 + ent->unk18, 1, blocked) == 0)
        {
            state_out->state = enemy_run_wait;
            return;
        }
    }
    obj_set_or_add_pos(ent, ent->unk34, ent->unk38, ent->unk3C, 0, 0);
    state_out->state = enemy_run_wait;
}

/*
 * Shakes the enemy on the spot: every second frame it steps unk2DC (x speed) right while bit 2 of
 * unk1D6 is set (sprite link 0) or left otherwise (link 1), and flips that bit after every two steps.
 * When the unk2DE frames are over it faces left (link 1), sets again the flag bits enemy_start_run
 * cleared and goes on to enemy_face_partner.
 */
void enemy_run_wait(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    s32 step;
    s32 frames;
    s32 left;

    frames = ent->unk1D4 + 1;
    ent->unk1D4 = frames;
    if ((u16)frames > 1)
    {
        ent->unk1D2++;
        if (ent->unk1D6 & 4)
        {
            obj_set_sprite_link(ent, 0);
            ent->unk242 = ent->unk2DC;
            step = ent->unk242;
        }
        else
        {
            obj_set_sprite_link(ent, 1);
            ent->unk242 = -ent->unk2DC;
            step = ent->unk242;
        }
        ent->unkC += step;
        /* after two steps one way, turn round */
        if (ai->unk17A > 1)
        {
            u8 *dirFlags = &ai->unk17E;
            u8 oldFlags = *dirFlags;
            s32 newFlags;

            if (oldFlags & 4)
            {
                newFlags = oldFlags & ~4;
            }
            else
            {
                newFlags = oldFlags | 4;
            }
            *dirFlags = newFlags;
            ai->unk17A = 0;
        }
        ai->unk17C = 0;
    }
    left = ent->unk2DE - 1;
    ent->unk2DE = left;
    if ((u16)left == 0)
    {
        obj_set_sprite_link(ent, 1);
        ((struct Flags8 *)&ent->unk20C)->bit5 = 1;
        ((struct Flags8 *)&ent->unk20C)->bit7 = 1;
        ((struct Flags8 *)&ent->unk20C)->bit6 = 1;
        ((struct Flags8 *)&ent->unk210)->bit4 = 1;
        ((struct Flags8 *)&ent->unk20D)->bit2 = 1;
        state_out->state = enemy_face_partner;
    }
}

/*
 * After the shake (enemy_run_wait): turn to face the active hero (or the one owner->unk208 picks),
 * showing the facing's second cell set (facing + 4), take the sprite value and the wait time for the
 * current variant (ai->unk178) from the record, and wait that long before enemy_align_body_to_partner.
 */
void enemy_face_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *rec = ent->unk1B0;
    u8 heroSlot;
    u32 heroIndex;
    struct Partner *hero;
    s32 dx;
    s32 dy;
    s32 dir8;
    u32 (*div)(u32, u32);

    if (find_active_entry(owner, &heroSlot) != 0)
    {
        heroIndex = heroSlot;
    }
    else
    {
        heroIndex = ((u32)owner->unk208 << 30) >> 31;
    }
    hero = *(struct Partner **)((u8 *)owner + heroIndex * 4 + 0x28); /* owner->party[heroIndex] */
    ((struct Mode3 *)&ent->unk214)->mode = 1;
    ent->sprite->unk20 = rec[ai->unk178 + 0x12];
    div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    /* unkC, unk10: ent's x and y */
    dx = hero->posX - ent->unkC;
    dy = hero->posY - ent->unk10;
    if (dx | dy)
    {
        /* one of 8 directions, each centred on its angle */
        u16 angle = angle_of_vector16(dx, dy);
        dir8 = (((s32)(angle + 0x1000)) >> 13) & 7;
    }
    else
    {
        dir8 = -1;
    }
    {
        u32 facing = div(dir8, 2);
        obj_set_cell_coord(ent, facing + 4, 0);
    }
    /* frames to wait: tick_store counts ai->unk17A down, then switches to state_out->unkC */
    ai->unk17A = rec[ai->unk178 + 0x16];
    state_out->state = tick_store;
    state_out->unkC = enemy_align_body_to_partner;
}

NONMATCH("asm/code_08145D54/enemy_align_body_to_partner.s", void enemy_align_body_to_partner(struct Owner *owner, struct Enemy *ent, struct StateOut *state_out))
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    struct Enemy *body = ent->body;
    u8 *rec = ent->unk1B0;
    u8 found_idx;
    struct Partner *target;
    struct ByteArg zero = { 0 };
    s32 cell;
    u32 k;
    u16 spd;
    s32 ax;
    s32 ay;

    if (find_active_entry(owner, &found_idx) != 0)
    {
        k = found_idx;
    }
    else
    {
        k = ((u32)owner->unk208 << 30) >> 31;
    }
    target = *(struct Partner **)((u8 *)owner + k * 4 + 0x28); /* owner->party[k] */
    cell = (u8)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2);

    enemy_clear_body_flags(body);
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);

    switch (cell)
    {
    case 0:
        if (!(target->posY - ent->unk10 < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, ent->unkC, ent->unk10, ent->unk14 + ent->unk18 + 0x1400, 1, cell);
        break;
    case 1:
        if (!(target->posX - ent->unkC > 0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, ent->unkC + 0xA00, ent->unk10, ent->unk14 + ent->unk18 + 0x1400, cell, 0);
        break;
    case 2:
        if (!(target->posY - ent->unk10 > 0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, ent->unkC, ent->unk10, ent->unk14 + ent->unk18 + 0x1400, 1, 0);
        break;
    case 3:
        if (!(target->posX - ent->unkC < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, ent->unkC - 0xA00, ent->unk10, ent->unk14 + ent->unk18 + 0x1400, 1, 0);
        break;
    default:
        break;
    }

    obj_set_cell_coord(ent, cell + 8, 0);
    ((struct Mode3 *)&body->unk214)->mode = 1;
    spd = *(u16 *)(rec + ai->unk178 * 2 + 0x1A);
    start_move_to(body, target->posX, target->posY, spd, zero);

    if (cell == 0)
    {
        ax = body->unk242;
        if (ax < 0)
            ax = -ax;
        ay = body->unk244;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, 0, cell);
            ((struct Flags8 *)&body->sprite->unk11)->bit6 = (u32)body->unk242 >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, 0, cell);
            *(u16 *)((u8 *)body + 0x278) = 0x10;
            *(u16 *)((u8 *)body + 0x272) = 0x10;
            *(u16 *)((u8 *)body + 0x27A) = 6;
            *(u16 *)((u8 *)body + 0x274) = 6;
            *(u16 *)((u8 *)body + 0x27C) = 6;
            *(u16 *)((u8 *)body + 0x276) = 6;
        }
    }
    else if (cell == 1)
    {
        ax = body->unk242;
        if (ax < 0)
            ax = -ax;
        ay = body->unk244;
        if (ay < 0)
            ay = -ay;
        if (ax > ay)
        {
            obj_load_record(body->sprite, 0xA, -1, 0, 0);
            *(u16 *)((u8 *)body + 0x278) = 6;
            *(u16 *)((u8 *)body + 0x272) = 6;
            *(u16 *)((u8 *)body + 0x27A) = 6;
            *(u16 *)((u8 *)body + 0x274) = 6;
            *(u16 *)((u8 *)body + 0x27C) = 6;
            *(u16 *)((u8 *)body + 0x276) = 6;
        }
        else
        {
            obj_load_record(body->sprite, 0xB, -1, 0, 0);
            ((struct Flags8 *)&body->sprite->unk11)->bit6 = (u32)~body->unk244 >> 31;
        }
    }
    else if (cell == 2)
    {
        ax = body->unk242;
        if (ax < 0)
            ax = -ax;
        ay = body->unk244;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, 0, 0);
            ((struct Flags8 *)&body->sprite->unk11)->bit6 = (u32)~body->unk242 >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, 0, 0);
            *(u16 *)((u8 *)body + 0x278) = 0x10;
            *(u16 *)((u8 *)body + 0x272) = 0x10;
            *(u16 *)((u8 *)body + 0x27A) = 6;
            *(u16 *)((u8 *)body + 0x274) = 6;
            *(u16 *)((u8 *)body + 0x27C) = 6;
            *(u16 *)((u8 *)body + 0x276) = 6;
        }
    }
    else
    {
        ax = body->unk242;
        if (ax < 0)
            ax = -ax;
        ay = body->unk244;
        if (ay < 0)
            ay = -ay;
        if (ax <= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, 0, 0);
            ((struct Flags8 *)&body->sprite->unk11)->bit6 = (u32)body->unk244 >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 0xA, -1, 0, 0);
            *(u16 *)((u8 *)body + 0x278) = 6;
            *(u16 *)((u8 *)body + 0x272) = 6;
            *(u16 *)((u8 *)body + 0x27A) = 6;
            *(u16 *)((u8 *)body + 0x274) = 6;
            *(u16 *)((u8 *)body + 0x27C) = 6;
            *(u16 *)((u8 *)body + 0x276) = 6;
        }
    }

    sprite_step_e6a0(body->sprite);
    ai->unk17A = 0xF;
    ((struct Flags8 *)&ai->unk17E)->bit4 = 0;
    ((struct Flags8 *)&ent->unk20D)->bit2 = 0;
    state_out->state = enemy_body_step;
}
END_NONMATCH
