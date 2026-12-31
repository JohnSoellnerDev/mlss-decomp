/* The background of a battle: its moving rectangles, tiles and palettes. */

#include "global.h"
#include "battle/battle_bg.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

#define BATTLE_BG_MAP_SIZE 0x2000
#define BATTLE_BG_VRAM     BG_MAP(26)

/* The background of a battle */
struct BattleBg
{
    u8 tileset;      /* gBattleBgTilesetParts */
    u8 metatiles;    /* gBattleBgMetatilePairs */
    u8 palette;      /* gBattleBgPaletteNumbers */
    u8 layouts;      /* gBattleBgLayoutSets */
    u8 anims;        /* gMapTileAnims (and gBattleBgRectAnims) */
    u8 paletteAnims; /* gMapPaletteAnims */
    u8 filler6;

    u8 backMode;   /* how BG0 follows the camera: BATTLE_BG_* */
    u8 backStart;  /* where BG0 starts: x in 32 pixels (high nibble) and y in 16 pixels */
    u8 priorities; /* those of BG0 (high nibble) and BG1, in gBattleBgPriorities */
    u8 fillerA[0x2];
};

/* The two parts of a tileset in gBattleBgTilesets */
struct TilesetParts
{
    u8 part0;
    u8 part1;
    u8 filler2[2];
};

/* One frame of an animation that changes rectangles of the map */
struct MapTileAnimFrameDef
{
    u8 duration; /* bit 7: last frame */
    u8 filler1[3];
    u16 *rect0;
    u16 *rect1;
};

/* One such animation: a list has up to 4, and the last one has bit 7 of flags set. */
struct MapTileAnimDef
{
    u8 flags;
    u8 filler1[3];
    const struct MapTileAnimFrameDef *frames;
};

extern const struct BattleBg gBattleBgs[];
extern const u8 gBattleBgPaletteNumbers[];
extern const u16 gBattleBgPriorities[];
extern const struct TilesetParts gBattleBgTilesetParts[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];

/* The lists of the rectangle animations, NULL: none */
extern const struct MapTileAnimDef *const gBattleBgRectAnims[];

/* Starts the animations of the background that change rectangles of metatiles. Never used, like
 * BattleBackground::step_rect_anims. */
void BattleBackground::load_rect_anims()
{
    u8 listIndex = gBattleBgs[selector].anims;
    const struct MapTileAnimDef *list = gBattleBgRectAnims[listIndex];
    const struct MapTileAnimFrameDef *frames;
    u16 i;
    u16 frame;

    for (i = 0; i < 4; i++)
    {
        tileAnims[i].active = 0;
        tileAnims[i].type = 0;
        tileAnims[i].frame = 0;
        tileAnims[i].timer = 0;
    }

    if (list != NULL)
    {
        i = 0;
        do
        {
            tileAnims[i].active = 0x80;
            tileAnims[i].type = list[i].flags & 0x7F;

            tileAnims[i].frame = 0;
            frames = list[i].frames;
            frame = 0;
            do
            {
                tileAnims[i].durations[frame] = frames[frame].duration & 0x7F;
                tileAnims[i].rects0[frame] = frames[frame].rect0;
                tileAnims[i].rects1[frame] = frames[frame].rect1;
            } while (!(frames[frame++].duration & 0x80));

            tileAnims[i].frameCount = frame;
            tileAnims[i].timer = tileAnims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

/* One frame of these animations. */
void BattleBackground::step_rect_anims()
{
    u8 changed = 0;
    u8 slot;
    u8 frame;

    for (slot = 0; slot < 4; slot++)
    {
        if (tileAnims[slot].active != 0 && --tileAnims[slot].timer == 0)
        {
            tileAnims[slot].frame++;
            if (tileAnims[slot].frame >= tileAnims[slot].frameCount)
                tileAnims[slot].frame = 0;
            frame = tileAnims[slot].frame;
            tileAnims[slot].timer = tileAnims[slot].durations[frame];

            if (tileAnims[slot].rects0[frame] != NULL)
                put_rect(0, tileAnims[slot].rects0[frame]);
            if (tileAnims[slot].rects1[frame] != NULL)
                put_rect(1, tileAnims[slot].rects1[frame]);
            changed++;
        }
    }

    if (changed)
        dma_copy_or_queue(bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Puts a rectangle of metatiles on a layer: its place (x and y in a byte each), its size, then the
 * numbers. A 0 leaves what is there. */
void BattleBackground::put_rect(u16 layer, u16 *rect)
{
    u32 x = rect[0] >> 8;
    u32 y = rect[0] & 0xFF;
    u32 cols = rect[1] >> 8;
    u32 rows = rect[1] & 0xFF;
    u16 pos = 2;
    u8 row;
    u8 col;

    for (row = 0; row < rows; row++)
    {
        u16 rowStart = x + ((layer << 9) + ((y + row) << 5));

        for (col = 0; col < cols; col++)
        {
            if (rect[pos] != 0)
            {
                tilemap[rowStart + col] = rect[pos];
                draw_metatile(layer, x + col, y + row, tilemap[rowStart + col]);
            }

            pos++;
        }
    }
}

/* One frame of the tile animations, unless they are stopped. */
void BattleBackground::step_tile_anims()
{
    u8 i;

    if (animLock == 0)
    {
        for (i = 0; i < 16; i++)
            switch (anim[i].state & 0xF0)
            {
            case 0:
                break;

            case MAP_ANIM_WAITING:
                if (--anim[i].timer == 0)
                    anim[i].state = (anim[i].state & 0xF) + MAP_ANIM_NEXT_FRAME;
                break;

            case MAP_ANIM_NEXT_FRAME:
                anim[i].state &= 0xF;
                anim[i].state += MAP_ANIM_WAITING;
                switch (anim[i].state & 0xF)
                {
                case MAP_ANIM_MODE_LOOP:
                    if (++anim[i].frame >= anim[i].frameCount)
                        anim[i].frame = 0;
                    anim[i].timer = anim[i].durations[anim[i].frame];
                    upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                    break;

                case MAP_ANIM_MODE_PINGPONG:
                    if (anim[i].turns & 1)
                    {
                        if (--anim[i].frame < 0)
                        {
                            anim[i].turns++;
                            anim[i].frame = 1;
                        }
                    }
                    else
                    {
                        if (++anim[i].frame >= anim[i].frameCount)
                        {
                            anim[i].turns++;
                            anim[i].frame = anim[i].frameCount - 2;
                        }
                    }

                    anim[i].timer = anim[i].durations[anim[i].frame];
                    upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                    break;

                case MAP_ANIM_MODE_ONCE:
                    if (++anim[i].frame >= anim[i].frameCount)
                    {
                        anim[i].state = 0;
                    }
                    else
                    {
                        anim[i].timer = anim[i].durations[anim[i].frame];
                        upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                    }
                    break;
                }
                break;
            }
    }
}

/* Copies the tiles of an animation's frame to VRAM. */
void BattleBackground::upload_tiles(u16 tileSlot, u8 tileCount, u16 tileset)
{
    const void *archive = gMapAnimTiles;
    const u8 *bytes = archive;
    const u32 *offsets = archive;
    dma_copy_or_queue(bytes + offsets[tileset], (void *)(VRAM + tileSlot * TILE_SIZE_4BPP),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Starts the tile animations of the background. */
void BattleBackground::load_tile_anims()
{
    u8 last;
    u8 slot;
    u8 tile;
    const struct MapAnimEntry *anims;

    animLock = 0;

    for (slot = 0; slot < 16; slot++)
    {
        anim[slot].state = 0;
        anim[slot].vramTile = 0;
        anim[slot].tileCount = 0;
        anim[slot].timer = 0;
        anim[slot].frameCount = 0;
        anim[slot].frame = 0;
        anim[slot].turns = 0;

        for (tile = 0; tile < 16; tile++)
        {
            anim[slot].tilesets[tile] = 0;
            anim[slot].durations[tile] = 0;
        }
    }

    anims = gMapTileAnims[gBattleBgs[selector].anims];
    if (anims != NULL)
    {
        slot = 0;
        do
        {
            u8 flags = anims[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[slot].state = 0;
            }
            else
            {
                const struct MapAnimFrame *frames;

                anim[slot].state = anims[slot].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = anims[slot].vramTile;
                anim[slot].tileCount = anims[slot].tileCount;

                frames = anims[slot].frames;
                tile = 0;
                do
                {
                    anim[slot].tilesets[tile] = frames[tile].tileset;
                    anim[slot].durations[tile] = frames[tile].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[tile++].duration & MAP_ANIM_FRAME_LAST));

                anim[slot].frameCount = tile;
                anim[slot].frame = 0;
                anim[slot].turns = 0;
            }

            last = anims[slot++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts the palette animations of the background. */
void BattleBackground::start_palette_anims()
{
    u8 i;

    for (i = 0; i < 4; i++)
        paletteAnims[i] = NO_PALETTE_SLOT;

    if (fader != NULL)
    {
        u8 listIndex = gBattleBgs[selector].paletteAnims;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                    paletteAnims[i] = fader->anim_start(NO_PALETTE_SLOT, list[i].anim | 0x5000, OWN_PALETTE,
                                                        ALL_PALETTES, ALL_PALETTES);
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}
