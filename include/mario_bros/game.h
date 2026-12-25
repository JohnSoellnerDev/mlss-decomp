#ifndef GUARD_MARIO_BROS_GAME_H
#define GUARD_MARIO_BROS_GAME_H

#include "global.h"

struct MbPlayer;
struct MbSprite;
struct MbActor;
struct MbBattleResult;
struct MbStageTitle;

#define EXTRA_LIFE_SCORE 20000

/* The running game (gMb.game): score, lives and the routines that differ between the kinds of game */
struct MbGame
{
    /* 00 */ u32 scores[4];
    /* 10 */ u32 scoreToLife[4]; /* points until the extra life; below 0: he has got it */
    /* 20 */ u16 timer;
    /* 22 */ u16 song;
    /* 24 */ u16 bonusTime;  /* frames that are left in a bonus stage */
    /* 26 */ s16 burstCount; /* how many EFFECT_BURST there are */

    /* 28 */ u8 powShake    : 2; /* enum MbPowShake */
    /* 28 */ u8             : 2;
    /* 28 */ u8 frozen      : 1; /* the playing field stands still */
    /* 28 */ u8 redrawPanel : 1;
    /* 28 */ u8 tilesLoaded : 1; /* the tiles of the playing field are in VRAM */
    /* 28 */ u8 unused28_7  : 1; /* only cleared, like the next byte */
    /* 29 */ u8 unused29;

    /* 2A */ u8 targetsLeft; /* enemies to defeat or coins of a bonus stage */
    /* 2B */ u8 bonusCoins;  /* coins of a bonus stage, 0 in other stages */
    /* 2C */ u8 sceneNumber;
    /* 2D */ u8 wins[4]; /* battle: rounds that every player has won */
    /* 31 */ u8 jingle;
    /* 32 */ u8 bonusTimeColor;

    /* 33 */ u8 hasCoins; /* the picture of the coins on the field turns */
    /* 34 */ u8 coinFrame;
    /* 35 */ u8 coinTimer;
    /* 36 */ u8 waterFrame;
    /* 37 */ u8 waterTimer;
    /* 38 */ u8 floorTimer; /* floors that vanish before the stage begins; 0x80: they are gone */

    /* 39 */ u8 playerMax   : 2; /* number of players - 1 */
    /* 39 */ u8 localPlayer : 2; /* battle: the player on this console */
    /* 39 */ u8 winners     : 4; /* battle: bit n: player n has won the round */
    /* 3A */ u8 fieldStyle;      /* enum MbFieldStyle */
    /* 3B */ u8 fieldAnimStep;   /* the moving part of the picture behind the field */
    /* 3C */ u8 fieldAnimTimer;

    /* 3D */ u8 playersOver     : 4; /* classic: bit n: player n has no lives left */
    /* 3D */ u8 battleLevel     : 2; /* easy, normal or hard: BOOT_OPTIONS */
    /* 3D */ u8 battleFireballs : 1;
    /* 3D */ u8 classicChosen   : 1; /* the title screen shows "PRESS START" instead of the menu */

    /* 3E */ u8 handicaps[4]; /* battle: coins that every player has at the start of a round */
    /* 42 */ u8 credits;      /* how often a player may still continue */
    /* 43 */ u8 lives[4];
    /* 47 */ u8 continueQueue[4]; /* player + 1; the first one is asked whether he continues */
    /* 4B */ u8 unused4B;
    /* 4C */ u8 wallTimer;

    /* 50 */ struct MbStageTitle *stageTitle;
    /* 54 */ struct MbBattleResult *result; /* only between two rounds of a battle */
    /* 58 */ u8 (*findOverlap)(struct MbActor *actor);
    /* 5C */ u8 (*tileKindAt)(s16 x, s16 y);
    /* 60 */ u8 (*findHitActor)(struct MbPlayer *player);
    /* 64 */ void (*drawSprite)(struct MbSprite *sprite);
    /* 68 */ void (*drawPlayer)(struct MbPlayer *player);
};

extern const u8 gFieldAnimCounts[4];       /* steps of the animation for every MbFieldStyle */
extern const u8 gFieldAnimDurations[4][6]; /* frames */
extern const u8 gFieldAnimPictures[4][6];
extern const u16 gFieldAnimPlaces[11]; /* of every picture in gFieldAnimTiles */
extern const u16 gFieldAnimSizes[11];  /* bytes */
extern const u16 gFieldAnimVram[4];    /* where the tiles go, for every MbFieldStyle */
extern const u16 gLavaAnimPlaces[4];
extern const u32 gFieldAnimTiles[];

void mb_classic_end(void);
void mb_classic_next_stage(void);
void mb_classic_step(void);
void mb_field_anim_step(void);
void mb_game_init(void);
void mb_game_free(void);
void mb_floors_show(void);
void mb_floors_hide(void);
void mb_floors_blink_step(void);

#endif /* GUARD_MARIO_BROS_GAME_H */
