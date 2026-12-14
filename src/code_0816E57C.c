#include "global.h"

struct EffectObj
{
    u32 unk0;
    u32 unk4;
    u8 filler8[0x4];
    u32 unkC;
    u8 filler10[0x4];
    u32 unk14;
    u32 unk18;        /* class: gPartClass, gStageClass, ... */
    u32 unk1C;
    u32 unk20;
    u32 unk24;
    u32 unk28;
    u8 filler2C[0x8];
    u32 unk34;
    u32 unk38;
    u32 unk3C;
    u32 unk40;        /* the tween obj_start_tween runs and obj_tween_step advances */
    u8 filler44[0x8];
    u32 unk4C;
    u32 unk50;
    u32 unk54;
    u32 unk58;
    u8 filler5C[0xC];
    u16 unk68;        /* step of obj_tween_state's sequence */
    u8 filler6A[0x2];
    u32 unk6C;
    u32 unk70;        /* vertical speed: obj_step_bounce adds it to unk78 every frame */
    u32 unk74;
    u32 unk78;        /* height, kept between 0x5800 (floor) and 0x7800 (ceiling) */
    u32 unk7C;
    u8 filler80[0x8];
    u32 unk88;
};

extern const u8 gParticleClass[];
extern const u8 gStackClass[];
extern const u8 gPairClass[];
extern const u8 gPairPartClass[];
extern const u8 gPartClass[];
extern const u8 gStageClass[];
extern const u8 gHeapTagSceneBlock[];
extern const s8 gPuffBaseTable[];
extern const s16 gLanguageRowOffsets[];
extern void *gUnk_03000D48;
extern void *gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
struct KeyRam
{
    u8 filler0[0x2A];
    u16 held;
    u8 filler2C[0x8C0 - 0x2C];
    u8 lang8C0;
};

extern struct KeyRam gSys;

// The BG tilemap obj_draw_counter draws in (VRAM screen block 14, 32 cells a row). Its rows from
// 20 on are off screen and hold the pieces it copies: the digits 0-9 (2 cells high) at
// (16..25, 20), and the label in each language at the rows gLanguageRowOffsets gives.
#define COUNTER_MAP_WIDTH 32
#define COUNTER_MAP ((u16 *)(VRAM + 0x7000))
#define COUNTER_MAP_CELL(x, y) (COUNTER_MAP + (y) * COUNTER_MAP_WIDTH + (x))

void obj_destroy_sprites(void *obj, u32 arg);
void task_remove(void *node, u32 kind);
void task_insert(void *node, u8 kind);
void heap_free_b(void *p);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
void obj_list_pass_0a8c(void);
u8 obj_is_done(void *obj);
void *obj_init_big(void *obj, u32 first);
void obj_create_sprite_10(void *obj, u32 a, u32 kind, u32 b, u32 c, u32 d);
u32 rand_scaled(u32 count, u32 base);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void list_insert(void *list, void *node);
void obj_update_anim_pair(struct EffectObj *obj, u32 a, u32 b);
void obj_set_wait_60(struct EffectObj *obj);
void obj_set_fields_18(void *obj, u32 a, u32 b, u32 c);
extern const u8 gHeapTagHudCounterA[];
extern const u8 gHeapTagHudCounterB[];
extern const u8 gRowFillValuesLow[];
extern const u8 gRowFillValuesMid[];
extern const u8 gRowFillValuesCycle[];
u8 obj_is_idle(u32 anim);
void obj_start_tween(u32 anim, u32 a, u32 b, u32 c, u32 d);
void obj_tween_step(u32 anim);
void free_if_bit0(void *ptr, u32 flags);
void free_if_bit0_b(void *ptr, u32 flags);
void window_destroy(void *window, u32 flags);
void obj_run_callbacks(void);
void set_flags_2_3(u32 hook);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// The original builds obj_setup_slot's byte flag straight in its stack slot (slot address
// first, then the value): a BLKmode one-byte aggregate (see code_08171CAC.c).
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void obj_setup_slot(void *obj, u32 a, u32 b, u32 c, s32 offset, SlotFlagArg flag);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

struct ClassA
{
    u8 filler0[0x10];
    s16 thisOffset;
    u16 filler12;
    void (*update)(u32, u32);
};

struct ClassB
{
    u8 filler0[0x8];
    s16 thisOffset;
    u16 filler8;
    void (*update)(u32, u32);
};

struct Obj;

/* The sprite record of a grid piece (Obj.sprite). */
struct PieceSprite
{
    u8 filler0[0x12];
    u8 mode1 : 1;
    u8 mode2 : 2;      /* 1 while the counter's head animates */
    u8 bit3 : 1;
    u8 animDone : 1;
    u8 rest12 : 3;
    u8 filler13[0x1F - 0x13];
    u8 vis : 2;        /* 2: shown, 3: hidden */
    u8 rest1F : 6;
};

/* A grid piece (heap object made by obj_init_big). */
struct Piece
{
    u32 kind;
    u8 filler4[0x10 - 0x4];
    struct PieceSprite *sprite;
    u8 filler14[0x50 - 0x14];
    u16 depth;
    u16 state;         /* 1: dropping in, 2: flying out, 0: idle */
};

struct HudCounter
{
    struct Piece *sprite0;
    struct Piece *sprite1;
    struct Piece *slots[6][6];
    u8 filler98[0x10];
    s32 unkA8[6];      /* row clear timers */
    s32 unkC0[6];      /* column clear timers; spawn tick/row/col while refilling */
    s32 unkD8;         /* score */
    s32 unkDC;         /* best score */
    s32 level;
    s32 fillCount;
    u16 unkE8;
    u16 unkEA;
    u8 grid[6][6];
};

// A value placed in the grid, with the random key it is shuffled by.
struct FillEntry
{
    u16 value;
    u16 key;
};

// Halves a value, rounding toward zero.
static inline s32 div2_trunc(s32 v)
{
    u32 sign = (u32)v >> 31;
    return (s32)(v + sign) >> 1;
}

/* Runs the tween sequence of obj one step at a time (obj->unk68 counts the steps): start the
   tween, wait for it, then on Start (held & 8) set slot 0x37 to -1 and tween again; when that
   tween is idle, copy unk58 into unk54. obj_tween_step advances the tween every frame. */
void obj_tween_state(struct EffectObj *obj)
{
    u16 phase = obj->unk68;

    switch (phase)
    {
    case 0:
        obj_start_tween(obj->unk40, 0, 0, 0x14, phase);
        obj->unk68++;
        break;
    case 1:
        if (obj_is_idle(obj->unk40))
        {
            obj->unk68++;
        }
        break;
    case 2:
        if ((gSys.held & 8) != 0)
        {
            set_slot_value(0x37, -1);
            obj_start_tween(obj->unk40, 0, 0xFFFF6000, 0x14, 0);
            obj->unk68++;
        }
        break;
    case 3:
        if (obj_is_idle(obj->unk40))
        {
            obj->unk54 = obj->unk58;
        }
        break;
    }
    obj_tween_step(obj->unk40);
}

struct FrameList
{
    u8 filler0[0x3C];
    u32 owner;
};

/* Draws the frame object list into OAM: sorts it with the copied routine gUnk_03000D48 (called with the list head
 * and head + 0xA14), then writes its sprites with gUnk_03000D4C from the next free OAM entry, which is kept in
 * gSys + 0x880. */
void obj_frame_callback(void)
{
    struct FrameList *list;
    void **hook;
    u8 *base;
    u32 head;

    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)((list = (struct FrameList *)gUnk_0203FFB8)->owner,
        list->owner + 0xA14);
    hook = &gUnk_03000D4C;
    head = list->owner;
    base = (u8 *)&gSys;
    *(u32 *)(base + 0x880) = ((u32 (*)(u32, u32))*hook)(head, *(u32 *)(base + 0x880));
}

/* Tears an effect object down: frees its two buffers, destroys its owner object and its sprite
   (class update, mode 3), frees the tween, the window and the block at unk4C, then removes the
   object from its task list. */
void obj_destroy_parts(struct EffectObj *obj, u32 flags)
{
    struct EffectObj *owner;
    struct EffectObj *sprite;
    struct ClassA *cls;
    struct ClassB *sprite_cls;

    obj->unk18 = (u32)gStageClass;
    if (obj->unk3C != 0)
    {
        heap_free_b((void *)obj->unk3C);
    }
    if (obj->unk38 != 0)
    {
        heap_free_b((void *)obj->unk38);
    }
    owner = (struct EffectObj *)obj->unk20;
    if (owner != 0)
    {
        cls = (struct ClassA *)owner->unk18;
        cls->update((u32)owner + cls->thisOffset, 3);
    }
    if (obj->unk40 != 0)
    {
        free_if_bit0((void *)obj->unk40, 3);
    }
    if (obj->unk28 != 0)
    {
        window_destroy((void *)obj->unk28, 3);
    }
    sprite = (struct EffectObj *)obj->unk1C;
    if (sprite != 0)
    {
        sprite_cls = (struct ClassB *)sprite->unkC;
        sprite_cls->update((u32)sprite + sprite_cls->thisOffset, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(obj->unk14);
    free_if_bit0_b((void *)&obj->unk4C, 2);
    task_remove(obj, flags);
}

/* Switches a particle puff to the particle class, then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_ec08(struct EffectObj *obj, u32 flags)
{
    obj->unkC = (u32)gParticleClass;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a falling puff piece of the given kind: its sprite is frame kind + 5, its value comes
 * from gPuffBaseTable[kind], and its x (8.8 fixed point) and other random fields are randomised. */
struct EffectObj *init_vt_08cdec08(struct EffectObj *puff, u32 kind)
{
    obj_init_big(puff, 6);
    puff->unkC = (u32)gParticleClass;
    puff->unk74 = kind;
    puff->unk78 = 0;
    obj_create_sprite_10(puff, 4, 0x5007, 0, kind + 5, 2);
    puff->unk7C = (s32)gPuffBaseTable[puff->unk74] << 8;
    puff->unk18 = rand_scaled(0x58, 0x98) << 8;
    puff->unk1C = 0xFFFFF800;
    puff->unk20 = 0;
    puff->unk6C = rand_scaled(0xFFFFFF00, 0x100);
    puff->unk70 = 0;
    return puff;
}

/* Returns 1 when the object's state word (unk78) is 1, the idle state of a stack part (see the
   inlined copy in code_0816CA84.c), else 0. */
u32 obj_flag78_test(struct EffectObj *obj)
{
    if (obj->unk78 == 1)
    {
        return 1;
    }
    return 0;
}

/* Returns 1 when the object's state word (unk78) is 0, otherwise 0. */
u32 obj_flag78_is_zero(struct EffectObj *obj)
{
    if (obj->unk78 == 0)
    {
        return 1;
    }
    return 0;
}

/* Gives obj the gStackClass class and destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_ec18(struct EffectObj *obj, u32 flags)
{
    obj->unkC = (u32)gStackClass;
    obj_destroy_sprites(obj, flags);
}

/* Undoes obj_set_flag88_slot97: when the played flag (unk88) is set, clears it and stops sound 0x97. */
void obj_clear_flag88_slot97(struct EffectObj *obj)
{
    if (obj->unk88 != 0)
    {
        obj->unk88 = 0;
        sound_stop_song(0x97);
    }
}

/* One-shot: the first call sets the object's played flag (unk88) and starts sound 0x97. Later calls do nothing. */
void obj_set_flag88_slot97(struct EffectObj *obj)
{
    if (obj->unk88 == 0)
    {
        obj->unk88 = 1;
        set_slot_value(0x97, -1);
    }
}

/* Switches an effect object to the pair class, then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_ec28(struct EffectObj *obj, u32 flags)
{
    obj->unkC = (u32)gPairClass;
    obj_destroy_sprites(obj, flags);
}

/* Copies the position from +0x74/+0x78 to +0x18/+0x1C, offsetting the second value by 0x2000. */
void obj_pos_copy_18_1c(struct EffectObj *obj)
{
    obj->unk18 = obj->unk74;
    obj->unk1C = obj->unk78 + 0x2000;
}

/* Moves the object's height (unk78) by its vertical speed (unk70) each frame. Height is kept between
 * 0x5800 (floor) and 0x7800 (ceiling); each time it hits one, it is clamped there and the speed is
 * reversed and halved, so the object bounces. */
void obj_step_bounce(struct EffectObj *obj)
{
    s32 pos = obj->unk78;
    s32 vel = obj->unk70;

    pos += vel;
    obj->unk78 = pos;
    if (pos <= 0x57FF)
    {
        obj->unk78 = 0x5800;
        obj->unk70 = div2_trunc(-vel);
    }
    if ((s32)obj->unk78 > 0x7800)
    {
        obj->unk78 = 0x7800;
        obj->unk70 = div2_trunc(-(s32)obj->unk70);
    }
}

/* Thrust upward for one frame: the vertical speed (unk70) gains 0x20, up to a top speed of 0x100,
 * then obj_step_bounce moves the height and bounces it off the floor and ceiling. */
void obj_step70_add20_sub20(struct EffectObj *obj)
{
    obj->unk70 += 0x20;
    if ((s32)obj->unk70 > 0x100)
    {
        obj->unk70 = 0x100;
    }
    obj_step_bounce(obj);
}

/* Gravity for one frame: the vertical speed (unk70) drops by 0x20 down to a terminal speed of -0x200,
 * then obj_step_bounce moves the height and bounces it off the floor and ceiling. */
void obj_step70_sub20(struct EffectObj *obj)
{
    obj->unk70 -= 0x20;
    if ((s32)obj->unk70 < -0x200)
    {
        obj->unk70 = -0x200;
    }
    obj_step_bounce(obj);
}

/* Switches obj to the pair-part class (gPairPartClass), then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_ec38(struct EffectObj *obj, u32 flags)
{
    obj->unkC = (u32)gPairPartClass;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a pair part: its class, sprite 0x5007 showing frame, cleared unk6C/unk70, x in unk74
 * and 0x7800 in unk78. Returns part. (pair_part_init in code_0816CA84.c is the same code.) */
struct EffectObj *init_vt_08cdec38(struct EffectObj *part, u32 frame, u32 x)
{
    obj_init_big(part, 1);
    part->unkC = (u32)gPairPartClass;
    obj_create_sprite_10(part, 4, 0x5007, 0, frame, 2);
    part->unk70 = 0;
    part->unk6C = 0;
    part->unk74 = x;
    part->unk78 = 0x7800;
    return part;
}

/* Zeroes the counter value at unk18 and clears the redraw flag at unk50, so the counter starts from 0. */
void obj_clear_class_flag50(struct EffectObj *obj)
{
    obj->unk18 = 0;
    obj->unk50 = 0;
}

/* Adds delta to the 0-999 value at unk18, clamping it to that range. If the value is now above the
 * best value kept at unk34, it becomes the new best and unk50 is set so the counter is redrawn. */
void obj_timer_clamp_18(struct EffectObj *obj, s32 delta)
{
    obj->unk18 += delta;
    if ((s32)obj->unk18 < 0)
    {
        obj->unk18 = 0;
    }
    if ((s32)obj->unk18 > 0x3E7)
    {
        obj->unk18 = 0x3E7;
    }
    if ((s32)obj->unk34 < (s32)obj->unk18)
    {
        obj->unk34 = obj->unk18;
        obj->unk50 = 1;
    }
}

/* Frees obj when flags bit 0 (OBJ_FREE_SELF) is set; otherwise leaves the memory alone. */
void obj_free_flag_e924(void *obj, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 when the effect's unk18 is clear and both of its child objects (unk0 and unk4) report done, else 0. */
u32 obj_both_children_done(struct EffectObj *obj)
{
    if (obj->unk18 == 0)
    {
        if (obj_is_done((void *)obj->unk0))
        {
            if (obj_is_done((void *)obj->unk4))
            {
                return 1;
            }
        }
    }
    return 0;
}

/* Starts a 60-frame wait on obj (the countdown's pause between steps) and clears unk1C. */
void obj_set_wait_60(struct EffectObj *obj)
{
    obj->unk18 = 0x3C;
    obj->unk1C = 0;
}

/* Frees p when bit 0 of flags is set (the destructors' free flag). */
void obj_free_flag_e976(void *p, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(p);
    }
}

/* Sets up a 60-second countdown: makes its two digit sprites (big objects with a sprite each),
   links them into list, places them side by side, then starts the countdown at 60 frames. */
struct EffectObj *obj_init_pair_e990(struct EffectObj *countdown, void *list)
{
    s32 i;
    struct EffectObj *digit;

    for (i = 0; i < 2; i++)
    {
        (&countdown->unk0)[i] = (u32)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSceneBlock, 0), 9);
        list_insert(list, (void *)(&countdown->unk0)[i]);
        obj_create_sprite_10((void *)(&countdown->unk0)[i], 4, 0x5007, 0, 0x1B, 3);
        digit = (struct EffectObj *)(&countdown->unk0)[i];
        digit->unk18 = 0x7000 + i * 0x1000;
        digit->unk1C = 0x3000;
    }
    obj_set_wait_60(countdown);
    obj_update_anim_pair(countdown, 1, 0);
    return countdown;
}

/* Switches the effect's class (unk18) to gPartClass, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the object's memory. */
void obj_remove_ebf0(struct EffectObj *obj, u32 flags)
{
    obj->unk18 = (u32)gPartClass;
    task_remove(obj, flags);
}

/* Constructor of a part object: inserts obj into the task list as `kind`, sets its class to
 * gPartClass and clears unk1C and unk20. Returns obj. */
struct EffectObj *init_vt_08cdebf0(struct EffectObj *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->unk18 = (u32)gPartClass;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}

// Draws the counter (obj->unk6C, 0-999) on the BG tilemap: the current language's 4x2-cell label
// at (23, 0) and the three digits, each 1x2 cells, at (25, 2), (26, 2) and (27, 2). Sets byte 0x74.
void obj_draw_counter(struct EffectObj *obj)
{
    u16 *label;
    u16 *dst;
    u16 *digitTile;
    u16 *pos;
    s32 n;
    s32 digit;

    *((u8 *)obj + 0x74) = 1;
    label = COUNTER_MAP + gLanguageRowOffsets[gSys.lang8C0] * COUNTER_MAP_WIDTH;
    dst = COUNTER_MAP_CELL(23, 0);
    dst[0] = label[0];
    dst[1] = label[1];
    dst[2] = label[2];
    dst[3] = label[3];
    *COUNTER_MAP_CELL(23, 1) = label[COUNTER_MAP_WIDTH + 0];
    *COUNTER_MAP_CELL(24, 1) = label[COUNTER_MAP_WIDTH + 1];
    *COUNTER_MAP_CELL(25, 1) = label[COUNTER_MAP_WIDTH + 2];
    *COUNTER_MAP_CELL(26, 1) = label[COUNTER_MAP_WIDTH + 3];

    // hundreds
    n = obj->unk6C;
    digit = 0;
    while (n > 99)
    {
        n -= 100;
        digit++;
    }
    digitTile = COUNTER_MAP + digit;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(25, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
    // tens
    digit = 0;
    while (n > 9)
    {
        n -= 10;
        digit++;
    }
    digitTile = COUNTER_MAP + digit;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(26, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
    // ones
    digitTile = COUNTER_MAP + n;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(27, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
}

/* Clears the object's byte at +0x74, then restores the counter's tiles: the 8 halfwords at VRAM
 * 0x0600700C are copied to 0x0600702E (through a register save) and written back to their
 * original rows, so the counter's graphics come back. */
void obj_restore_counter_tiles(struct EffectObj *obj)
{
    u16 *src;
    vu16 *dst;
    u16 tile0, tile1, tile2, tile3, tile4, tile5, tile6, tile7;

    *((u8 *)obj + 0x74) = 0;
    src = (u16 *)0x0600700C;
    dst = (vu16 *)0x0600702E;
    dst[0] = tile0 = src[0];
    dst[1] = tile1 = src[1];
    dst[2] = tile2 = src[2];
    dst[3] = tile3 = src[3];
    dst += 0x20;
    src += 0x20;
    *dst = tile4 = *src;
    dst++;
    src++;
    *dst = tile5 = *src;
    dst++;
    src++;
    *dst = tile6 = *src;
    dst++;
    src++;
    *dst = tile7 = *src;
    src += 0x30;
    src[0] = tile0;
    src[1] = tile1;
    src[2] = tile2;
    src[3] = tile3;
    src += 0x20;
    *(vu16 *)src = tile4;
    src++;
    *(vu16 *)src = tile5;
    src++;
    *(vu16 *)src = tile6;
    src++;
    *(vu16 *)src = tile7;
}

/* Sets up a HUD counter: its two sprites (added to list; sprite0 at scale 0x100), an empty 6x6 slot grid,
 * cleared row and column timers, score, best score and level, and unkE8 at 0x80. */
struct HudCounter *obj_create_hud_counter(struct HudCounter *obj, void *list)
{
    s32 i;
    s32 j;
    u16 *scalePtr;
    s32 scale;

    obj->sprite0 = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagHudCounterA, 0), 2);
    list_insert(list, obj->sprite0);
    obj_create_sprite_10(obj->sprite0, 4, 0x5009, 0, 5, 2);
    obj_set_fields_18(obj->sprite0, 0xD000, 0, 0x4C00);
    scalePtr = (u16 *)((u8 *)obj->sprite0 + 0x50);
    scale = 0x100;
    *scalePtr = scale;
    obj->sprite1 = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagHudCounterB, 0), 3);
    list_insert(list, obj->sprite1);
    obj_create_sprite_10(obj->sprite1, 4, 0x5009, 0, 8, 3);
    obj_set_fields_18(obj->sprite1, 0xFA00, 0, 0x9000);
    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < 6; j++)
        {
            obj->slots[i][j] = NULL;
        }
    }
    for (i = 0; i < 6; i++)
    {
        obj->unkA8[i] = 0;
    }
    for (i = 0; i < 6; i++)
    {
        obj->unkC0[i] = 0;
    }
    obj->unkE8 = 0x80;
    obj->unkDC = 0;
    obj->unkD8 = 0;
    obj->level = 0;
    obj->fillCount = 0;
    obj->unkEA = 0;
    return obj;
}

// Fills the 6x6 grid of a board from a 36-byte table. Each cell gets a random key; with
// shuffle set the cells are sorted by key, so the table's values land in random order.
// With reset set, the board's flags and column timers are cleared first.
void obj_build_jitter_table(struct HudCounter *obj, const u8 *src, u8 shuffle, u8 reset)
{
    struct FillEntry cells[36];
    struct FillEntry swap;
    s32 i;
    s32 j;

    if (reset)
    {
        obj->unkE8 |= 0x200;
        obj->unkE8 &= 0xFE80;
        obj->unkC0[0] = 0;
        obj->unkC0[1] = 0;
        obj->unkC0[2] = 0;
    }
    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < 6; j++)
        {
            cells[i * 6 + j].value = src[i * 6 + j];
            cells[i * 6 + j].key = rand_scaled(0, 60000);
        }
    }
    if (shuffle)
    {
        for (i = 0; i < 35; i++)
        {
            for (j = i + 1; j < 36; j++)
            {
                if (cells[i].key > cells[j].key)
                {
                    swap = cells[i];
                    cells[i] = cells[j];
                    cells[j] = swap;
                }
            }
        }
    }
    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < 6; j++)
        {
            obj->grid[i][j] = cells[i * 6 + j].value;
        }
    }
}

/* Places every occupied grid slot of the HUD counter: slot (row, col) goes to x =
 * 0x4600 + col * 0x1000 and to a row offset of (6 - row) * 16 counted from the top
 * row. Sets the counter's flag bits in unkE8 and marks unkC0[0] as set up. */
void obj_setup_slots_6x3(struct HudCounter *counter)
{
    s32 row;
    s32 col;

    counter->unkE8 |= 0x400;
    counter->unkE8 &= 0xFE80;
    for (row = 0; row < 6; row++)
    {
        for (col = 0; col < 6; col++)
        {
            if (counter->slots[row][col] != NULL)
                obj_setup_slot(counter->slots[row][col], 0x4600 + col * 0x1000, 0, 0x9A00, (6 - row) * 16, (u8)0);
        }
    }
    counter->unkC0[0] = 1;
}
/*
 * Refills one row of the board: each cell gets a random key and a value picked by level
 * (levels 0-7 use the low table, 8-15 the mid table, above that a table that rotates with
 * fillCount). The cells are then sorted by key, which shuffles them, and written into the row.
 */
void obj_fill_row_shuffled(struct HudCounter *obj, s32 row)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (obj->level <= 7)
            tier = 0;
        else if (obj->level <= 15)
            tier = 1;
        else
            tier = 2;
        switch (tier)
        {
        case 0:
            cells[i].value = gRowFillValuesLow[i];
            break;
        case 1:
            cells[i].value = gRowFillValuesMid[i];
            break;
        case 2:
            j = (obj->fillCount + i) & 7;
            cells[i].value = gRowFillValuesCycle[j];
            break;
        }
    }
    for (i = 0; i < 5; i++)
    {
        for (j = i + 1; j < 6; j++)
        {
            if (cells[i].key > cells[j].key)
            {
                swap = cells[i];
                cells[i] = cells[j];
                cells[j] = swap;
            }
        }
    }
    for (i = 0; i < 6; i++)
        obj->grid[row][i] = cells[i].value;
    obj->fillCount++;
}

/* Fills column col of the grid with six values, the column version of obj_fill_row_shuffled: the
 * value set depends on the level (low, mid, or cycling through gRowFillValuesCycle by fillCount).
 * The values are shuffled by random keys, then written down the column, and fillCount advances. */
void obj_fill_col_shuffled(struct HudCounter *obj, s32 col)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (obj->level <= 7)
            tier = 0;
        else if (obj->level <= 15)
            tier = 1;
        else
            tier = 2;
        switch (tier)
        {
        case 0:
            cells[i].value = gRowFillValuesLow[i];
            break;
        case 1:
            cells[i].value = gRowFillValuesMid[i];
            break;
        case 2:
            j = (obj->fillCount + i) & 7;
            cells[i].value = gRowFillValuesCycle[j];
            break;
        }
    }
    for (i = 0; i < 5; i++)
    {
        for (j = i + 1; j < 6; j++)
        {
            if (cells[i].key > cells[j].key)
            {
                swap = cells[i];
                cells[i] = cells[j];
                cells[j] = swap;
            }
        }
    }
    for (i = 0; i < 6; i++)
        obj->grid[i][col] = cells[i].value;
    obj->fillCount++;
}

// Draws a w x h block of grid cells (2x2 tiles each, palette 15) on the BG map, starting at
// map tile (mx, my). Callers pass map coordinates so constants reach the unrolled loops.
static inline void grid_draw_cells(s32 mx, s32 my, s32 w, s32 h, s32 tile)
{
    u16 tl = tile | 0xF000;
    u16 tr = (tile + 1) | 0xF000;
    u16 bl = (tile + 12) | 0xF000;
    u16 br = (tile + 13) | 0xF000;
    s32 i;
    s32 j;

    for (i = 0; i < h; i++)
    {
        for (j = 0; j < w; j++)
        {
            u16 *p = (u16 *)(0x06007800 + (my + i * 2) * 64 + (mx + j * 2) * 2);

            p[0] = tl;
            p[1] = tr;
            p[32] = bl;
            p[33] = br;
        }
    }
}

// Gives a piece the look of grid value `value` (1-5).
static inline void piece_set_value(struct Piece *piece, u8 value)
{
    if (value != 0)
    {
        switch (value)
        {
        case 1:
            piece->kind = 4;
            break;
        case 2:
            piece->kind = 5;
            break;
        case 3:
            piece->kind = 6;
            break;
        case 4:
            piece->kind = 7;
            break;
        case 5:
            piece->kind = 8;
            break;
        }
        obj_load_record(piece->sprite, value - 1, 0, 0, 0);
    }
}

u32 obj_script_step(void *obj);
void obj_list_remove_call(void *list, void *obj);
void obj_setup_move(void *obj, u32 x, u32 z, u32 y, s32 dist, s32 target, ByteArg flag, ByteArg useRam);
u8 owner_has_children(struct HudCounter *obj);
void obj_setup_row_slots_a(struct HudCounter *obj, s32 row);
void obj_setup_row_slots_b(struct HudCounter *obj, s32 row);
void obj_setup_row_slots_c(struct HudCounter *obj, s32 col);
void obj_fill_slot_group(struct HudCounter *obj, s32 col);
void draw_two_numbers(struct HudCounter *obj);
void obj_set_table_fields(void *obj, const void *table);
extern const u8 gHeapTagSpawnChild[];
extern const u8 gCounterScriptStage3[];
extern const u8 gCounterScriptStage4[];
// Block structure and loop unrolling match the original. Still different: register allocation
// (row should live in r7, the frame is 0x78 instead of 0x60) and, in the row/column clear
// loops, the original recomputes the slot address for the obj_setup_slot argument and the
// state store from obj + 8 inside the loop.
NONMATCH("asm/code_0816E57C/owner_update_children.s", void owner_update_children(struct HudCounter *obj, void *list))
{
    s32 result;
    s32 alive;
    u32 kind;
    s32 col;
    s32 lines;
    s32 colsCleared;
    s32 rowsCleared;
    s32 row;
    s32 n;
    struct Piece **slot;

    rowsCleared = 0;
    colsCleared = 0;
    lines = 0;
    {
        s32 i;
        s32 j;

        for (i = 0; i < 6; i++)
        {
            for (j = 0; j < 6; j++)
            {
                if (obj->slots[i][j] != NULL)
                    obj_script_step(obj->slots[i][j]);
            }
        }
    }

    if (obj->unkE8 & 0x400)
    {
        alive = 0;
        for (row = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
            {
                if (obj->slots[row][col] != NULL)
                {
                    if (obj_is_done(obj->slots[row][col]))
                    {
                        obj_list_remove_call(list, obj->slots[row][col]);
                        obj->slots[row][col] = NULL;
                    }
                    else
                    {
                        alive++;
                    }
                }
            }
        }
        if (alive == 0)
        {
            obj->unkC0[0] = 0;
            obj->unkE8 &= ~0x400;
        }
    }
    else if (obj->unkE8 & 0x200)
    {
        if (obj->unkC0[1] <= 5 && ++obj->unkC0[0] > 15)
        {
            row = obj->unkC0[1];
            col = obj->unkC0[2];
            if (obj->grid[row][col] != 0)
            {
                struct Piece *child = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpawnChild, 0), 0);

                list_insert(list, child);
                obj_create_sprite_10(child, 4, 0x5009, 0, 0, 2);
                obj_set_fields_18(child, 0xC800, 0, 0x3400);
                obj_setup_move(child, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                child->depth = 5 - col;
                child->state = 1;
                piece_set_value(child, obj->grid[row][col]);
                obj->slots[row][col] = child;
                obj_load_record(obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            if (++obj->unkC0[2] > 5)
            {
                set_slot_value(0xA7, -1);
                obj->unkC0[0] = 0;
                obj->unkC0[1]++;
                obj->unkC0[2] = 0;
            }
        }
        alive = 0;
        for (row = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
            {
                if (obj->slots[row][col] != NULL && obj->slots[row][col]->state == 1)
                {
                    if (obj_is_done(obj->slots[row][col]))
                    {
                        obj->slots[row][col]->state = 0;
                        obj->slots[row][col]->sprite->vis = 3;
                    }
                    else
                    {
                        alive++;
                    }
                }
            }
        }
        if (obj->unkC0[1] > 5 && alive == 0)
        {
            obj->unkE8 &= ~0x200;
            obj->unkC0[2] = 0;
            obj->unkC0[1] = 0;
            obj->unkC0[0] = 0;
            obj_load_record(obj->sprite0->sprite, 5, 0, 0, 0);
        }
    }
    else if (obj->unkE8 & 0x40)
    {
        if (obj->unkE8 & 1)
        {
            result = 0;
            for (row = 0; row < 6; row++)
            {
                if (obj->unkA8[row] == 0)
                    continue;
                for (col = 0; col < 6; col++)
                {
                    struct Piece *piece = obj->slots[row][col];

                    if (obj_is_done(piece))
                    {
                        switch (piece->state)
                        {
                        case 1:
                            piece_set_value(piece, obj->grid[row][col]);
                            piece->sprite->vis = 2;
                            obj_set_fields_18(piece, 0xC800, 0, 0x3400);
                            obj_setup_move(piece, 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                            piece->depth = 5 - col;
                            piece->state = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->vis = 3;
                            obj_setup_slot(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, col * 16, (u8)0);
                            piece->state = 0;
                            break;
                        }
                    }
                }
                if (--obj->unkA8[row] == 0)
                    result = 2;
                grid_draw_cells(8, row * 2 + 5, 6, 1, (obj->unkA8[row] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                set_slot_value(0xA7, -1);
                obj_load_record(obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            else if (result == 2)
            {
                obj->unkE8 &= ~0x7F;
                obj_load_record(obj->sprite0->sprite, 5, 0, 0, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (obj->sprite0->sprite->animDone)
            {
                obj_load_record(obj->sprite0->sprite, 7, 0, 0, 0);
            }
        }
        else
        {
            result = 0;
            for (col = 0; col < 6; col++)
            {
                if (obj->unkC0[col] == 0)
                    continue;
                for (row = 0; row < 6; row++)
                {
                    struct Piece *piece = obj->slots[row][col];

                    if (obj_is_done(piece))
                    {
                        switch (piece->state)
                        {
                        case 1:
                            piece_set_value(piece, obj->grid[row][col]);
                            piece->sprite->vis = 2;
                            obj_set_fields_18(piece, 0xC800, 0, 0x3400);
                            obj_setup_move(piece, col * 0x1000 + 0x4600, 0, 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                            piece->depth = 5 - col;
                            piece->state = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->vis = 3;
                            obj_setup_slot(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, row * 16, (u8)0);
                            piece->state = 0;
                            break;
                        }
                    }
                }
                if (--obj->unkC0[col] == 0)
                    result = 2;
                grid_draw_cells(col * 2 + 8, 5, 1, 6, (obj->unkC0[col] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                set_slot_value(0xA7, -1);
                obj_load_record(obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            else if (result == 2)
            {
                obj->unkE8 &= ~0x7F;
                obj_load_record(obj->sprite0->sprite, 5, 0, 0, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (obj->sprite0->sprite->animDone)
            {
                obj_load_record(obj->sprite0->sprite, 7, 0, 0, 0);
            }
        }
    }
    else if (obj->unkE8 & 1)
    {
        for (row = 0; row < 6; row++)
        {
            if (obj->unkA8[row] != 0 && --obj->unkA8[row] == 0)
            {
                if (obj->unkE8 & 2)
                    obj_setup_row_slots_a(obj, row);
                else
                    obj_setup_row_slots_b(obj, row);
                break;
            }
        }
    }
    else if (obj->unkE8 & 8)
    {
        for (col = 0; col < 6; col++)
        {
            if (obj->unkC0[col] != 0 && --obj->unkC0[col] == 0)
            {
                if (obj->unkE8 & 0x10)
                    obj_setup_row_slots_c(obj, col);
                else
                    obj_fill_slot_group(obj, col);
                break;
            }
        }
    }

    if (!owner_has_children(obj))
    {
        for (row = 0; row < 6; row++)
        {
            if (obj->slots[row][0] == NULL)
                continue;
            kind = obj->slots[row][0]->kind;
            for (n = 1; n < 6; n++)
            {
                if (obj->slots[row][n] == NULL || obj->slots[row][n]->kind != kind)
                    goto row_checked;
            }
        row_checked:
            if (n == 6)
            {
                slot = obj->slots[row];
                for (col = 0; col < 6; col++, slot++)
                {
                    (*slot)->kind = 8;
                    obj_load_record((*slot)->sprite, 4, 0, 0, 0);
                    obj_setup_slot(obj->slots[row][col], 0xA600, 0, row * 0x1000 + 0x3A00, (6 - col) * 16, (u8)0);
                    obj->slots[row][col]->state = 1;
                }
                obj->unkA8[row] = 0x82;
                obj->unkE8 |= 0x41;
                lines++;
                rowsCleared++;
                if (!(obj->unkE8 & 0x800))
                    obj_fill_row_shuffled(obj, row);
            }
        }
    }
    if (!owner_has_children(obj))
    {
        for (col = 0; col < 6; col++)
        {
            if (obj->slots[0][col] == NULL)
                continue;
            kind = obj->slots[0][col]->kind;
            for (n = 1; n < 6; n++)
            {
                if (obj->slots[n][col] == NULL || obj->slots[n][col]->kind != kind)
                    goto col_checked;
            }
        col_checked:
            if (n == 6)
            {
                slot = &obj->slots[0][col];
                for (row = 0; row < 6; row++, slot += 6)
                {
                    (*slot)->kind = 8;
                    obj_load_record((*slot)->sprite, 4, 0, 0, 0);
                    obj_setup_slot(obj->slots[row][col], col * 0x1000 + 0x4600, 0, 0x9A00, (6 - row) * 16, (u8)0);
                    obj->slots[row][col]->state = 1;
                }
                obj->unkC0[col] = 0x82;
                obj->unkE8 |= 0x48;
                lines++;
                colsCleared++;
                if (!(obj->unkE8 & 0x800))
                    obj_fill_col_shuffled(obj, col);
            }
        }
    }

    switch (lines)
    {
    case 0:
        break;
    case 1:
        obj->unkD8 += 1;
        break;
    case 2:
        obj->unkD8 += 4;
        break;
    case 3:
        if (obj->unkE8 & 0x1000)
            obj_set_table_fields(obj->sprite1, gCounterScriptStage3);
        obj->unkD8 += 8;
        break;
    case 4:
        if (obj->unkE8 & 0x1000)
            obj_set_table_fields(obj->sprite1, gCounterScriptStage4);
        obj->unkD8 += 16;
        break;
    }
    if (rowsCleared != 0)
        set_slot_value(0x7A, -1);
    else if (colsCleared != 0)
        set_slot_value(0x7B, -1);
    obj->level += lines;
    if (obj->unkE8 & 0x1000)
    {
        if (obj->unkD8 > obj->unkDC)
        {
            obj->unkDC = obj->unkD8;
            obj->unkE8 |= 0x100;
        }
        draw_two_numbers(obj);
    }
    obj_script_step(obj->sprite1);
}
END_NONMATCH
