#include "global.h"

struct HalfBit6
{
    u16 lo : 6;
    u16 bit6 : 1;
    u16 hi : 9;
};

struct PairFrames
{
    u8 count;
    u8 filler1;
    u8 frame;
    u8 filler3;
    u16 keys4;
    u8 filler6[0x10 - 0x6];
    u8 cnt10;
    u8 cnt11;
    u8 filler12[0x16 - 0x12];
    u8 lo16 : 7;
    u8 bit16_7 : 1;
};

struct PairSprite
{
    s16 posX;
    s16 posY;
    u8 filler4[2];
    u16 half6;
    u8 filler8[0x12 - 0x8];
    u8 flags12;
    u8 filler13[0x21 - 0x13];
    u8 byte21;
    u8 filler22;
    u8 byte23;
};

struct PairCtl
{
    u16 half0;
    u16 half2;
    u8 filler4[0x12 - 0x4];
    u8 byte12;
    u8 filler13[0x21 - 0x13];
    u8 byte21;
};

struct PairMethod
{
    s16 thisOffset;
    u16 filler2;
    void (*fn)(void *self, u32 arg);
};

struct PairVtbl
{
    u8 filler0[0x38];
    struct PairMethod step38;
};

struct PairSub
{
    u8 filler0[2];
    u8 byte2;
    u8 filler3;
    u16 state;
    u8 filler6[0x0C - 0x06];
    s32 posX0C;
    s32 posY10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 lo3_24 : 3;
    u8 hi24 : 5;
    u8 filler25;
    u8 b0_26 : 1;
    u8 b1_26 : 1;
    u8 hi26 : 6;
    u8 filler27[0x40 - 0x27];
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 group54;
    u8 filler55[0x20D - 0x55];
    u8 lo3_20D : 3;
    u8 b3_20D : 1;
    u8 b4_20D : 1;
    u8 b5_20D : 1;
    u8 b6_20D : 1;
    u8 b7_20D : 1;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211[0x214 - 0x211];
    u8 stateWord214;
    u8 filler215[0x218 - 0x215];
    u16 half218;
    u8 filler21A[0x230 - 0x21A];
    s32 unk230;
    s32 unk234;
    s8 field238;
    u8 filler239[0x23B - 0x239];
    u8 field23B;
    u8 filler23C[0x258 - 0x23C];
    s32 unk258;
    u8 filler25C[0x25C - 0x25C];
    s32 unk25C;
    u8 filler260[0x283 - 0x260];
    u8 byte283;
    u8 filler284[0x294 - 0x284];
    struct PairSprite *sprite;
    u8 filler298[0x2B4 - 0x298];
    s8 field2B4;
    u8 filler2B5[0x338 - 0x2B5];
    struct PairVtbl *vt338;
    u8 filler33C[0x344 - 0x33C];
    union
    {
        s8 kind;
        struct PairSub *ptr;
    } f344;
    u8 filler348[0x351 - 0x348];
    u8 flags351;
    u8 mode352;
    u8 filler353[0x355 - 0x353];
    s8 field355;
    u8 filler356[0x358 - 0x356];
    u8 ringFlags358;
    u8 field359;
    u8 filler35A[0x35B - 0x35A];
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct PairFrames *frames;
    struct PairCtl *ctl36C;
    u8 filler370[0x388 - 0x370];
    struct PairSub *partner388;
};

struct Bits35B
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bits352
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteBit4
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bit0Only
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct StateLo3
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct ModeBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PairObj
{
    u8 filler0[0x28];
    void *entries[32];
    void *oamA8;
    u8 filler0AC[0xD0 - 0xAC];
    u16 *keysD0;
    u8 filler0D4[0xFA - 0xD4];
    u8 maskFA;
    u8 fieldFB;
    u8 filler0FC[0x10B - 0xFC];
    u8 field10B;
    u8 filler10C[0x12A - 0x10C];
    u8 byte12A;
    u8 filler12B[0x200 - 0x12B];
    struct PairSub *subA;
    struct PairSub *subB;
    u8 flags208;
    u8 filler209;
    u16 half20A;
    u8 filler20C[0x246 - 0x20C];
    u8 byte246;
    u8 filler247[0x28D - 0x247];
    u8 byte28D;
    u8 filler28E;
    u8 byte28F;
    u8 byte290;
    u8 flags291;
    u16 half292;
    u8 filler294[0x2A8 - 0x294];
    u8 flags2a8;
    u8 flags2a9;
    u8 filler2AA[0x304 - 0x2AA];
    void *map304;
    u8 filler308[0x31C - 0x308];
    void **slotRef31C;
};

struct Bits208
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct MaskBits
{
    u8 lo4 : 4;
    u8 hi4 : 4;
};

struct TileSrc
{
    u8 filler0[8];
    u8 *base;
};

struct TileCtxX
{
    u8 filler0[0x10];
    struct TileSrc *src;
};

struct TileCtx
{
    u8 filler0[0x1C];
    struct TileCtxX *x;
};

struct Flags2A9
{
    u8 lo2 : 2;
    u8 st : 3;
    u8 rest : 3;
};

/* PairObj.flags2a8 as bits at their own offset: the entry index of the unit's source and whether to
 * use that entry's f344.ptr instead */
struct PairFlagBits2A8
{
    u8 filler0[0x2A8];
    u8 srcIdx : 5;
    u8 srcLinked : 1;
    u8 hi : 2;
};

struct CtlBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Flags291
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mid : 3;
    u8 rest : 2;
};

void pair_kind8_step(void *obj, u32 arg, u32 flag);
void pair_set_mode(struct PairObj *obj, u32 mode, u32 flag);
void sound_stop_song(u32 song);
void obj_start_state(void *sub);
void obj_enter_stage3_unlink(void *sub);
void advance_obj_motion(void *sub, void *entries);
s32 obj_link_index(u32 idx);
void layer3_entries_by_attr(void *map, u16 attr);
void set_slot_value(u32 id, s32 value);
void advance_anim_frame(void *obj, void *sub, u32 a, u32 b);
void obj_shift_state_slots(void *sub);
void update_pair_facing(void *obj, u32 a, u32 b);
void obj_set_id(void *sub, u32 id);
void motion_obj_set_move_target(void *obj, u32 a, s32 b, s32 c);
void attach_sprite_mode(void *obj, u32 a, u32 b);
void obj_stop_motion(void *obj);
void sprites_obj_set_move_target(void *obj, u32 a, u32 b, s32 c, s32 d, u32 e);
void set_flag_2_2(void *obj);
void set_slot_fields(u32 idx, u32 level, u32 period);
void sprites_obj_step_move(void *obj);
u16 obj_has_pending_bits(void *obj);
void obj_reset_move_state(void *sub);
void obj_finish_move_step(void *sub);
void release_unit(void *obj, void *sub);
void init_sub_unit_table(void *obj, void *sub);
void setup_unit_move(void *obj, void *sub);
void setup_pair_move_58(void *obj);
void set_unit_table_flags(void *obj, void *sub);
void update_obj_gfx_state(void *obj);
void unlink_d54(void *ctl);
void setup_sub_unit(struct PairObj *obj, struct PairSub *unit);
void obj_load_record(void *rec, u32 a, u32 b, u32 c, u32 d);
void child_forward_obj_step_motion(void *sub, void *entries);
void step_pair_member(struct PairObj *obj, struct PairSub *sub);
void update_sub_pair_d6ec(struct PairObj *obj);
extern const u8 gUnk_083A1538[];
extern const u16 gUnk_083A1544[];
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void obj_scan_contacts(void *sub, void *contacts, s32 range);
s32 obj_probe_ledge(void *sub);
extern const u8 gRomTileOfsA[];
extern const u8 gRomTileOfsB[];
extern const u8 gEntryValueRemap[];
void select_sub_pair(void *obj);
void pair_turn_and_sample(void *obj, u32 mode);
u32 obj_flags_2b5_07_set(void *obj);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
extern u32 gUnk_03000FC0;

/* Sets both sub-objects of the pair (subA and subB) to state 0xB2. */
void set_sub_pair_state_b2(struct PairObj *obj)
{
    struct PairSub *b = obj->subB;
    struct PairSub *a = obj->subA;
    a->state = 0xB2;
    b->state = 0xB2;
}

/* 1 when subA's kind byte (union f344) is 0x1C or 0x15, otherwise 0. Script condition 8 tests it. */
u32 sub_0803C454(struct PairObj *pair)
{
    u32 hit = 0;
    s8 kind = pair->subA->f344.kind;
    if (kind == 0x1C || kind == 0x15)
    {
        hit = 1;
    }
    return hit;
}

/* Returns 1 while the sub-pair's subA is in state 0x2A or 0x2B (busy). Otherwise clears bits 7 and 8
 * (mask ~0x180) of the pair's halfword at +0x20A and returns 0. */
u32 sub_0803C47C(struct PairObj *obj)
{
    u16 *flags;
    s32 mask = ~0x180;
    if ((u16)(obj->subA->state - 0x2A) <= 1)
        return 1;
    flags = (u16 *)((u8 *)obj + 0x20A);
    *flags = mask & *flags;
    return 0;
}

/* Returns 1 while sub A is in state 0x27 or 0x28 (the pair is busy). Once it has left, clears bits 7 and 8
 * of the pair's half20A flags and returns 0. */
u32 sub_0803C4B4(struct PairObj *pair)
{
    u16 *flags;
    s32 mask = ~0x180;
    if ((u16)(pair->subA->state - 0x27) <= 1)
        return 1;
    flags = &pair->half20A;
    *flags = mask & *flags;
    return 0;
}

/* 1 while the pair is mid-jump: subA's state is in 0x10-0x18 (B jumps onto A) or
 * 0x1D-0x21 (B jumps over to A's spot), otherwise 0. */
u32 sub_0803C4EC(struct PairObj *pair)
{
    u16 state = pair->subA->state;
    if ((u16)(state - 0x10) <= 8)
    {
        return 1;
    }
    if ((u16)(state - 0x1D) > 4)
    {
        return 0;
    }
    return 1;
}

/* Returns 1 when either sub of the pair has a state above 12, 0 when both are at 12 or below. */
u32 sub_0803C51C(struct PairObj *pair)
{
    if ((s16)pair->subA->state > 12)
    {
        return 1;
    }
    if ((s16)pair->subB->state > 12)
    {
        return 1;
    }
    return 0;
}

/* Script command 172: runs pair_kind8_step for the pair's phase with snapStuck set. */
void call_faf8_pair(struct PairObj *pair, u32 phase)
{
    pair_kind8_step(pair, phase, 1);
}

/* Returns the story stage (0-3) from the game flags: 3 if flag 0x205 is set, 2 if flag 0x204 is set,
   otherwise 1 if flag 0x203 is set and 0 if not. */
u32 test_flag_stage(void)
{
    u32 stage;
    if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x205) == 0)
    {
        if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x204) == 0)
        {
            stage = test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x203) != 0;
        }
        else
        {
            stage = 2;
        }
    }
    else
    {
        stage = 3;
    }
    return stage;
}

/* Advances both sub-parts' motion. When neither is still moving, it picks the new leader and
   samples the follower's trail. */
void refresh_sub_pair_lists(struct PairObj *obj)
{
    advance_obj_motion(obj->subA, obj->entries);
    advance_obj_motion(obj->subB, obj->entries);
    if ((u8)obj_flags_2b5_07_set(obj->subA) == 0)
    {
        if ((u8)obj_flags_2b5_07_set(obj->subB) == 0)
        {
            select_sub_pair(obj);
            pair_turn_and_sample(obj, 0);
        }
    }
}

/* Sets bit 3 of the pair object's flags208 to value (0 or 1). */
void set_flags_208_bit3(struct PairObj *obj, u32 value)
{
    ((struct Bits208 *)&obj->flags208)->bit3 = value;
}

/* Stops the songs of the paired sound slots: 0x157/0x87 (the song pair chosen by broIndex) and 0xDB/0xDA. 0xDA is stopped twice, as in the original. */
void reset_pair_slots(void)
{
    sound_stop_song(0x157);
    sound_stop_song(0x87);
    sound_stop_song(0xDB);
    sound_stop_song(0xDA);
    sound_stop_song(0xDA);
}

/* Moves the pair's subA on from its current state: states 5-9 start that state's routine,
 * states 10-12 enter the unlink stage. */
void advance_sub_a_state(struct PairObj *obj)
{
    struct PairSub *sub = obj->subA;
    u16 state = sub->state;
    if ((u16)(state - 5) <= 4)
    {
        obj_start_state(sub);
    }
    else if ((u16)(state - 0xA) <= 2)
    {
        obj_enter_stage3_unlink(sub);
    }
}

/* Reads one of the pair's two counters for entry idx. Bit 7 of mode352 picks the counter (cnt10 or cnt11,
 * the bytes at frames + 0x10), and the value is run through gEntryValueRemap when that bit is set, when
 * flags208 bit 4 is clear, or when the frame count is 0xA. */
u32 entry_table_value(struct PairObj *obj, u32 idx)
{
    struct PairSub *entry = obj->entries[idx];
    struct PairFrames *frames = entry->frames;
    u32 mode = entry->mode352;
    u32 index = (mode >> 7) ^ 1;
    u8 *counters = (u8 *)frames + 0x10;
    u8 value = counters[index];
    u32 flag = 0x80;
    flag &= mode;
    if (flag != 0 || (obj->flags208 & 0x10) == 0 || frames->count == 0xA)
        value = gEntryValueRemap[value];
    return value;
}

/* Updates the pair's sub-objects selected by subMask (bit 0: subA, bit 1: subB): shifts each one's
 * state slots, then advances its animation frame. subB's part index is bit 4 of obj->flags208. */
void shift_and_advance_pair_subs(struct PairObj *obj, u32 subMask)
{
    if ((subMask & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((subMask & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Steps the frame animation of the pair's units picked by unitMask: bit 0 for subA, bit 1 for subB.
 * Each unit's frame counter (cnt10 / cnt11) is reset, then its animation is advanced. */
void advance_pair_frames(struct PairObj *obj, u32 unitMask)
{
    if ((unitMask & 1) != 0)
    {
        obj->subA->frames->cnt10 = 0;
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((unitMask & 2) != 0)
    {
        obj->subB->frames->cnt11 = 0;
        advance_anim_frame(obj, obj->subB, (((u32)obj->flags208 << 27) >> 31), 0);
    }
}

/* Queues the DMA of the current animation frame's tiles into OBJ VRAM. The frame's first tile comes
 * from gRomTileOfsA and its tile count from gRomTileOfsB; the tiles go to the sub's bank at
 * 0x06010DC0 + group54 * 0x400. */
void dma_tile_frame(struct TileCtx *ctx, struct PairSub *sub)
{
    struct TileSrc *tileSrc = ctx->x->src;
    const u8 *firstTileOfs = gRomTileOfsA;
    u32 frame = sub->frames->frame;
    u8 *src = tileSrc->base + (firstTileOfs[frame] << 5);
    u32 dst = 0x06010DC0 + (sub->group54 << 10);
    dma_copy_or_queue(src, (void *)dst, gRomTileOfsB[frame] << 5, 0x20, 0);
}

/* Marks the link slot for entry idx as used in the low nibble of obj->maskFA. The first time a slot
 * is marked, its layer-3 entries are loaded and slot 0x53 is set. Slots that are already marked, and
 * entries with no link slot, do nothing. */
void mark_link_entry(struct PairObj *obj, u32 idx)
{
    struct LinkBits { u8 low : 4; u8 high : 4; } __attribute__((packed));
    s32 linkIdx = obj_link_index(idx);
    if (linkIdx >= 0)
    {
        struct LinkBits *linkMask = (struct LinkBits *)&obj->maskFA;
        u32 used = linkMask->low;
        u32 bit = 1 << linkIdx;
        if ((used & bit) == 0)
        {
            u32 value;
            layer3_entries_by_attr(obj->map304, (u16)linkIdx);
            value = linkMask->low;
            value |= bit;
            linkMask->low = value;
            set_slot_value(0x53, -1);
        }
    }
}

/* For a sub of the pair with flags35B bit 4 set: scans its contacts from the pair's own box (at
 * +0x30, the height field10B - 2) and, when a ledge is found, sets bit 0 of its frame flags
 * (lo16), unless its frame count is 7. */
void scan_ledge_contact(struct PairObj *pair, struct PairSub *sub)
{
    if ((sub->flags35B & 0x10) != 0)
    {
        obj_scan_contacts(sub, (u8 *)pair + 0x30, pair->field10B - 2);
        if ((u8)obj_probe_ledge(sub) != 0)
        {
            struct PairFrames *frames = sub->frames;
            if (frames->count != 7)
            {
                frames->lo16 |= 1;
            }
        }
    }
}

/* Sets the pair's mode with flag 1 (copy the sub-unit stats when they overlap). */
void call_9a20_pair(struct PairObj *obj, u32 mode)
{
    pair_set_mode(obj, mode, 1);
}

/* Starts (flag set) or stops the pair's sub action. Both subs are marked; when started, the unit picked
   by the pair's flags is set up for the action its mode bits name (move, hold or stop) and, if flag
   0x40 is set, the pair's sprites move to subB's spot, offset by the screen centre (0x78). Stopping
   clears the sprite state; either way byte12A gets 10. */
void set_sub_pair_action(struct PairObj *obj, u32 unused, u32 flag)
{
    struct Flags291 *bits;
    struct PairSub *a;
    struct PairSub *b;
    struct PairSub *unit;
    struct PairSub *src;
    struct PairSub *e;
    struct PairSprite *sprite;
    struct PairCtl *ctl;
    u8 active;
    u32 flags;
    u32 kind;
    u32 phase;
    s32 srcX;
    s32 srcY;
    s32 refY;
    s32 xfix;
    s32 yfix;
    s32 offX;
    s32 offY;
    u8 *ofs;

    active = flag;
    bits = (struct Flags291 *)&obj->flags291;
    bits->b0 = 1;
    obj->half292 = 0;
    obj->byte290 = 0xFE;
    bits->mid = 2;
    bits->b2 = active;
    a = obj->subA;
    b = obj->subB;
    ((struct HalfBit6 *)&b->flags351)->bit6 = 1;
    ((struct HalfBit6 *)&a->flags351)->bit6 = 1;
    set_slot_fields(0, 0, 0x10);
    if (active != 0)
    {
        set_flag_2_2(*obj->slotRef31C);
        flags = obj->flags2a9;
        if ((flags & 0x1C) != 0)
        {
            unit = obj->entries[(flags << 26) >> 31];
            src = obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx];
            if ((obj->flags2a8 & 0x20) != 0)
            {
                src = src->f344.ptr;
            }
            srcX = src->sprite->posX;
            srcY = src->sprite->posY;
            switch ((flags << 27) >> 29)
            {
            case 1:
            case 5:
                motion_obj_set_move_target(unit, 0x10, -1, -1);
                attach_sprite_mode(unit, 0, 0);
                ctl = unit->ctl36C;
                ((struct CtlBits12 *)&ctl->byte12)->mode = 2;
                if (unit->half218 == 0x1001 || unit->half218 == 0x1028 || unit->half218 == 0x1002)
                {
                    sprite = unit->sprite;
                    kind = sprite->byte21;
                    phase = kind % 5;
                    obj_load_record(sprite, (u8)phase + 5, 0, 0, 0);
                }
                goto offs;
            case 2:
                attach_sprite_mode(unit, 0, 1);
offs:
                unit->ctl36C->half0 = srcX + 1;
                unit->ctl36C->half2 = srcY - src->byte283 + 2;
                break;
            case 4:
                attach_sprite_mode(unit, 1, 0);
                break;
            case 3:
                obj_stop_motion(unit);
                motion_obj_set_move_target(unit, 0x10, -1, -1);
                attach_sprite_mode(unit, 1, 0);
                break;
            }
        }
        if ((obj->flags2a9 & 0x40) != 0)
        {
            if (obj->subB->field238 != -1)
            {
                e = obj->entries[obj->subB->field238];
                refY = e->unk14 + e->unk18;
            }
            else
            {
                refY = obj->subB->unk14;
            }
            xfix = obj->subB->posX0C;
            if (xfix < 0)
            {
                xfix += 0xFF;
            }
            offX = (xfix >> 8) - 0x78;
            yfix = obj->subB->posY10 - refY;
            if (yfix < 0)
            {
                yfix += 0xFF;
            }
            offY = yfix >> 8;
            if (obj->subB->unk25C != -1)
            {
                ofs = &obj->byte28D;
            }
            else
            {
                ofs = &obj->byte28F;
            }
            sprites_obj_set_move_target(obj, 1, 0, offX, offY - *ofs, 0xC00);
        }
    }
    else
    {
        ((struct Flags2A9 *)&obj->flags2a9)->st = 0;
    }
    obj->byte12A = 0xA;
}

/* Runs one frame of a pair's move: while the pair is in its move state (flags2a9 bit 6) it steps
   the move; a move that ends (byte290 == -2) follows the source's state (2-4 wait, 1, 3, 5 chase the
   source's sprite) and then, when it is done (byte290 == -1), starts the next unit or releases it
   by the source's frame count. Otherwise it updates the pair's graphics and counts down. */
void update_obj_pair_anim(struct PairObj *obj)
{
    struct Bits2A9 { u8 lo6 : 6; u8 bit6 : 1; u8 bit7 : 1; };
    struct PairFlagBits2A9 { u8 filler0[0x2A9]; u8 lo2 : 2; u8 st : 3; u8 bit5 : 1; u8 bit6 : 1; u8 bit7 : 1; };
    struct Flags291 *bits;
    struct PairSub *unit;
    struct PairSub *src;
    struct PairSub *a;
    struct PairSub *b;
    s32 srcX;
    s32 srcY;
    u8 f;

    bits = (struct Flags291 *)&obj->flags291;
    if (bits->b0 == 0)
        return;
    if ((obj->flags2a9 & 0x40) != 0)
    {
        sprites_obj_step_move(obj);
        ((struct Bits2A9 *)&obj->flags2a9)->bit6 = obj_has_pending_bits(obj);
    }
    unit = obj->entries[((struct PairFlagBits2A9 *)obj)->bit5];
    if ((s8)obj->byte290 == -2)
    {
        src = obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx];
        if ((obj->flags2a8 & 0x20) != 0)
        {
            src = src->f344.ptr;
        }
        srcX = src->sprite->posX;
        srcY = src->sprite->posY;
        switch (((struct PairFlagBits2A9 *)obj)->st)
        {
        case 1:
        case 5:
            if (unit->unk258 < 0)
            {
                obj_reset_move_state(unit);
            }
            if ((unit->ctl36C->byte12 & 0x20) != 0)
            {
                obj->half292 = 0;
                obj->byte290 = 0xFF;
            }
            else
            {
                unit->ctl36C->half0 = srcX + 1;
                unit->ctl36C->half2 = srcY - ((struct PairSub *)obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx])->byte283 + 2;
            }
            break;
        case 2:
            if ((s16)++obj->half292 == 30)
            {
                obj->half292 = 0;
                obj->byte290 = 0xFF;
            }
            else
            {
                unit->ctl36C->half0 = srcX + 1;
                unit->ctl36C->half2 = srcY - ((struct PairSub *)obj->entries[((struct PairFlagBits2A8 *)obj)->srcIdx])->byte283 + 2;
            }
            break;
        case 4:
            if ((s16)++obj->half292 == 15)
            {
                obj->half292 = 0;
                obj->byte290 = 0xFF;
            }
            break;
        case 3:
            if (unit->unk258 < 0)
            {
                obj_reset_move_state(unit);
                obj->half292 = 0;
                obj->byte290 = 0xFF;
            }
            break;
        default:
            obj->byte290 |= 0xFF;
            break;
        }
        if ((s8)obj->byte290 == -1)
        {
            if ((obj->subA->ringFlags358 & 8) != 0)
            {
                obj_finish_move_step(obj->subA);
                obj_stop_motion(obj->subA);
                obj_finish_move_step(obj->subB);
                obj_stop_motion(obj->subB);
            }
            switch (obj->subA->frames->count)
            {
            case 5:
                if ((obj->subA->ringFlags358 & 8) != 0)
                {
                    release_unit(obj, obj->subA);
                }
                else
                {
                    init_sub_unit_table(obj, obj->subA);
                }
                break;
            case 6:
                if ((obj->subA->ringFlags358 & 8) != 0)
                {
                    release_unit(obj, obj->entries[1]);
                    break;
                }
                f = obj->flags208 & 0x10;
                if (f != 0 || unit->group54 == 1)
                {
                    setup_sub_unit(obj, obj->entries[1]);
                }
                else
                {
                    obj->byte290 = 0;
                }
                break;
            case 9:
                f = obj->flags208 & 0x10;
                if (f != 0)
                {
                    setup_unit_move(obj, obj->entries[1]);
                }
                else
                {
                    obj->byte290 = 0;
                }
                break;
            case 10:
                setup_pair_move_58(obj);
                break;
            case 11:
                if ((s16)obj->subB->state > 100)
                {
                    set_unit_table_flags(obj, obj->entries[0]);
                }
                else if ((obj->subA->ringFlags358 & 8) != 0)
                {
                    release_unit(obj, obj->entries[0]);
                }
                else
                {
                    f = obj->flags208 & 0x10;
                    if (f != 0 || unit->group54 == 0)
                    {
                        set_unit_table_flags(obj, obj->entries[0]);
                    }
                    else
                    {
                        obj->byte290 = 0;
                    }
                }
                break;
            case 12:
            case 13:
            case 14:
            case 15:
            case 16:
            case 17:
                obj->byte290 = 0;
                ((struct Bit0Only *)&obj->byte246)->b0 = 1;
                break;
            default:
                obj->byte290 = 0;
                break;
            }
        }
    }
    else if ((s8)obj->byte290 != -1 && (obj->flags2a9 & 0x40) == 0)
    {
        update_obj_gfx_state(obj);
        if (bits->b0)
        {
            obj->half292++;
        }
        else
        {
            unlink_d54(unit->ctl36C);
            obj->byte12A = 0;
            a = obj->subA;
            b = obj->subB;
            ((struct Bits352 *)&b->flags351)->bit6 = 0;
            ((struct Bits352 *)&a->flags351)->bit6 = 0;
        }
    }
}

static inline u32 is_member_step_state(s32 s)
{
    switch (s)
    {
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 0xF:
    case 0x3A:
    case 0x3E:
    case 0x3F:
    case 0x46:
    case 0x47:
    case 0x48:
    case 0x6B:
        return 1;
    default:
        return 0;
    }
}

/*
 * Steps both members of the pair for one frame. While bit 3 of subA's ringFlags358 is set the pair
 * moves together (update_sub_pair_d6ec). Otherwise each member in one of the "member step" states is
 * stepped by step_pair_member; any other member gets sprite flag bit 4 set and just applies its own
 * speed and motion (child_forward_obj_step_motion).
 */
void step_sub_pair(struct PairObj *pair)
{
    if ((pair->subA->ringFlags358 & 8) != 0)
    {
        update_sub_pair_d6ec(pair);
    }
    else
    {
        if (is_member_step_state((s16)pair->subA->state))
        {
            step_pair_member(pair, pair->subA);
        }
        else
        {
            ((struct SpriteBit4 *)&pair->subA->sprite->flags12)->bit4 = 1;
            child_forward_obj_step_motion(pair->subA, pair->entries);
        }
        if (is_member_step_state((s16)pair->subB->state))
        {
            step_pair_member(pair, pair->subB);
        }
        else
        {
            ((struct SpriteBit4 *)&pair->subB->sprite->flags12)->bit4 = 1;
            child_forward_obj_step_motion(pair->subB, pair->entries);
        }
    }
}

/* PairSub.byte2: bits 5-7 are the facing the member turns back to */
struct Hi3Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

/* the low byte of PairObj.half20A */
struct Bits20A
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
} __attribute__((packed));

struct RecPair
{
    u16 frame;
    u16 rec;
};

extern const struct RecPair gRecPairs[];
extern const u8 gKindTable14a8[];
extern const u16 gIdTable14b4[];
u8 find_obj_contact(void *sub, u32 a, void *entries, u8 count);
u8 probe_obj_cells(void *sub, u32 a);
void obj_release_oam(void *oam);
void motion_obj_step_motion(void *obj);
void update_linked_pos(void *sub, void *entries, u8 a, u8 b);

void step_pair_member(struct PairObj *obj, struct PairSub *sub)
{
    u32 i;
    const struct RecPair *pair;
    u8 step;
    u8 last;
    u8 recA;
    u8 recB;
    u8 dir;
    u32 entry;
    u16 id;

    switch ((s16)sub->state)
    {
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        break;
    case 10:
        if (sub->field355 <= 0x3B)
        {
            sub->field355++;
            for (pair = gRecPairs, i = 0; i < 4; i++, pair++)
            {
                if (pair->frame == sub->field355)
                    obj_load_record(sub->ctl36C, pair->rec, 0, 0, 0);
            }
        }
        if (*obj->keysD0 & sub->frames->keys4)
            break;
        if (sub->field355 <= 0x3B)
        {
            obj_enter_stage3_unlink(sub);
            ((struct Bits352 *)&sub->partner388->flags351)->bit6 = 0;
            break;
        }
        sub->state = 0xB;
        sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.thisOffset, 1);
        ((struct CtlBits12 *)&sub->sprite->flags12)->mode = 1;
        break;
    case 11:
        if (!(sub->sprite->flags12 & 8))
            break;
        if (find_obj_contact(sub, 1, obj->entries, obj->field10B) || probe_obj_cells(sub, 1))
            sub->field355 = 5;
        else
            sub->field355 = 0x28;
        ((struct StateLo3 *)&sub->stateWord214)->lo3 = 0;
        sub->state = 0xC;
        obj_load_record(sub->ctl36C, 5, 0, 0, 0);
        ((struct CtlBits12 *)&sub->ctl36C->byte12)->mode = 1;
        break;
    case 12:
        if (sub->ctl36C->byte21 == 5 && (sub->ctl36C->byte12 & 8))
            obj_load_record(sub->ctl36C, 6, 0, 0, 0);
        if (sub->field355 != 0 && --sub->field355 == 0)
        {
            obj_enter_stage3_unlink(sub);
            ((struct Bits352 *)&sub->partner388->flags351)->bit6 = 0;
        }
        break;
    case 0x3A:
        if (--sub->field355 == 0)
        {
            obj_set_id(sub, 0x1001);
            obj_release_oam(obj->oamA8);
            obj->byte290 = 0;
            ((struct Bit0Only *)&obj->byte246)->b0 = 1;
        }
        break;
    case 0x3E:
        if (!(sub->sprite->flags12 & 8))
            break;
        ((struct StateLo3 *)&sub->stateWord214)->lo3 = 2;
        sub->lo3_24 = 5;
        motion_obj_set_move_target(sub, 0xC, 0x75 >> (((u32)obj->fieldFB << 29) >> 31), -1);
        obj_set_id(sub, 0x1002);
        sub->b5_20D = 0;
        sub->field355 = 0;
        sub->state = 0x3F;
        break;
    case 0x3F:
        sub->field355++;
        if (sub->field355 & ((2 << (((u32)obj->fieldFB << 29) >> 31)) >> ((struct Bits20A *)&obj->half20A)->b1))
            sub->lo3_24++;
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.thisOffset, 1);
        if (sub->unk258 < 0)
        {
            sub->unk18 = sub->unk40;
            dir = sub->lo3_24;
            if (dir == (sub->byte2 >> 5))
            {
                obj->byte290 = 0;
                ((struct Bit0Only *)&obj->byte246)->b0 = 1;
            }
        }
        break;
    case 0x46:
    case 0x47:
        break;
    case 0x48:
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        sub->vt338->step38.fn((u8 *)sub + sub->vt338->step38.thisOffset, 1);
        if (sub->unk258 < 0)
        {
            sub->unk18 = sub->unk40;
            ((struct Bits352 *)&sub->flags351)->bit7 = 0;
            obj->byte290 = 0;
            ((struct Bit0Only *)&obj->byte246)->b0 = 1;
        }
        break;
    case 0x6B:
        step = gKindTable14a8[sub->field355 / 4];
        last = step & 0x80;
        recA = sub->sprite->byte21;
        recB = sub->sprite->byte23;
        entry = step & 0x7F;
        id = gIdTable14b4[entry + ((sub->field359 >> 5) << 1)];
        obj_set_id(sub, id);
        obj_load_record(sub->sprite, recA, recB, 0, 0);
        sub->sprite->half6 = gIdTable14b4[(entry + ((sub->field359 >> 5) << 1)) + 1];
        if (last != 0)
        {
            obj->byte290 = 0;
            ((struct Bit0Only *)&obj->byte246)->b0 = 1;
        }
        else
        {
            sub->field355++;
        }
        break;
    case 0xF:
        if (sub->field2B4 == 0)
        {
            obj->byte290 = 0;
            ((struct Bit0Only *)&obj->byte246)->b0 = 1;
        }
        break;
    }
}

extern const u8 gPairSpriteCodeTable[];
extern const u16 gPairSpriteIdTable[];
/* Moves a pair together (the "moves together" branch of step_sub_pair) for the current
 * state of subB: the states of subB alone, the states where subB follows subA, the
 * sprite-frame states of subA, and the states that end the pair's action (byte246 bit 0). */
void update_sub_pair_d6ec(struct PairObj *pair)
{
    u8 frameCode;
    u8 lastFrame;
    u8 recordA;
    u8 recordB;
    u32 spriteIndex;
    u16 spriteId;
    struct PairSub *sub;

    switch ((s16)pair->subB->state)
    {
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x17:
    case 0x18:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x25:
    case 0x26:
    case 0x3B:
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x45:
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x56:
    case 0x57:
    case 0x59:
    case 0x5C:
    case 0x5D:
    case 0x5E:
    case 0x5F:
        motion_obj_step_motion(pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    case 0x19:
    case 0x1A:
    case 0x24:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        pair->subB->b1_26 = pair->subA->b1_26;
        pair->subB->lo3_24 = pair->subA->lo3_24;
        pair->subB->byte2 = pair->subA->byte2;
        pair->subB->posX0C = pair->subA->posX0C;
        pair->subB->posY10 = pair->subA->posY10;
        pair->subB->unk14 = pair->subA->unk14;
        pair->subB->unk18 = pair->subA->unk18 + 0x1C00;
        pair->subB->unk230 = pair->subA->unk230;
        pair->subB->unk234 = pair->subA->unk234;
        break;
    case 0x65:
    case 0x66:
    case 0x67:
    case 0x68:
    case 0x69:
    case 0x6A:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        break;
    case 0x6B:
        /* Advance subA's sprite animation one frame code; the code's low 7 bits pick the sprite id,
         * bit 7 marks the last frame, which ends the pair's action. */
        frameCode = gPairSpriteCodeTable[pair->subA->field355 / 4];
        lastFrame = frameCode & 0x80;
        recordA = pair->subA->sprite->byte21;
        recordB = pair->subA->sprite->byte23;
        spriteIndex = frameCode & 0x7F;
        spriteId = gPairSpriteIdTable[spriteIndex + ((pair->subA->field359 >> 5) << 1)];
        obj_set_id(pair->subA, spriteId);
        obj_load_record(pair->subA->sprite, recordA, recordB, 0, 0);
        pair->subA->sprite->half6 = gPairSpriteIdTable[(spriteIndex + ((pair->subA->field359 >> 5) << 1)) + 1];
        if (lastFrame != 0)
        {
            pair->byte290 = 0;
            ((struct Bit0Only *)&pair->byte246)->b0 = 1;
        }
        else
        {
            pair->subA->field355++;
        }
        break;
    case 0x48:
    case 0x58:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        sub = pair->subA;
        if (sub->unk258 < 0)
        {
            sub->unk18 = sub->unk40;
            pair->byte290 = 0;
            ((struct Bit0Only *)&pair->byte246)->b0 = 1;
        }
        break;
    case 0xF:
        ((struct SpriteBit4 *)&pair->subB->sprite->flags12)->bit4 = 1;
        if (pair->subA->field2B4 == -1)
        {
            pair->subB->b3_20D = 1;
            pair->subB->b5_20D = 0;
            pair->subB->b6_20D = 1;
            pair->byte290 = 0;
            ((struct Bit0Only *)&pair->byte246)->b0 = 1;
        }
        break;
    default:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        motion_obj_step_motion(pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    }
}

/* One frame of a scripted pose on `unit`: field355 / 4 picks a step of the byte script
 * gUnk_083A1538. The step's low 7 bits index the (object id, sprite half6) pairs of gUnk_083A1544,
 * moved on one pair for each step of field359's top 3 bits (the variant); the unit takes that id,
 * its sprite reloads its record and gets the half6 value. A step with bit 7 set is the last one:
 * it clears owner->byte290 and sets owner->byte246 bit 0; otherwise field355 counts on. */
void pair_sub_load_record(struct PairObj *owner, struct PairSub *unit)
{
    u8 step = gUnk_083A1538[unit->field355 / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->byte21;
    u8 recB = unit->sprite->byte23;
    u32 entry = step & 0x7F;
    u16 id = gUnk_083A1544[entry + ((unit->field359 >> 5) << 1)];
    obj_set_id(unit, id);
    obj_load_record(unit->sprite, recA, recB, 0, 0);
    unit->sprite->half6 = gUnk_083A1544[(entry + ((unit->field359 >> 5) << 1)) + 1];
    if (last != 0)
    {
        owner->byte290 = 0;
        ((struct Bit0Only *)&owner->byte246)->b0 = 1;
    }
    else
    {
        unit->field355++;
    }
}

/* Makes one brother of the pair jump (state 0x3E, like sub_08033BAC without the block check):
   stops the pair's movement, sets flags210 bits 1-2 and flags351 bit 6, clears field23B and
   mode352 bit 6, puts stateWord214 in mode 4, takes object id 0x1044 (the jump) with sprite mode 1
   and plays sound 0x38. */
void setup_sub_unit(struct PairObj *obj, struct PairSub *brother)
{
    update_pair_facing(obj, 1, 1);
    ((struct Bits35B *)&brother->flags35B)->bit4 = 0;
    brother->flags210 |= 2;
    brother->flags210 |= 4;
    brother->state = 0x3E;
    ((struct Bits352 *)&brother->flags351)->bit6 = 1;
    brother->field23B = 0;
    ((struct Bits352 *)&brother->mode352)->bit6 = 0;
    ((struct StateLo3 *)&brother->stateWord214)->lo3 = 4;
    obj_set_id(brother, 0x1044);
    ((struct ModeBits12 *)&brother->sprite->flags12)->mode = 1;
    set_slot_value(0x38, -1);
}
