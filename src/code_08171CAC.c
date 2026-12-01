#include "global.h"

struct HudObj
{
    u8 filler0[0x0C];
    const void *classPtr;
    u8 filler10[0x14 - 0x10];
    u32 unk14;
    u32 unk18;
    u32 unk1C;
    u32 unk20;
    u32 unk24;
    u8 filler28[0x30 - 0x28];
    u32 unk30;
    u8 filler34[0x38 - 0x34];
    u32 unk38;
    u8 filler3C[0x44 - 0x3C];
    u32 state44;
    u8 filler48[0x52 - 0x48];
    u16 unk52;
    u8 filler54[0x56 - 0x54];
    u16 unk56;
    u8 filler58[0x6C - 0x58];
    s32 unk6C; /* countdown counter: seconds left (starts at 180) */
    s32 unk70; /* frames into the current second, 0..59 */
    u16 unk74; /* parts B and C: bit 0 no shifting the row/column, bit 1 no moving; the counter: nonzero = drawn each frame */
    u8 filler76[0xD8 - 0x76];
    u32 unkD8;
    u8 fillerDC[0xE0 - 0xDC];
    u32 unkE0;
    u8 fillerE4[0xE8 - 0xE4];
    u16 unkE8;
    u16 unkEA;
};

struct OwnerChild
{
    u8 filler0[0x10];
    s16 *spot; /* where the HUD's text goes: x, y */
};

struct OwnerSlots
{
    struct OwnerChild *child0;
    u8 filler4[0xA8 - 0x4];
    u32 unkA8;
    u32 unkAC;
    u32 unkB0;
    u32 unkB4;
    u32 unkB8;
    u32 unkBC;
    u32 unkC0;
    u32 unkC4;
    u32 unkC8;
    u32 unkCC;
    u32 unkD0;
    u32 unkD4;
    u32 unkD8;
    u8 fillerDC[0xE0 - 0xDC];
    u32 unkE0;
    u8 fillerE4[0xE8 - 0xE4];
    u16 unkE8;
};

struct StageSwitch
{
    u32 state;
    u8 filler4[0x10 - 0x4];
    void *unk10;
};

struct LinkDC
{
    u8 filler0[0xDC];
    u16 unkDC;
};

struct FnSlotA
{
    u8 filler0[0x10];
    s16 off10;
    u16 filler12;
    void (*fn14)(void *, u32);
};

struct ChildA
{
    u8 filler0[0x18];
    struct FnSlotA *tbl18;
};

struct FnSlotB
{
    u8 filler0[0x8];
    s16 off8;
    u16 filler10;
    void (*fn)(void *, u32);
};

struct ChildB
{
    u8 filler0[0xC];
    struct FnSlotB *tbl;
};

struct KeyRam
{
    u8 filler0[0x2A];
    u16 held;
    u8 filler2C[0x8C0 - 0x2C];
    u8 lang8C0;
};

extern struct KeyRam gSys;
extern const u8 gClassEc78[];
extern const u8 gClassSpriteB[];
extern const u8 gClassSpriteA[];
extern const u8 gClassCounter[];
extern const u8 gClassTask[];
extern const u8 gClassScene[];

void obj_destroy_sprites(void *obj, u32 flags);
void obj_release_sprites(void *obj);
void obj_update_sprites(void *obj);
void heap_free_b(void *p);
void task_insert(void *node, u8 kind);
void task_remove(void *node, u32 kind);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 value);
void *obj_init_big(void *obj, u32 first);
void obj_restore_counter_tiles(void *obj);
void obj_draw_counter(void *obj);
void obj_list_pass_0a8c(void);
extern void *gUnk_03000D48;
extern void *gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
void write_var(u16 id, u16 value);
void window_destroy(void *win, u32 flags);
void obj_run_callbacks(void);
void set_flags_2_3(u32 v);
void free_if_bit0(void *ptr, u32 flags);
void free_if_bit0_b(void *ptr, u32 flags);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void obj_copy_mode_fields(void *obj);
void obj_update_frame_flags(void *obj);
void obj_set_table_44(void *obj, const void *table);
void obj_set_frame_table(void *obj, const void *table);
void obj_create_sprite_10(void *obj, u32 a, u32 kind, u32 b, u32 c, u32 d);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
// The original builds obj_setup_slot's byte flag straight in its stack slot (slot address
// first, then the value). That happens for a BLKmode one-byte aggregate: the zero-length
// array keeps SlotFlag (and the union) out of a register, so the u8 lands in place.
struct SlotFlag
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void obj_setup_slot(void *obj, u32 a, u32 b, u32 c, s32 offset, SlotFlagArg flag);
extern const u8 gSlidePartCTimerScript[];
extern const u8 gSlidePartBTimerScript[];
extern const u8 gSpriteFrameBaseByMode[];
extern s16 gSineTable[];
extern s16 gCosineTable[];
extern struct ModelCtx *gModelCtx;

struct ObjRecord
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[4];
    u16 unkC;
    u8 filler10[0x34 - 0x10];
    u32 model;
};

struct ModelCtx
{
    u8 filler0[0x38];
    u32 model;
};

struct Point1Obj
{
    u8 filler0[8];
    struct ObjRecord *rec;
    u32 *data;
    u8 filler10[2];
    s16 posX;
    s16 posY;
    s16 posZ;
    u8 filler18[3];
    u8 flags;
};

struct Point1Local
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};

u32 block_flag_byte(struct ObjRecord *rec);
void oam_list_rows_b(u32 model, u32 h);
void offset_words_camera(s32 *x, s32 *y, s32 *z, u32 w);
void oam_place_points(u32 *slot, u32 h, s32 x, s32 y, s32 z, u32 a, u32 b);

// The slot HUD object (code_081702A4.c's struct SlotObj).
struct SlideHud
{
    u8 filler0[0x1C];
    void *list1C;           /* the HUD's object list */
    void *window20;         /* the HUD's text window */
    u8 filler24[0x28 - 0x24];
    struct HudObj *scriptA; /* part B */
    struct HudObj *scriptB; /* part C */
    struct OwnerSlots *board;
    struct HudObj *sprites34;
    void *tween38;
    struct HudObj *counter3C; /* the countdown counter */
    u8 timer40[0x44 - 0x40];
    u32 state;
    u32 stage48;
    s32 best4C;
    u16 flags50;
};

extern const u8 gText[];

static inline u8 owner_has_children_inline(struct OwnerSlots *owner)
{
    if (owner->unkA8 != 0 || owner->unkAC != 0 || owner->unkB0 != 0 || owner->unkB4 != 0
        || owner->unkB8 != 0 || owner->unkBC != 0 || owner->unkC0 != 0 || owner->unkC4 != 0
        || owner->unkC8 != 0 || owner->unkCC != 0 || owner->unkD0 != 0 || owner->unkD4 != 0)
    {
        return 1;
    }
    return 0;
}

/* The same test as a loop over the twelve child slots unkA8..unkD4. */
static inline u8 owner_any_child(struct OwnerSlots *owner)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if ((&owner->unkA8)[i] != 0)
            return 1;
    }
    return 0;
}

static inline void slide_part_b_setup_inline(struct HudObj *obj)
{
    obj_copy_mode_fields(obj);
    obj_setup_slot(obj, 0x4800, 0, 0x2400, (obj->unk6C + 1) << 3, (u8)0);
    obj->unk52 = 6;
    obj->unk56 = 1;
    obj_update_frame_flags(obj);
    obj_set_table_44(obj, gSlidePartBTimerScript);
    obj->unk6C = 0;
}

static inline void slide_part_c_setup_inline(struct HudObj *obj)
{
    obj_copy_mode_fields(obj);
    obj_setup_slot(obj, 0x3000, 0, 0x3C00, (obj->unk6C + 1) << 3, (u8)0);
    obj->unk52 = 0;
    obj->unk56 = 1;
    obj_update_frame_flags(obj);
    obj_set_table_44(obj, gSlidePartCTimerScript);
    obj->unk6C = 0;
}

void obj_build_jitter_table(struct OwnerSlots *obj, const u8 *src, u8 shuffle, u8 reset);
void obj_update_slot(struct HudObj *cursor, struct OwnerSlots *board);
void obj_update_slot_2(struct HudObj *cursor, struct OwnerSlots *board);
void owner_update_children(struct OwnerSlots *owner, void *list);
void obj_tween_step(void *tween);
void obj_update_sprite_mode(struct HudObj *obj, struct OwnerSlots *owner, u32 x, u32 y);
s32 obj_flush_anim(const void *win);
void obj_slide_setup(void *win, s32 x, s32 y, s32 steps);
u8 obj_slide_advance(void *win);
void obj_release_and_flush(void *obj, u32 mode);
u8 obj_is_done(void *obj);
void obj_set_table_fields(void *obj, const void *table);
void win_draw_text(void *win, u32 text, s32 x, s32 y, u32 flag);
void obj_list_update_pos(void *list, u32 a, u32 b);
void update_obj_list(void);
extern const u8 gSlideOwnerJitterTableStage0[];
extern const u8 gSlideOwnerJitterTableStage8[];
void obj_phase_slide_a(struct SlideHud *obj)
{
    s16 *spot;
    register s32 x asm("r4");
    register s32 y asm("r5");
    u32 flag;

    spot = obj->board->child0->spot;
    x = spot[0];
    {
        register s32 raw asm("r0") = spot[1];

        y = raw - 0x18;
    }
    flag = 0;
    obj_update_slot(obj->scriptA, obj->board);
    obj_update_slot_2(obj->scriptB, obj->board);
    owner_update_children(obj->board, obj->list1C);
    obj_tween_step(obj->tween38);
    obj_update_sprite_mode(obj->sprites34, obj->board, obj->scriptA->unk18, obj->scriptB->unk20);
    switch (obj->stage48)
    {
    case 0:
        obj_build_jitter_table(obj->board, gSlideOwnerJitterTableStage0, 0, 1);
        obj->board->unkE8 |= 0x800;
        obj->stage48 = 1;
        break;
    case 1:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (owner_any_child(obj->board))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C694);

            win_draw_text(win, text[gSys.lang8C0], x, y, flag);
        }
        obj->stage48 = 2;
        break;
    case 2:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_slide_setup(obj->window20, 0xF0, 0xA0, 10);
        obj->stage48 = 3;
        break;
    case 3:
        if (!obj_slide_advance(obj->window20))
            break;
        obj_release_and_flush(obj->window20, 0);
        {
            struct HudObj *sprites = obj->sprites34;

            obj_update_sprites((void *)sprites->unk6C);
            obj_update_sprites((void *)sprites->unk70);
        }
        obj->board->unkE8 &= 0xFF7F;
        {
            struct HudObj *a = obj->scriptA;

            a->unk70 = obj->scriptB->unk70 = 0;
            a->unk74 &= 2;
        }
        obj->scriptB->unk74 &= 2;
        obj->scriptA->unk74 |= 1;
        obj->scriptB->unk74 |= 1;
        obj->stage48 = 4;
        break;
    case 4:
        if (obj->scriptA->unk70 <= 9)
            break;
        if (obj->scriptB->unk70 <= 9)
            break;
        obj->board->unkE8 |= 0x80;
        slide_part_b_setup_inline(obj->scriptA);
        slide_part_c_setup_inline(obj->scriptB);
        obj->scriptA->unk74 |= 2;
        obj->scriptB->unk74 |= 2;
        obj->stage48 = 5;
        break;
    case 5:
        if (!obj_is_done(obj->scriptA))
            break;
        if (!obj_is_done(obj->scriptB))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C6A8);

            win_draw_text(win, text[gSys.lang8C0], x, y, flag);
        }
        obj->stage48 = 6;
        break;
    case 6:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C6BC);

            win_draw_text(win, text[gSys.lang8C0], x, y, flag);
        }
        obj->stage48 = 7;
        break;
    case 7:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_slide_setup(obj->window20, 0xF0, 0xA0, 10);
        obj->stage48 = 8;
        break;
    case 8:
        if (!obj_slide_advance(obj->window20))
            break;
        obj_build_jitter_table(obj->board, gSlideOwnerJitterTableStage8, 0, 0);
        obj->board->unkE8 &= 0xFF7F;
        obj->scriptA->unk74 &= 0xFFFE;
        obj->board->unkD8 = 0;
        obj->board->unkE0 = 0;
        obj->board->unkE8 &= 0xFEFF;
        obj->stage48 = 9;
        break;
    case 9:
        if (obj->board->unkE0 == 0)
            break;
        if (owner_any_child(obj->board))
            break;
        obj_set_table_fields(obj->scriptA, gSlidePartBTimerScript);
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C6D0);

            win_draw_text(win, text[gSys.lang8C0], x, y, flag);
        }
        obj->board->unkE8 |= 0x80;
        obj->scriptA->unk74 |= 1;
        obj->stage48 = 10;
        break;
    case 10:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_slide_setup(obj->window20, 0xF0, 0xA0, 10);
        obj->stage48 = 11;
        break;
    case 11:
        if (!obj_slide_advance(obj->window20))
            break;
        obj->board->unkE8 &= 0xFF7F;
        obj->scriptB->unk74 &= 0xFFFE;
        obj->board->unkD8 = 0;
        obj->board->unkE0 = 0;
        obj->board->unkE8 &= 0xFEFF;
        obj->stage48 = 12;
        break;
    case 12:
        if (obj->board->unkE0 == 0)
            break;
        if (owner_any_child(obj->board))
            break;
        obj->board->unkE8 |= 0x80;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C6E4);

            win_draw_text(win, text[gSys.lang8C0], x, y, flag);
        }
        obj->scriptA->unk74 |= 3;
        obj->scriptB->unk74 |= 3;
        obj->board->unkD8 = 0;
        obj->board->unkE0 = 0;
        obj->board->unkE8 &= 0xFEFF;
        obj->stage48 = 13;
        break;
    case 13:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_release_and_flush(obj->window20, 0);
        obj->board->unkE8 |= 0x80;
        obj->board->unkE8 &= 0xF7FF;
        obj->scriptA->unk74 &= 0xFFFC;
        obj->scriptB->unk74 &= 0xFFFC;
        obj->flags50 |= 4;
        obj->state = 4;
        obj->stage48 = 0;
        break;
    }
    obj_list_update_pos(obj->list1C, 0, 0);
    update_obj_list();
}

void window_layout_plain(void *win, u32 text, s32 x, s32 y);
u8 obj_script_step(void *obj);
void obj_setup_slots_6x3(struct OwnerSlots *obj);
void timer_set(void *timer, u32 frames);
void *heap_alloc2(u32 size, u32 pool, const void *tag, u32 clear);
void anim_task_start(void *task, u32 a, const void *anim, u32 b, u32 c);
void tween_groups_set_flag_bit(u16 index, u8 value);
extern const u8 gCountOwnerJitterTable[];
extern const u8 gOwnerInnerScript[];
extern const u8 gPartBScriptAfterARelease[];
extern const u8 gPartCScriptAfterARelease[];
extern const u8 gPartBScriptWindowLayout[];
extern const u8 gPartCScriptWindowLayout[];
extern const u8 gAnim9fc0[];
/* Counting phase of the bonus screen, one step per frame (stage48 holds the step). The bonus counter
 * (counter3C) ticks down one per 60 frames and its digits are redrawn while it runs. When it reaches
 * zero the sprites are released and the stage moves on. Stages 3-8 and 10-13 print the result
 * messages above the board; at the end the best score (best4C, saved to variable 0x1CDC) is updated
 * and the owner returns to state 2. */
void obj_phase_count_b(struct SlideHud *obj)
{
    s16 *spot_pos;
    s32 text_x;
    s32 text_y;
    u32 text_flags;

    spot_pos = obj->board->child0->spot;
    text_x = spot_pos[0];
    text_y = spot_pos[1] - 0x18;
    text_flags = 0;
    obj_update_slot(obj->scriptA, obj->board);
    obj_update_slot_2(obj->scriptB, obj->board);
    owner_update_children(obj->board, obj->list1C);
    obj_tween_step(obj->tween38);
    obj_update_sprite_mode(obj->sprites34, obj->board, obj->scriptA->unk18, obj->scriptB->unk20);
    switch (obj->stage48)
    {
    case 0:
        if (obj->flags50 & 4)
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C608);

            window_layout_plain(win, text[gSys.lang8C0], 0x40, 0x88);
        }
        if (obj->flags50 & 2)
            obj->flags50 &= 0xFFFD;
        else
            obj_build_jitter_table(obj->board, gCountOwnerJitterTable, 1, 1);
        obj->stage48 = 1;
        break;
    case 1:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (owner_any_child(obj->board))
            break;
        {
            struct HudObj *sprites = obj->sprites34;

            obj_update_sprites((void *)sprites->unk6C);
            obj_update_sprites((void *)sprites->unk70);
        }
        obj->board->unkE8 &= 0xFF7F;
        obj->stage48 = 2;
        break;
    case 2:
    {
        u16 shown = obj->flags50 & 4;

        if (shown)
        {
            struct OwnerSlots *board = obj->board;

            if ((s32)board->unkE0 > 0x1F)
            {
                struct HudObj *sprites;

                board->unkE8 |= 0x80;
                sprites = obj->sprites34;
                obj_release_sprites((void *)sprites->unk6C);
                obj_release_sprites((void *)sprites->unk70);
                obj->stage48 = 3;
                break;
            }
            if (gSys.held & 8)
            {
                struct HudObj *sprites;

                board->unkE8 |= 0x80;
                sprites = obj->sprites34;
                obj_release_sprites((void *)sprites->unk6C);
                obj_release_sprites((void *)sprites->unk70);
                obj->stage48 = 6;
            }
            break;
        }
        {
            struct HudObj *counter = obj->counter3C;

            counter->unk70++;
            if (counter->unk70 > 0x3B)
            {
                counter->unk70 = 0;
                counter->unk6C--;
                if (counter->unk6C < 0)
                    counter->unk6C = 0;
            }
            if ((u8)counter->unk74 != 0)
                obj_draw_counter(counter);
        }
        if (obj->counter3C->unk6C != 0)
            break;
        {
            struct HudObj *sprites = obj->sprites34;

            obj_release_sprites((void *)sprites->unk6C);
            obj_release_sprites((void *)sprites->unk70);
        }
        obj->board->unkE8 |= 0x80;
        obj->stage48 = 10;
        break;
    }
    case 3:
        if (!obj_is_done(obj->scriptA))
            break;
        if (!obj_is_done(obj->scriptB))
            break;
        if (owner_any_child(obj->board))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C61C);

            win_draw_text(win, text[gSys.lang8C0], text_x, text_y, text_flags);
        }
        obj->stage48 = 4;
        break;
    case 4:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_release_and_flush(obj->window20, 0);
        obj_set_table_fields(obj->board->child0, gOwnerInnerScript);
        obj->stage48 = 5;
        break;
    case 5:
        if (!obj_script_step(obj->board->child0))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C608);

            window_layout_plain(win, text[gSys.lang8C0], 0x40, 0x88);
        }
        obj->board->unkD8 = 0;
        obj->board->unkE0 = 0;
        obj->board->unkE8 &= 0xFEFF;
        obj->stage48 = 8;
        break;
    case 6:
        if (!obj_is_done(obj->scriptA))
            break;
        if (!obj_is_done(obj->scriptB))
            break;
        if (owner_any_child(obj->board))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C950);

            win_draw_text(win, text[gSys.lang8C0], text_x, text_y, text_flags);
        }
        obj->stage48 = 7;
        break;
    case 7:
        switch (obj_flush_anim(obj->window20))
        {
        case 1:
            obj_release_and_flush(obj->window20, 0);
            obj_set_table_fields(obj->scriptA, gPartBScriptAfterARelease);
            obj_set_table_fields(obj->scriptB, gPartCScriptAfterARelease);
            obj_setup_slots_6x3(obj->board);
            obj->stage48 = 9;
            break;
        case 2:
        case 999:
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C608);

            window_layout_plain(win, text[gSys.lang8C0], 0x40, 0x88);
        }
            obj_set_table_fields(obj->scriptA, gPartBScriptWindowLayout);
            obj_set_table_fields(obj->scriptB, gPartCScriptWindowLayout);
            obj->stage48 = 8;
            break;
        }
        break;
    case 8:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (!obj_is_done(obj->scriptA))
            break;
        obj->board->unkE8 &= 0xFF7F;
        {
            struct HudObj *sprites = obj->sprites34;

            obj_update_sprites((void *)sprites->unk6C);
            obj_update_sprites((void *)sprites->unk70);
        }
        obj->stage48 = 2;
        break;
    case 9:
        if (owner_any_child(obj->board))
            break;
        obj->stage48 = 0;
        obj->state = 2;
        break;
    case 10:
        if (owner_any_child(obj->board))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C644);

            win_draw_text(win, text[gSys.lang8C0], text_x, text_y, text_flags);
        }
        obj->stage48 = 11;
        break;
    case 11:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (owner_any_child(obj->board))
            break;
        if (obj->best4C < (s32)obj->board->unkD8)
        {
            obj->best4C = obj->board->unkD8;
            write_var(0x1CDC, obj->best4C);
            tween_groups_set_flag_bit(0x1EC, 1);
        }
        if (obj->flags50 & 8)
        {
            obj_restore_counter_tiles(obj->counter3C);
            obj_release_and_flush(obj->window20, 0);
            obj_setup_slots_6x3(obj->board);
            obj->stage48 = 9;
            break;
        }
        if ((s32)obj->board->unkD8 > 9)
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C658);

            win_draw_text(win, text[gSys.lang8C0], text_x, text_y, text_flags);
            tween_groups_set_flag_bit(0x1F3, 1);
            obj->flags50 |= 8;
            obj->stage48 = 13;
        }
        else
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C66C);

            win_draw_text(win, text[gSys.lang8C0], text_x, text_y, text_flags);
            obj->stage48 = 12;
        }
        break;
    case 12:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_restore_counter_tiles(obj->counter3C);
        obj_setup_slots_6x3(obj->board);
        obj->stage48 = 9;
        break;
    case 13:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_release_and_flush(obj->window20, 0);
        timer_set(obj->timer40, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnim9fc0, 0), 8, gAnim9fc0, 1, 0x20);
        obj->state = 6;
        break;
    }
    obj_list_update_pos(obj->list1C, 0, 0);
    update_obj_list();
}

struct ListHead3C
{
    u8 filler0[0x3C];
    u32 head3C;
};

/* Draws the object list into OAM: sorts it (obj_list_pass_0a8c, then the copied sprite pass
 * hook gUnk_03000D48), writes its entries through the copied emit hook gUnk_03000D4C, and keeps
 * the OAM write cursor in gSys + 0x880 for the next vblank DMA. */
void slot_hud_obj_list_pass_store(void)
{
    struct ListHead3C *list;
    void **emitHook;
    u8 *sys;
    u32 listBuf;

    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHead3C *)gUnk_0203FFB8)->head3C,
        ((struct ListHead3C *)gUnk_0203FFB8)->head3C + 0xA14);
    list = (struct ListHead3C *)gUnk_0203FFB8;
    emitHook = &gUnk_03000D4C;
    listBuf = list->head3C;
    sys = (u8 *)&gSys;
    *(u32 *)(sys + 0x880) = ((u32 (*)(u32, u32))*emitHook)(listBuf, *(u32 *)(sys + 0x880));
}

/* While Start is held, puts the HUD object into state 4. */
void slot_hud_obj_state4_if_flag8(struct HudObj *obj)
{
    if (gSys.held & START_BUTTON)
    {
        obj->state44 = 4;
    }
}

/* Task destructor for a HUD object: releases its sub-objects, windows and buffers, runs the
 * registered callbacks, then removes the task from the task list. */
void obj_destroy_task(struct HudObj *obj, u32 flag)
{
    obj->unk18 = (u32)gClassScene;
    write_var(0x1CE2, ((struct LinkDC *)obj->unk30)->unkDC);
    if (obj->unk30 != 0)
    {
        heap_free_b((void *)obj->unk30);
    }
    if (obj->unk38 != 0)
    {
        free_if_bit0((void *)obj->unk38, 3);
    }
    if (obj->unk24 != 0)
    {
        struct FnSlotA *tbl = ((struct ChildA *)obj->unk24)->tbl18;

        tbl->fn14((u8 *)obj->unk24 + tbl->off10, 3);
    }
    if (obj->unk20 != 0)
    {
        window_destroy((void *)obj->unk20, 3);
    }
    if (obj->unk1C != 0)
    {
        struct FnSlotB *tbl = ((struct ChildB *)obj->unk1C)->tbl;

        tbl->fn((u8 *)obj->unk1C + tbl->off8, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(obj->unk14);
    free_if_bit0_b((u8 *)obj + 0x40, 2);
    task_remove(obj, flag);
}

/* Releases the sprites of the two child objects this HUD object points to (unk6C and unk70). */
void obj_release_child_sprites(struct HudObj *obj)
{
    obj_release_sprites((void *)obj->unk6C);
    obj_release_sprites((void *)obj->unk70);
}

/* Updates the sprites of both sub-objects held in the HUD object (fields unk6C and unk70). */
void obj_update_sprites_6c_70(struct HudObj *obj)
{
    obj_update_sprites((void *)obj->unk6C);
    obj_update_sprites((void *)obj->unk70);
}

/* Destroy handler for the HUD sprite pair (class gClassEc78): sets the object's class to the pair's class, then frees its sprites. */
void obj_destroy_ec78(struct HudObj *obj, u32 flags)
{
    obj->classPtr = gClassEc78;
    obj_destroy_sprites(obj, flags);
}

/* Sets a HUD object up as slide part C: its slot, row 0, frame flags and the part C timer script.
   Its unk6C offset is cleared at the end. */
void slide_part_c_setup(struct HudObj *obj)
{
    obj_copy_mode_fields(obj);
    obj_setup_slot(obj, 0x3000, 0, 0x3C00, (obj->unk6C + 1) << 3, (u8)0);
    obj->unk52 = 0;
    obj->unk56 = 1;
    obj_update_frame_flags(obj);
    obj_set_table_44(obj, gSlidePartCTimerScript);
    obj->unk6C = 0;
}

/* Sets the HUD object's class to gClassSpriteB, then releases its sprites (flags as for obj_destroy_sprites). */
void obj_destroy_ec88(struct HudObj *obj, u32 flags)
{
    obj->classPtr = gClassSpriteB;
    obj_destroy_sprites(obj, flags);
}

/* Initialises the HUD object of the second kind (big init 1, sprite 0x1002 with class gClassSpriteB and the mode
   frame table): sets its unk52 to 2, its starting values in unk18 and unk20, and clears unk6C, unk70 and unk74.
   Returns obj. */
struct HudObj *init_vt_08cdec88(struct HudObj *obj)
{
    obj_init_big(obj, 1);
    obj->classPtr = gClassSpriteB;
    obj_create_sprite_10(obj, 0, 0x1002, 1, 0, 3);
    obj_set_frame_table(obj, gSpriteFrameBaseByMode);
    obj->unk52 = 2;
    obj_update_frame_flags(obj);
    obj->unk18 = 0x3000;
    obj->unk20 = 0x3C00;
    obj->unk6C = 0;
    obj->unk70 = 0;
    *(u16 *)&obj->unk74 = 0;
    return obj;
}

/* Sets up slide part B: places the object with an offset taken from unk6C, sets its frame
 * flags, runs gSlidePartBTimerScript, and then resets unk6C to 0. */
void slide_part_b_setup(struct HudObj *obj)
{
    obj_copy_mode_fields(obj);
    obj_setup_slot(obj, 0x4800, 0, 0x2400, (obj->unk6C + 1) << 3, (u8)0);
    obj->unk52 = 6;
    obj->unk56 = 1;
    obj_update_frame_flags(obj);
    obj_set_table_44(obj, gSlidePartBTimerScript);
    obj->unk6C = 0;
}

/* Sets the object's class to gClassSpriteA, then destroys its sprites. */
void obj_destroy_ec98(struct HudObj *obj, u32 flags)
{
    obj->classPtr = gClassSpriteA;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a HUD object as a class A sprite: its sprite 0x1001 with the mode frame table, the
 * unk52 mode 2 and the two fixed values at unk18 and unk20 (the same setup as
 * init_vt_08cdec88 for class B), and clears its state fields. Returns obj. */
struct HudObj *init_vt_08cdec98(struct HudObj *obj)
{
    obj_init_big(obj, 0);
    obj->classPtr = gClassSpriteA;
    obj_create_sprite_10(obj, 0, 0x1001, 1, 0, 3);
    obj_set_frame_table(obj, gSpriteFrameBaseByMode);
    obj->unk52 = 2;
    obj_update_frame_flags(obj);
    obj->unk18 = 0x4800;
    obj->unk20 = 0x2400;
    obj->unk6C = 0;
    obj->unk70 = 0;
    *(u16 *)&obj->unk74 = 0;
    return obj;
}

/* Releases the claim on sound slot 0x97 (see obj_claim_slot_97): if the HUD object holds it, clears
 * the hold flag and stops the song. */
void obj_release_slot_97(struct HudObj *obj)
{
    if (obj->unkEA != 0)
    {
        obj->unkEA = 0;
        sound_stop_song(0x97);
    }
}

/* Claims sound slot 0x97 for the HUD object: starts it unless unkEA already marks it held. obj_release_slot_97
 * stops it again. */
void obj_claim_slot_97(struct HudObj *obj)
{
    if (obj->unkEA == 0)
    {
        obj->unkEA++;
        set_slot_value(0x97, -1);
    }
}

/* Clears the two words at unkD8 and unkE0 and the 0x100 flag in unkE8 of a HUD object. */
void obj_clear_bit8_e8(struct HudObj *obj)
{
    obj->unkD8 = 0;
    obj->unkE0 = 0;
    obj->unkE8 &= 0xFEFF;
}

/* Returns 1 if any of the owner's child slots (unkA8..unkD4) is set, 0 if they are all empty. */
s32 owner_has_children(struct OwnerSlots *owner)
{
    if (owner->unkA8 != 0)
    {
        return 1;
    }
    if (owner->unkAC != 0)
    {
        return 1;
    }
    if (owner->unkB0 != 0)
    {
        return 1;
    }
    if (owner->unkB4 != 0)
    {
        return 1;
    }
    if (owner->unkB8 != 0)
    {
        return 1;
    }
    if (owner->unkBC != 0)
    {
        return 1;
    }
    if (owner->unkC0 != 0)
    {
        return 1;
    }
    if (owner->unkC4 != 0)
    {
        return 1;
    }
    if (owner->unkC8 != 0)
    {
        return 1;
    }
    if (owner->unkCC != 0)
    {
        return 1;
    }
    if (owner->unkD0 != 0)
    {
        return 1;
    }
    if (owner->unkD4 == 0)
    {
        return 0;
    }
    return 1;
}

/* Buckets the HUD object's unkE0 value: 0 for 0..7, 1 for 8..15, 2 for anything larger. */
s32 stage_class_e0(struct HudObj *obj)
{
    s32 value = obj->unkE0;

    if (value <= 7)
    {
        return 0;
    }
    if (value <= 0xF)
    {
        return 1;
    }
    return 2;
}

/* Mode 0 does nothing. Otherwise modes 1 to 5 set the switch's state to 4 to 8 (other modes keep the
 * state), and every nonzero mode loads record (mode - 1) from sw->unk10. */
void stage_switch_2fa0(u32 unused, struct StageSwitch *sw, u32 mode)
{
    u32 state;

    if (mode != 0)
    {
        mode--;
        switch (mode)
        {
        case 0:
            state = 4;
            break;
        case 1:
            state = 5;
            break;
        case 2:
            state = 6;
            break;
        case 3:
            state = 7;
            break;
        case 4:
            state = 8;
            break;
        default:
            goto load;
        }
        sw->state = state;
    load:
        obj_load_record(sw->unk10, mode, 0, 0, 0);
    }
}

/* Frees ptr when bit 0 of flags is set. */
void free_if_bit0_c(void *ptr, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(ptr);
    }
}

/* Starts the HUD countdown: 180 seconds left (unk6C), with no frames into the current second (unk70). */
void obj_init_counters(struct HudObj *obj)
{
    obj->unk6C = 0xB4;
    obj->unk70 = 0;
}

/* Advances the countdown counter by one frame. Every 60 frames it loses a second (not below 0),
 * and it is redrawn while its draw flag is set. */
void obj_frame_timer_step(struct HudObj *counter)
{
    counter->unk70++;
    if (counter->unk70 > 0x3B)
    {
        counter->unk70 = 0;
        counter->unk6C--;
        if (counter->unk6C < 0)
        {
            counter->unk6C = 0;
        }
    }
    if ((u8)counter->unk74 != 0)
    {
        obj_draw_counter(counter);
    }
}

/* Destroys a HUD object: sets its class to gClassCounter, then obj_destroy_sprites (which frees it when flags bit 0 is set). */
void obj_destroy_eca8(struct HudObj *obj, u32 flags)
{
    obj->classPtr = gClassCounter;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a HUD object as the countdown counter: big init with kind 0xD, class gClassCounter, the
 * 180-second start time (obj_init_counters), and the counter tiles copied to VRAM. Returns obj. */
struct HudObj *init_vt_08cdeca8(struct HudObj *obj)
{
    obj_init_big(obj, 0xD);
    obj->classPtr = gClassCounter;
    obj_init_counters(obj);
    obj_restore_counter_tiles(obj);
    return obj;
}

/* Sets the object's class to gClassTask (unk18), then removes it from the task list at priority kind. */
void obj_set_ec60_remove(struct HudObj *obj, u32 kind)
{
    obj->unk18 = (u32)gClassTask;
    task_remove(obj, kind);
}

/* Adds obj to the task list at priority kind, sets its class to gClassTask (unk18), and clears its words at
   +0x1C and +0x20. Returns obj. */
struct HudObj *init_vt_08cdec60(struct HudObj *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->unk18 = (u32)gClassTask;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}

/* Draws a two-point sprite object. data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void sprite_list_draw(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    u32 *oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.model;
    for (i = 0; i < 2; i++) {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        } else {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* The copy of sprite_list_draw, spawned by spawn_sprite_list_draw_copy: draws a two-point sprite
 * object. data[0] is its scale (8.8 fixed point) and data[1] the scale's velocity. Each point is
 * scaled, rotated with the table entries at index 0, offset by the object's position and placed
 * through the camera. Then the scale grows by its velocity and the velocity decays by a quarter. */
void sprite_list_draw_copy(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    u32 *oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.model;
    for (i = 0; i < 2; i++) {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        } else {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* Draws a two-point sprite object, the same as sprite_list_draw (this copy is spawned by
 * spawn_sprite_list_draw_copy). data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void obj_zoom_grow2_3494(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    u32 *oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.model;
    for (i = 0; i < 2; i++) {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        } else {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}
