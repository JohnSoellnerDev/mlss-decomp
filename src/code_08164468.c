/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "math/vec3_lerp.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "text/text_window.h"

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
void thunk_set_r0_91_jump(void);
#include "ram_routines.h"
#include "struct/obj_class.h"
#include "struct/voice.h"
#include "struct/sprite.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct Obj
{
    u32 unk0;
    struct Obj *unk4;
    struct Obj *unk8;
    const void *unkC;
    void *unk10;
    void *unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    u32 unk40;
    const void *unk44;
    u16 unk48;
    u16 unk4A;
    u16 unk4C;
    u8 filler4E[0x52 - 0x4E];
    u16 unk52;
    u16 unk54;
    u16 unk56;
    u16 unk58;
    u16 unk5A;
    u8 filler5C[0x64 - 0x5C];
    void *unk64;
};

struct ObjList
{
    struct Obj *head;
    struct Obj *tail;
    u32 count;
};

/* two groups of three child objects after the first word */
struct Triples
{
    u32 unk0;
    struct Obj *kids[2][3];
};

/* The four 2-bit priority fields of a sprite's attribute byte (Sprite.unk1F). */
struct Prio4Bits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

/* sprite position; written through the union, so the stores may alias any field */
union SprPos
{
    s16 xy[2];
};

// A text window that prints its text one character a frame (obj_dialog_step).
struct DialogObj
{
    union SprPos *sprite; // the "more" arrow, or the cursor of a choice
    u8 filler4[0x4];
    s32 unk8;             // +8..+0x1C: the text run (struct Voice)
    s32 unkC;
    const u8 *text;       // the next character or DLG_* code
    u8 unk14;             // pen x in the window
    u8 unk15;             // pen y in the window
    u8 filler16[0x2];
    s32 unk18;
    s32 unk1C;
    u8 filler20[0x8];
    s32 unk28;            // window x in pixels
    s32 unk2C;            // window y in pixels
    s32 unk30;            // window size in tiles: the "more" arrow's x uses it,
    s32 unk34;            // its y uses this, and so does DLG_ALIGN (for the line's width)
    u8 filler38[0x14];
    void (*unk4C)(void *); // the frame drawing routine (frame_9slice_tiles), for a new page
    u8 filler50[0x8];
    const u8 *unk58;      // where DLG_END goes on after a DLG_BRANCH, NULL for the real end
    s32 unk5C;            // frames to wait before the next character
    u32 state;            // DIALOG_*
    s32 count;            // choices placed so far (DLG_CHOICE)
    s32 idx;              // the choice the cursor is on
    s32 maxIdx;           // the choice the cursor starts on
    s32 pos[4][2];        // where the cursor goes for each choice
    u8 filler90[0x10];
    u16 soundOn;          // the typing sound is playing
    s16 soundId;          // the typing sound
};

// DialogObj.state
#define DIALOG_PRINTING 0 // a character a frame
#define DIALOG_DONE     1
#define DIALOG_WAIT_KEY 2 // the "more" arrow shows until A
#define DIALOG_CHOOSE   3 // the cursor moves between the choices
#define DIALOG_FAST     4 // A was pressed: everything up to the next stop at once

// Text codes: 0xFF00 | code (any other character prints).
#define DLG_CODE_MASK 0xFFE0
#define DLG_CODE      0xFF00
#define DLG_CHAR      0  // (not a code)
#define DLG_PAGE      1  // clear the window and start again at the top
#define DLG_FAST      3  // print the rest up to the next stop at once
#define DLG_CHOICE    4  // a choice starts here
#define DLG_END       10
#define DLG_ALIGN     11 // + byte: the line is left-aligned (0), centred (1) or right-aligned (2)
#define DLG_WAIT      12 // + byte: frames to wait
#define DLG_BRANCH    13 // + byte: goes to one of two texts (by whether the byte is 0), then back
#define DLG_STOP      17 // + byte: wait for A (byte 1: another arrow), or let the player choose

// What obj_dialog_step returns, besides the choice (1 for the first).
#define DIALOG_BUSY   (-1)
#define DIALOG_CANCEL 999 // B on a choice

extern const u8 gTweenGroupVtable[];
extern const u8 gClassEad8[];
extern const u8 gClassEae8[];
extern s16 gUnk_0300102C;
extern const u8 gUnk_082138FA[];
extern const u8 gObjScript08213a04[];
extern const void *gChildTableByLang[];
extern const u8 gClassEac8[];
extern const u8 gObjScript08213936[];
extern const u8 gObjScript08213b8a[];
extern const s16 gAnimLangSingleChild[];
extern const u8 gPackedGfxBufferTag[];
extern u32 gUnk_03001028;
extern void (*gUnk_03000C84)(const void *src, void *dst);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

static inline void obj_run_behavior(struct Obj *child)
{
    if (child != 0)
    {
        struct ObjClass *cls = (struct ObjClass *)child->unkC;

        cls->unkC((u8 *)child + cls->unk8, 3);
    }
}

static inline u32 child_is_done(struct Obj *child)
{
    if (child->unk44 == 0)
    {
        return 1;
    }
    if (child->unk40 == 1)
    {
        return 1;
    }
    return 0;
}

/* a child is finished when it has no script left or its mode is 1 */
static inline u32 child_finished(struct Obj *child)
{
    if (child->unk44)
    {
        if (child->unk40 == 1)
        {
            return 1;
        }
        return 0;
    }
    return 1;
}
void cpu_fast_set(void *src, void *dst, u32 control);

/* Gives the object's child its class for the current language: the entry of gChildTableByLang at the language index in gSys (lang8C0), then clears the child's counters. */
void obj_set_child_table(struct Obj *obj)
{
    const void **langTable = gChildTableByLang;
    const void **langEntry = langTable + gSys.lang;
    struct Obj *child = (struct Obj *)obj->unkC;

    child->unk44 = *langEntry;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Shows the last three decimal digits of value on three digit sprites: each digit (0-9) is
 * loaded as that sprite's animation, hundreds on obj->unk8, tens on obj->unk4, ones on obj->unk0. */
void obj_load_scaled_anims(struct Obj *obj, u32 value)
{
    s32 (*div)(s32, s32);
    s32 (*mod)(s32, s32);
    s32 digit;

    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    mod = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424);
    digit = div(mod(value, 1000), 100);
    obj_load_record(obj->unk8->unk10, digit, 0, 0, 0);
    digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
        MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(value, 100), 10);
    obj_load_record(obj->unk4->unk10, digit, 0, 0, 0);
    digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(value, 10);
    obj_load_record(((struct Obj *)obj->unk0)->unk10, digit, 0, 0, 0);
}

/* Sets up the object's four child sprites (its first four words, each a child pointer). Each child is
 * placed in class 6 at offset 8 per child index, then gets the child script gObjScript08213b8a and its
 * unk48 cleared. */
void obj_init_children_sprites(struct Obj *obj)
{
    struct Obj **children = (struct Obj **)obj;
    u32 i = 0;
    const void *script = gObjScript08213b8a;

    obj_set_class_38fa(children[0], 6, i * 8);
    children[0]->unk44 = script;
    children[0]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[1], 6, i * 8);
    children[1]->unk44 = script;
    children[1]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[2], 6, i * 8);
    children[2]->unk44 = script;
    children[2]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[3], 6, i * 8);
    children[3]->unk44 = script;
    children[3]->unk48 = 0;
}

/* Runs one script step on each of a group's four children (pointers stored at the start of the group object), then updates each child's sprite position with no camera offset. */
void obj_refresh_children(struct Obj *group)
{
    struct Obj **children = (struct Obj **)group;

    obj_script_step((struct BigObj *)children[0]);
    update_obj_sprite_pos((struct BigObj *)children[0], 0, 0);
    obj_script_step((struct BigObj *)children[1]);
    update_obj_sprite_pos((struct BigObj *)children[1], 0, 0);
    obj_script_step((struct BigObj *)children[2]);
    update_obj_sprite_pos((struct BigObj *)children[2], 0, 0);
    obj_script_step((struct BigObj *)children[3]);
    update_obj_sprite_pos((struct BigObj *)children[3], 0, 0);
}

/* Runs the behaviour of each of the group's four children, then frees the group if bit 0 of flags is set. */
void obj_run_children_free(struct Obj *group, u32 flags)
{
    obj_run_behavior((struct Obj *)group->unk0);
    obj_run_behavior(group->unk4);
    obj_run_behavior(group->unk8);
    obj_run_behavior((struct Obj *)group->unkC);
    if ((flags & 1) != 0)
    {
        heap_free_b(group);
    }
}

/* Returns 1 when all six children of the triples have finished: a child counts as finished when it has no
 * script left (unk44 == NULL) or its state is 1. Returns 0 at the first child that is still running. */
u8 obj_triples_done(struct Obj *triples)
{
    s32 group, slot;
    for (group = 0; group < 2; group++)
        for (slot = 0; slot < 3; slot++)
        {
            struct Obj *child = ((struct Triples *)triples)->kids[group][slot];
            u32 done, state;
            if (!child->unk44)
                goto finished;
            state = child->unk40;
            done = 0;
            if (state == 1)
            {
finished:
                done = 1;
            }
            if (!done)
                return 0;
        }
    return 1;
}

/* point a child at a script and restart it */
static inline void child_set_script(struct Obj *child, const u8 *script)
{
    child->unk44 = script;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Points all six children of the triples at gObjScript08213a04 and restarts them. */
void obj_init_triples_class(struct Obj *triples)
{
    s32 group;
    s32 slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            child_set_script(((struct Triples *)triples)->kids[group][slot], gObjScript08213a04);
        }
    }
}

/* Gives child `slot` (1 to 3) of `group` (0 or 1) the script gObjScript08213a04 and clears its
 * counters. The children sit in obj->unk4 as a 2 x 3 table of object pointers (struct Triples). */
void obj_set_child_class_3a04(struct Obj *obj, u32 group, u32 slot)
{
    u32 index = slot - 1;
    u32 offset = (group * 3 + index) * 4;
    struct Obj **kids = &obj->unk4;
    struct Obj *child = *(struct Obj **)((u8 *)kids + offset);

    child->unk44 = gObjScript08213a04;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Runs each object's behaviour and updates its sprite position, for the 6 pointers in the two triples that
 * start at unk4 (3 pointers per triple). obj_run_triples_free does the same, then frees obj. */
void obj_refresh_triples(struct Obj *obj)
{
    s32 triple = 0;
    u32 base = (u32)&obj->unk4;
    s32 nextTriple;

    while (1)
    {
        s32 twice = triple << 1;
        struct Obj **entry;
        struct Obj **first;

        nextTriple = triple + 1;
        entry = (struct Obj **)(((twice + triple) << 2) + base);
        first = entry;

        obj_script_step((struct BigObj *)(*entry));
        update_obj_sprite_pos((struct BigObj *)(*entry++), 0, 0);
        obj_script_step((struct BigObj *)(*entry));
        update_obj_sprite_pos((struct BigObj *)(*entry), 0, 0);
        obj_script_step((struct BigObj *)first[2]);
        update_obj_sprite_pos((struct BigObj *)first[2], 0, 0);
        triple = nextTriple;
        if (triple > 1)
        {
            break;
        }
    }
}

/* Runs the behaviour of the 6 objects held in the two triples of pointers that start at unk4
 * (3 pointers per triple), then frees obj when bit 0 of flags is set. */
void obj_run_triples_free(struct Obj *obj, u32 flags)
{
    s32 triple = 0;
    u32 base = (u32)&obj->unk4;
    s32 next;

    while (1)
    {
        s32 twice = triple << 1;
        struct Obj **entry;
        struct Obj **first;

        next = triple + 1;
        entry = (struct Obj **)(((twice + triple) << 2) + base);
        first = entry;
        obj_run_behavior(*entry);
        obj_run_behavior(entry[1]);
        obj_run_behavior(first[2]);
        triple = next;
        if (triple > 1)
        {
            break;
        }
    }
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 if the object's first slot (unk0) is empty, 0 otherwise. */
u8 obj_slot0_is_empty(struct Obj *obj)
{
    u32 empty = 0;

    if (obj->unk0 == 0)
    {
        empty = 1;
    }
    return empty;
}

/* Starts an object that has a single child: marks it started (unk0 = 1), loads the record for the
   animation of the current language (gSys[0x8C0]) into the child's sprite, and gives the child the
   single-child object script with its counters cleared. */
void obj_init_single(struct Obj *obj)
{
    struct Obj *child;
    void *sprite;
    s32 anim;

    obj->unk0 = 1;
    sprite = obj->unk4->unk10;
    anim = gAnimLangSingleChild[gSys.lang];
    obj_load_record(sprite, anim, 0, 0, 0);
    child = obj->unk4;
    child->unk44 = gObjScript08213936;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Waits for the object's three child objects (unk4..unk10 slots). While the object is in its waiting state (unk0 == 1),
 * each child that is not finished gets one script step and a sprite position update. A child is finished when it has no
 * script (unk44 == NULL) or its state (unk40) is 1. When all three are finished, the object leaves the waiting state. */
void obj_wait_children_done(struct Obj *obj)
{
    struct Obj **children;
    u32 finishedCount, finished, state;
    s32 i;

    if (obj->unk0 == 0)
        return;
    if (obj->unk0 != 1)
        return;
    finishedCount = 0;
    children = (struct Obj **)&obj->unk4;
    for (i = 0; i < 3; i++)
    {
        struct Obj *child = children[i];
        if (!child->unk44)
            goto childDone;
        state = child->unk40;
        finished = 0;
        if (state == 1)
        {
childDone:
            finished = 1;
        }
        if (finished)
            finishedCount++;
        else
        {
            obj_script_step((struct BigObj *)children[i]);
            update_obj_sprite_pos((struct BigObj *)children[i], 0, 0);
        }
    }
    if (finishedCount == 3)
        obj->unk0 = 0;
}

/* Runs the behaviour of the group's three child objects (unk4, unk8, unkC), then frees the group
 * when flags bit 0 is set. The register variable pins the group in r5, which the match needs. */
void obj_run_children3_free(struct Obj *group, u32 flags)
{
  struct Obj *parent;
  register struct Obj **slot asm("r4") = (struct Obj **) (&group->unk4);
  obj_run_behavior(group->unk4);
  obj_run_behavior(slot[1]);
  obj_run_behavior((struct Obj *) group->unkC);
  if (flags & 1)
  {
    heap_free_b(group);
  }
}

/* Updates the on-screen position of every object in the list (update_obj_sprite_pos), using the camera
 * position camX, camY. */
void obj_list_update_pos(struct ObjList *list, u32 camX, u32 camY)
{
    struct Obj *node = list->head;

    while (node != 0)
    {
        update_obj_sprite_pos((struct BigObj *)node, camX, camY);
        node = node->unk8;
    }
}

/* Destroys a tween group: switches it to the gClassEad8 class, runs its child list's destroy
 * behavior (obj_list_drain), and frees the object itself when bit 0 of flags is set. */
void tween_groups_obj_destroy(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEad8;
    obj_list_drain((struct ObjList *)obj);
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Sets obj up as an empty list: both links cleared, tween-group vtable installed. Returns obj. */
void *obj_init_empty(struct Obj *obj)
{
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk8 = 0;
    obj->unkC = gTweenGroupVtable;
    return obj;
}

/* Clears the low two bits of unk5A, copies the position triple at unk18 to unk30, stores (a, b, c)
   as the home triple at unk24, and sets bit 0 of unk5A when flag is non-zero. */
void obj_set_home_params(struct Obj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag)
{
    u32 flagValue = flag.value;
    struct Triple *saved;
    struct Triple *pos;
    struct Triple *home;

    obj->unk5A &= 0xFFFC;
    saved = (struct Triple *)&obj->unk30;
    pos = (struct Triple *)&obj->unk18;
    saved->x = pos->x;
    saved->y = pos->y;
    saved->z = pos->z;
    home = (struct Triple *)&obj->unk24;
    home->x = a;
    home->y = b;
    home->z = c;
    if (flagValue != 0)
    {
        obj->unk5A |= 1;
    }
}

/* Switches the object to class `mode` and stores `offset`. Also resets unk44 (to gUnk_082138FA)
 * and the two u16 fields unk48 and unk4C to 0. */
void obj_set_class_38fa(struct Obj *obj, u32 mode, u32 offset)
{
    obj->unk4C = 0;
    obj->unk4A = offset;
    obj->unk44 = gUnk_082138FA;
    obj->unk48 = 0;
    obj->unk40 = mode;
}

/* Sets the object's home position (homeX, homeY, homeZ, with the home flag), then starts a tween move of
 * dist / target (tween_groups_obj_start_move, oneWay as its last argument) and switches the object to mode 4. */
void obj_setup_move(struct Obj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 dist, u32 target, ByteArg homeFlag, ByteArg oneWay)
{
    u32 f = homeFlag.value;
    u32 ram = oneWay.value;

    obj_set_home_params(obj, homeX, homeY, homeZ, (u8)f);
    tween_groups_obj_start_move((struct BigObj *)obj, dist, target, (u8)ram);
    obj_set_class_38fa(obj, 4, target);
}

/* Puts the object in a board slot: sets its home position (homeX, homeY, homeZ, with homeFlag), then switches it to class mode 3 with offset. */
void obj_setup_slot(struct Obj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 offset, ByteArg homeFlag)
{
    obj_set_home_params(obj, homeX, homeY, homeZ, homeFlag.value);
    obj_set_class_38fa(obj, 3, offset);
}

/* Starts a jump tween on obj (height, length, oneWay), then switches it to class mode 2 with length as its offset. */
void tween_start_set_cls38fa(struct Obj *obj, u32 height, u32 length, u8 oneWay)
{
    tween_groups_obj_start_move((struct BigObj *)obj, height, length, oneWay);
    obj_set_class_38fa(obj, 2, length);
}

/* Sets the object to class mode 6 with offset (see obj_set_class_38fa). */
void obj_init_class_38fa(struct Obj *obj, u32 offset)
{
    obj_set_class_38fa(obj, 6, offset);
}

/* Points the object at a new script table (unk44) and resets its script step (unk48) to 0. */
void obj_set_table_44(struct Obj *obj, void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
}

/* Points obj at its script table, restarts the script at the first command (state 0) and runs the first step. Returns the step's result (1 when the script is finished). */
u32 obj_set_table_and_init(struct Obj *obj, const void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
    obj->unk40 = 0;
    return obj_script_step((struct BigObj *)obj);
}

/* Points the object at its table (unk44) and clears its two counters (unk40, unk48). */
void obj_set_table_fields(struct Obj *obj, void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
    obj->unk40 = 0;
}

/* Returns 1 when the object is finished: it has no table left (unk44 is null), or its state (unk40) is 1. Otherwise 0. */
u8 obj_is_done(struct Obj *obj)
{
    if (obj->unk44 == 0)
    {
        return 1;
    }
    if (obj->unk40 == 1)
    {
        return 1;
    }
    return 0;
}

/* Releases the object's sprites: unk10 and unk14, each only when it is set. The fields are left as they are. */
void obj_release_sprites(struct Obj *obj)
{
    if (obj->unk10 != 0)
    {
        obj_release_slots(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        obj_release_slots(obj->unk14);
    }
}

/* Refreshes the object's two sprites (unk10 and unk14), each only when it is set. */
void obj_update_sprites(struct Obj *obj)
{
    if (obj->unk10 != 0)
    {
        sprite_update_cd0(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        sprite_update_cd0(obj->unk14);
    }
}

/* Stores the object's position: x, y and z go to its fields at 0x18, 0x1C and 0x20. */
void obj_set_fields_18(struct Obj *obj, s32 x, s32 y, s32 z)
{
    obj->unk18 = x;
    obj->unk1C = y;
    obj->unk20 = z;
}

/* Saves the object's current mode fields (unk52, unk56) into their previous-frame slots (unk54, unk58),
   so the next frame can tell whether the animation mode changed. */
void obj_copy_mode_fields(struct Obj *obj)
{
    obj->unk54 = obj->unk52;
    obj->unk58 = obj->unk56;
}

/* Gives obj its sprite: makes it from the bank and sprite index, loads the sprite's
   animation record, updates it, and sets the sprite's 2-bit priority. */
void obj_create_sprite_14(struct Obj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId, u32 prio)
{
    obj->unk14 = create_obj_de4(bank, spriteIndex, withSize, -1, -1, -1, -1);
    obj_load_record(obj->unk14, recordId, -1, 0, 0);
    sprite_update_cd0(obj->unk14);
    ((struct Lo2Bits *)&((struct Sprite *)obj->unk14)->unk1F)->lo2 = prio & 3;
    ((struct Sprite *)obj->unk14)->unkE = 0xFFFF;
}

void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    struct Prio4Bits *bits;

    /* Creates the object's sprite from a bank/index pair, loads its animation
       record, and gives all four of its parts the same priority. */
    obj->unk10 = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record(obj->unk10, anim, -1, 0, 0);
    sprite_update_cd0(obj->unk10);
    bits = (struct Prio4Bits *)&((struct Sprite *)obj->unk10)->unk1F;
    bits->f6 = prio;
    bits->f4 = prio;
    bits->f2 = prio;
    bits->f0 = prio;
    ((struct Sprite *)obj->unk10)->unkE = 0;
    obj->unk14 = 0;
}

/* Points the object at its frame table (gFrameRecordOffsets or gSpriteFrameBaseByMode), which the animation code indexes by mode. */
void obj_set_frame_table(struct Obj *obj, void *table)
{
    obj->unk64 = table;
}

/* Releases the object's two sprite handles (unk10 and unk14). unkC is set to the class gClassEac8 while they are
 * released and to gClassEae8 after. With bit 0 of flags set the object itself is freed too. */
void obj_destroy_sprites(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEac8;
    if (obj->unk10 != 0)
    {
        release_obj_131c(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        release_obj_131c(obj->unk14);
    }
    obj->unkC = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 if any bit of mask is set in the gate flags (gUnk_0300102C), otherwise 0. */
u8 gate_flag_set(u16 mask)
{
    u32 bits = gUnk_0300102C & mask;
    return (-bits | bits) >> 31;
}

/* Clears all the gate flags (gUnk_0300102C), so every gate_flag_set check reads 0 again. */
void clear_gate_flags(void)
{
    gUnk_0300102C = 0;
}

/* Counts the objects in a list whose kind (unk0) equals the given kind. */
s32 obj_list_count_value(struct ObjList *list, u32 kind)
{
    struct Obj *node = list->head;
    u32 count = 0;

    while (node != 0)
    {
        if (node->unk0 == kind)
        {
            count++;
        }
        node = node->unk8;
    }
    return count;
}

/* Empties a list: takes the head node off one at a time (fixing the links of its neighbours, the
 * count and the tail or head when it was the last), then runs that node's behaviour. */
void obj_list_drain(struct ObjList *list)
{
    while (list->head != 0)
    {
        struct Obj *node = list->head;
        struct Obj *prev = node->unk4;

        if (prev != 0)
        {
            if (node->unk8 != 0)
            {
                prev->unk8 = node->unk8;
                node->unk8->unk4 = node->unk4;
            }
            else
            {
                prev->unk8 = 0;
                list->tail = node->unk4;
            }
        }
        else
        {
            if (node->unk8 != 0)
            {
                node->unk8->unk4 = prev;
                list->head = node->unk8;
            }
            else
            {
                list->tail = 0;
                list->head = 0;
            }
        }
        list->count--;
        obj_run_behavior(node);
    }
}

// Unlinks node from list: its neighbours' unk4 (previous) and unk8 (next) links are joined
// around it, head and tail are updated when it was an end, and count goes down. Then the
// node's class handler (unkC) runs on the node's block at cls->unk8 with mode 3.
void obj_list_remove_call(struct ObjList *list, struct Obj *node)
{
    struct Obj *prev = node->unk4;

    if (prev != 0)
    {
        if (node->unk8 != 0)
        {
            prev->unk8 = node->unk8;
            node->unk8->unk4 = node->unk4;
        }
        else
        {
            prev->unk8 = 0;
            list->tail = node->unk4;
        }
    }
    else
    {
        if (node->unk8 != 0)
        {
            node->unk8->unk4 = prev;
            list->head = node->unk8;
        }
        else
        {
            list->tail = 0;
            list->head = 0;
        }
    }
    list->count--;
    if (node != 0)
    {
        struct ObjClass *cls = (struct ObjClass *)node->unkC;

        cls->unkC((u8 *)node + cls->unk8, 3);
    }
}

/* Takes node out of the doubly linked list (unk4 = previous, unk8 = next): its neighbours are joined,
 * list->head or list->tail moves when node was an end, and list->count drops by one. */
void obj_list_unlink(struct ObjList *list, struct Obj *node)
{
    struct Obj *prev = node->unk4;

    if (prev != 0)
    {
        if (node->unk8 != 0)
        {
            prev->unk8 = node->unk8;
            node->unk8->unk4 = node->unk4;
        }
        else
        {
            prev->unk8 = 0;
            list->tail = node->unk4;
        }
    }
    else
    {
        if (node->unk8 != 0)
        {
            node->unk8->unk4 = prev;
            list->head = node->unk8;
        }
        else
        {
            list->tail = 0;
            list->head = 0;
        }
    }
    list->count--;
}

/* Appends obj to the end of the list (the links are unk4 = previous, unk8 = next) and counts it.
 * Does nothing if obj is already in the list. */
void list_insert(struct ObjList *list, struct Obj *obj)
{
    struct Obj *cur = list->head;

    while (cur != 0)
    {
        if (cur == obj)
        {
            return;
        }
        cur = cur->unk8;
    }
    if (list->head == 0)
    {
        obj->unk8 = 0;
        obj->unk4 = 0;
        list->tail = obj;
        list->head = obj;
    }
    else
    {
        list->tail->unk8 = obj;
        obj->unk4 = list->tail;
        obj->unk8 = 0;
        list->tail = obj;
    }
    list->count++;
}

/* Destroys a list object: switches its class to gClassEad8, drains its child list (obj_list_drain) and,
 * when flags bit 0 is set, frees the object. */
void list_destroy(struct Obj *list, u32 flags)
{
    list->unkC = gClassEad8;
    obj_list_drain((struct ObjList *)list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

/* Initialises a new object: sets its class to gClassEad8 and clears its first three words (unk0, unk4, unk8). */
void init_vt_08cdead8(struct Obj *obj)
{
    obj->unkC = gClassEad8;
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk8 = 0;
}

/* Switches the object to the gClassEae8 class, then frees the object when flags bit 0 is set. */
void obj_class_eae8_free(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Sets up an object as a gClassEae8 object: class pointer (unkC) to gClassEae8, the two pointers unk4 and unk8
 * cleared, and unk0 set to the given value. */
void init_vt_08cdeae8(struct Obj *obj, u32 value)
{
    obj->unkC = gClassEae8;
    obj->unk8 = 0;
    obj->unk4 = 0;
    obj->unk0 = value;
}

/* Fills the whole BG and OBJ palettes (256 colours each) with one colour, using CpuFastSet. */
void palette_fill(u16 color)
{
    u32 value = color | (color << 16);

    cpu_fast_set(&value, (void *)BG_PLTT, 0x01000080);
    value = color | (color << 16);
    cpu_fast_set(&value, (void *)OBJ_PLTT, 0x01000080);
}

/* Copies packed graphics from src to dst: the size is read from the packed header, the data is decompressed
   into a temporary buffer (gUnk_03000C84 is the RAM copy of the decompressor), then copied to VRAM and the
   buffer is freed. */
void vram_load_packed(const u8 *src, void *dst)
{
    u32 len = read_varlen_plus1((u8 *)src);
    void *buf = heap_alloc_raw(1, len, gPackedGfxBufferTag);

    gUnk_03000C84(src, buf);
    dma_copy_or_queue(buf, dst, len, 0x10, 2);
    heap_free(buf);
}

// A 16x16-tile 4bpp canvas on a BG layer (tilemap_obj_init): its tiles are drawn in a RAM buffer
// and copied to the char block, with the drawing routines (fill_rect_4bpp_clip up to
// frame_9slice_tiles) copied to RAM.
struct TilemapObj
{
    void *tilesBlock; // heap block of tiles
    u32 *tiles;       // tilesBlock aligned to 32 bytes: 0x2000 bytes of tiles
    void *extraBlock; // heap block of extra, when asked for
    u32 *extra;       // extraBlock aligned to 4 bytes: 0x400 bytes
    u8 *charBase;     // the char block in VRAM
    u16 *mapBase;     // the screen block in VRAM
    u8 *palette;      // its palette in the shadow at 0x02000080
    void *codeBlock;  // heap block of code
    u8 *code;         // codeBlock aligned to 4 bytes: the RAM copy of the drawing routines
    s32 unk24;
    s32 unk28;
    u16 *hofs;        // the layer's scroll shadows
    u16 *vofs;
    u8 hasExtra;
};

extern const u8 gHeapTagTilemapBuf[];
extern const u8 gHeapTagTilemapExtra[];
extern const u8 gHeapTagTilemapTable[];
extern const u32 gUnk_08213BE0[];
extern u16 gUnk_02000008;
extern u16 gUnk_0200000A;
extern u16 gUnk_0200000C;
extern u16 gUnk_0200000E;
extern u16 gUnk_02000010;
extern u16 gUnk_02000014;
extern u16 gUnk_02000018;
extern u16 gUnk_0200001C;
extern void fill_rect_4bpp_clip(void);
extern void frame_9slice_tiles(void);
void cpu_set(const void *src, void *dst, u32 ctl);

extern const u8 gHeapTagWindowText[];
extern u32 gWindowTileGraphics[][8];
extern const u8 gRomPaletteStatus[];
extern const u8 gHeapTagWindowTiles[];
extern const u8 gHeapTagWindowBig[];
extern u8 iwram_overlay[];
extern u32 gDriverParams[];
extern const u8 gUnk_08002D2C[];
void driver_tables_init(void *block, const void *params);
void set_03001074(void *fn);

void cpu_set(const void *src, void *dst, u32 ctl);

void voice_setup_params(void *voice, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u32 i);
void voice_set_data_ptr(void *voice, u32 a, u32 b, void *ptr);

/* The window setup code indexes a DialogObj as an array of s32 words. */
enum DialogWord
{
    WIN_SPRITE = 0,         /* the "more" arrow / choice cursor */
    WIN_VOICE = 2,          /* +8: the text run (struct Voice) */
    WIN_FRAME = 8,          /* +0x20: the frame's tile block, drawn by WIN_FRAME_ROUTINE */
    WIN_X = 10,             /* window x in pixels */
    WIN_Y = 11,             /* window y in pixels */
    WIN_W = 12,             /* window width in tiles */
    WIN_H = 13,             /* window height in tiles */
    WIN_FRAME_ROUTINE = 19, /* frame_9slice_tiles, copied to RAM */
    WIN_SCROLL_X = 20,      /* s16 *: the BG x offset that puts the window at WIN_X */
    WIN_SCROLL_Y = 21,      /* s16 *: the BG y offset that puts the window at WIN_Y */
    WIN_BRANCH_RET = 22,    /* DialogObj.unk58 */
    WIN_WAIT = 23,          /* DialogObj.unk5C */
    WIN_STATE = 24,
    WIN_COUNT = 25,
    WIN_IDX = 26,
    WIN_MAX_IDX = 27,
};

/* Windows stay 4 px inside the 240x160 screen. */
#define WIN_MARGIN 4
#define WIN_MAX_RIGHT  (240 - WIN_MARGIN)
#define WIN_MAX_BOTTOM (160 - WIN_MARGIN)

extern void frame_9slice_tiles(void);
extern void frame_9slice_tiles_routine(void);

struct DlgInput
{
    u8 filler0[2];
    u16 keys; // newly pressed
};

#define DLG_KEY_A          0x01
#define DLG_KEY_B          0x02
#define DLG_KEYS_PREVIOUS  0x60 // left, up
#define DLG_KEYS_NEXT      0x90 // right, down

extern u8 gUnk_03000374[];
extern const u8 *gDialogJumpTargetFlagNonzero;
extern const u8 *gDialogJumpTargetFlagZero;
extern void frame_9slice_tiles_routine(void);
u32 track_run(void *track);
void *memcpy(void *dst, const void *src, unsigned long n);
