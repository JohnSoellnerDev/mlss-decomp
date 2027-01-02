/* Opens a shop: makes the task that runs its menu (menu/shop.cpp). */

#include "global.h"
#include "menu/shop_open.h"
#include "struct/shop_menu.h"
#include "system/heap.h"

void shop_open(u32 buying, u32 shop)
{
    new (HEAP_IWRAM, "SHOP", false) ShopMenu(8, "SHOP", buying, shop, -2);
}
