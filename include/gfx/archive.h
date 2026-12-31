#ifndef GUARD_GFX_ARCHIVE_H
#define GUARD_GFX_ARCHIVE_H

#include "global.h"
#include "struct/sys.h"

extern u32 gPictureArchiveData[];
extern const u16 gPictureOffsets[];
extern u32 gBattlePictures[];
extern u16 gBattlePictureIds[];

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

#endif /* GUARD_GFX_ARCHIVE_H */
