#include "global.h"
#include "structs.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/child_obj.h"
#include "struct/bit1.h"
#include "struct/bit0.h"
#include "struct/flags20_c.h"
#include "struct/sprite_flags.h"
#include "struct/word20_c.h"
#include "struct/sys_keys28.h"
#include "struct/bits33_c.h"
#include "enemy/enemy_motion.h"
#include "field/hit_block.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "field/obj_settle_on_tiles.h"
#include "gfx/sprite_parts.h"
#include "menu/item_use.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "text/window.h"
#include "field/obj_flags.h"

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

struct ObjTimer
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x33E - 0x23C];
    u16 unk33E;
    s16 timer340;
};

struct HookObj
{
    u8 filler0[0x198];
    void (*hook198)();
    u8 filler19C[4];
    void (*hook1A0)();
};

struct FramePos
{
    u16 x;
    u16 y;
};

/* The map screen: a map larger than the screen, scrolled with the d-pad, with a marker
   on it and an arrow at each edge there is more map beyond. */
struct MapWindow
{
    u8 filler0[0x1C];
    s16 scrollX;
    s16 scrollY;
    u16 mapWidth;       /* pixels */
    u16 mapHeight;
    u16 mapLayout;      /* given to map_obj_start */
    u16 markerX;        /* on the map */
    u16 markerY;
    u16 id;             /* looked up in gWindowSizeTable */
    u32 arrowUp;        /* edge arrows, in gWindowSpritePoints order */
    u32 arrowRight;
    u32 arrowDown;
    u32 arrowLeft;
    u8 *marker;
    u8 *block;
    u8 *map;
    u8 *fader;          /* fades the screen in and out */
};

struct Mid8Bits
{
    u16 b0 : 1;
    u16 mid : 8;
    u16 rest : 7;
};

struct Mid2At1
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Mid4At6
{
    u16 lo6 : 6;
    u16 mid4 : 4;
    u16 rest : 6;
};

/* animation step counter in bits 1-8 of the halfword at 0x33E */
struct AnimStepP
{
    u16 b0 : 1;
    s16 step : 8;
    u16 rest : 7;
};

/* a sprite's attributes saved in its object (obj_save_sprite_attrs, obj_copy_sub_fields) so a
 * new sprite can take them over; each field names the SpriteObj field it is saved from */
struct ObjShadow298
{
    u8 filler0[0x298];
    u8 active : 1;   /* the fields below hold a saved sprite */
    u8 mirror : 1;   /* 0x11 bit 6 */
    u8 b23 : 2;      /* 0x1F bits 0-1 */
    u8 b45 : 2;      /* 0x1F bits 2-3 */
    u8 b67 : 2;      /* 0x12 bits 1-2 */
    u8 b0 : 1;       /* 0x12 bit 3 */
    u8 b1 : 1;       /* 0x12 bit 4 */
    u8 rest299 : 6;
    u8 filler29A;
    u8 unk29B;       /* 0x21 */
    u8 unk29C;       /* 0x23 */
    u8 filler29D;
    u16 unk29E;      /* 0x2A */
    u16 unk2A0;      /* 0x2C */
    u16 unk2A2;      /* 0x04 */
    u16 unk2A4;      /* 0x06 */
};

/* object flag bits at 0x33C that obj_replace_sprite tests */
#define OBJ_FLAG_HIDDEN      1 /* no pending sprite takes over the old one's attributes */
#define OBJ_FLAG_REPLACE_NOW 4 /* the sprite is replaced at once, no pending sprite */

/* animation level in bits 10-16 of the word at 0x33C (a hit block: how many of its drop it gave) */
struct ObjAnimWord33C
{
    u8 filler0[0x33C];
    u32 lo10 : 10;
    u32 level : 7;
    u32 rest : 15;
};

/* animation frame in bits 6-9 of the halfword at 0x33C (a hit block: what its drop looks like, drop_roll bits 0-3) */
struct ObjAnimHalf33C
{
    u8 filler0[0x33C];
    u16 lo6 : 6;
    u16 frame : 4;
    u16 rest : 6;
};


/* a hit block's repeat hits (obj_apply_anim_code) */
struct ObjTimers340
{
    u8 filler0[0x340];
    s16 timer340; /* hits left */
    s16 timer342; /* frames left for the next hit, -1 before the first one */
    u16 unk344;
};

/* width field of a sprite, raised to the measured size of its graphics */
struct SpriteW28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 rest : 7;
};


/* window task header: state, linked block and class pointer */
struct WinHead
{
    u8 state;
    u8 filler1[0x13];
    u8 *block14;
    u32 class18;
};

extern u8 gUnk_03000C80[];
extern struct FramePos gWindowSpritePoints[];
extern s8 gWindowScrollTable[];
void copy_track_limits(u8 *obj, u16 track, u16 *outA, u16 *outB);
void sub_08115F54(void *sub, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
u8 sub_obj_running(void *menu);
void obj_release_parts(void *parts, u32 mode);
void menu_obj_free(void *obj, u32 kind);


/* state bits of an object and the link flags that update them */
struct ObjLink33C
{
    u8 filler0[0x214];
    u8 state : 3;
    u8 rest214 : 5;
    u8 filler215[0x33C - 0x215];
    u8 b0 : 1;
    u8 b1 : 1;
    u8 childState : 3;
    u8 rest : 2;
    u8 restore : 1;
    u8 saved : 3;
    u8 rest33D : 5;
};

struct ObjInitS
{
    u8 filler0[0x23B];
    u8 unk23B;
    u8 filler23C[0x338 - 0x23C];
    struct ObjVtable *vtable;
    u8 flags;
    u8 filler33D;
    u16 mask;
    s16 timer340;
    u16 timerB342;
    s16 unk344;     /* hit block: its id (BLOCK_HIT_FLAG), -1 for none */
    u32 unk348;     /* hit block: its 6-byte map entry (obj_init_from_entry) */
    u32 unk34C;     /* pending sprite (obj_activate_sprite) */
};

/* the object's pending sprite (ObjInitS.unk34C), built in the background and swapped in later */
#define OBJ_PENDING_SPRITE(obj) (*(struct SpriteObj **)((obj) + 0x34C))

extern u8 *gUnk_03000FC0;
/* the game's flags (test_flag, set_flag) */
#define GAME_FLAGS (gUnk_03000FC0 + 0x38C)
/* game flag set once the map's hit block `id` has been hit */
#define BLOCK_HIT_FLAG(id) ((u16)((id) + 0x1360))
extern const u16 gSpriteSelectAnimTable[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

extern const u8 gObjBaseClass[];
extern const u8 gObjForwardChildClass[];
extern const u8 gObjAttachedChildClass[];
extern const u8 gObjFlagsClass[];
extern const u8 gObjStateClass[];

extern u8 gSys[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];

/* Suspends the object: deactivates it (0x20C bit 0) and puts it in link mode 2, which
   obj_update_flags_from_child later undoes. A move still running (0x33E bits 0-1) is ended first:
   the object lands (0x18 = 0) and the state to restore is saved. Then vtable slot 0x80 is called
   with 1 on the object and, if one is linked to it (0x20F bit 1), on its child, deactivated too. */
void obj_set_mode_4(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u32 flag;
    u32 savedState;

    ((struct Bit0 *)(obj + 0x20C))->b0 = 0;
    ((struct Mid2At1 *)(obj + 0x33C))->mode = 2;
    if ((obj[0x33E] & 3) != 0)
    {
        ((struct Lo4Bits *)(obj + 0x33E))->lo2 = 0;
        *(u32 *)(obj + 0x18) = 0;
        flag = ((u32)obj[0x33E] << 29) >> 31;
        ((struct Bits8 *)(obj + 0x20D))->b5 = flag;
        obj[2] = obj[0x33F];
        obj[0x23A] = 0;
        savedState = ((u32)obj[0x33C] << 25) >> 29;
        ((struct ObjLink33C *)obj)->saved = savedState;
        ((struct Bits8 *)(obj + 0x33C))->b3 = 0;
    }
    slot = (struct VtSlot *)((u8 *)((struct ChildObj *)obj)->unk338 + 0x80);
    ((u32 (*)())slot->fn)(obj + slot->offset, 1);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL && (((u8 *)child)[0x20F] & 2))
    {
        struct ChildObj *linked;
        struct VtSlot *childSlot;

        ((struct Bit0 *)((u8 *)child + 0x20C))->b0 = 0;
        linked = ((struct ChildObj *)obj)->child;
        childSlot = (struct VtSlot *)((u8 *)linked->unk338 + 0x80);
        ((u32 (*)())childSlot->fn)((u8 *)linked + childSlot->offset, 1);
    }
}

/* Ends the object's link mode (0x33C bits 1-2) unless it is busy (0x212 bits 7-8). From mode 2,
   which obj_set_mode_4 suspends the object with, it is resumed first: it and its linked child
   (0x20F bit 1) are reactivated (0x20C bit 0), the child takes its pending state (0x33C bit 1), the
   object gets back the state obj_set_mode_4 saved (0x33D bit 7), and 0x33C bit 0 is set. */
void obj_update_flags_from_child(u8 *obj)
{
    u8 **pChild;
    u32 linkMode;

    linkMode = obj[0x33C] & 6;
    if (linkMode != 0)
    {
        if ((*(u16 *)(obj + 0x212) & 0x180) == 0)
        {
            if (linkMode == 4)
            {
                ((struct Bit0 *)(obj + 0x20C))->b0 = 1;
                pChild = (u8 **)(obj + 0x344);
                if (*pChild != NULL)
                {
                    if ((*pChild)[0x20F] & 2)
                    {
                        ((struct Bit0 *)((*pChild) + 0x20C))->b0 = 1;
                        /* a linked child takes over its pending state */
                        if (((struct ObjLink33C *)*pChild)->b1)
                        {
                            ((struct ObjLink33C *)*pChild)->state = ((struct ObjLink33C *)*pChild)->childState;
                            ((struct ObjLink33C *)*pChild)->b1 = 0;
                        }
                    }
                }
                if (((struct ObjLink33C *)obj)->restore)
                {
                    ((struct ObjLink33C *)obj)->state = ((struct ObjLink33C *)obj)->saved;
                    ((struct ObjLink33C *)obj)->restore = 0;
                }
                ((struct Bit0 *)(obj + 0x33C))->b0 = 1;
            }
            ((struct Mid2At1 *)(obj + 0x33C))->mode = 0;
        }
    }
}

/* Turns obj into an attached child object: runs obj_init on it, sets the attached-child vtable, loads the
 * object definition defIndex into it, clears its flags 20C bit 0 and 20F bit 1, and links it to `linked`.
 * Returns obj. */
u32 obj_attach_child(u8 *obj, u32 a, u32 b, u32 defIndex, u8 *linked)
{
    u8 d8;

    d8 = defIndex;
    obj_init((struct FieldObj *)obj, a, b);
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjAttachedChildClass;
    init_object_from_def(d8, (struct DefObj *)linked, (struct DefObj *)obj);
    ((struct Bit0 *)(obj + 0x20C))->b0 = 0;
    ((struct Bit1 *)(obj + 0x20F))->b1 = 0;
    ((struct ChildObj *)obj)->child = (struct ChildObj *)linked;
    return (u32)obj;
}

/* Updates the link position of obj, then runs the attached child's update: the child's vtable slot
 * at 0x70 is called with the child and the same arguments (b as a byte). */
void forward_child_70(u8 *obj, u32 a, u32 b)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u8 b8;

    b8 = b;
    obj_update_link_pos((struct FieldObj *)obj, (struct FieldObj **)a, b8);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        slot = (struct VtSlot *)((u8 *)child->unk338 + 0x70);
        ((u32 (*)())slot->fn)((u8 *)child + slot->offset, a, b8);
    }
}

/* Steps obj toward its goal, then calls the attached child's vtable slot at 0x68 with the child
 * and returns that result (the step's result if there is no child). */
u32 forward_child_68(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u32 result;

    result = obj_step_toward_goal((struct ContactObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        slot = (struct VtSlot *)((u8 *)child->unk338 + 0x68);
        result = ((u32 (*)())slot->fn)((u8 *)child + slot->offset);
    }
    return result;
}

/* Resolves obj's contacts against the list of objects (obj_resolve_contacts), then passes the same
 * call to the attached child through the child's vtable slot at 0x60. */
void forward_child_60(u8 *obj, u32 list, u32 count, u32 flag)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    u8 flag8;

    flag8 = flag;
    obj_resolve_contacts((struct ContactObj *)obj, (struct ContactObj **)list, count, flag8);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x60);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset, list, count, flag8);
    }
}

/* Clears obj's link fields, then passes the event on to its child through the child's vtable
 * slot at 0x58. */
void forward_child_58(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_reset_link_fields((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x58);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Runs obj's own entry step (obj_emit_entry) with a and b, then passes the same call to the attached child
 * through the child's vtable slot at 0x50. If there is a child, its result is returned instead. */
u32 forward_child_50(u8 *obj, u32 a, u32 b)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    u32 result;

    result = (u32)obj_emit_entry((struct ContactObj *)obj, (struct OamNode *)a, (struct ContactObj **)b);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x50);
        result = ((u32 (*)())entry->fn)((u8 *)child + entry->offset, a, b);
    }
    return result;
}

/* Steps obj's animation sequence (obj_step_sequence), then passes the update to the attached child
   through the child's vtable slot at 0x88. */
void forward_child_88(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_step_sequence((struct LedgeObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x88);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Updates obj's cell levels, then, if obj has a child, calls the child's routine in its vtable at
   0x48 (through the slot's offset) on the child. */
void forward_child_48(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_update_cell_levels((struct ContactObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = &child->unk338->slot48;
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Moves obj to the camera position (camX, camY) and passes the same update to its attached child
 * through the child's vtable slot at 0x40. */
void forward_child_40(u8 *obj, u32 camX, u32 camY, u32 objs)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    s32 x;
    s32 y;

    x = (s16)camX;
    y = (s16)camY;
    obj_update_screen_pos((struct FieldObj *)obj, x, y, (struct FieldObj **)objs);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x40);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset, x, y, objs);
    }
}

// Syncs obj's sprite link, then runs the update of its attached child if the child is active.
void forward_child_flag_20(u8 *obj, u32 unused1, u32 unused2, u32 c)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_sync_sprite_link((struct FieldObj *)obj, unused1, unused2, c);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        if (child->activeFlags & 1)
        {
            vt = child->unk338;
            vt->update((u8 *)child + vt->thisOffset);
        }
    }
}

/* Refreshes obj's dirty state, then calls the child's slot28 method (through the child's vtable). */
void forward_child_28(u8 *obj)
{
    struct ChildObj *child;
    struct ObjVtable *vtable;

    obj_refresh_dirty((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vtable = child->unk338;
        ((u32 (*)())vtable->slot28.fn)((u8 *)child + vtable->slot28.offset);
    }
}

/* Refreshes obj's motion state with force, then passes the same call on to its child through the
 * child's vtable slot at 0x30. */
void forward_child_30(u8 *obj, u32 force)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_refresh_motion_state((struct FieldObj *)obj, force);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot30.fn)((u8 *)child + vt->slot30.offset, force);
    }
}

/* Saves the object's sub-sprite fields, then calls the attached child's slot 0x18 method on the child. */
void forward_child_18(u8 *obj)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_copy_sub_fields((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot18.fn)((u8 *)child + vt->slot18.offset);
    }
}

// Initialises obj with obj_create_sub, then passes the same arguments on to the child object's slot-10 method.
void forward_child_10(u8 *obj, u32 a, u32 b, u32 d)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_create_sub((struct FieldObj *)obj, (const u16 *)a, (const u16 *)b, (void *)d);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot10.fn)((u8 *)child + vt->slot10.offset, a, b, d);
    }
}

/* Clears the object's game flag (its unk22C_10 id, offset 0x960). When the object's 0x10 flag is set,
   the child is marked active (bit 0 of its byte 0x20C) and the vtable's update runs on the object
   at vtable->thisOffset. */
void obj_update_child(struct ChildObj *obj)
{
    struct ObjVtable *vtable;

    set_flag(gUnk_03000FC0 + 0x38C, 0, obj->unk22C_10 + 0x960, 0);
    if (obj->flags & 0x10)
    {
        ((u8 *)obj->child)[0x20C] |= 1;
        vtable = obj->unk338;
        vtable->update((u8 *)obj + vtable->thisOffset);
    }
}

static inline void obj_base_teardown(u8 *obj, u32 flags)
{
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjBaseClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/*
 * Tears down an object that forwards to a child: switches it to the forward class,
 * tears the child down through the child's slot8 hook (mode 3), then does the base
 * teardown, which frees the object when flags bit 0 is set.
 */
void obj_teardown(u8 *obj, u32 flags)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjForwardChildClass;
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot8.fn)((u8 *)child + vt->slot8.offset, 3);
    }
    obj_base_teardown(obj, flags);
}

extern const u16 gSpriteSelectAnimTable[];
extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

void *menu_obj_init(void *obj, u32 a, const void *table, u32 c);
void *map_obj_start(void *obj, u32 a, const void *table, u32 c, s32 x, s32 y, void *d);
extern u8 gWindowStateClass[];
extern u8 gWindowSubBlockClass[];
extern u8 gWindowCreateBlockTag[];
extern u8 gWindowCreateBlock2Tag[];
extern u8 gWindowCreateSpriteTag[];
extern u16 gWindowSizeTable[];
