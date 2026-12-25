#ifndef GUARD_FIELD_MAP_DATA_H
#define GUARD_FIELD_MAP_DATA_H

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/unpack.h"

struct UnpackJob;

#define NO_LAYOUT 0xFFFF

/* Sizes of the buffers of a map in memory */
#define MAP_BG_SIZE        0x3000 /* three layers of two screens */
#define MAP_TILEMAP_SIZE   0x3000
#define MAP_METATILES_SIZE 0x2800
#define MAP_TILE_PART_SIZE 0x2000 /* a tileset comes in three parts. */
#define METATILE_SET_SIZE  0x800  /* tiles; four of them are a metatile */

/* Where they go in VRAM */
#define MAP_TILE_VRAM(tile)      ((void *)(VRAM + 0x4000 + (tile) * TILE_SIZE_4BPP))
#define MAP_TILE_PART_VRAM(part) ((void *)(VRAM + 0x4000 + (part) * MAP_TILE_PART_SIZE))

#define PALETTE_ANIM_ON_DEMAND 0x40 /* not started with the map (field_map_start_palette_anim does it) */
#define PALETTE_ANIM_LAST      0x80

/* The layouts of a map's layers (in gMapLayouts, 0xFFFF: none), the main layer first, and its collision grid
 * (in gCollisionGrids). */
struct MapLayoutSet
{
    u16 layers[3];
    u16 grid;
};

/* The two halves of a map's metatiles, in gMapMetatileSets */
struct MetatilePair
{
    u16 low;  /* numbers 0 to 0x1FF */
    u16 high; /* 0x200 to 0x3FF */
};

/* A palette animation of a map: a list has up to 4 of them */
struct MapPaletteAnim
{
    u8 flags; /* PALETTE_ANIM_* */
    u8 anim;  /* the animation in table 5 of the fader */
    u8 filler2[2];
};

extern const struct MapLayoutSet gMapLayoutSets[];
extern s16 gDriftX[];
extern s16 gDriftY[];
extern const struct MetatilePair gMapMetatilePairs[];
extern const u32 gMapMetatileSets[];
extern const u32 gMapLayouts[];
extern const u32 gMapTilesets[];

/* 4 bytes for each tileset: its three parts in gMapTilesets, or NO_TILE_PART */
extern const u8 gMapTilesetParts[];
extern struct UnpackJob gTileUnpackJob;
extern const u32 gMapPalettes[];
extern const u32 gMapPalettesGbp[];
extern const u8 gMapPaletteNumbers[];
extern const u32 gMapAnimTiles[];
extern const struct MapPaletteAnim *const gMapPaletteAnims[];
extern const struct MapAnimEntry *const gMapTileAnims[];

/* Fills a buffer with zeros; `zero` is a word on the stack that cpu_fast_set reads. */
#define CLEAR_BUFFER(buffer, size, zero)                             \
    {                                                                \
        zero = 0;                                                    \
        cpu_fast_set(&zero, buffer, CPU_SET_SRC_FIXED | (size) / 4); \
    }

/* The number of a layer's layout (gMapLayoutSets has the main layer first) */
#define LAYER_LAYOUT(map, layer) (gMapLayoutSets[(map)->selector].layers[MAP_MAIN - (layer)])

/* An entry of an archive, by a pointer to its bytes and one to the offsets it begins with */
#define ENTRY_AT(bytes, offsets, index) ((const void *)((bytes) + (offsets)[index]))

/* The archive of palettes for this console: the Game Boy Player has its own, with other colours. */
#define PICK_PALETTES(bytes, offsets, own, forPlayer) \
    {                                                 \
        if (gSys.gbPlayer == 1)                       \
        {                                             \
            bytes = (const u8 *)forPlayer;            \
            offsets = forPlayer;                      \
        }                                             \
        else                                          \
        {                                             \
            bytes = (const u8 *)own;                  \
            offsets = own;                            \
        }                                             \
    }

/* Starts animation `anim` of table 5 of the fader; the result is its slot there. */
#define START_PALETTE_ANIM(map, anim)                                                             \
    palette_anim_start((map)->fader, NO_PALETTE_SLOT, (anim) | 0x5000, OWN_PALETTE, ALL_PALETTES, \
                       ALL_PALETTES)

/* Sets up BG1-BG3 for the map's layers, with the priorities the area asks for: 512x256 text BGs with their
 * tilemaps in the first 0x3000 bytes of VRAM and their tiles behind those. */
static inline void set_map_bg_controls(void)
{
    u8 layerOrder = gAreaLayerCfg.flags & AREA_LAYER_ORDER;
    u16 bg1Priority = 0;
    u16 bg2Priority = 0;
    u16 bg3Priority = 0;

    switch (layerOrder)
    {
    case AREA_ORDER_BG1_BG2_BG3:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;

    case AREA_ORDER_BG1_BG3_BG2:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;

    case AREA_ORDER_BG3_BG1_BG2:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }

    REG_BUF_BG1CNT = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
    REG_BUF_BG2CNT = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
    REG_BUF_BG3CNT = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
}

#define NO_TILE_PART 0xFF

static inline void tile_job_set_state(u32 state)
{
    gTileUnpackJob.state = state;
}

/* The copy of the tile maps to VRAM is due. */
static inline void request_bg_copy(u8 *dirty)
{
    *dirty = true;
}

/* Queues packed tiles for unpacking; gTileUnpackJob.state is UNPACK_DONE when they are ready. */
#define UNPACK_TILES(source, dest)          \
    {                                       \
        gTileUnpackJob.src = source;        \
        gTileUnpackJob.dst = dest;          \
        gTileUnpackJob.onDone = NULL;       \
        submit_unpack_job(&gTileUnpackJob); \
    }

/* Unpacks a layout into the tilemap of a map's layer and sets the layer's size. A layout is the number of
 * 15x10 screens across and down and then the metatile numbers, four at a time: a byte with their high bits
 * and the four low bytes. */
#define LOAD_MAP_LAYOUT(map, layer, layout, row)                     \
    {                                                                \
        s32 width = layout[0] * 15;                                  \
        u8 cols;                                                     \
        u8 rows;                                                     \
        u16 src;                                                     \
        u16 dst;                                                     \
        u16 col;                                                     \
        u16 i;                                                       \
                                                                     \
        if ((width & 3) == 0)                                        \
            map->stride[layer] = cols = (width >> 2) << 2;           \
        else                                                         \
            map->stride[layer] = cols = ((width >> 2) + 1) << 2;     \
                                                                     \
        map->rows[layer] = rows = layout[1] * 10;                    \
        map->gridCols = map->mapCols[layer] = layout[0] * 15;        \
        map->gridRows = map->mapRows[layer] = layout[1] * 10;        \
        map->pixelW[layer] = layout[0] * 15 * 16;                    \
        map->pixelH[layer] = layout[1] * 10 * 16;                    \
                                                                     \
        src = 2;                                                     \
        dst = 0;                                                     \
        for (row = 0; row < rows; row++)                             \
        {                                                            \
            for (col = 0; col < cols; col += 4)                      \
            {                                                        \
                u8 high = layout[src++];                             \
                                                                     \
                for (i = 0; i < 4; i++)                              \
                {                                                    \
                    u16 tile = ((high & 0xC0) << 2) | layout[src++]; \
                                                                     \
                    map->tilemap[(layer << 11) + dst] = tile;        \
                    high <<= 2;                                      \
                    dst++;                                           \
                }                                                    \
            }                                                        \
        }                                                            \
    }

/* The layers of a map without a layout get the sizes of the main one. */
#define SIZE_EMPTY_MAP_LAYERS(map, layer)                 \
    for (layer = 0; layer < MAP_MAIN; layer++)            \
    {                                                     \
        if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)        \
        {                                                 \
            map->stride[layer] = map->stride[MAP_MAIN];   \
            map->rows[layer] = map->rows[MAP_MAIN];       \
            map->pixelW[layer] = map->pixelW[MAP_MAIN];   \
            map->pixelH[layer] = map->pixelH[MAP_MAIN];   \
            map->mapCols[layer] = map->mapCols[MAP_MAIN]; \
            map->mapRows[layer] = map->mapRows[MAP_MAIN]; \
        }                                                 \
    }

/* A layer of the BG buffer: two screens of 32x32 tiles, or 16x16 metatiles, side by side */
#define ROW_TILES    32
#define SCREEN_TILES (32 * ROW_TILES)
#define LAYER_TILES  (2 * SCREEN_TILES)

/* A layer of the tilemap */
#define LAYER_METATILES 0x800

/* Where a metatile lies in the BG buffer: its upper and its lower two tiles */
#define FIND_METATILE(top, bottom, layer, col, row)                                    \
    if ((col & 0x10) == 0)                                                             \
    {                                                                                  \
        s16 x = col & 0xF;                                                             \
        s16 y = row & 0xF;                                                             \
                                                                                       \
        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2;                         \
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2;                \
    }                                                                                  \
    else                                                                               \
    {                                                                                  \
        s16 x = col & 0xF;                                                             \
        s16 y = row & 0xF;                                                             \
                                                                                       \
        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2 + SCREEN_TILES;          \
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2 + SCREEN_TILES; \
    }

#define PUT_METATILE(bgBuf, top, bottom, tiles) \
    {                                           \
        (bgBuf)[top] = (tiles)[0];              \
        (bgBuf)[top + 1] = (tiles)[1];          \
        (bgBuf)[bottom] = (tiles)[2];           \
        (bgBuf)[bottom + 1] = (tiles)[3];       \
    }

/* One frame of an animation slot: shows the next frame (upload copies its tiles to VRAM) when the time of the
 * current one is over. */
#define UPDATE_MAP_ANIM(slot, map, upload)                                             \
    switch (slot.state & 0xF0)                                                         \
    {                                                                                  \
    case 0:                                                                            \
        break;                                                                         \
                                                                                       \
    case MAP_ANIM_WAITING:                                                             \
        if (--slot.timer == 0)                                                         \
            slot.state = (slot.state & 0xF) + MAP_ANIM_NEXT_FRAME;                     \
        break;                                                                         \
                                                                                       \
    case MAP_ANIM_NEXT_FRAME:                                                          \
        slot.state &= 0xF;                                                             \
        slot.state += MAP_ANIM_WAITING;                                                \
        switch (slot.state & 0xF)                                                      \
        {                                                                              \
        case MAP_ANIM_MODE_LOOP:                                                       \
            if (++slot.frame >= slot.frameCount)                                       \
                slot.frame = 0;                                                        \
            slot.timer = slot.durations[slot.frame];                                   \
            upload(map, slot.vramTile, slot.tileCount, slot.tilesets[slot.frame]);     \
            break;                                                                     \
                                                                                       \
        case MAP_ANIM_MODE_PINGPONG:                                                   \
            if (slot.turns & 1)                                                        \
            {                                                                          \
                if (--slot.frame < 0)                                                  \
                {                                                                      \
                    slot.turns++;                                                      \
                    slot.frame = 1;                                                    \
                }                                                                      \
            }                                                                          \
            else                                                                       \
            {                                                                          \
                if (++slot.frame >= slot.frameCount)                                   \
                {                                                                      \
                    slot.turns++;                                                      \
                    slot.frame = slot.frameCount - 2;                                  \
                }                                                                      \
            }                                                                          \
                                                                                       \
            slot.timer = slot.durations[slot.frame];                                   \
            upload(map, slot.vramTile, slot.tileCount, slot.tilesets[slot.frame]);     \
            break;                                                                     \
                                                                                       \
        case MAP_ANIM_MODE_ONCE:                                                       \
            if (++slot.frame >= slot.frameCount)                                       \
            {                                                                          \
                slot.state = 0;                                                        \
            }                                                                          \
            else                                                                       \
            {                                                                          \
                slot.timer = slot.durations[slot.frame];                               \
                upload(map, slot.vramTile, slot.tileCount, slot.tilesets[slot.frame]); \
            }                                                                          \
            break;                                                                     \
        }                                                                              \
        break;                                                                         \
    }

/* Frees an animation slot; i counts its frames. */
#define CLEAR_MAP_ANIM(slot, i)    \
    {                              \
        slot.state = 0;            \
        slot.vramTile = 0;         \
        slot.tileCount = 0;        \
        slot.timer = 0;            \
        slot.frameCount = 0;       \
        slot.frame = 0;            \
        slot.turns = 0;            \
                                   \
        for (i = 0; i < 16; i++)   \
        {                          \
            slot.tilesets[i] = 0;  \
            slot.durations[i] = 0; \
        }                          \
    }

#define MAP_ANIM_BEFORE_FIRST 0xFF /* START_MAP_ANIM: the first step shows frame 0 */

/* Fills a slot from an entry of the map's list; i counts the frames, the first step goes to firstFrame +
 * 1. */
#define START_MAP_ANIM(slot, entry, i, firstFrame)                         \
    {                                                                      \
        const struct MapAnimFrame *frames;                                 \
                                                                           \
        slot.state = entry.mode + MAP_ANIM_NEXT_FRAME;                     \
        slot.vramTile = entry.vramTile;                                    \
        slot.tileCount = entry.tileCount;                                  \
                                                                           \
        frames = entry.frames;                                             \
        i = 0;                                                             \
        do                                                                 \
        {                                                                  \
            slot.tilesets[i] = frames[i].tileset;                          \
            slot.durations[i] = frames[i].duration & ~MAP_ANIM_FRAME_LAST; \
        } while (!(frames[i++].duration & MAP_ANIM_FRAME_LAST));           \
                                                                           \
        slot.frameCount = i;                                               \
        slot.frame = firstFrame;                                           \
        slot.turns = 0;                                                    \
    }

#endif /* GUARD_FIELD_MAP_DATA_H */
