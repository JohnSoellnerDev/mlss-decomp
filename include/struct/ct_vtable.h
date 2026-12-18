#ifndef GUARD_STRUCT_CT_VTABLE_H
#define GUARD_STRUCT_CT_VTABLE_H

#include "global.h"
#include "struct/ct_list_method.h"
#include "struct/ct_method.h"

struct CtVtable
{
    u8 filler0[0x60 - 0x0];
    struct CtListMethod list60;
    struct CtMethod step68;
};

#endif // GUARD_STRUCT_CT_VTABLE_H
