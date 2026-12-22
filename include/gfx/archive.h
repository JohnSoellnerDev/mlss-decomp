#ifndef GUARD_GFX_ARCHIVE_H
#define GUARD_GFX_ARCHIVE_H

#include "global.h"
#include "struct/sys.h"
#include "globals.h"

/* An archive begins with the offsets of its entries, counted from its own start. */

#define ARCHIVE_ENTRY(archive, index) \
    ((const void *)((const u8 *)(archive) + ((const u32 *)(archive))[index]))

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

#endif // GUARD_GFX_ARCHIVE_H
