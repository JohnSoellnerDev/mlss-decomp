/* Opens the menus that the field uses. */

#include "global.h"
#include "menu/menu_open.h"
#include "struct/pause_menu.h"
#include "struct/save_menu.h"
#include "system/heap.h"

/* Opens the pause menu (0) or the save menu (1). mode: PauseMenu.mode. */
void menu_open(u32 mode, u32 toSave)
{
    if (toSave == 0)
    {
        new (HEAP_IWRAM, "MENU", false) PauseMenu(8, "MENU", mode, -2, 0);
    }
    else
    {
        new (HEAP_IWRAM, "SAVE", false) SaveMenu(8, "SAVE", -2);
    }
}
