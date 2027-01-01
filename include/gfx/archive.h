#ifndef GUARD_GFX_ARCHIVE_H
#define GUARD_GFX_ARCHIVE_H

#include "global.h"
#include "struct/sys.h"

extern u8 gPictureArchiveData[];
extern const u16 gPictureOffsets[];
extern u8 gBattlePictures[];
extern u16 gBattlePictureIds[];

/* An entry of an archive: it starts with the offset of each entry. A macro, as the address is always worked out
 * right where it is used (docs/matching.md). */
#define ARCHIVE_ENTRY(archive, index) (archive + ((u32 *)archive)[index])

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

/* The tilemap with the labels of the result screen, in the language of the game */
#define RESULT_LABELS                                                                            \
    ((u16 *)ARCHIVE_ENTRY(gBattlePictures,                                                       \
                          gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN  \
                                            : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN \
                                            : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH \
                                                                        : PICTURE_LABELS]))

#endif /* GUARD_GFX_ARCHIVE_H */
