#ifndef GUARD_STRUCT_BIG_OBJ_H
#define GUARD_STRUCT_BIG_OBJ_H

#include "global.h"
#include "struct/group_obj.h"

/* An object with one sprite (obj_init_big, 0x6C bytes), as the time bar uses it. */
struct BigObj
{
    struct GroupObj base;
    u32 unk68;
};

#endif // GUARD_STRUCT_BIG_OBJ_H
