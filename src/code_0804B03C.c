#include "global.h"

/* A field object with a collision box. Positions are 8.8 fixed point. */
struct BoxObj
{
    u8 unk0;
    s8 unk1;            /* group (compared with another object's unk54) */
    u8 filler2[0xC - 0x2];
    s32 unkC;           /* x */
    s32 unk10;          /* y */
    s32 unk14;          /* z */
    s32 unk18;          /* z offset */
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;           /* bits 0-2: facing */
    u8 filler25[0x29 - 0x25];
    s8 unk29;
    u8 filler2A[0x34 - 0x2A];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;           /* group */
    u8 filler55[0x20C - 0x55];
    u8 unk20C;          /* bit 0: active; bit 5: checked by objects_overlap; bit 7: by obj_push_out */
    u8 filler20D[0x216 - 0x20D];
    u8 unk216;          /* bit 5: no collision */
    u8 filler217[0x270 - 0x217];
    s16 unk270;         /* box: y offset, width, height and depth */
    u16 unk272;
    u16 unk274;
    u16 unk276;
    u8 filler278[0x284 - 0x278];
    s32 unk284;         /* box edges */
    s32 unk288;
    s32 unk28C;
    u8 filler290[0x33C - 0x290];
    u8 group33C : 7;    /* unk54 of the object obj_push_out last worked out a contact with */
    u8 bit7_33C : 1;
    u8 filler33D[0x350 - 0x33D];
    u8 unk350;
};

/* BoxObj.unk350: the side obj touches the other box on and the kind of contact. Declared with
 * u16 bit fields: with u8 ones GCC ties the masked value to the 0xF constant instead of a copy. */
struct PushBits
{
    u16 dir : 4;
    u16 kind : 2;
    u16 rest : 2;
};

/* Works out on which side the box of obj touches the box of other (bits 0-3: 1, 2, 4 or 8)
 * and how (bits 4-5: 0, 1 or 2), stores both in unk350 and returns them, or 0 when the boxes
 * do not touch. */
u32 obj_push_out(struct BoxObj *obj, struct BoxObj *other)
{
    s32 aw, ad, ah;
    u16 bw, bd, bh;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;
    s32 kind, zlo, bx34, yA, yB, sum;
    u8 bits;
    u32 facing;

    if ((other->unk20C & 1) && !(other->unk216 & 0x20) && (other->unk20C & 0x80))
    {
        aw = obj->unk272;
        ad = obj->unk276;
        ah = obj->unk274;
        bw = other->unk272;
        bd = other->unk276;
        bh = other->unk274;

        left = other->unkC - (bw >> 1);
        limX = obj->unk284;
        if (left < limX)
            ox = left + bw - limX;
        else
            ox = limX + aw - left;
        if (ox >= 0)
        {
            top = other->unk10 + other->unk270;
            limY = obj->unk288;
            if (top > limY)
                oy = limY - (top - bd);
            else
                oy = top - (limY - ad);
            if (oy >= 0 && (oy != 0 || ox != 0))
            {
                z = other->unk14;
                zd = other->unk18;
                if (zd > 0 || (zd < 0 && other->unk40 < 0))
                    z += zd;
                limZ = obj->unk28C;
                if (z <= limZ)
                    oz = z + bh - limZ;
                else
                    oz = limZ + ah - z;
                if (oz >= 0)
                {
                    bits = 0;
                    kind = 0;
                    if (obj->unk29 == other->unk54)
                        kind = 2;
                    else if (ox > 0 && oy > 0)
                    {
                        zlo = obj->unk3C + obj->unk40;
                        if (zlo + ah <= z)
                            kind = 1;
                        else if (zlo >= z + bh)
                            kind = 2;
                    }

                    bx34 = other->unk34;
                    yA = obj->unk38 + obj->unk270 - ad / 2;
                    yB = other->unk38 + other->unk270 - (bd >> 1);
                    if (obj->unk34 == bx34 && yA == yB)
                    {
                        facing = ((u32)obj->unk24 << 29) >> 29;
                        if (facing <= 1)
                            bits |= 1;
                        else if (facing <= 2)
                            bits |= 8;
                        else if (facing <= 5)
                            bits |= 4;
                        else if (facing <= 6)
                            bits |= 2;
                        else
                            bits |= 1;
                    }
                    else
                    {
                        sum = (ad + bd) >> 1;
                        if (yA < yB + sum && yA > yB - sum)
                        {
                            if (obj->unk34 < other->unkC)
                                bits |= 2;
                            else
                                bits |= 8;
                        }
                        else if (yA > top - ad / 2)
                            bits |= 1;
                        else
                            bits |= 4;
                    }

                    obj->group33C = other->unk54;
                    ((struct PushBits *)&obj->unk350)->dir = bits;
                    ((struct PushBits *)&obj->unk350)->kind = kind;
                    return bits | (kind << 4);
                }
            }
        }
    }
    return 0;
}

/* Returns 1 when the boxes of obj and other overlap in x, y and z, 0 otherwise. other has to be
 * active (bits 0 and 5 of unk20C set, bit 5 of unk216 clear) and in another group than obj. */
u32 objects_overlap(struct BoxObj *obj, struct BoxObj *other)
{
    s32 aw, ad, ah, bd, bh;
    u32 bw;
    s32 left, limX, ox, top, limY, oy, z, zd, limZ, oz;

    if (!(other->unk20C & 1))
        return 0;
    if (other->unk216 & 0x20)
        return 0;
    if (!(other->unk20C & 0x20))
        return 0;
    if (obj->unk1 == other->unk54)
        return 0;

    aw = obj->unk272;
    ad = obj->unk276;
    ah = obj->unk274;
    bw = other->unk272;
    bd = other->unk276;
    bh = other->unk274;

    left = other->unkC - (bw >> 1);
    limX = obj->unk284;
    if (left < limX)
        ox = left + bw - limX;
    else
        ox = limX + aw - left;
    if (ox <= 0)
        return 0;

    top = other->unk10 + other->unk270;
    limY = obj->unk288;
    if (top > limY)
        oy = limY - (top - bd);
    else
        oy = top - (limY - ad);
    if (oy <= 0)
        return 0;

    z = other->unk14;
    zd = other->unk18;
    if (zd > 0 || (zd < 0 && other->unk40 < 0))
        z += zd;
    limZ = obj->unk28C;
    if (z <= limZ)
        oz = z + bh - limZ;
    else
        oz = limZ + ah - z;
    if (oz <= 0)
        return 0;
    return 1;
}

ASM_FUNC("asm/code_0804B03C/obj_step_tile_collide.s", void obj_step_tile_collide(void))
