#ifndef GUARD_STRUCT_FIELD_OBJ_CLASS_H
#define GUARD_STRUCT_FIELD_OBJ_CLASS_H

#include "global.h"

struct FieldObj;
struct OamNode;

/* One method of a class: thisOffset is added to the object's address for the call; index is always 0. */
#define OBJ_METHOD(returnType, name, params...) \
    struct                                      \
    {                                           \
        s16 thisOffset;                         \
        s16 index;                              \
        returnType (*fn)(params);               \
    } name

/* The class of a map object (FieldObj.klass): gObjBaseClass and the classes derived from it, which
   replace some of the methods. */
struct FieldObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct FieldObj *self, u32 flags); /* flags bit 0: free its memory too */
    OBJ_METHOD(void, createSprite, struct FieldObj *self, const u16 *ids, const u16 *extras, void *table);
    OBJ_METHOD(void, saveSprite, struct FieldObj *self);
    OBJ_METHOD(void, syncSpriteLink, struct FieldObj *self);
    OBJ_METHOD(void, storePrevious, struct FieldObj *self); /* copies the pose to FieldObj.prev */
    OBJ_METHOD(void, refreshMotion, struct FieldObj *self, u32 force); /* animation for how it moves */
    OBJ_METHOD(void, syncFacing, struct FieldObj *self, u32 force); /* animation record for its facing */
    OBJ_METHOD(void, placeSprite, struct FieldObj *self, s32 camX, s32 camY, struct FieldObj **entries);
    OBJ_METHOD(void, updateCellLevels, struct FieldObj *self);
    OBJ_METHOD(struct OamNode *, emitShadow, struct FieldObj *self, struct OamNode *oam,
               struct FieldObj **entries);
    OBJ_METHOD(void, resetLinks, struct FieldObj *self);
    OBJ_METHOD(void, resolveContacts, struct FieldObj *self, struct FieldObj **entries, s32 count, u32 flag);
    OBJ_METHOD(u32, stepTowardGoal, struct FieldObj *self); /* returns self->tileSides */
    OBJ_METHOD(void, updateLinkPos, struct FieldObj *self, struct FieldObj **entries, u32 cellStep);
    OBJ_METHOD(void, settleOnTiles, struct FieldObj *self, u32 cellStep);
    OBJ_METHOD(void, setMotionMode, struct FieldObj *self, u32 mode);
    OBJ_METHOD(void, stepSequence, struct FieldObj *self);
    OBJ_METHOD(void, setTableIdFlag7, struct FieldObj *self, u32 tableIdx);
    OBJ_METHOD(void, setTableId, struct FieldObj *self, u32 tableIdx);
};

/* Calls a method of the object's class: OBJ_CALL(obj, syncFacing, 1) */
#define OBJ_CALL(obj, method, args...)                                               \
    ({                                                                               \
        struct FieldObj *self_ = (obj);                                              \
        const __typeof__(self_->klass->method) *method_ = &self_->klass->method;     \
        method_->fn((struct FieldObj *)((u8 *)self_ + method_->thisOffset), ##args); \
    })

extern const struct FieldObjClass gObjBaseClass;
extern const struct FieldObjClass gObjDefaultClass;       /* the two bros */
extern const struct FieldObjClass gObjForwardChildClass; /* passes every call on to FieldObj.u.enemy.body */
extern const struct FieldObjClass gObjAttachedChildClass; /* the body of such an object */
extern const struct FieldObjClass gObjStateClass; /* hit blocks */
extern const struct FieldObjClass gObjFlagsClass; /* objects of the scripts */

#endif // GUARD_STRUCT_FIELD_OBJ_CLASS_H
