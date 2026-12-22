/* Slot puzzle HUD: the bonus screen counting phase, the HUD sprite objects and slide parts, and
 * the countdown. */

#include "global.h"
#include "struct/lang_text.h"
#include "struct/sys.h"
#include "gfx/sprite_parts.h"
#include "minigame/slot_puzzle.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "scene/sprite_nodes.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "minigame/jump_rope.h"
#include "system/agb_main.h"
#include "stack_arg.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "actor/tween_groups.h"
#include "struct/task.h"
#include "struct/sprite.h"

void obj_setup_slot(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);
extern const u8 gSlidePartCTimerScript[];
extern const u8 gSlidePartBTimerScript[];

/* owner_has_children as a loop */
static inline u8 owner_any_child(struct SlotBoard *board)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if (board->timers[0][i] != 0)
            return 1;
    }
    return 0;
}

/* slide_part_b_setup, inline */
static inline void slide_part_b_setup_inline(struct SlotCursor *cursor)
{
    obj_copy_mode_fields(&cursor->base);
    obj_setup_slot(&cursor->base, 0x4800, 0, 0x2400, (cursor->line + 1) << 3, (u8)0);
    cursor->base.frame = 6;
    cursor->base.anim = 1;
    obj_update_frame_flags(&cursor->base);
    obj_set_table_44(&cursor->base, gSlidePartBTimerScript);
    cursor->line = 0;
}

/* slide_part_c_setup, inline */
static inline void slide_part_c_setup_inline(struct SlotCursor *cursor)
{
    obj_copy_mode_fields(&cursor->base);
    obj_setup_slot(&cursor->base, 0x3000, 0, 0x3C00, (cursor->line + 1) << 3, (u8)0);
    cursor->base.frame = 0;
    cursor->base.anim = 1;
    obj_update_frame_flags(&cursor->base);
    obj_set_table_44(&cursor->base, gSlidePartCTimerScript);
    cursor->line = 0;
}

extern const u8 gSlideOwnerJitterTableStage0[];
extern const u8 gSlideOwnerJitterTableStage8[];

/* The tutorial: walking first, then a row to clear with Mario, then one with Luigi. */
void obj_phase_slide_a(struct SlotGame *game)
{
    struct Sprite *spot;
    register s32 x asm("r4");
    register s32 y asm("r5");
    u32 flag;

    spot = game->board->dealer->sprite;
    x = spot->x;
    {
        register s32 raw asm("r0") = spot->y;

        y = raw - 0x18;
    }
    flag = 0;
    obj_update_slot(game->mario, game->board);
    obj_update_slot_2(game->luigi, game->board);
    owner_update_children(game->board, game->objs);
    obj_tween_step(game->view);
    obj_update_sprite_mode(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case 0:
        obj_build_jitter_table(game->board, gSlideOwnerJitterTableStage0, 0, 1);
        game->board->flags |= SLOT_BOARD_NO_REFILL;
        game->step = 1;
        break;
    case 1:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (owner_any_child(game->board))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C694), x, y, flag);
        game->step = 2;
        break;
    case 2:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_slide_setup(game->window, 0xF0, 0xA0, 10);
        game->step = 3;
        break;
    case 3:
        if (!obj_slide_advance(game->window))
            break;
        obj_release_and_flush(game->window, 0);
        {
            struct SlotMarks *marks = game->marks;

            obj_update_sprites(marks->row);
            obj_update_sprites(marks->column);
        }
        game->board->flags &= ~SLOT_BOARD_LOCKED;
        {
            struct SlotCursor *a = game->mario;

            a->moves = game->luigi->moves = 0;
            a->flags &= SLOT_CURSOR_NO_MOVE;
        }
        game->luigi->flags &= SLOT_CURSOR_NO_MOVE;
        game->mario->flags |= SLOT_CURSOR_NO_SLIDE;
        game->luigi->flags |= SLOT_CURSOR_NO_SLIDE;
        game->step = 4;
        break;
    case 4:
        if (game->mario->moves <= 9)
            break;
        if (game->luigi->moves <= 9)
            break;
        game->board->flags |= SLOT_BOARD_LOCKED;
        slide_part_b_setup_inline(game->mario);
        slide_part_c_setup_inline(game->luigi);
        game->mario->flags |= SLOT_CURSOR_NO_MOVE;
        game->luigi->flags |= SLOT_CURSOR_NO_MOVE;
        game->step = 5;
        break;
    case 5:
        if (!obj_is_done(&game->mario->base))
            break;
        if (!obj_is_done(&game->luigi->base))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C6A8), x, y, flag);
        game->step = 6;
        break;
    case 6:
        if (obj_flush_anim(game->window) != 0)
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C6BC), x, y, flag);
        game->step = 7;
        break;
    case 7:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_slide_setup(game->window, 0xF0, 0xA0, 10);
        game->step = 8;
        break;
    case 8:
        if (!obj_slide_advance(game->window))
            break;
        obj_build_jitter_table(game->board, gSlideOwnerJitterTableStage8, 0, 0);
        game->board->flags &= ~SLOT_BOARD_LOCKED;
        game->mario->flags &= ~SLOT_CURSOR_NO_SLIDE;
        game->board->score = 0;
        game->board->linesCleared = 0;
        game->board->flags &= ~SLOT_BOARD_NEW_BEST;
        game->step = 9;
        break;
    case 9:
        if (game->board->linesCleared == 0)
            break;
        if (owner_any_child(game->board))
            break;
        obj_set_table_fields(&game->mario->base, gSlidePartBTimerScript);
        win_draw_text(game->window, LANG_TEXT(0x11C6D0), x, y, flag);
        game->board->flags |= SLOT_BOARD_LOCKED;
        game->mario->flags |= SLOT_CURSOR_NO_SLIDE;
        game->step = 10;
        break;
    case 10:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_slide_setup(game->window, 0xF0, 0xA0, 10);
        game->step = 11;
        break;
    case 11:
        if (!obj_slide_advance(game->window))
            break;
        game->board->flags &= ~SLOT_BOARD_LOCKED;
        game->luigi->flags &= ~SLOT_CURSOR_NO_SLIDE;
        game->board->score = 0;
        game->board->linesCleared = 0;
        game->board->flags &= ~SLOT_BOARD_NEW_BEST;
        game->step = 12;
        break;
    case 12:
        if (game->board->linesCleared == 0)
            break;
        if (owner_any_child(game->board))
            break;
        game->board->flags |= SLOT_BOARD_LOCKED;
        win_draw_text(game->window, LANG_TEXT(0x11C6E4), x, y, flag);
        game->mario->flags |= SLOT_CURSOR_NO_SLIDE | SLOT_CURSOR_NO_MOVE;
        game->luigi->flags |= SLOT_CURSOR_NO_SLIDE | SLOT_CURSOR_NO_MOVE;
        game->board->score = 0;
        game->board->linesCleared = 0;
        game->board->flags &= ~SLOT_BOARD_NEW_BEST;
        game->step = 13;
        break;
    case 13:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 0);
        game->board->flags |= SLOT_BOARD_LOCKED;
        game->board->flags &= ~SLOT_BOARD_NO_REFILL;
        game->mario->flags &= ~(SLOT_CURSOR_NO_SLIDE | SLOT_CURSOR_NO_MOVE);
        game->luigi->flags &= ~(SLOT_CURSOR_NO_SLIDE | SLOT_CURSOR_NO_MOVE);
        game->flags |= SLOT_GAME_NO_CLOCK;
        game->state = SLOT_GAME_PLAY;
        game->step = 0;
        break;
    }
    obj_list_update_pos(game->objs, 0, 0);
    update_obj_list();
}

extern const u8 gCountOwnerJitterTable[];
extern const u8 gOwnerInnerScript[];

/* A game: deals the board, then plays until the clock runs out, or without a clock until START or 32
   cleared lines. Afterwards the result, the best score, and back to the menu; the first win ends the
   minigame. */
void obj_phase_count_b(struct SlotGame *game)
{
    struct Sprite *spot_pos;
    s32 text_x;
    s32 text_y;
    u32 text_flags;

    spot_pos = game->board->dealer->sprite;
    text_x = spot_pos->x;
    text_y = spot_pos->y - 0x18;
    text_flags = 0;
    obj_update_slot(game->mario, game->board);
    obj_update_slot_2(game->luigi, game->board);
    owner_update_children(game->board, game->objs);
    obj_tween_step(game->view);
    obj_update_sprite_mode(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case 0:
        if (game->flags & SLOT_GAME_NO_CLOCK)
            window_layout_plain(game->window, LANG_TEXT(0x11C608), 0x40, 0x88);
        if (game->flags & SLOT_GAME_AFTER_MENU_TUTORIAL)
            game->flags &= ~SLOT_GAME_AFTER_MENU_TUTORIAL;
        else
            obj_build_jitter_table(game->board, gCountOwnerJitterTable, 1, 1);
        game->step = 1;
        break;
    case 1:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (owner_any_child(game->board))
            break;
        {
            struct SlotMarks *marks = game->marks;

            obj_update_sprites(marks->row);
            obj_update_sprites(marks->column);
        }
        game->board->flags &= ~SLOT_BOARD_LOCKED;
        game->step = 2;
        break;
    case 2:
    {
        u16 shown = game->flags & SLOT_GAME_NO_CLOCK;

        if (shown)
        {
            struct SlotBoard *board = game->board;

            if (board->linesCleared > 0x1F)
            {
                struct SlotMarks *marks;

                board->flags |= SLOT_BOARD_LOCKED;
                marks = game->marks;
                obj_release_sprites(marks->row);
                obj_release_sprites(marks->column);
                game->step = 3;
                break;
            }
            if (gSys.keys[0].pressed & START_BUTTON)
            {
                struct SlotMarks *marks;

                board->flags |= SLOT_BOARD_LOCKED;
                marks = game->marks;
                obj_release_sprites(marks->row);
                obj_release_sprites(marks->column);
                game->step = 6;
            }
            break;
        }
        {
            struct SlotClock *clock = game->clock;

            if (++clock->frames > 59)
            {
                clock->frames = 0;
                if (--clock->seconds < 0)
                    clock->seconds = 0;
            }
            if (clock->visible)
                obj_draw_counter(clock);
        }
        if (game->clock->seconds != 0)
            break;
        {
            struct SlotMarks *marks = game->marks;

            obj_release_sprites(marks->row);
            obj_release_sprites(marks->column);
        }
        game->board->flags |= SLOT_BOARD_LOCKED;
        game->step = 10;
        break;
    }
    case 3:
        if (!obj_is_done(&game->mario->base))
            break;
        if (!obj_is_done(&game->luigi->base))
            break;
        if (owner_any_child(game->board))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C61C), text_x, text_y, text_flags);
        game->step = 4;
        break;
    case 4:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 0);
        obj_set_table_fields(game->board->dealer, gOwnerInnerScript);
        game->step = 5;
        break;
    case 5:
        if (!(u8)obj_script_step(game->board->dealer))
            break;
        window_layout_plain(game->window, LANG_TEXT(0x11C608), 0x40, 0x88);
        game->board->score = 0;
        game->board->linesCleared = 0;
        game->board->flags &= ~SLOT_BOARD_NEW_BEST;
        game->step = 8;
        break;
    case 6:
        if (!obj_is_done(&game->mario->base))
            break;
        if (!obj_is_done(&game->luigi->base))
            break;
        if (owner_any_child(game->board))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C950), text_x, text_y, text_flags);
        game->step = 7;
        break;
    case 7:
        switch (obj_flush_anim(game->window))
        {
        case 1:
            obj_release_and_flush(game->window, 0);
            obj_set_table_fields(&game->mario->base, gPartBScriptAfterARelease);
            obj_set_table_fields(&game->luigi->base, gPartCScriptAfterARelease);
            obj_setup_slots_6x3(game->board);
            game->step = 9;
            break;
        case 2:
        case DIALOG_CANCEL:
            window_layout_plain(game->window, LANG_TEXT(0x11C608), 0x40, 0x88);
            obj_set_table_fields(&game->mario->base, gPartBScriptWindowLayout);
            obj_set_table_fields(&game->luigi->base, gPartCScriptWindowLayout);
            game->step = 8;
            break;
        }
        break;
    case 8:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (!obj_is_done(&game->mario->base))
            break;
        game->board->flags &= ~SLOT_BOARD_LOCKED;
        {
            struct SlotMarks *marks = game->marks;

            obj_update_sprites(marks->row);
            obj_update_sprites(marks->column);
        }
        game->step = 2;
        break;
    case 9:
        if (owner_any_child(game->board))
            break;
        game->step = 0;
        game->state = SLOT_GAME_MENU;
        break;
    case 10:
        if (owner_any_child(game->board))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C644), text_x, text_y, text_flags);
        game->step = 11;
        break;
    case 11:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (owner_any_child(game->board))
            break;
        if (game->bestScore < game->board->score)
        {
            game->bestScore = game->board->score;
            write_var(0x1CDC, game->bestScore);
            tween_groups_set_flag_bit(0x1EC, 1);
        }
        if (game->flags & SLOT_GAME_WON)
        {
            obj_restore_counter_tiles(game->clock);
            obj_release_and_flush(game->window, 0);
            obj_setup_slots_6x3(game->board);
            game->step = 9;
            break;
        }
        if (game->board->score > 9)
        {
            win_draw_text(game->window, LANG_TEXT(0x11C658), text_x, text_y, text_flags);
            tween_groups_set_flag_bit(0x1F3, 1);
            game->flags |= SLOT_GAME_WON;
            game->step = 13;
        }
        else
        {
            win_draw_text(game->window, LANG_TEXT(0x11C66C), text_x, text_y, text_flags);
            game->step = 12;
        }
        break;
    case 12:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_restore_counter_tiles(game->clock);
        obj_setup_slots_6x3(game->board);
        game->step = 9;
        break;
    case 13:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 0);
        timer_set(&game->timer, 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnim9fc0, 0), 8, gAnim9fc0, 1, 0x20);
        game->state = SLOT_GAME_FADE_OUT;
        break;
    }
    obj_list_update_pos(game->objs, 0, 0);
    update_obj_list();
}

/* Draws the object list into OAM: sorts it (obj_list_pass_0a8c, then the copied sprite pass
 * hook gSpriteSortRoutine), writes its entries through the copied emit hook gSpriteEmitRoutine, and keeps
 * the OAM write cursor in gSys.oamCur for the next vblank DMA. */
void slot_hud_obj_list_pass_store(void)
{
    struct ObjListHead *list;
    u16 *(**emitHook)(void *, u16 *);
    struct Sys *sys;
    void *listBuf;

    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    list = &gObjLists;
    emitHook = &gSpriteEmitRoutine;
    listBuf = list->buf3C;
    sys = &gSys;
    sys->oamCur = (*emitHook)(listBuf, sys->oamCur);
}

/* Paused: START goes back to the game. */
void slot_hud_obj_state4_if_flag8(struct SlotGame *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        game->state = SLOT_GAME_PLAY;
    }
}

/* Destroys the minigame and frees everything it made. The best score goes to the save. */
void obj_destroy_task(struct SlotGame *game, u32 flag)
{
    game->task.vtable = gClassScene;
    write_var(0x1CE2, game->board->bestScore);
    if (game->board != NULL)
    {
        heap_free_b(game->board);
    }
    if (game->view != NULL)
    {
        free_if_bit0(game->view, 3);
    }
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->window != NULL)
    {
        window_destroy(game->window, 3);
    }
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    obj_run_callbacks();
    set_flags_2_3(game->task.parent);
    free_if_bit0_b(&game->timer, 2);
    task_remove(&game->task, flag);
}

/* Hides both bars. */
void obj_release_child_sprites(struct SlotMarks *marks)
{
    obj_release_sprites(marks->row);
    obj_release_sprites(marks->column);
}

/* Shows both bars. */
void obj_update_sprites_6c_70(struct SlotMarks *marks)
{
    obj_update_sprites(marks->row);
    obj_update_sprites(marks->column);
}

/* Destroys the bars. */
void obj_destroy_ec78(struct SlotMarks *marks, u32 flags)
{
    marks->base.vtable = gClassEc78;
    obj_destroy_sprites(&marks->base, flags);
}

/* Sends Luigi back to the first row, where he turns around. */
void slide_part_c_setup(struct SlotCursor *cursor)
{
    obj_copy_mode_fields(&cursor->base);
    obj_setup_slot(&cursor->base, 0x3000, 0, 0x3C00, (cursor->line + 1) << 3, (u8)0);
    cursor->base.frame = 0;
    cursor->base.anim = 1;
    obj_update_frame_flags(&cursor->base);
    obj_set_table_44(&cursor->base, gSlidePartCTimerScript);
    cursor->line = 0;
}

/* Destroys Luigi. */
void obj_destroy_ec88(struct SlotCursor *cursor, u32 flags)
{
    cursor->base.vtable = gClassSpriteB;
    obj_destroy_sprites(&cursor->base, flags);
}

/* Makes Luigi, at the first row. */
struct SlotCursor *init_vt_08cdec88(struct SlotCursor *cursor)
{
    obj_init_big(&cursor->base, 1);
    cursor->base.vtable = gClassSpriteB;
    obj_create_sprite_10(&cursor->base, 0, 0x1002, 1, 0, 3);
    obj_set_frame_table(&cursor->base, gSpriteFrameBaseByMode);
    cursor->base.frame = 2;
    obj_update_frame_flags(&cursor->base);
    cursor->base.pos.x = 0x3000;
    cursor->base.pos.z = 0x3C00;
    cursor->line = 0;
    cursor->moves = 0;
    cursor->flags = 0;
    return cursor;
}

/* Sends Mario back to the first column, where he turns around. */
void slide_part_b_setup(struct SlotCursor *cursor)
{
    obj_copy_mode_fields(&cursor->base);
    obj_setup_slot(&cursor->base, 0x4800, 0, 0x2400, (cursor->line + 1) << 3, (u8)0);
    cursor->base.frame = 6;
    cursor->base.anim = 1;
    obj_update_frame_flags(&cursor->base);
    obj_set_table_44(&cursor->base, gSlidePartBTimerScript);
    cursor->line = 0;
}

/* Destroys Mario. */
void obj_destroy_ec98(struct SlotCursor *cursor, u32 flags)
{
    cursor->base.vtable = gClassSpriteA;
    obj_destroy_sprites(&cursor->base, flags);
}

/* Makes Mario, at the first column. */
struct SlotCursor *init_vt_08cdec98(struct SlotCursor *cursor)
{
    obj_init_big(&cursor->base, 0);
    cursor->base.vtable = gClassSpriteA;
    obj_create_sprite_10(&cursor->base, 0, 0x1001, 1, 0, 3);
    obj_set_frame_table(&cursor->base, gSpriteFrameBaseByMode);
    cursor->base.frame = 2;
    obj_update_frame_flags(&cursor->base);
    cursor->base.pos.x = 0x4800;
    cursor->base.pos.z = 0x2400;
    cursor->line = 0;
    cursor->moves = 0;
    cursor->flags = 0;
    return cursor;
}

/* Stops the sliding sound if it is playing. */
void obj_release_slot_97(struct SlotBoard *board)
{
    if (board->soundOn != 0)
    {
        board->soundOn = 0;
        sound_stop_song(0x97);
    }
}

/* Starts the sliding sound unless it is playing. */
void obj_claim_slot_97(struct SlotBoard *board)
{
    if (board->soundOn == 0)
    {
        board->soundOn++;
        set_slot_value(0x97, -1);
    }
}

/* Starts a new score. */
void obj_clear_bit8_e8(struct SlotBoard *board)
{
    board->score = 0;
    board->linesCleared = 0;
    board->flags &= ~SLOT_BOARD_NEW_BEST;
}

/* Whether a line is still moving. */
u8 owner_has_children(struct SlotBoard *board)
{
    if (board->timers[SLOT_ROWS][0] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_ROWS][1] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_ROWS][2] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_ROWS][3] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_ROWS][4] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_ROWS][5] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][0] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][1] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][2] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][3] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][4] != 0)
    {
        return 1;
    }
    if (board->timers[SLOT_COLUMNS][5] == 0)
    {
        return 0;
    }
    return 1;
}

/* The difficulty that goes with the lines cleared so far, 0 to 2. */
s32 stage_class_e0(struct SlotBoard *board)
{
    s32 value = board->linesCleared;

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

/* Gives a piece the look and the kind of a board value; 0 changes nothing. */
void stage_switch_2fa0(u32 unused, struct MiniObj *piece, u32 value)
{
    u32 kind;

    if (value != 0)
    {
        value--;
        switch (value)
        {
        case 0:
            kind = 4;
            break;
        case 1:
            kind = 5;
            break;
        case 2:
            kind = 6;
            break;
        case 3:
            kind = 7;
            break;
        case 4:
            kind = 8;
            break;
        default:
            goto load;
        }
        piece->kind = kind;
    load:
        obj_load_record(piece->sprite, value, 0, NULL, 0);
    }
}

/* Destroys the board (its pieces belong to the object list). */
void free_if_bit0_c(void *ptr, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(ptr);
    }
}

/* Winds the clock up. */
void obj_init_counters(struct SlotClock *clock)
{
    clock->seconds = SLOT_GAME_SECONDS;
    clock->frames = 0;
}

/* One frame of the clock. */
void obj_frame_timer_step(struct SlotClock *clock)
{
    if (++clock->frames > 59)
    {
        clock->frames = 0;
        if (--clock->seconds < 0)
        {
            clock->seconds = 0;
        }
    }
    if (clock->visible)
    {
        obj_draw_counter(clock);
    }
}

/* Destroys the clock. */
void obj_destroy_eca8(struct SlotClock *clock, u32 flags)
{
    clock->base.vtable = gClassCounter;
    obj_destroy_sprites(&clock->base, flags);
}

/* Makes the clock, not visible yet. */
struct SlotClock *init_vt_08cdeca8(struct SlotClock *clock)
{
    obj_init_big(&clock->base, 0xD);
    clock->base.vtable = gClassCounter;
    obj_init_counters(clock);
    obj_restore_counter_tiles(clock);
    return clock;
}

/* Destroys the draw task. */
void obj_set_ec60_remove(struct MiniDrawTask *drawTask, u32 kind)
{
    drawTask->task.vtable = gClassTask;
    task_remove(&drawTask->task, kind);
}

/* Makes the draw task. */
struct MiniDrawTask *init_vt_08cdec60(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag)
{
    task_insert(&drawTask->task, kind, tag);
    drawTask->task.vtable = gClassTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}
