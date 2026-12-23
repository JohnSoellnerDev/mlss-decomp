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
#include "struct/area_entry.h"
#include "menu/menu_objects.h"
#include "struct/map_tile.h"

struct MapTile;

#define NO_LAYOUT 0xFFFF
#define NO_GRADIENT 0xFF
#define NO_PALETTE_ANIM 0xFF

/* Sizes of the buffers of a map in memory */
#define MAP_BG_SIZE 0x3000 /* three layers of two screens */
#define MAP_TILEMAP_SIZE 0x3000
#define MAP_METATILES_SIZE 0x2800
#define MAP_GRID_SIZE 0x1000
#define MAP_GRID_TILES_SIZE 0x400
#define MAP_TILE_PART_SIZE 0x2000 /* a tileset comes in three parts. */
#define BATTLE_BG_MAP_SIZE 0x2000
#define BATTLE_BG_TILE_PART_SIZE 0x2000
#define METATILE_SET_SIZE 0x800 /* tiles; four of them are a metatile */
#define WAVE_LINES_SIZE (SCREEN_HEIGHT * 4)
#define GRADIENT_LINES_SIZE (SCREEN_HEIGHT * 2)

/* Where they go in VRAM */
#define TILE_SIZE_4BPP 32
#define MAP_TILE_VRAM(tile) ((void *)(VRAM + 0x4000 + (tile) * TILE_SIZE_4BPP))
#define MAP_TILE_PART_VRAM(part) ((void *)(VRAM + 0x4000 + (part) * MAP_TILE_PART_SIZE))
#define BATTLE_BG_VRAM ((void *)(VRAM + 0xD000))

/* gSys.bgPalDirty: all palettes but the last, which belongs to the text */
#define BG_PALETTES_BUT_TEXT 0x7FFF

/* The bits of the three components of a colour */
#define RGB_RED 0x1F
#define RGB_GREEN 0x3E0
#define RGB_BLUE 0x7C00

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
extern const u32 gMapLayouts[];
extern const u8 gHeapTagFieldMapBg[];
extern const u8 gHeapTagFieldMapTilemap[];
extern const u8 gHeapTagFieldMapMetatiles[];
extern const u8 gHeapTagFieldMapGrid[];
extern const u8 gHeapTagFieldMapGridTiles[];
extern const u32 gMapTilesets[];
extern const u8
    gMapTilesetParts[]; /* 4 bytes for each tileset: its three parts in gMapTilesets, or NO_TILE_PART */
extern struct UnpackJob gTileUnpackJob;
extern struct RoomExit *const gRoomExits[];
extern const u8 gRingWipeTaskClass[];
extern const u8 gMapPictureClass[];
extern struct MapTile gMapTileOutside[];
extern const u32 gCollisionGrids[];
extern const u8 gHeapTagMapPictureTilemap[];
extern const u8 gHeapTagMapPictureMetatiles[];
extern const u8 gHeapTagMapPictureBg[];
extern const u8 gHeapTagMapPictureTiles[];
extern const u8 gHeapTagMapPicturePalette[];
extern struct AreaEntry gCurAreaEntry;
extern const struct BattleBg gBattleBgs[];
extern const u32 gBattleBgPalettesGbp[];
extern const u32 gBattleBgPalettes[];
extern const u8 gBattleBgPaletteNumbers[];
extern const u32 gMapPalettes[];
extern const u32 gMapPalettesGbp[];
extern const u8 gMapPaletteNumbers[];
extern const struct MapTile *const gMapGridTiles[];
extern const u8 gHeapTagBattleBgMap[];
extern const u8 gHeapTagBattleBgTilemap[];
extern const u8 gHeapTagBattleBgMetatiles[];
extern const u8 gHeapTagBattleBgTiles[];
extern const u16 gBattleBgPriorities[];
extern const u32 gBattleBgTilesets[];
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

/* A layer scrolls only as far as the map goes. */
#define CLAMP_LAYER_SCROLL(map, layer)                                         \
    {                                                                          \
        if ((map)->scrollX[layer] < 0)                                         \
            (map)->scrollX[layer] = 0;                                         \
        else if ((map)->scrollX[layer] > (map)->pixelW[layer] - SCREEN_WIDTH)  \
            (map)->scrollX[layer] = (map)->pixelW[layer] - SCREEN_WIDTH;       \
        if ((map)->scrollY[layer] < 0)                                         \
            (map)->scrollY[layer] = 0;                                         \
        else if ((map)->scrollY[layer] > (map)->pixelH[layer] - SCREEN_HEIGHT) \
            (map)->scrollY[layer] = (map)->pixelH[layer] - SCREEN_HEIGHT;      \
    }

/* Starts animation `anim` of table 5 of the fader; the result is its slot there. */
#define START_PALETTE_ANIM(map, anim) \
    palette_anim_start((map)->fader, 0xFF, (anim) | 0x5000, 0xFF, 0xFFFF, 0xFFFF)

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
struct FieldMap *field_map_init(struct FieldMap *map, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                                struct PaletteFader *fader)
{
    u32 zero;
    s16 i;
    task_insert(&map->task, kind, tag);
    map->task.vtable = gFieldMapClass;
    map->fader = fader;
    map->phase = MAP_PHASE_START;
    map->selector = selector;
    map->startX = x;
    map->startY = y;
    STORE_NEW(map->bgBuf, heap_new_array(MAP_BG_SIZE, 1, gHeapTagFieldMapBg, 0));
    STORE_NEW(map->tilemap, heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagFieldMapTilemap, 0));
    STORE_NEW(map->metatiles, heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagFieldMapMetatiles, 0));
    STORE_NEW(map->grid, heap_new_array(MAP_GRID_SIZE, 1, gHeapTagFieldMapGrid, 0));
    STORE_NEW(map->gridTiles, heap_new_array(MAP_GRID_TILES_SIZE, 1, gHeapTagFieldMapGridTiles, 0));
    STORE_NEW(map->tileBuf, heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagFieldMapTiles, 0));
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
    {
        field_map_stop_waves(map);
    }
    dma_cancel_request(VRAM);
    if (map->tileBuf != NULL)
    {
        heap_delete_array(map->tileBuf);
    }
    if (map->gridTiles != NULL)
    {
        heap_delete_array(map->gridTiles);
    }
    if (map->grid != NULL)
    {
        heap_delete_array(map->grid);
    }
    if (map->metatiles != NULL)
    {
        heap_delete_array(map->metatiles);
    }
    if (map->tilemap != NULL)
    {
        heap_delete_array(map->tilemap);
    }
    if (map->bgBuf != NULL)
    {
        heap_delete_array(map->bgBuf);
    }
    task_remove((struct Task *)map, mode);
}

/* Loads the map's graphics to VRAM again, after something else was there. The layers are still in memory. */
void field_map_reload_vram(struct FieldMap *map)
{
    map->phase = MAP_PHASE_START;
    map->loaded = 1;
    STORE_NEW(map->tileBuf, heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagFieldMapTiles, 0));
    CpuFastFill(0, map->tileBuf, MAP_TILE_PART_SIZE);
    set_map_bg_controls();
}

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

#define NO_TILE_PART 0xFF

/* Queues packed tiles for unpacking; gTileUnpackJob.state is UNPACK_DONE when they are ready. */
#define UNPACK_TILES(source, dest)          \
    {                                       \
        gTileUnpackJob.src = source;        \
        gTileUnpackJob.dst = dest;          \
        gTileUnpackJob.unused = 0;          \
        submit_unpack_job(&gTileUnpackJob); \
    }

/* One frame of the map: loads it step by step (phase), then scrolls it and runs its animations. */
void field_map_step(struct FieldMap *map)
{
    const u8 *tiles = (const u8 *)gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;
    u32 zero;

    map->changed = 0;
    switch (map->phase)
    {
    case MAP_PHASE_START:
        *&map->bgDirty = 1;
        field_map_load_palettes(map);
        zero = 0;
        gTileUnpackJob.state = zero;
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4]), map->tileBuf);
        }
        map->phase++;
        break;
    case MAP_PHASE_TILES_1:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(0), MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = 0;
        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4 + 1]), map->tileBuf);
        }
        map->phase++;
        break;
    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(1), MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = 0;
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
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(2), MAP_TILE_PART_SIZE);
        map->phase++;
        break;
    case MAP_PHASE_LAYERS:
        if (map->loaded == 0)
        {
            field_map_load_layers(map);
        }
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
        {
            field_map_step_waves(map);
        }
        break;
    }

    if (map->bgDirty != 0)
    {
        dma_copy_or_queue(map->bgBuf, (void *)VRAM, MAP_BG_SIZE, 0x20, 0);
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
            if ((map->stepX[i] != 0) || (map->stepY[i] != 0))
            {
                field_map_scroll_layer(map, i, map->stepX[i], map->stepY[i]);
            }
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

/* Draws all layers around the camera. When the camera is near the bottom ncols shrinks instead of nrows, a mistake. */
void field_map_draw_layers(struct FieldMap *map)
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
    map->bgDirty = 1;
    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        {
            continue;
        }
        if (map->layerFlags[layer] & MAP_LAYER_WRAPS)
        {
            stride = map->stride[layer];
            col0 = (map->scrollX[layer] >> 4) - 1;
            new_var = map->scrollY[layer] >> 4;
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
                        col += map->mapCols[layer];
                    }

                    while (row < 0)
                    {
                        row += map->mapRows[layer];
                    }

                    col = col % map->mapCols[layer];
                    row = row % map->mapRows[layer];
                    field_map_draw_metatile(map, layer, col0 + x, row0 + y,
                                            map->tilemap[((layer << 11) + (row * stride)) + col]);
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
            {
                ncols--;
            }
            if (map->scrollY[layer] >> 4 == 0)
            {
                nrows = 12;
                row0++;
            }
            if ((map->scrollY[layer] >> 4) + 10 > map->mapRows[layer])
            {
                ncols--;
            }
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    field_map_draw_metatile(map, layer, x + col0, y + row0,
                                            map->tilemap[(y + row0) * stride + (layer << 11) + x + col0]);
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
    {
        map->metatiles[0][i] = src[i];
    }
    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
    {
        map->metatiles[0][METATILE_SET_SIZE + i] = src[i];
    }
    variant = gAreaLayerCfg.changeSet;
    if (variant != 0)
    {
        const u8 *changeSets = (const u8 *)gMapChangeMetatileSets;

        src = ENTRY_AT(changeSets, gMapChangeMetatileSets, gMapChanges[variant].set);
        for (i = 0; i < METATILE_SET_SIZE / 2; i++)
        {
            map->metatiles[0][2 * METATILE_SET_SIZE + i] = src[i];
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
void field_map_scroll_layer(struct FieldMap *map, u16 layer, s16 dx, s16 dy)
{
    u8 wrap = map->layerFlags[layer] & MAP_LAYER_WRAPS;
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
        oldCol = map->scrollX[layer] >> 4;
        oldRow = map->scrollY[layer] >> 4;
        map->scrollX[layer] += dx;
        map->scrollY[layer] += dy;
        CLAMP_LAYER_SCROLL(map, layer);
        newCol = map->scrollX[layer] >> 4;
        newRow = map->scrollY[layer] >> 4;
        if (newCol > oldCol)
        {
            for (i = oldCol + 1; i <= newCol; i++)
            {
                if (i < (map->mapCols[layer] - 16))
                {
                    field_map_draw_column(map, layer, i + 16, newRow - 1);
                }
            }
        }
        else if (newCol < oldCol)
        {
            for (i = oldCol - 1; i >= newCol; i--)
            {
                if (i > 0)
                {
                    field_map_draw_column(map, layer, i - 1, newRow - 1);
                }
            }
        }
        if (newRow > oldRow)
        {
            for (i = oldRow + 1; i <= newRow; i++)
            {
                if (i < (map->mapRows[layer] - 11))
                {
                    field_map_draw_row(map, layer, newCol - 1, i + 11);
                }
            }
        }
        else if (newRow < oldRow)
        {
            for (i = oldRow - 1; i >= newRow; i--)
            {
                if (i > 0)
                {
                    field_map_draw_row(map, layer, newCol - 1, i - 1);
                }
            }
        }
        map->screenX[layer] = map->scrollX[layer];
        map->screenY[layer] = map->scrollY[layer];
    }
    else
    {
        oldDstCol = map->screenX[layer] >> 4;
        oldDstRow = map->screenY[layer] >> 4;
        map->screenX[layer] += dx;
        map->screenY[layer] += dy;
        newDstCol = map->screenX[layer] >> 4;
        newDstRow = map->screenY[layer] >> 4;
        oldCol = map->scrollX[layer] >> 4;
        oldRow = map->scrollY[layer] >> 4;
        map->scrollX[layer] += dx;
        map->scrollY[layer] += dy;
        if (map->scrollX[layer] < 0)
        {
            map->scrollX[layer] += map->pixelW[layer];
        }
        else if (map->scrollX[layer] >= map->pixelW[layer])
        {
            map->scrollX[layer] -= map->pixelW[layer];
        }
        if (map->scrollY[layer] < 0)
        {
            map->scrollY[layer] += map->pixelH[layer];
        }
        else if (map->scrollY[layer] >= map->pixelH[layer])
        {
            map->scrollY[layer] -= map->pixelH[layer];
        }
        newCol = map->scrollX[layer] >> 4;
        newRow = map->scrollY[layer] >> 4;
        if ((dx > 0) && (newDstCol != oldDstCol))
        {
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(map, layer, ((oldCol + 16) + i) % map->mapCols[layer],
                                              newRow - 1, (oldDstCol + 16) + i, newDstRow - 1);
            }
        }
        else if ((dx < 0) && (newDstCol != oldDstCol))
        {
            dx = -dx;
            for (i = 0; i < ((dx / 16) + 1); i++)
            {
                field_map_draw_wrapped_column(map, layer, ((oldCol - 1) - i) % map->mapCols[layer],
                                              newRow - 1, (oldDstCol - 1) - i, newDstRow - 1);
            }
        }
        if ((dy > 0) && (newDstRow != oldDstRow))
        {
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    map, layer, newCol - 1, ((oldRow + 11) + i) % map->mapRows[layer], newDstCol - 1,
                    (oldDstRow + i) + 11);
            }
        }
        else if ((dy < 0) && (newDstRow != oldDstRow))
        {
            dy = -dy;
            for (i = 0; i < ((dy / 16) + 1); i++)
            {
                ((void (*)(struct FieldMap *, u16, s16, s16, s16, s16))field_map_draw_wrapped_row)(
                    map, layer, newCol - 1, ((oldRow - 1) - i) % map->mapRows[layer], newDstCol - 1,
                    (oldDstRow - i) - 1);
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
    topLeft = layer * 0x800 + blockRow * 0x40;
    bottomLeft = layer * 0x800 + (blockRow * 2 + 1) * 0x20;
    topRight = layer * 0x800 + blockRow * 0x40 + 0x400;
    bottomRight = layer * 0x800 + (blockRow * 2 + 1) * 0x20 + 0x400;
    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;
    stride = map->stride[layer];
    if (col < 0)
        col = 0;
    start = layer * 0x800 + row * stride + col;
    for (i = 0; i < 18; i++)
    {
        u16 x = i + col;

        if (x & 0x10)
        {
            x &= 0xF;
            map->bgBuf[topRight + (x << 1)] = metatiles[map->tilemap[start + i]][0];
            map->bgBuf[topRight + (x << 1) + 1] = metatiles[map->tilemap[start + i]][1];
            map->bgBuf[bottomRight + (x << 1)] = metatiles[map->tilemap[start + i]][2];
            map->bgBuf[bottomRight + (x << 1) + 1] = metatiles[map->tilemap[start + i]][3];
        }
        else
        {
            x &= 0xF;
            map->bgBuf[topLeft + (x << 1)] = metatiles[map->tilemap[start + i]][0];
            map->bgBuf[topLeft + (x << 1) + 1] = metatiles[map->tilemap[start + i]][1];
            map->bgBuf[bottomLeft + (x << 1)] = metatiles[map->tilemap[start + i]][2];
            map->bgBuf[bottomLeft + (x << 1) + 1] = metatiles[map->tilemap[start + i]][3];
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
    left = layer * 0x800 + blockCol * 2;
    right = layer * 0x800 + blockCol * 2 + 0x400;
    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;
    stride = map->stride[layer];
    if (row < 0)
        row = 0;
    start = layer * 0x800 + row * stride + col;
    for (i = 0; i < 13; i++)
    {
        s16 y = (i + row) & 0xF;

        y <<= 6;
        if (col & 0x10)
        {
            map->bgBuf[right + y] = metatiles[map->tilemap[start]][0];
            map->bgBuf[right + y + 1] = metatiles[map->tilemap[start]][1];
            map->bgBuf[right + y + 0x20] = metatiles[map->tilemap[start]][2];
            map->bgBuf[right + y + 0x21] = metatiles[map->tilemap[start]][3];
        }
        else
        {
            map->bgBuf[left + y] = metatiles[map->tilemap[start]][0];
            map->bgBuf[left + y + 1] = metatiles[map->tilemap[start]][1];
            map->bgBuf[left + y + 0x20] = metatiles[map->tilemap[start]][2];
            map->bgBuf[left + y + 0x21] = metatiles[map->tilemap[start]][3];
        }
        start += stride;
    }
}

/* The same as field_map_draw_row for a layer that wraps: (col, row) is the place on the map, (dstCol,
 * dstRow) that on the screen. */
void field_map_draw_wrapped_row(struct FieldMap *map, u16 layer, u16 col, u16 row, u16 dstCol, u16 dstRow)
{
    u16 stride;
    u16 i;
    u16 size;
    s16 y;

    map->bgDirty = 1;
    if (LAYER_LAYOUT(map, layer) == NO_LAYOUT)
        return;
    stride = map->stride[layer];
    if ((s16)row < 0)
    {
        size = map->mapRows[layer];
        y = size + row;
    }
    else
    {
        if ((s16)row >= map->mapRows[layer])
            row -= map->mapRows[layer];
        y = row;
    }
    if ((s16)col < 0)
    {
        size = map->mapCols[layer];
        col = size + col;
    }
    else if ((s16)col >= map->mapCols[layer])
        col -= map->mapCols[layer];
    for (i = 0; i < 18; i++)
    {
        s32 dstRowWord = dstRow << 16;
        s32 rowStart = stride * y;
        s16 x = (s16)(i + col) % map->mapCols[layer];
        /* This call passes the screen position as full words. */
        ((void (*)(struct FieldMap *, u32, s32, s32, u16))field_map_draw_metatile)(
            map, layer, (s16)(i + dstCol), dstRowWord >> 16, map->tilemap[(layer << 11) + rowStart + x]);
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
        s16 mapRow = (s16)(i + row) % map->mapRows[layer];

        field_map_draw_metatile(map, layer, dstCol, i + dstRow,
                                map->tilemap[(layer << 11) + mapRow * layerStride + mapCol]);
    }
}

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
        gAreaLayerCfg.spriteSet = value;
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

/* Constructor of the picture of a map. palette is the number of the first palette it takes. */
struct MapPicture *map_picture_init(struct MapPicture *picture, u8 prio, const u8 *tag, u16 areaIndex,
                                    u16 palette)
{
    u32 zero;

    task_insert((struct Task *)picture, prio, tag);
    picture->task.vtable = gMapPictureClass;
    picture->phase = MAP_PHASE_START;
    picture->selector = areaIndex;
    picture->startX = 0;
    picture->startY = 0;
    picture->palette = palette;
    picture->bgBuf = heap_new_array(MAP_BG_SIZE, 1, gHeapTagMapPictureBg, 0);
    picture->tileBuf = heap_new_array(3 * MAP_TILE_PART_SIZE, 1, gHeapTagMapPictureTiles, 0);
    picture->paletteBuf = heap_new_array(0x200, 1, gHeapTagMapPicturePalette, 0);
    CLEAR_BUFFER(picture->bgBuf, MAP_BG_SIZE, zero);
    CLEAR_BUFFER(picture->tileBuf, 3 * MAP_TILE_PART_SIZE, zero);
    CLEAR_BUFFER(picture->paletteBuf, 0x200, zero);
    gCurAreaEntry = *&gAreaEntryTable[picture->selector & 0x7FFF];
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
    u32 zero;
    u32 state;

    switch (picture->phase)
    {
    case MAP_PHASE_START:
        map_picture_load_palettes(picture);
        zero = 0;
        gTileUnpackJob.state = zero;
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
    top = layer * 0x400 + y * 0x40 + x * 2;
    bottom = layer * 0x400 + (y * 2 + 1) * 0x20 + x * 2;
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
    {
        picture->metatiles[0][i] = src[i];
    }
    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
    {
        picture->metatiles[0][METATILE_SET_SIZE + i] = src[i];
    }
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

    STORE_NEW(picture->tilemap, heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagMapPictureTilemap, 0));
    STORE_NEW(picture->metatiles, heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagMapPictureMetatiles, 0));
    CLEAR_BUFFER(picture->tilemap, MAP_TILEMAP_SIZE, zero);
    CLEAR_BUFFER(picture->metatiles, MAP_METATILES_SIZE, zero);
    map_picture_load_layouts(picture);
    map_picture_load_metatiles(picture, 0);
    map_picture_draw_layers(picture);
    if (picture->metatiles != NULL)
    {
        heap_delete_array(picture->metatiles);
    }
    if (picture->tilemap != NULL)
    {
        heap_delete_array(picture->tilemap);
    }
}

/* Destructor of a map's picture. */
void map_picture_destroy(struct MapPicture *picture, u32 kind)
{
    picture->task.vtable = gMapPictureClass;
    if (picture->paletteBuf != NULL)
    {
        heap_delete_array(picture->paletteBuf);
    }
    if (picture->tileBuf != NULL)
    {
        heap_delete_array(picture->tileBuf);
    }
    if (picture->bgBuf != NULL)
    {
        heap_delete_array(picture->bgBuf);
    }
    task_remove((struct Task *)picture, kind);
}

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
        {
            map->grid[row * map->gridCols + col] = src[row * map->gridCols + col];
        }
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
    {
        heap_delete_array(map->tileBuf);
    }
    CpuFastFill(0, (void *)VRAM, 0x8000);
}

/* The task's step: nothing to do. */
void ring_wipe_task_nop(void)
{
}

/* Destructor of struct RingWipeTask. */
void ring_wipe_task_destroy(struct RingWipeTask *task, u32 kind)
{
    task->task.vtable = gRingWipeTaskClass;
    ring_wipe_destroy(&task->wipe, 2);
    task_remove(&task->task, kind);
}

/* Constructor of struct RingWipeTask. */
struct RingWipeTask *ring_wipe_task_init(struct RingWipeTask *task, u8 kind, const u8 *tag)
{
    task_insert(&task->task, kind, tag);
    task->task.vtable = gRingWipeTaskClass;
    ring_wipe_init(&task->wipe);
    return task;
}

/* Constructor of a battle's background. BG1 is the ground, which follows the camera at (x, y), and BG0
 * the layer behind it, which can be slower or faster. */
struct BattleMap *battle_bg_init(struct BattleMap *map, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                                 struct PaletteFader *fader)
{
    u32 zero;
    u8 backPriority;
    u8 groundPriority;

    task_insert(&map->task, kind, tag);
    map->task.vtable = gBattleMapClass;
    map->fader = fader;
    map->bgBuf = heap_new_array(BATTLE_BG_MAP_SIZE, 1, gHeapTagBattleBgMap, 0);
    map->tilemap = heap_new_array(0x800, 1, gHeapTagBattleBgTilemap, 0);
    map->metatiles = heap_new_array(0x800, 1, gHeapTagBattleBgMetatiles, 0);
    map->tileBuf = heap_new_array(BATTLE_BG_TILE_PART_SIZE, 1, gHeapTagBattleBgTiles, 0);
    CLEAR_BUFFER(map->bgBuf, BATTLE_BG_MAP_SIZE, zero);
    CLEAR_BUFFER(map->tilemap, 0x800, zero);
    CLEAR_BUFFER(map->metatiles, 0x800, zero);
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
    map->backX = (((s16)map->groundX * map->scaleX) >> 2) + map->baseX;
    map->backY = (((s16)map->groundY * map->scaleY) >> 2) + map->baseY;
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
        gTileUnpackJob.state = 0;
        part = gBattleBgTilesetParts[tileset].part0;
        part = offsets[part];
        UNPACK_TILES((const u8 *)gBattleBgTilesets + part, map->tileBuf);
        map->phase++;
        break;
    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != 0)
            break;
        CpuFastCopy(map->tileBuf, (void *)VRAM, BATTLE_BG_TILE_PART_SIZE);
        map->phase++;
        gTileUnpackJob.state = 0;
        part = gBattleBgTilesetParts[tileset].part1;
        part = offsets[part];
        UNPACK_TILES((const u8 *)gBattleBgTilesets + part, map->tileBuf);
        break;
    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != 0)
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
            map->backX = (((s16)map->groundX * map->scaleX) >> 2) + map->baseX;
            map->backY = (((s16)map->groundY * map->scaleY) >> 2) + map->baseY;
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
    dma_copy_or_queue(map->bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 0x20, 0);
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
                {
                    map->tilemap[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
                }
            }
        }
        else
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    map->tilemap[(row << 5) + ((layer << 9) + col)] = 0;
                }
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

    tile &= 0x3FF;
    metatiles = map->metatiles;

    FIND_METATILE(top, bottom, layer, col, row);
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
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
void battle_bg_destroy(struct BattleMap *map, u32 kind)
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
    task_remove(&map->task, kind);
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
        dma_copy_or_queue(map->bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 0x20, 0);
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
        for (i = 0; i < 16; i++)   \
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
        map->paletteAnims[i] = NO_PALETTE_ANIM;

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
                {
                    map->paletteAnims[i] = START_PALETTE_ANIM(map, list[i].anim);
                }
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Copies the tiles of an animation's frame to VRAM. */
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue(archive_entry(gMapAnimTiles, tileset), (void *)(VRAM + tileSlot * TILE_SIZE_4BPP),
                      tileCount * TILE_SIZE_4BPP, 0x20, 0);
}

/* One frame of the tile animations. */
void field_map_step_tile_anims(struct FieldMap *map)
{
    u8 i;

    for (i = 0; i < 16; i++)
        UPDATE_MAP_ANIM(map->anim[i], map, field_map_upload_tiles);
}

/* Starts the tile animations of the map. */
void field_map_load_tile_anims(struct FieldMap *map)
{
    u8 last;
    u8 i;
    u8 j;
    u8 listIndex;
    const struct MapAnimEntry *entries;

    for (i = 0; i < 16; i++)
    {
        CLEAR_MAP_ANIM(map->anim[i], j);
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
                map->anim[i].state = 0;
            }
            else
            {
                START_MAP_ANIM(map->anim[i], entries[i], j, 0xFF);
            }
            last = entries[i++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation animId of the map in a free slot. It checks the wrong animation for being one
 * that is started on demand: the one with the number of the slot. */
void field_map_start_tile_anim(struct FieldMap *map, u16 animId)
{
    u8 slot = 0;
    u8 count;

    while (map->anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 variant = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[variant];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                START_MAP_ANIM(map->anim[slot], list[animId], count, 0);
            }
        }
    }
}

/* Makes the changes to the map again whose event flag is set. */
void field_map_repeat_changes(struct FieldMap *map)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u8 i = 0;

        do
        {
            if (list[i].flag != MAP_CHANGE_NO_FLAG)
            {
                u16 flag = list[i].flag;

                if (test_flag(gGameVars->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag) == 1)
                    field_map_make_change(map, i);
            }
        } while (!list[i++].last);
    }
}

/* Makes a change to the map and sets its event flag. */
void field_map_make_change(struct FieldMap *map, u16 index)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;

        if (list[index].rects[0] != NULL)
            field_map_put_rect(map, MAP_BG1, list[index].rects[0]);
        if (list[index].rects[1] != NULL)
            field_map_put_rect(map, MAP_BG2, list[index].rects[1]);
        if (list[index].rects[2] != NULL)
            field_map_put_rect(map, MAP_MAIN, list[index].rects[2]);
        if (list[index].gridRect != NULL)
            field_map_put_grid_rect(map, list[index].gridRect);
        map->bgDirty = 1;
        if (list[index].flag != MAP_CHANGE_NO_FLAG)
        {
            u16 flag = list[index].flag;

            set_flag(gGameVars->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag, 1);
        }
        map->changed = 1;
    }
}

/* Puts a rectangle of metatiles on a layer (see battle_bg_put_rect) and draws what is on the screen. */
void field_map_put_rect(struct FieldMap *map, u16 layer, u16 *rect)
{
    u16 x = rect[0] >> 8;
    u16 y = rect[0] & 0xFF;
    u16 cols = rect[1] >> 8;
    u16 rows = rect[1] & 0xFF;
    s16 topRow = map->scrollY[layer] >> 4;
    s16 leftCol = map->scrollX[layer] >> 4;
    u16 pos = 2;
    u8 row;
    u8 col;
    for (row = 0; row < rows; row++)
    {
        u16 rowStart = x + ((layer << 11) + ((y + row) * map->stride[layer]));
        for (col = 0; col < cols; col++)
        {
            u16 tile = rect[pos];
            if (tile != 0)
            {
                map->tilemap[rowStart + col] = tile;
                if (map->tilemap[rowStart + col] != 0 && (y + row) >= (topRow - 1) &&
                    (y + row) <= (topRow + 11) && (x + col) >= (leftCol - 1) && (x + col) <= (leftCol + 16))
                {
                    field_map_draw_metatile(map, layer, x + col, y + row, map->tilemap[rowStart + col]);
                }
            }
            pos++;
        }
    }
}

/* Starts the animation of the map's transparency, if it has one. */
void field_map_load_blend_anim(struct FieldMap *map)
{
    u8 index;

    map->blendFlags = 0;
    map->blendBounces = 0;
    map->blendBldCnt = 0;
    map->blendTimer = 0;
    map->blendFrame = 0;
    map->blendKeys = NULL;
    REG_BUF_BLDALPHA = 0;
    REG_BUF_BLDCNT = 0;
    index = gAreaLayerCfg.blendAnim;
    if (gMapBlendAnims[index].keys != NULL)
    {
        map->blendFlags = gMapBlendAnims[index].mode + BLEND_ANIM_ACTIVE;
        map->blendBldCnt =
            (gMapBlendAnims[index].target2 << 8) + BLDCNT_EFFECT_BLEND + gMapBlendAnims[index].target1;
        map->blendKeys = gMapBlendAnims[index].keys;
        map->blendTimer = map->blendKeys[0].duration;
        REG_BUF_BLDALPHA = (map->blendKeys[map->blendFrame].evb << 8) + map->blendKeys[map->blendFrame].eva;
        REG_BUF_BLDCNT = map->blendBldCnt;
    }
}

/* One frame of the transparency. */
void field_map_step_blend_anim(struct FieldMap *map)
{
    if (map->blendFlags & BLEND_ANIM_ACTIVE)
    {
        if (--map->blendTimer == 0)
        {
            u8 mode = map->blendFlags & BLEND_ANIM_MODE_MASK;

            if (mode == BLEND_ANIM_PINGPONG)
            {
                if (map->blendBounces & 1)
                {
                    if (map->blendFrame == 0)
                    {
                        map->blendFrame++;
                        map->blendBounces++;
                    }
                    else
                        map->blendFrame--;
                }
                else if (map->blendKeys[map->blendFrame].last)
                {
                    map->blendFrame--;
                    map->blendBounces++;
                }
                else
                    map->blendFrame++;
            }
            else if (mode == BLEND_ANIM_LOOP)
            {
                if (map->blendKeys[map->blendFrame].last)
                    map->blendFrame = 0;
                else
                    map->blendFrame++;
            }

            map->blendTimer = map->blendKeys[map->blendFrame].duration;
            REG_BUF_BLDALPHA =
                (map->blendKeys[map->blendFrame].evb << 8) + map->blendKeys[map->blendFrame].eva;
        }
        REG_BUF_BLDCNT = map->blendBldCnt;
    }
}

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + DIV(((s16)to - (s16)from) * step, (s16)steps);
}

/* Starts the palette animations of the map. */
void field_map_start_palette_anims(struct FieldMap *map)
{
    u8 i;

    for (i = 0; i < 4; i++)
        map->paletteAnims[i] = NO_PALETTE_ANIM;

    if (map->fader != NULL)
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
                    map->paletteAnims[i] = START_PALETTE_ANIM(map, list[i].anim);
                }
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Constructor of the gradient behind a map: colour 0 of the background for each line, blended from the
 * first three colours of the map's palettes. lowerLines is too long, as upperLines is
 * subtracted from a line and not from a length. Never used. */
struct GradientTask *map_gradient_init(struct GradientTask *gradient, u8 kind, const u8 *tag, u16 mapId)
{
    u16 lineIndex;
    const u8 *palettes;
    const u32 *offsets;
    const u16 *palette;
    s32 topRed;
    s32 topGreen;
    s32 topBlue;
    s16 start;
    u16 upperLines;
    s32 middleRed;
    s32 middleGreen;
    s32 middleBlue;
    s32 bottomRed;
    s32 bottomGreen;
    s32 bottomBlue;
    u16 lowerLines;
    u16 i;
    u16 line;
    s16 red;
    s16 green;
    s16 blue;

    task_insert(&gradient->task, kind, tag);
    gradient->task.vtable = gMapGradientClass;
    gradient->active = 0;
    lineIndex = mapId * 3;
    gGradientColors = heap_new_array(2 * GRADIENT_LINES_SIZE, 1, gHeapTagGradientColors, 0);
    gGradientLines = heap_new_array(2 * GRADIENT_LINES_SIZE, 0, gHeapTagGradientLines, 0);
    if (gMapGradientLineTable[lineIndex] != NO_GRADIENT)
    {
        PICK_PALETTES(palettes, offsets, gMapPalettes, gMapPalettesGbp);
        palette = (const u16 *)palettes +
                  (offsets[*(gMapPaletteNumbers + gAreaEntryTable[mapId & 0x7FFF].palette)] >> 1);
        topRed = palette[0] & RGB_RED;
        topGreen = palette[0] & RGB_GREEN;
        topBlue = palette[0] & RGB_BLUE;
        middleRed = palette[1] & RGB_RED;
        middleGreen = palette[1] & RGB_GREEN;
        middleBlue = palette[1] & RGB_BLUE;
        bottomRed = palette[2] & RGB_RED;
        bottomGreen = palette[2] & RGB_GREEN;
        bottomBlue = palette[2] & RGB_BLUE;
        start = gMapGradientLineTable[lineIndex];
        upperLines = gMapGradientLineTable[lineIndex + 1] - start;
        lowerLines = gMapGradientLineTable[lineIndex + 2] - upperLines;
        for (i = 0; i < start; i++)
            gGradientColors[i] = palette[0];
        for (i = 0; i < (s16)upperLines; i++)
        {
            red = gradient_step(topRed, middleRed, i, upperLines) & RGB_RED;
            green = gradient_step(topGreen, middleGreen, i, upperLines) & RGB_GREEN;
            blue = gradient_step(topBlue, middleBlue, i, upperLines) & RGB_BLUE;
            gGradientColors[i + start] = red | green | blue;
        }
        for (i = 0; i < (s16)lowerLines; i++)
        {
            red = gradient_step(middleRed, bottomRed, i, lowerLines) & RGB_RED;
            green = gradient_step(middleGreen, bottomGreen, i, lowerLines) & RGB_GREEN;
            blue = gradient_step(middleBlue, bottomBlue, i, lowerLines) & RGB_BLUE;
            gGradientColors[i + (s16)upperLines + start] = red | green | blue;
        }
        if ((s16)upperLines + i < SCREEN_HEIGHT)
        {
            for (line = i + upperLines; line < SCREEN_HEIGHT; line++)
                gGradientColors[line] = red | green | blue;
        }
        for (i = 0; i < SCREEN_HEIGHT; i++)
            gGradientLines[i] = gGradientColors[i];
        gradient->active = 1;
    }
    return gradient;
}

/* The buffers for the waves, still without any, and the first frame of them; i counts the lines. */
#define INIT_WAVE_LINES(map, i)                                                                    \
    {                                                                                              \
        gWaveLines = heap_new_array(2 * WAVE_LINES_SIZE, 1, gHeapTagWaveLines, 0);                 \
        gWaveLinesShown = heap_new_array(2 * WAVE_LINES_SIZE, 0, gHeapTagWaveLinesShown, 0);       \
        for (i = 0; i < SCREEN_HEIGHT; i++)                                                        \
        {                                                                                          \
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = (map)->screenX[(map)->waveLayer];         \
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = (map)->screenY[(map)->waveLayer]; \
        }                                                                                          \
        field_map_step_waves(map);                                                                 \
    }

/* Lets the lines of a layer wave as the area says (gMapWaves). Never used. */
void field_map_start_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const struct MapWave *table;

        slot &= 0x1F;
        table = gMapWaves;
        map->waveLayer = table[slot].layer;
        map->waveFreq = table[slot].freq;
        map->waveAmp = table[slot].amp;
        map->waveTop = table[slot].top;
        map->waveBottom = table[slot].bottom;
        map->waveSpeed = table[slot].speed;
        map->waveMode = table[slot].mode;
        map->wavePhase = 0;
        map->lineScrollOn = 1;
        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank, 0);
    }
}

/* Lets the main layer wave above line 152 of the map, more and more. */
void field_map_start_growing_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;

        map->waveLayer = MAP_MAIN;
        map->waveFreq = 3;
        map->waveAmp = 0;
        map->waveFreqY = 6;
        map->waveAmpY = 0;
        map->waveSpeed = 2;
        map->waveSpeedY = 8;
        map->wavePhase = 0;
        map->wavePhaseY = 0;
        map->waveMode = WAVE_BOTH_GROWING;
        map->lineScrollOn = 1;
        map->waveGrowTimer = 0;
        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* The waves end at this line of the map. */
#define WAVES_END 152

/* Finds the lines of the screen that are above it. */
#define FIND_WAVING_LINES(map)                                      \
    if (map->screenY[map->waveLayer] < WAVES_END)                   \
    {                                                               \
        map->waveTop = 0;                                           \
        map->waveBottom = WAVES_END - map->screenY[map->waveLayer]; \
    }                                                               \
    else                                                            \
    {                                                               \
        map->waveTop = SCREEN_HEIGHT;                               \
        map->waveBottom = 0;                                        \
    }

/* The same with the waves at their full height from the start. */
void field_map_start_full_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;

        map->waveLayer = MAP_MAIN;
        map->waveFreq = 3;
        map->waveAmp = 2;
        map->waveFreqY = 6;
        map->waveAmpY = 4;
        map->waveSpeed = 2;
        map->waveSpeedY = 8;
        map->wavePhase = 0;
        map->wavePhaseY = 0;
        map->waveMode = WAVE_BOTH;
        map->lineScrollOn = 1;
        FIND_WAVING_LINES(map);
        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* How far `line` of the screen is moved (gSineTable goes up to 0x4000) */
#define WAVE_AT(map, line, freq, amp) \
    (((gSineTable[(((line) + map->screenY[map->waveLayer]) * (freq)) & 0xFF] / 64) * (amp)) / 256)

/* Works the waves out for the next frame. */
void field_map_step_waves(struct FieldMap *map)
{
    u32 still = map->screenX[map->waveLayer] + (map->screenY[map->waveLayer] << 16);
    u32 *lines = (u32 *)gWaveLines;
    u32 phase;
    u32 phaseY;
    u16 i;
    u8 line;

    for (line = 0; line < SCREEN_HEIGHT; line++)
        lines[line] = still;

    phase = map->wavePhase >> 2;
    phaseY = map->wavePhaseY >> 2;
    if (map->waveMode == WAVE_HORIZONTAL)
    {
        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
        }
    }
    else if (map->waveMode == WAVE_VERTICAL)
    {
        u16 j;

        for (j = map->waveTop; j <= map->waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, j + phase, map->waveFreq, map->waveAmp);
        }
    }
    else if (map->waveMode == WAVE_BOTH)
    {
        FIND_WAVING_LINES(map);
        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
            gWaveLines[i * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, i + phaseY, map->waveFreqY, map->waveAmpY);
        }
    }
    else
    {
        FIND_WAVING_LINES(map);
        if (++map->waveGrowTimer >= 30)
        {
            map->waveGrowTimer = 0;
            if (map->waveAmpY < 4)
                map->waveAmpY++;
            else if (map->waveAmp < 2)
                map->waveAmp++;
        }
        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
            gWaveLines[i * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, i + phaseY, map->waveFreqY, map->waveAmpY);
        }
    }

    map->wavePhase += map->waveSpeed;
    map->wavePhaseY += map->waveSpeedY;
}

/* At the VBlank: sets HBlank DMA up that scrolls BG3 line by line. */
void waves_vblank_bg3(void)
{
    vu16 *bgOffsets = (vu16 *)REG_ADDR_BG1HOFS;
    u32 bg3Offset = (u32)&bgOffsets[4];

    bgOffsets[4] = gWaveLinesShown[0];
    bgOffsets[5] = gWaveLinesShown[1];
    CpuFastCopy(gWaveLines, gWaveLinesShown, WAVE_LINES_SIZE);
    DMA_START(0, gWaveLinesShown + 1, bg3Offset, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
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
    CpuFastCopy(gWaveLines, lines, WAVE_LINES_SIZE);
    DMA_START(0, gWaveLinesShown + 1, hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* Ends the waves. */
void field_map_stop_waves(struct FieldMap *map)
{
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    if (gWaveLinesShown != NULL)
        heap_delete_array(gWaveLinesShown);
    if (gWaveLines != NULL)
        heap_delete_array(gWaveLines);
    map->lineScrollOn = 0;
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
void map_gradient_destroy(struct GradientTask *gradient, u32 taskKind)
{
    gradient->task.vtable = gMapGradientClass;
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    gradient->active = 0;
    if (gGradientLines != NULL)
        heap_delete_array(gGradientLines);
    if (gGradientColors != NULL)
        heap_delete_array(gGradientColors);
    task_remove(&gradient->task, taskKind);
}

/* Stops a palette animation. restore set: the palette gets its old colours back. */
void field_map_stop_palette_anim(struct FieldMap *map, u8 slot, u8 restore)
{
    palette_anim_stop(map->fader, map->paletteAnims[slot], restore);
}

/* Starts a palette animation that is started on demand. */
void field_map_start_palette_anim(struct FieldMap *map, u8 slot)
{
    if (map->fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.spriteSet;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL && list[slot].flags & PALETTE_ANIM_ON_DEMAND)
        {
            map->paletteAnims[slot] = START_PALETTE_ANIM(map, list[slot].anim);
        }
    }
}

/* Changes a rectangle of the collision grid: x, y, width and height, then the numbers of the tiles. */
void field_map_put_grid_rect(struct FieldMap *map, u8 *rect)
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
        u16 rowStart = left + (top + row) * map->gridCols;

        for (col = 0; col < width; col++)
            map->grid[(rowStart + col)] = rect[srcPos++];
    }
}

/* Makes all changes of a group. */
void field_map_make_change_group(struct FieldMap *map, u16 group)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].group == group)
                field_map_make_change(map, index);
        } while (!list[index++].last);
    }
}

/* Makes all changes with an id. */
void field_map_make_changes_by_id(struct FieldMap *map, u16 id)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].id == id)
                field_map_make_change(map, index);
        } while (!list[index++].last);
    }
}

/* Replaces `count` metatiles from number `first` on. Never used. */
void field_map_set_metatiles(struct FieldMap *map, u16 first, u16 count, u16 *src)
{
    u16 i;

    first *= 4;
    for (i = 0; i < count * 4; i++)
        ((u16 *)map->metatiles)[first + i] = src[i];
}

/* Copies the tiles of an animation's frame to VRAM. */
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const u8 *src = archive_entry(gMapAnimTiles, frameIndex);

    dma_copy_or_queue(src, MAP_TILE_VRAM(vramTile), tileCount * TILE_SIZE_4BPP, 0x20, 0);
}

#define RING_WIPE_TILES_SIZE 0x200
#define RING_WIPE_TILES_VRAM ((void *)(VRAM + 0x3E00))
#define RING_WIPE_MAP_SIZE 0x500
#define RING_WIPE_MAP_VRAM ((void *)(VRAM + 0x3000))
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
    STORE_NEW(wipe->tiles, heap_new_array(RING_WIPE_TILES_SIZE, 1, gHeapTagRingWipeTiles, 0));
    fill = gRingWipes[mode].fill;
    cpu_fast_set(&fill, wipe->tiles, CPU_SET_SRC_FIXED | RING_WIPE_TILES_SIZE / 4);
    dma_copy_or_queue(wipe->tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 0x20, 2);
    STORE_NEW(wipe->map, heap_new_array(RING_WIPE_MAP_SIZE, 1, gHeapTagRingWipeMap, 0));
    fill = 0;
    cpu_fast_set(&fill, wipe->map, CPU_SET_SRC_FIXED | RING_WIPE_MAP_SIZE / 4);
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
    dma_copy_or_queue(wipe->map, RING_WIPE_MAP_VRAM, RING_WIPE_MAP_SIZE, 0x20, 2);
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

/* One frame of a wipe: the next ring starts and the rings before it go one step on. Returns 0 when it is over. */
u32 ring_wipe_step(struct RingWipe *wipe)
{
    const u8 *shapes;
    u16 ring;
    u8 i;

    if (!wipe->active)
        return 0;
    shapes = gRingWipes[wipe->mode].shapes;
    for (ring = 0; ring < 16; ring++)
    {
        if (ring <= wipe->step)
        {
            u16 step = wipe->step - ring;

            if (step > 15)
                step = 15;
            for (i = 0; i < 32; i++)
            {
                u8 pixels = (shapes[(i >> 2) * 16 + step] >> ((~i & 3) * 2)) & 3;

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
    dma_copy_or_queue(wipe->tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 0x20, 0);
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
struct MenuMap *menu_map_init(struct MenuMap *map, u8 kind, const u8 *tag, u16 selector, u16 x, u16 y,
                              void *menu)
{
    u32 zero;

    task_insert(&map->task, kind, tag);
    map->task.vtable = gMenuMapClass;
    map->menu = menu;
    STORE_NEW(map->bgBuf, heap_new_array(MAP_BG_SIZE, 1, gHeapTagMenuMapBg, 0));
    STORE_NEW(map->tilemap, heap_new_array(MAP_TILEMAP_SIZE, 1, gHeapTagMenuMapTilemap, 0));
    STORE_NEW(map->metatiles, heap_new_array(MAP_METATILES_SIZE, 1, gHeapTagMenuMapMetatiles, 0));
    STORE_NEW(map->tileBuf, heap_new_array(MAP_TILE_PART_SIZE, 1, gHeapTagMenuMapTiles, 0));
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
    u32 zero;

    switch (map->phase)
    {
    case MAP_PHASE_START:
        *&map->bgDirty = 1;
        menu_map_load_palettes(map);
        zero = 0;
        gTileUnpackJob.state = zero;
        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            UNPACK_TILES(ENTRY_AT(tiles, offsets, gMapTilesetParts[tileset * 4]), map->tileBuf);
        }
        map->phase++;
        break;
    case MAP_PHASE_TILES_1:
    {
        const u8 *parts;

        if (gTileUnpackJob.state != 0)
            break;
        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 0] != NO_TILE_PART)
            CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(0), MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = 0;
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

        if (gTileUnpackJob.state != 0)
            break;
        parts = gMapTilesetParts;
        if (parts[tileset * 4 + 1] != NO_TILE_PART)
            CpuFastCopy(map->tileBuf, MAP_TILE_PART_VRAM(1), MAP_TILE_PART_SIZE);
        gTileUnpackJob.state = 0;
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

        if (gTileUnpackJob.state != 0)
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

/* Loads the palettes of the area. Those that are all black are left out, so that what the menu has there stays. */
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
            CpuFastCopy(palettes + pal * 32, BG_PALETTE(pal), 32);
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
                    u32 i = ((y * 0x30) + (layer << 11)) + x;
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
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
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
                START_MAP_ANIM(map->anim[first], list[i], j, 0xFF);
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
                      tileCount * TILE_SIZE_4BPP, 0x20, 0);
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
    {
        map->metatiles[0][i] = src[i];
    }
    src = ENTRY_AT(sets, offsets, gMapMetatilePairs[pair].high);
    for (i = 0; i < METATILE_SET_SIZE; i++)
    {
        map->metatiles[0][METATILE_SET_SIZE + i] = src[i];
    }
}

/* Loads the layers of the map and draws them. */
void menu_map_draw(struct MenuMap *map)
{
    menu_map_load_layouts(map);
    menu_map_load_metatiles(map, 0);
    menu_map_draw_layers(map);
    dma_copy_or_queue(map->bgBuf, (void *)VRAM, MAP_BG_SIZE, 0x20, 0);
}

/* Changes to another map: it is loaded from the start again. */
void menu_map_change(struct MenuMap *map, u16 selector)
{
    map->phase = MAP_PHASE_START;
    map->selector = selector;
    menu_map_load_area(map, map->selector);
}

/* Destructor of the map. */
void menu_map_destroy(struct MenuMap *map, u32 kind)
{
    map->task.vtable = gMenuMapClass;
    dma_cancel_request(VRAM);
    if (map->tileBuf != NULL)
    {
        heap_delete_array(map->tileBuf);
    }
    if (map->metatiles != NULL)
    {
        heap_delete_array(map->metatiles);
    }
    if (map->tilemap != NULL)
    {
        heap_delete_array(map->tilemap);
    }
    if (map->bgBuf != NULL)
    {
        heap_delete_array(map->bgBuf);
    }
    task_remove((struct Task *)map, kind);
}
