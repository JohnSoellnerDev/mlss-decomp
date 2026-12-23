#ifndef GUARD_TEXT_WINDOW_H
#define GUARD_TEXT_WINDOW_H

#include "global.h"
#include "struct/task.h"

struct FieldMap;
struct PaletteFader;
struct Sprite;
struct TextPrinter;

/* An area with a map of its own, for each room (ended by 0xFFFF) */
struct AreaMapEntry
{
    u16 room;
    u16 layout;
    u16 markerX;
    u16 markerY;
};

/* Task.state of the area map */
enum AreaMapState
{
    AREA_MAP_LOAD,
    AREA_MAP_PLACE, /* puts the marker in the middle */
    AREA_MAP_PALETTES,
    AREA_MAP_FADE_IN,
    AREA_MAP_SCROLL,
    AREA_MAP_FADE_OUT
};

/* The map screen: a map larger than the screen, scrolled with the d-pad, with a marker
   on it and an arrow at each edge there is more map beyond. */
struct AreaMapScreen
{
    struct Task task;
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth;       /* pixels */
    u16 mapHeight;
    u16 mapLayout;      /* given to field_map_init */
    u16 markerX;        /* on the map */
    u16 markerY;
    u16 room;             /* looked up in gAreaMapTable */
    struct Sprite *arrows[4]; /* at the edges: up, right, down, left */
    struct Sprite *marker;
    struct Task *spriteTask;
    struct FieldMap *map;
    struct PaletteFader *fader;          /* fades the screen in and out */
};

/* A message window opening or closing, shown through window 0 (popup_step). */
struct PopupWindow
{
    u8 closing : 1;
    s8 step; /* 0: idle, else the step (1-8) of the animation */
    u8 x;    /* the window's rectangle in pixels */
    u8 y;
    u8 width;
    u8 height;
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

/* The options menu: language, Easy Sleep, Rumble Feature, Auto Sleep. */
struct OptionsMenu
{
    struct Task task;
    s8 timer;            /* frames left of the fade or the error message */
    s8 inputDelay;       /* frames left without input after the rumble was turned on */
    u8 filler1E[0x20 - 0x1E];
    struct Task *oamTask; /* writes the sprites (options_menu_draw_sprites) */
    u8 *textBuf;
    u8 *itemTiles;       /* textBuf, aligned: the text of the menu's items */
    u8 *pageTiles;       /* the text of the three info pages, OPTION_PAGE_TILES each */
    u16 *pageMaps;       /* their tilemaps, OPTION_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;
    u8 languageOnly : 1; /* only asks for the language, when the game starts for the first time */
    u8 lang : 3;
    u8 options : 3;      /* enum OptionBits */
    s8 item;             /* item the cursor is on */
    s8 langItem;         /* the same in the language window */
    u16 *windowMap;
    u8 promptX;          /* the A button at the bottom of the info pages */
    u8 promptY;
    u8 filler46[0x48 - 0x46];
    struct PopupWindow window;
    struct Sprite *cursor;
};

#define OPTION_ITEM_TILES 0x2000
#define OPTION_PAGE_TILES 0x4B00
#define OPTION_PAGE_MAP 0x280

/* Task.state of the format screen */
enum FormatState
{
    FORMAT_ASK,       /* "Format save files?" */
    FORMAT_ASK_AGAIN, /* "Erase the save data?" */
    FORMAT_RUN,
    FORMAT_DONE,
    FORMAT_FAILED,
    FORMAT_CLOSE
};

/* The screen that erases all save data, opened with L+R+Select+A+B at the start. */
struct FormatScreen
{
    struct Task task;
    u8 answerNo : 1;
    u8 timer;            /* frames left of the last message */
    u8 filler1E[0x20 - 0x1E];
    u8 *textBuf;
    u8 *pageTiles;       /* textBuf, aligned: the text of the five pages, FORMAT_PAGE_TILES each */
    u16 *pageMaps;       /* their tilemaps, FORMAT_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;
    struct Task *oamTask;
    u16 *windowMap;
    u16 nextBlock;       /* save block to erase next */
    u8 filler3E[0x40 - 0x3E];
    struct PopupWindow window;
    struct Sprite *cursor;
};

#define FORMAT_PAGE_TILES 0x3C00
#define FORMAT_PAGE_MAP 0x400

/* Task.state of the save error screen */
enum SaveErrorState
{
    SAVE_ERROR_SHOW,
    SAVE_ERROR_CLOSE
};

/* The notice that saving in Mario Bros. failed. */
struct SaveErrorScreen
{
    struct Task task;    /* enum SaveErrorState */
    u8 timer;            /* frames left until it closes by itself */
    u8 filler1D[0x20 - 0x1D];
    u8 *textBuf;
    u8 *tiles;           /* textBuf, aligned */
    u16 *map;
    void *printerCode;
    struct TextPrinter *printer;
    u16 *windowMap;
    struct PopupWindow window;
};

struct AreaMapScreen *area_map_create(struct AreaMapScreen *window, u8 kind, const u8 *tag, u16 id);
void area_map_update(struct AreaMapScreen *window);
void area_map_place_sprites(struct AreaMapScreen *window);
void area_map_draw_sprites(void);
void area_map_clamp_scroll(struct AreaMapScreen *window);
void area_map_destroy(struct AreaMapScreen *window, u32 kind);
void area_map_sprite_task_destroy(struct Task *block, u32 kind);
struct Task *area_map_sprite_task_create(struct Task *task, u8 prio, const u8 *tag);
void popup_open(struct PopupWindow *window, u16 *map, u8 x, u8 y, s32 w, s32 h, s32 vram);
void popup_step(struct PopupWindow *win);
struct OptionsMenu *options_menu_create(struct OptionsMenu *menu, u8 prio, const u8 *tag, u32 mode);
void options_menu_update(struct OptionsMenu *menu);
u32 options_menu_save(struct OptionsMenu *menu);
void options_menu_draw_items(struct OptionsMenu *menu, u32 queue);
void options_menu_draw_pages(struct OptionsMenu *menu, s32 stage);
void options_menu_draw_save_error(struct OptionsMenu *menu);
void options_menu_open_save_error(struct OptionsMenu *menu);
void options_menu_draw_sprites(struct Task *task);
struct FormatScreen *format_screen_create(struct FormatScreen *screen, u8 prio, const u8 *tag);
void format_screen_destroy(struct FormatScreen *screen, u32 taskKind);
void format_screen_update(struct FormatScreen *screen);
struct SaveErrorScreen *save_error_screen_create(struct SaveErrorScreen *screen, u32 kind, const u8 *tag);
void save_error_screen_update(struct SaveErrorScreen *screen);
void save_error_screen_open_popup(struct SaveErrorScreen *screen);
void save_error_screen_destroy(struct SaveErrorScreen *screen, u32 kind);
void format_screen_draw_sprites(void);
void format_screen_open_popup(struct FormatScreen *screen, s32 width, s32 height);
void options_menu_open_page(struct OptionsMenu *menu, s32 w, s32 h);
void options_menu_destroy(struct OptionsMenu *menu, u32 taskKind);
struct Task *format_screen_sprite_task_create(struct Task *obj, u8 prio, const u8 *tag);
struct Task *options_menu_sprite_task_create(struct Task *obj, u8 prio, const u8 *tag);

#endif /* GUARD_TEXT_WINDOW_H */
