#ifndef GUARD_STACK_ARG_H
#define GUARD_STACK_ARG_H

#include "global.h"

/* Byte arguments the original passes in memory as a byte (strb), not promoted to int. Callers
 * pass a u8 value; the callee reads `.value`. Both are transparent unions, so they are passed
 * like their first member:
 * - ByteArg: a u8, so a stack slot gets its value first and then the slot address.
 * - SlotFlagArg: a BLKmode one-byte aggregate, built straight in its stack slot (slot address
 *   first, then the value), as map_tile_heights's `withSlopes` is (see src/minigame/slot_hud.c). */
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));

typedef union __attribute__((packed))
{
    u8 value;
} ByteArg __attribute__((transparent_union));

typedef union __attribute__((packed))
{
    struct SlotFlag flag;
    u8 value;
} SlotFlagArg __attribute__((transparent_union));

/* A halfword stack argument: callers pass an int (stored as a word), the callee reads the low
 * halfword `.value` straight from the stack slot (ldrh) instead of narrowing a copy. */
typedef union
{
    s32 word;
    u16 value;
} HalfArg __attribute__((transparent_union));

#endif // GUARD_STACK_ARG_H
