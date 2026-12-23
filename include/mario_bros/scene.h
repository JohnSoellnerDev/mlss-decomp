#ifndef GUARD_MARIO_BROS_SCENE_H
#define GUARD_MARIO_BROS_SCENE_H

#include "global.h"
#include "mario_bros/title.h"

struct MbSpawnList;

/* Looks of the playing field: tiles, colours and the picture behind it */
enum MbFieldStyle
{
    FIELD_STYLE_PIPES = 0,
    FIELD_STYLE_LAVA = 1,
    FIELD_STYLE_CASTLE = 2,
    FIELD_STYLE_SNOW = 3
};

/* A kind of stage (gSceneRecords) or a course of the battle (gBattleSceneRecords) */
struct MbSceneRecord
{
    /* 00 */ const struct MbSpawnList *spawns; /* the enemies and when they come */
    /* 04 */ u8 style; /* enum MbFieldStyle */
    /* 08 */ const u8 *coins; /* of a bonus stage: x and y in cells of 8 pixels, kind; ends with 0xFF */
    /* 0C */ u8 jingle; /* song before the start */
    /* 0E */ u16 song;
    /* 10 */ u8 targetCount; /* enemies to defeat or coins to collect */
};

extern const struct MbSceneRecord *const gSceneRecords[]; /* MbGame.sceneNumber */
extern const u8 *const gSceneLayouts[]; /* pairs of a cell and its count, LAYOUT_* */

extern const struct MbSceneRecord *const gBattleSceneRecords[12];
extern const u8 *const gBattleLayouts[12];

#define LAYOUT_NEXT_BLOCK 0xC7 /* the next 32 x 32 cells */
#define LAYOUT_END 0xC8

/* The playing field */
struct MbField
{
    /* 00 */ u8 *cells; /* enum MbCell: mb_cell_get */
    /* 04 */ u16 unk4;
    /* 08 */ u32 unk8;
    /* 0C */ u32 unkC;
    /* 10 */ u8 unk10;
    /* 11 */ u8 unk11;
    /* 14 */ const struct MbSpawnList *spawns;
    /* 18 */ u16 unk18;
    /* 1A */ u8 unk1A;
    /* 1C */ u16 unk1C;
    /* 1E */ u8 unk1E;
    /* 20 */ u32 unk20[2];
    /* 28 */ u8 unk28;
    /* 29 */ u8 unk29;
    /* 2A */ u8 unk2A;
};

/* The memory of the running part of the program (gMb.scene) */
union MbScene
{
    struct MbTitle title;
    struct MbField field;
};

#endif /* GUARD_MARIO_BROS_SCENE_H */
