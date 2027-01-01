/* The tables of the players: their poses, colours, sounds and states. The ROM has them in one piece, in another order than
 * the files that use them (player_*.c): those were probably one. */

#include "global.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/player_motion.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/player_states.h"

/* a player before the game */
const struct MbPlayer gPlayerInit = {
#include "data/mario_bros/player_tables/gPlayerInit.inc"
};

#include "data/mario_bros/player_tables/gPoseSprites_refs.inc"

/* enum MbPlayerPose: Super Mario */
const struct MbOam *const gPoseSprites[POSE_COUNT] = {
#include "data/mario_bros/player_tables/gPoseSprites.inc"
};

#include "data/mario_bros/player_tables/gPoseSpritesSmall_refs.inc"

const struct MbOam *const gPoseSpritesSmall[POSE_COUNT] = {
#include "data/mario_bros/player_tables/gPoseSpritesSmall.inc"
};

/* where the cap of every player lies who is out */
const s32 gCapX[4] = {
#include "data/mario_bros/player_tables/gCapX.inc"
};

const s32 gBattleCapX[4] = {
#include "data/mario_bros/player_tables/gBattleCapX.inc"
};

const u8 gLiftPoses[6] = {
#include "data/mario_bros/player_tables/gLiftPoses.inc"
};

/* of the high jump */
const u8 gSpinPoses[6] = {
#include "data/mario_bros/player_tables/gSpinPoses.inc"
};

/* from PLAYER_HIT to PLAYER_BUBBLE */
const u8 gLostPoses[6] = {
#include "data/mario_bros/player_tables/gLostPoses.inc"
};

const u8 gWalkPoses[3] = {
#include "data/mario_bros/player_tables/gWalkPoses.inc"
};

const u8 gCarriedPoses[3] = {
#include "data/mario_bros/player_tables/gCarriedPoses.inc"
};

const u8 gCarryPoses[3] = {
#include "data/mario_bros/player_tables/gCarryPoses.inc"
};

const u16 gStepSongs[8] = {
#include "data/mario_bros/player_tables/gStepSongs.inc"
};

#include "data/mario_bros/player_tables/gPlayerFlashPalettes_refs.inc"

/* flashing before the high jump */
const u16 *const gPlayerFlashPalettes[4][PALETTE_FRAMES] = {
#include "data/mario_bros/player_tables/gPlayerFlashPalettes.inc"
};

#include "data/mario_bros/player_tables/gPlayerPalettes_refs.inc"

/* 0: normal; all of them with a star */
const u16 *const gPlayerPalettes[4][PALETTE_FRAMES] = {
#include "data/mario_bros/player_tables/gPlayerPalettes.inc"
};

#include "data/mario_bros/player_tables/gStarSparkleColors_refs.inc"

/* three colours of the sparks around him */
const u16 *const gStarSparkleColors[PALETTE_FRAMES] = {
#include "data/mario_bros/player_tables/gStarSparkleColors.inc"
};

/* of a player whom a fireball or a flame has hit */
const u16 gBurntPalette[16] = {
#include "data/mario_bros/player_tables/gBurntPalette.inc"
};

/* a Freezie or an icicle */
const u16 gFrozenPalette[16] = {
#include "data/mario_bros/player_tables/gFrozenPalette.inc"
};

/* for every player: where they are in the tilemap */
u16 *const gMeterTilemaps[4] = {
#include "data/mario_bros/player_tables/gMeterTilemaps.inc"
};

/* 1 << player */
const u8 gFigureMaskTable[PLAYER_COUNT] = {
#include "data/mario_bros/player_tables/gFigureMaskTable.inc"
};

/* where every player starts: x, 24.8 */
const s32 gPlayerStartX[4] = {
#include "data/mario_bros/player_tables/gPlayerStartX.inc"
};

/* and his camera */
const u16 gPlayerStartCameraX[4] = {
#include "data/mario_bros/player_tables/gPlayerStartCameraX.inc"
};

/* tiles of the four coins that turn */
const u16 gCoinTurnTiles[COIN_TURN_FRAMES][4] = {
#include "data/mario_bros/player_tables/gCoinTurnTiles.inc"
};

/* the platform of a player who comes back gets smaller */
const u16 gPlatformTiles[3] = {
#include "data/mario_bros/player_tables/gPlatformTiles.inc"
};

/* he blinks faster and faster while nothing hurts him */
const u8 gSafeBlinkMasks[16] = {
#include "data/mario_bros/player_tables/gSafeBlinkMasks.inc"
};

/* enum MbPoints for the enemies that are kicked in a row */
const u16 gKickPoints[5] = {
#include "data/mario_bros/player_tables/gKickPoints.inc"
};

const u16 gKickSongs[5] = {
#include "data/mario_bros/player_tables/gKickSongs.inc"
};

/* from the "P" of a sign to the number of the player */
const u16 gSignNumberX[4] = {
#include "data/mario_bros/player_tables/gSignNumberX.inc"
};

/* "CLOSE": y, shape, x, tile and palette of three sprites */
const s32 gCloseSprites[3 * 5] = {
#include "data/mario_bros/player_tables/gCloseSprites.inc"
};

/* and whether he faces to the right */
const u8 gPlayerStartFacesRight[4] = {
#include "data/mario_bros/player_tables/gPlayerStartFacesRight.inc"
};

const u8 gGrowPoses[6] = {
#include "data/mario_bros/player_tables/gGrowPoses.inc"
};

/* enum MbPlayerState */
MbPlayerFn *const gPlayerStateHandlers[26] = {
#include "data/mario_bros/player_tables/gPlayerStateHandlers.inc"
};

/* "CLEAR!!" */
const u16 gClearTiles[7] = {
#include "data/mario_bros/player_tables/gClearTiles.inc"
};

/* from one letter to the next */
const u16 gClearX[7] = {
#include "data/mario_bros/player_tables/gClearX.inc"
};
