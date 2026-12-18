#ifndef GUARD_STRUCT_FIELD_DATA_H
#define GUARD_STRUCT_FIELD_DATA_H

#include "global.h"

/* A field object's class (FieldObj.data, gObjBaseClass and the classes built on it): each method
 * is called with the object pointer plus the offset stored in front of it. */
struct FieldData
{
    u8 filler0[0x38];
    s16 unk38;
    u8 filler3A[0x2];
    void (*callback)(u8 *, u32);
    u8 filler40[0x78 - 0x40];
    s16 unk78;
    u8 filler7A[0x2];
    void (*callbackA)(u8 *, u32);
};

#endif // GUARD_STRUCT_FIELD_DATA_H
