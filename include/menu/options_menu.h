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

extern u8 gOptionsBgTiles[];
extern u8 gOptionsBgPalette[];
extern u8 gOptionsBgPaletteGbPlayer[];

#define POPUP_STEPS 8 /* an opening or closing popup window has this many sizes */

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
class OptionsMenu : public Task
{
public:
    s8 timer;      /* frames left of the fade or the error message */
    s8 inputDelay; /* frames left without input after the rumble was turned on */
    u8 filler1E[0x20 - 0x1E];

    Task *oamTask; /* writes the sprites (OptionsMenuSpriteTask::run) */
    u8 *textBuf;
    u8 *itemTiles; /* textBuf, aligned: the text of the menu's items */
    u8 *pageTiles; /* the text of the three info pages, OPTION_PAGE_TILES each */
    u16 *pageMaps; /* their tilemaps, OPTION_PAGE_MAP entries each */
    void *printerCode;
    TextPrinter *printer;

    u8 languageOnly : 1; /* only asks for the language, when the game starts for the first time */
    u8 lang         : 3;
    u8 options      : 3; /* enum OptionBits */

    s8 item;     /* item the cursor is on */
    s8 langItem; /* the same in the language window */
    u16 *windowMap;

    u8 promptX; /* the A button at the bottom of the info pages */
    u8 promptY;
    u8 filler46[0x48 - 0x46];
    PopupWindow window;
    Sprite *cursor;

    OptionsMenu(u8 prio, const char *tag, u32 mode);
    ~OptionsMenu();
    virtual void run();
    bool save();
    void draw_items(u32 queue);
    void draw_pages(s32 stage);
    void draw_save_error();
    void open_save_error();
    void open_page(s32 w, s32 h);
};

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

/* Draws the sprites of the options menu */
class OptionsMenuSpriteTask : public Task
{
public:
    OptionsMenuSpriteTask(u8 prio, const char *tag);
    virtual void run();
};

/* What the screens say */
extern u8 *const gTextOptionsSaveError[]; /* "Settings Save Error" */
extern u8 *const gTextSaveError[];        /* "Failed to save MARIO BROS. data" */

#endif /* GUARD_MENU_OPTIONS_MENU_H */
