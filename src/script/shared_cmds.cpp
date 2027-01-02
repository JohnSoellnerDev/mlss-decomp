/* The commands all scripts share: variables, jumps, loops, keys, texts, sounds, the timer and what the party
 * has. */

#include "global.h"
#include "math/mt19937.h"
#include "script/script_vars.h"
#include "struct/dir.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/screen_timer.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"
#include "text/text_printer.h"
#include "text/text_system.h"

#define PARTY_HERO_COUNT 2

enum ScreenTimerCmd
{
    SCREEN_TIMER_HIDE,
    SCREEN_TIMER_SHOW,
    SCREEN_TIMER_RUN,
    SCREEN_TIMER_STOP
};

/* The arguments of cmd_change_bro_stats */
enum ChangedStat
{
    CHANGE_HP,
    CHANGE_BP
};

enum ChangeSign
{
    CHANGE_ADD,
    CHANGE_TAKE
};

/* What ScriptCommands::cmd_set_var stores: the value alone or with the operand */
enum BinaryOp
{
    BINOP_NONE,
    BINOP_ADD,
    BINOP_SUB,
    BINOP_MUL,
    BINOP_DIV,
    BINOP_MOD,

    BINOP_SHL,
    BINOP_SHR,
    BINOP_AND,
    BINOP_OR,
    BINOP_XOR,

    BINOP_LOGICAL_NOT,
    BINOP_BITWISE_NOT
};

/* The comparisons of the scripts (ScriptCommands::compare) */
enum CompareOp
{
    CMP_EQ, /* a == b */
    CMP_NE, /* a != b */
    CMP_LT, /* a < b, signed */
    CMP_GT, /* a > b, signed */
    CMP_LE, /* a <= b, signed */
    CMP_GE, /* a >= b, signed */

    CMP_OR = 8, /* a or b is nonzero */
    CMP_AND,    /* a and b share a bit */
    CMP_XOR,    /* a and b differ */

    CMP_LOGICAL_NOT, /* a is 0 (b unused) */
    CMP_BITWISE_NOT  /* ~a is nonzero, a isn't 0xFFFFFFFF (b unused) */
};

enum GoodsChange
{
    CHANGE_THING, /* args[2]: enum Goods << 7 | its number */
    CHANGE_COINS,
    CHANGE_KEY_ITEM /* args[2] */
};

#define PARTY_COINS 0xFF /* ScriptCommands::cmd_set_var_goods: no goods but the coins */

/* ScriptCommands::cmd_branch_or_call */
enum BranchKind
{
    BRANCH_JUMP,
    BRANCH_CALL,     /* ScriptCommands::cmd_return comes back from there */
    BRANCH_END_BLOCK /* a jump as well: the scripts have it where a case, an if or a turn of a loop ends */
};

/* When ScriptCommands::cmd_branch_if_keys jumps */
enum KeyTest
{
    IF_PRESSED, /* in this frame */
    IF_NOT_PRESSED,
    IF_HELD,
    IF_NOT_HELD
};

/* and ScriptCommands::cmd_branch_if_keys_fired */
enum KeyFiredTest
{
    IF_FIRED, /* pressed or repeating */
    IF_NOT_FIRED
};

/* Which keys both ask for */
enum KeyMatch
{
    NONE_OF_KEYS,
    ALL_OTHER_KEYS,
    ALL_OF_KEYS = 3
};

enum LoopStep
{
    LOOP_INC_AFTER = 1, /* the counter changes after the comparison */
    LOOP_DEC_AFTER,
    LOOP_INC_BEFORE,
    LOOP_DEC_BEFORE
};

#define LOOP_END_MASK     0x18
#define LOOP_END_IF_TRUE  0x10 /* a jump leaves the loop */
#define LOOP_END_IF_FALSE 0x18 /* going on leaves the loop */

/* After the numbers of enum Dir8 */
#define OFFSET_HIGHER 8

#define OFFSET_LOWER 9

enum SystemCmd
{
    SYSTEM_RESTART,
    SYSTEM_RUMBLE,
    SYSTEM_RUMBLE_STOP,
    SYSTEM_RUMBLE_BRAKE
};

enum PressKeys
{
    KEYS_FOR_A_FRAME,
    KEYS_FROM_NOW_ON,
    KEYS_LET_GO
};

enum TextPause
{
    TEXT_GOES_ON,
    TEXT_WAIT_FOR_PAUSE
};

enum BroStatVar
{
    BRO_VAR_HP,
    BRO_VAR_MAX_HP,
    BRO_VAR_BP,
    BRO_VAR_MAX_BP
};

enum TimerVar
{
    TIMER_VAR_MINUTES,
    TIMER_VAR_SECONDS,
    TIMER_VAR_HUNDREDTHS,
    TIMER_VAR_FRAMES
};

enum SoundCmd
{
    SOUND_PLAY,
    SOUND_STOP, /* or ALL_SOUNDS */
    SOUND_WAIT  /* for its end */
};

#define ALL_SOUNDS 0

enum MusicVolumeCmd
{
    MUSIC_VOLUME_PLAY, /* song args[2] */
    MUSIC_VOLUME_RESUME,
    MUSIC_VOLUME_SET,
    MUSIC_SPEED_SET
};

enum MusicCmd
{
    MUSIC_PLAY,      /* song args[2] */
    MUSIC_PLAY_FULL, /* the same at full volume */
    MUSIC_FADE_IN,   /* in args[2] frames */
    MUSIC_FADE_OUT,
    MUSIC_END /* args[1]: enum MusicEnd, args[2]: the player */
};

enum MusicEnd
{
    MUSIC_STOP,
    MUSIC_STOP_TOO,
    MUSIC_WAIT_END
};

/* Script command: opens a text box. It stands in the middle and is kept on the screen. */
u32 ScriptCommands::cmd_text_box(TextLayer *text, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_TOP,
        ARG_SIZE,  /* low byte: one of four heights, high byte: the width in tiles, 0: that of the text */
        ARG_STYLE, /* the frame, and whether the box closes by itself */
        ARG_SOUND,
        ARG_TEXTS
    };

    s32 top = args[ARG_TOP];
    s32 size = args[ARG_SIZE];
    u32 flags = args[ARG_STYLE];
    u16 drawFlags = ((flags << 8) & 0x800) | (flags & 3);
    u16 height = gTextBoxHeights[size & 0xFF];
    u16 width = (size >> 8) & 0xFF;
    if (width == 0)
        width = (text->lang_text_size(args[ARG_TEXTS]) >> 16) & 0xFF;

    s32 left = 112 - (width + 2) * 4;
    if (left < 0)
        left = 10;
    else if (left > 232 - width * 8)
        left = 232 - width * 8;

    if (top < 0)
        top = 10;
    else if (top > 148 - height * 8)
        top = 148 - height * 8;

    text_box_open(text, args[ARG_BOX], left, top, width, height, 0, drawFlags, args[ARG_SOUND],
                  args[ARG_TEXTS]);
    return 1;
}

/* ==========================================================================
 * The timer on the screen
 * ========================================================================== */

/* Script command for the timer on the screen: hides it, shows it, lets it run or stops it. Its task sleeps
 * while it is hidden and runs neither. */
u32 ScriptCommands::cmd_screen_timer(ScriptThread *thread, s32 *args)
{
    switch (*args)
    {
    /* hiding: the timer is paused when it is not running either */
    case SCREEN_TIMER_HIDE:
        gScreenTimer->shown = 0;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            gScreenTimer->pause();

        break;

    /* showing: the picture is set up and the timer runs again */
    case SCREEN_TIMER_SHOW:
        gScreenTimer->shown = 1;
        gScreenTimer->set_gfx(gScreenTimer->tile, gScreenTimer->palette);
        gScreenTimer->resume();
        break;

    case SCREEN_TIMER_RUN:
        gScreenTimer->stopped = 0;
        gScreenTimer->resume();
        break;

    /* stopping: the timer is paused too when it is hidden */
    case SCREEN_TIMER_STOP:
        gScreenTimer->stopped = 1;
        if (!(gScreenTimer->shown | gScreenTimer->stopped))
            gScreenTimer->pause();

        break;
    }

    return 1;
}

/* ==========================================================================
 * The bros' HP and BP, and their techniques
 * ========================================================================== */

/* Script command: adds to or takes from the HP or BP of a bro or of both. Arguments: the bro (2: both), HP or
 * BP, add or take, the amount. The HP stay above 0. */
u32 ScriptCommands::cmd_change_bro_stats(ScriptThread *thread, s32 *args)
{
    u32 op;
    s16 value;

    /* args[0] is the bro; 2 means all of them */
    if ((*args & 2) == 0)
    {
        BroStats *hero = &gParty->bros[*args];

        args++;
        u32 stat = *args++;
        switch (stat)
        {
        /* HP: added up to the maximum, taken down to 1 at least */
        case CHANGE_HP:
            value = hero->hp;

            /* the amount comes next: added or taken */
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

        /* BP: added up to the maximum, taken down to 0 at least */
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
        /* all the bros: the same change for each one */
        BroStats *hero = gParty->bros;

        args++;
        u32 stat = *args++;
        switch (stat)
        {
        case CHANGE_HP:
            op = *args++;
            switch (op)
            {
            case CHANGE_ADD:
                /* each bro in the party gets the change */
                for (s16 n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->hp + *args;
                    if (value > hero->maxHp)
                        value = hero->maxHp;
                    hero->hp = value;
                }

                break;

            case CHANGE_TAKE:
                for (s16 n = PARTY_HERO_COUNT; n > 0; n--, hero++)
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
                for (s16 n = PARTY_HERO_COUNT; n > 0; n--, hero++)
                {
                    value = hero->bp + *args;
                    if (value > hero->maxBp)
                        value = hero->maxBp;
                    hero->bp = value;
                }

                break;

            case CHANGE_TAKE:
                for (s16 n = PARTY_HERO_COUNT; n > 0; n--, hero++)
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

/* args[0] = 0: the bros can (args[1] = 0) or can't use technique args[2]: 0-8 are Mario's with Jump, Hammer
 * and Hand, three each, 9-17 are Luigi's. */
u32 ScriptCommands::cmd_set_bros_attack(ScriptThread *thread, s32 *args)
{
    if ((*(args++)) == 0)
    {
        BroStats *hero = gParty->bros;
        u16 clear = *(args++);
        s16 index = *args;

        if (index > 8)
        {
            hero++; /* Luigi */
            index -= 9;
        }

        if (index <= 2)
        {
            if (clear)
                hero->brosJump &= ~(1 << index);
            else
                hero->brosJump |= 1 << index;
        }
        else if (index <= 5)
        {
            index -= 3;

            if (clear)
                hero->brosHammer &= ~(1 << index);
            else
                hero->brosHammer |= 1 << index;
        }
        else
        {
            index -= 6;

            if (clear)
                hero->brosHand &= ~(1 << index);
            else
                hero->brosHand |= 1 << index;
        }
    }

    return 1;
}

/* ==========================================================================
 * The party's goods and coins
 * ========================================================================== */

/* Gives the party something or takes it away. args[1]: enum GoodsChange; args[3] is 0 to give and 1 to
 * take, args[4] how many. Variable args[0] gets whether it worked. */
u32 ScriptCommands::cmd_change_goods(ScriptThread *thread, s32 *args, s32 *vars)
{
    s32 sel;
    s16 value;
    u8 ok;
    u8 *field;
    s32 var = *args++;
    s32 op = *args++;

    /* what the key items read of the arguments that are left */
    enum
    {
        ARG_THING,
        ARG_TAKE
    };

    /* what changes: a thing of the party, the coins or a key item */
    switch (op)
    {
    case CHANGE_THING:
        sel = *args++;

        /* the kind of goods: badge, pants, item, bean or accessory */
        switch (sel >> 7)
        {
        case GOODS_BADGE:
            field = &gParty->badgeCount[sel & GOODS_ROW_MASK];
            break;
        case GOODS_PANTS:
            field = &gParty->pantsCount[sel & GOODS_ROW_MASK];
            break;
        case GOODS_ITEM:
            field = &gParty->items[sel & GOODS_ROW_MASK];
            break;
        case GOODS_BEAN:
            field = &gParty->beans[sel & GOODS_ROW_MASK];
            break;
        case GOODS_ACCESSORY:
            field = &gParty->accessoryCount[sel & GOODS_ROW_MASK];
            break;
        case GOODS_KEY_ITEM:
            /* key items are flags: a bit is used instead of a count */
            args--;
            goto key_item;
        }

        /* an item the party never had counts as 0 */
        value = (*field == ITEM_NEVER_HAD) ? 0 : *field;

        /* give (0) or take (1) the given number */
        switch (*args++)
        {
        case 0:
            value += *args;
            party_give(sel >> 7, sel & GOODS_ROW_MASK, *args);

            /* it worked if the party now has the full count */
            ok = *field == value;
            break;

        case 1:
            value -= *args;

            /* not enough of them: the count goes to zero */
            if (value < 0)
            {
                *field = 0;
                ok = 0;
            }
            else
            {
                *field = value;
                ok = 1;
            }

            break;
        }

        break;

    case CHANGE_COINS:
        args++;
        switch (*args++)
        {
        case 0:
            value = gParty->coins + *args;

            /* more coins than the party can hold: the count stops at the maximum */
            if (value > MAX_COINS)
            {
                value = MAX_COINS;
                ok = 0;
            }
            else
            {
                ok = 1;
            }

            break;

        case 1:
            value = gParty->coins - *args;
            if (value < 0)
            {
                value = 0;
                ok = 0;
            }
            else
            {
                ok = 1;
            }

            break;
        }

        gParty->coins = value;
        break;

    case CHANGE_KEY_ITEM:
    key_item:
        /* the byte that holds the key item's bit, and the bit itself */
        field = &gParty->keyItems[(args[ARG_THING] & GOODS_ROW_MASK) / 8];
        value = 1 << (args[ARG_THING] % 8);

        /* 0: the key item is set, 1: it is cleared */
        switch (args[ARG_TAKE])
        {
        case 0:
            if ((*field & value) == 0)
            {
                *field |= value;
                ok = 1;
            }
            else
            {
                ok = 0;
            }

            break;

        case 1:
            if (*field & value)
            {
                *field &= ~value;
                ok = 1;
            }
            else
            {
                ok = 0;
            }

            break;
        }

        break;
    }

    /* the result goes into the variable, if one is given */
    if (var >= 0)
        set_var(vars, thread->vars, NULL, NULL, var, ok);

    return 1;
}

/* How many of thing args[1] the party has; PARTY_COINS: its coins. */
u32 ScriptCommands::cmd_set_var_goods(ScriptThread *thread, s32 *args, s32 *vars)
{
    s32 value;
    u32 varIndex = *args++;

    /* the coins are counted apart from the goods */
    if (*args == PARTY_COINS)
    {
        value = gParty->coins;
    }
    else
    {
        /* the count of the thing, by its kind */
        switch (*args >> 7)
        {
        case GOODS_BADGE:
            value = *(gParty->badgeCount + (*args & GOODS_ROW_MASK));
            break;

        case GOODS_PANTS:
            value = *(gParty->pantsCount + (*args & GOODS_ROW_MASK));
            break;

        case GOODS_ITEM:
            value = *(gParty->items + (*args & GOODS_ROW_MASK));
            break;

        case GOODS_BEAN:
            value = *(gParty->beans + (*args & GOODS_ROW_MASK));
            break;

        case GOODS_ACCESSORY:
            value = *(gParty->accessoryCount + (*args & GOODS_ROW_MASK));
            break;

        case GOODS_KEY_ITEM:
        {
            s32 item = *args;

            /* bit (item % 8) of byte (item & GOODS_ROW_MASK) / 8 */
            s32 flagByte = *(gParty->keyItems + (item & GOODS_ROW_MASK) / 8);

            value = (flagByte >> (item % 8)) & 1;
            break;
        }
        }

        /* an item the party never had counts as 0 */
        if (value == ITEM_NEVER_HAD)
            value = 0;
    }

    /* the count goes into the variable */
    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

/* ==========================================================================
 * Loops, returns and jumps between scripts
 * ========================================================================== */

/* The end of a loop: steps its counter and goes back to its start if the comparison with the limit holds. */
u32 ScriptCommands::cmd_loop_next(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_MODE, /* bits 0-2: enum LoopStep, bits 3-4: LOOP_END_* */
        ARG_OP,   /* enum CompareOp */
        ARG_LIMIT,
        ARG_PC
    };

    u8 *depth = &thread->loopDepth;
    s32 *counter = thread->loopCounters + *depth - 1;
    u8 step = (args[ARG_MODE] & ~LOOP_END_MASK);

    /* the counter changes before the test or after it, as the mode says */
    if (step == LOOP_INC_BEFORE)
        (*counter)++;
    else if (step == LOOP_DEC_BEFORE)
        (*counter)--;

    /* the test compares the counter with the limit */
    u8 again = compare(args[ARG_OP], args[ARG_LIMIT], *counter);
    if (again != 0)
    {
        thread->pc = args[ARG_PC];

        /* the loop is left here when the test says so: its depth and counter are dropped */
        if ((args[ARG_MODE] & LOOP_END_MASK) == LOOP_END_IF_TRUE)
        {
            (*depth)--;
            *counter = 0;
            return 1;
        }
    }
    else if ((args[ARG_MODE] & LOOP_END_MASK) == LOOP_END_IF_FALSE)
    {
        (*depth)--;
        *counter = 0;
        return 1;
    }

    if (step == LOOP_INC_AFTER)
        (*counter)++;
    else if (step == LOOP_DEC_AFTER)
        (*counter)--;

    return 1;
}

u32 ScriptCommands::cmd_end(ScriptThread *thread)
{
    thread->end = thread->pc;
    thread->returnPc = 0;
    return 1;
}

/* Goes back to where the script was called from, or ends it. */
u8 ScriptCommands::cmd_return(ScriptThread *thread)
{
    if (thread->returnPc == 0)
    {
        thread->end = thread->pc;
        thread->returnPc = 0;
    }
    else
    {
        thread->pc = thread->returnPc;
        thread->returnPc = 0;
    }

    return 1;
}

/* Jumps to ARG_PC; with BRANCH_CALL ScriptCommands::cmd_return comes back from there. */
u32 ScriptCommands::cmd_branch_or_call(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_KIND, /* enum BranchKind */
        ARG_PC
    };

    if (args[ARG_KIND] == BRANCH_CALL)
        thread->returnPc = thread->pc;

    thread->pc = args[ARG_PC];
    return 1;
}

/* Waits *count frames. */
u32 ScriptCommands::cmd_wait(ScriptThread *thread, s32 *count)
{
    u32 result;

    thread->waitTimer = *count;

    if (thread->waitTimer != 0)
    {
        thread->flags |= SCRIPT_WAIT_TIMER;
        result = 0;
    }
    else
    {
        result = 1;
    }

    return result;
}

/* ==========================================================================
 * Text boxes
 * ========================================================================== */

/* The same with its own height and the flags as text_box_open takes them. */
u32 ScriptCommands::cmd_text_box_raw(TextLayer *text, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_X,
        ARG_Y,
        ARG_SIZE, /* width << 8 | height */
        ARG_TAIL, /* where the tail of the box is */
        ARG_STYLE,
        ARG_SOUND,
        ARG_TEXTS
    };

    text_box_open(text, args[ARG_BOX], args[ARG_X], args[ARG_Y], args[ARG_SIZE] >> 8, args[ARG_SIZE],
                  args[ARG_TAIL], args[ARG_STYLE], args[ARG_SOUND], args[ARG_TEXTS]);
    return 1;
}

/* Opens a text box at a place, with a height from the table. */
u32 ScriptCommands::cmd_text_box_at(TextLayer *text, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_X,
        ARG_Y,
        ARG_SIZE, /* width << 8 | index of the height in gTextBoxHeights */
        ARG_TAIL, /* where the tail of the box is */
        ARG_STYLE,
        ARG_SOUND,
        ARG_TEXTS
    };

    s32 size = args[ARG_SIZE];
    u32 style = args[ARG_STYLE];
    u8 width = size >> 8;
    u8 height = gTextBoxHeights[size & 0xFF];

    u16 flags =
        ((style << 2) & 0x800) | (((style - 0x80) << 1) & 0x300) | ((style << 1) & 0xC0) | (style & 0x1F);
    text_box_open(text, args[ARG_BOX], args[ARG_X], args[ARG_Y], width, height, args[ARG_TAIL], flags,
                  args[ARG_SOUND], args[ARG_TEXTS]);
    return 1;
}

/* Waits until the text of box *args is over. */
u32 ScriptCommands::cmd_wait_text(TextLayer *text, ScriptThread *thread, s32 *args)
{
    if (((text->state->busyBoxes >> *args) & 1) != 0)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* Closes text box *slotArg, or all of them when it is above 4. */
u32 ScriptCommands::cmd_close_text(TextLayer *text, ScriptThread *thread, s32 *slotArg)
{
    if (*slotArg <= 4)
    {
        text->box_close(*slotArg);
        text->copy_maps(1 << *slotArg);
    }
    else
    {
        text->close_boxes();
        text->copy_maps(text->state->mappedBoxes);
    }

    gTextCursor->count = 0;
    return 1;
}

/* The text of box args[1] goes on, or the thread waits until it pauses (args[0]: enum TextPause). */
u32 ScriptCommands::cmd_text_pause(TextLayer *text, ScriptThread *thread, s32 *args)
{
    u32 sel = *args++;

    switch (sel)
    {
    case TEXT_GOES_ON:
        text->box_unpause(*args);
        break;

    case TEXT_WAIT_FOR_PAUSE:
        if (!text->state->boxes[*args].paused)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;
    }

    return 1;
}

/* The choice the B button takes. */
u32 ScriptCommands::cmd_set_cancel_choice(TextLayer *text, s32 *args)
{
    gTextCursor->cancelChoice = *args;
    return 1;
}

/* ==========================================================================
 * Music and sound
 * ========================================================================== */

/* args[0]: what to do (enum MusicCmd) with player args[1]. */
u32 ScriptCommands::cmd_music(ScriptThread *thread, s32 *args)
{
    u32 op = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_PLAYER,
        ARG_SONG_OR_TIME
    };

    /* play, fade, stop, or wait until the music is over */
    switch (op)
    {
    case MUSIC_PLAY:
        music_play(args[ARG_PLAYER], args[ARG_SONG_OR_TIME], -1);
        break;

    case MUSIC_PLAY_FULL:
        music_play(args[ARG_PLAYER], args[ARG_SONG_OR_TIME], FULL_VOLUME);
        break;

    /* the volume slides up to full or down to silence over a while */
    case MUSIC_FADE_IN:
        music_set_volume(args[ARG_PLAYER], FULL_VOLUME, args[ARG_SONG_OR_TIME]);
        break;

    case MUSIC_FADE_OUT:
        music_set_volume(args[ARG_PLAYER], 0, args[ARG_SONG_OR_TIME]);
        break;

    /* the music is stopped, or the script waits for it to end */
    case MUSIC_END:
    {
        s32 subOp = *args++;

        switch (subOp)
        {
        case MUSIC_STOP:
        case MUSIC_STOP_TOO:
            music_stop(*args);
            break;

        /* the thread waits here until the music has ended */
        case MUSIC_WAIT_END:
            if (music_is_playing(*args) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }

            break;
        }

        break;
    }
    }

    return 1;
}

/* args[0]: what to do (enum MusicVolumeCmd) with player args[1]. args[3] is the volume (2: the last one)
 * or speed, args[2] the frames that takes, but with MUSIC_VOLUME_PLAY the song. */
u32 ScriptCommands::cmd_music_with_volume(ScriptThread *thread, s32 *args)
{
    s32 op = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_PLAYER,
        ARG_SONG_OR_TIME,
        ARG_VOLUME_OR_SPEED
    };

    switch (op)
    {
    case MUSIC_VOLUME_PLAY:
        if (args[ARG_VOLUME_OR_SPEED] == 2)
            args[ARG_VOLUME_OR_SPEED] = -1;

        music_play(args[ARG_PLAYER], args[ARG_SONG_OR_TIME], args[ARG_VOLUME_OR_SPEED]);
        break;

    case MUSIC_VOLUME_RESUME:
        if (args[ARG_VOLUME_OR_SPEED] == 2)
            args[ARG_VOLUME_OR_SPEED] = -1;

        music_resume(args[ARG_PLAYER], args[ARG_VOLUME_OR_SPEED], args[ARG_SONG_OR_TIME]);
        break;

    case MUSIC_VOLUME_SET:
        music_set_volume(args[ARG_PLAYER], args[ARG_VOLUME_OR_SPEED], args[ARG_SONG_OR_TIME]);
        break;

    case MUSIC_SPEED_SET:
        music_set_tick_length(args[ARG_PLAYER], args[ARG_VOLUME_OR_SPEED], args[ARG_SONG_OR_TIME]);
        break;
    }

    return 1;
}

/* args[0]: what to do (enum SoundCmd) with sound args[1]. */
u32 ScriptCommands::cmd_sound(ScriptThread *thread, s32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case SOUND_PLAY:
        play_sound(*args, -1);
        break;

    case SOUND_STOP:
        if (*args != ALL_SOUNDS)
            sound_stop_song(*args);
        else
            sound_stop_all();

        break;

    case SOUND_WAIT:
        if (sound_is_playing(*args) != 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;
    }

    return 1;
}

/* args[0] = 0: the sounds get another volume. */
u32 ScriptCommands::cmd_set_sound_volume(ScriptThread *thread, s32 *args)
{
    u32 flag = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_TIME,
        ARG_VOLUME
    };

    if (flag == 0)
        sound_set_volume(args[ARG_VOLUME], args[ARG_TIME]);

    return 1;
}

/* ==========================================================================
 * Choices and emotes
 * ========================================================================== */

/* Jumps to args[1] if text box args[0] is open. */
u32 ScriptCommands::cmd_branch_if_text_open(TextLayer *text, ScriptThread *thread, s32 *args)
{
    if (((text->state->openBoxes >> *args++) & 1) != 0)
        thread->pc = *args;

    return 1;
}

u32 ScriptCommands::cmd_branch_if_choice(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_CHOICE,
        ARG_PC
    };

    if (gTextCursor->choice == args[ARG_CHOICE])
        thread->pc = args[ARG_PC];

    return 1;
}

/* What the player chose in the text box. */
u32 ScriptCommands::cmd_set_var_choice(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR
    };

    set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gTextCursor->choice);
    return 1;
}

u32 ScriptCommands::cmd_hide_emote(Emotes *table, ScriptThread *thread, s32 *id)
{
    Emote *entry;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && entry->object == *id)
        {
            table->hide(slot);
            break;
        }
    }

    return 1;
}

u32 ScriptCommands::cmd_none_2()
{
    return 1;
}

/* Waits while an emote is shown over object *id (SCRIPT_ANY_OBJECT: any). */
u32 ScriptCommands::cmd_wait_emote(Emotes *table, ScriptThread *thread, s32 *id)
{
    Emote *entry;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse != 0 && (entry->object == *id || *id == SCRIPT_ANY_OBJECT))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

u32 ScriptCommands::cmd_none()
{
    return 1;
}

/* ==========================================================================
 * The time and direction of the timer
 * ========================================================================== */

/* Minutes, seconds and frames. */
u32 ScriptCommands::cmd_set_timer_time(ScriptThread *thread, s32 *args)
{
    s8 *bytes = (s8 *)args;

    gScreenTimer->set_time(bytes[0], bytes[4], bytes[8]);
    return 1;
}

/* The timer counts up (0) or down. */
u32 ScriptCommands::cmd_set_timer_direction(ScriptThread *thread, s32 *args)
{
    if (*args == 0)
        gScreenTimer->dir = 1;
    else
        gScreenTimer->dir = -1;

    return 1;
}

u32 ScriptCommands::cmd_set_timer_pos(ScriptThread *thread, s32 *args)
{
    gScreenTimer->x = *args++;
    gScreenTimer->y = *args;
    return 1;
}

/* Variable ARG_VAR gets a part (enum TimerVar) of the on-screen timer. */
u32 ScriptCommands::cmd_set_var_timer(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_PART
    };

    s32 field = args[ARG_PART];

    switch (field)
    {
    case TIMER_VAR_MINUTES:
        set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gScreenTimer->minutes);
        break;
    case TIMER_VAR_SECONDS:
        set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gScreenTimer->seconds);
        break;
    case TIMER_VAR_HUNDREDTHS:
        set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gScreenTimer->hundredths);
        break;
    case TIMER_VAR_FRAMES:
        set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gScreenTimer->frames);
        break;
    }

    return 1;
}

/* ==========================================================================
 * Variables and their values
 * ========================================================================== */

/* Variable args[0] gets a stat (args[2]: enum BroStatVar) of bro args[1]. */
u32 ScriptCommands::cmd_set_var_bro_stat(ScriptThread *thread, s32 *args, s32 *vars)
{
    u32 varIndex = *args++;
    BroStats *partyMember = &gParty->bros[*args++];
    s32 value;

    switch (*args)
    {
    case BRO_VAR_HP:
        value = partyMember->hp;
        break;
    case BRO_VAR_MAX_HP:
        value = partyMember->maxHp;
        break;
    case BRO_VAR_BP:
        value = partyMember->bp;
        break;
    case BRO_VAR_MAX_BP:
        value = partyMember->maxBp;
        break;
    }

    set_var(vars, thread->vars, NULL, NULL, varIndex, value);
    return 1;
}

/* Variable ARG_VAR gets a value, or what comes of it and the operand. */
u32 ScriptCommands::cmd_set_var(ScriptThread *thread, s32 *args, s32 *vars, u32 *localFlags, u32 *threadFlags)
{
    enum
    {
        ARG_VAR,
        ARG_OP, /* enum BinaryOp */
        ARG_VALUE,
        ARG_OPERAND
    };

    /* the operation in ARG_OP changes the value in ARG_VALUE */
    switch (args[ARG_OP])
    {
    case BINOP_NONE:
        break;
    case BINOP_ADD:
        args[ARG_VALUE] += args[ARG_OPERAND];
        break;
    case BINOP_SUB:
        args[ARG_VALUE] -= args[ARG_OPERAND];
        break;
    case BINOP_MUL:
        args[ARG_VALUE] *= args[ARG_OPERAND];
        break;
    case BINOP_DIV:
        args[ARG_VALUE] /= args[ARG_OPERAND];
        break;

    case BINOP_MOD:
        args[ARG_VALUE] = args[ARG_VALUE] % args[ARG_OPERAND];
        break;
    case BINOP_SHL:
        args[ARG_VALUE] <<= args[ARG_OPERAND];
        break;
    case BINOP_SHR:
        args[ARG_VALUE] >>= args[ARG_OPERAND];
        break;
    case BINOP_AND:
        args[ARG_VALUE] &= args[ARG_OPERAND];
        break;
    case BINOP_OR:
        args[ARG_VALUE] |= args[ARG_OPERAND];
        break;
    case BINOP_XOR:
        args[ARG_VALUE] ^= args[ARG_OPERAND];
        break;

    /* not: 1 if the value is 0, otherwise 0 */
    case BINOP_LOGICAL_NOT:
        args[ARG_VALUE] = args[ARG_VALUE] == 0;
        break;
    case BINOP_BITWISE_NOT:
        args[ARG_VALUE] = ~args[ARG_VALUE];
        break;
    }

    /* the result goes into the variable ARG_VAR */
    set_var(vars, thread->vars, localFlags, threadFlags, args[ARG_VAR], args[ARG_VALUE]);
    return 1;
}

u32 ScriptCommands::cmd_branch_if(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_OP, /* enum CompareOp */
        ARG_LEFT,
        ARG_RIGHT,
        ARG_EXPECT, /* jumps if the comparison is this */
        ARG_PC
    };

    if (compare(args[ARG_OP], args[ARG_LEFT], args[ARG_RIGHT]) == args[ARG_EXPECT])
        thread->pc = args[ARG_PC];

    return 1;
}

/* ==========================================================================
 * Keys: pressing them and branching on them
 * ========================================================================== */

/* The game presses the keys args[1] or lets go of them (args[0]: enum PressKeys). */
u32 ScriptCommands::cmd_press_keys(ScriptThread *thread, s32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case KEYS_FOR_A_FRAME:
        gSys.keysOnce |= *args;
        break;
    case KEYS_FROM_NOW_ON:
        gSys.keysForced |= *args;
        break;
    case KEYS_LET_GO:
        gSys.keysForced &= ~*args;
        break;
    }

    return 1;
}

/* Turns the d-pad by quarter turns. */
u32 ScriptCommands::cmd_turn_dpad(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_TURNS
    };

    gSys.dpadTurns = args[ARG_TURNS];
    return 1;
}

/* The keys in *src do nothing. */
u32 ScriptCommands::cmd_menu_block_keys(ScriptThread *thread, s32 *src)
{
    gSys.keyMask = ~*src & KEYS_ALL;
    poll_keys();
    return 1;
}

u32 ScriptCommands::cmd_set_var_keys(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_WHICH /* 0: just pressed, 1: held */
    };

    u16 keys = args[ARG_WHICH];

    if (keys == 0)
        keys = gSys.keys[KEY_SLOT_PAD].pressed;
    else if (keys == 1)
        keys = gSys.keys[KEY_SLOT_PAD].held;
    else
        keys = 0;

    set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], keys);
    return 1;
}

u32 ScriptCommands::cmd_set_var_keys_fired(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR
    };

    set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], gSys.keys[KEY_SLOT_PAD].fired);
    return 1;
}

/* Jumps if the keys are (or are not) the wanted ones. */
static void branch_if_keys(s32 *args, u32 held, ScriptThread *thread)
{
    enum
    {
        ARG_TEST,  /* enum KeyTest or KeyFiredTest; bit 0: jumps if the keys don't match */
        ARG_MATCH, /* enum KeyMatch */
        ARG_KEYS,
        ARG_PC
    };

    u32 mask = args[ARG_KEYS];
    u32 want = mask;

    switch (args[ARG_MATCH] + CMP_LOGICAL_NOT)
    {
    case CMP_LOGICAL_NOT:
        mask = 0;
        break;

    case CMP_BITWISE_NOT:
        mask = ~mask;
        want = mask;
        break;
    }

    if (args[ARG_TEST] & 1)
    {
        if ((want & held) != mask)
            thread->pc = args[ARG_PC];
    }
    else if ((want & held) == mask)
        thread->pc = args[ARG_PC];
}

/* Jumps if the keys are (or are not) the wanted ones; the arguments are those of branch_if_keys. */
u32 ScriptCommands::cmd_branch_if_keys(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_TEST /* enum KeyTest: bit 1 is for the held keys */
    };

    u32 held = gSys.keys[KEY_SLOT_PAD].held;

    if (args[ARG_TEST] >> 1 == 0)
        held = gSys.keys[KEY_SLOT_PAD].pressed;
    branch_if_keys(args, held, thread);
    return 1;
}

/* The same with the keys that are pressed or repeat. */
u32 ScriptCommands::cmd_branch_if_keys_fired(ScriptThread *thread, s32 *args)
{
    u32 held = gSys.keys[KEY_SLOT_PAD].fired;

    branch_if_keys(args, held, thread);
    return 1;
}

/* Which keys make a sound. */
u32 ScriptCommands::cmd_set_key_sounds(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_KEYS
    };

    key_sound_set_mask(args[ARG_KEYS]);
    return 1;
}

/* ==========================================================================
 * Random numbers, switch and case
 * ========================================================================== */

/* A random number below ARG_RANGE. */
u32 ScriptCommands::cmd_set_var_random(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_RANGE
    };

    s32 range = args[ARG_RANGE];

    set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], rand_below(range, mt19937_next()));
    return 1;
}

/* Jumps to one of table[0] places at random (0: goes on). */
u32 ScriptCommands::cmd_branch_random(ScriptThread *thread, s32 *table)
{
    u32 target = table[rand_below(table[0], mt19937_next()) + 1];

    if (target != 0)
        thread->pc = target;

    return 1;
}

/* Starts a loop with its counter at *src. */
u32 ScriptCommands::cmd_loop_start(ScriptThread *thread, s32 *src)
{
    *(thread->loopCounters + thread->loopDepth) = *src;
    thread->loopDepth++;
    return 1;
}

u32 ScriptCommands::cmd_switch(ScriptThread *thread, s32 *value)
{
    thread->switchValue = *value;
    return 1;
}

u32 ScriptCommands::cmd_loop_leave(ScriptThread *thread)
{
    u8 *depth = &thread->loopDepth;

    (*depth)--;
    *(thread->loopCounters + *depth) = 0;
    return 1;
}

/* Jumps if the comparison with the value of ScriptCommands::cmd_switch holds. */
u32 ScriptCommands::cmd_case(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_OP, /* enum CompareOp */
        ARG_VALUE,
        ARG_PC
    };

    if (compare(args[ARG_OP], args[ARG_VALUE], thread->switchValue))
        thread->pc = args[ARG_PC];

    return 1;
}

/* ==========================================================================
 * The system and the rumble
 * ========================================================================== */

/* Restarts the game or controls the rumble (enum SystemCmd). */
u32 ScriptCommands::cmd_system(ScriptThread *thread, s32 *mode_ptr)
{
    s32 mode = *mode_ptr;

    switch (mode)
    {
    case SYSTEM_RESTART:
        restart_game();
        break;
    case SYSTEM_RUMBLE:
        rumble_start_endless();
        break;
    case SYSTEM_RUMBLE_STOP:
        rumble_stop();
        break;
    case SYSTEM_RUMBLE_BRAKE:
        rumble_brake();
        break;
    }

    return 1;
}

/* args[0] = 0: starts the rumble of the Game Boy Player. */
u32 ScriptCommands::cmd_rumble(ScriptThread *thread, s32 *args)
{
    u32 flag = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_DELAY,
        ARG_TIME,
        ARG_BRAKE
    };

    if (flag == 0)
        rumble_start(args[ARG_DELAY], args[ARG_TIME], args[ARG_BRAKE]);

    return 1;
}

u32 ScriptCommands::cmd_set_var_language(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_KIND /* 0: with any other one the variable gets garbage */
    };

    u32 lang;

    if (args[ARG_KIND] == 0)
        lang = gSys.lang;
    set_var(vars, thread->vars, NULL, NULL, args[ARG_VAR], lang);
    return 1;
}

/* ==========================================================================
 * Comparisons and directions
 * ========================================================================== */

/* Whether the comparison (enum CompareOp) holds. */
u8 ScriptCommands::compare(u8 op, s32 a, s32 b)
{
    switch (op)
    {
    case CMP_EQ:
        return a == b;
    case CMP_NE:
        return a != b;
    case CMP_LT:
        return a < b;
    case CMP_GT:
        return a > b;
    case CMP_LE:
        return a <= b;
    case CMP_GE:
        return a >= b;
    case CMP_OR:
        return (a | b) != 0;
    case CMP_AND:
        return (a & b) != 0;
    case CMP_XOR:
        return (a ^ b) != 0;
    case CMP_LOGICAL_NOT:
        return a == 0;
    case CMP_BITWISE_NOT:
        return ~a != 0;
    }

    return 0;
}

/* SCRIPT_WAIT_TIMER */
void ScriptCommands::thread_count_wait(ScriptThread *thread)
{
    if (--thread->waitTimer == 0)
        thread->flags &= ~SCRIPT_WAIT_TIMER;
}

/* The offset for a direction (args[0]) and a distance (args[1], in cells if args[2] is set). */
void ScriptCommands::direction_offset(s32 *args, s32 *outX, s32 *outY, s32 *outZ)
{
    *outZ = 0;
    *outY = 0;
    *outX = 0;

    u32 direction = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_DISTANCE,
        ARG_IN_CELLS
    };

    /* on the screen y grows downwards, so up is minus */
    switch (direction)
    {
    case DIR8_UP:
        *outY = -args[ARG_DISTANCE];
        break;

    case DIR8_UP_RIGHT:
        *outX = args[ARG_DISTANCE];
        *outY = -args[ARG_DISTANCE];
        break;

    case DIR8_RIGHT:
        *outX = args[ARG_DISTANCE];
        break;

    case DIR8_DOWN_RIGHT:
        *outX = args[ARG_DISTANCE];
        *outY = args[ARG_DISTANCE];
        break;

    case DIR8_DOWN:
        *outY = args[ARG_DISTANCE];
        break;

    case DIR8_DOWN_LEFT:
        *outX = -args[ARG_DISTANCE];
        *outY = args[ARG_DISTANCE];
        break;

    case DIR8_LEFT:
        *outX = -args[ARG_DISTANCE];
        break;

    case DIR8_UP_LEFT:
        *outX = -args[ARG_DISTANCE];
        *outY = -args[ARG_DISTANCE];
        break;

    /* higher and lower: the offset is in height, not on the map */
    case OFFSET_HIGHER:
        *outZ = args[ARG_DISTANCE];
        break;

    case OFFSET_LOWER:
        *outZ = -args[ARG_DISTANCE];
        break;
    }

    /* distances in cells are multiplied by 16 */
    if (args[ARG_IN_CELLS] != 0)
    {
        *outX <<= 4;
        *outY <<= 4;
        *outZ <<= 4;
    }
}

/* The heading (0-7, clockwise from up) from one point to another. */
u8 ScriptCommands::direction_octant(s32 from_x, s32 from_y, s32 to_x, s32 to_y)
{
    from_x = to_x - from_x;
    from_y = to_y - from_y;
    s32 neg_x = 0;
    s32 neg_y = 0;

    /* the signs are taken away first, and put back at the end */
    if (from_x < 0)
    {
        neg_x = 1;
        from_x = -from_x;
    }

    if (from_y < 0)
    {
        neg_y = 1;
        from_y = -from_y;
    }

    /* both sizes are halved until they fit in 15 bits */
    while (((from_x | from_y) & 0xFFFF8000) != 0)
    {
        from_x >>= 1;
        from_y >>= 1;
    }

    if (neg_x)
        from_x = -from_x;
    if (neg_y)
        from_y = -from_y;

    /* the angle, cut into eight directions and rounded to the nearest */
    s32 angle = atan2_angle(from_x, from_y) + 80;
    return angle / 0x20 & 7;
}

/* ==========================================================================
 * Waiting for animations and queued scripts
 * ========================================================================== */

/* The thread waits until the animation has played `wait` times (0: it goes on, returns true); flip mirrors
 * the sprite. */
bool ScriptCommands::thread_wait_for_anim(ScriptThread *thread, Sprite *sprite, u8 wait, u8 flip)
{
    sprite->flipX ^= flip;

    if (wait != 0)
    {
        thread->waitTimer = wait;
        thread->flags |= SCRIPT_WAIT_ANIM;
        sprite->endMode = ANIM_HOLD_LAST;
    }
    else
    {
        sprite->endMode = ANIM_LOOP;
    }

    return wait == 0;
}

/* Starts a script in the thread in place of what it does. A script runs from pc to end; end is 0 when its
 * last command ends it. */
void ScriptCommands::thread_start_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(thread, (ScriptThread *)pc);
    thread_set_script(thread, pc, end, flags, caller);
}

/* Starts a script in the thread when the one it runs is over. */
void ScriptCommands::thread_queue_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller)
{
    thread_clear_queued(thread, (ScriptThread *)pc);
    thread_set_queued(thread, pc, end, flags, caller);
}

/* Drops the queued script and lets the caller of the running one go on. The two functions below pass the new
 * script instead of that caller, so it stays paused. */
void ScriptCommands::thread_clear_queued(ScriptThread *thread, ScriptThread *caller)
{
    if ((thread->flags & SCRIPT_RESUME_CALLER) != 0)
        caller->flags &= ~SCRIPT_PAUSED;

    thread->nextEnd = 0;
    thread->nextPc = 0;
    thread->nextCaller = 0;
    thread->nextFlags = 0;
}

void ScriptCommands::thread_set_script(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller)
{
    thread->pc = pc;
    thread->end = end;
    thread->returnPc = 0;
    thread->flags = flags;
    thread->caller = caller;
}

void ScriptCommands::thread_set_queued(ScriptThread *thread, ScriptAddr pc, u32 end, u16 flags, u8 caller)
{
    thread->nextPc = pc;
    thread->nextEnd = end;
    thread->nextFlags = flags;
    thread->nextCaller = caller;
}
