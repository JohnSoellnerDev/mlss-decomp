#ifndef GUARD_MINIGAME_BG_MAP_H
#define GUARD_MINIGAME_BG_MAP_H

/* The minigames keep pictures they need later in parts of their BG maps that are not on the screen, and copy
 * them to where they are to appear. */

inline void copy_map_tiles_4x2(u16 *map, s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = (u16 *)(srcY * 64 + (u32)&map[srcX]);
    u16 *dst = (u16 *)(dstY * 64 + (u32)&map[dstX]);

    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[32] = src[32];
    dst[33] = src[33];
    dst[34] = src[34];
    dst[35] = src[35];
}

#endif /* GUARD_MINIGAME_BG_MAP_H */
