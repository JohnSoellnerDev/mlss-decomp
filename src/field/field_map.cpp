/* The map of a room (class FieldMap): its layers and how they scroll and are drawn. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/map_data.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/palette_fader.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

UnpackJob gTileUnpackJob;

#define MAP_GRID_SIZE       0x1000
#define MAP_GRID_TILES_SIZE 0x400

/* Sets the order in which the three background layers are drawn, as the area asks. The settings are then
 * written to the screen's layer settings. */
static void set_layer_priorities(void)
{
    u8 layerOrder = gAreaLayerCfg.flags & AREA_LAYER_ORDER;
    u16 bg1Priority = 0;
    u16 bg2Priority = 0;
    u16 bg3Priority = 0;

    /* the layer first in the order gets priority 1, which is drawn on top */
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

/* Constructor of a room's map: takes the settings of the area (gAreaLayerCfg) and places its layers.
 * FieldMap::run loads the rest. (x, y) is the camera, fader runs the palette animations. */
FieldMap::FieldMap(u8 prio, const char *tag, u16 selector, s16 x, s16 y, PaletteFader *fader)
    : Task(prio, tag)
{
    this->fader = fader;
    phase = MAP_PHASE_START;
    this->selector = selector;
    startX = x;
    startY = y;

    /* buffers for the background, the tile map, the metatiles, the grid and the tiles */
    bgBuf = new (HEAP_EWRAM, "MAPW", false) u16[MAP_BG_SIZE / sizeof(u16)];
    tilemap = new (HEAP_EWRAM, "MPDW", false) u16[MAP_TILEMAP_SIZE / sizeof(u16)];
    metatiles = new (HEAP_EWRAM, "MPCL", false) u16[MAP_METATILES_SIZE / sizeof(u16[4])][4];
    grid = new (HEAP_EWRAM, "MIDS", false) u8[MAP_GRID_SIZE];
    gridTiles = new (HEAP_EWRAM, "MIDT", false) MapTile[MAP_GRID_TILES_SIZE / sizeof(MapTile)];
    tileBuf = new (HEAP_EWRAM, "CMPW", false) u8[MAP_TILE_PART_SIZE];

    /* all buffers are cleared first */
    CpuFastFill(0, bgBuf, MAP_BG_SIZE);
    CpuFastFill(0, tilemap, MAP_TILEMAP_SIZE);
    CpuFastFill(0, metatiles, MAP_METATILES_SIZE);
    CpuFastFill(0, grid, MAP_GRID_SIZE);
    CpuFastFill(0, gridTiles, MAP_GRID_TILES_SIZE);
    CpuFastFill(0, tileBuf, MAP_TILE_PART_SIZE);

    /* the area's settings are loaded; the main layer starts at zero */
    load_area(this->selector & 0x7FFF);
    baseX[MAP_MAIN] = 0;
    baseY[MAP_MAIN] = 0;
    layerFlags[MAP_MAIN] = 0;

    /* BG2 starts at an offset on x; the flag turns the offset negative */
    if (gAreaLayerCfg.layerOffset & AREA_BG2_X_NEGATIVE)
        baseX[MAP_BG2] = -((gAreaLayerCfg.layerOffset & AREA_BG2_X) >> 4) * 480;
    else
        baseX[MAP_BG2] = ((gAreaLayerCfg.layerOffset & AREA_BG2_X) >> 4) * 480;

    /* the same for BG2 on y */
    if (gAreaLayerCfg.layerOffset & AREA_BG2_Y_NEGATIVE)
        baseY[MAP_BG2] = -(gAreaLayerCfg.layerOffset & AREA_BG2_Y) * 320;
    else
        baseY[MAP_BG2] = (gAreaLayerCfg.layerOffset & AREA_BG2_Y) * 320;

    layerFlags[MAP_BG2] = 0;

    /* BG2 drifts by itself when the area says so */
    if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) == AREA_BG2_DRIFTS)
    {
        layerFlags[MAP_BG2] = MAP_LAYER_DRIFTS;
        layerFlags[MAP_BG2] |= gAreaLayerCfg.layerMode & AREA_BG2_DIR;
    }

    /* BG2 wraps around at its edges */
    if (gAreaLayerCfg.layerMode & AREA_BG2_WRAPS)
        layerFlags[MAP_BG2] |= MAP_LAYER_WRAPS;

    /* BG1 starts at an offset, as BG2 does */
    if (gAreaLayerCfg.layerOffset & AREA_BG1_X_NEGATIVE)
        baseX[MAP_BG1] = -((gAreaLayerCfg.layerOffset & AREA_BG1_X) >> 12) * 480;
    else
        baseX[MAP_BG1] = ((gAreaLayerCfg.layerOffset & AREA_BG1_X) >> 12) * 480;

    if (gAreaLayerCfg.layerOffset & AREA_BG1_Y_NEGATIVE)
        baseY[MAP_BG1] = -((gAreaLayerCfg.layerOffset & AREA_BG1_Y) >> 8) * 320;
    else
        baseY[MAP_BG1] = ((gAreaLayerCfg.layerOffset & AREA_BG1_Y) >> 8) * 320;

    layerFlags[MAP_BG1] = 0;

    /* BG1 drifts by itself when the area says so */
    if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) == AREA_BG1_DRIFTS)
    {
        layerFlags[MAP_BG1] = MAP_LAYER_DRIFTS;
        layerFlags[MAP_BG1] |= (gAreaLayerCfg.layerMode & AREA_BG1_DIR) >> 3;
    }

    /* BG1 wraps around at its edges */
    if (gAreaLayerCfg.layerMode & AREA_BG1_WRAPS)
        layerFlags[MAP_BG1] |= MAP_LAYER_WRAPS;

    /* the main layer scrolls at full speed */
    scaleY[MAP_MAIN] = 4;
    scaleX[MAP_MAIN] = 4;

    /* the speed of BG1 as the area asks: full, half, quarter or double */
    switch (gAreaLayerCfg.layerMode & AREA_BG1_SPEED)
    {
    case AREA_BG1_SPEED_FULL:
        scaleX[MAP_BG1] = 4;
        scaleY[MAP_BG1] = 4;
        driftRate[MAP_BG1] = 4;
        break;

    case AREA_BG1_SPEED_QUARTER:
        scaleX[MAP_BG1] = 1;
        scaleY[MAP_BG1] = 1;
        driftRate[MAP_BG1] = 1;
        break;

    case AREA_BG1_SPEED_HALF:
        scaleX[MAP_BG1] = 2;
        scaleY[MAP_BG1] = 2;
        driftRate[MAP_BG1] = 2;
        break;

    case AREA_BG1_SPEED_DOUBLE:
        scaleX[MAP_BG1] = 8;
        scaleY[MAP_BG1] = 8;
        driftRate[MAP_BG1] = 8;
        break;
    }

    /* a layer that drifts in one direction only keeps full speed in the other */
    if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_X)
        scaleY[MAP_BG1] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_Y)
        scaleX[MAP_BG1] = 4;

    /* the speed of BG2, as for BG1 */
    switch (gAreaLayerCfg.layerMode & AREA_BG2_SPEED)
    {
    case AREA_BG2_SPEED_FULL:
        scaleX[MAP_BG2] = 4;
        scaleY[MAP_BG2] = 4;
        driftRate[MAP_BG2] = 4;
        break;

    case AREA_BG2_SPEED_QUARTER:
        scaleX[MAP_BG2] = 1;
        scaleY[MAP_BG2] = 1;
        driftRate[MAP_BG2] = 1;
        break;

    case AREA_BG2_SPEED_HALF:
        scaleX[MAP_BG2] = 2;
        scaleY[MAP_BG2] = 2;
        driftRate[MAP_BG2] = 2;
        break;

    case AREA_BG2_SPEED_DOUBLE:
        scaleX[MAP_BG2] = 8;
        scaleY[MAP_BG2] = 8;
        driftRate[MAP_BG2] = 8;
        break;
    }

    /* the same for BG2 */
    if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_X)
        scaleY[MAP_BG2] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_Y)
        scaleX[MAP_BG2] = 4;

    /* each layer follows the camera, kept inside its size; a drifting layer starts at the start point */
    for (s16 i = MAP_MAIN; i >= MAP_BG1; i--)
    {
        if (i != MAP_MAIN && !(layerFlags[i] & MAP_LAYER_DRIFTS))
        {
            scrollX[i] = baseX[i] + (screenX[MAP_MAIN] * scaleX[i] >> 2);
            scrollY[i] = baseY[i] + (screenY[MAP_MAIN] * scaleY[i] >> 2);

            if (scrollX[i] < 0)
                scrollX[i] = 0;
            else if (scrollX[i] > pixelW[i] - SCREEN_WIDTH)
                scrollX[i] = pixelW[i] - SCREEN_WIDTH;

            if (scrollY[i] < 0)
                scrollY[i] = 0;
            else if (scrollY[i] > pixelH[i] - SCREEN_HEIGHT)
                scrollY[i] = pixelH[i] - SCREEN_HEIGHT;

            screenX[i] = scrollX[i];
            screenY[i] = scrollY[i];
        }
        else
        {
            scrollX[i] = startX;
            scrollY[i] = startY;
            screenX[i] = startX;
            screenY[i] = startY;
        }

        stepX[i] = 0;
        stepY[i] = 0;
    }

    /* Sets up BG1-BG3 for the map's layers, with the priorities the area asks for: 512x256 text BGs with
     * their tilemaps in the first 0x3000 bytes of VRAM and their tiles behind those. */
    set_layer_priorities();
    loaded = 0;
}

/* Destructor of a room's map. */
FieldMap::~FieldMap()
{
    if (lineScrollOn != 0)
        stop_waves();

    dma_cancel_request(BG_VRAM);
    delete[] tileBuf;
    delete[] gridTiles;

    delete[] grid;
    delete[] metatiles;
    delete[] tilemap;
    delete[] bgBuf;
}

/* Loads the map's graphics to VRAM again, after something else was there. The layers are still in memory. */
void FieldMap::reload_vram()
{
    phase = MAP_PHASE_START;
    loaded = 1;
    tileBuf = new (HEAP_EWRAM, "CMPW", false) u8[MAP_TILE_PART_SIZE];
    CpuFastFill(0, tileBuf, MAP_TILE_PART_SIZE);

    /* Sets up BG1-BG3 for the map's layers, with the priorities the area asks for: 512x256 text BGs with
     * their tilemaps in the first 0x3000 bytes of VRAM and their tiles behind those. */
    set_layer_priorities();
}

/* Lets the main layer scroll to (x, y) in this frame, as far as the map goes. Returns the edges it has
 * reached (enum MapEdge). */
u8 FieldMap::aim_camera(s16 x, s16 y)
{
    s16 cameraX = x;
    s16 cameraY = y;
    u8 edges = 0;
    u32 layer = MAP_MAIN;

    /* the camera stops at the map's edges: zero at the left and top */
    if (cameraX <= 0)
    {
        cameraX = 0;
        edges = MAP_EDGE_LEFT;
    }
    else if (cameraX >= pixelW[layer] - SCREEN_WIDTH)
    {
        cameraX = pixelW[layer] - SCREEN_WIDTH;
        edges = MAP_EDGE_RIGHT;
    }

    /* the same at the top and the bottom */
    if (cameraY <= 0)
    {
        cameraY = 0;
        edges |= MAP_EDGE_TOP;
    }
    else if (cameraY >= pixelH[layer] - SCREEN_HEIGHT)
    {
        cameraY = pixelH[layer] - SCREEN_HEIGHT;
        edges |= MAP_EDGE_BOTTOM;
    }

    /* the scroll steps are the way from the old position to the new one */
    stepX[layer] = cameraX - scrollX[layer];
    stepY[layer] = cameraY - scrollY[layer];
    return edges;
}

/* One frame of the map: loads it step by step (phase), then scrolls it and runs its animations. */
void FieldMap::run()
{
    const void *tiles = gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;
    u32 state;

    /* nothing has changed yet in this frame */
    changed = 0;

    /* the map loads step by step, one phase at a time */
    switch (phase)
    {
    case MAP_PHASE_START:
        /* The copy of the tile maps to VRAM is due. */
        *bgDirty = true;
        load_palettes();
        state = UNPACK_DONE;
        gTileUnpackJob.state = state;

        /* the first part of the tiles is unpacked, if the tileset has one */
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    case MAP_PHASE_TILES_1:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        /* the unpacked tiles are copied to VRAM */
        CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 0 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = UNPACK_DONE;

        /* the second part of the tiles is unpacked, if there is one */
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 1]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        /* the second part goes to VRAM */
        CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 1 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = UNPACK_DONE;

        /* the third part is unpacked, if there is one; else the layers are loaded */
        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 2]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
            phase++;
        }
        else
        {
            phase = MAP_PHASE_LAYERS;
        }

        break;

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        /* the third part goes to VRAM */
        CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 2 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);
        phase++;
        break;

    case MAP_PHASE_LAYERS:
        /* the layers are loaded only once */
        if (loaded == 0)
            load_layers();

        /* then the animations, the grid and the palettes start */
        load_tile_anims();
        load_blend_anim();
        load_grid_tiles();
        load_grid();
        start_palette_anims();

        /* the changes whose event flag is set are made again */
        repeat_changes();
        lineScrollOn = 0;
        phase++;
        break;

    default:
        /* from now on the layers scroll, drift and animate every frame */
        scroll_layers();
        drift_layers();
        step_tile_anims();
        step_blend_anim();
        write_scroll();

        /* the waves bend the lines, if line scrolling is on */
        if (lineScrollOn != 0)
            step_waves();

        break;
    }

    /* the background is copied to VRAM at the next VBlank */
    if (*bgDirty != 0)
    {
        dma_copy_or_queue(bgBuf, BG_MAP(0), MAP_BG_SIZE, 32, DMA_NEXT_VBLANK);
        *bgDirty = 0;
    }
}

/* Moves a layer that scripts can move by (dx, dy) pixels. */
void FieldMap::move_layer(u8 layer, s16 dx, s16 dy)
{
    switch (layer)
    {
    case MAP_BG1:
        if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) != AREA_BG1_MOVABLE)
            return;

        baseX[MAP_BG1] += dx;
        baseY[MAP_BG1] += dy;
        break;

    case MAP_BG2:
        if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) != AREA_BG2_MOVABLE)
            return;

        baseX[MAP_BG2] += dx;
        baseY[MAP_BG2] += dy;
        break;
    }
}
