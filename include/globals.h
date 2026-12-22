#ifndef GUARD_GLOBALS_H
#define GUARD_GLOBALS_H

#include "struct/game_vars.h"
#include "global.h"
#include "struct/anim_set.h"
#include "struct/battle_params.h"
#include "struct/area_entry.h"
#include "struct/items.h"
#include "struct/field_map.h"
#include "struct/party.h"
#include "struct/part_template.h"
#include "struct/tile_info.h"
#include "struct/vtable.h"

struct ScreenTimer;
struct MiniObjClass;
struct ResetInfo;
struct SaveFile;
struct BattleEntry;
struct BattleWork;
struct EepromType;
struct GameState;
struct IoShadow;
struct OamNode;
struct ObjListHead;
struct PartySpriteRec;
struct Party;
union SaveSlotCtl;
struct SplinePath;
struct Sys;
struct TaskDesc;
struct UnpackJob;
struct World;

/* Variables and tables that several modules share. Each module that is the only user of a
   variable declares it itself. */

/* EWRAM variables */
extern struct ObjListHead gObjLists;
extern struct ObjListHead *gModelCtx; /* the object list (gObjLists) once sprites_init set it up */
extern struct ResetInfo gResetInfo;

/* IWRAM variables */
extern struct Sys gSys;
extern u8 gSysLang;
extern u8 gRunningScreen; /* enum RunningScreen; nothing reads it */
extern void (*gUnpackMode)(void);
extern u8 gUnpackQueueCount;
extern struct UnpackJob *gUnpackQueue[]; /* unpack queue: jobs waiting to decompress */
extern u16 gKeySoundMask;
extern union SaveSlotCtl gSaveSlotCtl; /* save/session state bits */
extern struct ScreenTimer *gScreenTimer;
/* The object-list routines copied into a heap block: gSortOamNodes is the block itself and its
 * first routine (sorts the OAM nodes between the first and the last), gWriteOamNodes writes
 * the objects to OAM and returns the next OAM entry, gClearOamNodes a third routine. */
extern void (*gSortOamNodes)(struct OamNode *first, struct OamNode *last);
extern u16 *(*gWriteOamNodes)(struct OamNode *list, u16 *oam);
extern void (*gClearOamNodes)(struct OamNode *nodes, u32 count);
/* The routines that draw the parts of a cell (DrawPartsFn), by the format of the parts */
extern struct OamNode *(*gDrawPartsRoutines[])(struct OamNode *node, struct Sprite *obj, u8 **cells,
                                               s32 count, u8 *tiles, s8 *matrices, u32 nextMatrix, u8 *drawn);
/* Bit i set: sprite-command handler i (gDrawPartsRoutines[i]) has been loaded into its own heap block. */
extern u8 gDrawPartsInRam;
extern struct AreaEntry gAreaLayerCfg;
extern u16 *gGradientColors;
extern u16 *gGradientLines;
extern struct SplinePath *gActorSplinePath;
extern u8 *gTileShiftCodeRam;
extern struct TextCursor *gTextBoxState;
extern struct TextInsert *gTextInsertState;
extern struct SlotTable *gFieldTextSprites;
extern struct TextHolder *gFieldText;
extern struct FieldScriptState *gFieldScript;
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
extern u8 oam_nodes_clear_routine[];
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
extern s16 gLightShapePoints[];
extern struct IoShadow *gBgRequestPtr; /* points at the I/O register shadows at 0x02000000 */
extern const u32 gSpriteTables[]; /* addresses of the banks' sprite tables */
#define SPRITE_ENTRY(bank, index) ((const struct SpriteEntry *)(gSpriteTables[bank] + ((index) << 2)))
extern const union TileArchive *const gTileArchives[];
extern u16 **gSpritePalettes[];
extern u16 **gSpritePalettesBright[];
extern const s16 gTileCodeOffsets[];
extern s16 gDirVectors[];
extern const u8 gDpadHeadingTable[];
extern const u8 gButtonIconTiles[];
extern const u8 gButtonIconSizes[];
/* [dirMode][allDirsDrawn][direction]: the frame within the group (bits 0-6) and whether it is drawn flipped
 * (bit 7). dirMode 0: the frames face one direction, 1: four, 2 and 3: eight. */
extern const u8 gFrameAttrTable[];

/* the direction number the animations of an object have for the way it faces */
#define OBJ_ANIM_DIR(obj) gFrameAttrTable[((obj)->dirMode << 4) + (obj)->dir + 8]
extern const struct AreaEntry gAreaEntryTable[];
extern const struct MapChangeSet gMapChanges[];
extern const u8 gRomPaletteStatus[];
extern u8 gClaimKindTable[];
extern const u16 gTextModeTable[];
extern const u8 gHeightTable[];
extern const u16 gTextWidthTable[]; /* text box height in tiles, by box size */
extern const struct LevelExp gLevelExpTable[2][99];
extern const struct ItemEntry gItemTable[];
extern const struct SymbolEntry gSymbolTable[];
extern const struct SymbolEntry gStringTable12[];
extern struct GearRow gRowTableC[];
extern struct GearRow gRowTable[];
extern struct Gear8Row gRowTable8[];
extern const struct TileInfo gTileInfoTbl[];
extern u8 *const gRoomObjLists[];
extern const u8 gText[];
extern const u16 gPictureOffsets[];
extern u16 gGlyphIndexTable[];
extern const u16 gHeroPoseSprites[2][6][3];
extern struct PartSetup gPartSetupB;
extern struct PartSetup gPartSetupA;
extern u16 gItemEffects[];
extern const struct Attack gMarioSoloAttacks[];
extern const struct Attack gMarioSoloAttacksHammer[];
extern const struct Attack gLuigiSoloAttacks[];
extern const struct PartTemplate gPartTemplates[];
extern const struct MotionEntry gBattleLayouts[][6];
extern const struct BattleEntry gBattles[];
extern u32 **const gDriverParams[]; /* the fonts of the text printer */
extern const u8 gRoom149Layer1[];
extern const u8 gPictureArchiveData[];
extern u32 gMapTable[];
extern const struct TaskDesc gDefaultTaskDesc;
extern const u8 gRoomTriggerTaskClass[];
extern const u8 gRoomSpriteTaskClass[];
extern const u8 gBattleMapClass[];
extern const u8 gWindowChildClass[];
extern const u8 gSubCallbacks[];
extern const u8 gSceneDisplayClass[];
extern const struct BaseObjClass gBaseObjClass;
extern const u8 gClassScene[];
extern const u8 gClassTask[];
extern const struct MiniObjClass gClassEc78[];
extern const struct MiniObjClass gClassSpriteB[];
extern const struct MiniObjClass gClassSpriteA[];
extern const struct MiniObjClass gClassCounter[];

/* Routines that are copied to RAM and run there */
extern u8 clear_spans_routine[];
extern u8 canvas_tiles_routine[];

#endif /* GUARD_GLOBALS_H */
