/* The debug menu: start the game, test palettes, choose a save slot. */

#include "global.h"
#include "menu/debug_menu.h"
#include "menu/file_select.h"
#include "menu/menu_open.h"
#include "menu/palette_test.h"
#include "struct/file_select.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/task.h"

/* The debug menu: a cursor over three entries (DebugMenu::run). */
class DebugMenu : public Task
{
public:
    s8 cursor;  /* enum DebugMenuEntry */
    u8 state;   /* enum DebugMenuState */
    Task *view; /* a task without a job of its own */
    PaletteFader *fader;

    DebugMenu(u8 prio, const char *tag);
    ~DebugMenu();
    virtual void run();
};

enum DebugMenuEntry
{
    DEBUG_MENU_START,    /* fade out, then menu_open */
    DEBUG_MENU_PALETTES, /* the palette test screen */
    DEBUG_MENU_SAVE,     /* the save screen */
    DEBUG_MENU_ENTRIES
};

enum DebugMenuState
{
    DEBUG_MENU_CHOOSE,
    DEBUG_MENU_FADE_OUT, /* DEBUG_MENU_START was chosen */
    DEBUG_MENU_LEAVE
};

DebugMenuView::DebugMenuView(u8 prio, const char *tag) : Task(prio, tag) {}

DebugMenu::DebugMenu(u8 prio, const char *tag) : Task(prio, tag)
{
    cursor = 0;
    state = 0;
    Task *view = new (HEAP_IWRAM, "SDRW", false) DebugMenuView(8, "SDRW");
    this->view = view;

    fader = new (HEAP_IWRAM, "FADE", false) PaletteFader(8, "FADE", 1);
    this->view->parent = this;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
}

DebugMenu::~DebugMenu()
{
    delete view;
    delete fader;
}

/* One frame of the debug menu: Up and Down choose an entry, A opens it, SELECT closes the menu. */
void DebugMenu::run()
{
    u16 pressed;
    s32 select;

    switch (state)
    {
    case DEBUG_MENU_CHOOSE:
        pressed = gSys.keys[KEY_SLOT_PAD].pressed;

        /* A: the entry under the cursor is started */
        if (pressed & A_BUTTON)
        {
            switch (cursor)
            {
            /* start: the screen fades out, then the menu closes */
            case DEBUG_MENU_START:
                state = DEBUG_MENU_FADE_OUT;
                fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 16, BG_PALETTES_BUT_TEXT, ALL_PALETTES, NULL,
                                  NULL);
                break;

            /* the palette test screen opens */
            case DEBUG_MENU_PALETTES:
                delete this;
                new (HEAP_IWRAM, "TPAT", false) PaletteTest(8, "TPAT");
                break;

            /* the save file screen opens */
            case DEBUG_MENU_SAVE:
                delete this;
                new (HEAP_IWRAM, "LOAD", false) FileSelect(8, "LOAD", FADE_WHITE);
                break;
            }

            break;
        }

        /* SELECT closes the menu */
        select = SELECT_BUTTON;
        select &= pressed;
        if (select)
        {
            delete this;
            break;
        }

        /* the cursor moves up and wraps around to the last entry */
        if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_UP)
        {
            if (--cursor < 0)
                cursor = DEBUG_MENU_ENTRIES - 1;
        }

        /* down: the cursor moves on and wraps to the first */
        if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_DOWN)
        {
            if (++cursor > DEBUG_MENU_ENTRIES - 1)
                cursor = 0;
        }

        break;

    /* the fade out: the menu leaves when the fade is done */
    case DEBUG_MENU_FADE_OUT:
        if (fader->fade_state() == PALETTE_FADE_NONE)
            state = DEBUG_MENU_LEAVE;

        break;

    /* the menu is closed */
    case DEBUG_MENU_LEAVE:
        delete this;
        menu_open(-1, 0);
        break;
    }
}

void DebugMenuView::run() {}
