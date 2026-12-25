/* Script commands: text boxes, the screen timer and the bros' stats. */

#include "global.h"
#include "script/text_cmds.h"
#include "struct/party.h"
#include "struct/screen_timer.h"
#include "struct/text_obj.h"
#include "system/screen_timer.h"
#include "system/task.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"

#define PARTY_HERO_COUNT 2

/* Script command: opens a text box. Arguments: the box, its top, the size (low byte: one of four heights,
 * high byte: the width in tiles, 0: that of the text), the frame and whether the box closes by itself, the
 * sound, the texts. The box stands in the middle and is kept on the screen. */
u32 cmd_text_box(void *ctx, struct TextLayer *text, void *unused, s32 *args)
{
    s32 top = args[1];
    s32 size = args[2];
    u32 flags = args[3];
    u16 drawFlags = ((flags << 8) & 0x800) | (flags & 3);
    u16 height = gTextBoxHeights[(u8)size];
    u16 width = (size >> 8) & 0xFF;
    s32 left;

    if (width == 0)
        width = TEXT_WIDTH(lang_text_size(text, (u8 **)args[5])) & 0xFF;
    left = 112 - (width + 2) * 4;
    if (left < 0)
        left = 10;
    else if (left > 232 - width * 8)
        left = 232 - width * 8;

    if (top < 0)
        top = 10;
    else if (top > 148 - height * 8)
        top = 148 - height * 8;

    text_box_open(text, (u8)args[0], (s16)left, (s16)top, width, (u8)height, 0, drawFlags, (u8)args[4],
                  (u8 **)args[5]);
    return 1;
}

enum
{
    SCREEN_TIMER_HIDE,
    SCREEN_TIMER_SHOW,
    SCREEN_TIMER_RUN,
    SCREEN_TIMER_STOP
};

/* Script command for the timer on the screen: hides it, shows it, lets it run or stops it. Its task sleeps
 * while it is hidden and runs neither. */
u32 cmd_screen_timer(void *unused0, void *unused1, s32 *args)
{
    switch (*args)
    {
    case SCREEN_TIMER_HIDE:
        gScreenTimer->shown = 0;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            task_pause(&gScreenTimer->task);
        break;

    case SCREEN_TIMER_SHOW:
        gScreenTimer->shown = 1;
        screen_timer_set_gfx(gScreenTimer, gScreenTimer->tile, gScreenTimer->palette);
        task_resume(&gScreenTimer->task);
        break;

    case SCREEN_TIMER_RUN:
        gScreenTimer->stopped = 0;
        task_resume(&gScreenTimer->task);
        break;

    case SCREEN_TIMER_STOP:
        gScreenTimer->stopped = 1;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            task_pause(&gScreenTimer->task);
        break;
    }

    return 1;
}

/* The arguments of cmd_change_bro_stats */
enum
{
    CHANGE_HP,
    CHANGE_BP
};

enum
{
    CHANGE_ADD,
    CHANGE_TAKE
};

/* Script command: adds to or takes from the HP or BP of a bro or of both. Arguments: the bro (2: both), HP or
 * BP, add or take, the amount. The HP stay above 0. */
u32 cmd_change_bro_stats(void *unused0, void *unused1, s32 *args)
{
    struct BroStats *hero;
    u32 stat;
    u32 op;
    s16 n;
    s16 value;

    if ((*args & 2) == 0)
    {
        hero = &gParty->bros[*args];
        args++;

        stat = *args++;
        switch (stat)
        {
        case CHANGE_HP:
            value = hero->hp;
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                value += *args;
                if (value > hero->maxHp)
                    value = hero->maxHp;
                break;

            case CHANGE_TAKE:
                value -= *args;
                if (value <= 0)
                    value = 1;
                break;
            }

            hero->hp = value;
            break;

        case CHANGE_BP:
            value = hero->bp;
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                value += *args;
                if (value > hero->maxBp)
                    value = hero->maxBp;
                break;

            case CHANGE_TAKE:
                value -= *args;
                if (value < 0)
                    value = 0;
                break;
            }

            hero->bp = value;
            break;
        }
    }
    else
    {
        hero = gParty->bros;
        args++;

        stat = *args++;
        switch (stat)
        {
        case CHANGE_HP:
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->hp + *args;
                    if (value > hero->maxHp)
                        value = hero->maxHp;
                    hero->hp = value;
                }
                break;

            case CHANGE_TAKE:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->hp - *args;
                    if (value <= 0)
                        value = 1;
                    hero->hp = value;
                }
                break;
            }
            break;

        case CHANGE_BP:
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->bp + *args;
                    if (value > hero->maxBp)
                        value = hero->maxBp;
                    hero->bp = value;
                }
                break;

            case CHANGE_TAKE:
                for (n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->bp - *args;
                    if (value < 0)
                        value = 0;
                    hero->bp = value;
                }
                break;
            }
            break;
        }
    }

    return 1;
}
