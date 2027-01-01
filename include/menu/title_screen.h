#ifndef GUARD_MENU_TITLE_SCREEN_H
#define GUARD_MENU_TITLE_SCREEN_H

#include "global.h"

#include "struct/task.h"
class Logos;
class Task;
class TitleRecord;
class TitleScreen;

/* Draws the sprites of the logos */
class LogosDrawTask : public Task
{
public:
    LogosDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MENU_TITLE_SCREEN_H */
