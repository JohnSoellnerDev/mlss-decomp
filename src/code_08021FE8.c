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
struct SceneUnit;

/* One of the pair's two slots (SceneObj + 0x20C). */
struct SceneSlot
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x12 - 0x8];
    u8 unk12;
    u8 filler13;
    u8 unk14;
    u8 filler15[0x18 - 0x15];
};

struct SceneObj
{
    u8 state;                   /* scene_obj_state_dispatch's state */
    u8 filler1[0x18 - 0x1];
    const void *klass;          /* class table */
    void *key1C;                /* 0x2C0-byte buffer */
    void *attr20;               /* 0x574-byte buffer */
    void *ptr24;                /* 0x400-byte buffer */
    struct SceneUnit *ents[32]; /* the scene's entities; the bros come first */
    u8 *bufsA8[8];
    u8 fillerC8[0xD4 - 0xC8];
    const u8 *areaD4;           /* the room's gAreaEntryTable entry */
    u8 *dataD8;
    void *dataDC;
    void *dataE0;
    u8 fillerE4[0x100 - 0xE4];
    u16 unk100;
    u8 filler102[0x124 - 0x102];
    u16 unk124;                 /* the room (index into gAreaEntryTable) */
    u16 unk126;
    u8 filler128[0x1FC - 0x128];
    void *block1FC;             /* freed with free_block_if_bit0 */
    struct SceneUnit *sub200;   /* the leading bro */
    struct SceneUnit *sub204;   /* the other one */
    u8 filler208[0x20C - 0x208];
    struct SceneSlot slots[2];
    void *ptr23C;               /* 0x1000-byte buffer */
    u8 filler240[0x2DA - 0x240];
    u16 unk2DA;                 /* the other bro's room while he waits elsewhere */
    u8 filler2DC[0x304 - 0x2DC];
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
} __attribute__((packed));

/* The same eight flags read as unsigned int bitfields (the value comes out word-sized) */
struct SceneBitsW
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
} __attribute__((packed));

struct SceneBits2D8
{
    u8 lo5 : 5;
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
#define SCENE_MEMBER(o, off, type) (((struct { u8 pad[off]; struct type t; } *)(o))->t)
#define SCENE_MEMBER_U(o, off, type) (((struct { u8 pad[off]; struct type t __attribute__((packed)); } *)(o))->t)
#define SCENE_FIELD(o, off, type) (*(type *)((u8 *)(o) + (off)))

/* The palette shadow at gUnk_02000080 (copied to PLTT). */
struct PalBuffer
{
    u16 bg[0x100];
    u16 obj[0x100];
};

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

struct SceneMid3
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct SceneHalfFA
{
    u16 lo4 : 4;
    u16 b4 : 1;
    u16 mid5 : 5;
    u16 hi6 : 6;
} __attribute__((packed, aligned(2)));

/* A bro's place in a save slot's field state (as in code_08025650.c) */
struct SaveBro
{
    u16 room;
    u32 dir : 3;
    u32 rest2 : 13;
    s16 x;
    s16 y;
    s16 z;
    s16 h;
};

/* The field state a save slot keeps (save slot + 4, written by obj_fill_sprite_entry) */
struct SaveField
{
    u32 bitF8 : 1;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1;
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 hi26B : 3;
    u32 unk9 : 1;
    u32 mid246 : 3;
    u32 midFA : 5;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u32 keys : 10;
    u32 unk30 : 2;
    struct SaveBro bros[2];
};

/* gUnk_03000D40: save/session state bits; bits 2-3 pick the save slot. */
struct SaveCtl
{
    u8 lo2 : 2;
    u8 slot : 2;
    u8 rest : 4;
};

/* The selected save slot's field state (slots sit 0x6F8 apart from 0x10, field at +4). */
#define CUR_SAVE_FIELD ((struct SaveField *)((u8 *)gUnk_03000FFC + ((struct SaveCtl *)&gUnk_03000D40)->slot * 0x6F8 + 0x14))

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

/* An entity of the scene (SceneObj.ents), such as the two bros (sub200 / sub204). */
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

/* Calls method m of unit u's class with the argument(s) that follow. */
#define UNIT_CALL(u, m, ...) ((void (*)())(u)->klass->m.fn)((u8 *)(u) + (u)->klass->m.offset, ##__VA_ARGS__)

/* Sets up a scene object: task, task slot, effect state, RNG seed, buffers and the initial flags. */
struct SceneObj *init_scene_obj(struct SceneObj *obj, u8 kind, u32 arg2, u32 speed, ByteArgX arg5, ByteArgX arg6)
{
    u32 a5;
    u32 a6;
    u8 *o;
    u32 noSpeed;
    void **slot;
    void **buf;
    void *task;
    void *effect;
    u8 *sys;
    u8 *base;
    u8 *byte;
    u16 *half;
    u32 val;

    o = (u8 *)obj;
    a5 = arg5.value;
    a6 = arg6.value;
    task_insert(obj, kind, arg2);
    obj->klass = gSceneObjClass;
    noSpeed = 0;
    /* speed -1 means "no speed"; the -1 sits in task until the allocations below reuse it */
    task = (void *)0xFFFFFFFF;
    if (speed == (u32)task)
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
    byte = o + 0x12B;
    val = -1;
    *(s8 *)byte = val;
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

void map_view_transition_step(void *view);
void start_battle_block(struct SceneObj *obj);
void set_obj_12c_field(struct SceneObj *obj, u32 menuId);
void enter_scene_mode2(struct SceneObj *obj);
void scene_transition_step(struct SceneObj *obj);
void set_link_slot_mask(u32 mask);
u8 *table_083d8e28(u16 id);
void *table_085213d0(u16 id);
void *table_083b0dac(u16 id);
void reset_effect_state(void *effect);
void build_scene_children(struct SceneObj *obj, u32 def);
void build_object_table(struct SceneObj *obj);
void text_window_open(void);
void *menu_obj_init(void *obj, u32 a, const void *tag, u32 c);
void init_obj_bg_layers(void *map);
void set_flags_2_3(void *p);
void *map_obj_start(void *obj, u32 a, const void *tag, u32 c, s32 x, s32 y, void *d);
void init_obj_09a8(u32 a, u32 b, u32 c, u32 d);
void *clear_byte_0a(void *p);
void copy_track_limits(void *map, u16 track, u16 *outA, u16 *outB);
void load_table_13b4(struct SceneObj *obj);
void load_table_14b8(struct SceneObj *obj);
void queue_tile_dmas(struct SceneObj *obj);
void load_id_table_13b4(struct SceneObj *obj, u16 bank);
void resolve_ids_14b8(struct SceneObj *obj);
void obj_load_resources(struct SceneObj *obj, u16 def);
void sprites_obj_setup_sprites(struct SceneObj *obj, u16 def);
void obj_list_pass_0a8c(void);
void update_setup_bg_layer(void *effect, u32 a, u32 b);
void init_effect_pool(void *effect, u32 a, u32 b);
u32 read_varlen_plus1(const void *src);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
void dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags);
void obj_refresh_child_sprite(struct SceneUnit *e);
void obj_set_mode_4(struct SceneUnit *e);
void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag);
void pair_turn_and_sample(struct SceneObj *obj, u32 mode);
void update_entity_render(struct SceneObj *obj);
void follow_anchor(struct SceneObj *obj, u32 mode);
void camera_track_entity(struct SceneObj *obj, s32 idx, u32 snap);
void obj_set_scroll_target(void *map, u16 x, u16 y);
void obj_set_id(struct SceneUnit *u, u32 id);
void obj_reset_move_state(struct SceneUnit *u);
u8 contacts_obj_start_move(struct SceneUnit *u, s32 kind, s32 relative, s32 x, s32 y, s32 z, u16 speed);
void advance_obj_motion(struct SceneUnit *u, struct SceneUnit **ents);
u8 obj_flags_2b5_07_set(struct SceneUnit *u);
u8 overlaps_entry_lists(struct SceneObj *obj, struct SceneUnit *u);
void obj_finish_move_step(struct SceneUnit *u);
void reset_0d80_table(void);
void start_effect(void *effect, u32 script);
void slot_set_mode(u32 slot, u32 volume, u8 frames);
void slot_reset(u32 id);
u8 slot_bit_test(u32 slot);
u32 sys_table_898(u32 slot);
void set_slot_target(u32 slot, u32 song, s32 volume);
void set_slot_fields(u32 idx, u8 level, u8 period);
void dma_tile_frame(struct SceneObj *obj, struct SceneUnit *u);
void apply_test_level(struct SceneObj *obj);
void release_obj_resource_if_idle(struct SceneObj *obj);
void serial_link_enable(void);
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, u16 drawArgB, u16 blockMaskLo, u16 blockMaskHi);
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, u32 speed);
void scene_obj_update(struct SceneObj *obj);
extern u16 gUnk_02000080[];
extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern const u8 gAreaEntryTable[];
extern u8 *gMemRoutines;
extern u8 *gMathRoutines;
extern u32 gUnk_03000C78;
void sub_0800063C(void);
extern const u8 gHeapTagMenuObj[];
extern const u8 gHeapTagMapObj[];
extern const u8 gHeapTagSceneView[];
extern const u8 gHeapTagSceneGfx[];
extern const u8 gHeapTagPartA[];
extern const u8 gHeapTagPartB[];
extern const u8 gObjUpdateOamTaskClass[];
extern u8 gUnk_03000C80;
extern const u8 gOtherBg083a07c0[];
extern const u8 gSceneObjState13Tilemap[];
extern u32 (*gUnk_03000C84)();
extern u16 gUnk_02000008;
extern const u8 gScript08220949[];
extern u8 gFlowState;

/* Distance in the ground plane between two units (square root from gMathRoutines) */
static inline s32 unit_distance(struct SceneUnit *a, struct SceneUnit *b)
{
    s32 dx = a->x - b->x;
    s32 dy = a->y - b->y;

    return ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
}

/* One step of the scene object's state machine: states 0-13 build the scene over several frames and
 * state 15 updates the running scene (state 14 first sets up the entry move). */
void scene_obj_state_dispatch(struct SceneObj *obj)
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
        u8 *sys;

        *gUnk_02000080 = SCENE_FIELD(obj, 0x128, u16);
        *(u16 *)0x05000000 = *(volatile u16 *)((u8 *)obj + 0x128);
        *(u16 *)0x02000000 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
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
            u8 *base = (u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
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
            obj->unk124 = bro->room;
        }
        {
            u8 *eff = gEffectState;

            *(u32 *)(eff + 0x530) = *(u32 *)(eff + 0x528);
        }
        obj->areaD4 = gAreaEntryTable + obj->unk124 * 24;
        {
            u32 areaFlags = obj->areaD4[2];
            u32 bit = (areaFlags >> 4) & 1;

            SCENE_MEMBER(obj, 0xFB, SceneBits).b2 = bit;
        }
        obj->unk126 = *(u16 *)(obj->areaD4 + 0x10);
        obj->dataD8 = table_083d8e28(*(u16 *)(obj->areaD4 + 0xE));
        obj->dataDC = table_085213d0(*(u16 *)(obj->areaD4 + 0x16));
        obj->dataE0 = table_083b0dac(obj->unk124);
        reset_effect_state(obj->effect);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->ents, 0x80);
        build_scene_children(obj, obj->unk126);
        if (SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            struct SaveField *field = (struct SaveField *)((u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10) + 4);
            struct SaveBro *bro = &field->bros[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2];
            struct SaveBro *partner;

            obj->sub200 = obj->ents[SCENE_MEMBER(obj, 0x208, SceneBits).b2];
            obj->sub204 = obj->ents[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            obj->sub200->unk55 = bro->dir;
            obj->sub200->x = bro->x << 8;
            obj->sub200->y = bro->y << 8;
            obj->sub200->z = bro->z << 8;
            obj->sub200->h = bro->h << 8;
            obj->sub200->flags20C.b5 = 0;
            obj->sub200->flags20C.b6 = obj->sub200->flags20C.b7 = SCENE_MEMBER(obj, 0x208, SceneBitsW).b4 ^ 1;
            partner = &field->bros[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            if (partner->room == obj->unk124)
            {
                obj->sub204->unk55 = partner->dir;
                obj->sub204->x = partner->x << 8;
                obj->sub204->y = partner->y << 8;
                obj->sub204->z = partner->z << 8;
                obj->sub204->h = partner->h << 8;
                obj->sub204->flags20C.b5 = 0;
                obj->sub204->flags20C.b6 = obj->sub204->flags20C.b7 = SCENE_MEMBER(obj, 0x208, SceneBitsW).b4 ^ 1;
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
                other = obj->sub204;
                other->flags20F.b1 = 0;
                other->flags20C.b0 = 0;
            }
            if (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 != 0)
            {
                switch (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3)
                {
                case 1:
                    obj->slots[0].unk12 = 0;
                    break;
                case 2:
                    break;
                case 3:
                    obj->slots[1].unk12 = 0;
                    break;
                case 4:
                    obj->slots[0].unk12 = 0;
                    break;
                }
            }
            if (!SCENE_MEMBER(obj, 0x208, SceneBits).b4)
                obj->slots[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1].unk14 = 0;
        }
        obj->unk100 = SCENE_MEMBER(obj, 0xFB, SceneBits).b2 ? 0x100 : 0x200;
        SCENE_MEMBER_U(obj, 0xFB, SceneLo3).hi5 = 0x10 >> SCENE_MEMBER(obj, 0xFB, SceneBits).b2;
        build_object_table(obj);
        obj->state = 1;
        break;
    }
    case 1:
    {
        u8 *sys;

        *(u16 *)0x02000000 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        text_window_open();
        obj->state = 2;
        break;
    }
    case 2:
    {
        u8 *sys;
        void **slot;

        *(u16 *)0x02000000 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        if (obj->parts != NULL)
            set_flag_2_2(obj->parts);
        slot = &obj->menu;
        *slot = menu_obj_init(heap_alloc2(0x5C, 0, gHeapTagMenuObj, 0), 8, gHeapTagMenuObj, 8);
        set_flag_2_2(obj->menu);
        obj->state = 3;
        break;
    }
    case 3:
    {
        u8 *sys;

        *(u16 *)0x02000000 = 0;
        sys = gSys;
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
        if (gUnk_03000C78 == 0)
            gUnk_03000C78 = (u32)sub_0800063C;
        if (obj->parts != NULL)
        {
            init_obj_bg_layers(obj->parts);
            set_flags_2_3(obj->parts);
        }
        else
        {
            obj->parts = map_obj_start(heap_alloc2(0x59C, 0, gHeapTagMapObj, 0), 8, gHeapTagMapObj, obj->unk124, 0, 0, obj->menu);
        }
        init_obj_09a8(0x15C0, 0, 1, 0xBE);
        SCENE_MEMBER(obj, 0xF8, SceneBits).b0 = 1;
        obj->state = 4;
        break;
    }
    case 4:
    {
        void **slot;

        if (*(s16 *)((u8 *)obj->parts + 0x1C) != 0)
            break;
        slot = &obj->block1FC;
        *slot = clear_byte_0a(heap_alloc2(0xC, 0, gHeapTagSceneView, 0));
        copy_track_limits(obj->parts, 2, (u16 *)((u8 *)obj + 0x286), (u16 *)((u8 *)obj + 0x288));
        obj->state = 5;
        break;
    }
    case 5:
        load_table_13b4(obj);
        obj->state = 6;
        break;
    case 6:
        if (gUnk_03000C80 != 0)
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
        if (gUnk_03000C80 != 0)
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
        update_setup_bg_layer(obj->effect, 0xA800, 0xB000);
        init_effect_pool(obj->effect, 0x7000, 0xF);
        obj->state = 12;
        break;
    case 12:
        if (gUnk_03000C80 != 0)
            break;
        obj->state = 13;
        break;
    case 13:
        if (obj->unk124 == 0x1C1)
        {
            void *buf = heap_alloc(read_varlen_plus1(gOtherBg083a07c0), 1, gHeapTagSceneGfx, 0);

            gUnk_03000C84(gOtherBg083a07c0, buf);
            cpu_fast_set(buf, (void *)0x0600C000, (read_varlen_plus1(gOtherBg083a07c0) << 9) >> 11);
            if (buf != NULL)
                heap_free_a(buf);
            dma_copy_or_queue(gSceneObjState13Tilemap, (void *)0x0600F000, 0x500, 0x20, 0);
            gUnk_02000008 = 0x1E0C;
            SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b2 = 1;
        }
        else
        {
            SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b2 = 0;
        }
        if (SCENE_MEMBER(obj, 0x2A8, SceneBits).b6)
        {
            struct SceneUnit *e;

            if (obj->ents[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5]->kind20E.mid3 == 3)
            {
                e = obj->ents[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5];
                if (e->flags33D.b3)
                {
                    e->child->flags20C.b0 = 0;
                    e->child->flags20F.b1 = 0;
                }
            }
            e = obj->ents[SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5];
            switch (SCENE_MEMBER(obj, 0x2B1, SceneBits121).lo2)
            {
            case 0:
                if (!SCENE_MEMBER(obj, 0x2A8, SceneBits).b7)
                {
                    obj_refresh_child_sprite(e);
                    SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b4 = 1;
                }
                break;
            case 1:
                if (!SCENE_MEMBER(obj, 0x2A9, SceneBits).b1 && SCENE_MEMBER(obj, 0x2A8, SceneBits2D8).lo5 != 0)
                {
                    obj_set_mode_4(e);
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
            struct SceneUnit *e = obj->ents[i];

            if (e->flags20F.b1)
                ((void (*)(void *))e->klass->update20.fn)((u8 *)e + e->klass->update20.offset);
        }
        {
            void **slot = &obj->task30C;
            struct SceneObj *task = heap_alloc2(0x1C, 0, gHeapTagPartA, 0);

            task_insert(task, 8, (u32)gHeapTagPartA);
            task->klass = gObjUpdateOamTaskClass;
            *slot = task;
        }
        {
            void **slot = &obj->entryTask;
            struct SceneObj *task = heap_alloc2(0x1C, 0, gHeapTagPartB, 0);

            task_insert(task, 5, (u32)gHeapTagPartB);
            task->klass = gEntryUpdateTaskClass;
            *slot = task;
        }
        obj->sub200 = obj->ents[SCENE_MEMBER(obj, 0x208, SceneBits).b2];
        obj->sub204 = obj->ents[SCENE_MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
        obj->sub200->partner = obj->sub204;
        obj->sub204->partner = obj->sub200;
        if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
        {
            if (obj->sub200->anim->state == 3 || obj->sub200->anim->state == 4
                || obj->sub200->anim->state == 14 || obj->sub200->anim->state == 15
                || obj->sub200->anim->state == 16 || obj->sub200->anim->state == 17
                || SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 5 || SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 6)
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
            obj->sub204->x = obj->sub200->x;
            obj->sub204->y = obj->sub200->y;
            obj->sub204->z = obj->sub200->z;
            follow_anchor(obj, 1);
        }
        if ((SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || SCENE_MEMBER(obj, 0xF8, SceneBits).b1) && SCENE_MEMBER(obj, 0xF8, SceneBits).b6)
            camera_track_entity(obj, SCENE_MEMBER(obj, 0xFA, SceneHalfFA).mid5, 1);
        else
            obj_set_scroll_target(obj->parts, SCENE_FIELD(obj, 0x27A, u16), SCENE_FIELD(obj, 0x27C, u16));
        SCENE_MEMBER(obj, 0x242, SceneWord2).value = 0xAE;
        if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || SCENE_MEMBER(obj, 0xF8, SceneBits).b1)
        {
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
            {
                animA = *obj->ents[0]->anim;
                animB = *obj->ents[1]->anim;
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
                    obj_set_id(obj->sub200, 0x1045);
                    SCENE_MEMBER(obj, 0x208, SceneWord208).mid2 = 2;
                    SCENE_MEMBER(obj, 0x246, SceneBits246).b1 = 0;
                    obj->sub204->x = obj->sub200->x;
                    obj->sub204->y = obj->sub200->y;
                    obj->sub204->z = obj->sub200->z;
                    obj->sub204->h = obj->sub200->h + 0x1700;
                    obj->sub204->unk4 = obj->sub200->unk4 = 0x55;
                    obj->sub204->flags351.b6 = obj->sub200->flags351.b6 = 1;
                    obj->sub204->flags358.b3 = obj->sub200->flags358.b3 = 1;
                    obj->sub204->flags20F.b2 = 0;
                }
                break;
            case 7:
                obj->sub204->anim->state = obj->sub200->anim->state = 0x13;
                obj->sub204->unk4 = obj->sub200->unk4 = 0xA4;
                obj->sub204->flags358.b3 = obj->sub200->flags358.b3 = 1;
                obj->sub204->flags20D.b5 = obj->sub200->flags20D.b5 = 1;
                obj->sub204->flags210.b3 = obj->sub200->flags210.b3 = 0;
                obj->sub204->flags214.lo3 = obj->sub200->flags214.lo3 = 1;
                SCENE_FIELD(obj, 0x268, u16) = 0;
                obj->sub204->unk2 = obj->sub200->unk2;
                obj->sub204->dir24.lo3 = obj->sub200->dir24.lo3;
                obj_set_id(obj->sub204, 0x1038);
                obj_set_id(obj->sub200, 0x1050);
                obj->sub200->z = obj->sub200->h = obj->sub204->z = obj->sub204->h = 0;
                SCENE_MEMBER(obj, 0x208, SceneWord208).mid2 = 2;
                break;
            }
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0)
            {
                *obj->ents[0]->anim = animA;
                *obj->ents[1]->anim = animB;
            }
        }
        else if (SCENE_MEMBER(obj, 0x246, SceneBits246).b0)
        {
            SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 = 0;
            obj_reset_move_state(obj->sub200);
            if (obj->sub200->h > 0)
                obj->sub200->h = 0;
            if (SCENE_MEMBER(obj, 0x208, SceneBits).b4)
            {
                obj_reset_move_state(obj->sub204);
                if (obj->sub204->h > 0)
                    obj->sub204->h = 0;
            }
            pair_set_mode(obj, 0, 0);
            ((void (*)(void *, u32))obj->sub200->klass->place38.fn)((u8 *)obj->sub200 + obj->sub200->klass->place38.offset, 1);
            if (SCENE_MEMBER(obj, 0x208, SceneBits).b4)
            {
                obj->sub204->z = obj->sub200->z;
                obj->sub204->h = obj->sub200->h;
                if (contacts_obj_start_move(obj->sub204, 1, 0, obj->sub200->x / 256, obj->sub200->y / 256, obj->sub200->z / 256, obj->unk100))
                {
                    while (unit_distance(obj->sub204, obj->sub200) > 0x1000 || overlaps_entry_lists(obj, obj->sub204))
                    {
                        advance_obj_motion(obj->sub204, obj->ents);
                        if (!obj_flags_2b5_07_set(obj->sub204))
                            break;
                    }
                    obj_finish_move_step(obj->sub204);
                }
                obj->sub204->unk34 = obj->sub204->x;
                obj->sub204->unk38 = obj->sub204->y;
                obj->sub204->unk3C = obj->sub204->z;
                obj->sub204->unk40 = obj->sub204->h;
                ((void (*)(void *, u32))obj->sub204->klass->place38.fn)((u8 *)obj->sub204 + obj->sub204->klass->place38.offset, 1);
            }
            SCENE_MEMBER(obj, 0x246, SceneBits246).b0 = 0;
        }
        reset_0d80_table();
        set_flags_2_3(obj->parts);
        set_flags_2_3(obj->menu);
        if (!SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b7)
        {
            void *effect = obj->effect;
            u32 script;

            if (SCENE_MEMBER_U(obj, 0xF9, SceneBitsF9).b3)
            {
                script = SCENE_FIELD(obj, 0x2CC, u32);
                if (script == 0)
                    script = (obj->dataD8[3] << 24) | (obj->dataD8[2] << 16) | (obj->dataD8[1] << 8) | obj->dataD8[0];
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
            struct SceneUnit *e = obj->ents[i];

            e->map290 = obj->parts;
            if (e->kind20E.mid3 == 3 && e->child != NULL)
                e->child->map290 = obj->parts;
            if (SCENE_MEMBER(obj, 0x2B8, SceneBits).b0 || (SCENE_FIELD(obj, 0xF8, u8) & 0x12))
            {
                const struct UnitMethod *m = &obj->ents[i]->klass->refresh78;

                ((void (*)(void *, u32))m->fn)((u8 *)obj->ents[i] + m->offset, 1);
            }
        }
        {
            s32 j;

            for (j = 0; j < 8; j++)
                *(void **)(obj->bufsA8[j] + 0x40) = obj->parts;
        }
        if (SCENE_MEMBER(obj, 0x246, SceneBits246).mid3 == 7)
            obj->sub200->unk230 = obj->sub200->unk234 = obj->sub204->unk230 = obj->sub204->unk234 = -1;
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
                if (slot_bit_test(0) && obj->areaD4[0x14] == sys_table_898(0))
                    break;
            case -1:
                set_slot_target(0, obj->areaD4[0x14], 0);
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
        dma_tile_frame(obj, obj->sub200);
        if (obj->sub200->anim->flags17 & 0x80)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->key1C + 0x10) + 8) + 0x1100, (void *)(obj->sub200->unk54 * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->slots[1].unk4 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 2 : 1;
        obj->slots[1].unk6 = !SCENE_MEMBER(obj, 0x208, SceneBits).b2 ? 0x200 : 0x100;
        dma_tile_frame(obj, obj->sub204);
        if (obj->sub204->anim->flags17 & 0x80)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->key1C + 0x10) + 8) + 0x1100, (void *)(obj->sub204->unk54 * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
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
            set_flags_2_3(*(void **)obj->effect);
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
        gUnk_03000C78 = 0;
        gFlowState = 0;
        break;
    case 14:
        set_object_mode(obj, 1, 8, 0, 0xFFFF, 0xFFFF);
        set_flags_2_3(*(void **)obj->effect);
        set_flags_2_3(*(void **)obj->taskSlot);
        if (SCENE_MEMBER(obj, 0x2A9, SceneBits).b7)
        {
            s32 top;

            if (obj->sub200->unk238 != -1)
                top = obj->ents[obj->sub200->unk238]->z + obj->ents[obj->sub200->unk238]->h;
            else
                top = obj->sub200->z;
            sprites_obj_set_move_target(obj, 1, 0, obj->sub200->x / 256 - 0x78,
                (obj->sub200->y - top) / 256 - (obj->sub200->unk25C != -1 ? SCENE_FIELD(obj, 0x28D, u8) : SCENE_FIELD(obj, 0x28F, u8)), 0xC00);
            SCENE_MEMBER(obj, 0x2A9, SceneBits).b6 = 1;
        }
        obj->state = 15;
    case 15:
        scene_obj_update(obj);
        break;
    }
}
