/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct SpinTask
{
    u8 filler0[4];
    void *callback;
    u8 filler8[0x12 - 8];
    u16 unk12;
    s16 unk14;
    u16 unk16;
};

struct DmaRegs
{
    vu32 sad;
    vu32 dad;
    vu16 cntL;
    vu16 cntH;
};

struct FlagsB
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

/* WorldRef.flagsB as bits, laid out at its offset (byte reads) */
struct WorldFlags0B
{
    u8 filler0[0xB];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct ObjA
{
    u8 filler0[0xA];
    u16 unkA;
};

struct WorldRef
{
    u8 filler0[0xB];
    u8 flagsB;
    u8 filler0C[0x248 - 0xC];
    void *entry248;
    void *camera; /* for offset_three_words */
    void *unk250;
    u8 filler254[0x260 - 0x254];
    void *unk260; // VBlank callback saved while the HBlank scroll effect runs
    u8 filler264[0x2D8 - 0x264];
    struct ObjA *obj2D8;
};

/* An OAM record of gModelCtx's list: the OBJ attributes, a sort key and the next free record. */
struct OamRec
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 attr3;
    u32 key;
    u8 fillerC[4];
    struct OamRec *next;
};

struct PendingCtx
{
    u8 filler0[2];
    u8 count2;       /* OAM records used, two per place_layer_tile */
    u8 filler3[0xC - 0x3];
    u16 pending[16]; /* owner of each OBJ palette: 0xFFFF free, 0x1FFF lent to place_layer_tile */
    u8 filler2C[0x38 - 0x2C];
    struct OamRec *cursor; /* next free OAM record */
};

struct SysBlock
{
    s16 unk0;
    u16 unk2;
    u8 filler4[0x880];
    s32 unk884;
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

/* A halfword of an OAM entry copied as a whole (e.g. attr1). */
struct OamHalf
{
    u16 v;
} __attribute__((packed, aligned(2)));

extern struct WorldRef *gWorld;
extern u8 gSys[];
extern u8 *gMemRoutines;
extern u8 gShadowShapes083a16c8[];
extern u8 *gWorkBuf;
// RAM copies of REG_BG0HOFS..REG_BG3VOFS (HOFS, VOFS per BG)
extern u16 gUnk_02000010;
extern u16 gUnk_02000012;
extern u16 gUnk_02000014;
extern u16 gUnk_02000016;
extern u16 gUnk_02000018;
extern u16 gUnk_0200001A;
extern u16 gUnk_0200001C;
extern u16 gUnk_0200001E;
void load_vram_tiles(void *p);
extern u8 rect_fill_routine[];
extern u8 var_block_routine[];
extern u8 gUnk_02000080[];
extern u8 gUnk_02000280[];
extern u16 gUnk_02000008[]; /* RAM copies of REG_BG0CNT..REG_BG3CNT */
void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 hide);
/* RAM copy of rect_fill_routine, copied by unknown_thumb_080e4860 */
extern void *gUnk_03000F8C;
/* RAM copy of the var-block routines (base of the block starting at gUnk_08000AF0 + 0x80) */
extern void *gUnk_03000F88;
extern void *gModelCtx;
extern u8 gUnk_03000F78[];
extern u8 gUnk_08000AF0[];
s32 is_state_busy(void);
u8 sub_obj_running(void *menu);
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
void cpu_set(const void *src, void *dst, u32 ctl);
void sub_08115F54(void *child, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
void sub_080E377C(s32 n);
void set_irq_callback(u32 kind, void *cb);
void *task_create_list_4c(void (*fn)(struct SpinTask *), void *obj);
void copy_scroll_and_start_dma(void);
void zoom_spin_task(struct SpinTask *task);
struct SpinTask *sub_080E3870(s32 n);
extern const u8 gSpriteHalfSizes[];
void *memcpy(void *dst, const void *src, unsigned long n);

/* Starts a zoom spin with direction n (positive or negative): hooks copy_scroll_and_start_dma into the
 * VBlank-chained IRQ callback so the per-scanline scroll runs, and creates the zoom_spin_task that drives it. */
struct SpinTask *sub_080E3870(s32 n)
{
    struct SpinTask *task;
    sub_080E377C(n);
    {
        void **slot = &gWorld->unk260;
        u8 *sys = gSys;
        *slot = *(void **)(sys + 0x8C4);
    }
    set_irq_callback(2, copy_scroll_and_start_dma);
    ((struct FlagsB *)&gWorld->flagsB)->bit5 = 0;
    task = task_create_list_4c(zoom_spin_task, 0);
    task->unk12 = (n > 0) ? 0 : 0x4000;
    task->unk14 = n;
    if (n < 0)
        task->unk16 = 0x43;
    else
        task->unk16 = 0x34;
    zoom_spin_task(task);
    return task;
}

// gWorkBuf + SCANLINE_SCROLL_TABLE: per-scanline BG0HOFS..BG3VOFS values (16 bytes a line, 160 lines),
// double buffered; flagsB bit 5 picks the half the HBlank DMA reads.
#define SCANLINE_SCROLL_TABLE 0x3EF0
#define SCROLL_LINE_SIZE 0x10

// Byte offset of the half of the scanline scroll table that flagsB bit 5 selects (0 or 0xA00).
static inline u32 scroll_bank_offset(void)
{
    u32 bank = ((u32)gWorld->flagsB << 26) >> 31;
    return ((bank << 2) + bank) << 9;
}

/* IRQ callback of the per-scanline scroll effect: runs the callback it replaced, copies line 0 of
 * the current scanline scroll table half into BG0HOFS..BG3VOFS and restarts DMA0 so that on every
 * HBlank it copies the next line's 16 bytes into the scroll registers. */
void copy_scroll_and_start_dma(void)
{
    void (*copy)(u8 *, u8 *, u32);
    u8 **workBuf;
    u8 *dma0;
    if (gWorld->unk260 != 0)
        ((void (*)(void))gWorld->unk260)();
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    workBuf = &gWorkBuf;
    copy(*workBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE), (u8 *)REG_ADDR_BG0HOFS, SCROLL_LINE_SIZE);
    dma0 = (u8 *)REG_ADDR_DMA0SAD;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & DMA_STOP_MASK;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & (u16)~DMA_ENABLE;
    (void)*(vu16 *)(dma0 + 0xA);
    *(vu32 *)dma0 = (u32)(gWorkBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE));
    *(vu32 *)(dma0 + 4) = REG_ADDR_BG0HOFS;
    *(vu32 *)(dma0 + 8) = ((u32)(DMA_ENABLE | DMA_START_HBLANK | DMA_32BIT | DMA_REPEAT | DMA_DEST_RELOAD) << 16)
                        | (SCROLL_LINE_SIZE / 4);
    (void)*(vu32 *)(dma0 + 8);
}

/* Ends the per-scanline scroll effect started by sub_080E3870: stops the HBlank
 * DMA0 into the scroll registers, restores the saved VBlank callback, reloads the
 * BG tiles and puts the RAM scroll copies (BG2 VOFS reset to 0) back in the registers. */
void apply_bg_scroll_shadows(void)
{
    u8 *dma0 = (u8 *)REG_ADDR_DMA0SAD;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & DMA_STOP_MASK;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & (u16)~DMA_ENABLE;
    (void)*(vu16 *)(dma0 + 0xA);
    set_irq_callback(2, gWorld->unk260);
    gUnk_0200001A = 0;
    load_vram_tiles(gWorld->unk250);
    gWorld->unk260 = 0;
    REG_BG0HOFS = gUnk_02000010;
    REG_BG1HOFS = gUnk_02000014;
    REG_BG2HOFS = gUnk_02000018;
    REG_BG3HOFS = gUnk_0200001C;
    REG_BG0VOFS = gUnk_02000012;
    REG_BG1VOFS = gUnk_02000016;
    REG_BG2VOFS = gUnk_0200001A;
    REG_BG3VOFS = gUnk_0200001E;
}

/* Per-frame task of the zoom spin: advances the angle by the speed and ends the effect once it passes
 * frame 63 (or 0 going backwards). Otherwise flips the scroll table half, fills its 160 scanlines (each
 * BG either waved by the flag bits in unk16 or a plain 0x1000 - line gradient), sets the four affine
 * groups to the new scale and moves the sprites of the OAM bank to match. */
void zoom_spin_task(struct SpinTask *task)
{
    u8 halfSizes[12];
    s32 flags;
    s32 flags2;
    s32 speed;
    s32 angle;
    s32 sinv;
    s32 cosv;
    s32 top;
    s32 rows;
    s32 step;
    s32 step2;
    u32 *dst;
    u8 **workBuf;
    u32 h0;
    u32 h1;
    u32 h2;
    u32 h3;
    u32 v0;
    u32 v1;
    u32 v2;
    u32 v3;
    s32 t;
    u32 vofs;
    u16 *oamBase;
    u16 *oam;
    u32 a0;
    u16 size;
    s32 half;
    u16 mode;
    u16 *mat;

    ((struct WorldFlags0B *)gWorld)->bit5 ^= 1;
    flags = (s16)task->unk16;
    flags2 = (s16)task->unk16 >> 4;
    speed = task->unk14;
    task->unk12 += speed;
    angle = (s16)task->unk12 / 0x100;
    if ((speed > 0 && angle > 0x3F) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(2, apply_bg_scroll_shadows);
        task->callback = 0;
        return;
    }
    sinv = gSineTable[angle & 0xFF] / 64;
    cosv = gCosineTable[angle & 0xFF] / 64;
    top = ((0x100 - cosv - sinv) * 0x50) / 0x100;
    rows = ((cosv + 0x100 - sinv) * 0x50) / 0x100;
    step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, cosv) - 0x100;
    workBuf = &gWorkBuf;
    dst = (u32 *)(*workBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE));
    h0 = gUnk_02000010;
    h1 = gUnk_02000014;
    h2 = gUnk_02000018;
    h3 = gUnk_0200001C;
    v0 = gUnk_02000012;
    v1 = gUnk_02000016;
    v2 = gUnk_0200001A;
    v3 = gUnk_0200001E;
    /* The line counter reuses the task variable: the task is not needed any more. */
    for (task = 0; (s32)task < rows; task = (struct SpinTask *)((s32)task + 1))
    {
        t = (((s32)task - top) * step) / 0x100 - top;
        vofs = (flags & 1) ? (t + v0) & 0xFFFF : 0x1000 - (s32)task;
        dst[0] = (vofs << 16) | h0;
        vofs = (flags & 2) ? (t + v1) & 0xFFFF : 0x1000 - (s32)task;
        dst[1] = (vofs << 16) | h1;
        vofs = (flags & 4) ? (t + v2) & 0xFFFF : 0x1000 - (s32)task;
        dst[2] = (vofs << 16) | h2;
        vofs = (flags & 8) ? (t + v3) & 0xFFFF : 0x1000 - (s32)task;
        dst[3] = (vofs << 16) | h3;
        dst += 4;
    }
    step2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, sinv) - 0x100;
    for (; (s32)task < 160; task = (struct SpinTask *)((s32)task + 1))
    {
        t = (((s32)task - rows) * step2) / 0x100 - rows;
        vofs = (flags2 & 1) ? (t + v0) & 0xFFFF : 0x1000 - (s32)task;
        dst[0] = (vofs << 16) | h0;
        vofs = (flags2 & 2) ? (t + v1) & 0xFFFF : 0x1000 - (s32)task;
        dst[1] = (vofs << 16) | h1;
        vofs = (flags2 & 4) ? (t + v2) & 0xFFFF : 0x1000 - (s32)task;
        dst[2] = (vofs << 16) | h2;
        vofs = (flags2 & 8) ? (t + v3) & 0xFFFF : 0x1000 - (s32)task;
        dst[3] = (vofs << 16) | h3;
        dst += 4;
    }
    oamBase = (u16 *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x80));
    oam = oamBase;
    if (speed > 0)
    {
        s32 k;
        u16 scale;
        u16 oldY; /* old Y of the sprite, not used */
        struct OamHalf a1;
        u32 bits;
        s32 dy;
        s32 y;

        scale = step2 + 0x100;
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x400));
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x420));
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x440));
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x460));
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        for (k = 127; k >= 0; k--)
        {
            memcpy(halfSizes, gSpriteHalfSizes, sizeof(halfSizes));
            a1 = *(struct OamHalf *)&oam[1]; /* attr1, kept as a halfword */
            bits = a1.v << 16;
            half = halfSizes[(bits >> 30) | ((oam[0] >> 14) << 2)];
            a0 = oam[0];
            mode = a0 & 0x300;
            if (mode != 0x200)
            {
                if (mode == 0x300)
                    half <<= 1;
                oldY = a0 & 0xFF;
                dy = 0x50 - ((a0 & 0xFF) + half);
                y = ((cosv + 0x100) * 0x50) / 0x100 - (dy * sinv) / 0x100 - half;
                if (mode != 0)
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF);
                    mat = oamBase + ((bits >> 25) & 0x1F) * 16;
                    mat[15] = (mat[15] * scale) / 0x100;
                }
                else
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF) | 0x100;
                    size = a1.v & 0x3000;
                    oam[1] = (a1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1);
                }
            }
            oam += 4;
        }
    }
    else
    {
        s32 k;
        u16 scale;
        u16 oldY; /* old Y of the sprite, not used */
        struct OamHalf a1;
        u32 bits;
        s32 dy;
        s32 y;

        scale = step + 0x100;
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x400));
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x420));
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x440));
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)(((((u32)gSys[0x888] << 28) >> 31) << 10) + (u32)(gSys + 0x460));
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        for (k = 127; k >= 0; k--)
        {
            memcpy(halfSizes, gSpriteHalfSizes, sizeof(halfSizes));
            a1 = *(struct OamHalf *)&oam[1]; /* attr1, kept as a halfword */
            bits = a1.v << 16;
            half = halfSizes[(bits >> 30) | ((oam[0] >> 14) << 2)];
            a0 = oam[0];
            mode = a0 & 0x300;
            if (mode != 0x200)
            {
                if (mode == 0x300)
                    half <<= 1;
                oldY = a0 & 0xFF;
                dy = 0x50 - ((a0 & 0xFF) + half);
                y = ((0x100 - sinv) * 0x50) / 0x100 - (dy * cosv) / 0x100 - half;
                if (mode != 0)
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF);
                    mat = oamBase + ((bits >> 25) & 0x1F) * 16;
                    mat[15] = (mat[15] * scale) / 0x100;
                }
                else
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF) | 0x100;
                    size = a1.v & 0x3000;
                    oam[1] = (a1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1);
                }
            }
            oam += 4;
        }
    }
}

/* Starts a zoom spin in direction dir (sub_080E3870), then rewrites the task's layer flags (unk16)
 * with the opposite pair: 0x34 for a negative dir, 0x43 otherwise. */
struct SpinTask *unknown_thumb_080e40dc(s32 dir)
{
    u32 task = (u32)sub_080E3870(dir);
    if (dir < 0)
        ((struct SpinTask *)task)->unk16 = 0x34;
    else
        ((struct SpinTask *)task)->unk16 = 0x43;
    return (struct SpinTask *)task;
}

/* Uploads the shadow shape tiles to BG VRAM at 0x06004000 by DMA (queue mode 2, whole block). */
void sub_080E40FC(void)
{
    queue_display_entry(2, gShadowShapes083a16c8, (void *)0x06004000, -1, 0, 0);
}

/* Places one background tile of a layer as an object at (x, y, z): the position is moved by the
 * camera, the layer's scroll is added and the result is rounded to tiles. The two map entries
 * there are read from VRAM and their tile graphics are copied to object VRAM at slot. The palette
 * bank of the first entry gets a slot in the slot table at 0x03000F78; when it has none yet, a
 * free slot is taken and the bank's colors are brightened into the object palette shadow. Then an
 * object entry is written into the current record. */
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot)
{
    u16 bgcnt;
    s32 col;
    s32 row;
    u32 idx;
    u8 *objTiles;
    u8 *chars;
    u16 *map;
    u16 tile0;
    u16 tile1;
    u32 pal;
    s32 i;
    struct PendingCtx *ctx;
    struct OamRec *oam;

    offset_three_words(gWorld->camera, &x, &y, &z, 0);
    /* BG control and scroll shadows, written as plain EWRAM addresses. */
    bgcnt = ((u16 *)0x02000008)[layer];
    {
        s32 scrollX = ((u16 *)0x02000010)[layer * 2] + 4;
        s32 px = x + scrollX;

        /* Rounds toward zero like a division by 8. */
        if (px < 0)
            px += 7;
        col = px >> 3;
    }
    {
        s32 scrollY = ((u16 *)0x02000012)[layer * 2] + 4;

        row = (y + scrollY) / 8;
    }
    idx = col & 0x1F;
    if ((bgcnt & 0x4000) && (col & 0x3F) > 0x1F)
        idx += 0x400;
    idx += (((bgcnt & 0x8000) ? 0x3F : 0x1F) & row) << 5;
    map = (u16 *)(VRAM + (((bgcnt >> 8) & 0x1F) << 11));
    tile0 = map[idx];
    tile1 = map[idx + 1];
    chars = (u8 *)VRAM + (((bgcnt >> 2) & 3) << 14);
    objTiles = (u8 *)0x06010000;
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(chars + (tile0 & 0x3FF) * 32, objTiles + slot * 32, 0x20);
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(chars + (tile1 & 0x3FF) * 32, objTiles + (slot + 1) * 32, 0x20);
    pal = tile0 >> 12;
    for (i = 0; i < 16; i++)
    {
        if (((s8 *)gUnk_03000F78)[i] == pal)
            goto found;
    }
    /* No slot holds this bank: take the highest free slot (owner byte -1) and blend the bank's
     * palette row into it. */
    {
        s32 n;
        u32 dofs;
        u32 add;
        u32 fix;
        u32 *dst;
        u32 *src;

        for (i = 15; ((s8 *)gUnk_03000F78)[i] != -1; i--)
            ;
        ((struct PendingCtx *)gModelCtx)->pending[i] = 0x1FFF;
        dofs = i << 5;
        add = 0x04430443;
        /* The base is set before fix and the row offset added afterwards. */
        dst = (u32 *)0x02000280;
        fix = 0x3DEF3DEF;
        dst = (u32 *)((u8 *)dst + dofs);
        src = (u32 *)(0x02000080 + (pal << 5));
        for (n = 0; n < 8; n++)
        {
            u32 c = *src;
            int carry = ((((c & add) << 1) + ((c ^ add) & 0x7BDE7BDE)) & 0x84208420) >> 5;

            carry = (carry + fix) ^ fix;
            c += add;
            *dst = ((u32)c - carry) | carry;
            dst++;
            src++;
        }
        *(u16 *)gSys |= 1 << i;
        gUnk_03000F78[i] = pal;
    }
found:
    ctx = gModelCtx;
    oam = ctx->cursor;
    oam->attr0 = (y & 0xFF) | 0x4000;
    oam->attr1 = (x & 0x1FF) | ((tile0 & 0xC00) << 2);
    oam->attr2 = (slot & 0x3FF) | (i << 12) | 0x800;
    oam->key = 0x8FFFFFFF;
    oam->attr3 = 0;
    ctx->count2 += 2;
    ((struct PendingCtx *)gModelCtx)->cursor = oam->next;
}

/* Marks each of the 16 OBJ palettes in gUnk_03000F78: 0xFF (-1) if its owner is 0xFFFF (free) or
 * 0x1FFF (lent to place_layer_tile), 0xFE (-2) if something else uses it. */
void refresh_slot_flags(void)
{
    s32 palette = 0;
    u16 freeOwner = 0xFFFF;
    u16 lentOwner = 0x1FFF;

    for (; palette < 16; palette++)
    {
        u8 *mark = gUnk_03000F78 + palette;
        u16 owner = ((struct PendingCtx *)gModelCtx)->pending[palette];
        register s32 value asm("r1");
        register s32 out asm("r0");

        if (owner == freeOwner || owner == lentOwner)
            value = -1;
        else
            value = -2;
        out = value;
        *mark = (u8)out;
    }
}

/* Returns 1 while the world's entry248 object is still running (the entry is busy, not ready yet), 0 once
 * it has finished. */
u32 world_entry_ready(void)
{
    if ((u8)sub_obj_running(gWorld->entry248) != 0)
        return 1;
    return 0;
}

/* Calls sub_08115F54 on the world's entry248 with the count from gWorld->obj2D8's unkA (0 when there
   is no obj2D8), then sets gSys's pending word at 0x884 to -1. */
void run_obj_entry(void)
{
    struct ObjA *obj;
    u32 n;
    obj = gWorld->obj2D8;
    n = 0;
    if (obj != 0)
        n = obj->unkA;
    sub_08115F54(gWorld->entry248, 0, n, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    {
        u8 *base = gSys;
        *(u32 *)(base + 0x884) = -1;
    }
}

/* Clears BG character VRAM 0x06004000-0x0600CFFF and the tilemap block at 0x0600F000-0x0600FFFF
   (the function name is historical: it clears BG memory, not OBJ). Both fills go through the IWRAM fill routine. */
void clear_obj_bg_vram(void)
{
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06004000, 0x9000);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x0600F000, 0x1000);
}

/* Polled each frame while the world is being set up (task_wait_poll_flag). Returns 1 while a state is
 * still busy (is_state_busy). Once the world is idle it writes 0 to gSys's pending palette-reload word
 * (+0x884: 0 = no palettes to reload) and returns 0. */
u32 poll_flag_bd0(void)
{
    u8 busy = is_state_busy();
    if (busy != 0)
        return 1;
    {
        u8 *base = gSys;
        *(u32 *)(base + 0x884) = busy;
    }
    return 0;
}

/* Fills the shadow buffer gUnk_02000080 with the fill value of the obj2D8 object (0 when there is none):
   a fill of 0x200, then a fill of 0x400 with the value repeated in both halves of a word. Afterwards
   resets the sys block's unk2 and unk0 to 0xFFFF and -1, and its unk884 to -1. */
void clear_ewram_from_obj(void)
{
    struct ObjA *obj;
    u32 fillValue;

    obj = gWorld->obj2D8;
    fillValue = 0;
    if (obj != 0)
        fillValue = obj->unkA;
    ((void (*)(u32, void *, u32))gMemRoutines)(fillValue, gUnk_02000080, 0x200);
    fillValue |= fillValue << 16;
    ((void (*)(u32, void *, u32))gMemRoutines)(fillValue, gUnk_02000080, 0x400);
    ((struct SysBlock *)gSys)->unk2 = 0xFFFF;
    ((struct SysBlock *)gSys)->unk0 = -1;
    ((struct SysBlock *)gSys)->unk884 = -1;
}

/* Computes two coefficients (*outA, *outB) for an arc from (startX, startY) to (endX, endY), both above
   groundY, scaled by scale. Returns 0 if scale is not positive or either point is at or below groundY,
   else 1. The heights are reused for their square roots (gMathRoutines). Meaning of the outputs: unverified. */
s32 unknown_thumb_080e467c(s32 *outA, s32 *outB, s32 startX, s32 startY, s32 endX, s32 endY, s32 groundY, s32 scale)
{
    s32 h0;
    s32 h1;
    s32 dy;

    if (scale <= 0)
        return 0;
    h0 = startY - groundY;
    h1 = endY - groundY;
    if (h0 <= 0 || h1 <= 0)
        return 0;
    h0 = ((s32 (*)(s32))gMathRoutines)((h0 << 1) * scale);
    *outB = -h0;
    dy = startY - endY;
    if (dy != 0)
    {
        h1 = ((s32 (*)(s32))gMathRoutines)((h1 << 1) * scale);
        *outA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((endX - startX) * (h0 - h1) - dy, dy << 1);
    }
    else
    {
        *outA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((endX - startX) * scale, h0) / 2;
    }
    return 1;
}

void sub_080E4740(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, s32 color, u8 *data)
{
  s32 acc;
  s32 x;
  s32 len;
  u32 *line;
  s32 end;
  if (((((dst == NULL) || (color == 0)) || (data == NULL)) || (pitch < 0)) || (h < 0))
  {
    return;
  }
  end = (2 * h) * 4;
  if (row >= end)
  {
    return;
  }
  acc = 0;
  row--;
  skip_row:
  row++;

  if (row >= 0)
  {
    goto draw_row;
  }
  skip_run:
  if ((*(data++)) == 0xFF)
  {
    goto skip_row;
    line = (dst + (row & 7)) + (pitch * (row & (~7)));
  }

  if ((!x) && (!x))
  {
  }
  len = *(data++);
  if (len == 0)
  {
    return;
  }
  acc += len;
  goto skip_run;
  next_row:
  row++;

  if (row >= end)
  {
    return;
  }
  draw_row:
  line = (dst + (row & 7)) + (pitch * (row & (~7)));

  x = x0;
  draw_run:
  len = *(data++);

  if (len == 0xFF)
  {
    goto next_row;
  }
  x = x + len;
  len = *(data++);
  if (len == 0)
  {
    return;
  }
  {
    register u32 routine asm("r0");
    register u32 blockStart asm("r1");
    ((void (*)(u32 *, u8, s32, s32, s32, s32)) (((u8 *) gUnk_03000F88) + ((routine = (u32)(gUnk_08000AF0 + 0x1F8)) - (blockStart = (u32)(gUnk_08000AF0 + 0x80)))))(line, pitch, x, len, color, acc);
  }
  acc += len;
  goto draw_run;
}

/* Copies the rect fill routine (rect_fill_routine up to var_block_routine) from ROM into IWRAM at buf,
   rounded up to a word, and points gUnk_03000F8C (the RAM rect fill routine) at the copy. Returns the first
   free byte after it. With buf == 0 the pointer goes back to the ROM routine and it returns 0. */
u8 *set_text_buffer(u8 *buf)
{
    u32 size;
    u8 *dst;
    u8 *src;
    if (buf == 0)
    {
        gUnk_03000F8C = rect_fill_routine;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = rect_fill_routine;
    size = (u32)var_block_routine - (u32)src;
    cpu_set(src, dst, (size << 10) >> 11);
    gUnk_03000F8C = dst;
    return dst + size;
}

/* Copies the var-block routines from ROM into IWRAM at buf (rounded up to a word). gUnk_03000F88
   then points at the copy and gUnk_03000F8C at the copy of rect_fill_routine; with buf == 0 they
   point into ROM instead. Returns the first free byte after the copy. */
u8 *unknown_thumb_080e4860(u8 *buf)
{
    u8 *dst;
    u8 *src;
    u32 size;
    u32 off;

    if (buf == 0)
    {
        gUnk_03000F88 = gUnk_08000AF0 + 0x80;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = gUnk_08000AF0 + 0x80;
    size = (u32)var_block_routine - (u32)src;
    cpu_set(src, dst, (size << 10) >> 11);
    gUnk_03000F88 = dst;
    gUnk_03000F8C = dst + (off = (u32)rect_fill_routine - (u32)src);
    return dst + size;
}

#include "model_vertex.h"

/* A vertex of a SpinMesh: its source position and the position sub_080E4D98 works out from it */
struct MeshVertex
{
    s32 *src;
    s32 x;
    s32 y;
    s32 z;
};

/* What a mesh triangle is drawn with */
struct MeshFaceDef
{
    u32 tile;
    s32 unk4;
    u8 unk8;
    u8 side : 2;
    u8 unk9_2 : 6;
};

/* A triangle as sub_080E4B44 gets it */
struct MeshTri
{
    s32 *p[3];
    struct MeshFaceDef *def;
};

/* A triangle of a SpinMesh */
struct MeshFace
{
    u8 mask;   /* gLowBitMasks4[side] */
    u8 side;
    u16 tile;
    s32 unk4;
    s32 *v[3]; /* &MeshVertex.x */
};

/* A model built by sub_080E4B44: the header, then its vertices, then its faces */
struct SpinMesh
{
    u32 faceCount : 8;
    u32 vertexCount : 10;
    u32 flag18 : 1;
    u32 unk0_19 : 13;
    struct SpinMesh *next;
    void *xform;
    s32 x;
    s32 y;
    s32 z;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    struct MeshVertex verts[0];
};

extern const u8 gTagObj3C[];
extern const u8 gLowBitMasks4[];
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void *memcpy(void *dst, const void *src, unsigned long n);

/* Adds v to the list of distinct vertices (n of them so far) unless it is in it already; returns the
   new count. */
static inline s32 mesh_add_vertex(s32 **verts, s32 *v, s32 n)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == n)
        {
            verts[n] = v;
            return n + 1;
        }
        if (verts[i] == v)
            return n;
    }
}

/* A position copied as a whole (ldmia/stmia) */
struct SpinVec
{
    s32 x;
    s32 y;
    s32 z;
};

/* Rotates the pair (*pa, *pb) by the angle's high byte (gCosineTable/gSineTable at 1/64, 8.8 result). */
static inline void spin_rotate(s32 *pa, s32 *pb, s32 angle)
{
    u8 a = angle / 256;

    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - (gSineTable[a] / 64) * *pb) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + (gSineTable[a] / 64) * a0) / 256;
    }
}

/* A link of a chain moved by sub_080E48C0: each link is pulled back to within len of its neighbours */
struct ChainLink
{
    s16 len;
    u8 flags; /* bit 0: moves */
    u8 unk3;
    s32 vx;
    s32 vy;
    s32 vz;
    s32 x;
    s32 y;
    s32 z;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
};

/* Advances a chain of `count` links one frame: a link with flag bit 0 moves by its velocity,
   one without it stops. Then each pair of neighbours that is stretched past its rest length
   (cur->len) is pulled back together, the two links getting equal and opposite velocity
   changes, in 12-bit fixed point. */
void sub_080E48C0(struct ChainLink *links, s32 count)
{
    s32 i;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 restLen;
    struct ChainLink *cur;
    struct ChainLink *prev;
    struct ChainLink *next;

    if (links == NULL)
        return;
    if (count <= 0)
        return;
    for (i = 0; i < count; i++)
    {
        if (links[i].flags & 1)
        {
            links[i].x += links[i].vx;
            links[i].y += links[i].vy;
            links[i].z += links[i].vz;
        }
        else
        {
            links[i].vx = 0;
            links[i].vz = 0;
            links[i].vy = 0;
        }
    }
    for (i = 0; i < count; i++)
    {
        cur = &links[i];
        if (i > 0)
        {
            prev = &links[i - 1];
            dx = prev->x - cur->x;
            dy = prev->y - cur->y;
            dz = prev->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dist);
                dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                prev->vx -= dx;
                prev->vy -= dy;
                prev->vz -= dz;
            }
        }
        if (i < count - 1)
        {
            next = &links[i + 1];
            dx = next->x - cur->x;
            dy = next->y - cur->y;
            dz = next->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dist);
                dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                next->vx -= dx;
                next->vy -= dy;
                next->vz -= dz;
            }
        }
    }
}

/* Builds a SpinMesh from triangles: the distinct vertices (by pointer) go into one array, the mesh
   is allocated with its vertices and one face per triangle (its tile and side from the triangle's
   MeshFaceDef, its mask from gLowBitMasks4), and the mesh is linked after list (or starts it when
   list is NULL). */
struct SpinMesh *sub_080E4B44(struct SpinMesh *list, void *xform, struct MeshTri *tris, s32 count)
{
    s32 *verts[32];
    u8 masks[4];
    s32 vertCount;
    s32 i;
    s32 j;
    u32 size;
    struct SpinMesh *mesh;
    struct MeshVertex *vtx;
    struct MeshFace *faces;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        vertCount = mesh_add_vertex(verts, tris[i].p[0], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].p[1], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].p[2], vertCount);
    }
    mesh = heap_alloc_raw(1, vertCount * sizeof(struct MeshVertex) + (size = count * sizeof(struct MeshFace) + sizeof(struct SpinMesh)), gTagObj3C);
    mesh->faceCount = count;
    mesh->vertexCount = vertCount;
    mesh->xform = xform;
    mesh->x = 0;
    mesh->y = 0;
    mesh->z = 0;
    mesh->angleX = 0;
    mesh->angleY = 0;
    mesh->angleZ = 0;
    if (list != NULL)
    {
        mesh->next = list->next;
        list->next = mesh;
    }
    else
    {
        mesh->next = NULL;
    }
    vtx = mesh->verts;
    for (j = 0; j < vertCount; j++)
        vtx[j].src = verts[j];
    faces = (struct MeshFace *)&vtx[vertCount];
    memcpy(masks, gLowBitMasks4, sizeof(masks));
    for (j = 0; j < count; j++)
    {
        struct MeshFaceDef *def = tris[j].def;

        faces[j].mask = masks[def->side];
        faces[j].side = def->side;
        faces[j].tile = def->tile;
        faces[j].unk4 = def->unk4;
        faces[j].v[0] = &vtx[model_find_vertex(verts, tris[j].p[0])].x;
        faces[j].v[1] = &vtx[model_find_vertex(verts, tris[j].p[1])].x;
        faces[j].v[2] = &vtx[model_find_vertex(verts, tris[j].p[2])].x;
    }
    return mesh;
}

/* The shading setup made by sub_080E53D4 (0x60 bytes). */
struct LightCtx
{
    u8 unk0;
    u8 unk1;
    s8 min;     /* shade for a face turned away from the light */
    s8 max;     /* shade for a face turned toward it */
    s32 x;      /* light position */
    s32 y;
    s32 z;
    u8 rest[0x50];
};

extern struct LightCtx *gUnk_03000F90;
extern const u8 gTagOb3l[];
s32 sub_080E5590(u32 tile, u32 extra);
s32 sub_080E5420(struct MeshFace *face);
extern u8 gUnk_030003CC[];
/* Draws a chain of meshes as affine objects. Each mesh position is moved through its chain of
 * transforms; meshes too near or too far are skipped. The vertices are rotated from their source
 * positions. The faces are walked back to front, and back faces are dropped by the sign of their
 * screen-space area. Each remaining face is projected to the screen, its 2x2 matrix is written to
 * affine slot n of the OAM shadow, and an object entry with a depth key is added. With bit 2 of the
 * mesh flags set, the palette is shaded by the face normal. */
struct OamRec *sub_080E4D98(struct SpinMesh *mesh, struct OamRec *oam, s32 n)
{
    s32 pos[3];
    struct SpinMesh *p;
    s32 i;
    u8 *sys = gSys;
    u8 *mats = gUnk_030003CC;

    if (gUnk_03000F90 == 0)
        return oam;
    for (; mesh != NULL; mesh = mesh->next)
    {
        struct MeshVertex *verts;

        pos[0] = mesh->x;
        pos[1] = mesh->y;
        pos[2] = mesh->z;
        for (p = mesh->xform; p != NULL; p = p->xform)
        {
            spin_rotate(&pos[1], &pos[2], p->angleX);
            spin_rotate(&pos[2], &pos[0], p->angleY);
            spin_rotate(&pos[0], &pos[1], p->angleZ);
            pos[0] += p->x;
            pos[1] += p->y;
            pos[2] += p->z;
        }
        if (pos[2] <= 0x7FFF)
            continue;
        if (pos[2] > 0x100000)
            continue;

        verts = mesh->verts;
        i = mesh->vertexCount;
        while (i-- > 0)
        {
            struct MeshVertex *v = &verts[i];

            *(struct SpinVec *)&v->x = *(struct SpinVec *)v->src;
            for (p = mesh; p != NULL; p = p->xform)
            {
                spin_rotate(&v->y, &v->z, p->angleX);
                spin_rotate(&v->z, &v->x, p->angleY);
                spin_rotate(&v->x, &v->y, p->angleZ);
            }
        }

        {
            struct MeshFace *face;
            s32 count = (s8)mesh->faceCount;

            i = count;
            face = (struct MeshFace *)&verts[mesh->vertexCount] + count;
            while (i-- > 0)
            {
                s32 *a;
                s32 *b;
                s32 *c;
                s32 x;
                s32 y;
                s32 bx;
                s32 by;
                s32 cx;
                s32 cy;
                s32 dx1;
                s32 dy1;
                s32 dx2;
                s32 dy2;
                s32 area;
                s32 s;
                s32 pa;
                s32 pb;
                s32 pc;
                s32 pd;
                u32 page;
                u32 mat;
                vu16 *cell;
                s32 pal;

                face--;
                a = face->v[0];
                b = face->v[1];
                c = face->v[2];
                x = a[0];
                y = a[1];
                bx = b[0];
                by = b[1];
                cx = c[0];
                cy = c[1];
                dx1 = (bx - x) / 2;
                dy1 = (by - y) / 2;
                dx2 = (cx - x) / 2;
                dy2 = (cy - y) / 2;
                area = (dy2 * dx1 - dy1 * dx2) / 256 * 32;
                if (area <= 0)
                    continue;
                x = (bx + cx) / 2 - face->mask * 256;
                y = (by + cy) / 2 - face->mask * 256;
                x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((x + pos[0] - 0x7800) * 256, pos[2]) + 0x78;
                y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((y + pos[1] - 0x5000) * 256, pos[2]) + 0x50;
                if (x < -0x20 || y < -0x20 || x > 0x110 || y > 0xC0)
                    continue;
                s = face->mask * pos[2] / 16;
                pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * dy2, area);
                if (pa > 0x7FFF)
                    continue;
                if (pa < -0x7FFF)
                    continue;
                pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * -dx2, area);
                if (pb > 0x7FFF)
                    continue;
                if (pb < -0x7FFF)
                    continue;
                pc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * -dy1, area);
                if (pc > 0x7FFF)
                    continue;
                if (pc < -0x7FFF)
                    continue;
                pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx1 * s, area);
                if (pd > 0x7FFF)
                    continue;
                if (pd < -0x7FFF)
                    continue;
                page = (((u32)sys[0x888] << 0x1C) >> 0x1F) << 10;
                mat = (n << 5) + (u32)mats;
                cell = (vu16 *)(page + mat);
                cell[3];
                cell[3] = pa;
                cell[7];
                cell[7] = pb;
                cell[11];
                cell[11] = pc;
                cell[15];
                cell[15] = pd;
                if (((u8 *)mesh)[2] & 4)
                    pal = sub_080E5590(face->unk4, sub_080E5420(face));
                else
                    pal = sub_080E5590(face->unk4, 0);
                oam->attr0 = (y & 0xFF) | 0x300;
                oam->attr1 = (x & 0x1FF) | (face->side << 14) | (n << 9);
                n++;
                oam->attr2 = (pal << 12) | face->tile;
                oam->key = (pos[2] + (a[2] + b[2] + c[2]) / 2) >> 8;
                oam->attr3 = 0;
                oam = oam->next;
            }
        }
    }
    return oam;
}

/* Returns the shading setup, allocating and clearing it on first use (shade range -16..16). */
struct LightCtx *sub_080E53D4(void)
{
    if (gUnk_03000F90 == NULL)
    {
        gUnk_03000F90 = heap_alloc_raw(1, 0x60, gTagOb3l);
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, gUnk_03000F90, 0x60);
        gUnk_03000F90->min = -0x10;
        gUnk_03000F90->max = 0x10;
        gUnk_03000F90->unk0 = 0;
        gUnk_03000F90->unk1 = 0x10;
    }
    return gUnk_03000F90;
}

/* Shade of a face: the cosine between its normal (cross product of two edges) and the direction
 * from the light to the screen center, mapped linearly onto min..max. */
s32 sub_080E5420(struct MeshFace *face)
{
    s32 *a = face->v[0];
    s32 *b = face->v[1];
    s32 *c = face->v[2];
    s32 ux = (b[0] - a[0]) / 128;
    s32 uy = (b[1] - a[1]) / 128;
    s32 uz = (b[2] - a[2]) / 128;
    s32 vx = (c[0] - a[0]) / 128;
    s32 vy = (c[1] - a[1]) / 128;
    s32 vz = (c[2] - a[2]) / 128;
    s32 nx = (uy * vz - vy * uz) / 2;
    s32 ny = (uz * vx - ux * vz) / 2;
    s32 nz = (ux * vy - vx * uy) / 2;
    s32 lx = (0x7800 - gUnk_03000F90->x) / 128;
    s32 ly = (0x5000 - gUnk_03000F90->y) / 128;
    s32 lz = -gUnk_03000F90->z / 128;
    s32 len;
    s32 lo;
    s32 d;
    s32 dot;
    s32 hi;

    /* Product of both squared lengths, multiplied in place. */
    len = (nx * nx + ny * ny + nz * nz) / 256;
    len *= (lx * lx + ly * ly + lz * lz) / 256;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(len);
    /* The dot product is computed before the division routine's address. */
    dot = nx * lx + ny * ly + nz * lz;
    d = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dot, len);
    lo = gUnk_03000F90->min;
    hi = gUnk_03000F90->max;
    return (d + 256) * (hi - lo) / 512 + lo;
}
