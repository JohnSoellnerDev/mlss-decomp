/* The pictures of the players: the sprites of every pose (enum MbPlayerPose), up to the one with affineParam 0xFFFF.
 * gPoseSprites and gPoseSpritesSmall say which pose has which; some poses share one. */

#include "mario_bros/player_sprites.h"

const struct MbOam gPoseWalk1[] = {
#include "data/mario_bros/player_sprites/gPoseWalk1.inc"
};

const struct MbOam gPoseWalk2[] = {
#include "data/mario_bros/player_sprites/gPoseWalk2.inc"
};

const struct MbOam gPoseStand[] = {
#include "data/mario_bros/player_sprites/gPoseStand.inc"
};

const struct MbOam gPoseCarry1[] = {
#include "data/mario_bros/player_sprites/gPoseCarry1.inc"
};

const struct MbOam gPoseCarry2[] = {
#include "data/mario_bros/player_sprites/gPoseCarry2.inc"
};

const struct MbOam gPoseCarryStand[] = {
#include "data/mario_bros/player_sprites/gPoseCarryStand.inc"
};

const struct MbOam gPoseLift[] = {
#include "data/mario_bros/player_sprites/gPoseLift.inc"
};

const struct MbOam gPoseCarryCrouch[] = {
#include "data/mario_bros/player_sprites/gPoseCarryCrouch.inc"
};

const struct MbOam gPoseThrow[] = {
#include "data/mario_bros/player_sprites/gPoseThrow.inc"
};

const struct MbOam gPoseCrouch[] = {
#include "data/mario_bros/player_sprites/gPoseCrouch.inc"
};

const struct MbOam gPoseDrop[] = {
#include "data/mario_bros/player_sprites/gPoseDrop.inc"
};

const struct MbOam gPoseSkid[] = {
#include "data/mario_bros/player_sprites/gPoseSkid.inc"
};

const struct MbOam gPoseJump[] = {
#include "data/mario_bros/player_sprites/gPoseJump.inc"
};

const struct MbOam gPoseUnused15[] = {
#include "data/mario_bros/player_sprites/gPoseUnused15.inc"
};

const struct MbOam gPoseHit[] = {
#include "data/mario_bros/player_sprites/gPoseHit.inc"
};

const struct MbOam gPoseGrowSmall[] = {
#include "data/mario_bros/player_sprites/gPoseGrowSmall.inc"
};

const struct MbOam gPoseGrowBig[] = {
#include "data/mario_bros/player_sprites/gPoseGrowBig.inc"
};

const struct MbOam gPoseSquashed[] = {
#include "data/mario_bros/player_sprites/gPoseSquashed.inc"
};

const struct MbOam gPoseSpin1[] = {
#include "data/mario_bros/player_sprites/gPoseSpin1.inc"
};

const struct MbOam gPoseSpin2[] = {
#include "data/mario_bros/player_sprites/gPoseSpin2.inc"
};

const struct MbOam gPoseSpin3[] = {
#include "data/mario_bros/player_sprites/gPoseSpin3.inc"
};

const struct MbOam gPoseSpin4[] = {
#include "data/mario_bros/player_sprites/gPoseSpin4.inc"
};

const struct MbOam gPoseWin[] = {
#include "data/mario_bros/player_sprites/gPoseWin.inc"
};

const struct MbOam gPoseCarried1[] = {
#include "data/mario_bros/player_sprites/gPoseCarried1.inc"
};

const struct MbOam gPoseCarried2[] = {
#include "data/mario_bros/player_sprites/gPoseCarried2.inc"
};

const struct MbOam gPoseCarried3[] = {
#include "data/mario_bros/player_sprites/gPoseCarried3.inc"
};

const struct MbOam gPoseFront[] = {
#include "data/mario_bros/player_sprites/gPoseFront.inc"
};

/* small */

const struct MbOam gSmallPoseWalk1[] = {
#include "data/mario_bros/player_sprites/gSmallPoseWalk1.inc"
};

const struct MbOam gSmallPoseWalk2[] = {
#include "data/mario_bros/player_sprites/gSmallPoseWalk2.inc"
};

const struct MbOam gSmallPoseStand[] = {
#include "data/mario_bros/player_sprites/gSmallPoseStand.inc"
};

const struct MbOam gSmallPoseCarry1[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarry1.inc"
};

const struct MbOam gSmallPoseCarry2[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarry2.inc"
};

const struct MbOam gSmallPoseCarryStand[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarryStand.inc"
};

const struct MbOam gSmallPoseAngel[] = {
#include "data/mario_bros/player_sprites/gSmallPoseAngel.inc"
};

const struct MbOam gSmallPoseLift[] = {
#include "data/mario_bros/player_sprites/gSmallPoseLift.inc"
};

const struct MbOam gSmallPoseCarryCrouch[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarryCrouch.inc"
};

const struct MbOam gSmallPoseThrow[] = {
#include "data/mario_bros/player_sprites/gSmallPoseThrow.inc"
};

const struct MbOam gSmallPoseCrouch[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCrouch.inc"
};

const struct MbOam gSmallPoseDrop[] = {
#include "data/mario_bros/player_sprites/gSmallPoseDrop.inc"
};

const struct MbOam gSmallPoseSkid[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSkid.inc"
};

const struct MbOam gSmallPoseJump[] = {
#include "data/mario_bros/player_sprites/gSmallPoseJump.inc"
};

const struct MbOam gSmallPoseUnused15[] = {
#include "data/mario_bros/player_sprites/gSmallPoseUnused15.inc"
};

const struct MbOam gSmallPoseHit[] = {
#include "data/mario_bros/player_sprites/gSmallPoseHit.inc"
};

const struct MbOam gSmallPoseGrowSmall[] = {
#include "data/mario_bros/player_sprites/gSmallPoseGrowSmall.inc"
};

const struct MbOam gSmallPoseSquashed[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSquashed.inc"
};

const struct MbOam gSmallPoseSpin1[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSpin1.inc"
};

const struct MbOam gSmallPoseSpin2[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSpin2.inc"
};

const struct MbOam gSmallPoseSpin3[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSpin3.inc"
};

const struct MbOam gSmallPoseSpin4[] = {
#include "data/mario_bros/player_sprites/gSmallPoseSpin4.inc"
};

const struct MbOam gSmallPoseWin[] = {
#include "data/mario_bros/player_sprites/gSmallPoseWin.inc"
};

const struct MbOam gSmallPoseCarried1[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarried1.inc"
};

const struct MbOam gSmallPoseCarried2[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarried2.inc"
};

const struct MbOam gSmallPoseCarried3[] = {
#include "data/mario_bros/player_sprites/gSmallPoseCarried3.inc"
};

const struct MbOam gSmallPoseUnused28[] = {
#include "data/mario_bros/player_sprites/gSmallPoseUnused28.inc"
};

const struct MbOam gSmallPoseFront[] = {
#include "data/mario_bros/player_sprites/gSmallPoseFront.inc"
};
