#ifndef GUARD_STRUCT_SEQ_BITS_H
#define GUARD_STRUCT_SEQ_BITS_H

#include "global.h"

/* The u16 at LedgeObj.seqLo212: dir is the link sequence's state (0 off, 1 backward, else forward). */
struct SeqBits
{
    u16 lo : 7;
    u16 dir : 2;
    u16 rest : 7;
};

#endif // GUARD_STRUCT_SEQ_BITS_H
