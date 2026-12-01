#include "global.h"

struct ObjListHeadX
{
    u8 filler0[0x3C];
    void *buf3C;
};

struct SysBits88A
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct ModelCtx;

/* The scene object init_scene_obj builds and obj_teardown_subs tears down. */
struct SceneObj
{
    u8 filler0[0x18];
    const void *klass;          /* class table */
    void *key1C;                /* 0x2C0-byte buffer */
    void *attr20;               /* 0x574-byte buffer */
    void *ptr24;                /* 0x400-byte buffer */
    u8 filler28[0x1FC - 0x28];
    void *block1FC;             /* freed with free_block_if_bit0 */
    u8 filler200[0x23C - 0x200];
    void *ptr23C;               /* 0x1000-byte buffer */
    u8 filler240[0x304 - 0x240];
    void *parts;                /* obj_release_parts */
    void *mapView;              /* map_view_map_obj_destroy */
    void *task30C;
    void *entryTask;            /* entry update task (gEntryUpdateTaskClass) */
    void *menu;                 /* menu_obj_free */
    u8 filler318[0x31C - 0x318];
    void *effect;               /* effect state task (gTagEffect) */
    void *taskSlot;             /* task slot (gTagTask) */
};

extern struct ObjListHeadX gUnk_0203FFB8;
extern struct ModelCtx *gModelCtx;
extern const u8 gSceneObjClass[];
extern const u8 gEntryUpdateTaskClass[];
extern u8 gSys[];
void *heap_free_a(void *p);
void release_timers_0908(void *arg);
void menu_obj_free(void *obj, u32 kind);
void task_remove(void *node, u32 kind);
void free_block_if_bit0(void *block, u32 flags);
void map_view_map_obj_destroy(void *obj, u32 arg);
void obj_release_parts(void *parts, u32 mode);
void destroy_obj_children(struct SceneObj *obj);
void heap_free_b(void *p);
void teardown_effect_task(void *obj, u32 flags);
void task_slot_release(void *slot, u32 flags);
void free_effect_state(void *p);
void set_irq_callback(u32 kind, void *cb);
void task_insert(void *node, u8 kind, u32 data);
void *heap_alloc2(u32 size, u32 pool, const void *tag, u32 clear);
void *heap_alloc(u32 size, u32 mode, const void *tag, u32 flags);
void *task_slot_attach(void *heap, u32 a, u32 b, const void *tag);
void *init_effect_state(void *heap, u32 a, u32 b, const void *tag);
void set_flag_2_2(void *p);
void mt19937_seed(u32 state, u32 seed);
void init_obj_slots(struct SceneObj *obj);
extern const u8 gTagTask[];
extern const u8 gTagEffect[];
extern const u8 gHeapTagObjBuf1c[];
extern const u8 gHeapTagObjBuf20[];
extern const u8 gHeapTagObjBuf23c[];
extern const u8 gHeapTagObjBuf24[];
extern void *gUnk_03000D7C;
extern void *gUnk_03000D78;
extern u8 *gEffectState;

/* Frees the object list's buffer (buf3C), hands the result to release_timers_0908, and clears the model context. */
void run_pending_obj_callbacks(void)
{
    void *buf = gUnk_0203FFB8.buf3C;
    void *timers = buf;

    if (buf != 0)
    {
        timers = heap_free_a(buf);
    }
    release_timers_0908(timers);
    gModelCtx = 0;
}

typedef union __attribute__((packed)) { u8 value; } ByteArgX __attribute__((transparent_union));

static inline void and8(u8 *p, s32 m)
{
    s32 b = *p;

    b &= m;
    *p = b;
}

static inline void or8(u8 *p, s32 m)
{
    s32 b = *p;

    b |= m;
    *p = b;
}

static inline void and16(u16 *p, s32 m)
{
    s32 b = *p;

    b &= m;
    *p = b;
}

/* Flag bits of struct SceneObj (init_scene_obj sets them up). */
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
};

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
};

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

struct SceneBits20A
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hi2 : 2;
    u8 b7 : 1;
};

struct SceneBits246
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 mid3 : 3;
    u8 hi3 : 3;
};

struct SceneBits2D8
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct SceneHalf120
{
    u16 lo10 : 10;
    u16 hi6 : 6;
};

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
#define SCENE_FIELD(o, off, type) (*(type *)((u8 *)(o) + (off)))

struct InitLocals
{
    u32 a5;
    u32 a6;
    u8 *pf8;
    u8 flag;
    u8 filler[3];
    u8 *p246;
};

NONMATCH("asm/code_08021FE8/init_scene_obj.s", struct SceneObj *init_scene_obj(struct SceneObj *obj, u8 kind, u32 arg2, u32 speed, ByteArgX arg5, ByteArgX arg6))
{
    u32 a5;
    u32 a6;
    u8 *o;
    void **slot;
    void **buf;
    void *task;
    void *effect;
    u8 *sys;
    u8 *base;
    u32 noSpeed;

    o = (u8 *)obj;
    a5 = arg5.value;
    a6 = arg6.value;
    task_insert(obj, kind, arg2);
    obj->klass = gSceneObjClass;
    noSpeed = 0;
    if (speed == 0xFFFFFFFF)
        noSpeed = 1;
    SCENE_BITS(o, 0xF8, SceneBits)->b1 = noSpeed;

    slot = (void **)&obj->taskSlot;
    task = heap_alloc2(0x24, 0, gTagTask, 0);
    task = task_slot_attach(task, 1, 7, gTagTask);
    *slot = task;
    *(struct SceneObj **)(*(u8 **)task + 0x14) = obj;
    set_flag_2_2(*(void **)task);

    slot = (void **)&obj->effect;
    effect = heap_alloc2(0x24, 0, gTagEffect, 0);
    effect = init_effect_state(effect, 1, 6, gTagEffect);
    *slot = effect;
    *(struct SceneObj **)(*(u8 **)effect + 0x14) = obj;
    set_flag_2_2(*(void **)effect);

    sys = gSys;
    mt19937_seed(*(u32 *)(sys + 0x8D0), *(u32 *)(sys + 0x1C));
    gUnk_03000D7C = obj;
    gUnk_03000D78 = *slot;
    *(u16 *)0x02000000 = 0;
    *(u8 **)(o + 0xD0) = gSys + 0x3C;

    obj->key1C = heap_alloc2(0x2C0, 1, gHeapTagObjBuf1c, 1);
    obj->attr20 = heap_alloc2(0x574, 1, gHeapTagObjBuf20, 1);
    buf = &obj->ptr23C;
    *buf = heap_alloc(0x1000, 1, gHeapTagObjBuf23c, 1);
    obj->ptr24 = heap_alloc(0x400, 1, gHeapTagObjBuf24, 1);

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
    *(u8 *)(o + 0x2B9) = 0xFF;
    SCENE_BITS(o, 0x2B8, SceneBits)->b6 = 0;
    *(s8 *)(o + 0x12B) = -1;
    SCENE_BITS(o, 0x12C, SceneBits12C)->hi6 = 0x3E;
    SCENE_BITS(o, 0x12C, SceneBits12C)->b1 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b0 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b4 = 0;
    SCENE_BITS(o, 0x12D, SceneBits)->b5 = 0;
    SCENE_BITS(o, 0xFC, SceneBits)->b2 = 0;
    *(u8 *)(o + 0x10A) = 0;
    SCENE_BITS(o, 0xFC, SceneBits)->b0 = 0;
    *(u16 *)(o + 0x12E) = 0;
    *(u16 *)(o + 0x130) = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b5 = 0;
    SCENE_BITS(o, 0xF9, SceneBitsF9)->b4 = a5 ^ 1;
    *(u16 *)(o + 0x27A) = 0;
    *(u16 *)(o + 0x27C) = 0;
    *(u16 *)(o + 0x27E) = 0;
    *(u16 *)(o + 0x280) = 0;
    *(u16 *)(o + 0x282) = 0;
    *(u16 *)(o + 0x284) = 0;
    *(u8 *)(o + 0x28A) = 0x68;
    *(u8 *)(o + 0x28B) = 0x88;
    *(u8 *)(o + 0x28C) = 0x50;
    *(u8 *)(o + 0x28D) = 0x6A;
    *(u8 *)(o + 0x28E) = 0x26;
    *(u8 *)(o + 0x28F) = 0x6A;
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
    *(u8 *)(o + 0x26C) = 0;
    SCENE_BITS(o, 0x246, SceneBits246)->mid3 = 0;
    SCENE_BITS(o, 0x2A9, SceneBits)->b6 = 0;
    SCENE_BITS(o, 0x2A9, SceneBits)->b7 = 0;
    SCENE_BITS(o, 0xF8, SceneBits)->b3 = a6;
    *(u16 *)(o + 0x1FA) = 0xFF00;
    ((u32 *)o)[0xC1] = 0;
    ((u32 *)o)[0xC2] = 0;
    ((u32 *)o)[0xC3] = 0;
    ((u32 *)o)[0xC4] = 0;
    ((u32 *)o)[0xC5] = 0;
    *(u16 *)(o + 0x1F6) = 0xFFFF;
    *(u8 *)(o + 0x1F8) = 0;
    *(s16 *)(o + 0x2B2) = -2;
    *(u32 *)(o + 0x318) = 0;
    init_obj_slots(obj);

    sys = gSys;
    ((struct SysBits88A *)&sys[0x88A])->bit5 = 1;
    base = gEffectState;
    *(u32 *)(base + 0x528) = 0;
    *(u32 *)(base + 0x530) = 0;
    return obj;
}
END_NONMATCH

/* Destructor of the scene object init_scene_obj builds: frees its menu, tasks, map view, parts,
   children and buffers, its effect state and task slot, turns IRQ callback 2 off, clears the
   gSys flag init_scene_obj set and removes the object's own task. */
void obj_teardown_subs(struct SceneObj *obj, u32 flags)
{
    struct SceneObj *entryTask;
    u8 *sys;

    obj->klass = gSceneObjClass;
    if (obj->menu != 0)
    {
        menu_obj_free(obj->menu, 3);
    }
    if (obj->task30C != 0)
    {
        task_remove(obj->task30C, 3);
    }
    entryTask = obj->entryTask;
    if (entryTask != 0)
    {
        entryTask->klass = gEntryUpdateTaskClass;
        task_remove(entryTask, 3);
    }
    if (obj->block1FC != 0)
    {
        free_block_if_bit0(obj->block1FC, 3);
    }
    if (obj->mapView != 0)
    {
        map_view_map_obj_destroy(obj->mapView, 3);
    }
    if (obj->parts != 0)
    {
        obj_release_parts(obj->parts, 3);
    }
    destroy_obj_children(obj);
    heap_free_b(obj->key1C);
    heap_free_b(obj->attr20);
    heap_free_b(obj->ptr23C);
    heap_free_b(obj->ptr24);
    if (obj->effect != 0)
    {
        teardown_effect_task(obj->effect, 3);
    }
    if (obj->taskSlot != 0)
    {
        task_slot_release(obj->taskSlot, 3);
    }
    free_effect_state(obj->effect);
    run_pending_obj_callbacks();
    set_irq_callback(2, 0);
    sys = gSys;
    ((struct SysBits88A *)&sys[0x88A])->bit5 = 0;
    task_remove(obj, flags);
}

ASM_FUNC("asm/code_08021FE8/scene_obj_state_dispatch.s", void scene_obj_state_dispatch(void))
