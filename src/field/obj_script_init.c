/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/child_obj.h"
#include "struct/word20_c.h"
#include "structs.h"
#include "enemy/enemy_motion.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "text/text_window.h"

struct ObjVtable
{
    u8 filler0[8];
    struct VtSlot slot8;
    struct VtSlot slot10;
    struct VtSlot slot18;
    s16 thisOffset;
    u16 filler22;
    void (*update)(void *);
    struct VtSlot slot28;
    struct VtSlot slot30;
    u8 filler38[8];
    struct VtSlot slot40;
    struct VtSlot slot48;
    struct VtSlot slot50;
    struct VtSlot slot58;
    struct VtSlot slot60;
    struct VtSlot slot68;
    struct VtSlot slot70;
    u8 filler78[0x10];
    struct VtSlot slot88;
};

struct SpriteObj
{
    s16 posX;
    s16 posY;
    u8 filler4[0xA];
    u16 unkE;
    u8 filler10[0x1F - 0x10];
    u8 flags1F;
};

struct MainObj
{
    u8 filler0[0x0C];
    s32 x; /* 8.8 fixed point; the sprite's posX is whole pixels */
    s32 y; /* 8.8 fixed point; the sprite's posY is whole pixels */
    u8 filler14[0x20F - 0x14];
    u8 flags20F; /* bit 1: the sprite follows x and y */
    u8 filler210[0x214 - 0x210];
    u32 unk214_0 : 13;
    u32 unk214_13 : 4;
    u32 unk214_17 : 15;
    u8 filler218[0x23D - 0x218];
    u8 unk23D;
    u8 filler23E[0x294 - 0x23E];
    struct SpriteObj *sprite;
};

struct HookObj
{
    u8 filler0[0x198];
    void (*hook198)();
    u8 filler19C[4];
    void (*hook1A0)();
};
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
extern const u8 gObjFlagsClass[];

/* Constructs an object of class gObjFlagsClass: the base object (obj_init, loading definition def
 * unless it is -1), then clears most of the object flags at 0x20C-0x20F (0x20E bit 2 set) and the
 * 4-bit field unk214_13 (which goes to bits 12-15 of the sprite's unkE). Returns obj. */
u32 obj_init_flags(u8 *obj, u32 def, u32 index)
{
    obj_init((struct FieldObj *)obj, def, index);
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjFlagsClass;
    ((struct Bits8 *)(obj + 0x20C))->b5 = 0;
    ((struct Bits8 *)(obj + 0x20C))->b6 = 0;
    ((struct Bits8 *)(obj + 0x20C))->b7 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b0 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b1 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b3 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b4 = 0;
    ((struct Bits8 *)(obj + 0x20D))->b6 = 0;
    ((struct Word20C *)(obj + 0x20C))->mv = 0;
    ((struct Bits8 *)(obj + 0x20E))->b2 = 1;
    ((struct Bits8 *)(obj + 0x20F))->b0 = 0;
    ((struct MainObj *)obj)->unk214_13 = 0;
    return (u32)obj;
}

/* Copies the object's position into its sprite (whole pixels from the 8.8 x and y, and the
   sprite's unkE from unk214_13) when flags20F bit 1 is set. */
void script_init_obj_sync_sprite_pos(u8 *obj)
{
    if (((struct MainObj *)obj)->flags20F & 2)
    {
        ((struct MainObj *)obj)->sprite->posX = ((struct MainObj *)obj)->x / 0x100;
        ((struct MainObj *)obj)->sprite->posY = ((struct MainObj *)obj)->y / 0x100;
        ((struct MainObj *)obj)->sprite->unkE = ((struct MainObj *)obj)->unk214_13 << 12;
    }
}

/* Creates the object's sprite from the sprite ids, anim ids and codes (obj_create_sub), then clears the sprite's two priority fields. */
void script_init_obj_setup_sprite(u8 *obj, u32 spriteIds, u32 animIds, u32 codes)
{
    struct SpriteObj *sprite;

    obj_create_sub((struct FieldObj *)obj, (const u16 *)spriteIds, (const u16 *)animIds, (void *)codes);
    sprite = ((struct MainObj *)obj)->sprite;
    ((struct Lo4Bits *)&sprite->flags1F)->b23 = 0;
    ((struct Lo4Bits *)&sprite->flags1F)->lo2 = 0;
}

/* Empty callback: does nothing. Fills a function slot that needs a no-op. */
void stub_nop_080514BE(void)
{
}

/* Empty no-op: a callback slot that does nothing (same as stub_nop_080514BE). */
void sub_080514C4(void)
{
}

/* Empty stub: nothing to do in this step. */
void sub_080514C8(void)
{
}

/* Empty stub: nothing to do here. */
void sub_080514CC(void)
{
}

/* Empty no-op: does nothing. */
void sub_080514D0(void)
{
}

/* Does nothing: an empty placeholder, purpose not yet known. */
void sub_080514D4(void)
{
}

/* Wander state: starts a move in a random free direction (wander_to_edge), a random one of the two
 * move distances at +0x130 at a random one of the four speeds at +0x100, faces the object along its
 * velocity (+0x242/+0x244; 0xFF when still), sets walk mode 3 and continues in obj_random_enter. */
void obj_random_pick(u32 owner, u8 *obj, u32 *state)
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

    speeds = obj + 0x100;
    distOfs = rand_below(2, mt19937_next()) << 1;
    dists = obj + 0x130;
    dist = *(u16 *)(dists + distOfs);
    speed = *(s16 *)(speeds + (rand_below(4, mt19937_next()) << 1));
    wander_to_edge((struct Obj *)obj, dist, speed);
    vx = (u16 *)(obj + 0x242);
    vy = (u16 *)(obj + 0x244);
    vxRaw = *vx;
    if (vxRaw | *vy)
    {
        /* 256-step heading, rounded */
        heading = ((u16)angle_of_vector16(*(s16 *)(obj + 0x242), *(s16 *)(obj + 0x244)) + 0x10) >> 8;
    }
    else
    {
        heading = 0xFF;
    }
    obj[2] = heading;
    ((struct Mode3 *)(obj + 0x214))->mode = 3;
    *state = (u32)obj_random_enter;
}

/* Walk-mode step: moves the object one frame. Once its walk ends (moving is 0), it either enters zone
 * mode 4 when it overlaps a zone, or picks a random wait from the table at +0x128, stores it in the wait
 * timer at +0x1D2, and hands over to tick_store, which counts the wait down and then calls obj_random_pick. */
void obj_random_enter(u32 owner, u8 *obj, u32 *state)
{
    u8 moving;
    u32 ofs;
    u16 *waitTimes;
    u16 wait;

    moving = step_pos_xy_c((struct Obj *)obj);
    if ((u8)zone_overlap_code((struct Obj *)owner, (struct Obj *)obj, 0) != 0)
    {
        ((struct Mode3 *)(obj + 0x214))->mode = 4;
    }
    else if (moving == 0)
    {
        ofs = rand_below(4, mt19937_next()) * 2;
        waitTimes = (u16 *)(obj + 0x128);
        wait = *(u16 *)((u8 *)waitTimes + ofs);
        *(u16 *)(obj + 0x1D2) = wait;
        *(u16 *)(obj + 0x244) = moving;
        *(u16 *)(obj + 0x242) = moving;
        *state = (u32)tick_store;
        *(u32 *)((u8 *)state + 0xC) = (u32)obj_random_pick;
    }
}

/* Resets the object's record fields, then installs its two hooks: hook198 calls obj_call_hook_1a0,
 * and hook1A0 is the random-wait state obj_random_pick. */
void obj_bind_callbacks(u32 owner, u8 *obj)
{
    reset_record_fields((struct Enemy *)obj);
    ((struct HookObj *)obj)->hook198 = obj_call_hook_1a0;
    ((struct HookObj *)obj)->hook1A0 = obj_random_pick;
}

/* Entry point that binds the object's hooks: forwards to obj_bind_callbacks. */
void obj_bind_callbacks_entry(u32 owner, u8 *obj)
{
    obj_bind_callbacks(owner, obj);
}

/* Runs the state handler stored at hook1A0 of obj (the slot at +0x1A0), passing arg, obj and the slot's address. */
void obj_call_hook_1a0(u32 arg, u8 *obj)
{
    u8 *slot = obj + 0x1A0;
    void (*handler)(u32, u8 *, u8 *) = *(void (**)(u32, u8 *, u8 *))slot;

    handler(arg, obj, slot);
}
