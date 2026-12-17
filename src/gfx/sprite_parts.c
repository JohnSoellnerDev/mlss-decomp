/* Sprite object-list setup, E400 record decoding, sprite stepping and the OAM writers for
 * sprite parts. */

#include "global.h"
#include "struct/bits12.h"
#include "struct/rec_obj.h"
#include "struct/sys_bits888.h"
#include "struct/oam_node.h"
#include "ram_routines.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"

void cpu_fast_set(const void *src, void *dst, u32 ctl);

/* The object-list routines copied into one heap block (gUnk_03000D48, entry points
   gUnk_03000D4C / gUnk_03000D50) and the sprite-command handlers (gUnk_03000D58). */
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u32 gUnk_03000D50;
extern u32 gUnk_03000D58[];
extern u8 gUnk_03000D70;
extern u8 sprite_pass_hook[];
extern u8 sprite_emit_hook[];
extern u8 sprite_hook_c[];
extern u8 serial_routine_b[];
extern u8 serial_routine_a[];
extern u8 gUnk_08000AF0[];
extern u8 gHeapTagSpriteBuffers[];

#define ROUTINE_SIZE(start, end) ((u32)(end) - (u32)(start))

/* The ends of the three routine blocks setup_sprite_buffers copies. Each is the address of the
   next routine, but the original loads it from a literal pool entry of its own, so it was a
   symbol of its own (as SERIAL_ROUTINE_B_END in code_0801ABFC.c). Spelled from symbols the
   function doesn't otherwise use (so the compiler neither merges nor folds them) until
   config/symbols.txt gets dup= names for them. */
#define SPRITE_PASS_HOOK_END (serial_routine_a - 0xD4) /* = sprite_emit_hook, 0x080008B8 */
#define SPRITE_EMIT_HOOK_END (gUnk_08000AF0 - 0x200)  /* = sprite_hook_c, 0x080008F0 */
#define SPRITE_HOOK_C_END serial_routine_b             /* 0x08000914 */
extern u32 gRomDefaults[];
extern u16 gRomAllocSizes[];
extern const u8 *gRomAllocTags[];
void cpu_set(const void *src, void *dst, u32 ctl);

/* Sets up the sprite code: copies the three object-list routines (pass hook, emit hook and a
 * third hook) into one heap block, then fills the sprite-command handler table: for each ROM
 * handler bit set in mask it loads a fresh copy in the heap, otherwise it uses the ROM default.
 * mask is kept in gUnk_03000D70 for the teardown. */
void setup_sprite_buffers(u8 mask)
{
    u32 zeroWord;
    s32 i;

    gUnk_03000D48 = (u32)heap_alloc_raw(0, ROUTINE_SIZE(sprite_pass_hook, SPRITE_PASS_HOOK_END)
                                               + ROUTINE_SIZE(sprite_emit_hook, SPRITE_EMIT_HOOK_END)
                                               + ROUTINE_SIZE(sprite_hook_c, SPRITE_HOOK_C_END),
                                        gHeapTagSpriteBuffers);
    cpu_set(sprite_pass_hook, (void *)gUnk_03000D48,
            ((ROUTINE_SIZE(sprite_pass_hook, SPRITE_PASS_HOOK_END) / 4) & 0x1FFFFF) | 0x4000000);
    gUnk_03000D4C = gUnk_03000D48 + ROUTINE_SIZE(sprite_pass_hook, SPRITE_PASS_HOOK_END);
    cpu_set(sprite_emit_hook, (void *)gUnk_03000D4C,
            ((ROUTINE_SIZE(sprite_emit_hook, SPRITE_EMIT_HOOK_END) / 4) & 0x1FFFFF) | 0x4000000);
    gUnk_03000D50 = gUnk_03000D4C + ROUTINE_SIZE(sprite_emit_hook, SPRITE_EMIT_HOOK_END);
    cpu_set(sprite_hook_c, (void *)gUnk_03000D50,
            ((ROUTINE_SIZE(sprite_hook_c, SPRITE_HOOK_C_END) / 4) & 0x1FFFFF) | 0x4000000);
    zeroWord = 0;
    cpu_set(&zeroWord, gUnk_03000D58, 0x05000006);
    for (i = 0; i < 6; i++)
    {
        if ((mask >> i) & 1)
        {
            gUnk_03000D58[i] = (u32)heap_alloc_raw(0, gRomAllocSizes[i], gRomAllocTags[i]);
            cpu_set((void *)gRomDefaults[i], (void *)gUnk_03000D58[i], (gRomAllocSizes[i] / 4) | 0x4000000);
            gUnk_03000D58[i] = gUnk_03000D58[i] + 1;
        }
        else
        {
            gUnk_03000D58[i] = gRomDefaults[i];
        }
    }
    gUnk_03000D70 = mask;
}

extern u8 gSys[];
extern u32 gUnk_03000C78;
extern void (*gUnk_03000C84)(const void *src, void *dst); /* the RAM copy of the decompressor */
void sub_0800063C(void);

/* RecObj's flag bytes and the 9-bit length at +0x28 as bits at their own offsets */
struct RecObjBits
{
    u8 filler0[0x11];
    u8 lo5_11 : 5;
    u8 bit5_11 : 1;
    u8 bit6_11 : 1;
    u8 bit7_11 : 1;
    u8 bit0_12 : 1;
    u8 mode_12 : 2;
    u8 bit3_12 : 1;
    u8 bit4_12 : 1;
    u8 bit5_12 : 1;
    u8 hi2_12 : 2;
    u8 lo2_13 : 2;
    u8 rest_13 : 6;
    u8 filler14[0x28 - 0x14];
    u16 len28 : 9;
    u16 rest28 : 7;
};

void obj_load_record(struct RecObj *obj, u32 id, s32 cell, void (*cb)(void *, s32), s32 cbArg)
{
    u8 *tab = obj->tab38;
    u8 *base;
    u8 *rec;
    u8 *src;
    u32 w;
    u32 first;
    u32 b;
    s32 idx;
    s32 len;
    s32 step;
    u8 *p23;
    s8 *p20;

    base = tab - (tab[0] | (tab[1] << 8));
    w = tab[4] | (tab[5] << 8);
    obj->byte27 = (w >> 9) + 1;
    ((struct RecObjBits *)obj)->len28 = (w & 0x1FF) + 1;
    ((struct RecObjBits *)obj)->bit5_11 = tab[6] >> 7;
    obj->byte26 = (tab[6] & 0x7F) + 1;
    obj->byte24 = tab[7];
    rec = tab + (tab[id * 2 + 8] | (tab[id * 2 + 9] << 8));
    ((struct RecObjBits *)obj)->bit4_12 = 0;
    ((struct RecObjBits *)obj)->mode_12 = 0;
    obj->cb5C = cb;
    obj->cbArg60 = cbArg;
    if (cell == -1)
    {
        obj->cell23 = 0;
        ((struct RecObjBits *)obj)->bit3_12 = 0;
        ((struct RecObjBits *)obj)->bit5_12 = 1;
        obj->step20 = 0x10;
        src = obj->ptr44;
        p23 = &obj->cell23;
        p20 = &obj->step20;
        if (src != NULL && *src != 1)
            decode_e400(src, tab);
        if (obj->data50 != NULL)
        {
            if (*obj->ptr48 == 1 && ((obj->flags29 & 0x20) || gUnk_03000C78 != (u32)sub_0800063C))
            {
                s32 size;
                s32 n;
                s32 d;

                size = ((struct RecObjBits *)obj)->len28 << 5;
                n = read_varlen_plus1(obj->data50);
                d = size - n;
                if (d > 0)
                {
                    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->buf4C + n, d);
                    ((struct RecObjBits *)obj)->len28 = n / 0x20;
                }
                gUnk_03000C84((const void *)obj->ptr48[1], (void *)obj->ptr48[2]);
                *obj->ptr48 = 0;
                obj->data50 = NULL;
                ((struct RecObjBits *)obj)->hi2_12 = ((struct SysBits888 *)gSys)->bit5_2 + 1;
            }
        }
        if (obj->data50 == NULL && obj->ptr44 == NULL)
            ((struct RecObjBits *)obj)->hi2_12 = ((struct SysBits888 *)gSys)->bit5_2 + 1;
        if (obj->unk54 != 0)
            ((struct RecObjBits *)obj)->lo2_13 = ((struct SysBits888 *)gSys)->bit5_2 + 1;
    }
    else
    {
        obj->cell23 = cell;
        p23 = &obj->cell23;
        p20 = &obj->step20;
    }
    first = rec[0];
    if (first == 0)
    {
        b = rec[1];
        if ((b & 0xC0) != 0)
        {
            rec = tab + (tab[(b & 0x3F) * 2 + 8] | (tab[(b & 0x3F) * 2 + 9] << 8));
            ((struct RecObjBits *)obj)->bit6_11 = b >> 6;
            ((struct RecObjBits *)obj)->bit7_11 = b >> 7;
            first = rec[0];
        }
    }
    idx = *p23 * 2 + 1;
    obj->frame22 = rec[idx];
    len = rec[idx + 1] << 4;
    step = *p20;
    if (step < 0)
        step = -step;
    obj->remaining2A = len + step;
    obj->id21 = id;
    obj->count25 = first;
    obj->travelled2C = 0;
    obj->table3C = rec;
    obj->result40 = (s32)(base + (base[obj->frame22 * 2 + 1] | (base[obj->frame22 * 2 + 2] << 8)));
    obj->flags29 |= 0x40;
}

extern const u8 gKindTag[];
extern const u8 gE400RecordSizes[];
/* Decodes an E400 tile block: each of its entries is a list of records (kind selects the record layout
   and how the value is read). Each record's value is mapped through the entry's ranges (start, length,
   output offset) into one output row, with a stride between rows. out is the first output row, src the
   block's header; the result is written to out. */
void decode_e400(u8 *out, u8 *src)
{
    u8 *block;
    s32 stride;
    s32 entry_count;
    u16 *ranges;
    u16 *range_dst;
    u16 *range;
    s32 entry;
    s32 rec;
    s32 range_i;
    s32 range_j;
    u8 *p;
    u8 *q;
    s32 n;
    u32 kind;
    s32 recSize;
    s32 m;
    u8 *next;
    u16 acc;
    s32 v;

    block = src - (src[0] | (src[1] << 8));
    stride = (src[6] & 0x7F) + 1;
    entry_count = block[0];
    ranges = heap_alloc(0x300, 0, gKindTag, 0);
    *out++ = 1;
    for (entry = 0; entry < entry_count; entry++)
    {
        p = block + (block[entry * 2 + 1] | (block[entry * 2 + 2] << 8));
        n = *p++;
        if (n & 0x80)
        {
            n &= 0x7F;
            p += n * 6;
            n = *p++;
        }
        kind = *p++;
        recSize = gE400RecordSizes[kind];
        q = p + n * recSize;
        m = *q++;
        acc = 0;
        range_dst = ranges;
        next = out + stride;
        for (range_i = 0; range_i < m; range_i++, q += 3, range_dst += 3)
        {
            range_dst[0] = q[0] | (q[1] << 8);
            range_dst[1] = q[2];
            range_dst[2] = acc;
            acc += q[2];
        }
        for (rec = 0; rec < n; rec++, p += recSize)
        {
            switch (kind)
            {
            case 0:
                v = p[4] + ((p[5] & 3) << 8);
                break;
            case 1:
                v = p[3] + ((p[4] & 1) << 8);
                break;
            case 3:
                v = p[2] + ((p[3] & 1) << 8);
                break;
            case 4:
                v = p[2] & 0x7F;
                break;
            case 2:
            case 5:
                v = p[2];
                break;
            }
            range = ranges;
            for (range_j = 0; range_j < m; range_j++, range += 3)
            {
                if (v >= range[0] && v < range[0] + range[1])
                {
                    out[rec] = v - range[0] + range[2];
                    break;
                }
            }
        }
        out = next;
    }
    if (ranges != NULL)
        heap_free_a(ranges);
}

struct SpriteStepObj
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0xD];
    s8 step20;
    u8 filler21;
    u8 frame22;
    u8 cell23;
    u8 filler24;
    u8 count25;
    u8 filler26[3];
    u8 unk29;
    s16 remaining2A;
    s16 travelled2C;
    u8 filler2E[0xA];
    u8 *tab38;
    u8 *table3C;
    s32 result40;
    u8 *ptr44;
    u8 **ptr48;
    u8 filler4C[0x10];
    void (*cb5C)(void *, s32);
    s32 cbArg60;
};

/*
 * Advances a sprite's record animation by its speed (step20; the sign is the direction). The record's
 * cell table holds (frame, duration) pairs: when the time left in the cell runs out, the animation moves
 * to the next cell, wrapping at the ends, and the frame's graphics pointer (result40) is updated. Mode 1
 * plays once and stops on the last cell; mode 2 holds the last frame. Then calls the record's callback
 * when flag 2 is set or it has just wrapped.
 */
void sprite_step_e6a0(void *spr)
{
    struct SpriteStepObj *s = spr;
    u8 *table;
    s32 count;
    s32 frame;
    s32 travelled;
    s32 dir;
    s32 remaining;
    s32 cell;
    s32 step;
    s32 store;
    s32 idx;
    u8 *p20;
    u8 *p22;
    u8 *p23;
    void (*hook)(void *, s32);
    void (*cb)(void *, s32);

    if (s->ptr48 != 0 && *(s32 *)s->ptr48 != 0)
    {
        goto tail;
    }
    if (s->ptr44 != 0 && *s->ptr44 != 1)
    {
        goto tail;
    }
    if ((s->flags12 & 0x30) != 0)
    {
        goto tail;
    }
    dir = ((struct Bits12 *)&s->flags12)->bit3;
    ((struct Bits12 *)&s->flags12)->bit3 = 0;
    table = s->table3C;
    count = s->count25;
    travelled = s->travelled2C;
    remaining = s->remaining2A;
    cell = s->cell23;
    frame = s->frame22;
    step = s->step20;
    p23 = &s->cell23;
    p22 = &s->frame22;
    p20 = (u8 *)&s->step20;
    if (step < 0)
    {
        step = -step;
    }
    travelled += step;
    remaining -= step;
    while (remaining <= 0)
    {
        if (*(s8 *)p20 > 0)
        {
            cell++;
            if (cell >= count)
            {
                cell = 0;
                travelled = 0;
                ((struct Bits12 *)&s->flags12)->bit3 = dir ^ 1;
            }
        }
        else
        {
            cell--;
            if (cell < 0)
            {
                cell = count - 1;
                travelled = 0;
                ((struct Bits12 *)&s->flags12)->bit3 = dir ^ 1;
            }
        }
        idx = cell * 2 + 1;
        frame = table[idx];
        remaining += table[idx + 1] << 4;
    }
    store = 1;
    if (s->flags12 & 8)
    {
        if ((s->flags12 & 6) == 2)
        {
            s->flags12 |= 0x10;
            cell = count - 1;
            idx = cell * 2 + 1;
            frame = table[idx];
            remaining = 1;
            travelled = 0;
        }
        else if ((s->flags12 & 6) == 4)
        {
            s->flags12 |= 0x20;
            store = 0;
        }
    }
    if (store != 0)
    {
        u8 *tab = s->tab38;
        s32 off = tab[0] | (tab[1] << 8);
        u8 *base = tab - off;
        s32 val = base[frame * 2 + 1] | (base[frame * 2 + 2] << 8);
        s->result40 = (s32)(base + val);
        s->travelled2C = travelled;
        s->remaining2A = remaining;
        *p23 = cell;
        *p22 = frame;
    }
tail:
    hook = s->cb5C;
    cb = hook;
    if (cb != 0)
    {
        if ((s->unk29 & 2) != 0 || (s->flags12 & 0x28) == 8)
        {
            cb(s, s->cbArg60);
        }
    }
}

/* The sprite object obj_gfx_step steps (a RecObj), with its bitfields. */
struct GfxSprite
{
    u8 filler0[4];
    s16 scaleX;
    s16 scaleY;
    s16 shrinkX;
    s16 shrinkY;
    u16 angle;
    u8 filler0E[2];
    u16 lenFromH30 : 1; /* 0x10 bit 0: the graphics are len30 bytes, not tiles * 32 */
    u32 affSlot : 5;    /* bits 1-5: first affine slot this frame */
    u32 affUsed : 4;    /* bits 6-9: affine slots filled this frame */
    u16 bits10 : 4;
    u16 flipX : 1;      /* bit 14 */
    u16 flipY : 1;      /* bit 15 */
    u8 lo12 : 5;
    u8 hidden : 1;      /* 0x12 bit 5 */
    u8 upload : 2;      /* bits 6-7: frames the graphics still need to be uploaded */
    u8 palMode : 2;     /* 0x13 bits 0-1 */
    u8 bits13 : 2;
    u8 palCount : 4;    /* bits 4-7 */
    u16 palMask;
    u8 filler16[0x22 - 0x16];
    u8 cols22;
    u8 filler23[3];
    u8 rows26;
    u8 filler27;
    u16 tiles : 9;      /* 0x28 bits 0-8: the graphics' size in tiles */
    u16 bit9_28 : 1;
    u32 noDma : 1;      /* bit 10 */
    u16 noAffine : 1;   /* bit 11 */
    u16 hi28 : 4;
    u8 filler2A[0x2E - 0x2A];
    u16 vram2E;
    u16 len30;
    u8 filler32[2];
    u32 value34;
    u8 filler38[0x40 - 0x38];
    u8 *cmds;
    u8 *cells44;
    u32 *job48;
    u8 *gfx4C;
    u8 *packed50;
    u8 *pal54;
    u8 *dmaList58;
};

/* obj_affine_set's source parameters (scale x, scale y, angle), filled as bitfields */
struct GfxAffineSrc
{
    s16 sx;
    s16 sy;
    u16 theta;
    u16 pad;
};

typedef u32 (*GfxSpriteCmdFn)(u32 value, struct GfxSprite *obj, u8 **cur, s32 arg, u8 *endp, s32 *slots, s32 slot, u32 ctr);
typedef s32 (*MathDivFn)(s32 num, s32 den);
void obj_affine_set(void *params, void *dst, u32 count, u32 stride);

/* Writes the affine matrix of `aff` to `oam` and divides its entries by the object's shrink
   factors (1.0 = 0x100). */
static inline void affine_write(struct GfxAffineSrc *aff, s16 *oam, struct GfxSprite *obj)
{
    s16 shrink;

    obj_affine_set(aff, oam, 1, 8);
    shrink = obj->shrinkX;
    if (shrink != 0x100)
    {
        oam[0] = MATH_ROUTINE(MathDivFn, iwram_div)(oam[0] << 8, shrink);
        oam[8] = MATH_ROUTINE(MathDivFn, iwram_div)(oam[8] << 8, shrink);
    }
    shrink = obj->shrinkY;
    if (shrink != 0x100)
    {
        oam[4] = MATH_ROUTINE(MathDivFn, iwram_div)(oam[4] << 8, shrink);
        oam[12] = MATH_ROUTINE(MathDivFn, iwram_div)(oam[12] << 8, shrink);
    }
}

/* Copies the object's palettes (+0x54, 32 bytes each) to the OBJ palette shadow slots named
   by the set bits of palMask and marks those slots in the dirty mask at gSys. */
static inline void load_palettes(struct GfxSprite *obj)
{
    s32 bit = 0;
    s32 mask = obj->palMask;
    u32 j;

    for (j = 0; j < obj->palCount; j++)
    {
        while ((u8)(mask ^ 1) & 1)
        {
            bit++;
            mask >>= 1;
        }
        cpu_set(obj->pal54 + j * 32, (u8 *)0x02000280 + bit * 32, 0x04000008);
        *(u16 *)gSys |= 1 << bit;
        bit++;
        mask >>= 1;
    }
}

u32 obj_gfx_step(struct GfxSprite *obj, u32 value, u32 ctr)
{
    struct GfxAffineSrc affA;
    u8 *cmd;
    struct GfxAffineSrc affB;
    u8 *cur;
    s32 n;
    s32 slot;
    u8 *endp;
    s32 i;

    if (obj->packed50 != NULL)
    {
        if (*obj->job48 == 1)
        {
            s32 size = obj->tiles * 32;
            s32 used = read_varlen_plus1(obj->packed50);
            s32 rest = size - used;

            if (rest > 0)
            {
                vu32 zero = 0;

                cpu_fast_set((void *)&zero, obj->gfx4C + used, (((u32)rest << 9) >> 11) | 0x01000000);
                obj->tiles = used / 32;
            }
            table_register((struct UnpackJob *)obj->job48);
        }
        else if (*obj->job48 == 0)
        {
            obj->packed50 = NULL;
            obj->upload = ((struct SysBits888 *)gSys)->bit5_2 + 1;
        }
    }

    if (obj->job48 == NULL || *obj->job48 == 0)
    {
        if (obj->cells44 != NULL)
        {
            if (*obj->cells44 != 1)
                return value;
            obj->len30 = 0;
        }
        else
        {
            if (obj->upload != 0)
            {
                if (obj->upload == 1)
                    dma_copy_or_queue(obj->gfx4C, (void *)(0x06010000 + obj->vram2E),
                        obj->lenFromH30 ? obj->len30 : obj->tiles * 32, 0x20, 0);
                obj->upload--;
            }
            if (obj->cells44 != NULL)
                obj->len30 = 0;
        }
        if (!obj->hidden)
        {
            /* filled by the frame command: up to 4 affine slots (-1 = unused) */
            s8 slots[4];

            if (obj->palMode != 0)
            {
                if (obj->palMode == 1)
                    load_palettes(obj);
                obj->palMode--;
            }

            slot = obj->affSlot;
            obj->affUsed = 0;
            if (obj->cells44 != NULL)
                endp = obj->cells44 + (obj->cols22 * obj->rows26 + 1);
            else
                endp = NULL;

            cur = obj->cmds;
            n = *cur++;
            if (n & 0x80)
            {
                n &= 0x7F;
                if (!obj->noAffine)
                {
                    s16 *oam = (s16 *)(gSys + 0x80 + (((struct SysBits888 *)gSys)->oamBank << 10) + slot * 32 + 6);

                    for (i = 0; i < n; i++, cur += 6)
                    {
                        s16 v;
                        s16 q;
                        s32 a;

                        v = cur[2] | (cur[3] << 8);
                        q = MATH_ROUTINE(MathDivFn, iwram_div)(0x01000000, obj->scaleX * v);
                        if (obj->flipX)
                            q = -q;
                        affA.sx = q;
                        v = cur[4] | (cur[5] << 8);
                        q = MATH_ROUTINE(MathDivFn, iwram_div)(0x01000000, obj->scaleY * v);
                        if (obj->flipY)
                            q = -q;
                        affA.sy = q;
                        v = cur[0] | (cur[1] << 8);
                        if (obj->flipX)
                            v = -v;
                        if (obj->flipY)
                            v = -v;
                        a = obj->angle - v;
                        affA.theta = a;
                        affine_write(&affA, oam, obj);
                        oam += 16;
                        slot++;
                        obj->affUsed++;
                    }
                }
                else
                {
                    cur += n * 6;
                    slot += n;
                    obj->affUsed += n;
                }
                n = *cur++;
            }

            {
                u8 op = *cur++;

                cmd = cur;
                *(s32 *)slots = -1;
                obj->value34 = value;
                value = ((GfxSpriteCmdFn)gUnk_03000D58[op])(value, obj, &cmd, n, endp, (s32 *)slots, slot, ctr);
                cur = cmd;
            }

            if (!obj->noAffine)
            {
                u8 *oamBase = gSys + 0x86 + (((struct SysBits888 *)gSys)->oamBank << 10);

                for (i = 0; i < 4; i++)
                {
                    s16 *oam;
                    s16 pa;
                    s16 pd;

                    if (slots[i] == -1)
                        continue;
                    oam = (s16 *)(oamBase + slots[i] * 32);
                    pa = obj->scaleX;
                    if (pa != 0x100)
                        pa = MATH_ROUTINE(MathDivFn, iwram_div)(0x10000, pa);
                    if (i & 1)
                        pa = -pa;
                    affB.sx = pa;
                    pd = obj->scaleY;
                    if (pd != 0x100)
                        pd = MATH_ROUTINE(MathDivFn, iwram_div)(0x10000, pd);
                    if (i & 2)
                        pd = -pd;
                    affB.sy = pd;
                    affB.theta = obj->angle;
                    affine_write(&affB, oam, obj);
                }
            }

            if (endp != NULL)
            {
                u8 *list = ((struct SysBits888 *)gSys)->bit5_2 ? obj->dmaList58 : cur;
                u32 acc = 0;
                u32 noDma = obj->noDma;

                if (list != NULL)
                {
                    s32 cnt = *list++;
                    u32 vram = obj->vram2E;

                    for (i = 0; i < cnt; i++, list += 3)
                    {
                        s32 tile = list[0] | ((list[1] & 3) << 8);
                        s32 len = list[2] * 0x20;

                        if (!noDma)
                            dma_copy_or_queue(obj->gfx4C + tile * 0x20, (void *)(0x06010000 + vram), len, 0x20, 0);
                        vram += len;
                        acc += len;
                    }
                }
                obj->len30 = acc;
                obj->dmaList58 = ((struct SysBits888 *)gSys)->bit5_2 ? cur : NULL;
            }
        }
    }
    return value;
}

extern const u8 gOamSizeTable[];
extern s16 gSineTable[];
extern s16 gCosineTable[];

struct OamPart {
    s8 dx;
    s8 dy;
    u8 tile;
    u8 flags;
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

/* The lowest bit of v's low byte is clear. */
static inline u32 low_byte_bit_clear(s32 v)
{
    return ((u8)v ^ 1) & 1;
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
                struct OamNode *oam;
                s32 key = (prio << 20) | (obj->group << 14);
                key = key | (*ctr << 7);
                key = key | partIndex;
                node->key = key;
                (*ctr)++;

                if (oamMode != 0) {
                    u8 form = (u32)partFlags >> 2;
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
