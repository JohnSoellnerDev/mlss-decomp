#include "global.h"
#include "ram_routines.h"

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

struct ObjClass
{
    u8 filler0[8];
    s16 unk8;
    u16 unkA;
    void (*unkC)(void *, u32);
};

struct Sprite
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[0x1F - 0x10];
    u8 unk1F; /* attribute byte: the four 2-bit priorities (Prio4Bits) */
};

/* two groups of three child objects after the first word */
struct Triples
{
    u32 unk0;
    struct Obj *kids[2][3];
};

struct Lo2Bits
{
    u8 lo2 : 2;
    u8 rest : 6;
};

/* The four 2-bit priority fields of a sprite's attribute byte (Sprite.unk1F). */
struct Prio4Bits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct Triple
{
    s32 x;
    s32 y;
    s32 z;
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
extern u8 gSys[];
extern const void *gChildTableByLang[];
extern const u8 gClassEac8[];
extern const u8 gObjScript08213936[];
extern const u8 gObjScript08213b8a[];
extern const s16 gAnimLangSingleChild[];
extern const u8 gPackedGfxBufferTag[];
extern u32 gUnk_03001028;
extern void (*gUnk_03000C84)(const u8 *src, void *dst);

void obj_set_class_38fa(struct Obj *obj, u32 mode, u32 offset);
u32 obj_script_step(struct Obj *obj);
void update_obj_sprite_pos(struct Obj *obj, u32 camX, u32 camY);
void obj_release_slots(void *sprite);
void sprite_update_cd0(void *sprite);
void heap_free_b(void *ptr);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
void tween_groups_obj_start_move(struct Obj *obj, u32 dist, u32 target, ByteArg useRam);
void obj_list_drain(struct ObjList *list);
void release_obj_131c(void *sprite);
void obj_load_record(void *sprite, s32 anim, u32 a, u32 b, u32 c);
u32 read_varlen_plus1(const u8 *src);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free(void *ptr);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);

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
    const void **langEntry = langTable + gSys[0x8C0];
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

    obj_script_step(children[0]);
    update_obj_sprite_pos(children[0], 0, 0);
    obj_script_step(children[1]);
    update_obj_sprite_pos(children[1], 0, 0);
    obj_script_step(children[2]);
    update_obj_sprite_pos(children[2], 0, 0);
    obj_script_step(children[3]);
    update_obj_sprite_pos(children[3], 0, 0);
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
u32 obj_triples_done(struct Obj *triples)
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

        obj_script_step(*entry);
        update_obj_sprite_pos(*entry++, 0, 0);
        obj_script_step(*entry);
        update_obj_sprite_pos(*entry, 0, 0);
        obj_script_step(first[2]);
        update_obj_sprite_pos(first[2], 0, 0);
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
u32 obj_slot0_is_empty(struct Obj *obj)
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
    anim = gAnimLangSingleChild[gSys[0x8C0]];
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
            obj_script_step(children[i]);
            update_obj_sprite_pos(children[i], 0, 0);
        }
    }
    if (finishedCount == 3)
        obj->unk0 = 0;
}

/* Runs the behaviour of the group's three child objects (unk4, unk8, unkC), then frees the group
 * when flags bit 0 is set. The register variable pins the group in r5, which the match needs. */
void obj_run_children3_free(struct Obj *group, u32 flags)
{
  register struct Obj *parent asm("r5");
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
        update_obj_sprite_pos(node, camX, camY);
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

/* Sets obj up as an empty list: both links cleared, tween-group vtable installed. */
void obj_init_empty(struct Obj *obj)
{
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk8 = 0;
    obj->unkC = gTweenGroupVtable;
}

/* Clears the low two bits of unk5A, copies the position triple at unk18 to unk30, stores (a, b, c)
   as the home triple at unk24, and sets bit 0 of unk5A when flag is non-zero. */
void obj_set_home_params(struct Obj *obj, u32 a, u32 b, u32 c, ByteArg flag)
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
    tween_groups_obj_start_move(obj, dist, target, (u8)ram);
    obj_set_class_38fa(obj, 4, target);
}

/* Puts the object in a board slot: sets its home position (homeX, homeY, homeZ, with homeFlag), then switches it to class mode 3 with offset. */
void obj_setup_slot(struct Obj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 offset, ByteArg homeFlag)
{
    obj_set_home_params(obj, homeX, homeY, homeZ, homeFlag);
    obj_set_class_38fa(obj, 3, offset);
}

/* Starts a jump tween on obj (height, length, oneWay), then switches it to class mode 2 with length as its offset. */
void tween_start_set_cls38fa(struct Obj *obj, u32 height, u32 length, u8 oneWay)
{
    tween_groups_obj_start_move(obj, height, length, oneWay);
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
    return obj_script_step(obj);
}

/* Points the object at its table (unk44) and clears its two counters (unk40, unk48). */
void obj_set_table_fields(struct Obj *obj, void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
    obj->unk40 = 0;
}

/* Returns 1 when the object is finished: it has no table left (unk44 is null), or its state (unk40) is 1. Otherwise 0. */
u32 obj_is_done(struct Obj *obj)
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
void obj_create_sprite_14(struct Obj *obj, u32 bank, u32 spriteIndex, u32 withSize, s32 recordId, u32 prio)
{
    obj->unk14 = create_obj_de4(bank, spriteIndex, withSize, -1, -1, -1, -1);
    obj_load_record(obj->unk14, recordId, -1, 0, 0);
    sprite_update_cd0(obj->unk14);
    ((struct Lo2Bits *)&((struct Sprite *)obj->unk14)->unk1F)->lo2 = prio & 3;
    ((struct Sprite *)obj->unk14)->unkE = 0xFFFF;
}

void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, s32 anim, u32 prio)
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
u32 gate_flag_set(u16 mask)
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
u32 obj_list_count_value(struct ObjList *list, u32 kind)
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
    u32 len = read_varlen_plus1(src);
    void *buf = heap_alloc_raw(1, len, gPackedGfxBufferTag);

    gUnk_03000C84(src, buf);
    dma_copy_or_queue(buf, dst, len, 0x10, 2);
    heap_free(buf);
}

/* Linear interpolation between from and to in steps: returns from + (to - from) * step / steps, with
   steps at least 1 and step clamped to 0..steps. */
s32 lerp_step_08164EE0(s32 from, s32 to, s32 steps, s32 step)
{
    s32 count = steps;

    if (count <= 0)
    {
        count = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step > count)
    {
        step = count;
    }
    return from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((to - from) * step, count);
}

/* Eases from start to end over `steps` steps (smoothstep: 3t^2 - 2t^3 with t = step / steps),
 * using the game's integer divide from gMathRoutines. */
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step)
{
    s32 divOff;
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 start3;
    s32 first;
    s32 second;

    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step > steps)
    {
        step = steps;
    }
    divOff = (u32)iwram_div - (u32)iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide = (s32 (*)(s32, s32))((u8 *)divide + divOff);
    start3 = start * 3;
    first = divide(divide((end * 3 - start3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 = (s32 (*)(s32, s32))((u8 *)divide2 + divOff);
    second = divide2(divide2(divide2((start - end) * 2 * step, steps) * step, steps) * step, steps);
    return second + first + start;
}

/* Pseudo-random value from the game's LCG (gUnk_03001028 is its seed), scaled by the
   IWRAM math routine: returns a value starting at lo, spread over about span. */
u32 rand_scaled(u32 lo, u32 span)
{
    u32 seed;
    u32 rnd;
    u32 last;
    u32 (*scale)(u32, u32, u32);

    seed = gUnk_03001028 * 0x41c64e6d + 0x3039;
    gUnk_03001028 = seed;
    scale = MATH_ROUTINE(u32 (*)(u32, u32, u32), iwram_math_08199424);
    rnd = (seed & 0x7fffffff) >> 16;
    last = lo - 1;
    return scale(rnd, span - last, last) + lo;
}

/* dst -= src, component by component. */
void vec3_sub_ops(struct Triple *dst, struct Triple *src)
{
    dst->x -= src->x;
    dst->y -= src->y;
    dst->z -= src->z;
}

/* dst = a - b, component by component (the mirror of vec3_add_to). */
void sub_08165020(struct Triple *dst, struct Triple *a, struct Triple *b)
{
    dst->x = a->x - b->x;
    dst->y = a->y - b->y;
    dst->z = a->z - b->z;
}

/* Adds src to dst component by component (dst += src). */
void triple_add(struct Triple *dst, struct Triple *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* Adds two Triples component by component: dst = a + b. dst may be a or b. */
void vec3_add_to(struct Triple *dst, struct Triple *a, struct Triple *b)
{
    dst->x = a->x + b->x;
    dst->y = a->y + b->y;
    dst->z = a->z + b->z;
}

/* Copies src into dst, component by component (dst = src). */
void triple_copy(struct Triple *dst, struct Triple *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Sets all three components of dst to x, y and z. */
void triple_set(struct Triple *dst, s32 x, s32 y, s32 z)
{
    dst->x = x;
    dst->y = y;
    dst->z = z;
}

/* Returns the sum of the object's unk1C, unk3C and unk20 fields (the same as sub_081650A8 plus unk20). */
s32 obj_field_getters(struct Obj *obj)
{
    return obj->unk1C + obj->unk3C + obj->unk20;
}

/* Returns the object's unk20 word (its purpose is not known yet). */
u32 sub_081650A4(struct Obj *obj)
{
    return obj->unk20;
}

/* Returns the object's unk1C plus its unk3C (obj_field_getters adds unk20 to this sum). */
s32 sub_081650A8(struct Obj *obj)
{
    return obj->unk1C + obj->unk3C;
}

/* Returns the object's unk18 field (its 32-bit value at +0x18). */
u32 sub_081650B4(struct Obj *obj)
{
    return obj->unk18;
}

/* Returns the object's unk8 word (its purpose is not known yet). */
u32 sub_081650B8(struct Obj *obj)
{
    return (u32)obj->unk8;
}

/* Returns the object's unk4 pointer (another object it links to; its purpose is not known yet). */
u32 sub_081650BC(struct Obj *obj)
{
    return (u32)obj->unk4;
}

/* Returns the object's unk0 word (its purpose is not known yet). */
u32 sub_081650C0(struct Obj *obj)
{
    return obj->unk0;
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
    u8 *palette;      // its palette in the shadow (gUnk_02000080)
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
extern u8 gUnk_02000080[];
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
void palette_fade16(void *obj, u32 red, u32 green, u32 blue);
void cpu_set(const void *src, void *dst, u32 ctl);

NONMATCH("asm/code_08164468/tilemap_obj_init.s", struct TilemapObj *tilemap_obj_init(struct TilemapObj *obj, u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 pool, ByteArg hasExtra))
{
    u32 extra = hasExtra.value;
    u32 zero;
    s32 i;
    s32 j;
    u16 *map;
    u32 attr;
    u32 size;
    const u8 *tag;
    u8 *code;

    obj->tilesBlock = 0;
    obj->tiles = 0;
    obj->extraBlock = 0;
    obj->extra = 0;
    obj->charBase = 0;
    obj->mapBase = 0;
    obj->palette = 0;
    obj->codeBlock = 0;
    obj->code = 0;
    if (pool == 0)
    {
        size = 0x201F;
        tag = gHeapTagTilemapBuf;
    }
    else
    {
        size = 0x201F;
        tag = gHeapTagTilemapBuf;
    }
    obj->tilesBlock = heap_alloc_raw(1, size, tag);
    obj->tiles = (u32 *)(((u32)obj->tilesBlock + 0x1F) & ~0x1F);
    zero = 0;
    cpu_fast_set(&zero, obj->tiles, 0x01000800);
    obj->hasExtra = extra;
    if (extra != 0)
    {
        obj->extraBlock = heap_alloc_raw(0, 0x403, gHeapTagTilemapExtra);
        obj->extra = (u32 *)(((u32)obj->extraBlock + 3) & ~3);
    }
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    obj->charBase = (u8 *)0x06000000 + charBlock * 0x4000;
    obj->mapBase = map = (u16 *)((u8 *)0x06000000 + screenBlock * 0x800);
    obj->palette = gUnk_02000080 + palette * 0x20;
    attr = palette << 12;
    for (i = 0; i < 0x400; i++)
        map[i] = attr | 0x100;
    for (i = 0; i < 16; i++)
    {
        for (j = 0; j < 16; j++)
            map[i * 32 + j] = (i * 16 + j) | attr;
    }
    palette_fade16(obj, 0x1F, 0x1F, 0x1F);
    cpu_fast_set((void *)gUnk_08213BE0, obj->charBase + 0x2000, 8);
    cpu_fast_set(obj->tiles, obj->charBase, 0x800);
    obj->unk24 = -0x38;
    obj->unk28 = -0x10;
    switch (layer)
    {
    case 0:
        gUnk_02000008 = (screenBlock << 8) | (charBlock << 2);
        obj->hofs = &gUnk_02000010;
        obj->vofs = &gUnk_02000010 + 1;
        break;
    case 1:
        gUnk_0200000A = (screenBlock << 8) | (charBlock << 2) | 1;
        obj->hofs = &gUnk_02000014;
        obj->vofs = &gUnk_02000014 + 1;
        break;
    case 2:
        gUnk_0200000C = (screenBlock << 8) | (charBlock << 2) | 2;
        obj->hofs = &gUnk_02000018;
        obj->vofs = &gUnk_02000018 + 1;
        break;
    case 3:
        gUnk_0200000E = (screenBlock << 8) | (charBlock << 2) | 3;
        obj->hofs = &gUnk_0200001C;
        obj->vofs = &gUnk_0200001C + 1;
        break;
    }
    size = (u32)frame_9slice_tiles - (u32)fill_rect_4bpp_clip;
    obj->codeBlock = heap_alloc_raw(0, size + 3, gHeapTagTilemapTable);
    code = (u8 *)(((u32)obj->codeBlock + 3) & ~3);
    cpu_set(fill_rect_4bpp_clip, code, 0x04000000 | ((size / 4) & 0x1FFFFF));
    obj->code = code;
    return obj;
}
END_NONMATCH

extern const u8 gHeapTagWindowText[];
extern u32 gWindowTileGraphics[][8];
extern const u8 gRomPaletteStatus[];
extern const u8 gHeapTagWindowTiles[];
extern const u8 gHeapTagWindowBig[];
extern u8 iwram_overlay[];
extern u32 gDriverParams[];
extern const u8 gUnk_08002D2C[];
void text_state_alloc(void);
void text_stream_step(void);
void window_build_tiles(s32 *win, u32 (*src)[8]);
void driver_tables_init(void *block, const void *params);
void set_03001074(void *fn);
void lookup_or_alloc_13b4(u32 a, u32 b, s32 c, u32 d);
void lookup_or_alloc_14b8(u32 a, u32 b, s32 c, u32 d);
void find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
NONMATCH("asm/code_08164468/window_obj_setup.s", s32 *window_obj_setup(s32 *win, u16 layer, u16 charBlock, u16 screenBlock, u16 palette))
{
    u32 zero;
    s32 i;
    s32 j;
    u16 *map;
    u32 attr;
    u32 size;
    u32 codeSize;
    const u8 *src;
    u8 *pal;
    u8 *code;
    void *tiles;
    u8 *charBase;
    u32 slot;
    u8 prio;

    text_state_alloc();
    win[7] = 0;
    win[8] = 0;
    win[9] = (s32)heap_alloc_raw(1, 0x120, gHeapTagWindowText);
    window_build_tiles(win, gWindowTileGraphics);
    win[11] = 0;
    win[10] = 0;
    win[13] = 2;
    win[12] = 2;
    win[14] = 0;
    win[15] = 0;
    win[16] = 0;
    win[17] = 0;
    win[18] = 0;
    win[19] = 0;
    win[24] = 1;
    win[23] = 0;
    win[22] = 0;
    win[25] = 0;
    win[26] = 0;
    win[27] = 0;
    *(u16 *)(win + 40) = 0;
    *((u16 *)(win + 40) + 1) = 0;
    charBlock = charBlock <= 0 ? 0 : charBlock > 3 ? 3 : charBlock;
    screenBlock = screenBlock <= 0 ? 0 : screenBlock > 31 ? 31 : screenBlock;
    palette = palette <= 0 ? 0 : palette > 15 ? 15 : palette;
    win[14] = 0x06000000 + charBlock * 0x4000;
    win[15] = 0x06000000 + screenBlock * 0x800;
    win[16] = (s32)(pal = (u8 *)0x02000080 + palette * 0x20);
    src = gRomPaletteStatus;
    if (gSys[0x888] & 6)
        src += 0x20;
    cpu_fast_set((void *)src, pal, 8);
    win[7] = (s32)heap_alloc_raw(1, 0x301F, gHeapTagWindowTiles);
    if (win[7] == 0)
        return win;
    win[8] = (win[7] + 0x1F) & ~0x1F;
    zero = 0;
    cpu_fast_set(&zero, (void *)win[8], 0x01000C00);
    zero = 0;
    cpu_set(&zero, win + 2, 0x05000005);
    map = (u16 *)win[15];
    attr = palette << 12;
    for (i = 0; i < 0x400; i++)
        map[i] = attr | 0x180;
    for (i = 0, tiles = (void *)win[8], charBase = (u8 *)win[14]; i < 12; i++)
    {
        for (j = 0; j < 32; j++)
            map[i * 32 + j] = (i * 32 + j) | (palette << 12);
    }
    cpu_fast_set(tiles, charBase, 0xC00);
    cpu_fast_set((void *)gUnk_08213BE0, (u8 *)win[14] + 0x3000, 8);
    switch (layer)
    {
    case 0:
        gUnk_02000008 = (screenBlock << 8) | (charBlock << 2);
        win[20] = (s32)&gUnk_02000010;
        win[21] = (s32)(&gUnk_02000010 + 1);
        break;
    case 1:
        gUnk_0200000A = (screenBlock << 8) | (charBlock << 2) | 1;
        win[20] = (s32)&gUnk_02000014;
        win[21] = (s32)(&gUnk_02000014 + 1);
        break;
    case 2:
        gUnk_0200000C = (screenBlock << 8) | (charBlock << 2) | 2;
        win[20] = (s32)&gUnk_02000018;
        win[21] = (s32)(&gUnk_02000018 + 1);
        break;
    case 3:
        gUnk_0200000E = (screenBlock << 8) | (charBlock << 2) | 3;
        win[20] = (s32)&gUnk_0200001C;
        win[21] = (s32)(&gUnk_0200001C + 1);
        break;
    }
    size = 0x0819A4F0 - (u32)iwram_overlay;
    win[17] = (s32)heap_alloc_raw(0, size, gHeapTagWindowBig);
    zero = 0;
    cpu_fast_set(&zero, (void *)win[17], 0x01000000 | ((size / 4) & 0x1FFFFF));
    driver_tables_init((void *)win[17], gDriverParams);
    set_03001074(text_stream_step);
    codeSize = (u32)gUnk_08002D2C - (u32)frame_9slice_tiles;
    win[18] = (s32)heap_alloc_raw(0, codeSize + 3, gHeapTagWindowTiles);
    if (win[18] == 0)
        return win;
    code = (u8 *)((win[18] + 3) & ~3);
    cpu_set(frame_9slice_tiles, code, 0x04000000 | ((codeSize / 4) & 0x1FFFFF));
    win[19] = (s32)code;
    lookup_or_alloc_13b4(2, 0x8003, -1, 1);
    lookup_or_alloc_14b8(2, 0x8003, -1, 1);
    find_or_alloc_obj_slots(2, 0x8001, 0, 0, 0, &slot, -1);
    prio = layer & 3;
    win[0] = (s32)create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
    ((struct Lo2Bits *)&((struct Sprite *)win[0])->unk1F)->lo2 = prio;
    ((struct Sprite *)win[0])->unkE = 0xFFFF;
    win[1] = (s32)create_obj_de4(2, 0x8003, 0, -1, -1, -1, -1);
    ((struct Lo2Bits *)&((struct Sprite *)win[1])->unk1F)->lo2 = prio;
    ((struct Sprite *)win[1])->unkE = -1;
    return win;
}
END_NONMATCH

void cpu_set(const void *src, void *dst, u32 ctl);
/*
 * Fills the window's nine 4bpp tiles (win[9], 0x120 bytes, cleared first) from three
 * source tiles: gfx[0] goes to tile 8, gfx[1] to tile 0 and gfx[2] to tile 4. Tiles 1 and
 * 5 are those two flipped vertically, tiles 2 and 3 are gfx[1] transposed, and tiles 6
 * and 7 are gfx[2] mirrored sideways and flipped again.
 */
void window_build_tiles(s32 *win, u32 (*gfx)[8])
{
    u32 zero = 0;
    u32 (*dst)[8];
    s32 i;
    s32 j;

    cpu_set(&zero, (void *)win[9], 0x05000048);
    cpu_fast_set(gfx[1], (void *)win[9], 8);
    cpu_fast_set(gfx[2], ((u32 (*)[8])win[9])[4], 8);
    dst = (u32 (*)[8])win[9];
    for (i = 0; i < 8; i++)
    {
        u32 (*tileBuf)[8] = (u32 (*)[8])win[9];

        tileBuf[1][i] = gfx[1][7 - i];
        tileBuf[5][i] = gfx[2][7 - i];
        for (j = 0; j < 8; j++)
        {
            dst[2][i] |= ((gfx[1][j] >> (i * 4)) & 0xF) << (j * 4);
            dst[3][i] |= ((gfx[1][j] >> (i * 4)) & 0xF) << ((7 - j) * 4);
            dst[6][i] |= ((gfx[2][i] >> (j * 4)) & 0xF) << ((7 - j) * 4);
        }
    }
    for (i = 0; i < 8; i++)
        dst[7][i] = dst[6][7 - i];
    cpu_fast_set(gfx[0], dst[8], 8);
}

void obj_release_tiles(void *obj);
void voice_setup_params(void *voice, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u32 i);
void voice_set_data_ptr(void *voice, u32 a, u32 b, void *ptr);
void obj_flush_tiles(void *obj);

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

/*
 * Lays a frameless window out for a text block: src[0] is the width and src[1] the height in
 * tiles, the text follows at src + 2. The window is kept on screen, the dialog state is reset
 * and the BG is scrolled so the window shows at (x, y). Unlike win_set_layout, no frame is drawn.
 */
void window_layout_plain(s32 *win, u8 *src, s32 x, s32 y)
{
    obj_release_tiles(win);
    win[WIN_X] = x;
    if (x < WIN_MARGIN)
    {
        win[WIN_X] = WIN_MARGIN;
    }
    win[WIN_Y] = y;
    if (y < WIN_MARGIN)
    {
        win[WIN_Y] = WIN_MARGIN;
    }
    win[WIN_W] = src[0];
    win[WIN_H] = src[1];
    if (win[WIN_X] + (win[WIN_W] << 3) > WIN_MAX_RIGHT)
    {
        win[WIN_X] = WIN_MAX_RIGHT - (win[WIN_W] << 3);
    }
    if (win[WIN_Y] + (win[WIN_H] << 3) > WIN_MAX_BOTTOM)
    {
        win[WIN_Y] = WIN_MAX_BOTTOM - (win[WIN_H] << 3);
    }
    voice_setup_params(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 0);
    voice_set_data_ptr(win + WIN_VOICE, 0, 6, src + 2);
    win[WIN_WAIT] = 0;
    win[WIN_BRANCH_RET] = 0;
    win[WIN_COUNT] = 0;
    win[WIN_IDX] = 0;
    win[WIN_MAX_IDX] = 0;
    win[WIN_STATE] = 0;
    obj_release_slots((void *)win[WIN_SPRITE]);
    *(s16 *)win[WIN_SCROLL_X] = -(s16)win[WIN_X];
    *(s16 *)win[WIN_SCROLL_Y] = -(s16)win[WIN_Y];
    obj_flush_tiles(win);
}

extern void frame_9slice_tiles(void);
extern void frame_9slice_tiles_routine(void);

/*
 * Lays a text window out for a text block: src[0] is the text width (the window gets 4 tiles
 * more, 3-30 tiles), src[1] the line height (+2, 3-12 tiles), the text follows at src + 2.
 * The window is kept on screen, its frame is redrawn, the dialog state is reset and the BG
 * is scrolled so the window shows at (x, y).
 */
void win_set_layout(s32 *win, u8 *src, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 lines;

    obj_release_tiles(win);
    win[WIN_X] = x;
    if (x < WIN_MARGIN)
    {
        win[WIN_X] = WIN_MARGIN;
    }
    win[WIN_Y] = y;
    if (y < WIN_MARGIN)
    {
        win[WIN_Y] = WIN_MARGIN;
    }
    w = src[0] + 4;
    if (w > 3)
    {
        if (w > 30)
        {
            w = 30;
        }
    }
    else
    {
        w = 3;
    }
    win[WIN_W] = w;
    lines = src[1];
    // Both branches are the same; the original has the test.
    if (lines == 2 || lines == 4 || lines == 5 || lines + 1 > 12)
    {
        h = lines + 2;
    }
    else
    {
        h = lines + 2;
    }
    if (h > 3)
    {
        if (h > 12)
        {
            h = 12;
        }
    }
    else
    {
        h = 3;
    }
    win[WIN_H] = h;
    if (win[WIN_X] + (win[WIN_W] << 3) > WIN_MAX_RIGHT)
    {
        win[WIN_X] = WIN_MAX_RIGHT - (win[WIN_W] << 3);
    }
    if (win[WIN_Y] + (win[WIN_H] << 3) > WIN_MAX_BOTTOM)
    {
        win[WIN_Y] = WIN_MAX_BOTTOM - (win[WIN_H] << 3);
    }
    voice_setup_params(win + WIN_VOICE, win[WIN_FRAME], 0x20, 0xC,
                       (((0x20 - win[WIN_W]) << 27) + 0xC000000U) >> 24, 0, 0, 6, 1, 2);
    voice_set_data_ptr(win + WIN_VOICE, 0, 6, src + 2);
    // Calls the RAM copy of frame_9slice_tiles_routine.
    ((void (*)(void *))(win[WIN_FRAME_ROUTINE] + ((u32)frame_9slice_tiles_routine - (u32)frame_9slice_tiles)))((u8 *)win + 0x20);
    win[WIN_WAIT] = 0;
    win[WIN_BRANCH_RET] = 0;
    win[WIN_COUNT] = 0;
    win[WIN_IDX] = 0;
    win[WIN_MAX_IDX] = 0;
    win[WIN_STATE] = 0;
    obj_release_slots((void *)win[WIN_SPRITE]);
    *(s16 *)win[WIN_SCROLL_X] = -(s16)win[WIN_X];
    *(s16 *)win[WIN_SCROLL_Y] = -(s16)win[WIN_Y];
    obj_flush_tiles(win);
}

void win_set_layout(s32 *win, u8 *src, s32 x, s32 y);
/* Opens a text window for a message at the anchor (x, y) and places it beside the anchor
 * so it doesn't cover the anchor: the size comes from the message's header bytes (columns, lines),
 * flags & 0xF picks the horizontal position (1: left margin, 2: right edge, else centred on x),
 * flags & 0xF0 == 0x10 picks the 4-tile sprite load, and flags & 0xF00 == 0x100 sets the cursor bit. */
void win_draw_text(s32 *win, u8 *src, s32 x, s32 y, u32 flags)
{
  s32 cols;
  s32 rows;
  s32 textLines;
  s32 widthPx;
  s32 heightPx;
  s32 boxX;
  s32 boxY;
  cols = src[0] + 4;
  if (cols > 3)
  {
    if (cols > 30)
    {
      cols = 30;
    }
  }
  else
  {
    cols = 3;
  }
  widthPx = cols << 3;
  textLines = src[1];
  if ((((textLines == 2) || (textLines == 4)) || (textLines == 5)) || ((textLines + 1) > 12))
  {
    rows = textLines + 2;
  }
  else
  {
    rows = textLines + 2;
  }
  if (rows > 3)
  {
    if (rows > 12)
    {
      rows = 12;
    }
  }
  else
  {
    rows = 3;
  }
  heightPx = rows << 3;
  switch (flags & 0xF)
  {
    case 1:
      boxX = WIN_MARGIN;
      break;

    case 2:
      boxX = WIN_MAX_RIGHT;
      break;

    default:
      boxX = x - (widthPx / 2);
      break;

  }

  boxY = (y - heightPx) - 12;
  if (boxY < WIN_MARGIN)
  {
    if (boxY)
    {
      boxY = y + 12;
    }
    else
    {
      boxY = y + 12;
    }
  }
  if (boxX < WIN_MARGIN)
  {
    boxX = WIN_MARGIN;
  }
  if (boxY < WIN_MARGIN)
  {
    boxY = WIN_MARGIN;
  }
  if ((boxX + widthPx) > WIN_MAX_RIGHT)
  {
    boxX = WIN_MAX_RIGHT - widthPx;
  }
  if ((boxY + heightPx) > WIN_MAX_BOTTOM)
  {
    boxY = WIN_MAX_BOTTOM - heightPx;
  }
  if ((boxX + 16) > x)
  {
    boxX = x - 16;
  }
  else
    if (((boxX + widthPx) - 16) < x)
  {
    boxX = (x - widthPx) + 16;
  }
  if (((boxY - 12) < y) && (((boxY + heightPx) + 12) > y))
  {
    if ((y - boxY) < (heightPx / 2))
    {
      boxY = y + 12;
      if ((boxY + heightPx) > WIN_MAX_BOTTOM)
      {
        boxY = (y - heightPx) - 12;
      }
    }
    else
    {
      boxY = (y - heightPx) - 12;
      if (boxY < WIN_MARGIN)
      {
        boxY = y + 12;
      }
    }
  }
  win_set_layout(win, src, boxX, boxY);
  if ((flags & 0xF0) == 0x10)
  {
    obj_load_record((void *) win[1], 4, -1, 0, 0);
  }
  else
  {
    obj_load_record((void *) win[1], 2, -1, 0, 0);
  }
  if ((flags & 0xF00) == 0x100)
  {
    ((u8 *) win[1])[0x11] |= 0x40;
  }
  sprite_update_cd0((void *) win[1]);
  if ((win[WIN_Y] + ((win[WIN_H] / 2) * 8)) >= y)
  {
    ((union SprPos *) win[1])->xy[1] = win[WIN_Y] + 4;
    ((u8 *) win[1])[0x11] |= 0x80;
  }
  else
  {
    ((union SprPos *) win[1])->xy[1] = (win[WIN_Y] + ((win[WIN_H] - 1) * 8)) + 4;
    ((u8 *) win[1])[0x11] &= 0x7F;
  }
  ((union SprPos *) win[1])->xy[0] = (x <= (win[WIN_X] + 16)) ? (win[WIN_X] + 16) : ((x >= (win[WIN_X] + ((win[WIN_W] - 2) * 8))) ? (win[WIN_X] + ((win[WIN_W] - 2) * 8)) : (x));
}

struct DlgInput
{
    u8 filler0[2];
    u16 keys; // newly pressed
};

#define DLG_KEY_A          0x01
#define DLG_KEY_B          0x02
#define DLG_KEYS_PREVIOUS  0x60 // left, up
#define DLG_KEYS_NEXT      0x90 // right, down

/* text voice state embedded in the dialog object at +8 */
struct Voice
{
    u32 unk0;
    u32 unk4;
    u32 unk8;
    u32 unkC;
    u32 unk10;
};

extern u8 gUnk_03000374[];
extern const u8 *gDialogJumpTargetFlagNonzero;
extern const u8 *gDialogJumpTargetFlagZero;
extern void frame_9slice_tiles_routine(void);
u32 track_run(void *track);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void mem_copy_fast(void *dst, void *src, u32 len);
u32 layout_text_run();

/* One frame of a text window: prints the next character (all of them up to the next stop once
   A is pressed), with the typing sound, and runs the text codes (DLG_*). Returns DIALOG_BUSY
   while it runs, 0 once the text has ended, and after a choice the chosen one (1 for the
   first) or DIALOG_CANCEL for B. */
u32 obj_dialog_step(struct DialogObj *win)
{
    struct DlgInput *input = (struct DlgInput *)gUnk_03000374;
    s32 c; /* the character or text code, then a code's byte argument */

    while (1)
    {
        switch (win->state)
        {
        case DIALOG_PRINTING:
        case DIALOG_FAST:
            if (win->unk5C != 0)
            {
                if ((input->keys & DLG_KEY_A) == 0)
                {
                    win->unk5C--;
                    return DIALOG_BUSY;
                }
                win->unk5C = 0;
                win->state = DIALOG_FAST;
            }
            {
                u32 code;

                c = (u16)track_run((u8 *)win + 8);
                if (c == 0)
                {
                    obj_release_slots(win->sprite);
                    win->state = DIALOG_DONE;
                    continue;
                }
                code = ((c & DLG_CODE_MASK) == DLG_CODE) ? (c & 0x1F) : DLG_CHAR;
                switch (code)
                {
                case DLG_CHAR:
                    if (win->state == DIALOG_FAST)
                    {
                        continue;
                    }
                    if (input->keys & DLG_KEY_A)
                    {
                        win->state = DIALOG_FAST;
                    }
                    if (win->soundOn == 0)
                    {
                        set_slot_value(win->soundId, -1);
                        win->soundOn = 1;
                    }
                    win->unk5C = 1;
                    return DIALOG_BUSY;
                case DLG_PAGE:
                    obj_release_slots(win->sprite);
                    ((void (*)(void *))((u32)win->unk4C + ((u32)frame_9slice_tiles_routine - (u32)frame_9slice_tiles)))((u8 *)win + 0x20);
                    win->unk14 = 0xC;
                    win->unk15 = 0x14;
                    win->unk5C = 0;
                    win->unk58 = 0;
                    win->count = 0;
                    win->idx = win->maxIdx;
                    win->text++;
                    win->state = DIALOG_PRINTING;
                    return DIALOG_BUSY;
                case DLG_FAST:
                    win->state = DIALOG_FAST;
                    continue;
                case DLG_CHOICE:
                    win->pos[win->count][0] = win->unk28 + win->unk14 + 0xB;
                    win->pos[win->count][1] = win->unk2C + win->unk15 - 7;
                    if (win->count == 0)
                    {
                        if (win->soundOn != 0)
                        {
                            sound_stop_song(win->soundId);
                            win->soundOn = 0;
                        }
                    }
                    if (win->count == win->maxIdx)
                    {
                        obj_load_record(win->sprite, 0, -1, 0, 0);
                        sprite_update_cd0(win->sprite);
                        win->sprite->xy[0] = win->pos[win->count][0];
                        win->sprite->xy[1] = win->pos[win->count][1];
                    }
                    win->count++;
                    continue;
                case DLG_END:
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    if (win->unk58 == 0)
                    {
                        obj_release_slots(win->sprite);
                        win->state = DIALOG_DONE;
                        return DIALOG_BUSY;
                    }
                    win->text = win->unk58;
                    win->unk58 = 0;
                    continue;
                case DLG_ALIGN:
                {
                    struct Voice run;
                    s32 x;
                    s32 width;

                    c = *win->text;
                    win->text++;
                    mem_copy_fast(&run, (u8 *)win + 8, 0x14);
                    width = layout_text_run(run, 0) & 0xFFFF;
                    x = 0;
                    switch (c)
                    {
                    case 0:
                        x = 9;
                        break;
                    case 1:
                        x = ((((win->unk34 - 1) << 19) >> 16) - width + 0xA) >> 1;
                        break;
                    case 2:
                        x = (((win->unk34 - 1) << 16) >> 13) - width - 4;
                        break;
                    }
                    voice_set_data_ptr((u8 *)win + 8, 0, (u8)x, (void *)win->text);
                    continue;
                }
                case DLG_WAIT:
                    win->unk5C = *win->text;
                    win->text++;
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    continue;
                case DLG_BRANCH:
                {
                    c = *win->text;

                    win->text++;
                    win->unk58 = win->text;
                    if (c != 0)
                    {
                        win->text = gDialogJumpTargetFlagNonzero;
                    }
                    else
                    {
                        win->text = gDialogJumpTargetFlagZero;
                    }
                    continue;
                }
                case DLG_STOP:
                    if (win->count != 0)
                    {
                        win->state = DIALOG_CHOOSE;
                        win->text++;
                        return DIALOG_BUSY;
                    }
                    if (win->soundOn != 0)
                    {
                        sound_stop_song(win->soundId);
                        win->soundOn = 0;
                    }
                    if (*win->text == 1)
                    {
                        obj_load_record(win->sprite, 6, -1, 0, 0);
                    }
                    else
                    {
                        obj_load_record(win->sprite, 1, -1, 0, 0);
                    }
                    sprite_update_cd0(win->sprite);
                    // the arrow goes in the window's bottom right corner
                    win->sprite->xy[0] = win->unk28 + (win->unk30 << 3) - 8;
                    win->sprite->xy[1] = win->unk2C + (win->unk34 << 3) - 8;
                    win->state = DIALOG_WAIT_KEY;
                    win->text++;
                    return DIALOG_BUSY;
                default:
                    obj_release_slots(win->sprite);
                    win->state = DIALOG_DONE;
                    return DIALOG_BUSY;
                }
            }
            break;
        case DIALOG_WAIT_KEY:
            if (input->keys & DLG_KEY_A)
            {
                obj_release_slots(win->sprite);
                win->state = DIALOG_PRINTING;
                continue;
            }
            return DIALOG_BUSY;
        case DIALOG_CHOOSE:
            if (input->keys & DLG_KEYS_PREVIOUS)
            {
                win->idx--;
                if (win->idx < 0)
                {
                    win->idx = win->count - 1;
                }
                set_slot_value(0x4E, -1);
            }
            else if (input->keys & DLG_KEYS_NEXT)
            {
                win->idx++;
                if (win->idx >= win->count)
                {
                    win->idx = 0;
                }
                set_slot_value(0x4E, -1);
            }
            win->sprite->xy[0] = win->pos[win->idx][0];
            win->sprite->xy[1] = win->pos[win->idx][1];
            if (input->keys & DLG_KEY_A)
            {
                set_slot_value(0x60, -1);
                obj_release_slots(win->sprite);
                win->state = DIALOG_PRINTING;
                return win->idx + 1;
            }
            if (input->keys & DLG_KEY_B)
            {
                set_slot_value(0x60, -1);
                obj_release_slots(win->sprite);
                win->state = DIALOG_PRINTING;
                return DIALOG_CANCEL;
            }
            return DIALOG_BUSY;
        case DIALOG_DONE:
        default:
            return 0;
        }
    }
}
