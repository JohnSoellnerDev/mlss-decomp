/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/child_obj.h"
#include "structs.h"
#include "enemy/enemy_motion.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "text/text_window.h"
#include "struct/sprite.h"
#include "struct/obj_vtable.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/field_obj.h"

/* Constructs an object of class gObjFlagsClass: the base object (obj_init, loading definition def
 * unless it is -1), then clears most of the object flags at 0x20C-0x20F (0x20E bit 2 set) and the
 * 4-bit field unk214_13 (which goes to bits 12-15 of the sprite's unkE). Returns obj. */
u32 obj_init_flags(struct FieldObj *obj, u32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gObjFlagsClass;
    obj->solidToBros = 0;
    obj->stoppedByBros = 0;
    obj->touchable = 0;
    obj->stoppedByObjs = 0;
    obj->solidToObjs = 0;
    obj->stoppedByTiles = 0;
    obj->autoPriority = 0;
    obj->followsFloor = 0;
    obj->shadowKind = 0;
    obj->activeOffscreen = 1;
    obj->interacts = 0;
    obj->depthLayer = 0;
    return (u32)obj;
}

/* Copies the object's position into its sprite (whole pixels from the 8.8 x and y, and the
   sprite's unkE from unk214_13) when visible is set. */
void script_init_obj_sync_sprite_pos(struct FieldObj *obj)
{
    if (obj->visible)
    {
        obj->sprite->x = obj->posX / 0x100;
        obj->sprite->y = obj->posY / 0x100;
        obj->sprite->depth = obj->depthLayer << 12;
    }
}

/* Creates the object's sprite from the sprite ids, anim ids and codes (obj_create_sub), then clears the
 * sprite's two priority fields. */
void script_init_obj_setup_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    struct Sprite *sprite;

    obj_create_sub(obj, spriteIds, animIds, codes);
    sprite = obj->sprite;
    sprite->priority.bits.prio1 = 0;
    sprite->priority.bits.prio0 = 0;
}

/* Empty callback: does nothing. Fills a function slot that needs a no-op. */
void stub_nop_080514BE(void)
{
}

/* Empty no-op: a callback slot that does nothing (same as stub_nop_080514BE). */
void obj_script_slot_nop_1(void)
{
}

/* Empty stub: nothing to do in this step. */
void obj_script_slot_nop_2(void)
{
}

/* Empty stub: nothing to do here. */
void obj_script_slot_nop_3(void)
{
}

/* Empty no-op: does nothing. */
void obj_script_slot_nop_4(void)
{
}

/* Does nothing: an empty placeholder, purpose not yet known. */
void obj_script_slot_nop_5(void)
{
}

/* Wander state: starts a move in a random free direction (wander_to_edge), a random one of the two
 * move distances at +0x130 at a random one of the four speeds at +0x100, faces the object along its
 * velocity (+0x242/+0x244; 0xFF when still), sets walk mode 3 and continues in obj_random_enter. */
void obj_random_pick(u32 owner, struct FieldObj *obj, u32 *state)
{
    u32 dist;
    u8 *speeds;
    u32 distOfs;
    u8 *dists;
    s16 speed;
    u16 heading;
    u16 *vx;
    u16 *vy;
    u16 vxRaw;

    speeds = ((u8 *)obj) + 0x100;
    distOfs = rand_below(2, mt19937_next()) << 1;
    dists = ((u8 *)obj) + 0x130;
    dist = *(u16 *)(dists + distOfs);
    speed = *(s16 *)(speeds + (rand_below(4, mt19937_next()) << 1));
    wander_to_edge(obj, dist, speed);
    vx = (u16 *)(((u8 *)obj) + 0x242);
    vy = (u16 *)(((u8 *)obj) + 0x244);
    vxRaw = *vx;
    if (vxRaw | *vy)
    {
        /* 256-step heading, rounded */
        heading = (angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    obj->heading = heading;
    obj->state = 3;
    *state = (u32)obj_random_enter;
}

/* Walk-mode step: moves the object one frame. Once its walk ends (moving is 0), it either enters zone
 * mode 4 when it overlaps a zone, or picks a random wait from the table at +0x128, stores it in the wait
 * timer at +0x1D2, and hands over to tick_store, which counts the wait down and then calls obj_random_pick. */
void obj_random_enter(struct Room *owner, struct FieldObj *obj, u32 *state)
{
    u8 moving;
    u32 ofs;
    u16 *waitTimes;
    u16 wait;

    moving = step_pos_xy_c(obj);
    if (zone_overlap_code(owner, obj, 0) != 0)
    {
        obj->state = 4;
    }
    else if (moving == 0)
    {
        ofs = rand_below(4, mt19937_next()) * 2;
        waitTimes = (u16 *)(((u8 *)obj) + 0x128);
        wait = *(u16 *)((u8 *)waitTimes + ofs);
        obj->ai.waitTimer = wait;
        obj->speedY = moving;
        obj->speedX = moving;
        *state = (u32)tick_store;
        *(u32 *)((u8 *)state + 0xC) = (u32)obj_random_pick;
    }
}

/* Resets the object's record fields, then installs its two hooks: hook198 calls obj_call_hook_1a0,
 * and hook1A0 is the random-wait state obj_random_pick. */
void obj_bind_callbacks(u32 owner, struct FieldObj *obj)
{
    reset_record_fields(obj);
    obj->ai.state = obj_call_hook_1a0;
    obj->ai.handler[0] = obj_random_pick;
}

/* Entry point that binds the object's hooks: forwards to obj_bind_callbacks. */
void obj_bind_callbacks_entry(u32 owner, u8 *obj)
{
    obj_bind_callbacks(owner, (struct FieldObj *)obj);
}

/* Runs the state handler stored at hook1A0 of obj (the slot at +0x1A0), passing arg, obj and the slot's
 * address. */
void obj_call_hook_1a0(u32 arg, u8 *obj)
{
    u8 *slot = obj + 0x1A0;
    void (*handler)(u32, u8 *, u8 *) = *(void (**)(u32, u8 *, u8 *))slot;

    handler(arg, obj, slot);
}
