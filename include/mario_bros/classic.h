#ifndef GUARD_MARIO_BROS_CLASSIC_H
#define GUARD_MARIO_BROS_CLASSIC_H

#include "global.h"

struct MbPlayer;

/* gMb.phase in the classic game: index into gClassicPhaseTable */
enum MbClassicPhase
{
    CLASSIC_LOAD = 0,
    CLASSIC_TITLE = 1,
    CLASSIC_PLAY = 2,
    CLASSIC_END = 3,
    CLASSIC_NEXT_STAGE = 4,
    CLASSIC_PLAY_ON = 5, /* a player has no lives left, others play on */

    CLASSIC_CLEARED = 6,
    CLASSIC_TIME_UP = 7, /* the end of a bonus stage */

    CLASSIC_RESULT_LOAD = 8,
    CLASSIC_RESULT_FADE_IN = 9,
    CLASSIC_RESULT_BEGIN = 10,
    CLASSIC_COUNT_COINS = 11, /* one phase to count and one to wait for every player */

    CLASSIC_ALL_COUNTED = 19,
    CLASSIC_VERDICT = 20,
    CLASSIC_RESULT_LEAVE = 21
};

#define FIELD_TILES_COPY (VRAM + 0xE800) /* a copy of the tiles that depend on the style of the field */
#define FIELD_TILES_SIZE 0x1800

extern const u16 gFieldFirstTiles[]; /* for every MbFieldStyle: where the first tiles come from */
extern const u16 gFieldSecondTiles[];
extern const u16 gLavaColors[4];
extern const u8 gFieldBgTiles[];
extern const u8 gFieldObjTiles[];

extern const u16 gFieldBgPalette[0x100];
extern const u16 gFieldObjPalette[0x100];

extern const u8 gFieldPipesMap[]; /* the picture behind the field for every style */
extern const u8 gFieldLavaMap[];
extern const u8 gFieldCastleMap[];
extern const u8 gFieldSnowMap[];
extern const u16 gCellTiles[]; /* tile map entry of every cell */

extern const u16 gBonusTimeFrameTop[6];
extern const u16 gBonusTimeFrameBottom[6];
extern const u16 gBonusTimeColors[3][3];
extern const u8 gBonusSignDurations[4];
extern const u16 gBonusSignColors[4];

extern const u16 gPressStartTiles[10];
extern const u16 gContinueOverTiles[4]; /* tiles of the letters: "OVER", "CONTINUE?" and so on */
extern const u16 gContinueTiles[9];
extern const u16 gContinueYesTiles[3];
extern const u16 gContinueNoTiles[2];
extern const u16 gCreditTiles[6];

void mb_draw_bonus_time(void);
void mb_classic_load(void);
u8 mb_bonus_sign_step(void);
void mb_classic_title(void);
void mb_classic_play(void);
void mb_draw_game_over(struct MbPlayer *player);
void mb_draw_continue(struct MbPlayer *player);
void mb_classic_play_on(void);
void mb_classic_cleared(void);

#endif /* GUARD_MARIO_BROS_CLASSIC_H */
