#ifndef GUARD_STRUCT_STATUS_OBJ_REC_H
#define GUARD_STRUCT_STATUS_OBJ_REC_H

#include "global.h"

/* One sprite of the status screen (gRomObjRecords). */
struct StatusObjRec
{
    u16 id;
    u16 withSize;
    u16 record;
    u8 prio;
    u8 filler7;
    u16 attrE;
    u16 shift; /* the sprite's shift14 is shifted left by it when its command runs (read as u16 word 5) */
};

#endif // GUARD_STRUCT_STATUS_OBJ_REC_H
