/* The map of a room (class FieldMap): loading it, its layers and how they scroll and are drawn, the picture
 * of a map (class MapPicture), and what others ask it. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/map_data.h"
#include "field/map_picture.h"
#include "gfx/archive.h"
#include "gfx/ring_wipe.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/map_picture.h"
#include "struct/map_tile.h"
#include "struct/palette_fader.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

AreaEntry gAreaLayerCfg;

extern const u32 gMapChangeMetatileSets[];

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

static AreaEntry gCurAreaEntry;

MapTile gMapTileOutside[] = {
#include "data/field/field_map_load/gMapTileOutside.inc"
};

s16 gDriftX[] = {
#include "data/field/field_map_load/gDriftX.inc"
};

s16 gDriftY[] = {
#include "data/field/field_map_load/gDriftY.inc"
};

extern const u32 gCollisionGrids[];

#define AREA_TABLE_END 0xFF

/* Scrolls the layers by what is due in this frame: BG1 and BG2 follow the main layer at their own speed.
 * A layer without a layout goes with the main one. */
void FieldMap::scroll_layers()
{
    s16 i;
    s16 pos;

    for (i = MAP_MAIN; i >= MAP_BG1; i--)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - i] != NO_LAYOUT)
        {
            if (i != MAP_MAIN)
            {
                if (!(layerFlags[i] & MAP_LAYER_DRIFTS))
                {
                    pos = baseX[i] + ((screenX[MAP_MAIN] * scaleX[i]) >> 2);
                    stepX[i] = pos - screenX[i];
                    pos = baseY[i] + ((screenY[MAP_MAIN] * scaleY[i]) >> 2);
                    stepY[i] = pos - screenY[i];
                }
                else
                {
                    stepX[i] = stepX[MAP_MAIN];
                    stepY[i] = stepY[MAP_MAIN];
                }
            }

            if (stepX[i] != 0 || stepY[i] != 0)
                scroll_layer(i, stepX[i], stepY[i]);
        }
        else
        {
            scrollX[i] = scrollX[MAP_MAIN];
            scrollY[i] = scrollY[MAP_MAIN];
            screenX[i] = scrollX[i];
            screenY[i] = scrollY[i];
        }
    }

    stepX[MAP_MAIN] = 0;
    stepX[MAP_BG2] = 0;
    stepX[MAP_BG1] = 0;
    stepY[MAP_MAIN] = 0;
    stepY[MAP_BG2] = 0;
    stepY[MAP_BG1] = 0;
}

/* ==========================================================================
 * Layers: drifting, layouts and drawing
 * ========================================================================== */

/* Moves the layers that drift by themselves. */
void FieldMap::drift_layers()
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        /* a layer without a layout of its own follows the main layer */
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            /* only a layer marked to drift moves by itself */
            if (layerFlags[layer] & MAP_LAYER_DRIFTS)
            {
                driftPhase[layer] += driftRate[layer];

                /* the drift is in the direction from the tables, scaled by the phase */
                stepX[layer] = gDriftX[layerFlags[layer] & 0xF] * (driftPhase[layer] >> 2);
                stepY[layer] = gDriftY[layerFlags[layer] & 0xF] * (driftPhase[layer] >> 2);

                if (stepX[layer] != 0 || stepY[layer] != 0)
                {
                    scroll_layer(layer, stepX[layer], stepY[layer]);
                    driftPhase[layer] = 0;
                }
            }

            stepX[layer] = 0;
            stepY[layer] = 0;
        }
        else
        {
            scrollX[layer] = scrollX[MAP_MAIN];
            scrollY[layer] = scrollY[MAP_MAIN];
            screenX[layer] = scrollX[layer];
            screenY[layer] = scrollY[layer];
        }
    }
}

/* Puts BG1 and BG2 where they belong for the camera. */
void FieldMap::place_layers()
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        scrollX[layer] = baseX[layer] + ((scrollX[MAP_MAIN] * scaleX[layer]) >> 2);
        scrollY[layer] = baseY[layer] + ((scrollY[MAP_MAIN] * scaleY[layer]) >> 2);
    }
}

/* Loads the layouts of the map's layers. */
void FieldMap::load_layouts()
{
    const void *layouts = gMapLayouts;
    u16 layer;

    /* each layer that has a layout is read */
    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            const u8 *layout = layouts + gMapLayouts[gMapLayoutSets[selector].layers[MAP_MAIN - layer]];
            u16 row;

            /* A layout is the
             * number of 15x10 screens across and down and then the metatile numbers, four at a time: a byte
             * with their high bits and the four low bytes. */
            s32 width = layout[0] * 15;
            u8 cols, rows;
            u16 src;

            /* each row is padded to a multiple of four metatiles */
            if ((width & 3) == 0)
                stride[layer] = cols = (width >> 2) << 2;
            else
                stride[layer] = cols = ((width >> 2) + 1) << 2;

            /* the size of the layer in metatiles, from its screens of 15 by 10 */
            this->rows[layer] = rows = layout[1] * 10;
            gridCols = mapCols[layer] = layout[0] * 15;
            gridRows = mapRows[layer] = layout[1] * 10;
            pixelW[layer] = layout[0] * 15 * 16;
            pixelH[layer] = layout[1] * 10 * 16;
            src = 2;
            u16 dst = 0;

            /* the numbers come row by row, four at a time from one byte of high bits */
            for (row = 0; row < rows; row++)
            {
                for (u16 col = 0; col < cols; col += 4)
                {
                    u16 i;
                    u8 high = layout[src++];

                    for (i = 0; i < 4; i++)
                    {
                        /* a tile number: two high bits, then a byte */
                        u16 tile = ((high & 0xC0) << 2) | layout[src++];

                        tilemap[(layer << 11) + dst] = tile;
                        high <<= 2;
                        dst++;
                    }
                }
            }
        }
    }

    /* The layers without a layout get the sizes of the main one. */
    for (layer = 0; layer < MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        {
            stride[layer] = stride[MAP_MAIN];
            this->rows[layer] = this->rows[MAP_MAIN];
            pixelW[layer] = pixelW[MAP_MAIN];
            pixelH[layer] = pixelH[MAP_MAIN];
            mapCols[layer] = mapCols[MAP_MAIN];
            mapRows[layer] = mapRows[MAP_MAIN];
        }
    }
}

/* Draws all layers around the camera. When the camera is near the bottom ncols shrinks instead of nrows, a
 * mistake. */
void FieldMap::draw_layers()
{
    u16 layer;
    u16 stride;

    /* the background is to be sent to VRAM */
    bgDirty[0] = 1;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        u16 ncols;
        u16 nrows;
        s16 col0;
        s16 y;
        s16 x;
        s16 row0;

        /* a layer without a layout is skipped */
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
            continue;

        /* a layer that wraps: its cells are counted around the edges */
        if (layerFlags[layer] & MAP_LAYER_WRAPS)
        {
            stride = this->stride[layer];
            col0 = (scrollX[layer] >> 4) - 1;
            row0 = scrollY[layer] >> 4;
            row0--;
            ncols = 18;

            nrows = 13;
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    s16 col = x + col0;
                    s16 row = y + row0;

                    while (col < 0)
                        col += mapCols[layer];
                    while (row < 0)
                        row += mapRows[layer];

                    col = col % mapCols[layer];
                    row = row % mapRows[layer];
                    draw_metatile(layer, col0 + x, row0 + y,
                                  tilemap[(layer * LAYER_METATILES + (row * stride)) + col]);
                }
            }
        }
        else
        {
            /* a layer that does not wrap: a window of 18 by 13 cells around the camera, cut at the edges */
            stride = this->stride[layer];
            col0 = (scrollX[layer] >> 4) - 1;
            row0 = (scrollY[layer] >> 4) - 1;
            ncols = 18;
            nrows = 13;

            /* at the left edge one column less is drawn */
            if (scrollX[layer] >> 4 == 0)
            {
                ncols = 17;
                col0++;
            }

            /* at the right edge one column less is drawn */
            if ((scrollX[layer] >> 4) + 15 > mapCols[layer])
                ncols--;

            /* at the top one row less is drawn */
            if (scrollY[layer] >> 4 == 0)
            {
                nrows = 12;
                row0++;
            }

            /* near the bottom edge one column less is drawn */
            if ((scrollY[layer] >> 4) + 10 > mapRows[layer])
                ncols--;

            /* the cells are drawn row by row */
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    draw_metatile(layer, x + col0, y + row0,
                                  tilemap[(y + row0) * stride + layer * LAYER_METATILES + x + col0]);
                }
            }
        }
    }
}

/* Loads the metatiles of the map and those for its changes. mode is not used. */
void FieldMap::load_metatiles(u32 mode)
{
    const void *sets = gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gAreaLayerCfg.metatileSet;
    const u16 *src = sets + offsets[gMapMetatilePairs[pair].low];
    u16 i;
    u8 variant;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][i] = src[i];

    src = sets + offsets[gMapMetatilePairs[pair].high];
    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][METATILE_SET_SIZE + i] = src[i];

    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        const void *changeSets = gMapChangeMetatileSets;

        src = changeSets + gMapChangeMetatileSets[gMapChanges[variant].set];
        for (i = 0; i < METATILE_SET_SIZE / 2; i++)
            metatiles[0][2 * METATILE_SET_SIZE + i] = src[i];
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void FieldMap::draw_metatile(u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = this->metatiles;
    u16 top, bottom;

    /* Where a metatile lies in the BG buffer: its upper and its lower two tiles */
    if ((col & 0x10) == 0)
    {
        s16 x = col & 0xF;
        s16 y = row & 0xF;

        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2;
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2;
    }
    else
    {
        s16 x = col & 0xF;
        s16 y = row & 0xF;

        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2 + SCREEN_TILES;
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2 + SCREEN_TILES;
    }

    bgBuf[top] = metatiles[tile][0];
    bgBuf[top + 1] = metatiles[tile][1];
    bgBuf[bottom] = metatiles[tile][2];
    bgBuf[bottom + 1] = metatiles[tile][3];
}

/* ==========================================================================
 * Scrolling a layer and drawing its rows and columns
 * ========================================================================== */

/* Scrolls a layer by (dx, dy) pixels and draws the rows and columns that come into view. A layer that
 * does not wrap stops at its edges. */
void FieldMap::scroll_layer(u16 layer, s16 dx, s16 dy)
{
    u8 wrap = layerFlags[layer] & MAP_LAYER_WRAPS;
    s16 prevCol, prevRow;
    s16 prevScreenCol, prevScreenRow;
    s16 col, row;
    s16 i;

    /* a layer without wrapping: the rows and columns that come into view are drawn */
    if (!wrap)
    {
        prevCol = scrollX[layer] >> 4;
        prevRow = scrollY[layer] >> 4;
        scrollX[layer] += dx;
        scrollY[layer] += dy;

        /* A layer scrolls only as far as the map goes. */
        if (scrollX[layer] < 0)
            scrollX[layer] = 0;
        else if (scrollX[layer] > pixelW[layer] - SCREEN_WIDTH)
            scrollX[layer] = pixelW[layer] - SCREEN_WIDTH;

        if (scrollY[layer] < 0)
            scrollY[layer] = 0;
        else if (scrollY[layer] > pixelH[layer] - SCREEN_HEIGHT)
            scrollY[layer] = pixelH[layer] - SCREEN_HEIGHT;

        /* the cell the camera is on now */
        col = scrollX[layer] >> 4;
        row = scrollY[layer] >> 4;

        /* moved right: the new columns on the right are drawn */
        if (col > prevCol)
        {
            for (i = prevCol + 1; i <= col; i++)
            {
                if (i < mapCols[layer] - 16)
                    draw_column(layer, i + 16, row - 1);
            }
        }
        else if (col < prevCol)
        {
            for (i = prevCol - 1; i >= col; i--)
            {
                if (i > 0)
                    draw_column(layer, i - 1, row - 1);
            }
        }

        /* moved down: the new rows at the bottom are drawn */
        if (row > prevRow)
        {
            for (i = prevRow + 1; i <= row; i++)
            {
                if (i < mapRows[layer] - 11)
                    draw_row(layer, col - 1, i + 11);
            }
        }
        else if (row < prevRow)
        {
            for (i = prevRow - 1; i >= row; i--)
            {
                if (i > 0)
                    draw_row(layer, col - 1, i - 1);
            }
        }

        /* the screen position follows the scroll */
        screenX[layer] = scrollX[layer];
        screenY[layer] = scrollY[layer];
    }
    else
    {
        s16 screenCol;

        /* a layer that wraps: its screen position moves; the map position wraps */
        prevScreenCol = screenX[layer] >> 4;
        prevScreenRow = screenY[layer] >> 4;
        screenX[layer] += dx;
        screenY[layer] += dy;

        screenCol = screenX[layer] >> 4;
        s16 screenRow = screenY[layer] >> 4;
        prevCol = scrollX[layer] >> 4;
        prevRow = scrollY[layer] >> 4;
        scrollX[layer] += dx;
        scrollY[layer] += dy;

        /* the map position wraps around the edges */
        if (scrollX[layer] < 0)
            scrollX[layer] += pixelW[layer];
        else if (scrollX[layer] >= pixelW[layer])
            scrollX[layer] -= pixelW[layer];

        if (scrollY[layer] < 0)
            scrollY[layer] += pixelH[layer];
        else if (scrollY[layer] >= pixelH[layer])
            scrollY[layer] -= pixelH[layer];

        col = scrollX[layer] >> 4;
        row = scrollY[layer] >> 4;

        /* moved right: new columns are drawn, wrapping around */
        if (dx > 0 && screenCol != prevScreenCol)
        {
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                draw_wrapped_column(layer, ((prevCol + 16) + i) % mapCols[layer], row - 1,
                                    (prevScreenCol + 16) + i, screenRow - 1);
            }
        }
        else if (dx < 0 && screenCol != prevScreenCol)
        {
            dx = -dx;
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                draw_wrapped_column(layer, ((prevCol - 1) - i) % mapCols[layer], row - 1,
                                    (prevScreenCol - 1) - i, screenRow - 1);
            }
        }

        /* moved down: new rows are drawn, wrapping around */
        if (dy > 0 && screenRow != prevScreenRow)
        {
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                draw_wrapped_row(layer, col - 1, ((prevRow + 11) + i) % mapRows[layer], screenCol - 1,
                                 (prevScreenRow + i) + 11);
            }
        }
        else if (dy < 0 && screenRow != prevScreenRow)
        {
            dy = -dy;
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                draw_wrapped_row(layer, col - 1, ((prevRow - 1) - i) % mapRows[layer], screenCol - 1,
                                 (prevScreenRow - i) - 1);
            }
        }
    }
}

/* Draws the 18 metatiles of a row from col on. */
void FieldMap::draw_row(u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = this->metatiles;
    u16 blockCol, blockRow;
    u16 topLeft, bottomLeft;

    u16 topRight, bottomRight;
    u16 stride;
    u16 start;
    u16 i;

    bgDirty[0] = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    topLeft = layer * LAYER_TILES + blockRow * 2 * ROW_TILES;
    bottomLeft = layer * LAYER_TILES + (blockRow * 2 + 1) * ROW_TILES;
    topRight = layer * LAYER_TILES + blockRow * 2 * ROW_TILES + SCREEN_TILES;
    bottomRight = layer * LAYER_TILES + (blockRow * 2 + 1) * ROW_TILES + SCREEN_TILES;

    /* a layer without a layout is not drawn */
    if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        return;

    stride = this->stride[layer];

    /* a column before the map's left edge counts as the first */
    if (col < 0)
        col = 0;
    start = layer * LAYER_METATILES + row * stride + col;

    /* the 18 cells of the row; from column 16 on they go to the right half of the background */
    for (i = 0; i < 18; i++)
    {
        u16 x = i + col;

        if (x & 0x10)
        {
            x &= 0xF;
            bgBuf[topRight + (x << 1)] = metatiles[tilemap[start + i]][0];
            bgBuf[topRight + x * 2 + 1] = metatiles[tilemap[start + i]][1];
            bgBuf[bottomRight + x * 2] = metatiles[tilemap[start + i]][2];
            bgBuf[bottomRight + x * 2 + 1] = metatiles[tilemap[start + i]][3];
        }
        else
        {
            x &= 0xF;
            bgBuf[topLeft + (x << 1)] = metatiles[tilemap[start + i]][0];
            bgBuf[topLeft + x * 2 + 1] = metatiles[tilemap[start + i]][1];
            bgBuf[bottomLeft + (x << 1)] = metatiles[tilemap[start + i]][2];
            bgBuf[bottomLeft + x * 2 + 1] = metatiles[tilemap[start + i]][3];
        }
    }
}

/* Draws the 13 metatiles of a column from row on. */
void FieldMap::draw_column(u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = this->metatiles;
    u16 blockCol, blockRow;
    u16 left;

    u16 right;
    u16 stride;
    u16 start;
    u16 i;

    bgDirty[0] = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    left = layer * LAYER_TILES + blockCol * 2;
    right = layer * LAYER_TILES + blockCol * 2 + SCREEN_TILES;

    if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        return;

    stride = this->stride[layer];

    /* a row before the map's top counts as the first */
    if (row < 0)
        row = 0;
    start = layer * LAYER_METATILES + row * stride + col;

    /* the 13 cells of the column, each one row further down */
    for (i = 0; i < 13; i++)
    {
        s16 y = (i + row) & 0xF;

        y *= 2 * ROW_TILES;

        /* the cells go to the left or the right half of the background */
        if (col & 0x10)
        {
            bgBuf[right + y] = metatiles[tilemap[start]][0];
            bgBuf[right + y + 1] = metatiles[tilemap[start]][1];
            bgBuf[right + y + ROW_TILES] = metatiles[tilemap[start]][2];
            bgBuf[right + y + ROW_TILES + 1] = metatiles[tilemap[start]][3];
        }
        else
        {
            bgBuf[left + y] = metatiles[tilemap[start]][0];
            bgBuf[left + y + 1] = metatiles[tilemap[start]][1];
            bgBuf[left + y + ROW_TILES] = metatiles[tilemap[start]][2];
            bgBuf[left + y + ROW_TILES + 1] = metatiles[tilemap[start]][3];
        }

        start += stride;
    }
}

/* The same as FieldMap::draw_row for a layer that wraps: (col, row) is the place on the map, (dstCol,
 * dstRow) that on the screen. */
void FieldMap::draw_wrapped_row(u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    s16 mapRow;

    bgDirty[0] = 1;

    /* no layout on this layer: nothing is drawn */
    if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        return;

    u16 layerStride = stride[layer];

    /* rows past the top or the bottom wrap around to the other side */
    if (row < 0)
    {
        u16 size = mapRows[layer];

        mapRow = size + row;
    }
    else
    {
        if (row >= mapRows[layer])
            row -= mapRows[layer];
        mapRow = row;
    }

    if (col < 0)
    {
        u16 size = mapCols[layer];

        col = size + col;
    }
    else if (col >= mapCols[layer])
    {
        col -= mapCols[layer];
    }

    for (u16 i = 0; i < 18; i++)
    {
        s16 mapCol = i + col;

        /* the column wraps at the map's width */
        mapCol %= mapCols[layer];
        draw_metatile(layer, i + dstCol, dstRow,
                      tilemap[layer * LAYER_METATILES + mapRow * layerStride + mapCol]);
    }
}

/* The same for a column. */
void FieldMap::draw_wrapped_column(u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    bgDirty[0] = 1;
    if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        return;

    u16 layerStride = stride[layer];

    /* rows and columns wrap around the map's edges */
    if (row < 0)
    {
        u16 size = mapRows[layer];

        row = size + row;
    }
    else if (row >= mapRows[layer])
    {
        row -= mapRows[layer];
    }

    if (col < 0)
    {
        u16 size = mapCols[layer];

        col = size + col;
    }
    else if (col >= mapCols[layer])
    {
        col -= mapCols[layer];
    }

    s16 mapCol = col;

    /* one column of 13 metatiles is drawn; the rows wrap at the map's height */
    for (u16 i = 0; i < 13; i++)
    {
        s16 mapRow = i + row;

        mapRow %= mapRows[layer];
        draw_metatile(layer, dstCol, i + dstRow,
                      tilemap[layer * LAYER_METATILES + mapRow * layerStride + mapCol]);
    }
}

/* ==========================================================================
 * Changing the area and moving the camera
 * ========================================================================== */

/* Changes a setting of the current area, for scripts. */
void area_set_field(u32 unused, u8 field, u16 value)
{
    /* a script names one setting of the area, and it gets the value */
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
void FieldMap::jump_to(u16 x, u16 y)
{
    /* the camera's start point is kept; layers without drift start from it */
    startX = x;
    startY = y;

    /* each layer is placed for the camera */
    for (s16 layer = MAP_MAIN; layer >= MAP_BG1; layer--)
    {
        if (layer != MAP_MAIN && !(layerFlags[layer] & MAP_LAYER_DRIFTS))
        {
            scrollX[layer] = baseX[layer] + ((screenX[MAP_MAIN] * scaleX[layer]) >> 2);
            scrollY[layer] = baseY[layer] + ((screenY[MAP_MAIN] * scaleY[layer]) >> 2);

            /* A layer scrolls only as far as the map goes. */
            if (scrollX[layer] < 0)
                scrollX[layer] = 0;
            else if (scrollX[layer] > pixelW[layer] - SCREEN_WIDTH)
                scrollX[layer] = pixelW[layer] - SCREEN_WIDTH;

            if (scrollY[layer] < 0)
                scrollY[layer] = 0;
            else if (scrollY[layer] > pixelH[layer] - SCREEN_HEIGHT)
                scrollY[layer] = pixelH[layer] - SCREEN_HEIGHT;

            screenX[layer] = scrollX[layer];
            screenY[layer] = scrollY[layer];
        }
        else
        {
            scrollX[layer] = startX;
            scrollY[layer] = startY;
            screenX[layer] = startX;
            screenY[layer] = startY;
        }

        stepX[layer] = 0;
        stepY[layer] = 0;
    }

    /* the scroll positions go to the screen buffer */
    REG_BUF_BG1HOFS = screenX[MAP_BG1] & 0x1FF;
    REG_BUF_BG2HOFS = screenX[MAP_BG2] & 0x1FF;
    REG_BUF_BG3HOFS = screenX[MAP_MAIN] & 0x1FF;
    REG_BUF_BG1VOFS = screenY[MAP_BG1] & 0xFF;
    REG_BUF_BG2VOFS = screenY[MAP_BG2] & 0xFF;
    REG_BUF_BG3VOFS = screenY[MAP_MAIN] & 0xFF;
    draw_layers();
    bgDirty[0] = 1;
}

/* ==========================================================================
 * The map picture: its layers and its loading
 * ========================================================================== */

/* Constructor of the picture of a map. palette is the number of the first palette it takes. */
MapPicture::MapPicture(u8 prio, const char *tag, u16 areaIndex, u16 palette) : Task(prio, tag)
{
    phase = MAP_PHASE_START;
    selector = areaIndex;
    startX = 0;
    startY = 0;
    this->palette = palette;

    bgBuf = new (1, "MMMW", 0) u16[MAP_BG_SIZE / sizeof(u16)];
    tileBuf = new (1, "MMCP", 0) u8[3 * MAP_TILE_PART_SIZE];
    paletteBuf = new (1, "MMPL", 0) u8[BG_PLTT_SIZE];
    CpuFastFill(0, bgBuf, MAP_BG_SIZE);
    CpuFastFill(0, tileBuf, 3 * MAP_TILE_PART_SIZE);
    CpuFastFill(0, paletteBuf, BG_PLTT_SIZE);

    gCurAreaEntry = gAreaEntryTable[selector & 0x7FFF];
    scrollX[MAP_MAIN] = 0;
    scrollX[MAP_BG2] = 0;
    scrollX[MAP_BG1] = 0;
    scrollY[MAP_MAIN] = 0;
    scrollY[MAP_BG2] = 0;
    scrollY[MAP_BG1] = 0;

    screenX[MAP_MAIN] = 0;
    screenX[MAP_BG2] = 0;
    screenX[MAP_BG1] = 0;
    screenY[MAP_MAIN] = 0;
    screenY[MAP_BG2] = 0;
    screenY[MAP_BG1] = 0;
}

/* One frame of loading the picture: it is complete when phase is 0. */
void MapPicture::run()
{
    const void *tiles = gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u32 tileset = gCurAreaEntry.tileset;
    u32 state;
    u32 newState;

    switch (phase)
    {
    /* the palettes come first, then the tiles are unpacked in three parts */
    case MAP_PHASE_START:
        load_palettes();
        newState = UNPACK_DONE;
        gTileUnpackJob.state = newState;

        /* the first part of the tiles is unpacked, if there is one */
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    /* each part waits until the last unpacking is done, then the next one starts */
    case MAP_PHASE_TILES_1:
        state = gTileUnpackJob.state;
        if (state != UNPACK_DONE)
            break;

        /* the second part is unpacked, if there is one */
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 1]];
            gTileUnpackJob.dst = tileBuf + MAP_TILE_PART_SIZE;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    case MAP_PHASE_TILES_2:
        state = gTileUnpackJob.state;
        if (state != UNPACK_DONE)
            break;

        /* the third part is unpacked, if there is one */
        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 2]];
            gTileUnpackJob.dst = tileBuf + 2 * MAP_TILE_PART_SIZE;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        phase++;
        break;

    /* last, the picture is drawn */
    case MAP_PHASE_LAYERS:
        draw();
        phase++;
        break;
    }
}

/* Draws the top left corner of the map's layers, 16 x 12 metatiles. */
void MapPicture::draw_layers()
{
    u16 layer;
    u16 stride;
    int rows;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        s16 firstRow;

        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
            continue;

        /* the cell one up and left of the camera is the first one */
        stride = this->stride[layer];
        s16 firstCol = (scrollX[layer] >> 4) - 1;
        firstRow = (scrollY[layer] >> 4) - 1;
        u16 cols = 17;
        rows = 13;

        /* at the left edge one column less, starting one cell later */
        if ((scrollX[layer] >> 4) == 0)
        {
            cols = 16;
            firstCol++;
        }

        /* at the right edge one column less */
        if ((scrollX[layer] >> 4) + 15 > mapCols[layer])
            cols--;

        /* at the top one row less, starting one row later */
        if ((scrollY[layer] >> 4) == 0)
        {
            rows = 12;
            firstRow++;
        }

        /* near the bottom edge one column less */
        if ((scrollY[layer] >> 4) + 10 > mapRows[layer])
            cols--;

        /* the cells are drawn row by row */
        for (s16 row = 0; row < rows; row++)
        {
            for (s16 col = 0; col < cols; col++)
            {
                draw_metatile(layer, col + firstCol, row + firstRow,
                              tilemap[(row + firstRow) * stride + (layer << 11) + col + firstCol]);
            }
        }
    }
}

/* Draws a metatile into the picture, with the palettes moved on by the picture's first one. */
void MapPicture::draw_metatile(u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = this->metatiles;
    s16 x, y;
    u16 top, bottom;
    u16 palette;

    x = col & 0xF;
    y = row & 0xF;
    top = layer * SCREEN_TILES + y * 2 * ROW_TILES + x * 2;
    bottom = layer * SCREEN_TILES + (y * 2 + 1) * ROW_TILES + x * 2;

    palette = this->palette << 12;
    bgBuf[top] = palette + metatiles[tile][0];
    bgBuf[top + 1] = palette + metatiles[tile][1];
    bgBuf[bottom] = palette + metatiles[tile][2];
    bgBuf[bottom + 1] = palette + metatiles[tile][3];
}

/* Loads the layouts of the map's layers. */
void MapPicture::load_layouts()
{
    const void *layouts = gMapLayouts;
    u16 layer;

    /* each layer that has a layout is read */
    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            const u8 *layout = layouts + gMapLayouts[gMapLayoutSets[selector].layers[MAP_MAIN - layer]];
            u16 row;
            s32 width = layout[0] * 15;
            u8 cols, rows;
            u16 src;

            /* each row is padded to a multiple of four metatiles */
            if ((width & 3) == 0)
                stride[layer] = cols = (width >> 2) << 2;
            else
                stride[layer] = cols = ((width >> 2) + 1) << 2;

            /* the size of the layer in metatiles */
            this->rows[layer] = rows = layout[1] * 10;
            gridCols = mapCols[layer] = layout[0] * 15;
            gridRows = mapRows[layer] = layout[1] * 10;
            pixelW[layer] = layout[0] * 15 * 16;
            pixelH[layer] = layout[1] * 10 * 16;
            src = 2;
            u16 dst = 0;

            /* the metatile numbers, row by row */
            for (row = 0; row < rows; row++)
            {
                for (u16 col = 0; col < cols; col += 4)
                {
                    u16 i;
                    u8 high = layout[src++];

                    for (i = 0; i < 4; i++)
                    {
                        u16 tile = ((high & 0xC0) << 2) | layout[src++];

                        tilemap[(layer << 11) + dst] = tile;
                        high <<= 2;
                        dst++;
                    }
                }
            }
        }
    }

    /* the layers without a layout take the size of the main one */
    for (layer = 0; layer < MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] == NO_LAYOUT)
        {
            stride[layer] = stride[MAP_MAIN];
            this->rows[layer] = this->rows[MAP_MAIN];
            pixelW[layer] = pixelW[MAP_MAIN];
            pixelH[layer] = pixelH[MAP_MAIN];
            mapCols[layer] = mapCols[MAP_MAIN];
            mapRows[layer] = mapRows[MAP_MAIN];
        }
    }
}

/* Constructor of class RingWipeTask. */
RingWipeTask::RingWipeTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Destructor of class RingWipeTask. */
RingWipeTask::~RingWipeTask() {}

/* The task's step: nothing to do. */
void RingWipeTask::run() {}

/* ==========================================================================
 * VRAM, collision tiles and the areas
 * ========================================================================== */

/* Clears the tile maps and the first tiles in VRAM and drops the buffer for the tiles. */
void FieldMap::clear_vram()
{
    dma_cancel_request(BG_VRAM);
    delete[] tileBuf;
    CpuFastFill(0, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
}

/* Where the camera is on a layer. */
void FieldMap::get_layer_scroll(u16 layer, u16 *x, u16 *y)
{
    *x = scrollX[layer];
    *y = scrollY[layer];
}

/* The number of the collision tile at (x, y). */
u8 FieldMap::tile_number_at(s16 x, s16 y)
{
    u16 cellIndex = x + y * gridCols;

    return grid[cellIndex];
}

/* The collision tile at (x, y) in metatiles; gMapTileOutside beyond the edges of the map. */
MapTile *FieldMap::tile_at(s16 x, s16 y)
{
    u16 cellIndex;

    if (x < 0 || x >= mapCols[MAP_MAIN] || y < 0 || y >= mapRows[MAP_MAIN])
        return gMapTileOutside;

    cellIndex = x + y * gridCols;
    return get_grid_tile(grid[cellIndex]);
}

/* The collision tile with number idx. */
MapTile *FieldMap::get_grid_tile(u8 index)
{
    return &gridTiles[index];
}

/* The size of a layer in pixels. */
void FieldMap::get_layer_size(u16 layer, u16 *width, u16 *height)
{
    *width = pixelW[layer];
    *height = pixelH[layer];
}

/* Loads the 256 kinds of collision tiles of the area. */
void FieldMap::load_grid_tiles()
{
    s32 i;
    u8 tileSet = gAreaLayerCfg.collisionTiles;
    const MapTile *src = gMapGridTiles[tileSet];

    for (i = 0; i < 256; i++)
        gridTiles[i] = src[i];
}

/* Loads the collision grid. */
void FieldMap::load_grid()
{
    const u32 *grids = gCollisionGrids;
    s32 row;
    s32 col;

    const void *archive = grids;
    u32 index = gMapLayoutSets[selector].grid;
    const u8 *bytes = archive;
    const u32 *offsets = archive;
    const u8 *src = bytes + offsets[index];

    for (row = 0; row < gridRows; row++)
    {
        for (col = 0; col < gridCols; col++)
            grid[row * gridCols + col] = src[row * gridCols + col];
    }
}

/* Loads the map's layers and draws them. */
void FieldMap::load_layers()
{
    write_scroll();
    load_layouts();
    load_metatiles(0);
    place_layers();
    draw_layers();
}

/* Loads the palettes of the area. Palette 15 belongs to the text. */
void FieldMap::load_palettes()
{
    const void *palettes;
    const u32 *offsets;

    if (gSys.gbPlayer == 1)
    {
        palettes = gMapPalettesBright;
        offsets = gMapPalettesBright;
    }
    else
    {
        palettes = gMapPalettes;
        offsets = gMapPalettes;
    }

    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]], BG_PALETTE(0), 15 * 32);
    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Writes the scroll position of the layers for the next VBlank. */
void FieldMap::write_scroll()
{
    REG_BUF_BG1HOFS = 0x1FF & screenX[MAP_BG1];
    REG_BUF_BG2HOFS = 0x1FF & screenX[MAP_BG2];
    REG_BUF_BG3HOFS = 0x1FF & screenX[MAP_MAIN];
    REG_BUF_BG1VOFS = screenY[MAP_BG1] & 0xFF;
    REG_BUF_BG2VOFS = screenY[MAP_BG2] & 0xFF;
    REG_BUF_BG3VOFS = screenY[MAP_MAIN] & 0xFF;
}

/* How many areas there are. */
u16 area_count_entries(void)
{
    u32 count = 0;
    AreaEntry *entry = gAreaEntryTable;

    while (entry->area != AREA_TABLE_END && entry->layout != AREA_TABLE_END)
    {
        entry++;
        count++;
    }

    return count;
}

/* The exits of a room. */
RoomExit *room_get_exits(u16 index)
{
    return gRoomExits[index];
}

/* Makes an area the current one. */
void FieldMap::load_area(u16 areaIdx)
{
    gAreaLayerCfg = gAreaEntryTable[areaIdx];
}

/* The area number of an entry, with the same trap. */
u8 area_get_area(u32 unused, u16 index)
{
    return gAreaEntryTable[index].area;
}

/* The layout number of an area. Unlike elsewhere bit 15 of the index is not cut off. */
u8 area_get_layout(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].layout;
}

/* Destructor of a map's picture. */
MapPicture::~MapPicture()
{
    delete[] paletteBuf;
    delete[] tileBuf;
    delete[] bgBuf;
}

/* Loads what is needed to draw the picture, draws it and frees that again. */
void MapPicture::draw()
{
    tilemap = new (1, "MMPD", 0) u16[MAP_TILEMAP_SIZE / sizeof(u16)];
    metatiles = new (1, "MMCL", 0) u16[MAP_METATILES_SIZE / sizeof(u16[4])][4];
    CpuFastFill(0, tilemap, MAP_TILEMAP_SIZE);
    CpuFastFill(0, metatiles, MAP_METATILES_SIZE);

    load_layouts();
    load_metatiles(0);
    draw_layers();
    delete[] metatiles;
    delete[] tilemap;
}

/* Loads the map's palettes into the picture's buffer. */
void MapPicture::load_palettes()
{
    const void *palettes;
    const u32 *offsets;

    if (gSys.gbPlayer == 1)
    {
        palettes = gMapPalettesBright;
        offsets = gMapPalettesBright;
    }
    else
    {
        palettes = gMapPalettes;
        offsets = gMapPalettes;
    }

    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gCurAreaEntry.palette]], paletteBuf, 15 * 32);
}

/* Loads the metatiles of the map. */
void MapPicture::load_metatiles(u32 unused)
{
    const void *sets = gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gCurAreaEntry.metatileSet;
    const u16 *src = sets + offsets[gMapMetatilePairs[pair].low];
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][i] = src[i];

    src = sets + offsets[gMapMetatilePairs[pair].high];
    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][METATILE_SET_SIZE + i] = src[i];
}
