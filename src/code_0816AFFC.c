#include "global.h"
#include "ram_routines.h"

void heap_free_b(void *p);
void task_insert(void *node, u8 kind);
void task_remove(void *node, u32 kind);
void obj_destroy_sprites(u8 *obj, u32 flags);
void obj_create_sprite_10(u8 *obj, u32 a, u32 b, u32 c, u32 d, u32 e);
void obj_set_fields_18(u8 *obj, s32 x, s32 y, s32 z);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void list_insert(void *list, void *node);
void obj_clear_class_flag50(u8 *obj);
struct DigitPanel;
void obj_place_children(struct DigitPanel *obj, u8 flag);
void obj_script_step(u8 *obj);
typedef u32 (*MathFn2)(u32, u32);
typedef u32 (*MathFn3)(u32, u32, u32);
typedef u32 (*MathFn4)(u32, u32, u32, u32);
typedef u8 *(*InitBigFn)(void *, u32);
extern const u8 gHeapTagGroupChild[];
u8 obj_is_done(u8 *obj);
void obj_set_pos(void *obj, u32 x, u32 y);
void update_obj_sprite_pos(void *obj, u32 a, u32 b);
void obj_load_scaled_anims(u32 a, u32 b);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// obj_setup_slot's byte flag is built straight in its stack slot (slot address first, then the
// value): a BLKmode one-byte aggregate, kept out of a register by the zero-length array.
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void obj_setup_slot(void *obj, u32 a, u32 b, u32 c, s32 offset, SlotFlagArg flag);
void obj_list_pass_0a8c(void);
void obj_list_unlink(u32 flags, void *obj);
void obj_init_big(u8 *obj, u32 a, u32 b, u32 c);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void set_slot_value(u32 id, s32 value);
extern const u8 gClassEb80[];
extern const u8 gClassEb98[];
extern const u8 gClassEba8[];
extern const u8 gClassEbb8[];
extern const u8 gClassEbc8[];
struct SysVars
{
    u8 filler0[0x2A];
    u16 keys2A;
    u8 filler2C[0x8C0 - 0x2C];
    u8 lang;
};

extern struct SysVars gSys;

// One text in each of the five languages.
struct LangText
{
    u32 text[5];
};

// The current language's text of the LangText at gText + off.
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys.lang])
extern u8 *gUnk_03001030;
extern u32 (*gUnk_03000D48)(u32, u32);
extern u32 (*gUnk_03000D4C)(u32, u32);

struct ObjList
{
    u8 filler0[0x3C];
    u32 head3C;
};

extern struct ObjList gUnk_0203FFB8;

struct VtSlot8
{
    s16 offset;
    u16 filler2;
    void (*fn)(void *, u32);
};

struct ObjVtable
{
    u8 filler0[8];
    struct VtSlot8 slot8;
};

struct ChildObj
{
    u8 filler0[0xC];
    struct ObjVtable *vtable;
    u8 filler10[2];
    u8 flags12;
};

struct ObjChildren
{
    u8 filler0[0xC];
    struct ChildObj *child0C;
    struct ChildObj *child10;
};

struct ObjWithVt
{
    u8 filler0[0xC];
    struct ObjVtable *vtable;
    struct ChildObj *child10;
};

// The player-steered pair of parts (GridLinesObj in code_08169710.c), the fields obj_run_phases uses.
struct PhaseControls
{
    void *part0;   // fires with R
    void *part1;   // fires with L
    u8 filler8[0x50 - 8];
    u32 unk50;     // nonzero: input is ignored
    u32 unk54;
};

// The screen task (ChildStatesObj in code_08169710.c), the fields obj_run_phases uses.
struct PhaseScreen
{
    u8 filler0[0x1C];
    u8 *list;                     // 0x1C: the object list of the shots
    struct PhaseControls *controls; // 0x20
    void *region;                 // 0x24
    u8 filler28[0x38 - 0x28];
    void *window;                 // 0x38: text window
    void *counter;                // 0x3C: the time bar (its label position is read from it)
    void *ring[11];               // 0x40: one shot per list slot, filled in order
    u8 filler6C[0x70 - 0x6C];
    u8 wait[0x474 - 0x70];        // 0x70: timer of the screen's waits (timer_set)
    u32 state;                    // 0x474
    u32 phase;                    // 0x478: step of the phase script (below)
    s32 phaseTimer;               // 0x47C: frames counted in the current step
    s32 unk480;
    u8 filler484[0x490 - 0x484];
    u32 flags;                    // 0x490: 4 = the phase script holds the shots still
};

// The first word of a node in the screen's object list is its kind.
enum PhaseNodeKind
{
    NODE_ORBITER_A = 3,
    NODE_ORBITER_B = 4,
    NODE_SHOT = 5,
    NODE_CHILD = 6,
};

void win_draw_text(void *win, u32 text, s32 x, s32 y, u32 flag);
s32 obj_flush_anim(void *win);
void obj_release_and_flush(void *win, u32 mode);
void timer_set(void *timer, u32 limit);
void anim_task_start(void *task, u32 prio, const void *data, u32 mode, u32 duration);
void grid_lines_obj_step_motion(void *obj, void *region, void *list);
void update_obj_list(void);
extern const u8 gText[];
extern const u8 gAnimTaskTag[];

// Inlined copy of sub_0816C500's test: the bits of mask set in field 0x6C.
static inline u32 obj_flags6c_test(u8 *obj, u32 mask)
{
    return *(u16 *)(obj + 0x6C) & mask;
}

// Inlined copy of obj_init_fields_8c_load: target a1, mode a2, then load record 0x13 (0x10 when
// field 0x98 is at most 1).
static inline void obj_start_record(u8 *obj, u32 a1, u16 a2)
{
    s32 zero;

    *(u32 *)(obj + 0x94) = a1;
    *(u16 *)(obj + 0x92) = (zero = 0, a2);
    *(u16 *)(obj + 0x8E) = zero;
    *(u16 *)(obj + 0x8C) = 4;
    if (*(u16 *)(obj + 0x98) > 1)
        obj_load_record(*(void **)(obj + 0x10), 0x13, 0, 0, zero);
    else
        obj_load_record(*(void **)(obj + 0x10), 0x10, 0, 0, zero);
}

/* One step of the screen's stage script, next to obj_run_phases: phase is the step of the script
   (0 waits 60 frames, then shows a line picked by the screen's flags; 1 waits for the window to clear;
   2 waits for the player's answer and picks the next step; 3 and 4 finish a step and wait),
   and state is the stage to move to next. Then the shots and the object list step. */
void child_states_obj_run_stage(struct PhaseScreen *s)
{
    s32 pos[2];
    u32 flag;
    u32 *flags;
    s32 result;

    pos[0] = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[0];
    pos[1] = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[1] - 0x18;
    flag = 0;
    switch (s->phase)
    {
    case 0:
        if (++s->phaseTimer < 0x3C)
            break;
        s->controls->unk50 = 1;
        flags = &s->flags;
        if (*flags & 1)
        {
            win_draw_text(s->window, LANG_TEXT(0x11C6F8), pos[0], pos[1], flag);
            s->phase = 1;
            break;
        }
        if (*flags & 2)
        {
            win_draw_text(s->window, LANG_TEXT(0x11C978), pos[0], pos[1], flag);
        }
        else
        {
            win_draw_text(s->window, LANG_TEXT(0x11C964), pos[0], pos[1], flag);
            if (*flags & 0x10)
            {
                *flags &= ~0x10;
                *(u32 *)((u8 *)s->window + 0x6C) = 2;
                *(u32 *)((u8 *)s->window + 0x68) = 2;
            }
        }
        s->phase = 2;
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->flags &= ~1;
        s->phase = 0;
        break;
    case 2:
        result = obj_flush_anim(s->window);
        switch (result)
        {
        case 1:
            obj_release_and_flush(s->window, 0);
            s->phase = 3;
            break;
        case 2:
        case 0x3E7:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, LANG_TEXT(0x11C7E8), pos[0], pos[1], flag);
            s->phase = 4;
            break;
        case 3:
            obj_release_and_flush(s->window, 0);
            win_draw_text(s->window, LANG_TEXT(0x11C734), pos[0], pos[1], flag);
            s->controls->unk50 = 3;
            s->phase = 3;
            break;
        }
        break;
    case 3:
        result = obj_flush_anim(s->window);
        if (result != 0)
            break;
        obj_release_and_flush(s->window, 0);
        if (s->controls->unk50 == 3)
        {
            s->state = 3;
            s->phaseTimer = 0;
        }
        else
        {
            s->state = 4;
        }
        s->phase = 0;
        break;
    case 4:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        timer_set(s->wait, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        s->state = 6;
        break;
    }
    grid_lines_obj_step_motion(s->controls, s->region, s->list);
    update_obj_list();
}

// obj+0x3C of the ring stages: the counter obj_counter_step draws (bonus is added on a hit).
struct ObjCounter
{
    s32 max;
    s32 cur;
    s32 bonus;
};

// The ring stage object as far as its counter goes.
struct RingObjHead
{
    u8 filler0[0x3C];
    struct ObjCounter *counter;
};

s32 obj_list_count_value(void *list, u32 value);
void *obj_init_bullet(void *mem, s32 x, s32 y, s32 angle, u32 a, u32 b, s32 c);
void obj_line_bounce_step(void *node, void *tracked, void *list);
u8 obj_node_update(void *node, void *tracked, u32 flag, void *list);
extern const u8 gHeapTagRingItem[];
/* One frame of the screen's phase script: fills the ring with shots, then steps through the
   messages and the orbiter record targets (phase 0-15), and runs the shots, orbiters and
   children on the list unless the script holds them still (flags bit 2). */
void obj_run_phases(struct PhaseScreen *s)
{
    s32 x;
    s32 y;
    u32 textFlag;
    void *list;
    void **slot;
    s32 ofs;
    u8 *node;
    u8 *next;

    x = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[0];
    y = (*(s16 **)(*(u8 **)((u8 *)s->counter + 0xC) + 0x10))[1] - 0x18;
    textFlag = 0;
    switch (s->phase)
    {
    case 0:
        s->unk480 = 0;
        if (obj_list_count_value(s->list, 3) == 0xB)
        {
            if (++s->phaseTimer <= 0x46)
                break;
            s->phaseTimer = 0;
            win_draw_text(s->window, LANG_TEXT(0x11C748), x, y, textFlag);
            s->phase = 1;
        }
        else
        {
            list = s->list;
            ofs = s->phaseTimer * 4;
            slot = s->ring;
            slot = (void **)((u8 *)slot + ofs);
            *slot = obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                    (s->phaseTimer << 8) / 0xB, 0x5A, 0x50, 0xB - s->phaseTimer);
            list_insert(list, *slot);
            s->phaseTimer = s->phaseTimer + 1;
        }
        break;
    case 1:
        if (obj_flush_anim(s->window) != 0)
            break;
        s->phaseTimer = 0;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->ring[5], (u32)s->controls + 0x14, 1);
        s->phase = 2;
        break;
    case 2:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->flags |= 4;
        win_draw_text(s->window, LANG_TEXT(0x11C75C), x, y, textFlag);
        s->phase = 3;
        break;
    case 3:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 4;
        break;
    case 4:
        if (++s->phaseTimer <= 0x78)
            break;
        s->flags |= 4;
        win_draw_text(s->window, LANG_TEXT(0x11C770), x, y, textFlag);
        s->phase = 5;
        break;
    case 5:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 6;
        break;
    case 6:
        if (obj_list_count_value(s->list, 3) > 10)
            break;
        s->phaseTimer = 0;
        s->phase = 7;
        break;
    case 7:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->phaseTimer = 0;
        obj_start_record(s->ring[4], (u32)s->controls->part0 + 0x18, 0);
        s->phase = 8;
        break;
    case 8:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->flags |= 4;
        win_draw_text(s->window, LANG_TEXT(0x11C784), x, y, textFlag);
        s->phase = 9;
        break;
    case 9:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        s->flags &= ~4;
        s->phase = 10;
        s->phaseTimer = 0;
        break;
    case 10:
        if (!obj_flags6c_test(s->controls->part0, 1))
            break;
        if (++s->phaseTimer < 0x3C)
            break;
        win_draw_text(s->window, LANG_TEXT(0x11C798), x, y, textFlag);
        s->phase = 0xB;
        break;
    case 11:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        obj_start_record(s->ring[1], (u32)s->controls->part0 + 0x18, 1);
        s->phase = 0xC;
        break;
    case 12:
        if (obj_list_count_value(s->list, 3) > 10)
            break;
        s->phaseTimer = 0;
        s->phase = 0xD;
        break;
    case 13:
        if (++s->phaseTimer <= 0x3C)
            break;
        s->phaseTimer = 0;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, LANG_TEXT(0x11C7AC), x, y, textFlag);
        s->phase = 0xE;
        break;
    case 14:
        if (obj_flush_anim(s->window) != 0)
            break;
        obj_release_and_flush(s->window, 0);
        win_draw_text(s->window, LANG_TEXT(0x11C7C0), x, y, textFlag);
        s->controls->unk50 = 2;
        s->phase = 0xF;
        break;
    case 15:
        if (obj_flush_anim(s->window) != 0)
            break;
        if (obj_list_count_value(s->list, 4) != 0)
            break;
        s->controls->unk54 = 0;
        obj_release_and_flush(s->window, 0);
        s->phase = 0;
        s->state = 2;
        break;
    }
    if (!(s->flags & 4))
    {
        node = *(u8 **)s->list;
        while (node != NULL)
        {
            next = *(u8 **)(node + 8);
            switch (*(s32 *)node)
            {
            case NODE_ORBITER_A:
            case NODE_ORBITER_B:
                obj_node_update(node, s->controls, 0, s->list);
                break;
            case NODE_SHOT:
                obj_line_bounce_step(node, s->controls, s->list);
                break;
            case NODE_CHILD:
            {
                u32 owner = (u32)s->list;

                if (((struct ObjWithVt *)node)->child10->flags12 & 0x10)
                {
                    obj_list_unlink(owner, node);
                    ((struct ObjWithVt *)node)->vtable->slot8.fn(node + ((struct ObjWithVt *)node)->vtable->slot8.offset, 3);
                }
                break;
            }
            }
            node = next;
        }
    }
    grid_lines_obj_step_motion(s->controls, s->region, s->list);
    update_obj_list();
}

void obj_init_children_classes(void *obj, u32 flag);
u8 obj_children_done(void *obj);
u8 timer_tick(void *timer);
void obj_init_children_sprites(void *obj);
void obj_set_flag490_8(u8 *obj);
void obj_clear_flag490_8(u8 *obj);
void obj_init_pair(void *obj, u32 flag);
void write_var(u32 id, u16 value);
void tween_groups_set_flag_bit(u32 id, u32 value);
u8 get_flag_bit(u32 id);
void obj_set_child_table(void *obj);
s32 rand_scaled(s32 lo, s32 hi);
void obj_wait_children_done(void *obj);
void obj_refresh_children(void *obj);
void obj_counter_step(void *counter);
void obj_run_substates(u8 *obj)
{
    s32 count;
    s32 bestKey;
    u8 *best;
    u8 *node;
    u8 *next;
    u8 *t;
    void *list;
    u32 done;
    u16 low;

    switch (*(u32 *)(obj + 0x478))
    {
    case 0:
        *(u32 *)(obj + 0x480) = 0;
        *(s32 *)(obj + 0x47C) = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 1;
        obj_init_children_classes(*(void **)(obj + 0x6C), 1);
        *(u32 *)(obj + 0x478) = 1;
    case 1:
        obj_load_scaled_anims(*(u32 *)(obj + 0x6C), *(u32 *)(obj + 0x484));
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        timer_set(obj + 0x70, 0x1E);
        *(u32 *)(obj + 0x478) = 2;
        break;
    case 2:
        if (!timer_tick(obj + 0x70))
            break;
        obj_init_children_sprites(*(void **)(obj + 0x6C));
        *(u32 *)(obj + 0x478) = 3;
        break;
    case 3:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        obj_set_flag490_8(obj);
        obj_load_scaled_anims(*(u32 *)(obj + 0x6C), 0);
        obj_init_children_classes(*(void **)(obj + 0x6C), 0);
        *(u32 *)(obj + 0x478) = 4;
        break;
    case 4:
        if (obj_list_count_value(*(void **)(obj + 0x1C), 3) == 0xB)
        {
            *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 0;
            if (++*(s32 *)(obj + 0x47C) <= 0x28)
                break;
            *(s32 *)(obj + 0x47C) = 0;
            obj_init_pair(*(void **)(obj + 0x28), 0);
            *(u32 *)(obj + 0x478) = 5;
        }
        else
        {
            list = *(void **)(obj + 0x1C);
            list_insert(list, obj_init_bullet(heap_alloc2(0x9C, 0, gHeapTagRingItem, 0), 0x8000, 0x8000,
                                              (*(s32 *)(obj + 0x47C) << 8) / 0xB, 0x5A, 0x50, 0xB - *(s32 *)(obj + 0x47C)));
            *(s32 *)(obj + 0x47C) = *(s32 *)(obj + 0x47C) + 1;
        }
        break;
    case 5:
        *(u32 *)(obj + 0x480) = (*(u32 *)(obj + 0x480) + *(s32 *)(*(u8 **)(obj + 0x20) + 0x5C)) & 0xFFFF;
        {
            s32 cur = (*(s32 **)(obj + 0x3C))[1];
            s32 max = (*(s32 **)(obj + 0x3C))[0];

            done = 0;
            if (cur >= max)
                done = 1;
        }
        if (done)
        {
            *(u32 *)(*(u8 **)(obj + 0x20) + 0x50) = 2;
            *(u32 *)(obj + 0x478) = 6;
            *(s32 *)(obj + 0x47C) = 0;
        }
        break;
    case 6:
        if (++*(s32 *)(obj + 0x47C) > 0x78)
        {
            if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x54) > *(s32 *)(obj + 0x488))
            {
                *(s32 *)(obj + 0x488) = *(s32 *)(*(u8 **)(obj + 0x20) + 0x54);
                write_var(0x1CDB, *(s32 *)(obj + 0x488));
                tween_groups_set_flag_bit(0x1EB, 1);
            }
            if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x54) > *(s32 *)(obj + 0x484))
            {
                obj_set_child_table(*(void **)(obj + 0x6C));
                *(s32 *)(obj + 0x484) = *(s32 *)(*(u8 **)(obj + 0x20) + 0x54);
                if (!get_flag_bit(0x1EF))
                {
                    tween_groups_set_flag_bit(0x1EF, 1);
                    win_draw_text(*(void **)(obj + 0x38), LANG_TEXT(0x11C7FC),
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                    *(u32 *)(obj + 0x478) = 0xB;
                }
                else
                {
                    win_draw_text(*(void **)(obj + 0x38), LANG_TEXT(0x11C810),
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                                  (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                    *(u32 *)(obj + 0x478) = 7;
                }
            }
            else
            {
                win_draw_text(*(void **)(obj + 0x38), LANG_TEXT(0x11C1BC),
                              (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                              (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
                *(u32 *)(obj + 0x478) = 7;
            }
        }
        t = *(u8 **)(obj + 0x20);
        *(u32 *)(t + 0x5C) = 0x10;
        *(u32 *)(t + 0x58) = 0;
        {
            s16 *f = (s16 *)(*(u8 **)t + 0x6C);
            s32 m = ~9;

            *f &= m;
            *(s16 *)(((u8 **)t)[1] + 0x6C) &= m;
        }
        break;
    case 7:
        if (obj_flush_anim(*(void **)(obj + 0x38)) == 0 && obj_children_done(*(void **)(obj + 0x6C)))
        {
            win_draw_text(*(void **)(obj + 0x38), LANG_TEXT(0x11C98C),
                          (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                          (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
            *(u32 *)(obj + 0x478) = 8;
        }
        t = *(u8 **)(obj + 0x20);
        *(u32 *)(t + 0x5C) = 0x10;
        *(u32 *)(t + 0x58) = 0;
        {
            s16 *f = (s16 *)(*(u8 **)t + 0x6C);
            s32 m = ~9;

            *f &= m;
            *(s16 *)(((u8 **)t)[1] + 0x6C) &= m;
        }
        break;
    case 8:
        switch (obj_flush_anim(*(void **)(obj + 0x38)))
        {
        case 1:
            obj_release_and_flush(*(void **)(obj + 0x38), 0);
            obj_init_children_sprites(*(void **)(obj + 0x6C));
            *(u32 *)(obj + 0x478) = 9;
            break;
        case 2:
        case 0x3E7:
            obj_release_and_flush(*(void **)(obj + 0x38), 0);
            obj_init_children_sprites(*(void **)(obj + 0x6C));
            *(u32 *)(obj + 0x478) = 0xA;
            break;
        }
        break;
    case 9:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        obj_clear_flag490_8(obj);
        *(u32 *)(obj + 0x478) = 0;
        (*(s32 **)(obj + 0x3C))[1] = 0;
        (*(s32 **)(obj + 0x3C))[2] = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x54) = 0;
        *(u32 *)(*(u8 **)(obj + 0x20) + 0x58) = 0;
        break;
    case 10:
        if (!obj_children_done(*(void **)(obj + 0x6C)))
            break;
        win_draw_text(*(void **)(obj + 0x38), LANG_TEXT(0x11C7E8),
                      (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[0] + 8,
                      (*(s16 **)(*(u8 **)(*(u8 **)(obj + 0x3C) + 0xC) + 0x10))[1] - 0x10, 0);
        obj_clear_flag490_8(obj);
        *(u32 *)(obj + 0x478) = 0xB;
        break;
    case 11:
        if (obj_flush_anim(*(void **)(obj + 0x38)) != 0)
            break;
        obj_release_and_flush(*(void **)(obj + 0x38), 0);
        timer_set(obj + 0x70, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnimTaskTag, 0), 8, gAnimTaskTag, 1, 0x20);
        *(u32 *)(obj + 0x474) = 6;
        break;
    }

    count = 0;
    bestKey = 0;
    best = NULL;
    node = **(u8 ***)(obj + 0x1C);
    while (node != NULL)
    {
        next = *(u8 **)(node + 8);
        switch (*(s32 *)node)
        {
        case 3:
        case 4:
            if (obj_node_update(node, *(void **)(obj + 0x20), *(s32 *)(obj + 0x480) >> 8, *(void **)(obj + 0x1C)))
            {
                if (bestKey < *(u16 *)(node + 0x88))
                {
                    best = node;
                    bestKey = *(u16 *)(node + 0x88);
                }
            }
            else if (*(s16 *)(node + 0x8C) == 4)
            {
                count++;
            }
            break;
        case 5:
            obj_line_bounce_step(node, *(void **)(obj + 0x20), *(void **)(obj + 0x1C));
            count++;
            break;
        case 6:
        {
            void *l = *(void **)(obj + 0x1C);

            if (((struct ObjWithVt *)node)->child10->flags12 & 0x10)
            {
                obj_list_unlink((u32)l, node);
                ((struct ObjWithVt *)node)->vtable->slot8.fn(node + ((struct ObjWithVt *)node)->vtable->slot8.offset, 3);
            }
            break;
        }
        }
        node = next;
    }

    if (best != NULL && count < 3 && rand_scaled(0, 8) == 0)
    {
        if (*(s32 *)(*(u8 **)(obj + 0x20) + 0x58) > 3)
        {
            *(s32 *)(*(u8 **)(obj + 0x20) + 0x58) -= 4;
            low = 0;
        }
        else
        {
            low = 1;
        }
        if (rand_scaled(0, 1) == 0)
            obj_start_record(best, **(u32 **)(obj + 0x20) + 0x18, low);
        else
            obj_start_record(best, (*(u32 **)(obj + 0x20))[1] + 0x18, low);
    }

    grid_lines_obj_step_motion(*(void **)(obj + 0x20), *(void **)(obj + 0x24), *(void **)(obj + 0x1C));
    obj_wait_children_done(*(void **)(obj + 0x28));
    obj_refresh_children(*(void **)(obj + 0x6C));
    if (*(u32 *)(*(u8 **)(obj + 0x20) + 0x50) == 0)
    {
        u8 *a = **(u8 ***)(obj + 0x20);
        u16 bit = 8;
        s16 *f = (s16 *)(a + 0x6C);

        if (*f & 8)
        {
            *f &= ~8;
            (*(s32 **)(obj + 0x3C))[2] += 0x1E;
        }
        else if (*(u16 *)((*(u8 ***)(obj + 0x20))[1] + 0x6C) & bit)
        {
            *(s16 *)((*(u8 ***)(obj + 0x20))[1] + 0x6C) &= ~8;
            (*(s32 **)(obj + 0x3C))[2] += 0x1E;
        }
        obj_counter_step(*(void *volatile *)(obj + 0x3C));
    }
    else if (*(u32 *)(*(u8 **)(obj + 0x20) + 0x50) == 2)
    {
        (*(s32 **)(obj + 0x3C))[2] = 0;
        obj_counter_step(*(void **)(obj + 0x3C));
    }
    update_obj_list();
}

struct ListElem
{
    u32 state;
    u8 filler4[4];
    struct ListElem *next;
    u8 filler0C[4];
    u8 *sprite;
};

/* Per-frame scene update: the camera (obj+0x30) follows the tracked object (obj+0x20), halved and
 * clamped to 0..0x1000 / 0..0x6000; every child in the list (obj+0x1C) is drawn relative to the
 * camera with a depth (sprite+0xE) by its state; flag 8 at obj+0x490 reloads the scaled anims.
 * Last, the wave phase (obj+0x48C) advances and the BG3 HBlank scroll table that
 * start_hblank_scroll_dma reads (gUnk_03001030) starts at row 2..0x1F of obj+0x74, by its sine. */
void obj_update_children(u8 *obj)
{
    u8 *tracked;
    u8 *camera;
    s32 x;
    s32 y;
    s32 clamped;
    struct ListElem *child;
    u32 *phase;
    u32 idx;
    s32 row;
    u8 *rows;
    u8 *waveRows;
    u8 **scrollTable;
    const s16 *sineTab;

    tracked = *(u8 **)(obj + 0x20);
    x = (*(s32 *)(tracked + 0x14) + 0x8000) / 2 - 0x7800;
    y = (*(s32 *)(tracked + 0x1C) + 0x8000) / 2 - 0x5000;
    if (x > 0)
    {
        clamped = x;
        if (clamped > 0x1000)
            clamped = 0x1000;
    }
    else
        clamped = 0;
    x = clamped;
    if (y > 0)
    {
        if (y > 0x6000)
            y = 0x6000;
    }
    else
        y = 0;
    camera = *(u8 **)(obj + 0x30);
    obj_set_pos(camera, x, y);
    child = *(struct ListElem **)*(u8 **)(obj + 0x1C);
    waveRows = obj + 0x74;
    while (child != NULL)
    {
        camera = *(u8 **)(obj + 0x30);
        update_obj_sprite_pos(child, *(u32 *)(camera + 0x18), *(u32 *)(camera + 0x1C));
        switch (child->state)
        {
        case 0:
        case 1:
            *(u16 *)(child->sprite + 0xE) = 0x40;
            break;
        case 7:
            *(u16 *)(child->sprite + 0xE) = 0x20;
            break;
        case 2:
            *(u16 *)(child->sprite + 0xE) = 0x80;
            break;
        case 3:
        case 4:
            *(u16 *)(child->sprite + 0xE) = 0x80;
            break;
        case 5:
        case 6:
            *(u16 *)(child->sprite + 0xE) = 0x10;
            break;
        }
        child = child->next;
    }
    if (*(u32 *)(obj + 0x490) & 8)
        obj_load_scaled_anims(*(u32 *)(obj + 0x6C), *(u32 *)(*(u8 **)(obj + 0x20) + 0x54));
    phase = (u32 *)(obj + 0x48C);
    *phase = (*phase + 1) & 0xFF;
    sineTab = gSineTable;
    idx = *phase & 0xFF;
    row = sineTab[idx];
    if (row < 0)
        row += 0x3F;
    row = (row >> 10) + 0x10;
    scrollTable = (u8 **)&gUnk_03001030;
    if (row > 1)
    {
        if (row > 0x1F)
            row = 0x1F;
        rows = waveRows + row * 4;
    }
    else
        rows = obj + 0x78;
    *scrollTable = rows;
}

/* Sorts the object list with the copied sort routine (gUnk_03000D48), then has the copied emit
 * routine (gUnk_03000D4C) write its sprites into the OAM buffer, and keeps its result in gSys + 0x880. */
void child_states_obj_list_pass_store(void)
{
    struct ObjList *objList;
    u32 (**emitFn)(u32, u32);
    u8 *sys;
    u32 listHead;

    obj_list_pass_0a8c();
    gUnk_03000D48(gUnk_0203FFB8.head3C, gUnk_0203FFB8.head3C + 0xA14);
    objList = &gUnk_0203FFB8;
    emitFn = &gUnk_03000D4C;
    listHead = objList->head3C;
    sys = (u8 *)&gSys;
    *(u32 *)(sys + 0x880) = (*emitFn)(listHead, *(u32 *)(sys + 0x880));
}

/* Clears bit 3 (value 8) of the object's flag word at 0x490. */
void obj_clear_flag490_8(u8 *obj)
{
    *(u32 *)(obj + 0x490) &= -9;
}

/* Sets bit 3 (value 8) of the screen's flags word (0x490): the scaled anims get reloaded. */
void obj_set_flag490_8(u8 *obj)
{
    ((struct PhaseScreen *)obj)->flags |= 8;
}

/* While the held-keys bit 3 (Start on the GBA) is down, sets this object's state word (obj + 0x474) to 4. */
void child_states_obj_state4_if_flag8(u8 *obj)
{
    if (gSys.keys2A & 8)
        *(u32 *)(obj + 0x474) = 4;
}

/* Frees obj when bit 0 of flags is set, as the destructors' free flag asks. */
void obj_helpers_c0f8(u8 *obj, u32 flags)
{
    if (flags & 1)
        heap_free_b(obj);
}

/* Empty callback: does nothing. */
void sub_0816C110(void)
{
}

/* Adds delta to the 32-bit counter at obj+8. */
void sub_0816C114(u8 *obj, s32 delta)
{
    *(s32 *)(obj + 8) += delta;
}

/* Returns 1 once the count at obj+4 has reached the limit at obj+0, else 0. */
s32 sub_0816C11C(u8 *obj)
{
    if (*(s32 *)(obj + 4) >= *(s32 *)obj)
        return 1;
    else
        return 0;
}

/* Resets the count at obj+4 and the running total at obj+8 to zero, starting a new count. */
void sub_0816C130(u8 *obj)
{
    *(u32 *)(obj + 4) = 0;
    *(u32 *)(obj + 8) = 0;
}

/* Destroys the object's two child objects (each through its vtable's destroy slot, mode 3), then
   frees obj itself when freeObj bit 0 is set. Called as the destructor of an ObjChildren. */
void sub_0816C138(struct ObjChildren *obj, u32 freeObj)
{
    struct ChildObj *child;

    child = obj->child10;
    if (child != NULL)
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    child = obj->child0C;
    if (child != NULL)
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    if (freeObj & 1)
        heap_free_b(obj);
}

/* If the child (child10) has flag 0x10 set, takes obj out of the list and calls its vtable's
 * slot 8 handler with message 3. */
void sub_0816C180(struct ObjWithVt *obj, u32 list)
{
    struct ChildObj *child;

    child = obj->child10;
    if (child->flags12 & 0x10)
    {
        obj_list_unlink(list, obj);
        if (obj != NULL)
            obj->vtable->slot8.fn((u8 *)obj + obj->vtable->slot8.offset, 3);
    }
}

/* Gives obj the gClassEb98 class (stored at offset 0xC) and destroys its sprites (flags as in obj_destroy_sprites). */
void obj_destroy_eb98(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEb98;
    obj_destroy_sprites(obj, flags);
}

struct SpriteAttr12
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* Sets up obj as a sprite-carrying object of kind 6 with class gClassEb98: it gets sprite 0x415A
 * from bank 3 (mode 1) and is placed at pos, moved back by offX in x and offZ in z. Returns obj. */
u8 *obj_init_sprite_offset(u8 *obj, s32 *pos, s32 offX, s32 offZ)
{
    struct SpriteAttr12 *sprite;

    obj_init_big(obj, 6, offX, offZ);
    *(u32 *)(obj + 0xC) = (u32)gClassEb98;
    obj_create_sprite_10(obj, 3, 0x415A, 0, 0, 2);
    sprite = (struct SpriteAttr12 *)*(u8 **)(obj + 0x10);
    sprite->mode = 1;
    obj_set_fields_18(obj, pos[0] - offX, pos[1], pos[2] - offZ);
    return obj;
}

/* Sets the object's fields at +0x94 (a1), +0x92 (a2), zeroes +0x8E and +0x8C is set to 4. Then loads
   record 0x13 from the object's record (+0x10) when the halfword at +0x98 is above 1, else record 0x10. */
void obj_init_fields_8c_load(u8 *obj, u32 a1, u16 a2)
{
    s32 zero;

    *(u32 *)(obj + 0x94) = a1;
    *(u16 *)(obj + 0x92) = (zero = 0, a2);
    *(u16 *)(obj + 0x8E) = zero;
    *(u16 *)(obj + 0x8C) = 4;
    if (*(u16 *)(obj + 0x98) > 1)
        obj_load_record(*(void **)(obj + 0x10), 0x13, 0, 0, zero);
    else
        obj_load_record(*(void **)(obj + 0x10), 0x10, 0, 0, zero);
}

/* Moves an orbiting object around its centre once its current motion is done: the
   angle at +0x7C (0-255) picks a point on the sine and cosine tables, scaled by the
   X and Y radii at +0x80 and +0x84 and added to the centre at +0x6C and +0x74. The
   object is then placed there with slot 0x16. */
void child_states_obj_orbit_step(u8 *obj)
{
    u8 zero = 0;
    s32 sinVal;
    s32 cosVal;
    s32 posX;
    s32 posY;
    u32 angle;
    const s16 *sineTab;

    if (obj_is_done(obj))
    {
        sineTab = gSineTable;
        angle = (*(u32 *)(obj + 0x7C)) & 0xFF;
        sinVal = sineTab[angle];
        if (sinVal < 0)
            sinVal += 0x3F;
        posX = *(s32 *)(obj + 0x6C) + (sinVal >> 6) * *(s32 *)(obj + 0x80);
        cosVal = gCosineTable[angle];
        if (cosVal < 0)
            cosVal += 0x3F;
        posY = *(s32 *)(obj + 0x74) + (cosVal >> 6) * *(s32 *)(obj + 0x84);
        obj_setup_slot(obj, posX, 0, posY, 0x16, zero);
    }
}

/* Sets the object's class (its +0xC behaviour pointer) to gClassEba8, then destroys its sprites with
   obj_destroy_sprites; bit 0 of flags frees the object. */
void obj_destroy_eba8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEba8;
    obj_destroy_sprites(obj, flags);
}

/* If other isn't marked yet and lies within about 0x8FFF (distance squared, scaled by 1/256) of obj,
   marks other (bit 0 of its flags at 0x6C), sets obj's state at 0x6C to 6 and returns 1. */
u32 obj_near_mark(u8 *obj, u8 *other)
{
    u16 markBit;
    u16 *otherFlags;
    s32 dx;
    s32 dy;

    markBit = 1;
    otherFlags = (u16 *)(other + 0x6C);
    if ((*otherFlags & markBit) != 0)
        return 0;
    dx = *(s32 *)(obj + 0x18) - *(s32 *)(other + 0x18);
    dy = *(s32 *)(obj + 0x20) - *(s32 *)(other + 0x20);
    if (((dx * dx + dy * dy) >> 8) > 0x8FFF)
        return 0;
    set_slot_value(0x37, -1);
    *otherFlags |= markBit;
    *(u32 *)(obj + 0x6C) = 6;
    return 1;
}

/* Launches proj from src: clears bit 0 of src's flags, starts proj's 0x78-frame timer, loads record 0xB
 * for proj, sets its velocity from src's speed values (scaled by 1/8) and switches proj to state 3. */
void obj_set_speed_from(u8 *proj, u8 *src)
{
    u16 *srcFlags;
    s32 mask;
    u16 cleared;
    s32 zero;
    s32 vy;

    srcFlags = (u16 *)(src + 0x6C);
    mask = -2;
    cleared = mask & *srcFlags;
    zero = 0;
    *srcFlags = cleared;
    set_slot_value(0x4C, -1);
    *(u32 *)(proj + 0x80) = 0x78;
    obj_load_record(*(void **)(proj + 0x10), 0xB, 0, 0, zero);
    vy = *(s32 *)(src + 0x7C);
    *(s32 *)(proj + 0x70) = -vy * (*(s32 *)(src + 0x78) >> 3);
    *(s32 *)(proj + 0x78) = vy * (*(s32 *)(src + 0x74) >> 3);
    *(u32 *)(proj + 0x6C) = 3;
}

/* Switches the object's class (+0x0C) to gClassEbb8, then destroys its sprites. flags go to obj_destroy_sprites. */
void obj_destroy_ebb8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEbb8;
    obj_destroy_sprites(obj, flags);
}

struct FlagHolder
{
    u8 filler0[0x6C];
    u16 flags6C;
};

struct ObjFlagPair
{
    struct FlagHolder *first;
    struct FlagHolder *second;
    u8 filler8[0x50];
    u32 unk58;
    u32 unk5C;
};

/* Sets the pair's field 0x5C to 0x10 and its field 0x58 to 0, then clears bits 0 and 3
 * (mask ~9) of the flags word at 0x6C in both of the pair's objects. */
void obj_clear_flags_6c(struct ObjFlagPair *pair)
{
    s32 mask;

    pair->unk5C = 0x10;
    pair->unk58 = 0;
    {
        u16 *flags = &pair->first->flags6C;

        mask = -10;
        *flags = mask & *flags;
    }
    pair->second->flags6C = mask & pair->second->flags6C;
}

/* Frees obj only when bit 0 of flag is set. */
void sub_0816C3F4(u8 *obj, u32 flag)
{
    if (flag & 1)
        heap_free_b(obj);
}

/* Destroys a big object of the gClassEbc8 class: switches its class, then obj_destroy_sprites (which frees it when flags bit 0 is set). */
void obj_destroy_ebc8(u8 *obj, u32 flags)
{
    *(u32 *)(obj + 0xC) = (u32)gClassEbc8;
    obj_destroy_sprites(obj, flags);
}

/* Initialises a big object of the gClassEbc8 class: obj_init_big, then the class vtable, zeroed
 * fields at 0x6C-0x75, a 0x100 value at 0x78 and b at 0x7C. Returns obj. */
u8 *init_vt_08cdebc8(u8 *obj, u32 a, u32 b, u32 c)
{
    s32 zero;

    obj_init_big(obj, a, b, c);
    *(u32 *)(obj + 0xC) = (u32)gClassEbc8;
    *(u16 *)(obj + 0x6C) = zero = 0;
    *(u16 *)(obj + 0x6E) = zero;
    *(u16 *)(obj + 0x70) = c;
    *(u32 *)(obj + 0x74) = zero;
    *(u32 *)(obj + 0x78) = 0x100;
    *(u32 *)(obj + 0x7C) = b;
    return obj;
}

/* HBlank IRQ handler: copies the first row of the BG3 scroll table (gUnk_03001030, rows of x, y) into
 * BG3HOFS/BG3VOFS, then starts DMA channel 0 to feed the remaining rows to BG3HOFS on each scanline. */
void start_hblank_scroll_dma(void)
{
    u16 *rows;
    vu32 *dma;

    *(vu16 *)REG_ADDR_BG3HOFS = ((u16 *)gUnk_03001030)[0];
    *(vu16 *)REG_ADDR_BG3VOFS = ((u16 *)gUnk_03001030)[1];
    rows = (u16 *)gUnk_03001030;
    dma = (vu32 *)(REG_ADDR_BG3VOFS + 0x92);
    REG_DMA0CNT_H = 0;
    dma[0] = (u32)(rows + 2);
    dma[1] = REG_ADDR_BG3HOFS;
    dma[2] = 0xA6600001;
}

/* Points the task's class (offset 0x18) at gClassEb80, then removes it from the task list. flags as for
 * task_remove: bit 0 also frees the task's memory. */
void obj_remove_eb80(u8 *task, u32 flags)
{
    *(u32 *)(task + 0x18) = (u32)gClassEb80;
    task_remove(task, flags);
}

/* Initialises a freshly allocated object of class gClassEb80: inserts it into the task list with
 * priority `kind`, sets its class pointer (+0x18) and clears the two words at +0x1C and +0x20. */
u8 *init_vt_08cdeb80(u8 *obj, u8 kind)
{
    task_insert(obj, kind);
    *(u32 *)(obj + 0x18) = (u32)gClassEb80;
    *(u32 *)(obj + 0x20) = 0;
    *(u32 *)(obj + 0x1c) = 0;
    return obj;
}

/* Returns 1 when any bit of mask is set in the object's u16 flags at 0x90, else 0. */
u32 obj_flag_helpers_90_6c(u8 *obj, u32 mask)
{
    u32 bits = *(u16 *)(obj + 0x90) & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void sub_0816C4E0(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x90) &= ~mask;
}

/* Sets the bits in `mask` in the u16 flags at offset 0x90 of the object. */
void sub_0816C4F0(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x90) |= mask;
}

/* Returns 1 if any bit of mask is set in the u16 flags at offset 0x6C of the object, otherwise 0 (the test of obj_flags6c_test). */
u32 sub_0816C500(u8 *obj, u32 mask)
{
    u32 bits = *(u16 *)(obj + 0x6C) & mask;
    return (-bits | bits) >> 31;
}

/* Clears the bits in `mask` in the u16 flags at offset 0x6C of the object. */
void sub_0816C510(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x6C) &= ~mask;
}

/* Sets the bits of mask in the object's flags word at 0x6C (the counterpart of obj_flags6c_test). */
void sub_0816C520(u8 *obj, u16 mask)
{
    *(u16 *)(obj + 0x6C) |= mask;
}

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
            obj_set_fields_18(obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x3000, 0);
        }
    }
    else
    {
        for (i = 0; i < 2; i++)
        {
            if (obj_is_done(obj->digits[i]))
            {
                if (obj->shown[i] != digit[i])
                {
                    obj->prev[i] = obj->shown[i];
                    if (--obj->shown[i] < 0)
                        obj->shown[i] = 9;
                    obj_load_record(*(void **)(obj->digits[i] + 0x10), obj->shown[i] + 0x1B, 0, 0, 0);
                    obj_set_fields_18(obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x2000, 0);
                    obj_setup_slot(obj->digits[i], *(s32 *)(obj->digits[i] + 0x18), 0x3000, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[i]);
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
        list_insert(list, *pa);
        obj_create_sprite_10(*pa, 4, 0x5007, 0, 0x11, 3);
        row = obj->digits[1];
        pb = &row[i];
        *pb = ((InitBigFn)obj_init_big)(heap_alloc2(0x6C, 0, gHeapTagGroupChild, 0), 8);
        list_insert(list, *pb);
        obj_create_sprite_10(*pb, 4, 0x5007, 0, 0x11, 3);
        *(s32 *)(obj->digits[0][i] + 0x18) = (i << 12) + 0x4000;
        *(s32 *)(obj->digits[0][i] + 0x1C) = 0x1800;
        *(s32 *)(obj->digits[1][i] + 0x18) = (i << 12) + 0x9000;
        *(s32 *)(obj->digits[1][i] + 0x1C) = 0x1800;
    }
    obj->counters[1].value = arg;
    obj_clear_class_flag50((u8 *)obj);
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
            obj_set_fields_18(obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x1800, 0);
            obj->counters[1].shown[i] = obj->counters[1].prev[i] = digitsB[i];
            obj_load_record(*(void **)(obj->digits[1][i] + 0x10), digitsB[i] + 0x11, 0, 0, 0);
            obj_set_fields_18(obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x1800, 0);
        }
    }
    else
    {
        for (i = 0; i < 3; i++)
        {
            if (obj_is_done(obj->digits[0][i]))
            {
                if (obj->counters[0].shown[i] != digitsA[i])
                {
                    obj->counters[0].prev[i] = obj->counters[0].shown[i];
                    if (++obj->counters[0].shown[i] > 9)
                        obj->counters[0].shown[i] = 0;
                    obj_load_record(*(void **)(obj->digits[0][i] + 0x10), obj->counters[0].shown[i] + 0x11, 0, 0, 0);
                    obj_set_fields_18(obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x800, 0);
                    obj_setup_slot(obj->digits[0][i], *(s32 *)(obj->digits[0][i] + 0x18), 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[0][i]);
            if (obj_is_done(obj->digits[1][i]))
            {
                if (obj->counters[1].shown[i] != digitsB[i])
                {
                    obj->counters[1].prev[i] = obj->counters[1].shown[i];
                    if (++obj->counters[1].shown[i] > 9)
                        obj->counters[1].shown[i] = 0;
                    obj_load_record(*(void **)(obj->digits[1][i] + 0x10), obj->counters[1].shown[i] + 0x11, 0, 0, 0);
                    obj_set_fields_18(obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x800, 0);
                    obj_setup_slot(obj->digits[1][i], *(s32 *)(obj->digits[1][i] + 0x18), 0x1800, 0, 6, (u8)1);
                }
            }
            else
                obj_script_step(obj->digits[1][i]);
        }
    }
}
