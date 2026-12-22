/* Clips and draws lines into an object's 4bpp bitmap. */

#include "global.h"
#include "gfx/line_draw.h"

/* Clips the line (x0, y0)-(x1, y1) to the 240x160 screen (Cohen-Sutherland): the endpoints outside
   the screen move to where the line crosses an edge. Returns 1 if the clipped line is visible, else 0. */
u8 canvas_clip_line(void *obj, s16 *x0, s16 *y0, s16 *x1, s16 *y1)
{
    u8 out0;
    u8 out1;

    out0 = 0;
    out1 = 0;
    if (*x0 < 0)
        out0 = 1;
    else if (*x0 > 0xEF)
        out0 = 2;
    if (*y0 < 0)
        out0 |= 4;
    else if (*y0 > 0x9F)
        out0 |= 8;
    if (*x1 < 0)
        out1 = 1;
    else if (*x1 > 0xEF)
        out1 = 2;
    if (*y1 < 0)
        out1 |= 4;
    else if (*y1 > 0x9F)
        out1 |= 8;

    if (out0 == 0 && out1 == 0)
        return 1;
    if (out0 & out1)
    {
    reject:
        return 0;
    }

    if (out0 != 0)
    {
        if (out0 & 1)
        {
            s32 y = (*y1 - *y0) * (0 - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x0 = 0;
                *y0 = y;
                goto clip_end;
            }
        }
        else if (out0 & 2)
        {
            s32 y = (*y1 - *y0) * (0xEF - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x0 = 0xEF;
                *y0 = y;
                goto clip_end;
            }
        }
        if (out0 & 4)
        {
            s32 x = (*x1 - *x0) * (0 - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x0 = x;
            *y0 = 0;
        }
        else if (out0 & 8)
        {
            s32 x = (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x0 = x;
            *y0 = 0x9F;
        }
        else
        {
            goto reject;
        }
    }

clip_end:
    if (out1 != 0)
    {
        if (out1 & 1)
        {
            s32 y = (*y1 - *y0) * (0 - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x1 = 0;
                *y1 = y;
                return 1;
            }
        }
        else if (out1 & 2)
        {
            s32 y = (*y1 - *y0) * (0xEF - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x1 = 0xEF;
                *y1 = y;
                return 1;
            }
        }
        if (out1 & 4)
        {
            s32 x = (*x1 - *x0) * (0 - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x1 = x;
            *y1 = 0;
        }
        else if (out1 & 8)
        {
            s32 x = (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x1 = x;
            *y1 = 0x9F;
        }
        else
        {
            goto reject;
        }
    }
    return 1;
}

// Sets one pixel of a 4bpp 256-pixel-wide bitmap (odd x is the high nibble).
static inline void plot_4bpp(u8 **bitmap, s16 x, s16 y, s16 color)
{
    u8 *p = *bitmap + (y * 256 + x) / 2;
    s16 odd = x & 1;

    if (odd)
    {
        *p = (*p & 0xF) | (color * 16);
    }
    else
    {
        *p &= 0xF0;
        *p |= color;
    }
}

/* Draws a line in the 4bpp 256-pixel-wide bitmap at *bitmap, clipped to the screen, with a
 * symmetric double-step algorithm: every step plots two pixels from each end, picking one of three
 * patterns by the error term, then the last (length + 1) % 4 - 1 pixels are plotted from the start.
 * The steep branch adds dy * 4 (not dx * 4) in its shallow loop and compares with (dy - dx) * 2 in
 * its steep loop, as the original does. */
void canvas_draw_line_double_step(u8 **bitmap, s16 x0, s16 y0, s16 x1, s16 y1, u8 color)
{
    s16 dx;
    s16 dy;
    s16 sx;
    s16 sy;
    s16 err;
    s32 neg;

    if (!canvas_clip_line(bitmap, &x0, &y0, &x1, &y1))
        return;
    dx = x1 - x0;
    dy = y1 - y0;
    neg = dx < 0;
    sx = 1;
    if (neg)
    {
        sx = -1;
        dx = -dx;
    }
    neg = dy < 0;
    sy = 1;
    if (neg)
    {
        sy = -1;
        dy = -dy;
    }
    if (dx >= dy)
    {
        s32 i;

        err = -dx;
        if (dx >= dy * 2)
        {
            s32 j;

            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4;
                if (err < 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
                else if (err < dy * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                    err -= dx * 2;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    err -= dx * 2;
                }
            }
        }
        else
        {
            s32 j;

            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4 - dx * 2;
                if (err >= 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0 + sy, color);
                    plot_4bpp(bitmap, x1 - sx, y1 - sy, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dx * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
            }
        }
        for (i = 1; i < (dx + 1) % 4; i++)
        {
            plot_4bpp(bitmap, x0, y0, color);
            x0 += sx;
            err += dy * 2;
            if (err >= 0)
            {
                y0 += sy;
                err -= dx * 2;
            }
        }
    }
    else
    {
        s32 i;

        err = -dy;
        if (dy >= dx * 2)
        {
            s32 j;

            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dy * 4;
                if (err < 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
                else if (err < dx * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                    err -= dy * 2;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
            }
        }
        else
        {
            s32 j;

            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dx * 4 - dy * 2;
                if (err >= 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0 + sy, color);
                    plot_4bpp(bitmap, x1 - sx, y1 - sy, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
            }
        }
        for (i = 1; i < (dy + 1) % 4; i++)
        {
            plot_4bpp(bitmap, x0, y0, color);
            y0 += sy;
            err += dx * 2;
            if (err >= 0)
            {
                x0 += sx;
                err -= dy * 2;
            }
        }
    }
}

/* Sets pixel (x, y) of the 4bpp 256-pixel-wide bitmap at *obj to `color`. */
static inline void plot_pixel(u8 **obj, s16 x, s16 y, s16 color)
{
    u8 *p = *obj + (y * 0x100 + x) / 2;

    if (x & 1)
        *p = (*p & 0xF) | (color << 4);
    else
        *p = (*p & 0xF0) | color;
}

/* Draws a line from (x0, y0) to (x1, y1) in colour `color` from both ends towards the middle
   (Bresenham), after clipping it to the screen rows. */
static inline void draw_line(u8 **obj, s16 x0, s16 y0, s16 x1, s16 y1, u32 color)
{
    u8 c = color;
    s16 dx;
    s16 dy;
    s16 sx;
    s16 sy;
    s32 dyWide;

    if (!canvas_clip_line(obj, &x0, &y0, &x1, &y1))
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
    dyWide = dy;
    sy = 1;
    if (dyWide < 0)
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

/* Line drawing entry point for the 4bpp bitmap at *obj. */
void canvas_draw_line(u8 **obj, s32 x0, s32 y0, s32 x1, s32 y1, u32 color)
{
    draw_line(obj, x0, y0, x1, y1, color);
}
