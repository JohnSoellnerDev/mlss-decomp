#include "global.h"
#include "ram_routines.h"

struct FrameTable
{
    u8 set;         /* which sequence of tables[part] plays */
    u8 filler1;
    u8 cur;
    u8 filler3[0x1];
    u16 unk4;
    u16 unk6;
    s8 **tables[2]; /* per part (0: A, 1: B): its frame sequences, each ending in -1 */
    u8 pos[2];      /* per part: its position in its sequence */
    u8 filler12[0x14 - 0x12];
    u8 unk14;
    u8 filler15;
    u8 flags16;     /* bit 7: the frame doesn't start a state change */
};

struct Entry
{
    u8 filler0[0x14];
    s32 e14;
    s32 e18;
};

struct SubPart
{
    u8 filler0[0x2];
    u8 kind;
    u8 filler3[0x1];
    u16 unk4;
    u8 filler6[0x6];
    s32 targetX;
    s32 targetY;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 rate24 : 3;
    u8 rateHi24 : 5;
    u8 filler25[0x1];
    u8 flags26;
    u8 filler27[0xD];
    s32 curX;
    s32 curY;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 filler20E[0x6];
    u8 flags214;
    u8 filler215[0x23];
    s8 unk238;
    u8 unk239;      /* copy of the pair's unkFA bits 11-15, also put in unk294[0x20] */
    u8 filler23A[0x4];
    u16 unk23E;
    u8 filler240[0x2];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x16];
    s32 unk25C;
    u8 filler260[0x4];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x10];
    u16 halfW278;
    u8 filler27A[0x2];
    u16 halfH27C;
    u8 filler27E[0x16];
    u8 *unk294;
    u8 filler298[0x1D];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x9A];
    u8 flags351;
    u8 flags352;
    u8 flags353lo : 4;
    u8 slow353 : 2; /* unk23E is shifted right by this (queue_sub_motion) */
    u8 flags353hi : 2;
    u8 filler354[0x4];
    u8 flags358lo : 3;
    u8 bit358_3 : 1;
    u8 flags358hi : 4;
    u8 flags359;
    u8 filler35A;
    u8 flags35B;
    u8 filler35C[0xC];
    struct FrameTable *frames;
};

struct SceneObj
{
    u8 filler0[0x28];
    struct Entry *entries[0x30];
    s32 unkE8;
    s32 unkEC;
    u8 fillerF0[0x8];
    u8 flagsF8;
    u8 flagsF9;
    u16 unkFA;
    u8 fillerFC[0x110 - 0xFC];
    u8 listAStart;  // entries[] index of list A (0: none)
    u8 listACount;
    u8 filler112[0x114 - 0x112];
    u8 listB1Start; // lists B1 and B2 lie back to back in entries[]
    u8 listB1Count;
    u8 listB2Start;
    u8 listB2Count;
    u8 filler118[0x12A - 0x118];
    u8 action12A;
    u8 filler12B[0xD5];
    struct SubPart *subA;
    struct SubPart *subB;
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x1];
    u8 flags20B;
    u8 filler20C[0x30];
    struct RateVec *queue; /* motion queue, filled by queue_sub_motion */
    s16 speed;
    u8 filler242[0x4];
    u8 flags246;
    u8 filler247[0x1];
    u16 offX;
    u16 offY;
    u8 filler24C[0x41];
    u8 sel28D;
    u8 filler28E[0x1];
    u8 sel28F;
    u8 filler290;
    u8 flags291;
    u8 filler292[0x2B8 - 0x292];
    u8 flags2B8;
    u8 filler2B9[0x2D8 - 0x2B9];
    u8 state2D8;
    u8 filler2D9[0x2B];
    u8 *map;
};

struct Bit3Bits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

struct Bit5Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 rest : 2;
};

struct FABits
{
    u16 lo5 : 5;
    u16 mid5 : 5;
    u16 bit10 : 1;
    u16 hi5 : 5;
};

struct Mid4Bits
{
    u8 b0 : 1;
    u8 mid4 : 4;
    u8 hi3 : 3;
};

struct Bit6Bits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi1 : 1;
};

/* SubPart.unk4: the part's mode. */
#define SUB_MODE_FOLLOW 0xD /* moves along with the pair's entries (dispatch_sub_state) */

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78

struct Bits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

/* The same eight bits of a flag byte, declared as u16 bit fields: the stores still use ldrb/strb,
 * but the masks are built as words, so a store of 1 shares its register with the other masks. */
struct Bits8H
{
    u16 b0 : 1;
    u16 b1 : 1;
    u16 b2 : 1;
    u16 b3 : 1;
    u16 b4 : 1;
    u16 b5 : 1;
    u16 b6 : 1;
    u16 b7 : 1;
};

/* SceneObj's flag bytes 0xF8 and 0x208 as bits at their own offsets: reads through a 4-byte view
 * struct like Bits8 become word loads, through this one they stay byte loads. */
struct PairFlagBits
{
    u8 filler0[0xF8];
    u8 f8lo6 : 6;
    u8 f8bit6 : 1;
    u8 f8bit7 : 1;
    u8 fillerF9;
    u16 faLo5 : 5;  /* unkFA as bits: bits 5-9 are read with ldrh, bit 10 with ldrb (0xFB) */
    u16 faMid5 : 5;
    u16 faBit10 : 1;
    u16 faHi5 : 5;
    u8 fillerFC[0x208 - 0xFC];
    u8 b0 : 1;
    u8 b1 : 1;
    u8 lead : 1; /* which of entries[0], [1] is subA (the other is subB) */
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct PairFlagBits32
{
    u8 filler0[0xF8];
    u32 f8lo6 : 6;
    u32 f8bit6 : 1;
    u32 f8bit7 : 1;
    u8 fillerF9;
    u32 faLo5 : 5;
    u32 faMid5 : 5;
    u32 faBit10 : 1;
    u32 faHi5 : 5;
    u8 fillerFC[0x208 - 0xFC];
    u32 b0 : 1;
    u32 b1 : 1;
    u32 lead : 1;
    u32 b3 : 5;
};

/* SubPart's halfword at 0x358 as bits, at its own offset (so it is read with ldrh). */
struct SubPartBits358
{
    u8 filler0[0x358];
    u16 lo4 : 4;
    u16 mid8 : 8;
    u16 hi4 : 4;
};

/* What SubPart.unk294 points to, as far as this file uses it. */
struct SubSprite294
{
    u8 filler0[0x20];
    u8 level20;
};

struct SysKeys78
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
};

struct RateVec
{
    s32 x;
    s32 y;
};

extern s16 gSineTable[];
extern s16 gCosineTable[];
u8 *tile_ptr_at(u8 *map, s32 x, s32 y);
void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag);
void advance_anim_frame(struct SceneObj *obj, struct SubPart *sub, u32 a, u32 b);
void obj_shift_state_slots(void *sub);
void sprites_obj_set_move_target(struct SceneObj *obj, u32 type, u32 one, s32 x, s32 y, s32 z);
void camera_track_entity(struct SceneObj *obj, u32 field, u32 zero);
void set_object_mode(struct SceneObj *obj, u32 mode, u32 a, u32 packed, u32 x, u32 y);
u8 obj_test_mode(struct SceneObj *obj, u32 mode);
void reset_slot_50(struct SceneObj *obj);
void set_slot_value(u32 id, s32 value);
void obj_enter_stage4_slot(struct SubPart *sub, u8 flag);
void obj_enter_stage4_aux(struct SubPart *sub);

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct SceneObj *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

extern u8 gSys[];
void obj_state_tick(struct SceneObj *obj, struct SubPart *sub);
void obj_enter_stage4(struct SubPart *sub);
void obj_init_motion(struct SubPart *sub, s32 x, s32 y, s32 z);
void setup_obj_rates(struct SceneObj *obj);
void pair_start_state_2e(struct SceneObj *obj);
void sub_08035BAC(struct SceneObj *obj);
void pair_start_state_10(struct SceneObj *obj);
void sub_08033E44(struct SceneObj *obj);
void pair_start_state_1d(struct SceneObj *obj);
void sub_08034A70(struct SceneObj *obj);
/* Per-frame stage update for a pair object: while the pair is active and subB's frame table allows
 * it, starts the stage routine for subB's current frame (the mode in flags246 picks the entry), then
 * advances the animation frame and clears the slot when the pair's mode is 3. */
void entity_update_obj_update_stage(struct SceneObj *obj, u32 active)
{
    struct FrameTable *frames;
    u32 stageMode;
    u32 spriteId;

    if (!(obj->flags2B8 & 0x10) && !(obj->flags291 & 1) && !(obj->subB->flags2B5 & 8) && active != 0
        && (((((u8 *)&obj->unkFA)[1] & 4) && obj->subB->frames->cur == 0 && (s16)obj->subB->unk4 <= 4)
            || (s16)obj->subB->unk4 <= 1)
        && obj_test_mode(obj, 1))
    {
        if (!(obj->flags208 & 0x10))
        {
            if ((((struct SysKeys78 *)gSys)->keyEnable & 8) && (obj->subB->flags20C & 1)
                && !(obj->subB->frames->flags16 & 0x80))
                obj_state_tick(obj, obj->subB);
            else
                reset_slot_50(obj);
        }
        else
        {
            frames = obj->subB->frames;
            if ((frames->flags16 & 0x80) || frames->cur == 0)
            {
                stageMode = obj->flags246 & 0x1C;
                if ((stageMode == 0 || stageMode == 8 || stageMode == 0xC || stageMode == 0x10) && (((u8 *)&obj->unkFA)[1] & 4))
                {
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    obj_enter_stage4(obj->subB);
                }
                else
                {
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    obj_init_motion(obj->subB, obj->subB->unk264, obj->subB->unk266, (s16)obj->subB->unk23E);
                    obj->subB->unk4 = 2;
                    if (obj->subB->unk54 == 0)
                        spriteId = (obj->subB->flags35B & 8) ? 0x2F : 0x2B;
                    else
                        spriteId = 0x2B;
                    set_slot_value(spriteId, -1);
                }
            }
            else if (obj->subA->unk4 <= 1)
            {
                switch (frames->cur)
                {
                case 0:
                    break;
                case 1:
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    if ((obj->flags246 & 0x1C) == 0xC)
                    {
                        obj_enter_stage4_slot(obj->subB, (((u8 *)&obj->unkFA)[1] >> 2) & 1);
                        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 2:
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    if ((obj->flags246 & 0x1C) == 0xC)
                    {
                        obj_enter_stage4_aux(obj->subB);
                        ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 4:
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    stageMode = obj->flags246 & 0x1C;
                    if (stageMode == 4)
                        pair_start_state_2e(obj);
                    else if (stageMode == 8)
                        sub_08035BAC(obj);
                    else
                        pair_start_state_10(obj);
                    break;
                case 3:
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    if ((obj->flags246 & 0x1C) == 0xC)
                        sub_08033E44(obj);
                    else
                        pair_start_state_1d(obj);
                    break;
                case 7:
                    obj->subB->unk239 = ((struct SubSprite294 *)obj->subB->unk294)->level20 = ((u8 *)&obj->unkFA)[1] >> 3;
                    sub_08034A70(obj);
                    break;
                }
            }
        }
    }
    advance_anim_frame(obj, obj->subB, ((struct PairFlagBits *)obj)->b4,
                       ((struct PairFlagBits *)obj)->b4 ? active : 0);
    if (!((struct PairFlagBits *)obj)->b4 && obj_test_mode(obj, 3))
        reset_slot_50(obj);
}

/* Puts the pair into follow mode: unless flags209 bit 6 is set, with B on frame entry 1 the pair's
 * offset becomes B's target in pixels (the speed along A's direction is worked out but unused).
 * Then sets flags20B bit 7, flags209 bit 5, bit 3 of both parts' flags358 and both parts' mode
 * to SUB_MODE_FOLLOW. */
void setup_obj_rates(struct SceneObj *obj)
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!(obj->flags209 & 0x40) && obj->subB->frames->cur == 1)
    {
        /* A's eight-way direction, turned around, as a 256-step angle */
        angle = (obj->subA->rate24 ^ 4) << 5;
        obj->offX = obj->subB->targetX / 256;
        obj->offY = obj->subB->targetY / 256;
        speed = obj->speed;
        vx = gSineTable[angle] * speed;
        if (vx < 0)
            vx = -vx;
        vy = gCosineTable[angle] * speed;
        if (vy < 0)
            vy = -vy;
    }
    ((struct Bit6Bits *)&obj->flags20B)->hi1 = 1;
    ((struct Bit5Bits *)&obj->flags209)->bit5 = 1;
    obj->subB->bit358_3 = obj->subA->bit358_3 = 1;
    obj->subB->unk4 = obj->subA->unk4 = SUB_MODE_FOLLOW;
}

extern u8 *gUnk_03000FC0;
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void advance_obj_motion(struct SubPart *sub, struct Entry **entries);
u8 obj_flags_2b5_07_set(struct SubPart *sub);
void obj_advance_motion(struct SubPart *sub);
void update_linked_pos(struct SubPart *sub, struct Entry **entries, u8 a, u8 b);
void pair_start_state_3b(struct SceneObj *obj);
void sub_08035988(struct SceneObj *obj);
void sub_0803908C(struct SceneObj *obj);
void pair_start_state_37(struct SceneObj *obj);
void set_sub_pair_state_49(struct SceneObj *obj);
void obj_enter_stage4_slot(struct SubPart *sub, u8 flag);
void sub_08036E28(struct SceneObj *obj);
void sub_08039A14(struct SceneObj *obj);
void sub_08038154(struct SceneObj *obj);
void sub_08039B70(struct SceneObj *obj);
void pair_start_state_3a(struct SceneObj *obj);
void init_sub_pair(struct SceneObj *obj);
void obj_enter_stage4_aux(struct SubPart *sub);
/* Picks the pair's next state. While B is in mode 0xD it moves along with the pair's entries and
   keeps its unk14 + unk18 level equal to A's. Once flags209 bit 5 is clear, B's current frame
   entry (1 or 2) and the pair's mode (flags246 bits 2-4) choose the next state; in modes 0 and 8
   it also depends on which hero leads (B's unk54) and on that hero's story flag (0x206/0x207 for
   entry 1, 0x20A/0x20B for entry 2). Any state picked sets A's flags351 bit 6. */
void dispatch_sub_state(struct SceneObj *obj)
{
    struct SubPart *follower;
    u32 pair_mode;

    if ((s16)obj->subB->unk4 == SUB_MODE_FOLLOW)
    {
        advance_obj_motion(obj->subB, obj->entries);
        if (!obj_flags_2b5_07_set(obj->subB))
            ((struct Bit5Bits *)&obj->flags209)->bit5 = 0;
        obj_advance_motion(obj->subB);
        update_linked_pos(obj->subB, obj->entries, 0, 0);
        follower = obj->subB;
        if (follower->unk14 + follower->unk18 != obj->subA->unk14 + obj->subA->unk18)
            follower->unk18 = obj->subA->unk14 + obj->subA->unk18 - follower->unk14;
    }
    if (obj->flags209 & 0x20)
        return;
    switch (obj->subB->frames->cur)
    {
    case 1:
        pair_mode = obj->flags246 & 0x1C;
        if (pair_mode == 0 || pair_mode == 8)
        {
            if (obj->subB->unk54 == 0)
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x206))
                {
                    pair_start_state_3b(obj);
                    break;
                }
            }
            else
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x207))
                {
                    sub_08035988(obj);
                    break;
                }
            }
            sub_0803908C(obj);
        }
        else if (pair_mode == 4)
            pair_start_state_37(obj);
        else if (pair_mode == 0x10)
            set_sub_pair_state_49(obj);
        else
            obj_enter_stage4_slot(obj->subB, (((u8 *)&obj->unkFA)[1] >> 2) & 1);
        break;
    case 2:
        pair_mode = obj->flags246 & 0x1C;
        if (pair_mode == 0)
        {
            if (obj->subB->unk54 == 0)
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x20A))
                    sub_08036E28(obj);
                else
                    sub_08039A14(obj);
            }
            else
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x20B))
                    sub_08038154(obj);
                else
                    sub_08039B70(obj);
            }
        }
        else if (pair_mode == 8)
            init_sub_pair(obj);
        else if (pair_mode == 4)
            pair_start_state_3a(obj);
        else if (pair_mode == 0x10)
            init_sub_pair(obj);
        else
            obj_enter_stage4_aux(obj->subB);
        break;
    default:
        return;
    }
    ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
}

/* SubPart + 0x358 bits 4-11: the next entry of the owner's motion queue (SceneObj.queue). */
struct SubQueueBits
{
    u8 filler0[0x358];
    u16 lo4 : 4;
    u16 index : 8;
    u16 hi4 : 4;
};

s32 obj_compare_depth(struct SubPart *a, struct SubPart *b);
u8 obj_tile_corners_check(struct SubPart *sub);
u8 objects_overlap(struct SubPart *sub, struct Entry *entry);
// Returns 1 if sub is blocked: by the map tiles at its corners, or by overlapping any entity in
// list A or in lists B1/B2 (which lie back to back in entries[]); 0 if it is free.
u8 overlaps_entry_lists(struct SceneObj *obj, struct SubPart *sub)
{
    struct Entry **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (obj_tile_corners_check(sub))
        return 1;
    if (obj->listAStart != 0)
    {
        entry = &obj->entries[obj->listAStart];
        for (countA = obj->listACount; countA != 0; countA--, entry++)
        {
            if (objects_overlap(sub, *entry))
                return 1;
        }
    }
    if (obj->listB1Start != 0)
        startB = obj->listB1Start;
    else if (obj->listB2Start != 0)
        startB = obj->listB2Start;
    else
        startB = 0;
    if (startB > 0)
    {
        entry = &obj->entries[startB];
        for (countB = obj->listB1Count + obj->listB2Count; countB != 0; countB--, entry++)
        {
            if (objects_overlap(sub, *entry))
                return 1;
        }
    }
    return 0;
}

extern const u16 gRomTestTable[];
extern const u16 gRomSlotTable[];
extern const u8 gRomSlotValue[];
extern const u8 gRomTileOfsA[];
extern const u8 gRomTileOfsB[];
u8 obj_test_mode(struct SceneObj *obj, u32 mode);
void reset_slot_50(struct SceneObj *obj);
void set_slot_value(u32 id, s32 value);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
// Advances part `part`'s animation one frame. When `animate` is set and the part has no busy flag, it
// steps past frames whose ROM slot test fails (the flag test in the sequence's table). A new frame
// copies its tiles into the part's OBJ VRAM bank and plays its sound; an unchanged frame that was
// stepped resets the slot.
void advance_anim_frame(struct SceneObj *obj, struct SubPart *sub, u32 part, u32 animate)
{
    struct FrameTable *frames;
    s8 *seq;
    s8 prevFrame;
    u8 advanced;
    u8 frameId;
    u16 slotFlag;
    u8 *gfx;
    const u8 *tileOfs;
    u32 frame;
    u8 sound;

    frames = sub->frames;
    seq = frames->tables[part][frames->set];
    if (seq[0] == -1)
        return;
    prevFrame = frames->cur;
    advanced = FALSE;
    if ((sub->flags2B5 & 0xF) == 0 && animate != 0 && obj_test_mode(obj, ((sub->flags352 >> 7) ^ 1) + 2)
        && test_flag(gUnk_03000FC0 + 0x38C, 0, gRomTestTable[sub->unk54 * 2 + part]))
    {
        do
        {
            frames->pos[part]++;
            frameId = seq[(s8)frames->pos[part]];
            if (seq[(s8)frames->pos[part]] == -1)
            {
                frames->pos[part] = 0;
                frameId = seq[0];
            }
            slotFlag = gRomSlotTable[sub->unk54 * 28 + part * 14 + (s8)frameId];
        } while (slotFlag != 0 && !test_flag(gUnk_03000FC0 + 0x38C, 0, slotFlag));
        advanced = TRUE;
    }
    frames->cur = seq[(s8)frames->pos[part]];
    if (frames->cur != prevFrame)
    {
        gfx = *(u8 **)(*(u8 **)((u8 *)obj + 0x1C) + 0x10);
        tileOfs = gRomTileOfsA;
        frame = sub->frames->cur;
        dma_copy_or_queue(*(u8 **)(gfx + 8) + (tileOfs[frame] << 5), (void *)(0x06010DC0 + (sub->unk54 << 10)),
            gRomTileOfsB[frame] << 5, 0x20, 0);
        if (advanced)
        {
            sound = gRomSlotValue[sub->unk54 * 28 + part * 14 + frames->cur];
            if (sound != 0)
                set_slot_value(sound, -1);
        }
    }
    else if (advanced)
    {
        reset_slot_50(obj);
    }
}

extern u8 gRomFacingTable[];
extern s16 gDirVectors[];
u32 arc_tan2(s32 x, s32 y);
/* Turns the follower part of a scene pair to face its leader, then fills the pair's motion queue with
   the leader's recent path: samples step back from the leader's target toward the follower, one per
   speed step (leadB picks which part leads). Does nothing unless flags208 bit 4 is set. */
void pair_turn_and_sample(struct SceneObj *pair, u32 leadB)
{
    struct SubPart *follower;
    struct SubPart *leader;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 x;
    s32 y;
    s32 stepX;
    s32 stepY;
    s32 dist;
    s32 covered;
    s32 count;
    s32 shift;
    s32 i;

    if (!(pair->flags208 & 0x10))
        return;
    pair->speed = (pair->flags246 & 0x1C) == 0x10 ? 0x1400 : 0x1000;
    ((struct Bits8 *)&pair->flags20B)->b2 = leadB;
    if (leadB == 0)
    {
        follower = pair->subB;
        leader = pair->subA;
    }
    else
    {
        leader = pair->subB;
        follower = pair->subA;
    }
    dx = leader->targetX - follower->targetX;
    dy = leader->targetY - follower->targetY;
    if (dx != 0 || dy != 0)
    {
        facing = gRomFacingTable[(arc_tan2((s16)-dy, (s16)dx) << 16) >> 28];
        follower->kind = facing << 5;
        if (((u32)(follower->flags214 << 29) >> 29) > 2)
            follower->rate24 = facing;
    }
    ((struct SubQueueBits *)follower)->index = 0xFF;
    ((struct Bits8 *)&follower->flags359)->b4 = 0;
    ((struct SubQueueBits *)leader)->index = 0;
    ((struct Bits8 *)&leader->flags359)->b4 = 0;
    x = leader->targetX;
    y = leader->targetY;
    stepX = gDirVectors[(follower->kind >> 5) * 2] / 4;
    stepY = gDirVectors[(follower->kind >> 5) * 2 + 1] / 4;
    dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    covered = 0;
    count = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(pair->speed, 0x40);
    shift = 0;
    if ((leader->flags26 & 0xC) == 0xC && (follower->flags26 & 0xC) == 0xC)
        shift = leader->slow353 != 0;
    ((struct SubQueueBits *)leader)->index = count >> shift;
    for (i = ((struct SubQueueBits *)leader)->index - 1; i >= 0; i--)
    {
        pair->queue[i].x = x;
        pair->queue[i].y = y;
        if (stepX != 0 || stepY != 0)
        {
            covered += 0x40;
            if (covered > dist)
                stepX = stepY = 0;
            x -= stepX;
            y -= stepY;
        }
    }
}

void queue_sub_motion(struct SceneObj *obj)
{
    struct SubPart *mover;
    struct SubPart *other;
    s32 dx;
    s32 dy;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;
    s32 count;

    if (!(obj->flags208 & 0x10))
        return;
    if (!(obj->flags20B & 4))
    {
        other = obj->subB;
        mover = obj->subA;
    }
    else
    {
        mover = obj->subB;
        other = obj->subA;
    }
    if (other->flags2B5 & 7)
        return;
    if ((obj->flags20B & 8) || mover->targetX != mover->curX || mover->targetY != mover->curY
        || obj_compare_depth(mover, other) < 0)
    {
        dx = mover->targetX - mover->curX;
        dy = mover->targetY - mover->curY;
        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -0x40;
        }
        else
        {
            stepX = 0x40;
        }
        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -0x40;
        }
        else
        {
            stepY = 0x40;
        }
        x = mover->curX;
        y = mover->curY;
        for (count = ((s16)mover->unk23E >> mover->slow353) / 64; count != 0; count--)
        {
            x += stepX;
            y += stepY;
            if (stepX > 0)
            {
                if (x >= mover->targetX)
                    stepX = 0;
            }
            else if (stepX < 0)
            {
                if (x <= mover->targetX)
                    stepX = 0;
            }
            if (stepY > 0)
            {
                if (y >= mover->targetY)
                    stepY = 0;
            }
            else if (stepY < 0)
            {
                if (y <= mover->targetY)
                    stepY = 0;
            }
            obj->queue[((struct SubQueueBits *)mover)->index].x = x;
            do
            {
                obj->queue[((struct SubQueueBits *)mover)->index].y = y;
            } while (0);
            ((struct SubQueueBits *)mover)->index++;
        }
        ((struct Bits8 *)&mover->flags359)->b4 = 1;
        ((struct Bits8 *)&obj->flags20B)->b3 = 0;
    }
    else
    {
        ((struct Bits8 *)&mover->flags359)->b4 = 0;
    }
}

void contacts_obj_start_move(void *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z, s32 speedOrFrames);
void pair_turn_and_sample(struct SceneObj *obj, u32 mode);
/* Keeps the follower (subB) at the spot one spacing behind the anchor (subA), in the direction the anchor
 * faces. With allowMove, a follower more than a pixel off that spot starts a move to it instead of
 * snapping there. */
void follow_anchor(struct SceneObj *obj, u32 allowMove)
{
    struct SubPart *follower;
    struct SubPart *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (obj->flags208 & 0x10)
        return;
    follower = obj->subB;
    anchor = obj->subA;
    {
        struct Bits8 *bits = (struct Bits8 *)&anchor->flags20C;

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    {
        struct Bits8 *bits = (struct Bits8 *)&follower->flags20C;

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    spotX = anchor->targetX;
    spotY = anchor->targetY;
    spotAngle = (anchor->rate24 ^ 4) << 5;
    spacing = obj->speed;
    spotX += gSineTable[spotAngle] * spacing / 0x4000;
    spotY -= gCosineTable[spotAngle] * spacing / 0x4000;
    if ((obj->flags246 & 0x1C) == 0)
        ((struct Bits8 *)&obj->flags208)->b0 = 1;
    else
        ((struct Bits8 *)&obj->flags208)->b0 = 0;
    if (allowMove == 0
        && (spotX >= follower->targetX + 0x100 || spotX <= follower->targetX - 0x100
            || spotY >= follower->targetY + 0x100 || spotY <= follower->targetY - 0x100))
    {
        contacts_obj_start_move(follower, 1, 0, spotX / 256, spotY / 256, 0, follower->unk23E);
        ((struct Bits8 *)&follower->flags2B6)->b7 = 1;
        ((struct Bits8 *)&follower->flags2B6)->b6 = 1;
        ((struct Bits8 *)&anchor->flags351)->b6 = 1;
        obj->action12A = 3;
    }
    else
    {
        follower->targetX = follower->curX = spotX;
        follower->targetY = follower->curY = spotY;
        follower->unk14 = follower->unk3C = anchor->unk14;
        follower->unk18 = follower->unk40 = anchor->unk18;
        anchor->unk242 = 0;
        anchor->unk244 = 0;
        ((struct Bits8 *)&obj->flags208)->b4 = 1;
        pair_turn_and_sample(obj, 0);
    }
}

/* Looks at the map tile at the edge of part A in the direction it faces (the top 3 bits of
 * SubPart.kind, 8 ways; diagonals never match): with mode 0 says whether that tile's kind is 0x18,
 * otherwise whether it is 0x28 or 0x38. Positions are 24.8 fixed point, tiles 16 px (0x1000). */
u32 anchor_tile_matches(struct SceneObj *obj, u32 mode)
{
    struct SubPart *anchor;
    s32 facing;
    s32 x;
    s32 y;
    s32 roundX;
    s32 roundY;
    u8 *map;
    u8 *tile;
    u32 tileKind;
    s32 tileX;
    s32 tileY;

    anchor = obj->subA;
    facing = anchor->kind >> 5;
    if (((u8)(facing ^ 1) & 1) == 0) {
        return 0;
    }
    x = anchor->curX;
    y = anchor->curY;
    switch (facing) {
    case 0:
        y += 0x100;
        break;
    case 2:
        x -= anchor->halfW278 >> 1;
        break;
    case 4:
        y -= anchor->halfH27C;
        break;
    case 6:
        x += -0x100;
        x += anchor->halfW278 >> 1;
        break;
    }
    map = obj->map;
    roundX = x;
    if (roundX < 0) {
        roundX += 0xFFF;
    }
    tileX = (roundX << 4) >> 16;
    roundY = y;
    if (roundY < 0) {
        roundY += 0xFFF;
    }
    tileY = (roundY << 4) >> 16;
    tile = tile_ptr_at(map, tileX, tileY);
    if (mode == 0) {
        if ((*tile & TILE_KIND_MASK) == 0x18) {
            return 1;
        }
    } else {
        tileKind = *tile & TILE_KIND_MASK;
        if (tileKind == 0x28) {
            return 1;
        }
        if (tileKind == 0x38) {
            return 1;
        }
    }
    return 0;
}

/* Only while flags208 bit 4 is set: leaves pair modes 0x14-0x1C first, stores the new mode flags, clears
   bits 5-7 of both parts' flags20C and restarts part B's animation. */
void set_sub_pair_mode(struct SceneObj *obj, u8 a, u8 b, u8 c)
{
    u32 pair_mode;

    if (obj->flags208 & 0x10)
    {
        pair_mode = obj->flags246 & 0x1C;
        if (pair_mode == 0x14 || pair_mode == 0x18 || pair_mode == 0x1C)
            pair_set_mode(obj, 0, 0);
        /* Clear bit 4, put a in bit 6 and c in bit 7, set bit 0; b goes to bit 1 of flags20B. */
        {
            struct Bits8H *f = (struct Bits8H *)&obj->flags208;

            f->b4 = 0;
            f->b6 = a;
            f->b7 = c;
            f->b0 = 1;
        }
        ((struct Bits8H *)&obj->flags20B)->b1 = b;
        {
            struct Bits8 *bits = (struct Bits8 *)&obj->subA->flags20C;

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        {
            struct Bits8 *bits = (struct Bits8 *)&obj->subB->flags20C;

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        ((struct SubSprite294 *)obj->subB->unk294)->level20 = 0x10;
        obj->subB->frames->unk14 = obj->subB->frames->pos[0];
        obj->subB->frames->pos[0] = 0;
        advance_anim_frame(obj, obj->subB, 0, 0);
    }
}

void obj_set_or_add_pos(void *obj, s32 x, s32 y, s32 z, u32 copy, u32 add);
/*
 * Swaps the pair's two parts. With mode 0 each part starts gliding to the other's target, at a speed
 * of 0x200 shifted by the pair's faBit10 bit; otherwise each part is set straight onto the other's
 * position. Then the pair's lead is updated, as the flags say.
 */
void swap_sub_pair(struct SceneObj *obj, s32 mode)
{
    u32 copyPos = 1;

    pair_shift_advance(obj, 1);
    ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
    ((struct Bit6Bits *)&obj->subB->flags351)->bit6 = 1;
    {
        struct SubPart *a = obj->subA;
        struct SubPart *b = obj->subB;

        ((struct Bit6Bits *)&b->flags20D)->bit6 = 1;
        ((struct Bit6Bits *)&a->flags20D)->bit6 = 1;
    }
    if (mode == 0)
    {
        ((struct Bit3Bits *)&obj->subA->flags214)->lo3 = 2;
        ((struct Bit3Bits *)&obj->subB->flags214)->lo3 = 2;
        contacts_obj_start_move(obj->subA, 1, 0, obj->subB->targetX / 256, obj->subB->targetY / 256, 0, (u16)(0x200 >> ((struct PairFlagBits32 *)obj)->faBit10));
        ((struct Bits8 *)&obj->subA->flags2B6)->b6 = 1;
        ((struct Bits8 *)&obj->subA->flags2B6)->b7 = 1;
        contacts_obj_start_move(obj->subB, 1, 0, obj->subA->targetX / 256, obj->subA->targetY / 256, 0, (u16)(0x200 >> ((struct PairFlagBits32 *)obj)->faBit10));
        ((struct Bits8 *)&obj->subB->flags2B6)->b6 = 1;
        ((struct Bits8 *)&obj->subB->flags2B6)->b7 = 1;
        ((struct Mid4Bits *)&obj->flags209)->mid4 = 1;
    }
    else
    {
        s32 x = obj->subA->targetX;
        s32 y = obj->subA->targetY;
        s32 z = obj->subA->unk14;

        obj_set_or_add_pos(obj->subA, obj->subB->targetX, obj->subB->targetY, obj->subB->unk14, copyPos, 0);
        obj_set_or_add_pos(obj->subB, x, y, z, copyPos, 0);
    }
    ((struct PairFlagBits32 *)obj)->f8bit7 = ((struct PairFlagBits32 *)obj)->f8bit6;
    if ((obj->flagsF8 & 0x40) && ((struct PairFlagBits32 *)obj)->faMid5 == ((struct PairFlagBits *)obj)->lead)
    {
        ((struct PairFlagBits32 *)obj)->f8bit6 = 0;
        ((struct PairFlagBits32 *)obj)->faMid5 ^= 1;
    }
    ((struct PairFlagBits *)obj)->b4 = 0;
    ((struct PairFlagBits *)obj)->b6 = 1;
    ((struct Bits8 *)&obj->flags209)->b0 = 1;
}

extern u8 *gEffectState;
/* Hands the lead of a pair of sub-parts over to the other one: flips the lead bit, points subA at
   the new leader and subB at the follower, swaps their mid8 fields, gives them their animation
   frames (1 for the leader, 2 for the follower) and snaps both to their targets. The lead is also
   published to the effect state. */
void select_sub_pair(struct SceneObj *obj)
{
    u32 savedMid8;
    u8 *effectState;

    ((struct PairFlagBits32 *)obj)->lead ^= 1;
    ((struct Bits8 *)&obj->flags209)->b0 = 0;
    ((struct PairFlagBits *)obj)->b4 = 1;
    ((struct PairFlagBits *)obj)->b6 = 0;
    ((struct PairFlagBits32 *)obj)->f8bit6 = ((struct PairFlagBits32 *)obj)->f8bit7;
    effectState = gEffectState;
    *(u32 *)(effectState + 0x528) = ((struct PairFlagBits32 *)obj)->lead;
    *(u32 *)(effectState + 0x530) = (u32)(obj->unkFA << 22) >> 27;
    obj->subA = (struct SubPart *)obj->entries[((struct PairFlagBits32 *)obj)->lead];
    obj->subB = (struct SubPart *)obj->entries[((struct PairFlagBits32 *)obj)->lead ^ 1];
    obj->subA->frames->unk4 = 1;
    obj->subA->frames->unk6 = 0x100;
    obj->subB->frames->unk4 = 2;
    obj->subB->frames->unk6 = 0x200;
    savedMid8 = ((struct SubPartBits358 *)obj->subA)->mid8;
    ((struct SubPartBits358 *)obj->subA)->mid8 = ((struct SubPartBits358 *)obj->subB)->mid8;
    ((struct SubPartBits358 *)obj->subB)->mid8 = savedMid8;
    ((struct Bits8 *)&obj->subA->flags352)->b7 = 1;
    ((struct Bits8 *)&obj->subB->flags352)->b7 = 0;
    {
        struct SubPart *first = obj->subA;
        struct SubPart *second = obj->subB;

        ((struct Bits8 *)&second->flags2B6)->b7 = 0;
        ((struct Bits8 *)&second->flags2B6)->b6 = 0;
        ((struct Bits8 *)&first->flags2B6)->b7 = 0;
        ((struct Bits8 *)&first->flags2B6)->b6 = 0;
    }
    ((struct Bit3Bits *)&obj->subA->flags214)->lo3 = 3;
    ((struct Bit3Bits *)&obj->subB->flags214)->lo3 = 3;
    obj->subA->curX = obj->subA->targetX;
    obj->subA->curY = obj->subA->targetY;
    obj->subB->curX = obj->subB->targetX;
    obj->subB->curY = obj->subB->targetY;
    ((struct Bits8 *)&obj->subA->flags351)->b6 = 0;
    ((struct Bits8 *)&obj->subB->flags351)->b6 = 0;
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, 1, 0);
    obj->unkE8 = obj->unkEC = 0;
}

// Steps A's state slots and animation and marks both members (flags351 bit 6). Once all of
// state2D8's low five bits are set it brings the camera onto the pair and goes to action 4:
// with mode 0 it pans the camera to centre on B, above the floor B stands on (entry
// B->unk238, or B's own unk14) less the sel28D/sel28F margin; otherwise the camera follows the
// other member (unkFA bits 5-9, ^ 1). Until then it sets object mode 2 (step 0x10 with mode 0,
// else 1), clears A's flags20D bits 3 and 6, sets flagsF9 bit 5 and goes to action 0x11.
void start_sub_pair_step(struct SceneObj *obj, s32 mode)
{
    s32 camX;
    s32 camY;

    pair_shift_advance(obj, 1);
    ((struct Bit6Bits *)&obj->subA->flags351)->bit6 = 1;
    ((struct Bit6Bits *)&obj->subB->flags351)->bit6 = 1;
    if ((obj->state2D8 & 0x1F) == 0x1F)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (obj->subB->unk238 != -1)
            {
                struct Entry *standOn = obj->entries[obj->subB->unk238];

                floor = standOn->e14 + standOn->e18;
            }
            else
            {
                floor = obj->subB->unk14;
            }
            camX = obj->subB->targetX / 256 - SCREEN_WIDTH / 2;
            camY = (obj->subB->targetY - floor) / 256;
            if (obj->subB->unk25C != -1)
                margin = &obj->sel28D;
            else
                margin = &obj->sel28F;
            sprites_obj_set_move_target(obj, 1, 0, camX, camY - *margin, 0xC00);
        }
        else
        {
            camera_track_entity(obj, ((u32)(obj->unkFA << 22) >> 27) ^ 1, 0);
        }
        obj->action12A = 4;
    }
    else
    {
        u32 step = 1;

        if (mode == 0)
            step = 0x10;
        set_object_mode(obj, 2, step, 0, 0xFFFF, 0xFFFF);
        ((struct Bit3Bits *)&obj->subA->flags20D)->bit3 = 0;
        ((struct Bit6Bits *)&obj->subA->flags20D)->bit6 = 0;
        ((struct Bit5Bits *)&obj->flagsF9)->bit5 = 1;
        obj->action12A = 0x11;
    }
}
