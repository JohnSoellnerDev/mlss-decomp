/* The variables and flags of the scripts, the reader that fetches a command with its arguments, and which
 * bros attacks the bros may use. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/party.h"
#include "struct/script.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "text/get_font.h"

GameVars *gGameVars;

static u32 (*gScriptReadBits)(u32 *pc, s16 *bits, u32 count);
extern u8 script_read_bits[];
extern u8 script_read_bits_end[];

enum
{
    BROS_ATTACK_JUMP,
    BROS_ATTACK_HAMMER,
    BROS_ATTACK_HAND
};

static s32 get_var(s32 *vars, s32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id);

/* Lets a bro use one of the Bros. Attacks of a kind; not used. */
void bros_attack_enable(s16 index, s16 kind, s16 attack)
{
    BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump |= 1 << attack;
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer |= 1 << attack;
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand |= 1 << attack;
        break;
    }
}

/* The opposite of bros_attack_enable; not used. */
void bros_attack_disable(s16 index, s16 kind, s16 attack)
{
    BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump &= ~(1 << attack);
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer &= ~(1 << attack);
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand &= ~(1 << attack);
        break;
    }
}

/* Reads the next command of a script: its number into thread->command, its arguments into out. The command
 * tables say how many arguments it has, how many bits each takes (0x80: 4 whole bytes) and which are signed.
 * An argument whose bit is set in the mask before them is the number of a variable (get_var). Returns the new
 * pc. */
u32 script_fetch_command(ScriptThread *thread, s32 *out, GameVars *unused, s32 *vars, u32 *localFlags,
                         u32 *threadFlags)
{
    ScriptThread *stream = thread;
    s16 bits = 8;

    /* no script here (pc 0): nothing is read */
    if (stream->pc != 0)
    {
        u32 mask;

        stream->cmdStart = stream->pc;

        /* the command is one byte: its number */
        stream->command = *(u8 *)stream->pc++;
        u8 count = gGameVars->cmdArgCount[stream->command];

        /* the mask has a bit for each argument that is a variable */
        if (count != 0)
            mask = gScriptReadBits(&stream->pc, &bits, count);

        /* some commands have one more 13-bit argument before the others */
        if (gGameVars->cmdHasExtraArg[stream->command] != 0)
            *out++ = gScriptReadBits(&stream->pc, &bits, 13);

        /* the arguments, each with its width and sign */
        if (count != 0)
        {
            u16 first = gGameVars->cmdFirstArg[stream->command];
            u8 *widths = gGameVars->cmdArgWidth + first;
            u8 *signs = gGameVars->cmdArgSigned + first;

            for (s16 i = 0; i < count; i++)
            {
                if ((*widths & 0x80) == 0)
                {
                    s32 v;

                    v = *out = gScriptReadBits(&stream->pc, &bits, *widths);

                    /* an argument marked as a variable is looked up */
                    if ((1 << i) & mask)
                        *out = get_var(vars, thread->vars, localFlags, threadFlags, v);
                    else if (*signs == 1 && (v & (1 << (*widths - 1))))
                        *out = v | (-1 << *widths);
                }
                else
                {
                    /* a whole 4-byte argument starts at the next byte */
                    if (bits != 8)
                        stream->pc++;

                    *out = *(u8 *)stream->pc++;
                    *out |= *(u8 *)stream->pc++ << 8;
                    *out |= *(u8 *)stream->pc++ << 16;
                    *out |= *(u8 *)stream->pc++ << 24;
                    bits = 8;
                }

                widths++;
                signs++;
                out++;
            }
        }

        /* the bits left in the last byte are skipped */
        if (bits != 8)
            stream->pc++;
    }

    return stream->pc;
}

/* Whether a flag is set: one of the game, of the room (roomFlags), or of a thread, whose flags follow those
 * of the room if threadFlags is NULL. */
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag)
{
    if (flag <= FLAG_LAST)
    {
        /* a flag is one bit: the word is flag / 32, the bit is flag & 31 */
        u32 bit = flag & 0x1F;

        flag = (gGameVars->flags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag -= ROOM_FLAG_FIRST;
        u32 bit = flag & 0x1F;
        flag = (localFlags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= THREAD_FLAG_LAST)
    {
        /* with no thread flags given, the room's flags are used */
        if (threadFlags != NULL)
        {
            flag -= THREAD_FLAG_FIRST;
            u32 bit = flag & 0x1F;
            flag = (threadFlags[flag >> 5] >> bit) & 1;
        }
        else
        {
            flag -= ROOM_FLAG_FIRST;
            u32 bit = flag & 0x1F;
            flag = (localFlags[flag >> 5] >> bit) & 1;
        }
    }
    else
    {
        return 0;
    }

    return flag;
}

/* Sets a flag to the lowest bit of value. */
void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value)
{
    u32 *word;

    /* the word that holds the flag depends on its range: game, room or thread */
    if (flag <= FLAG_LAST)
    {
        word = &gGameVars->flags[flag >> 5];
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag -= ROOM_FLAG_FIRST;
        word = &localFlags[flag >> 5];
    }
    else
    {
        /* a flag beyond all ranges is not set */
        if (flag > THREAD_FLAG_LAST)
            return;

        if (threadFlags != NULL)
        {
            flag -= THREAD_FLAG_FIRST;
            word = &threadFlags[flag >> 5];
        }
        else
        {
            flag -= ROOM_FLAG_FIRST;
            word = &localFlags[flag >> 5];
        }
    }

    u8 bit = flag & 0x1F;
    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* The value of a game variable (8 bits, 8 bits of the room, 16 bits). */
u16 read_var(u16 id)
{
    s32 value;

    if (id <= VAR8_LAST)
    {
        id -= VAR8_FIRST;
        value = gGameVars->vars8[id];
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id -= ROOM_VAR8_FIRST;
        value = gGameVars->roomVars8[id];
    }
    else if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
    }
    else
    {
        value = 0;
    }

    return value;
}

void write_var(u16 id, u16 value)
{
    if (id <= VAR8_LAST)
    {
        id -= VAR8_FIRST;
        gGameVars->vars8[id] = value;
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id -= ROOM_VAR8_FIRST;
        gGameVars->roomVars8[id] = value;
    }
    else if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        gGameVars->vars16[id] = value;
    }
}

/* Allocates the flags and variables of the game, all 0. */
void game_vars_alloc(void)
{
    gGameVars = heap_alloc_block(1, sizeof(GameVars), "ACEV");
    gMemFill(0, gGameVars, sizeof(GameVars));
}

void game_vars_free(void)
{
    heap_free(gGameVars);
    gGameVars = NULL;
}

static s32 get_var(s32 *vars, s32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id)
{
    s32 value;

    if (id <= VAR_GAME_LAST)
        return get_script_var(vars, threadVars, id);

    s16 offset = id - (VAR_GAME_LAST + 1);
    if (offset <= THREAD_FLAG_LAST)
        return test_flag(localFlags, threadFlags, offset);

    if (offset > VAR16_LAST)
        value = 0;
    else
        value = read_var(offset);

    return value;
}

/* Sets a variable of a script command: a script variable, a flag or a game variable. */
void set_var(s32 *vars, s32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, s32 value)
{
    if (id <= VAR_GAME_LAST)
    {
        set_script_var(vars, threadVars, id, value);
        return;
    }

    s16 flagId = id - (VAR_GAME_LAST + 1);
    if (flagId <= THREAD_FLAG_LAST)
    {
        set_flag(localFlags, threadFlags, flagId, value);
        return;
    }

    if (flagId <= VAR16_LAST)
        write_var(flagId, value);
}

s32 get_script_var(s32 *vars, s32 *threadVars, s16 index)
{
    s32 value;

    if (index <= VAR_THREAD_LAST)
        value = threadVars[index];
    else if (index > VAR_SCRIPT_LAST)
        value = gGameVars->words[index - (VAR_SCRIPT_LAST + 1)];
    else
        value = vars[index - (VAR_THREAD_LAST + 1)];

    return value;
}

/* Sets a script variable: one of the thread, of the script or of the game. */
void set_script_var(s32 *vars, s32 *threadVars, s16 index, s32 value)
{
    if (index <= VAR_THREAD_LAST)
        threadVars[index] = value;
    else if (index <= VAR_SCRIPT_LAST)
        vars[index - (VAR_THREAD_LAST + 1)] = value;
    else
        gGameVars->words[index - (VAR_SCRIPT_LAST + 1)] = value;
}

/* Counts a 16-bit game variable up to 0xFFFF and returns it. */
u16 var_count_up(u16 id)
{
    u16 value;

    if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
        if (value < U16_MAX)
            value++;

        gGameVars->vars16[id] = value;
        return value;
    }

    return 0;
}

/* Counts a 16-bit game variable down to 0 and returns it (not used). */
u32 var_count_down(u16 id)
{
    u16 value;

    if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
        if (value != 0)
            value--;

        gGameVars->vars16[id] = value;
        return value;
    }

    return 0;
}

/* Copies the routine that reads the bits of the script commands into the RAM. */
void script_reader_alloc(void)
{
    u32 size;

    gScriptReadBits = heap_alloc_block(0, size = script_read_bits_end - script_read_bits, "MADO");
    CpuCopy16(script_read_bits, gScriptReadBits, size);
}

void script_reader_free(void)
{
    heap_free(gScriptReadBits);
}
