#ifndef GUARD_STRUCT_ENT_CLASS_H
#define GUARD_STRUCT_ENT_CLASS_H

#include "global.h"
#include "struct/ent_desc10.h"
#include "struct/ent_desc.h"
#include "struct/ent_desc1.h"
#include "struct/ent_desc3.h"

struct EntClass
{
    u8 filler0[0x10 - 0x0];
    struct EntDesc10 desc10;
    u8 filler18[0x60 - 0x18];
    struct EntDesc desc;
    struct EntDesc1 desc68;
    struct EntDesc3 desc70;
};

#endif // GUARD_STRUCT_ENT_CLASS_H
