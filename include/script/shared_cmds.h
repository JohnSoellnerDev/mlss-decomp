#ifndef GUARD_SCRIPT_SHARED_CMDS_H
#define GUARD_SCRIPT_SHARED_CMDS_H

#include "global.h"

struct Emotes;
struct ScriptThread;
struct Sprite;
struct TextLayer;

struct CaseCmd
{
    u8 op; /* enum CompareOp */
    u8 filler1[3];
    s32 value;
    s32 pc;
};

struct BranchIfCmd
{
    u8 op; /* enum CompareOp */
    u8 filler1[3];
    s32 a;
    s32 b;
    s32 expect; /* jumps if the comparison is this */
    s32 pc;
};

struct SetVarKeysCmd
{
    s16 var;
    u8 filler2[2];
    u16 which; /* 0: just pressed, 1: held */
};

/* Commands that store something in a variable */
struct VarCmd
{
    s16 var;
    u8 filler2[2];
    s32 arg;
};

/* Arguments of the commands that open a text box (text_box_open) */
struct TextBoxCmd
{
    u8 slot;
    u8 filler1[3];
    s16 x;
    u8 filler6[2];
    s16 y;

    s32 size; /* width << 8 | height, or its index in gTextBoxHeights */
    u16 a6;
    u8 filler12[2];
    s32 style;
    u8 sound;
    u8 filler19[3];
    u8 **langTable;
};

struct BranchIfKeysCmd
{
    s32 flags; /* bit 0: jumps if the keys don't match, 1: the held keys instead of the pressed ones */
    s32 kind;  /* 0: none of `keys`, 1: all others */
    s32 keys;
    s32 pc;
};

struct SetVarCmd
{
    s16 var;
    u8 filler2[2];
    s32 op;
    s32 value;
    s32 operand;
};

/* Arguments of ScriptCommands::cmd_loop_next: the end of a loop */
struct LoopNextCmd
{
    s32 mode; /* bits 0-2: enum LoopStep, bits 3-4: LOOP_END_* */
    u8 op;    /* enum CompareOp */
    u8 filler5[3];
    s32 limit;
    s32 loopPc;
};

u32 cmd_none(void);
u32 cmd_none_2(void);

u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextBoxCmd *cmd);

#endif /* GUARD_SCRIPT_SHARED_CMDS_H */
