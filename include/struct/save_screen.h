#ifndef GUARD_STRUCT_SAVE_SCREEN_H
#define GUARD_STRUCT_SAVE_SCREEN_H

#include "global.h"
#include "struct/save_slot_info.h"
#include "struct/text_printer.h"

struct Sprite;

/* The save screen (system/save_game.c): the three save slots with their parties, the cursor and the
 * box that shows the selected slot. */
struct SaveScreen
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct SaveScreen *unk14;
    const void *cls18;
    struct Sprite *cursor1C; /* the cursor */
    struct Sprite *slotSprites20[6]; /* the party members shown, two per save slot */
    struct Sprite *unk38[4]; /* records 3-6 of sprite 0x6005, made one per frame by obj_build_sprite_list */
    u8 *save48;         /* the EEPROM image (gSaveImageBuf) */
    u32 palMask4C;
    u8 *settings50;     /* gKeySettings: KEY_REPEAT_DELAY, KEY_REPEAT_RATE */
    void *heapBlock54;
    u8 *tiles58;
    u8 *unk5C;
    u32 entry60;
    struct TextPrinter boxPrinter;  /* 0x64: writes the box text into tiles58 (obj_redraw_box) */
    u8 filler78[0xB4 - 0x78];
    struct TextPrinter areaPrinter; /* 0xB4: writes the selected slot's area name into unk5C */
    u8 *dataC8;
    u8 *bufCC;
    s32 sizeD0;
    s32 sizeD4;
    u16 vramD8;
    u16 vramDA;
    u16 vramDC;
    u16 vramDE;
    u8 fillerE0[0xE4 - 0xE0];
    u16 flagsE4;
    u16 dispcntE6;
    u16 blockE8;
    u16 unkEA;
    u16 timerEC;
    u8 unkEE;
    u8 unkEF;
    u8 modeF0;
    u8 slotsUsedF1;
    u8 busyF2;
    u8 unkF3;
    u8 songMaskF4;
    u8 songsF5[2];
    u8 unkF7;           /* the key repeat delay from before open_screen */
    u8 unkF8;           /* the key repeat rate from before open_screen */
    u8 unkF9;
    s8 slotFA;
    s8 unkFB;
    u8 fillerFC[0x100 - 0xFC];
    struct SaveSlotInfo rows100[3];
    u8 order154[3];
    u8 unk157;
    struct SaveScreen *childTask158;
    struct SaveScreen *childObj15C;
    void *auxObj160;
};

#endif // GUARD_STRUCT_SAVE_SCREEN_H
