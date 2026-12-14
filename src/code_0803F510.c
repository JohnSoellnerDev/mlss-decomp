#include "global.h"

struct TaskObj
{
    u8 filler0[0x18];
    const void *cb18;
};

extern const u8 gEntryUpdateTaskClass[];
extern const u8 gObjUpdateOamTaskClass[];

struct FieldSub
{
    s16 posX;
    s16 posY;
    u16 unk4;
    u16 unk6;
    u8 filler8[0xE - 0x8];
    u16 unkE;
    u8 filler10;
    u8 unk11;
    u8 unk12;
    u8 filler13[0x16 - 0x13];
    u16 unk16; /* sprite entry index in its bank */
    u8 filler18[0x1C - 0x18];
    u16 unk1C;
    u8 unk1E;  /* bits 0-3: sprite bank (gTableEntryRows) */
    u8 unk1F;
    u8 unk20;
    u8 unk21;
    u8 unk22;
    u8 unk23;
    u8 filler24[0x28 - 0x24];
    u16 unk28; /* struct SubBits28 */
    u16 unk2A;
    u16 unk2C;
    u8 filler2E[0x48 - 0x2E];
    u8 *gfx48; /* graphics; +4: the packed tiles */
};

struct SubBits28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 hi7 : 7;
};

/* flags216 bits 2-4: the facing mode copied from the sprite entry word (see decode_coord_mode) */
struct Flags216Bits
{
    u8 filler0[0x216];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 dirMode : 2;
    u8 allDirsDrawn : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SubBits11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags213Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct SubBits1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

struct SubBits12
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 pair12 : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 hi3 : 3;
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

struct ByteBits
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

void task_insert(void *node, u8 kind);
void task_remove(void *node, u32 kind);
void cpu_set(const void *src, void *dst, u32 ctl);
void obj_reset_move_state(struct FieldObj *obj);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void obj_set_motion_params(struct FieldObj *obj, u16 a, u32 b, u32 d, u32 e);
void load_object_def(u16 def, u8 index, struct FieldObj *obj);
extern const u8 gObjBaseClass[];
extern const u8 gSpriteFacingTable[];
extern u8 gUnk_02000001[];
void setup_obj_10bc(void *obj, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);

void update_effect_slots(u32 effect);
void obj_list_pass_0a8c(void);
u32 build_sprite_oam(u8 *ent, u32 oam, u32 idx, u32 flip);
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
    update_effect_slots(*(u32 *)(obj + 0x31C));
    oam = ((struct SysKeysOam *)gSys)->oamCur;
    if (*(s16 *)(obj + 0x244) > -0x38)
    {
        register u32 idx = ((u32)obj[0x208] << 29) >> 31;
        s32 parts;
        register u32 flip;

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

struct MapTile *tile_ptr_at(u8 *map, s16 x, s16 y);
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

/* An entry of the shadow OAM at gSys + 0x80 (two banks of 0x400 bytes; gSys[0x888] bit 3 picks
   the one being built). The fourth halfword of each entry holds one affine parameter. */
struct ShadowOamEntry
{
    u16 attr0;
    u16 attr1;
    u32 attr2 : 16;
    u32 affine : 16;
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

    tile = tile_ptr_at(world, x / 0x1000, y / 0x1000);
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
    task_remove(obj, kind);
}

/* Inserts obj as a task of the given kind, then sets its class to the entry update task class. */
struct TaskObj *entry_update_task_insert(struct TaskObj *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->cb18 = gEntryUpdateTaskClass;
    return obj;
}

/* Puts obj into the task list at kind and gives it the object-update OAM task class, so its callbacks
   run as the OAM update task. */
struct TaskObj *obj_update_oam_task_insert(struct TaskObj *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->cb18 = gObjUpdateOamTaskClass;
    return obj;
}

/* Constructor of a field object (0x33C bytes): installs the base class's vtable, sets the
 * default flags, ids and motion parameters, then loads entry `index` of object def `def`
 * into it unless `def` is -1. */
struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index)
{
    obj->vt338 = (struct FieldVtable *)gObjBaseClass;
    obj->unk01 = 0xFF;
    obj->unk29 = -1;
    ((struct ByteBits *)&obj->flags20C)->bit0 = 1;
    ((struct Flags20EBits *)&obj->flags20E)->mid3 = 1;
    ((struct ByteBits *)&obj->flags20F)->bit1 = 1;
    ((struct ByteBits *)&obj->flags210)->bit0 = 0;
    ((struct ByteBits *)&obj->flags210)->bit1 = 1;
    ((struct ByteBits *)&obj->flags210)->bit2 = 1;
    ((struct ByteBits *)&obj->flags210)->bit3 = 1;
    ((struct ByteBits *)&obj->flags210)->bit6 = 1;
    ((struct Lo3Bits *)&obj->flags2B5)->lo3 = 0;
    ((struct Lo3Bits *)&obj->flags2B7)->rest = 0x1F;
    ((struct Lo3Bits *)&obj->flags2B8)->lo3 = 7;
    ((struct Word214Bits *)&obj->state214)->lo3 = 3;
    ((struct Word214Bits *)&obj->state214)->f13 = 0xE;
    ((struct Flags298Bits *)&obj->flags216)->bit1 = 1;
    ((struct Flags298Bits *)&obj->flags216)->f2 = 0;
    obj->unk230 = -1;
    obj->unk234 = -1;
    obj->unk238 = -1;
    obj->unk239 = 0x10;
    obj->unk23D = 0;
    obj->spriteId = 0xFFFF;
    obj->spriteSlot = -1;
    obj->unk268 = -1;
    obj_set_motion_params(obj, 0x200, 0x200, 0x52C, 0x75);
    if (def != -1)
    {
        load_object_def(def, index, obj);
    }
    return obj;
}

/* Unless flags216 bit 5 is set, copies the field object's sprite block with cpu_set, works out which
 * of its four tracked values changed (bit 0: unk34/unkC, bit 1: unk38/unk10, bit 2: unk3C/unk14,
 * bit 3: unk40/unk18) into flags213's dirty field, and copies the sub-object's position to unk50/unk52. */
void obj_refresh_dirty(struct FieldObj *obj)
{
    s32 dirty;

    if (!(obj->flags216 & 0x20))
    {
        cpu_set(obj, &obj->unk28, 0x0400000A);
        dirty = obj->unk34 != obj->unkC;
        if (obj->unk38 != obj->unk10)
        {
            dirty |= 2;
        }
        if (obj->unk3C != obj->unk14)
        {
            dirty |= 4;
        }
        if (obj->unk40 != obj->unk18)
        {
            dirty |= 8;
        }
        ((struct Flags213Dirty *)&obj->flags213)->dirty = dirty & 0xF;
        obj->unk50 = obj->sub->posX;
        obj->unk52 = obj->sub->posY;
    }
}

/* Starts a jump: height is in pixels (-1: the default jump velocity, 0: none, 30: velocity 0x52C,
   otherwise the starting speed that just reaches that height at this gravity), gravity -1 takes the
   default gravity and airSpeed -1 the default air speed; the walking speed is saved for the landing. */
void motion_obj_set_move_target(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    u16 *pSpeed;
    s32 vel;
    s32 dist;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    if (height == -1)
    {
        obj->jumpVelocity = obj->velocityZ = obj->defaultJumpVelocity;
    }
    else if (height == 0)
    {
        obj->jumpVelocity = obj->velocityZ = 0;
    }
    else if (height == 30)
    {
        obj->jumpVelocity = obj->velocityZ = 0x52C;
    }
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height <<= 8;
        vel = 0;
        dist = 0;
        do
        {
            vel += obj->gravity;
            dist += vel;
        } while (dist < height);
        dist -= height;
        if (dist > 0)
        {
            dist <<= 8;
            dist /= vel;
            vel -= obj->gravity * dist / 0x100;
        }
        obj->jumpVelocity = vel;
        obj->velocityZ = vel;
    }
    rising = 0;
    if (obj->velocityZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags213)->bit5 = rising;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->unk14 + obj->unk18;
    obj->jumpStartHeight = obj->unk18;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->jumpMoveSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
}

/* Starts a jump with a given launch speed: sets gravity and jumpVelocity (-1 takes the object's
   defaults), starts velocityZ at jumpVelocity, records where the jump started, saves moveSpeed and
   switches it to airSpeed (-1: jumpMoveSpeed), and sets flags213 bit 5 while rising. */
void obj_init_motion(struct FieldObj *obj, s32 velocity, s32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s32 *pVelocity;
    u16 *pSpeed;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    pVelocity = &obj->jumpVelocity;
    if (velocity == -1)
    {
        *pVelocity = obj->defaultJumpVelocity;
    }
    else
    {
        *pVelocity = velocity;
    }
    obj->velocityZ = obj->jumpVelocity;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->unk14 + obj->unk18;
    obj->jumpStartHeight = obj->unk18;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->jumpMoveSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
    rising = 0;
    if (obj->velocityZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags213)->bit5 = rising;
}

/* One frame of a jump (jumpFrame >= 0; -1 means not jumping): the height (unk18) rises by
   velocityZ and velocityZ drops by gravity. The jump ends when the height reaches the ground,
   or, with flag 0x20 set, when it is back at the height the jump started from (clamped so the
   object does not go below the ground); the move state is then reset. */
void motion_obj_step_motion(struct FieldObj *obj)
{
    s32 *frame;

    frame = &obj->jumpFrame;
    if (*frame >= 0)
    {
        obj->unk18 += obj->velocityZ;
        obj->velocityZ -= obj->gravity;
        if (!(obj->flags20D & 0x20))
        {
            if (obj->unk18 <= 0)
            {
                obj_reset_move_state(obj);
                obj->unk18 = 0;
                return;
            }
        }
        else
        {
            if (obj->unk14 + obj->unk18 <= obj->jumpStartZ)
            {
                obj_reset_move_state(obj);
                if (obj->unk14 + obj->unk18 < 0)
                {
                    obj->unk18 = -obj->unk14;
                }
                return;
            }
        }
        *frame += 1;
    }
}

/* Picks the object's animation state (state4) from its jump and movement:
 * 2 or 3 while jumping (rising or falling, by height against the landing level),
 * 1 while walking, and the stored value (0) when standing still. */
void obj_update_state(struct FieldObj *obj)
{
    s32 state;

    if ((obj->flags20C & 1) && !(obj->flags216 & 0x20))
    {
        if (obj->jumpFrame >= 0)
        {
            if (obj->unk14 + obj->unk18 >= obj->unk3C + obj->unk40)
                obj->state4 = 2;
            else
                obj->state4 = 3;
        }
        else if (obj->unk242 || (state = obj->unk244))
        {
            obj->state4 = 1;
        }
        else
        {
            obj->state4 = state;
        }
    }
}

u32 find_entry_code(void *table, u32 key);
u32 read_varlen_plus1(const void *src);
void obj_load_part_shape(struct FieldObj *obj);
struct FieldSub *create_obj_de4(u32 bank, u32 index, u32 withSize, s32 tiles, s32 frames, s32 size, s32 index2);

void obj_create_sub(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    struct FieldSub *sub;
    u32 special;
    u32 *entry;
    u8 record;
    s32 frame;
    u32 flip;
    u8 attr;
    u32 kind;
    u16 bits;
    u32 flags;

    obj->ids2A8 = ids;
    obj->extras2AC = extras;
    obj->table334 = table;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        sub = create_obj_de4(0, obj->id218, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, obj->extra21E);
        obj->spriteId = find_entry_code(table, obj->id218);
    }
    else if (obj->unk222 != 0xFF)
    {
        obj->id218 = ids[obj->unk222];
        obj->extra21E = extras[obj->unk223];
        sub = create_obj_de4(0, obj->id218, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, obj->extra21E);
        obj->spriteId = find_entry_code(table, obj->id218);
    }
    else
    {
        sub = create_obj_de4(0, 0x8006, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, -1);
        obj->id218 = 0x8006;
        obj->extra21E = (((sub->unk1E >> 4) + 1) << 12) | sub->unk1C;
    }
    special = 0;
    if ((u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028)
        special = 1;
    ((struct Flags216Bits *)obj)->bit7 = special;
    ((struct Flags216Bits *)obj)->bit6 = 0;
    entry = (u32 *)(gTableEntryRows[((u32)sub->unk1E << 28) >> 28] + (sub->unk16 << 2));
    ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
    ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    frame = -1;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        record = ((struct SubSpriteSave *)obj)->anim;
        frame = ((struct SubSpriteSave *)obj)->frame;
        flip = ((struct SubSpriteSave *)obj)->mirror;
    }
    else if ((((u8 *)entry)[3] & 0x60) && obj->unk55 <= 7)
    {
        u32 dir = obj->unk55;

        ((struct Lo3Bits *)&obj->unk24)->lo3 = dir;
        obj->unk02 = obj->unk24 << 5;
        attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4)
                               + (((struct Flags216Bits *)obj)->allDirsDrawn << 3)
                               + (((u32)obj->unk24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        record = obj->unk55;
        flip = 0;
    }
    obj_load_record(sub, record, -1, 0, 0);
    if (frame != -1)
        obj_load_record(sub, record, frame, 0, 0);
    if (sub->gfx48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(sub->gfx48 + 4)) >> 5;

        if (width > ((struct SubBits28 *)sub)->width)
            ((struct SubBits28 *)sub)->width = width;
    }
    ((struct SubBits11 *)sub)->bit6 = flip;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        bits = ((struct SubSpriteSave *)obj)->lo1F;
        ((struct SubBits1F *)sub)->lo2 = bits;
        bits = ((struct SubSpriteSave *)obj)->mid1F;
        ((struct SubBits1F *)sub)->mid2 = bits;
        bits = ((struct SubSpriteSave *)obj)->pair12;
        ((struct SubBits12 *)sub)->pair12 = bits;
        bits = ((struct SubSpriteSave *)obj)->bit12_3;
        ((struct SubBits12 *)sub)->bit3 = bits;
        bits = ((struct SubSpriteSave *)obj)->still;
        ((struct SubBits12 *)sub)->bit4 = bits;
        sub->unk2A = ((struct SubSpriteSave *)obj)->unk2A;
        sub->unk2C = ((struct SubSpriteSave *)obj)->unk2C;
        sub->unk4 = ((struct SubSpriteSave *)obj)->unk04;
        sub->unk6 = ((struct SubSpriteSave *)obj)->unk06;
    }
    else
    {
        ((struct SubBits1F *)sub)->mid2 = 1;
        ((struct SubBits1F *)sub)->lo2 = 1;
    }
    sub->unk20 = obj->unk239;
    ((struct SubSpriteSave *)obj)->valid = 0;
    kind = obj->state214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        ((struct SubBits12 *)sub)->bit4 = 1;
    obj->sub = sub;
    if (!(obj->flags212 & 0x20))
    {
        obj_load_part_shape(obj);
        ((struct ByteBits *)&obj->flags212)->bit5 = 1;
    }
}

/* Sets flags216 bit 7 when the object's sprite id is one of the default sprites (0x1001, 0x1002,
 * 0x1028), then reloads the object's sub-sprite with that id, flags216 bit 1 and its extra value. */
void obj_update_special_flag(struct FieldObj *obj)
{
    u32 isDefault;
    u32 flags;
    u8 *pf;

    isDefault = 0;
    if ((u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028)
    {
        isDefault = 1;
    }
    pf = &obj->flags216;
    isDefault <<= 7;
    flags = (*pf & 0x7F) | isDefault;
    *pf = flags;
    setup_obj_10bc(obj->sub, 0, obj->id218, (flags >> 1) & 1, -1, -1, -1, obj->extra21E);
}

u32 find_entry_code(void *table, u32 key);
u32 read_varlen_plus1(const void *src);
void obj_queue_update(void *sprite);
void obj_alloc_entry(struct FieldObj *obj, u8 mode);
void obj_load_part_shape(struct FieldObj *obj);
/* Reloads obj's sub-sprite animation: refreshes the sprite id (mode 0), the direction bits from the
   entry table, picks record and flip from gFrameAttrTable when they are -1, loads the record, widens
   the sub's width field to the graphics size (mode 1), then sets flip, the still bit (kinds 0, 2, 3,
   5) and unk20, requeues the sprite when flags20F bit 1 is set and reloads the part shape.
   Not matching: in the width block the new width, the reloaded sub pointer and the old field value
   sit in r2/r1/r3 instead of r1/r3/r2 (the sub reload inherits an r1 preference from the earlier
   sub load through the same address register). Reloading through a fresh address (inline helper
   taking obj) or a sub local shared with the bit6 store fixes this block, but adds an address
   recompute or moves the local to r4. */
NONMATCH("asm/code_0803F510/obj_refresh_anim_state.s", void obj_refresh_anim_state(struct FieldObj *obj, u8 mode, s32 record, s32 flip))
{
    u32 kind;
    u8 attr;

    if (mode == 0)
    {
        obj->spriteId = find_entry_code(obj->table334, (u16)(((((u32)obj->sub->unk1E << 28) >> 16) + 0x1000) | obj->sub->unk16));
        ((struct Flags216Bits *)obj)->bit6 = 0;
    }
    {
        u32 *entry = (u32 *)(gTableEntryRows[((u32)obj->sub->unk1E << 28) >> 28] + (obj->sub->unk16 << 2));

        ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
        ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    }
    attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4)
                           + (((struct Flags216Bits *)obj)->allDirsDrawn << 3)
                           + (((u32)obj->unk24 << 29) >> 29)];
    if (record == -1)
        record = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;
    obj_load_record(obj->sub, record, mode == 1 ? -1 : 0, 0, 0);
    if (mode == 1 && obj->sub->gfx48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(obj->sub->gfx48 + 4)) >> 5;

        if (width > ((struct SubBits28 *)obj->sub)->width)
            ((struct SubBits28 *)obj->sub)->width = width;
    }
    ((struct SubBits11 *)obj->sub)->bit6 = flip;
    kind = obj->state214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        ((struct SubBits12 *)obj->sub)->bit4 = 1;
    obj->sub->unk20 = obj->unk239;
    if (obj->flags20F & 2)
    {
        u32 pair = ((struct SubBits12 *)obj->sub)->pair12;

        obj_queue_update(obj->sub);
        ((struct SubBits12 *)obj->sub)->pair12 = pair;
        if (mode != 0 && (obj->flags20E & 0x40))
            obj_alloc_entry(obj, 0xFF);
    }
    obj_load_part_shape(obj);
}
END_NONMATCH

/* Saves the sub sprite's state (mirror and flag bits, animation, frame and fields) into the
 * object's SubSpriteSave at 0x298 and marks the save valid, so the sprite can be rebuilt later. */
void obj_copy_sub_fields(struct FieldObj *obj)
{
    struct SubSpriteSave *save;
    u32 bits;

    save = (struct SubSpriteSave *)obj;
    bits = ((struct SubBits11 *)obj->sub)->bit6;
    save->mirror = bits;
    bits = ((struct SubBits1F *)obj->sub)->lo2;
    save->lo1F = bits;
    bits = ((struct SubBits1F *)obj->sub)->mid2;
    save->mid1F = bits;
    bits = ((struct SubBits12 *)obj->sub)->pair12;
    save->pair12 = bits;
    bits = ((struct SubBits12 *)obj->sub)->bit3;
    save->bit12_3 = bits;
    bits = ((struct SubBits12 *)obj->sub)->bit4;
    save->still = bits;
    save->anim = obj->sub->unk21;
    save->frame = obj->sub->unk23;
    save->unk2A = obj->sub->unk2A;
    save->unk2C = obj->sub->unk2C;
    save->unk04 = obj->sub->unk4;
    save->unk06 = obj->sub->unk6;
    save->valid = 1;
}

/* state214 bits 0-2: how the object moves (0-1 and 4: on the ground, 2-3 and 5: free motion) */
#define FIELD_MOTION_KIND(obj) (((u32)(obj)->state214 << 29) >> 29)
/* unk24 / unk4C bits 0-2: the facing (one of 8) now / when the animation was last loaded */
#define FIELD_FACING_BITS(b) ((u32)(b) << 29)
#define FIELD_FLAG216_NO_UPDATE 0x20 /* obj_update_state and obj_refresh_motion_state skip it */
#define FIELD_FLAG216_FACING_MODE 0xC

/*
 * Keeps a field object's animation in step with how it moves: picks its facing from its angle,
 * reloads the animation (through the vtable, keeping the sub's pair12 bits) when the facing or
 * the move state changed or `force` is set, and tells the sprite whether the object stands still.
 * Only for objects whose flags20C bit 0 and flags20F bit 1 are both set (mask 0x02000001).
 */
void obj_refresh_motion_state(struct FieldObj *obj, u32 force)
{
    s32 reload;
    s32 still;
    u32 savedPair;
    u32 dir;
    u32 facing;
    u32 flags216;
    u32 facingMode;
    struct FieldVtable *vt;
    u8 *facingTable;

    if ((*(u32 *)((u8 *)obj + 0x20C) & (u32)gUnk_02000001) == (u32)gUnk_02000001)
    {
        flags216 = obj->flags216;
        if (!(flags216 & FIELD_FLAG216_NO_UPDATE))
        {
            if (FIELD_MOTION_KIND(obj) > 2)
            {
                /* 16 directions from the angle's high nibble; the second half of the table is
                   for every facing mode but 4 */
                facingTable = (u8 *)gSpriteFacingTable;
                dir = obj->unk02 >> 4;
                facingMode = FIELD_FLAG216_FACING_MODE;
                facingMode &= flags216;
                if (facingMode != 4)
                {
                    dir += 0x10;
                }
                facing = facingTable[dir];
                ((struct Lo3Bits *)&obj->unk24)->lo3 = facing;
            }
            reload = force;
            still = 0;
            switch (FIELD_MOTION_KIND(obj))
            {
            case 0:
            case 1:
            case 4:
                if (FIELD_FACING_BITS(obj->unk24) != FIELD_FACING_BITS(obj->unk4C))
                {
                    reload = 1;
                }
                if ((obj->state214 & 7) == 0)
                {
                    still = 1;
                }
                break;
            case 2:
            case 3:
            case 5:
                /* state4 is the move state obj_update_state picks; unk2C the one last shown */
                if (obj->state4 != obj->unk2C)
                {
                    reload = 1;
                }
                else if (FIELD_FACING_BITS(obj->unk24) != FIELD_FACING_BITS(obj->unk4C))
                {
                    reload = 1;
                }
                if (obj->unk242 == 0 && obj->unk244 == 0)
                {
                    still = 1;
                }
                else if ((obj->state214 & 7) == 5)
                {
                    still = 1;
                }
                break;
            }
            if (reload != 0)
            {
                savedPair = ((struct SubBits12 *)obj->sub)->pair12;
                vt = obj->vt338;
                vt->fn3C((u8 *)obj + vt->off38, 1);
                ((struct SubBits12 *)obj->sub)->pair12 = savedPair;
            }
            ((struct SubBits12 *)obj->sub)->bit4 = still;
        }
    }
}

/* Points the field object's sub sprite at the record for its facing: with a facing mode in
 * flags216 (bits 2-3: directions, bit 4: every direction drawn, as in decode_coord_mode) the
 * record and flip come from gFrameAttrTable for the facing in unk24 bits 0-2, else the sub keeps
 * its record, unflipped. Reloads the record when it or the flip changed, or when `force` is set. */
void obj_sync_sub_state(struct FieldObj *obj, u8 force)
{
    u32 flags;
    u8 record;
    u32 flip;
    u8 attr;

    flags = obj->flags216;
    if (!(flags & FIELD_FLAG216_FACING_MODE))
    {
        record = obj->sub->unk21;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[((((flags << 28) >> 30) << 4)) + ((((flags << 27) >> 31) << 3)) + (((u32)obj->unk24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    if (obj->sub->unk21 != record || ((struct SubBits11 *)obj->sub)->bit6 != flip || force != 0)
    {
        obj_load_record(obj->sub, record, 0, 0, 0);
        ((struct SubBits11 *)obj->sub)->bit6 = flip;
    }
}

extern const s8 gMovementModeYOffsetTable[];
void menu_entry_mark_1(void *table, u8 idx);
void menu_entry_mark_2(void *table, u8 idx);
void unlink_d54(void *ctl);
/* Places an object on screen from its world position minus the camera (camX, camY), with a y offset
   for its movement mode, and puts that position and depth on its sub. An object linked to another
   (unk238) takes its height from that object. An object still in view is queued for the sub update
   while its sub is linked; one out of view is unlinked from its sub (and its slot marked). */
void obj_update_screen_pos(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 subX;
    s16 subY;
    struct FieldObj *linked;
    u32 pair;
    u8 unlinked;

    if (obj->unk222 == 0xFF)
        return;
    obj->screenX = obj->unkC / 256 - camX;
    obj->screenY = (obj->unk10 - obj->unk14) / 256 - camY
        - gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags20C)->moveMode];
    subX = obj->screenX + obj->unk23A;
    subY = obj->screenY - obj->unk18 / 256 + gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags20C)->moveMode]
        + (s16)(obj->unk23B + 1);
    obj->sub->posX = subX;
    obj->sub->posY = subY;
    obj->sub->unkE = (((struct Word214Bits *)&obj->state214)->f13 << 12) | (0x800 - obj->unk10 / 256);
    if ((u32)((struct Word20CBits *)&obj->flags20C)->moveMode <= 2)
    {
        linked = obj->unk238 >= 0 ? objs[obj->unk238] : NULL;
        if (linked != NULL)
            obj->unkA = (linked->unk18 - (obj->unk14 - linked->unk14) + linked->unk274) / 256;
        else
            obj->unkA = 0;
    }
    else
    {
        obj->unkA = 0;
    }

    if ((obj->flags20E & 0x38) == 0x38 && (obj->unk33C & 4))
        return;
    if (!(obj->flags211 & 1))
    {
        if (subX < -16 - obj->unk282 || subX > obj->unk282 + 0x100 || subY > obj->unk283 + 0xD0
            || (obj->screenY > subY && obj->screenY < -16 - obj->unk283))
            goto offscreen;
    }
    ((struct Flags216Bits *)obj)->bit5 = 0;
    if (obj->flags20F & 2)
    {
        if (obj->sub->unk12 & 0x20)
        {
            ((struct ByteBits *)&obj->flags217)->bit0 = 1;
            pair = ((struct SubBits12 *)obj->sub)->pair12;
            obj_queue_update(obj->sub);
            ((struct SubBits12 *)obj->sub)->pair12 = pair;
            if ((u8)obj->spriteSlot != 0xFF)
                menu_entry_mark_1(obj->table334, obj->spriteSlot);
        }
    }
    return;

offscreen:
    ((struct Flags216Bits *)obj)->bit5 = (((u32)obj->flags20E << 29) >> 31) ^ 1;
    if (obj->flags20F & 2)
    {
        if ((unlinked = obj->sub->unk12 & 0x20) == 0)
        {
            if ((u8)obj->spriteSlot != 0xFF)
                menu_entry_mark_2(obj->table334, obj->spriteSlot);
            obj->unk23D = unlinked;
            unlink_d54(obj->sub);
        }
    }
}
