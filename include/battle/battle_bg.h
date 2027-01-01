#ifndef GUARD_BATTLE_BATTLE_BG_H
#define GUARD_BATTLE_BATTLE_BG_H

#include "global.h"

class BattleBackground;
class PaletteFader;

#define BATTLE_BG_MAP_SIZE 0x2000

/* The background of a battle */
struct BattleBg
{
    u8 tileset;      /* gBattleBgTilesetParts */
    u8 metatiles;    /* gBattleBgMetatilePairs */
    u8 palette;      /* gBattleBgPaletteNumbers */
    u8 layouts;      /* gBattleBgLayoutSets */
    u8 anims;        /* gMapTileAnims (and gBattleBgRectAnims) */
    u8 paletteAnims; /* gMapPaletteAnims */
    u8 filler6;

    u8 backMode;   /* how BG0 follows the camera: BATTLE_BG_* */
    u8 backStart;  /* where BG0 starts: x in 32 pixels (high nibble) and y in 16 pixels */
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
    const MapTileAnimFrameDef *frames;
};

extern BattleBg gBattleBgs[];
extern u8 gBattleBgPaletteNumbers[];
extern TilesetParts gBattleBgTilesetParts[];
extern u16 gBattleBgMetatilePairs[][2];
extern u16 gBattleBgLayoutSets[][2];

/* The lists of the rectangle animations, NULL: none */
extern MapTileAnimDef *gBattleBgRectAnims[];

extern const u32 gBattleBgPalettesBright[];
extern const u32 gBattleBgPalettes[];
extern const u32 gBattleBgTilesets[];
extern const u32 gBattleBgMetatileSets[];
extern const u32 gBattleBgLayouts[];

#endif /* GUARD_BATTLE_BATTLE_BG_H */
