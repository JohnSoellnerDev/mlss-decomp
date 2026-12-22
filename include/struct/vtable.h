#ifndef GUARD_STRUCT_VTABLE_H
#define GUARD_STRUCT_VTABLE_H

#include "global.h"

/* A slot of the table at Enemy.methods: the function and the offset to add to the object. */
struct VtSlot
{
    s16 offset;
    u8 filler2[0x4 - 0x2];
    void (*fn)();
};

/* Class table entry: an adjustment for `this` and the method. */
struct VtEntry
{
    s16 off;
    s16 index;
    void (*fn)(void *, u32);
};

struct VtEntry;

struct ObjVtable
{
    u8 filler0[0x8 - 0x0];
    struct VtSlot slot8;
    struct VtSlot slot10;
    struct VtSlot slot18;
    s16 thisOffset;
    u8 filler22[0x24 - 0x22];
    void (*update)(void *);
    struct VtSlot slot28;
    struct VtSlot slot30;
    u8 filler38[0x40 - 0x38];
    struct VtSlot slot40;
    struct VtSlot slot48;
    struct VtSlot slot50;
    struct VtSlot slot58;
    struct VtSlot slot60;
    struct VtSlot slot68;
    struct VtSlot slot70;
    u8 filler78[0x80 - 0x78];
    struct VtEntry e80;
    struct VtSlot slot88;
};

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

/* An object of the root class (gClassEa88): nothing but its class pointer. */
struct BaseObj
{
    const struct BaseObjClass *klass;
};

/* An enemy behaviour handler. */
typedef void (*EnemyFn)();

#endif // GUARD_STRUCT_VTABLE_H
