#ifndef GUARD_STRUCT_WORK_H
#define GUARD_STRUCT_WORK_H

#include "global.h"

struct ResultOwner;

/* gWorkBuf: the status icons of the result screen (World.statusCount of them), as in menu/result_screen.c */
struct Work
{
    u8 filler0[0x8E4A - 0x0];
    u8 statusValue[4];
    u16 statusIcons[4]; /* kind << 7 | index, sorted */
    u8 filler8E56[0x8E58 - 0x8E56];
    void (*savedState)(struct ResultOwner *);
};

#endif // GUARD_STRUCT_WORK_H
