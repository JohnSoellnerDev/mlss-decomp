#ifndef GUARD_STRUCT_OBJ_WITH_STATE_H
#define GUARD_STRUCT_OBJ_WITH_STATE_H

#include "global.h"

struct ObjWithState
{
    void *head;
    struct ObjState *state;
};

#endif // GUARD_STRUCT_OBJ_WITH_STATE_H
