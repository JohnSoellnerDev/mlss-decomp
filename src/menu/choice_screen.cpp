/* A question with two answers on a screen that fades in; nothing in the game opens it. */

#include "global.h"
#include "menu/choice_screen.h"
#include "struct/map_units.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/task.h"

/* One frame of a question with two answers: the screen gets bright, Up and Down choose, A on the second
 * answer or SELECT closes it. */
void ChoiceScreen::run()
{
    /* the screen gets brighter by 16 each frame until it is normal */
    if (darkness != 0)
    {
        darkness -= 16;
        REG_BUF_BLDY = darkness / 256;
    }

    /* the choice wraps around at both ends */
    if (gSys.keys[KEY_SLOT_PAD].pressed & DPAD_UP)
    {
        if (--choice < 0)
            choice = 1;
    }
    else if (gSys.keys[KEY_SLOT_PAD].pressed & DPAD_DOWN)
    {
        if (++choice > 1)
            choice = 0;
    }

    if ((gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON) != 0)
    {
        /* the second answer closes the question with A, the first does nothing */
        switch (choice)
        {
        case 0:
            break;
        case 1:
            close();
            break;
        }
    }

    if ((gSys.keys[KEY_SLOT_PAD].pressed & SELECT_BUTTON) != 0)
        close();
}

s8 ChoiceScreen::get_choice()
{
    return choice;
}

/* Opens the question on a black screen. The blend registers are kept until it closes. */
ChoiceScreen::ChoiceScreen(u8 prio, const char *tag) : Task(prio, tag)
{
    unused1C = 0;
    drawTask = new (HEAP_IWRAM, "HDRW", false) ChoiceScreenView(8, "HASD");
    drawTask->parent = this;
    choice = 0;
    darkness = 0x1000;

    savedBldcnt = REG_BUF_BLDCNT;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    savedBldy = REG_BUF_BLDY;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
}

ChoiceScreen::~ChoiceScreen() {}

/* Closes the question and gives the blend registers back. */
void ChoiceScreen::close()
{
    REG_BUF_BLDCNT = savedBldcnt;
    REG_BUF_BLDY = savedBldy;
    delete drawTask;
    drawTask = NULL;
    delete this;
}

ChoiceScreenView::ChoiceScreenView(u8 prio, const char *tag) : Task(prio, tag) {}

ChoiceScreenView::~ChoiceScreenView() {}

void ChoiceScreenView::run() {}
