#ifndef GUARD_MINIGAME_BG_MAP_H
#define GUARD_MINIGAME_BG_MAP_H

/* The minigames keep pictures they need later in parts of their BG maps that are not on the screen, and copy
 * them to where they are to appear. */

/* Entry (x, y) of a BG map that is 32 tiles wide */
#define BG_MAP_AT(map, x, y) ((u16 *)((y) * 64 + ((x) * 2 + (u32)(map))))

static inline void copy_map_tiles_4x2(u16 *map, s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = BG_MAP_AT(map, srcX, srcY);
    u16 *dst = BG_MAP_AT(map, dstX, dstY);

    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[32] = src[32];
    dst[33] = src[33];
    dst[34] = src[34];
    dst[35] = src[35];
}

static inline void copy_map_tiles_2x2(u16 *map, s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = BG_MAP_AT(map, srcX, srcY);
    u16 *dst = BG_MAP_AT(map, dstX, dstY);

    dst[0] = src[0];
    dst[1] = src[1];
    dst[32] = src[32];
    dst[33] = src[33];
}

#endif /* GUARD_MINIGAME_BG_MAP_H */
