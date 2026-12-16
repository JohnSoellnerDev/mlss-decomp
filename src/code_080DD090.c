#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void obj_list_push_default(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void obj_begin_fall_to_owner_alt(struct ActorObj *obj);
void obj_slot_found_recoil_kids(struct ActorObj *obj);
void obj_pose_active_idle_arrive(struct ActorObj *obj);
void on_arrive(struct ActorObj *obj);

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
        child = obj_spawn(obj->part, 0x4138, obj->baseX / 0x100 - 37, obj->baseY / 0x100 - 1,
                          obj->baseH / 0x100 + 38, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct Flags78Bits *)&child->dir)->kind = 1;
        ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        child->state = obj_begin_fall_to_owner_alt;
        child->handler68 = on_arrive;
        child->unk6C = obj->unk6C;
        child->owner = obj->owner;
        obj_list_push_default(child);
        child->handler60 = obj_slot_found_recoil_kids;
        child->param9C = obj->param9C;
        child->paramA0 = obj->paramA0;
        child->paramA4 = obj->paramA4;
        child->paramA8 = obj->paramA8;
        child->targetX = obj->baseX / 0x100 - 37;
        child->targetY = obj->baseY / 0x100 - 1;
        child->targetH = obj->baseH / 0x100 + 38;
        child->byte74 = 0xFF;
        sprite_set_action(child, 0, 0, 0);
        child->timer = 2;
        obj->unk6C = 0;
        sprite_set_action(obj, 15, 0, 0);
        ((struct ActorPoseFlagBits *)&obj->pose->flags)->mode = 1;
        obj->state = obj_pose_active_idle_arrive;
    }
}
