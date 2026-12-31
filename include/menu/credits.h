#ifndef GUARD_MENU_CREDITS_H
#define GUARD_MENU_CREDITS_H

#include "global.h"

#include "struct/task.h"
struct Credits;
struct Task;

/* Draws the sprites of the credits */
class CreditsDrawTask : public Task
{
public:
    CreditsDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_CREDITS_H */
