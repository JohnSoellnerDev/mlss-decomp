/* Stack minigame: stacking parts, spread and chase states, and the stage object with its
 * counter. */

#include "global.h"
#include "struct/obj_list.h"
#include "struct/sys.h"
#include "struct/effect_obj.h"
#include "ram_routines.h"
#include "gfx/sprite_parts.h"
#include "minigame/stack_game.h"
#include "actor/tween_groups.h"
#include "system/agb_main.h"
#include "stack_arg.h"
#include "math/vec3_lerp.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"

struct DigitPanel;
typedef u8 *(*InitBigFn)(void *, u32);
extern const u8 gHeapTagGroupChild[];
void obj_setup_slot(void *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);

/* A two-digit counter of digit sprites (obj_update_anim_pair): the value counts down one a
 * second, and each digit sprite rolls down to its new digit. */
struct DigitPair
{
    u8 *digits[2]; /* tens and ones digit sprites */
    s32 shown[2];  /* digit each sprite shows */
    s32 prev[2];   /* digit it showed before */
    s32 value;
    s32 frames;    /* frames into the current second */
};

/* Advances the two-digit counter when tick is set (its value drops by one every 60 frames), then
   shows the value's tens and ones: snap sets both digit sprites straight to them, otherwise each
   sprite that is idle rolls down to its new digit and the others step their animation. */
void obj_update_anim_pair(struct DigitPair *obj, u8 snap, u8 tick)
{
    s32 digit[2];
    s32 i;
    s32 rest;
    s32 (*divide)(s32, s32);

    if (tick != 0)
    {
        if (++obj->frames > 59)
        {
            obj->frames = 0;
            if (--obj->value < 0)
                obj->value = 0;
        }
    }
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    rest = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->value, 100);
    digit[0] = divide(rest, 10);
    digit[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->value, 10);

    if (snap != 0)
    {
        for (i = 0; i < 2; i++)
        {
            obj->prev[i] = digit[i];
            obj->shown[i] = digit[i];
            obj_load_record(*(void **)(obj->digits[i] + 0x10), digit[i] + 0x1B, 0, 0, 0);
            obj_set_fields_18((struct Obj *)obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x3000, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (obj_is_done((struct Obj *)obj->digits[i]))
            {
                if (obj->shown[i] != digit[i])
                {
                    obj->prev[i] = obj->shown[i];
                    if (--obj->shown[i] < 0)
                        obj->shown[i] = 9;
                    obj_load_record(*(void **)(obj->digits[i] + 0x10), obj->shown[i] + 0x1B, 0, 0, 0);
                    obj_set_fields_18((struct Obj *)obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x2000, 0);
                    obj_setup_slot(obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x3000, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step((struct BigObj *)obj->digits[i]);
        }
    }
}

/* One three-digit number of a DigitPanel */
struct DigitCounter
{
    s32 value;
    s32 shown[3]; /* digit each sprite shows */
    s32 prev[3];  /* digit it showed before */
};

/* Two three-digit numbers of digit sprites (obj_create_group, obj_place_children): each digit
 * sprite rolls up to its new digit. */
struct DigitPanel
{
    u8 *digits[2][3]; /* hundreds, tens and ones digit sprites of each number */
    struct DigitCounter counters[2];
};

struct DigitPanel *obj_create_group(struct DigitPanel *obj, void *list, u32 arg)
{
    s32 i;
    u8 **row;
    u8 **pa;
    u8 **pb;

    for (i = 0; i < 3; i++)
    {
        pa = &obj->digits[0][i];
        *pa = ((InitBigFn)obj_init_big)(heap_alloc2(0x6C, 0, gHeapTagGroupChild, 0), 8);
        list_insert(list, (struct Obj *)(*pa));
        obj_create_sprite_10((struct Obj *)(*pa), 4, 0x5007, 0, 0x11, 3);
        row = obj->digits[1];
        pb = &row[i];
        *pb = ((InitBigFn)obj_init_big)(heap_alloc2(0x6C, 0, gHeapTagGroupChild, 0), 8);
        list_insert(list, (struct Obj *)(*pb));
        obj_create_sprite_10((struct Obj *)(*pb), 4, 0x5007, 0, 0x11, 3);
        *(s32 *)(obj->digits[0][i] + 0x18) = (i << 12) + 0x4000;
        *(s32 *)(obj->digits[0][i] + 0x1C) = 0x1800;
        *(s32 *)(obj->digits[1][i] + 0x18) = (i << 12) + 0x9000;
        *(s32 *)(obj->digits[1][i] + 0x1C) = 0x1800;
    }
    obj->counters[1].value = arg;
    obj_clear_class_flag50((struct EffectObj *)obj);
    obj_place_children(obj, 1);
    return obj;
}

/* Sets the two 3-digit counter panels to their values: the digits of counters[0] (digitsA) and counters[1] (digitsB),
 * hundreds first. flag != 0 shows them at once; otherwise each digit that has finished its animation steps on to the
 * next value (wrapping 9 to 0) and plays its change, and the rest of the digits are stepped. */
void obj_place_children(struct DigitPanel *obj, u8 flag)
{
    s32 digitsA[3];
    s32 digitsB[3];
    s32 i;

    digitsA[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[0].value, 1000), 100);
    digitsA[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[0].value, 100), 10);
    digitsA[2] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[0].value, 10);
    digitsB[0] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[1].value, 1000), 100);
    digitsB[1] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[1].value, 100), 10);
    digitsB[2] = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->counters[1].value, 10);

    if (flag != 0)
    {
        for (i = 0; i < 3; i++)
        {
            obj->counters[0].shown[i] = obj->counters[0].prev[i] = digitsA[i];
            obj_load_record(*(void **)(obj->digits[0][i] + 0x10), digitsA[i] + 0x11, 0, 0, 0);
            obj_set_fields_18((struct Obj *)obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x1800, 0);
            obj->counters[1].shown[i] = obj->counters[1].prev[i] = digitsB[i];
            obj_load_record(*(void **)(obj->digits[1][i] + 0x10), digitsB[i] + 0x11, 0, 0, 0);
            obj_set_fields_18((struct Obj *)obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x1800, 0);
        }
    }
    else
    {
        for (i = 0; i < 3; i++)
        {
            if (obj_is_done((struct Obj *)obj->digits[0][i]))
            {
                if (obj->counters[0].shown[i] != digitsA[i])
                {
                    obj->counters[0].prev[i] = obj->counters[0].shown[i];
                    if (++obj->counters[0].shown[i] > 9)
                        obj->counters[0].shown[i] = 0;
                    obj_load_record(*(void **)(obj->digits[0][i] + 0x10), obj->counters[0].shown[i] + 0x11, 0, 0, 0);
                    obj_set_fields_18((struct Obj *)obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x800, 0);
                    obj_setup_slot(obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step((struct BigObj *)obj->digits[0][i]);
            if (obj_is_done((struct Obj *)obj->digits[1][i]))
            {
                if (obj->counters[1].shown[i] != digitsB[i])
                {
                    obj->counters[1].prev[i] = obj->counters[1].shown[i];
                    if (++obj->counters[1].shown[i] > 9)
                        obj->counters[1].shown[i] = 0;
                    obj_load_record(*(void **)(obj->digits[1][i] + 0x10), obj->counters[1].shown[i] + 0x11, 0, 0, 0);
                    obj_set_fields_18((struct Obj *)obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x800, 0);
                    obj_setup_slot(obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step((struct BigObj *)obj->digits[1][i]);
        }
    }
}

extern struct Sys gSys;

struct RawKeys
{
    u8 filler0[0x28];
    u16 keys;
    u16 keys2A;
};


extern const u8 gStackClass[];
extern const u8 gHeapTagStackPart1[];
extern const u8 gHeapTagStackPart2[];
extern const u8 gHeapTagStackPart3[];
struct BigObj;
struct BigObj *obj_init_big(struct BigObj *obj, u32 kind);
struct Obj;
void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);
struct ObjList;
void list_insert(struct ObjList *list, struct Obj *obj);
void tween_groups_set_flag_bit(u16 index, u8 value);
struct Timer;
void timer_set(struct Timer *timer, u32 frames);
extern const u8 gHeapTagAnimTaskData[];

struct ChildPart
{
    u8 filler0[0xC];
    u32 classC;
    u8 *sprite;
    u8 filler14[0x18 - 0x14];
    s32 x;
    s32 y;
    u8 filler20[0x6C - 0x20];
    s32 unk6C;
    s32 unk70; /* obj_step_bounce: vertical speed, added to unk78 each frame */
    s32 unk74;
    s32 unk78; /* obj_step_bounce: height, bounces (speed halved) between 0x5800 and 0x7800 */
    u8 filler7C[0x84 - 0x7C];
    s32 unk84;
    s32 unk88;
    s32 unk8C;
};

struct StageClass
{
    u8 filler0[0x10];
    s16 thisOffset;
    u16 filler12;
    void (*behavior)(void *, u32);
};

struct SpawnAnim
{
    void *unk0;
    void *unk4;
    u8 filler8[0x18 - 0x8];
    s32 unk18;
    s32 unk1C;
};

struct PuffNode
{
    u8 filler0[0xC];
    u32 classC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    u8 filler24[0x6C - 0x24];
    s32 unk6C;
    s32 unk70;
    s32 unk74;
    s32 unk78;
    s32 unk7C;
};

struct PartA
{
    u8 filler0[0x6C];
    struct ChildPart *bounce1;
    struct ChildPart *bounce2;
    u8 filler74[0x88 - 0x74];
    s32 unk88;
};

struct Rec10
{
    s16 x;
    s16 y;
};

struct StageTarget
{
    u8 filler0[0x10];
    struct Rec10 *rec;
};

struct StageObj
{
    u8 filler0[0x18];
    struct StageClass *cls;
    void *children;
    u8 filler20[0x28 - 0x20];
    void *sprite;
    struct PartA *partA;
    struct ChildPart *part30;
    struct ChildPart *part34;
    struct PlacedObj *placed38;
    struct SpawnAnim *anim3C;
    void *shadowSrc;
    struct StageTarget *target;
    struct ChildPart *part48;
    s32 timer4C;
    s32 lastCount;
    s32 stage;
    s32 nextStage;
    s32 substate;
    s32 unk60;
    s32 tick;
    u16 phaseHw;
    u16 unk6A;
    u16 unk6C;
    u16 flags6E;
};

/* StageObj.stage: the stack minigame's top-level states */
enum StackGameStage
{
    STACK_STAGE_INIT,     /* reload palettes, start the music */
    STACK_STAGE_FADE_IN,  /* wait for timer4C */
    STACK_STAGE_INTRO,    /* obj_step_stage2: stacks close up, instructions text */
    STACK_STAGE_PLAY,     /* obj_spawn_phase: spawn falling pieces until time runs out */
    STACK_STAGE_RESULTS,  /* obj_step_stage4: count the last pieces, show the score */
    STACK_STAGE_PAUSE,    /* obj_tween_state: pause panel, Start returns to nextStage */
    STACK_STAGE_FADE_OUT, /* wait for timer4C */
    STACK_STAGE_EXIT,     /* clear the screen, stop the music, destroy the object */
};

/* gSys + 0x884: mask of palette banks to reload this frame, -1 = all */
#define SYS_PALETTE_RELOAD_OFS 0x884
/* the minigame's music track, played on song slot 0 */
#define STACK_GAME_SONG 5

extern u16 gUnk_02000050[]; /* REG_BLDCNT shadow; [2] is the REG_BLDY shadow */

struct PlacedObj
{
    u8 filler0[0x18];
    s32 unk18;
    u8 filler1C[0x34 - 0x1C];
    s32 unk34;
    u8 filler38[0x50 - 0x38];
    s32 unk50;
};

struct ChildObj
{
    s32 kind;
    u8 filler4[0x8 - 0x4];
    struct ChildObj *next;
    u32 classC;
    u8 *sprite;
    u8 filler14[0x18 - 0x14];
    s32 unk18;                  /* stack: x (8.8 fixed point) */
    s32 unk1C;                  /* stack: y, bounces between 0x4000 and 0x8000 */
    u8 filler20[0x2C - 0x20];
    s32 unk2C;
    struct ChildPart *part30;
    struct ChildPart *part34;
    struct PlacedObj *placed38;
    u8 filler3C[0x48 - 0x3C];
    struct ChildPart *part48;
    u8 filler4C[0x60 - 0x4C];
    s32 unk60;
    s32 unk64;
    u8 filler68[0x6C - 0x68];
    struct ChildPart *part6C;   /* stack: upper part (frame 3) */
    struct ChildPart *part70;   /* stack: lower part (frame 4) */
    struct ChildPart *part74;   /* stack: side part (frame 9, or 0xC when mirrored) */
    s32 unk78;                  /* stack: 1 idle, 2 spreading apart, 3 closing */
    s32 unk7C;
    s32 unk80;                  /* stack: y step per frame */
    s32 unk84;                  /* stack: how far the upper part sits above y */
    s32 unk88;                  /* stack: how far the lower part sits below y */
    s32 unk8C;                  /* stack: side part wobble phase, 0 = still */
};
/* sprite byte 0x11 (its mirror bits) bit 6: drawn flipped horizontally */
#define SPRITE_MIRROR_OFS 0x11
#define SPRITE_MIRROR_FLIP 0x40

extern const u8 gChaseReturnTable[];
u8 timer_tick(struct Timer *timer);
void palette_fill(u16 color);
struct TweenObj;
void obj_copy_pos_to_shadow(struct TweenObj *obj);
u32 obj_script_step(struct BigObj *obj);
u8 obj_is_done(struct Obj *obj);
u8 get_flag_bit(u32 flagId);
void obj_init_class_38fa(struct Obj *obj, u32 offset);
void obj_list_update_pos(struct ObjList *list, u32 camX, u32 camY);
extern const u8 gText[];

static inline u32 sys_lang(void)
{
    /* through a variable offset, as obj_step_stages does: the target adds 0x8C0 to gSys in a register */
    s32 off = 0x8C0;
    return *((u8 *)&gSys + off);
}

/* inlined copy of obj_flag78_test (code_0816E57C.c): a stack part is idle (unk78 == 1), neither
 * spreading apart nor closing */
/* inlined copies of obj_set_flag88_slot97 / obj_clear_flag88_slot97 (code_0816E57C.c): start or
 * stop song 0x97 once, flagged in unk88 */
static inline void flag88_slot97_set(struct PartA *part)
{
    if (part->unk88 == 0)
    {
        part->unk88 = 1;
        set_slot_value(0x97, -1);
    }
}

static inline void flag88_slot97_clear(struct PartA *part)
{
    if (part->unk88 != 0)
    {
        part->unk88 = 0;
        sound_stop_song(0x97);
    }
}

static inline u32 stack_part_idle(struct ChildPart *part)
{
    if (part->unk78 == 1)
    {
        return 1;
    }
    return 0;
}

extern const u8 gParticleClass[];
extern const s8 gPuffBaseTable[];

/* inlined copy of init_vt_08cdec08 (code_0816E57C.c): a falling puff piece of the given kind */
static inline struct PuffNode *puff_init(struct PuffNode *puff, u32 kind)
{
    obj_init_big((struct BigObj *)puff, 6);
    puff->classC = (u32)gParticleClass;
    puff->unk74 = kind;
    puff->unk78 = 0;
    obj_create_sprite_10((struct Obj *)puff, 4, 0x5007, 0, kind + 5, 2);
    puff->unk7C = (s32)gPuffBaseTable[puff->unk74] << 8;
    puff->unk18 = rand_scaled(0x58, 0x98) << 8;
    puff->unk1C = 0xFFFFF800;
    puff->unk20 = 0;
    puff->unk6C = rand_scaled(0xFFFFFF00, 0x100);
    puff->unk70 = 0;
    return puff;
}

/* the anim pair has stopped (no frames left, both halves done) */
static inline u32 anim_pair_done(struct SpawnAnim *anim)
{
    if (anim->unk18 == 0 && (u8)obj_is_done(anim->unk0) && (u8)obj_is_done(anim->unk4))
        return 1;
    return 0;
}

extern const u8 gPairClass[];
extern const u8 gPairPartClass[];
extern const u8 gHeapTagPairPart[];
extern const u8 gHeapTagPairPartB[];

/* inlined copy of init_vt_08cdec38 (code_0816E57C.c): a pair part, frame `frame` of sprite 0x5007 at x */
static inline struct ChildPart *pair_part_init(struct ChildPart *part, u32 frame, s32 x)
{
    obj_init_big((struct BigObj *)part, 1);
    part->classC = (u32)gPairPartClass;
    obj_create_sprite_10((struct Obj *)part, 4, 0x5007, 0, frame, 2);
    part->unk70 = 0;
    part->unk6C = 0;
    part->unk74 = x;
    part->unk78 = 0x7800;
    return part;
}
/* Sets up obj as a pair: its class, two parts (each added to partList), its
   sprite, and cleared state fields, then aims its children. Returns obj. */
struct ChildObj *obj_create_pair_children(struct ChildObj *obj, void *partList)
{
    obj_init_big((struct BigObj *)obj, 0);
    obj->classC = (u32)gPairClass;
    obj->part6C = pair_part_init(heap_alloc2(0x7C, 0, gHeapTagPairPart, 0), 1, 0x5000);
    list_insert(partList, (struct Obj *)obj->part6C);
    obj->part70 = pair_part_init(heap_alloc2(0x7C, 0, gHeapTagPairPartB, 0), 0, 0xA000);
    list_insert(partList, (struct Obj *)obj->part70);
    obj_create_sprite_10((struct Obj *)obj, 4, 0x5007, 0, 2, 2);
    obj->unk78 = 0;
    *(s32 *)&obj->part74 = 0;
    obj->unk80 = 0;
    obj->unk7C = 0;
    obj->unk88 = 0;
    obj_aim_children(obj);
    return obj;
}

/* Stack minigame, each frame: holding B lifts the upper part and holding A the lower one
 * (speed +0x20 per frame up to 0x100), a released part falls back (-0x20 down to -0x200);
 * both then take a bounce step. Sets slot 97's flag while either button is held, then re-aims
 * the children. */
void obj_step_child_speeds(struct ChildObj *obj)
{
    struct ChildPart *part;
    s32 speed;

    if (gSys.keys[0].held & B_BUTTON)
    {
        part = obj->part6C;
        speed = part->unk70 + 0x20;
        part->unk70 = speed;
        if (speed > 0x100)
            part->unk70 = 0x100;
        obj_step_bounce((struct EffectObj *)part);
    }
    else
    {
        part = obj->part6C;
        speed = part->unk70 - 0x20;
        part->unk70 = speed;
        if (speed < -0x200)
            part->unk70 = -0x200;
        obj_step_bounce((struct EffectObj *)part);
    }

    if (gSys.keys[0].held & A_BUTTON)
    {
        part = obj->part70;
        speed = part->unk70 + 0x20;
        part->unk70 = speed;
        if (speed > 0x100)
            part->unk70 = 0x100;
        obj_step_bounce((struct EffectObj *)part);
    }
    else
    {
        part = obj->part70;
        speed = part->unk70 - 0x20;
        part->unk70 = speed;
        if (speed < -0x200)
            part->unk70 = -0x200;
        obj_step_bounce((struct EffectObj *)part);
    }

    if (gSys.keys[0].held & (A_BUTTON | B_BUTTON))
        obj_set_flag88_slot97((struct EffectObj *)obj);
    else
        obj_clear_flag88_slot97((struct EffectObj *)obj);
    obj_aim_children(obj);
}

u32 arc_tan2(s32 x, s32 y);
/* Aims the stack's two parts at each other: the angle of the line from the lower part to the
 * upper one (also the sprite's rotation), the midpoint between them, and the two points one
 * unit either side of the midpoint along that line (1.0 = 0x4000). Both parts are then placed
 * at their positions, the lower one 0x2000 further down. */
void obj_aim_children(struct ChildObj *obj)
{
    s32 dx, dy, len;

    dx = obj->part70->unk74 - obj->part6C->unk74;
    dy = obj->part70->unk78 - obj->part6C->unk78;
    obj->unk84 = -(u16)arc_tan2((s16)(dx >> 8), (s16)(dy >> 8));
    *(u16 *)(obj->sprite + 0xC) = obj->unk84;
    obj->unk18 = obj->part6C->unk74 + (dx >> 1);
    obj->unk1C = obj->part6C->unk78 + (dy >> 1);
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 14, len);
    dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 14, len);
    *(s32 *)&obj->part74 = obj->unk18 - dx;
    obj->unk78 = obj->unk1C - dy;
    obj->unk7C = obj->unk18 + dx;
    obj->unk80 = obj->unk1C + dy;
    obj->part6C->x = obj->part6C->unk74;
    obj->part6C->y = obj->part6C->unk78 + 0x2000;
    obj->part70->x = obj->part70->unk74;
    obj->part70->y = obj->part70->unk78 + 0x2000;
}

/*
 * Builds a stack object at (x, y) (8.8 fixed point) from three parts of sprite 0x5007, each put
 * in `list`: the upper part (frame 3), the lower part (frame 4) and the side part (frame 9).
 * Right of the screen centre (x > 120 px) the upper and lower parts are mirrored and the side
 * part uses frame 0xC. It starts idle, closed, still, bouncing by `yStep` per frame.
 */
struct ChildObj *obj_create_stack(struct ChildObj *obj, void *list, s32 x, s32 y, s32 yStep)
{
    u8 *upperSprite;
    u8 *lowerSprite;

    obj_init_big((struct BigObj *)obj, 2);
    obj->classC = (u32)gStackClass;
    obj->part6C = (struct ChildPart *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart1, 0), 3);
    list_insert(list, (struct Obj *)obj->part6C);
    obj_create_sprite_10((struct Obj *)obj->part6C, 4, 0x5007, 0, 3, 2);
    obj->part70 = (struct ChildPart *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart2, 0), 4);
    list_insert(list, (struct Obj *)obj->part70);
    obj_create_sprite_10((struct Obj *)obj->part70, 4, 0x5007, 0, 4, 2);
    obj->part74 = (struct ChildPart *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagStackPart3, 0), 5);
    list_insert(list, (struct Obj *)obj->part74);
    if (x > 0x7800)
    {
        upperSprite = obj->part6C->sprite;
        lowerSprite = obj->part70->sprite;
        lowerSprite[SPRITE_MIRROR_OFS] |= SPRITE_MIRROR_FLIP;
        upperSprite[SPRITE_MIRROR_OFS] |= SPRITE_MIRROR_FLIP;
        obj_create_sprite_10((struct Obj *)obj->part74, 4, 0x5007, 0, 0xC, 2);
    }
    else
    {
        obj_create_sprite_10((struct Obj *)obj->part74, 4, 0x5007, 0, 9, 2);
    }
    obj->unk18 = x;
    obj->unk1C = y;
    obj->unk7C = 0;
    obj->unk80 = yStep;
    obj->unk84 = 0;
    obj->unk88 = 0;
    obj->unk78 = 1;
    obj->unk8C = 0;
    obj_sync_children_pos(obj);
    return obj;
}

/*
 * Stack minigame, each frame: moves the stack's y by its y step, and turns the step round at
 * the 0x4000 and 0x8000 limits. Then the spread state: state 2 opens the gap above and below
 * (unk84 and unk88) by 0x100 a frame up to 0x1800, then state 0 (fully open); state 3 closes
 * it back to 0, then state 1 (idle). Finally places the parts.
 */
void obj_move_child_step(struct ChildObj *stack)
{
    s32 *ySpeed = &stack->unk80;
    s32 gap;
    s32 nextState;

    stack->unk1C += *ySpeed;
    if (stack->unk1C < 0x4000)
    {
        stack->unk1C = 0x4000;
        *ySpeed = -*ySpeed;
    }
    else if (stack->unk1C > 0x8000)
    {
        stack->unk1C = 0x8000;
        *ySpeed = -*ySpeed;
    }

    if (stack->unk78 == 2)
        goto spread;
    if (stack->unk78 <= 2)
        goto sync;
    if (stack->unk78 == 3)
        goto close;
    goto sync;

spread:
    gap = stack->unk84 + 0x100;
    stack->unk84 = gap;
    stack->unk88 = gap;
    if (stack->unk84 <= 0x1800)
        goto sync;
    stack->unk88 = 0x1800;
    stack->unk84 = 0x1800;
    nextState = 0;
    goto store;

close:
    gap = stack->unk84 - 0x100;
    stack->unk84 = gap;
    stack->unk88 = gap;
    if (stack->unk84 >= 0)
        goto sync;
    stack->unk88 = 0;
    stack->unk84 = 0;
    nextState = 1;

store:
    stack->unk78 = nextState;

sync:
    obj_sync_children_pos(stack);
}

/*
 * Stack minigame: places the parts around the stack at (unk18, unk1C). The upper part sits
 * unk84 above it and the lower part unk88 below it. The side part sits 0x2800 (40 px) to the
 * left (to the right when the stack is mirrored), nudged in by half a sine wave while the
 * wobble phase unk8C runs from 3 up to 0x80 (it stops at 0 again).
 */
void obj_sync_children_pos(struct ChildObj *stack)
{
    s32 phase;
    s32 offset;
    s32 sideX;
    u8 *upperSprite;
    struct ChildPart *side;

    stack->part6C->x = stack->unk18;
    stack->part6C->y = stack->unk1C - stack->unk84;
    stack->part70->x = stack->unk18;
    stack->part70->y = stack->unk1C + stack->unk88;

    phase = stack->unk8C;
    if (phase != 0)
    {
        phase += 3;
        stack->unk8C = phase;
        if (phase > 0x80)
            stack->unk8C = 0;
    }

    upperSprite = stack->part6C->sprite;
    if (upperSprite[SPRITE_MIRROR_OFS] & SPRITE_MIRROR_FLIP)
    {
        offset = gSineTable[*(u8 *)&stack->unk8C];
        side = stack->part74;
        if (offset < 0)
            offset += 0x3F;
        offset >>= 6; /* offset / 64 */
        offset <<= 5;
        offset += -0x2800;
        sideX = stack->unk18 - offset;
    }
    else
    {
        offset = gSineTable[*(u8 *)&stack->unk8C];
        side = stack->part74;
        if (offset < 0)
            offset += 0x3F;
        offset >>= 6; /* offset / 64 */
        offset <<= 5;
        offset += -0x2800;
        sideX = stack->unk18 + offset;
    }
    side->x = sideX;
    side->y = stack->unk1C;
}

struct ChaseClass
{
    u8 filler0[8];
    s16 thisOffset;
    u16 fillerA;
    void (*destroy)(void *self, u32 mode);
};

/* A falling ball of kind 6 (obj_chase_step): bounces off a line and the walls, drops into a stack */
struct ChaseObj
{
    s32 kind;
    u8 filler4[0xC - 0x4];
    const struct ChaseClass *cls;
    u8 *sprite;
    u8 filler14[0x18 - 0x14];
    s32 x;      /* 8.8 */
    s32 y;
    u8 filler20[0x6C - 0x20];
    s32 vx;
    s32 vy;
    s32 points; /* index into gChaseReturnTable */
    s32 state;  /* 0 falling, 1 in the left stack, 2 in the right stack */
    s32 radius;
};

/* The line obj_chase_step bounces the balls off, from (x1, y1) to (x2, y2) */
struct ChaseLine
{
    u8 filler0[0x74];
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
};

void obj_list_unlink(struct ObjList *list, struct Obj *node);

s32 obj_chase_step(struct ChaseObj *ball, void *list, struct ChaseLine *line, void *left, void *right)
{
    s32 nx;
    s32 ny;
    s32 dx;
    s32 dy;
    s32 px;
    s32 py;
    s32 dist;
    s32 lenSq;
    s32 dot;
    s32 cross;
    s32 points;
    s32 (*divFn)(s32, s32);
    s32 r; /* the radius, then x - radius */

    nx = ball->x + ball->vx;
    ny = ball->y + ball->vy;
    switch (ball->state)
    {
    case 0:
        dx = (line)->x2 - (line)->x1;
        dy = (line)->y2 - (line)->y1;
        lenSq = dx * dx + dy * dy;
        px = nx - (line)->x1;
        py = ny - (line)->y1;
        dot = dx * px + dy * py;
        if (lenSq < dot)
        {
            px = (line)->x2 - nx;
            py = (line)->y2 - ny;
            dot = dx * px + dy * py;
        }
        if (dot < 0)
        {
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(px * px + py * py);
        }
        else
        {
            divFn = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
            cross = px * dy - py * dx;
            if (cross < 0)
                cross = -cross;
            dist = divFn(cross, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(lenSq));
        }
        if (dist < ball->radius)
        {
            px = nx - (line)->x1;
            py = ny - (line)->y1;
            dot = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * px + dy * py, lenSq >> 8);
            px = ((dx * dot) >> 8) - px;
            py = ((dy * dot) >> 8) - py;
            ball->x = nx + px - px * ball->radius / dist;
            ball->y = ny + py - py * ball->radius / dist;
            dot = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dx * ball->vx + dy * ball->vy) << 4, lenSq >> 8);
            ball->vx += ((((dx * dot) >> 12) - ball->vx) * 3) >> 1;
            ball->vy += ((((dy * dot) >> 12) - ball->vy) * 3) >> 1;
        }
        else
        {
            if (nx - ball->radius < 0x2000)
            {
                if (ny - ball->radius > ((struct PartA *)left)->bounce1->y
                    && ny + ball->radius < ((struct PartA *)left)->bounce2->y && ball->vx < -0x100)
                {
                    ball->state = 1;
                    ball->vx = (ball->vx * 3) >> 1;
                }
                else
                    ball->vx = (-ball->vx * 3) >> 2;
            }
            else if (nx + ball->radius > 0xD000)
            {
                if (ny - ball->radius > ((struct PartA *)right)->bounce1->y
                    && ny + ball->radius < ((struct PartA *)right)->bounce2->y && ball->vx > 0x100)
                {
                    ball->state = 2;
                    ball->vx = (ball->vx * 3) >> 1;
                }
                else
                    ball->vx = (-ball->vx * 3) >> 2;
            }
            ball->x = nx;
            ball->y = ny;
        }
        if (ball->vx < 0)
            ball->vx++;
        else if (ball->vx > 0)
            ball->vx--;
        break;
    case 1:
        if (ball->radius + ny > ((struct PartA *)left)->bounce2->y)
        {
            ball->vy = -ball->vy >> 1;
            ny = ball->y + ball->vy;
        }
        ball->x = nx;
        ball->y = ny;
        break;
    case 2:
        if (ball->radius + ny > ((struct PartA *)right)->bounce2->y)
        {
            ball->vy = -ball->vy >> 1;
            ny = ball->y + ball->vy;
        }
        ball->x = nx;
        ball->y = ny;
        break;
    }
    ball->vy += 0x40;
    if (ball->vx < -0x400)
        ball->vx = -0x400;
    if (ball->vx > 0x400)
        ball->vx = 0x400;
    if (ball->vy < -0x400)
        ball->vy = -0x400;
    if (ball->vy > 0x400)
        ball->vy = 0x400;
    switch (ball->state)
    {
    case 0:
    {
        s32 y = ball->y;

        r = ball->radius;
        if (y - r > 0xA000)
        {
            obj_list_unlink(list, (struct Obj *)ball);
            if (ball != 0)
                ball->cls->destroy((u8 *)ball + ball->cls->thisOffset, 3);
        }
        break;
    }
    case 1:
    case 2:
        /* off the bottom, or off the left or right edge (dot holds x here) */
        if (ball->y - ball->radius > 0xA000 || (dot = ball->x) + (r = ball->radius) < 0 || (r = dot - r) > 0xF000)
        {
            points = ball->points;
            obj_list_unlink(list, (struct Obj *)ball);
            if (ball != 0)
                ball->cls->destroy((u8 *)ball + ball->cls->thisOffset, 3);
            return (s8)gChaseReturnTable[points];
        }
        break;
    }
    return 0;
}
void timer_init_default(struct Timer *timer);
void *obj_init_empty(struct Obj *obj);
struct TweenObj *obj_clear(struct TweenObj *obj, u16 flags);
void obj_set_pos(struct TweenObj *obj, u32 x, u32 y);
u32 obj_tween_step(struct TweenObj *obj);
void vram_load_packed(const u8 *src, void *dst);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern const u8 gStageClass[];
extern const u8 gHeapTagListBlock[];
extern const u8 gHeapTagWindow08217bbc[];
extern const u8 gHeapTagTween[];
extern vu16 gUnk_0200000C;
extern vu16 gUnk_0200001A;
extern const u8 gScoreLabelsMultilangMarioLuigiFaces[];
extern const u8 gRingSceneScreenMap6800[];
extern const u8 gUnidentifiedDitherStrip08219e45[];
extern u16 gUnk_02000080[];
extern const u8 gUnidentifiedDitherStrip08219d34[];
extern const u16 gTileSetSourceByLang[][6];
extern const u8 gHeapTagTaskPart[];
extern const u8 gPartClass[];
extern const u8 gHeapTagPairChildren[];
extern const u8 gHeapTagStackA[];
extern const u8 gHeapTagStackB[];
extern const u8 gHeapTagPair[];
extern const u8 gHeapTagSceneBlock[];
extern const u8 gHeapTagSpriteA[];
extern const u8 gHeapTagSpriteB[];

/* copies a 4x2 block of language-dependent tiles (tile column x, row y of the map at 0x06006800)
 * to entry dstOff of the same map */
static inline void copy_lang_tiles(u32 x, u32 y, u32 dstOff)
{
  u16 *map = (u16 *) 0x06006800;
  u16 *src = (u16 *) (y * 64 + (x * 2 + (u32) map));

  map += dstOff;
  map[0] = src[0];
  map[1] = src[1];
  map[2] = src[2];
  map[3] = src[3];
  map[32] = src[32];
  map[33] = src[33];
  map[34] = src[34];
  map[35] = src[35];
}

struct StageObj *obj_scene_init(struct StageObj *obj, u8 prio, u8 *data)
{
  s32 best;
  u32 zero;
  u32 slots;
  s32 i;
  s32 off;
  void *list;
  struct SpawnAnim *anim;
  struct ChildPart *child;
  u32 *task;
  u16 *reg;
  u16 winPrio;
  task_insert((struct ListNode *)obj, prio, data);
  obj->cls = (struct StageClass *) gStageClass;
  timer_init_default((struct Timer *)(&obj->timer4C));
  obj->flags6E = 0;
  timer_set((struct Timer *)(&obj->timer4C), 0x20);
  anim_task_start(heap_alloc2(0x24, 0, gHeapTagAnimTaskData, 0), 8, gHeapTagAnimTaskData, 0, 0x20);
  obj->lastCount = 200;
  tween_groups_set_flag_bit(0x1ED, 0);
  write_var(0x1CDD, 0);
  best = (u16) read_var(0x1CE3);
  if (best < 200)
  {
    best = 200;
  }
  obj->children = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagListBlock, 0));
  obj->sprite = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindow08217bbc, 0), 1, 2, 0x17, 0xD);
  winPrio = 0x70;
  *((u16 *) (((u8 *) obj->sprite) + 0xA2)) = winPrio;
  obj->shadowSrc = obj_clear(heap_alloc2(0x30, 0, gHeapTagTween, 0), 8);
  obj_set_pos(obj->shadowSrc, 0, -0xA000);
  obj_tween_step(obj->shadowSrc);
  reg = (u16 *) (&gUnk_0200000C);
  *reg = 0xD02;
  reg++;
  *reg = 0x8E00;
  reg -= 7;
  *reg = 0x1E40;
  reg += 12;
  *((vu16 *) reg) = (gUnk_0200001A = 0);
  vram_load_packed(gScoreLabelsMultilangMarioLuigiFaces, (void *) 0x06000000);
  vram_load_packed(gRingSceneScreenMap6800, (void *) 0x06006800);
  zero = 0;
  cpu_fast_set(&zero, (void *) 0x06007800, 0x01000200);
  off = 0x888;
  if (((*(((u8 *) ((struct RawKeys *)&gSys)) + off)) & 6) == 2)
  {
    vram_load_packed(gUnidentifiedDitherStrip08219e45, reg = gUnk_02000080);
  }
  else
  {
    vram_load_packed(gUnidentifiedDitherStrip08219d34, reg = gUnk_02000080);
  }
  copy_lang_tiles(gTileSetSourceByLang[sys_lang()][0], gTileSetSourceByLang[sys_lang()][1], 0x6D);
  copy_lang_tiles(gTileSetSourceByLang[sys_lang()][2], gTileSetSourceByLang[sys_lang()][3], 0x12);
  copy_lang_tiles(gTileSetSourceByLang[sys_lang()][4], gTileSetSourceByLang[sys_lang()][5], 0x8);
  lookup_or_alloc_13b4(4, 0x5007, -1, 1);
  lookup_or_alloc_14b8(4, 0x5007, -1, 1);
  find_or_alloc_obj_slots(4, 0x5007, 0, 0, 0, &slots, -1);
  task = heap_alloc2(0x24, 0, gHeapTagTaskPart, 0);
  task_insert((struct ListNode *)task, 8, (u8 *)gHeapTagTaskPart);
  task[6] = (u32) gPartClass;
  task[8] = 0;
  task[7] = 0;
  *((u32 **) obj->filler20) = task;
  task[5] = (u32) obj;
  obj->nextStage = 0;
  obj->stage = 0;
  obj->substate = 0;
  obj->unk60 = 0;
  list_insert(obj->children, (struct Obj *)(obj->partA = (struct PartA *) obj_create_pair_children(heap_alloc2(0x8C, 0, gHeapTagPairChildren, 0), obj->children)));
  list_insert(obj->children, (struct Obj *)(obj->part30 = (struct ChildPart *) obj_create_stack(heap_alloc2(0x90, 0, gHeapTagStackA, 0), obj->children, 0, 0x8000, 0x80)));
  list_insert(obj->children, (struct Obj *)(obj->part34 = (struct ChildPart *) obj_create_stack(heap_alloc2(0x90, 0, gHeapTagStackB, 0), obj->children, 0xF000, 0x8000, -0x80)));
  obj->placed38 = (struct PlacedObj *)obj_create_group(heap_alloc2(0x54, 0, gHeapTagTween, 0), obj->children, best);
  anim = heap_alloc2(0x20, 0, gHeapTagPair, 0);
  list = obj->children;
  for (i = 0; i < 2; i++)
  {
    (&anim->unk0)[i] = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSceneBlock, 0), 9);
    list_insert(list, (&anim->unk0)[i]);
    obj_create_sprite_10((&anim->unk0)[i], 4, 0x5007, 0, 0x1B, 3);
    child = (&anim->unk0)[i];
    child->x = 0x7000 + (i * 0x1000);
    child->y = 0x3000;
  }

  obj_set_wait_60((struct EffectObj *)anim);
  obj_update_anim_pair((struct DigitPair *)anim, 1, 0);
  obj->anim3C = anim;
  list_insert(obj->children, (struct Obj *)(obj->target = (struct StageTarget *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpriteA, 0), 7)));
  obj_create_sprite_10((struct Obj *)obj->target, 4, 0x5007, 0, 0xA, 2);
  ((struct ChildPart *) obj->target)->x = 0x12000;
  ((struct ChildPart *) obj->target)->y = 0x7000;
  list_insert(obj->children, (struct Obj *)(obj->part48 = (struct ChildPart *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpriteB, 0), 0xA)));
  obj_create_sprite_10((struct Obj *)obj->part48, 4, 0x5007, 0, 0x25, 2);
  ((union 
  {
    u16 raw;
  } *) (((u8 *) obj->part48) + 0x50))->raw = 0x100;
  obj->part48->x = 0x7800;
  obj->part48->y = 0x3000;
  obj->part48->sprite[0x12] |= 0x10;
  obj_list_update_pos(obj->children, 0, 0);
  obj->unk6A = 0;
  obj->unk6C = 0;
  obj->tick = 0;
  gUnk_02000080[0] = 0;
  gSys.bgPalDirty = 0xFFFF;
  return obj;
}

/*
 * Per-frame update of the stack minigame: runs the current stage (see enum StackGameStage), then
 * copies the background scroll to the BG offset shadows. The exit stage instead clears the
 * palettes, stops the music, turns blending off and destroys the object (vtable call, mode 3).
 * set_slot_target(slot, song, -1) plays a song, slot_reset(slot) stops it.
 */
void obj_step_stages(struct StageObj *game)
{
    u16 *blend;

    rand_scaled(0, 2); /* only advances the RNG */
    switch (game->stage)
    {
    case STACK_STAGE_INIT:
        {
            s32 off = SYS_PALETTE_RELOAD_OFS;
            *(s32 *)((u8 *)&gSys + off) = -1;
        }
        set_slot_target(0, STACK_GAME_SONG, -1);
        game->stage = STACK_STAGE_FADE_IN;
        break;
    case STACK_STAGE_FADE_IN:
        if ((u8)timer_tick((struct Timer *)(&game->timer4C)))
            game->stage = STACK_STAGE_INTRO;
        break;
    case STACK_STAGE_INTRO:
        obj_step_stage2(game);
        break;
    case STACK_STAGE_PLAY:
        obj_spawn_phase(game);
        break;
    case STACK_STAGE_RESULTS:
        obj_step_stage4(game);
        break;
    case STACK_STAGE_PAUSE:
        obj_tween_state((struct EffectObj *)game);
        break;
    case STACK_STAGE_FADE_OUT:
        if ((u8)timer_tick((struct Timer *)(&game->timer4C)))
            game->stage = STACK_STAGE_EXIT;
        break;
    case STACK_STAGE_EXIT:
        palette_fill(0);
        slot_reset(0);
        blend = (u16 *)gUnk_02000050;
        *blend = 0;     /* BLDCNT */
        blend += 2;
        *blend = 0;     /* BLDY */
        if (game != 0)
            game->cls->behavior((u8 *)game + game->cls->thisOffset, 3);
        return;
    default:
        break;
    }
    obj_copy_pos_to_shadow(game->shadowSrc);
}

/*
 * Steps every child in obj's list by its kind (0: speeds, 2: bouncing move, 6: chaser). A chaser
 * step returns the points it scored: their absolute value goes on the score counter (placed38:
 * +0x18 score, clamped to 0..999; +0x34 best score; +0x50 set on a new best), with sound 0x2E for a
 * positive result. A negative result also knocks back part30 (or part34 when +0x60 is set): it starts
 * shrinking (state 3) and shakes, sound 0x40. The table's special result adds 60 to the timer at
 * +0x64 and shows part48 (clears bit 4 of its sprite's +0x12). Then the counter is drawn.
 */
void obj_step_children(struct ChildObj *obj)
{
    struct ChildObj *node;
    struct ChildObj *next;
    s32 points;
    struct ChildPart *part;
    struct PlacedObj *counter;
    u8 *sprite;
    s32 bits;

    node = *(struct ChildObj **)obj->unk1C;
    if (node == 0)
        goto place;
    do
    {
        next = node->next;
        switch (node->kind)
        {
        case 0:
            obj_step_child_speeds(node);
            break;
        case 2:
            obj_move_child_step(node);
            break;
        case 6:
            points = obj_chase_step((void *)node, (void *)obj->unk1C, (struct ChaseLine *)obj->unk2C, obj->part30, obj->part34);
            if (points == (s8)gChaseReturnTable[2])
            {
                obj->unk64 += 60;
                sprite = obj->part48->sprite;
                bits = sprite[0x12];
                sprite[0x12] = bits & ~0x10;
            }
            if (points >= 0)
            {
                if (points > 0)
                {
                    set_slot_value(0x2E, -1);
                    counter = obj->placed38;
                    counter->unk18 += points;
                    if (counter->unk18 < 0)
                        counter->unk18 = 0;
                    if (counter->unk18 > 999)
                        counter->unk18 = 999;
                    if (counter->unk34 < counter->unk18)
                    {
                        counter->unk34 = counter->unk18;
                        counter->unk50 = 1;
                    }
                }
            }
            else
            {
                counter = obj->placed38;
                counter->unk18 -= points;
                if (counter->unk18 < 0)
                    counter->unk18 = 0;
                if (counter->unk18 > 999)
                    counter->unk18 = 999;
                if (counter->unk34 < counter->unk18)
                {
                    counter->unk34 = counter->unk18;
                    counter->unk50 = 1;
                }
                if (obj->unk60 == 0)
                {
                    part = obj->part30;
                    if (part->unk78 == 0)
                    {
                        part->unk78 = 3;
                        part->unk8C += 0x10;
                        set_slot_value(0x40, -1);
                    }
                }
                else
                {
                    part = obj->part34;
                    if (part->unk78 == 0)
                    {
                        part->unk78 = 3;
                        part->unk8C += 0x10;
                        set_slot_value(0x40, -1);
                    }
                }
            }
            break;
        }
        node = next;
    } while (node != 0);

place:
    obj_place_children((struct DigitPanel *)obj->placed38, 0);
}

void obj_step_stage2(struct StageObj *obj)
{
    struct ChildPart *bounce;
    u32 r;
    s32 off;

    switch (obj->substate)
    {
    case 7:
    case 8:
    case 9:
    case 10:
        if ((gSys.keys[0].pressed & 8) != 0)
        {
            if (obj->partA->unk88 != 0)
            {
                obj->partA->unk88 = 0;
                sound_stop_song(0x97);
            }
            set_slot_value(0x37, -1);
            obj->nextStage = 2;
            obj->stage = 5;
            obj->phaseHw = 0;
            return;
        }
    }
    obj_script_step((struct BigObj *)obj->target);
    bounce = obj->partA->bounce1;
    bounce->unk70 += 0x20;
    if (bounce->unk70 > 0x100)
        bounce->unk70 = 0x100;
    obj_step_bounce((struct EffectObj *)bounce);
    bounce = obj->partA->bounce2;
    bounce->unk70 += 0x20;
    if (bounce->unk70 > 0x100)
        bounce->unk70 = 0x100;
    obj_step_bounce((struct EffectObj *)bounce);
    obj_aim_children((struct ChildObj *)obj->partA);
    obj_script_step((struct BigObj *)obj->part30);
    obj_script_step((struct BigObj *)obj->part34);
    obj_place_children((struct DigitPanel *)obj->placed38, 0);
    obj_update_anim_pair((struct DigitPair *)obj->anim3C, 0, 0);

    switch (obj->substate)
    {
    case 0:
        obj->tick = 0;
        obj->placed38->unk18 = 0;
        obj->placed38->unk50 = 0;
        obj->anim3C->unk18 = 0x3C;
        obj->anim3C->unk1C = 0;
        if ((obj->flags6E & 1) != 0)
        {
            obj_setup_slot(obj->part30, obj->part30->x, 0x6000, 0, 0x3C, (u8)0);
            obj_setup_slot(obj->part34, obj->part34->x, 0x6000, 0, 0x3C, (u8)0);
            obj->substate = 7;
            break;
        }
        obj->substate = 1;
        obj->flags6E |= 1;
    case 1:
        obj->part34->unk84 += 0x100;
        if (obj->part34->unk84 > 0x23FF)
        {
            obj_load_record((struct RecObj *)obj->target->rec, 0xA, 0, (void (*)(void *, s32))0, 0);
            obj_setup_slot(obj->target, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            obj->substate = 2;
        }
        break;
    case 2:
        if ((u8)obj_is_done((struct Obj *)obj->target))
        {
            r = (u8)get_flag_bit(0x1F1);
            if (r == 0)
            {
                off = 0x8C0;
                win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C824))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, r);
                obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, r);
                obj->substate = 3;
            }
            else
            {
                off = 0x8C0;
                win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C838))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, 0);
                obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, 0);
                obj->substate = 4;
            }
        }
        break;
    case 3:
        r = obj_flush_anim(obj->sprite);
        if (r == 0)
        {
            obj_release_and_flush(obj->sprite, 0);
            off = 0x8C0;
            win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C838))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, r);
            obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, r);
            obj->substate = 4;
        }
        break;
    case 4:
        r = obj_flush_anim(obj->sprite);
        if (r == 0)
        {
            obj_release_and_flush(obj->sprite, 0);
            obj_load_record((struct RecObj *)obj->target->rec, 0xA, 0, (void (*)(void *, s32))0, r);
            obj_setup_slot(obj->target, 0x12000, 0x7000, 0, 0x1E, (u8)1);
            obj->substate = 5;
        }
        break;
    case 5:
        if ((u8)obj_is_done((struct Obj *)obj->target))
            obj->substate = 6;
        break;
    case 6:
        obj->part34->unk84 -= 0x100;
        if (obj->part34->unk84 <= 0)
        {
            obj->part34->unk84 = 0;
            obj_setup_slot(obj->part30, obj->part30->x, 0x6000, 0, 0x3C, (u8)0);
            obj_setup_slot(obj->part34, obj->part34->x, 0x6000, 0, 0x3C, (u8)0);
            obj->substate = 7;
        }
        break;
    case 7:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            obj_init_class_38fa((struct Obj *)obj->part30, 0x1E);
            obj->substate = 8;
        }
        break;
    case 8:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            obj->substate = 9;
            obj_init_class_38fa((struct Obj *)obj->part30, 0x40);
        }
        break;
    case 9:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            obj->substate = 10;
            obj_init_class_38fa((struct Obj *)obj->part30, 0x1E);
            obj->part30->unk84 = obj->part30->unk88 = obj->part34->unk84 = obj->part34->unk88 = 0;
        }
        else
        {
            obj->part30->unk84 = obj->part30->unk88 = obj->part34->unk84 = obj->part34->unk88 =
                __builtin_abs(gSineTable[(*(s16 *)((u8 *)obj->part30 + 0x4C) * 4) & 0xFF] / 64 * 16);
        }
        break;
    case 10:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            obj->stage = 3;
            obj->substate = 0;
        }
        break;
    }
    obj_sync_children_pos((struct ChildObj *)obj->part30);
    obj_sync_children_pos((struct ChildObj *)obj->part34);
    obj_list_update_pos(obj->children, 0, 0);
    update_obj_list();
}

extern const u8 gHeapTagPuff[];
s32 obj_list_count_value(struct ObjList *list, u32 kind);
/* One frame of the stack minigame's spawn stage. Start leaves the stage at once. Otherwise: the
   substate machine starts the puffs and bounces the two parts, the children and animations step,
   and the stage moves on when the bounce ends. */
void obj_spawn_phase(struct StageObj *obj)
{
    u16 pressed = gSys.keys[0].pressed & 8;
    struct PartA *partA;
    s32 puffKind;
    u32 frame;

    if (pressed)
    {
        partA = obj->partA;
        if (partA->unk88 != 0)
        {
            partA->unk88 = 0;
            sound_stop_song(0x97);
        }
        set_slot_value(0x37, -1);
        obj->nextStage = 3;
        obj->stage = 5;
        obj->phaseHw = 0;
        return;
    }
    switch (obj->substate)
    {
    case 0:
        obj->substate = 1;
        obj->unk60 = 0;
        break;
    case 1:
        if (obj_list_count_value(obj->children, 6) <= 15)
        {
            frame = obj->unk6A + 1;
            obj->unk6A = frame;
            if ((frame & 3) == 0)
            {
                puffKind = 0;
                switch (obj->unk6C)
                {
                case 0:
                    break;
                case 3:
                case 11:
                    puffKind = 1;
                    break;
                case 7:
                    puffKind = 2;
                    break;
                case 15:
                    puffKind = 3;
                    break;
                }
                if (++obj->unk6C > 15)
                    obj->unk6C = 0;
                list_insert(obj->children, (struct Obj *)puff_init(heap_alloc2(0x80, 0, gHeapTagPuff, 0), puffKind));
            }
        }
        if (stack_part_idle(obj->part30) && stack_part_idle(obj->part34))
        {
            if (obj->unk60 == 0)
            {
                obj->part34->unk78 = 2;
                obj->unk60 = 1;
                set_slot_value(0x5C, -1);
            }
            else
            {
                obj->part30->unk78 = 2;
                obj->unk60 = 0;
                set_slot_value(0x5C, -1);
            }
        }
        if (anim_pair_done(obj->anim3C))
        {
            obj->substate = 2;
            obj->part30->unk78 = 3;
            obj->part34->unk78 = 3;
        }
        break;
    case 2:
        if (stack_part_idle(obj->part30) && stack_part_idle(obj->part34))
        {
            obj->substate = 0;
            obj->stage = 4;
        }
        break;
    }
    obj_step_children((struct ChildObj *)obj);
    if (obj->tick != 0)
    {
        obj->tick--;
        obj_update_anim_pair((struct DigitPair *)obj->anim3C, 0, 0);
        if (obj->tick == 0)
        {
            obj_load_record((struct RecObj *)obj->part48->sprite, 0x25, 0, (void (*)(void *, s32))0, 0);
            obj->part48->sprite[0x12] |= 0x10;
        }
    }
    else
    {
        obj_update_anim_pair((struct DigitPair *)obj->anim3C, 0, 1);
    }
    obj_list_update_pos(obj->children, 0, 0);
    update_obj_list();
}
/* Stage 4 of the stage object. Steps the parts and bounces, adds each chasing child's distance to
   the placed record's count (capped at 999, with its best value kept), then runs the substate
   script: slide the two parts in, play the result text (with the record flag when the count is
   a new best), and slide the parts back out before the stage moves on. */
void obj_step_stage4(struct StageObj *obj)
{
    struct ChildObj *node;
    struct ChildObj *next;
    struct ChildPart *bounce;
    struct PlacedObj *placed;
    s32 chaseCount;
    s32 delta;
    s32 limit;
    s32 r;
    u8 zero;
    s32 off;

    obj_script_step((struct BigObj *)obj->target);
    obj_script_step((struct BigObj *)obj->part30);
    obj_script_step((struct BigObj *)obj->part34);
    bounce = obj->partA->bounce1;
    bounce->unk70 -= 0x20;
    if (bounce->unk70 < -512)
        bounce->unk70 = -512;
    obj_step_bounce((struct EffectObj *)bounce);
    bounce = obj->partA->bounce2;
    bounce->unk70 += 0x20;
    limit = 0x100;
    if (bounce->unk70 > limit)
        bounce->unk70 = limit;
    obj_step_bounce((struct EffectObj *)bounce);
    obj_aim_children((struct ChildObj *)obj->partA);

    chaseCount = 0;
    node = *(struct ChildObj **)obj->children;
    while (node != 0)
    {
        next = node->next;
        if (node->kind == 6)
        {
            chaseCount++;
            delta = obj_chase_step((void *)node, obj->children, (struct ChaseLine *)obj->partA, obj->part30, obj->part34);
            if (delta < 0)
                delta = -delta;
            placed = obj->placed38;
            placed->unk18 += delta;
            if (placed->unk18 < 0)
                placed->unk18 = 0;
            if (placed->unk18 > 0x3E7)
                placed->unk18 = 0x3E7;
            if (placed->unk34 < placed->unk18)
            {
                placed->unk34 = placed->unk18;
                placed->unk50 = 1;
            }
        }
        node = next;
    }
    obj_place_children((struct DigitPanel *)obj->placed38, 0);

    switch (obj->substate)
    {
    case 0:
        zero = 0;
        obj->tick = zero;
        obj_load_record((struct RecObj *)obj->part48->sprite, 0x25, 0, (void (*)(void *, s32))0, zero);
        ((u8 *)obj->part48->sprite)[0x12] |= 0x10;
        flag88_slot97_set(obj->partA);
        obj_setup_slot(obj->part30, obj->part30->x, 0x8000, 0, 0x3C, zero);
        obj_setup_slot(obj->part34, obj->part34->x, 0x8000, 0, 0x3C, zero);
        obj->substate = 1;
        break;
    case 1:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            flag88_slot97_clear(obj->partA);
            obj_init_class_38fa((struct Obj *)obj->part30, 0x3C);
            obj->substate = 2;
        }
        break;
    case 2:
        if ((u8)obj_is_done((struct Obj *)obj->part30))
        {
            if (chaseCount == 0)
                obj->substate = 3;
        }
        break;
    case 3:
        obj->part34->unk84 += 0x100;
        if (obj->part34->unk84 > 0x23FF)
        {
            obj_load_record((struct RecObj *)obj->target->rec, 0xA, 0, (void (*)(void *, s32))0, 0);
            obj_setup_slot(obj->target, 0xFC00, 0x7000, 0, 0x5A, (u8)1);
            obj->substate = 4;
        }
        break;
    case 4:
        if ((u8)obj_is_done((struct Obj *)obj->target))
        {
            if (obj->lastCount < obj->placed38->unk18)
            {
                obj->lastCount = obj->placed38->unk18;
                write_var(0x1CDD, obj->lastCount);
                tween_groups_set_flag_bit(0x1ED, 1);
            }
            if (obj->placed38->unk50 != 0)
            {
                write_var(0x1CE3, obj->placed38->unk34);
                r = (u8)get_flag_bit(0x1F1);
                if (!r)
                {
                    tween_groups_set_flag_bit(0x1F1, 1);
                    off = 0x8C0;
                    win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C860))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, r);
                    obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, r);
                    obj->substate = 8;
                }
                else
                {
                    off = 0x8C0;
                    win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C9B4))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, 0);
                    obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, 0);
                    obj->substate = 7;
                }
            }
            else
            {
                off = 0x8C0;
                win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C9A0))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, 0);
                obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, 0);
                obj->substate = 7;
            }
        }
        break;
    case 7:
        switch (r = obj_flush_anim(obj->sprite))
        {
        case 1:
            obj_release_and_flush(obj->sprite, 0);
            obj_load_record((struct RecObj *)obj->target->rec, 0xA, 0, (void (*)(void *, s32))0, 0);
            obj_setup_slot(obj->target, 0x12000, 0x7000, 0, 0x1E, (u8)r);
            obj->substate = 5;
            break;
        case 2:
        case 0x3E7:
            obj_load_record((struct RecObj *)obj->target->rec, 0xB, 0, (void (*)(void *, s32))0, 0);
            obj_release_and_flush(obj->sprite, 0);
            off = 0x8C0;
            win_draw_text(obj->sprite, (u8 *)((const struct { u32 text[8]; } *)(gText + 0x11C874))->text[*((u8 *)&gSys + off)], obj->target->rec->x - 8, obj->target->rec->y - 0x10, 0);
            obj->substate = 8;
            break;
        }
        break;
    case 8:
        if (obj_flush_anim(obj->sprite) == 0)
        {
            obj_release_and_flush(obj->sprite, 0);
            timer_set((struct Timer *)(&obj->timer4C), 0x20);
            anim_task_start(heap_alloc2(0x24, 0, gHeapTagAnimTaskData, 0), 8, gHeapTagAnimTaskData, 1, 0x20);
            obj->stage = 6;
        }
        break;
    case 5:
        if ((u8)obj_is_done((struct Obj *)obj->target))
            obj->substate = 6;
        break;
    case 6:
        obj->part34->unk84 -= 0x100;
        if (obj->part34->unk84 <= 0)
        {
            obj->part34->unk84 = 0;
            obj->substate = 0;
            obj->stage = 2;
        }
        break;
    }
    obj_sync_children_pos((struct ChildObj *)obj->part30);
    obj_sync_children_pos((struct ChildObj *)obj->part34);
    obj_list_update_pos(obj->children, 0, 0);
    update_obj_list();
}
extern void *gUnk_03000D48;
extern void *gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];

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
        obj_start_tween((struct TweenObj *)obj->unk40, 0, 0, 0x14, phase);
        obj->unk68++;
        break;
    case 1:
        if (obj_is_idle((struct TweenObj *)obj->unk40))
        {
            obj->unk68++;
        }
        break;
    case 2:
        if ((gSys.keys[0].pressed & 8) != 0)
        {
            set_slot_value(0x37, -1);
            obj_start_tween((struct TweenObj *)obj->unk40, 0, 0xFFFF6000, 0x14, 0);
            obj->unk68++;
        }
        break;
    case 3:
        if (obj_is_idle((struct TweenObj *)obj->unk40))
        {
            obj->unk54 = obj->unk58;
        }
        break;
    }
    obj_tween_step((struct TweenObj *)obj->unk40);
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
    struct Sys *base;
    u32 head;

    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)((list = (struct FrameList *)gUnk_0203FFB8)->owner,
        list->owner + 0xA14);
    hook = &gUnk_03000D4C;
    head = list->owner;
    base = &gSys;
    *(u32 *)&base->oamCur = ((u32 (*)(u32, u32))*hook)(head, *(u32 *)&base->oamCur);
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
    if ((u32)obj->unk28 != 0)
    {
        window_destroy((void *)obj->unk28, 3);
    }
    sprite = (struct EffectObj *)obj->unk1C;
    if (sprite != 0)
    {
        sprite_cls = (struct ClassB *)sprite->unk0C;
        sprite_cls->update((u32)sprite + sprite_cls->thisOffset, 3);
    }
    obj_run_callbacks();
    set_flags_2_3((u8 *)obj->unk14);
    free_if_bit0_b((void *)&obj->unk4C, 2);
    task_remove((struct ListNode *)obj, flags);
}

/* Switches a particle puff to the particle class, then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_ec08(struct EffectObj *obj, u32 flags)
{
    obj->unk0C = (void *)(u32)gParticleClass;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Sets up a falling puff piece of the given kind: its sprite is frame kind + 5, its value comes
 * from gPuffBaseTable[kind], and its x (8.8 fixed point) and other random fields are randomised. */
struct EffectObj *init_vt_08cdec08(struct EffectObj *puff, u32 kind)
{
    obj_init_big((struct BigObj *)puff, 6);
    puff->unk0C = (void *)(u32)gParticleClass;
    puff->unk74 = kind;
    puff->unk78 = 0;
    obj_create_sprite_10((struct Obj *)puff, 4, 0x5007, 0, kind + 5, 2);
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
    obj->unk0C = (void *)(u32)gStackClass;
    obj_destroy_sprites((struct Obj *)obj, flags);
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
    obj->unk0C = (void *)(u32)gPairClass;
    obj_destroy_sprites((struct Obj *)obj, flags);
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
    obj->unk0C = (void *)(u32)gPairPartClass;
    obj_destroy_sprites((struct Obj *)obj, flags);
}

/* Sets up a pair part: its class, sprite 0x5007 showing frame, cleared unk6C/unk70, x in unk74
 * and 0x7800 in unk78. Returns part. (pair_part_init in code_0816CA84.c is the same code.) */
struct EffectObj *init_vt_08cdec38(struct EffectObj *part, u32 frame, u32 x)
{
    obj_init_big((struct BigObj *)part, 1);
    part->unk0C = (void *)(u32)gPairPartClass;
    obj_create_sprite_10((struct Obj *)part, 4, 0x5007, 0, frame, 2);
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
    if ((u32)obj->unk18 == 0)
    {
        if (obj_is_done((void *)obj->unk00))
        {
            if (obj_is_done((void *)obj->unk04))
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
        (&countdown->unk00)[i] = (u32)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSceneBlock, 0), 9);
        list_insert(list, (void *)(&countdown->unk00)[i]);
        obj_create_sprite_10((void *)(&countdown->unk00)[i], 4, 0x5007, 0, 0x1B, 3);
        digit = (struct EffectObj *)(&countdown->unk00)[i];
        digit->unk18 = 0x7000 + i * 0x1000;
        digit->unk1C = 0x3000;
    }
    obj_set_wait_60(countdown);
    obj_update_anim_pair((struct DigitPair *)countdown, 1, 0);
    return countdown;
}

/* Switches the effect's class (unk18) to gPartClass, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the object's memory. */
void obj_remove_ebf0(struct EffectObj *obj, u32 flags)
{
    obj->unk18 = (u32)gPartClass;
    task_remove((struct ListNode *)obj, flags);
}

/* Constructor of a part object: inserts obj into the task list as `kind`, sets its class to
 * gPartClass and clears unk1C and unk20. Returns obj. */
struct EffectObj *init_vt_08cdebf0(struct EffectObj *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    obj->unk18 = (u32)gPartClass;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}
