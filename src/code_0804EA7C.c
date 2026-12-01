#include "global.h"

struct HalfBit4
{
    u16 lo : 4;
    u16 bit4 : 1;
    u16 hi : 11;
};

struct HalfBit0
{
    u16 bit0 : 1;
    u16 hi : 15;
};

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Bit6Bits
{
    u8 low6 : 6;
    u8 b6 : 1;
    u8 rest : 1;
};

struct Bit0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct Bit5
{
    u8 low5 : 5;
    u8 b5 : 1;
    u8 rest : 2;
};

struct Bits33C
{
    u8 b0 : 1;
    u8 mid12 : 2;
    u8 b3 : 1;
    u8 bits4 : 3;
    u8 b7 : 1;
};

struct Bit1Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bits33E
{
    u8 mode : 2;
    u8 b2 : 1;
    u8 rest : 5;
};

struct Bits33CByte
{
    u8 b0 : 1;
    u8 mid12 : 2;
    u8 b3 : 1;
    u8 bits4 : 3;
    u8 b7 : 1;
} __attribute__((packed));

struct ObjBits214
{
    u8 filler0[0x214];
    u8 lo3 : 3;
    u8 rest : 5;
};

struct ObjBits33D
{
    u8 filler0[0x33D];
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Bits45
{
    u8 lo4 : 4;
    u8 f : 2;
    u8 rest : 2;
};

struct SlotState
{
    u8 unk0;
    u8 unk1;
    u8 filler2[0xE];
    u8 unk10[2];
    u8 unk12;
    s8 unk13;
};

struct OamEntry
{
    u16 attr0;
    u16 attr1;
    u8 filler4[0xA];
    u16 attrE;
};

struct VtEntry
{
    s16 off;
    u16 pad2;
    void (*fn)(void *, u32);
};

struct ObjVtable
{
    u8 filler0[0x80];
    struct VtEntry e80;
};

struct SpriteRec
{
    u8 filler0[0x12];
    u8 unk12;
};

struct Obj
{
    u8 flags0;
    u8 unk1;
    u8 flags2;
    u8 unk3;
    u16 unk4;
    u8 filler6[2];
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    u32 unk20;
    s32 unk24;
    u8 filler28;
    u8 unk29;
    u8 filler2A[0x32 - 0x2A];
    u16 unk32;
    u16 unk34;
    u16 unk36;
    u8 filler38[0x40 - 0x38];
    u8 *map40;
    struct OamEntry *oam44;
    u8 filler48[0x54 - 0x48];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u16 unk20C;
    u8 filler20E;
    u8 unk20F;
    u8 unk210;
    u8 filler211;
    u8 unk212;
    u8 filler213;
    u8 unk214;
    u8 filler215[0x22C - 0x215];
    u32 unk22C;
    u8 filler230[0x238 - 0x230];
    s8 unk238;
    u8 filler239[0x23A - 0x239];
    u8 unk23A;
    u8 filler23B[0x242 - 0x23B];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x25C - 0x246];
    s32 unk25C;
    u8 filler260[0x274 - 0x260];
    u16 unk274;
    u8 filler276[0x294 - 0x276];
    struct SpriteRec *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 unk2B5;
    u8 filler2B6[0x338 - 0x2B6];
    struct ObjVtable *vtable338;
    u8 unk33C;
    u8 unk33D;
    u8 unk33E;
    u8 unk33F;
    u8 unk340;
    u8 filler341[0x344 - 0x341];
    struct Obj *child344;
    s32 unk348;
    s32 unk34C;
    u8 filler350[2];
    u8 unk352;
    u8 unk353;
    u8 filler354[0x35A - 0x354];
    u8 unk35A;
    u8 unk35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotState *slots;
};

struct ObjSel353
{
    u8 filler0[0x353];
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

void unlink_d54(void *e);
void obj_set_id(struct Obj *obj, u32 id);
u32 obj_step_toward_goal(struct Obj *obj);
void obj_step_tile_collide(struct Obj *obj, u8 a, u8 b);
void obj_enter_stage3_unlink(struct Obj *obj);
void obj_set_table_id(struct Obj *obj, u32 id);
void obj_set_table_id_flag7(struct Obj *obj, u32 id);
void motion_obj_step_motion(struct Obj *obj);
u8 *tile_ptr_at(u8 *map, s32 x, s32 y);
void motion_obj_set_move_target(struct Obj *obj, u32 a, u32 b, s32 c);
void set_flag(u8 *table, u32 zero, u32 index, u32 one);
extern u8 *gUnk_03000FC0;
void obj_init(struct Obj *obj);
u32 find_def_index(u32 id, u8 *found, struct Obj *obj);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
struct Obj *obj_attach_child(void *block, s32 neg, u32 b, u8 flag, struct Obj *obj);
u8 test_flag(u8 *table, u32 zero, u32 index);
extern u8 gObjForwardChildClass[];
extern const u8 gObjInitChildTag[];
extern u8 gUnk_02000001[];
extern const u8 gFacingTable[];

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// tile_query's byte `adjust` is built straight in its stack slot (slot address first, then
// the value): a BLKmode one-byte aggregate does that (see src/code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
u8 *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);

/* Obj.flags2: low nibble kept, high nibble = the sides (1, 2, 4, 8) obj_snap_to_tile_walls pushed it off. */
struct Nibbles
{
    u8 lo : 4;
    u8 hi : 4;
} __attribute__((packed));

/* cell_offsets as obj_snap_to_tile_walls calls it: coordinates passed as plain ints. */
typedef u8 *(*CellOffsetsFn)(struct Obj *obj, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC);
u8 *cell_offsets(struct Obj *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC);
/* Per facing (4 bytes each): the sides to test, -1-terminated; 4-7 are the corners. */
extern const s8 gWallSnapCommandTable[];

NONMATCH("asm/code_0804EA7C/obj_snap_to_tile_walls.s", u8 obj_snap_to_tile_walls(struct Obj *obj))
{
    s32 hA;
    s32 hB;
    s32 hC;
    s32 prevLeft;
    s32 prevRight;
    s32 prevTop;
    s32 prevBottom;
    s32 prevZLo;
    s32 prevZHi;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 zLo;
    s32 zHi;
    s32 dir;
    s32 pass;
    const s8 *cmd;
    s32 mask;
    s32 x;
    s32 y;
    u8 *tile;
    s32 c;
    u8 b1;

    b1 = obj->unk1;
    if (!(b1 & 0x80))
        return ((struct Nibbles *)&obj->flags2)->hi;
    prevLeft = obj->unk18 - obj->unk32 / 2;
    prevRight = prevLeft + obj->unk32;
    prevTop = obj->unk1C - (obj->unk36 - 0x100);
    prevBottom = obj->unk1C + 0x100;
    prevZLo = obj->unk20 + obj->unk24;
    prevZHi = prevZLo + obj->unk34;
    left = obj->unk8 - obj->unk32 / 2;
    right = left + obj->unk32;
    top = obj->unkC - (obj->unk36 - 0x100);
    bottom = top + obj->unk36;
    zLo = obj->unk10 + obj->unk14;
    zHi = zLo + obj->unk34;
    dir = ((u32)b1 << 26) >> 29;
    for (pass = 0; pass < 2; pass++)
    {
        cmd = &gWallSnapCommandTable[dir * 4];
        do
        {
            x = obj->unk8;
            y = obj->unkC;
            mask = 0;
            c = *cmd++;
            if (c > 3 && (pass == 0 || ((struct Nibbles *)&obj->flags2)->hi != 0))
                break;
            switch (c)
            {
            case 0:
            {
                s32 tx = prevLeft / 0x1000;
                s32 ty = prevTop / 0x1000 - pass;
                s32 txEnd = (prevRight - 0x100) / 0x1000;

                for (; tx <= txEnd; tx++)
                {
                    s32 cellLeft;
                    s32 cellRight;
                    s32 cellBottom;
                    s32 flag;

                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass != 0 && hA > (s32)obj->unk20 && hA > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->unk36 - 0x100);
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                        break;
                    }
                    if (pass == 0 && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo || hB >= (s32)(obj->unk20 + obj->unk24 + obj->unk34)
                        || hC <= (s32)obj->unk20)
                        continue;
                    cellLeft = tx << 12;
                    cellRight = (tx + 1) << 12;
                    cellBottom = (ty + 1) << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 0xE && tx == prevLeft / 0x1000)
                    {
                        s32 cellTop;
                        s32 dx;
                        s32 dy;

                        if (cellBottom - top - (left - cellLeft) <= 0)
                            continue;
                        cellTop = cellBottom - 0x1000;
                        dx = left - cellLeft;
                        dy = top - cellTop;
                        x = dx + (0x1000 - dx - dy) / 2 + cellLeft + (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (dy + (0x1000 - dy - dx) / 2 + cellTop + (obj->unk36 - 0x100)) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 0xC && tx == txEnd)
                    {
                        s32 cellTop;
                        s32 rr;
                        s32 dy;

                        if (cellBottom - top - (cellRight - right) <= 0)
                            continue;
                        cellTop = cellBottom - 0x1000;
                        rr = right - cellLeft;
                        dy = top - cellTop;
                        x = dy + (rr - dy) / 2 + cellLeft - (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (rr + (dy - rr) / 2 + cellTop + (obj->unk36 - 0x100)) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                    else if ((tile[0] & 0x78) != 0x30 && (tile[0] & 0x78) != 0x38)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            cellBottom -= 0x800;
                            break;
                        case 10:
                            cellLeft += 0x800;
                            break;
                        case 11:
                            cellRight -= 0x800;
                            flag = 1;
                        case 9:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((cellLeft < prevRight && cellRight > left) || (cellRight > prevLeft && cellLeft < right))
                            && cellBottom <= prevTop && cellBottom > top)
                        {
                            y = cellBottom + (obj->unk36 - 0x100);
                            mask |= 2;
                            ((struct Nibbles *)&obj->flags2)->hi |= 1;
                        }
                    }
                }
                break;
            }
            case 1:
            {
                s32 tx = prevLeft / 0x1000;
                s32 ty = (prevBottom - 0x100) / 0x1000 + pass;
                s32 txEnd = (prevRight - 0x100) / 0x1000;

                for (; tx <= txEnd; tx++)
                {
                    s32 cellLeft;
                    s32 cellRight;
                    s32 cellTop;
                    s32 flag;

                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass != 0 && hA > (s32)obj->unk20 && hA > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 0x100;
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                        break;
                    }
                    if (pass == 0 && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo || hB >= (s32)(obj->unk20 + obj->unk24 + obj->unk34)
                        || hC <= (s32)obj->unk20)
                        continue;
                    cellLeft = tx << 12;
                    cellRight = (tx + 1) << 12;
                    cellTop = ty << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 0xF && tx == prevLeft / 0x1000)
                    {
                        s32 a;
                        s32 d;

                        a = bottom - cellTop;
                        d = left - cellLeft;
                        if (a - d <= 0)
                            continue;
                        x = a + (d - a) / 2 + cellLeft + (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (d + (a - d) / 2 + cellTop - 0x100) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 0xD && tx == txEnd)
                    {
                        s32 a;
                        s32 g;

                        a = bottom - cellTop;
                        if (a - (cellRight - right) <= 0)
                            continue;
                        g = right - cellLeft;
                        x = g + (0x1000 - g - a) / 2 + cellLeft - (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (a + (0x1000 - a - g) / 2 + cellTop - 0x100) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                    else if ((tile[0] & 0x78) != 0x30 && (tile[0] & 0x78) != 0x38)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 9:
                            cellTop += 0x800;
                            break;
                        case 10:
                            cellLeft += 0x800;
                            break;
                        case 11:
                            cellRight -= 0x800;
                            flag = 1;
                        case 8:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((cellLeft < prevRight && cellRight > left) || (cellRight > prevLeft && cellLeft < right))
                            && cellTop >= prevBottom && cellTop < bottom)
                        {
                            y = cellTop - 0x100;
                            mask |= 2;
                            ((struct Nibbles *)&obj->flags2)->hi |= 4;
                        }
                    }
                }
                break;
            }
            case 2:
            {
                s32 tx = prevLeft / 0x1000 - pass;
                s32 ty = prevTop / 0x1000;
                s32 tyEnd = (prevBottom - 0x100) / 0x1000;

                for (; ty <= tyEnd; ty++)
                {
                    s32 cellTop;
                    s32 cellBottom;
                    s32 cellRight;
                    s32 flag;

                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass != 0 && hA > (s32)obj->unk20 && hA > zLo && ((tx + 1) << 12) > left)
                    {
                        x = ((tx + 1) << 12) + (obj->unk32 >> 1);
                        mask |= 1;
                        ((struct Nibbles *)&obj->flags2)->hi |= 8;
                        break;
                    }
                    if (pass == 0 && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo || hB >= (s32)(obj->unk20 + obj->unk24 + obj->unk34)
                        || hC <= (s32)obj->unk20)
                        continue;
                    cellTop = ty << 12;
                    cellBottom = (ty + 1) << 12;
                    cellRight = (tx + 1) << 12;
                    if ((tile[2] & 0xF) == 0xE && ty == prevTop / 0x1000)
                    {
                        s32 cellLeft;
                        s32 dx;
                        s32 dy;

                        if (cellRight - left - (top - cellTop) <= 0)
                            continue;
                        cellLeft = cellRight - 0x1000;
                        dx = left - cellLeft;
                        dy = top - cellTop;
                        x = dx + (0x1000 - dx - dy) / 2 + (obj->unk32 >> 1) + cellLeft;
                        x &= 0xFFFFFF00;
                        y = dy + (0x1000 - dy - dx) / 2 + (obj->unk36 - 0x100) + cellTop;
                        y &= 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 8;
                    }
                    else if ((tile[2] & 0xF) == 0xF && ty == tyEnd)
                    {
                        s32 cellLeft;
                        s32 dx;
                        s32 a;

                        if (cellRight - left - (cellBottom - bottom) <= 0)
                            continue;
                        cellLeft = cellRight - 0x1000;
                        dx = left - cellLeft;
                        a = bottom - cellTop;
                        x = a + (dx - a) / 2 + cellLeft + (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (dx + (a - dx) / 2 + cellTop - 0x100) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 8;
                    }
                    else if ((tile[0] & 0x78) != 0x30 && (tile[0] & 0x78) != 0x38)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            cellBottom -= 0x800;
                            break;
                        case 9:
                            cellTop += 0x800;
                            break;
                        case 11:
                            cellRight -= 0x800;
                            flag = 1;
                        case 10:
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((cellTop < prevBottom && cellBottom > top) || (cellBottom > prevTop && cellTop < bottom))
                            && cellRight <= prevLeft && cellRight > left)
                        {
                            x = cellRight + (obj->unk32 >> 1);
                            mask |= 1;
                            ((struct Nibbles *)&obj->flags2)->hi |= 8;
                        }
                    }
                }
                break;
            }
            case 3:
            {
                s32 tx = (prevRight - 0x100) / 0x1000 + pass;
                s32 ty = prevTop / 0x1000;
                s32 tyEnd = (prevBottom - 0x100) / 0x1000;

                for (; ty <= tyEnd; ty++)
                {
                    s32 cellTop;
                    s32 cellBottom;
                    s32 cellLeft;
                    s32 flag;

                    tile = ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (pass != 0 && hA > (s32)obj->unk20 && hA > zLo && (tx << 12) < right)
                    {
                        x = (tx << 12) - (obj->unk32 >> 1);
                        mask |= 1;
                        ((struct Nibbles *)&obj->flags2)->hi |= 2;
                        break;
                    }
                    if (pass == 0 && ((*(u32 *)tile << 12) >> 28) <= 7)
                        continue;
                    if (hB < 0 || hB >= zHi || hC <= zLo || hB >= (s32)(obj->unk20 + obj->unk24 + obj->unk34)
                        || hC <= (s32)obj->unk20)
                        continue;
                    cellTop = ty << 12;
                    cellBottom = (ty + 1) << 12;
                    cellLeft = tx << 12;
                    if (((struct Nibbles *)&tile[2])->lo == 0xC && ty == prevTop / 0x1000)
                    {
                        s32 rr;
                        s32 dy;

                        rr = right - cellLeft;
                        dy = top - cellTop;
                        if (rr - dy <= 0)
                            continue;
                        x = dy + (rr - dy) / 2 + cellLeft - (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (rr + (dy - rr) / 2 + cellTop + (obj->unk36 - 0x100)) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 2;
                    }
                    else if (((struct Nibbles *)&tile[2])->lo == 0xD && ty == tyEnd)
                    {
                        s32 rr;
                        s32 a;

                        rr = right - cellLeft;
                        if (rr - (cellBottom - bottom) <= 0)
                            continue;
                        a = bottom - cellTop;
                        x = rr + (0x1000 - rr - a) / 2 + cellLeft - (obj->unk32 >> 1);
                        x &= 0xFFFFFF00;
                        y = (a + (0x1000 - a - rr) / 2 + cellTop - 0x100) & 0xFFFFFF00;
                        mask = 3;
                        ((struct Nibbles *)&obj->flags2)->hi |= 2;
                    }
                    else if ((tile[0] & 0x78) != 0x30 && (tile[0] & 0x78) != 0x38)
                    {
                        flag = pass;
                        switch ((*(u32 *)tile << 12) >> 28)
                        {
                        case 8:
                            cellBottom -= 0x800;
                            break;
                        case 9:
                            cellTop += 0x800;
                            break;
                        case 10:
                            cellLeft += 0x800;
                            flag = 1;
                        default:
                            if (!flag)
                                continue;
                        }
                        if (((cellTop < prevBottom && cellBottom > top) || (cellBottom > prevTop && cellTop < bottom))
                            && cellLeft >= prevRight && cellLeft < right)
                        {
                            x = cellLeft - (obj->unk32 >> 1);
                            mask |= 1;
                            ((struct Nibbles *)&obj->flags2)->hi |= 2;
                        }
                    }
                }
                break;
            }
            case 4:
            {
                s32 cx = prevLeft / 0x1000;
                s32 tx = cx - 1;
                s32 cy = prevTop / 0x1000;
                s32 ty = cy - 1;

                if ((cx << 12) > left && (cy << 12) > top)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > (s32)obj->unk20 && hA > zLo)
                    {
                        y = (cy << 12) + (obj->unk36 - 0x100);
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                    else if (hB >= 0 && hB < (s32)(obj->unk20 + obj->unk24 + obj->unk34) && hC > (s32)obj->unk20
                        && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->unk36 - 0x100);
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                }
                break;
            }
            case 5:
            {
                s32 tx = (prevRight - 0x100) / 0x1000 + 1;
                s32 cy = prevTop / 0x1000;
                s32 ty = cy - 1;

                if ((tx << 12) < right && (cy << 12) > top)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > (s32)obj->unk20 && hA > zLo)
                    {
                        y = (cy << 12) + (obj->unk36 - 0x100);
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                    else if (hB >= 0 && hB < (s32)(obj->unk20 + obj->unk24 + obj->unk34) && hC > (s32)obj->unk20
                        && hB < zHi && hC > zLo && ((ty + 1) << 12) > top)
                    {
                        y = ((ty + 1) << 12) + (obj->unk36 - 0x100);
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 1;
                    }
                }
                break;
            }
            case 6:
            {
                s32 cx = prevLeft / 0x1000;
                s32 tx = cx - 1;
                s32 ty = (prevBottom - 0x100) / 0x1000 + 1;

                if ((cx << 12) > left && (ty << 12) < bottom)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > (s32)obj->unk20 && hA > zLo)
                    {
                        y = (ty << 12) - 0x100;
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                    else if (hB >= 0 && hB < (s32)(obj->unk20 + obj->unk24 + obj->unk34) && hC > (s32)obj->unk20
                        && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 0x100;
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                }
                break;
            }
            case 7:
            {
                s32 tx = (prevRight - 0x100) / 0x1000 + 1;
                s32 ty = (prevBottom - 0x100) / 0x1000 + 1;

                if ((tx << 12) < right && (ty << 12) < bottom)
                {
                    ((CellOffsetsFn)cell_offsets)(obj, tx, ty, &hA, &hB, &hC);
                    if (hA > (s32)obj->unk20 && hA > zLo)
                    {
                        y = (ty << 12) - 0x100;
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                    else if (hB >= 0 && hB < (s32)(obj->unk20 + obj->unk24 + obj->unk34) && hC > (s32)obj->unk20
                        && hB < zHi && hC > zLo && (ty << 12) < bottom)
                    {
                        y = (ty << 12) - 0x100;
                        mask |= 2;
                        ((struct Nibbles *)&obj->flags2)->hi |= 4;
                    }
                }
                break;
            }
            }
            if (mask & 1)
            {
                obj->unk8 = x;
                left = x - obj->unk32 / 2;
                right = left + obj->unk32;
            }
            if (mask & 2)
            {
                obj->unkC = y;
                top = y - (obj->unk36 - 0x100);
                bottom = top + obj->unk36;
            }
        } while (*cmd != -1);
    }
    return ((struct Nibbles *)&obj->flags2)->hi;
}
END_NONMATCH

/*
 * Settles an object after it moved from its previous position (unk18..unk24) to its new one (unk8..unk14) across
 * the tile map. The tiles under the object give the height of the ground it can stand on (groundZ) and the lowest
 * ceiling above it (ceilZ). If the ground under it is between its old and new feet, it lands on that ground;
 * otherwise it stays at its own base height. Its height (unk14) is clamped to zero and the landed flag is set.
 */
void sweep_obj_motion(struct Obj *obj)
{
    s32 hits[4];
    s32 groundZ;
    s32 ceilZ;
    s32 baseZ;
    s32 headZ;
    u8 *tile;
    u32 cell;
    u32 kind;
    u8 landed;

    if (obj->unk8 == obj->unk18 && obj->unkC == obj->unk1C && obj->unk10 == obj->unk20 && obj->unk14 == obj->unk24)
        return;
    ceilZ = 0xFFFFFF;
    groundZ = 0;
    {
        register s32 z asm("r1") = obj->unk10;
        hits[3] = z + obj->unk14;
    }
    tile = tile_query(obj->map40, obj->unk8, obj->unkC, &hits[0], &hits[1], &hits[2], (u8)1, (u8)1);
    cell = *(u32 *)tile;
    if (hits[2] >= 0)
    {
        kind = (cell << 12) >> 28;
        if (kind == 6)
            kind = 0;
    }
    baseZ = hits[0];
    if (groundZ < hits[2])
        groundZ = hits[2];
    tile_query(obj->map40, obj->unk8 + ((obj->unk32 >> 1) - 0x100), obj->unkC - (obj->unk36 - 0x100), &hits[0], &hits[1], &hits[2], (u8)0, (u8)1);
    if (hits[1] >= 0 && ceilZ > hits[1])
        ceilZ = hits[1];
    if (ceilZ == 0xFFFFFF)
        ceilZ = 0;
    headZ = hits[3];
    landed = FALSE;
    if (groundZ > 0)
    {
        if (baseZ >= groundZ)
        {
            if (baseZ > headZ)
                landed = TRUE;
        }
        else if (groundZ <= headZ)
        {
            landed = TRUE;
        }
    }
    if (landed)
    {
        obj->unk14 = headZ - groundZ;
        if (obj->unk14 < 0)
            obj->unk14 = 0;
        obj->unk10 = groundZ;
        ((struct Bit6Bits *)&obj->unk1)->b6 = 1;
    }
    else
    {
        obj->unk14 = headZ - baseZ;
        if (obj->unk14 < 0)
            obj->unk14 = 0;
        obj->unk10 = baseZ;
        if (baseZ + obj->unk14 < 0)
        {
            obj->unk14 = 0;
            obj->unk10 = 0;
        }
        ((struct Bit6Bits *)&obj->unk1)->b6 = 0;
    }
}

/* Looks up the map cell at (x, y) and writes three offsets taken from its 32-bit word: nibble 0 (bits
 * 20-23), nibble 1 (bits 16-19) and nibble 2 (bits 8-11), each times 0x800 and doubled when bit 31 is
 * set. outB and outC are only set when bits 20-23 are non-zero; otherwise both are -1. Returns the cell. */
u8 *cell_offsets(struct Obj *obj, s16 x, s16 y, u32 *outA, u32 *outB, u32 *outC)
{
    u8 *cell = tile_ptr_at(obj->map40, x, y);
    u32 offA = (((*(u32 *)cell << 20) >> 28) << 11) << (*(u32 *)cell >> 31);

    *outA = offA;
    if ((cell[2] & 0xF0) != 0)
    {
        u32 offB = offA + ((((*(u32 *)cell << 16) >> 28) << 11) << (*(u32 *)cell >> 31));

        *outB = offB;
        *outC = offB + ((((*(u32 *)cell << 8) >> 28) << 11) << (*(u32 *)cell >> 31));
    }
    else
    {
        *outC = -1;
        *outB = -1;
    }
    return cell;
}

/* Writes the OAM entry of obj (obj->oam44) from its position: attr0 and attr1 get the screen X and Y
   (the position in 8.8 fixed point, less the camera scroll cam_x and cam_y), attrE gets the palette
   bank from flags0 and the sprite's priority from its Y position. */
void write_oam_entry(struct Obj *obj, u16 cam_x, u16 cam_y)
{
    obj->oam44->attr0 = (obj->unk8 / 0x100) - ((s32)((u32)cam_x << 16) >> 16);
    obj->oam44->attr1 = ((obj->unkC - obj->unk10 - obj->unk14) / 0x100) - ((s32)((u32)cam_y << 16) >> 16);
    obj->oam44->attrE = ((((u32)*(u16 *)obj << 21) >> 28) << 12) | (0x800 - (obj->unkC / 0x100));
}

/* Releases the object's OAM block: takes it off the sprite list and clears flag bit 6 of flags0. */
void obj_release_oam(struct Obj *obj)
{
    unlink_d54(obj->oam44);
    ((struct Bit6Bits *)&obj->flags0)->b6 = 0;
}

/* Saves the object's current position (x, y, z and height) in its previous-position fields, before the position is moved, so the sweep can compare the two. */
void save_prev_position(struct Obj *obj)
{
    obj->unk18 = obj->unk8;
    obj->unk1C = obj->unkC;
    obj->unk20 = obj->unk10;
    obj->unk24 = obj->unk14;
}

/* Stores the value in the low three bits (lo3) of the byte at field and returns field, so a call can wrap an allocation. */
u8 *set_low3_bits(u8 *field, u32 lo3)
{
    ((struct Lo3Bits *)field)->lo3 = lo3;
    return field;
}

/* Returns the link index (bits 29-30 of the linked object's first word, 0-3), or -1 when that object's flags say it has no link. obj->unk20 points at the linked object. */
s32 obj_link_index(struct Obj *obj)
{
    struct Obj *linked = (struct Obj *)obj->unk20;

    if ((linked->flags0 & 7) == 3 || (linked->flags2 & 0xF) == 3) {
        return (*(u32 *)linked << 1) >> 30;
    }
    return -1;
}

/* Steps the object's tile collision, then sets its draw position (unk1C) from its own position (unk14), plus the
 * extent of the entry it is linked to (unk238 indexes entries). The link is dropped once the object reaches the
 * end of that entry. */
void update_linked_pos(struct Obj *obj, struct Obj **entries, u8 a, u8 b)
{
    struct Obj *link;
    s32 pos;

    obj_step_tile_collide(obj, a, b);
    link = 0;
    if (obj->unk238 != -1) {
        link = entries[obj->unk238];
        if (obj->unk14 >= link->unk14 + link->unk18 + link->unk274) {
            obj->unk29 = 0xFF;
            obj->unk1 = -1;
            obj->unk238 = -1;
            link = 0;
        }
    }
    pos = obj->unk14;
    if (link != 0) {
        pos += link->unk18 + link->unk274;
    }
    obj->unk1C = pos;
}

/* Saves the object's position (unkC, unk10) into unk348/unk34C, then takes one step toward its goal when the object
 * is active (bits 0 and 11 of unk20C set) and not frozen (bit 1 of unk35A clear). Returns 1 if it moved. */
u8 update_if_active(struct Obj *obj)
{
    u8 moved = 0;

    if ((obj->unk20C & 0x801) == 0x801 && (obj->unk35A & 2) == 0) {
        obj->unk348 = obj->unkC;
        obj->unk34C = obj->unk10;
        moved = obj_step_toward_goal(obj);
    }
    return moved;
}

/* While the object has no target (unk25C == -1), every 8th frame (unk2B5 & 7 == 0) sets its
 * 2-bit facing selector from gFacingTable, indexed by flags2's top bits and byte 0x26's bits 2-3. */
void update_facing_bits(struct Obj *obj)
{
    if (obj->unk25C == -1 && (obj->unk2B5 & 7) == 0)
    {
        u32 facing = gFacingTable[((obj->flags2 >> 5) << 2) + (((u32)((u8 *)obj)[0x26] << 28) >> 30)];
        ((struct ObjSel353 *)obj)->sel = facing;
    }
}

/* Shifts the state history when a value is pending: the current state takes the previous one, the
   pending value is stored in the half of the pair the object's select bit (unk352 bit 7) doesn't use,
   and pending is cleared to -1. */
void obj_shift_state_slots(struct Obj *obj)
{
    if (obj->slots->unk13 != -1) {
        obj->slots->unk0 = obj->slots->unk1;
        obj->slots->unk10[(obj->unk352 >> 7) ^ 1] = obj->slots->unk13;
        obj->slots->unk13 = -1;
    }
}

/* Enters stage 3 and sets the sprite: variant 0 gets 0x1001 (0x1028 when flags35B bit 3 is set),
   any other variant gets 0x1002. Then clears the timer unk4 and the bit 6 flag of unk212. */
void obj_start_state(struct Obj *obj)
{
    u32 spriteId;

    ((struct Lo3Bits *)&obj->unk214)->lo3 = 3;
    if (obj->unk54 == 0) {
        if (obj->unk35B & 8) {
            spriteId = 0x1028;
        } else {
            spriteId = 0x1001;
        }
    } else {
        spriteId = 0x1002;
    }
    obj_set_id(obj, spriteId);
    obj->unk4 = 0;
    ((struct Bit6Bits *)&obj->unk212)->b6 = 0;
}

/* Starts state 4: sets the state bits at 0x214 to 4, gives the object sprite 0x1053 (0x103E when
 * unk54 is 0), and sets bit 2 of unk35A. */
void obj_start_state_4(struct Obj *obj)
{
    u32 spriteId;

    ((struct Lo3Bits *)&obj->unk214)->lo3 = 4;
    if (obj->unk54 != 0) {
        spriteId = 0x1053;
    } else {
        spriteId = 0x1053;
        spriteId -= 0x15;
    }
    obj_set_id(obj, spriteId);
    obj->unk35A |= 4;
}

// Sets the table id, after restoring the stage (unk214 bits 0-2) and facing (unk24 bits 0-2)
// that the kind's own entry code may have changed. Kinds 5-9 and 10-12 run that entry code first.
void obj_set_state_flags(struct Obj *obj, u8 table_id)
{
    u32 stage = ((u32)obj->unk214 << 29) >> 29;
    u32 facing = ((u32)((u8 *)obj)[0x24] << 29) >> 29;
    u16 kind = obj->unk4;

    if ((u16)(kind - 5) <= 4) {
        obj_start_state(obj);
    } else if ((u16)(kind - 10) <= 2) {
        obj_enter_stage3_unlink(obj);
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = stage;
    ((struct Lo3Bits *)&obj->unk24)->lo3 = facing;
    obj_set_table_id(obj, table_id);
}

/* Keeps the object's 3-bit state (unk214) and direction (unk24) fields, runs the start step for
 * kinds 5-9 or the stage-3 unlink for kinds 10-12, then sets the table id with flag 7 to value. */
void obj_set_state_flags_alt(struct Obj *obj, u8 value)
{
    u32 state = ((u32)obj->unk214 << 29) >> 29;
    u32 dir = ((u32)((u8 *)obj)[0x24] << 29) >> 29;
    u16 kind = obj->unk4;

    if ((u16)(kind - 5) <= 4) {
        obj_start_state(obj);
    } else if ((u16)(kind - 10) <= 2) {
        obj_enter_stage3_unlink(obj);
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = state;
    ((struct Lo3Bits *)&obj->unk24)->lo3 = dir;
    obj_set_table_id_flag7(obj, value);
}

/* Moves an object that forwards to a child, while its bit 0 of unk20C is set: unless unk2B5's low three bits are set,
 * the position advances by the velocity (unk242 on x, unk244 on y); then motion_obj_step_motion runs, unless unk2B5
 * bit 3 is set. */
void child_forward_obj_step_motion(struct Obj *obj)
{
    if (((struct Bit0 *)&obj->unk20C)->b0 != 0) {
        if ((obj->unk2B5 & 7) == 0) {
            obj->unkC += obj->unk242;
            obj->unk10 += obj->unk244;
        }
        if ((obj->unk2B5 & 8) == 0) {
            motion_obj_step_motion(obj);
        }
    }
}

/* Sets up an object that forwards to a child: inits it, sets its class, and when definition defId
 * is found allocates and attaches the child object (child344). If the object's one-time story flag
 * (0x960 + the 12-bit index in bits 10-21 of unk22C, set by obj_refresh_child_sprite) is already
 * set, the object and its child start inactive (0x20C bit 0) and hidden (0x20F bit 1). */
struct Obj *obj_init_with_child(struct Obj *obj, u32 defId, u32 childArg)
{
    u8 defIndex;

    obj_init(obj);
    obj->vtable338 = (struct ObjVtable *)gObjForwardChildClass;
    ((struct Bit0 *)&obj->unk210)->b0 = 0;
    if ((u8)find_def_index((u16)defId, &defIndex, obj) != 0) {
        struct Obj **childSlot = &obj->child344;
        void *block = heap_alloc2(0x348, 1, gObjInitChildTag, 1);

        *childSlot = obj_attach_child(block, -1, childArg, defIndex, obj);
    }
    ((struct Bits33C *)&obj->unk33C)->b0 = 1;
    ((struct Bits33C *)&obj->unk33C)->mid12 = 0;
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, ((obj->unk22C << 10) >> 20) + 0x960) == 1) {
        ((struct Bit0 *)&obj->unk20C)->b0 = 0;
        ((struct Bit1Field *)&obj->unk20F)->b1 = 0;
        if (obj->child344 != NULL) {
            ((struct Bit0 *)&obj->child344->unk20C)->b0 = 0;
            ((struct Bit1Field *)&obj->child344->unk20F)->b1 = 0;
        }
    }
    return obj;
}

/* Starts the spin-and-recover sequence that obj_update_mode steps (mode 1 in unk33E): saves what
   the sequence changes and puts back at its end (0x20D bit 5 in unk33E bit 2, the facing flags2 in
   unk33F, and once the 3-bit state of unk214 in unk33C bits 4-6, bit 3 marking it saved), clears
   0x20D bit 5 and unk33C bit 0, sets state 5 and makes the object hop (height 0x40, gravity 0x20). */
void obj_reset_movement(struct Obj *obj)
{
    ((struct Bits33E *)&obj->unk33E)->mode = 1;
    ((struct Bits33E *)&obj->unk33E)->b2 = (((u32)((u8 *)obj)[0x20D] << 26) >> 31) & 1;
    ((struct Bit5 *)((u8 *)obj + 0x20D))->b5 = 0;
    ((struct Bits33C *)&obj->unk33C)->b0 = 0;
    obj->unk33F = obj->flags2;
    if (((struct Bits33C *)&obj->unk33C)->b3 == 0) {
        ((struct Bits33C *)&obj->unk33C)->b3 = 1;
        ((struct Bits33C *)&obj->unk33C)->bits4 = ((u32)obj->unk214 << 29) >> 29;
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = 5;
    motion_obj_set_move_target(obj, 0x40, 0x20, -1);
}

/*
 * Steps the spin-and-recover sequence obj_reset_movement starts (mode in the low 2 bits of
 * unk33E), while both bits of the mask gUnk_02000001 (0x02000001, an address used as a constant)
 * are set in the word at unk20C:
 *   1: spin (flags2's top bits are the facing, +0x10 a frame) until unk18 reaches 0, then face
 *      0x80 and wait 3 frames;
 *   2: wait, then wobble for 60 frames;
 *   3: unk23A wobbles 0, -1, 0, +1; at the end everything obj_reset_movement saved is put back
 *      (0x20D bit 5, flags2, the 3-bit state in unk33D or unk214) and the sequence ends.
 */
void obj_update_mode(struct Obj *obj)
{
    u32 mode;

    if ((*(u32 *)&obj->unk20C & (u32)gUnk_02000001) == (u32)gUnk_02000001) {
        mode = ((u32)obj->unk33E << 30) >> 30;
        switch (mode) {
        case 1:
            if ((s32)obj->unk18 <= 0) {
                obj->flags2 = 0x80;
                obj->unk18 = 0;
                obj->unk340 = 3;
                ((struct Bits33E *)&obj->unk33E)->mode = 2;
            } else {
                obj->flags2 += 0x10;
            }
            break;
        case 2: {
            u32 timer = obj->unk340 - 1;

            obj->unk340 = timer;
            if ((timer << 24) == 0) {
                obj->unk340 = 60;
                ((struct Bits33E *)&obj->unk33E)->mode = 3;
            }
            break;
        }
        case 3: {
            u32 timer = obj->unk340 - 1;
            s32 left;

            obj->unk340 = timer;
            left = (s8)timer;
            if (left == 0) {
                u32 savedBit5 = ((u32)obj->unk33E << 29) >> 31;

                ((struct Bit5 *)((u8 *)obj + 0x20D))->b5 = savedBit5;
                obj->flags2 = obj->unk33F;
                obj->unk23A = left;
                ((struct Bits33CByte *)&obj->unk33C)->b0 = 1;
                if (((struct Bits33CByte *)&obj->unk33C)->b7) {
                    ((struct ObjBits33D *)obj)->lo3 = ((struct Bits33CByte *)&obj->unk33C)->bits4;
                } else {
                    ((struct ObjBits214 *)obj)->lo3 = ((struct Bits33CByte *)&obj->unk33C)->bits4;
                }
                ((struct Bits33C *)&obj->unk33C)->b3 = 0;
                ((struct Bits33E *)&obj->unk33E)->mode = 0;
            } else {
                s32 wobble = timer & mode; /* mode is 3 here */

                switch (wobble) {
                case 0:
                case 2:
                    obj->unk23A = 0;
                    break;
                case 1:
                    obj->unk23A = 0xFF;
                    break;
                case 3:
                    obj->unk23A = 1;
                    break;
                }
            }
            break;
        }
        }
    }
}

/* Puts the object's sprite into its refresh state (and the attached child's too, when the child
 * has flag 2 set), then marks the sprite slot for the object's 12-bit index as in use. */
void obj_refresh_child_sprite(struct Obj *obj)
{
    struct Obj *child;
    struct VtEntry *refreshSlot;

    ((struct HalfBit0 *)&*((u8 *)obj + 0x20C))->bit0 = 0;
    ((struct Bits33C *)((u8 *)obj + 0x33C))->mid12 = 1;
    ((struct HalfBit4 *)&obj->sprite294->unk12)->bit4 = 1;
    refreshSlot = (struct VtEntry *)((u8 *)obj->vtable338 + 0x80);
    refreshSlot->fn((u8 *)obj + refreshSlot->off, 2);
    child = obj->child344;
    if (child != NULL && (child->unk20F & 2) != 0) {
        struct Obj *linked;
        struct VtEntry *childRefresh;

        ((struct HalfBit0 *)((u8 *)child + 0x20C))->bit0 = 0;
        ((struct HalfBit4 *)&obj->child344->sprite294->unk12)->bit4 = 1;
        linked = obj->child344;
        childRefresh = (struct VtEntry *)((u8 *)linked->vtable338 + 0x80);
        childRefresh->fn((u8 *)linked + childRefresh->off, 2);
    }
    set_flag(gUnk_03000FC0 + 0x38C, 0, ((obj->unk22C << 10) >> 20) + 0x960, 1);
}
