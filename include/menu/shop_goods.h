#ifndef GUARD_MENU_SHOP_GOODS_H
#define GUARD_MENU_SHOP_GOODS_H

#include "global.h"

#include "struct/task.h"
struct ShopMenu;
struct Task;

/* Draws the sprites of the shop */
class ShopDrawTask : public Task
{
public:
    ShopDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_SHOP_GOODS_H */
