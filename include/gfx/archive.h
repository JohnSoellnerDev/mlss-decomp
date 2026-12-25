#ifndef GUARD_GFX_ARCHIVE_H
#define GUARD_GFX_ARCHIVE_H

#include "global.h"
#include "struct/sys.h"

extern const u8 gPictureArchiveData[];
extern const u16 gPictureOffsets[];
extern u32 gBattlePictures[];
extern u16 gBattlePictureIds[];

/* An archive begins with the offsets of its entries, counted from its own start. */
static inline const void *archive_entry(const void *archive, u32 index)
{
    const u8 *bytes = archive;
    const u32 *offsets = archive;

    return bytes + offsets[index];
}

/* gBattlePictures: tiles, tilemaps and palettes of the battle. gBattlePictureIds has the entry for each of
 * these: */
enum BattlePicture
{
    PICTURE_LEVEL_UP_TILES = 1,
    PICTURE_LEVEL_UP_LANG_TILES = 2, /* one per language */

    PICTURE_LABELS = 0x20, /* tilemaps with the labels of the result screen: English and French */
    PICTURE_LABELS_GERMAN = 0x21,
    PICTURE_LABELS_ITALIAN = 0x22,
    PICTURE_LABELS_SPANISH = 0x23,

    PICTURE_MARIO = 0x24, /* big pictures behind the stats of the level up */
    PICTURE_LUIGI = 0x25,
    PICTURE_STAT_BARS = 0x26,
    PICTURE_BORDER = 0x27 /* two frames, 2 cells apart */
};

#define BATTLE_PICTURE(index) \
    ((void *)((u8 *)gBattlePictures + *(u32 *)((u8 *)gBattlePictures + (index) * 4)))

static inline void *battle_picture(u32 index)
{
    return BATTLE_PICTURE(index);
}

static inline void *picture_entry(u32 index)
{
    return (u8 *)gPictureArchiveData + *(u32 *)((u8 *)gPictureArchiveData + index * 4);
}

/* A palette comes twice: the entry after it has the colours for the Game Boy Player. */

static inline void *battle_picture_palette(u32 glyph)
{
    return battle_picture(gBattlePictureIds[gSys.gbPlayer != 0 ? glyph + 1 : glyph]);
}

static inline void *picture_palette(u32 picture)
{
    return picture_entry(gPictureOffsets[gSys.gbPlayer != 0 ? picture + 1 : picture]);
}

/* Size of the background palettes that belong to a picture (its third entry). */
static inline s32 picture_palette_size(u32 picture)
{
    u32 *end = (u32 *)(gPictureArchiveData + gPictureOffsets[picture + 3] * 4);
    u32 *start = (u32 *)(gPictureArchiveData + gPictureOffsets[picture + 2] * 4);

    return *end - *start;
}

#endif /* GUARD_GFX_ARCHIVE_H */
