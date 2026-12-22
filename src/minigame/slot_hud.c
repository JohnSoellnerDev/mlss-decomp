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
#include "struct/stack_arg.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "actor/tween_groups.h"
#include "struct/task.h"
#include "struct/sprite.h"

extern const u8 gBarrelLuigiTurnScript[];
extern const u8 gBarrelMarioTurnScript[];

/* Walks back to the first line and turns to the board there. */
#define BRO_GO_HOME(bro, homeX, homeY, direction, turnScript)                           \
    mini_obj_keep_frame(&(bro)->base);                                                  \
    mini_obj_move_to(&(bro)->base, homeX, 0, homeY, ((bro)->line + 1) << 3, (u8)FALSE); \
    (bro)->base.frame = direction;                                                      \
    (bro)->base.anim = MINI_BRO_WALK;                                                   \
    mini_obj_update_frame(&(bro)->base);                                                \
    mini_obj_set_script(&(bro)->base, turnScript);                                      \
    (bro)->line = 0

/* barrel_mario_go_home and barrel_luigi_go_home, inline */
static inline void mario_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_MARIO_X(0), BARREL_MARIO_Y, MINI_BRO_LEFT, gBarrelMarioTurnScript);
}

static inline void luigi_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(0), MINI_BRO_UP, gBarrelLuigiTurnScript);
}

/* barrel_clock_step, inline */
static inline void clock_step(struct BarrelClock *clock)
{
    if (++clock->frames >= 60)
    {
        clock->frames = 0;
        if (--clock->seconds < 0)
            clock->seconds = 0;
    }
    if (clock->visible)
        barrel_clock_draw(clock);
}

extern const u8 gBarrelTutorialDeal1[];
extern const u8 gBarrelTutorialDeal2[];

/* The tutorial: walking first, then a row to clear with Mario, then one with Luigi. */
void barrel_game_tutorial(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    barrel_mario_step(game->mario, game->board);
    barrel_luigi_step(game->luigi, game->board);
    barrel_board_step(game->board, game->objs);
    scroller_step(game->view);
    barrel_marks_step(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case 0:
        barrel_board_deal(game->board, gBarrelTutorialDeal1, 0, 1);
        game->board->flags |= BARREL_BOARD_NO_REFILL;
        game->step = 1;
        break;
    case 1:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_WALK), spot.x, spot.y, flags);
        game->step = 2;
        break;
    case 2:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 0xF0, 0xA0, 10);
        game->step = 3;
        break;
    case 3:
        if (!dialog_slide_step(game->window))
            break;
        dialog_close(game->window, 0);
        marks_show(game->marks);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->mario->moves = game->luigi->moves = 0;
        game->mario->flags &= BARREL_BRO_NO_MOVE;
        game->luigi->flags &= BARREL_BRO_NO_MOVE;
        game->mario->flags |= BARREL_BRO_NO_SLIDE;
        game->luigi->flags |= BARREL_BRO_NO_SLIDE;
        game->step = 4;
        break;
    case 4:
        if (game->mario->moves <= 9)
            break;
        if (game->luigi->moves <= 9)
            break;
        game->board->flags |= BARREL_BOARD_LOCKED;
        mario_go_home(game->mario);
        luigi_go_home(game->luigi);
        game->mario->flags |= BARREL_BRO_NO_MOVE;
        game->luigi->flags |= BARREL_BRO_NO_MOVE;
        game->step = 5;
        break;
    case 5:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_NEXT_BARRELS), spot.x, spot.y, flags);
        game->step = 6;
        break;
    case 6:
        if (dialog_update(game->window) != 0)
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_MARIO_MOVES), spot.x, spot.y, flags);
        game->step = 7;
        break;
    case 7:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 0xF0, 0xA0, 10);
        game->step = 8;
        break;
    case 8:
        if (!dialog_slide_step(game->window))
            break;
        barrel_board_deal(game->board, gBarrelTutorialDeal2, 0, 0);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->mario->flags &= ~BARREL_BRO_NO_SLIDE;
        board_reset_score(game->board);
        game->step = 9;
        break;
    case 9:
        if (game->board->linesCleared == 0)
            break;
        if (board_is_moving(game->board))
            break;
        mini_obj_start_script(&game->mario->base, gBarrelMarioTurnScript);
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_LUIGI_MOVES), spot.x, spot.y, flags);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->mario->flags |= BARREL_BRO_NO_SLIDE;
        game->step = 10;
        break;
    case 10:
        if (dialog_update(game->window) != 0)
            break;
        dialog_slide_to(game->window, 0xF0, 0xA0, 10);
        game->step = 11;
        break;
    case 11:
        if (!dialog_slide_step(game->window))
            break;
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->luigi->flags &= ~BARREL_BRO_NO_SLIDE;
        board_reset_score(game->board);
        game->step = 12;
        break;
    case 12:
        if (game->board->linesCleared == 0)
            break;
        if (board_is_moving(game->board))
            break;
        game->board->flags |= BARREL_BOARD_LOCKED;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_GOOD_TEACHER), spot.x, spot.y, flags);
        game->mario->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;
        game->luigi->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;
        board_reset_score(game->board);
        game->step = 13;
        break;
    case 13:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->board->flags &= ~BARREL_BOARD_NO_REFILL;
        game->mario->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        game->luigi->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        game->flags |= BARREL_GAME_NO_CLOCK;
        game->state = BARREL_GAME_PLAY;
        game->step = 0;
        break;
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

extern const u8 gBarrelDeal[];
extern const u8 gBarrelBinkRestScript[];

/* A game: deals the board, then plays until the clock runs out, or without a clock until START or 32
   cleared lines. Afterwards the result, the best score, and back to the menu; the first win ends the
   minigame. */
void barrel_game_play(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    barrel_mario_step(game->mario, game->board);
    barrel_luigi_step(game->luigi, game->board);
    barrel_board_step(game->board, game->objs);
    scroller_step(game->view);
    barrel_marks_step(game->marks, game->board, game->mario->base.pos.x, game->luigi->base.pos.z);
    switch (game->step)
    {
    case 0:
        if (game->flags & BARREL_GAME_NO_CLOCK)
            dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 0x40, 0x88);
        if (game->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            game->flags &= ~BARREL_GAME_AFTER_MENU_TUTORIAL;
        else
            barrel_board_deal(game->board, gBarrelDeal, 1, 1);
        game->step = 1;
        break;
    case 1:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;
        marks_show(game->marks);
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        game->step = 2;
        break;
    case 2:
    {
        if (game->flags & BARREL_GAME_NO_CLOCK)
        {
            struct BarrelBoard *board = game->board;

            if (board->linesCleared >= BARREL_PRACTICE_LINES)
            {
                board->flags |= BARREL_BOARD_LOCKED;
                marks_hide(game->marks);
                game->step = 3;
                break;
            }
            if (gSys.keys[0].pressed & START_BUTTON)
            {
                board->flags |= BARREL_BOARD_LOCKED;
                marks_hide(game->marks);
                game->step = 6;
            }
            break;
        }
        clock_step(game->clock);
        if (game->clock->seconds != 0)
            break;
        marks_hide(game->marks);
        game->board->flags |= BARREL_BOARD_LOCKED;
        game->step = 10;
        break;
    }
    case 3:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;
        if (board_is_moving(game->board))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_TIRED), spot.x, spot.y, flags);
        game->step = 4;
        break;
    case 4:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        mini_obj_start_script(game->board->bink, gBarrelBinkRestScript);
        game->step = 5;
        break;
    case 5:
        if (!(u8)mini_obj_run_script(game->board->bink))
            break;
        dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 0x40, 0x88);
        board_reset_score(game->board);
        game->step = 8;
        break;
    case 6:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        if (!mini_obj_is_done(&game->luigi->base))
            break;
        if (board_is_moving(game->board))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_ASK_QUIT), spot.x, spot.y, flags);
        game->step = 7;
        break;
    case 7:
        switch (dialog_update(game->window))
        {
        case 1:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioToBoardScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiToBoardScript);
            barrel_board_empty(game->board);
            game->step = 9;
            break;
        case 2:
        case DIALOG_CANCEL:
            dialog_open_plain(game->window, LANG_TEXT(TEXT_BARREL_PRACTICING), 0x40, 0x88);
            mini_obj_start_script(&game->mario->base, gBarrelMarioNoScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiNoScript);
            game->step = 8;
            break;
        }
        break;
    case 8:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;
        game->board->flags &= ~BARREL_BOARD_LOCKED;
        marks_show(game->marks);
        game->step = 2;
        break;
    case 9:
        if (board_is_moving(game->board))
            break;
        game->step = 0;
        game->state = BARREL_GAME_MENU;
        break;
    case 10:
        if (board_is_moving(game->board))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_TIME_UP), spot.x, spot.y, flags);
        game->step = 11;
        break;
    case 11:
        if (dialog_update(game->window) != 0)
            break;
        if (board_is_moving(game->board))
            break;
        if (game->bestScore < game->board->score)
        {
            game->bestScore = game->board->score;
            write_var(0x1CDC, game->bestScore);
            game_flag_set(0x1EC, 1);
        }
        if (game->flags & BARREL_GAME_WON)
        {
            barrel_clock_hide(game->clock);
            dialog_close(game->window, 0);
            barrel_board_empty(game->board);
            game->step = 9;
            break;
        }
        if (game->board->score > 9)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_WON), spot.x, spot.y, flags);
            game_flag_set(0x1F3, 1);
            game->flags |= BARREL_GAME_WON;
            game->step = 13;
        }
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_LOST), spot.x, spot.y, flags);
            game->step = 12;
        }
        break;
    case 12:
        if (dialog_update(game->window) != 0)
            break;
        barrel_clock_hide(game->clock);
        barrel_board_empty(game->board);
        game->step = 9;
        break;
    case 13:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        timer_set(&game->timer, 0x20);
        fade_task_create(heap_new(sizeof(struct FadeTask), 0, gHeapTagBarrelFade, 0), 8, gHeapTagBarrelFade,
                         FADE_TO_BLACK, 0x20);
        game->state = BARREL_GAME_FADE_OUT;
        break;
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}

/* Draws the object list into OAM: sorts it (sprites_draw, then the copied sprite pass
 * hook gSortOamNodes), writes its entries through the copied emit hook gWriteOamNodes, and keeps
 * the OAM write cursor in gSys.oamCur for the next vblank DMA. */
void barrel_draw_task_step(void)
{
    sprites_draw();
    WRITE_OAM_NODES(gSys.oamCur);
}

/* Paused: START goes back to the game. */
void barrel_game_paused(struct BarrelGame *game)
{
    if (gSys.keys[0].pressed & START_BUTTON)
    {
        game->state = BARREL_GAME_PLAY;
    }
}

/* Destroys the minigame and frees everything it made. The best score goes to the save. */
void barrel_game_destroy(struct BarrelGame *game, u32 flag)
{
    game->task.vtable = gClassBarrelGame;
    write_var(0x1CE2, game->board->bestScore);
    if (game->board != NULL)
    {
        heap_delete(game->board);
    }
    if (game->view != NULL)
    {
        scroller_destroy(game->view, 3);
    }
    if (game->drawTask != NULL)
        task_delete(&game->drawTask->task);
    if (game->window != NULL)
    {
        dialog_destroy(game->window, 3);
    }
    if (game->objs != NULL)
        MINI_OBJ_DELETE(game->objs);
    minigame_free_sprites();
    task_resume(game->task.parent);
    timer_destroy(&game->timer, 2);
    task_remove(&game->task, flag);
}

/* Hides both bars. */
void barrel_marks_hide(struct BarrelMarks *marks)
{
    marks_hide(marks);
}

/* Shows both bars. */
void barrel_marks_show(struct BarrelMarks *marks)
{
    marks_show(marks);
}

/* Destroys the bars. */
void barrel_marks_destroy(struct BarrelMarks *marks, u32 flags)
{
    marks->base.vtable = gClassBarrelMarks;
    mini_obj_destroy(&marks->base, flags);
}

/* Sends Luigi back to the first row, where he turns around. */
void barrel_luigi_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(0), MINI_BRO_UP, gBarrelLuigiTurnScript);
}

/* Destroys Luigi. */
void barrel_luigi_destroy(struct BarrelBro *cursor, u32 flags)
{
    cursor->base.vtable = gClassBarrelLuigi;
    mini_obj_destroy(&cursor->base, flags);
}

/* Makes Luigi, at the first row. */
struct BarrelBro *barrel_luigi_init(struct BarrelBro *cursor)
{
    mini_obj_init(&cursor->base, 1);
    cursor->base.vtable = gClassBarrelLuigi;
    mini_obj_create_sprite(&cursor->base, 0, 0x1002, 1, 0, 3);
    mini_obj_set_records(&cursor->base, gSpriteFrameBaseByMode);
    cursor->base.frame = 2;
    mini_obj_update_frame(&cursor->base);
    cursor->base.pos.x = 0x3000;
    cursor->base.pos.z = 0x3C00;
    cursor->line = 0;
    cursor->moves = 0;
    cursor->flags = 0;
    return cursor;
}

/* Sends Mario back to the first column, where he turns around. */
void barrel_mario_go_home(struct BarrelBro *bro)
{
    BRO_GO_HOME(bro, BARREL_MARIO_X(0), BARREL_MARIO_Y, MINI_BRO_LEFT, gBarrelMarioTurnScript);
}

/* Destroys Mario. */
void barrel_mario_destroy(struct BarrelBro *cursor, u32 flags)
{
    cursor->base.vtable = gClassBarrelMario;
    mini_obj_destroy(&cursor->base, flags);
}

/* Makes Mario, at the first column. */
struct BarrelBro *barrel_mario_init(struct BarrelBro *cursor)
{
    mini_obj_init(&cursor->base, 0);
    cursor->base.vtable = gClassBarrelMario;
    mini_obj_create_sprite(&cursor->base, 0, 0x1001, 1, 0, 3);
    mini_obj_set_records(&cursor->base, gSpriteFrameBaseByMode);
    cursor->base.frame = 2;
    mini_obj_update_frame(&cursor->base);
    cursor->base.pos.x = 0x4800;
    cursor->base.pos.z = 0x2400;
    cursor->line = 0;
    cursor->moves = 0;
    cursor->flags = 0;
    return cursor;
}

/* Stops the sliding sound if it is playing. */
void barrel_board_stop_sound(struct BarrelBoard *board)
{
    if (board->soundOn != 0)
    {
        board->soundOn = 0;
        sound_stop_song(SE_BARREL_SLIDE);
    }
}

/* Starts the sliding sound unless it is playing. */
void barrel_board_start_sound(struct BarrelBoard *board)
{
    if (board->soundOn == 0)
    {
        board->soundOn++;
        play_sound(SE_BARREL_SLIDE, -1);
    }
}

/* Starts a new score. */
void barrel_board_reset_score(struct BarrelBoard *board)
{
    board_reset_score(board);
}

/* Whether a line is still moving. */
u8 barrel_board_is_moving(struct BarrelBoard *board)
{
    s32 i;

    for (i = 0; i < 6; i++)
    {
        if (board->timers[BARREL_ROWS][i] != 0)
            return 1;
    }
    for (i = 0; i < 6; i++)
    {
        if (board->timers[BARREL_COLUMNS][i] != 0)
            return 1;
    }
    return 0;
}

/* The difficulty that goes with the lines cleared so far, 0 to 2. */
s32 barrel_board_level(struct BarrelBoard *board)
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
void barrel_board_set_color(u32 unused, struct MiniObj *piece, u32 value)
{
    if (value != 0)
    {
        value--;
        switch (value)
        {
        case 0:
            piece->kind = 4;
            break;
        case 1:
            piece->kind = 5;
            break;
        case 2:
            piece->kind = 6;
            break;
        case 3:
            piece->kind = 7;
            break;
        case 4:
            piece->kind = 8;
            break;
        }
        sprite_set_anim(piece->sprite, value, 0, NULL, 0);
    }
}

/* Destroys the board (its pieces belong to the object list). */
void barrel_board_destroy(void *ptr, u32 flags)
{
    if (flags & 1)
    {
        heap_delete(ptr);
    }
}

/* Winds the clock up. */
void barrel_clock_wind_up(struct BarrelClock *clock)
{
    clock->seconds = BARREL_GAME_SECONDS;
    clock->frames = 0;
}

/* One frame of the clock. */
void barrel_clock_step(struct BarrelClock *clock)
{
    clock_step(clock);
}

/* Destroys the clock. */
void barrel_clock_destroy(struct BarrelClock *clock, u32 flags)
{
    clock->base.vtable = gClassBarrelClock;
    mini_obj_destroy(&clock->base, flags);
}

/* Makes the clock, not visible yet. */
struct BarrelClock *barrel_clock_init(struct BarrelClock *clock)
{
    mini_obj_init(&clock->base, 0xD);
    clock->base.vtable = gClassBarrelClock;
    barrel_clock_wind_up(clock);
    barrel_clock_hide(clock);
    return clock;
}

/* Destroys the draw task. */
void barrel_draw_task_destroy(struct MiniDrawTask *drawTask, u32 kind)
{
    drawTask->task.vtable = gClassBarrelDrawTask;
    task_remove(&drawTask->task, kind);
}

/* Makes the draw task. */
struct MiniDrawTask *barrel_draw_task_init(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag)
{
    task_insert(&drawTask->task, kind, tag);
    drawTask->task.vtable = gClassBarrelDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}
