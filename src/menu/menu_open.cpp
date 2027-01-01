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
        new (0, "MENU", 0) PauseMenu(8, "MENU", mode, -2, 0);
    }
    else
    {
        new (0, "SAVE", 0) SaveMenu(8, "SAVE", -2);
    }
}
