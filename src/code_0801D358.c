#include "global.h"
#include "ram_routines.h"

struct HookObj14
{
    s32 x;
    s32 y;
    u8 filler8[0xC];
    void (*hook)(s32, s32, s32);
};

struct CullFlag
{
    u8 enabled;
} __attribute__((packed));

u8 clip_to_screen_rows(void *ctx, s16 *x0, s16 *y0, s16 *x1, s16 *y1);

/* Sets pixel (x, y) of the 4bpp 256-pixel-wide bitmap at *obj to `color`. */
static inline void plot_pixel(u8 **obj, s16 x, s16 y, s16 color)
{
    u8 *p = *obj + (y * 0x100 + x) / 2;

    if (x & 1)
        *p = (*p & 0xF) | (color << 4);
    else
        *p = (*p & 0xF0) | color;
}

/* Clips the edge (x0, y0)-(x1, y1) to screen rows 0..159 (only y is clipped);
   returns 0 when it lies entirely above or below the screen. */
static inline u8 clip_edge_rows(s16 *x0, s16 *y0, s16 *x1, s16 *y1)
{
    u8 code0;
    u8 code1;

    code0 = 0;
    code1 = 0;
    if (*y0 < 0)
        code0 |= 4;
    else if (*y0 > 0x9F)
        code0 |= 8;
    if (*y1 < 0)
        code1 |= 4;
    else if (*y1 > 0x9F)
        code1 |= 8;

    if (code0 == 0 && code1 == 0)
        return 1;
    if (code0 & code1)
        return 0;

    if (code0 != 0)
    {
        if (code0 & 4)
        {
            *x0 += (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
            *y0 = 0;
        }
        else if (code0 & 8)
        {
            *x0 += (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0);
            *y0 = 0x9F;
        }
    }
    if (code1 != 0)
    {
        if (code1 & 4)
        {
            *x1 = *x0 + (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
            *y1 = 0;
        }
        else if (code1 & 8)
        {
            *x1 = *x0 + (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0);
            *y1 = 0x9F;
        }
    }
    return 1;
}

void draw_edge(void *obj, s16 x0, s16 y0, s16 x1, s16 y1);
void fill_span_rows(void *obj, u8 color);

/* Draws a line from both ends towards the middle (Bresenham). Remaining
 * difference: obj lives in r10 and the loop counter in r9 (swapped), because
 * global-alloc ranks the loop counters slightly above obj. */
NONMATCH("asm/code_0801D358/sub_0801D358.s", void sub_0801D358(u8 **obj, s32 fromX, s32 fromY, s32 toX, s32 toY, u32 color))
{
    s16 x0 = fromX;
    s16 y0 = fromY;
    s16 x1 = toX;
    s16 y1 = toY;
    u8 c;
    s16 dx;
    s16 dy;
    s16 sx;
    s16 sy;
    s32 yNeg;

    c = color;
    if (!clip_to_screen_rows(obj, &x0, &y0, &x1, &y1))
        return;
    dx = x1 - x0;
    dy = y1 - y0;
    if (dx == 0 && dy == 0)
        return;
    sx = 1;
    if (dx < 0)
    {
        sx = -1;
        dx = -dx;
    }
    yNeg = dy < 0;
    sy = 1;
    if (yNeg)
    {
        sy = -1;
        dy = -dy;
    }
    if (dx >= dy)
    {
        s16 err;
        s32 i;

        err = -dx;
        for (i = 0; i < (dx + 1) / 2; i++)
        {
            plot_pixel(obj, x0, y0, c);
            plot_pixel(obj, x1, y1, c);
            x0 += sx;
            x1 -= sx;
            err += dy * 2;
            if (err >= 0)
            {
                y0 += sy;
                y1 -= sy;
                err -= dx * 2;
            }
        }
        if ((u8)(dx ^ 1) & 1)
            plot_pixel(obj, x0, y0, c);
    }
    else
    {
        s16 err;
        s32 i;

        err = -dy;
        for (i = 0; i < (dy + 1) / 2; i++)
        {
            plot_pixel(obj, x0, y0, c);
            plot_pixel(obj, x1, y1, c);
            y0 += sy;
            y1 -= sy;
            err += dx * 2;
            if (err >= 0)
            {
                x0 += sx;
                x1 -= sx;
                err -= dy * 2;
            }
        }
        if ((u8)(dy ^ 1) & 1)
            plot_pixel(obj, x0, y0, c);
    }
}
END_NONMATCH

/*
 * Rasterizes one polygon edge into the per-row span table (obj->spans): clips the edge to the
 * screen rows, then walks it with a Bresenham line from both ends at once, widening each row's
 * min/max x, so the rows between the two ends are filled.
 */
void draw_edge(void *obj, s16 x0, s16 y0, s16 x1, s16 y1)
{
    s16 ax;
    s16 ay;
    s16 sx;
    s16 sy;
    s32 yNeg;

    if (!clip_edge_rows(&x0, &y0, &x1, &y1))
        return;
    ax = x1 - x0;
    ay = y1 - y0;
    if (ax == 0 && ay == 0)
        return;
    sx = 1;
    if (ax < 0)
    {
        sx = -1;
        ax = -ax;
    }
    yNeg = ay < 0;
    sy = 2;
    if (yNeg)
    {
        sy = -2;
        ay = -ay;
    }
    if (ax >= ay)
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ax;
        rowA = ((s16 **)obj)[2] + y0 * 2;
        rowB = ((s16 **)obj)[2] + y1 * 2;
        for (i = 0; i < (ax + 1) / 2; i++)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
            if (rowB[0] > x1)
                rowB[0] = x1;
            if (rowB[1] < x1)
                rowB[1] = x1;
            x0 += sx;
            x1 -= sx;
            err += ay * 2;
            if (err >= 0)
            {
                rowA += sy;
                rowB -= sy;
                err -= ax * 2;
            }
        }
        if ((u8)(ax ^ 1) & 1)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
        }
    }
    else
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ay;
        rowA = ((s16 **)obj)[2] + y0 * 2;
        rowB = ((s16 **)obj)[2] + y1 * 2;
        for (i = 0; i < (ay + 1) / 2; i++)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
            if (rowB[0] > x1)
                rowB[0] = x1;
            if (rowB[1] < x1)
                rowB[1] = x1;
            rowA += sy;
            rowB -= sy;
            err += ax * 2;
            if (err >= 0)
            {
                x0 += sx;
                x1 -= sx;
                err -= ay * 2;
            }
        }
        if ((u8)(ay ^ 1) & 1)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
        }
    }
}

/* Fills each of the 160 rows of the 4bpp bitmap at obj[0] (0x80 bytes per row) between the
   pixel columns of the span table at obj[2] (first, last per row, clamped to 0..239) with the
   colour nibble `color`. Rows with first > last are skipped. */
void fill_span_rows(void *obj, u8 color)
{
    s16 *span = ((s16 **)obj)[2];
    u8 *line = ((u8 **)obj)[0];
    s32 row;

    for (row = 0; row < 160; row++, span += 2, line += 0x80)
    {
        s16 x0 = span[0];
        s16 x1 = span[1];

        if (x0 <= x1)
        {
            u8 *p;
            s16 n;

            if (x0 < 0)
                x0 = 0;
            if (x1 > 239)
                x1 = 239;
            p = line + x0 / 2;
            n = x1 - x0 + 1;
            if (x0 & 1)
            {
                *p = (*p & 0xF) | (color << 4);
                p++;
                n--;
            }
            if (n > 1)
            {
                u8 fill = color | (color << 4);
                s32 m = n / 2;

                while (m != 0)
                {
                    *p++ = fill;
                    m--;
                }
            }
            {
                /* a constant in a variable: `n & 1` alone is folded to `n << 16 & 0x10000` */
                s32 one = 1;

                if (n & one)
                    *p = (*p & 0xF0) | color;
            }
        }
    }
}

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void dma_cancel_request(void *dst);
void heap_free_a(void *p);
void heap_free_b(void *p);

/* DmaObj.buf4 is uploaded to VRAM + vramOff in 4 chunks of this many bytes (0x5000 in all). */
#define DMA_OBJ_CHUNK_SIZE 0x1400

struct DmaObj
{
    u8 *buf0;
    u8 *buf4;    /* tile graphics, 4 * DMA_OBJ_CHUNK_SIZE bytes (see anim_dma_upload) */
    u8 *buf8;
    u16 vramOff; /* where in VRAM buf4 goes */
    u8 filler0E[6];
    u8 *buf14;
    u8 *buf18;
};

struct GradObj
{
    u8 filler0[4];
    u16 *buf4;
    u8 filler8[4];
    u16 level;
    u16 vramOff;
};

/* Copies the object's 0x5000-byte tile buffer to VRAM + vramOff, in 4 chunks of
   DMA_OBJ_CHUNK_SIZE bytes, each copied (or queued) with interrupts off. */
void anim_dma_upload(struct DmaObj *obj)
{
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4, (void *)(VRAM + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4 + DMA_OBJ_CHUNK_SIZE, (void *)(VRAM + DMA_OBJ_CHUNK_SIZE + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4 + 2 * DMA_OBJ_CHUNK_SIZE, (void *)(VRAM + 2 * DMA_OBJ_CHUNK_SIZE + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4 + 3 * DMA_OBJ_CHUNK_SIZE, (void *)(VRAM + 3 * DMA_OBJ_CHUNK_SIZE + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
}

void cpu_fast_set(const void *src, void *dst, u32 ctl);

/* Fills the 0x5000-byte buffer at *dstSlot with a word that repeats the 4-bit value in every nibble
   (one colour index across a whole 8bpp-free tile block), using CpuFastSet's fill mode. */
void fill_block_word(void **dstSlot, u32 value)
{
    register u32 nibble asm("r3") = value;
    register u32 word asm("r1");
    u32 shifted;
    u32 fillWord;

    word = (nibble << 4) | nibble;
    shifted = nibble << 8;
    word |= shifted;
    shifted = nibble << 12;
    word |= shifted;
    shifted = nibble << 16;
    word |= shifted;
    shifted = nibble << 20;
    word |= shifted;
    shifted = nibble << 24;
    word |= shifted;
    shifted = nibble << 28;
    word |= shifted;
    fillWord = word;
    cpu_fast_set(&fillWord, *dstSlot, 0x01001400);
}

/* Calls the object's hook (at +0x14) with the object's x and y; the hook's third argument is x again. */
void obj_call_hook_14(struct HookObj14 *obj)
{
    s32 x = obj->x;
    s32 y = obj->y;
    void (*hook)(s32, s32, s32) = obj->hook;
    hook(x, y, x);
}

/* Draws a quad into obj's bitmap: the outline runs 0 -> 1 -> 3 -> 2 -> 0 (the vertices are given in Z order), then
 * the inside is filled with color. With cull enabled, a quad whose first two edges turn the wrong way (facing away)
 * is skipped. The object's begin hook (vtable slot 6) runs before the first edge. */
void draw_quad_face(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, struct CullFlag cull)
{
    if (cull.enabled)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }
    ((void (**)(void *))obj)[6](((void **)obj)[2]);
    draw_edge(obj, x0, y0, x1, y1);
    draw_edge(obj, x1, y1, x3, y3);
    draw_edge(obj, x3, y3, x2, y2);
    draw_edge(obj, x2, y2, x0, y0);
    fill_span_rows(obj, color);
}

void draw_edge(void *obj, s16 x0, s16 y0, s16 x1, s16 y1);
void fill_span_rows(void *obj, u8 color);

/* Draws the triangle (x0, y0), (x1, y1), (x2, y2) into the span table of `raster`: its three edges, then
   the rows between them. With cull.enabled set, a back-facing triangle (negative cross product) is skipped. */
void draw_triangle_checked(void *raster, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, struct CullFlag cull)
{
    if (cull.enabled)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }
    ((void (**)(void *))raster)[6](((void **)raster)[2]);
    draw_edge(raster, x0, y0, x1, y1);
    draw_edge(raster, x1, y1, x2, y2);
    draw_edge(raster, x2, y2, x0, y0);
    fill_span_rows(raster, color);
}

/* Fills the object's 0x280-entry colour ramp (buf4): each entry is the object's 15-bit colour level
   scaled down by 5 bits, plus its index, with the top bits set. The ramp is then copied to
   VRAM + vramOff as 0x500 bytes. */
void build_gradient_table(struct GradObj *obj)
{
    struct GradObj *grad = obj;
    u16 *dst = grad->buf4;
    s32 i;

    for (i = 0; i <= 0x27F; i++)
    {
        *dst = (((grad->level & 0x7FFF) >> 5) + i) | 0xF000;
        dst++;
    }
    dma_copy_or_queue(grad->buf4, (void *)(0x06000000 + grad->vramOff), 0x500, 0x20, 0);
}

/* Destructor of a DmaObj: cancels the four queued VRAM uploads of its tile buffer (each with
   interrupts off, see anim_dma_upload), frees buf18, buf14, buf8 and buf0 (not buf4) and,
   when bit 0 of `flags` is set, the object itself. */
void obj_dma_cancel_and_free(struct DmaObj *obj, u32 flags)
{
    REG_IME = 0;
    dma_cancel_request((void *)(VRAM + obj->vramOff));
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request((void *)(VRAM + DMA_OBJ_CHUNK_SIZE + obj->vramOff));
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request((void *)(VRAM + 2 * DMA_OBJ_CHUNK_SIZE + obj->vramOff));
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request((void *)(VRAM + 3 * DMA_OBJ_CHUNK_SIZE + obj->vramOff));
    REG_IME = 1;
    if (obj->buf18 != NULL)
    {
        heap_free_a(obj->buf18);
    }
    if (obj->buf14 != NULL)
    {
        heap_free_a(obj->buf14);
    }
    if (obj->buf8 != NULL)
    {
        heap_free_a(obj->buf8);
    }
    if (obj->buf0 != NULL)
    {
        heap_free_a(obj->buf0);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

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
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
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

/* A sprite animation object as obj_load_record sets it up from its record table (tab38: a header,
   then the offset of each record). */
struct RecObj
{
    u8 filler0[0x11];
    u8 flags11;
    u8 flags12;
    u8 flags13;
    u8 filler14[0x20 - 0x14];
    s8 step20;
    u8 id21;
    u8 frame22;
    u8 cell23;
    u8 byte24;
    u8 count25;
    u8 byte26;
    u8 byte27;
    u8 byte28;
    u8 flags29;
    s16 remaining2A;
    s16 travelled2C;
    u8 filler2E[0x38 - 0x2E];
    u8 *tab38;
    u8 *table3C;
    s32 result40;
    u8 *ptr44;
    u32 *ptr48;
    u8 *buf4C;
    u8 *data50;
    s32 unk54;
    u8 filler58[0x5C - 0x58];
    void (*cb5C)(void *, s32);
    s32 cbArg60;
};

extern u8 gSys[];
extern u32 gUnk_03000C78;
extern u32 gUnk_03000C84; /* the RAM copy of the decompressor */
void sub_0800063C(void);
u32 read_varlen_plus1(const void *src);
void decode_e400();

/* gSys + 0x888: bit 5 picks the palette bank (+1) of freshly loaded sprite records */
struct SysBits888
{
    u8 filler0[0x888];
    u8 lo3 : 3;
    u8 oamBank : 1;     /* which half of the double-buffered OAM copy (gSys + 0x80) is drawn into */
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

/* RecObj.flags29 as bits: 5 keeps the record's graphics unpacked, 6 marks it loaded */
struct RecFlags29
{
    u8 filler0[0x29];
    u8 lo5 : 5;
    u8 keep : 1;
    u8 loaded : 1;
    u8 bit7 : 1;
} __attribute__((packed));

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
                ((void (*)(u32, u32))gUnk_03000C84)(obj->ptr48[1], obj->ptr48[2]);
                *obj->ptr48 = 0;
                obj->data50 = NULL;
                ((struct RecObjBits *)obj)->hi2_12 = ((struct SysBits888 *)gSys)->bit5 + 1;
            }
        }
        if (obj->data50 == NULL && obj->ptr44 == NULL)
            ((struct RecObjBits *)obj)->hi2_12 = ((struct SysBits888 *)gSys)->bit5 + 1;
        if (obj->unk54 != 0)
            ((struct RecObjBits *)obj)->lo2_13 = ((struct SysBits888 *)gSys)->bit5 + 1;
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

void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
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

struct Bits12
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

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

struct GfxObj
{
    u8 filler0[4];
    s16 h04;
    s16 h06;
    s16 h08;
    s16 h0A;
    u16 h0C;
    u8 filler0E[2];
    u8 b10;
    u8 b11;
    u8 b12;
    u8 b13;
    u16 h14;
    u8 filler16[0xC];
    u8 b22;
    u8 filler23[3];
    u8 b26;
    u8 filler27;
    u8 b28;
    u8 b29;
    u8 filler2A[4];
    u16 h2E;
    u16 h30;
    u8 filler32[2];
    u32 w34;
    u8 filler38[8];
    u8 *p40;
    u8 *p44;
    u32 *p48;
    u8 *p4C;
    u8 *p50;
    u8 *p54;
    u8 *p58;
};

typedef u32 (*GfxCmdFn)(u32 value, struct GfxObj *obj, u8 **cur, s32 arg, u8 *endp, s32 *slot, s32 k, u32 ctr);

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
    u16 affSlot : 5;    /* bits 1-5: first affine slot this frame */
    u16 affUsed : 4;    /* bits 6-9: affine slots filled this frame */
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
    u16 noDma : 1;      /* bit 10 */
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
    u32 sx : 16;
    u32 sy : 16;
    u32 theta : 16;
    u32 pad : 16;
};

typedef u32 (*GfxSpriteCmdFn)(u32 value, struct GfxSprite *obj, u8 **cur, s32 arg, u8 *endp, s32 *slots, s32 slot, u32 ctr);
typedef s32 (*MathDivFn)(s32 num, s32 den);

extern u8 gSys[];
extern u8 gUnk_02000280[];
extern u32 gUnk_03000D58[];

void cpu_set(const void *src, void *dst, u32 ctl);
void table_register(void *p);
void obj_affine_set(void *params, void *dst, u32 count, u32 stride);
u32 read_varlen_plus1(const void *src);

/* Remaining differences are register allocation: obj gets r6 instead of r7,
 * the affine loop counters are spilled and the gMathRoutines address is kept
 * in a callee-saved register instead of being reloaded per use, and the
 * shrink check builds its 0x100 constant differently. */
NONMATCH("asm/code_0801D358/obj_gfx_step.s", u32 obj_gfx_step(struct GfxSprite *obj, u32 value, u32 ctr))
{
    struct GfxAffineSrc affA;
    u8 *cmd;
    struct GfxAffineSrc affB;
    u8 *cur;
    s32 n;
    s32 slot;
    u8 *endp;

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
            table_register(obj->job48);
        }
        else if (*obj->job48 == 0)
        {
            obj->packed50 = NULL;
            obj->upload = ((struct SysBits888 *)gSys)->bit5 + 1;
        }
    }

    if (obj->job48 != NULL && *obj->job48 != 0)
        return value;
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
    if (obj->hidden)
        return value;
    {
        /* filled by the frame command: up to 4 affine slots (-1 = unused) */
        s8 slots[4];

        if (obj->palMode != 0)
        {
            if (obj->palMode == 1)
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
                    cpu_set(obj->pal54 + j * 32, gUnk_02000280 + bit * 32, 0x04000008);
                    *(u16 *)gSys |= 1 << bit;
                    bit++;
                    mask >>= 1;
                }
            }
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
                s32 k;

                for (k = 0; k < n; k++)
                {
                    s16 v;
                    s16 q;
                    s32 a;
                    s32 shrink;

                    v = cur[2] | (cur[3] << 8);
                    q = MATH_ROUTINE(MathDivFn, iwram_div)(0x01000000, obj->scaleX * (s16)v);
                    if (obj->flipX)
                        q = -q;
                    affA.sx = q;
                    v = cur[4] | (cur[5] << 8);
                    q = MATH_ROUTINE(MathDivFn, iwram_div)(0x01000000, obj->scaleY * (s16)v);
                    if (obj->flipY)
                        q = -q;
                    affA.sy = q;
                    v = cur[0] | (cur[1] << 8);
                    if (obj->flipX)
                        v = -v;
                    if (obj->flipY)
                        v = -v;
                    a = obj->angle - (s16)v;
                    affA.theta = a;
                    obj_affine_set(&affA, oam, 1, 8);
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
                    oam += 16;
                    slot++;
                    obj->affUsed++;
                    cur += 6;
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
            s32 i;

            for (i = 0; i < 4; i++)
            {
                s32 v = slots[i];
                s16 *oam;
                u16 pa;
                u16 pd;
                s32 shrink;

                if (v == -1)
                    continue;
                oam = (s16 *)(oamBase + v * 32);
                pa = obj->scaleX;
                if (obj->scaleX != 0x100)
                    pa = MATH_ROUTINE(MathDivFn, iwram_div)(0x10000, obj->scaleX);
                if (i & 1)
                    pa = -pa;
                affB.sx = pa;
                pd = obj->scaleY;
                if (obj->scaleY != 0x100)
                    pd = MATH_ROUTINE(MathDivFn, iwram_div)(0x10000, obj->scaleY);
                if (i & 2)
                    pd = -pd;
                affB.sy = pd;
                affB.theta = obj->angle;
                obj_affine_set(&affB, oam, 1, 8);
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
        }

        if (endp == NULL)
            return value;
        {
            u8 *list = ((struct SysBits888 *)gSys)->bit5 ? obj->dmaList58 : cur;
            u32 acc = 0;
            u32 noDma = obj->noDma;

            if (list != NULL)
            {
                s32 cnt = *list++;
                u32 vram = obj->vram2E;
                s32 i;

                for (i = 0; i < cnt; i++)
                {
                    s32 tile = list[0] | ((list[1] & 3) << 8);
                    s32 len = list[2] << 5;

                    if (!noDma)
                        dma_copy_or_queue(obj->gfx4C + tile * 32, (void *)(0x06010000 + vram), len, 0x20, 0);
                    vram += len;
                    acc += len;
                    list += 3;
                }
            }
            obj->len30 = acc;
            obj->dmaList58 = ((struct SysBits888 *)gSys)->bit5 ? cur : NULL;
        }
        return value;
    }
}
END_NONMATCH
