#ifndef GUARD_GFX_ARCHIVE_H
#define GUARD_GFX_ARCHIVE_H

#include "global.h"
#include "struct/sys.h"

extern u8 gEffectPictures[];
extern u16 gEffectPictureIds[];
extern u8 gBattlePictures[];
extern u16 gBattlePictureIds[];

/* An entry of an archive: it starts with the offset of each entry. A macro, as the address is always worked out
 * right where it is used (docs/matching.md). */
#define ARCHIVE_ENTRY(archive, index) (archive + ((u32 *)archive)[index])

/* gEffectPictures: the particles and the background pictures of the effects, each followed by its palette.
 * gEffectPictureIds has the entry for each of these. Every palette comes twice here and in gBattlePictures:
 * the second one is for the Game Boy Player. */
enum EffectPicture
{
    EFFECT_PICTURE_BEAN = 54, /* a white bean: loaded, but nothing shows it */
    EFFECT_PICTURE_BEAN_PALETTE = 55
};

/* gBattlePictures: tiles, tilemaps and palettes of the battle. gBattlePictureIds has the entry for each of
 * these: */
enum BattlePicture
{
    PICTURE_RESULT_TILES = 0,
    PICTURE_LEVEL_UP_TILES = 1,
    PICTURE_LEVEL_UP_LANG_TILES = 2, /* one per language */
    PICTURE_HP_PANEL_TILES = 7,
    PICTURE_LEVEL_ICON_TILES = 8,

    PICTURE_RESULT_PALETTES = 9,
    PICTURE_HEAL_PALETTE = 13, /* the number of healed points */
    PICTURE_HINT_PALETTE = 15, /* the hint window */
    PICTURE_SPECIAL_NUMBER_PALETTE = 17,
    PICTURE_MARIO_POISON_SHORT_PALETTE = 19,
    PICTURE_MARIO_POISON_PALETTE = 21,
    PICTURE_LUIGI_POISON_SHORT_PALETTE = 23,
    PICTURE_LUIGI_POISON_PALETTE = 25,

    PICTURE_LABELS = 0x20, /* tilemaps with the labels of the result screen: English and French */
    PICTURE_LABELS_GERMAN = 0x21,
    PICTURE_LABELS_ITALIAN = 0x22,
    PICTURE_LABELS_SPANISH = 0x23,

    PICTURE_MARIO = 0x24, /* big stars behind the stats of the level up */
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
