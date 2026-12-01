#include "global.h"
#include "ram_routines.h"
#include "rope_jump.h"

extern const u8 gClassEb10[];
extern const u8 gClassEb28[];
extern const u8 gClassEb38[];
extern const u8 gClassEb48[];
extern const u8 gClassEb58[];
extern const s8 gDirTab[];
extern const u8 gLoadRecordIds[];
extern const u8 gFrameRecordOffsets[];
extern const u8 gObjScript08216806[];
extern const u32 gPhase4ChildETable[];
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();
extern void path_step_main(void);
extern void path_step_main_routine(void);
extern void path_step_loop(void);

void obj_destroy_sprites(void *obj, u32 flags);
void task_remove(void *node, u32 kind);
void task_insert(void *node, u8 kind);
void heap_free(void *ptr);
void heap_free_b(void *ptr);
u32 arc_tan2(s32 x, s32 y);
void obj_set_table_fields(void *obj, u32 table);
void obj_list_pass_0a8c(void);
void obj_load_record(void *obj, u32 record, s32 flags, u32 arg3, u32 arg4);
void obj_update_sprites(void *obj);
void obj_init_big(void *obj, u32 a, u32 b, u32 c);
void obj_create_sprite_10(void *obj, u32 a, u32 kind, u32 b, u32 c, u32 d);
void obj_create_sprite_14(void *obj, u32 a, u32 kind, u32 b, u32 c, u32 d);
void obj_set_table_and_init(void *obj, u32 table);
void obj_update_anim_state(void *obj);
void grid_lines_obj_draw_grid(void *obj);
void obj_set_fields_18(void *obj, u32 a, u32 b, u32 c);
void obj_init_class_38fa(void *obj, u32 value);
void obj_set_frame_table(void *obj, const void *table);
void obj_refresh_flags(void *obj, u32 value);
void obj_release_sprites(void *obj);
void triple_copy(void *dst, const void *src);
void obj_clear_buffer(void *grid);
void obj_set_offset(void *grid, s32 x, s32 y);
void obj_child_ram_call(void *grid, s32 *args, u32 kind);
void obj_upload_tiles(void *grid);

// The rope's 15 points (24.8), from turner A's hand (pts[0]) to turner B's (pts[14]).
struct RopePoint
{
    s32 x;
    s32 y;
    s32 z;
};

struct RopePath
{
    struct RopePoint pts[15];
};

struct AvgSample { s32 v; s32 pad[2]; };
struct SysState
{
    u8 filler0[0x2A];
    u16 rawKeysPressed;
    u8 filler2C[0x880 - 0x2C];
    u32 oamCurrent;
    u8 filler884[0x8C0 - 0x884];
    u8 lang;
};

extern struct SysState gSys;

struct ObjLists
{
    u8 filler0[0x3C];
    u32 root;
};

extern struct ObjLists gUnk_0203FFB8;

struct SpriteAttrBits
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct SpriteModeBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

// A group of five objects: two ends (objA, objB) on either side of a middle one (objC),
// and two followers (objD, objE) that copy the ends' positions.
struct GridGroup
{
    struct GridObj *objA;
    struct GridObj *objB;
    struct GridObj *objC;
    struct GridObj *objD;
    struct GridObj *objE;
    s32 centerX;
    s32 centerY;
    s32 centerZ;
    s32 unk20[3];
    s32 angle;
    s32 dirZ; // the ends lie at center -/+ 18 * (dirX, -dirZ)
    s32 dirX;
    s32 endAX;
    u8 filler3C[0x40 - 0x3C];
    s32 endAZ;
    s32 endBX;
    u8 filler48[0x4C - 0x48];
    s32 endBZ;
    s32 unk50;
    s32 unk54;
    s32 unk58;
    s32 unk5C;
};

// What obj_flush_anim returns once the player has answered the yes/no question.
#define ANSWER_YES      1
#define ANSWER_NO       2
#define ANSWER_CANCEL   999

struct TextPos
{
    s32 x;
    s32 y;
};

extern const u8 gText[];
extern const u32 gPhase4ChildCTable[];
extern const u32 gPhase4ChildDTable[];

#define PHASE4_TABLE(off) ((const u32 *)(gText + (off)))

// One text in each of the five languages.
struct LangText
{
    u32 text[5];
};

// The current language's text of the LangText at gText + off. As a struct member the array
// is indexed with an ARRAY_REF, which loads the table's address before the language.
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys.lang])

void win_draw_text(void *win, u32 text, s32 x, s32 y, u32 flag);

// Draws the current language's entry of a text table at pos.
static inline void win_draw_lang_text_pos(void *win, const u32 *table, struct TextPos pos)
{ win_draw_text(win, table[gSys.lang], pos.x, pos.y, 0); }

static inline void child_reset_flags(struct GridObj *obj)
{
    obj->flags = 0;
    obj->counter = 0;
}

static inline void phase4_set_tables_20_24(struct Phase4Obj *obj, u32 table_a, u32 table_b)
{
    obj_set_table_fields(obj->unk20, table_a);
    obj_set_table_fields(obj->unk24, table_b);
}

static inline void phase4_set_tables_28_2c(struct Phase4Obj *obj, u32 table_a, u32 table_b)
{
    obj_set_table_fields(obj->unk28, table_a);
    obj_set_table_fields(obj->unk2C, table_b);
}

static inline void phase4_child_setup(struct Phase4Sub *sub, u32 arg)
{
    u32 idx = arg;

    obj_set_table_fields(sub->unk8, gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->unkC->unk10, gLoadRecordIds[idx], -1, 0, 0);
    obj_update_sprites(sub->unkC);
    obj_set_table_fields(sub->unkC, (u32)gObjScript08216806);
}

void obj_script_step(struct GridObj *obj, u32 arg);
u8 obj_is_done(struct GridObj *obj);
void obj_list_remove_call(u32 arg, struct GridObj *obj);
void obj_place_child(struct GridObj *obj, u32 mode, u32 attr, s32 *base, u32 record);

extern const u8 gObjScript082157b6[];
extern const u8 gObjScript082157c6[];
extern const u8 gObjScript082165c0[];
extern const u8 gObjScript08215896[];
extern const u8 gObjScript08215a94[];
extern const u8 gObjScript082165b4[];
extern const u8 gObjScript082165a8[];
extern const u8 gObjScript0821567c[];
extern const u8 gObjScript08215562[];
extern const u8 gObjScript08215588[];
extern const u8 gObjScript082155ae[];
extern const u8 gObjScript082155d0[];
extern const u8 gObjScript0821549c[];
extern const u8 gObjScript082154cc[];
extern const u8 gObjScript08215742[];
extern const u8 gObjScript08215782[];
extern const u8 gObjScript08215422[];
extern const u8 gObjScript0821546c[];
extern const u8 gObjScript082156ce[];
extern const u8 gObjScript0821570e[];
extern const u8 gObjScript0821563e[];
void obj_update_grid_children(struct Phase4Obj *obj);
void set_slot_value(u32 id, s32 value);
void obj_init_pair(void *obj, s32 kind);
void init_obj_table_classes(void *obj);
u8 obj_triples_done(void *obj);
s32 obj_flush_anim(void *win);
void obj_release_and_flush(void *win, u32 mode);
void obj_init_triples_class(void *obj);
void obj_start_tween_len(void *obj, u32 a, u32 b);
void obj_init_single(void *obj);
u8 obj_slot0_is_empty(void *obj);
void write_var(u16 id, u16 value);
void game_var_write(s32 index, u8 value);
void update_obj_list(void);
extern u16 gUnk_03000374[];
extern const u8 gObjScript08215556[];
extern const u8 gObjScript082157d6[];
extern const u8 gObjScript08215814[];
extern const u8 gObjScript08215852[];
void obj_slide_setup(void *win, s32 x, s32 y, s32 steps);
u8 obj_slide_advance(void *win);
/* Jump-rope tutorial (ROPE_JUMP_PHASE_TUTORIAL), one step per frame. Two text bubbles above the turners
 * explain the controls: press A and Mario (unk20) jumps, press B and Luigi (unk24) jumps. The steps
 * show the bubble, slide the text window in and out, wait for the key, and show the misses (the
 * counter of the brother who jumped) before the tutorial ends with obj->unk54 = 2 (ROPE_JUMP_PHASE_MENU).
 * Each text is drawn at the turner it belongs to. */
void obj_key_state_update(struct Phase4Obj *obj)
{
    u16 *keys = gUnk_03000374;
    s32 turner_a_pos[2];
    s32 turner_b_pos[2];

    obj_update_grid_children(obj);
    turner_a_pos[0] = ((s16 *)obj->unk28->unk10)[0];
    turner_a_pos[1] = ((s16 *)obj->unk28->unk10)[1] - 0x20;
    turner_b_pos[0] = ((s16 *)obj->unk2C->unk10)[0];
    turner_b_pos[1] = ((s16 *)obj->unk2C->unk10)[1] - 0x10;
    switch (obj->state)
    {
    case 0:
        if (!obj_is_done(obj->unk28))
            break;
        obj->state = 1;
        obj->flags &= ~0x12;
        break;
    case 1:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0E0), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->flags &= ~1;
        obj->state = 2;
        break;
    case 2:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_slide_setup(obj->win48, 0, 0, 10);
        obj->state = 3;
        break;
    case 3:
        if (!obj_slide_advance(obj->win48))
            break;
        if (keys[1] & 1)
        {
            obj_set_table_fields(obj->unk20, (u32)gObjScript08215556);
            obj->state = 4;
        }
        else if (keys[1] & 2)
        {
            obj_set_table_fields(obj->unk24, (u32)gObjScript08215556);
            obj->state = 5;
        }
        break;
    case 4:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        obj->state = 6;
        break;
    case 5:
        if (!obj_is_done(obj->unk24))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C108), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        obj->state = 1;
        break;
    case 6:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C11C), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 7;
        break;
    case 7:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_slide_setup(obj->win48, 0xF0, 0, 10);
        obj->state = 8;
        break;
    case 8:
        if (!obj_slide_advance(obj->win48))
            break;
        if (keys[1] & 2)
        {
            obj_set_table_fields(obj->unk24, (u32)gObjScript08215556);
            obj->state = 9;
        }
        else if (keys[1] & 1)
        {
            obj_set_table_fields(obj->unk20, (u32)gObjScript08215556);
            obj->state = 10;
        }
        break;
    case 9:
        if (!obj_is_done(obj->unk24))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0F4), turner_b_pos[0], turner_b_pos[1], 2);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        obj->state = 11;
        break;
    case 10:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C130), turner_b_pos[0], turner_b_pos[1], 1);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        obj->state = 6;
        break;
    case 11:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C144), turner_a_pos[0], turner_a_pos[1], 1);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 12;
        break;
    case 12:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, (u32)gObjScript082157d6, (u32)gObjScript082157d6);
        obj->flags |= 0xD;
        obj->state = 13;
        break;
    case 13:
        if (!obj_is_done(obj->unk28))
            break;
        obj->flags &= ~5;
        if (obj->unk20->counter != 0)
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 12;
        }
        else
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 1);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 14;
        }
        child_reset_flags(obj->unk20);
        break;
    case 14:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C158), turner_a_pos[0], turner_a_pos[1], 2);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 15;
        break;
    case 15:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, (u32)gObjScript08215814, (u32)gObjScript08215814);
        obj->flags |= 5;
        obj->state = 16;
        break;
    case 16:
        if (!obj_is_done(obj->unk28))
            break;
        obj->flags &= ~5;
        if (obj->unk24->counter != 0)
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 15;
        }
        else
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 2);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 17;
        }
        child_reset_flags(obj->unk24);
        break;
    case 17:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C194), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 18;
        break;
    case 18:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        phase4_set_tables_28_2c(obj, (u32)gObjScript08215852, (u32)gObjScript08215852);
        obj->flags |= 5;
        obj->state = 19;
        break;
    case 19:
        if (!obj_is_done(obj->unk28))
            break;
        obj->flags &= ~0xD;
        if (obj->unk20->counter != 0 || obj->unk24->counter != 0)
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C180), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 18;
        }
        else
        {
            win_draw_text(obj->win48, LANG_TEXT(0x11C16C), turner_b_pos[0], turner_b_pos[1], 0);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 20;
        }
        child_reset_flags(obj->unk20);
        child_reset_flags(obj->unk24);
        break;
    case 20:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C1A8), turner_a_pos[0], turner_a_pos[1], 0);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 21;
        break;
    case 21:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags = (obj->flags | 0x11) & ~2;
        phase4_set_tables_20_24(obj, (u32)gObjScript0821549c, (u32)gObjScript082154cc);
        phase4_set_tables_28_2c(obj, (u32)gObjScript08215742, (u32)gObjScript08215782);
        obj->state = 22;
        break;
    case 22:
        if (!obj_is_done(obj->unk28))
            break;
        obj->unk54 = 2;
        obj->state = 0;
        break;
    }
    update_obj_list();
}

// Phase 4 of the jump-rope minigame, one frame: plays the chosen level (unk60) until the
// brothers clear it or one of them misses three times, then shows the result or asks whether
// to try again, and goes back to the menu (phase 2).
void obj_phase4_step(struct Phase4Obj *obj)
{
    struct TextPos aboveTurnerA;
    struct TextPos aboveTurnerB;

    aboveTurnerA.x = ((s16 *)obj->unk28->unk10)[0];
    aboveTurnerA.y = ((s16 *)obj->unk28->unk10)[1] - 0x18;
    aboveTurnerB.x = ((s16 *)obj->unk2C->unk10)[0];
    aboveTurnerB.y = ((s16 *)obj->unk2C->unk10)[1] - 0x10;
    obj_update_grid_children(obj);

    // A third miss by either brother stops the rope.
    if (!(obj->flags & ROPE_JUMP_NO_HITS)
        && (obj->unk20->counter > ROPE_JUMP_MAX_MISSES || obj->unk24->counter > ROPE_JUMP_MAX_MISSES))
    {
        set_slot_value(0x76, -1);
        phase4_set_tables_28_2c(obj, (u32)gObjScript082157b6, (u32)gObjScript082157c6);
        obj_set_table_fields(obj->sub30->unk4, (u32)gObjScript082165c0);
        obj->flags = (obj->flags & ~ROPE_JUMP_JUMP_INPUT) | ROPE_JUMP_NO_HITS;
        obj->state = 3;
    }

    switch (obj->state)
    {
    case 0: // turners ready: show the level banner and the miss marks
        if (!obj_is_done(obj->unk28))
            break;
        obj->flags &= ~ROPE_JUMP_NO_HITS;
        obj_init_pair(obj->unk38, obj->unk60);
        init_obj_table_classes(obj->unk34);
        obj->state = 1;
        break;
    case 1: // start swinging the level's rope pattern
        if (!obj_triples_done(obj->unk34))
            break;
        if (obj->unk60 == ROPE_JUMP_LEVELS)
        {
            phase4_set_tables_28_2c(obj, (u32)gObjScript08215896, (u32)gObjScript08215a94);
            obj_set_table_fields(obj->sub30->unk4, (u32)gObjScript082165b4);
            obj->unk64 = 0;
        }
        else
        {
            phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->unk60 - 1], gPhase4ChildDTable[obj->unk60 - 1]);
            obj_set_table_fields(obj->sub30->unk4, (u32)gObjScript082165a8);
        }
        obj->flags |= ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE;
        obj->state = 2;
        break;
    case 2: // pattern over: level 5 goes on to its next pattern, otherwise the level is cleared
        if (!obj_is_done(obj->unk28))
            break;
        if (obj->unk60 == ROPE_JUMP_LEVELS)
        {
            if (++obj->unk64 >= ROPE_JUMP_FINAL_PATTERNS)
            {
                win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
                obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
                obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
                obj->state = 9;
            }
            else
            {
                phase4_set_tables_28_2c(obj, gPhase4ChildCTable[obj->unk64], gPhase4ChildDTable[obj->unk64]);
                obj->state = 2;
            }
        }
        else
        {
            s32 cleared;

            win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2D4), aboveTurnerA);
            obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
            cleared = obj->unk5C + 1;
            if (cleared > 1)
            {
                if (cleared > ROPE_JUMP_LEVELS)
                    cleared = ROPE_JUMP_LEVELS;
            }
            else
            {
                cleared = 1;
            }
            obj->unk5C = cleared;
            obj->flags &= ~(ROPE_JUMP_JUMP_INPUT | ROPE_JUMP_FACE_ROPE);
            obj->state = 9;
        }
        break;
    case 3: // third miss: turner B comments, then the misses are reset
        if (!obj_is_done(obj->unk28))
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C1BC), aboveTurnerB);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        child_reset_flags(obj->unk20);
        child_reset_flags(obj->unk24);
        obj->state = 4;
        break;
    case 4: // turner A asks whether to try again
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C89C), aboveTurnerA);
        obj_set_table_fields(obj->unk28, (u32)gObjScript0821567c);
        obj->state = 5;
        break;
    case 5: // the answer
        switch (obj_flush_anim(obj->win48))
        {
        case ANSWER_YES:
            obj_release_and_flush(obj->win48, 0);
            obj_init_triples_class(obj->unk34);
            phase4_set_tables_20_24(obj, (u32)gObjScript08215562, (u32)gObjScript08215588);
            obj->state = 6;
            break;
        case ANSWER_NO:
        case ANSWER_CANCEL:
            obj_release_and_flush(obj->win48, 0);
            obj_init_triples_class(obj->unk34);
            phase4_set_tables_20_24(obj, (u32)gObjScript082155ae, (u32)gObjScript082155d0);
            obj->state = 7;
            break;
        }
        break;
    case 6: // once the brothers are in place, the level starts over (unless the phase changed)
        if (!obj_is_done(obj->unk20))
            break;
        obj->state = 0;
        break;
    case 7: // gave up: everyone walks back and the view scrolls
        if (!obj_is_done(obj->unk20))
            break;
        if (obj->flags & ROPE_JUMP_ALT_ENDING)
        {
            phase4_set_tables_20_24(obj, (u32)gObjScript0821549c, (u32)gObjScript082154cc);
            phase4_set_tables_28_2c(obj, (u32)gObjScript08215742, (u32)gObjScript08215782);
        }
        else
        {
            phase4_set_tables_20_24(obj, (u32)gObjScript08215422, (u32)gObjScript0821546c);
            phase4_set_tables_28_2c(obj, (u32)gObjScript082156ce, (u32)gObjScript0821570e);
        }
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags &= ~ROPE_JUMP_FACE_ROPE;
        obj->state = 8;
        break;
    case 8: // turner B's parting words, then back to the menu
        if (!obj_is_done(obj->unk28))
            break;
        win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C1F8), aboveTurnerB);
        obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
        obj->flags &= ~ROPE_JUMP_ROPE_FOLLOWS;
        obj->unk54 = 2;
        obj->state = 6;
        break;
    case 9: // cleared: show the clear banner
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj_init_single(obj->unk38);
        obj_start_tween_len(obj->unk3C, 0x800, 0);
        obj->state = 10;
        break;
    case 10: // score the try, then save the level and the score
    {
        s32 score;

        if (!obj_slot0_is_empty(obj->unk38))
            break;
        phase4_set_tables_20_24(obj, (u32)gObjScript0821563e, (u32)gObjScript0821563e);
        score = 6 - obj->unk24->counter;
        score -= obj->unk20->counter;
        obj->unk68 = score;
        phase4_child_setup(obj->sub30, obj->unk68);
        write_var(0x1CD8, obj->unk60);
        game_var_write(0x11, obj->unk68);
        obj->state = 11;
        break;
    }
    case 11: // everyone walks back while the rope swings on
        if (!obj_is_done(obj->sub30->unk8))
            break;
        obj_start_tween_len(obj->unk3C, 0x800, 0x2000);
        obj->flags |= ROPE_JUMP_ROPE_FOLLOWS | ROPE_JUMP_NO_HITS;
        phase4_set_tables_20_24(obj, (u32)gObjScript08215422, (u32)gObjScript0821546c);
        phase4_set_tables_28_2c(obj, (u32)gObjScript082156ce, (u32)gObjScript0821570e);
        obj->state = 12;
        break;
    case 12: // back to the menu, after one more text from turner B if flagged
        if (!obj_is_done(obj->unk28))
            break;
        if (obj->flags & ROPE_JUMP_ALT_ENDING)
        {
            win_draw_lang_text_pos(obj->win48, PHASE4_TABLE(0x11C2FC), aboveTurnerB);
            obj_set_table_fields(obj->unk2C, (u32)gObjScript0821567c);
            obj->state = 13;
        }
        else
        {
            obj->unk54 = 2;
            obj->state = 6;
        }
        obj->flags &= ~ROPE_JUMP_ALT_ENDING;
        break;
    case 13:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        obj->unk54 = 2;
        obj->state = 6;
        break;
    }
    update_obj_list();
}

/* Redraws the rope's grid lines when the object's flag bit 0 is set: the rope's 14 segments in the x/z plane,
 * then in the x/(y+z) plane, all centred on the rope's average point. The grid child draws each line. */
void grid_lines_obj_draw_grid(void *obj)
{
    struct GridObj *self = obj;
    struct RopePath *rope;
    s32 anchorZ;
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 args[4];

    anchorZ = ((s32 *)self->anchor3C)[1];
    if ((*(u32 *)&self->flags & 1) != 0)
    {
        obj_clear_buffer(self->grid44);
        sumY = 0;
        sumX = 0;
        rope = self->points40;
        for (i = 0; i < 15; i++)
        {
            sumX += rope->pts[i].x;
            sumY += rope->pts[i].y + rope->pts[i].z;
        }
        sumX = (-MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumX, 15) >> 8) + 0x40;
        sumY = ((anchorZ - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumY, 15)) >> 8) + 0x40;
        obj_set_offset(self->grid44, sumX, sumY);
        for (i = 0; i < 14;)
        {
            struct RopePath *line = self->points40;
            s32 next;

            args[0] = sumX + (line->pts[i].x >> 8);
            args[1] = ((line->pts[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->pts[next].x >> 8);
            args[3] = ((line->pts[next].z - anchorZ) >> 8) + sumY;
            obj_child_ram_call(self->grid44, args, 1);
            i = next;
        }
        for (i = 0; i < 14;)
        {
            struct RopePath *line = self->points40;
            s32 next;

            args[0] = sumX + (line->pts[i].x >> 8);
            args[1] = ((line->pts[i].y + line->pts[i].z - anchorZ) >> 8) + sumY;
            next = i + 1;
            args[2] = sumX + (line->pts[next].x >> 8);
            args[3] = ((line->pts[next].y + line->pts[next].z - anchorZ) >> 8) + sumY;
            obj_child_ram_call(self->grid44, args, (i & 2) ? 2 : 3);
            i = next;
        }
        obj_upload_tiles(self->grid44);
    }
}

/* Per-frame update of the object lists: runs the list pass, then the update routine on the root list
 * (its second part at +0xA14), builds the OAM entries, and draws the grid lines of obj's child. */
void obj_frame_update(struct GridObj *obj)
{
    struct GridObj *child = obj->unk14;
    u32 root;
    u32 (**listFn)();

    obj_list_pass_0a8c();
    listFn = &gUnk_03000D48;
    root = gUnk_0203FFB8.root;
    (*listFn)((void *)root, (void *)(root + 0xA14));
    gSys.oamCurrent = gUnk_03000D4C((void *)gUnk_0203FFB8.root, gSys.oamCurrent);
    grid_lines_obj_draw_grid(child);
}

/* Turns obj to face the point (x, y): the angle from obj's position to it, cut into eight
 * sectors, gives the direction in dir52 (gDirTab maps the sector to a direction). */
void obj_set_dir_to_point(u32 unused0, struct GridObj *obj, s32 x, s32 y)
{
    s32 dx = (s32)((u32)((s32)obj->unk18 - x) << 8) >> 16;
    s32 dy = (s32)((u32)((s32)obj->unk20 - y) << 8) >> 16;
    u32 angle = (u16)arc_tan2(dx, dy);
    u32 sector = (angle + 0x1000) >> 13;
    obj->dir52 = gDirTab[sector];
}

// Copies the path's two end points into obj->points40: the start at [0..2], the end at [42..44],
// each as x, y (its anchor added, minus 0x800) and z. Then calls the path's step routine on the table.
void obj_copy_end_points(struct GridObj *obj)
{
    struct GridObj *start;
    struct GridObj *end;
    u32 *points;
    u32 startX;
    u32 startY;
    u32 startZ;
    u32 endX;
    u32 endY;
    u32 endZ;
    u32 yBias;

    if ((*(u32 *)&obj->flags & 1) != 0)
    {
        start = obj->unk28;
        startX = (u32)start->unk18;
        startY = (u32)start->unk1C + (u32)start->anchor3C;
        startZ = (u32)start->unk20;
        points = obj->points40;
        yBias = 0xFFFFF800;
        startY = startY + yBias;
        points[0] = startX;
        points[1] = startY;
        points[2] = startZ;
        end = obj->unk2C;
        endX = (u32)end->unk18;
        endY = (u32)end->unk1C + (u32)end->anchor3C;
        endZ = (u32)end->unk20;
        endY = endY + yBias;
        points[42] = endX;
        points[43] = endY;
        points[44] = endZ;
        ((void (*)(void *))(*(u32 *)((u8 *)points + 0x234) + ((u32)path_step_main_routine - (u32)path_step_main)))(points);
    }
}

/* Paused jump-rope game: when START (bit 3 of gSys.rawKeysPressed) is pressed, the phase
 * (unk54) goes back to ROPE_JUMP_PHASE_PLAY. */
void obj_set_mode_if_flag8(struct GridObj *obj)
{
    if (gSys.rawKeysPressed & 8)
    {
        *(u32 *)&obj->unk54 = ROPE_JUMP_PHASE_PLAY;
    }
}

/* Gives the two rope turners (unk28 = turner A, unk2C = turner B) their script tables. */
void obj_set_child_tables_28_2c(struct GridObj *obj, u32 table_a, u32 table_b)
{
    obj_set_table_fields(obj->unk28, table_a);
    obj_set_table_fields(obj->unk2C, table_b);
}

/* Gives the two brothers their script tables: Mario (unk20, jumps with A) and Luigi (unk24, jumps with B). */
void obj_set_child_tables(struct Phase4Obj *obj, u32 mario_table, u32 luigi_table)
{
    obj_set_table_fields(obj->unk20, mario_table);
    obj_set_table_fields(obj->unk24, luigi_table);
}

// Shows a try's score: sub->unk8 gets the score's table (gPhase4ChildETable), sub->unkC the score's sprite record
// (gLoadRecordIds); both are indexed by score - 2. Then sub->unkC gets its script.
void obj_phase4_child_setup(struct Phase4Sub *sub, u32 score)
{
    u32 idx = score;

    obj_set_table_fields(sub->unk8, gPhase4ChildETable[idx - 2]);
    idx -= 2;
    obj_load_record(sub->unkC->unk10, gLoadRecordIds[idx], -1, 0, 0);
    obj_update_sprites(sub->unkC);
    obj_set_table_fields(sub->unkC, (u32)gObjScript08216806);
}

/* Sets the object's class (unk10) to gClassEb28, then frees the object when free_flag bit 0 is set. */
void obj_class_eb28_free(struct GridObj *obj, u32 free_flag)
{
    obj->unk10 = (void *)gClassEb28;
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Destroy handler for the gClassEb38 class (the rope turner): sets the class again, then destroys the
 * object's sprites (flags as in obj_destroy_sprites). */
void obj_class_eb38_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb38;
    obj_destroy_sprites(obj, flags);
}

/* Sets up a rope turner object at (x, y): a one-sprite big object with the gClassEb38 class, a
 * sprite from bank 4 and one from bank 0, its table script, and its first animation state. */
struct GridObj *init_vt_08cdeb38(struct GridObj *obj, u32 table, u32 x, u32 y)
{
    obj_init_big(obj, 1, x, y);
    obj->cls = (void *)gClassEb38;
    obj_create_sprite_10(obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, table);
    obj_update_anim_state(obj);
    return obj;
}

/* Clears the object's flags and its counter, so it starts from an idle state. */
void obj_reset_flags(struct GridObj *obj)
{
    obj->flags = 0;
    obj->counter = 0;
}

/* Switches a grid object to the class-EB48 table, then destroys its sprites (flags as in obj_destroy_sprites). */
void obj_class_eb48_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb48;
    obj_destroy_sprites(obj, flags);
}

/* Initialises a grid object as the one with class gClassEb48: base init, flags reset, two sprite components (the
   second with scale 0x1000), its table set up from a2, the shared frame-offset table attached, and flags refreshed. */
struct GridObj *init_vt_08cdeb48(struct GridObj *obj, u32 a1, u32 a2, u32 a3)
{
    obj_init_big(obj, 0, a2, a3);
    obj->cls = (void *)gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10(obj, 0, a1, 1, 0, 2);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, a2);
    obj_set_frame_table(obj, gFrameRecordOffsets);
    obj_refresh_flags(obj, 0);
    return obj;
}

/* Runs the object's script step. Once its sprite has flag 0x10 set and the object is done, removes it
   from `list`. */
void obj_step_remove_when_done(struct GridObj *obj, u32 list)
{
    obj_script_step(obj, list);
    if (((struct GridSprite *)obj->unk10)->attr12 & 0x10)
    {
        if (obj_is_done(obj))
        {
            obj_list_remove_call(list, obj);
        }
    }
}

/* Gives a grid object the gClassEb58 panel class and destroys its sprites (flags as in obj_destroy_sprites). */
void obj_class_eb58_destroy(struct GridObj *obj, u32 flags)
{
    obj->cls = (void *)gClassEb58;
    obj_destroy_sprites(obj, flags);
}

/* Initialises a grid object as a panel sprite (class gClassEb58): base init, a sprite with animation
   anim in bank 2 that is set to mode 1, its position x, y, z, and the 0x1E class setup. */
struct GridObj *init_vt_08cdeb58(struct GridObj *obj, u32 anim, u32 x, u32 y, u32 z)
{
    obj_init_big(obj, 2, x, y);
    obj->cls = (void *)gClassEb58;
    obj_create_sprite_10(obj, 2, 0x8004, 0, anim, 1);
    ((struct SpriteModeBits *)&((struct GridSprite *)obj->unk10)->attr12)->mode = 1;
    obj_set_fields_18(obj, x, y, z);
    obj_init_class_38fa(obj, 0x1E);
    return obj;
}

/* Mean of the rope's 15 z values. The points are struct RopePoint (x, y, z), so the
 * z at offset 8 of each 12-byte point is read from obj + 8 with a stride of 12. */
s32 avg_fields_sdiv15_a(void *rope)
{
    s32 sum = 0;
    struct AvgSample *samples = (struct AvgSample *)((u8 *)rope + 8);
    s32 i;

    for (i = 0; i < 15; i++)
        sum += samples[i].v;
    return sum / 15;
}

/* Mean x of the rope's 15 points: the x of each point is the first word of its 12-byte entry
 * (the z mean is avg_fields_sdiv15_a, which starts at rope + 8). */
s32 avg_fields_sdiv15_b(void *rope)
{
    s32 sum = 0;
    struct AvgSample *points = (struct AvgSample *)rope;
    s32 i;

    for (i = 0; i < 15; i++)
        sum += points[i].v;
    return sum / 15;
}

/* Runs the path's copy of path_step_loop on the point (x, y, z), with the squared distance dist * dist
 * as its limit. Returns 1 if the loop reports a hit (nonzero), 0 otherwise. */
u32 path_step_loop_call(struct GridObj *obj, u32 x, u32 y, u32 z, u32 dist)
{
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(*(u32 *)((u8 *)obj + 0x234) + ((u32)path_step_loop - (u32)path_step_main)))(obj, args, dist * dist);
    return (-r | r) >> 31;
}

/* Runs the path's step routine: path_step_main_routine, reached through the code copy whose base is stored at
   path234, called with the path object. */
void path_step_main_call(struct GridObj *obj)
{
    ((void (*)(void *))(*(u32 *)((u8 *)obj + 0x234) + ((u32)path_step_main_routine - (u32)path_step_main)))(obj);
}

/* Frees the path's copied path_step_main block (path230); when bit 0 of free_flag is set, also frees the object itself. */
void path_free(struct GridObj *obj, u32 free_flag)
{
    heap_free(obj->path230);
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

extern u8 fill_rect_4bpp_clip[];
extern const u8 gHeapTagRaw[];
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void cpu_set(const void *src, void *dst, u32 ctl);
void triple_set(void *dst, s32 a, s32 b, s32 c);
/* Allocates the path's copy of path_step_main (4-byte aligned) and clears its 15 entries in
 * three tables; a1..a3 are stored at unk21C..unk224. */
struct GridObj *path_init(struct GridObj *obj, u32 a1, u32 a2, u32 a3)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *block;
    u32 code_start;
    s32 i;

    block = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->path230 = block;
    code_start = ((u32)block + 3) & ~3;
    cpu_set(path_step_main, (void *)code_start, ((size / 4) & 0x1FFFFF) | 0x4000000);
    obj->path234 = (void *)code_start;
    for (i = 0; i < 15; i++)
    {
        triple_set((u8 *)obj + i * 12, 0, 0, 0);
        triple_set((u8 *)obj + 0xB4 + i * 12, 0, 0, 0);
        triple_set((u8 *)obj + 0x168 + i * 12, 0, 0, 0);
    }
    obj->unk21C = a1;
    obj->unk220 = a2;
    obj->unk224 = a3;
    return obj;
}

/* Sets the object's class to gClassEb10 and removes it from the task list (flags: the list kind task_remove takes). */
void obj_remove_task_eb10(struct GridObj *obj, u32 flags)
{
    obj->unk18 = (void *)gClassEb10;
    task_remove(obj, flags);
}

/* Inserts obj as a task of the given kind, then sets its class to gClassEb10 and clears unk20 and unk1C. */
struct GridObj *init_vt_08cdeb10(struct GridObj *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->unk18 = (void *)gClassEb10;
    obj->unk20 = 0;
    obj->unk1C = 0;
    return obj;
}

extern const u8 gClassEbc8[];

// The constructor of class Ebc8 (init_vt_08cdebc8), inlined.
static inline struct GridObj *grid_ebc8_init_x(struct GridObj *obj, u32 kind, s32 offX, s32 scale, u32 index)
{
    ((void *(*)(void *, u32))obj_init_big)(obj, kind);
    obj->cls = (void *)gClassEbc8;
    obj->flags = 0;
    obj->counter = 0;
    obj->unk70 = index;
    obj->offY = 0;
    obj->offX = offX;
    obj->scale = scale;
    return obj;
}

static inline struct GridObj *grid_ebc8_init(struct GridObj *obj, u32 kind, s32 scale, u32 index)
{
    ((void *(*)(void *, u32))obj_init_big)(obj, kind);
    obj->cls = (void *)gClassEbc8;
    obj->flags = 0;
    obj->counter = 0;
    obj->unk70 = index;
    obj->offY = 0;
    obj->offX = 0x100;
    obj->scale = scale;
    return obj;
}

/* Places one child of an object group: at the group's center (x, y, z) moved by the child's
   (-offX, +offY) times its scale, with its sprite turned to angle (a byte, stored as angle << 8).
   While the child's counter runs down it plays animation anim + 1 (mode 4) and blinks, hidden
   every other 2 frames, and is shown again once the counter ends. Otherwise, when mode differs
   from mode58, it plays animation anim (in mode 0 with bit 4 of the sprite's attr12 set). */
void obj_place_child(struct GridObj *obj, u32 mode, u32 angle, s32 *center, u32 anim)
{
    s32 scale = obj->scale;
    s32 left;
    u32 angle_byte;

    obj->unk18 = (void *)(center[0] - scale * obj->offX);
    obj->unk20 = (void *)(center[2] + scale * obj->offY);
    angle_byte = angle & 0xFF;
    ((struct GridSprite *)obj->unk10)->word0C = angle_byte << 8;
    if ((s16)obj->counter != 0)
    {
        if (obj->mode56 != 4)
        {
            obj->mode56 = 4;
            obj_load_record(obj->unk10, anim + 1, 0, 0, 0);
        }
        // blink: hidden while bit 1 of the counter is set
        if (((s32)((u32)obj->counter << 16) >> 17) & 1)
        {
            obj_release_sprites(obj);
        }
        else
        {
            obj_update_sprites(obj);
        }
        left = obj->counter - 1;
        obj->counter = left;
        if ((s32)((u32)left << 16) <= 0)
        {
            obj->counter = 0;
            obj_update_sprites(obj);
        }
    }
    else if (mode != obj->mode58)
    {
        obj_load_record(obj->unk10, anim, 0, 0, 0);
        obj->mode56 = mode;
        if (mode == 0)
        {
            u8 attr = ((struct GridSprite *)obj->unk10)->attr12;

            ((struct GridSprite *)obj->unk10)->attr12 = attr | 0x10;
        }
    }
}

extern const u8 gClassEbc8[];
extern const u8 gHeapTagGridObjA[];
extern const u8 gHeapTagGridObjB[];
extern const u8 gHeapTagGridObjC[];
extern const u8 gHeapTagGridObjDe[];
void *heap_alloc2(u32 size, u32 pool, const void *tag, u32 clear);
void list_insert(void *list, void *node);
void obj_place_pair(struct GridGroup *group, u32 mode);
/* Sets up an object group at (x, y, z) facing +X: its ends are zeroed, objA..objC are the three
 * sprites (objA and objB are the ends, objC the middle), and objD and objE are the two followers,
 * each released until obj_place_pair shows it. */
struct GridGroup *create_obj_group_main(struct GridGroup *group, void *objList, s32 x, s32 y, s32 z)
{
    const u8 *followerTag = gHeapTagGridObjDe;

    group->unk50 = 1;
    group->dirZ = 0;
    group->angle = 0;
    group->dirX = 0x100;
    triple_set(&group->centerX, x, y, z);
    triple_set(group->unk20, 0, 0, 0);
    triple_set(&group->endAX, 0, 0, 0);
    triple_set(&group->endBX, 0, 0, 0);
    group->unk54 = 0;
    group->unk58 = 0;
    do
    {
        group->unk5C = 0x10;
        group->objA = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjA, 0), 0, -18, 0);
        list_insert(objList, group->objA);
        group->objB = grid_ebc8_init(heap_alloc2(0x80, 0, gHeapTagGridObjB, 0), 1, 18, 1);
        list_insert(objList, group->objB);
        group->objC = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, gHeapTagGridObjC, 0), 2);
        list_insert(objList, group->objC);
        obj_create_sprite_10(group->objC, 4, 0x5006, 0, 0, 2);
        ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objC->unk10)->attr12))->bit4 = 1;
    }
    while (0);
    obj_create_sprite_10(group->objA, 4, 0x5006, 0, 1, 2);
    ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objA->unk10)->attr12))->bit4 = 1;
    do
    {
        group->objD = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, group->objD);
        obj_create_sprite_10(group->objD, 4, 0x5006, 0, 10, 2);
        obj_release_sprites(group->objD);
        obj_create_sprite_10(group->objB, 4, 0x5006, 0, 3, 2);
        ((struct SpriteAttrBits *)(&((struct GridSprite *)group->objB->unk10)->attr12))->bit4 = 1;
        group->objE = ((void *(*)(void *, u32))obj_init_big)(heap_alloc2(0x6C, 0, followerTag, 0), 7);
        list_insert(objList, group->objE);
        obj_create_sprite_10(group->objE, 4, 0x5006, 0, 10, 2);
        obj_release_sprites(group->objE);
    }
    while (0);
    obj_place_pair(group, 0);
    return group;
}

/* Lays out a five-object group around its center: places the two ends (objA, objB) with
 * obj_place_child, moves each follower (objD, objE) to its end and shows it only while the
 * end's flag bit 0 is set, turns the middle object (objC) to the group's angle, and stores
 * the two end points at center -/+ 18 * (dirX, -dirZ). */
void obj_place_pair(struct GridGroup *group, u32 mode)
{
    u32 visibleBit = 1;
    s32 *center = &group->centerX;
    s32 side;
    s32 follower;
    s32 offX;
    s32 offZ;
    s32 centerX;
    s32 centerZ;

    for (side = 0; side < 2; side++)
    {
        /* computed apart from side so the compiler doesn't derive one address from the other */
        follower = (side & 1) + 3;
        obj_place_child((&group->objA)[side], mode, group->angle + 0x80, &group->centerX, side * 2 + 1);
        triple_copy(&(&group->objA)[follower]->unk18, &(&group->objA)[side]->unk18);
        if (((&group->objA)[side]->flags & visibleBit) != 0)
            obj_update_sprites((&group->objA)[follower]);
        else
            obj_release_sprites((&group->objA)[follower]);
    }
    triple_copy(&group->objC->unk18, center);
    ((struct GridSprite *)group->objC->unk10)->word0C = group->angle << 8;
    offX = group->dirX * 18;
    centerX = group->centerX;
    group->endAX = centerX - offX;
    offZ = group->dirZ * 18;
    centerZ = group->centerZ;
    group->endAZ = centerZ + offZ;
    group->endBX = centerX + offX;
    group->endBZ = centerZ - offZ;
}
