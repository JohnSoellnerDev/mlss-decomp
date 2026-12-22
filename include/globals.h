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
struct CartGame;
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
extern struct TextCursor *gTextCursor;
extern struct TextInsert *gTextInsert;
extern struct Emotes *gFieldEmotes;
extern struct TextLayer *gFieldText;
extern struct FieldScriptState *gFieldScript;
extern struct World *gWorld;
extern struct BattleWork *gWorkBuf;
extern u16 *gCircleWindowNext;
extern struct Party *gParty; /* the party block: the bros' records, money, items and gear */
/* the two sprite records in the party block (gParty->sprites) */
extern struct PartySpriteRec *gPartySpriteRecs;
extern struct SaveFile *gSaveFile;
extern struct CartMode gCartMode;
extern struct CartLines *gCartLines;
extern struct CartGame *gCartGame;
extern const struct EepromType *gEepromType;

/* ROM tables and data */
extern u8 oam_nodes_clear_routine[];
extern u8 gRamRoutinesRomEnd[];
extern u8 var_block_routines[];
extern u8 rle_row_draw_routine[];
extern u8 var_block_routine[];
extern u8 tile_shift_copy[];
extern u8 palette_blend_code[];
extern const u8 gCartTilesPack[];
extern const u16 gCartPalette[];
extern const u8 gCartDarknessMap[];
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
extern const u8 gHeapTagBarrelFade[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gBarrelMarioToBoardScript[];
extern const u8 gBarrelLuigiToBoardScript[];
extern const u8 gBarrelMarioNoScript[];
extern const u8 gBarrelLuigiNoScript[];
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
extern const u8 gTextPalettes[];
extern u8 gEmoteDurations[];
extern const u16 gTextSounds[];
extern const u8 gTextBoxTopGaps[];
extern const u16 gTextBoxHeights[]; /* text box height in tiles, by box size */
extern const struct LevelExp gLevelExpTable[2][99];
extern const struct ItemEntry gItemTable[];
extern const struct KeyItemEntry gKeyItemTable[];
extern const struct KeyItemEntry gBeanTable[];
extern struct GearRow gBadgeTable[];
extern struct GearRow gPantsTable[];
extern struct AccessoryRow gAccessoryTable[];
extern const struct GearEffectText gGearEffectTexts[];
extern u8 *const gRoomObjLists[];
extern const u8 gText[];
extern const u16 gPictureOffsets[];
extern u16 gBattlePictureIds[];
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
extern u32 **const gFonts[]; /* the fonts of the text printer */
extern const u8 gRoom149Layer1[];
extern const u8 gPictureArchiveData[];
extern u32 gBattlePictures[];
extern const struct TaskDesc gDefaultTaskDesc;
extern const u8 gRoomTriggerTaskClass[];
extern const u8 gRoomSpriteTaskClass[];
extern const u8 gBattleMapClass[];
extern const u8 gPauseMenuViewClass[];
extern const u8 gClassShopDrawTask[];
extern const u8 gCartDrawTaskClass[];
extern const struct BaseObjClass gBaseObjClass;
extern const u8 gClassBarrelGame[];
extern const u8 gClassBarrelDrawTask[];
extern const struct MiniObjClass gClassBarrelMarks[];
extern const struct MiniObjClass gClassBarrelLuigi[];
extern const struct MiniObjClass gClassBarrelMario[];
extern const struct MiniObjClass gClassBarrelClock[];

/* Routines that are copied to RAM and run there */
extern u8 clear_spans_routine[];
extern u8 canvas_tiles_routine[];

#endif /* GUARD_GLOBALS_H */
