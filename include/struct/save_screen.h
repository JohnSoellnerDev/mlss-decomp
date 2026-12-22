#ifndef GUARD_STRUCT_SAVE_SCREEN_H
#define GUARD_STRUCT_SAVE_SCREEN_H

#include "global.h"
#include "struct/save_slot_info.h"
#include "struct/text_printer.h"
#include "struct/task.h"

struct KeyRecord;
struct MenuScript;
struct PaletteFader;
struct SaveFile;
struct Sprite;
struct TileHeap;

/* SaveScreen.action: what happens once the slot menu has closed */
enum SaveScreenAction
{
    SAVE_ACTION_NONE, /* load the slot, or start a new game in it */
    SAVE_ACTION_LEAVE, /* back to the title screen */
    SAVE_ACTION_COPY,
    SAVE_ACTION_ERASE
};

/* SaveScreen.row: the cursor is on the slots, or on a row of the selected slot's menu */
enum SaveScreenRow
{
    SAVE_ROW_SLOTS,
    SAVE_ROW_PLAY,
    SAVE_ROW_COPY,
    SAVE_ROW_ERASE,
    SAVE_ROW_BACK
};

/* SaveScreen.choice: 0, the free slot to copy to (counted from 1), or the answer to a question */
#define SAVE_ASK_ERASE 0x10
#define SAVE_ASK_ERASE_AGAIN 0x20
#define SAVE_ANSWER 0x0F /* 1: yes */

/* SaveScreen.redraw */
#define SAVE_REDRAW_TEXT 1
#define SAVE_FREE_TEXT 2
#define SAVE_ALLOC_TEXT 3

/* The screen with the three save slots shown before a game (system/save_game.c): the parties, the cursor
 * and the box with the menu of the selected slot. */
struct SaveScreen
{
    struct Task task;
    struct Sprite *cursor;
    struct Sprite *heroSprites[6]; /* the bros of each slot; those of the other slots wait below the screen */
    struct Sprite *unk38[4]; /* records 3-6 of sprite 0x6005, made one per frame by obj_build_sprite_list */
    struct SaveFile *save;
    u32 palMask;
    struct KeyRecord *keys;
    void *textMap; /* the text layer's tilemap */
    u8 *boxTiles; /* tiles of the box's text, in VRAM */
    u8 *areaTiles; /* tiles of the slot's area name, in VRAM */
    struct TileHeap *tileHeap;
    struct TextPrinter boxPrinter; /* writes into boxTiles (obj_redraw_box) */
    u8 filler78[0xB4 - 0x78];
    struct TextPrinter areaPrinter; /* writes into areaTiles */
    const void *packed; /* the graphics being unpacked */
    u8 *unpacked;
    s32 objTilesSize;
    s32 bgSize; /* of the data unpacked last */
    u16 vramEnd; /* where the next background data goes */
    u16 frameMap; /* VRAM offsets of the tilemaps: the frame, */
    u16 slotMap; /* the slot's box, */
    u16 slotMapArea113; /* and the one for slots of area113Slots */
    u8 fillerE0[0xE4 - 0xE0];
    u16 fadeColor; /* what the screen fades in from */
    u16 dispcnt;
    u16 nextBlock; /* EEPROM block to write next, 0xFFFF: a write failed */
    u16 noFreeSlotTimer; /* runs while the text shows that there is no slot to copy to */
    u16 timer;
    u8 redraw; /* SAVE_REDRAW_TEXT, SAVE_FREE_TEXT or SAVE_ALLOC_TEXT: what obj_redraw_box has to do */
    u8 fading;
    u8 action; /* enum SaveScreenAction */
    u8 slotsUsed; /* bit per slot */
    u8 step; /* of the setup states; in the menu: another slot was selected */
    u8 area113Slots; /* bit per slot: saved in area 0x113 */
    u8 songMask;
    u8 songs[2];
    u8 savedKeyDelay; /* the key settings from before the screen was opened */
    u8 savedKeyInterval;
    s8 row; /* enum SaveScreenRow */
    s8 slot;
    s8 choice; /* SAVE_ASK_* */
    u8 fillerFC[0x100 - 0xFC];
    struct SaveSlotInfo infos[3];
    u8 freeSlots[3];
    u8 freeCount;
    struct Task *drawTask;
    struct PaletteFader *fader;
    struct MenuScript *script; /* owns the text layer */
};

#endif // GUARD_STRUCT_SAVE_SCREEN_H
