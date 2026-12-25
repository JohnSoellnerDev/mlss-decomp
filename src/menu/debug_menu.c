/* The debug menu: start the game, test palettes, choose a save slot. */

#include "global.h"
#include "gfx/palette_fader.h"
#include "menu/debug_menu.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
#include "menu/palette_test.h"
#include "struct/file_select.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/task.h"

extern const u8 gDebugMenuClass[];
extern const u8 gDebugMenuViewClass[];
extern const u8 gHeapTagDebugMenuView[];
extern const u8 gHeapTagDebugMenuFader[];
extern const u8 gHeapTagPaletteTest[];
extern const u8 gHeapTagDebugFileSelect[];

/* The debug menu: a cursor over three entries (debug_menu_step). */
struct DebugMenu
{
    struct Task task;
    u8 cursor;         /* enum DebugMenuEntry */
    u8 state;          /* enum DebugMenuState */
    struct Task *view; /* a task without a job of its own */
    struct PaletteFader *fader;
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

static inline void debug_menu_close(struct DebugMenu *menu)
{
    if (menu != 0)
    {
        menu->task.vtable = gDebugMenuClass;
        if (menu->view != 0)
            task_remove(menu->view, 3);
        if (menu->fader != 0)
            palette_fader_destroy(menu->fader, 3);
        task_remove(&menu->task, 3);
    }
}

/* One frame of the debug menu: Up and Down choose an entry, A opens it, SELECT closes the menu. */
void debug_menu_step(struct DebugMenu *menu)
{
    u16 pressed;
    s8 choice;
    s32 moved;
    void *screen;
    s32 select;

    switch (menu->state)
    {
    case DEBUG_MENU_CHOOSE:
        pressed = gSys.keys[0].pressed;
        if (pressed & A_BUTTON)
        {
            choice = menu->cursor;
            switch (choice)
            {
            case DEBUG_MENU_START:
                menu->state = DEBUG_MENU_FADE_OUT;
                palette_fade_start(menu->fader, PALETTE_FADE_OUT, RGB_BLACK, 16, BG_PALETTES_BUT_TEXT,
                                   ALL_PALETTES, NULL, NULL);
                break;

            case DEBUG_MENU_PALETTES:
                debug_menu_close(menu);
                screen = heap_new(sizeof(struct PaletteTest), 0, gHeapTagPaletteTest, 0);
                palette_test_init(screen, 8, gHeapTagPaletteTest);
                break;

            case DEBUG_MENU_SAVE:
                debug_menu_close(menu);
                screen = heap_new(sizeof(struct FileSelect), 0, gHeapTagDebugFileSelect, 0);
                file_select_create(screen, 8, gHeapTagDebugFileSelect, FADE_WHITE);
                break;
            }
            break;
        }

        select = SELECT_BUTTON;
        select &= pressed;
        if (select)
        {
            debug_menu_close(menu);
            break;
        }

        if (gSys.keys[0].fired & DPAD_UP)
        {
            moved = menu->cursor - 1;
            menu->cursor = moved;
            if ((s8)moved < 0)
                menu->cursor = DEBUG_MENU_ENTRIES - 1;
        }

        if (gSys.keys[0].fired & DPAD_DOWN)
        {
            moved = menu->cursor + 1;
            menu->cursor = moved;
            if ((s8)moved > DEBUG_MENU_ENTRIES - 1)
                menu->cursor = 0;
        }
        break;

    case DEBUG_MENU_FADE_OUT:
        if (palette_fade_state(menu->fader) == PALETTE_FADE_NONE)
            menu->state = DEBUG_MENU_LEAVE;
        break;

    case DEBUG_MENU_LEAVE:
        debug_menu_close(menu);
        menu_open(-1, 0);
        break;
    }
}

void debug_menu_view_draw(void)
{
}

void debug_menu_destroy(struct DebugMenu *menu, u32 flags)
{
    menu->task.vtable = gDebugMenuClass;
    if (menu->view != NULL)
        task_remove(menu->view, 3);
    if (menu->fader != NULL)
        palette_fader_destroy(menu->fader, 3);
    task_remove(&menu->task, flags);
}

struct DebugMenu *debug_menu_init(struct DebugMenu *menu, u8 prio, const u8 *tag)
{
    struct Task *view;

    task_insert(&menu->task, prio, tag);
    menu->task.vtable = gDebugMenuClass;
    menu->cursor = 0;
    menu->state = 0;

    view = heap_new(sizeof(struct Task), 0, gHeapTagDebugMenuView, 0);
    task_insert(view, 8, gHeapTagDebugMenuView);
    view->vtable = gDebugMenuViewClass;
    menu->view = view;

    menu->fader = NEW(palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagDebugMenuFader, 0),
                                         8, gHeapTagDebugMenuFader, 1));
    menu->view->parent = &menu->task;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;

    return menu;
}

struct Task *debug_menu_view_init(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gDebugMenuViewClass;
    return obj;
}
