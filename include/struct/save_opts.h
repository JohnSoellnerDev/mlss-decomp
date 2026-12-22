#ifndef GUARD_STRUCT_SAVE_OPTS_H
#define GUARD_STRUCT_SAVE_OPTS_H

#include "global.h"

/* Byte 8 of the EEPROM save image (gSaveImageBuf): language and option bits. */
struct SaveOpts
{
    u8 lang : 3; /* gSys.lang8C0 */
    u8 easySleep : 1;
    u8 rumble : 1;
    u8 autoSleep : 1;
    u8 rest : 2;
    u8 data[6];
    u8 sum; /* low byte of the sum of bytes 8-14 */
};

#endif // GUARD_STRUCT_SAVE_OPTS_H
