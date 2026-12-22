/* Map loader object: tilemap and layer loading, scroll and line-scroll drawing, tile
 * animations, layer-3 edits and palette upload. */

#include "global.h"
#include "struct/sys.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/map_picture.h"
#include "struct/menu_map.h"
#include "struct/ring_wipe.h"
#include "struct/unpack_job.h"
#include "field/map_loader.h"
#include "gfx/archive.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "scene/scene_obj_state.h"
#include "text/text_window.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "menu/menu_objects.h"
#include "struct/map_tile.h"

/* gMapWaves[gAreaLayerCfg[0xB] & 0x1F]: the line-scroll display setup of a map (field_map_start_waves). */
struct BgSlotEntry
{
    u16 index : 2;
    u16 flag : 1;
    u16 val588 : 4;
    u16 val58C : 4;
    u16 val58A : 5;
    u8 val586;
    u8 val587;
} __attribute__((packed, aligned(2)));

struct MapTile;

extern u8 gFieldMapClass[];

/* The layouts of a map's layers (in gMapLayouts, 0xFFFF: none), the main layer first, and its collision grid
 * (in gCollisionGrids). */
struct MapLayoutSet
{
    u16 layers[3];
    u16 grid;
};

#define NO_LAYOUT 0xFFFF
extern const struct MapLayoutSet gMapLayoutSets[];
extern s16 gDriftX[];
extern s16 gDriftY[];
extern const u8 gHeapTagFieldMapTiles[];

/* gMapMetatilePairs, per map: the indices into gMapMetatileSets of its layers 1 and 2 */
struct MapLayerPair
{
    u16 layer1;
    u16 layer2;
};

extern const struct MapLayerPair gMapMetatilePairs[];
extern const u32 gMapMetatileSets[];
extern const u32 gMapChangeMetatileSets[];
extern const u8 gMapLayouts[];

extern const u8 gHeapTagFieldMapBg[];
extern const u8 gHeapTagFieldMapTilemap[];
extern const u8 gHeapTagFieldMapMetatiles[];
extern const u8 gHeapTagFieldMapGrid[];
extern const u8 gHeapTagFieldMapGridTiles[];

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

/* Where a layer starts: count pairs of screens (size pixels), a bit field of layerOffset at shift with its sign
 * in the bit above it. */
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

struct FieldMap *field_map_init(struct FieldMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                               void *extra)
{
    u32 zero;
    s16 i;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gFieldMapClass;
    obj->spriteCtx = extra;
    obj->phase = 0xFFFB;
    obj->selector = selector;
    obj->startX = x;
    obj->startY = y;
    STORE_NEW(obj->bgBuf, heap_alloc(0x3000, 1, gHeapTagFieldMapBg, 0));
    STORE_NEW(obj->tilemap, heap_alloc(0x3000, 1, gHeapTagFieldMapTilemap, 0));
    STORE_NEW(obj->metatiles, heap_alloc(0x2800, 1, gHeapTagFieldMapMetatiles, 0));
    STORE_NEW(obj->grid, heap_alloc(0x1000, 1, gHeapTagFieldMapGrid, 0));
    STORE_NEW(obj->gridTiles, heap_alloc(0x400, 1, gHeapTagFieldMapGridTiles, 0));
    STORE_NEW(obj->tileBuf, heap_alloc(0x2000, 1, gHeapTagFieldMapTiles, 0));
    zero = 0;
    cpu_fast_set(&zero, obj->bgBuf, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, CPU_SET_SRC_FIXED | 0x2800 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->grid, CPU_SET_SRC_FIXED | 0x1000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->gridTiles, CPU_SET_SRC_FIXED | 0x400 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tileBuf, CPU_SET_SRC_FIXED | 0x2000 / 4);
    field_map_load_area(obj, obj->selector & 0x7FFF);
    obj->baseX[2] = 0;
    obj->baseY[2] = 0;
    obj->layerFlags[2] = 0;
    SET_LAYER_BASE(obj->baseX[1], AREA_BG2_X, 4, 480);
    SET_LAYER_BASE(obj->baseY[1], AREA_BG2_Y, 0, 320);
    obj->layerFlags[1] = 0;
    if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) == AREA_BG2_DRIFTS)
    {
        obj->layerFlags[1] = MAP_LAYER_DRIFTS;
        obj->layerFlags[1] |= gAreaLayerCfg.layerMode & AREA_BG2_DIR;
    }
    if (gAreaLayerCfg.layerMode & AREA_BG2_WRAPS)
        obj->layerFlags[1] |= MAP_LAYER_WRAPS;
    SET_LAYER_BASE(obj->baseX[0], AREA_BG1_X, 12, 480);
    SET_LAYER_BASE(obj->baseY[0], AREA_BG1_Y, 8, 320);
    obj->layerFlags[0] = 0;
    if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) == AREA_BG1_DRIFTS)
    {
        obj->layerFlags[0] = MAP_LAYER_DRIFTS;
        obj->layerFlags[0] |= (gAreaLayerCfg.layerMode & AREA_BG1_DIR) >> 3;
    }
    if (gAreaLayerCfg.layerMode & AREA_BG1_WRAPS)
        obj->layerFlags[0] |= MAP_LAYER_WRAPS;
    obj->scaleY[2] = 4;
    obj->scaleX[2] = 4;
    switch (gAreaLayerCfg.layerMode & AREA_BG1_SPEED)
    {
    case AREA_BG1_SPEED_FULL:
        SET_LAYER_SPEED(obj, 0, 4);
        break;
    case AREA_BG1_SPEED_QUARTER:
        SET_LAYER_SPEED(obj, 0, 1);
        break;
    case AREA_BG1_SPEED_HALF:
        SET_LAYER_SPEED(obj, 0, 2);
        break;
    case AREA_BG1_SPEED_DOUBLE:
        SET_LAYER_SPEED(obj, 0, 8);
        break;
    }
    if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_X)
        obj->scaleY[0] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG1_DIR) == AREA_BG1_DIR_Y)
        obj->scaleX[0] = 4;
    switch (gAreaLayerCfg.layerMode & AREA_BG2_SPEED)
    {
    case AREA_BG2_SPEED_FULL:
        SET_LAYER_SPEED(obj, 1, 4);
        break;
    case AREA_BG2_SPEED_QUARTER:
        SET_LAYER_SPEED(obj, 1, 1);
        break;
    case AREA_BG2_SPEED_HALF:
        SET_LAYER_SPEED(obj, 1, 2);
        break;
    case AREA_BG2_SPEED_DOUBLE:
        SET_LAYER_SPEED(obj, 1, 8);
        break;
    }
    if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_X)
        obj->scaleY[1] = 4;
    else if ((gAreaLayerCfg.layerMode & AREA_BG2_DIR) == AREA_BG2_DIR_Y)
        obj->scaleX[1] = 4;
    for (i = 2; i >= 0; i--)
    {
        if (i != 2 && !(obj->layerFlags[i] & MAP_LAYER_DRIFTS))
        {
            obj->scrollX[i] = obj->baseX[i] + (obj->screenX[2] * obj->scaleX[i] >> 2);
            obj->scrollY[i] = obj->baseY[i] + (obj->screenY[2] * obj->scaleY[i] >> 2);
            if (obj->scrollX[i] < 0)
                obj->scrollX[i] = 0;
            else if (obj->scrollX[i] > (obj->pixelW[i] - 240))
                obj->scrollX[i] = obj->pixelW[i] - 240;
            if (obj->scrollY[i] < 0)
                obj->scrollY[i] = 0;
            else if (obj->scrollY[i] > (obj->pixelH[i] - 160))
                obj->scrollY[i] = obj->pixelH[i] - 160;
            obj->screenX[i] = obj->scrollX[i];
            obj->screenY[i] = obj->scrollY[i];
        }
        else
        {
            obj->scrollX[i] = obj->startX;
            obj->scrollY[i] = obj->startY;
            obj->screenX[i] = obj->startX;
            obj->screenY[i] = obj->startY;
        }
        obj->stepX[i] = 0;
        obj->stepY[i] = 0;
    }
    set_map_bg_controls();
    obj->loaded = 0;
    return obj;
}

/* Releases a map object: resets its class, stops its line scroll if one runs, cancels its
 * pending VRAM DMA, frees the six heap buffers it owns and removes its task. */
void field_map_destroy(struct FieldMap *obj, u32 mode)
{
    obj->task.vtable = gFieldMapClass;
    if (obj->lineScrollOn != 0)
    {
        field_map_stop_waves(obj);
    }
    dma_cancel_request(0x06000000);
    if (obj->tileBuf != NULL)
    {
        heap_free_a(obj->tileBuf);
    }
    if (obj->gridTiles != NULL)
    {
        heap_free_a(obj->gridTiles);
    }
    if (obj->grid != NULL)
    {
        heap_free_a(obj->grid);
    }
    if (obj->metatiles != NULL)
    {
        heap_free_a(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_free_a(obj->tilemap);
    }
    if (obj->bgBuf != NULL)
    {
        heap_free_a(obj->bgBuf);
    }
    task_remove((struct Task *)obj, mode);
}

/* Starts loading the map's graphics into VRAM again, for a map whose layers are still in memory. */
void field_map_reload_vram(struct FieldMap *obj)
{
    obj->phase = 0xFFFB;
    obj->loaded = 1;
    STORE_NEW(obj->tileBuf, heap_alloc(0x2000, 1, gHeapTagFieldMapTiles, 0));
    CpuFastFill(0, obj->tileBuf, 0x2000);
    set_map_bg_controls();
}

/* Clamps the camera target (x, y) to the map's pixel size, given a 240x160 screen. Stores the
 * scroll step from the current camera position for this layer and returns edge flags:
 * 4 = left, 8 = right, 1 = top, 2 = bottom. */
u8 field_map_aim_camera(struct FieldMap *obj, s16 target_x, s16 target_y)
{
    s16 cam_x;
    s16 cam_y;
    u8 edge_flags;
    u32 slot;

    cam_x = target_x;
    cam_y = target_y;
    edge_flags = 0;
    slot = 2;
    if (cam_x <= 0)
    {
        cam_x = 0;
        edge_flags = 4;
    }
    else if (cam_x >= obj->pixelW[slot] - 240)
    {
        cam_x = obj->pixelW[slot] - 240;
        edge_flags = 8;
    }
    if (cam_y <= 0)
    {
        cam_y = 0;
        edge_flags |= 1;
    }
    else if (cam_y >= obj->pixelH[slot] - 160)
    {
        cam_y = obj->pixelH[slot] - 160;
        edge_flags |= 2;
    }
    obj->stepX[slot] = cam_x - obj->scrollX[slot];
    obj->stepY[slot] = cam_y - obj->scrollY[slot];
    return edge_flags;
}

extern const u8 gMapTilesets[];
extern const u8 gMapTilesetParts[]; /* per tileset, 4 bytes: its three parts in gMapTilesets, 0xFF: none */
extern struct UnpackJob gTileUnpackJob;

#define NO_TILE_PART 0xFF /* gMapTilesetParts: the tileset has fewer parts */

/* Queues packed tiles for unpacking; gTileUnpackJob.state is UNPACK_DONE when they are ready. */
#define UNPACK_TILES(source, dest)          \
    {                                       \
        gTileUnpackJob.src = source;        \
        gTileUnpackJob.dst = dest;          \
        gTileUnpackJob.unkC = 0;            \
        submit_unpack_job(&gTileUnpackJob); \
    }

/* One step of the map object's loading state machine: phases 0-3 queue the tile blocks of the
 * current tileset (one per DMA slot at 0x06004000, 0x06006000, 0x06008000), phase 4 sets up the
 * map's sprites, layer and scroll state, and later phases run the per-frame map updates.
 * Finally it copies the BG buffer to VRAM when layer 3 has changed. */
void field_map_step(struct FieldMap *obj)
{
    const u8 *gfx = gMapTilesets;
    const u32 *offsets = (const u32 *)gfx;
    u8 tileset = gAreaLayerCfg.tileset;
    u32 zero;

    obj->changed = 0;
    switch ((s16)(obj->phase + 5))
    {
    case 0:
        *&obj->bgDirty = 1;
        field_map_load_palettes(obj);
        zero = 0;
        gTileUnpackJob.state = zero;
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4]], obj->tileBuf);
        }
        obj->phase++;
        break;
    case 1:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(obj->tileBuf, (void *)0x06004000, 0x2000);
        gTileUnpackJob.state = 0;
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 1]], obj->tileBuf);
        }
        obj->phase++;
        break;
    case 2:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(obj->tileBuf, (void *)0x06006000, 0x2000);
        gTileUnpackJob.state = 0;
        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 2]], obj->tileBuf);
            obj->phase++;
        }
        else
        {
            obj->phase = -1;
        }
        break;
    case 3:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(obj->tileBuf, (void *)0x06008000, 0x2000);
        obj->phase++;
        break;
    case 4:
        if (obj->loaded == 0)
        {
            field_map_load_layers(obj);
        }
        field_map_load_tile_anims(obj);
        field_map_load_blend_anim(obj);
        field_map_load_grid_tiles(obj);
        field_map_load_grid(obj);
        field_map_start_palette_anims(obj);
        field_map_repeat_changes(obj);
        obj->lineScrollOn = 0;
        obj->phase++;
        break;

    default:
        field_map_scroll_layers(obj);
        field_map_drift_layers(obj);
        field_map_step_tile_anims(obj);
        field_map_step_blend_anim(obj);
        field_map_write_scroll(obj);
        if (obj->lineScrollOn != 0)
        {
            field_map_step_waves(obj);
        }
        break;
    }

    if (obj->bgDirty != 0)
    {
        dma_copy_or_queue(obj->bgBuf, (void *)0x06000000, 0x3000, 0x20, 0);
        obj->bgDirty = 0;
    }
}

/* Moves a layer that scripts can move by (dx, dy) pixels. */
void field_map_move_layer(struct FieldMap *obj, u8 layer, s16 dx, s16 dy)
{
    s16 *pos;

    switch (layer)
    {
    case 0:
        if ((gAreaLayerCfg.layerMode & AREA_BG1_MODE) != AREA_BG1_MOVABLE)
            return;
        pos = &obj->baseX[0];
        *pos += dx;
        pos = &obj->baseY[0];
        *pos += dy;
        break;
    case 1:
        if ((gAreaLayerCfg.layerMode & AREA_BG2_MODE) != AREA_BG2_MOVABLE)
            return;
        pos = &obj->baseX[1];
        *pos += dx;
        pos = &obj->baseY[1];
        *pos += dy;
        break;
    }
}

void field_map_scroll_layers(struct FieldMap *obj)
{
    s16 i;
    s16 pos;
    for (i = 2; i >= 0; i--)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - i] != NO_LAYOUT)
        {
            if (i != 2)
            {
                if (!(obj->layerFlags[i] & MAP_LAYER_DRIFTS))
                {
                    pos = obj->baseX[i] + ((obj->screenX[2] * obj->scaleX[i]) >> 2);
                    obj->stepX[i] = pos - obj->screenX[i];
                    pos = obj->baseY[i] + ((obj->screenY[2] * obj->scaleY[i]) >> 2);
                    obj->stepY[i] = pos - obj->screenY[i];
                }
                else
                {
                    obj->stepX[i] = obj->stepX[2];
                    obj->stepY[i] = obj->stepY[2];
                }
            }
            if ((obj->stepX[i] != 0) || (obj->stepY[i] != 0))
            {
                field_map_scroll_layer(obj, i, obj->stepX[i], obj->stepY[i]);
            }
        }
        else
        {
            obj->scrollX[i] = obj->scrollX[2];
            obj->scrollY[i] = obj->scrollY[2];
            obj->screenX[i] = obj->scrollX[i];
            obj->screenY[i] = obj->scrollY[i];
        }
    }

    obj->stepX[2] = 0;
    obj->stepX[1] = 0;
    obj->stepX[0] = 0;
    obj->stepY[2] = 0;
    obj->stepY[1] = 0;
    obj->stepY[0] = 0;
}

/* Moves each layer of a track object's scroll. A layer with a layout advances its wave
 * (when its flags say it waves) and clears its step; a layer without one snaps its
 * position and destination to the camera. */
void field_map_drift_layers(struct FieldMap *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] != NO_LAYOUT)
        {
            if (obj->layerFlags[layer] & MAP_LAYER_DRIFTS)
            {
                obj->driftPhase[layer] += obj->driftRate[layer];
                obj->stepX[layer] = gDriftX[obj->layerFlags[layer] & 0xF] * (obj->driftPhase[layer] >> 2);
                obj->stepY[layer] = gDriftY[obj->layerFlags[layer] & 0xF] * (obj->driftPhase[layer] >> 2);
                if (obj->stepX[layer] != 0 || obj->stepY[layer] != 0)
                {
                    field_map_scroll_layer(obj, layer, obj->stepX[layer], obj->stepY[layer]);
                    obj->driftPhase[layer] = 0;
                }
            }
            obj->stepX[layer] = 0;
            obj->stepY[layer] = 0;
        }
        else
        {
            obj->scrollX[layer] = obj->scrollX[2];
            obj->scrollY[layer] = obj->scrollY[2];
            obj->screenX[layer] = obj->scrollX[layer];
            obj->screenY[layer] = obj->scrollY[layer];
        }
    }
}

/* Computes the scroll position of each of the two layers from the camera: the layer's base plus the
   camera position times its parallax scale (in quarters). X uses camX, Y uses camY. */
void field_map_place_layers(struct FieldMap *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        obj->scrollX[layer] = obj->baseX[layer] + ((obj->scrollX[2] * obj->scaleX[layer]) >> 2);
        obj->scrollY[layer] = obj->baseY[layer] + ((obj->scrollY[2] * obj->scaleY[layer]) >> 2);
    }
}

/* Unpacks a layout into the tilemap of a map's layer and sets the layer's size. A layout is the number of 15x10
 * screens across and down and then the metatile numbers, four at a time: a byte with their high bits and the
 * four low bytes. */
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
        map->rows[layer] = rows = layout[1] * 10;                    \
        map->gridCols = map->mapCols[layer] = layout[0] * 15;        \
        map->gridRows = map->mapRows[layer] = layout[1] * 10;        \
        map->pixelW[layer] = layout[0] * 15 * 16;                    \
        map->pixelH[layer] = layout[1] * 10 * 16;                    \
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
                    map->tilemap[(layer << 11) + dst] = tile;        \
                    high <<= 2;                                      \
                    dst++;                                           \
                }                                                    \
            }                                                        \
        }                                                            \
    }

/* The layers of a map without a layout get the sizes of the main one. */
#define SIZE_EMPTY_MAP_LAYERS(map, layer)                               \
    for (layer = 0; layer <= 1; layer++)                                \
    {                                                                   \
        if (gMapLayoutSets[map->selector].layers[2 - layer] == NO_LAYOUT) \
        {                                                               \
            map->stride[layer] = map->stride[2];                        \
            map->rows[layer] = map->rows[2];                            \
            map->pixelW[layer] = map->pixelW[2];                        \
            map->pixelH[layer] = map->pixelH[2];                        \
            map->mapCols[layer] = map->mapCols[2];                      \
            map->mapRows[layer] = map->mapRows[2];                      \
        }                                                               \
    }

void field_map_load_layouts(struct FieldMap *obj)
{
    const u8 *layouts = gMapLayouts;
    u16 layer;

    for (layer = 0; layer <= 2; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] != NO_LAYOUT)
        {
            const u8 *layout =
                layouts + ((const u32 *)gMapLayouts)[gMapLayoutSets[obj->selector].layers[2 - layer]];
            u16 row;

            LOAD_MAP_LAYOUT(obj, layer, layout, row);
        }
    }
    SIZE_EMPTY_MAP_LAYERS(obj, layer);
}

void field_map_draw_layers(struct FieldMap *obj)
{
    u16 layer;
    u16 stride;
    u16 ncols;
    u16 nrows;
    s16 col0;
    s16 row0;
    s16 new_var;
    s16 x;
    s16 y;
    s16 col;
    s16 row;
    obj->bgDirty = 1;
    for (layer = 0; layer <= 2; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] == NO_LAYOUT)
        {
            continue;
        }
        if (obj->layerFlags[layer] & MAP_LAYER_WRAPS)
        {
            stride = obj->stride[layer];
            col0 = (obj->scrollX[layer] >> 4) - 1;
            new_var = obj->scrollY[layer] >> 4;
            row0 = new_var - 1;
            ncols = 18;
            nrows = 13;
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    col = x + col0;
                    row = y + row0;
                    while (col < 0)
                    {
                        col += obj->mapCols[layer];
                    }

                    while (row < 0)
                    {
                        row += obj->mapRows[layer];
                    }

                    col = col % obj->mapCols[layer];
                    row = row % obj->mapRows[layer];
                    field_map_draw_metatile(obj, layer, col0 + x, row0 + y,
                                      obj->tilemap[((layer << 11) + (row * stride)) + col]);
                }
            }
        }
        else
        {
            stride = obj->stride[layer];
            col0 = (obj->scrollX[layer] >> 4) - 1;
            row0 = (obj->scrollY[layer] >> 4) - 1;
            ncols = 18;
            nrows = 13;
            if (obj->scrollX[layer] >> 4 == 0)
            {
                ncols = 17;
                col0++;
            }
            if ((obj->scrollX[layer] >> 4) + 15 > obj->mapCols[layer])
            {
                ncols--;
            }
            if (obj->scrollY[layer] >> 4 == 0)
            {
                nrows = 12;
                row0++;
            }
            if ((obj->scrollY[layer] >> 4) + 10 > obj->mapRows[layer])
            {
                ncols--;
            }
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    field_map_draw_metatile(obj, layer, x + col0, y + row0,
                                      obj->tilemap[(y + row0) * stride + (layer << 11) + x + col0]);
                }
            }
        }
    }
}

/* Copies the current map's tile layers into the map object's buffer (metatiles): layer 1 and layer 2 (0x800
 * entries each), then layer 3 (0x400 entries) when the area has a layer 3 variant. The layer sets come from
 * the area entry. */
void field_map_load_metatiles(struct FieldMap *obj, u32 mode)
{
    u16 i;
    u8 map;
    const u8 *base;
    const u32 *sets;
    const u16 *src;
    u8 variant;

    base = (const u8 *)gMapMetatileSets;
    sets = gMapMetatileSets;
    map = gAreaLayerCfg.metatileSet;
    src = (const u16 *)(base + sets[gMapMetatilePairs[map].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = src[i];
    }
    src = (const u16 *)(base + sets[gMapMetatilePairs[map].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = src[i];
    }
    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        src = (const u16 *)((const u8 *)gMapChangeMetatileSets + gMapChangeMetatileSets[gMapChanges[variant].set]);
        for (i = 0; i <= 0x3FF; i++)
        {
            obj->metatiles[0][0x1000 + i] = src[i];
        }
    }
}

/* Where a metatile lies in the BG buffer: its upper and its lower two tiles. A layer has two screens of
 * 16x16 metatiles side by side. */
#define FIND_METATILE(top, bottom, layer, col, row)                  \
    if ((col & 0x10) == 0)                                           \
    {                                                                \
        s16 x = col & 0xF;                                           \
        s16 y = row & 0xF;                                           \
                                                                     \
        top = layer * 0x800 + y * 0x40 + x * 2;                      \
        bottom = layer * 0x800 + (y * 2 + 1) * 0x20 + x * 2;         \
    }                                                                \
    else                                                             \
    {                                                                \
        s16 x = col & 0xF;                                           \
        s16 y = row & 0xF;                                           \
                                                                     \
        top = layer * 0x800 + y * 0x40 + x * 2 + 0x400;              \
        bottom = layer * 0x800 + (y * 2 + 1) * 0x20 + x * 2 + 0x400; \
    }

/*
 * Draws metatile `tile` (4 tilemap entries: top-left, top-right, bottom-left, bottom-right) at
 * metatile column col, row row into BG layer `layer` of the map's tilemap buffer. A layer is
 * 64 x 32 tiles (0x800 entries): two 32 x 32 screen blocks side by side, so bit 4 of col picks the
 * right one (+0x400) and the low 4 bits of col and row the place in it.
 */
void field_map_draw_metatile(struct FieldMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    FIND_METATILE(top, bottom, layer, col, row);
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

void field_map_scroll_layer(struct FieldMap *obj, u16 slot, s16 a, s16 b)
{
    u8 wrap = obj->layerFlags[slot] & MAP_LAYER_WRAPS;
    s16 oldCol;
    s16 oldRow;
    s16 oldDstCol;
    s16 oldDstRow;
    s16 newCol;
    s16 newDstCol;
    s16 newDstRow;
    s16 newRow;
    s16 i;
    if (!wrap)
    {
        oldCol = obj->scrollX[slot] >> 4;
        oldRow = obj->scrollY[slot] >> 4;
        obj->scrollX[slot] = obj->scrollX[slot] + a;
        obj->scrollY[slot] = obj->scrollY[slot] + b;
        if (obj->scrollX[slot] < 0)
        {
            obj->scrollX[slot] = 0;
        }
        else if (obj->scrollX[slot] > (obj->pixelW[slot] - 0xF0))
        {
            obj->scrollX[slot] = obj->pixelW[slot] - 0xF0;
        }
        if (obj->scrollY[slot] < 0)
        {
            obj->scrollY[slot] = 0;
        }
        else if (obj->scrollY[slot] > (obj->pixelH[slot] - 0xA0))
        {
            obj->scrollY[slot] = obj->pixelH[slot] - 0xA0;
        }
        newCol = obj->scrollX[slot] >> 4;
        newRow = obj->scrollY[slot] >> 4;
        if (newCol > oldCol)
        {
            for (i = oldCol + 1; i <= newCol; i++)
            {
                if (i < (obj->mapCols[slot] - 16))
                {
                    field_map_draw_column(obj, slot, i + 16, newRow - 1);
                }
            }
        }
        else if (newCol < oldCol)
        {
            for (i = oldCol - 1; i >= newCol; i--)
            {
                if (i > 0)
                {
                    field_map_draw_column(obj, slot, i - 1, newRow - 1);
                }
            }
        }
        if (newRow > oldRow)
        {
            for (i = oldRow + 1; i <= newRow; i++)
            {
                if (i < (obj->mapRows[slot] - 11))
                {
                    field_map_draw_row(obj, slot, newCol - 1, i + 11);
                }
            }
        }
        else if (newRow < oldRow)
        {
            for (i = oldRow - 1; i >= newRow; i--)
            {
                if (i > 0)
                {
                    field_map_draw_row(obj, slot, newCol - 1, i - 1);
                }
            }
        }
        obj->screenX[slot] = obj->scrollX[slot];
        obj->screenY[slot] = obj->scrollY[slot];
    }
    else
    {
        oldDstCol = obj->screenX[slot] >> 4;
        oldDstRow = obj->screenY[slot] >> 4;
        obj->screenX[slot] = obj->screenX[slot] + a;
        obj->screenY[slot] = obj->screenY[slot] + b;
        newDstCol = obj->screenX[slot] >> 4;
        newDstRow = obj->screenY[slot] >> 4;
        oldCol = obj->scrollX[slot] >> 4;
        oldRow = obj->scrollY[slot] >> 4;
        obj->scrollX[slot] = obj->scrollX[slot] + a;
        obj->scrollY[slot] = obj->scrollY[slot] + b;
        if (obj->scrollX[slot] < 0)
        {
            obj->scrollX[slot] += obj->pixelW[slot];
        }
        else if (obj->scrollX[slot] >= obj->pixelW[slot])
        {
            obj->scrollX[slot] -= obj->pixelW[slot];
        }
        if (obj->scrollY[slot] < 0)
        {
            obj->scrollY[slot] += obj->pixelH[slot];
        }
        else if (obj->scrollY[slot] >= obj->pixelH[slot])
        {
            obj->scrollY[slot] -= obj->pixelH[slot];
        }
        newCol = obj->scrollX[slot] >> 4;
        newRow = obj->scrollY[slot] >> 4;
        if ((a > 0) && (newDstCol != oldDstCol))
        {
            for (i = 0; i < ((a / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(obj, slot, ((oldCol + 16) + i) % obj->mapCols[slot], newRow - 1,
                                  (oldDstCol + 16) + i, newDstRow - 1);
            }
        }
        else if ((a < 0) && (newDstCol != oldDstCol))
        {
            a = -a;
            for (i = 0; i < ((a / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(obj, slot, ((oldCol - 1) - i) % obj->mapCols[slot], newRow - 1,
                                  (oldDstCol - 1) - i, newDstRow - 1);
            }
        }
        if ((b > 0) && (newDstRow != oldDstRow))
        {
            for (i = 0; i < ((b / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    obj, slot, newCol - 1, ((oldRow + 11) + i) % obj->mapRows[slot], newDstCol - 1,
                    (oldDstRow + i) + 11);
            }
        }
        else if ((b < 0) && (newDstRow != oldDstRow))
        {
            b = -b;
            for (i = 0; i < ((b / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    obj, slot, newCol - 1, ((oldRow - 1) - i) % obj->mapRows[slot], newDstCol - 1,
                    (oldDstRow - i) - 1);
            }
        }
    }
}

extern struct RoomExit *const gRoomExits[];
extern const u8 gRingWipeTaskClass[];
extern const u8 gMapPictureClass[];
extern struct MapTile gMapTileOutside[];
extern const u8 gCollisionGrids[];
extern const u8 gHeapTagMapPictureTilemap[];
extern const u8 gHeapTagMapPictureMetatiles[];
extern const u8 gHeapTagMapPictureBg[];
extern const u8 gHeapTagMapPictureTiles[];
extern const u8 gHeapTagMapPicturePalette[];
extern struct AreaEntry gCurAreaEntry;

struct SelRecord
{
    u8 animIndex;
    u8 metatileIndex;
    u8 chunkIndex0;
    u8 chunkSet;
    u8 filler4;
    u8 spriteIndex;
    u8 filler6;
    u8 waveFlags;
    u8 origin;
    u8 bgBits;
    u8 fillerA[0x2];
};

extern const struct SelRecord gBattleBgs[];
extern const u8 gBattleBgPalettesGbp[];
extern const u8 gBattleBgPalettes[];
extern const u8 gBattleBgPaletteNumbers[];

/* Redraws the part of one metatile layer's row that is on screen into the BG buffer: the 16-tile
 * block for column col (left or right half of the 32-tile map), two tile rows at row. Sets
 * obj->bgDirty. Does nothing when the layer has no layout for the current selector. */
void field_map_draw_row(struct FieldMap *obj, u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = obj->metatiles;
    u16 blockCol;
    u16 blockRow;
    u16 topLeft;
    u16 bottomLeft;
    u16 topRight;
    u16 bottomRight;
    u16 stride;
    u16 start;
    u16 i;
    u16 x;

    obj->bgDirty = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    topLeft = layer * 0x800 + blockRow * 0x40;
    bottomLeft = layer * 0x800 + (blockRow * 2 + 1) * 0x20;
    topRight = layer * 0x800 + blockRow * 0x40 + 0x400;
    bottomRight = layer * 0x800 + (blockRow * 2 + 1) * 0x20 + 0x400;
    if (gMapLayoutSets[obj->selector].layers[2 - layer] == NO_LAYOUT)
        return;
    stride = obj->stride[layer];
    if (col < 0)
        col = 0;
    start = layer * 0x800 + row * stride + col;
    for (i = 0; i < 18; i++)
    {
        x = i + col;
        if (x & 0x10)
        {
            x &= 0xF;
            obj->bgBuf[topRight + (x << 1)] = metatiles[obj->tilemap[start + i]][0];
            obj->bgBuf[topRight + (x << 1) + 1] = metatiles[obj->tilemap[start + i]][1];
            obj->bgBuf[bottomRight + (x << 1)] = metatiles[obj->tilemap[start + i]][2];
            obj->bgBuf[bottomRight + (x << 1) + 1] = metatiles[obj->tilemap[start + i]][3];
        }
        else
        {
            x &= 0xF;
            obj->bgBuf[topLeft + (x << 1)] = metatiles[obj->tilemap[start + i]][0];
            obj->bgBuf[topLeft + (x << 1) + 1] = metatiles[obj->tilemap[start + i]][1];
            obj->bgBuf[bottomLeft + (x << 1)] = metatiles[obj->tilemap[start + i]][2];
            obj->bgBuf[bottomLeft + (x << 1) + 1] = metatiles[obj->tilemap[start + i]][3];
        }
    }
}

/* Redraws one metatile layer's column into the BG buffer: the 13 metatile rows from row down (wrapping
   every 16 rows) at column col, in the left or right 16-tile half of the 32-tile map by bit 4 of the
   column. Sets obj->bgDirty. Does nothing when the layer has no layout for the current selector. */
void field_map_draw_column(struct FieldMap *obj, u16 layer, s16 col, s16 row)
{
    u16(*metatiles)[4] = obj->metatiles;
    u16 blockCol;
    u16 blockRow;
    u16 left;
    u16 right;
    u16 stride;
    u16 start;
    u16 i;
    s16 y;

    obj->bgDirty = 1;
    blockCol = col & 0xF;
    blockRow = row & 0xF;
    left = layer * 0x800 + blockCol * 2;
    right = layer * 0x800 + blockCol * 2 + 0x400;
    if (gMapLayoutSets[obj->selector].layers[2 - layer] == NO_LAYOUT)
        return;
    stride = obj->stride[layer];
    if (row < 0)
        row = 0;
    start = layer * 0x800 + row * stride + col;
    for (i = 0; i < 13; i++)
    {
        y = (i + row) & 0xF;
        y <<= 6;
        if (col & 0x10)
        {
            obj->bgBuf[right + y] = metatiles[obj->tilemap[start]][0];
            obj->bgBuf[right + y + 1] = metatiles[obj->tilemap[start]][1];
            obj->bgBuf[right + y + 0x20] = metatiles[obj->tilemap[start]][2];
            obj->bgBuf[right + y + 0x21] = metatiles[obj->tilemap[start]][3];
        }
        else
        {
            obj->bgBuf[left + y] = metatiles[obj->tilemap[start]][0];
            obj->bgBuf[left + y + 1] = metatiles[obj->tilemap[start]][1];
            obj->bgBuf[left + y + 0x20] = metatiles[obj->tilemap[start]][2];
            obj->bgBuf[left + y + 0x21] = metatiles[obj->tilemap[start]][3];
        }
        start += stride;
    }
}

void field_map_draw_wrapped_row(struct FieldMap *obj, u16 slot, u16 col, u16 row, u16 dstCol, u16 dstRow)
{
    u16 stride;
    u16 i;
    u16 n;
    s16 y;

    obj->bgDirty = 1;
    if (gMapLayoutSets[obj->selector].layers[2 - slot] == NO_LAYOUT)
        return;
    stride = obj->stride[slot];
    if ((s16)row < 0)
    {
        n = obj->mapRows[slot];
        y = n + row;
    }
    else
    {
        if ((s16)row >= obj->mapRows[slot])
            row -= obj->mapRows[slot];
        y = row;
    }
    if ((s16)col < 0)
    {
        n = obj->mapCols[slot];
        col = n + col;
    }
    else if ((s16)col >= obj->mapCols[slot])
        col -= obj->mapCols[slot];
    for (i = 0; i < 18; i++)
    {
        s32 dy = dstRow << 16;
        s32 off = stride * y;
        s16 x = (s16)(i + col) % obj->mapCols[slot];
        /* This call passes the screen position as full words. */
        ((void (*)(struct FieldMap *, u32, s32, s32, u16))field_map_draw_metatile)(
            obj, slot, (s16)(i + dstCol), dy >> 16, obj->tilemap[(slot << 11) + off + x]);
    }
}

/* Redraws one 2-tile-wide column of a scrolling layer's metatile map, 13 metatiles tall, at screen column dstCol
   from map column col (both wrapped around the layer's size), starting at map row row (the screen row is dstRow).
   Columns the column table marks 0xFFFF are not drawn. Also sets the map's redraw flag. */
void field_map_draw_wrapped_column(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    u16 layerStride;
    u16 i;
    u16 size;
    s16 mapRow;
    s16 mapCol;

    map->bgDirty = 1;
    if (gMapLayoutSets[map->selector].layers[2 - layer] == NO_LAYOUT)
        return;
    layerStride = map->stride[layer];
    if (row < 0)
    {
        size = map->mapRows[layer];
        row = size + row;
    }
    else if (row >= map->mapRows[layer])
        row -= map->mapRows[layer];
    if (col < 0)
    {
        size = map->mapCols[layer];
        col = size + col;
    }
    else if (col >= map->mapCols[layer])
        col -= map->mapCols[layer];
    mapCol = col;
    for (i = 0; i < 13; i++)
    {
        mapRow = (s16)(i + row) % map->mapRows[layer];
        field_map_draw_metatile(map, layer, dstCol, i + dstRow,
                          map->tilemap[(layer << 11) + mapRow * layerStride + mapCol]);
    }
}

// Overwrites one field of the current area entry (gAreaLayerCfg, the IWRAM copy of a
// gAreaEntryTable entry). Fields are numbered 0: byte 0x00, 1-10: bytes 0x02-0x0B,
// 11-14: the u16 halves at 0x0C-0x12, 15: byte 0x14, 16: byte 0x01.
void area_set_field(u32 unused, u8 field, u16 value)
{
    switch (field)
    {
    case 0:
        gAreaLayerCfg.area = value;
        break;
    case 1:
        gAreaLayerCfg.flags = value;
        break;
    case 2:
        gAreaLayerCfg.tileset = value;
        break;
    case 3:
        gAreaLayerCfg.metatileSet = value;
        break;
    case 4:
        gAreaLayerCfg.palette = value;
        break;
    case 5:
        gAreaLayerCfg.collisionTiles = value;
        break;
    case 6:
        gAreaLayerCfg.tileAnims = value;
        break;
    case 7:
        gAreaLayerCfg.spriteSet = value;
        break;
    case 8:
        gAreaLayerCfg.blendAnim = value;
        break;
    case 9:
        gAreaLayerCfg.changeSet = value;
        break;
    case 10:
        gAreaLayerCfg.lineScroll = value;
        break;
    case 11:
        gAreaLayerCfg.layerMode = value;
        break;
    case 12:
        gAreaLayerCfg.zones = value;
        break;
    case 13:
        gAreaLayerCfg.recordSet = value;
        break;
    case 14:
        gAreaLayerCfg.layerOffset = value;
        break;
    case 15:
        gAreaLayerCfg.unk14 = value;
        break;
    case 16:
        gAreaLayerCfg.layout = value;
    }
}

/* Sets the scroll target (x, y). The main layer (2) follows the target exactly; the other two
 * layers scroll at their own rate from their base position, clamped to their map size. Then the
 * scroll values are written to the BG offset shadow registers, and the map columns are redrawn. */
void field_map_jump_to(struct FieldMap *obj, u16 x, u16 y)
{
    s16 layer;

    obj->startX = x;
    obj->startY = y;
    for (layer = 2; layer >= 0; layer--)
    {
        if (layer != 2 && !(obj->layerFlags[layer] & MAP_LAYER_DRIFTS))
        {
            obj->scrollX[layer] = obj->baseX[layer] + ((obj->screenX[2] * obj->scaleX[layer]) >> 2);
            obj->scrollY[layer] = obj->baseY[layer] + ((obj->screenY[2] * obj->scaleY[layer]) >> 2);
            if (obj->scrollX[layer] < 0)
                obj->scrollX[layer] = 0;
            else if (obj->scrollX[layer] > obj->pixelW[layer] - 0xF0)
                obj->scrollX[layer] = obj->pixelW[layer] - 0xF0;
            if (obj->scrollY[layer] < 0)
                obj->scrollY[layer] = 0;
            else if (obj->scrollY[layer] > obj->pixelH[layer] - 0xA0)
                obj->scrollY[layer] = obj->pixelH[layer] - 0xA0;
            obj->screenX[layer] = obj->scrollX[layer];
            obj->screenY[layer] = obj->scrollY[layer];
        }
        else
        {
            obj->scrollX[layer] = obj->startX;
            obj->scrollY[layer] = obj->startY;
            obj->screenX[layer] = obj->startX;
            obj->screenY[layer] = obj->startY;
        }
        obj->stepX[layer] = 0;
        obj->stepY[layer] = 0;
    }
    REG_BUF_BG1HOFS = obj->screenX[0] & 0x1FF;
    REG_BUF_BG2HOFS = obj->screenX[1] & 0x1FF;
    REG_BUF_BG3HOFS = obj->screenX[2] & 0x1FF;
    REG_BUF_BG1VOFS = obj->screenY[0] & 0xFF;
    REG_BUF_BG2VOFS = obj->screenY[1] & 0xFF;
    REG_BUF_BG3VOFS = obj->screenY[2] & 0xFF;
    field_map_draw_layers(obj);
    obj->bgDirty = 1;
}

/*
 * Constructor of the map loader task (class gMapPictureClass; map_picture_destroy is its
 * destructor). Inserts the task, starts the loading phase at -5 (see map_picture_step), keeps the
 * area index and the extra argument, allocates and clears its three buffers (0x3000 bytes at
 * obj + 0x68, 0x6000 for the tileset graphics at +0x70, 0x200 for the palette at +0x78), copies
 * the area's gAreaEntryTable entry to gCurAreaEntry (bit 15 of the index is a flag) and zeroes
 * the layers' scroll positions at +0x4E..+0x64.
 */
struct MapPicture *map_picture_init(struct MapPicture *obj, u8 prio, const u8 *tag, u16 areaIndex,
                                             u16 extra)
{
    u32 zero;

    task_insert((struct Task *)obj, prio, tag);
    obj->task.vtable = gMapPictureClass;
    obj->phase = -5;
    obj->selector = areaIndex;
    obj->startX = 0;
    obj->startY = 0;
    obj->palette = extra;
    obj->bgBuf = heap_alloc(0x3000, 1, gHeapTagMapPictureBg, 0);
    obj->tileBuf = heap_alloc(0x6000, 1, gHeapTagMapPictureTiles, 0);
    obj->paletteBuf = heap_alloc(0x200, 1, gHeapTagMapPicturePalette, 0);
    /* fill each buffer with zero words (cpu_fast_set: bit 24 = fill, low bits = word count) */
    zero = 0;
    cpu_fast_set(&zero, obj->bgBuf, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tileBuf, CPU_SET_SRC_FIXED | 0x6000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->paletteBuf, CPU_SET_SRC_FIXED | 0x200 / 4);
    gCurAreaEntry = *&gAreaEntryTable[obj->selector & 0x7FFF];
    obj->scrollX[2] = 0;
    obj->scrollX[1] = 0;
    obj->scrollX[0] = 0;
    obj->scrollY[2] = 0;
    obj->scrollY[1] = 0;
    obj->scrollY[0] = 0;
    obj->screenX[2] = 0;
    obj->screenX[1] = 0;
    obj->screenX[0] = 0;
    obj->screenY[2] = 0;
    obj->screenY[1] = 0;
    obj->screenY[0] = 0;
    return obj;
}

/*
 * One step of the map loader's loading phases (the u16 at obj + 0x1C counts up from -5 to 0):
 * -5 copies the area's palette block and requests part 0 of the tileset's graphics into the
 * buffer at obj + 0x70; -4 and -3 wait for the previous copy, then request parts 1 and 2 to
 * +0x2000 and +0x4000; -2 waits for the last one; -1 rebuilds the map's tiles.
 */
void map_picture_step(struct MapPicture *obj)
{
    const u8 *gfx = gMapTilesets;
    const u32 *offsets = (const u32 *)gfx;
    u32 tileset = gCurAreaEntry.tileset;
    u32 zero;
    u32 state;

    switch ((s16)(obj->phase + 5))
    {
    case 0:
        map_picture_load_palettes(obj);
        zero = 0;
        gTileUnpackJob.state = zero;
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4]], obj->tileBuf);
        }
        obj->phase++;
        break;
    case 1:
        state = gTileUnpackJob.state;
        if (state != 0)
            break;
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 1]], obj->tileBuf + 0x2000);
        }
        obj->phase++;
        break;
    case 2:
        state = gTileUnpackJob.state;
        if (state != 0)
            break;
        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 2]], obj->tileBuf + 0x4000);
        }
        obj->phase++;
        break;
    case 3:
        if (gTileUnpackJob.state != 0)
            break;
        obj->phase++;
        break;
    case 4:
        map_picture_draw(obj);
        obj->phase++;
        break;
    }
}

/* Redraws the on-screen tiles of each track layer: the 17x13 metatile window around the layer's
 * scroll position, trimmed at the top, left, right and bottom edges of the map, through
 * map_picture_draw_metatile. Layers without a layout are skipped. */
void map_picture_draw_layers(struct MapPicture *obj)
{
    u16 layer;
    u16 stride;
    int rows;
    u16 cols;
    s16 firstCol;
    s16 firstRow;
    s16 col;
    s16 row;

    for (layer = 0; layer < 3; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] == NO_LAYOUT)
            continue;
        stride = obj->stride[layer];
        firstCol = (obj->scrollX[layer] >> 4) - 1;
        firstRow = (obj->scrollY[layer] >> 4) - 1;
        cols = 17;
        rows = 13;
        if ((obj->scrollX[layer] >> 4) == 0)
        {
            cols = 16;
            firstCol++;
        }
        if ((obj->scrollX[layer] >> 4) + 15 > obj->mapCols[layer])
            cols--;
        if ((obj->scrollY[layer] >> 4) == 0)
        {
            rows = 12;
            firstRow++;
        }
        if ((obj->scrollY[layer] >> 4) + 10 > obj->mapRows[layer])
            cols--;
        for (row = 0; row < rows; row++)
        {
            for (col = 0; col < cols; col++)
            {
                map_picture_draw_metatile(obj, layer, col + firstCol, row + firstRow,
                                  obj->tilemap[(row + firstRow) * stride + (layer << 11) + col + firstCol]);
            }
        }
    }
}

/* Draws one metatile (four tiles, 2x2) into the layer's top and bottom tile rows at window cell (col, row),
 * with the object's palette in bits 12-15 of each tile. */
void map_picture_draw_metatile(struct MapPicture *obj, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = obj->metatiles;
    s16 x;
    s16 y;
    u16 top;
    u16 bottom;
    u16 palette;

    x = col & 0xF;
    y = row & 0xF;
    top = layer * 0x400 + y * 0x40 + x * 2;
    bottom = layer * 0x400 + (y * 2 + 1) * 0x20 + x * 2;
    palette = obj->palette << 12;
    obj->bgBuf[top] = palette + metatiles[tile][0];
    obj->bgBuf[top + 1] = palette + metatiles[tile][1];
    obj->bgBuf[bottom] = palette + metatiles[tile][2];
    obj->bgBuf[bottom + 1] = palette + metatiles[tile][3];
}

/* Fills the track map for the three background layers from the layouts chosen by the
 * selector: each layout gives its size in 15x10-tile blocks and its tiles as 2-bit-extended
 * groups of four. A layer with no layout copies the sizes of layer 2. */
void map_picture_load_layouts(struct MapPicture *obj)
{
    const u8 *layouts = gMapLayouts;
    u16 layer;

    for (layer = 0; layer <= 2; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] != NO_LAYOUT)
        {
            const u8 *layout =
                layouts + ((const u32 *)gMapLayouts)[gMapLayoutSets[obj->selector].layers[2 - layer]];
            u16 row;

            LOAD_MAP_LAYOUT(obj, layer, layout, row);
        }
    }
    SIZE_EMPTY_MAP_LAYERS(obj, layer);
}

/* Copies the two metatile layers of the current map (its gMapMetatilePairs pair, looked up by gCurAreaEntry.metatileSet)
 * into the object's tilemap buffer: layer 1 at the start, layer 2 in the second 0x800 halfwords. */
void map_picture_load_metatiles(struct MapPicture *obj, u32 unused)
{
    u16 i;
    u8 mapId;
    const u8 *setBase;
    const u32 *setOffsets;
    const u16 *layer;

    setBase = (const u8 *)gMapMetatileSets;
    setOffsets = gMapMetatileSets;
    mapId = gCurAreaEntry.metatileSet;
    layer = (const u16 *)(setBase + setOffsets[gMapMetatilePairs[mapId].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = layer[i];
    }
    layer = (const u16 *)(setBase + setOffsets[gMapMetatilePairs[mapId].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = layer[i];
    }
}

extern const u8 gMapPalettes[];
extern const u8 gMapPalettesGbp[];
extern const u8 gMapPaletteNumbers[];

/* Copies the current map's BG palette set into the 0x78-byte buffer that obj points to at obj+0x78:
 * gMapPalettesGbp on a Game Boy Player, else gMapPalettes. The set starts with a table of offsets, and the
 * entry is picked by gMapPaletteNumbers[the current area entry's palette byte]. */
void map_picture_load_palettes(struct MapPicture *obj)
{
    const u8 *palettes;
    const u32 *offsets;

    if (gSys.gbPlayer == 1)
    {
        palettes = gMapPalettesGbp;
        offsets = (const u32 *)gMapPalettesGbp;
    }
    else
    {
        palettes = gMapPalettes;
        offsets = (const u32 *)gMapPalettes;
    }
    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gCurAreaEntry.palette]], obj->paletteBuf, 0x1E0);
}

/* Rebuilds the map's track and metatile tile buffers: allocates both, clears them to zero, sets up the
 * track layouts, copies the map layers and redraws the track tiles, then frees the two buffers again. */
void map_picture_draw(struct MapPicture *obj)
{
    u32 zero;

    STORE_NEW(obj->tilemap, heap_alloc(0x3000, 1, gHeapTagMapPictureTilemap, 0));
    STORE_NEW(obj->metatiles, heap_alloc(0x2800, 1, gHeapTagMapPictureMetatiles, 0));
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, CPU_SET_SRC_FIXED | 0x2800 / 4);
    map_picture_load_layouts(obj);
    map_picture_load_metatiles(obj, 0);
    map_picture_draw_layers(obj);
    if (obj->metatiles != NULL)
    {
        heap_free_a(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_free_a(obj->tilemap);
    }
}

/* Destructor of the map loader task (see map_picture_init): clears its class, frees the
   palette (+0x78), tileset graphics (+0x70) and layer buffer (+0x68) if they were allocated, and
   removes the task from the task list. kind is the list kind task_remove takes. */
void map_picture_destroy(struct MapPicture *obj, u32 kind)
{
    obj->task.vtable = gMapPictureClass;
    if (obj->paletteBuf != NULL)
    {
        heap_free_a(obj->paletteBuf);
    }
    if (obj->tileBuf != NULL)
    {
        heap_free_a(obj->tileBuf);
    }
    if (obj->bgBuf != NULL)
    {
        heap_free_a(obj->bgBuf);
    }
    task_remove((struct Task *)obj, kind);
}

/* Returns the layout of the gAreaEntryTable entry for area index `areaIdx`; the flag bit of the index is not
 * masked here. */
u8 area_get_layout(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].layout;
}

/* Returns the `area` byte of the gAreaEntryTable entry `idx` (`unused` is the callers' extra argument,
 * ignored). */
u8 area_get_area(u32 unused, u16 idx)
{
    return gAreaEntryTable[idx].area;
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx (the map's index, flag bit
 * cleared) into the IWRAM copy gAreaLayerCfg, which the map code reads for the area's settings. */
void field_map_load_area(struct FieldMap *obj, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* The exits of a room */
struct RoomExit *room_get_exits(u16 index)
{
    return gRoomExits[index];
}

/* Counts the gAreaEntryTable entries before the terminator: an entry whose first two bytes are both 0xFF. */
u16 area_count_entries(void)
{
    u32 count = 0;
    const struct AreaEntry *entry = gAreaEntryTable;

    while (entry->area != 0xFF && entry->layout != 0xFF)
    {
        entry++;
        count++;
    }
    return count;
}

/* Copies the scroll values of the object (+0x5A..+0x64) into the scroll shadows that are written to the BG
 * registers each frame: the three x values masked to 9 bits and the three y values as bytes. */
void field_map_write_scroll(struct FieldMap *obj)
{
    REG_BUF_BG1HOFS = 0x1FF & obj->screenX[0];
    REG_BUF_BG2HOFS = 0x1FF & obj->screenX[1];
    REG_BUF_BG3HOFS = 0x1FF & obj->screenX[2];
    REG_BUF_BG1VOFS = obj->screenY[0] & 0xFF;
    REG_BUF_BG2VOFS = obj->screenY[1] & 0xFF;
    REG_BUF_BG3VOFS = obj->screenY[2] & 0xFF;
}

/* Copies the current area's palette block into the shadow palette: palette set B on a Game
   Boy Player, otherwise A. The block is found through the ROM block
   table by the area's byte 5. Then all BG palettes but the last are marked for upload. */
void field_map_load_palettes(struct FieldMap *obj)
{
    const u8 *palettes;
    const u32 *offsets;

    if (gSys.gbPlayer == 1)
    {
        palettes = gMapPalettesGbp;
        offsets = (const u32 *)gMapPalettesGbp;
    }
    else
    {
        palettes = gMapPalettes;
        offsets = (const u32 *)gMapPalettes;
    }
    CpuFastCopy(palettes + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]], BG_PALETTE(0), 0x1E0);
    gSys.bgPalDirty = 0x7FFF;
}

/* Reloads a map object after a map change: writes its scroll shadows, loads the layout and the
 * tilemap layers (mode 0), recalculates its scaled position, then redraws the map columns. */
void field_map_load_layers(struct FieldMap *obj)
{
    field_map_write_scroll(obj);
    field_map_load_layouts(obj);
    field_map_load_metatiles(obj, 0);
    field_map_place_layers(obj);
    field_map_draw_layers(obj);
}

/* Copies the collision grid chosen by obj's column entry (index at +0x1E) into obj's tile buffer (+0x9C),
 * one row at a time: width at +0x26, height at +0x28. */
void field_map_load_grid(struct FieldMap *obj)
{
    const u8 *grids = gCollisionGrids;
    const u8 *src;
    s32 row;
    s32 col;

    src = ARCHIVE_ENTRY(grids, gMapLayoutSets[obj->selector].grid);
    for (row = 0; row < obj->gridRows; row++)
    {
        for (col = 0; col < obj->gridCols; col++)
        {
            obj->grid[row * obj->gridCols + col] = src[row * obj->gridCols + col];
        }
    }
}

extern const struct MapTile *const gMapGridTiles[];

/* Copies the map's 256-entry pointer list from ROM into the object's list at +0xA0 (read by
   field_map_get_grid_tile). The ROM block is gMapGridTiles entry gAreaLayerCfg.collisionTiles, the current area's. */
void field_map_load_grid_tiles(struct FieldMap *obj)
{
    s32 i;
    u8 tileSet = gAreaLayerCfg.collisionTiles;
    const struct MapTile *src = gMapGridTiles[tileSet];

    for (i = 0; i < 0x100; i++)
        obj->gridTiles[i] = src[i];
}

/* Copies the track's entry from the two u16 tables at obj+0x36 and obj+0x3C into outA and outB. */
void field_map_get_layer_size(struct FieldMap *obj, u16 track, u16 *outA, u16 *outB)
{
    *outA = obj->pixelW[track];
    *outB = obj->pixelH[track];
}

/* Returns the address of entry idx (4-byte pointers) of the list at obj+0xA0. */
struct MapTile *field_map_get_grid_tile(struct FieldMap *obj, u8 idx)
{
    return &obj->gridTiles[idx];
}

/* Returns the table entry for the map cell at (x, y): cells are read from the map's cell buffer
   (+0x9C), and the cell's tile id picks the entry. Cells outside the map width (+0x46) and height
   (+0x4C) return gMapTileOutside. */
struct MapTile *field_map_tile_at(struct FieldMap *map, s16 x, s16 y)
{
    u16 cellIndex;

    if (x < 0 || x >= map->mapCols[2] || y < 0 || y >= map->mapRows[2])
    {
        return gMapTileOutside;
    }
    cellIndex = x + y * map->gridCols;
    return field_map_get_grid_tile(map, map->grid[cellIndex]);
}

/* Returns the tile byte of map cell (x, y): the cell grid at map+0x9C, rows as wide as map+0x26. */
u8 field_map_tile_number_at(struct FieldMap *map, s16 x, s16 y)
{
    u16 cellIndex = x + y * map->gridCols;
    return map->grid[cellIndex];
}

/* Reads one track's entry from the two u16 tables at obj+0x4E and obj+0x54 into *outA and *outB. */
void field_map_get_layer_scroll(struct FieldMap *obj, u16 track, u16 *outA, u16 *outB)
{
    *outA = obj->scrollX[track];
    *outB = obj->scrollY[track];
}

/* Clears the first 32 KiB of VRAM (BG character block 0) for a map object: cancels its pending DMA
 * into that block, frees its VRAM staging buffer at +0xA4 if it has one, then zero-fills the block. */
void field_map_clear_vram(struct FieldMap *obj)
{
    dma_cancel_request(VRAM);
    if (obj->tileBuf != NULL)
    {
        heap_free_a(obj->tileBuf);
    }
    CpuFastFill(0, (void *)VRAM, 0x8000);
}

/* Empty destroy hook: nothing to free for this object type. */
void ring_wipe_task_nop(void)
{
}

/* Destructor of struct RingWipeTask. */
void ring_wipe_task_destroy(struct RingWipeTask *obj, u32 kind)
{
    obj->task.vtable = gRingWipeTaskClass;
    ring_wipe_destroy(&obj->wipe, 2);
    task_remove(&obj->task, kind);
}

/* Constructor of struct RingWipeTask. */
struct RingWipeTask *ring_wipe_task_init(struct RingWipeTask *obj, u8 kind, const u8 *tag)
{
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gRingWipeTaskClass;
    ring_wipe_init(&obj->wipe);
    return obj;
}

extern const u8 gHeapTagBattleBgMap[];
extern const u8 gHeapTagBattleBgTilemap[];
extern const u8 gHeapTagBattleBgMetatiles[];
extern const u8 gHeapTagBattleBgTiles[];
extern const u16 gBattleBgPriorities[];

/* Sets up a map object from its selector's gBattleBgs entry: its tilemap, chunk, metatile and graphics
 * buffers (allocated and cleared), its base position, and its scale and wave step (waveFlags bits
 * 4-5: 0 gives 4, 1 gives 1, 2 gives 2, 3 gives 8; bits 0-1 make Y or X 4 instead). Its two BG
 * control registers get the shadow bits for the screens in bgBits. */
struct BattleMap *battle_bg_init(struct BattleMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x,
                                       s16 y, void *spriteCtx)
{
    u32 zero;
    u8 bgIndex0;
    u8 bgIndex1;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gBattleMapClass;
    obj->spriteCtx = spriteCtx;
    obj->bgBuf = heap_alloc(0x2000, 1, gHeapTagBattleBgMap, 0);
    obj->tilemap = heap_alloc(0x800, 1, gHeapTagBattleBgTilemap, 0);
    obj->metatiles = heap_alloc(0x800, 1, gHeapTagBattleBgMetatiles, 0);
    obj->tileBuf = heap_alloc(0x2000, 1, gHeapTagBattleBgTiles, 0);
    zero = 0;
    cpu_fast_set(&zero, obj->bgBuf, CPU_SET_SRC_FIXED | 0x2000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, CPU_SET_SRC_FIXED | 0x800 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, CPU_SET_SRC_FIXED | 0x800 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tileBuf, CPU_SET_SRC_FIXED | 0x2000 / 4);
    obj->phase = -4;
    obj->selector = selector;
    obj->groundX = x;
    obj->groundY = y;
    obj->moveY = 0;
    obj->moveX = 0;
    obj->baseX = (gBattleBgs[obj->selector].origin >> 4) << 5;
    obj->baseY = (gBattleBgs[obj->selector].origin & 0xF) << 4;
    switch (gBattleBgs[obj->selector].waveFlags & 0x30)
    {
    case 0:
        obj->scaleX = 4;
        obj->scaleY = 4;
        obj->driftRate = 4;
        break;
    case 0x10:
        obj->scaleX = 1;
        obj->scaleY = 1;
        obj->driftRate = 1;
        break;
    case 0x20:
        obj->scaleX = 2;
        obj->scaleY = 2;
        obj->driftRate = 2;
        break;
    case 0x30:
        obj->scaleX = 8;
        obj->scaleY = 8;
        obj->driftRate = 8;
        break;
    }
    if ((gBattleBgs[obj->selector].waveFlags & 3) == 1)
        obj->scaleY = 4;
    else if ((gBattleBgs[obj->selector].waveFlags & 3) == 2)
        obj->scaleX = 4;
    obj->driftPhase = 0;
    obj->backX = (((s16)obj->groundX * obj->scaleX) >> 2) + obj->baseX;
    obj->backY = (((s16)obj->groundY * obj->scaleY) >> 2) + obj->baseY;
    bgIndex0 = gBattleBgs[obj->selector].bgBits >> 4;
    bgIndex1 = gBattleBgs[obj->selector].bgBits & 0xF;
    REG_BUF_BG0CNT = gBattleBgPriorities[bgIndex0] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
    REG_BUF_BG1CNT = gBattleBgPriorities[bgIndex1] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));
    return obj;
}

extern const u8 gBattleBgTilesets[];

/* per gBattleBgs animIndex: the two parts of its graphics in gBattleBgTilesets */
struct AnimGfxParts
{
    u8 part0;
    u8 part1;
    u8 filler2[2];
};
extern const struct AnimGfxParts gBattleBgTilesetParts[];

/* Map loader object, one step per frame. The first phases DMA the object's graphics into VRAM
 * through gTileUnpackJob (part0 of the animation's graphics, then part1), wait
 * for each transfer to finish, and set up its sprites and animation (phase -1). After that it
 * moves: the impulse is added to the acceleration, and the position follows either the wave
 * table (waveFlags bit 7) or acceleration times scale. Then the animation and the scroll are
 * updated. */
void battle_bg_step(struct BattleMap *obj)
{
    const u32 *offsets;
    u8 animIndex;
    u32 part;

    offsets = (const u32 *)gBattleBgTilesets;
    animIndex = gBattleBgs[obj->selector].animIndex;
    switch (obj->phase)
    {
    case -4:
        gTileUnpackJob.state = 0;
        part = gBattleBgTilesetParts[animIndex].part0;
        part = offsets[part];
        UNPACK_TILES(gBattleBgTilesets + part, obj->tileBuf);
        obj->phase++;
        break;
    case -3:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(obj->tileBuf, (void *)0x06000000, 0x2000);
        obj->phase++;
        gTileUnpackJob.state = 0;
        part = gBattleBgTilesetParts[animIndex].part1;
        part = offsets[part];
        UNPACK_TILES(gBattleBgTilesets + part, obj->tileBuf);
        break;
    case -2:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(obj->tileBuf, (void *)0x06002000, 0x2000);
        obj->phase++;
        break;
    case -1:
        battle_bg_draw(obj);
        battle_bg_start_palette_anims(obj);
        battle_bg_load_tile_anims(obj);
        obj->phase++;
        break;
    default:
        if (obj->moveX != 0 || obj->moveY != 0)
        {
            obj->groundX += obj->moveX;
            obj->groundY += obj->moveY;
        }
        if (gBattleBgs[obj->selector].waveFlags & 0x80)
        {
            obj->driftPhase += obj->driftRate;
            obj->backX +=
                gDriftX[gBattleBgs[obj->selector].waveFlags & 7] * (obj->driftPhase >> 2) + obj->moveX;
            obj->backY +=
                gDriftY[gBattleBgs[obj->selector].waveFlags & 7] * (obj->driftPhase >> 2) + obj->moveY;
            obj->driftPhase &= 3;
        }
        else
        {
            obj->backX = (((s16)obj->groundX * obj->scaleX) >> 2) + obj->baseX;
            obj->backY = (((s16)obj->groundY * obj->scaleY) >> 2) + obj->baseY;
        }
        obj->moveY = 0;
        obj->moveX = 0;
        battle_bg_step_tile_anims(obj);
        battle_bg_write_scroll(obj);
        break;
    }
}

/* Shows a map object's screen: writes its BG0/BG1 scroll (x at obj + 0x30/0x32, masked to 0-511;
 * y at obj + 0x34/0x36, masked to 0-255) to the IO register shadows at 0x02000010, loads and blits
 * its chunks and metatiles, copies 0x2000 bytes of tile graphics (obj + 0x38) to VRAM 0x0600D000,
 * then loads the 8 palettes of its gBattleBgs entry into the palette buffer (from gBattleBgPalettesGbp
 * on a Game Boy Player, else gBattleBgPalettes) and marks them all to upload. */
void battle_bg_draw(struct BattleMap *obj)
{
    const u8 *palettes;
    const u32 *offsets;

    REG_BUF_BG0HOFS = 0x1FF & obj->backX;
    REG_BUF_BG1HOFS = 0x1FF & obj->groundX;
    REG_BUF_BG0VOFS = 0xFF & obj->backY;
    REG_BUF_BG1VOFS = 0xFF & obj->groundY;
    battle_bg_load_layouts(obj);
    battle_bg_load_metatiles(obj);
    battle_bg_draw_layers(obj);
    dma_copy_or_queue(obj->bgBuf, (void *)0x0600D000, 0x2000, 0x20, 0);
    if (gSys.gbPlayer == 1)
    {
        palettes = gBattleBgPalettesGbp;
        offsets = (const u32 *)gBattleBgPalettesGbp;
    }
    else
    {
        palettes = gBattleBgPalettes;
        offsets = (const u32 *)gBattleBgPalettes;
    }
    /* each palette set starts with a table of offsets from its start */
    CpuFastCopy(palettes + offsets[gBattleBgPaletteNumbers[gBattleBgs[obj->selector].chunkIndex0]], BG_PALETTE(0),
                0x100);
    gSys.bgPalDirty = 0x7FFF;
}

extern const u32 gMapAnimTiles[];
extern const u32 gBattleBgMetatileSets[];

/* One sprite of a map's sprite list (gMapPaletteAnims): up to 4, the last one has SPRITE_ENTRY_LAST. */
struct MapSpriteEntry
{
    u8 flags; /* SPRITE_ENTRY_* */
    u8 arg;   /* passed to sprite_alloc as 0x5000 | arg */
    u16 unk2;
};

#define SPRITE_ENTRY_SKIP 0x40 /* the sprite isn't made with the map (field_map_start_palette_anim does it) */
#define SPRITE_ENTRY_LAST 0x80 /* last entry of the list */

extern const struct MapSpriteEntry *const gMapPaletteAnims[];

/* The scroll position (x, y) of the layer that waves on each of the 160 scanlines */
extern u16 *gWaveLines;
extern u16 *gWaveLinesShown; /* the copy the HBlank DMA reads */
extern const u8 gHeapTagWaveLines[];
extern const u8 gHeapTagWaveLinesShown[];

extern const struct BgSlotEntry gMapWaves[];

extern const struct MapAnimEntry *const gMapTileAnims[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];

/* One frame of a tile animation in ROM (battle_bg_load_rect_anims). */
struct MapTileAnimFrameDef
{
    u8 duration; /* bit 7: last frame */
    u8 filler1[3];
    u16 *rect0;
    u16 *rect1;
};

/* One tile animation of a map's list in ROM: up to 4, the last one has bit 7 of flags set. */
struct MapTileAnimDef
{
    u8 flags;
    u8 filler1[3];
    const struct MapTileAnimFrameDef *frames;
};

/* The maps' tile animation lists, picked by gBattleBgs[selector].filler4 (NULL: none). */
extern const struct MapTileAnimDef *const gBattleBgRectAnims[];

/* gMapBlendAnims[gAreaLayerCfg.blendAnim]: the map's alpha-blend animation (field_map_load_blend_anim). */
struct MapBlendEntry
{
    u16 target1 : 6; /* BLDCNT first-target layers */
    u16 target2 : 6; /* BLDCNT second-target layers */
    u16 mode : 4;    /* a BLEND_ANIM_* mode */
    u16 filler2;
    struct BlendKeyframe *keys; /* NULL: the map has none */
};
extern struct MapBlendEntry gMapBlendAnims[];

extern const u32 gBattleBgLayouts[];

/* Fills the map loader's chunk buffer for both layers (32 x 16 cells per layer). Each layer copies the
   grid of the chunk the map's chunk set gives it (gBattleBgLayoutSets); a layer with no chunk (0xFFFF) is cleared. */
void battle_bg_load_layouts(struct BattleMap *loader)
{
    u8 *chunkGrids;
    u8 chunkSet;
    u16 layer;
    u16 row;
    u16 col;

    chunkGrids = (u8 *)gBattleBgLayouts;
    chunkSet = gBattleBgs[loader->selector].chunkSet;
    for (layer = 0; layer <= 1; layer++)
    {
        u16 chunk = gBattleBgLayoutSets[chunkSet][layer];

        if (chunk != 0xFFFF)
        {
            u8 *grid = chunkGrids + gBattleBgLayouts[chunk];

            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    loader->tilemap[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
                }
            }
        }
        else
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    loader->tilemap[(row << 5) + ((layer << 9) + col)] = 0;
                }
            }
        }
    }
}

void battle_bg_draw_layers(struct BattleMap *obj)
{
    u8 set;
    u16 layer;
    u16 row;
    u16 col;

    set = gBattleBgs[obj->selector].chunkSet;
    for (layer = 0; layer < 2; layer++)
    {
        if (gBattleBgLayoutSets[set][layer] != NO_LAYOUT)
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    battle_bg_draw_metatile(obj, layer, col, row, obj->tilemap[(row << 5) + (layer << 9) + col]);
                }
            }
        }
    }
}

/* Writes metatile `tile` (low 10 bits; four 8x8 tile entries) at metatile column `col`, row `row` of BG
   layer `layer`'s 64x32 tilemap buffer: the top two entries on one tile row, the bottom two on the next.
   Columns 16-31 land in the right-hand 32x32 screen (+0x400 entries). */
void battle_bg_draw_metatile(struct BattleMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4];
    u16 top;
    u16 bottom;

    tile &= 0x3FF;
    metatiles = map->metatiles;

    FIND_METATILE(top, bottom, layer, col, row);
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

/* Copies the metatile set picked by the object's selector (gBattleBgs's metatileIndex, then
   gBattleBgMetatilePairs's set id) into obj->metatiles: 0x400 halfwords. */
void battle_bg_load_metatiles(struct BattleMap *obj)
{
    const u8 *sets = (const u8 *)gBattleBgMetatileSets;
    u8 metatileIndex = gBattleBgs[obj->selector].metatileIndex;
    const u16 *src = (const u16 *)(sets + gBattleBgMetatileSets[gBattleBgMetatilePairs[metatileIndex][0]]);
    u16 i;

    for (i = 0; i < 0x400; i++)
        obj->metatiles[0][i] = src[i];
}

/* Sets the one-off push (impulse) added to the object's X and Y motion. */
void battle_bg_move(struct BattleMap *obj, s32 x, s32 y)
{
    obj->moveX = x;
    obj->moveY = y;
}

/* Writes the object's scroll to the BG scroll shadows: BG0 x and y from posX and posY (masked to 0-511 and
 * 0-255), BG1 x and y from accX and accY. */
void battle_bg_write_scroll(struct BattleMap *obj)
{
    REG_BUF_BG0HOFS = obj->backX & 0x1FF;
    REG_BUF_BG1HOFS = obj->groundX & 0x1FF;
    REG_BUF_BG0VOFS = obj->backY & 0xFF;
    REG_BUF_BG1VOFS = obj->groundY & 0xFF;
}

/* Tears down a map object: detaches its descriptor, cancels its pending VRAM DMA, frees its
   buffers and removes it from the task list under the given kind. */
void battle_bg_destroy(struct BattleMap *obj, u32 kind)
{
    obj->task.vtable = gBattleMapClass;
    dma_cancel_request(0x06000000);
    if (obj->tileBuf != NULL)
        heap_free_a(obj->tileBuf);
    if (obj->metatiles != NULL)
        heap_free_a(obj->metatiles);
    if (obj->tilemap != NULL)
        heap_free_a(obj->tilemap);
    if (obj->bgBuf != NULL)
        heap_free_a(obj->bgBuf);
    task_remove(&obj->task, kind);
}

// Loads the map's tile animations into its 4 animation slots from the ROM list picked by the
// selector: every slot is cleared first, then each list entry (up to the one with bit 7 of flags)
// fills its slot with its frame durations and tile rects, and starts it at its first frame.
void battle_bg_load_rect_anims(struct BattleMap *obj)
{
    u8 listIndex = gBattleBgs[obj->selector].filler4;
    const struct MapTileAnimDef *list = gBattleBgRectAnims[listIndex];
    const struct MapTileAnimFrameDef *frames;
    u16 i;
    u16 frame;

    for (i = 0; i <= 3; i++)
    {
        obj->tileAnims[i].active = 0;
        obj->tileAnims[i].type = 0;
        obj->tileAnims[i].frame = 0;
        obj->tileAnims[i].timer = 0;
    }
    if (list != NULL)
    {
        i = 0;
        do
        {
            obj->tileAnims[i].active = 0x80;
            obj->tileAnims[i].type = list[i].flags & 0x7F;
            obj->tileAnims[i].frame = 0;
            frames = list[i].frames;
            frame = 0;
            do
            {
                obj->tileAnims[i].durations[frame] = frames[frame].duration & 0x7F;
                obj->tileAnims[i].rects0[frame] = frames[frame].rect0;
                obj->tileAnims[i].rects1[frame] = frames[frame].rect1;
            } while (!(frames[frame++].duration & 0x80));
            obj->tileAnims[i].frameCount = frame;
            obj->tileAnims[i].timer = obj->tileAnims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

/* Advances the map's 4 tile animations by one frame. An active animation whose timer runs out moves to its
   next frame (wrapping at frameCount), blits that frame's rectangles onto layers 0 and 1 and reloads its
   timer. The tilemap goes to VRAM once if any animation changed. */
void battle_bg_step_rect_anims(struct BattleMap *obj)
{
    u8 changed = 0;
    u8 slot;
    u8 frame;

    for (slot = 0; slot <= 3; slot++)
    {
        if (obj->tileAnims[slot].active != 0)
        {
            if (--obj->tileAnims[slot].timer == 0)
            {
                obj->tileAnims[slot].frame++;
                if (obj->tileAnims[slot].frame >= obj->tileAnims[slot].frameCount)
                    obj->tileAnims[slot].frame = 0;
                frame = obj->tileAnims[slot].frame;
                obj->tileAnims[slot].timer = obj->tileAnims[slot].durations[frame];
                if (obj->tileAnims[slot].rects0[frame] != NULL)
                    battle_bg_put_rect(obj, 0, obj->tileAnims[slot].rects0[frame]);
                if (obj->tileAnims[slot].rects1[frame] != NULL)
                    battle_bg_put_rect(obj, 1, obj->tileAnims[slot].rects1[frame]);
                changed++;
            }
        }
    }
    if (changed)
        dma_copy_or_queue(obj->bgBuf, (void *)0x0600D000, 0x2000, 0x20, 0);
}

void battle_bg_put_rect(struct BattleMap *const obj, u16 layer, u16 *rect)
{
    u32 x = rect[0] >> 8;
    u32 y = rect[0] & 0xFF;
    u32 w = rect[1] >> 8;
    u32 h = rect[1] & 0xFF;
    u16 k = 2;
    u8 i;
    u8 j;

    for (i = 0; i < h; i++)
    {
        u16 off = x + ((layer << 9) + ((y + i) << 5));

        for (j = 0; j < w; j++)
        {
            if (rect[k] != 0)
            {
                obj->tilemap[off + j] = rect[k];
                battle_bg_draw_metatile(obj, layer, x + j, y + i, obj->tilemap[off + j]);
            }
            k++;
        }
    }
}

/* The tile animations of the three kinds of map objects work the same. */

/* One frame of an animation slot: shows the next frame (upload copies its tiles to VRAM) when the time of the
 * current one is over. */
#define UPDATE_MAP_ANIM(slot, map, upload)                                             \
    switch (slot.state & 0xF0)                                                         \
    {                                                                                  \
    case 0:                                                                            \
        break;                                                                         \
    case MAP_ANIM_WAITING:                                                             \
        if (--slot.timer == 0)                                                         \
            slot.state = (slot.state & 0xF) + MAP_ANIM_NEXT_FRAME;                     \
        break;                                                                         \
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
            slot.timer = slot.durations[slot.frame];                                   \
            upload(map, slot.vramTile, slot.tileCount, slot.tilesets[slot.frame]);     \
            break;                                                                     \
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
        for (i = 0; i <= 0xF; i++) \
        {                          \
            slot.tilesets[i] = 0;  \
            slot.durations[i] = 0; \
        }                          \
    }

/* Fills a slot from an entry of the map's list; i counts the frames, the first step goes to firstFrame + 1. */
#define START_MAP_ANIM(slot, entry, i, firstFrame)                         \
    {                                                                      \
        const struct MapAnimFrame *frames;                                 \
                                                                           \
        slot.state = entry.mode + MAP_ANIM_NEXT_FRAME;                     \
        slot.vramTile = entry.vramTile;                                    \
        slot.tileCount = entry.tileCount;                                  \
        frames = entry.frames;                                             \
        i = 0;                                                             \
        do                                                                 \
        {                                                                  \
            slot.tilesets[i] = frames[i].tileset;                          \
            slot.durations[i] = frames[i].duration & ~MAP_ANIM_FRAME_LAST; \
        } while (!(frames[i++].duration & MAP_ANIM_FRAME_LAST));           \
        slot.frameCount = i;                                               \
        slot.frame = firstFrame;                                           \
        slot.turns = 0;                                                    \
    }

void battle_bg_step_tile_anims(struct BattleMap *obj)
{
    u8 i;

    if (obj->animLock == 0)
    {
        for (i = 0; i < 0x10; i++)
            UPDATE_MAP_ANIM(obj->anim[i], obj, battle_bg_upload_tiles);
    }
}

/* Clears the map's 16 tile animation slots, then loads the slots of the map's animation list
 * (gMapTileAnims, chosen by the selector's entry): each entry sets its slot's state, value,
 * sub-index and per-frame tile and timer lists. The list ends at the entry with bit 7 set. */
void battle_bg_load_tile_anims(struct BattleMap *obj)
{
    u8 last;
    u8 slot;
    u8 tile;
    const struct MapAnimEntry *anims;

    obj->animLock = 0;
    for (slot = 0; slot <= 0xF; slot++)
    {
        CLEAR_MAP_ANIM(obj->anim[slot], tile);
    }
    anims = gMapTileAnims[gBattleBgs[obj->selector].filler4];
    if (anims != NULL)
    {
        slot = 0;
        do
        {
            u8 flags = anims[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                obj->anim[slot].state = 0;
            }
            else
            {
                START_MAP_ANIM(obj->anim[slot], anims[slot], tile, 0);
            }
            last = anims[slot++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Frees obj's 4 map sprite slots (0xFF), then, when it has a sprite context, allocates a sprite for
 * each entry of the map's sprite list (gMapPaletteAnims, picked by the selector's spriteIndex) that
 * isn't marked SPRITE_ENTRY_SKIP, up to the entry marked SPRITE_ENTRY_LAST. */
void battle_bg_start_palette_anims(struct BattleMap *obj)
{
    u8 i;

    for (i = 0; i < 4; i++)
        obj->spriteSlots[i] = 0xFF;

    if (obj->spriteCtx != NULL)
    {
        u8 listIndex = gBattleBgs[obj->selector].spriteIndex;
        const struct MapSpriteEntry *list = gMapPaletteAnims[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & SPRITE_ENTRY_SKIP))
                {
                    obj->spriteSlots[i] =
                        sprite_alloc(obj->spriteCtx, 0xFF, list[i].arg | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
                }
            } while (!(list[i++].flags & SPRITE_ENTRY_LAST));
        }
    }
}

/* Copies tileCount 4bpp tiles of the tileset at gMapAnimTiles[tileset] into BG character VRAM
 * (0x06000000) starting at tile tileSlot. The first argument is unused (callers pass the object). */
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gMapAnimTiles + gMapAnimTiles[tileset],
                      (void *)(0x06000000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

void field_map_step_tile_anims(struct FieldMap *obj)
{
    u8 i;

    for (i = 0; i < 0x10; i++)
        UPDATE_MAP_ANIM(obj->anim[i], obj, field_map_upload_tiles);
}

/* Clears the map's 16 tile animation slots, then loads the slots of the map's animation list
   (gMapTileAnims, chosen by gAreaLayerCfg.tileAnims): each entry sets its slot's state, value, sub-index
   and per-frame tile and timer lists. An entry with bit 6 set leaves its slot off, and the list ends
   at the entry with bit 7 set. */
void field_map_load_tile_anims(struct FieldMap *obj)
{
    u8 last;
    u8 i;
    u8 j;
    u8 listIndex;
    const struct MapAnimEntry *entries;

    for (i = 0; i <= 0xF; i++)
    {
        CLEAR_MAP_ANIM(obj->anim[i], j);
    }
    listIndex = gAreaLayerCfg.tileAnims;
    entries = gMapTileAnims[listIndex];
    if (entries != NULL)
    {
        i = 0;
        do
        {
            u8 flags = entries[i].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                obj->anim[i].state = 0;
            }
            else
            {
                START_MAP_ANIM(obj->anim[i], entries[i], j, 0xFF);
            }
            last = entries[i++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts map tile animation animId, an entry of the map's list gMapTileAnims[gAreaLayerCfg.tileAnims], in
   the first free one of the 16 animation slots (none free: nothing happens). Copies its frames
   (pairs of tile and offset; bit 15 of the offset marks the last) and rewinds the slot. The
   original tests the "can start" bit (flag bit 6) of list[slot], not of list[animId]; the same
   function is in this file (menu_map_start_tile_anim). */
void field_map_start_tile_anim(struct FieldMap *obj, u16 animId)
{
    u8 slot = 0;
    u8 count;

    while (obj->anim[slot].state != 0 && slot <= 0xF)
        slot++;

    if (slot <= 0xF)
    {
        u8 variant = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[variant];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                START_MAP_ANIM(obj->anim[slot], list[animId], count, 0);
            }
        }
    }
}

/*
 * Reapplies the map's earlier changes when the map loads: walks the current variant's Layer3Entry list
 * (gMapChanges, up to the entry with `last` bit 7) and calls field_map_make_change for each entry whose event
 * flag (LAYER3_FLAG_BASE + flags) is set. Entries with LAYER3_NO_FLAG are skipped.
 */
void field_map_repeat_changes(struct FieldMap *obj)
{
    const struct MapChange *list;
    u8 variant;
    u8 i;

    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        list = gMapChanges[variant].list;
        i = 0;
        do
        {
            if (list[i].flag != LAYER3_NO_FLAG)
            {
                u16 flag = list[i].flag;

                if (test_flag(gSaveData->roomFlags, NULL, LAYER3_FLAG_BASE + flag) == 1)
                    field_map_make_change(obj, i);
            }
        } while (!list[i++].last);
    }
}

/* Makes change index of the current map's list (gMapChanges): puts its tile rectangles on BG layers
   0-2 and layer 3, sets layer3Flag579 and layer3Flag599, and sets the change's event flag, so that
   field_map_repeat_changes makes it again whenever the map is loaded. */
void field_map_make_change(struct FieldMap *obj, u16 index)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;

        if (list[index].rects[0] != NULL)
            field_map_put_rect(obj, 0, list[index].rects[0]);
        if (list[index].rects[1] != NULL)
            field_map_put_rect(obj, 1, list[index].rects[1]);
        if (list[index].rects[2] != NULL)
            field_map_put_rect(obj, 2, list[index].rects[2]);
        if (list[index].gridRect != NULL)
            field_map_put_grid_rect(obj, list[index].gridRect);
        obj->bgDirty = 1;
        if (list[index].flag != LAYER3_NO_FLAG)
        {
            u16 flag = list[index].flag;

            set_flag(gSaveData->roomFlags, NULL, LAYER3_FLAG_BASE + flag, 1);
        }
        obj->changed = 1;
    }
}

/* Writes the w x h tile block at rect + 2 into layer `layer`'s tilemap at (x, y) (rect[0] = x << 8 | y,
 * rect[1] = w << 8 | h) and redraws each non-zero tile that lies inside the visible window
 * (metatile rows by - 1 .. by + 11, columns bx - 1 .. bx + 16). */
void field_map_put_rect(struct FieldMap *obj, u16 layer, u16 *rect)
{
    u16 x = rect[0] >> 8;
    u16 y = rect[0] & 0xFF;
    u16 w = rect[1] >> 8;
    u16 h = rect[1] & 0xFF;
    s16 by = obj->scrollY[layer] >> 4;
    s16 bx = obj->scrollX[layer] >> 4;
    u16 k = 2;
    u8 i;
    u8 j;
    for (i = 0; i < h; i++)
    {
        u16 off = x + ((layer << 11) + ((y + i) * obj->stride[layer]));
        for (j = 0; j < w; j++)
        {
            u16 tile = rect[k];
            if (tile != 0)
            {
                obj->tilemap[off + j] = tile;
                if (obj->tilemap[off + j] != 0 && (y + i) >= (by - 1) && (y + i) <= (by + 11) &&
                    (x + j) >= (bx - 1) && (x + j) <= (bx + 16))
                {
                    field_map_draw_metatile(obj, layer, x + j, y + i, obj->tilemap[off + j]);
                }
            }
            k++;
        }
    }
}

/* Resets the map's alpha-blend animation and loads the one its map entry gives, if any: the first keyframe
   goes into the BLDCNT (REG_BUF_BLDCNT) and BLDALPHA (REG_BUF_BLDALPHA) shadow registers. */
void field_map_load_blend_anim(struct FieldMap *obj)
{
    u8 index;

    obj->blendFlags = 0;
    obj->blendBounces = 0;
    obj->blendBldCnt = 0;
    obj->blendTimer = 0;
    obj->blendFrame = 0;
    obj->blendKeys = NULL;
    REG_BUF_BLDALPHA = 0;
    REG_BUF_BLDCNT = 0;
    index = gAreaLayerCfg.blendAnim;
    if (gMapBlendAnims[index].keys != NULL)
    {
        obj->blendFlags = gMapBlendAnims[index].mode + BLEND_ANIM_ACTIVE;
        obj->blendBldCnt = (gMapBlendAnims[index].target2 << 8) + 0x40 + gMapBlendAnims[index].target1;
        obj->blendKeys = gMapBlendAnims[index].keys;
        obj->blendTimer = obj->blendKeys[0].duration;
        REG_BUF_BLDALPHA = (obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva;
        REG_BUF_BLDCNT = obj->blendBldCnt;
    }
}

/*
 * Runs the map's alpha-blend animation once a frame: when the current keyframe's time is up, moves
 * to the next one (looping, or ping-ponging back and forth) and writes its EVA/EVB to the BLDALPHA
 * shadow (REG_BUF_BLDALPHA); the BLDCNT shadow (REG_BUF_BLDCNT) gets blendBldCnt every frame.
 */
void field_map_step_blend_anim(struct FieldMap *obj)
{
    if (obj->blendFlags & BLEND_ANIM_ACTIVE)
    {
        if (--obj->blendTimer == 0)
        {
            u8 mode = obj->blendFlags & BLEND_ANIM_MODE_MASK;

            if (mode == BLEND_ANIM_PINGPONG)
            {
                if (obj->blendBounces & 1)
                {
                    if (obj->blendFrame == 0)
                    {
                        obj->blendFrame++;
                        obj->blendBounces++;
                    }
                    else
                        obj->blendFrame--;
                }
                else if (obj->blendKeys[obj->blendFrame].last)
                {
                    obj->blendFrame--;
                    obj->blendBounces++;
                }
                else
                    obj->blendFrame++;
            }
            else if (mode == BLEND_ANIM_LOOP)
            {
                if (obj->blendKeys[obj->blendFrame].last)
                    obj->blendFrame = 0;
                else
                    obj->blendFrame++;
            }

            obj->blendTimer = obj->blendKeys[obj->blendFrame].duration;
            REG_BUF_BLDALPHA =
                (obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva;
        }
        REG_BUF_BLDCNT = obj->blendBldCnt;
    }
}

extern const u16 gMapGradientLineTable[]; /* per map, 3 scanlines: where the BG3 gradient's 3 colours sit */
extern const u8 gMapGradientClass[];
extern const u8 gHeapTagGradientColors[];
extern const u8 gHeapTagGradientLines[];

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + DIV(((s16)to - (s16)from) * step, (s16)steps);
}

/* Like battle_bg_start_palette_anims for the state sprite slots: frees obj's 4 state sprite slots
 * (0xFF), then, when it has a state sprite context, allocates a sprite for each entry of sprite list
 * gMapPaletteAnims[gAreaLayerCfg.spriteSet] (the current map's) that isn't marked SPRITE_ENTRY_SKIP, up to the
 * entry marked SPRITE_ENTRY_LAST. */
void field_map_start_palette_anims(struct FieldMap *obj)
{
    u8 i;

    for (i = 0; i < 4; i++)
        obj->spriteSlots[i] = 0xFF;

    if (obj->spriteCtx != NULL)
    {
        u8 listIndex = gAreaLayerCfg.spriteSet;
        const struct MapSpriteEntry *list = gMapPaletteAnims[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & SPRITE_ENTRY_SKIP))
                {
                    obj->spriteSlots[i] =
                        sprite_alloc(obj->spriteCtx, 0xFF, list[i].arg | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
                }
            } while (!(list[i++].flags & SPRITE_ENTRY_LAST));
        }
    }
}

/* Sets up a BG3 gradient scroll object for a map. Builds the 160-line colour table for the BG3 band
   (gGradientColors, copied to gGradientLines for the HBlank effect): the map's three gradient colours
   (from gMapPalettes/B, at the scanlines in gMapGradientLineTable) are blended line by line, and the rest of the
   table repeats the last colour. A map without a gradient has 0xFF there. */
struct GradientTask *map_gradient_init(struct GradientTask *obj, u8 kind, const u8 *tag, u16 mapId)
{
    u16 tableIdx;
    const u8 *paletteSet;
    const u32 *offsets;
    const u16 *palette;
    s32 r0c;
    s32 g0c;
    s32 b0c;
    s16 gradStart;
    u16 seg1Len;
    s32 r1c;
    s32 g1c;
    s32 b1c;
    s32 r2c;
    s32 g2c;
    s32 b2c;
    u16 seg2Len;
    u16 i;
    u16 line;
    s16 r;
    s16 g;
    s16 b;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gMapGradientClass;
    obj->active = 0;
    tableIdx = mapId * 3;
    gGradientColors = heap_alloc(0x280, 1, gHeapTagGradientColors, 0);
    gGradientLines = heap_alloc(0x280, 0, gHeapTagGradientLines, 0);
    if (gMapGradientLineTable[tableIdx] != 0xFF)
    {
        if (gSys.gbPlayer == 1)
        {
            paletteSet = gMapPalettesGbp;
            offsets = (const u32 *)gMapPalettesGbp;
        }
        else
        {
            paletteSet = gMapPalettes;
            offsets = (const u32 *)gMapPalettes;
        }
        palette = (const u16 *)paletteSet +
                  (offsets[*(gMapPaletteNumbers + gAreaEntryTable[mapId & 0x7FFF].palette)] >> 1);
        r0c = palette[0] & 0x1F;
        g0c = palette[0] & 0x3E0;
        b0c = palette[0] & 0x7C00;
        r1c = palette[1] & 0x1F;
        g1c = palette[1] & 0x3E0;
        b1c = palette[1] & 0x7C00;
        r2c = palette[2] & 0x1F;
        g2c = palette[2] & 0x3E0;
        b2c = palette[2] & 0x7C00;
        gradStart = gMapGradientLineTable[tableIdx];
        seg1Len = gMapGradientLineTable[tableIdx + 1] - gradStart;
        seg2Len = gMapGradientLineTable[tableIdx + 2] - seg1Len;
        for (i = 0; i < gradStart; i++)
            gGradientColors[i] = palette[0];
        for (i = 0; i < (s16)seg1Len; i++)
        {
            r = gradient_step(r0c, r1c, i, seg1Len) & 0x1F;
            g = gradient_step(g0c, g1c, i, seg1Len) & 0x3E0;
            b = gradient_step(b0c, b1c, i, seg1Len) & 0x7C00;
            gGradientColors[i + gradStart] = r | g | b;
        }
        for (i = 0; i < (s16)seg2Len; i++)
        {
            r = gradient_step(r1c, r2c, i, seg2Len) & 0x1F;
            g = gradient_step(g1c, g2c, i, seg2Len) & 0x3E0;
            b = gradient_step(b1c, b2c, i, seg2Len) & 0x7C00;
            gGradientColors[i + (s16)seg1Len + gradStart] = r | g | b;
        }
        if ((s16)seg1Len + i < 0xA0)
        {
            for (line = i + seg1Len; line < 0xA0; line++)
                gGradientColors[line] = r | g | b;
        }
        for (i = 0; i < 0xA0; i++)
            gGradientLines[i] = gGradientColors[i];
        obj->active = 1;
    }
    return obj;
}

void field_map_start_waves(struct FieldMap *obj)
{
    if (obj->lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const struct BgSlotEntry *table;

        slot &= 0x1F;
        table = gMapWaves;
        obj->waveLayer = table[slot].index;
        obj->waveFreq = table[slot].val58A;
        obj->waveAmp = table[slot].val58C;
        obj->waveTop = table[slot].val586;
        obj->waveBottom = table[slot].val587;
        obj->waveSpeed = table[slot].val588;
        obj->waveMode = table[slot].flag;
        obj->wavePhase = 0;
        obj->lineScrollOn = 1;
        gWaveLines = heap_alloc(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_alloc(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_0d80_slot(waves_vblank, 0);
    }
}

/*
 * One-time setup of the BG3 line-scroll display for a map loader object (only the first call does anything).
 * It sets the default display fields, allocates the two 0x500-byte line-scroll buffers and fills both with
 * the current scroll targets, updates the scanline offsets, and installs the per-frame line-scroll callback.
 */
void field_map_start_growing_waves(struct FieldMap *obj)
{
    if (obj->lineScrollOn == 0)
    {
        u16 i;

        obj->waveLayer = 2;
        obj->waveFreq = 3;
        obj->waveAmp = 0;
        obj->waveFreqY = 6;
        obj->waveAmpY = 0;
        obj->waveSpeed = 2;
        obj->waveSpeedY = 8;
        obj->wavePhase = 0;
        obj->wavePhaseY = 0;
        obj->waveMode = 3;
        obj->lineScrollOn = 1;
        obj->waveGrowTimer = 0;
        gWaveLines = heap_alloc(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_alloc(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_0d80_slot(waves_vblank_bg3, 0);
    }
}

/* Lets the screen lines above the map's line 152 wave. */
#define WAVE_RANGE_UPDATE(obj)                                \
    if (obj->screenY[obj->waveLayer] < 152)                   \
    {                                                         \
        obj->waveTop = 0;                                     \
        obj->waveBottom = 152 - obj->screenY[obj->waveLayer]; \
    }                                                         \
    else                                                      \
    {                                                         \
        obj->waveTop = 160;                                   \
        obj->waveBottom = 0;                                  \
    }

/* Starts the object's line-scroll display the first time it runs: sets the scroll index and limits,
   then fills both line-scroll buffers (gWaveLines / gWaveLinesShown) from the per-layer scroll targets. */
void field_map_start_full_waves(struct FieldMap *obj)
{
    if (obj->lineScrollOn == 0)
    {
        u16 i;

        obj->waveLayer = 2;
        obj->waveFreq = 3;
        obj->waveAmp = 2;
        obj->waveFreqY = 6;
        obj->waveAmpY = 4;
        obj->waveSpeed = 2;
        obj->waveSpeedY = 8;
        obj->wavePhase = 0;
        obj->wavePhaseY = 0;
        obj->waveMode = 2;
        obj->lineScrollOn = 1;
        WAVE_RANGE_UPDATE(obj);
        gWaveLines = heap_alloc(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_alloc(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_0d80_slot(waves_vblank_bg3, 0);
    }
}

/* One scanline's wave offset: amp * sin((t * freq) & 0xFF), sine in 1/64 steps, result 1/256. */
#define SCAN_WAVE(t, freq, amp) (((gSineTable[((t) * (freq)) & 0xFF] / 64) * (amp)) / 256)

/* Fills the line-scroll buffer (gWaveLines, one u32 per line: BG0 x in the low half, BG1 x in the high
 * half) for the map's display. Each line gets the layer's base scroll plus a wave; the display mode
 * (waveMode) picks which layers wave, and the last two modes also set the visible line range and grow the
 * wave every few frames. The wave phases then advance for the next frame. */
void field_map_step_waves(struct FieldMap *obj)
{
    struct FieldMap *loader = obj;
    u32 phaseA;
    u32 phaseB;
    u16 i;
    u8 k;
    u32 *scanlines;
    u32 base;

    base = loader->screenX[loader->waveLayer] + (loader->screenY[loader->waveLayer] << 16);
    scanlines = (u32 *)gWaveLines;
    for (k = 0; k <= 0x9F; k++)
        scanlines[k] = base;

    phaseA = loader->wavePhase >> 2;
    phaseB = loader->wavePhaseY >> 2;
    if (loader->waveMode == 0)
    {
        for (i = loader->waveTop; i <= loader->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                loader->screenX[loader->waveLayer] +
                SCAN_WAVE(i + phaseA + loader->screenY[loader->waveLayer], loader->waveFreq, loader->waveAmp);
        }
    }
    else if (loader->waveMode == 1)
    {
        u16 j;

        for (j = loader->waveTop; j <= loader->waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                loader->screenY[loader->waveLayer] +
                SCAN_WAVE(j + phaseA + loader->screenY[loader->waveLayer], loader->waveFreq, loader->waveAmp);
        }
    }
    else if (loader->waveMode == 2)
    {
        WAVE_RANGE_UPDATE(loader);
        for (i = loader->waveTop; i <= loader->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                loader->screenX[loader->waveLayer] +
                SCAN_WAVE(i + phaseA + loader->screenY[loader->waveLayer], loader->waveFreq, loader->waveAmp);
            gWaveLines[i * 2 + 1] = loader->screenY[loader->waveLayer] +
                                      SCAN_WAVE(i + phaseB + loader->screenY[loader->waveLayer],
                                                loader->waveFreqY, loader->waveAmpY);
        }
    }
    else
    {
        WAVE_RANGE_UPDATE(loader);
        if (++loader->waveGrowTimer > 0x1D)
        {
            loader->waveGrowTimer = 0;
            if (loader->waveAmpY <= 3)
                loader->waveAmpY++;
            else if (loader->waveAmp <= 1)
                loader->waveAmp++;
        }
        for (i = loader->waveTop; i <= loader->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                loader->screenX[loader->waveLayer] +
                SCAN_WAVE(i + phaseA + loader->screenY[loader->waveLayer], loader->waveFreq, loader->waveAmp);
            gWaveLines[i * 2 + 1] = loader->screenY[loader->waveLayer] +
                                      SCAN_WAVE(i + phaseB + loader->screenY[loader->waveLayer],
                                                loader->waveFreqY, loader->waveAmpY);
        }
    }

    loader->wavePhase += loader->waveSpeed;
    loader->wavePhaseY += loader->waveSpeedY;
}

/* Per-frame BG3 line scroll: sets BG3's first-line offsets, copies the line-scroll buffer
   gWaveLines into the buffer in gWaveLinesShown, and starts HBlank DMA0 to feed BG3HOFS from it
   line by line. */
void waves_vblank_bg3(void)
{
    vu16 *bgOffsetRegs = (vu16 *)0x04000014;
    u32 bg3Hofs = (u32)&bgOffsetRegs[4];

    bgOffsetRegs[4] = gWaveLinesShown[0];
    bgOffsetRegs[5] = gWaveLinesShown[1];
    CpuFastCopy(gWaveLines, gWaveLinesShown, 0x280);
    DMA_START(0, gWaveLinesShown + 1, bg3Hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* Per-frame line scroll: writes the first line's BG HOFS/VOFS from the current line-scroll buffer to the
 * BG register picked by the slot table, copies that buffer to the other one, and starts HBlank DMA0 to
 * feed the scroll register from the buffer line by line. */
void waves_vblank(void)
{
    u32 index = gAreaLayerCfg.lineScroll & 0x1F;
    u32 bgOffset = gMapWaves[index].index << 2;
    vu16 *hofs = (vu16 *)(REG_ADDR_BG1HOFS + bgOffset);
    u16 *lines = gWaveLinesShown;

    *hofs = lines[0];
    *(vu16 *)(bgOffset + REG_ADDR_BG1VOFS) = lines[1];
    CpuFastCopy(gWaveLines, lines, 0x280);
    DMA_START(0, gWaveLinesShown + 1, hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* Stops the line scroll: turns off HBlank DMA0 (DMA0CNT_H), drops its frame callback, frees both
   line-scroll buffers (gWaveLines / gWaveLinesShown) and clears the object's line-scroll flag. */
void field_map_stop_waves(struct FieldMap *obj)
{
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(NULL, 0);
    if (gWaveLinesShown != NULL)
        heap_free_a(gWaveLinesShown);
    if (gWaveLines != NULL)
        heap_free_a(gWaveLines);
    obj->lineScrollOn = 0;
}

/* Sets BG palette entry 0 from the line-colour buffer, then starts an HBlank-timed, repeating DMA (channel 3)
   that copies the buffer to the BG palette on every scanline, so the palette can change per line. */
void map_gradient_vblank(void)
{
    *(vu16 *)BG_PLTT = *gGradientLines;
    DMA_START(0, gGradientLines + 1, BG_PLTT, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* Empty no-op: does nothing. Fills a function slot that needs a callback which does nothing. */
void map_gradient_nop(void)
{
}

/* Destroys a BG3 gradient scroll object (see map_gradient_init): clears its class pointer and
   gradient flag, turns off the HBlank DMA and its 0d80 callback slot, frees both gradient buffers
   (the colour table gGradientColors and its HBlank copy gGradientLines), then removes the object's task. */
void map_gradient_destroy(struct GradientTask *obj, u32 taskKind)
{
    obj->task.vtable = gMapGradientClass;
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(NULL, 0);
    obj->active = 0;
    if (gGradientLines != NULL)
        heap_free_a(gGradientLines);
    if (gGradientColors != NULL)
        heap_free_a(gGradientColors);
    task_remove(&obj->task, taskKind);
}

/* Refreshes one of the map object's state-sprite menu entries (slot 0-3) with the given value, using the
 * menu table the sprites were allocated in. */
void field_map_stop_palette_anim(struct FieldMap *obj, u8 slot, u8 value)
{
    menu_entry_refresh(obj->spriteCtx, obj->spriteSlots[slot], value);
}

/* Allocates the state sprite for one slot of the current map's sprite list
   (gMapPaletteAnims, picked by gAreaLayerCfg.spriteSet) when that slot's entry has bit 6 set.
   The sprite's tile is the entry's second byte with 0x5000 added. */
void field_map_start_palette_anim(struct FieldMap *obj, u8 slot)
{
    if (obj->spriteCtx != NULL)
    {
        u8 listIndex = gAreaLayerCfg.spriteSet;
        const struct MapSpriteEntry *list = gMapPaletteAnims[listIndex];

        if (list != NULL && list[slot].flags & SPRITE_ENTRY_SKIP)
        {
            obj->spriteSlots[slot] =
                sprite_alloc(obj->spriteCtx, 0xFF, list[slot].arg | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
        }
    }
}

/* Copies a tile rectangle into the map's layer 3 buffer (grid). rect holds x, y, width, height (one byte
 * each), then width * height tile bytes; a row of the buffer has gridCols tiles. */
void field_map_put_grid_rect(struct FieldMap *obj, u8 *rect)
{
    u8 left = rect[0];
    u8 top = rect[1];
    u8 width = rect[2];
    u8 height = rect[3];
    u8 row;
    u8 col;
    u16 srcPos = 4;

    for (row = 0; row < height; row++)
    {
        u16 rowStart = left + (top + row) * obj->gridCols;

        for (col = 0; col < width; col++)
            obj->grid[(rowStart + col)] = rect[srcPos++];
    }
}

/* Runs field_map_make_change for every change in the current map's list whose group equals group. The list ends at
 * the entry marked last. */
void field_map_make_change_group(struct FieldMap *obj, u16 group)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].group == group)
                field_map_make_change(obj, index);
        } while (!list[index++].last);
    }
}

/* Applies each change of the current map's list (gMapChanges) whose attr field equals attr.
   attr is the 8-bit value at bits 15-22 of the entry's first word (flags and the byte after it),
   and the walk stops at the entry marked last (bit 7 of byte 0x13). */
void field_map_make_changes_by_id(struct FieldMap *obj, u16 attr)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].id == attr)
                field_map_make_change(obj, index);
        } while (!list[index++].last);
    }
}

/* Copies count * 4 halfwords from src into the object's halfword buffer (at 0xA8), starting at
 * entry slot * 4. */
void field_map_set_metatiles(struct FieldMap *obj, u16 slot, u16 count, u16 *src)
{
    u16 i;

    slot *= 4;
    for (i = 0; i < count * 4; i++)
        ((u16 *)obj->metatiles)[slot + i] = src[i];
}

/* Uploads tileCount tiles of animation frame frameIndex (an offset in gMapAnimTiles) to VRAM from tile vramTile.
 * unused is the object pointer the caller passes, not read here. */
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const u8 *src = (const u8 *)gMapAnimTiles + gMapAnimTiles[frameIndex];

    dma_copy_or_queue(src, (void *)(0x06004000 + vramTile * 0x20), tileCount * 0x20, 0x20, 0);
}

/* gRingWipes, per mode of a struct RingWipe */
struct RingWipeEntry
{
    u32 fill; /* what the tiles start with */
    const u8 *rings; /* the ring of each tile in the upper left quarter of the screen, 15x10 */
    const u8 *shapes; /* for each of a tile's 8 lines the pixels that are filled at each of the 16 steps */
    u8 uncovers; /* BG0 shows the text again afterwards */
    u8 filler1[3];
};
extern const struct RingWipeEntry gRingWipes[];
extern const u8 gHeapTagRingWipeTiles[];
extern const u8 gHeapTagRingWipeMap[];

#define RING_WIPE_TILE (TILEMAP_PALETTE(15) | 0x1F0) /* the first of the tiles */

/* Starts a wipe unless one is running. Returns 1 when it started. */
u32 ring_wipe_start(struct RingWipe *wipe, u8 mode)
{
    u32 fill;
    const u8 *rings;
    u16 x;
    u16 y;

    if (wipe->active)
        return 0;
    STORE_NEW(wipe->tiles, heap_alloc(0x200, 1, gHeapTagRingWipeTiles, 0));
    fill = gRingWipes[mode].fill;
    cpu_fast_set(&fill, wipe->tiles, CPU_SET_SRC_FIXED | 0x200 / 4);
    dma_copy_or_queue(wipe->tiles, (void *)0x06003E00, 0x200, 0x20, 2);
    STORE_NEW(wipe->map, heap_alloc(0x500, 1, gHeapTagRingWipeMap, 0));
    fill = 0;
    cpu_fast_set(&fill, wipe->map, CPU_SET_SRC_FIXED | 0x500 / 4);
    rings = gRingWipes[mode].rings;
    for (y = 0; y < 10; y++)
    {
        for (x = 0; x < 15; x++)
        {
            wipe->map[y * 32 + x] = RING_WIPE_TILE + rings[y * 15 + x];
            wipe->map[y * 32 + 29 - x] = (RING_WIPE_TILE | TILEMAP_HFLIP) + rings[y * 15 + x];
            wipe->map[(19 - y) * 32 + x] = (RING_WIPE_TILE | TILEMAP_VFLIP) + rings[y * 15 + x];
            wipe->map[(19 - y) * 32 + 29 - x] =
                (RING_WIPE_TILE | TILEMAP_HFLIP | TILEMAP_VFLIP) + rings[y * 15 + x];
        }
    }
    dma_copy_or_queue(wipe->map, (void *)0x06003000, 0x500, 0x20, 2);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(6);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    wipe->mode = mode;
    wipe->step = 0;
    wipe->active = 1;
    return 1;
}

/* Ends a wipe: frees its buffers and gives BG0 back to the text if the screen is uncovered now
 * (ring_wipe_end is the same as a function). */
static inline void end_ring_wipe(struct RingWipe *wipe)
{
    wipe->active = 0;
    if (wipe->tiles != NULL)
        heap_free_a(wipe->tiles);
    if (wipe->map != NULL)
        heap_free_a(wipe->map);
    if (gRingWipes[wipe->mode].uncovers)
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
}

/* One frame of a wipe: the next ring starts and the rings before it go one step on. Returns 0 when it is over. */
u32 ring_wipe_step(struct RingWipe *wipe)
{
    const u8 *shapes;
    u16 ring;
    u16 step;
    u8 i;
    u8 pixels;

    if (!wipe->active)
        return 0;
    shapes = gRingWipes[wipe->mode].shapes;
    for (ring = 0; ring < 16; ring++)
    {
        if (ring <= wipe->step)
        {
            step = wipe->step - ring;
            if (step > 15)
                step = 15;
            for (i = 0; i < 32; i++)
            {
                pixels = (shapes[(i >> 2) * 16 + step] >> ((~i & 3) * 2)) & 3;
                switch (pixels)
                {
                case 0:
                    wipe->tiles[ring * 32 + i] = 0;
                    break;
                case 1:
                    wipe->tiles[ring * 32 + i] = 0x90;
                    break;
                case 2:
                    wipe->tiles[ring * 32 + i] = 0x09;
                    break;
                case 3:
                    wipe->tiles[ring * 32 + i] = 0x99;
                    break;
                }
            }
        }
    }
    dma_copy_or_queue(wipe->tiles, (void *)0x06003E00, 0x200, 0x20, 0);
    if (++wipe->step > 32)
    {
        end_ring_wipe(wipe);
        return 0;
    }
    return 1;
}

/* Ends a wipe (see end_ring_wipe). */
void ring_wipe_end(struct RingWipe *wipe)
{
    end_ring_wipe(wipe);
}

/* Destructor of struct RingWipe; destroyFlags bit 0: frees the object. */
void ring_wipe_destroy(struct RingWipe *wipe, u32 destroyFlags)
{
    if (destroyFlags & 1)
        heap_free_b(wipe);
}

/* Constructor of struct RingWipe. */
struct RingWipe *ring_wipe_init(struct RingWipe *wipe)
{
    wipe->active = 0;
    return wipe;
}

extern const u8 gMenuMapClass[];
extern const u8 gHeapTagMenuMapBg[];
extern const u8 gHeapTagMenuMapTilemap[];
extern const u8 gHeapTagMenuMapMetatiles[];
extern const u8 gHeapTagMenuMapTiles[];

/* Creates the map of the map menu and starts loading it. */
struct MenuMap *menu_map_init(struct MenuMap *obj, u8 kind, const u8 *tag, u16 selector, u16 y, u16 x,
                             void *extra)
{
    u32 zero;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gMenuMapClass;
    obj->menu = extra;
    STORE_NEW(obj->bgBuf, heap_alloc(0x3000, 1, gHeapTagMenuMapBg, 0));
    STORE_NEW(obj->tilemap, heap_alloc(0x3000, 1, gHeapTagMenuMapTilemap, 0));
    STORE_NEW(obj->metatiles, heap_alloc(0x2800, 1, gHeapTagMenuMapMetatiles, 0));
    STORE_NEW(obj->tileBuf, heap_alloc(0x2000, 1, gHeapTagMenuMapTiles, 0));
    zero = 0;
    cpu_fast_set(&zero, obj->bgBuf, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, CPU_SET_SRC_FIXED | 0x2800 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->tileBuf, CPU_SET_SRC_FIXED | 0x2000 / 4);
    obj->phase = 0xFFFB;
    obj->selector = selector;
    obj->startX = y;
    obj->startY = x;
    menu_map_load_area(obj, obj->selector);
    menu_map_clear_tile_anims(obj);
    set_map_bg_controls();
    return obj;
}

void menu_map_step(struct MenuMap *obj)
{
    const u8 *gfx = gMapTilesets;
    const u32 *offsets = (const u32 *)gfx;
    u8 tileset = gAreaLayerCfg.tileset;
    u32 zero;

    switch ((s16)(obj->phase + 5))
    {
    case 0:
        *&obj->bgDirty = 1;
        menu_map_load_palettes(obj);
        zero = 0;
        gTileUnpackJob.state = zero;
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4]], obj->tileBuf);
        }
        obj->phase++;
        break;
    case 1:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != 0)
            break;
        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 0] != NO_TILE_PART)
            CpuFastCopy(obj->tileBuf, (void *)0x06004000, 0x2000);
        gTileUnpackJob.state = 0;
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 1]], obj->tileBuf);
        }
        obj->phase++;
        break;
    }
    case 2:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != 0)
            break;
        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 1] != NO_TILE_PART)
            CpuFastCopy(obj->tileBuf, (void *)0x06006000, 0x2000);
        gTileUnpackJob.state = 0;
        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            UNPACK_TILES(gfx + offsets[gMapTilesetParts[tileset * 4 + 2]], obj->tileBuf);
            obj->phase++;
        }
        else
        {
            obj->phase = -1;
        }
        break;
    }
    case 3:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != 0)
            break;
        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 2] != NO_TILE_PART)
            CpuFastCopy(obj->tileBuf, (void *)0x06008000, 0x2000);
        obj->phase++;
        break;
    }
    case 4:
        menu_map_draw(obj);
        menu_map_load_tile_anims(obj);
        obj->phase++;
        break;
    default:
        menu_map_step_tile_anims(obj);
        break;
    }
}

/* Loads the current map's BG palettes (from gMapPalettesGbp on a Game Boy Player, else gMapPalettes; the
   set starts with a table of offsets, picked by gMapPaletteNumbers[gAreaLayerCfg.palette]) into the BG
   palette shadow. Each of palettes 0-14 is copied only if one of its colours 1-15
   isn't black, so palettes the map leaves empty keep what's there. Then all 15 are marked dirty. */
void menu_map_load_palettes(struct MenuMap *obj)
{
    const u8 *set;
    const u32 *offsets;
    const u8 *palettes;
    u16 pal;
    u16 color;
    u8 used;

    if (gSys.gbPlayer == 1)
    {
        set = gMapPalettesGbp;
        offsets = (const u32 *)gMapPalettesGbp;
    }
    else
    {
        set = gMapPalettes;
        offsets = (const u32 *)gMapPalettes;
    }
    palettes = set + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]];

    for (pal = 0; pal < 15; pal++)
    {
        /* 16 colours of 2 bytes per palette; colour 0 is transparent */
        used = 0;
        for (color = 1; color < 16; color++)
        {
            if ((palettes[(pal * 32) + (color * 2)] != 0) || (palettes[((pal * 32) + (color * 2)) + 1] != 0))
            {
                used++;
            }
        }

        if (used != 0)
        {
            CpuFastCopy(palettes + pal * 32, BG_PALETTE(pal), 32);
        }
    }

    gSys.bgPalDirty = 0x7FFF;
}

/* For each of the three layers of the selected map (m->selector), reads the layer's layout: its size in blocks of
 * 15 x 10 tiles, and its cells, unpacked from the layout's flag bytes (four cells per flag byte, two high bits
 * each) into m->tilemap. The map's pixel size is stored for each layer. */
void menu_map_load_layouts(struct MenuMap *obj)
{
    const u8 *layouts = gMapLayouts;
    u16 row;
    u16 layer;

    for (layer = 0; layer <= 2; layer++)
    {
        const u16 *number = (const u16 *)((2 - layer) * 2 + obj->selector * 8 + (u32)gMapLayoutSets);

        if (*number != NO_LAYOUT)
        {
            const u8 *layout = layouts + ((const u32 *)gMapLayouts)[*number];

            LOAD_MAP_LAYOUT(obj, layer, layout, row);
        }
    }
}

/* Draws the three layers of the map object's 32x16 metatile view. A layer whose column entry for the
   current selector is 0xFFFF has nothing to draw; it is recorded in obj's 0xA5A byte instead. */
void menu_map_draw_layers(struct MenuMap *obj)
{
    u16 layer;
    s16 y;
    s16 x;
    for (layer = 0; layer <= 2; layer++)
    {
        if (gMapLayoutSets[obj->selector].layers[2 - layer] != NO_LAYOUT)
        {
            for (y = 0; y <= 15; y++)
            {
                for (x = 0; x <= 31; x++)
                {
                    u32 i = ((y * 0x30) + (layer << 11)) + x;
                    menu_map_draw_metatile(obj, layer, x, y, obj->tilemap[i]);
                }
            }
        }
        else
        {
            obj->emptyLayer = layer;
        }
    }
}

/*
 * Draws metatile `tile` (4 tilemap entries: top-left, top-right, bottom-left, bottom-right) at metatile
 * column col, row row into BG layer `layer` of the map's tilemap buffer (obj is a struct MetatileMapObj); the
 * same as field_map_draw_metatile. A layer is 64 x 32 tiles (0x800 entries): two 32 x 32 screen blocks side by
 * side, so bit 4 of col picks the right one (+0x400) and the low 4 bits of col and row the place in it.
 */
void menu_map_draw_metatile(struct MenuMap *map, u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    FIND_METATILE(top, bottom, layer, col, row);
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

void menu_map_step_tile_anims(struct MenuMap *obj)
{
    u8 i;

    for (i = 0; i < 0x20; i++)
        UPDATE_MAP_ANIM(obj->anim[i], obj, menu_map_upload_tiles);
}

// Resets the map animation slots: each slot's state, tile and frame fields and its 16
// frame tile/time pairs go back to zero. The loop bound is 0x20, although anim[] holds
// 16 slots, so the last 16 iterations also zero the struct fields after anim[]; the
// original does this, so it stays.
void menu_map_clear_tile_anims(struct MenuMap *obj)
{
    u8 i;
    u8 j;

    for (i = 0; i < 0x20; i++)
    {
        CLEAR_MAP_ANIM(obj->anim[i], j);
    }
}

void menu_map_load_tile_anims(struct MenuMap *obj)
{
    u32 last;
    s32 first;
    s32 slot;
    s32 i;
    s32 j;
    const struct MapAnimEntry *list;

    first = (obj->emptyLayer & 1) ? 0x10 : 0;
    for (i = 0, slot = first; i <= 0xF; i++, slot++)
    {
        CLEAR_MAP_ANIM(obj->anim[slot], j);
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
                obj->anim[first].state = 0;
            }
            else
            {
                START_MAP_ANIM(obj->anim[first], list[i], j, 0xFF);
            }
            first++;
        } while (!((last = list[i++].flags) & MAP_ANIM_ENTRY_LAST));
    }
}

// Starts map tile animation entryId of the current map's list (gMapTileAnims[gAreaLayerCfg.tileAnims])
// in the first free one of the 16 slots: its VRAM tile, tile count, play mode and the frame list
// (tileset index and duration per frame, the last one marked by bit 15). State 0x20 makes
// menu_map_step_tile_anims upload the first frame. The enable bit (0x40) is read from the entry at the
// slot's index, not entryId's.
void menu_map_start_tile_anim(struct MenuMap *obj, u16 entryId)
{
    u8 slot = 0;
    u8 count;

    while (obj->anim[slot].state != 0 && slot <= 0xF)
        slot++;

    if (slot <= 0xF)
    {
        u8 mapAnims = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[mapAnims];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                START_MAP_ANIM(obj->anim[slot], list[entryId], count, 0);
            }
        }
    }
}

// Queues a DMA of tileCount 32-byte tiles from object tileset `tileset` into VRAM at tile slot tileSlot.
void menu_map_upload_tiles(struct MenuMap *obj, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gMapAnimTiles + gMapAnimTiles[tileset],
                      (void *)(0x06004000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx into the IWRAM copy
 * gAreaLayerCfg (the settings the map code reads for the current area). obj is unused. */
void menu_map_load_area(struct MenuMap *obj, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* Copies the current map's two tile layers from gMapMetatileSets into obj->metatiles: layer 1 at entry 0, layer 2
 * at entry 0x800. */
void menu_map_load_metatiles(struct MenuMap *obj, u32 unused)
{
    u16 i;
    u8 map_id;
    const u8 *set_base;
    const u32 *set_offsets;
    const u16 *tiles;

    set_base = (const u8 *)gMapMetatileSets;
    set_offsets = gMapMetatileSets;
    map_id = gAreaLayerCfg.metatileSet;
    tiles = (const u16 *)(set_base + set_offsets[gMapMetatilePairs[map_id].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = tiles[i];
    }
    tiles = (const u16 *)(set_base + set_offsets[gMapMetatilePairs[map_id].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = tiles[i];
    }
}

/* Loads the map's layer data and tiles, draws its metatiles, then DMAs the background map to VRAM
 * 0x06000000. */
void menu_map_draw(struct MenuMap *obj)
{
    menu_map_load_layouts(obj);
    menu_map_load_metatiles(obj, 0);
    menu_map_draw_layers(obj);
    dma_copy_or_queue(obj->bgBuf, (void *)0x06000000, 0x3000, 0x20, 0);
}

/* Starts loading map area sel: the load phase is set to -5 (0xFFFB), then the area's map state is loaded. */
void menu_map_change(struct MenuMap *obj, u16 sel)
{
    obj->phase = 0xFFFB;
    obj->selector = sel;
    menu_map_load_area(obj, obj->selector);
}

/* Tears down a map object loader: marks its class in the H slot, cancels its pending DMA to VRAM 0x06000000,
 * frees the buffers that are set, and removes the object from its task list. */
void menu_map_destroy(struct MenuMap *obj, u32 arg)
{
    /* the loader keeps its class pointer in the H slot */
    obj->task.vtable = gMenuMapClass;
    dma_cancel_request(0x06000000);
    if (obj->tileBuf != NULL)
    {
        heap_free_a(obj->tileBuf);
    }
    if (obj->metatiles != NULL)
    {
        heap_free_a(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_free_a(obj->tilemap);
    }
    if (obj->bgBuf != NULL)
    {
        heap_free_a(obj->bgBuf);
    }
    task_remove((struct Task *)obj, arg);
}
