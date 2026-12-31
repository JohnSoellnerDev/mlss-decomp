#ifndef GUARD_FIELD_MAP_DATA_H
#define GUARD_FIELD_MAP_DATA_H

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/unpack.h"

struct UnpackJob;

#define NO_LAYOUT 0xFFFF

/* Sizes of the buffers of a map in memory */
#define MAP_BG_SIZE        0x3000 /* three layers of two screens */
#define MAP_TILEMAP_SIZE   0x3000
#define MAP_METATILES_SIZE 0x2800
#define MAP_TILE_PART_SIZE 0x2000 /* a tileset comes in three parts. */
#define METATILE_SET_SIZE  0x800  /* tiles; four of them are a metatile */

#define PALETTE_ANIM_ON_DEMAND 0x40 /* not started with the map (FieldMap::start_palette_anim does it) */
#define PALETTE_ANIM_LAST      0x80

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
    u16 low;  /* numbers 0 to 0x1FF */
    u16 high; /* 0x200 to 0x3FF */
};

/* A palette animation of a map: a list has up to 4 of them */
struct MapPaletteAnim
{
    u8 flags; /* PALETTE_ANIM_* */
    u8 anim;  /* the animation in table 5 of the fader */
    u8 filler2[2];
};

extern const struct MapLayoutSet gMapLayoutSets[];
extern s16 gDriftX[];
extern s16 gDriftY[];
extern const struct MetatilePair gMapMetatilePairs[];
extern const u32 gMapMetatileSets[];
extern const u32 gMapLayouts[];
extern const u32 gMapTilesets[];

/* 4 bytes for each tileset: its three parts in gMapTilesets, or NO_TILE_PART */
extern const u8 gMapTilesetParts[];
extern struct UnpackJob gTileUnpackJob;
extern const u32 gMapPalettes[];
extern const u32 gMapPalettesGbp[];
extern const u8 gMapPaletteNumbers[];
extern const u32 gMapAnimTiles[];
extern const struct MapPaletteAnim *const gMapPaletteAnims[];
extern const struct MapAnimEntry *const gMapTileAnims[];

#define NO_TILE_PART 0xFF

/* A layer of the BG buffer: two screens of 32x32 tiles, or 16x16 metatiles, side by side */
#define ROW_TILES    32
#define SCREEN_TILES (32 * ROW_TILES)
#define LAYER_TILES  (2 * SCREEN_TILES)

/* A layer of the tilemap */
#define LAYER_METATILES 0x800

#define MAP_ANIM_BEFORE_FIRST 0xFF /* the first step shows frame 0 */

#endif /* GUARD_FIELD_MAP_DATA_H */
