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
    unsigned dirMode : 2; /* directions it can face; 0: one, 1: four, 2 and 3: eight */
    u32 unpacked     : 1; /* its tiles are not packed */
};

/* The tiles of a bank */
union TileArchive
{
    u32 offsets[1]; /* from here, by SpriteEntry.tilesId */
    u8 data[1];
};

/* The animation sets have no padding: a number of 16 bits is a pair of bytes */
#define READ_U16(bytes) ((bytes)[0] | ((bytes)[1] << 8))

struct AnimSet
{
    u8 cellsOffset[2];   /* the cells (struct CellTable) start that many bytes before the set */
    u8 tileMapOffset[2]; /* the same for its tile map; 0: sprite_make_tile_map makes it */
    u8 tileCount[2]; /* the low 9 bits: all of its tiles, the others: most tiles of a cell; both minus 1 */
    u8 maxParts;     /* the low 7 bits: most parts of a cell, minus 1; bit 7: has 256 colours */
    u8 animCount;
    u8 anims[1][2]; /* offsets from the start of the set */
};

#define ANIM_SET_TILES(set) (((set)->tileCount[0] | (((set)->tileCount[1] & 1) << 8)) + 1)
#define ANIM_SET_PARTS(set) (((set)->maxParts & 0x7F) + 1)

/* An animation is the number of its frames, then the cell and the duration (in 1/60 s) of each. Without
 * frames it is another one mirrored: the next byte has its number (ANIM_MIRRORED) and the ANIM_FLIP bits. */
#define ANIM_FRAME(frame) ((frame) * 2 + 1)
#define ANIM_MIRRORED     0x3F
#define ANIM_FLIP_X       0x40
#define ANIM_FLIP_Y       0x80
#define ANIM_FLIP         (ANIM_FLIP_X | ANIM_FLIP_Y)

struct CellTable
{
    u8 count;
    u8 cells[1][2]; /* offsets from the start of the table */
};

#define ANIM_SET_CELLS(set) ((const struct CellTable *)((const u8 *)(set) - READ_U16((set)->cellsOffset)))

/* The data of an animation and of a cell */
#define ANIM_SET_ANIM(set, id) ((u8 *)(set) + READ_U16(*((set)->anims + (id))))
#define CELL_DATA(table, cell) ((u8 *)(table) + READ_U16(*((table)->cells + (cell))))

/* How some parts of a cell are turned */
struct CellAffine
{
    u8 rotation[2];
    u8 scaleX[2];
    u8 scaleY[2];
} __attribute__((packed));

extern const u32 gSpriteTables[]; /* addresses of the banks' sprite tables */

#define SPRITE_ENTRY(bank, index) ((const struct SpriteEntry *)(gSpriteTables[bank] + ((index) << 2)))

extern const union TileArchive *const gTileArchives[];
extern u16 **gSpritePalettes[];
extern u16 **gSpritePalettesBright[];

#endif /* GUARD_STRUCT_ANIM_SET_H */
