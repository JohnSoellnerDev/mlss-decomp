#ifndef GUARD_MENU_OPTIONS_MENU_H
#define GUARD_MENU_OPTIONS_MENU_H

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "struct/io_shadow.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "system/gbplayer.h"
#include "system/heap.h"
#include "system/task.h"

/* Shared by the options menu, the format screen and the save error screen */
extern const u8 gHeapTagTitleScreen[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagPopupMap[];
extern const u8 gHeapTagOptionsGfx[];
extern const u8 gHeapTagPrinterCode[];
extern const u8 gHeapTagPrinter[];
extern const u8 gHeapTagTextTiles[];
extern const u8 gHeapTagTextMap[];

extern const u8 gOptionsBgTiles[];
extern const u8 gOptionsBgPalette[];
extern const u8 gOptionsBgPaletteGbPlayer[];
extern const u8 gOptionsMenuClass[];
extern const u8 gOptionsMenuSpriteTaskClass[];

/* Fills a tile map with the tiles of a text (16 rows, from tile 1 on), in the middle of the screen. */
#define CENTRE_TEXT_MAP(map, width)             \
    {                                           \
        u16 tile = 0xE001;                      \
        s32 row;                                \
        s32 col;                                \
                                                \
        for (row = 0; row < 16; row++)          \
        {                                       \
            map += (30 - (width)) / 2;          \
            for (col = 0; col < (width); col++) \
                *map++ = tile++;                \
                                                \
            map += (30 - (width)) / 2 + 2;      \
        }                                       \
    }

#define POPUP_STEPS 8 /* an opening or closing popup window has this many sizes */

/* Starts the closing of a popup window. */
#define POPUP_CLOSE(window)              \
    {                                    \
        gBgRequestPtr->win0On = 1;       \
        (window).closing = 1;            \
        (window).step = POPUP_STEPS - 1; \
    }

/* A message window opening or closing, shown through window 0 (popup_step). */
struct PopupWindow
{
    u8 closing : 1;
    s8 step; /* 0: idle, else the step (up to POPUP_STEPS) of the animation */
    u8 x;    /* the window's rectangle in pixels */
    u8 y;
    u8 width;
    u8 height;
};

/* The options menu: language, Easy Sleep, Rumble Feature, Auto Sleep. */
struct OptionsMenu
{
    struct Task task;
    s8 timer;      /* frames left of the fade or the error message */
    s8 inputDelay; /* frames left without input after the rumble was turned on */
    u8 filler1E[0x20 - 0x1E];

    struct Task *oamTask; /* writes the sprites (options_menu_draw_sprites) */
    u8 *textBuf;
    u8 *itemTiles; /* textBuf, aligned: the text of the menu's items */
    u8 *pageTiles; /* the text of the three info pages, OPTION_PAGE_TILES each */
    u16 *pageMaps; /* their tilemaps, OPTION_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;

    u8 languageOnly : 1; /* only asks for the language, when the game starts for the first time */
    u8 lang         : 3;
    u8 options      : 3; /* enum OptionBits */

    s8 item;     /* item the cursor is on */
    s8 langItem; /* the same in the language window */
    u16 *windowMap;

    u8 promptX; /* the A button at the bottom of the info pages */
    u8 promptY;
    u8 filler46[0x48 - 0x46];
    struct PopupWindow window;
    struct Sprite *cursor;
};

static inline void options_menu_free(struct OptionsMenu *menu, u32 flags)
{
    menu->task.vtable = gOptionsMenuClass;
    sprites_free();
    if (menu->oamTask != NULL)
        task_remove(menu->oamTask, 3);
    if (menu->windowMap != NULL)
        heap_delete_array(menu->windowMap);
    if (menu->textBuf != NULL)
        heap_delete_array(menu->textBuf);
    if (menu->pageMaps != NULL)
        heap_delete_array(menu->pageMaps);
    if (menu->printerCode != NULL)
        heap_delete_array(menu->printerCode);

    heap_delete(menu->printer);
    if (!menu->languageOnly)
        gbplayer_link_close();

    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_OBJ;
    task_remove(&menu->task, flags);
}

/* OptionsMenu.options, in the order of the menu's items after the language */
enum OptionBits
{
    OPTION_EASY_SLEEP = 1,
    OPTION_RUMBLE = 2, /* only on a Game Boy Player */
    OPTION_AUTO_SLEEP = 4
};

/* OptionsMenu.item */
enum OptionsItem
{
    OPTION_ITEM_LANGUAGE,
    OPTION_ITEM_EASY_SLEEP,
    OPTION_ITEM_RUMBLE,
    OPTION_ITEM_AUTO_SLEEP,
    OPTION_ITEMS
};

/* Task.state of the options menu */
enum OptionsState
{
    OPTIONS_FADE_IN,
    OPTIONS_SELECT,
    OPTIONS_LANGUAGE,
    OPTIONS_EASY_SLEEP_INFO, /* the page shown when an option is turned on */
    OPTIONS_RUMBLE_INFO,
    OPTIONS_AUTO_SLEEP_INFO,
    OPTIONS_SAVE_ERROR,
    OPTIONS_SAVE_ERROR_WAIT,
    OPTIONS_CLOSE
};

#define OPTION_ITEM_TILES 0x2000
#define OPTION_PAGE_TILES 0x4B00
#define OPTION_PAGE_MAP   0x280

void popup_open(struct PopupWindow *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram);
void popup_step(struct PopupWindow *win);
struct OptionsMenu *options_menu_create(struct OptionsMenu *menu, u8 prio, const u8 *tag, u32 mode);
void options_menu_update(struct OptionsMenu *menu);
bool options_menu_save(struct OptionsMenu *menu);
void options_menu_draw_items(struct OptionsMenu *menu, u32 queue);
void options_menu_draw_pages(struct OptionsMenu *menu, s32 stage);
void options_menu_draw_save_error(struct OptionsMenu *menu);
void options_menu_open_save_error(struct OptionsMenu *menu);
void options_menu_draw_sprites(struct Task *task);

#endif /* GUARD_MENU_OPTIONS_MENU_H */
