#ifndef GUARD_STRUCT_OBJ_MOVE_WORD_H
#define GUARD_STRUCT_OBJ_MOVE_WORD_H

#include "global.h"

struct ObjMoveWord
{
    u32 lo15 : 15;
    u32 mv : 3;
    u32 rest : 14;
};

#endif // GUARD_STRUCT_OBJ_MOVE_WORD_H
