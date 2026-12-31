#ifndef GUARD_STRUCT_SAVE_MENU_H
#define GUARD_STRUCT_SAVE_MENU_H

#include "global.h"
#include "struct/file_select.h"
#include "struct/task.h"

struct SaveMenuDrawTask;

/* SaveMenu.nameStep: the eraser takes the old name of the area away, then the writer writes the new one. */
enum SaveNameStep
{
    NAME_WRITER_COMES = 1,
    NAME_WRITE,
    NAME_WRITER_RESTS,
    NAME_WRITER_LEAVES,
    NAME_ERASER_COMES,
    NAME_ERASE,
    NAME_ERASER_LEAVES,
    NAME_ERASED
};

/* SaveMenu.choice once the player has said yes */
#define SAVE_CHOICE_MADE 0x80

/* The save menu in the game (SaveMenu()) */
class SaveMenu : public Task
{
public:
    struct SaveMenuDrawTask *drawTask;
    struct PaletteFader *fader;
    struct MenuScript *script; /* owns the text layer */
    struct Sprite *cursor;
    struct Sprite *oldHeroes[2]; /* the bros of the save in the slot */
    struct Sprite *newHeroes[2]; /* the bros now; below the screen until the game is saved */
    struct Sprite *writer;       /* uncovers the area's new name from left to right */
    struct Sprite *eraser;       /* covers the old one from right to left */
    struct Sprite *writerDone;   /* takes the writer's place at the end of the name */
    struct Sprite *cover[5];     /* the animation during which the new bros replace the old ones */

    struct SaveFile *saveFile;
    u16 slotMask; /* what obj_palettes_load returned, not read */
    u8 songMask;
    u8 songs[2];
    u8 unused65; /* these two are only set: 0 and 4 */
    u8 unused66;
    u8 redraw;     /* SAVE_MENU_REDRAW_TEXT, ...: what SaveMenu::draw_text has to do */
    u8 redrawPart; /* REDRAW_* */
    u8 fading;     /* set by SaveMenu::fade_in/out, cleared once the fade is done */
    u8 filler6A[0x6C - 0x6A];

    struct TileHeap *tileHeap;
    struct SaveSlotInfo slot; /* the save in the slot */
    struct KeyRecord *keys;
    s32 objTilesSize;
    const u8 *packed; /* the graphics being unpacked */
    u8 *unpacked;
    s32 bgSize; /* of the data unpacked last */

    u16 vramEnd; /* where the next background data goes */
    u16 dispcnt; /* what SaveMenu::fade_in restores */
    u16 timer;
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;

    u8 rowY[3];    /* cursor Y of each row */
    u8 row;        /* enum SaveMenuRow, SAVE_MENU_CONFIRM */
    u8 choice;     /* row of the question: 0 yes, 1 no; SAVE_CHOICE_MADE once the game is being saved */
    u8 marioAlone; /* OLD_SAVE_IN_113, NEW_SAVE_IN_113 */
    u8 slotFlags;  /* SLOT_* */
    u8 showNew;    /* the new save is shown instead of the old one */
    u8 nameReady;  /* the new name is drawn: the save may be written */
    u8 saving;     /* 2: yes */

    u8 oldNameWidth;
    u8 newNameWidth;
    u8 newNameStart; /* width of the new name's first part */
    u8 nameWritten;  /* the writer is at the end of the name */
    u8 nameStep;     /* enum SaveNameStep, 0: nothing to do */
    u8 fillerB9;

    u16 nextBlock; /* EEPROM block to write next, or SAVE_BLOCK_FAILED */
    u16 textPos;   /* characters of the text while saving printed so far, 0: a new text */
    vu16 win0H;    /* set at the next redraw, unless 0 */

    /* VRAM offsets of the tilemaps: the frame, the empty slot, a slot with a save in area 0x113 */
    u16 maps[3];
    u8 fillerC6[0xC8 - 0xC6];
    u16 *map;                       /* of the text, copied to VRAM */
    struct TextPrinter printers[3]; /* the lines of the box with the question */
    struct TextPrinter areaPrinter; /* the name of the slot's area */
    u8 filler11C[0x120 - 0x11C];
    u8 *boxTiles;
    u8 *areaTiles;

    SaveMenu(u32 prio, const char *tag, s32 b);
    ~SaveMenu();
    virtual void run();
    u8 input();
    void make_sprites();
    u16 *draw_info(u16 *oam);
    void draw_texts();
    void step_name();
    u16 *draw_levels(u16 *oam);
    void fade_in();
    void fade_out(u16 colour);
    bool is_fading();
};

#endif /* GUARD_STRUCT_SAVE_MENU_H */
