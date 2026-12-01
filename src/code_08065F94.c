#include "global.h"

struct ActorPose
{
    u8 filler0[0x0C];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 cmd20;
};

struct ActorPart
{
    u8 filler0[0xB4];
    u8 flagB4;
    u8 fillerB5[0xBA - 0xB5];
    s16 valueBA;
    u8 fillerBC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 unkF6;
    u8 filler3[0x11E - 0xF8];
    u16 unk11E;
};

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x54 - 0x50];
    void (*handler54)(struct ActorObj *);
    s32 (*handler58)(struct ActorObj *, u32);
    s32 (*handler5C)(struct ActorObj *, s32, s32);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 byte75;
    u8 filler76;
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;  // arc moves (obj_lift_step_finish): height curve, < 0
    s32 paramA0;  // arc length in frames
    s32 paramA4;  // X distance to travel (8.8)
    s32 paramA8;  // Y distance to travel (8.8)
    u16 timer;    // frames into the arc
    s16 dx;       // arc start, pixels
    s16 dy;
    s16 dh;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

// The child takes over the kind and two flag bits of its parent.
static inline void obj_child_flags(struct ActorObj *obj, struct ActorObj *child, u32 kind)
{
    ((struct Flags78Bits *)&child->dir)->kind = kind >> 5;
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
}

struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_list_push_default(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);
void obj_lift_step_finish(struct ActorObj *obj);
u32 obj_lookup_slot_or_finish(struct ActorObj *obj);

/* Spawns object 0x40A4 just above this one and throws it in an arc to the owner's target X: the arc
   lasts one frame per 2 pixels of distance and peaks 0x3000 (48 pixels) above its start. The child
   shares the link and owner, and lands in obj_lift_step_finish. */
void obj_spawn_linked_child(struct ActorObj *obj)
{
    struct ActorObj *child;
    struct ActorObj *walk;
    s32 offsetX;
    s32 rounded;
    s32 frames;
    s32 halfFrames;
    s32 curve;

    child = obj_spawn(obj->part, 0x40A4, obj->baseX / 0x100, obj->baseY / 0x100 + 2,
                      obj->baseH / 0x100 + 0x20, ((u32)obj->pose->unk11 << 25) >> 31, 1);
    /* walks to the end of the child list (the result is unused) */
    walk = obj->child;
    if (walk != NULL)
    {
        do
        {
            walk = walk->child;
        } while (walk != NULL);
    }
    obj_child_flags(obj, child, 0x20);
    child->handler68 = on_arrive;
    child->link = obj->link;
    child->owner = obj->owner;
    obj_list_push_default(child);
    child->handler60 = (s32 (*)(struct ActorObj *))obj_lookup_slot_or_finish;
    child->byte74 = obj->byte74;
    child->targetX = obj->owner->part->targetX;
    child->dx = child->baseX / 0x100;
    child->dh = child->baseH / 0x100;
    offsetX = ((s32)child->dx << 8) - child->targetX;
    rounded = offsetX;
    if (offsetX < 0)
    {
        rounded = offsetX + 0x1FF;
    }
    frames = rounded >> 9;
    halfFrames = (frames + (s32)((u32)rounded >> 31)) >> 1;
    curve = 0x3000 / (halfFrames * halfFrames);
    if (curve == 1)
    {
        curve = 2;
    }
    child->param9C = -curve;
    child->paramA0 = frames;
    child->paramA4 = -offsetX;
    child->timer = 0;
    child->state = obj_lift_step_finish;
}
