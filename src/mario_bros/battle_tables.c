/* What the playing field and the results of the battle are drawn with. These tables lie in front of those of pause.c:
 * the files from battle_play.c to battle_draw.c were probably one. */

#include "global.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/classic.h"
#include "mario_bros/field_setup.h"
#include "mario_bros/result_draw.h"

/* for every MbFieldStyle: where the first tiles come from */
const u16 gFieldFirstTiles[] = {
#include "data/mario_bros/battle_tables/gFieldFirstTiles.inc"
};

const u16 gFieldSecondTiles[] = {
#include "data/mario_bros/battle_tables/gFieldSecondTiles.inc"
};

const u16 gBackPipesBlocks[4][4][4] = {
#include "data/mario_bros/battle_tables/gBackPipesBlocks.inc"
};

const u16 gBackLavaBlocks[4][4][4] = {
#include "data/mario_bros/battle_tables/gBackLavaBlocks.inc"
};

const u16 gBackCastleBlocks[4][4][4] = {
#include "data/mario_bros/battle_tables/gBackCastleBlocks.inc"
};

const u16 gBackSnowBlocks[4][4][4] = {
#include "data/mario_bros/battle_tables/gBackSnowBlocks.inc"
};

const u8 gBackPipesLayout[8 * 8] = {
#include "data/mario_bros/battle_tables/gBackPipesLayout.inc"
};

const u8 gBackLavaLayout[8 * 8] = {
#include "data/mario_bros/battle_tables/gBackLavaLayout.inc"
};

const u8 gBackCastleLayout[8 * 8] = {
#include "data/mario_bros/battle_tables/gBackCastleLayout.inc"
};

const u8 gBackSnowLayout[8 * 8] = {
#include "data/mario_bros/battle_tables/gBackSnowLayout.inc"
};

const u16 gLavaColors[4] = {
#include "data/mario_bros/battle_tables/gLavaColors.inc"
};

/* nothing uses it */
const u16 gUnusedResultTiles1[] = {
#include "data/mario_bros/battle_tables/gUnusedResultTiles1.inc"
};

/* "YOU WIN" */
const u16 gYouWinTiles[4] = {
#include "data/mario_bros/battle_tables/gYouWinTiles.inc"
};

/* "YOU LOSE" */
const u16 gYouLoseTiles[5] = {
#include "data/mario_bros/battle_tables/gYouLoseTiles.inc"
};

/* "DRAW" */
const u16 gDrawTiles[3] = {
#include "data/mario_bros/battle_tables/gDrawTiles.inc"
};

const u16 gFaceNumberTiles[4] = {
#include "data/mario_bros/battle_tables/gFaceNumberTiles.inc"
};

const u16 gWinnerNumberTiles[4] = {
#include "data/mario_bros/battle_tables/gWinnerNumberTiles.inc"
};

/* frames that a picture stays */
const u8 gWinnerFaceDurations[4] = {
#include "data/mario_bros/battle_tables/gWinnerFaceDurations.inc"
};

const u8 gLoserFaceDurations[4] = {
#include "data/mario_bros/battle_tables/gLoserFaceDurations.inc"
};

/* nothing uses it */
const u16 gUnusedResultTiles2[] = {
#include "data/mario_bros/battle_tables/gUnusedResultTiles2.inc"
};
