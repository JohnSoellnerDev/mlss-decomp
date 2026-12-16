#ifndef GUARD_STRUCT_SAVE_OPTS_H
#define GUARD_STRUCT_SAVE_OPTS_H

#include "global.h"

/* Byte 8 of the EEPROM save image (gUnk_03000FFC): language and option bits. */
struct SaveOpts
{
    u8 lang : 3; /* gSys.lang8C0 */
    u8 opt0 : 1; /* gSys.optA */
    u8 opt1 : 1; /* gSys.optB */
    u8 opt2 : 1;
    u8 rest : 2;
    u8 data[6];
    u8 sum; /* low byte of the sum of bytes 8-14 */
};

#endif // GUARD_STRUCT_SAVE_OPTS_H
