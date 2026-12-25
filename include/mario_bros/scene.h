#ifndef GUARD_MARIO_BROS_SCENE_H
#define GUARD_MARIO_BROS_SCENE_H

#include "global.h"
#include "mario_bros/title.h"

/* When an enemy comes out of a pipe, in frames since the start of the stage */
struct MbSpawn
{
    u16 kind; /* enum MbActorKind; ACTOR_NONE: no more */
    u16 time;
};

/* The enemies of a stage: those of the left pipe go to the right and those of the right pipe to the left. */
struct MbSpawnList
{
    struct MbSpawn right[4];
    struct MbSpawn left[4];
};

/* Looks of the playing field: tiles, colours and the picture behind it */
enum MbFieldStyle
{
    FIELD_STYLE_PIPES = 0,
    FIELD_STYLE_LAVA = 1,
    FIELD_STYLE_CASTLE = 2,
    FIELD_STYLE_SNOW = 3
};

#define COINS_END          0xFF
#define SCENE_BEFORE_FIRST 0xFF /* MbGame.sceneNumber: the next stage is the first one */

/* A kind of stage (gSceneRecords) or a course of the battle (gBattleSceneRecords) */
struct MbSceneRecord
{
    /* 00 */ const struct MbSpawnList *spawns; /* the enemies and when they come */
    /* 04 */ u8 style;                         /* enum MbFieldStyle */
    /* 08 */ const u8 *coins; /* of a bonus stage: x and y in cells of 8 pixels, kind; ends with COINS_END */
    /* 0C */ u8 jingle;       /* song before the start */
    /* 0E */ u16 song;
    /* 10 */ u8 targetCount; /* enemies to defeat or coins to collect */
};

extern const struct MbSceneRecord *const gSceneRecords[]; /* MbGame.sceneNumber */
extern const u8 *const gSceneLayouts[];                   /* pairs of a cell and its count, LAYOUT_* */

extern const struct MbSceneRecord *const gBattleSceneRecords[12];
extern const u8 *const gBattleLayouts[12];

#define LAYOUT_NEXT_BLOCK 0xC7 /* the next 32 x 32 cells */
#define LAYOUT_END        0xC8

/* The playing field */
struct MbField
{
    /* 00 */ u8 *cells;                /* enum MbCell: mb_cell_get */
    /* 04 */ u16 time;                 /* frames since the start of the stage */
    /* 08 */ struct MbSpawn nextRight; /* the next enemy that goes to the right */
    /* 0C */ struct MbSpawn nextLeft;
    /* 10 */ u8 rightCount; /* index of nextRight in the list */
    /* 11 */ u8 leftCount;

    /* 14 */ const struct MbSpawnList *spawns;
    /* 18 */ u16 redTimer; /* frames until the next red fireball; 0: none comes */
    /* 1A */ u8 redTarget; /* the player it is meant for */
    /* 1C */ u16 greenTimer;
    /* 1E */ u8 greenTarget;
    /* 20 */ u32 unused20[2];

    /* 28 */ u8 icicleCount;  /* chooses the place of the next icicle */
    /* 29 */ u8 freezieOut;   /* no other Freezie may come */
    /* 2A */ u8 frozenFloors; /* bit n: floor n + 1 is ice already or never freezes */
};

/* The memory of the running part of the program (gMb.scene) */
union MbScene
{
    struct MbTitle title;
    struct MbField field;
};

#endif /* GUARD_MARIO_BROS_SCENE_H */
