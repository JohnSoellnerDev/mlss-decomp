#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor.h"
#include "struct/pose.h"

struct Rec
{
    u8 filler0[0x18];
    s32 x;
    s32 y;
    s32 h;
    u8 filler24[0x40 - 0x24];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler4C[0x7E - 0x4C];
    u8 flags7E;
    u8 filler7F[0x81 - 0x7F];
    u8 flags81;
    u8 filler82[0xD8 - 0x82];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    struct Frame *frame;
    u8 fillerE8[0xEC - 0xE8];
    s16 slot;
};

s32 move_step(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
void on_arrive(struct Actor *obj);
void snap_to_target(struct Actor *obj);

/*
 * Places the object at its base plus its offset (dx, dy, dh) and compares the squared distances (in 1/16
 * units, so they don't overflow) from there and from the base to the owner's target. Unless the offset
 * position is the closer one, it sets a new offset heading from the base to its own record's target at
 * speed 0x500 and goes on to snap_to_target.
 */
void approach_target(struct Actor *obj)
{
    struct Actor *owner;
    struct Rec *ownerRec;
    s16 *dxPtr;
    s16 *dyPtr;
    s16 *dhPtr;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 x;
    s32 y;
    s32 h;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    owner = obj->owner;
    dxPtr = &obj->dx;
    x = *dxPtr + obj->baseX;
    obj->posY = x;
    dyPtr = &obj->dy;
    y = obj->baseY + *dyPtr;
    obj->posZ = y;
    dhPtr = &obj->dh;
    h = obj->baseH + *dhPtr;
    obj->h = h;

    ownerRec = (struct Rec *)owner->data;
    targetX = ownerRec->targetX;
    posDX = (x - targetX) / 0x10;
    targetY = ownerRec->targetY;
    posDY = (y - targetY) / 0x10;
    targetH = ownerRec->targetH;
    posDH = (h - targetH) / 0x10;
    baseDX = (obj->baseX - targetX) / 0x10;
    baseDY = (obj->baseY - targetY) / 0x10;
    baseDH = (obj->baseH - targetH) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        struct Rec *rec = (struct Rec *)obj->data;

        move_step(dxPtr, dyPtr, dhPtr, rec->targetX - obj->baseX, rec->targetY - obj->baseY, rec->targetH - obj->baseH, 0x500);
        obj->state = snap_to_target;
    }
}

/*
 * State after approach_target: places the object at its base plus its offset (dx, dy, dh), then
 * compares the squared distances (in 1/16 units, so they don't overflow) from its record's position
 * and from the record's base to the record's target. Once the position is no longer the closer one
 * (the target is reached or overshot), the object is put on the target and on_arrive runs.
 */
void snap_to_target(struct Actor *obj)
{
    struct Rec *rec;
    s32 targetX;
    s32 *targetY;
    s32 *targetH;
    s32 posDX;
    s32 posDY;
    s32 posDH;
    s32 baseDX;
    s32 baseDY;
    s32 baseDH;
    s32 posDistSq;
    s32 baseDistSq;
    s32 closer;

    rec = (struct Rec *)obj->data;
    obj->posY = obj->baseX + obj->dx;
    obj->posZ = obj->baseY + obj->dy;
    obj->h = obj->baseH + obj->dh;

    posDX = (rec->x - rec->targetX) / 0x10;
    targetX = rec->targetX;
    targetY = &rec->targetY;
    posDY = (rec->y - *targetY) / 0x10;
    targetH = &rec->targetH;
    posDH = (rec->h - *targetH) / 0x10;
    baseDX = (rec->baseX - targetX) / 0x10;
    baseDY = (rec->baseY - *targetY) / 0x10;
    baseDH = (rec->baseH - *targetH) / 0x10;

    closer = 0;
    posDistSq = posDX * posDX + posDY * posDY + posDH * posDH;
    baseDistSq = baseDX * baseDX + baseDY * baseDY + baseDH * baseDH;
    if (posDistSq < baseDistSq)
        closer = 1;
    if (!closer)
    {
        obj->posY = targetX;
        obj->posZ = *targetY;
        obj->h = *targetH;
        on_arrive(obj);
    }
}
