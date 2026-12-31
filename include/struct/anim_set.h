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

struct AnimSet
{
    u8 cellsOffset[2];   /* the cells (struct CellTable) start that many bytes before the set */
    u8 tileMapOffset[2]; /* the same for its tile map; 0: sprite_make_tile_map makes it */
    u8 tileCount[2]; /* the low 9 bits: all of its tiles, the others: most tiles of a cell; both minus 1 */
    u8 maxParts;     /* the low 7 bits: most parts of a cell, minus 1; bit 7: has 256 colours */
    u8 animCount;
    u8 anims[1][2]; /* offsets from the start of the set */
};

/* An animation is the number of its frames, then the cell and the duration (in 1/60 s) of each. Without
 * frames it is another one mirrored: the next byte has its number (ANIM_MIRRORED) and the ANIM_FLIP bits. */
#define ANIM_MIRRORED 0x3F
#define ANIM_FLIP_X   0x40
#define ANIM_FLIP_Y   0x80
#define ANIM_FLIP     (ANIM_FLIP_X | ANIM_FLIP_Y)

struct CellTable
{
    u8 count;
    u8 cells[1][2]; /* offsets from the start of the table */
};

/* How some parts of a cell are turned */
struct CellAffine
{
    u8 rotation[2];
    u8 scaleX[2];
    u8 scaleY[2];
} __attribute__((packed));

extern const struct SpriteEntry *const gSpriteTables[]; /* the banks' tables of sprites */

extern const union TileArchive *const gTileArchives[];
extern u16 **gSpritePalettes[];
extern u16 **gSpritePalettesBright[];

#endif /* GUARD_STRUCT_ANIM_SET_H */
