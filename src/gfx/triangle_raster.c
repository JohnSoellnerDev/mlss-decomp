/* Polygon edge, span, triangle and quad rasterizer for an object bitmap, with its colour ramp and
 * the DMA object destructor. */

#include "global.h"
#include "structs.h"
#include "gfx/triangle_raster.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"

struct HookObj14
{
    s32 x;
    s32 y;
    u8 filler8[0xC];
    void (*hook)(s32, s32, s32);
};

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
    dma_copy_or_queue(obj->buf4 + DMA_OBJ_CHUNK_SIZE, (void *)(VRAM + DMA_OBJ_CHUNK_SIZE + obj->vramOff),
                      DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4 + 2 * DMA_OBJ_CHUNK_SIZE,
                      (void *)(VRAM + 2 * DMA_OBJ_CHUNK_SIZE + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(obj->buf4 + 3 * DMA_OBJ_CHUNK_SIZE,
                      (void *)(VRAM + 3 * DMA_OBJ_CHUNK_SIZE + obj->vramOff), DMA_OBJ_CHUNK_SIZE, 0x20, 0);
    REG_IME = 1;
}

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
void draw_quad_face(void *obj, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color,
                    struct CullFlag cull)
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

/* Draws the triangle (x0, y0), (x1, y1), (x2, y2) into the span table of `raster`: its three edges, then
   the rows between them. With cull.enabled set, a back-facing triangle (negative cross product) is skipped. */
void draw_triangle_checked(void *raster, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color,
                           struct CullFlag cull)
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
    dma_cancel_request(VRAM + obj->vramOff);
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request(VRAM + DMA_OBJ_CHUNK_SIZE + obj->vramOff);
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request(VRAM + 2 * DMA_OBJ_CHUNK_SIZE + obj->vramOff);
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request(VRAM + 3 * DMA_OBJ_CHUNK_SIZE + obj->vramOff);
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
