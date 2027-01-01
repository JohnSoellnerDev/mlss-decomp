#ifndef GUARD_MENU_SAVE_MENU_H
#define GUARD_MENU_SAVE_MENU_H

#include "global.h"

#include "struct/task.h"
class SaveMenu;
class Task;

/* Draws the sprites of the save menu */
class SaveMenuDrawTask : public Task
{
public:
    SaveMenuDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_SAVE_MENU_H */
