#include "global.h"

extern const u8 gOamSizeTable[];
extern s16 gSineTable[];
extern s16 gCosineTable[];

struct RecObj {
    s16 x;                          // 0x00
    s16 y;                          // 0x02
    s16 scaleX;                     // 0x04
    s16 scaleY;                     // 0x06
    s16 pa;                         // 0x08
    s16 pd;                         // 0x0A
    s16 angleS;                     // 0x0C (also read as u16)
    u16 group;                      // 0x0E
    u8 ctrlLo;                      // 0x10 (ctrl is the halfword 0x10-0x11)
    u8 flip;                        // 0x11
    u8 filler12[2];
    u16 palMask;                    // 0x14
    u8 filler16[9];
    u8 priority;                    // 0x1F
    u8 filler20[9];
    u8 flags29;                     // 0x29
    u8 filler2A[4];
    u16 tileBase;                   // 0x2E
};

struct OamNode {
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 attr3;
    u32 key;
    u32 unkC;
    struct OamNode *next;
};

struct OamPart {
    s8 dx;
    s8 dy;
    u8 tile;
    u8 flags;
};

static inline s32 half_of(s32 v)
{
    return (v + ((u32)v >> 31)) >> 1;
}

/* RecObj's ctrl halfword (0x10): bits 6-9 count the affine slots handed out, bits 10-13 go to attr0. */
struct RecCtrl
{
    u16 lo : 6;
    u16 slots : 4;
    u16 hi : 6;
};

/* RecObj seen with its ctrl halfword (0x10) as bit-fields. */
struct RecObjCtrl
{
    u8 filler0[0x10];
    u16 lo : 6;
    u16 slots : 4;
    u16 objBits : 4;
    u16 hflip : 1;
    u16 vflip : 1;
};

/* RecObj's flip byte (0x11): bits 6 and 7 flip the sprite. */
struct RecFlip
{
    u8 lo : 6;
    u8 hflip : 1;
    u8 vflip : 1;
};

/* The lowest bit of v is clear. */
static inline u32 low_bit_clear(s32 v)
{
    u32 clear = (v & 1) == 0;

    if (clear)
        return clear;
    return clear;
}

/* The lowest bit of v's low byte is clear. */
static inline u32 low_byte_bit_clear(s32 v)
{
    return ((u8)v ^ 1) & 1;
}

/* Sign-extends the low 6 bits of v (a part's signed x/y offset). */
static inline s32 sext6(s32 v)
{
    v &= 0x3F;
    if (v & 0x20)
        v |= 0xFFFFFFC0;
    return v;
}

static inline s32 round_asr8(s32 v)
{
    if (v < 0) {
        v += 0xFF;
    }
    return v >> 8;
}

static inline s32 round_asr14(s32 v)
{
    if (v < 0) {
        v += 0x3FFF;
    }
    return v >> 14;
}

struct OamPart6 {
    s8 y;
    u8 flags1;
    u8 x;
    u8 byte3;
    u8 tile;
    u8 byte5;
};

u32 draw_parts_rec6(struct OamNode *node, struct RecObj *obj,
                    u32 **stream, s32 count, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr)
{
    struct FlipBits { u8 lo2 : 2; u8 b23 : 2; u8 b4 : 1; u8 rest : 3; } __attribute__((packed));
    struct Prio4 { u8 p0 : 2; u8 p1 : 2; u8 p2 : 2; u8 p3 : 2; } __attribute__((packed));
    u16 pal[16];
    u8 prioTab[4];
    u16 *slot = pal;
    s32 i = 0;
    s32 mask = obj->palMask;
    s32 mode;
    s32 prio;
    struct OamPart6 *part;
    s32 index;
    s32 sub;
    s32 affine;
    s32 slotIdx;
    s32 w, h, dx, dy;
    u8 *prios = prioTab;

    if (mask != 0) {
        do {
            if (mask & 1) {
                *slot = i << 12;
                slot++;
            }
            i++;
            mask >>= 1;
        } while (mask != 0);
    }

    {
        s32 angle = obj->angleS;
        if ((angle != 0 && (obj->flags29 & 0x80) == 0)
            || obj->scaleX > 0x100 || obj->scaleY > 0x100 || obj->pa > 0x100 || obj->pd > 0x100) {
            mode = 3;
        } else if (*(u32 *)&obj->scaleX != 0x01000100) {
            mode = 1;
        } else {
            mode = *(u32 *)&obj->pa != *(u32 *)&obj->scaleX;
        }
    }

    prios[0] = ((struct Prio4 *)&obj->priority)->p0;
    prios[1] = ((struct Prio4 *)&obj->priority)->p1;
    prios[2] = ((struct Prio4 *)&obj->priority)->p2;
    prios[3] = ((struct Prio4 *)&obj->priority)->p3;

    part = (struct OamPart6 *)*stream;
    index = 0;

    if (index < count) {
        do {
            union { u8 v; } __attribute__((packed)) f1;
            sub = part->flags1 & 3;
            affine = 3;
            f1.v = part->flags1;
            if (mode != 3) {
                affine = mode;
                if (sub != 0) {
                    affine = sub;
                }
            }
            {
                const u8 *sz = gOamSizeTable + ((((u32)f1.v >> 6) << 3) + (((u32)part->byte3 >> 6) << 1));
                w = sz[0];
                h = sz[1];
            }
            dx = part->x;
            if (part->byte3 & 1) {
                dx |= 0xFFFFFF00;
            }
            dy = part->y;
            if (sub == 3) {
                dx += w / 2;
                dy += h / 2;
            }

            if (obj->scaleX != 0x100) {
                w <<= 8;
                dx *= obj->scaleX;
                dx -= (w - w * obj->scaleX / 256) / 2;
                dx /= 256;
                w /= 256;
            }
            if (obj->flip & 0x40) {
                dx = -dx - w;
            }

            if (obj->scaleY != 0x100) {
                h <<= 8;
                dy *= obj->scaleY;
                dy -= (h - h * obj->scaleY / 256) / 2;
                dy /= 256;
                h /= 256;
            }
            if (obj->flip & 0x80) {
                dy = -dy - h;
            }

            {
                s16 ang = obj->angleS;
                if (ang != 0) {
                    s32 hw = w / 2;
                    s32 hh = h / 2;
                    u32 a = (u16)ang >> 8;
                    s32 cx = dx + hw;
                    s32 cy = dy + hh;
                    dx = (cx * gCosineTable[a] + cy * gSineTable[a]) / 0x4000 - hw;
                    dy = (-cx * gSineTable[a] + cy * gCosineTable[a]) / 0x4000 - hh;
                }
            }

            if (*(u32 *)&obj->pa != 0x01000100) {
                s32 pa = obj->pa;
                s32 pd;
                dx = dx * pa / 256;
                dx -= (w - w * pa / 256) / 2;
                pd = obj->pd;
                dy = dy * pd / 256;
                dy -= (h - h * pd / 256) / 2;
            }

            if (affine == 3) {
                dx -= w / 2;
                dy -= h / 2;
                w <<= 1;
                h <<= 1;
            }

            dx += obj->x;
            dy += obj->y;
            if (dx >= -w && dx <= 0xEF && dy >= -h && dy <= 0x9F) {
                s32 prioBits;
                struct OamNode *oam;
                s32 key;
                prio = prios[(part->byte5 >> 2) & 3];
                prioBits = prio << 10;
                key = (prio << 30) | (obj->group << 14);
                key = key | (*ctr << 7);
                key = key | index;
                node->key = key;
                (*ctr)++;

                if (affine != 0 && sub == 0) {
                    slotIdx = (part->byte3 >> 4) & 3;
                    slotIdx ^= ((struct RecObjCtrl *)obj)->hflip | (((struct RecObjCtrl *)obj)->vflip << 1);
                    if (slotTable[slotIdx] == -1) {
                        slotTable[slotIdx] = slotNext;
                        slotNext++;
                        ((struct RecObjCtrl *)obj)->slots++;
                    }
                }

                node->attr3 = 0;
                oam = node;
                {
                    s32 a0;
                    if (((struct FlipBits *)&obj->flip)->b23 != 0) {
                        a0 = ((struct FlipBits *)&obj->flip)->b23 << 10;
                        f1.v = part->flags1;
                    } else {
                        f1.v = part->flags1;
                        a0 = (f1.v & 0xC) << 8;
                    }
                    a0 |= (((f1.v & 0xF0) | affine) << 8) | (((struct FlipBits *)&obj->flip)->b4 << 12);
                    a0 |= dy & 0xFF;
                    oam->attr0 = a0;
                }

                if (affine != 0) {
                    s32 size = (part->byte3 & 0xC0) << 8;
                    s32 x9 = dx & 0x1FF;
                    s32 rot;
                    if (sub == 0) {
                        rot = slotTable[slotIdx] << 9;
                    } else {
                        rot = ((((u32)obj->ctrlLo << 26) >> 27) + ((part->byte3 & 0x3E) >> 1)) << 9;
                    }
                    oam->attr1 = rot | size | x9;
                } else {
                    s32 v = (part->byte3 & 0xC0)
                            | ((part->byte3 & 0x10) ^ (((struct RecObjCtrl *)obj)->hflip << 4));
                    oam->attr1 = ((v | ((part->byte3 & 0x20) ^ (((struct RecObjCtrl *)obj)->vflip << 5))) << 8)
                                 | (dx & 0x1FF);
                }

                {
                    s32 palIdx = (u32)part->byte5 >> 4;
                    s32 tile;
                    if (tilePtr == 0) {
                        tile = part->tile | ((part->byte5 & 3) << 8);
                    } else {
                        tile = *tilePtr;
                    }
                    oam->attr2 = prioBits | pal[palIdx] | ((obj->tileBase >> 5) + tile);
                    node = node->next;
                }
            }

            if (tilePtr != 0) {
                tilePtr++;
            }
            index++;
            part = (struct OamPart6 *)((u8 *)part + 6);
        } while (index < count);
    }

    *stream = (u32 *)part;
    return (u32)node;
}


struct OamPart5 {
    s8 dx;
    s8 dy;
    u8 form;
    u8 tile;
    u8 flags;
};

/* Writes the OAM entries for one rec object's parts that are on screen (their sprite-sized box
   must touch the screen): position and size from the part, the object's scale, flip, rotation
   and palette slots, with the object's affine slots shared through slotTable. Returns the next
   free OAM node. */
u32 draw_parts_rec5(struct OamNode *node, struct RecObj *obj,
                    u32 **stream, s32 count, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *keyCounter)
{
    u16 palSlots[16];
    s32 objMode;
    s32 prio;
    struct OamPart5 *part;
    s32 partIndex;
    s32 subKind;
    s32 affine;
    s32 slotIdx;
    s32 width, height, posX, posY;

    {
        u16 *palSlot = palSlots;
        s32 bit = 0;
        s32 mask = obj->palMask;
        if (mask != 0) {
            do {
                if (mask & 1) {
                    *palSlot = bit << 12;
                    palSlot++;
                }
                bit++;
                mask >>= 1;
            } while (mask != 0);
        }
    }

    {
        s32 angle = obj->angleS;
        if ((angle != 0 && (obj->flags29 & 0x80) == 0)
            || obj->scaleX > 0x100 || obj->scaleY > 0x100 || obj->pa > 0x100 || obj->pd > 0x100) {
            objMode = 3;
        } else if (*(u32 *)&obj->scaleX != 0x01000100) {
            objMode = 1;
        } else {
            objMode = *(u32 *)&obj->pa != *(u32 *)&obj->scaleX;
        }
    }

    part = (struct OamPart5 *)*stream;
    partIndex = 0;

    if (partIndex < count) {
        do {
            subKind = (part->flags >> 2) & 3;
            affine = 3;
            if (objMode != 3) {
                affine = objMode;
                if (subKind != 0) {
                    affine = subKind;
                }
            }
            {
                const u8 *sizeEntry = gOamSizeTable + (((u32)part->flags >> 4) << 1);
                width = sizeEntry[0];
                height = sizeEntry[1];
            }
            posX = part->dx;
            posY = part->dy;
            if (subKind == 3) {
                posX += width / 2;
                posY += height / 2;
            }

            if (obj->scaleX != 0x100) {
                width <<= 8;
                posX *= obj->scaleX;
                posX -= (width - width * obj->scaleX / 256) / 2;
                posX /= 256;
                width /= 256;
            }
            if (obj->flip & 0x40) {
                posX = -posX - width;
            }

            if (obj->scaleY != 0x100) {
                height <<= 8;
                posY *= obj->scaleY;
                posY -= (height - height * obj->scaleY / 256) / 2;
                posY /= 256;
                height /= 256;
            }
            if (obj->flip & 0x80) {
                posY = -posY - height;
            }

            {
                s16 ang = obj->angleS;
                if (ang != 0) {
                    s32 halfW = width / 2;
                    s32 halfH = height / 2;
                    u32 a = (u16)ang >> 8;
                    s32 cx = posX + halfW;
                    s32 cy = posY + halfH;
                    posX = (cx * gCosineTable[a] + cy * gSineTable[a]) / 0x4000 - halfW;
                    posY = (-cx * gSineTable[a] + cy * gCosineTable[a]) / 0x4000 - halfH;
                }
            }

            if (*(u32 *)&obj->pa != 0x01000100) {
                s32 pa = obj->pa;
                s32 pd;
                posX = posX * pa / 256;
                posX -= (width - width * pa / 256) / 2;
                pd = obj->pd;
                posY = posY * pd / 256;
                posY -= (height - height * pd / 256) / 2;
            }

            if (affine == 3) {
                posX -= width / 2;
                posY -= height / 2;
                width <<= 1;
                height <<= 1;
            }

            posX += obj->x;
            posY += obj->y;
            if (posX >= -width && posX <= 0xEF && posY >= -height && posY <= 0x9F) {
                struct OamNode *oam;
                s32 key;
                if ((part->flags >> 1) & 1) {
                    prio = (((u32)obj->priority << 28) >> 30) << 10;
                } else {
                    prio = ((u32)obj->priority << 30) >> 20;
                }
                key = (prio << 20) | (obj->group << 14);
                key = key | (*keyCounter << 7);
                key = key | partIndex;
                node->key = key;
                (*keyCounter)++;

                if (affine != 0 && subKind == 0) {
                    slotIdx = part->form >> 2;
                    slotIdx &= 3;
                    slotIdx ^= ((struct RecObjCtrl *)obj)->hflip | (((struct RecObjCtrl *)obj)->vflip << 1);
                    if (slotTable[slotIdx] == -1) {
                        slotTable[slotIdx] = slotNext;
                        slotNext++;
                        ((struct RecObjCtrl *)obj)->slots++;
                    }
                }

                node->attr3 = 0;
                oam = node;
                {
                    s32 attr0Val = *(u16 *)&obj->ctrlLo & 0x3C00;
                    attr0Val |= (part->flags & 0xC0) << 8;
                    attr0Val |= affine << 8;
                    attr0Val |= posY & 0xFF;
                    oam->attr0 = attr0Val;
                }

                if (affine != 0) {
                    s32 sizeBits = (part->flags & 0x30) << 10;
                    s32 xLow = posX & 0x1FF;
                    s32 rot;
                    if (subKind == 0) {
                        rot = slotTable[slotIdx];
                    } else {
                        rot = (((u32)obj->ctrlLo << 26) >> 27) + (part->form & 0xF);
                    }
                    oam->attr1 = (rot << 9) | sizeBits | xLow;
                } else {
                    s32 sizeBits = part->flags & 0x30;
                    s32 hvFlags = (u8)(part->form & 4) ^ (((struct RecObjCtrl *)obj)->hflip << 2);
                    hvFlags |= (u8)(part->form & 8) ^ (((struct RecObjCtrl *)obj)->vflip << 3);
                    node->attr1 = ((sizeBits | hvFlags) << 10) | (posX & 0x1FF);
                }

                {
                    s32 palIdx = (u32)part->form >> 4;
                    s32 tile;
                    if (tilePtr == 0) {
                        tile = part->tile | ((part->flags & 1) << 8);
                    } else {
                        tile = *tilePtr;
                    }
                    oam->attr2 = prio | palSlots[palIdx] | ((obj->tileBase >> 5) + tile);
                    node = node->next;
                }
            }

            if (tilePtr != 0) {
                tilePtr++;
            }
            partIndex++;
            part = (struct OamPart5 *)((u8 *)part + 5);
        } while (partIndex < count);
    }

    *stream = (u32 *)part;
    return (u32)node;
}

/* Writes the OAM entries for one sprite record's parts. The palette slots come from obj->palMask;
 * the draw mode (0 plain, 1 affine, 3 affine double-size) from the object's angle and scale; each part
 * is placed with its scale, flip and rotation, gets a sort key, and is written only when it lies on
 * screen. Returns the next free OAM node. */
u32 draw_parts_rec4(struct OamNode *node, struct RecObj *obj,
                    u32 **stream, s32 count, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr)
{
    u16 palSlots[16];
    s32 oamMode;
    s32 prio;
    struct OamPart *part;
    s32 partIndex;
    s32 partFlags;
    s32 slotIdx;
    s32 w, h, dx, dy;

    {
        u16 *palOut = palSlots;
        s32 palIndex = 0;
        s32 bits = obj->palMask;
        if (bits != 0) {
            do {
                if (bits & 1) {
                    *palOut = palIndex << 12;
                    palOut++;
                }
                palIndex++;
                bits >>= 1;
            } while (bits != 0);
        }
    }

    {
        s32 angle = obj->angleS;
        if ((angle != 0 && (obj->flags29 & 0x80) == 0)
            || obj->scaleX > 0x100 || obj->scaleY > 0x100 || obj->pa > 0x100 || obj->pd > 0x100) {
            oamMode = 3;
        } else {
            oamMode = 1;
            if (angle == 0 && *(u32 *)&obj->scaleX == 0x01000100) {
                oamMode = *(u32 *)&obj->pa != *(u32 *)&obj->scaleX;
            }
        }
    }

    prio = ((u32)obj->priority << 30) >> 20;
    part = (struct OamPart *)*stream;
    partIndex = 0;

    if (partIndex < count) {
        do {
            partFlags = part->flags;
            {
                const u8 *sz = gOamSizeTable + (((u32)partFlags >> 4) << 1);
                w = sz[0];
                h = sz[1];
            }
            dx = part->dx;
            dy = part->dy;

            if (obj->scaleX != 0x100) {
                w <<= 8;
                dx *= obj->scaleX;
                dx -= (w - w * obj->scaleX / 256) / 2;
                dx /= 256;
                w /= 256;
            }
            if (obj->flip & 0x40) {
                dx = -dx - w;
            }

            if (obj->scaleY != 0x100) {
                h <<= 8;
                dy *= obj->scaleY;
                dy -= (h - h * obj->scaleY / 256) / 2;
                dy /= 256;
                h /= 256;
            }
            if (obj->flip & 0x80) {
                dy = -dy - h;
            }

            {
                s16 ang = obj->angleS;
                if (ang != 0) {
                    s32 hw = w / 2;
                    s32 hh = h / 2;
                    u32 angleIdx = (u16)ang >> 8;
                    s32 cx = dx + hw;
                    s32 cy = dy + hh;
                    dx = (cx * gCosineTable[angleIdx] + cy * gSineTable[angleIdx]) / 0x4000 - hw;
                    dy = (-cx * gSineTable[angleIdx] + cy * gCosineTable[angleIdx]) / 0x4000 - hh;
                }
            }

            if (*(u32 *)&obj->pa != 0x01000100) {
                s32 pa = obj->pa;
                s32 pd;
                dx = dx * pa / 256;
                dx -= (w - w * pa / 256) / 2;
                pd = obj->pd;
                dy = dy * pd / 256;
                dy -= (h - h * pd / 256) / 2;
            }

            if (oamMode == 3) {
                dx -= w / 2;
                dy -= h / 2;
                w <<= 1;
                h <<= 1;
            }

            dx += obj->x;
            dy += obj->y;
            if (dx >= -w && dx <= 0xEF && dy >= -h && dy <= 0x9F) {
                register struct OamNode *oam asm("r4");
                s32 key = (prio << 20) | (obj->group << 14);
                key = key | (*ctr << 7);
                key = key | partIndex;
                node->key = key;
                (*ctr)++;

                if (oamMode != 0) {
                    s32 form = (u32)partFlags >> 2;
                    slotIdx = (form & 3) ^ (((struct RecObjCtrl *)obj)->hflip
                                            | (((struct RecObjCtrl *)obj)->vflip << 1));
                    if (slotTable[slotIdx] == -1) {
                        slotTable[slotIdx] = slotNext;
                        slotNext++;
                        ((struct RecObjCtrl *)obj)->slots++;
                    }
                }

                node->attr3 = 0;
                oam = node;
                {
                    s32 attr0 = *(u16 *)&obj->ctrlLo & 0x3C00;
                    attr0 |= (partFlags & 0xC0) << 8;
                    attr0 |= oamMode << 8;
                    attr0 |= dy & 0xFF;
                    oam->attr0 = attr0;
                }

                if (oamMode != 0) {
                    s32 sizeBits = (partFlags & 0x30) << 10;
                    s32 v = sizeBits | (slotTable[slotIdx] << 9);
                    node->attr1 = v | (dx & 0x1FF);
                } else {
                    s32 v = ((partFlags & 0x3C) ^ ((((struct RecObjCtrl *)obj)->hflip << 2)
                                                   | (((struct RecObjCtrl *)obj)->vflip << 3))) << 10;
                    node->attr1 = v | (dx & 0x1FF);
                }

                {
                    s32 palIdx = partFlags & 3;
                    s32 tile;
                    if (tilePtr == 0) {
                        tile = part->tile;
                    } else {
                        tile = *tilePtr;
                    }
                    oam->attr2 = prio | palSlots[palIdx] | ((obj->tileBase >> 5) + tile);
                    node = node->next;
                }
            }

            if (tilePtr != 0) {
                tilePtr++;
            }
            partIndex++;
            part++;
        } while (partIndex < count);
    }

    *stream = (u32 *)part;
    return (u32)node;
}

/* Writes the OAM entries for one rec object's parts that are on screen, all with the object's
   single palette: position and size from the part, the object's scale, flip, rotation and
   priority (bit 1 of the part's flags picks which of the two priority fields), with the
   object's affine slots shared through slotTable. Returns the next free OAM node. */
u32 draw_parts_one_pal(struct OamNode *node, struct RecObj *obj, u32 **stream, s32 count, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr)
{
    struct Prio4 { u8 p0 : 2; u8 p1 : 2; u8 p2 : 2; u8 p3 : 2; } __attribute__((packed));
    s32 palBits;
    s32 mode;
    s32 prio;
    struct OamPart *part;
    s32 index;
    s32 flags;
    s32 slotIdx;
    s32 w, h, dx, dy;

    palBits = 0;
    {
        s32 mask = obj->palMask;
        while (low_byte_bit_clear(mask)) {
            palBits++;
            mask >>= 1;
        }
    }
    palBits <<= 12;

    {
        s32 angle = obj->angleS;
        if ((angle != 0 && (obj->flags29 & 0x80) == 0)
            || obj->scaleX > 0x100 || obj->scaleY > 0x100 || obj->pa > 0x100 || obj->pd > 0x100) {
            mode = 3;
        } else {
            mode = 1;
            if (angle == 0 && *(u32 *)&obj->scaleX == 0x01000100) {
                mode = *(u32 *)&obj->pa != *(u32 *)&obj->scaleX;
            }
        }
    }

    part = (struct OamPart *)*stream;
    index = 0;

    if (index < count) {
        do {
            flags = part->flags;
            {
                const u8 *sz = gOamSizeTable + (((u32)flags >> 4) << 1);
                w = sz[0];
                h = sz[1];
            }
            dx = part->dx;
            dy = part->dy;

            if (obj->scaleX != 0x100) {
                w <<= 8;
                dx *= obj->scaleX;
                dx -= (w - w * obj->scaleX / 256) / 2;
                dx /= 256;
                w /= 256;
            }

            if (obj->flip & 0x40) {
                dx = -dx - w;
            }

            if (obj->scaleY != 0x100) {
                h <<= 8;
                dy *= obj->scaleY;
                dy -= (h - h * obj->scaleY / 256) / 2;
                dy /= 256;
                h /= 256;
            }
            if (obj->flip & 0x80) {
                dy = -dy - h;
            }

            {
                s16 ang = obj->angleS;
                if (ang != 0) {
                    s32 hw = w / 2;
                    s32 hh = h / 2;
                    u32 angleIdx = (u16)ang >> 8;
                    s32 cx = dx + hw;
                    s32 cy = dy + hh;
                    dx = (cx * gCosineTable[angleIdx] + cy * gSineTable[angleIdx]) / 0x4000 - hw;
                    dy = (-cx * gSineTable[angleIdx] + cy * gCosineTable[angleIdx]) / 0x4000 - hh;
                }
            }

            if (*(u32 *)&obj->pa != 0x01000100) {
                s32 pa = obj->pa;
                s32 pd;
                dx = dx * pa / 256;
                dx -= (w - w * pa / 256) / 2;
                pd = obj->pd;
                dy = dy * pd / 256;
                dy -= (h - h * pd / 256) / 2;
            }

            if (mode == 3) {
                dx -= w / 2;
                dy -= h / 2;
                w <<= 1;
                h <<= 1;
            }

            dx += obj->x;
            dy += obj->y;
            if (dx >= -w && dx <= 0xEF && dy >= -h && dy <= 0x9F) {
                struct OamNode *oam;
                s32 key;

                if (((u32)flags >> 1) & 1) {
                    prio = ((struct Prio4 *)&obj->priority)->p1 << 10;
                } else {
                    prio = ((struct Prio4 *)&obj->priority)->p0 << 10;
                }
                key = (prio << 20) | (obj->group << 14);
                key = key | (*ctr << 7);
                key = key | index;
                node->key = key;
                (*ctr)++;

                if (mode != 0) {
                    slotIdx = (u32)flags >> 2;
                    slotIdx &= 3;
                    slotIdx ^= ((struct RecObjCtrl *)obj)->hflip | (((struct RecObjCtrl *)obj)->vflip << 1);
                    if (slotTable[slotIdx] == -1) {
                        slotTable[slotIdx] = slotNext;
                        slotNext++;
                        ((struct RecObjCtrl *)obj)->slots += 1;
                    }
                }

                node->attr3 = 0;
                oam = node;
                {
                    s32 attr0 = *(u16 *)&obj->ctrlLo & 0x3C00;
                    attr0 |= (flags & 0xC0) << 8;
                    attr0 |= mode << 8;
                    attr0 |= dy & 0xFF;
                    oam->attr0 = attr0;
                }

                if (mode != 0) {
                    s32 size = (flags & 0x30) << 10;
                    s32 v = size | (slotTable[slotIdx] << 9);
                    node->attr1 = v | (dx & 0x1FF);
                } else {
                    s32 v = ((flags & 0x3C) ^ ((((struct RecObjCtrl *)obj)->hflip << 2) | (((struct RecObjCtrl *)obj)->vflip << 3))) << 10;
                    node->attr1 = v | (dx & 0x1FF);
                }

                {
                    s32 tile;
                    if (tilePtr == 0) {
                        tile = part->tile | ((flags & 1) << 8);
                    } else {
                        tile = *tilePtr;
                    }
                    oam->attr2 = prio | palBits | ((obj->tileBase >> 5) + tile);
                    node = node->next;
                }
            }

            if (tilePtr != 0) {
                tilePtr++;
            }
            index++;
            part++;
        } while (index < count);
    }

    *stream = (u32 *)part;
    return (u32)node;
}

struct OamPart3 {
    u8 x;
    u8 y;
    u8 tile;
};

u32 draw_parts_one_pal_rec3(struct OamNode *node, struct RecObj *obj, u32 **streamIn, s32 count, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr)
{
  s32 pal;
  s32 mode;
  s32 prio;
  struct OamPart3 *part;
  s32 index;
  s32 b0;
  s32 b1;
  s32 b2;
  s32 w;
  s32 h;
  s32 x;
  s32 y;
  s32 angle;
  s32 offMask;
  s32 offSign;
  pal = 0;
  {
    s32 mask = obj->palMask;
    while (low_byte_bit_clear(mask))
    {
      pal++;
      mask >>= 1;
    }

  }
  pal = pal << 12;
  angle = obj->angleS;
  if ((angle != 0 && (obj->flags29 & 0x80) == 0) || obj->scaleX > 0x100 || obj->scaleY > 0x100 || obj->pa > 0x100 || obj->pd > 0x100)
  {
    mode = 3;
  }
  else
  {
    mode = 1;
    if ((angle == 0) && ((*((u32 *) (&obj->scaleX))) == 0x01000100))
    {
      mode = (*((u32 *) (&obj->pa))) != (*((u32 *) (&obj->scaleX)));
    }
  }
  prio = (((u32) obj->priority) << 30) >> 20;
  part = (struct OamPart3 *) (*streamIn);
  offMask = 0x3F;
  offSign = 0x20;
  index = 0;
  if (index < count)
  {
    do
    {
      b0 = part->x;
      b1 = part->y;
      b2 = part->tile;
      {
        const u8 *sz = gOamSizeTable + (((((u32) b0) >> 6) << 3) + ((((u32) b1) >> 6) << 1));
        w = sz[0];
        h = sz[1];
      }
      x = b0 & offMask;
      if ((x & offSign) != 0)
      {
        x |= 0xFFFFFFC0;
      }
      y = b1 & offMask;
      if ((y & offSign) != 0)
      {
        y |= 0xFFFFFFC0;
      }
      if (obj->scaleX != 0x100)
      {
        w <<= 8;
        x *= obj->scaleX;
        x -= (w - ((w * obj->scaleX) / 0x100)) / 2;
        x /= 0x100;
        w /= 0x100;
      }
      if ((obj->flip & 0x40) != 0)
      {
        x = (-x) - w;
      }
      if (obj->scaleY != 0x100)
      {
        h <<= 8;
        y *= obj->scaleY;
        y -= (h - ((h * obj->scaleY) / 0x100)) / 2;
        y /= 0x100;
        h /= 0x100;
      }
      if ((obj->flip & 0x80) != 0)
      {
        y = (-y) - h;
      }
      if ((*((u16 *) (&obj->angleS))) != 0)
      {
        s32 hw = w / 2;
        s32 hh = h / 2;
        s32 ang = ((*((u16 *) (&obj->angleS))) >> 8) & 0xFF;
        s32 cx = x + hw;
        s32 cy = y + hh;
        x = (((cx * gCosineTable[ang]) + (cy * gSineTable[ang])) / 0x4000) - hw;
        y = ((((-cx) * gSineTable[ang]) + (cy * gCosineTable[ang])) / 0x4000) - hh;
      }
      if ((*((u32 *) (&obj->pa))) != 0x01000100)
      {
        s32 pa = obj->pa;
        s32 pd;
        x = (x * pa) / 0x100;
        x -= (w - ((w * pa) / 0x100)) / 2;
        pd = obj->pd;
        y = (y * pd) / 0x100;
        y -= (h - ((h * pd) / 0x100)) / 2;
      }
      if (mode == 3)
      {
        x -= w / 2;
        y -= h / 2;
        w <<= 1;
        h <<= 1;
      }
      x += obj->x;
      y += obj->y;
      if ((((x >= (-w)) && (x <= 0xEF)) && (y >= (-h))) && (y <= 0x9F))
      {
        struct OamNode *oam;
        s32 key = (prio << 20) | (obj->group << 14);
        u32 slotKey;
        key = key | ((*ctr) << 7);
        key = key | index;
        node->key = key;
        (*ctr)++;
        slotKey = (((u32) b2) >> 7) ^ (((((u32) obj->flip) << 25) >> 31) | ((obj->flip >> 7) << 1));
        if (mode != 0)
        {
          if (slotTable[slotKey] == (-1))
          {
            slotTable[slotKey] = (u8) slotNext;
            slotNext++;
            ((struct RecObjCtrl *) obj)->slots++;
          }
        }
        node->attr3 = 0;
        oam = node;
        oam->attr0 = ((((*((u16 *) (&obj->ctrlLo))) & 0x3C00) | ((b0 & 0xC0) << 8)) | (mode << 8)) | (y & 0xFF);
        if (mode != 0)
        {
          node->attr1 = ((b1 & 0xC0) << 8) | (((s32) slotTable[slotKey]) << 9) | (x & 0x1FF);
        }
        else
        {
          node->attr1 = (((b1 & 0xC0) << 8) | (slotKey << 12)) | (x & 0x1FF);
        }
        {
          s32 tile;
          if (!tilePtr)
          {
            tile = b2 & 0x7F;
          }
          else
          {
            tile = *tilePtr;
          }
          oam->attr2 = (pal | prio) | (((*((u16 *) (&obj->tileBase))) >> 5) + tile);
          node = node->next;
        }
      }
      if (tilePtr != 0)
      {
        tilePtr++;
      }
      index++;
      part = (struct OamPart3 *) (((u8 *) part) + 3);
    }
    while (index < count);
  }
  *streamIn = (u32 *) part;
  return (u32) node;
}


u32 draw_parts_one_pal_rec3_plain(struct OamNode *nodeIn, struct RecObj *obj, u32 **streamIn, s32 countIn, u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr)
{
  u32 **stream;
  s32 count;
  s32 pal;
  s32 mode;
  s32 prio;
  struct OamPart3 *part;
  s32 index;
  unsigned char b0;
  unsigned char b1;
  unsigned char b2;
  s32 w;
  s32 h;
  s32 x;
  s32 y;
  s32 angle;
  s32 offMask;
  s32 offSign;
  nodeIn = nodeIn;
  stream = streamIn;
  count = countIn;
  pal = 0;
  {
    s32 mask = obj->palMask;
    while (low_byte_bit_clear(mask))
    {
      pal++;
      mask >>= 1;
    }

  }
  pal = pal << 12;
  angle = obj->angleS;
  if ((((((angle != 0) && ((obj->flags29 & 0x80) == 0)) || (obj->scaleX > 0x100)) || (obj->scaleY > 0x100)) || (obj->pa > 0x100)) || (obj->pd > 0x100))
  {
    mode = 3;
  }
  else
  {
    mode = 1;
    if ((angle == 0) && ((*((u32 *) (&obj->scaleX))) == 0x01000100))
    {
      mode = (*((u32 *) (&obj->pa))) != (*((u32 *) (&obj->scaleX)));
    }
  }
  prio = (((u32) obj->priority) << 30) >> 20;
  part = (struct OamPart3 *) (*stream);
  offMask = 0x3F;
  offSign = 0x20;
  index = 0;
  if (index < count)
  {
    do
    {
      b0 = part->x;
      b1 = part->y;
      b2 = part->tile;
      {
        const u8 *sz = gOamSizeTable + (((((u32) b0) >> 6) << 3) + ((((u32) b1) >> 6) << 1));
        w = sz[0];
        h = sz[1];
      }
      x = b0 & offMask;
      if ((x & offSign) != 0)
      {
        x |= 0xFFFFFFC0;
      }
      y = b1 & offMask;
      if ((y & offSign) != 0)
      {
        y |= 0xFFFFFFC0;
      }
      if (obj->scaleX != 0x100)
      {
        w <<= 8;
        x *= obj->scaleX;
        x -= (w - w * obj->scaleX / 256) / 2;
        x /= 256;
        w /= 256;
      }
      if (obj->flip & 0x40)
      {
        x = (-x) - w;
      }
      if (obj->scaleY != 0x100)
      {
        h <<= 8;
        y *= obj->scaleY;
        y -= (h - ((h * obj->scaleY) / 0x100)) / 2;
        y /= 0x100;
        h /= 0x100;
      }
      if (obj->flip & 0x80)
      {
        y = (-y) - h;
      }
      {
        s16 ang = obj->angleS;
        if (ang != 0)
        {
          s32 hw = w / 2;
          s32 hh = h / 2;
          u32 angleIdx = (u16)ang >> 8;
          s32 cx = x + hw;
          s32 cy = y + hh;
          x = (cx * gCosineTable[angleIdx] + cy * gSineTable[angleIdx]) / 0x4000 - hw;
          y = (-cx * gSineTable[angleIdx] + cy * gCosineTable[angleIdx]) / 0x4000 - hh;
        }
      }
      if ((*((u32 *) (&obj->pa))) != 0x01000100)
      {
        s32 pa = obj->pa;
        s32 pd;
        x = (x * pa) / 0x100;
        x -= (w - ((w * pa) / 0x100)) / 2;
        pd = obj->pd;
        y = (y * pd) / 0x100;
        y -= (h - ((h * pd) / 0x100)) / 2;
      }
      if (mode == 3)
      {
        x -= w / 2;
        y -= h / 2;
        w <<= 1;
        h <<= 1;
      }
      x += obj->x;
      y += obj->y;
      if ((((x >= (-w)) && (x <= 0xEF)) && (y >= (-h))) && (y <= 0x9F))
      {
        struct OamNode *oam;
        s32 key = (prio << 20) | (obj->group << 14);
        u32 slotKey;
        key = key | ((*ctr) << 7);
        key = key | index;
        nodeIn->key = key;
        (*ctr)++;
        slotKey = ((struct RecObjCtrl *)obj)->hflip | (((struct RecObjCtrl *)obj)->vflip << 1);
        if (mode != 0)
        {
          if (slotTable[slotKey] == (-1))
          {
            slotTable[slotKey] = (u8) slotNext;
            slotNext++;
            ((struct RecObjCtrl *)obj)->slots++;
          }
        }
        nodeIn->attr3 = 0;
        oam = nodeIn;
        oam->attr0 = ((((*((u16 *) (&obj->ctrlLo))) & 0x3C00) | ((b0 & 0xC0) << 8)) | (mode << 8)) | (y & 0xFF);
        if (mode != 0)
        {
          nodeIn->attr1 = ((b1 & 0xC0) << 8) | (((s32) slotTable[slotKey]) << 9) | (x & 0x1FF);
        }
        else
        {
          nodeIn->attr1 = ((b1 & 0xC0) << 8) | (slotKey << 12) | (x & 0x1FF);
        }
        {
          s32 tile = b2;
          if (tilePtr != 0)
          {
            tile = *tilePtr;
          }
          oam->attr2 = (pal | prio) | (((*((u16 *) (&obj->tileBase))) >> 5) + tile);
          nodeIn = nodeIn->next;
        }
      }
      if (tilePtr != 0)
      {
        tilePtr++;
      }
      index++;
      part = (struct OamPart3 *) (((u8 *) part) + 3);
    }
    while (index < count);
  }
  *stream = (u32 *) part;
  return (u32) nodeIn;
}
