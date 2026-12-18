#ifndef GUARD_STRUCT_BASE_OBJ_H
#define GUARD_STRUCT_BASE_OBJ_H

#include "global.h"

struct VtEntry;

/* An object of the root class (gClassEa88): nothing but its class pointer. Every class object
 * starts with it; obj_set_class_ea88 is its destructor. */
struct BaseObj
{
    struct VtEntry *vtable; // entry 1 (+0x08) is the destructor
};

#endif // GUARD_STRUCT_BASE_OBJ_H
