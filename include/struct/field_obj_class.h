#ifndef GUARD_STRUCT_FIELD_OBJ_CLASS_H
#define GUARD_STRUCT_FIELD_OBJ_CLASS_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct OamNode;

/* The sides of an object (FieldObj.objSides, tileSides) */
typedef enum
{
    OBJ_SIDE_NONE,
    OBJ_SIDE_UP = 1,
    OBJ_SIDE_RIGHT = 2,
    OBJ_SIDE_DOWN = 4,
    OBJ_SIDE_LEFT = 8,
    OBJ_SIDES_X = OBJ_SIDE_RIGHT | OBJ_SIDE_LEFT,
    OBJ_SIDES_Y = OBJ_SIDE_UP | OBJ_SIDE_DOWN
} __attribute__((packed)) ObjSides;

/* The class of a map object (FieldObj.klass): gObjBaseClass and the classes derived from it, which
   replace some of the methods. */
struct FieldObjClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct FieldObj *self, u32 flags); /* flags bit 0: free its memory too */
    OBJ_METHOD(void, createSprite, struct FieldObj *self, const u16 *ids, const u16 *extras, void *table);
    OBJ_METHOD(void, saveSprite, struct FieldObj *self);
    OBJ_METHOD(void, showSprite, struct FieldObj *self);
    OBJ_METHOD(void, storePrevious, struct FieldObj *self); /* copies the pose to FieldObj.prev */

    OBJ_METHOD(void, refreshMotion, struct FieldObj *self, u32 force); /* animation for how it moves */
    OBJ_METHOD(void, syncFacing, struct FieldObj *self, u32 force);    /* animation record for its facing */
    OBJ_METHOD(void, placeSprite, struct FieldObj *self, s32 camX, s32 camY, struct FieldObj **entries);
    OBJ_METHOD(void, updatePriority, struct FieldObj *self);
    OBJ_METHOD(struct OamNode *, emitShadow, struct FieldObj *self, struct OamNode *oam,
               struct FieldObj **entries);

    OBJ_METHOD(void, clearContacts, struct FieldObj *self);
    OBJ_METHOD(void, resolveContacts, struct FieldObj *self, struct FieldObj **entries, s32 count, u32 flag);
    OBJ_METHOD(ObjSides, stopAtTiles, struct FieldObj *self); /* returns self->tileSides */
    OBJ_METHOD(void, updateDepth, struct FieldObj *self, struct FieldObj **entries, u32 cellStep);
    OBJ_METHOD(void, settleOnTiles, struct FieldObj *self, u32 cellStep);
    OBJ_METHOD(void, startBlink, struct FieldObj *self, u32 mode);
    OBJ_METHOD(void, stepBlink, struct FieldObj *self);
    OBJ_METHOD(void, overrideTableSprite, struct FieldObj *self, u32 tableIdx);
    OBJ_METHOD(void, setTableSprite, struct FieldObj *self, u32 tableIdx);
};

extern const struct FieldObjClass gObjBaseClass;
extern const struct FieldObjClass gBroClass;        /* the two bros */
extern const struct FieldObjClass gEnemyClass;      /* passes every call on to FieldObj.u.enemy.body */
extern const struct FieldObjClass gEnemyBodyClass;  /* the body of such an object */
extern const struct FieldObjClass gBlockClass;      /* hit blocks */
extern const struct FieldObjClass gOverlayObjClass; /* objects of the scripts */

#endif /* GUARD_STRUCT_FIELD_OBJ_CLASS_H */
