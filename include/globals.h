#ifndef GUARD_GLOBALS_H
#define GUARD_GLOBALS_H

#include "struct/game_vars.h"
#include "global.h"
#include "struct/battle_entry.h"
#include "struct/area_entry.h"
#include "struct/gear8_row.h"
#include "struct/gear_row.h"
#include "struct/item_entry.h"
#include "struct/layer3_info.h"
#include "struct/level_exp.h"
#include "struct/part_template.h"
#include "struct/symbol_entry.h"
#include "struct/text_row12.h"
#include "struct/tile_info.h"
#include "struct/vt_entry.h"

struct ScreenTimer;
struct MiniObjClass;
struct ResetInfo;
struct SaveFile;
struct BattleEntry;
struct BattleWork;
struct EepromType;
struct GameState;
struct IoShadow;
struct ObjListHead;
struct PartySpriteRec;
struct Party;
union SaveSlotCtl;
struct SaveCtl;
struct SplinePath;
struct Sys;
struct TaskDesc;
struct UnpackJob;
struct World;

/* Variables and tables that several modules share. Each module that is the only user of a
   variable declares it itself. */

/* EWRAM variables */
/* Shadows of the LCD I/O registers 0x04000000-0x04000055; the VBlank handler copies them to the
   registers, so they are volatile. */
extern u8 gDispCntHiShadow[];
extern vu16 gDispStatShadow;
extern vu16 gBg0CntShadow;
extern vu16 gBg1CntShadow; /* BG1CNT shadow */
extern vu16 gBg2CntShadow;
extern vu16 gBg3CntShadow;
extern vu16 gBg0HOfsShadow; /* BG0HOFS shadow, followed by the other scroll registers */
extern vu16 gBg0VOfsShadow;
extern vu16 gBg1HOfsShadow;
extern vu16 gBg1VOfsShadow;
extern vu16 gBg2HOfsShadow;
extern vu16 gBg2VOfsShadow;
extern vu16 gBg3HOfsShadow; /* BG3HOFS shadow, then BG3VOFS */
extern vu16 gBg3VOfsShadow;
extern vu16 gWin0HShadow; /* WIN0H shadow, followed by WIN1H, WIN0V, WIN1V, WININ, WINOUT */
extern vu16 gWin0VShadow; /* WIN0V shadow, then WIN1V (copied to 0x04000044) */
extern vu16 gWinInShadow; /* WININ shadow, then WINOUT (copied to 0x04000048) */
extern vu16 gWinOutShadow;
extern vu16 gBldCntShadow; /* BLDCNT shadow, followed by BLDALPHA and BLDY */
extern vu16 gBldAlphaShadow;
extern vu16 gBldYShadow;
extern u8 gBgPaletteShadow[]; /* BG palette shadow: 16 palettes of 0x20 bytes */
extern u8 gBgPalette8Shadow[];
extern u8 gBgPalette15Shadow[];
extern u16 gBgPalette15Color9Shadow;
extern u8 gObjPaletteShadow[]; /* OBJ palette shadow: 16 palettes of 0x20 bytes */
extern u8 gObjPalette14Shadow[];
extern u8 gObjPalette15Shadow[];
extern struct ObjListHead gObjLists;
extern struct ObjListHead *gModelCtx; /* the object list (gObjLists) once init_obj_09a8 set it up */
extern u16 gObjSlotTable[];
extern struct ResetInfo gResetInfo;

/* IWRAM variables */
extern struct Sys gSys;
extern u8 gSysLang;
extern u8 gFlowState;
extern void (*gUnpackTailRoutine)(void);
extern u8 gUnpackQueueCount;
extern struct UnpackJob *gUnpackQueue[]; /* unpack queue: jobs waiting to decompress */
extern u16 gLinkKeyMask;
extern union SaveSlotCtl gSaveSlotCtl; /* save/session state bits */
extern struct ScreenTimer *gCurObj;
/* The object-list routines copied into a heap block: gSpriteSortRoutine is the block itself and its
 * first routine (sorts the object list, called with (head, head + 0xA14)), gSpriteEmitRoutine writes
 * the objects to OAM and returns the next OAM entry, gSpriteThirdRoutine a third routine. */
extern void (*gSpriteSortRoutine)();
extern u16 *(*gSpriteEmitRoutine)(void *list, u16 *oam);
extern void (*gSpriteThirdRoutine)();
/* SPRITE_CMD_HANDLER_COUNT sprite-command handlers, Thumb addresses (block + 1), called by
 * the sprite script interpreter in gfx/line_draw.c. */
extern u32 gSpriteCmdHandlers[];
/* Bit i set: sprite-command handler i (gSpriteCmdHandlers[i]) has been loaded into its own heap block. */
extern u8 gSpriteHandlerMask;
extern struct AreaEntry gAreaLayerCfg;
extern u16 *gBg3GradientColors;
extern u16 *gBg3GradientLines;
extern struct SplinePath *gBuildAnimRecord;
extern u8 *gTileShiftCodeRam;
extern struct TextCursor *gTextBoxState;
extern void *gTextInsertState;
extern struct SlotTable *gEffectSlotTable;
extern struct TextHolder *gEffectTextHolder;
extern struct FieldScriptState *gEffectState;
extern struct World *gWorld;
extern struct BattleWork *gWorkBuf;
extern u16 *gWinLineTablePtr;
extern struct Party *gParty; /* the party block: the bros' records, money, items and gear */
/* the two sprite records in the party block (gParty->sprites) */
extern struct PartySpriteRec *gPartySpriteRecs;
extern struct SaveFile *gSaveImageBuf;
extern struct GameMode gGameMode;
extern struct IrisBuf *gIrisHblankBuf;
extern struct GameState *gGamePtr;
extern const struct EepromType *gSaveLayoutCurrent;

/* ROM tables and data */
extern u8 sprite_hook_c[];
extern u8 gRamRoutinesRomEnd[];
extern u8 var_block_routines[];
extern u8 rle_row_draw_routine[];
extern u8 var_block_routine[];
extern u8 tile_shift_copy[];
extern u8 menu_obj_routine[];
extern const u8 gSceneBgGfxPack[];
extern const u16 gScenePaletteA[];
extern const u8 gSceneTilemap[];
extern const u8 gPairContactActionTable[];
extern u8 iwram_overlay[];
extern u8 iwram_text_routine_1[];
extern u8 iwram_text_routine_2[];
extern u8 iwram_text_routine_3[];
extern u8 iwram_text_routine_4[];
extern u8 iwram_text_routine_5[];
extern u8 iwram_text_routine_6[];
extern u8 iwram_text_routine_7[];
extern u8 iwram_text_routine_8[];
extern u8 iwram_text_routine_9[];
extern u8 iwram_text_routine_10[];
extern u8 iwram_text_routine_11[];
extern const u8 gHeapTagWindowObj[];
extern const u8 gAnim9fc0[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gPartBScriptAfterARelease[];
extern const u8 gPartCScriptAfterARelease[];
extern const u8 gPartBScriptWindowLayout[];
extern const u8 gPartCScriptWindowLayout[];
extern s16 gOffsetRows[];
extern struct IoShadow *gBgRequestPtr; /* points at the I/O register shadows at 0x02000000 */
extern const u32 gTableEntryRows[]; /* addresses of the banks' sprite tables (struct SpriteEntry) */
extern u8 *gWindowData[];
extern u16 **gPartListsA[];
extern u16 **gPartListsB[];
extern const s16 gTileCodeOffsets[];
extern s16 gDirVectors[];
extern const u8 gNibbleDirTable[];
extern const u8 gRomTileOfsA[];
extern const u8 gRomTileOfsB[];
extern const u8 gFrameAttrTable[];
extern const struct AreaEntry gAreaEntryTable[];
extern const struct Layer3Info gLayer3Table[];
extern const u8 gRomPaletteStatus[];
extern u8 gClaimKindTable[];
extern const u16 gTextModeTable[];
extern const u8 gHeightTable[];
extern const u16 gTextWidthTable[]; /* text box height in tiles, by box size */
extern const struct LevelExp gLevelExpTable[2][99];
extern const struct ItemEntry gItemTable[];
extern const struct SymbolEntry gSymbolTable[];
extern const struct TextRow12 gStringTable12[];
extern struct GearRow gRowTableC[];
extern struct GearRow gRowTable[];
extern struct Gear8Row gRowTable8[];
extern const struct TileInfo gTileInfoTbl[];
extern u8 *const gRecordPtrTable[];
extern const u8 gText[];
extern const u16 gTileHalfTable[];
extern u16 gGlyphIndexTable[];
extern const u16 gActionCodes[2][6][3];
extern struct PartSetup gPartSetupB;
extern struct PartSetup gPartSetupA;
extern u16 gEffectCodeTable[];
extern const struct Attack gAnim278[];
extern const struct Attack gAnim284[];
extern const struct Attack gAnim374[];
extern const struct PartTemplate gPartTemplates[];
extern const struct MotionEntry gRomMotionTable[][6];
extern const struct BattleEntry gTaskPickTable[];
extern u32 gDriverParams[];
extern const u8 gRoom149Layer1[];
extern const u8 gPictureArchiveData[];
extern u32 gMapTable[];
extern const struct TaskDesc gDefaultTaskDesc;
extern const u8 gEntryUpdateTaskClass[];
extern const u8 gObjUpdateOamTaskClass[];
extern const u8 gMapObjDescriptor[];
extern const u8 gWindowChildClass[];
extern const u8 gSubCallbacks[];
extern const u8 gSceneDisplayClass[];
extern struct VtEntry gClassEa88[];
extern const u8 gClassScene[];
extern const u8 gClassTask[];
extern const struct MiniObjClass gClassEc78[];
extern const struct MiniObjClass gClassSpriteB[];
extern const struct MiniObjClass gClassSpriteA[];
extern const struct MiniObjClass gClassCounter[];

/* Routines that are copied to RAM and run there */
extern u8 serial_routine_b[];
extern u8 serial_routine_a[];

#endif /* GUARD_GLOBALS_H */
