#ifndef GUARD_STRUCT_VTABLE_H
#define GUARD_STRUCT_VTABLE_H

#include "global.h"

/* One method of a class: thisOffset is added to the object's address for the call; index is always 0. */
#define OBJ_METHOD(returnType, name, params...) \
    struct                                      \
    {                                           \
        s16 thisOffset;                         \
        s16 index;                              \
        returnType (*fn)(params);               \
    } name

/* Calls a method of the object's class (its member klass): OBJ_CALL(obj, syncFacing, 1) */
#define OBJ_CALL(obj, method, args...)                                           \
    ({                                                                           \
        __typeof__(*(obj)) *self_ = (obj);                                       \
        const __typeof__(self_->klass->method) *method_ = &self_->klass->method; \
        method_->fn((void *)((u8 *)self_ + method_->thisOffset), ##args);        \
    })

struct BaseObj;

struct BaseObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct BaseObj *self, u32 flags); /* flags bit 0: free its memory too */
};

/* An object of the root class (gBaseObjClass): nothing but its class pointer. */
struct BaseObj
{
    const struct BaseObjClass *klass;
};

/* An enemy behaviour handler. */
typedef void (*EnemyFn)();

#endif // GUARD_STRUCT_VTABLE_H
