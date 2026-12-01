#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 byte11;
    u8 flags;
    u8 filler13[0x21 - 0x13];
    u8 busy;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

struct ActorPoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 high : 5;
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
    struct ActorPart *data;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x54 - 0x50];
    void (*savedState)(struct ActorObj *);
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    s32 childValue;
    u8 filler70[0x74 - 0x70];
    u8 byte74;
    u8 filler75[0x77 - 0x75];
    u8 mode;
    u8 dir;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    u16 progress;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 dhStep;
    s32 ground;
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 spawnLeft;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void obj_list_push_default(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_begin_fall_to_owner_alt(struct ActorObj *obj);
void obj_slot_found_recoil_kids(struct ActorObj *obj);
void obj_pose_active_idle_arrive(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);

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

/*
 * When the pose's event flag (8) is set: spawn object 0x4138 at (-37, -1, +38) pixels from the base,
 * put it at the head of this object's child list and hand it the owner, childValue, the state
 * parameters and spawn count (its target is the spawn point, in pixels). This object then plays
 * action 15 once and waits in obj_pose_active_idle_arrive.
 */
void move_states_obj_pose_active_spawn_child(struct ActorObj *obj)
{
    struct ActorObj *child;

    if (obj->pose->flags & 8)
    {
        child = obj_spawn(obj->data, 0x4138, obj->baseX / 0x100 - 37, obj->baseY / 0x100 - 1,
                          obj->baseH / 0x100 + 38, ((u32)obj->pose->byte11 << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct Flags78Bits *)&child->dir)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        child->state = obj_begin_fall_to_owner_alt;
        child->handler68 = on_arrive;
        child->childValue = obj->childValue;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handler60 = obj_slot_found_recoil_kids;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->spawnLeft = obj->spawnLeft;
        child->targetX = obj->baseX / 0x100 - 37;
        child->targetY = obj->baseY / 0x100 - 1;
        child->targetH = obj->baseH / 0x100 + 38;
        child->byte74 = 0xFF;
        sprite_set_action(child, 0, 0, 0);
        child->timer = 2;
        obj->childValue = 0;
        sprite_set_action(obj, 15, 0, 0);
        ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = obj_pose_active_idle_arrive;
    }
}
