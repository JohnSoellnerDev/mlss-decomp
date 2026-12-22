/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

#include "global.h"
#include "struct/room.h"
#include "struct/pair_sub.h"
#include "struct/save_ctl.h"
#include "struct/area_entry.h"
#include "struct/sys_bits88_a.h"
#include "struct/scene_bits20_a.h"
#include "structs.h"
#include "field/obj_child_forward.h"
#include "field/pair_sub_actions.h"
#include "menu/menu_objects.h"
#include "scene/object_defs.h"
#include "scene/pair_frame.h"
#include "scene/scene_entries.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_obj_update.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "effect/effect_state.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "hero/hero_follow.h"
#include "scene/scene_sprites.h"
#include "scene/sprite_nodes.h"
#include "struct/sys.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "stack_arg.h"
#include "field/map_loader.h"
#include "system/agb_main.h"
#include "struct/bro_slot.h"

extern const u8 gSceneObjClass[];
struct MapObj;
extern const u8 gTagTask[];
extern const u8 gTagEffect[];
extern const u8 gHeapTagObjBuf1c[];
extern const u8 gHeapTagObjBuf20[];
extern const u8 gHeapTagObjBuf23c[];
extern const u8 gHeapTagObjBuf24[];
extern void *gSpawnedSceneObj;
extern void *gSpawnedEffect;

/* Frees the object list's buffer (buf3C), frees the RAM-copied sprite routines (release_timers_0908), and
 * clears the model context. */
void run_pending_obj_callbacks(void)
{
    void *buf = gObjLists.buf3C;

    if (buf != NULL)
    {
        heap_free_a(buf);
    }
    release_timers_0908();
    gModelCtx = NULL;
}

/* Flag bits of struct Room (init_scene_obj sets them up). */
struct SceneBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct SceneBitsF9
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct SceneBits121
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

struct SceneBits12C
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 hi6 : 6;
};

struct SceneBits209
{
    u8 b0 : 1;
    u8 mid4 : 4;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct SceneBits246
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 mid3 : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct SceneHalf120
{
    u16 lo10 : 10;
    u16 hi6 : 6;
} __attribute__((packed, aligned(2)));

struct SceneHalfFC
{
    u16 lo7 : 7;
    u16 mid4 : 4;
    u16 hi5 : 5;
};

struct SceneHalf20A
{
    u16 lo7 : 7;
    u16 mid2 : 2;
    u16 hi7 : 7;
};

struct SceneWord208
{
    u32 lo15 : 15;
    u32 mid2 : 2;
    u32 hi15 : 15;
};

#define SCENE_BITS(o, off, type) ((struct type *)((u8 *)(o) + (off)))
/*
 * The same bitfield groups reached as members of the object instead of through a cast pointer:
 * the compiler then forms the group's address at the access itself (after the value of a store).
 * SCENE_MEMBER_U is for groups whose type is word-aligned but that sit at an odd offset.
 */
#define SCENE_MEMBER(o, off, type) \
    (((struct {                    \
         u8 pad[off];              \
         struct type t;            \
     } *)(o))                      \
         ->t)
#define SCENE_MEMBER_U(o, off, type)            \
    (((struct {                                 \
         u8 pad[off];                           \
         struct type t __attribute__((packed)); \
     } *)(o))                                   \
         ->t)
#define SCENE_FIELD(o, off, type) (*(type *)((u8 *)(o) + (off)))

struct SceneLo3
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

struct SceneLo4
{
    u8 lo4 : 4;
    u8 hi4 : 4;
};

struct SceneHalfFA
{
    u16 lo4 : 4;
    u16 b4 : 1;
    u16 mid5 : 5;
    u16 hi6 : 6;
} __attribute__((packed, aligned(2)));

/* SceneUnit.anim (copied whole while the pair's mode is set) */
struct SceneAnim
{
    u8 state;
    u8 filler1[3];
    u32 unk4[4];
    u8 filler14[3];
    u8 flags17;
};

/* A method of a unit's class: called on the unit plus offset. */
struct UnitMethod
{
    s16 offset;
    s16 filler2;
    void *fn;
};

struct UnitClass
{
    u8 filler0[0x20];
    struct UnitMethod update20;
    u8 filler28[0x38 - 0x28];
    struct UnitMethod place38;
    u8 filler40[0x78 - 0x40];
    struct UnitMethod refresh78;
};

/* One flag byte of a SceneUnit (packed, so it takes one byte and is read with ldrb). */
struct UnitBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

/* A word at a halfword-aligned offset: a store to it is done as two halfword stores */
struct SceneWord2
{
    u32 value;
} __attribute__((packed, aligned(2)));

/* The unit flags as unsigned int bitfields (a value assigned to them is not narrowed to a byte first) */
struct UnitBitsW
{
    u32 b0 : 1;
    u32 b1 : 1;
    u32 b2 : 1;
    u32 b3 : 1;
    u32 b4 : 1;
    u32 b5 : 1;
    u32 b6 : 1;
    u32 b7 : 1;
} __attribute__((packed));

struct UnitLo3
{
    u8 lo3 : 3;
    u8 hi5 : 5;
} __attribute__((packed));

struct UnitMid3
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
} __attribute__((packed));

/* An entity of the scene (Room.ents), such as the two bros (sub200 / sub204). */
struct SceneUnit
{
    u8 filler0[2];
    u8 unk2;
    u8 filler3;
    u16 unk4;
    u8 filler6[0xC - 0x6];
    s32 x;
    s32 y;
    s32 z;
    s32 h;
    u8 filler1C[0x24 - 0x1C];
    struct UnitLo3 dir24;
    u8 filler25[0x34 - 0x25];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;
    u8 unk55;
    u8 filler56[0x20C - 0x56];
    struct UnitBitsW flags20C;
    struct UnitBits flags20D;
    struct UnitMid3 kind20E;
    struct UnitBits flags20F;
    struct UnitBits flags210;
    u8 filler211[0x214 - 0x211];
    struct UnitLo3 flags214;
    u8 filler215[0x230 - 0x215];
    s32 unk230;
    s32 unk234;
    s8 unk238;
    u8 filler239[0x25C - 0x239];
    s32 unk25C;
    u8 filler260[0x290 - 0x260];
    void *map290;
    u8 filler294[0x338 - 0x294];
    const struct UnitClass *klass;
    u8 filler33C;
    struct UnitBits flags33D;
    u8 filler33E[0x344 - 0x33E];
    struct SceneUnit *child;
    u8 filler348[0x351 - 0x348];
    struct UnitBits flags351;
    u8 filler352[0x358 - 0x352];
    struct UnitBits flags358;
    u8 filler359[0x368 - 0x359];
    struct SceneAnim *anim;
    u8 filler36C[0x388 - 0x36C];
    struct SceneUnit *partner;
};

/* Sets up a scene object: task, task slot, effect state, RNG seed, buffers and the initial flags. */
struct Room *init_scene_obj(struct Room *obj, u8 kind, const u8 *tag, u32 speed, ByteArg arg5, ByteArg arg6)
{
    u32 a5;
    u32 a6;
    u8 *o;
    u32 noSpeed;
    void **slot;
    void **buf;
    void *task;
    void *effect;
    struct Sys *sys;
    u8 *base;
    u8 *byte;
    u16 *half;
    u32 val;

    o = (u8 *)obj;
    a5 = arg5.value;
    a6 = arg6.value;
    task_insert((struct ListNode *)obj, kind, tag);
    obj->klass = gSceneObjClass;
    noSpeed = 0;
    /* speed -1 means "no speed"; the -1 sits in task until the allocations below reuse it */
    task = (void *)0xFFFFFFFF;
    if (speed == (u32)task)
        noSpeed = 1;
    SCENE_BITS(o, 0xF8, SceneBits)->b1 = noSpeed;

    slot = &obj->taskSlot;
    task = heap_alloc2(0x24, 0, gTagTask, 0);
    task = task_slot_attach(task, 1, 7, (u8 *)gTagTask);
    *slot = task;
    *(struct Room **)(*(u8 **)task + 0x14) = obj;
    set_flag_2_2(*(void **)task);

    slot = (void **)&obj->effect31C;
    effect = heap_alloc2(0x24, 0, gTagEffect, 0);
    effect = init_effect_state(effect, 1, 6, (u8 *)gTagEffect);
    *slot = effect;
    *(struct Room **)(*(u8 **)effect + 0x14) = obj;
    set_flag_2_2(*(void **)effect);

    sys = &gSys;
    mt19937_seed(sys->mt, sys->frameCount1C);
    gSpawnedSceneObj = obj;
    gSpawnedEffect = *slot;
    *(u16 *)0x02000000 = 0;
    *(u8 **)(o + 0xD0) = ((u8 *)&gSys) + 0x3C;

    obj->table = heap_alloc2(0x2C0, 1, gHeapTagObjBuf1c, 1);
    obj->attr20 = heap_alloc2(0x574, 1, gHeapTagObjBuf20, 1);
    buf = (void **)&obj->queue;
    *buf = heap_alloc(0x1000, 1, gHeapTagObjBuf23c, 1);
    obj->blocks = heap_alloc(0x400, 1, gHeapTagObjBuf24, 1);

    SCENE_BITS(o, 0xF8, SceneBits)->b2 = 0;
    SCENE_BITS(o, 0xF8, SceneBits)->b0 = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b3 = a5;
    SCENE_BITS(o, 0x208, SceneBits)->b0 = 1;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->lo2 = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b2 = 0;
    *(u32 *)(o + 0xF0) = 0;
    *(u32 *)(o + 0xE4) = 0;
    SCENE_BITS(o, 0x2B8, SceneBits)->b0 = 0;
    SCENE_BITS(o, 0x2B8, SceneBits)->b4 = 0;
    SCENE_BITS(o, 0x2B8, SceneBits)->b5 = 0;
    *(u32 *)(o + 0x2CC) = 0;
    *(u16 *)(o + 0x11E) = 0;
    SCENE_BITS(o, 0x120, SceneHalf120)->lo10 = 0;
    SCENE_BITS(o, 0x121, SceneBits121)->mid2 = 0;
    SCENE_BITS(o, 0x121, SceneBits121)->b4 = 0;
    SCENE_BITS(o, 0x121, SceneBits121)->b5 = 0;
    *(u16 *)(o + 0x122) = 0;
    *(u16 *)(o + 0x124) = speed;
    *(u16 *)(o + 0x128) = 0;
    SCENE_BITS(o, 0xFC, SceneHalfFC)->mid4 = 0xF;
    SCENE_BITS(o, 0xFD, SceneBits)->b3 = 0;
    SCENE_BITS(o, 0x246, SceneBits246)->b0 = 0;
    SCENE_BITS(o, 0x291, SceneBits)->b0 = 0;
    SCENE_BITS(o, 0x291, SceneBits)->b1 = 0;
    SCENE_BITS(o, 0x2A8, SceneBits)->b6 = 0;
    *(o + 0x2B9) = 0xFF;
    SCENE_BITS(o, 0x2B8, SceneBits)->b6 = 0;
    byte = o + 0x12B;
    val = -1;
    *byte = val;
    SCENE_BITS(o, 0x12C, SceneBits12C)->hi6 = 0x3E;
    SCENE_BITS(o, 0x12C, SceneBits12C)->b1 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b0 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b4 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b5 = 0;
    SCENE_BITS(o, 0xFC, SceneBits)->b2 = 0;
    *(o + 0x10A) = 0;
    SCENE_BITS(o, 0xFC, SceneBits)->b0 = 0;
    *(u16 *)(o + 0x12E) = 0;
    *(u16 *)(o + 0x130) = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b5 = 0;
    {
        u32 lo = (u8)a5;

        SCENE_BITS(o, 0xF9, SceneBitsF9)->b4 = lo ^ 1;
    }
    *(u16 *)(o + 0x27A) = 0;
    *(u16 *)(o + 0x27C) = 0;
    *(u16 *)(o + 0x27E) = 0;
    *(u16 *)(o + 0x280) = 0;
    *(u16 *)(o + 0x282) = 0;
    *(u16 *)(o + 0x284) = 0;
    *(o + 0x28A) = 0x68;
    *(o + 0x28B) = 0x88;
    *(o + 0x28C) = 0x50;
    *(o + 0x28D) = 0x6A;
    *(o + 0x28E) = 0x26;
    *(o + 0x28F) = 0x6A;
    SCENE_BITS(o, 0x208, SceneBits)->b2 = 0;
    SCENE_BITS(o, 0x208, SceneBits)->b3 = 1;
    SCENE_BITS(o, 0x209, SceneBits209)->b0 = 0;
    SCENE_BITS(o, 0x208, SceneBits)->b4 = 0;
    SCENE_BITS(o, 0x208, SceneBits)->b5 = 0;
    SCENE_BITS(o, 0x208, SceneBits)->b6 = 0;
    SCENE_BITS(o, 0x208, SceneBits)->b7 = 0;
    SCENE_BITS(o, 0xF8, SceneBits)->b4 = 1;
    SCENE_BITS(o, 0x209, SceneBits209)->b0 = 0;
    SCENE_BITS(o, 0x208, SceneWord208)->mid2 = 1;
    SCENE_BITS(o, 0x20A, SceneBits20A)->b1 = 0;
    SCENE_BITS(o, 0x20A, SceneBits20A)->b2 = 0;
    SCENE_BITS(o, 0x20A, SceneBits20A)->b3 = 0;
    SCENE_BITS(o, 0x20A, SceneBits20A)->b4 = 0;
    SCENE_BITS(o, 0x20A, SceneBits20A)->hi2 = 0;
    SCENE_BITS(o, 0x2D8, SceneBits2D8)->lo5 = 0x1F;
    *(u16 *)(o + 0x240) = 0x1000;
    SCENE_BITS(o, 0x20A, SceneHalf20A)->mid2 = 0;
    *(u16 *)(o + 0x242) = 0;
    *(u16 *)(o + 0x244) = 0;
    SCENE_BITS(o, 0x20B, SceneBits)->b4 = 0;
    SCENE_BITS(o, 0x20B, SceneBits)->b5 = 0;
    SCENE_BITS(o, 0x20B, SceneBits)->b6 = 0;
    SCENE_BITS(o, 0x20B, SceneBits)->b7 = 0;
    SCENE_BITS(o, 0x20B, SceneBits)->b1 = 1;
    SCENE_BITS(o, 0x209, SceneBits209)->mid4 = 0;
    SCENE_BITS(o, 0x209, SceneBits209)->b5 = 0;
    SCENE_BITS(o, 0x209, SceneBits209)->b6 = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b7 = 0;
    SCENE_BITS(o, 0xFA, SceneBits)->b4 = 1;
    *(o + 0x26C) = 0;
    SCENE_BITS(o, 0x246, SceneBits246)->mid3 = 0;
    SCENE_BITS(o, 0x2A9, SceneBits)->b6 = 0;
    SCENE_BITS(o, 0x2A9, SceneBits)->b7 = 0;
    SCENE_BITS(o, 0xF8, SceneBits)->b3 = a6;
    half = (u16 *)(o + 0x1FA);
    val = 0xFF00;
    *half = val;
    *(u32 *)(o + 0x304) = 0;
    *(u32 *)(o + 0x308) = 0;
    *(u32 *)(o + 0x30C) = 0;
    *(u32 *)(o + 0x310) = 0;
    *(u32 *)(o + 0x314) = 0;
    {
        u16 *p = (u16 *)(o + 0x1F6);
        u32 v = 0xFFFF;

        *p = v;
    }
    *(o + 0x1F8) = 0;
    *(s16 *)(o + 0x2B2) = -2;
    *(u32 *)(o + 0x318) = 0;
    init_obj_slots(obj);

    sys = &gSys;
    sys->unk88A_5 = 1;
    base = gEffectState;
    *(u32 *)(base + 0x528) = 0;
    *(u32 *)(base + 0x530) = 0;
    return obj;
}

/* Destructor of the scene object init_scene_obj builds: frees its menu, tasks, map view, parts,
   children and buffers, its effect state and task slot, turns IRQ callback 2 off, clears the
   gSys flag init_scene_obj set and removes the object's own task. */
void obj_teardown_subs(struct Room *obj, u32 flags)
{
    struct Room *entryTask;
    struct Sys *sys;

    obj->klass = gSceneObjClass;
    if (obj->menu314 != NULL)
    {
        menu_obj_free(obj->menu314, 3);
    }
    if (obj->task30C != NULL)
    {
        task_remove(obj->task30C, 3);
    }
    entryTask = (void *)obj->task310;
    if (entryTask != NULL)
    {
        entryTask->klass = gEntryUpdateTaskClass;
        task_remove((struct ListNode *)entryTask, 3);
    }
    if (obj->block1FC != NULL)
    {
        free_block_if_bit0(obj->block1FC, 3);
    }
    if (obj->mapView != NULL)
    {
        map_view_map_obj_destroy(obj->mapView, 3);
    }
    if (obj->map304 != NULL)
    {
        obj_release_parts(obj->map304, 3);
    }
    destroy_obj_children(obj);
    heap_free_b(obj->table);
    heap_free_b(obj->attr20);
    heap_free_b(obj->queue);
    heap_free_b(obj->blocks);
    if (obj->effect31C != NULL)
    {
        teardown_effect_task((void *)obj->effect31C, 3);
    }
    if (obj->taskSlot != NULL)
    {
        task_slot_release(obj->taskSlot, 3);
    }
    free_effect_state(obj->effect31C);
    run_pending_obj_callbacks();
    set_irq_callback(2, NULL);
    sys = &gSys;
    sys->unk88A_5 = 0;
    task_remove((struct ListNode *)obj, flags);
}

struct MapLayers;
extern const u8 gHeapTagMenuObj[];
extern const u8 gHeapTagMapObj[];
extern const u8 gHeapTagSceneView[];
extern const u8 gHeapTagSceneGfx[];
extern const u8 gHeapTagPartA[];
extern const u8 gHeapTagPartB[];
extern const u8 gOtherBg083a07c0[];
extern const u8 gSceneObjState13Tilemap[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gScript08220949[];

/* Distance in the ground plane between two units (square root from gMathRoutines) */
static inline s32 unit_distance(struct SceneUnit *a, struct SceneUnit *b)
{
    s32 dx = a->x - b->x;
    s32 dy = a->y - b->y;

    return ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
}

/* One step of the scene object's state machine: states 0-13 build the scene over several frames and
 * state 15 updates the running scene (state 14 first sets up the entry move). */
void scene_obj_state_dispatch(struct Room *obj)
{
    s32 i;
    struct SceneAnim animA;
    struct SceneAnim animB;
    u32 noMode; /* 0xFFFE (-2): no mode pending at 0x2B2 */

    if (obj->block1FC != NULL && ((u8 *)obj->block1FC)[0xA] != 0)
        map_view_transition_step(obj->block1FC);

    if (SCENE_MEMBER(obj, 0x2A8, SceneBits).b6 && obj->state == 2)
    {
        if ((s16)SCENE_FIELD(obj, 0x2B4, u16) >= 0)
        {
            start_battle_block(obj);
        }
        else if ((s16)SCENE_FIELD(obj, 0x2B2, u16) >= -1)
        {
            set_obj_12c_field(obj, (s16)SCENE_FIELD(obj, 0x2B2, u16));
            enter_scene_mode2(obj);
            noMode = 0xFFFE;
            SCENE_FIELD(obj, 0x2B2, u16) = noMode;
            return;
        }
        else if (SCENE_MEMBER(obj, 0x2B1, SceneBits121).lo2 == 2 && !SCENE_MEMBER(obj, 0x2A9, SceneBits).b0)
        {
            scene_transition_step(obj);
            return;
        }
    }

    switch (obj->state)
    {
    case 0:
    {
        struct Sys *sys;

        *(u16 *)gBgPaletteShadow = SCENE_FIELD(obj, 0x128, u16);
        *(u16 *)0x05000000 = *(volatile u16 *)((u8 *)obj + 0x128);
        *(u16 *)0x02000000 = 0;
        sys = &gSys;
        sys->palMask = 0;
        SCENE_MEMBER(obj, 0xFB, SceneBits).b2 = 0;
        SCENE_FIELD(obj, 0x12E, u16) = 0;
        SCENE_FIELD(obj, 0x130, u16) = 0;
        SCENE_FIELD(obj, 0x27A, u16) = 0;
        SCENE_FIELD(obj, 0x27C, u16) = 0;
        SCENE_FIELD(obj, 0x27E, u16) = 0;
        SCENE_FIELD(obj, 0x280, u16) = 0;
        SCENE_MEMBER(obj, 0x208, SceneBits).b1 = 1;
        SCENE_MEMBER(obj, 0xF8, SceneBits).b6 = 1;
        SCENE_MEMBER(obj, 0xFA, SceneHalfFA).mid5 = SCENE_MEMBER(obj, 0x208, SceneBitsW).b2;
        SCENE_FIELD(obj, 0xE8, u32) = 0;
        SCENE_FIELD(obj, 0xEC, u32) = 0;
        SCENE_MEMBER(obj, 0x20A, SceneBits).b2 = 0;
        SCENE_MEMBER(obj, 0x20B, SceneBits).b3 = 0;
        if (SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            u8 *base = gSaveImageBuf + (((gSaveSlotCtl.word << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
            struct SaveField *field = (struct SaveField *)(base + 4);
            struct SaveBro *bro;
            u8 *eff;

            SCENE_MEMBER(obj, 0xF8, SceneBits).b6 = field->bitF8;
            SCENE_MEMBER(obj, 0x208, SceneBits).b0 = field->bit208_0;
            SCENE_MEMBER(obj, 0x208, SceneBits).b1 = field->bit208_1;
            SCENE_MEMBER(obj, 0x208, SceneBits).b2 = field->bit208_2;
            SCENE_MEMBER(obj, 0x208, SceneBits).b3 = field->bit208_3;
            SCENE_MEMBER(obj, 0x208, SceneBits).b4 = field->bit208_4;
            SCENE_MEMBER(obj, 0x26B, SceneBits2D8).hi3 = field->hi26B;
            SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 = field->mid246;
            SCENE_MEMBER(obj, 0xFA, SceneHalfFA).mid5 = field->midFA;
            SCENE_MEMBER(obj, 0x208, SceneBits).b6 = field->bit208_6;
            SCENE_MEMBER(obj, 0x208, SceneBits).b7 = field->bit208_7;
            set_link_slot_mask(field->keys);
            eff = gEffectState;
            *(u32 *)(eff + 0x528) = SCENE_MEMBER(obj, 0x208, SceneBits).b2;
            *(u32 *)(eff + 0x530) = SCENE_MEMBER(obj, 0xFA, SceneHalfFA).mid5;
            bro = &field->bros[SCENE_MEMBER(obj, 0x208, SceneBits).b2];
            obj->room = bro->room;
        }
        {
            u8 *eff = gEffectState;

            *(u32 *)(eff + 0x530) = *(u32 *)(eff + 0x528);
        }
        obj->area = &gAreaEntryTable[obj->room];
        {
            u32 areaFlags = obj->area->flags2;
            u32 bit = (areaFlags >> 4) & 1;

            SCENE_MEMBER(obj, 0xFB, SceneBits).b2 = bit;
        }
        obj->unk126 = obj->area->recordSet;
        obj->dataD8 = (u8 *)table_083d8e28(obj->area->unkE);
        obj->blockTable = (void *)table_085213d0(obj->area->unk16);
        obj->e0 = table_083b0dac(obj->room);
        reset_effect_state(obj->effect31C);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->entries, 0x80);
        build_scene_children(obj, obj->unk126);
        if (SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            struct SaveField *field =
                (struct SaveField *)(gSaveImageBuf + (((gSaveSlotCtl.word << 0x1C) >> 0x1E) * 0x6F8 + 0x10) +
                                     4);
            struct SaveBro *bro = &field->bros[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2];
            struct SaveBro *partner;

            obj->subA = obj->entries[SCENE_MEMBER(obj, 0x208, SceneBits).b2];
            obj->subB = obj->entries[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            ((struct SceneUnit *)obj->subA)->unk55 = bro->dir;
            ((struct SceneUnit *)obj->subA)->x = bro->x << 8;
            ((struct SceneUnit *)obj->subA)->y = bro->y << 8;
            ((struct SceneUnit *)obj->subA)->z = bro->z << 8;
            ((struct SceneUnit *)obj->subA)->h = bro->h << 8;
            ((struct SceneUnit *)obj->subA)->flags20C.b5 = 0;
            ((struct SceneUnit *)obj->subA)->flags20C.b6 = ((struct SceneUnit *)obj->subA)->flags20C.b7 =
                SCENE_MEMBER(obj, 0x208, SceneBitsW).b4 ^ 1;
            partner = &field->bros[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            if (partner->room == obj->room)
            {
                ((struct SceneUnit *)obj->subB)->unk55 = partner->dir;
                ((struct SceneUnit *)obj->subB)->x = partner->x << 8;
                ((struct SceneUnit *)obj->subB)->y = partner->y << 8;
                ((struct SceneUnit *)obj->subB)->z = partner->z << 8;
                ((struct SceneUnit *)obj->subB)->h = partner->h << 8;
                ((struct SceneUnit *)obj->subB)->flags20C.b5 = 0;
                ((struct SceneUnit *)obj->subB)->flags20C.b6 = ((struct SceneUnit *)obj->subB)->flags20C.b7 =
                    SCENE_MEMBER(obj, 0x208, SceneBitsW).b4 ^ 1;
                SCENE_MEMBER(obj, 0x2D8, SceneBits2D8).lo5 = 0x1F;
            }
            else
            {
                struct SceneUnit *other;

                SCENE_MEMBER(obj, 0x2D8, SceneBits2D8).lo5 = SCENE_MEMBER(obj, 0x208, SceneBits).b2 ^ 1;
                obj->unk2DA = partner->room;
                SCENE_MEMBER(obj, 0x2D8, SceneBits2D8).hi3 = partner->dir;
                SCENE_FIELD(obj, 0x2DC, s32) = partner->x << 8;
                SCENE_FIELD(obj, 0x2E0, s32) = partner->y << 8;
                SCENE_FIELD(obj, 0x2E4, s32) = partner->z << 8;
                SCENE_FIELD(obj, 0x2E8, s32) = partner->h << 8;
                other = (struct SceneUnit *)obj->subB;
                other->flags20F.b1 = 0;
                other->flags20C.b0 = 0;
            }
            if (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 != 0)
            {
                switch (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3)
                {
                case 1:
                    obj->slots[0].unk12[0] = 0;
                    break;
                case 2:
                    break;
                case 3:
                    obj->slots[1].unk12[0] = 0;
                    break;
                case 4:
                    obj->slots[0].unk12[0] = 0;
                    break;
                }
            }
            if (!SCENE_MEMBER(obj, 0x208, SceneBits).b4)
                obj->slots[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1].unk12[2] = 0;
        }
        obj->move100 = SCENE_MEMBER(obj, 0xFB, SceneBits).b2 ? 0x100 : 0x200;
        SCENE_MEMBER_U(obj, 0xFB, SceneLo3).hi5 = 0x10 >> SCENE_MEMBER(obj, 0xFB, SceneBits).b2;
        build_object_table(obj);
        obj->state = 1;
        break;
    }
    case 1:
    {
        struct Sys *sys;

        *(u16 *)0x02000000 = 0;
        sys = &gSys;
        sys->palMask = 0;
        text_window_open();
        obj->state = 2;
        break;
    }
    case 2:
    {
        struct Sys *sys;
        void **slot;

        *(u16 *)0x02000000 = 0;
        sys = &gSys;
        sys->palMask = 0;
        if (obj->map304 != NULL)
            set_flag_2_2(obj->map304);
        slot = &obj->menu314;
        *slot = menu_obj_init(heap_alloc2(0x5C, 0, gHeapTagMenuObj, 0), 8, gHeapTagMenuObj, 8);
        set_flag_2_2(obj->menu314);
        obj->state = 3;
        break;
    }
    case 3:
    {
        u8 *sys;

        *(u16 *)0x02000000 = 0;
        sys = (u8 *)&gSys;
        *(u32 *)(sys + 0x884) = 0;
        SCENE_MEMBER_U(obj, 0xFA, SceneLo4).lo4 = 0;
        SCENE_FIELD(obj, 0xF0, u32) = 0;
        SCENE_MEMBER(sys, 0x78, SceneHalf120).lo10 = SCENE_MEMBER(obj, 0x120, SceneHalf120).lo10;
        SCENE_MEMBER(sys, 0x79, SceneBits121).mid2 = SCENE_MEMBER(obj, 0x121, SceneBits121).mid2;
        SCENE_MEMBER(sys, 0x79, SceneBits121).b4 = SCENE_MEMBER(obj, 0x121, SceneBits121).b4;
        SCENE_MEMBER(sys, 0x79, SceneBits121).b5 = SCENE_MEMBER(obj, 0x121, SceneBits121).b5;
        SCENE_MEMBER(obj, 0x120, SceneHalf120).lo10 = 0;
        SCENE_MEMBER(obj, 0x121, SceneBits121).mid2 = 0;
        SCENE_MEMBER(obj, 0x121, SceneBits121).b4 = 0;
        SCENE_MEMBER(obj, 0x121, SceneBits121).b5 = 0;
        if (gUnpackTailRoutine == NULL)
            gUnpackTailRoutine = decompress_routine_tail;
        if (obj->map304 != NULL)
        {
            init_obj_bg_layers(obj->map304);
            set_flags_2_3(obj->map304);
        }
        else
        {
            obj->map304 = map_obj_start(heap_alloc2(0x59C, 0, gHeapTagMapObj, 0), 8, (u8 *)gHeapTagMapObj,
                                        obj->room, 0, 0, obj->menu314);
        }
        init_obj_09a8(0x15C0, 0, 1, 0xBE);
        SCENE_MEMBER(obj, 0xF8, SceneBits).b0 = 1;
        obj->state = 4;
        break;
    }
    case 4:
    {
        void **slot;

        if (*(s16 *)(obj->map304 + 0x1C) != 0)
            break;
        slot = &obj->block1FC;
        *slot = clear_byte_0a(heap_alloc2(0xC, 0, gHeapTagSceneView, 0));
        copy_track_limits(obj->map304, 2, (u16 *)((u8 *)obj + 0x286), (u16 *)((u8 *)obj + 0x288));
        obj->state = 5;
        break;
    }
    case 5:
        load_table_13b4(obj);
        obj->state = 6;
        break;
    case 6:
        if (gUnpackQueueCount != 0)
            break;
        load_table_14b8(obj);
        queue_tile_dmas(obj);
        obj->state = 7;
        break;
    case 7:
        load_id_table_13b4(obj, obj->unk126);
        obj->state = 8;
        break;
    case 8:
        if (gUnpackQueueCount != 0)
            break;
        resolve_ids_14b8(obj);
        obj->state = 9;
        break;
    case 9:
        obj_load_resources(obj, obj->unk126);
        obj->state = 10;
        break;
    case 10:
        sprites_obj_setup_sprites(obj, obj->unk126);
        obj_list_pass_0a8c();
        obj->state = 11;
        break;
    case 11:
        update_setup_bg_layer((u32)obj->effect31C, 0xA800, 0xB000);
        init_effect_pool((u32)obj->effect31C, 0x7000, 0xF);
        obj->state = 12;
        break;
    case 12:
        if (gUnpackQueueCount != 0)
            break;
        obj->state = 13;
        break;
    case 13:
        if (obj->room == 0x1C1)
        {
            void *buf = heap_alloc(read_varlen_plus1(gOtherBg083a07c0), 1, gHeapTagSceneGfx, 0);

            gRamDecompressRoutine(gOtherBg083a07c0, buf);
            cpu_fast_set(buf, (void *)0x0600C000, (read_varlen_plus1(gOtherBg083a07c0) << 9) >> 11);
            if (buf != NULL)
                heap_free_a(buf);
            dma_copy_or_queue(gSceneObjState13Tilemap, (void *)0x0600F000, 0x500, 0x20, 0);
            gBg0CntShadow = 0x1E0C;
            SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b2 = 1;
        }
        else
        {
            SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b2 = 0;
        }
        if (SCENE_MEMBER(obj, 0x2A8, SceneBits).b6)
        {
            struct SceneUnit *e;

            if (((struct SceneUnit *)obj->entries[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5])
                    ->kind20E.mid3 == 3)
            {
                e = obj->entries[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5];
                if (e->flags33D.b3)
                {
                    e->child->flags20C.b0 = 0;
                    e->child->flags20F.b1 = 0;
                }
            }
            e = obj->entries[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5];
            switch (SCENE_MEMBER(obj, 0x2B1, SceneBits121).lo2)
            {
            case 0:
                if (!SCENE_MEMBER(obj, 0x2A8, SceneBits).b7)
                {
                    obj_refresh_child_sprite((struct FieldObj *)e);
                    SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b4 = 1;
                }
                break;
            case 1:
                if (!SCENE_MEMBER(obj, 0x2A9, SceneBits).b1 &&
                    SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5 != 0)
                {
                    obj_set_mode_4((u8 *)e);
                    SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b4 = 1;
                }
                break;
            case 2:
                if (!SCENE_MEMBER(obj, 0x2A9, SceneBits).b0)
                    SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b4 = 1;
                break;
            }
        }
        for (i = 0; i < SCENE_FIELD(obj, 0x10B, u8); i++)
        {
            struct SceneUnit *e = obj->entries[i];

            if (e->flags20F.b1)
                ((void (*)(void *))e->klass->update20.fn)((u8 *)e + e->klass->update20.offset);
        }
        {
            void **slot = &obj->task30C;
            struct Room *task = heap_alloc2(0x1C, 0, gHeapTagPartA, 0);

            task_insert((struct ListNode *)task, 8, gHeapTagPartA);
            task->klass = gObjUpdateOamTaskClass;
            *slot = task;
        }
        {
            void **slot = (void **)&obj->task310;
            struct Room *task = heap_alloc2(0x1C, 0, gHeapTagPartB, 0);

            task_insert((struct ListNode *)task, 5, gHeapTagPartB);
            task->klass = gEntryUpdateTaskClass;
            *slot = task;
        }
        obj->subA = obj->entries[SCENE_MEMBER(obj, 0x208, SceneBits).b2];
        obj->subB = obj->entries[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
        obj->subA->partner = obj->subB;
        obj->subB->partner = obj->subA;
        if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
        {
            if (((struct SceneUnit *)obj->subA)->anim->state == 3 ||
                ((struct SceneUnit *)obj->subA)->anim->state == 4 ||
                ((struct SceneUnit *)obj->subA)->anim->state == 14 ||
                ((struct SceneUnit *)obj->subA)->anim->state == 15 ||
                ((struct SceneUnit *)obj->subA)->anim->state == 16 ||
                ((struct SceneUnit *)obj->subA)->anim->state == 17 ||
                SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 5 ||
                SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 6)
            {
                SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 = 0;
                pair_set_mode(obj, 0, 0);
            }
        }
        if (SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            if (SCENE_MEMBER(obj, 0x208, SceneBits).b4)
                pair_turn_and_sample(obj, 0);
        }
        else if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
        {
            update_entity_render(obj);
        }
        else if ((SCENE_FIELD(obj, 0xF8, u16) & 0x810) == 0x810)
        {
            ((struct SceneUnit *)obj->subB)->x = ((struct SceneUnit *)obj->subA)->x;
            ((struct SceneUnit *)obj->subB)->y = ((struct SceneUnit *)obj->subA)->y;
            ((struct SceneUnit *)obj->subB)->z = ((struct SceneUnit *)obj->subA)->z;
            follow_anchor(obj, 1);
        }
        if ((SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || SCENE_MEMBER(obj, 0xF8, SceneBits).b1) &&
            SCENE_MEMBER(obj, 0xF8, SceneBits).b6)
            camera_track_entity(obj, SCENE_MEMBER(obj, 0xFA, SceneHalfFA).mid5, 1);
        else
            obj_set_scroll_target(obj->map304, SCENE_FIELD(obj, 0x27A, u16), SCENE_FIELD(obj, 0x27C, u16));
        SCENE_MEMBER(obj, 0x242, SceneWord2).value = 0xAE;
        if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
            {
                animA = *((struct SceneUnit *)obj->entries[0])->anim;
                animB = *((struct SceneUnit *)obj->entries[1])->anim;
            }
            switch (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3)
            {
            case 0:
                break;
            case 1:
            {
                u32 saved = SCENE_MEMBER(obj, 0x26B, SceneBits2D8).hi3;

                pair_set_mode(obj, SCENE_MEMBER(obj, 0x246, SceneBits246).mid3, 0);
                SCENE_MEMBER(obj, 0x26B, SceneBits2D8).hi3 = saved;
                break;
            }
            case 2:
            case 3:
            case 4:
                pair_set_mode(obj, SCENE_MEMBER(obj, 0x246, SceneBits246).mid3, 0);
                if (animA.state == 10)
                {
                    obj_set_id((struct FieldObj *)obj->subA, 0x1045);
                    SCENE_MEMBER(obj, 0x208, SceneWord208).mid2 = 2;
                    SCENE_MEMBER(obj, 0x246, SceneBits246).b1 = 0;
                    ((struct SceneUnit *)obj->subB)->x = ((struct SceneUnit *)obj->subA)->x;
                    ((struct SceneUnit *)obj->subB)->y = ((struct SceneUnit *)obj->subA)->y;
                    ((struct SceneUnit *)obj->subB)->z = ((struct SceneUnit *)obj->subA)->z;
                    ((struct SceneUnit *)obj->subB)->h = ((struct SceneUnit *)obj->subA)->h + 0x1700;
                    ((struct SceneUnit *)obj->subB)->unk4 = ((struct SceneUnit *)obj->subA)->unk4 = 0x55;
                    ((struct SceneUnit *)obj->subB)->flags351.b6 =
                        ((struct SceneUnit *)obj->subA)->flags351.b6 = 1;
                    ((struct SceneUnit *)obj->subB)->flags358.b3 =
                        ((struct SceneUnit *)obj->subA)->flags358.b3 = 1;
                    ((struct SceneUnit *)obj->subB)->flags20F.b2 = 0;
                }
                break;
            case 7:
                ((struct SceneUnit *)obj->subB)->anim->state = ((struct SceneUnit *)obj->subA)->anim->state =
                    0x13;
                ((struct SceneUnit *)obj->subB)->unk4 = ((struct SceneUnit *)obj->subA)->unk4 = 0xA4;
                ((struct SceneUnit *)obj->subB)->flags358.b3 = ((struct SceneUnit *)obj->subA)->flags358.b3 =
                    1;
                ((struct SceneUnit *)obj->subB)->flags20D.b5 = ((struct SceneUnit *)obj->subA)->flags20D.b5 =
                    1;
                ((struct SceneUnit *)obj->subB)->flags210.b3 = ((struct SceneUnit *)obj->subA)->flags210.b3 =
                    0;
                ((struct SceneUnit *)obj->subB)->flags214.lo3 =
                    ((struct SceneUnit *)obj->subA)->flags214.lo3 = 1;
                SCENE_FIELD(obj, 0x268, u16) = 0;
                ((struct SceneUnit *)obj->subB)->unk2 = ((struct SceneUnit *)obj->subA)->unk2;
                ((struct SceneUnit *)obj->subB)->dir24.lo3 = ((struct SceneUnit *)obj->subA)->dir24.lo3;
                obj_set_id((struct FieldObj *)obj->subB, 0x1038);
                obj_set_id((struct FieldObj *)obj->subA, 0x1050);
                ((struct SceneUnit *)obj->subA)->z = ((struct SceneUnit *)obj->subA)->h =
                    ((struct SceneUnit *)obj->subB)->z = ((struct SceneUnit *)obj->subB)->h = 0;
                SCENE_MEMBER(obj, 0x208, SceneWord208).mid2 = 2;
                break;
            }
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
            {
                *((struct SceneUnit *)obj->entries[0])->anim = animA;
                *((struct SceneUnit *)obj->entries[1])->anim = animB;
            }
        }
        else if (SCENE_MEMBER(obj, 0x246, SceneBits246).b0)
        {
            SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 = 0;
            obj_reset_move_state((struct FieldObj *)obj->subA);
            if (((struct SceneUnit *)obj->subA)->h > 0)
                ((struct SceneUnit *)obj->subA)->h = 0;
            if (SCENE_MEMBER(obj, 0x208, SceneBits).b4)
            {
                obj_reset_move_state((struct FieldObj *)obj->subB);
                if (((struct SceneUnit *)obj->subB)->h > 0)
                    ((struct SceneUnit *)obj->subB)->h = 0;
            }
            pair_set_mode(obj, 0, 0);
            ((void (*)(void *, u32))((struct SceneUnit *)obj->subA)->klass->place38.fn)(
                (u8 *)obj->subA + ((struct SceneUnit *)obj->subA)->klass->place38.offset, 1);
            if (SCENE_MEMBER(obj, 0x208, SceneBits).b4)
            {
                ((struct SceneUnit *)obj->subB)->z = ((struct SceneUnit *)obj->subA)->z;
                ((struct SceneUnit *)obj->subB)->h = ((struct SceneUnit *)obj->subA)->h;
                if (contacts_obj_start_move((struct MoveObj *)obj->subB, 1, 0,
                                            ((struct SceneUnit *)obj->subA)->x / 256,
                                            ((struct SceneUnit *)obj->subA)->y / 256,
                                            ((struct SceneUnit *)obj->subA)->z / 256, obj->move100))
                {
                    while (unit_distance((struct SceneUnit *)obj->subB, (struct SceneUnit *)obj->subA) >
                               0x1000 ||
                           overlaps_entry_lists(obj, obj->subB))
                    {
                        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
                        if (!obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
                            break;
                    }
                    obj_finish_move_step((struct FieldObj *)obj->subB);
                }
                obj->subB->unk34 = ((struct SceneUnit *)obj->subB)->x;
                obj->subB->unk38 = ((struct SceneUnit *)obj->subB)->y;
                obj->subB->unk3C = ((struct SceneUnit *)obj->subB)->z;
                obj->subB->unk40 = ((struct SceneUnit *)obj->subB)->h;
                ((void (*)(void *, u32))((struct SceneUnit *)obj->subB)->klass->place38.fn)(
                    (u8 *)obj->subB + ((struct SceneUnit *)obj->subB)->klass->place38.offset, 1);
            }
            SCENE_MEMBER(obj, 0x246, SceneBits246).b0 = 0;
        }
        reset_0d80_table();
        set_flags_2_3(obj->map304);
        set_flags_2_3(obj->menu314);
        if (!SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b7)
        {
            void *effect = obj->effect31C;
            u32 script;

            if (SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b3)
            {
                script = SCENE_FIELD(obj, 0x2CC, u32);
                if (script == 0)
                    script = (obj->dataD8[3] << 24) | (obj->dataD8[2] << 16) | (obj->dataD8[1] << 8) |
                             obj->dataD8[0];
            }
            else
            {
                script = (u32)(gScript08220949 + 0x5D);
            }
            start_effect(effect, script);
        }
        else
        {
            SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b7 = 0;
        }
        for (i = 0; i < SCENE_FIELD(obj, 0x10B, u8); i++)
        {
            struct SceneUnit *e = obj->entries[i];

            e->map290 = obj->map304;
            if (e->kind20E.mid3 == 3 && e->child != NULL)
                e->child->map290 = obj->map304;
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || (SCENE_FIELD(obj, 0xF8, u8) & 0x12))
            {
                const struct UnitMethod *m = &((struct SceneUnit *)obj->entries[i])->klass->refresh78;

                ((void (*)(void *, u32))m->fn)(obj->entries[i] + m->offset, 1);
            }
        }
        {
            s32 j;

            for (j = 0; j < 8; j++)
                *(void **)(obj->heapBufs[j] + 0x40) = obj->map304;
        }
        if (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 7)
            ((struct SceneUnit *)obj->subA)->unk230 = ((struct SceneUnit *)obj->subA)->unk234 =
                ((struct SceneUnit *)obj->subB)->unk230 = ((struct SceneUnit *)obj->subB)->unk234 = -1;
        if (SCENE_MEMBER(obj, 0x2A8, SceneBits).b6)
        {
            slot_set_mode(0, -1, 0x10);
        }
        else if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || (SCENE_FIELD(obj, 0xF8, u8) & 0x12))
        {
            switch (SCENE_FIELD(obj, 0x2B9, s8))
            {
            case 0:
                slot_reset(0);
                break;
            case -3:
                if ((u8)slot_bit_test(0) && obj->area->unk14 == sys_table_898(0))
                    break;
            case -1:
                set_slot_target(0, obj->area->unk14, 0);
                break;
            default:
                set_slot_target(0, SCENE_FIELD(obj, 0x2B9, s8), -1);
                break;
            case -2:
                break;
            }
            if (SCENE_FIELD(obj, 0x2B9, s8) != 0)
                set_slot_fields(0, 0xFF, 0x10);
        }
        SCENE_MEMBER(obj, 0xF8, SceneBits).b4 = 0;
        SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b3 = 0;
        SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b6 = 0;
        obj->slots[0].unk4 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 1 : 2;
        obj->slots[0].unk6 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 0x100 : 0x200;
        dma_tile_frame((struct TileCtx *)obj, obj->subA);
        if (((struct SceneUnit *)obj->subA)->anim->flags17 & 0x80)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->table + 0x10) + 8) + 0x1100,
                              (void *)(((struct SceneUnit *)obj->subA)->unk54 * 0x400 + 0x06010FC0), 0x80,
                              0x20, 0);
        obj->slots[1].unk4 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 2 : 1;
        obj->slots[1].unk6 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 0x200 : 0x100;
        dma_tile_frame((struct TileCtx *)obj, obj->subB);
        if (((struct SceneUnit *)obj->subB)->anim->flags17 & 0x80)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->table + 0x10) + 8) + 0x1100,
                              (void *)(((struct SceneUnit *)obj->subB)->unk54 * 0x400 + 0x06010FC0), 0x80,
                              0x20, 0);
        obj->state = 15;
        if (SCENE_FIELD(obj, 0x12A, u8) != 3)
            SCENE_FIELD(obj, 0x12A, u8) = 0;
        if (SCENE_MEMBER(obj, 0x2A8, SceneBits).b6 && SCENE_MEMBER(obj, 0x208, SceneBits).b4)
            pair_turn_and_sample(obj, 0);
        apply_test_level(obj);
        if (SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b4)
        {
            if (SCENE_MEMBER(obj, 0x12C, SceneBits12C).hi6 != 0x3E)
                set_slot_fields(0, 0xFF, 8);
            obj->state = 14;
        }
        else
        {
            set_flags_2_3(*obj->effect31C);
            set_flags_2_3(*(void **)obj->taskSlot);
            obj->state = 15;
        }
        SCENE_MEMBER(obj, 0x2A8, SceneBits).b6 = 0;
        SCENE_MEMBER(obj, 0x12C, SceneBits12C).b0 = 0;
        SCENE_MEMBER(obj, 0x12C, SceneBits12C).b1 = 0;
        SCENE_MEMBER(obj, 0x12D, SceneBits).b0 = 0;
        SCENE_MEMBER(obj, 0x12D, SceneBits).b4 = 0;
        SCENE_MEMBER(obj, 0x12C, SceneBits12C).hi6 = 0x3E;
        release_obj_resource_if_idle(obj);
        serial_link_enable();
        gUnpackTailRoutine = NULL;
        gFlowState = 0;
        break;
    case 14:
        set_object_mode(obj, 1, 8, 0, 0xFFFF, 0xFFFF);
        set_flags_2_3(*obj->effect31C);
        set_flags_2_3(*(void **)obj->taskSlot);
        if (SCENE_MEMBER(obj, 0x2A9, SceneBits).b7)
        {
            s32 top;

            if (((struct SceneUnit *)obj->subA)->unk238 != -1)
                top = ((struct SceneUnit *)obj->entries[((struct SceneUnit *)obj->subA)->unk238])->z +
                      ((struct SceneUnit *)obj->entries[((struct SceneUnit *)obj->subA)->unk238])->h;
            else
                top = ((struct SceneUnit *)obj->subA)->z;
            sprites_obj_set_move_target(obj, 1, 0, ((struct SceneUnit *)obj->subA)->x / 256 - 0x78,
                                        (((struct SceneUnit *)obj->subA)->y - top) / 256 -
                                            (((struct SceneUnit *)obj->subA)->unk25C != -1
                                                 ? SCENE_FIELD(obj, 0x28D, u8)
                                                 : SCENE_FIELD(obj, 0x28F, u8)),
                                        0xC00);
            SCENE_MEMBER(obj, 0x2A9, SceneBits).b6 = 1;
        }
        obj->state = 15;
    case 15:
        scene_obj_update(obj);
        break;
    }
}
