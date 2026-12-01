#include "global.h"
#include "ram_routines.h"

struct Record
{
    u8 filler0[0x1A];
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
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18;
    u8 filler1C[0x20C - 0x1C];
    u8 unk20C;
    u8 filler20D[0x278 - 0x20D];
    u16 width;  /* 8.8 fixed point */
    u8 filler27A[0x27C - 0x27A];
    u16 height; /* 8.8 fixed point */
};

struct OwnerFlags
{
    u8 unk0 : 2;
    u8 bit2 : 1;
    u8 unk3 : 5;
};

struct Owner
{
    u8 filler0[0x28];
    struct Partner *party[4];
    u8 filler38[0x10B - 0x38];
    u8 unk10B;
    u8 filler10C[0x208 - 0x10C];
    u8 flags208;
    u8 filler209[0x246 - 0x209];
    u8 unk246;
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

typedef void (*EnemyFn)();

/* An enemy's multi-part sprite layout, loaded by load_part_offsets from its record. */
struct PartOffsets
{
    u8 filler0[0x36];
    u16 ids[4];      /* sprite id of each part */
    s16 offsZ[4];    /* z offset of each part */
    s16 offsXY[8];   /* offsets of parts 0-3, then of parts 0-3 again in a second set */
};

struct HitBox
{
    s16 wanderDist[4];
    s16 unk108[4];
    u16 unk110[4];
    u16 unk118[4];
    u8 filler20[0x30 - 0x20];
    s16 wanderSteps[2];
    u16 linkIndex;
    u8 filler36[0x38 - 0x36];
    s16 hitBottom;
    s16 hitTop;
    s16 hitLeft;
    s16 hitRight;
    u8 unk140;
    u8 unk141;
};

/* Box edge from a record: in tiles (16 px, centred) when bit 0 of the record's flags is set. */
static inline s32 hit_box_edge(s32 v, s16 *entry)
{
    s32 tiles = *(u8 *)entry & 1;
    s32 edge;

    if (tiles)
        v <<= 4;
    edge = v;
    if (tiles)
        edge += 8;
    return edge;
}

struct Enemy
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 unk18; /* height above posZ (8.8 fixed point): hops, bobbing */
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 unk25;
    u8 filler26[0x34 - 0x26];
    s32 prevX;
    s32 prevY;
              u8 filler3C[0xF8 - 0x3C];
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
    u16 unk1D4;
    u8 unk1D6;
    u8 filler1D7[0x1D8 - 0x1D7];
    u16 unk1D8;
    u8 filler1DA[0x1DC - 0x1DA];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
    u8 filler1EC[0x20D - 0x1EC];
    u8 unk20D;
    u8 unk20E;
    u8 unk20F;
    u8 unk210;
              u8 filler211[0x213 - 0x211];
    u8 unk213;
    u8 unk214;
    u8 filler215[0x216 - 0x215];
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
    u8 filler260[0x278 - 0x260];
    u16 width;  /* 8.8 fixed point */
    u8 filler27A[0x27C - 0x27A];
    u16 height; /* 8.8 fixed point */
    u8 filler27E[0x294 - 0x27E];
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
          u8 filler2D4[0x2D8 - 0x2D4];
      u16 unk2D8;
      u16 unk2DA;
      u8 filler2DC[0x2DE - 0x2DC];
      u16 unk2DE;
      u8 filler2E0[0x2F4 - 0x2E0];
    u32 unk2F4; /* phase angle (0-0xFF) of the orbit / bobbing (gSineTable index) */
    s16 unk2F8; /* phase step: how far unk2F4 turns per frame */
    u8 filler2FA[0x33D - 0x2FA];
    u8 unk33D;
    u8 filler33E[0x344 - 0x33E];
    struct Enemy *body;
};

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 value);
void obj_set_state(void *obj, u32 state);
void obj_sync_sub_slot(void *obj, u32 value);
void obj_set_cell_coord(struct Enemy *ent, u32 cell, u32 arg);
void flags_obj_set_mode(struct Enemy *ent, u32 mode);
void obj_apply_state_a(void *obj);
u8 find_active_entry(struct Owner *owner, u8 *idx);
void run_state_handler(void);
void tick_store(void);
void obj_pick_next_state(void);
void obj_random_pose(void);
void obj_random_offset(struct Enemy *obj, u32 dir);
void obj_random_offset_step(struct Enemy *obj);
void obj_start_move_to_target(struct Enemy *obj, u32 mode, s32 x, s32 y);
void obj_start_move_quarter(struct Enemy *obj, u32 mode, s32 x, s32 y);
void obj_step_toward_target_08138FDC(struct Enemy *obj);
void obj_pick_move_vector(struct Enemy *obj, struct Partner *entry);
void obj_move_interp(struct Enemy *obj);
void obj_random_facing_target(struct Enemy *obj);
void obj_velocity_from_facing(struct Enemy *obj);
void obj_try_start_hop(struct Enemy *obj);

void obj_hop_landing_step(struct Enemy *obj);
void obj_orbit_circle_step(struct Enemy *obj);
u32 obj_pick_dir_toward_owner(struct Owner *owner, struct Enemy *obj);
void load_record_fields(struct Enemy *obj, s16 index);
void load_record_fields_scaled(struct Enemy *obj, s16 index);
void load_hit_box(struct Enemy *obj, s16 index);
void load_path_points(struct Enemy *obj, s16 index);
void load_part_offsets(struct Enemy *obj, s16 index);
u32 advance_move_step(void *ctx, struct Enemy *obj);
u32 position_blocked(struct Owner *owner, struct Enemy *obj, u32 x, u32 y, u32 z);
u32 div_scaled_fixed(u32 a, u32 x, u32 b, u32 k);
struct Partner *owner_entry(struct Owner *owner, u16 index);
void set_timer_from_table(struct Enemy *obj, s16 index);
void load_hit_box_bytes(struct Enemy *obj, s16 index);
void load_hit_box_words(struct Enemy *obj, s16 index);
void load_record_words_128(struct Enemy *obj, s16 index);
void obj_pick_random_entry(struct Enemy *obj);
void tick_fire_indirect(void);
void sub_08139F08(void);
void body_timer_tick(void *ctx, struct Enemy *ent, EnemyFn *out);
void tick_body_timer(void *ctx, struct Enemy *ent, EnemyFn *out);
void update_hop_phase(struct Enemy *obj);
void obj_jump_arc_step(struct Enemy *obj);
void stub_nop_0813A064(void);
void start_linked_state(struct Owner *owner, struct Enemy *obj);
void set_flags_1d6_copy(void *ctx, struct Enemy *obj, EnemyFn *out);
void advance_handler_slot(void *ctx, struct Enemy *obj, EnemyFn *out);
void link_to_owner_entry(struct Owner *owner, struct Enemy *obj, EnemyFn *out);
void move_step_handler(void *ctx, struct Enemy *obj, EnemyFn *out);
void obj_state_run_advance(void *ctx, struct Enemy *obj);
void enter_run_state(void *ctx, struct Enemy *obj);
void setup_random_offset_state(void *ctx, struct Enemy *obj, EnemyFn *out);
void enter_idle_hop_state(void *ctx, struct Enemy *obj);
void restart_run_state(void *ctx, struct Enemy *obj);
void set_flag_enter_idle_hop(void *ctx, struct Enemy *obj);
void setup_pick_next_state(void *ctx, struct Enemy *obj, EnemyFn *out);
void setup_owner_offset_state(void *ctx, struct Enemy *obj, EnemyFn *out);
void update_facing_from_motion(void *ctx, struct Enemy *obj);
void move_handler_random_wait(void *ctx, struct Enemy *obj, EnemyFn *out);
void start_random_move_wait(void *ctx, struct Enemy *obj, EnemyFn *out);
void obj_state_run_hop_landing(void *ctx, struct Enemy *obj);
void obj_callback_apply_and_run(void *ctx, struct Enemy *obj, EnemyFn *slot);
void setup_random_offset_settle(void *ctx, struct Enemy *obj, EnemyFn *out);
void move_handler_timed_callback(void *ctx, struct Enemy *obj, EnemyFn *out);
void setup_offset_target_state(void *ctx, struct Enemy *obj, EnemyFn *out);
void move_handler_timed_settle(void *ctx, struct Enemy *obj, EnemyFn *out);
void setup_random_offset_short(void *ctx, struct Enemy *obj, EnemyFn *out);
void obj_state_run_hop_phase(void *ctx, struct Enemy *obj);
void obj_link_sprites(void);
u16 angle_of_vector16(s32 x, s32 y);
void obj_set_stage(struct Enemy *ent, u32 stage);
void call_start_linked_state(void *ctx, struct Enemy *obj);
void enter_run_state_a311(void *ctx, struct Enemy *obj);
void enter_state_a6cd(void *ctx, struct Enemy *obj);
void enter_state_a3b5(void *ctx, struct Enemy *obj);
void enter_state_hop_landing(void *ctx, struct Enemy *obj);
void enter_run_state_a511(void *ctx, struct Enemy *obj);
void enter_run_state_76b5(void *ctx, struct Enemy *obj);
void enter_run_state_a5d5(void *ctx, struct Enemy *obj);
void enter_idle_hop_a689(void *ctx, struct Enemy *obj);
void reset_record_fields(struct Enemy *obj);
void obj_box_to_stack(s16 *out, struct Enemy *obj, u16 flags, u16 index);
void obj_box_mirror_to_stack(s16 *out, struct Enemy *obj, u16 flags, u16 index);
void load_box_oriented(s16 *out, struct Enemy *obj, u32 flags, u32 offset);
void load_hop_entry(struct Enemy *ent, s16 index);
void cpu_set(const void *src, void *dst, u32 ctl);

struct Nibble33D
{
    u8 filler0[0x33D];
    u8 lo4 : 4;
    u8 hi4 : 4;
};

static inline void decrement_body_timer(struct Enemy *body)
{
    body->unk1D2--;
}

static inline s32 clear_timer_flag(s32 flags)
{
    return flags & ~2;
}

struct PathFlags130
{
    u8 lo2 : 2;  /* the path record's byte 0 */
    u8 bit2 : 1; /* the path record's byte 1 */
    u8 bit3 : 1; /* cleared when a path is loaded */
};

/* The path an enemy walks, over its bytes from 0x130 (load_path_points). */
struct EnemyPath
{
    u8 filler0[0x130];
    u8 flags; /* struct PathFlags130 */
    u8 count; /* number of points */
    u16 x[16];
    u16 y[16];
    u8 filler172[0x192 - 0x172];
    u8 unk192; /* cleared when a path is loaded */
    u8 unk193; /* cleared when a path is loaded */
};

/* Advances a hop by one frame while jumpFrames is running: the height comes from the hop curve (div_scaled_fixed
   over the hop distance and speed) plus the hop's base height, less the current position height. On landing
   (height <= 0) the height is cleared, the hop ends and the motion bit (unk2B5 bit 3) is dropped. */
void obj_hop_landing_step(struct Enemy *obj)
{
    if (obj->jumpFrames != -1)
    {
        obj->jumpFrames++;
        obj->unk18 = div_scaled_fixed(obj->jumpFrames, obj->hopDist, obj->hopValue, obj->hopSpeed0) + obj->hopZ0 - obj->posZ;
        if (obj->unk18 <= 0)
        {
            obj->unk18 = 0;
            obj->jumpFrames = -1;
            ((struct Flags8 *)&obj->unk2B5)->bit3 = 0;
        }
    }
}

/* One frame of circling round (orbitCenX, orbitCenY) (whole pixels) on an ellipse with radii
   orbitRadX/Y (quarter pixels: radius * sine / 64 is 8.8 fixed point): sets the position, the height
   that puts it at orbitCenZ, turns the phase angle unk2F4 by unk2F8 and keeps the frame's motion in
   vx/vy. */
void obj_orbit_circle_step(struct Enemy *obj)
{
    s32 offset;
    s32 *radiusX = &obj->orbitRadX;

    offset = *radiusX * gCosineTable[obj->unk2F4 & 0xFF];
    if (offset < 0)
    {
        offset += 0x3F;
    }
    obj->posX = (offset >> 6) + (obj->orbitCenX << 8);

    offset = obj->orbitRadY * gSineTable[obj->unk2F4 & 0xFF];
    if (offset < 0)
    {
        offset += 0x3F;
    }
    obj->posY = (offset >> 6) + (obj->orbitCenY << 8);

    obj->unk18 = (obj->orbitCenZ << 8) - obj->posZ;
    obj->unk2F4 = (obj->unk2F4 + obj->unk2F8) & 0xFF;

    obj->vx = obj->posX - obj->prevX;
    obj->vy = obj->posY - obj->prevY;
}

/* Picks the direction (0-3, or 0xFF for none) an enemy steps in to head for its owner's entry.
 * unk140 is the chance of a sideways step (toward the entry's x, then 2 or 3) and unk141 the chance
 * of an up/down step (0 or 1); a step that would leave the hit box is refused. */
u32 obj_pick_dir_toward_owner(struct Owner *owner, struct Enemy *obj)
{
    struct HitBox *hitBox = (struct HitBox *)((u8 *)obj + 0x100);
    struct Partner *ownerEntry;
    s32 wholeX;
    s32 wholeY;
    u8 tiles;
    u16 margin;
    s32 roll;
    s32 pos;

    if (((s8)obj->unk140 | (s8)obj->unk141) == 0)
    {
        return 0xFF;
    }
    ownerEntry = owner_entry(owner, 0xFF);
    pos = obj->posX;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    wholeX = pos >> 8;
    pos = obj->posY;
    if (pos < 0)
    {
        pos += 0xFF;
    }
    wholeY = pos >> 8;
    tiles = *(u8 *)((u8 *)obj + 0x136) & 1;
    margin = *(s16 *)((u8 *)hitBox + 0x30) * tiles;
    if (ownerEntry == NULL)
    {
        return 0xFF;
    }
    roll = rand_below(0x64, mt19937_next());
    if ((s8)obj->unk140 > (s16)roll)
    {
        if (obj->posX >= ownerEntry->posX)
        {
            if (wholeX - (s16)margin <= hitBox->hitLeft)
            {
                return 0xFF;
            }
            return 2;
        }
        if (wholeX + (s16)margin >= hitBox->hitRight)
        {
            return 0xFF;
        }
        return 3;
    }
    roll = (s16)roll - (s8)obj->unk140;
    if ((s8)obj->unk141 <= (s16)roll)
    {
        return 0xFF;
    }
    if (obj->posY >= ownerEntry->posY)
    {
        if (wholeY - (s16)margin <= hitBox->hitBottom)
        {
            return 0xFF;
        }
        return 0;
    }
    if ((s16)margin + wholeY >= hitBox->hitTop)
    {
        return 0xFF;
    }
    return 1;
}

/*
 * Loads the fields of one enemy record into obj. The record starts with a 16-bit mask whose bits pick the
 * groups that follow, in order: bit 0 four words into unk128, bit 1 four into wanderDist, bit 2 four packed
 * bytes into unk108 (a byte with bit 6 set holds a 4-bit value, otherwise it is a signed value shifted up
 * by 4), bit 3 and bit 4 four words each into unk110 and unk118, bit 5 two steps into wanderSteps, bit 6
 * two bytes into unk140/unk141, and the top nibble of the mask goes to hi4.
 */
void load_record_fields(struct Enemy *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    u16 *src;
    u8 *cursor;
    s16 mask;
    s16 i;

    src = (u16 *)obj->rec + index;
    mask = *src++;
    if (mask & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            obj->unk128[i] = *src++;
        }
    }
    if (mask & 2)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->wanderDist[i] = *src++;
        }
    }
    if (mask & 4)
    {
        cursor = (u8 *)src;
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->unk108[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *(s8 *)cursor << 4;
        }
        src = (u16 *)cursor;
    }
    if (mask & 8)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->unk110[i] = *src++;
        }
    }
    if (mask & 0x10)
    {
        for (i = 0; i <= 3; i++)
        {
            hit->unk118[i] = *src++;
        }
    }
    cursor = (u8 *)src;
    if (mask & 0x20)
    {
        hit->wanderSteps[0] = *(s8 *)cursor << 4;
        cursor++;
        hit->wanderSteps[1] = *(s8 *)cursor << 4;
        cursor++;
    }
    if (mask & 0x40)
    {
        hit->unk140 = cursor[0];
        hit->unk141 = cursor[1];
    }
    if (mask & 0xF000)
    {
        ((struct Nibble33D *)obj)->hi4 = (u16)mask >> 12;
    }
}

/* Loads the scaled fields of record `index` into obj. The record's first word is a mask of the
 * groups that follow, in order: bit 0 four u16 wait times (unk128), bit 1 four u16 wander distances,
 * bit 2 four packed 4-bit values (unk108), bit 5 two wander steps, bit 6 two bytes (unk140, unk141),
 * and bits 12-15 the hi4 nibble of obj. */
void load_record_fields_scaled(struct Enemy *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    u8 *cursor;
    s16 flags;
    s16 i;

    cursor = (u8 *)((u16 *)obj->rec + index);
    flags = *(u16 *)cursor;
    cursor += 2;
    if (flags & 1)
    {
        for (i = 0; i <= 3; i++)
        {
            obj->unk128[i] = *(u16 *)cursor;
            cursor += 2;
        }
    }
    if (flags & 2)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->wanderDist[i] = (*cursor & 0x40) ? (*cursor & 0xF) << 4 : *(s8 *)cursor << 8;
        }
    }
    if (flags & 4)
    {
        for (i = 0; i <= 3; i++, cursor++)
        {
            hit->unk108[i] = (*cursor & 0x40) ? (*cursor & 0xF) : *(s8 *)cursor << 4;
        }
    }
    if (flags & 0x20)
    {
        hit->wanderSteps[0] = *(s8 *)cursor << 4;
        cursor++;
        hit->wanderSteps[1] = *(s8 *)cursor << 4;
        cursor++;
    }
    if (flags & 0x40)
    {
        hit->unk140 = cursor[0];
        hit->unk141 = cursor[1];
    }
    if (flags & 0xF000)
    {
        ((struct Nibble33D *)obj)->hi4 = (u16)flags >> 12;
    }
}

/* Loads obj's box from the s16 record at obj->box[index]: flags, then left, bottom, right, top.
 * Flag bit 0: the edges are in tiles (16 px, centred); bit 1: they are relative to obj's position. */
void load_hit_box(struct Enemy *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    s16 *box = obj->box + index;
    s16 *entry = box;
    register s16 *edge asm("r3") = box + 2;
    s32 v;

    box = 0;
    hit->hitLeft = hit_box_edge(entry[1], entry);
    {
        register s32 bottom asm("r0") = *edge++;
        hit->hitBottom = hit_box_edge(bottom, entry);
    }
    {
        register s32 right asm("r0") = *edge++;
        hit->hitRight = hit_box_edge(right, entry);
    }
    hit->hitTop = hit_box_edge(*edge, entry);

    v = hit->hitLeft;
    if (*(u8 *)entry & 2)
        v += obj->posX / 0x100;
    hit->hitLeft = v;
    v = hit->hitBottom;
    if (*(u8 *)entry & 2)
        v += obj->posY / 0x100;
    hit->hitBottom = v;
    v = hit->hitRight;
    if (*(u8 *)entry & 2)
        v += obj->posX / 0x100;
    hit->hitRight = v;
    v = hit->hitTop;
    if (*(u8 *)entry & 2)
        v += obj->posY / 0x100;
    hit->hitTop = v;
    box = 0;
}

/* Loads obj's path from the record at obj->box[index]: byte 0 the mode, byte 1 a flag, then a u16
 * point count and that many (x, y) u16 pairs. */
void load_path_points(struct Enemy *obj, s16 index)
{
    register u8 *rec asm("r2") = (u8 *)(obj->box + index);
    register u16 *src asm("r5") = (u16 *)(rec + 2);
    register s32 mode asm("r0") = rec[0];
    struct PathFlags130 *flags = (struct PathFlags130 *)&((struct EnemyPath *)obj)->flags;
    u16 *xs;
    register u16 *ys asm("r3");
    register u16 count asm("r2");
    register u8 *countp asm("r1");
    s32 zero;

    flags->lo2 = mode;
    flags->bit2 = rec[1];
    xs = ((struct EnemyPath *)obj)->x;
    ys = ((struct EnemyPath *)obj)->y;
    count = *src;
    countp = &((struct EnemyPath *)obj)->count;
    zero = 0;
    *countp = count;
    src++;
    ((struct EnemyPath *)obj)->unk193 = zero;
    ((struct EnemyPath *)obj)->unk192 = zero;
    flags->bit3 = 0;
    do {
        u32 shifted;
        register u32 step asm("r1");
        *xs = *src; src++; xs++;
        *ys = *src; src++; ys++;
        shifted = (u32)count << 16;
        step = 0xffff0000u;
        count = (shifted + step) >> 16;
    } while ((s16)count > 0);
}

/* Copies the part layout for record `index` of the enemy's rec table into the PartOffsets at obj + 0x100:
 * for each of the four parts, its sprite id (u16 list at the start), its z offset and its two offsets,
 * which follow the ids as two runs of four bytes. */
void load_part_offsets(struct Enemy *obj, s16 index)
{
    struct PartOffsets *parts = (struct PartOffsets *)((u8 *)obj + 0x100);
    u16 *src = (u16 *)((u8 *)obj->rec + index * 2);
    s8 *bytes = (s8 *)(src + 4);
    s16 i;

    for (i = 0; i < 4; i++, bytes++)
    {
        parts->ids[i] = *src++;
        parts->offsZ[i] = bytes[0];
        parts->offsXY[i] = bytes[4];
        parts->offsXY[i + 4] = bytes[8];
    }
}

void obj_finish_move_step(struct Enemy *obj);
/* One step of a move started by obj_start_move_* (unkF8 bit 0x800 set): returns 0 when no move is
 * running or when obj has reached the target (orbitRadX/Y hold it during a move; the move is then
 * finished), else 1. A move blocked on X (unk24 bits 3-6) or Y (unk25 bits 3-6) stops obj; if
 * unk2B6 bit 6 (X) or 7 (Y) says so, the move gives up (returns 0) there. While blocked the wait
 * count unk2DE runs down first; otherwise obj takes the move's velocity (unk2D8, unk2DA) again. */
u32 advance_move_step(void *ctx, struct Enemy *obj)
{
    u8 *state = (u8 *)obj + 0x58;
    s32 blocked = 0;

    if (!(obj->unkF8 & 0x800))
        return 0;
    if (obj->posX == obj->orbitRadX && obj->posY == obj->orbitRadY)
    {
        obj_finish_move_step(obj);
        obj->unkF8 ^= 0x800;
        return 0;
    }
    // clear bits 2-5 of unk1D6
    ((struct Flags8 *)(state + 0x17E))->bit2 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit3 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit4 = 0;
    ((struct Flags8 *)(state + 0x17E))->bit5 = 0;
    if (obj->unk24 & 0x78)
    {
        // ctx holds 0x38C-byte entries, indexed by obj's first byte
        if ((obj->unk20E & 0x38) != 0x18 || (*(s8 *)obj & 0xFE) != 0
            || !(*((u8 *)ctx + *(s8 *)obj * 0x38C + 0x37A) & 8))
        {
            if (!(obj->unk213 & 0x1E))
            {
                obj->vy = 0;
                obj->vx = 0;
                if (obj->unk2B6 & 0x40)
                {
                    if (obj->unk2DE != 0)
                        obj->unk2DE--;
                    obj->jumpFrames = -1;
                    ((struct Flags8 *)&obj->unk2B5)->bit3 = 0;
                    return 0;
                }
            }
            blocked |= 1;
        }
    }
    if (obj->unk25 & 0x78)
    {
        // bits 3-4 of unk213
        if (!((((u32)obj->unk213 << 27) >> 28) & 0xC))
        {
            obj->vy = 0;
            obj->vx = 0;
            if (obj->unk2B6 & 0x80)
            {
                if (obj->unk2DE != 0)
                    obj->unk2DE--;
                obj->jumpFrames = -1;
                ((struct Flags8 *)&obj->unk2B5)->bit3 = 0;
                return 0;
            }
        }
        blocked |= 1;
    }
    if (blocked && obj->unk2DE != 0)
    {
        obj->unk2DE--;
    }
    else
    {
        obj->vx = obj->unk2D8;
        obj->vy = obj->unk2DA;
    }
    return 1;
}

/* Returns 1 when obj, standing at (x, y, z) (8.8 fixed point), overlaps the box of the owner's
 * second party member: only while the owner's mode (bits 2-4 of unk246) is 3, the partner's
 * unk20C bit 0 is set and both are on the same height. The boxes get 2 px of slack; obj's
 * height is compared unscaled. */
u32 position_blocked(struct Owner *owner, struct Enemy *obj, u32 x, u32 y, u32 z)
{
    struct Partner *partner;
    s32 t;
    s32 partnerX, partnerY, partnerZ;
    s32 px = x, py = y, pz = z;
    s32 partnerW, partnerH, halfW, myHalfW, left;

    partner = owner->party[1];
    t = partner->posX;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerX = t >> 8;
    t = partner->posY;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerY = t >> 8;
    t = partner->posZ;
    if (t < 0)
    {
        t += 0xFF;
    }
    partnerZ = t >> 8;
    partnerW = partner->width >> 8;
    partnerH = partner->height >> 8;
    t = px;
    if (t < 0)
    {
        t += 0xFF;
    }
    px = t >> 8;
    t = py;
    if (t < 0)
    {
        t += 0xFF;
    }
    py = t >> 8;
    t = pz;
    if (t < 0)
    {
        t += 0xFF;
    }
    pz = t >> 8;

    if ((owner->unk246 & 0x1C) != 0xC)
    {
        return 0;
    }
    if ((partner->unk20C & 1) == 0)
    {
        return 0;
    }
    if (partnerZ != pz)
    {
        return 0;
    }
    halfW = (u16)partnerW >> 1;
    left = partnerX - halfW - 2;
    myHalfW = obj->width >> 9;
    if (left > px + myHalfW)
    {
        return 0;
    }
    if (partnerX + halfW + 2 < px - myHalfW)
    {
        return 0;
    }
    if (partnerY - partnerH - 2 > py)
    {
        return 0;
    }
    if (partnerY + 2 < py - obj->height)
    {
        return 0;
    }
    return 1;
}

/* Height of a hop's parabola after `frames` frames, in 8.8 fixed point: `dist` is the hop distance (in
 * 8-unit steps, divided by 8 here), `speed` scales the frame count, and `height` is the hop's peak. */
u32 div_scaled_fixed(u32 frames, u32 dist, u32 height, u32 speed)
{
    dist = (s32)dist / 8;
    frames *= speed;
    frames -= dist;
    return (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-height * frames * frames, dist * dist) + height) << 8;
}

/* Returns the party member at index. An index at or past unk10B (callers pass 0xFF) means the
   owner's active member, found by find_active_entry; NULL if there is none. */
struct Partner *owner_entry(struct Owner *owner, u16 index)
{
    u8 activeIdx;

    if (index >= owner->unk10B)
    {
        if (find_active_entry(owner, &activeIdx) == 0)
        {
            goto fail;
        }
        index = activeIdx;
    }
    return *(struct Partner **)((u8 *)owner + index * 4 + 0x28);
fail:
    return NULL;
}

/* Loads one hop/bob table entry from the enemy's record, at halfword index: the phase angle (unk2F4) from the first halfword, the phase step (unk2F8) from the second. */
void load_hop_entry(struct Enemy *ent, s16 index)
{
    s16 *entry = (s16 *)ent->rec + index;

    ent->unk2F4 = entry[0];
    ent->unk2F8 = ((u16 *)entry)[1];
}

/* Sets the enemy's timer (unk1D4) from entry index of the u16 table in its record. */
void set_timer_from_table(struct Enemy *ent, s16 index)
{
    ent->unk1D4 = ((u16 *)ent->rec)[index];
}

/* Sets the enemy's hit box (struct HitBox at +0x100) from the four signed bytes of its record at index * 2:
 * left, bottom, right, top. Each is in tiles, so << 4 gives pixels, and + 8 centres the edge. */
void load_hit_box_bytes(struct Enemy *ent, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)ent + 0x100);
    s8 *edges = (s8 *)ent->rec + index * 2;

    hit->hitLeft = (edges[0] << 4) + 8;
    edges++;
    hit->hitBottom = (edges[0] << 4) + 8;
    edges++;
    hit->hitRight = (edges[0] << 4) + 8;
    hit->hitTop = (edges[1] << 4) + 8;
}

/* Sets the hit box edges (left, bottom, right, top) from the four s16 values at box entry `index`.
 * Each value is a tile coordinate (16 px); the edge is centred, so 8 is added. */
void load_hit_box_words(struct Enemy *obj, s16 index)
{
    struct HitBox *hit = (struct HitBox *)((u8 *)obj + 0x100);
    s16 *entry = obj->box + index;
    s32 tile = entry[0];

    hit->hitLeft = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->hitBottom = (tile << 4) + 8;
    entry++;
    tile = entry[0];
    hit->hitRight = (tile << 4) + 8;
    tile = entry[1];
    hit->hitTop = (tile << 4) + 8;
}

/* Copies the four wait times (unk128) from the enemy's record, starting at entry index. */
void load_record_words_128(struct Enemy *ent, s16 index)
{
    u16 *src = (u16 *)ent->rec + index;
    s16 i;

    for (i = 0; i < 4; i++, src++)
    {
        ent->unk128[i] = *src;
    }
}

/* Picks one of the enemy's 4 wander entries at random: its wander distance and its level (unk108 table). */
void obj_pick_random_entry(struct Enemy *ent)
{
    u16 *dist = ent->wanderDist;
    struct Sprite *sprite;
    s32 pick;
    u16 level;

    pick = rand_below(4, mt19937_next());
    sprite = ent->sprite;
    level = ent->unk108[(u16)pick];
    ent->unk239 = level;
    sprite->unk20 = level;
    dist += (u16)pick;
    ent->unk23E = *dist;
}

/* Empty tick handler: does nothing. It has no direct callers in the C; it is reached through a function pointer. */
void tick_fire_indirect(void)
{
}

/* Empty hook: does nothing. Nothing else in the project calls it by name. */
void sub_08139F08(void)
{
}

/* Counts the body's timer (unk1D2) down. When it has run out, sets the object's lined-up flag (unk1D6 bit 0),
   clears its moving flag (bit 1), and runs the body's next handler (unk1AC) on the object. */
void body_timer_tick(void *ctx, struct Enemy *ent, EnemyFn *out)
{
    struct Enemy *body = ent->body;

    decrement_body_timer(body);
    if (ent->unk1D2 == 0)
    {
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 1;
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 0;
        *out = body->unk1AC;
        (*out)(ctx, ent, out);
    }
}

/* Counts down the body's wait timer (unk1D2). When it runs out, the object is lined up (unk1D6 bit 0),
 * stops moving (bit 1), and the body's next handler (unk1AC) is written to *next. */
void tick_body_timer(void *ctx, struct Enemy *obj, EnemyFn *next)
{
    struct Enemy *body = obj->body;
    s32 wait = body->unk1D2 - 1;

    body->unk1D2 = wait;
    if ((u16)wait == 0)
    {
        ((struct Flags8 *)&obj->unk1D6)->bit0 = 1;
        ((struct Flags8 *)&obj->unk1D6)->bit1 = 0;
        *next = body->unk1AC;
    }
}

/* One frame of a hop or bob: unk18 moves by the sine of the phase angle unk2F4 (gSineTable / 0x80). The phase
 * then turns by unk2F8 times the signed byte unk239, rounded to 1/16, and wraps at 0x100. */
void update_hop_phase(struct Enemy *obj)
{
    s32 step;

    obj->unk18 += gSineTable[obj->unk2F4 & 0xFF] / 0x80;
    step = obj->unk2F8 * (s8)obj->unk239;
    obj->unk2F4 = ((step + 8) / 0x10 + obj->unk2F4) & 0xFF;
}

/* Advances a jump by one frame while jumpFrames runs: the height (unk18) gains jumpVz, jumpVz loses
 * accel (gravity) and jumpFrames counts up. At the ground the jump ends: jumpFrames is -1 and the
 * jump bit (unk2B5 bit 3) is cleared. */
void obj_jump_arc_step(struct Enemy *obj)
{
    s32 flags;

    if (obj->jumpFrames != -1)
    {
        obj->unk18 += obj->jumpVz;
        obj->jumpVz -= obj->accel;
        obj->jumpFrames++;
        if (obj->unk18 <= 0)
        {
            obj->unk18 = 0;
            obj->jumpFrames = -1;
            ((struct Flags8 *)&obj->unk2B5)->bit3 = 0;
        }
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0813A064(void)
{
}

void start_linked_state(struct Owner *owner, struct Enemy *obj)
{
    /* Starts the linked state: the partner at the enemy's link index is looked up, the object goes to
       state 1 with its sprite slot 0 synced, its cell is set from the facing's low two bits (plus 4),
       and its mode is 0x10. The next step is obj_link_sprites. */
    owner_entry(owner, ((struct HitBox *)((u8 *)obj + 0x100))->linkIndex);
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, 0);
    obj_set_cell_coord(obj, (((u32)obj->unk24 << 29) >> 30) + 4, 0);
    flags_obj_set_mode(obj, 0x10);
    obj->unk198 = obj_link_sprites;
}

/* Marks the enemy's flags 0x1D6 bit 0 on and bit 1 off, then makes its queued state (states[1]) the current one. */
void set_flags_1d6_copy(void *ctx, struct Enemy *ent, EnemyFn *states)
{
    ((struct Flags8 *)&ent->unk1D6)->bit0 = 1;
    ((struct Flags8 *)&ent->unk1D6)->bit1 = 0;
    states[0] = states[1];
}

/* Moves an enemy on to its next handler: if the enemy's 0x40 flag (unk214) is set, its pending state
 * is applied first (obj_apply_state_a). Then the next handler in the pair (slot 1) becomes the current one (slot 0). */
void advance_handler_slot(void *unused, struct Enemy *enemy, EnemyFn *handlers)
{
    if (enemy->unk214 & 0x40)
    {
        obj_apply_state_a(enemy);
    }
    handlers[0] = handlers[1];
}

/* Starts the enemy moving toward a party member of its owner: the active partner that
 * find_active_entry returns, or else the one picked by the owner's flag bit 2. It then sets the
 * enemy's move flags and points *nextState at move_step_handler. */
void link_to_owner_entry(struct Owner *owner, struct Enemy *obj, EnemyFn *nextState)
{
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
    {
        idx = (u32)(owner->flags208 << 29) >> 31;
    }
    {
        struct Partner *bro = *(struct Partner **)((u8 *)owner + idx * 4 + 0x28);
        obj_start_move_quarter(obj, 0, bro->posX, bro->posY);
    }
    obj_move_interp(obj);
    ((struct Flags8 *)&obj->unk1D6)->bit1 = 1;
    ((struct Flags8 *)&obj->unk1D6)->bit0 = 0;
    ((struct Flags8 *)&obj->unk1D6)->bit3 = 0;
    ((struct Flags8 *)&obj->unk1D6)->bit2 = 0;
    *nextState = move_step_handler;
}

/* Runs one step of the enemy's move. While advance_move_step returns 1 the move is still going, so
 * obj_move_interp moves the enemy on. When it's over, unk1D6 bit 1 (moving) is cleared, bit 0 (lined up)
 * is set, and the next handler (out[1]) takes over. */
void move_step_handler(void *ctx, struct Enemy *ent, EnemyFn *out)
{
    if ((u8)advance_move_step(ctx, ent) == 1)
    {
        obj_move_interp(ent);
    }
    else
    {
        ((struct Flags8 *)&ent->unk1D6)->bit1 = 0;
        ((struct Flags8 *)&ent->unk1D6)->bit0 = 1;
        out[0] = out[1];
    }
}

/* One frame of an enemy's run: calls its movement handler (slot 0 of unk1A0, which may move the
 * next-state slot too). When the handler sets bit 0 of unk1D6 and clears bit 1, the enemy's state
 * switches to the queued state in unk19C. */
void obj_state_run_advance(void *ctx, struct Enemy *ent)
{
    EnemyFn *slot = &ent->unk1A0[0];
    EnemyFn moveFn = slot[0];
    u8 flags;

    moveFn(ctx, ent, slot);
    flags = ent->unk1D6;
    if ((flags & 2) == 0 && (flags << 31) != 0)
    {
        ent->unk198 = ent->unk19C;
    }
}

/* Enters the run state: loads the enemy's record and path points, makes run_state_handler its
 * per-frame handler, sets both next-state slots to setup_offset_target_state, and runs the handler
 * once right away. */
void enter_run_state(void *ctx, struct Enemy *ent)
{
    EnemyFn handler;

    load_record_fields(ent, 0);
    load_path_points(ent, 0);
    ent->unk198 = run_state_handler;
    handler = ent->unk198;
    ent->unk1A0[0] = setup_offset_target_state;
    ent->unk1A0[1] = setup_offset_target_state;
    handler(ctx, ent);
}

/* Picks the direction toward the owner, offsets the enemy randomly in that direction, starts
   its move to the point (vecX, vecY) in 8.8 fixed point, takes the first step and switches
   the enemy's handler to move_handler_timed_settle. */
void setup_random_offset_state(void *ctx, struct Enemy *ent, EnemyFn *out)
{
    u32 dir = obj_pick_dir_toward_owner(ctx, ent);

    obj_random_offset(ent, (u16)dir);
    obj_start_move_to_target(ent, 1, ent->vecX << 8, ent->vecY << 8);
    obj_step_toward_target_08138FDC(ent);
    *out = move_handler_timed_settle;
}

/* Enters the idle hop state: loads the record and hit box, makes obj_state_run_hop_phase the
   per-frame state, and runs setup_random_offset_state through the next-state slots to pick the
   next move. Then advances the hop phase if its phase step is set. */
void enter_idle_hop_state(void *ctx, struct Enemy *ent)
{
    EnemyFn *nextState;
    EnemyFn pick;

    load_record_fields(ent, 0);
    load_hit_box(ent, 0);
    ent->unk198 = obj_state_run_hop_phase;
    nextState = &ent->unk1A0[0];
    ent->unk1A0[0] = setup_random_offset_state;
    ent->unk1A0[1] = setup_random_offset_state;
    pick = nextState[0];
    pick(ctx, ent, nextState);
    if (ent->unk2F8 != 0)
    {
        update_hop_phase(ent);
    }
}

/* Restarts the run state: clears the "give up on X block" flag (unk2B6 bit 6, see advance_move_step),
 * then enters the run state again. */
void restart_run_state(void *ctx, struct Enemy *ent)
{
    ((struct Flags8 *)&ent->unk2B6)->bit6 = 0;
    enter_run_state(ctx, ent);
}

/* Sets bit 6 (0x40) of the enemy's flags byte unk2B6, then enters the idle hop state. */
void set_flag_enter_idle_hop(void *ctx, struct Enemy *ent)
{
    int flags = ent->unk2B6;

    flags |= 0x40;
    ent->unk2B6 = flags;
    enter_idle_hop_state(ctx, ent);
}

/* Enemy setup: picks a move vector toward the owner entry named by the enemy's link index,
   starts a move to that vector (scaled to 8.8 fixed point), tries a hop, takes one step of
   the move, and makes obj_pick_next_state the enemy's next state. */
void setup_pick_next_state(void *ctx, struct Enemy *obj, EnemyFn *nextState)
{
    struct Partner *partner = owner_entry(ctx, ((struct HitBox *)((u8 *)obj + 0x100))->linkIndex);

    obj_pick_move_vector(obj, partner);
    obj_start_move_to_target(obj, 1, obj->vecX << 8, obj->vecY << 8);
    obj_try_start_hop(obj);
    obj_step_toward_target_08138FDC(obj);
    *nextState = obj_pick_next_state;
}

// Setup state for an enemy that moves relative to its owner: picks the move vector toward the
// partner its hit box links to, starts a one-step move from its own position (vec << 8), takes
// the first step, and makes move_handler_timed_settle the next state.
void setup_owner_offset_state(void *ctx, struct Enemy *enemy, EnemyFn *nextState)
{
    struct Partner *partner = owner_entry(ctx, ((struct HitBox *)((u8 *)enemy + 0x100))->linkIndex);

    obj_pick_move_vector(enemy, partner);
    obj_start_move_to_target(enemy, 1, enemy->vecX << 8, enemy->vecY << 8);
    obj_step_toward_target_08138FDC(enemy);
    *nextState = move_handler_timed_settle;
}

/* Takes one orbit step, then turns the enemy to face its movement: the 16-bit angle of this frame's
 * move is cut into 8 facing stages (0xFFFF when it did not move). A changed stage is stored in unk24's
 * low 3 bits through obj_set_stage. Leaves vx at 1. */
void update_facing_from_motion(void *ctx, struct Enemy *obj)
{
    s32 dx;
    s32 dy;
    u32 stage;

    obj_orbit_circle_step(obj);
    dx = obj->posX - obj->prevX;
    dy = obj->posY - obj->prevY;
    if ((dx | dy) != 0)
    {
        stage = ((s32)((u16)angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        stage = 0xFFFF;
    }
    if (stage != (((u32)obj->unk24 << 29) >> 29))
    {
        obj_set_stage(obj, (u8)stage);
    }
    obj->vx = 1;
}

/* Enemy move handler: moves the enemy on (advance_move_step, plus the hop landing while unk2B5 bit 3
 * is set). Once the move is over it picks one of its 4 waits (unk128) at random; a non-zero wait
 * goes to tick_store to count down, and no wait goes straight on to the next handler. */
void move_handler_random_wait(void *ctx, struct Enemy *obj, EnemyFn *out)
{
    if ((u8)advance_move_step(ctx, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
        if ((obj->unk2B5 & 8) == 0)
        {
            obj_try_start_hop(obj);
        }
    }
    else
    {
        obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
        out[0] = obj->unk1D2 == 0 ? out[1] : tick_store;
    }
}

/* Starts a random move: picks a random facing and velocity, tries a hop, steps toward the target, and
 * makes move_handler_random_wait the enemy's next handler. */
void start_random_move_wait(void *ctx, struct Enemy *ent, EnemyFn *handlerSlot)
{
    obj_random_facing_target(ent);
    obj_velocity_from_facing(ent);
    obj_try_start_hop(ent);
    obj_step_toward_target_08138FDC(ent);
    *handlerSlot = move_handler_random_wait;
}

/* Enemy update while it hops and lands: runs the current handler from unk1A0[0] (which may move
   on to the next one through the slot), then, if the hop flag (bit 3 of unk2B5) is set, steps the landing. */
void obj_state_run_hop_landing(void *ctx, struct Enemy *ent)
{
    EnemyFn *slot = &ent->unk1A0[0];
    EnemyFn handler = slot[0];

    handler(ctx, ent, slot);
    if (ent->unk2B5 & 8)
    {
        obj_hop_landing_step(ent);
    }
}

/* Enemy state handler: when flag 0x40 of unk214 is set, applies the object's state A first. Then runs
 * the next handler in the slot (slot[1]) with the same arguments. */
void obj_callback_apply_and_run(void *ctx, struct Enemy *ent, EnemyFn *slot)
{
    if (ent->unk214 & 0x40)
    {
        obj_apply_state_a(ent);
    }
    slot[1](ctx, ent, slot);
}

/* Enemy setup: picks a random move that fits in the area (obj_random_offset with side 0xFF), then
   starts it along the enemy's current vector (scaled to 8.8 fixed point), tries a hop, takes one step
   and the hop landing, and makes obj_pick_next_state the enemy's next state. */
void setup_random_offset_settle(void *ctx, struct Enemy *obj, EnemyFn *nextState)
{
    obj_random_offset(obj, 0xFF);
    obj_start_move_to_target(obj, 1, obj->vecX << 8, obj->vecY << 8);
    obj_try_start_hop(obj);
    obj_step_toward_target_08138FDC(obj);
    obj_hop_landing_step(obj);
    *nextState = obj_pick_next_state;
}

/* Move handler for an enemy. While advance_move_step reports the move running, the enemy is interpolated
   along it. When the move ends it picks a random wait from unk128: a nonzero wait switches to tick_store
   and keeps the saved state (unk1AC); a zero wait goes straight to the saved state and marks the enemy
   (unk1D6 bit 0). The next state goes in states[0]. */
void move_handler_timed_callback(void *ctx, struct Enemy *obj, EnemyFn *states)
{
    if ((u8)advance_move_step(ctx, obj) == 1)
    {
        obj_move_interp(obj);
    }
    else
    {
        obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
        if (obj->unk1D2 != 0)
        {
            states[0] = tick_store;
            obj->unk1AC = states[1];
        }
        else
        {
            states[0] = states[1];
            ((struct Flags8 *)&obj->unk1D6)->bit1 = 0;
            ((struct Flags8 *)&obj->unk1D6)->bit0 = 1;
        }
    }
}

/* Sets up an enemy's random-offset move: steps the random offset, starts a quarter-speed move from its
 * vecX/vecY position (in 1/256 units), interpolates it once, and hands over to move_handler_timed_callback. */
void setup_offset_target_state(void *ctx, struct Enemy *ent, EnemyFn *out)
{
    obj_random_offset_step(ent);
    obj_start_move_quarter(ent, 0, ent->vecX << 8, ent->vecY << 8);
    obj_move_interp(ent);
    *out = move_handler_timed_callback;
}

/* Enemy state step once a move is under way: while advance_move_step reports the move still going,
 * the enemy keeps stepping toward its target. When the move is over it picks one of its 4 waits (unk128)
 * at random. A non-zero wait hands over to tick_store, and handlers[1] is kept in unk1AC to run after the
 * wait. With no wait it goes straight on to handlers[1], clearing unk1D6 bit 1 (moving) and setting bit 0. */
void move_handler_timed_settle(void *ctx, struct Enemy *obj, EnemyFn *handlers)
{
    if ((u8)advance_move_step(ctx, obj) == 1)
    {
        obj_step_toward_target_08138FDC(obj);
    }
    else
    {
        obj->unk1D2 = obj->unk128[rand_below(4, mt19937_next())];
        if (obj->unk1D2 != 0)
        {
            handlers[0] = tick_store;
            obj->unk1AC = handlers[1];
        }
        else
        {
            handlers[0] = handlers[1];
            ((struct Flags8 *)&obj->unk1D6)->bit1 = 0;
            ((struct Flags8 *)&obj->unk1D6)->bit0 = 1;
        }
    }
}

/* Enemy state setup for a short random move: picks a random offset (direction 0xFF), starts a move to
   that spot (vecX / vecY in 8.8 fixed point), takes its first step, then hands over to
   move_handler_timed_settle. */
void setup_random_offset_short(void *ctx, struct Enemy *ent, EnemyFn *out)
{
    obj_random_offset(ent, 0xFF);
    obj_start_move_to_target(ent, 1, ent->vecX << 8, ent->vecY << 8);
    obj_step_toward_target_08138FDC(ent);
    *out = move_handler_timed_settle;
}

/* Enemy update while it hops: runs the current state handler from unk1A0[0] (which may change the
   state), then turns the hop phase by its step (unk2F8) when the step is set. */
void obj_state_run_hop_phase(void *ctx, struct Enemy *ent)
{
    EnemyFn *handlerSlot = &ent->unk1A0[0];
    EnemyFn handler = handlerSlot[0];

    handler(ctx, ent, handlerSlot);
    if (ent->unk2F8 != 0)
    {
        update_hop_phase(ent);
    }
}

/* Calls start_linked_state through the state table: ctx is the owner, passed as void *. */
void call_start_linked_state(void *owner, struct Enemy *ent)
{
    start_linked_state(owner, ent);
}

/* Enters the run state without loading the record or path points (the variant of enter_run_state
 * for enemies whose data is already in place): makes run_state_handler the per-frame handler,
 * sets both next-state slots to setup_pick_next_state, makes obj_callback_apply_and_run the
 * callback, and runs the handler once right away. */
void enter_run_state_a311(void *ctx, struct Enemy *ent)
{
    EnemyFn handler;

    ent->unk198 = run_state_handler;
    handler = ent->unk198;
    ent->unk1A0[0] = setup_pick_next_state;
    ent->unk1A0[1] = setup_pick_next_state;
    ent->unk1AC = obj_callback_apply_and_run;
    handler(ctx, ent);
}

/* Enters the owner-offset state: obj_state_run_hop_phase becomes the enemy's update (unk198), both slots
   of unk1A0 (the next state) are set to setup_owner_offset_state, and the new update runs once. */
void enter_state_a6cd(void *ctx, struct Enemy *ent)
{
    EnemyFn fn;

    ent->unk198 = obj_state_run_hop_phase;
    fn = ent->unk198;
    ent->unk1A0[0] = setup_owner_offset_state;
    ent->unk1A0[1] = setup_owner_offset_state;
    fn(ctx, ent);
}

/* Enters the facing-from-motion state: update_facing_from_motion becomes the enemy's per-frame update
   (unk198) and runs once right away. */
void enter_state_a3b5(void *ctx, struct Enemy *ent)
{
    ent->unk198 = update_facing_from_motion;
    ent->unk198(ctx, ent);
}

/* Enters the hop-landing state: obj_state_run_hop_landing becomes the enemy's update, both slots of unk1A0 and
 * unk1AC are set to start_random_move_wait, and the update runs once now. */
void enter_state_hop_landing(void *ctx, struct Enemy *ent)
{
    EnemyFn handler;

    ent->unk198 = obj_state_run_hop_landing;
    handler = ent->unk198;
    ent->unk1A0[0] = start_random_move_wait;
    ent->unk1A0[1] = start_random_move_wait;
    ent->unk1AC = start_random_move_wait;
    handler(ctx, ent);
}

/* Enters the run state: run_state_handler becomes the enemy's update, both slots of unk1A0 (the next
 * state and its copy) are set to setup_random_offset_settle, unk1AC is set to obj_callback_apply_and_run,
 * and the handler runs once now. */
void enter_run_state_a511(void *ctx, struct Enemy *ent)
{
    EnemyFn fn;

    ent->unk198 = run_state_handler;
    fn = ent->unk198;
    ent->unk1A0[0] = setup_random_offset_settle;
    ent->unk1A0[1] = setup_random_offset_settle;
    ent->unk1AC = obj_callback_apply_and_run;
    fn(ctx, ent);
}

/* Makes run_state_handler the enemy's state handler, points both unk1A0 slots
 * at obj_random_pose, then runs the handler once. */
void enter_run_state_76b5(void *ctx, struct Enemy *ent)
{
    EnemyFn handler;

    ent->unk198 = run_state_handler;
    handler = ent->unk198;
    ent->unk1A0[0] = obj_random_pose;
    ent->unk1A0[1] = obj_random_pose;
    handler(ctx, ent);
}

/* Enters the run state for an enemy whose data is already loaded: run_state_handler becomes the
 * enemy's update, both slots of unk1A0 (the next state and its copy) are set to
 * setup_offset_target_state, and the handler runs once now. */
void enter_run_state_a5d5(void *ctx, struct Enemy *ent)
{
    EnemyFn fn;

    ent->unk198 = run_state_handler;
    fn = ent->unk198;
    ent->unk1A0[0] = setup_offset_target_state;
    ent->unk1A0[1] = setup_offset_target_state;
    fn(ctx, ent);
}

/* Enters the short idle-hop state: obj_state_run_hop_phase becomes the enemy's update (unk198), both slots
 * of unk1A0 (the next state) are set to setup_random_offset_short, and the new update runs once. */
void enter_idle_hop_a689(void *ctx, struct Enemy *ent)
{
    EnemyFn fn;

    ent->unk198 = obj_state_run_hop_phase;
    fn = ent->unk198;
    ent->unk1A0[0] = setup_random_offset_short;
    ent->unk1A0[1] = setup_random_offset_short;
    fn(ctx, ent);
}

/* Loads the enemy's movement parameters from its record: a u16 mask, then one block per set bit.
 * Bit 0: 4 u16 wait times (unk128), bit 1: 4 u16 wander distances, bit 2: 4 s8 values (unk108),
 * bit 3: 4 u16 (unk110), bit 4: 4 u16 (unk118), bit 5: 2 s8 wander steps, bit 6: the two chances
 * (percent) of stepping toward the owner along x and y; bits 12-15 go to unk33D's high nibble.
 * u16 blocks are 8 bytes. Bit 6 reads from where the last s8 block ended, as the game does. */
void reset_record_fields(struct Enemy *obj)
{
    s32 highBits;
    u8 *fields = (u8 *)obj + 0x100;
    u8 *src;
    u8 *cursor;
    u32 maskWord;
    u32 mask;

    src = (u8 *)obj->rec;
    maskWord = *(u16 *)src;
    src += 2;
    maskWord <<= 16;
    mask = (s32)maskWord >> 16;
    if ((mask & 1) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x128, 4); /* unk128 */
        src += 8;
    }
    if ((mask & 2) != 0)
    {
        cpu_set(src, fields, 4); /* wanderDist */
        src += 8;
    }
    if ((mask & 4) != 0)
    {
        cursor = src;
        ((s16 *)fields)[4] = *(s8 *)cursor; /* unk108[0..3] */
        cursor++;
        ((s16 *)fields)[5] = *(s8 *)cursor;
        cursor++;
        ((s16 *)fields)[6] = *(s8 *)cursor;
        cursor++;
        ((s16 *)fields)[7] = *(s8 *)cursor;
        cursor++;
        src = cursor;
    }
    if ((mask & 8) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x110, 4); /* unk110 */
        src += 8;
    }
    if ((mask & 0x10) != 0)
    {
        cpu_set(src, (u8 *)obj + 0x118, 4); /* unk118 */
        src += 8;
    }
    if ((mask & 0x20) != 0)
    {
        cursor = src;
        ((s16 *)fields)[0x18] = *(s8 *)cursor; /* wanderSteps[0..1] */
        cursor++;
        ((s16 *)fields)[0x19] = *(s8 *)cursor;
        cursor++;
    }
    if ((mask & 0x40) != 0)
    {
        *((u8 *)obj + 0x140) = cursor[0]; /* unk140, unk141 */
        *((u8 *)obj + 0x141) = cursor[1];
    }
    highBits = 0xF000;
    highBits &= mask;
    if (highBits != 0)
    {
        ((struct Nibble33D *)obj)->hi4 = maskWord >> 28;
    }
}

/* Reads the four edge values of one box entry, at byte `index`, into box[] scaled by 16. The entry comes from
 * obj->rec when flags bit 4 is set and from obj->box when it is clear. Flags bits 0-3 pick the element type:
 * u8, u16, s8 or s16. */
void obj_box_to_stack(s16 *box, struct Enemy *obj, u16 flags, u16 index)
{
    u32 flagsHigh = flags >> 4;
    u32 one = 1;
    u32 fromBox = one & ~flagsHigh;
    u32 sel = fromBox;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&obj->rec;
        u8 *entry = *(u8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&obj->rec;
        u16 *entry = (u16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&obj->rec;
        s8 *entry = *(s8 **)(base + off) + index;
        box[0] = *entry++ << 4;
        box[3] = *entry++ << 4;
        box[1] = entry[0] << 4;
        box[2] = entry[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)&obj->rec;
        s16 *entry = (s16 *)(*(u8 **)(base + off) + index);
        box[0] = *entry++ * 16;
        box[3] = *entry++ * 16;
        box[1] = entry[0] * 16;
        box[2] = entry[1] * 16;
    }
}

/* Writes the four values of one of the object's collision boxes to out. The box table is at obj + 0x1B0 (two
   pointers: box set 0 or 1, picked by flags bit 4), and index is the offset of the box in it. Flags bit 2: the values
   are signed bytes, bit 3: signed halfwords. out[0] and out[3] are negated, all four are shifted left by 4. */
void obj_box_mirror_to_stack(s16 *out, struct Enemy *ent, u16 flags, u16 index)
{
    register u32 sel asm("r2");
    u32 high = flags >> 4;
    u32 set = 1;
    s32 val;
    set &= ~high;
    sel = set;
    if (flags & 4)
    {
        register u32 off asm("r1") = set * (sizeof(void *));
        register u8 *base asm("r0") = ((u8 *) ent) + 0x1B0;
        s8 *p = (*((s8 **) (base + off))) + index;
        out[0] = (-(*(p++))) << 4;
        out[3] = (-(*(p++))) << 4;
        out[1] = p[0] << 4;
        out[2] = p[1] << 4;
    }
    else
        if (flags & 8)
    {
        register u32 off asm("r1") = sel * (sizeof(void *));
        register u8 *base asm("r0") = ((u8 *) ent) + 0x1B0;
        s16 *p = (s16 *) ((*((u8 **) (base + off))) + index);
        val = *p;
        out[0] = (-val) << 4;
        p++;
        val = *p;
        out[3] = (-val) << 4;
        p++;
        val = p[0];
        out[1] = val << 4;
        val = p[1];
        out[2] = val << 4;
        off = off;
    }
}

/* Loads a 6-value box into out[] from the enemy's box table (obj + 0x1B0: one pointer per orientation, picked by
 * flags bit 4). The flags pick the element type (bit 0 u8, bit 1 u16, bit 2 s8, bit 3 s16) at byte offset `index`,
 * and each value is scaled to 1/16 units. */
void load_box_oriented(s16 *out, struct Enemy *obj, u32 flagsArg, u32 offsetArg)
{
    u16 flags = flagsArg;
    u16 index = offsetArg;
    u32 high = flags >> 4;
    u32 one = 1;
    u32 mirror = one & ~high;
    u32 sel = mirror;

    if (flags & 1)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        u8 *p = *(u8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 2)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        u16 *p = (u16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 4)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        s8 *p = *(s8 **)(base + off) + index;
        out[0] = *p++ << 4;
        out[3] = *p++ << 4;
        out[5] = *p++ << 4;
        out[1] = *p++ << 4;
        out[2] = p[0] << 4;
        out[4] = p[1] << 4;
    }
    else if (flags & 8)
    {
        u32 off = sel * sizeof(void *);
        u8 *base = (u8 *)obj + 0x1B0;
        s16 *p = (s16 *)(*(u8 **)(base + off) + index);
        out[0] = *p++ * 16;
        out[3] = *p++ * 16;
        out[5] = *p++ * 16;
        out[1] = *p++ * 16;
        out[2] = p[0] * 16;
        out[4] = p[1] * 16;
    }
}
