/* The background of a battle (struct BattleBg). */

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

#define BATTLE_BG_MAP_SIZE       0x2000
#define BATTLE_BG_TILEMAP_SIZE   (2 * 32 * 16 * sizeof(u16)) /* two layers of 32 x 16 metatiles */
#define BATTLE_BG_METATILES_SIZE (256 * 4 * sizeof(u16))     /* of four tiles */
#define BATTLE_BG_TILE_PART_SIZE 0x2000
#define BATTLE_BG_VRAM           BG_MAP(26)

/* BattleBg.backMode. A layer that drifts takes its direction from the low 3 bits (gDriftX, gDriftY). */
#define BATTLE_BG_ONLY_X        1    /* y moves as fast as the camera */
#define BATTLE_BG_ONLY_Y        2    /* x does */
#define BATTLE_BG_SPEED         0x30 /* how fast BG0 is compared to the camera */
#define BATTLE_BG_SPEED_FULL    0
#define BATTLE_BG_SPEED_QUARTER 0x10
#define BATTLE_BG_SPEED_HALF    0x20
#define BATTLE_BG_SPEED_DOUBLE  0x30
#define BATTLE_BG_DRIFTS        0x80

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
extern const u32 gBattleBgPalettesGbp[];
extern const u32 gBattleBgPalettes[];
extern const u8 gBattleBgPaletteNumbers[];

extern const u8 gHeapTagBattleBgMap[];
extern const u8 gHeapTagBattleBgTilemap[];
extern const u8 gHeapTagBattleBgMetatiles[];
extern const u8 gHeapTagBattleBgTiles[];

extern const u16 gBattleBgPriorities[];
extern const u32 gBattleBgTilesets[];
extern const struct TilesetParts gBattleBgTilesetParts[];
extern const u32 gBattleBgMetatileSets[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];

/* The lists of the rectangle animations, NULL: none */
extern const struct MapTileAnimDef *const gBattleBgRectAnims[];
extern const u32 gBattleBgLayouts[];

/* Constructor of a battle's background. BG1 is the ground, which follows the camera at (x, y), and BG0
 * the layer behind it, which can be slower or faster. */
struct BattleMap *battle_bg_init(struct BattleMap *map, u8 prio, const u8 *tag, u16 selector, s16 x, s16 y,
                                 struct PaletteFader *fader)
{
    u32 zero;
    u8 backPriority;
    u8 groundPriority;

    task_insert(&map->task, prio, tag);
    map->task.vtable = gBattleMapClass;
    map->fader = fader;

    map->bgBuf = NEW(heap_new_array(BATTLE_BG_MAP_SIZE, 1, gHeapTagBattleBgMap, 0));
    map->tilemap = NEW(heap_new_array(BATTLE_BG_TILEMAP_SIZE, 1, gHeapTagBattleBgTilemap, 0));
    map->metatiles = NEW(heap_new_array(BATTLE_BG_METATILES_SIZE, 1, gHeapTagBattleBgMetatiles, 0));
    map->tileBuf = NEW(heap_new_array(BATTLE_BG_TILE_PART_SIZE, 1, gHeapTagBattleBgTiles, 0));
    CLEAR_BUFFER(map->bgBuf, BATTLE_BG_MAP_SIZE, zero);
    CLEAR_BUFFER(map->tilemap, BATTLE_BG_TILEMAP_SIZE, zero);
    CLEAR_BUFFER(map->metatiles, BATTLE_BG_METATILES_SIZE, zero);
    CLEAR_BUFFER(map->tileBuf, BATTLE_BG_TILE_PART_SIZE, zero);

    map->phase = MAP_PHASE_TILES_1;
    map->selector = selector;
    map->groundX = x;
    map->groundY = y;
    map->moveY = 0;
    map->moveX = 0;
    map->baseX = (gBattleBgs[map->selector].backStart >> 4) << 5;
    map->baseY = (gBattleBgs[map->selector].backStart & 0xF) << 4;

    switch (gBattleBgs[map->selector].backMode & BATTLE_BG_SPEED)
    {
    case BATTLE_BG_SPEED_FULL:
        map->scaleX = 4;
        map->scaleY = 4;
        map->driftRate = 4;
        break;

    case BATTLE_BG_SPEED_QUARTER:
        map->scaleX = 1;
        map->scaleY = 1;
        map->driftRate = 1;
        break;

    case BATTLE_BG_SPEED_HALF:
        map->scaleX = 2;
        map->scaleY = 2;
        map->driftRate = 2;
        break;

    case BATTLE_BG_SPEED_DOUBLE:
        map->scaleX = 8;
        map->scaleY = 8;
        map->driftRate = 8;
        break;
    }

    if ((gBattleBgs[map->selector].backMode & 3) == BATTLE_BG_ONLY_X)
        map->scaleY = 4;
    else if ((gBattleBgs[map->selector].backMode & 3) == BATTLE_BG_ONLY_Y)
        map->scaleX = 4;

    map->driftPhase = 0;
    map->backX = ((map->groundX * map->scaleX) >> 2) + map->baseX;
    map->backY = ((map->groundY * map->scaleY) >> 2) + map->baseY;
    backPriority = gBattleBgs[map->selector].priorities >> 4;
    groundPriority = gBattleBgs[map->selector].priorities & 0xF;
    REG_BUF_BG0CNT = gBattleBgPriorities[backPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
    REG_BUF_BG1CNT = gBattleBgPriorities[groundPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));

    return map;
}

/* One frame of the background: loads it step by step (phase), then moves the camera by what
 * battle_bg_move has asked for and runs the animations. */
void battle_bg_step(struct BattleMap *map)
{
    const u32 *offsets = gBattleBgTilesets;
    u8 tileset = gBattleBgs[map->selector].tileset;
    u32 part;

    switch (map->phase)
    {
    case MAP_PHASE_TILES_1:
        gTileUnpackJob.state = UNPACK_DONE;
        part = gBattleBgTilesetParts[tileset].part0;
        part = offsets[part];
        UNPACK_TILES((const u8 *)gBattleBgTilesets + part, map->tileBuf);

        map->phase++;
        break;

    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(map->tileBuf, BG_TILES(0, 0), BATTLE_BG_TILE_PART_SIZE);
        map->phase++;
        gTileUnpackJob.state = UNPACK_DONE;
        part = gBattleBgTilesetParts[tileset].part1;
        part = offsets[part];
        UNPACK_TILES((const u8 *)gBattleBgTilesets + part, map->tileBuf);
        break;

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(map->tileBuf, (void *)(VRAM + BATTLE_BG_TILE_PART_SIZE), BATTLE_BG_TILE_PART_SIZE);
        map->phase++;
        break;

    case MAP_PHASE_LAYERS:
        battle_bg_draw(map);
        battle_bg_start_palette_anims(map);
        battle_bg_load_tile_anims(map);
        map->phase++;
        break;

    default:
        if (map->moveX != 0 || map->moveY != 0)
        {
            map->groundX += map->moveX;
            map->groundY += map->moveY;
        }

        if (gBattleBgs[map->selector].backMode & BATTLE_BG_DRIFTS)
        {
            map->driftPhase += map->driftRate;
            map->backX +=
                gDriftX[gBattleBgs[map->selector].backMode & 7] * (map->driftPhase >> 2) + map->moveX;
            map->backY +=
                gDriftY[gBattleBgs[map->selector].backMode & 7] * (map->driftPhase >> 2) + map->moveY;
            map->driftPhase &= 3;
        }
        else
        {
            map->backX = ((map->groundX * map->scaleX) >> 2) + map->baseX;
            map->backY = ((map->groundY * map->scaleY) >> 2) + map->baseY;
        }

        map->moveY = 0;
        map->moveX = 0;
        battle_bg_step_tile_anims(map);
        battle_bg_write_scroll(map);
        break;
    }
}

/* Loads the layers and palettes of the background and draws them. */
void battle_bg_draw(struct BattleMap *map)
{
    const u8 *palettes;
    const u32 *offsets;

    REG_BUF_BG0HOFS = 0x1FF & map->backX;
    REG_BUF_BG1HOFS = 0x1FF & map->groundX;
    REG_BUF_BG0VOFS = 0xFF & map->backY;
    REG_BUF_BG1VOFS = 0xFF & map->groundY;

    battle_bg_load_layouts(map);
    battle_bg_load_metatiles(map);
    battle_bg_draw_layers(map);
    dma_copy_or_queue(map->bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);

    PICK_PALETTES(palettes, offsets, gBattleBgPalettes, gBattleBgPalettesGbp);
    CpuFastCopy(palettes + offsets[gBattleBgPaletteNumbers[gBattleBgs[map->selector].palette]], BG_PALETTE(0),
                8 * 32);
    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the layouts of the two layers, 32 x 16 metatiles each. A layer without one is empty. */
void battle_bg_load_layouts(struct BattleMap *map)
{
    const u8 *layouts = (const u8 *)gBattleBgLayouts;
    u8 set = gBattleBgs[map->selector].layouts;
    u16 layer;
    u16 row;
    u16 col;

    for (layer = 0; layer <= 1; layer++)
    {
        u16 layout = gBattleBgLayoutSets[set][layer];

        if (layout != NO_LAYOUT)
        {
            const u8 *grid = ENTRY_AT(layouts, gBattleBgLayouts, layout);

            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                    map->tilemap[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
            }
        }
        else
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                    map->tilemap[(row << 5) + ((layer << 9) + col)] = 0;
            }
        }
    }
}

/* Draws the layers. */
void battle_bg_draw_layers(struct BattleMap *map)
{
    u8 layoutSet = gBattleBgs[map->selector].layouts;
    u16 layer;
    u16 row;
    u16 col;

    for (layer = 0; layer < 2; layer++)
    {
        if (gBattleBgLayoutSets[layoutSet][layer] != NO_LAYOUT)
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    battle_bg_draw_metatile(map, layer, col, row,
                                            map->tilemap[(row << 5) + (layer << 9) + col]);
                }
            }
        }
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void battle_bg_draw_metatile(struct BattleMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4];
    u16 top;
    u16 bottom;

    tile = TILEMAP_TILE(tile);
    metatiles = map->metatiles;

    FIND_METATILE(top, bottom, layer, col, row);
    PUT_METATILE(map->bgBuf, top, bottom, metatiles[tile]);
}

/* Loads the metatiles of the background. */
void battle_bg_load_metatiles(struct BattleMap *map)
{
    const u8 *sets = (const u8 *)gBattleBgMetatileSets;
    u8 pair = gBattleBgs[map->selector].metatiles;
    const u16 *src = ENTRY_AT(sets, gBattleBgMetatileSets, gBattleBgMetatilePairs[pair][0]);
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE / 2; i++)
        map->metatiles[0][i] = src[i];
}

/* Lets the camera move by (x, y) pixels in the next step. */
void battle_bg_move(struct BattleMap *map, s32 x, s32 y)
{
    map->moveX = x;
    map->moveY = y;
}

/* Writes the scroll position of the layers for the next VBlank. */
void battle_bg_write_scroll(struct BattleMap *map)
{
    REG_BUF_BG0HOFS = map->backX & 0x1FF;
    REG_BUF_BG1HOFS = map->groundX & 0x1FF;
    REG_BUF_BG0VOFS = map->backY & 0xFF;
    REG_BUF_BG1VOFS = map->groundY & 0xFF;
}

/* Destructor of a battle's background. */
void battle_bg_destroy(struct BattleMap *map, u32 flags)
{
    map->task.vtable = gBattleMapClass;
    dma_cancel_request(VRAM);
    if (map->tileBuf != NULL)
        heap_delete_array(map->tileBuf);
    if (map->metatiles != NULL)
        heap_delete_array(map->metatiles);
    if (map->tilemap != NULL)
        heap_delete_array(map->tilemap);
    if (map->bgBuf != NULL)
        heap_delete_array(map->bgBuf);

    task_remove(&map->task, flags);
}

/* Starts the animations of the background that change rectangles of metatiles. Never used, like
 * battle_bg_step_rect_anims. */
void battle_bg_load_rect_anims(struct BattleMap *map)
{
    u8 listIndex = gBattleBgs[map->selector].anims;
    const struct MapTileAnimDef *list = gBattleBgRectAnims[listIndex];
    const struct MapTileAnimFrameDef *frames;
    u16 i;
    u16 frame;

    for (i = 0; i < 4; i++)
    {
        map->tileAnims[i].active = 0;
        map->tileAnims[i].type = 0;
        map->tileAnims[i].frame = 0;
        map->tileAnims[i].timer = 0;
    }

    if (list != NULL)
    {
        i = 0;
        do
        {
            map->tileAnims[i].active = 0x80;
            map->tileAnims[i].type = list[i].flags & 0x7F;

            map->tileAnims[i].frame = 0;
            frames = list[i].frames;
            frame = 0;
            do
            {
                map->tileAnims[i].durations[frame] = frames[frame].duration & 0x7F;
                map->tileAnims[i].rects0[frame] = frames[frame].rect0;
                map->tileAnims[i].rects1[frame] = frames[frame].rect1;
            } while (!(frames[frame++].duration & 0x80));

            map->tileAnims[i].frameCount = frame;
            map->tileAnims[i].timer = map->tileAnims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

/* One frame of these animations. */
void battle_bg_step_rect_anims(struct BattleMap *map)
{
    u8 changed = 0;
    u8 slot;
    u8 frame;

    for (slot = 0; slot < 4; slot++)
    {
        if (map->tileAnims[slot].active != 0 && --map->tileAnims[slot].timer == 0)
        {
            map->tileAnims[slot].frame++;
            if (map->tileAnims[slot].frame >= map->tileAnims[slot].frameCount)
                map->tileAnims[slot].frame = 0;
            frame = map->tileAnims[slot].frame;
            map->tileAnims[slot].timer = map->tileAnims[slot].durations[frame];

            if (map->tileAnims[slot].rects0[frame] != NULL)
                battle_bg_put_rect(map, 0, map->tileAnims[slot].rects0[frame]);
            if (map->tileAnims[slot].rects1[frame] != NULL)
                battle_bg_put_rect(map, 1, map->tileAnims[slot].rects1[frame]);
            changed++;
        }
    }

    if (changed)
        dma_copy_or_queue(map->bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Puts a rectangle of metatiles on a layer: its place (x and y in a byte each), its size, then the
 * numbers. A 0 leaves what is there. */
void battle_bg_put_rect(struct BattleMap *const map, u16 layer, u16 *rect)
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
                map->tilemap[rowStart + col] = rect[pos];
                battle_bg_draw_metatile(map, layer, x + col, y + row, map->tilemap[rowStart + col]);
            }

            pos++;
        }
    }
}

/* One frame of the tile animations, unless they are stopped. */
void battle_bg_step_tile_anims(struct BattleMap *map)
{
    u8 i;

    if (map->animLock == 0)
    {
        for (i = 0; i < 16; i++)
            UPDATE_MAP_ANIM(map->anim[i], map, battle_bg_upload_tiles);
    }
}

/* Starts the tile animations of the background. */
void battle_bg_load_tile_anims(struct BattleMap *map)
{
    u8 last;
    u8 slot;
    u8 tile;
    const struct MapAnimEntry *anims;

    map->animLock = 0;

    for (slot = 0; slot < 16; slot++)
    {
        CLEAR_MAP_ANIM(map->anim[slot], tile);
    }

    anims = gMapTileAnims[gBattleBgs[map->selector].anims];
    if (anims != NULL)
    {
        slot = 0;
        do
        {
            u8 flags = anims[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                map->anim[slot].state = 0;
            }
            else
            {
                START_MAP_ANIM(map->anim[slot], anims[slot], tile, 0);
            }

            last = anims[slot++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts the palette animations of the background. */
void battle_bg_start_palette_anims(struct BattleMap *map)
{
    u8 i;

    for (i = 0; i < 4; i++)
        map->paletteAnims[i] = NO_PALETTE_SLOT;

    if (map->fader != NULL)
    {
        u8 listIndex = gBattleBgs[map->selector].paletteAnims;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                    map->paletteAnims[i] = START_PALETTE_ANIM(map, list[i].anim);
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Copies the tiles of an animation's frame to VRAM. */
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue(archive_entry(gMapAnimTiles, tileset), (void *)(VRAM + tileSlot * TILE_SIZE_4BPP),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}
