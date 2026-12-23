/* agbcc: -fno-builtin */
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

extern u32 (*gScriptReadBits)(u32 *pc, s16 *bits, u32 count);
extern u8 script_read_bits[];
extern u8 script_read_bits_end[];
extern u8 gHeapTagGameVars[];
extern u8 gHeapTagScriptReader[];

/* The angle of a vector (0x10000: a full turn), counted from 5/16 of a turn. The BIOS takes only 16 bits per
 * part. */
u16 vector_angle(s32 x, s32 y)
{
    s32 absX;
    s32 absY;
    s32 negX;
    s32 negY;

    absX = x;
    if (absX < 0)
    {
        negX = 1;
        absX = -absX;
    }
    else
    {
        negX = 0;
    }
    absY = y;
    if (absY < 0)
    {
        negY = 1;
        absY = -absY;
    }
    else
    {
        negY = 0;
    }
    while (((absX | absY) & 0xFFFF8000) != 0)
    {
        absX >>= 1;
        absY >>= 1;
    }
    if (negX)
        absX = -absX;
    if (negY)
        absY = -absY;
    return arc_tan2(absX, absY) + 0x5000;
}

enum
{
    BROS_ATTACK_JUMP,
    BROS_ATTACK_HAMMER,
    BROS_ATTACK_HAND
};

/* Lets a bro use one of the Bros. Attacks of a kind; not used. */
void bros_attack_enable(s16 index, s16 kind, u16 attack)
{
    struct BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump |= 1 << (s16)attack;
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer |= 1 << (s16)attack;
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand |= 1 << (s16)attack;
        break;
    }
}

/* The opposite of bros_attack_enable; not used. */
void bros_attack_disable(s16 index, s16 kind, u16 attack)
{
    struct BroStats *bro = &gParty->bros[index];

    switch (kind)
    {
    case BROS_ATTACK_JUMP:
        bro->brosJump &= ~(1 << (s16)attack);
        break;
    case BROS_ATTACK_HAMMER:
        bro->brosHammer &= ~(1 << (s16)attack);
        break;
    case BROS_ATTACK_HAND:
        bro->brosHand &= ~(1 << (s16)attack);
        break;
    }
}

/* Reads the next command of a script: its number into thread->command, its arguments into out. The command
 * tables say how many arguments it has, how many bits each takes (0x80: 4 whole bytes) and which are signed.
 * An argument whose bit is set in the mask before them is the number of a variable (get_var). Returns the new
 * pc. */
u32 script_fetch_command(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                         u32 *localFlags, u32 *threadFlags)
{
    struct ScriptThread *stream;
    s16 bits;
    u8 *p;
    u8 op;
    u8 count;
    u32 mask;
    u8 *widths;
    u8 *signs;
    s16 i;
    s32 v;

    stream = thread;
    bits = 8;
    p = (u8 *)stream->pc;
    if (p != NULL)
    {
        stream->cmdStart = (u32)p;
        op = *p;
        stream->command = op;
        stream->pc = (u32)(p + 1);
        count = gGameVars->cmdArgCount[stream->command];
        if (count != 0)
            mask = gScriptReadBits(&stream->pc, &bits, count);
        if (gGameVars->cmdHasExtraArg[stream->command] != 0)
            *out++ = gScriptReadBits(&stream->pc, &bits, 13);
        if (count != 0)
        {
            u16 first = gGameVars->cmdFirstArg[stream->command];

            widths = gGameVars->cmdArgWidth + first;
            signs = gGameVars->cmdArgSigned + first;
            for (i = 0; i < count; i++)
            {
                if ((*widths & 0x80) == 0)
                {
                    v = gScriptReadBits(&stream->pc, &bits, *widths);
                    *out = v;
                    if ((1 << i) & mask)
                        *out = get_var(vars, thread->vars, localFlags, threadFlags, v);
                    else if (*signs == 1 && ((v >> (*widths - 1)) & 1))
                        *out = v | (-1 << *widths);
                }
                else
                {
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
        if (bits != 8)
            stream->pc++;
    }
    return stream->pc;
}

/* Whether a flag is set: one of the game, of the room (roomFlags), or of a thread, whose flags follow those
 * of the room if threadFlags is NULL. */
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag)
{
    u32 bit;

    if (flag <= FLAG_LAST)
    {
        bit = flag & 0x1F;
        flag = (gGameVars->flags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag = flag - ROOM_FLAG_FIRST;
        bit = flag & 0x1F;
        flag = (localFlags[flag >> 5] >> bit) & 1;
    }
    else if (flag <= THREAD_FLAG_LAST)
    {
        if (threadFlags != NULL)
        {
            flag = flag - THREAD_FLAG_FIRST;
            bit = flag & 0x1F;
            flag = (threadFlags[flag >> 5] >> bit) & 1;
        }
        else
        {
            flag = flag - ROOM_FLAG_FIRST;
            bit = flag & 0x1F;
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
    u32 bit;

    if (flag <= FLAG_LAST)
    {
        word = &gGameVars->flags[flag >> 5];
    }
    else if (flag <= ROOM_FLAG_LAST)
    {
        flag = flag - ROOM_FLAG_FIRST;
        word = &localFlags[flag >> 5];
    }
    else
    {
        if (flag > THREAD_FLAG_LAST)
            return;
        if (threadFlags != NULL)
        {
            flag = flag - THREAD_FLAG_FIRST;
            word = &threadFlags[flag >> 5];
        }
        else
        {
            flag = flag - ROOM_FLAG_FIRST;
            word = &localFlags[flag >> 5];
        }
    }
    bit = flag & 0x1F;
    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* The value of a game variable (8 bits, 8 bits of the room, 16 bits). */
u16 read_var(u16 id)
{
    u32 value;

    if (id <= VAR8_LAST)
    {
        id = id - VAR8_FIRST;
        value = gGameVars->vars8[id];
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id = id - ROOM_VAR8_FIRST;
        value = gGameVars->roomVars8[id];
    }
    else if (id <= VAR16_LAST)
    {
        id = id - VAR16_FIRST;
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
        id = id - VAR8_FIRST;
        gGameVars->vars8[id] = value;
    }
    else if (id <= ROOM_VAR8_LAST)
    {
        id = id - ROOM_VAR8_FIRST;
        gGameVars->roomVars8[id] = value;
    }
    else if (id <= VAR16_LAST)
    {
        id = id - VAR16_FIRST;
        gGameVars->vars16[id] = value;
    }
}

void script_reader_free(void)
{
    heap_free(gScriptReadBits);
}

/* Copies the routine that reads the bits of the script commands into the RAM. */
void script_reader_alloc(void)
{
    void **dst = (void **)&gScriptReadBits;
    void *block;
    u32 size;

    size = (u32)script_read_bits_end;
    size -= (u32)script_read_bits;
    block = heap_alloc_block(0, size, gHeapTagScriptReader);
    *dst = block;
    CpuCopy16(script_read_bits, block, size);
}

/* Counts a 16-bit game variable down to 0 and returns it (not used). */
u32 var_count_down(u16 id)
{
    u16 *counter;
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

/* Counts a 16-bit game variable up to 0xFFFF and returns it. */
u16 var_count_up(u16 id)
{
    u16 value;

    if (id <= VAR16_LAST)
    {
        id -= VAR16_FIRST;
        value = gGameVars->vars16[id];
        if (value < 0xFFFF)
            value++;
        gGameVars->vars16[id] = value;
        return value;
    }
    return 0;
}

/* Sets a script variable: one of the thread, of the script or of the game. */
void set_script_var(u32 *vars, u32 *threadVars, s16 index, u32 value)
{
    if (index <= VAR_THREAD_LAST)
        threadVars[index] = value;
    else if (index <= VAR_SCRIPT_LAST)
        vars[index - (VAR_THREAD_LAST + 1)] = value;
    else
        gGameVars->words[index - (VAR_SCRIPT_LAST + 1)] = value;
}

u32 get_script_var(u32 *vars, u32 *threadVars, s16 index)
{
    u32 value;

    if (index <= VAR_THREAD_LAST)
        value = threadVars[index];
    else if (index > VAR_SCRIPT_LAST)
        value = gGameVars->words[index - (VAR_SCRIPT_LAST + 1)];
    else
        value = vars[index - (VAR_THREAD_LAST + 1)];
    return value;
}

/* Sets a variable of a script command: a script variable, a flag or a game variable. */
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value)
{
    s16 flagId;

    if (id <= VAR_GAME_LAST)
    {
        set_script_var(vars, threadVars, id, value);
        return;
    }
    flagId = id - (VAR_GAME_LAST + 1);
    if (flagId <= THREAD_FLAG_LAST)
    {
        set_flag(localFlags, threadFlags, flagId, value);
        return;
    }
    if (flagId <= VAR16_LAST)
        write_var(flagId, value);
}

u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id)
{
    s16 offset;
    u32 value;

    if (id <= VAR_GAME_LAST)
        return get_script_var(vars, threadVars, id);
    offset = id - (VAR_GAME_LAST + 1);
    if (offset <= THREAD_FLAG_LAST)
        return test_flag(localFlags, threadFlags, offset);
    if (offset > VAR16_LAST)
        value = 0;
    else
        value = read_var(offset);
    return value;
}

void game_vars_free(void)
{
    heap_free(gGameVars);
    gGameVars = NULL;
}

/* Allocates the flags and variables of the game, all 0. */
void game_vars_alloc(void)
{
    struct GameVars **dst = &gGameVars;
    u32 size = sizeof(struct GameVars);
    void *block = heap_alloc_block(1, size, gHeapTagGameVars);

    *dst = block;
    MEM_FILL(0, block, size);
}
