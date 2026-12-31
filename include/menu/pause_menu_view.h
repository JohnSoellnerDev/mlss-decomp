#ifndef GUARD_MENU_PAUSE_MENU_VIEW_H
#define GUARD_MENU_PAUSE_MENU_VIEW_H

#include "global.h"

#include "struct/task.h"
struct PauseMenu;
struct Task;

bool unpack_queue_empty(void);

/* Draws the sprites of the pause menu */
class PauseMenuView : public Task
{
public:
    PauseMenuView(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_PAUSE_MENU_VIEW_H */
