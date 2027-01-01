#ifndef GUARD_STRUCT_ANIM_SET_H
#define GUARD_STRUCT_ANIM_SET_H

#include "global.h"

/* The sprites in the ROM. Each bank has a table of its sprites (gSpriteTables), which name an animation set
 * (gAnimSets), tiles (gTileArchives) and palettes (gSpritePalettes, gSpritePalettesBright). */

/* An entry of a bank's sprite table: what the sprite is made of */
struct SpriteEntry
{
    u32 paletteId    : 9;
    u32 tilesId      : 9;
    u32 animSetId    : 9;
    u32              : 1;
    u32 allDirsDrawn : 1; /* no direction is another one mirrored */
    u8 dirMode       : 2; /* directions it can face; 0: one, 1: four, 2 and 3: eight */
    u32 unpacked     : 1; /* its tiles are not packed */
};

/* The tiles of a bank */
union TileArchive
{
    u32 offsets[1]; /* from here, by SpriteEntry.tilesId */
    u8 data[1];
};

/* The parts of an animation set. The sets are read byte by byte; what is longer than a byte has its low
 * byte first. */
enum AnimSetPart
{
    SET_CELLS = 0,      /* 2 bytes: the cells start that many bytes before the set */
    SET_TILE_MAP = 2,   /* 2 bytes: the same for its tile map; 0: sprite_make_tile_map makes it */
    SET_TILE_COUNT = 4, /* 9 bits: all of its tiles, 7 bits: most tiles of a cell; both minus 1 */
    SET_MAX_PARTS = 6,  /* the low 7 bits: most parts of a cell, minus 1; bit 7: has 256 colours */
    SET_ANIM_COUNT = 7,
    SET_ANIMS = 8 /* 2 bytes each: where the animation starts, from the start of the set */
};

#define SET_MAX_PARTS_MASK 0x7F /* the byte at SET_MAX_PARTS without the 256-colour bit */

/* An animation is the number of its frames, then the cell and the duration (in 1/60 s) of each. Without
 * frames it is another one mirrored: the next byte has its number (ANIM_MIRRORED) and the ANIM_FLIP bits. */
#define ANIM_MIRRORED 0x3F
#define ANIM_FLIP_X   0x40
#define ANIM_FLIP_Y   0x80
#define ANIM_FLIP     (ANIM_FLIP_X | ANIM_FLIP_Y)

/* The first byte of a cell is the number of its parts; with CELL_HAS_AFFINE it is the number of affine
 * matrices, which come first, and the number of parts follows them. */
#define CELL_HAS_AFFINE 0x80
#define CELL_COUNT_MASK 0x7F

/* The cells of a set: how many there are, then 2 bytes for each: where it starts, from the start of this
 * table. A cell with turned parts has these before the parts: */
enum CellAffinePart
{
    AFFINE_ROTATION = 0, /* 2 bytes each */
    AFFINE_SCALE_X = 2,
    AFFINE_SCALE_Y = 4,
    AFFINE_SIZE = 6
};

extern const SpriteEntry *gSpriteTables[]; /* the banks' tables of sprites */

extern const TileArchive *gTileArchives[];
extern u16 **gSpritePalettes[];
extern u16 **gSpritePalettesBright[];

#endif /* GUARD_STRUCT_ANIM_SET_H */
