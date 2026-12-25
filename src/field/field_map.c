/* The map of a room (struct FieldMap): its layers and how they scroll and are drawn. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/map_data.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

#define MAP_GRID_SIZE       0x1000
#define MAP_GRID_TILES_SIZE 0x400

extern u8 gFieldMapClass[];
extern const u8 gHeapTagFieldMapTiles[];
extern const u32 gMapChangeMetatileSets[];
extern const u8 gHeapTagFieldMapBg[];
extern const u8 gHeapTagFieldMapTilemap[];
extern const u8 gHeapTagFieldMapMetatiles[];
extern const u8 gHeapTagFieldMapGrid[];
extern const u8 gHeapTagFieldMapGridTiles[];

/* A layer scrolls only as far as the map goes. */
#define CLAMP_LAYER_SCROLL(map, layer)                                         \
    {                                                                          \
        if ((map)->scrollX[layer] < 0)                                         \
            (map)->scrollX[layer] = 0;                                         \
        else if ((map)->scrollX[layer] > (map)->pixelW[layer] - SCREEN_WIDTH)  \
            (map)->scrollX[layer] = (map)->pixelW[layer] - SCREEN_WIDTH;       \
                                                                               \
        if ((map)->scrollY[layer] < 0)                                         \
            (map)->scrollY[layer] = 0;                                         \
        else if ((map)->scrollY[layer] > (map)->pixelH[layer] - SCREEN_HEIGHT) \
            (map)->scrollY[layer] = (map)->pixelH[layer] - SCREEN_HEIGHT;      \
    }

/* Where a layer starts: count pairs of screens (size pixels), a bit field of layerOffset at shift with its
 * sign in the bit above it. */
#define SET_LAYER_BASE(dest, field, shift, size)                       \
    if (gAreaLayerCfg.layerOffset & field##_NEGATIVE)                  \
        dest = -((gAreaLayerCfg.layerOffset & field) >> shift) * size; \
    else                                                               \
        dest = ((gAreaLayerCfg.layerOffset & field) >> shift) * size

/* speed: in quarters of the camera's */
#define SET_LAYER_SPEED(obj, layer, speed) \
    {                                      \
        obj->scaleX[layer] = speed;        \
        obj->scaleY[layer] = speed;        \
        obj->driftRate[layer] = speed;     \
    }

/* ==========================================================================
 * Loading and freeing the map
 * ========================================================================== */

/* Constructor of a room's map: takes the settings of the area (gAreaLayerCfg) and places its layers.
 * field_map_step loads the rest. (x, y) is the camera, fader runs the palette animations. */
struct FieldMap *field_map_init(struct FieldMap *map, u8 prio, const u8 *tag, u16 selector, s16 x, s16 y,
                                struct PaletteFader *fader)
{
    u32 zero;
    s16 i;

    task_insert(&map->task, prio, tag);

    map->task.vtable = gFieldMapClass;
    map->fader = fader;
    map->phase = MAP_PHASE_START;
    map->selector = selector;
    map->startX = x;
    map->startY = y;

    map->bgBuf = NEW(heap_new_array(MAP_BG_SIZE, 1, gHeapTagFieldMapBg, 0));
    map->tilemap = NEW(heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagFieldMapTilemap, 0));
    map->metatiles = NEW(heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagFieldMapMetatiles, 0));
    map->grid = NEW(heap_new_array(MAP_GRID_SIZE, 1, gHeapTagFieldMapGrid, 0));
    map->gridTiles = NEW(heap_new_array(MAP_GRID_TILES_SIZE, 1, gHeapTagFieldMapGridTiles, 0));
    map->tileBuf = NEW(heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagFieldMapTiles, 0));
    CLEAR_BUFFER(map->bgBuf, MAP_BG_SIZE, zero);
    CLEAR_BUFFER(map->tilemap, MAP_TILEMAP_SIZE, zero);
    CLEAR_BUFFER(map->metatiles, MAP_METATILES_SIZE, zero);
    CLEAR_BUFFER(map->grid, MAP_GRID_SIZE, zero);
    CLEAR_BUFFER(map->gridTiles, MAP_GRID_TILES_SIZE, zero);
    CLEAR_BUFFER(map->tileBuf, MAP_TILE_PART_SIZE, zero);

    field_map_load_area(map, map->selector & 0x7FFF);
    map->baseX[MAP_MAIN] = 0;
    map->baseY[MAP_MAIN] = 0;
    map->layerFlags[MAP_MAIN] = 0;

    SET_LAYER_BASE(map->baseX[MAP_BG2], AREA_BG2_X, 4, 480);
    SET_LAYER_BASE(map->baseY[MAP_BG2], AREA_BG2_Y, 0, 320);
    map->layerFlags[MAP_BG2] = 0;

    if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) == AREA_BG2_DRIFTS)
    {
        map->layerFlags[MAP_BG2] = MAP_LAYER_DRIFTS;
        map->layerFlags[MAP_BG2] |= gAreaLayerCfg.layerMode & AREA_BG2_DIR;
    }

    if (gAreaLayerCfg.layerMode & AREA_BG2_WRAPS)
        map->layerFlags[MAP_BG2] |= MAP_LAYER_WRAPS;

    SET_LAYER_BASE(map->baseX[MAP_BG1], AREA_BG1_X, 12, 480);
    SET_LAYER_BASE(map->baseY[MAP_BG1], AREA_BG1_Y, 8, 320);
    map->layerFlags[MAP_BG1] = 0;

    if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) == AREA_BG1_DRIFTS)
    {
        map->layerFlags[MAP_BG1] = MAP_LAYER_DRIFTS;
        map->layerFlags[MAP_BG1] |= (gAreaLayerCfg.layerMode & AREA_BG1_DIR) >> 3;
    }

    if (gAreaLayerCfg.layerMode & AREA_BG1_WRAPS)
        map->layerFlags[MAP_BG1] |= MAP_LAYER_WRAPS;

    map->scaleY[MAP_MAIN] = 4;
    map->scaleX[MAP_MAIN] = 4;

    switch (gAreaLayerCfg.layerMode & AREA_BG1_SPEED)
    {
    case AREA_BG1_SPEED_FULL:
        SET_LAYER_SPEED(map, MAP_BG1, 4);
        break;
    case AREA_BG1_SPEED_QUARTER:
        SET_LAYER_SPEED(map, MAP_BG1, 1);
        break;
    case AREA_BG1_SPEED_HALF:
        SET_LAYER_SPEED(map, MAP_BG1, 2);
        break;
    case AREA_BG1_SPEED_DOUBLE:
        SET_LAYER_SPEED(map, MAP_BG1, 8);
        break;
    }

    if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_X)
        map->scaleY[MAP_BG1] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_Y)
        map->scaleX[MAP_BG1] = 4;

    switch (gAreaLayerCfg.layerMode & AREA_BG2_SPEED)
    {
    case AREA_BG2_SPEED_FULL:
        SET_LAYER_SPEED(map, MAP_BG2, 4);
        break;
    case AREA_BG2_SPEED_QUARTER:
        SET_LAYER_SPEED(map, MAP_BG2, 1);
        break;
    case AREA_BG2_SPEED_HALF:
        SET_LAYER_SPEED(map, MAP_BG2, 2);
        break;
    case AREA_BG2_SPEED_DOUBLE:
        SET_LAYER_SPEED(map, MAP_BG2, 8);
        break;
    }

    if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_X)
        map->scaleY[MAP_BG2] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_Y)
        map->scaleX[MAP_BG2] = 4;

    for (i = MAP_MAIN; i >= MAP_BG1; i--)
    {
        if (i != MAP_MAIN && !(map->layerFlags[i] & MAP_LAYER_DRIFTS))
        {
            map->scrollX[i] = map->baseX[i] + (map->screenX[MAP_MAIN] * map->scaleX[i] >> 2);
            map->scrollY[i] = map->baseY[i] + (map->screenY[MAP_MAIN] * map->scaleY[i] >> 2);
            CLAMP_LAYER_SCROLL(map, i);

            map->screenX[i] = map->scrollX[i];
            map->screenY[i] = map->scrollY[i];
        }
        else
        {
            map->scrollX[i] = map->startX;
            map->scrollY[i] = map->startY;
            map->screenX[i] = map->startX;
            map->screenY[i] = map->startY;
        }

        map->stepX[i] = 0;
        map->stepY[i] = 0;
    }

    set_map_bg_controls();
    map->loaded = 0;
    return map;
}

/* Destructor of a room's map. */
void field_map_destroy(struct FieldMap *map, u32 mode)
{
    map->task.vtable = gFieldMapClass;
    if (map->lineScrollOn != 0)
        field_map_stop_waves(map);

    dma_cancel_request(VRAM);
    if (map->tileBuf != NULL)
        heap_delete_array(map->tileBuf);
    if (map->gridTiles != NULL)
        heap_delete_array(map->gridTiles);
    if (map->grid != NULL)
        heap_delete_array(map->grid);
    if (map->metatiles != NULL)
        heap_delete_array(map->metatiles);
    if (map->tilemap != NULL)
        heap_delete_array(map->tilemap);
    if (map->bgBuf != NULL)
        heap_delete_array(map->bgBuf);

    task_remove(&map->task, mode);
}

/* Loads the map's graphics to VRAM again, after something else was there. The layers are still in memory. */
void field_map_reload_vram(struct FieldMap *map)
{
    map->phase = MAP_PHASE_START;
    map->loaded = 1;
    map->tileBuf = NEW(heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagFieldMapTiles, 0));
    CpuFastFill(0, map->tileBuf, MAP_TILE_PART_SIZE);
    set_map_bg_controls();
}

/* ==========================================================================
 * The camera and scrolling
 * ========================================================================== */

/* Lets the main layer scroll to (x, y) in this frame, as far as the map goes. Returns the edges it has
 * reached (enum MapEdge). */
u8 field_map_aim_camera(struct FieldMap *map, s16 x, s16 y)
{
    s16 cameraX = x;
    s16 cameraY = y;
    u8 edges = 0;
    u32 layer = MAP_MAIN;

    if (cameraX <= 0)
    {
        cameraX = 0;
        edges = MAP_EDGE_LEFT;
    }
    else if (cameraX >= map->pixelW[layer] - SCREEN_WIDTH)
    {
        cameraX = map->pixelW[layer] - SCREEN_WIDTH;
        edges = MAP_EDGE_RIGHT;
    }

    if (cameraY <= 0)
    {
        cameraY = 0;
        edges |= MAP_EDGE_TOP;
    }
    else if (cameraY >= map->pixelH[layer] - SCREEN_HEIGHT)
    {
        cameraY = map->pixelH[layer] - SCREEN_HEIGHT;
        edges |= MAP_EDGE_BOTTOM;
    }

    map->stepX[layer] = cameraX - map->scrollX[layer];
    map->stepY[layer] = cameraY - map->scrollY[layer];
    return edges;
}

/* One frame of the map: loads it step by step (phase), then scrolls it and runs its animations. */
void field_map_step(struct FieldMap *map)
{
    const u8 *tiles = (const u8 *)gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;

    map->changed = 0;

    switch (map->phase)
    {
    case MAP_PHASE_START:
        request_bg_copy(&map->bgDirty);
        field_map_load_palettes(map);
        tile_job_set_state(UNPACK_DONE);

        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4]), map->tileBuf);
        }

        map->phase++;
        break;

    case MAP_PHASE_TILES_1:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(0), MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = UNPACK_DONE;

        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 1]), map->tileBuf);
        }

        map->phase++;
        break;

    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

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

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(2), MAP_TILE_PART_SIZE);
        map->phase++;
        break;

    case MAP_PHASE_LAYERS:
        if (map->loaded == 0)
            field_map_load_layers(map);

        field_map_load_tile_anims(map);
        field_map_load_blend_anim(map);
        field_map_load_grid_tiles(map);
        field_map_load_grid(map);
        field_map_start_palette_anims(map);
        field_map_repeat_changes(map);
        map->lineScrollOn = 0;

        map->phase++;
        break;

    default:
        field_map_scroll_layers(map);
        field_map_drift_layers(map);
        field_map_step_tile_anims(map);
        field_map_step_blend_anim(map);
        field_map_write_scroll(map);
        if (map->lineScrollOn != 0)
            field_map_step_waves(map);
        break;
    }

    if (map->bgDirty != 0)
    {
        dma_copy_or_queue(map->bgBuf, BG_MAP(0), MAP_BG_SIZE, 32, DMA_NEXT_VBLANK);
        map->bgDirty = 0;
    }
}

/* Moves a layer that scripts can move by (dx, dy) pixels. */
void field_map_move_layer(struct FieldMap *map, u8 layer, s16 dx, s16 dy)
{
    s16 *pos;

    switch (layer)
    {
    case MAP_BG1:
        if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) != AREA_BG1_MOVABLE)
            return;

        pos = &map->baseX[MAP_BG1];
        *pos += dx;
        pos = &map->baseY[MAP_BG1];
        *pos += dy;
        break;

    case MAP_BG2:
        if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) != AREA_BG2_MOVABLE)
            return;

        pos = &map->baseX[MAP_BG2];
        *pos += dx;
        pos = &map->baseY[MAP_BG2];
        *pos += dy;
        break;
    }
}

/* Scrolls the layers by what is due in this frame: BG1 and BG2 follow the main layer at their own speed.
 * A layer without a layout goes with the main one. */
void field_map_scroll_layers(struct FieldMap *map)
{
    s16 i;
    s16 pos;

    for (i = MAP_MAIN; i >= MAP_BG1; i--)
    {
        if (LAYER_LAYOUT(map, i) != NO_LAYOUT)
        {
            if (i != MAP_MAIN)
            {
                if (!(map->layerFlags[i] & MAP_LAYER_DRIFTS))
                {
                    pos = map->baseX[i] + ((map->screenX[MAP_MAIN] * map->scaleX[i]) >> 2);
                    map->stepX[i] = pos - map->screenX[i];
                    pos = map->baseY[i] + ((map->screenY[MAP_MAIN] * map->scaleY[i]) >> 2);
                    map->stepY[i] = pos - map->screenY[i];
                }
                else
                {
                    map->stepX[i] = map->stepX[MAP_MAIN];
                    map->stepY[i] = map->stepY[MAP_MAIN];
                }
            }

            if (map->stepX[i] != 0 || map->stepY[i] != 0)
                field_map_scroll_layer(map, i, map->stepX[i], map->stepY[i]);
        }
        else
        {
            map->scrollX[i] = map->scrollX[MAP_MAIN];
            map->scrollY[i] = map->scrollY[MAP_MAIN];
            map->screenX[i] = map->scrollX[i];
            map->screenY[i] = map->scrollY[i];
        }
    }

    map->stepX[MAP_MAIN] = 0;
    map->stepX[MAP_BG2] = 0;
    map->stepX[MAP_BG1] = 0;
    map->stepY[MAP_MAIN] = 0;
    map->stepY[MAP_BG2] = 0;
    map->stepY[MAP_BG1] = 0;
}

/* Moves the layers that drift by themselves. */
void field_map_drift_layers(struct FieldMap *map)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        if (LAYER_LAYOUT(map, layer) != NO_LAYOUT)
        {
            if (map->layerFlags[layer] & MAP_LAYER_DRIFTS)
            {
                map->driftPhase[layer] += map->driftRate[layer];
                map->stepX[layer] = gDriftX[map->layerFlags[layer] & 0xF] * (map->driftPhase[layer] >> 2);
                map->stepY[layer] = gDriftY[map->layerFlags[layer] & 0xF] * (map->driftPhase[layer] >> 2);
                if (map->stepX[layer] != 0 || map->stepY[layer] != 0)
                {
                    field_map_scroll_layer(map, layer, map->stepX[layer], map->stepY[layer]);
                    map->driftPhase[layer] = 0;
                }
            }

            map->stepX[layer] = 0;
            map->stepY[layer] = 0;
        }
        else
        {
            map->scrollX[layer] = map->scrollX[MAP_MAIN];
            map->scrollY[layer] = map->scrollY[MAP_MAIN];
            map->screenX[layer] = map->scrollX[layer];
            map->screenY[layer] = map->scrollY[layer];
        }
    }
}

/* Puts BG1 and BG2 where they belong for the camera. */
void field_map_place_layers(struct FieldMap *map)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        map->scrollX[layer] = map->baseX[layer] + ((map->scrollX[MAP_MAIN] * map->scaleX[layer]) >> 2);
        map->scrollY[layer] = map->baseY[layer] + ((map->scrollY[MAP_MAIN] * map->scaleY[layer]) >> 2);
    }
}

/* ==========================================================================
 * Drawing the layers
 * ========================================================================== */

/* Loads the layouts of the map's layers. */
void field_map_load_layouts(struct FieldMap *map)
{
    const u8 *layouts = (const u8 *)gMapLayouts;
    u16 layer;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(map, layer) != NO_LAYOUT)
        {
            const u8 *layout = ENTRY_AT(layouts, gMapLayouts, LAYER_LAYOUT(map, layer));
            u16 row;

            LOAD_MAP_LAYOUT(map, layer, layout, row);
        }
    }

    SIZE_EMPTY_MAP_LAYERS(map, layer);
}

/* Draws all layers around the camera. When the camera is near the bottom ncols shrinks instead of nrows, a
 * mistake. */
void field_map_draw_layers(struct FieldMap *map)
{
    u16 layer;
    u16 stride;
    u16 ncols;
    u16 nrows;
    s16 col0;
    s16 row0;
    s16 x;
    s16 y;
    s16 col;
    s16 row;

    map->bgDirty = 1;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
            continue;

        if (map->layerFlags[layer] & MAP_LAYER_WRAPS)
        {
            stride = map->stride[layer];
            col0 = (map->scrollX[layer] >> 4) - 1;
            row0 = map->scrollY[layer] >> 4;

            row0--;
            ncols = 18;
            nrows = 13;
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    col = x + col0;
                    row = y + row0;

                    while (col < 0)
                        col += map->mapCols[layer];

                    while (row < 0)
                        row += map->mapRows[layer];

                    col = col % map->mapCols[layer];
                    row = row % map->mapRows[layer];
                    field_map_draw_metatile(map, layer, col0 + x, row0 + y,
                                            map->tilemap[(layer * LAYER_METATILES + (row * stride)) + col]);
                }
            }
        }
        else
        {
            stride = map->stride[layer];
            col0 = (map->scrollX[layer] >> 4) - 1;
            row0 = (map->scrollY[layer] >> 4) - 1;
            ncols = 18;
            nrows = 13;

            if (map->scrollX[layer] >> 4 == 0)
            {
                ncols = 17;
                col0++;
            }

            if ((map->scrollX[layer] >> 4) + 15 > map->mapCols[layer])
                ncols--;

            if (map->scrollY[layer] >> 4 == 0)
            {
                nrows = 12;
                row0++;
            }

            if ((map->scrollY[layer] >> 4) + 10 > map->mapRows[layer])
                ncols--;
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    field_map_draw_metatile(
                        map, layer, x + col0, y + row0,
                        map->tilemap[(y + row0) * stride + layer * LAYER_METATILES + x + col0]);
                }
            }
        }
    }
}

/* Loads the metatiles of the map and those for its changes. mode is not used. */
void field_map_load_metatiles(struct FieldMap *map, u32 mode)
{
    const u8 *sets = (const u8 *)gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gAreaLayerCfg.metatileSet;
    const u16 *src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].low);
    u16 i;
    u8 variant;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        map->metatiles[0][i] = src[i];

    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
        map->metatiles[0][METATILE_SET_SIZE + i] = src[i];

    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        const u8 *changeSets = (const u8 *)gMapChangeMetatileSets;

        src = ENTRY_AT(changeSets, gMapChangeMetatileSets, gMapChanges[variant].set);
        for (i = 0; i < METATILE_SET_SIZE / 2; i++)
            map->metatiles[0][2 * METATILE_SET_SIZE + i] = src[i];
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void field_map_draw_metatile(struct FieldMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    FIND_METATILE(top, bottom, layer, col, row);
    PUT_METATILE(map->bgBuf, top, bottom, metatiles[tile]);
}

/* Scrolls a layer by (dx, dy) pixels and draws the rows and columns that come into view. A layer that
 * does not wrap stops at its edges. */
void field_map_scroll_layer(struct FieldMap *map, u16 layer, s16 dx, s16 dy)
{
    u8 wrap = map->layerFlags[layer] & MAP_LAYER_WRAPS;
    s16 prevCol;
    s16 prevRow;
    s16 prevScreenCol;
    s16 prevScreenRow;
    s16 col;
    s16 screenCol;
    s16 screenRow;
    s16 row;
    s16 i;

    if (!wrap)
    {
        prevCol = map->scrollX[layer] >> 4;
        prevRow = map->scrollY[layer] >> 4;
        map->scrollX[layer] += dx;
        map->scrollY[layer] += dy;
        CLAMP_LAYER_SCROLL(map, layer);
        col = map->scrollX[layer] >> 4;
        row = map->scrollY[layer] >> 4;

        if (col > prevCol)
        {
            for (i = prevCol + 1; i <= col; i++)
            {
                if (i < map->mapCols[layer] - 16)
                    field_map_draw_column(map, layer, i + 16, row - 1);
            }
        }
        else if (col < prevCol)
        {
            for (i = prevCol - 1; i >= col; i--)
            {
                if (i > 0)
                    field_map_draw_column(map, layer, i - 1, row - 1);
            }
        }

        if (row > prevRow)
        {
            for (i = prevRow + 1; i <= row; i++)
            {
                if (i < map->mapRows[layer] - 11)
                    field_map_draw_row(map, layer, col - 1, i + 11);
            }
        }
        else if (row < prevRow)
        {
            for (i = prevRow - 1; i >= row; i--)
            {
                if (i > 0)
                    field_map_draw_row(map, layer, col - 1, i - 1);
            }
        }

        map->screenX[layer] = map->scrollX[layer];
        map->screenY[layer] = map->scrollY[layer];
    }
    else
    {
        prevScreenCol = map->screenX[layer] >> 4;
        prevScreenRow = map->screenY[layer] >> 4;
        map->screenX[layer] += dx;
        map->screenY[layer] += dy;

        screenCol = map->screenX[layer] >> 4;
        screenRow = map->screenY[layer] >> 4;
        prevCol = map->scrollX[layer] >> 4;
        prevRow = map->scrollY[layer] >> 4;

        map->scrollX[layer] += dx;
        map->scrollY[layer] += dy;

        if (map->scrollX[layer] < 0)
            map->scrollX[layer] += map->pixelW[layer];
        else if (map->scrollX[layer] >= map->pixelW[layer])
            map->scrollX[layer] -= map->pixelW[layer];

        if (map->scrollY[layer] < 0)
            map->scrollY[layer] += map->pixelH[layer];
        else if (map->scrollY[layer] >= map->pixelH[layer])
            map->scrollY[layer] -= map->pixelH[layer];

        col = map->scrollX[layer] >> 4;
        row = map->scrollY[layer] >> 4;

        if (dx > 0 && screenCol != prevScreenCol)
        {
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(map, layer, ((prevCol + 16) + i) % map->mapCols[layer], row - 1,
                                              (prevScreenCol + 16) + i, screenRow - 1);
            }
        }
        else if (dx < 0 && screenCol != prevScreenCol)
        {
            dx = -dx;
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(map, layer, ((prevCol - 1) - i) % map->mapCols[layer], row - 1,
                                              (prevScreenCol - 1) - i, screenRow - 1);
            }
        }

        if (dy > 0 && screenRow != prevScreenRow)
        {
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                field_map_draw_wrapped_row(map, layer, col - 1, ((prevRow + 11) + i) % map->mapRows[layer],
                                           screenCol - 1, (prevScreenRow + i) + 11);
            }
        }
        else if (dy < 0 && screenRow != prevScreenRow)
        {
            dy = -dy;
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                field_map_draw_wrapped_row(map, layer, col - 1, ((prevRow - 1) - i) % map->mapRows[layer],
                                           screenCol - 1, (prevScreenRow - i) - 1);
            }
        }
    }
}

/* Draws the 18 metatiles of a row from col on. */
void field_map_draw_row(struct FieldMap *map, u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 blockCol;
    u16 blockRow;
    u16 topLeft;
    u16 bottomLeft;
    u16 topRight;
    u16 bottomRight;
    u16 stride;
    u16 start;
    u16 i;

    map->bgDirty = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    topLeft = layer * LAYER_TILES + blockRow * 2 * ROW_TILES;
    bottomLeft = layer * LAYER_TILES + (blockRow * 2 + 1) * ROW_TILES;
    topRight = layer * LAYER_TILES + blockRow * 2 * ROW_TILES + SCREEN_TILES;
    bottomRight = layer * LAYER_TILES + (blockRow * 2 + 1) * ROW_TILES + SCREEN_TILES;

    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;

    stride = map->stride[layer];
    if (col < 0)
        col = 0;
    start = layer * LAYER_METATILES + row * stride + col;
    for (i = 0; i < 18; i++)
    {
        u16 x = i + col;

        if (x & 0x10)
        {
            x &= 0xF;
            PUT_METATILE(map->bgBuf, topRight + (x << 1), bottomRight + (x << 1),
                         metatiles[map->tilemap[start + i]]);
        }
        else
        {
            x &= 0xF;
            PUT_METATILE(map->bgBuf, topLeft + (x << 1), bottomLeft + (x << 1),
                         metatiles[map->tilemap[start + i]]);
        }
    }
}

/* Draws the 13 metatiles of a column from row on. */
void field_map_draw_column(struct FieldMap *map, u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 blockCol;
    u16 blockRow;
    u16 left;
    u16 right;
    u16 stride;
    u16 start;
    u16 i;

    map->bgDirty = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    left = layer * LAYER_TILES + blockCol * 2;
    right = layer * LAYER_TILES + blockCol * 2 + SCREEN_TILES;

    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;

    stride = map->stride[layer];
    if (row < 0)
        row = 0;
    start = layer * LAYER_METATILES + row * stride + col;
    for (i = 0; i < 13; i++)
    {
        s16 y = (i + row) & 0xF;

        y *= 2 * ROW_TILES;

        if (col & 0x10)
        {
            PUT_METATILE(map->bgBuf, right + y, right + y + ROW_TILES, metatiles[map->tilemap[start]]);
        }
        else
        {
            PUT_METATILE(map->bgBuf, left + y, left + y + ROW_TILES, metatiles[map->tilemap[start]]);
        }

        start += stride;
    }
}

/* The same as field_map_draw_row for a layer that wraps: (col, row) is the place on the map, (dstCol,
 * dstRow) that on the screen. */
void field_map_draw_wrapped_row(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    u16 layerStride;
    u16 i;
    u16 size;
    s16 mapRow;

    map->bgDirty = 1;
    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;

    layerStride = map->stride[layer];

    if (row < 0)
    {
        size = map->mapRows[layer];
        mapRow = size + row;
    }
    else
    {
        if (row >= map->mapRows[layer])
            row -= map->mapRows[layer];
        mapRow = row;
    }

    if (col < 0)
    {
        size = map->mapCols[layer];
        col = size + col;
    }
    else if (col >= map->mapCols[layer])
    {
        col -= map->mapCols[layer];
    }

    for (i = 0; i < 18; i++)
    {
        s16 mapCol = (s16)(i + col) % map->mapCols[layer];

        field_map_draw_metatile(map, layer, i + dstCol, dstRow,
                                map->tilemap[layer * LAYER_METATILES + mapRow * layerStride + mapCol]);
    }
}

/* The same for a column. */
void field_map_draw_wrapped_column(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    u16 layerStride;
    u16 i;
    u16 size;
    s16 mapCol;

    map->bgDirty = 1;
    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;

    layerStride = map->stride[layer];

    if (row < 0)
    {
        size = map->mapRows[layer];
        row = size + row;
    }
    else if (row >= map->mapRows[layer])
    {
        row -= map->mapRows[layer];
    }

    if (col < 0)
    {
        size = map->mapCols[layer];
        col = size + col;
    }
    else if (col >= map->mapCols[layer])
    {
        col -= map->mapCols[layer];
    }

    mapCol = col;
    for (i = 0; i < 13; i++)
    {
        s16 mapRow = (s16)(i + row) % map->mapRows[layer];

        field_map_draw_metatile(map, layer, dstCol, i + dstRow,
                                map->tilemap[layer * LAYER_METATILES + mapRow * layerStride + mapCol]);
    }
}

/* ==========================================================================
 * The area, and jumping to a place
 * ========================================================================== */

enum AreaField
{
    AREA_FIELD_AREA,
    AREA_FIELD_FLAGS,
    AREA_FIELD_TILESET,
    AREA_FIELD_METATILE_SET,
    AREA_FIELD_PALETTE,
    AREA_FIELD_COLLISION_TILES,
    AREA_FIELD_TILE_ANIMS,
    AREA_FIELD_SPRITE_SET,
    AREA_FIELD_BLEND_ANIM,
    AREA_FIELD_CHANGE_SET,
    AREA_FIELD_LINE_SCROLL,
    AREA_FIELD_LAYER_MODE,
    AREA_FIELD_ZONES,
    AREA_FIELD_OBJ_LIST,
    AREA_FIELD_LAYER_OFFSET,
    AREA_FIELD_MUSIC,
    AREA_FIELD_LAYOUT,
};

/* Changes a setting of the current area, for scripts. */
void area_set_field(u32 unused, u8 field, u16 value)
{
    switch (field)
    {
    case AREA_FIELD_AREA:
        gAreaLayerCfg.area = value;
        break;
    case AREA_FIELD_FLAGS:
        gAreaLayerCfg.flags = value;
        break;
    case AREA_FIELD_TILESET:
        gAreaLayerCfg.tileset = value;
        break;
    case AREA_FIELD_METATILE_SET:
        gAreaLayerCfg.metatileSet = value;
        break;
    case AREA_FIELD_PALETTE:
        gAreaLayerCfg.palette = value;
        break;
    case AREA_FIELD_COLLISION_TILES:
        gAreaLayerCfg.collisionTiles = value;
        break;
    case AREA_FIELD_TILE_ANIMS:
        gAreaLayerCfg.tileAnims = value;
        break;
    case AREA_FIELD_SPRITE_SET:
        gAreaLayerCfg.paletteAnims = value;
        break;
    case AREA_FIELD_BLEND_ANIM:
        gAreaLayerCfg.blendAnim = value;
        break;
    case AREA_FIELD_CHANGE_SET:
        gAreaLayerCfg.changeSet = value;
        break;
    case AREA_FIELD_LINE_SCROLL:
        gAreaLayerCfg.lineScroll = value;
        break;
    case AREA_FIELD_LAYER_MODE:
        gAreaLayerCfg.layerMode = value;
        break;
    case AREA_FIELD_ZONES:
        gAreaLayerCfg.zones = value;
        break;
    case AREA_FIELD_OBJ_LIST:
        gAreaLayerCfg.objList = value;
        break;
    case AREA_FIELD_LAYER_OFFSET:
        gAreaLayerCfg.layerOffset = value;
        break;
    case AREA_FIELD_MUSIC:
        gAreaLayerCfg.music = value;
        break;
    case AREA_FIELD_LAYOUT:
        gAreaLayerCfg.layout = value;
    }
}

/* Moves the camera to (x, y) at once and draws the map there. */
void field_map_jump_to(struct FieldMap *map, u16 x, u16 y)
{
    s16 layer;

    map->startX = x;
    map->startY = y;

    for (layer = MAP_MAIN; layer >= MAP_BG1; layer--)
    {
        if (layer != MAP_MAIN && !(map->layerFlags[layer] & MAP_LAYER_DRIFTS))
        {
            map->scrollX[layer] = map->baseX[layer] + ((map->screenX[MAP_MAIN] * map->scaleX[layer]) >> 2);
            map->scrollY[layer] = map->baseY[layer] + ((map->screenY[MAP_MAIN] * map->scaleY[layer]) >> 2);
            CLAMP_LAYER_SCROLL(map, layer);

            map->screenX[layer] = map->scrollX[layer];
            map->screenY[layer] = map->scrollY[layer];
        }
        else
        {
            map->scrollX[layer] = map->startX;
            map->scrollY[layer] = map->startY;
            map->screenX[layer] = map->startX;
            map->screenY[layer] = map->startY;
        }

        map->stepX[layer] = 0;
        map->stepY[layer] = 0;
    }

    REG_BUF_BG1HOFS = map->screenX[MAP_BG1] & 0x1FF;
    REG_BUF_BG2HOFS = map->screenX[MAP_BG2] & 0x1FF;
    REG_BUF_BG3HOFS = map->screenX[MAP_MAIN] & 0x1FF;
    REG_BUF_BG1VOFS = map->screenY[MAP_BG1] & 0xFF;
    REG_BUF_BG2VOFS = map->screenY[MAP_BG2] & 0xFF;
    REG_BUF_BG3VOFS = map->screenY[MAP_MAIN] & 0xFF;
    field_map_draw_layers(map);
    map->bgDirty = 1;
}
