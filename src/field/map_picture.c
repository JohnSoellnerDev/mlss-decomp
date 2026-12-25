/* The picture of a map (struct MapPicture). */

#include "global.h"
#include "field/map_data.h"
#include "field/map_picture.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/map_picture.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/task.h"

extern const u8 gMapPictureClass[];
extern const u8 gHeapTagMapPictureTilemap[];
extern const u8 gHeapTagMapPictureMetatiles[];
extern const u8 gHeapTagMapPictureBg[];
extern const u8 gHeapTagMapPictureTiles[];
extern const u8 gHeapTagMapPicturePalette[];
extern struct AreaEntry gCurAreaEntry;

/* Constructor of the picture of a map. palette is the number of the first palette it takes. */
struct MapPicture *map_picture_init(struct MapPicture *picture, u8 prio, const u8 *tag, u16 areaIndex,
                                    u16 palette)
{
    u32 zero;

    task_insert(&picture->task, prio, tag);

    picture->task.vtable = gMapPictureClass;
    picture->phase = MAP_PHASE_START;
    picture->selector = areaIndex;
    picture->startX = 0;
    picture->startY = 0;
    picture->palette = palette;

    picture->bgBuf = NEW(heap_new_array(MAP_BG_SIZE, 1, gHeapTagMapPictureBg, 0));
    picture->tileBuf = NEW(heap_new_array(3 * MAP_TILE_PART_SIZE, 1, gHeapTagMapPictureTiles, 0));
    picture->paletteBuf = NEW(heap_new_array(BG_PLTT_SIZE, 1, gHeapTagMapPicturePalette, 0));
    CLEAR_BUFFER(picture->bgBuf, MAP_BG_SIZE, zero);
    CLEAR_BUFFER(picture->tileBuf, 3 * MAP_TILE_PART_SIZE, zero);
    CLEAR_BUFFER(picture->paletteBuf, BG_PLTT_SIZE, zero);

    gCurAreaEntry = *(gAreaEntryTable + (picture->selector & 0x7FFF));
    picture->scrollX[MAP_MAIN] = 0;
    picture->scrollX[MAP_BG2] = 0;
    picture->scrollX[MAP_BG1] = 0;
    picture->scrollY[MAP_MAIN] = 0;
    picture->scrollY[MAP_BG2] = 0;
    picture->scrollY[MAP_BG1] = 0;

    picture->screenX[MAP_MAIN] = 0;
    picture->screenX[MAP_BG2] = 0;
    picture->screenX[MAP_BG1] = 0;
    picture->screenY[MAP_MAIN] = 0;
    picture->screenY[MAP_BG2] = 0;
    picture->screenY[MAP_BG1] = 0;

    return picture;
}

/* One frame of loading the picture: it is complete when phase is 0. */
void map_picture_step(struct MapPicture *picture)
{
    const u8 *tiles = (const u8 *)gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u32 tileset = gCurAreaEntry.tileset;
    u32 state;

    switch (picture->phase)
    {
    case MAP_PHASE_START:
        map_picture_load_palettes(picture);
        tile_job_set_state(UNPACK_DONE);

        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4]), picture->tileBuf);
        }

        picture->phase++;
        break;

    case MAP_PHASE_TILES_1:
        state = gTileUnpackJob.state;
        if (state != 0)
            break;

        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 1]),
                         picture->tileBuf + MAP_TILE_PART_SIZE);
        }

        picture->phase++;
        break;

    case MAP_PHASE_TILES_2:
        state = gTileUnpackJob.state;
        if (state != 0)
            break;

        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 2]),
                         picture->tileBuf + 2 * MAP_TILE_PART_SIZE);
        }

        picture->phase++;
        break;

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != 0)
            break;
        picture->phase++;
        break;

    case MAP_PHASE_LAYERS:
        map_picture_draw(picture);
        picture->phase++;
        break;
    }
}

/* Draws the top left corner of the map's layers, 16 x 12 metatiles. */
void map_picture_draw_layers(struct MapPicture *picture)
{
    u16 layer;
    u16 stride;
    int rows;
    u16 cols;
    s16 firstCol;
    s16 firstRow;
    s16 col;
    s16 row;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(picture, layer) == NO_LAYOUT)
            continue;

        stride = picture->stride[layer];
        firstCol = (picture->scrollX[layer] >> 4) - 1;
        firstRow = (picture->scrollY[layer] >> 4) - 1;
        cols = 17;
        rows = 13;

        if ((picture->scrollX[layer] >> 4) == 0)
        {
            cols = 16;
            firstCol++;
        }

        if ((picture->scrollX[layer] >> 4) + 15 > picture->mapCols[layer])
            cols--;

        if ((picture->scrollY[layer] >> 4) == 0)
        {
            rows = 12;
            firstRow++;
        }

        if ((picture->scrollY[layer] >> 4) + 10 > picture->mapRows[layer])
            cols--;
        for (row = 0; row < rows; row++)
        {
            for (col = 0; col < cols; col++)
            {
                map_picture_draw_metatile(
                    picture, layer, col + firstCol, row + firstRow,
                    picture->tilemap[(row + firstRow) * stride + (layer << 11) + col + firstCol]);
            }
        }
    }
}

/* Draws a metatile into the picture, with the palettes moved on by the picture's first one. */
void map_picture_draw_metatile(struct MapPicture *picture, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = picture->metatiles;
    s16 x;
    s16 y;
    u16 top;
    u16 bottom;
    u16 palette;

    x = col & 0xF;
    y = row & 0xF;
    top = layer * SCREEN_TILES + y * 2 * ROW_TILES + x * 2;
    bottom = layer * SCREEN_TILES + (y * 2 + 1) * ROW_TILES + x * 2;
    palette = picture->palette << 12;
    picture->bgBuf[top] = palette + metatiles[tile][0];
    picture->bgBuf[top + 1] = palette + metatiles[tile][1];
    picture->bgBuf[bottom] = palette + metatiles[tile][2];
    picture->bgBuf[bottom + 1] = palette + metatiles[tile][3];
}

/* Loads the layouts of the map's layers. */
void map_picture_load_layouts(struct MapPicture *picture)
{
    const u8 *layouts = (const u8 *)gMapLayouts;
    u16 layer;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(picture, layer) != NO_LAYOUT)
        {
            const u8 *layout = ENTRY_AT(layouts, gMapLayouts, LAYER_LAYOUT(picture, layer));
            u16 row;

            LOAD_MAP_LAYOUT(picture, layer, layout, row);
        }
    }

    SIZE_EMPTY_MAP_LAYERS(picture, layer);
}

/* Loads the metatiles of the map. */
void map_picture_load_metatiles(struct MapPicture *picture, u32 unused)
{
    const u8 *sets = (const u8 *)gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gCurAreaEntry.metatileSet;
    const u16 *src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].low);
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        picture->metatiles[0][i] = src[i];

    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
        picture->metatiles[0][METATILE_SET_SIZE + i] = src[i];
}

/* Loads the map's palettes into the picture's buffer. */
void map_picture_load_palettes(struct MapPicture *picture)
{
    const u8 *palettes;
    const u32 *offsets;

    PICK_PALETTES(palettes, offsets, gMapPalettes, gMapPalettesGbp);
    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gCurAreaEntry.palette]], picture->paletteBuf, 15 * 32);
}

/* Loads what is needed to draw the picture, draws it and frees that again. */
void map_picture_draw(struct MapPicture *picture)
{
    u32 zero;

    picture->tilemap = NEW(heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagMapPictureTilemap, 0));
    picture->metatiles = NEW(heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagMapPictureMetatiles, 0));
    CLEAR_BUFFER(picture->tilemap, MAP_TILEMAP_SIZE, zero);
    CLEAR_BUFFER(picture->metatiles, MAP_METATILES_SIZE, zero);

    map_picture_load_layouts(picture);
    map_picture_load_metatiles(picture, 0);
    map_picture_draw_layers(picture);

    if (picture->metatiles != NULL)
        heap_delete_array(picture->metatiles);
    if (picture->tilemap != NULL)
        heap_delete_array(picture->tilemap);
}

/* Destructor of a map's picture. */
void map_picture_destroy(struct MapPicture *picture, u32 flags)
{
    picture->task.vtable = gMapPictureClass;
    if (picture->paletteBuf != NULL)
        heap_delete_array(picture->paletteBuf);
    if (picture->tileBuf != NULL)
        heap_delete_array(picture->tileBuf);
    if (picture->bgBuf != NULL)
        heap_delete_array(picture->bgBuf);
    task_remove(&picture->task, flags);
}
