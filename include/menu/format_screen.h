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
class FormatScreen : public Task
{
public:
    u8 answerNo : 1;
    u8 timer; /* frames left of the last message */
    u8 filler1E[0x20 - 0x1E];

    u8 *textBuf;
    u8 *pageTiles; /* textBuf, aligned: the text of the five pages, FORMAT_PAGE_TILES each */
    u16 *pageMaps; /* their tilemaps, FORMAT_PAGE_MAP entries each */
    void *printerCode;
    struct TextPrinter *printer;
    struct Task *oamTask;
    u16 *windowMap;

    u16 nextBlock; /* save block to erase next */
    u8 filler3E[0x40 - 0x3E];
    struct PopupWindow window;
    struct Sprite *cursor;

    FormatScreen(u8 prio, const char *tag);
    ~FormatScreen();
    virtual void run();
    void open_popup(s32 width, s32 height);
};

#define FORMAT_PAGE_TILES 0x3C00
#define FORMAT_PAGE_MAP   0x400

/* Task.state of the save error screen */
enum SaveErrorState
{
    SAVE_ERROR_SHOW,
    SAVE_ERROR_CLOSE
};

/* The notice that saving in Mario Bros. failed. */
class SaveErrorScreen : public Task
{
public:
    u8 timer; /* frames left until it closes by itself */
    u8 filler1D[0x20 - 0x1D];
    u8 *textBuf;
    u8 *tiles; /* textBuf, aligned */
    u16 *map;

    void *printerCode;
    struct TextPrinter *printer;
    u16 *windowMap;
    struct PopupWindow window;

    SaveErrorScreen(u32 prio, const char *tag);
    ~SaveErrorScreen();
    virtual void run();
    void open_popup();
};

/* Draws the sprites of the format screen */
class FormatScreenSpriteTask : public Task
{
public:
    FormatScreenSpriteTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_FORMAT_SCREEN_H */
