#ifndef GUARD_MENU_FORMAT_SCREEN_H
#define GUARD_MENU_FORMAT_SCREEN_H

#include "global.h"
#include "menu/options_menu.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/text_printer.h"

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

#endif /* GUARD_MENU_FORMAT_SCREEN_H */
