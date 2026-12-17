#include "global.h"
#include "structs.h"
#include "struct/lo3_bits.h"
#include "struct/byte_bits.h"
#include "struct/task_obj.h"
#include "struct/sub_bits12.h"
#include "struct/field_sub.h"
#include "struct/flags216_bits.h"
#include "effect/effect_state.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"

extern const u8 gEntryUpdateTaskClass[];
extern const u8 gObjUpdateOamTaskClass[];

struct SubBits28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 hi7 : 7;
};

struct Flags213Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct SubBits1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

struct Flags213Dirty
{
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

struct Flags298Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct Flags299Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
};

struct Flags20EBits
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct Word214Bits
{
    u32 lo3 : 3;
    u32 mid10 : 10;
    u32 f13 : 4;
    u32 hi15 : 15;
};

/* the sub sprite's state saved in its field object (obj_copy_sub_fields) so the sprite can
 * be rebuilt from it later; each comment names the FieldSub field it is saved from */
struct SubSpriteSave
{
    u8 filler0[0x298];
    u8 valid : 1;  /* the fields below hold a saved state */
    u8 mirror : 1; /* 0x11 bit 6 */
    u8 lo1F : 2;   /* 0x1F bits 0-1 */
    u8 mid1F : 2;  /* 0x1F bits 2-3 */
    u8 pair12 : 2; /* 0x12 bits 1-2 */
    u8 bit12_3 : 1; /* 0x12 bit 3 */
    u8 still : 1;   /* 0x12 bit 4: the object stands still */
    u8 rest299 : 6;
    u8 filler29A;
    u8 anim;       /* 0x21: the record obj_load_record loaded */
    u8 frame;      /* 0x23 */
    u8 filler29D;
    u16 unk2A;     /* 0x2A */
    u16 unk2C;     /* 0x2C */
    u16 unk04;     /* 0x04 */
    u16 unk06;     /* 0x06 */
};

struct FieldVtable
{
    u8 filler0[0x38];
    s16 off38;
    u8 filler3A[0x2];
    void (*fn3C)(u8 *, u32);
};

struct FieldObj
{
    u8 filler0[0x1];
    u8 unk01;
    u8 unk02;
    u8 filler3;
    s16 state4;
    s16 screenX; /* on screen, set by obj_update_screen_pos */
    s16 screenY;
    s16 unkA;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    u8 unk28;
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u8 unk4C;
    u8 filler4D[0x50 - 0x4D];
    u16 unk50;
    u16 unk52;
    u8 filler54;
    u8 unk55;       /* the sub's default record (obj_create_sub) */
    u8 filler56[0x20C - 0x56];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 flags210;
    u8 flags211;
    u8 flags212;    /* bit 5: obj_load_part_shape has run */
    u8 flags213;
    u8 state214;
    u8 filler215;
    u8 flags216;
    u8 flags217;
    u16 id218;
    u8 filler21A[0x21E - 0x21A];
    u16 extra21E;
    u8 filler220[0x222 - 0x220];
    u8 unk222;      /* index into ids2A8 (0xFF: use sprite 0x8006) */
    u8 unk223;      /* index into extras2AC */
    u8 filler224[0x230 - 0x224];
    s32 unk230;
    s32 unk234;
    s8 unk238;
    u8 unk239;
    s8 unk23A;
    s8 unk23B;
    u8 filler23C;
    u8 unk23D;
    u16 moveSpeed;           /* walking speed; the air speed while jumping */
    u16 savedMoveSpeed;      /* moveSpeed before the jump, restored on landing */
    s16 unk242;
    s16 unk244;
    u8 filler246[0x248 - 0x246];
    s32 gravity;             /* taken off velocityZ each frame of a jump */
    s32 jumpStartZ;          /* unk14 + unk18 when the jump started */
    s32 jumpStartHeight;     /* unk18 when the jump started */
    s32 jumpVelocity;        /* vertical speed the jump started with */
    s32 velocityZ;           /* current vertical speed, added to unk18 each frame */
    s32 jumpFrame;           /* frames since the jump started, -1 = not jumping */
    u8 filler260[0x262 - 0x260];
    u16 jumpMoveSpeed;       /* default air speed of a jump */
    s16 defaultJumpVelocity; /* default jumpVelocity (0x52C) */
    s16 defaultGravity;      /* default gravity (0x75) */
    s16 unk268;
    u8 filler26A[0x26C - 0x26A];
    u16 spriteId;   /* sprite graphics id, 0xFFFF = none */
    s8 spriteSlot;  /* slot from sprite_alloc, -1 (0xFF) = none */
    u8 filler26F[0x274 - 0x26F];
    u16 unk274;
    u8 filler276[0x282 - 0x276];
    u8 unk282;
    u8 unk283;
    u8 filler284[0x294 - 0x284];
    struct FieldSub *sub;
    u8 subSave[0x2A6 - 0x298]; /* struct SubSpriteSave */
    u8 filler2A6[0x2A8 - 0x2A6];
    const u16 *ids2A8;    /* sprite ids, picked by unk222 (obj_create_sub) */
    const u16 *extras2AC; /* extra21E values, picked by unk223 */
    u8 filler2B0[0x2B5 - 0x2B0];
    u8 flags2B5;
    u8 filler2B6;
    u8 flags2B7;
    u8 flags2B8;
    u8 filler2B9[0x334 - 0x2B9];
    void *table334;

    struct FieldVtable *vt338;
    u8 unk33C;
};

/* the word at flags20C: bits 15-17 pick the row of gMovementModeYOffsetTable */
struct Word20CBits
{
    u32 lo15 : 15;
    u32 moveMode : 3;
    u32 hi14 : 14;
};

extern const u32 gTableEntryRows[];
extern const u8 gFrameAttrTable[];

void cpu_set(const void *src, void *dst, u32 ctl);
extern const u8 gObjBaseClass[];
extern const u8 gSpriteFacingTable[];
extern u8 gUnk_02000001[];

extern u8 gSys[];
extern u8 gUnk_0203FFB8[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_02000110[];
extern const u8 gCarrierTrackStepTable[];

struct SysKeysOam
{
    u8 filler0[0x78];
    u16 keyEnable : 10;
    u16 rest78 : 6;
    u8 filler7A[0x880 - 0x7A];
    u32 oamCur;
};

struct ObjFlags209
{
    u8 filler0[0x209];
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

struct ObjKind24
{
    u8 filler0[0x24];
    u8 kind : 3;
    u8 rest : 5;
};

struct OamListHead
{
    u8 filler0[0x38];
    u32 list38;
    u32 head3C;
};

void obj_update_oam(u8 *ent)
{
    u8 *obj;
    u32 oam;
    u32 n;
    u8 *target;
    u8 *node;
    u8 *rideA;
    u8 *rideB;
    u32 kind;
    u32 row;
    u8 *carrier;
    s32 i;

    obj = *(u8 **)(ent + 0x14);
    update_effect_slots((u8 **)(*(u32 *)(obj + 0x31C)));
    oam = ((struct SysKeysOam *)gSys)->oamCur;
    if (*(s16 *)(obj + 0x244) > -0x38)
    {
        u32 idx = ((u32)obj[0x208] << 29) >> 31;
        s32 parts;
        u32 flip;

        if (((obj[0x2D8] & 0x1F) == 0x1F && (((struct SysKeysOam *)gSys)->keyEnable & 8) != 0)
            || (*(u16 *)(obj + 0x208) & 0x110) != 0)
            parts = 2;
        else
            parts = 1;
        for (i = 0; i < parts; i++)
        {
            flip = 0;
            if (i == 1 && (*(u32 *)(obj + 0x208) & (u32)gUnk_02000110) == 0x02000000)
                flip = 1;
            oam = build_sprite_oam(ent, oam, idx, flip);
            idx ^= 1;
        }
    }
    if (((struct ObjFlags209 *)obj)->dirty != 0)
    {
        ((struct ObjFlags209 *)obj)->dirty++;
        if (((struct ObjFlags209 *)obj)->dirty == 9)
            ((struct ObjFlags209 *)obj)->dirty = 0;
    }
    obj_list_pass_0a8c();
    carrier = 0;
    rideA = *(u8 **)(obj + 0x200);
    rideB = *(u8 **)(obj + 0x204);
    if (*(u16 *)(rideA + 0x218) == 0x1025 || *(u16 *)(rideA + 0x218) == 0x1029)
        carrier = rideA;
    else if (*(u16 *)(rideA + 0x218) == 0x103F)
        carrier = rideA;
    else if (*(u16 *)(rideB + 0x218) == 0x1025 || *(u16 *)(rideB + 0x218) == 0x103F)
        carrier = rideB;
    if (carrier)
    {
        if ((u16)(*(u16 *)(carrier + 4) - 8) <= 1 || (u16)(*(u16 *)(carrier + 4) - 0x59) <= 6
            || (u16)(*(u16 *)(carrier + 4) - 0x3B) <= 1 || (u16)(*(u16 *)(carrier + 4) - 0x80) <= 3
            || (u16)(*(u16 *)(carrier + 4) - 0x88) <= 3)
        {
            kind = ((struct ObjKind24 *)carrier)->kind;
            if (kind > 1)
            {
                if ((u16)kind <= 6)
                {
                    u8 *sub = *(u8 **)(carrier + 0x294);

                    if (sub[0x21] > 4 || sub[0x23] > 4)
                    {
                        if ((u16)(*(u16 *)(carrier + 4) - 8) <= 1)
                        {
                            s32 off = (s32)((u32)carrier[0x33C] << 25) >> 23;
                            u8 *list = obj + 0x28;

                            target = *(u8 **)(list + off);
                        }
                        else
                        {
                            target = rideA;
                        }
                        if (*(u16 *)(carrier + 4) == 8)
                        {
                            if (*(u16 *)(carrier + 0x218) == 0x1029)
                                row = 0x18;
                            else
                                row = 8;
                        }
                        else
                        {
                            if (*(u16 *)(carrier + 0x218) == 0x1029)
                                row = 0x10;
                            else
                                row = 0;
                        }
                        node = *(u8 **)(*(u8 **)(carrier + 0x294) + 0x34);
                        for (n = gCarrierTrackStepTable[row + ((struct ObjKind24 *)carrier)->kind]; n != 0; n--)
                            node = *(u8 **)(node + 0x10);
                        *(u32 *)(node + 8) = *(u32 *)(*(u8 **)(*(u8 **)(target + 0x294) + 0x34) + 8) - 1;
                    }
                }
            }
        }
    }
    {
        register struct OamListHead *head asm("r10") = (struct OamListHead *)gUnk_0203FFB8;
        register u32 list asm("r5") = head->list38;
        u8 **slot = (u8 **)(obj + 0x28);
        s32 j;

        for (j = 0; j < obj[0x10B]; j++, slot++)
        {
            u8 *child = *slot;

            if (child)
            {
                u8 *desc = *(u8 **)(child + 0x338) + 0x50;

                list = ((u32 (*)(u8 *, u32, u8 *))*(u32 *)(desc + 4))(child + *(s16 *)desc, list, obj + 0x28);
            }
        }
        head->list38 = list;
    }
    ((void (*)(u32, u32))gUnk_03000D48)(((struct OamListHead *)gUnk_0203FFB8)->head3C, ((struct OamListHead *)gUnk_0203FFB8)->head3C + 0xA14);
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(((struct OamListHead *)gUnk_0203FFB8)->head3C, oam);
    ((struct SysKeysOam *)gSys)->oamCur = oam;
}

/* One map cell as tile_ptr_at returns it. The heights are in 1/16 tiles (<< 11, << 1 more when
   `doubled`); a slope (8-15) blocks part of the cell. */
struct MapTile
{
    u8 kindA : 3;   /* 4-6: the floor height follows the position in the cell (tile_query's adjust) */
    u8 unk3 : 4;
    u8 high : 1;    /* the top is open when tile_query's flag is set */
    u8 floor : 4;   /* outA */
    u8 height : 4;  /* outB - outA */
    u8 slope : 4;   /* 8-15: which half / diagonal of the cell is solid; 4-6 as kindA for outC */
    u8 top : 4;     /* outC - outB */
    u8 unk24 : 7;
    u8 doubled : 1;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

/* What build_sprite_oam reads of a pair member's sprite description. */
struct OamPartDesc
{
    u8 filler0[2];
    u8 frame;           /* row of gOamPartOffsetTable / gOamPartAttrTable */
    u8 filler3[0x16 - 3];
    u8 flags16;         /* bit 7: draw the extra part above the sprite */
};

/* A pair member (FieldObj) as build_sprite_oam sees it. */
struct OamPartSub
{
    u8 filler0[0x350];
    u16 unk350;
    u8 flags352;        /* bit 7: faces the other way */
    u8 filler353[0x368 - 0x353];
    struct OamPartDesc *desc;
};

/* gSys seen from the start of a shadow OAM bank: gSys + bank * 0x400 */
struct SysOamBank
{
    u8 filler0[0x80];
    struct ShadowOamEntry entries[128];
};

struct SysFlags1C
{
    u8 filler0[0x1C];
    u32 flags1C;
};

/* The pair object as build_sprite_oam sees it. */
struct OamPartOwner
{
    u8 filler0[0x28];
    struct OamPartSub *parts[2];
};

extern const s16 gOamPartBaseOffsetTable[];
extern const s16 gOamPartRingOffsetTable[];
extern const s8 gOamPartOffsetTable[];
extern const u16 gOamPartAttrTable[];
/* Writes the OAM entries for one part of a pair object's sprite at oam and returns the next free
   entry: an optional extra entry above the sprite, the sprite and its second half, and, when the
   part is flipped, the affine matrix in the bank being built. */
u32 build_sprite_oam(u8 *ent, u32 oam, u32 part_index, u32 flip)
{
    u8 *obj = *(u8 **)(ent + 0x14);
    struct OamPartSub *part = ((struct OamPartOwner *)obj)->parts[part_index];
    s32 side = (part->flags352 >> 7) ^ 1;
    u8 anim = obj[0x209];
    u32 x;
    u32 y;
    u32 pos_x;
    u32 pos_y;
    u32 flipBit;
    u32 tile;
    u32 tile_attr;

    if ((anim & 0x1E) == 0)
    {
        x = *(s16 *)(obj + 0x242) + gOamPartBaseOffsetTable[side * 2];
        y = *(s16 *)(obj + 0x244) + gOamPartBaseOffsetTable[side * 2 + 1];
    }
    else
    {
        x = *(s16 *)(obj + 0x242) + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3];
        y = *(s16 *)(obj + 0x244) + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3 + 1];
    }
    if (part->desc->flags16 & 0x80)
    {
        ((u16 *)oam)[0] = (y + 11) & 0xFF;
        ((u16 *)oam)[1] = ((x + 9) & 0x1FF) | 0x4000;
        ((u16 *)oam)[2] = (((s32)part_index << 5) + 0x7E) | 0xE000;
        oam += 8;
    }
    pos_x = gOamPartOffsetTable[part->desc->frame * 2] + x;
    pos_y = gOamPartOffsetTable[part->desc->frame * 2 + 1] + y;
    flipBit = flip ? 0x100 : 0;
    ((u16 *)oam)[0] = flipBit | gOamPartAttrTable[part->desc->frame * 2] | (pos_y & 0xFF);
    ((u16 *)oam)[1] = gOamPartAttrTable[part->desc->frame * 2 + 1] | (pos_x & 0x1FF);
    tile = ((s32)part_index << 5) + 0x6E;
    if (part->desc->frame == 6 && (((struct SysFlags1C *)gSys)->flags1C & 8))
        tile_attr = (tile + 0x10) | 0xE000;
    else
        tile_attr = tile | 0xE000;
    ((u16 *)oam)[2] = tile_attr;
    oam += 8;
    ((u16 *)oam)[0] = ((y - (flip * 2 - 0x10)) & 0xFF) | flipBit;
    ((u16 *)oam)[1] = ((x + flip * 2) & 0x1FF) | 0x4000;
    ((u16 *)oam)[2] = ((side << 2) + 0x66) | 0xE000;
    oam += 8;
    ((u16 *)oam)[0] = flipBit | (y & 0xFF);
    ((u16 *)oam)[1] = (x & 0x1FF) | 0x8000;
    ((u16 *)oam)[2] = (((s32)part_index << 4) + 0x46) | 0xE000;
    oam += 8;
    if (flip)
    {
        /* affine matrix 0 of the bank being built (in entries 0-3) */
        ((volatile struct SysOamBank *)(gSys + ((((u32)gSys[0x888] << 28) >> 31) << 10)))->entries[0].affine = 0x180;
        ((volatile struct SysOamBank *)(gSys + ((((u32)gSys[0x888] << 28) >> 31) << 10)))->entries[1].affine = 0;
        ((volatile struct SysOamBank *)(gSys + ((((u32)gSys[0x888] << 28) >> 31) << 10)))->entries[2].affine = 0;
        ((volatile struct SysOamBank *)(gSys + ((((u32)gSys[0x888] << 28) >> 31) << 10)))->entries[3].affine = 0x180;
    }
    return oam;
}

struct MapTile *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, ByteArg adjustArg, ByteArg flagArg)
{
    struct MapTile *tile;
    long adjust = adjustArg.value;
    u32 flag = flagArg.value;

    tile = (struct MapTile *)tile_ptr_at(world, x / 0x1000, y / 0x1000);
    *outA = (tile->floor << 11) << tile->doubled;
    if (tile->top != 0 || (tile->high & flag))
    {
        bool32 blocked = FALSE;
        s32 lx = x & 0xFFF;
        s32 ly = y & 0xFFF;

        switch (tile->slope)
        {
        case 8:
            if (ly > 0x7FF)
                blocked = TRUE;
            break;
        case 9:
            if (ly <= 0x7FF)
                blocked = TRUE;
            break;
        case 10:
            if (lx <= 0x7FF)
                blocked = TRUE;
            break;
        case 11:
            if (lx > 0x7FF)
                blocked = TRUE;
            break;
        case 12:
            if (lx < ly)
                blocked = TRUE;
            break;
        case 13:
            if (lx < 0xF00 - ly)
                blocked = TRUE;
            break;
        case 14:
            if (lx > 0xF00 - ly)
                blocked = TRUE;
            break;
        case 15:
            if (lx > ly)
                blocked = TRUE;
            break;
        }
        if (blocked)
        {
            do {
                *outB = -1;
            } while (0);
            *outC = -1;
        }
        else
        {
            s32 c;
            *outB = *outA + ((tile->height << 11) << tile->doubled);
            if (!(tile->high & flag))
                c = *outB + ((tile->top << 11) << tile->doubled);
            else
                c = 0x7FFFFFFF;
            do {
                *outC = c;
            } while (0);
        }
    }
    else
    {
        *outB = -1;
        *outC = -1;
    }
    if (adjust)
    {
        switch ((u32)tile->kindA)
        {
        case 4:
            *outA += x & 0xF00;
            break;
        case 5:
            *outA += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outA += 0x1000 - (y & 0xF00);
            break;
        }
        switch ((u32)tile->slope)
        {
        case 4:
            *outC += x & 0xF00;
            break;
        case 5:
            *outC += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outC += 0x1000 - (y & 0xF00);
            break;
        }
    }
    return tile;
}

/* Turns frame `frame` (group * directions + direction) of sprite entry `index` in `bank` into the
   record to load and whether to draw it flipped. Entry word bits 29-30 give how many directions the
   frames face (0: one, 1: four, 2/3: eight), bit 28 whether every direction has its own frame (else
   mirrored ones share, 3 or 5 frames a group); gFrameAttrTable gives the frame within the group
   (bits 0-6) and the flip (bit 7). A one-direction sprite loads record `frame` unflipped. */
void decode_coord_mode(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    u32 entryWord;
    u32 dirMode;
    u32 allDirsDrawn;
    s32 groupStart;
    u8 attr;

    entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
    dirMode = (entryWord << 1) >> 30;
    allDirsDrawn = (entryWord << 3) >> 31;
    if (dirMode != 0)
    {
        // Split frame into the group's first record and the direction (four-direction ones doubled).
        if (allDirsDrawn == 0)
        {
            if (dirMode == 1)
            {
                groupStart = (frame / 4) * 3;
                frame -= (frame / 4) * 4;
                frame *= 2;
            }
            else
            {
                groupStart = (frame / 8) * 5;
                frame -= (frame / 8) * 8;
            }
        }
        else
        {
            if (dirMode == 1)
            {
                groupStart = (frame / 4) * 4;
                frame -= groupStart;
                frame *= 2;
            }
            else
            {
                groupStart = (frame / 8) * 8;
                frame -= groupStart;
            }
        }
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + frame];
        *outRecord = groupStart + (attr & 0x7F);
        *outFlip = attr >> 7;
    }
    else
    {
        *outRecord = frame;
        *outFlip = dirMode;
    }
}

/* Tags obj with the entry-update task class (gEntryUpdateTaskClass) and removes it from the task list of the given kind. */
void entry_update_task_remove(struct TaskObj *obj, u32 kind)
{
    obj->cb18 = gEntryUpdateTaskClass;
    task_remove((struct ListNode *)obj, kind);
}

/* Inserts obj as a task of the given kind, then sets its class to the entry update task class. */
struct TaskObj *entry_update_task_insert(struct TaskObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->cb18 = gEntryUpdateTaskClass;
    return obj;
}

/* Puts obj into the task list at kind and gives it the object-update OAM task class, so its callbacks
   run as the OAM update task. */
struct TaskObj *obj_update_oam_task_insert(struct TaskObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->cb18 = gObjUpdateOamTaskClass;
    return obj;
}

/* state214 bits 0-2: how the object moves (0-1 and 4: on the ground, 2-3 and 5: free motion) */
#define FIELD_MOTION_KIND(obj) (((u32)(obj)->state214 << 29) >> 29)
/* unk24 / unk4C bits 0-2: the facing (one of 8) now / when the animation was last loaded */
#define FIELD_FACING_BITS(b) ((u32)(b) << 29)
#define FIELD_FLAG216_NO_UPDATE 0x20 /* obj_update_state and obj_refresh_motion_state skip it */
#define FIELD_FLAG216_FACING_MODE 0xC

extern const s8 gMovementModeYOffsetTable[];
