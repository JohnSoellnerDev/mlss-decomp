#ifndef GUARD_GLOBALS_H
#define GUARD_GLOBALS_H

#include "global.h"

struct EepromType;
struct GameState;
struct SplinePath;
struct Sys;
struct World;

/* Variables and tables that several modules share. Each module that is the only user of a
   variable declares it itself. */

/* EWRAM variables */
extern u8 gUnk_02000001[];
extern u16 gUnk_02000008;
extern u16 gUnk_0200000E;
extern u16 gUnk_0200004A;
extern u16 gUnk_02000052;
extern u8 gUnk_02000180[];
extern u16 gUnk_02000272;
extern u8 gUnk_02000440[];
extern u8 gUnk_02000460[];
extern u16 gUnk_0203FFC4[];
extern u8 gUnk_0203FFF8[];

/* IWRAM variables */
extern struct Sys gSys;
extern u8 gUnk_03000388[];
extern u8 gSysLang;
extern u8 gFlowState;
extern void (*gUnk_03000C78)(void);
extern u16 gUnk_03000D3C;
extern u32 gUnk_03000D50;
extern u32 gUnk_03000D58[];
extern u8 gUnk_03000D70;
extern u8 gUnk_03000DD0[];
extern struct SplinePath *gUnk_03000E18;
extern u8 *gUnk_03000FB4;
extern u8 *gUnk_03000FC8;
extern u8 *gUnk_03000FCC;
extern u8 *gEffectState;
extern struct World *gWorld;
extern u8 *gWorkBuf;
extern u8 *gUnk_03001014;
extern struct GameState *gGamePtr;
extern const struct EepromType *gUnk_03001BD0;

/* ROM tables and data */
extern u8 sprite_hook_c[];
extern u8 gUnk_08000AF0[];
extern u8 var_block_routine[];
extern u8 tile_shift_copy[];
extern const u8 gUnk_08002D2C[];
extern const u8 gSceneTilemap[];
extern const u8 gUnk_0800E210[];
extern u8 iwram_overlay[];
extern const u8 gHeapTagWindowObj[];
extern const u8 gAnim9fc0[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gPartBScriptAfterARelease[];
extern const u8 gPartCScriptAfterARelease[];
extern const u8 gPartBScriptWindowLayout[];
extern const u8 gPartCScriptWindowLayout[];
extern const u32 gTableEntryRows[];
extern const u8 gRomTileOfsA[];
extern const u8 gRomTileOfsB[];
extern const u8 gFrameAttrTable[];
extern const u8 gRomPaletteStatus[];
extern const u8 gHeightTable[];
extern u32 gTextExtraFlagPtrs[];
extern u32 gTextCountPtrs[];
extern u32 gTextKindPtrs[];
extern u32 gTextModePtrs[];
extern u32 gTextHalfPtrs[];
extern u8 *const gRecordPtrTable[];
extern const u16 gTileHalfTable[];
extern const u8 gAnim278[];
extern const u8 gAnim284[];
extern const u8 gAnim374[];
extern const u8 gTaskPickTable[];
extern u32 gDriverParams[];
extern const u8 gRoom149Layer1[];
extern const u8 gUnk_089F46B0[];
extern u32 gMapTable[];
extern const u8 gEntryUpdateTaskClass[];
extern const u8 gObjUpdateOamTaskClass[];
extern const u8 gObjBaseClass[];
extern const u8 gWindowChildClass[];
extern const u8 gSubCallbacks[];
extern const u8 gSceneDisplayClass[];
extern const u8 gTransitionClassDf60[];
extern const u8 gTransitionClassE080[];
extern const u8 gClassE100[];
extern const u8 gClassE380[];
extern const u8 gClassE400[];
extern const u8 gReleaseVtableE920[];
extern const u8 gClassScene[];
extern const u8 gClassTask[];
extern const u8 gClassEc78[];
extern const u8 gClassSpriteB[];
extern const u8 gClassSpriteA[];
extern const u8 gClassCounter[];

/* Routines that are copied to RAM and run there */
extern u8 serial_routine_b[];
extern u8 serial_routine_a[];

#endif /* GUARD_GLOBALS_H */
