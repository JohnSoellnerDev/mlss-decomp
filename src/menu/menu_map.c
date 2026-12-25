/* The map of the map menu (struct MenuMap). */

#include "global.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "menu/menu_map.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/menu_map.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

extern const u8 gMenuMapClass[];
extern const u8 gHeapTagMenuMapBg[];
extern const u8 gHeapTagMenuMapTilemap[];
extern const u8 gHeapTagMenuMapMetatiles[];
extern const u8 gHeapTagMenuMapTiles[];

/* Constructor of the map of the map menu. */
struct MenuMap *menu_map_init(struct MenuMap *map, u8 prio, const u8 *tag, u16 selector, u16 x, u16 y,
                              void *menu)
{
    u32 zero;

    task_insert(&map->task, prio, tag);
    map->task.vtable = gMenuMapClass;
    map->menu = menu;

    map->bgBuf = NEW(heap_new_array(MAP_BG_SIZE, 1, gHeapTagMenuMapBg, 0));
    map->tilemap = NEW(heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagMenuMapTilemap, 0));
    map->metatiles = NEW(heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagMenuMapMetatiles, 0));
    map->tileBuf = NEW(heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagMenuMapTiles, 0));
    CLEAR_BUFFER(map->bgBuf, MAP_BG_SIZE, zero);
    CLEAR_BUFFER(map->tilemap, MAP_TILEMAP_SIZE, zero);
    CLEAR_BUFFER(map->metatiles, MAP_METATILES_SIZE, zero);
    CLEAR_BUFFER(map->tileBuf, MAP_TILE_PART_SIZE, zero);

    map->phase = MAP_PHASE_START;
    map->selector = selector;
    map->startX = x;
    map->startY = y;
    menu_map_load_area(map, map->selector);
    menu_map_clear_tile_anims(map);
    set_map_bg_controls();

    return map;
}

/* One frame of the map: loads it step by step (phase), then runs its tile animations. */
void menu_map_step(struct MenuMap *map)
{
    const u8 *tiles = (const u8 *)gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;

    switch (map->phase)
    {
    case MAP_PHASE_START:
        request_bg_copy(&map->bgDirty);
        menu_map_load_palettes(map);
        tile_job_set_state(UNPACK_DONE);

        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4]), map->tileBuf);
        }

        map->phase++;
        break;

    case MAP_PHASE_TILES_1:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 0] != NO_TILE_PART)
            CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(0), MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 1]), map->tileBuf);
        }

        map->phase++;
        break;
    }

    case MAP_PHASE_TILES_2:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 1] != NO_TILE_PART)
            CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(1), MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 2]), map->tileBuf);
            map->phase++;
        }
        else
        {
            map->phase = MAP_PHASE_LAYERS;
        }
        break;
    }

    case MAP_PHASE_TILES_3:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 2] != NO_TILE_PART)
            CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(2), MAP_TILE_PART_SIZE);
        map->phase++;
        break;
    }

    case MAP_PHASE_LAYERS:
        menu_map_draw(map);
        menu_map_load_tile_anims(map);
        map->phase++;
        break;

    default:
        menu_map_step_tile_anims(map);
        break;
    }
}

/* Loads the palettes of the area. Those that are all black are left out, so that what the menu has there
 * stays. */
void menu_map_load_palettes(struct MenuMap *map)
{
    const u8 *set;
    const u32 *offsets;
    const u8 *palettes;
    u16 pal;
    u16 color;

    PICK_PALETTES(set, offsets, gMapPalettes, gMapPalettesGbp);
    palettes = set + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]];

    for (pal = 0; pal < 15; pal++)
    {
        u8 used = 0;

        for (color = 1; color < 16; color++)
        {
            if (palettes[pal * 32 + color * 2] || palettes[pal * 32 + color * 2 + 1])
                used++;
        }

        if (used != 0)
        {
            CpuFastCopy(palettes + pal * 32, BG_PALETTE(pal), PALETTE_SIZE);
        }
    }

    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the layouts of the map's layers. */
void menu_map_load_layouts(struct MenuMap *map)
{
    const u8 *layouts = (const u8 *)gMapLayouts;
    u16 row;
    u16 layer;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        const u16 *number = (const u16 *)((2 - layer) * 2 + map->selector * 8 + (u32)gMapLayoutSets);

        if (*number != NO_LAYOUT)
        {
            const u8 *layout = ENTRY_AT(layouts, gMapLayouts, *number);

            LOAD_MAP_LAYOUT(map, layer, layout, row);
        }
    }
}

/* Draws the layers, 32 x 16 metatiles each. */
void menu_map_draw_layers(struct MenuMap *map)
{
    u16 layer;
    s16 y;
    s16 x;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(map, layer) != NO_LAYOUT)
        {
            for (y = 0; y < 16; y++)
            {
                for (x = 0; x < 32; x++)
                {
                    u32 i = ((y * 48) + (layer << 11)) + x;

                    menu_map_draw_metatile(map, layer, x, y, map->tilemap[i]);
                }
            }
        }
        else
        {
            map->emptyLayer = layer;
        }
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void menu_map_draw_metatile(struct MenuMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    FIND_METATILE(top, bottom, layer, col, row);
    PUT_METATILE(map->bgBuf, top, bottom, metatiles[tile]);
}

/* One frame of the tile animations. */
void menu_map_step_tile_anims(struct MenuMap *map)
{
    u8 i;

    for (i = 0; i < 32; i++)
        UPDATE_MAP_ANIM(map->anim[i], map, menu_map_upload_tiles);
}

/* Stops all tile animations. */
void menu_map_clear_tile_anims(struct MenuMap *map)
{
    u8 i;
    u8 j;

    for (i = 0; i < 32; i++)
    {
        CLEAR_MAP_ANIM(map->anim[i], j);
    }
}

/* Starts the tile animations of the map, in the second 16 slots if BG2 has no layout. */
void menu_map_load_tile_anims(struct MenuMap *map)
{
    s32 first = (map->emptyLayer & 1) ? 16 : 0;
    u32 last;
    s32 slot;
    s32 i;
    s32 j;
    const struct MapAnimEntry *list;

    for (i = 0, slot = first; i < 16; i++, slot++)
    {
        CLEAR_MAP_ANIM(map->anim[slot], j);
    }

    list = gMapTileAnims[gAreaLayerCfg.tileAnims];
    if (list != NULL)
    {
        i = 0;
        do
        {
            u8 flags = list[i].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                map->anim[first].state = 0;
            }
            else
            {
                START_MAP_ANIM(map->anim[first], list[i], j, MAP_ANIM_BEFORE_FIRST);
            }

            first++;
        } while (!((last = list[i++].flags) & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation entryId, with the same mistake as field_map_start_tile_anim. */
void menu_map_start_tile_anim(struct MenuMap *map, u16 entryId)
{
    u8 slot = 0;
    u8 count;

    while (map->anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 mapAnims = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[mapAnims];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                START_MAP_ANIM(map->anim[slot], list[entryId], count, 0);
            }
        }
    }
}

/* Copies the tiles of an animation's frame to VRAM. */
void menu_map_upload_tiles(struct MenuMap *map, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue(archive_entry(gMapAnimTiles, tileset), MAP_TILE_VRAM(tileSlot),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Makes an area the current one. */
void menu_map_load_area(struct MenuMap *map, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* Loads the metatiles of the map. */
void menu_map_load_metatiles(struct MenuMap *map, u32 unused)
{
    const u8 *sets = (const u8 *)gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gAreaLayerCfg.metatileSet;
    const u16 *src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].low);
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        map->metatiles[0][i] = src[i];

    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
        map->metatiles[0][METATILE_SET_SIZE + i] = src[i];
}

/* Loads the layers of the map and draws them. */
void menu_map_draw(struct MenuMap *map)
{
    menu_map_load_layouts(map);
    menu_map_load_metatiles(map, 0);
    menu_map_draw_layers(map);
    dma_copy_or_queue(map->bgBuf, BG_MAP(0), MAP_BG_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Changes to another map: it is loaded from the start again. */
void menu_map_change(struct MenuMap *map, u16 selector)
{
    map->phase = MAP_PHASE_START;
    map->selector = selector;
    menu_map_load_area(map, map->selector);
}

/* Destructor of the map. */
void menu_map_destroy(struct MenuMap *map, u32 flags)
{
    map->task.vtable = gMenuMapClass;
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
