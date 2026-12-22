#ifndef GUARD_MENU_DRAW_SPRITE_INLINE_H
#define GUARD_MENU_DRAW_SPRITE_INLINE_H

#include "global.h"

extern const u8 gTimeTemplate[];
void *memcpy(void *dst, const void *src, unsigned long n);

/* draw_sprite, inlined where it's called with constants: writes one OAM entry and returns the
 * next one, unless the sprite is entirely above the screen (y negative and below its height
 * from gTimeTemplate[shape][size]). */
static inline u16 *draw_sprite_inline(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio,
                                      u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];

    memcpy(heights, gTimeTemplate, sizeof(heights));
    if (y < 0 && y < heights[shape][size])
        return oam;
    oam[0] = (y & 0xFF) | (shape << 14 | mode << 10);
    oam[1] = (x & 0x1FF) | (size << 14 | (u8)(flipV << 4 | flipH << 3) << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

#endif // GUARD_MENU_DRAW_SPRITE_INLINE_H
