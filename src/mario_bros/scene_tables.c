/* The stages: what the playing field looks like, which enemies come and when */

#include "global.h"
#include "mario_bros/actor.h"
#include "mario_bros/classic.h"
#include "mario_bros/scene.h"
#include "mario_bros/song.h"

/* tile map entry of every cell */
const u16 gCellTiles[] = {
#include "data/mario_bros/scene_tables/gCellTiles.inc"
};

#include "data/mario_bros/scene_tables/gBattleLayouts_refs.inc"

const u8 *const gBattleLayouts[12] = {
#include "data/mario_bros/scene_tables/gBattleLayouts.inc"
};

#include "data/mario_bros/scene_tables/gBattleSceneRecords_refs.inc"

const struct MbSceneRecord *const gBattleSceneRecords[12] = {
#include "data/mario_bros/scene_tables/gBattleSceneRecords.inc"
};

#ifndef BATTLE_PROGRAM
#include "data/mario_bros/scene_tables/gSceneLayouts_refs.inc"

/* pairs of a cell and its count, LAYOUT_* */
const u8 *const gSceneLayouts[] = {
#include "data/mario_bros/scene_tables/gSceneLayouts.inc"
};

#include "data/mario_bros/scene_tables/gSceneRecords_refs.inc"

/* MbGame.sceneNumber */
const struct MbSceneRecord *const gSceneRecords[] = {
#include "data/mario_bros/scene_tables/gSceneRecords.inc"
};
#endif
