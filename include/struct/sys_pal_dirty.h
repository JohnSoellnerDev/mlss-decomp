#ifndef GUARD_STRUCT_SYS_PAL_DIRTY_H
#define GUARD_STRUCT_SYS_PAL_DIRTY_H

#include "global.h"

/* gSys: the BG palette rows to upload (u16 at 2) and the mode flags at 0x888 */
struct SysPalDirty
{
    u8 filler0[0x2 - 0x0];
    u16 bgPalDirty;
};

#endif // GUARD_STRUCT_SYS_PAL_DIRTY_H
