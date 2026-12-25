/* Loading the map of a room: layers, collision grid and palettes, and what others ask it. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "gfx/ring_wipe.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/sys.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

struct MapTile;

extern struct RoomExit *const gRoomExits[];
extern const u8 gRingWipeTaskClass[];
extern struct MapTile gMapTileOutside[];
extern const u32 gCollisionGrids[];
extern const struct MapTile *const gMapGridTiles[];

/* The layout number of an area. Unlike elsewhere bit 15 of the index is not cut off. */
u8 area_get_layout(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].layout;
}

/* The area number of an entry, with the same trap. */
u8 area_get_area(u32 unused, u16 index)
{
    return gAreaEntryTable[index].area;
}

/* Makes an area the current one. */
void field_map_load_area(struct FieldMap *map, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* The exits of a room. */
struct RoomExit *room_get_exits(u16 index)
{
    return gRoomExits[index];
}

#define AREA_TABLE_END 0xFF

/* How many areas there are. */
u16 area_count_entries(void)
{
    u32 count = 0;
    const struct AreaEntry *entry = gAreaEntryTable;

    while (entry->area != AREA_TABLE_END && entry->layout != AREA_TABLE_END)
    {
        entry++;
        count++;
    }

    return count;
}

/* Writes the scroll position of the layers for the next VBlank. */
void field_map_write_scroll(struct FieldMap *map)
{
    REG_BUF_BG1HOFS = 0x1FF & map->screenX[MAP_BG1];
    REG_BUF_BG2HOFS = 0x1FF & map->screenX[MAP_BG2];
    REG_BUF_BG3HOFS = 0x1FF & map->screenX[MAP_MAIN];
    REG_BUF_BG1VOFS = map->screenY[MAP_BG1] & 0xFF;
    REG_BUF_BG2VOFS = map->screenY[MAP_BG2] & 0xFF;
    REG_BUF_BG3VOFS = map->screenY[MAP_MAIN] & 0xFF;
}

/* Loads the palettes of the area. Palette 15 belongs to the text. */
void field_map_load_palettes(struct FieldMap *map)
{
    const u8 *palettes;
    const u32 *offsets;

    PICK_PALETTES(palettes, offsets, gMapPalettes, gMapPalettesGbp);
    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]], BG_PALETTE(0), 15 * 32);
    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the map's layers and draws them. */
void field_map_load_layers(struct FieldMap *map)
{
    field_map_write_scroll(map);
    field_map_load_layouts(map);
    field_map_load_metatiles(map, 0);
    field_map_place_layers(map);
    field_map_draw_layers(map);
}

/* Loads the collision grid. */
void field_map_load_grid(struct FieldMap *map)
{
    const u32 *grids = gCollisionGrids;
    s32 row;
    s32 col;
    const u8 *src = archive_entry(grids, gMapLayoutSets[map->selector].grid);

    for (row = 0; row < map->gridRows; row++)
    {
        for (col = 0; col < map->gridCols; col++)
            map->grid[row * map->gridCols + col] = src[row * map->gridCols + col];
    }
}

/* Loads the 256 kinds of collision tiles of the area. */
void field_map_load_grid_tiles(struct FieldMap *map)
{
    s32 i;
    u8 tileSet = gAreaLayerCfg.collisionTiles;
    const struct MapTile *src = gMapGridTiles[tileSet];

    for (i = 0; i < 256; i++)
        map->gridTiles[i] = src[i];
}

/* The size of a layer in pixels. */
void field_map_get_layer_size(struct FieldMap *map, u16 layer, u16 *width, u16 *height)
{
    *width = map->pixelW[layer];
    *height = map->pixelH[layer];
}

/* The collision tile with number idx. */
struct MapTile *field_map_get_grid_tile(struct FieldMap *map, u8 index)
{
    return &map->gridTiles[index];
}

/* The collision tile at (x, y) in metatiles; gMapTileOutside beyond the edges of the map. */
struct MapTile *field_map_tile_at(struct FieldMap *map, s16 x, s16 y)
{
    u16 cellIndex;

    if (x < 0 || x >= map->mapCols[MAP_MAIN] || y < 0 || y >= map->mapRows[MAP_MAIN])
        return gMapTileOutside;

    cellIndex = x + y * map->gridCols;
    return field_map_get_grid_tile(map, map->grid[cellIndex]);
}

/* The number of the collision tile at (x, y). */
u8 field_map_tile_number_at(struct FieldMap *map, s16 x, s16 y)
{
    u16 cellIndex = x + y * map->gridCols;

    return map->grid[cellIndex];
}

/* Where the camera is on a layer. */
void field_map_get_layer_scroll(struct FieldMap *map, u16 layer, u16 *x, u16 *y)
{
    *x = map->scrollX[layer];
    *y = map->scrollY[layer];
}

/* Clears the tile maps and the first tiles in VRAM and drops the buffer for the tiles. */
void field_map_clear_vram(struct FieldMap *map)
{
    dma_cancel_request(VRAM);
    if (map->tileBuf != NULL)
        heap_delete_array(map->tileBuf);
    CpuFastFill(0, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
}

/* The task's step: nothing to do. */
void ring_wipe_task_nop(void)
{
}

/* Destructor of struct RingWipeTask. */
void ring_wipe_task_destroy(struct RingWipeTask *task, u32 flags)
{
    task->task.vtable = gRingWipeTaskClass;
    ring_wipe_destroy(&task->wipe, 2);
    task_remove(&task->task, flags);
}

/* Constructor of struct RingWipeTask. */
struct RingWipeTask *ring_wipe_task_init(struct RingWipeTask *task, u8 prio, const u8 *tag)
{
    task_insert(&task->task, prio, tag);
    task->task.vtable = gRingWipeTaskClass;
    ring_wipe_init(&task->wipe);

    return task;
}
