/* The maps: the map of a room with its layers, collision grid and animations (struct FieldMap), the picture of a
 * map (struct MapPicture), the background of a battle (struct BattleMap), the map of the map menu (struct MenuMap),
 * and the wipe of rings between rooms (struct RingWipe). */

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

struct MapTile;

#define NO_LAYOUT 0xFFFF

/* BattleBg.backMode. A layer that drifts takes its direction from the low 3 bits (gDriftX, gDriftY). */
#define BATTLE_BG_ONLY_X 1 /* y moves as fast as the camera */
#define BATTLE_BG_ONLY_Y 2 /* x does */
#define BATTLE_BG_SPEED 0x30 /* how fast BG0 is compared to the camera */
#define BATTLE_BG_SPEED_FULL 0
#define BATTLE_BG_SPEED_QUARTER 0x10
#define BATTLE_BG_SPEED_HALF 0x20
#define BATTLE_BG_SPEED_DOUBLE 0x30
#define BATTLE_BG_DRIFTS 0x80

#define PALETTE_ANIM_ON_DEMAND 0x40 /* not started with the map (field_map_start_palette_anim does it) */
#define PALETTE_ANIM_LAST 0x80

/* The waves of a map whose screen lines move (AreaEntry.lineScroll) */
struct MapWave
{
    u16 layer : 2;
    u16 mode : 1; /* WAVE_HORIZONTAL or WAVE_VERTICAL */
    u16 speed : 4;
    u16 amp : 4;
    u16 freq : 5;
    u8 top; /* the lines that wave */
    u8 bottom;
} __attribute__((packed, aligned(2)));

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
    u16 low; /* numbers 0 to 0x1FF */
    u16 high; /* 0x200 to 0x3FF */
};

/* The background of a battle */
struct BattleBg
{
    u8 tileset; /* gBattleBgTilesetParts */
    u8 metatiles; /* gBattleBgMetatilePairs */
    u8 palette; /* gBattleBgPaletteNumbers */
    u8 layouts; /* gBattleBgLayoutSets */
    u8 anims; /* gMapTileAnims (and gBattleBgRectAnims) */
    u8 paletteAnims; /* gMapPaletteAnims */
    u8 filler6;
    u8 backMode; /* how BG0 follows the camera: BATTLE_BG_* */
    u8 backStart; /* where BG0 starts: x in 32 pixels (high nibble) and y in 16 pixels */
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

/* A palette animation of a map: a list has up to 4 of them */
struct MapPaletteAnim
{
    u8 flags; /* PALETTE_ANIM_* */
    u8 anim; /* the animation in table 5 of the fader */
    u16 unk2;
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

/* The alpha-blend animation of a map (AreaEntry.blendAnim) */
struct MapBlendEntry
{
    u16 target1 : 6; /* BLDCNT first-target layers */
    u16 target2 : 6; /* BLDCNT second-target layers */
    u16 mode : 4; /* a BLEND_ANIM_* mode */
    u16 filler2;
    struct BlendKeyframe *keys; /* NULL: the map has none */
};

/* A wipe of rings, by RingWipe.mode */
struct RingWipeEntry
{
    u32 fill; /* what the tiles start with */
    const u8 *rings; /* the ring of each tile in the upper left quarter of the screen, 15x10 */
    const u8 *shapes; /* for each of a tile's 8 lines the pixels that are filled at each of the 16 steps */
    u8 uncovers; /* BG0 shows the text again afterwards */
    u8 filler1[3];
};

extern u8 gFieldMapClass[];
extern const struct MapLayoutSet gMapLayoutSets[];
extern s16 gDriftX[];
extern s16 gDriftY[];
extern const u8 gHeapTagFieldMapTiles[];
extern const struct MetatilePair gMapMetatilePairs[];
extern const u32 gMapMetatileSets[];
extern const u32 gMapChangeMetatileSets[];
extern const u8 gMapLayouts[];
extern const u8 gHeapTagFieldMapBg[];
extern const u8 gHeapTagFieldMapTilemap[];
extern const u8 gHeapTagFieldMapMetatiles[];
extern const u8 gHeapTagFieldMapGrid[];
extern const u8 gHeapTagFieldMapGridTiles[];
extern const u8 gMapTilesets[];
extern const u8
    gMapTilesetParts[]; /* 4 bytes for each tileset: its three parts in gMapTilesets, or NO_TILE_PART */
extern struct UnpackJob gTileUnpackJob;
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
extern const struct BattleBg gBattleBgs[];
extern const u8 gBattleBgPalettesGbp[];
extern const u8 gBattleBgPalettes[];
extern const u8 gBattleBgPaletteNumbers[];
extern const u8 gMapPalettes[];
extern const u8 gMapPalettesGbp[];
extern const u8 gMapPaletteNumbers[];
extern const struct MapTile *const gMapGridTiles[];
extern const u8 gHeapTagBattleBgMap[];
extern const u8 gHeapTagBattleBgTilemap[];
extern const u8 gHeapTagBattleBgMetatiles[];
extern const u8 gHeapTagBattleBgTiles[];
extern const u16 gBattleBgPriorities[];
extern const u8 gBattleBgTilesets[];
extern const struct TilesetParts gBattleBgTilesetParts[];
extern const u32 gMapAnimTiles[];
extern const u32 gBattleBgMetatileSets[];
extern const struct MapPaletteAnim *const gMapPaletteAnims[];
/* The scroll position (x, y) of the layer that waves on each of the 160 lines of the screen */
extern u16 *gWaveLines;
extern u16 *gWaveLinesShown; /* the copy for the frame on the screen */
extern const u8 gHeapTagWaveLines[];
extern const u8 gHeapTagWaveLinesShown[];
extern const struct MapWave gMapWaves[];
extern const struct MapAnimEntry *const gMapTileAnims[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];
/* The lists of the rectangle animations, NULL: none */
extern const struct MapTileAnimDef *const gBattleBgRectAnims[];
extern struct MapBlendEntry gMapBlendAnims[];
extern const u32 gBattleBgLayouts[];
extern const u16 gMapGradientLineTable[]; /* 3 lines for each map: where the gradient has its 3 colours */
extern const u8 gMapGradientClass[];
extern const u8 gHeapTagGradientColors[];
extern const u8 gHeapTagGradientLines[];
extern const struct RingWipeEntry gRingWipes[];
extern const u8 gHeapTagRingWipeTiles[];
extern const u8 gHeapTagRingWipeMap[];
extern const u8 gMenuMapClass[];
extern const u8 gHeapTagMenuMapBg[];
extern const u8 gHeapTagMenuMapTilemap[];
extern const u8 gHeapTagMenuMapMetatiles[];
extern const u8 gHeapTagMenuMapTiles[];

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

/* Constructor of a room's map: takes the settings of the area (gAreaLayerCfg) and places its layers.
 * field_map_step loads the rest. (x, y) is the camera, fader runs the palette animations. */
struct FieldMap *field_map_init(struct FieldMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                                struct PaletteFader *fader)
{
    u32 zero;
    s16 i;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gFieldMapClass;
    obj->fader = fader;
    obj->phase = 0xFFFB;
    obj->selector = selector;
    obj->startX = x;
    obj->startY = y;
    STORE_NEW(obj->bgBuf, heap_new_array(0x3000, 1, gHeapTagFieldMapBg, 0));
    STORE_NEW(obj->tilemap, heap_new_array(0x3000, 1, gHeapTagFieldMapTilemap, 0));
    STORE_NEW(obj->metatiles, heap_new_array(0x2800, 1, gHeapTagFieldMapMetatiles, 0));
    STORE_NEW(obj->grid, heap_new_array(0x1000, 1, gHeapTagFieldMapGrid, 0));
    STORE_NEW(obj->gridTiles, heap_new_array(0x400, 1, gHeapTagFieldMapGridTiles, 0));
    STORE_NEW(obj->tileBuf, heap_new_array(0x2000, 1, gHeapTagFieldMapTiles, 0));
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

/* Destructor of a room's map. */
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
        heap_delete_array(obj->tileBuf);
    }
    if (obj->gridTiles != NULL)
    {
        heap_delete_array(obj->gridTiles);
    }
    if (obj->grid != NULL)
    {
        heap_delete_array(obj->grid);
    }
    if (obj->metatiles != NULL)
    {
        heap_delete_array(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_delete_array(obj->tilemap);
    }
    if (obj->bgBuf != NULL)
    {
        heap_delete_array(obj->bgBuf);
    }
    task_remove((struct Task *)obj, mode);
}

/* Loads the map's graphics to VRAM again, after something else was there. The layers are still in memory. */
void field_map_reload_vram(struct FieldMap *obj)
{
    obj->phase = 0xFFFB;
    obj->loaded = 1;
    STORE_NEW(obj->tileBuf, heap_new_array(0x2000, 1, gHeapTagFieldMapTiles, 0));
    CpuFastFill(0, obj->tileBuf, 0x2000);
    set_map_bg_controls();
}

/* Lets the main layer scroll to (x, y) in this frame, as far as the map goes. Returns the edges it has
 * reached: 1 top, 2 bottom, 4 left, 8 right. */
u8 field_map_aim_camera(struct FieldMap *obj, s16 x, s16 y)
{
    s16 camX;
    s16 camY;
    u8 edges;
    u32 layer;

    camX = x;
    camY = y;
    edges = 0;
    layer = 2;
    if (camX <= 0)
    {
        camX = 0;
        edges = 4;
    }
    else if (camX >= obj->pixelW[layer] - 240)
    {
        camX = obj->pixelW[layer] - 240;
        edges = 8;
    }
    if (camY <= 0)
    {
        camY = 0;
        edges |= 1;
    }
    else if (camY >= obj->pixelH[layer] - 160)
    {
        camY = obj->pixelH[layer] - 160;
        edges |= 2;
    }
    obj->stepX[layer] = camX - obj->scrollX[layer];
    obj->stepY[layer] = camY - obj->scrollY[layer];
    return edges;
}

#define NO_TILE_PART 0xFF

/* Queues packed tiles for unpacking; gTileUnpackJob.state is UNPACK_DONE when they are ready. */
#define UNPACK_TILES(source, dest)          \
    {                                       \
        gTileUnpackJob.src = source;        \
        gTileUnpackJob.dst = dest;          \
        gTileUnpackJob.unkC = 0;            \
        submit_unpack_job(&gTileUnpackJob); \
    }

/* One frame of the map: loads it step by step (phase), then scrolls it and runs its animations. */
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

/* Scrolls the layers by what is due in this frame: BG1 and BG2 follow the main layer at their own speed.
 * A layer without a layout goes with the main one. */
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

/* Moves the layers that drift by themselves. */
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

/* Puts BG1 and BG2 where they belong for the camera. */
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
#define SIZE_EMPTY_MAP_LAYERS(map, layer)                                 \
    for (layer = 0; layer <= 1; layer++)                                  \
    {                                                                     \
        if (gMapLayoutSets[map->selector].layers[2 - layer] == NO_LAYOUT) \
        {                                                                 \
            map->stride[layer] = map->stride[2];                          \
            map->rows[layer] = map->rows[2];                              \
            map->pixelW[layer] = map->pixelW[2];                          \
            map->pixelH[layer] = map->pixelH[2];                          \
            map->mapCols[layer] = map->mapCols[2];                        \
            map->mapRows[layer] = map->mapRows[2];                        \
        }                                                                 \
    }

/* Loads the layouts of the map's layers. */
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

/* Draws all layers around the camera. When the camera is near the bottom ncols shrinks instead of nrows,
 * a mistake. */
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

/* Loads the metatiles of the map and those for its changes. mode is not used. */
void field_map_load_metatiles(struct FieldMap *obj, u32 mode)
{
    u16 i;
    u8 pair;
    const u8 *setBase;
    const u32 *offsets;
    const u16 *src;
    u8 variant;

    setBase = (const u8 *)gMapMetatileSets;
    offsets = gMapMetatileSets;
    pair = gAreaLayerCfg.metatileSet;
    src = (const u16 *)(setBase + offsets[gMapMetatilePairs[pair].low]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = src[i];
    }
    src = (const u16 *)(setBase + offsets[gMapMetatilePairs[pair].high]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = src[i];
    }
    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        src = (const u16 *)((const u8 *)gMapChangeMetatileSets +
                            gMapChangeMetatileSets[gMapChanges[variant].set]);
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

/* Draws a metatile (four tiles) at (col, row) of a layer. */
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

/* Scrolls a layer by (dx, dy) pixels and draws the rows and columns that come into view. A layer that
 * does not wrap stops at its edges. */
void field_map_scroll_layer(struct FieldMap *obj, u16 layer, s16 dx, s16 dy)
{
    u8 wrap = obj->layerFlags[layer] & MAP_LAYER_WRAPS;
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
        oldCol = obj->scrollX[layer] >> 4;
        oldRow = obj->scrollY[layer] >> 4;
        obj->scrollX[layer] = obj->scrollX[layer] + dx;
        obj->scrollY[layer] = obj->scrollY[layer] + dy;
        if (obj->scrollX[layer] < 0)
        {
            obj->scrollX[layer] = 0;
        }
        else if (obj->scrollX[layer] > (obj->pixelW[layer] - 0xF0))
        {
            obj->scrollX[layer] = obj->pixelW[layer] - 0xF0;
        }
        if (obj->scrollY[layer] < 0)
        {
            obj->scrollY[layer] = 0;
        }
        else if (obj->scrollY[layer] > (obj->pixelH[layer] - 0xA0))
        {
            obj->scrollY[layer] = obj->pixelH[layer] - 0xA0;
        }
        newCol = obj->scrollX[layer] >> 4;
        newRow = obj->scrollY[layer] >> 4;
        if (newCol > oldCol)
        {
            for (i = oldCol + 1; i <= newCol; i++)
            {
                if (i < (obj->mapCols[layer] - 16))
                {
                    field_map_draw_column(obj, layer, i + 16, newRow - 1);
                }
            }
        }
        else if (newCol < oldCol)
        {
            for (i = oldCol - 1; i >= newCol; i--)
            {
                if (i > 0)
                {
                    field_map_draw_column(obj, layer, i - 1, newRow - 1);
                }
            }
        }
        if (newRow > oldRow)
        {
            for (i = oldRow + 1; i <= newRow; i++)
            {
                if (i < (obj->mapRows[layer] - 11))
                {
                    field_map_draw_row(obj, layer, newCol - 1, i + 11);
                }
            }
        }
        else if (newRow < oldRow)
        {
            for (i = oldRow - 1; i >= newRow; i--)
            {
                if (i > 0)
                {
                    field_map_draw_row(obj, layer, newCol - 1, i - 1);
                }
            }
        }
        obj->screenX[layer] = obj->scrollX[layer];
        obj->screenY[layer] = obj->scrollY[layer];
    }
    else
    {
        oldDstCol = obj->screenX[layer] >> 4;
        oldDstRow = obj->screenY[layer] >> 4;
        obj->screenX[layer] = obj->screenX[layer] + dx;
        obj->screenY[layer] = obj->screenY[layer] + dy;
        newDstCol = obj->screenX[layer] >> 4;
        newDstRow = obj->screenY[layer] >> 4;
        oldCol = obj->scrollX[layer] >> 4;
        oldRow = obj->scrollY[layer] >> 4;
        obj->scrollX[layer] = obj->scrollX[layer] + dx;
        obj->scrollY[layer] = obj->scrollY[layer] + dy;
        if (obj->scrollX[layer] < 0)
        {
            obj->scrollX[layer] += obj->pixelW[layer];
        }
        else if (obj->scrollX[layer] >= obj->pixelW[layer])
        {
            obj->scrollX[layer] -= obj->pixelW[layer];
        }
        if (obj->scrollY[layer] < 0)
        {
            obj->scrollY[layer] += obj->pixelH[layer];
        }
        else if (obj->scrollY[layer] >= obj->pixelH[layer])
        {
            obj->scrollY[layer] -= obj->pixelH[layer];
        }
        newCol = obj->scrollX[layer] >> 4;
        newRow = obj->scrollY[layer] >> 4;
        if ((dx > 0) && (newDstCol != oldDstCol))
        {
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(obj, layer, ((oldCol + 16) + i) % obj->mapCols[layer],
                                              newRow - 1, (oldDstCol + 16) + i, newDstRow - 1);
            }
        }
        else if ((dx < 0) && (newDstCol != oldDstCol))
        {
            dx = -dx;
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(obj, layer, ((oldCol - 1) - i) % obj->mapCols[layer],
                                              newRow - 1, (oldDstCol - 1) - i, newDstRow - 1);
            }
        }
        if ((dy > 0) && (newDstRow != oldDstRow))
        {
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    obj, layer, newCol - 1, ((oldRow + 11) + i) % obj->mapRows[layer], newDstCol - 1,
                    (oldDstRow + i) + 11);
            }
        }
        else if ((dy < 0) && (newDstRow != oldDstRow))
        {
            dy = -dy;
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    obj, layer, newCol - 1, ((oldRow - 1) - i) % obj->mapRows[layer], newDstCol - 1,
                    (oldDstRow - i) - 1);
            }
        }
    }
}

/* Draws the 18 metatiles of a row from col on. */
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

/* Draws the 13 metatiles of a column from row on. */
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

/* The same as field_map_draw_row for a layer that wraps: (col, row) is the place on the map, (dstCol,
 * dstRow) that on the screen. */
void field_map_draw_wrapped_row(struct FieldMap *obj, u16 layer, u16 col, u16 row, u16 dstCol, u16 dstRow)
{
    u16 stride;
    u16 i;
    u16 n;
    s16 y;

    obj->bgDirty = 1;
    if (gMapLayoutSets[obj->selector].layers[2 - layer] == NO_LAYOUT)
        return;
    stride = obj->stride[layer];
    if ((s16)row < 0)
    {
        n = obj->mapRows[layer];
        y = n + row;
    }
    else
    {
        if ((s16)row >= obj->mapRows[layer])
            row -= obj->mapRows[layer];
        y = row;
    }
    if ((s16)col < 0)
    {
        n = obj->mapCols[layer];
        col = n + col;
    }
    else if ((s16)col >= obj->mapCols[layer])
        col -= obj->mapCols[layer];
    for (i = 0; i < 18; i++)
    {
        s32 dy = dstRow << 16;
        s32 off = stride * y;
        s16 x = (s16)(i + col) % obj->mapCols[layer];
        /* This call passes the screen position as full words. */
        ((void (*)(struct FieldMap *, u32, s32, s32, u16))field_map_draw_metatile)(
            obj, layer, (s16)(i + dstCol), dy >> 16, obj->tilemap[(layer << 11) + off + x]);
    }
}

/* The same for a column. */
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

/* Changes a setting of the current area, for scripts. */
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

/* Moves the camera to (x, y) at once and draws the map there. */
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

/* Constructor of the picture of a map. palette is the number of the first palette it takes. */
struct MapPicture *map_picture_init(struct MapPicture *obj, u8 prio, const u8 *tag, u16 areaIndex,
                                    u16 palette)
{
    u32 zero;

    task_insert((struct Task *)obj, prio, tag);
    obj->task.vtable = gMapPictureClass;
    obj->phase = -5;
    obj->selector = areaIndex;
    obj->startX = 0;
    obj->startY = 0;
    obj->palette = palette;
    obj->bgBuf = heap_new_array(0x3000, 1, gHeapTagMapPictureBg, 0);
    obj->tileBuf = heap_new_array(0x6000, 1, gHeapTagMapPictureTiles, 0);
    obj->paletteBuf = heap_new_array(0x200, 1, gHeapTagMapPicturePalette, 0);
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

/* One frame of loading the picture: it is complete when phase is 0. */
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

/* Draws the top left corner of the map's layers, 16 x 12 metatiles. */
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
                map_picture_draw_metatile(
                    obj, layer, col + firstCol, row + firstRow,
                    obj->tilemap[(row + firstRow) * stride + (layer << 11) + col + firstCol]);
            }
        }
    }
}

/* Draws a metatile into the picture, with the palettes moved on by the picture's first one. */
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

/* Loads the layouts of the map's layers. */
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

/* Loads the metatiles of the map. */
void map_picture_load_metatiles(struct MapPicture *obj, u32 unused)
{
    u16 i;
    u8 pair;
    const u8 *sets;
    const u32 *offsets;
    const u16 *src;

    sets = (const u8 *)gMapMetatileSets;
    offsets = gMapMetatileSets;
    pair = gCurAreaEntry.metatileSet;
    src = (const u16 *)(sets + offsets[gMapMetatilePairs[pair].low]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = src[i];
    }
    src = (const u16 *)(sets + offsets[gMapMetatilePairs[pair].high]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = src[i];
    }
}

/* Loads the map's palettes into the picture's buffer. */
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

/* Loads what is needed to draw the picture, draws it and frees that again. */
void map_picture_draw(struct MapPicture *obj)
{
    u32 zero;

    STORE_NEW(obj->tilemap, heap_new_array(0x3000, 1, gHeapTagMapPictureTilemap, 0));
    STORE_NEW(obj->metatiles, heap_new_array(0x2800, 1, gHeapTagMapPictureMetatiles, 0));
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, CPU_SET_SRC_FIXED | 0x3000 / 4);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, CPU_SET_SRC_FIXED | 0x2800 / 4);
    map_picture_load_layouts(obj);
    map_picture_load_metatiles(obj, 0);
    map_picture_draw_layers(obj);
    if (obj->metatiles != NULL)
    {
        heap_delete_array(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_delete_array(obj->tilemap);
    }
}

/* Destructor of a map's picture. */
void map_picture_destroy(struct MapPicture *obj, u32 kind)
{
    obj->task.vtable = gMapPictureClass;
    if (obj->paletteBuf != NULL)
    {
        heap_delete_array(obj->paletteBuf);
    }
    if (obj->tileBuf != NULL)
    {
        heap_delete_array(obj->tileBuf);
    }
    if (obj->bgBuf != NULL)
    {
        heap_delete_array(obj->bgBuf);
    }
    task_remove((struct Task *)obj, kind);
}

/* The layout number of an area. Unlike elsewhere bit 15 of the index is not cut off. */
u8 area_get_layout(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].layout;
}

/* The area number of an entry, with the same trap. */
u8 area_get_area(u32 unused, u16 idx)
{
    return gAreaEntryTable[idx].area;
}

/* Makes an area the current one. */
void field_map_load_area(struct FieldMap *obj, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* The exits of a room. */
struct RoomExit *room_get_exits(u16 index)
{
    return gRoomExits[index];
}

/* How many areas there are. */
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

/* Writes the scroll position of the layers for the next VBlank. */
void field_map_write_scroll(struct FieldMap *obj)
{
    REG_BUF_BG1HOFS = 0x1FF & obj->screenX[0];
    REG_BUF_BG2HOFS = 0x1FF & obj->screenX[1];
    REG_BUF_BG3HOFS = 0x1FF & obj->screenX[2];
    REG_BUF_BG1VOFS = obj->screenY[0] & 0xFF;
    REG_BUF_BG2VOFS = obj->screenY[1] & 0xFF;
    REG_BUF_BG3VOFS = obj->screenY[2] & 0xFF;
}

/* Loads the palettes of the area. Palette 15 belongs to the text. */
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

/* Loads the map's layers and draws them. */
void field_map_load_layers(struct FieldMap *obj)
{
    field_map_write_scroll(obj);
    field_map_load_layouts(obj);
    field_map_load_metatiles(obj, 0);
    field_map_place_layers(obj);
    field_map_draw_layers(obj);
}

/* Loads the collision grid. */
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

/* Loads the 256 kinds of collision tiles of the area. */
void field_map_load_grid_tiles(struct FieldMap *obj)
{
    s32 i;
    u8 tileSet = gAreaLayerCfg.collisionTiles;
    const struct MapTile *src = gMapGridTiles[tileSet];

    for (i = 0; i < 0x100; i++)
        obj->gridTiles[i] = src[i];
}

/* The size of a layer in pixels. */
void field_map_get_layer_size(struct FieldMap *obj, u16 layer, u16 *width, u16 *height)
{
    *width = obj->pixelW[layer];
    *height = obj->pixelH[layer];
}

/* The collision tile with number idx. */
struct MapTile *field_map_get_grid_tile(struct FieldMap *obj, u8 idx)
{
    return &obj->gridTiles[idx];
}

/* The collision tile at (x, y) in metatiles; gMapTileOutside beyond the edges of the map. */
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

/* The number of the collision tile at (x, y). */
u8 field_map_tile_number_at(struct FieldMap *map, s16 x, s16 y)
{
    u16 cellIndex = x + y * map->gridCols;
    return map->grid[cellIndex];
}

/* Where the camera is on a layer. */
void field_map_get_layer_scroll(struct FieldMap *obj, u16 layer, u16 *x, u16 *y)
{
    *x = obj->scrollX[layer];
    *y = obj->scrollY[layer];
}

/* Clears the tile maps and the first tiles in VRAM and drops the buffer for the tiles. */
void field_map_clear_vram(struct FieldMap *obj)
{
    dma_cancel_request(VRAM);
    if (obj->tileBuf != NULL)
    {
        heap_delete_array(obj->tileBuf);
    }
    CpuFastFill(0, (void *)VRAM, 0x8000);
}

/* The task's step: nothing to do. */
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

/* Constructor of a battle's background. BG1 is the ground, which follows the camera at (x, y), and BG0
 * the layer behind it, which can be slower or faster. */
struct BattleMap *battle_bg_init(struct BattleMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                                 struct PaletteFader *fader)
{
    u32 zero;
    u8 backPriority;
    u8 groundPriority;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gBattleMapClass;
    obj->fader = fader;
    obj->bgBuf = heap_new_array(0x2000, 1, gHeapTagBattleBgMap, 0);
    obj->tilemap = heap_new_array(0x800, 1, gHeapTagBattleBgTilemap, 0);
    obj->metatiles = heap_new_array(0x800, 1, gHeapTagBattleBgMetatiles, 0);
    obj->tileBuf = heap_new_array(0x2000, 1, gHeapTagBattleBgTiles, 0);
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
    obj->baseX = (gBattleBgs[obj->selector].backStart >> 4) << 5;
    obj->baseY = (gBattleBgs[obj->selector].backStart & 0xF) << 4;
    switch (gBattleBgs[obj->selector].backMode & BATTLE_BG_SPEED)
    {
    case BATTLE_BG_SPEED_FULL:
        obj->scaleX = 4;
        obj->scaleY = 4;
        obj->driftRate = 4;
        break;
    case BATTLE_BG_SPEED_QUARTER:
        obj->scaleX = 1;
        obj->scaleY = 1;
        obj->driftRate = 1;
        break;
    case BATTLE_BG_SPEED_HALF:
        obj->scaleX = 2;
        obj->scaleY = 2;
        obj->driftRate = 2;
        break;
    case BATTLE_BG_SPEED_DOUBLE:
        obj->scaleX = 8;
        obj->scaleY = 8;
        obj->driftRate = 8;
        break;
    }
    if ((gBattleBgs[obj->selector].backMode & 3) == BATTLE_BG_ONLY_X)
        obj->scaleY = 4;
    else if ((gBattleBgs[obj->selector].backMode & 3) == BATTLE_BG_ONLY_Y)
        obj->scaleX = 4;
    obj->driftPhase = 0;
    obj->backX = (((s16)obj->groundX * obj->scaleX) >> 2) + obj->baseX;
    obj->backY = (((s16)obj->groundY * obj->scaleY) >> 2) + obj->baseY;
    backPriority = gBattleBgs[obj->selector].priorities >> 4;
    groundPriority = gBattleBgs[obj->selector].priorities & 0xF;
    REG_BUF_BG0CNT = gBattleBgPriorities[backPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
    REG_BUF_BG1CNT = gBattleBgPriorities[groundPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));
    return obj;
}

/* One frame of the background: loads it step by step (phase), then moves the camera by what
 * battle_bg_move has asked for and runs the animations. */
void battle_bg_step(struct BattleMap *obj)
{
    const u32 *offsets;
    u8 animIndex;
    u32 part;

    offsets = (const u32 *)gBattleBgTilesets;
    animIndex = gBattleBgs[obj->selector].tileset;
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
        if (gBattleBgs[obj->selector].backMode & BATTLE_BG_DRIFTS)
        {
            obj->driftPhase += obj->driftRate;
            obj->backX +=
                gDriftX[gBattleBgs[obj->selector].backMode & 7] * (obj->driftPhase >> 2) + obj->moveX;
            obj->backY +=
                gDriftY[gBattleBgs[obj->selector].backMode & 7] * (obj->driftPhase >> 2) + obj->moveY;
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

/* Loads the layers and palettes of the background and draws them. */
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
    CpuFastCopy(palettes + offsets[gBattleBgPaletteNumbers[gBattleBgs[obj->selector].palette]], BG_PALETTE(0),
                0x100);
    gSys.bgPalDirty = 0x7FFF;
}

/* Loads the layouts of the two layers, 32 x 16 metatiles each. A layer without one is empty. */
void battle_bg_load_layouts(struct BattleMap *obj)
{
    u8 *layouts;
    u8 set;
    u16 layer;
    u16 row;
    u16 col;

    layouts = (u8 *)gBattleBgLayouts;
    set = gBattleBgs[obj->selector].layouts;
    for (layer = 0; layer <= 1; layer++)
    {
        u16 layout = gBattleBgLayoutSets[set][layer];

        if (layout != 0xFFFF)
        {
            u8 *grid = layouts + gBattleBgLayouts[layout];

            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    obj->tilemap[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
                }
            }
        }
        else
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    obj->tilemap[(row << 5) + ((layer << 9) + col)] = 0;
                }
            }
        }
    }
}

/* Draws the layers. */
void battle_bg_draw_layers(struct BattleMap *obj)
{
    u8 layoutSet;
    u16 layer;
    u16 row;
    u16 col;

    layoutSet = gBattleBgs[obj->selector].layouts;
    for (layer = 0; layer < 2; layer++)
    {
        if (gBattleBgLayoutSets[layoutSet][layer] != NO_LAYOUT)
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    battle_bg_draw_metatile(obj, layer, col, row,
                                            obj->tilemap[(row << 5) + (layer << 9) + col]);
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

    tile &= 0x3FF;
    metatiles = map->metatiles;

    FIND_METATILE(top, bottom, layer, col, row);
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

/* Loads the metatiles of the background. */
void battle_bg_load_metatiles(struct BattleMap *obj)
{
    const u8 *sets = (const u8 *)gBattleBgMetatileSets;
    u8 pair = gBattleBgs[obj->selector].metatiles;
    const u16 *src = (const u16 *)(sets + gBattleBgMetatileSets[gBattleBgMetatilePairs[pair][0]]);
    u16 i;

    for (i = 0; i < 0x400; i++)
        obj->metatiles[0][i] = src[i];
}

/* Lets the camera move by (x, y) pixels in the next step. */
void battle_bg_move(struct BattleMap *obj, s32 x, s32 y)
{
    obj->moveX = x;
    obj->moveY = y;
}

/* Writes the scroll position of the layers for the next VBlank. */
void battle_bg_write_scroll(struct BattleMap *obj)
{
    REG_BUF_BG0HOFS = obj->backX & 0x1FF;
    REG_BUF_BG1HOFS = obj->groundX & 0x1FF;
    REG_BUF_BG0VOFS = obj->backY & 0xFF;
    REG_BUF_BG1VOFS = obj->groundY & 0xFF;
}

/* Destructor of a battle's background. */
void battle_bg_destroy(struct BattleMap *obj, u32 kind)
{
    obj->task.vtable = gBattleMapClass;
    dma_cancel_request(0x06000000);
    if (obj->tileBuf != NULL)
        heap_delete_array(obj->tileBuf);
    if (obj->metatiles != NULL)
        heap_delete_array(obj->metatiles);
    if (obj->tilemap != NULL)
        heap_delete_array(obj->tilemap);
    if (obj->bgBuf != NULL)
        heap_delete_array(obj->bgBuf);
    task_remove(&obj->task, kind);
}

/* Starts the animations of the background that change rectangles of metatiles. Never used, like
 * battle_bg_step_rect_anims. */
void battle_bg_load_rect_anims(struct BattleMap *obj)
{
    u8 listIndex = gBattleBgs[obj->selector].anims;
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

/* One frame of these animations. */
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

/* Puts a rectangle of metatiles on a layer: its place (x and y in a byte each), its size, then the
 * numbers. A 0 leaves what is there. */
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

/* One frame of the tile animations, unless they are stopped. */
void battle_bg_step_tile_anims(struct BattleMap *obj)
{
    u8 i;

    if (obj->animLock == 0)
    {
        for (i = 0; i < 0x10; i++)
            UPDATE_MAP_ANIM(obj->anim[i], obj, battle_bg_upload_tiles);
    }
}

/* Starts the tile animations of the background. */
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
    anims = gMapTileAnims[gBattleBgs[obj->selector].anims];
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

/* Starts the palette animations of the background. */
void battle_bg_start_palette_anims(struct BattleMap *obj)
{
    u8 i;

    for (i = 0; i < 4; i++)
        obj->paletteAnims[i] = 0xFF;

    if (obj->fader != NULL)
    {
        u8 listIndex = gBattleBgs[obj->selector].paletteAnims;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                {
                    obj->paletteAnims[i] =
                        sprite_alloc(obj->fader, 0xFF, list[i].anim | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
                }
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Copies the tiles of an animation's frame to VRAM. */
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gMapAnimTiles + gMapAnimTiles[tileset], (void *)(0x06000000 + tileSlot * 0x20),
                      tileCount * 0x20, 0x20, 0);
}

/* One frame of the tile animations. */
void field_map_step_tile_anims(struct FieldMap *obj)
{
    u8 i;

    for (i = 0; i < 0x10; i++)
        UPDATE_MAP_ANIM(obj->anim[i], obj, field_map_upload_tiles);
}

/* Starts the tile animations of the map. */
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

/* Starts tile animation animId of the map in a free slot. It checks the wrong animation for being one
 * that is started on demand: the one with the number of the slot. */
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

/* Makes the changes to the map again whose event flag is set. */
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
            if (list[i].flag != MAP_CHANGE_NO_FLAG)
            {
                u16 flag = list[i].flag;

                if (test_flag(gSaveData->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag) == 1)
                    field_map_make_change(obj, i);
            }
        } while (!list[i++].last);
    }
}

/* Makes a change to the map and sets its event flag. */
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
        if (list[index].flag != MAP_CHANGE_NO_FLAG)
        {
            u16 flag = list[index].flag;

            set_flag(gSaveData->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag, 1);
        }
        obj->changed = 1;
    }
}

/* Puts a rectangle of metatiles on a layer (see battle_bg_put_rect) and draws what is on the screen. */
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

/* Starts the animation of the map's transparency, if it has one. */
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

/* One frame of the transparency. */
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

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + DIV(((s16)to - (s16)from) * step, (s16)steps);
}

/* Starts the palette animations of the map. */
void field_map_start_palette_anims(struct FieldMap *obj)
{
    u8 i;

    for (i = 0; i < 4; i++)
        obj->paletteAnims[i] = 0xFF;

    if (obj->fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.spriteSet;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                {
                    obj->paletteAnims[i] =
                        sprite_alloc(obj->fader, 0xFF, list[i].anim | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
                }
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Constructor of the gradient behind a map: colour 0 of the background for each line, blended from the
 * first three colours of the map's palettes. seg2Len is too long, as seg1Len is subtracted from a line
 * and not from a length. Never used. */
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
    gGradientColors = heap_new_array(0x280, 1, gHeapTagGradientColors, 0);
    gGradientLines = heap_new_array(0x280, 0, gHeapTagGradientLines, 0);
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

/* Lets the lines of a layer wave as the area says (gMapWaves). Never used. */
void field_map_start_waves(struct FieldMap *obj)
{
    if (obj->lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const struct MapWave *table;

        slot &= 0x1F;
        table = gMapWaves;
        obj->waveLayer = table[slot].layer;
        obj->waveFreq = table[slot].freq;
        obj->waveAmp = table[slot].amp;
        obj->waveTop = table[slot].top;
        obj->waveBottom = table[slot].bottom;
        obj->waveSpeed = table[slot].speed;
        obj->waveMode = table[slot].mode;
        obj->wavePhase = 0;
        obj->lineScrollOn = 1;
        gWaveLines = heap_new_array(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_new_array(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_vblank_handler(waves_vblank, 0);
    }
}

/* Lets the main layer wave above line 152 of the map, more and more. */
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
        gWaveLines = heap_new_array(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_new_array(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_vblank_handler(waves_vblank_bg3, 0);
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

/* The same with the waves at their full height from the start. */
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
        gWaveLines = heap_new_array(0x500, 1, gHeapTagWaveLines, 0);
        gWaveLinesShown = heap_new_array(0x500, 0, gHeapTagWaveLinesShown, 0);
        for (i = 0; i < 160; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = obj->screenX[obj->waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = obj->screenY[obj->waveLayer];
        }
        field_map_step_waves(obj);
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* How far line t of the screen is moved */
#define SCAN_WAVE(t, freq, amp) (((gSineTable[((t) * (freq)) & 0xFF] / 64) * (amp)) / 256)

/* Works the waves out for the next frame. */
void field_map_step_waves(struct FieldMap *obj)
{
    u32 phaseA;
    u32 phaseB;
    u16 i;
    u8 k;
    u32 *scanlines;
    u32 base;

    base = obj->screenX[obj->waveLayer] + (obj->screenY[obj->waveLayer] << 16);
    scanlines = (u32 *)gWaveLines;
    for (k = 0; k <= 0x9F; k++)
        scanlines[k] = base;

    phaseA = obj->wavePhase >> 2;
    phaseB = obj->wavePhaseY >> 2;
    if (obj->waveMode == 0)
    {
        for (i = obj->waveTop; i <= obj->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                obj->screenX[obj->waveLayer] +
                SCAN_WAVE(i + phaseA + obj->screenY[obj->waveLayer], obj->waveFreq, obj->waveAmp);
        }
    }
    else if (obj->waveMode == 1)
    {
        u16 j;

        for (j = obj->waveTop; j <= obj->waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                obj->screenY[obj->waveLayer] +
                SCAN_WAVE(j + phaseA + obj->screenY[obj->waveLayer], obj->waveFreq, obj->waveAmp);
        }
    }
    else if (obj->waveMode == 2)
    {
        WAVE_RANGE_UPDATE(obj);
        for (i = obj->waveTop; i <= obj->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                obj->screenX[obj->waveLayer] +
                SCAN_WAVE(i + phaseA + obj->screenY[obj->waveLayer], obj->waveFreq, obj->waveAmp);
            gWaveLines[i * 2 + 1] =
                obj->screenY[obj->waveLayer] +
                SCAN_WAVE(i + phaseB + obj->screenY[obj->waveLayer], obj->waveFreqY, obj->waveAmpY);
        }
    }
    else
    {
        WAVE_RANGE_UPDATE(obj);
        if (++obj->waveGrowTimer > 0x1D)
        {
            obj->waveGrowTimer = 0;
            if (obj->waveAmpY <= 3)
                obj->waveAmpY++;
            else if (obj->waveAmp <= 1)
                obj->waveAmp++;
        }
        for (i = obj->waveTop; i <= obj->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                obj->screenX[obj->waveLayer] +
                SCAN_WAVE(i + phaseA + obj->screenY[obj->waveLayer], obj->waveFreq, obj->waveAmp);
            gWaveLines[i * 2 + 1] =
                obj->screenY[obj->waveLayer] +
                SCAN_WAVE(i + phaseB + obj->screenY[obj->waveLayer], obj->waveFreqY, obj->waveAmpY);
        }
    }

    obj->wavePhase += obj->waveSpeed;
    obj->wavePhaseY += obj->waveSpeedY;
}

/* At the VBlank: sets HBlank DMA up that scrolls BG3 line by line. */
void waves_vblank_bg3(void)
{
    vu16 *bgOffsetRegs = (vu16 *)0x04000014;
    u32 bg3Hofs = (u32)&bgOffsetRegs[4];

    bgOffsetRegs[4] = gWaveLinesShown[0];
    bgOffsetRegs[5] = gWaveLinesShown[1];
    CpuFastCopy(gWaveLines, gWaveLinesShown, 0x280);
    DMA_START(0, gWaveLinesShown + 1, bg3Hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* The same for the layer that gMapWaves names. */
void waves_vblank(void)
{
    u32 index = gAreaLayerCfg.lineScroll & 0x1F;
    u32 bgOffset = gMapWaves[index].layer << 2;
    vu16 *hofs = (vu16 *)(REG_ADDR_BG1HOFS + bgOffset);
    u16 *lines = gWaveLinesShown;

    *hofs = lines[0];
    *(vu16 *)(bgOffset + REG_ADDR_BG1VOFS) = lines[1];
    CpuFastCopy(gWaveLines, lines, 0x280);
    DMA_START(0, gWaveLinesShown + 1, hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* Ends the waves. */
void field_map_stop_waves(struct FieldMap *obj)
{
    *(vu16 *)0x040000BA = 0;
    set_vblank_handler(NULL, 0);
    if (gWaveLinesShown != NULL)
        heap_delete_array(gWaveLinesShown);
    if (gWaveLines != NULL)
        heap_delete_array(gWaveLines);
    obj->lineScrollOn = 0;
}

/* At the VBlank: sets HBlank DMA up that changes colour 0 line by line. */
void map_gradient_vblank(void)
{
    *(vu16 *)BG_PLTT = *gGradientLines;
    DMA_START(0, gGradientLines + 1, BG_PLTT, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* The task's step: nothing to do. */
void map_gradient_nop(void)
{
}

/* Destructor of a map's gradient. */
void map_gradient_destroy(struct GradientTask *obj, u32 taskKind)
{
    obj->task.vtable = gMapGradientClass;
    *(vu16 *)0x040000BA = 0;
    set_vblank_handler(NULL, 0);
    obj->active = 0;
    if (gGradientLines != NULL)
        heap_delete_array(gGradientLines);
    if (gGradientColors != NULL)
        heap_delete_array(gGradientColors);
    task_remove(&obj->task, taskKind);
}

/* Stops a palette animation. restore set: the palette gets its old colours back. */
void field_map_stop_palette_anim(struct FieldMap *obj, u8 slot, u8 restore)
{
    menu_entry_refresh(obj->fader, obj->paletteAnims[slot], restore);
}

/* Starts a palette animation that is started on demand. */
void field_map_start_palette_anim(struct FieldMap *obj, u8 slot)
{
    if (obj->fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.spriteSet;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL && list[slot].flags & PALETTE_ANIM_ON_DEMAND)
        {
            obj->paletteAnims[slot] =
                sprite_alloc(obj->fader, 0xFF, list[slot].anim | 0x5000, 0xFF, 0xFFFF, 0xFFFF);
        }
    }
}

/* Changes a rectangle of the collision grid: x, y, width and height, then the numbers of the tiles. */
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

/* Makes all changes of a group. */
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

/* Makes all changes with an id. */
void field_map_make_changes_by_id(struct FieldMap *obj, u16 id)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].id == id)
                field_map_make_change(obj, index);
        } while (!list[index++].last);
    }
}

/* Replaces `count` metatiles from number `first` on. Never used. */
void field_map_set_metatiles(struct FieldMap *obj, u16 first, u16 count, u16 *src)
{
    u16 i;

    first *= 4;
    for (i = 0; i < count * 4; i++)
        ((u16 *)obj->metatiles)[first + i] = src[i];
}

/* Copies the tiles of an animation's frame to VRAM. */
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const u8 *src = (const u8 *)gMapAnimTiles + gMapAnimTiles[frameIndex];

    dma_copy_or_queue(src, (void *)(0x06004000 + vramTile * 0x20), tileCount * 0x20, 0x20, 0);
}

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
    STORE_NEW(wipe->tiles, heap_new_array(0x200, 1, gHeapTagRingWipeTiles, 0));
    fill = gRingWipes[mode].fill;
    cpu_fast_set(&fill, wipe->tiles, CPU_SET_SRC_FIXED | 0x200 / 4);
    dma_copy_or_queue(wipe->tiles, (void *)0x06003E00, 0x200, 0x20, 2);
    STORE_NEW(wipe->map, heap_new_array(0x500, 1, gHeapTagRingWipeMap, 0));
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
 */
static inline void end_ring_wipe(struct RingWipe *wipe)
{
    wipe->active = 0;
    if (wipe->tiles != NULL)
        heap_delete_array(wipe->tiles);
    if (wipe->map != NULL)
        heap_delete_array(wipe->map);
    if (gRingWipes[wipe->mode].uncovers)
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
}

/* One frame of a wipe: the next ring starts and the rings before it go one step on. Returns 0 when it is
 * over. */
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

/* Ends a wipe. */
void ring_wipe_end(struct RingWipe *wipe)
{
    end_ring_wipe(wipe);
}

/* Destructor of struct RingWipe; destroyFlags bit 0: frees the object. */
void ring_wipe_destroy(struct RingWipe *wipe, u32 destroyFlags)
{
    if (destroyFlags & 1)
        heap_delete(wipe);
}

/* Constructor of struct RingWipe. */
struct RingWipe *ring_wipe_init(struct RingWipe *wipe)
{
    wipe->active = 0;
    return wipe;
}

/* Constructor of the map of the map menu. */
struct MenuMap *menu_map_init(struct MenuMap *obj, u8 kind, const u8 *tag, u16 selector, u16 y, u16 x,
                              void *menu)
{
    u32 zero;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gMenuMapClass;
    obj->menu = menu;
    STORE_NEW(obj->bgBuf, heap_new_array(0x3000, 1, gHeapTagMenuMapBg, 0));
    STORE_NEW(obj->tilemap, heap_new_array(0x3000, 1, gHeapTagMenuMapTilemap, 0));
    STORE_NEW(obj->metatiles, heap_new_array(0x2800, 1, gHeapTagMenuMapMetatiles, 0));
    STORE_NEW(obj->tileBuf, heap_new_array(0x2000, 1, gHeapTagMenuMapTiles, 0));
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

/* One frame of the map: loads it step by step (phase), then runs its tile animations. */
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

/* Loads the palettes of the area. Those that are all black are left out, so that what the menu has there
 * stays. */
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

/* Loads the layouts of the map's layers. */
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

/* Draws the layers, 32 x 16 metatiles each. */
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

/* Draws a metatile (four tiles) at (col, row) of a layer. */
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

/* One frame of the tile animations. */
void menu_map_step_tile_anims(struct MenuMap *obj)
{
    u8 i;

    for (i = 0; i < 0x20; i++)
        UPDATE_MAP_ANIM(obj->anim[i], obj, menu_map_upload_tiles);
}

/* Stops all tile animations. */
void menu_map_clear_tile_anims(struct MenuMap *obj)
{
    u8 i;
    u8 j;

    for (i = 0; i < 0x20; i++)
    {
        CLEAR_MAP_ANIM(obj->anim[i], j);
    }
}

/* Starts the tile animations of the map, in the second 16 slots if BG2 has no layout. */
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

/* Starts tile animation entryId, with the same mistake as field_map_start_tile_anim. */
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

/* Copies the tiles of an animation's frame to VRAM. */
void menu_map_upload_tiles(struct MenuMap *obj, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gMapAnimTiles + gMapAnimTiles[tileset], (void *)(0x06004000 + tileSlot * 0x20),
                      tileCount * 0x20, 0x20, 0);
}

/* Makes an area the current one. */
void menu_map_load_area(struct MenuMap *obj, u16 areaIdx)
{
    const struct AreaEntry *entry = &gAreaEntryTable[areaIdx];

    gAreaLayerCfg = *entry;
}

/* Loads the metatiles of the map. */
void menu_map_load_metatiles(struct MenuMap *obj, u32 unused)
{
    u16 i;
    u8 pair;
    const u8 *sets;
    const u32 *offsets;
    const u16 *src;

    sets = (const u8 *)gMapMetatileSets;
    offsets = gMapMetatileSets;
    pair = gAreaLayerCfg.metatileSet;
    src = (const u16 *)(sets + offsets[gMapMetatilePairs[pair].low]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][i] = src[i];
    }
    src = (const u16 *)(sets + offsets[gMapMetatilePairs[pair].high]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->metatiles[0][0x800 + i] = src[i];
    }
}

/* Loads the layers of the map and draws them. */
void menu_map_draw(struct MenuMap *obj)
{
    menu_map_load_layouts(obj);
    menu_map_load_metatiles(obj, 0);
    menu_map_draw_layers(obj);
    dma_copy_or_queue(obj->bgBuf, (void *)0x06000000, 0x3000, 0x20, 0);
}

/* Changes to another map: it is loaded from the start again. */
void menu_map_change(struct MenuMap *obj, u16 selector)
{
    obj->phase = 0xFFFB;
    obj->selector = selector;
    menu_map_load_area(obj, obj->selector);
}

/* Destructor of the map. */
void menu_map_destroy(struct MenuMap *obj, u32 kind)
{
    obj->task.vtable = gMenuMapClass;
    dma_cancel_request(0x06000000);
    if (obj->tileBuf != NULL)
    {
        heap_delete_array(obj->tileBuf);
    }
    if (obj->metatiles != NULL)
    {
        heap_delete_array(obj->metatiles);
    }
    if (obj->tilemap != NULL)
    {
        heap_delete_array(obj->tilemap);
    }
    if (obj->bgBuf != NULL)
    {
        heap_delete_array(obj->bgBuf);
    }
    task_remove((struct Task *)obj, kind);
}
