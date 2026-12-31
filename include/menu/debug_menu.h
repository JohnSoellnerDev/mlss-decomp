#ifndef GUARD_MENU_DEBUG_MENU_H
#define GUARD_MENU_DEBUG_MENU_H

#include "global.h"

#include "struct/task.h"
struct DebugMenu;
struct Task;

/* Draws nothing */
class DebugMenuView : public Task
{
public:
    DebugMenuView(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_DEBUG_MENU_H */
