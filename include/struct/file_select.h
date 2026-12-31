#ifndef GUARD_STRUCT_FILE_SELECT_H
#define GUARD_STRUCT_FILE_SELECT_H

#include "global.h"
#include "struct/party.h"
#include "struct/task.h"
#include "struct/text_printer.h"

struct FileSelectDrawTask;
struct KeyRecord;
struct MenuScript;
struct PaletteFader;
struct SaveFile;
struct Sprite;
struct TileHeap;

#define NO_AREA 0xFFFF /* SaveSlotInfo.area of an empty slot */

/* What a save slot shows: its party and which members (2 = both). save_slot_get_info fills it from the
 * save image; an empty slot is zeroed with area NO_AREA when its image is blank. */
struct SaveSlotInfo
{
    struct PartySpriteRec sprites[2];
    u16 coins;
    u16 area; /* where the slot was saved (room_area_name), or NO_AREA */
    u8 level[2];
    u8 hours; /* play time, at most 99:59 */
    u8 minutes;
    u8 bros; /* the bro in front, 2: both together */
    u8 filler19[3];
};

/* FileSelect.action: what happens once the slot menu has closed */
enum FileSelectAction
{
    SAVE_ACTION_NONE,  /* load the slot, or start a new game in it */
    SAVE_ACTION_LEAVE, /* back to the title screen */
    SAVE_ACTION_COPY,
    SAVE_ACTION_ERASE
};

/* FileSelect.row: the cursor is on the slots, or on a row of the selected slot's menu */
enum FileSelectRow
{
    SAVE_ROW_SLOTS,
    SAVE_ROW_PLAY,
    SAVE_ROW_COPY,
    SAVE_ROW_ERASE,
    SAVE_ROW_BACK
};

/* FileSelect.choice: 0, the free slot to copy to (counted from 1), or the answer to a question */
#define SAVE_ASK_ERASE       0x10
#define SAVE_ASK_ERASE_AGAIN 0x20
#define SAVE_ANSWER          0x0F /* 1: yes */

/* FileSelect.redraw */
#define SAVE_REDRAW_TEXT 1
#define SAVE_FREE_TEXT   2
#define SAVE_ALLOC_TEXT  3

/* FileSelect.timer while the save file is written */
#define TIMER_WRITES 0xFFFF

/* The screen with the three save slots shown before a game (menu/file_select.cpp): the parties, the cursor
 * and the box with the menu of the selected slot. */
class FileSelect : public Task
{
public:
    struct Sprite *cursor;
    struct Sprite *heroSprites[6]; /* the bros of each slot; those of the other slots wait below the screen */

    /* records 3-6 of sprite 0x6005, made one per frame by FileSelect::make_sprites */
    struct Sprite *cover[4];
    struct SaveFile *save;
    u16 palMask;
    struct KeyRecord *keys;
    u16 *textMap;  /* the text layer's tilemap */
    u8 *boxTiles;  /* tiles of the box's text, in VRAM */
    u8 *areaTiles; /* tiles of the slot's area name, in VRAM */
    struct TileHeap *tileHeap;

    struct TextPrinter boxPrinter; /* writes into boxTiles (FileSelect::draw_text) */
    u8 filler78[0xB4 - 0x78];
    struct TextPrinter areaPrinter; /* writes into areaTiles */
    const void *packed;             /* the graphics being unpacked */
    u8 *unpacked;
    s32 objTilesSize;
    s32 bgSize;         /* of the data unpacked last */
    u16 vramEnd;        /* where the next background data goes */
    u16 frameMap;       /* VRAM offsets of the tilemaps: the frame, */
    u16 slotMap;        /* the slot's box, */
    u16 slotMapArea113; /* and the one for slots of area113Slots */
    u8 fillerE0[0xE4 - 0xE0];

    u16 fadeColor; /* what the screen fades in from */
    u16 dispcnt;
    u16 nextBlock;       /* EEPROM block to write next, or SAVE_BLOCK_FAILED */
    u16 noFreeSlotTimer; /* runs while the text shows that there is no slot to copy to */
    u16 timer;           /* TIMER_WRITES as long as the save file is written */

    u8 redraw; /* SAVE_REDRAW_TEXT, SAVE_FREE_TEXT or SAVE_ALLOC_TEXT: what FileSelect::draw_text has to do */
    u8 fading;
    u8 action;       /* enum FileSelectAction */
    u8 slotsUsed;    /* bit per slot */
    u8 step;         /* of the setup states; in the menu: another slot was selected */
    u8 area113Slots; /* bit per slot: saved in area 0x113 */
    u8 songMask;
    u8 songs[2];
    u8 savedKeyDelay; /* the key settings from before the screen was opened */
    u8 savedKeyInterval;
    s8 row; /* enum FileSelectRow */
    s8 slot;
    s8 choice; /* SAVE_ASK_* */
    u8 fillerFC[0x100 - 0xFC];

    struct SaveSlotInfo infos[3];
    u8 freeSlots[3];
    u8 freeCount;
    struct FileSelectDrawTask *drawTask;
    struct PaletteFader *fader;
    struct MenuScript *script; /* owns the text layer */

    FileSelect(u8 prio, const char *tag, u16 flags);
    ~FileSelect();
    virtual void run();
    u8 input();
    void make_sprites();
    u16 *draw_tabs(u16 *oam);
    void draw_texts();
    void load_infos();
    u16 *draw_levels(u16 *oam);
    void fade_in();
    void fade_out(u16 colour);
    bool is_fading();
};

#endif /* GUARD_STRUCT_FILE_SELECT_H */
