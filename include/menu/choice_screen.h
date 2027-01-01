#ifndef GUARD_MENU_CHOICE_SCREEN_H
#define GUARD_MENU_CHOICE_SCREEN_H

#include "global.h"
#include "struct/task.h"

class ChoiceScreenView;

/* A question with two choices on a black screen (ChoiceScreen()) */
class ChoiceScreen : public Task
{
public:
    u8 unused1C;              /* only cleared */
    u8 filler1D[0x24 - 0x1D]; /* unknown */
    ChoiceScreenView *drawTask;
    s8 choice;     /* 0 or 1 */
    u16 savedBldy; /* the blend registers from before the fade */
    u16 savedBldcnt;
    u16 darkness; /* 8.8 fixed point, from 16 down to 0 */

    ChoiceScreen(u8 prio, const char *tag);
    ~ChoiceScreen();
    virtual void run();
    s8 get_choice();
    void close();
};

/* Draws nothing */
class ChoiceScreenView : public Task
{
public:
    ChoiceScreenView(u8 prio, const char *tag);
    ~ChoiceScreenView();
    virtual void run();
};

#endif /* GUARD_MENU_CHOICE_SCREEN_H */
