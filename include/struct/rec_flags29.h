#ifndef GUARD_STRUCT_REC_FLAGS29_H
#define GUARD_STRUCT_REC_FLAGS29_H

#include "global.h"

/* RecObj.flags29 as bits: 5 keeps the record's graphics unpacked, 6 marks it loaded */
struct RecFlags29
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
    u8 filler1[0x29 - 0x1];
    u8 lo5 : 5;
    u8 keep : 1;
    u8 loaded : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_REC_FLAGS29_H
