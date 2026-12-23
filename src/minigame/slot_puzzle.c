/* The barrel game: its board, the two brothers, the setup and the menu. */

#include "global.h"
#include "struct/lang_text.h"
#include "struct/sys.h"
#include "struct/mini_obj.h"
#include "struct/dialog_window.h"
#include "math/vec3_lerp.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "minigame/slot_puzzle.h"
#include "minigame/bg_map.h"
#include "system/agb_main.h"
#include "struct/stack_arg.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "agb/libagbsyscall.h"
#include "struct/task.h"
#include "struct/sprite.h"
#include "struct/songs.h"

extern const s16 gBarrelLabelRows[];

/* The BG map with the board and the marks of the two cursors; off screen it has the arrows for the marks. */
#define BOARD_MAP ((u16 *)(VRAM + 0x6800))

/* The BG map with the scores and the clock. Off screen it has the labels in each language (4x2 tiles at row
 * gBarrelLabelRows[lang]) and the digits 0 to 9 (1x2 tiles, from (16, 20) on). */
#define HUD_MAP ((u16 *)(VRAM + 0x7000))

/* The BG map of the cells' lights */
#define CELL_MAP ((u16 *)(VRAM + 0x7800))

static inline void draw_hud_digit(s32 digit, s32 x, s32 y)
{
    u16 *src = HUD_MAP + digit;
    u16 *dst;

    src += 20 * 32 + 16;
    dst = BG_MAP_AT(HUD_MAP, x, y);
    dst[0] = src[0];
    dst[32] = src[32];
}

/* Draws a number of up to three digits. */
static inline void draw_hud_number(s32 value, s32 x, s32 y)
{
    s32 digit;

    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    draw_hud_digit(digit, x, y);
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    draw_hud_digit(digit, x + 1, y);
    draw_hud_digit(value, x + 2, y);
}

extern const u8 gHeapTagBarrelBink[];
extern const u8 gHeapTagBarrelView[];
extern const u8 gBarrelRefillEasy[];
extern const u8 gBarrelRefillMedium[];
extern const u8 gBarrelRefillHard[];

// A value placed in the grid, with the random key it is shuffled by.
struct BarrelDraw
{
    u16 value;
    u16 key;
};

/* Draws the clock's seconds (0-999) with its label on the BG map, and marks it as visible. */
void barrel_clock_draw(struct BarrelClock *clock)
{
    clock->visible = 1;
    copy_map_tiles_4x2(HUD_MAP, 0, gBarrelLabelRows[gSys.lang], 23, 0);
    draw_hud_number(clock->seconds, 25, 2);
}

/* Takes the clock off the BG map again: copies blank cells over its label and digits. */
void barrel_clock_hide(struct BarrelClock *clock)
{
    clock->visible = 0;
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 23, 0);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 25, 2);
}

/* Makes the board: empty and locked, with the dealer at its right. */
struct BarrelBoard *barrel_board_init(struct BarrelBoard *board, struct MiniObjList *list)
{
    s32 i;
    s32 j;

    board->bink = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelBink, 0), BARREL_OBJ_BINK);
    mini_obj_list_append(list, board->bink);
    mini_obj_create_sprite(board->bink, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK, 2);
    mini_obj_set_pos(board->bink, 0xD000, 0, 0x4C00);
    board->bink->depth = 0x100;
    board->cheeringBink =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelView, 0), BARREL_OBJ_CHEERING_BINK);
    mini_obj_list_append(list, board->cheeringBink);
    mini_obj_create_sprite(board->cheeringBink, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK_CHEER, 3);
    mini_obj_set_pos(board->cheeringBink, 0xFA00, 0, 0x9000);
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
        {
            board->pieces[i][j] = NULL;
        }
    }
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        board->timers[BARREL_ROWS][i] = 0;
    }
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        board->timers[BARREL_COLUMNS][i] = 0;
    }
    board->flags = BARREL_BOARD_LOCKED;
    board->bestScore = 0;
    board->score = 0;
    board->linesCleared = 0;
    board->linesDealt = 0;
    board->soundOn = 0;
    return board;
}

#define BARREL_CELLS (BARREL_BOARD_SIZE * BARREL_BOARD_SIZE)

/* Sorts by the random keys. */
#define SHUFFLE_DRAWS(cells, count, i, j, swap) \
    for (i = 0; i < (count) - 1; i++)           \
    {                                           \
        for (j = i + 1; j < (count); j++)       \
        {                                       \
            if (cells[i].key > cells[j].key)    \
            {                                   \
                swap = cells[i];                \
                cells[i] = cells[j];            \
                cells[j] = swap;                \
            }                                   \
        }                                       \
    }

/* barrel_board_level, inline */
static inline s32 board_level(struct BarrelBoard *board)
{
    if (board->linesCleared <= 7)
        return 0;
    if (board->linesCleared <= 15)
        return 1;
    return 2;
}

// Fills the 6x6 grid of a board from a 36-byte table. Each cell gets a random key; with
// shuffle set the cells are sorted by key, so the table's values land in random order.
// With reset set, the board's flags and column timers are cleared first.
void barrel_board_deal(struct BarrelBoard *board, const u8 *src, u8 shuffle, u8 reset)
{
    struct BarrelDraw cells[BARREL_CELLS];
    struct BarrelDraw swap;
    s32 i;
    s32 j;

    if (reset)
    {
        board->flags |= BARREL_BOARD_DEALING;
        board->flags &= ~(BARREL_BOARD_MOVING | BARREL_BOARD_NEW_BEST);
        DEAL_TIME(board) = 0;
        DEAL_ROW(board) = 0;
        DEAL_COLUMN(board) = 0;
    }
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
        {
            cells[i * BARREL_BOARD_SIZE + j].value = src[i * BARREL_BOARD_SIZE + j];
            cells[i * BARREL_BOARD_SIZE + j].key = rand_scaled(0, 60000);
        }
    }
    if (shuffle)
    {
        SHUFFLE_DRAWS(cells, BARREL_CELLS, i, j, swap);
    }
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
        {
            board->values[i][j] = cells[i * BARREL_BOARD_SIZE + j].value;
        }
    }
}

/* Empties the board: every piece falls out at the bottom, the lowest row first. */
void barrel_board_empty(struct BarrelBoard *board)
{
    s32 row;
    s32 col;

    board->flags |= BARREL_BOARD_EMPTYING;
    board->flags &= ~(BARREL_BOARD_MOVING | BARREL_BOARD_NEW_BEST);
    for (row = 0; row < BARREL_BOARD_SIZE; row++)
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (board->pieces[row][col] != NULL)
                mini_obj_move_to(board->pieces[row][col], BARREL_X(col), 0, BARREL_BELOW_SCREEN_Y,
                                 (BARREL_BOARD_SIZE - row) * 16, MOVE_STEADY);
        }
    }
    DEAL_TIME(board) = 1;
}

/*
 * Deals new barrels to one row: the six values of the level (the hard ones take turns: linesDealt), shuffled by
 * sorting them by random keys.
 */
void barrel_board_refill_row(struct BarrelBoard *board, s32 row)
{
    struct BarrelDraw cells[BARREL_BOARD_SIZE];
    struct BarrelDraw swap;
    s32 i;
    s32 j;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        switch (board_level(board))
        {
        case 0:
            cells[i].value = gBarrelRefillEasy[i];
            break;
        case 1:
            cells[i].value = gBarrelRefillMedium[i];
            break;
        case 2:
            j = (board->linesDealt + i) & 7;
            cells[i].value = gBarrelRefillHard[j];
            break;
        }
    }
    SHUFFLE_DRAWS(cells, BARREL_BOARD_SIZE, i, j, swap);
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        board->values[row][i] = cells[i].value;
    board->linesDealt++;
}

/* The same for one column */
void barrel_board_refill_column(struct BarrelBoard *board, s32 col)
{
    struct BarrelDraw cells[BARREL_BOARD_SIZE];
    struct BarrelDraw swap;
    s32 i;
    s32 j;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        switch (board_level(board))
        {
        case 0:
            cells[i].value = gBarrelRefillEasy[i];
            break;
        case 1:
            cells[i].value = gBarrelRefillMedium[i];
            break;
        case 2:
            j = (board->linesDealt + i) & 7;
            cells[i].value = gBarrelRefillHard[j];
            break;
        }
    }
    SHUFFLE_DRAWS(cells, BARREL_BOARD_SIZE, i, j, swap);
    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        board->values[i][col] = cells[i].value;
    board->linesDealt++;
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
            u16 *p = BG_MAP_AT(CELL_MAP, mx + j * 2, my + i * 2);

            p[0] = tl;
            p[1] = tr;
            p[32] = bl;
            p[33] = br;
        }
    }
}

// Gives a piece the look of grid value `value` (1-5).
static inline void barrel_set_color(struct MiniObj *piece, u8 value)
{
    if (value != 0)
    {
        switch (value)
        {
        case 1:
            piece->kind = BARREL_OBJ_COLOR1;
            break;
        case 2:
            piece->kind = BARREL_OBJ_COLOR2;
            break;
        case 3:
            piece->kind = BARREL_OBJ_COLOR3;
            break;
        case 4:
            piece->kind = BARREL_OBJ_COLOR4;
            break;
        case 5:
            piece->kind = BARREL_OBJ_COLOR5;
            break;
        }
        sprite_set_anim(piece->sprite, value - 1, 0, 0, 0);
    }
}

/* mini_obj_jump_to, with its last two arguments written to the stack as structs of one byte */
#define JUMP_TO(obj, x, y, z, height, frames, eased, oneWay)                                            \
    (((void (*)(struct MiniObj *, u32, u32, u32, u32, u32, SlotFlagArg, SlotFlagArg))mini_obj_jump_to)( \
        obj, x, y, z, height, frames, (u8)(eased), (u8)(oneWay)))

/* Bink's throw ends in a cell */
#define THROW_BARREL(piece, column, row) \
    JUMP_TO(piece, BARREL_X(column), 0, BARREL_Y(row), -32, 32, FALSE, FALSE)

#define ROLL_BARREL(piece)                                              \
    do                                                                  \
    {                                                                   \
        sprite_set_anim((piece)->sprite, BARREL_ANIM_ROLL, 0, NULL, 0); \
    } while (0)

static inline void bink_throws(struct BarrelBoard *board)
{
    sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK_THROW, 0, NULL, 0);
    board->bink->sprite->flags.bits.mode = ANIM_HOLD_LAST;
}

extern const u8 gHeapTagBarrelPiece[];
extern const u8 gBarrelThreeLinesScript[];
extern const u8 gBarrelFourLinesScript[];

/* One frame of the board: moves its pieces and goes on with what is under way (emptying, dealing, clearing
   lines, sliding). Then clears each row and column of six equal pieces and counts the score: 1, 4, 8 and
   16 points for one to four lines at once. */
void barrel_board_step(struct BarrelBoard *board, struct MiniObjList *list)
{
    s32 result;
    s32 count;
    s32 col;
    s32 row;
    s32 lines;
    s32 colsCleared;
    s32 rowsCleared;
    u32 kind;
    struct MiniObj *piece;

    rowsCleared = 0;
    colsCleared = 0;
    lines = 0;
    for (row = 0; row < BARREL_BOARD_SIZE; row++)
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (board->pieces[row][col] != NULL)
                mini_obj_run_script(board->pieces[row][col]);
        }
    }

    if (board->flags & BARREL_BOARD_EMPTYING)
    {
        for (row = 0, count = 0; row < BARREL_BOARD_SIZE; row++)
        {
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (board->pieces[row][col] != NULL)
                {
                    if (mini_obj_is_done(board->pieces[row][col]))
                    {
                        mini_obj_list_delete(list, board->pieces[row][col]);
                        board->pieces[row][col] = NULL;
                    }
                    else
                    {
                        count++;
                    }
                }
            }
        }
        if (count == 0)
        {
            DEAL_TIME(board) = 0;
            board->flags &= ~BARREL_BOARD_EMPTYING;
        }
    }
    else if (board->flags & BARREL_BOARD_DEALING)
    {
        if (DEAL_ROW(board) < BARREL_BOARD_SIZE && ++DEAL_TIME(board) > 15)
        {
            row = DEAL_ROW(board);
            col = DEAL_COLUMN(board);
            if (board->values[row][col] != 0)
            {
                struct MiniObj *child =
                    mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelPiece, 0), 0);

                mini_obj_list_append(list, child);
                mini_obj_create_sprite(child, 4, SPRITE_BARREL_GAME, 0, 0, 2);
                mini_obj_set_pos(child, BINK_THROW_X, 0, BINK_THROW_Y);
                THROW_BARREL(child, col, row);
                child->depth = 5 - col;
                child->frame = BARREL_UNDER_WAY;
                barrel_set_color(child, board->values[row][col]);
                board->pieces[row][col] = child;
                bink_throws(board);
            }
            if (++DEAL_COLUMN(board) >= BARREL_BOARD_SIZE)
            {
                play_sound(SE_BARREL_THROW, -1);
                DEAL_TIME(board) = 0;
                DEAL_ROW(board)++;
                DEAL_COLUMN(board) = 0;
            }
        }
        count = 0;
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (board->pieces[row][col] != NULL && board->pieces[row][col]->frame == BARREL_UNDER_WAY)
                {
                    if (mini_obj_is_done(board->pieces[row][col]))
                    {
                        board->pieces[row][col]->frame = BARREL_AT_REST;
                        board->pieces[row][col]->sprite->priority.bits.prio0 = 3;
                    }
                    else
                    {
                        count++;
                    }
                }
            }
        }
        if (DEAL_ROW(board) >= BARREL_BOARD_SIZE && count == 0)
        {
            board->flags &= ~BARREL_BOARD_DEALING;
            DEAL_TIME(board) = DEAL_ROW(board) = DEAL_COLUMN(board) = 0;
            sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
        }
    }
    else if (board->flags & BARREL_BOARD_CLEARING)
    {
        if (board->flags & BARREL_BOARD_ROW)
        {
            result = 0;
            for (row = 0; row < BARREL_BOARD_SIZE; row++)
            {
                if (board->timers[BARREL_ROWS][row] == 0)
                    continue;
                for (col = 0; col < BARREL_BOARD_SIZE; col++)
                {
                    piece = board->pieces[row][col];
                    if (mini_obj_is_done(piece))
                    {
                        switch (piece->frame)
                        {
                        case BARREL_UNDER_WAY:
                            barrel_set_color(piece, board->values[row][col]);
                            piece->sprite->priority.bits.prio0 = 2;
                            mini_obj_set_pos(piece, BINK_THROW_X, 0, BINK_THROW_Y);
                            THROW_BARREL(piece, 0, row);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;
                        case BARREL_THROWN_IN:
                            piece->sprite->priority.bits.prio0 = 3;
                            mini_obj_move_to(piece, BARREL_X(col), 0, BARREL_Y(row), col * 16, MOVE_STEADY);
                            piece->frame = BARREL_AT_REST;
                            break;
                        }
                    }
                }
                if (--board->timers[BARREL_ROWS][row] == 0)
                    result = 2;
                grid_draw_cells(8, row * 2 + 5, 6, 1, (board->timers[BARREL_ROWS][row] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                play_sound(SE_BARREL_THROW, -1);
                bink_throws(board);
            }
            else if (result == 2)
            {
                board->flags &= ~BARREL_BOARD_MOVING;
                sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
                grid_draw_cells(8, 5, BARREL_BOARD_SIZE, BARREL_BOARD_SIZE, 0);
            }
            else if (board->bink->sprite->flags.bits.hold)
            {
                sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK_WAIT, 0, NULL, 0);
            }
        }
        else
        {
            result = 0;
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (board->timers[BARREL_COLUMNS][col] == 0)
                    continue;
                for (row = 0; row < BARREL_BOARD_SIZE; row++)
                {
                    piece = board->pieces[row][col];
                    if (mini_obj_is_done(piece))
                    {
                        switch (piece->frame)
                        {
                        case BARREL_UNDER_WAY:
                            barrel_set_color(piece, board->values[row][col]);
                            piece->sprite->priority.bits.prio0 = 2;
                            mini_obj_set_pos(piece, BINK_THROW_X, 0, BINK_THROW_Y);
                            THROW_BARREL(piece, col, 0);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;
                        case BARREL_THROWN_IN:
                            piece->sprite->priority.bits.prio0 = 3;
                            mini_obj_move_to(piece, BARREL_X(col), 0, BARREL_Y(row), row * 16, MOVE_STEADY);
                            piece->frame = BARREL_AT_REST;
                            break;
                        }
                    }
                }
                if (--board->timers[BARREL_COLUMNS][col] == 0)
                    result = 2;
                grid_draw_cells(col * 2 + 8, 5, 1, 6, (board->timers[BARREL_COLUMNS][col] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                play_sound(SE_BARREL_THROW, -1);
                bink_throws(board);
            }
            else if (result == 2)
            {
                board->flags &= ~BARREL_BOARD_MOVING;
                sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
                grid_draw_cells(8, 5, BARREL_BOARD_SIZE, BARREL_BOARD_SIZE, 0);
            }
            else if (board->bink->sprite->flags.bits.hold)
            {
                sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK_WAIT, 0, NULL, 0);
            }
        }
    }
    else if (board->flags & BARREL_BOARD_ROW)
    {
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            if (board->timers[BARREL_ROWS][row] != 0 && --board->timers[BARREL_ROWS][row] == 0)
            {
                if (board->flags & BARREL_BOARD_LEFT)
                    barrel_board_slide_left(board, row);
                else
                    barrel_board_slide_right(board, row);
                break;
            }
        }
    }
    else if (board->flags & BARREL_BOARD_COLUMN)
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (board->timers[BARREL_COLUMNS][col] != 0 && --board->timers[BARREL_COLUMNS][col] == 0)
            {
                if (board->flags & BARREL_BOARD_UP)
                    barrel_board_slide_up(board, col);
                else
                    barrel_board_slide_down(board, col);
                break;
            }
        }
    }

    if (!barrel_board_is_moving(board))
    {
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            if (board->pieces[row][0] == NULL)
                continue;
            kind = board->pieces[row][0]->kind;
            for (count = 1; count < BARREL_BOARD_SIZE; count++)
            {
                if (board->pieces[row][count] == NULL || board->pieces[row][count]->kind != kind)
                    goto row_checked;
            }
        row_checked:
            if (count == BARREL_BOARD_SIZE)
            {
                for (col = 0; col < BARREL_BOARD_SIZE; col++)
                {
                    board->pieces[row][col]->kind = BARREL_OBJ_COLOR5;
                    ROLL_BARREL(board->pieces[row][col]);
                    mini_obj_move_to(board->pieces[row][col], 0xA600, 0, BARREL_Y(row),
                                     (BARREL_BOARD_SIZE - col) * 16, MOVE_STEADY);
                    board->pieces[row][col]->frame = BARREL_UNDER_WAY;
                }
                board->timers[BARREL_ROWS][row] = 0x82;
                board->flags |= BARREL_BOARD_CLEARING | BARREL_BOARD_ROW;
                lines++;
                rowsCleared++;
                if (!(board->flags & BARREL_BOARD_NO_REFILL))
                    barrel_board_refill_row(board, row);
            }
        }
    }
    if (!barrel_board_is_moving(board))
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (board->pieces[0][col] == NULL)
                continue;
            kind = board->pieces[0][col]->kind;
            for (count = 1; count < BARREL_BOARD_SIZE; count++)
            {
                if (board->pieces[count][col] == NULL || board->pieces[count][col]->kind != kind)
                    goto col_checked;
            }
        col_checked:
            if (count == BARREL_BOARD_SIZE)
            {
                for (row = 0; row < BARREL_BOARD_SIZE; row++)
                {
                    board->pieces[row][col]->kind = BARREL_OBJ_COLOR5;
                    ROLL_BARREL(board->pieces[row][col]);
                    mini_obj_move_to(board->pieces[row][col], BARREL_X(col), 0, BARREL_BELOW_SCREEN_Y,
                                     (BARREL_BOARD_SIZE - row) * 16, MOVE_STEADY);
                    board->pieces[row][col]->frame = BARREL_UNDER_WAY;
                }
                board->timers[BARREL_COLUMNS][col] = 0x82;
                board->flags |= BARREL_BOARD_CLEARING | BARREL_BOARD_COLUMN;
                lines++;
                colsCleared++;
                if (!(board->flags & BARREL_BOARD_NO_REFILL))
                    barrel_board_refill_column(board, col);
            }
        }
    }

    switch (lines)
    {
    case 0:
        break;
    case 1:
        board->score += 1;
        break;
    case 2:
        board->score += 4;
        break;
    case 3:
        if (board->flags & BARREL_BOARD_SCORE_SHOWN)
            mini_obj_start_script(board->cheeringBink, gBarrelThreeLinesScript);
        board->score += 8;
        break;
    case 4:
        if (board->flags & BARREL_BOARD_SCORE_SHOWN)
            mini_obj_start_script(board->cheeringBink, gBarrelFourLinesScript);
        board->score += 16;
        break;
    }
    if (rowsCleared != 0)
        play_sound(SE_BARREL_ROW_CLEARED, -1);
    else if (colsCleared != 0)
        play_sound(SE_BARREL_COLUMN_CLEARED, -1);
    board->linesCleared += lines;
    if (board->flags & BARREL_BOARD_SCORE_SHOWN)
    {
        if (board->score > board->bestScore)
        {
            board->bestScore = board->score;
            board->flags |= BARREL_BOARD_NEW_BEST;
        }
        barrel_board_draw_scores(board);
    }
    mini_obj_run_script(board->cheeringBink);
}

extern const u8 gHeapTagBarrelRowMark[];
extern const u8 gHeapTagBarrelColumnMark[];

extern const u8 gBarrelMarioPushUpScript[];
extern const u8 gBarrelMarioPushDownScript[];
extern const u8 gBarrelLuigiPushLeftScript[];
extern const u8 gBarrelLuigiPushRightScript[];

/* Slides the pieces of a row left by one cell where there is room, with the sliding sound. */
void barrel_board_slide_left(struct BarrelBoard *board, s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = 1; col < BARREL_BOARD_SIZE; col++)
    {
        if (board->pieces[row][col - 1] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], BARREL_X(col - 1), 0, BARREL_Y(row), 8, MOVE_STEADY);
            board->pieces[row][col - 1] = board->pieces[row][col];
            board->pieces[row][col - 1]->depth = 6 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        barrel_board_start_sound(board);
        board->timers[BARREL_ROWS][row] = 8;
        board->flags |= BARREL_BOARD_ROW | BARREL_BOARD_LEFT;
    }
    else
    {
        barrel_board_stop_sound(board);
        board->timers[BARREL_ROWS][row] = 0;
        board->flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a row right by one cell where there is room, with the sliding sound. */
void barrel_board_slide_right(struct BarrelBoard *board, s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = BARREL_BOARD_SIZE - 2; col >= 0; col--)
    {
        if (board->pieces[row][col + 1] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], BARREL_X(col + 1), 0, BARREL_Y(row), 8, MOVE_STEADY);
            board->pieces[row][col + 1] = board->pieces[row][col];
            board->pieces[row][col + 1]->depth = 4 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        barrel_board_start_sound(board);
        board->timers[BARREL_ROWS][row] = 8;
        board->flags |= BARREL_BOARD_ROW | BARREL_BOARD_RIGHT;
    }
    else
    {
        barrel_board_stop_sound(board);
        board->timers[BARREL_ROWS][row] = 0;
        board->flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a column up by one cell where there is room, with the sliding sound. */
void barrel_board_slide_up(struct BarrelBoard *board, s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = 1; row < BARREL_BOARD_SIZE; row++)
    {
        if (board->pieces[row - 1][col] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], BARREL_X(col), 0, BARREL_Y(row - 1), 8, MOVE_STEADY);
            board->pieces[row - 1][col] = board->pieces[row][col];
            board->pieces[row - 1][col]->depth = 5 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        barrel_board_start_sound(board);
        board->timers[BARREL_COLUMNS][col] = 8;
        board->flags |= BARREL_BOARD_COLUMN | BARREL_BOARD_UP;
    }
    else
    {
        barrel_board_stop_sound(board);
        board->timers[BARREL_COLUMNS][col] = 0;
        board->flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a column down by one cell where there is room, with the sliding sound. */
void barrel_board_slide_down(struct BarrelBoard *board, s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = BARREL_BOARD_SIZE - 2; row >= 0; row--)
    {
        if (board->pieces[row + 1][col] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], BARREL_X(col), 0, BARREL_Y(row + 1), 8, MOVE_STEADY);
            board->pieces[row + 1][col] = board->pieces[row][col];
            board->pieces[row + 1][col]->depth = 5 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        barrel_board_start_sound(board);
        board->timers[BARREL_COLUMNS][col] = 8;
        board->flags |= BARREL_BOARD_COLUMN | BARREL_BOARD_DOWN;
    }
    else
    {
        barrel_board_stop_sound(board);
        board->timers[BARREL_COLUMNS][col] = 0;
        board->flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Draws the score (upper) and the best score (lower) on the HUD map, three digits each. */
void barrel_board_draw_scores(struct BarrelBoard *board)
{
    draw_hud_number(board->score, 2, 5);
    draw_hud_number(board->bestScore, 2, 15);
}

/* Shows the score and the best score with their labels. In German, Italian and Spanish the best score has a label
   of its own; in the others it is a word above the score's label. */
void barrel_board_show_scores(struct BarrelBoard *board)
{
    board->flags |= BARREL_BOARD_SCORE_SHOWN;
    switch (gSys.lang)
    {
    case LANG_GERMAN:
    case LANG_ITALIAN:
    case LANG_SPANISH:
        copy_map_tiles_4x2(HUD_MAP, 12, gBarrelLabelRows[gSys.lang], 0, 3);
        copy_map_tiles_4x2(HUD_MAP, 8, gBarrelLabelRows[gSys.lang], 0, 13);
        break;
    default:
        copy_map_tiles_4x2(HUD_MAP, 12, gBarrelLabelRows[gSys.lang], 0, 3);
        copy_map_tiles_4x2(HUD_MAP, 8, gBarrelLabelRows[gSys.lang], 0, 11);
        copy_map_tiles_4x2(HUD_MAP, 12, gBarrelLabelRows[gSys.lang], 0, 13);
        break;
    }
    barrel_board_draw_scores(board);
}

/* Takes the two scores and their labels off the HUD map. */
void barrel_board_hide_scores(struct BarrelBoard *board)
{
    board->flags &= ~BARREL_BOARD_SCORE_SHOWN;
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 3);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 11);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 13);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 2, 5);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 2, 15);
}

/* These gates are closed while a brother pushes his line. */
#define BARREL_GATE_MARIO 1
#define BARREL_GATE_LUIGI 2

#define MAY_SLIDE(bro) (((u8)(bro)->flags ^ BARREL_BRO_NO_SLIDE) & BARREL_BRO_NO_SLIDE)

#define WALK_TO_LINE(bro, x, y, direction)                   \
    mini_obj_move_to(&(bro)->base, x, 0, y, 8, MOVE_STEADY); \
    (bro)->base.anim = MINI_BRO_WALK;                        \
    (bro)->base.frame = direction;                           \
    mini_obj_run_script(&(bro)->base);                       \
    (bro)->moves++

/* One frame of Mario: LEFT and RIGHT walk to another column, UP and DOWN slide the column while A is held.
   An arrow at the column shows the slide while he pushes. */
void barrel_mario_step(struct BarrelBro *bro, struct BarrelBoard *board)
{
    mini_obj_keep_frame(&bro->base);
    mini_obj_run_script(&bro->base);
    if (script_gate_is_closed(BARREL_GATE_MARIO))
        copy_map_tiles_2x2(BOARD_MAP, 30, 2, bro->line * 2 + 8, 4);
    if (mini_obj_is_done(&bro->base) && !(board->flags & BARREL_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && MAY_SLIDE(bro))
        {
            bro->base.frame = MINI_BRO_DOWN;
            if (!board_is_moving(board))
            {
                if (gSys.keys[0].pressed & DPAD_UP)
                {
                    barrel_board_slide_up(board, bro->line);
                    copy_map_tiles_2x2(BOARD_MAP, 30, 4, bro->line * 2 + 8, 4);
                    mini_obj_start_script(&bro->base, gBarrelMarioPushUpScript);
                }
                else if (gSys.keys[0].pressed & DPAD_DOWN)
                {
                    barrel_board_slide_down(board, bro->line);
                    copy_map_tiles_2x2(BOARD_MAP, 30, 6, bro->line * 2 + 8, 4);
                    mini_obj_start_script(&bro->base, gBarrelMarioPushDownScript);
                }
            }
        }
        else if (!(bro->flags & BARREL_BRO_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_LEFT)
            {
                if (bro->line > 0)
                {
                    bro->line--;
                    WALK_TO_LINE(bro, BARREL_MARIO_X(bro->line), BARREL_MARIO_Y, MINI_BRO_LEFT);
                }
            }
            else if (gSys.keys[0].held & DPAD_RIGHT)
            {
                if (bro->line < BARREL_BOARD_SIZE - 1)
                {
                    bro->line++;
                    WALK_TO_LINE(bro, BARREL_MARIO_X(bro->line), BARREL_MARIO_Y, MINI_BRO_RIGHT);
                }
            }
            else
            {
                bro->base.frame = MINI_BRO_DOWN;
            }
        }
    }
    mini_obj_update_frame(&bro->base);
}

/* One frame of Luigi: UP and DOWN walk to another row, LEFT and RIGHT slide the row while A is held. An
   arrow at the row shows the slide while he pushes. */
void barrel_luigi_step(struct BarrelBro *bro, struct BarrelBoard *board)
{
    mini_obj_keep_frame(&bro->base);
    mini_obj_run_script(&bro->base);
    if (script_gate_is_closed(BARREL_GATE_LUIGI))
        copy_map_tiles_2x2(BOARD_MAP, 2, 20, 6, bro->line * 2 + 6);
    if (mini_obj_is_done(&bro->base) && !(board->flags & BARREL_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && MAY_SLIDE(bro))
        {
            bro->base.frame = MINI_BRO_RIGHT;
            if (!board_is_moving(board))
            {
                if (gSys.keys[0].pressed & DPAD_LEFT)
                {
                    barrel_board_slide_left(board, bro->line);
                    copy_map_tiles_2x2(BOARD_MAP, 4, 20, 6, bro->line * 2 + 6);
                    mini_obj_start_script(&bro->base, gBarrelLuigiPushLeftScript);
                }
                else if (gSys.keys[0].pressed & DPAD_RIGHT)
                {
                    barrel_board_slide_right(board, bro->line);
                    copy_map_tiles_2x2(BOARD_MAP, 6, 20, 6, bro->line * 2 + 6);
                    mini_obj_start_script(&bro->base, gBarrelLuigiPushRightScript);
                }
            }
        }
        else if (!(bro->flags & BARREL_BRO_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_UP)
            {
                if (bro->line > 0)
                {
                    bro->line--;
                    WALK_TO_LINE(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(bro->line), MINI_BRO_UP);
                }
            }
            else if (gSys.keys[0].held & DPAD_DOWN)
            {
                if (bro->line < BARREL_BOARD_SIZE - 1)
                {
                    bro->line++;
                    WALK_TO_LINE(bro, BARREL_LUIGI_X, BARREL_LUIGI_Y(bro->line), MINI_BRO_DOWN);
                }
            }
            else
            {
                bro->base.frame = MINI_BRO_RIGHT;
            }
        }
    }
    mini_obj_update_frame(&bro->base);
}

/* Makes the two bars that mark the cursors' row and column, hidden at first. */
struct BarrelMarks *barrel_marks_init(struct BarrelMarks *marks, struct MiniObjList *list)
{
    struct Sprite *sprite;

    mini_obj_init(&marks->base, BARREL_OBJ_MARKS);
    marks->base.vtable = gClassBarrelMarks;
    marks->row =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelRowMark, 0), BARREL_OBJ_ROW_MARK);
    mini_obj_list_append(list, marks->row);
    mini_obj_create_sprite(marks->row, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_ROW_MARK, 2);
    marks->row->pos.x = 0x6E00;
    sprite = marks->row->sprite;
    sprite->flags.bits.hold = 1;

    marks->column = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelColumnMark, 0),
                                  BARREL_OBJ_COLUMN_MARK);
    mini_obj_list_append(list, marks->column);
    mini_obj_create_sprite(marks->column, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_COLUMN_MARK, 2);
    marks->column->pos.z = 0x5C00;
    sprite = marks->column->sprite;
    sprite->flags.bits.hold = 1;

    barrel_marks_hide(marks);
    return marks;
}

/* Moves the bars to the cursors: x of the column, y of the row. They light up (animation 5) while A is
   held and the board isn't locked. */
void barrel_marks_step(struct BarrelMarks *marks, struct BarrelBoard *board, u32 x, u32 y)
{
    mini_obj_keep_frame(&marks->base);
    if ((gSys.keys[0].held & A_BUTTON) && !(board->flags & BARREL_BOARD_LOCKED))
        marks->base.anim = MARKS_PRESSED;
    else
        marks->base.anim = MARKS_IDLE;
    if (marks->base.prevAnim != marks->base.anim)
    {
        switch (marks->base.anim)
        {
        case MARKS_PRESSED:
            marks->row->sprite->flags.bits.hold = 0;
            marks->column->sprite->flags.bits.hold = 0;
            marks->row->sprite->flags.bits.mode = ANIM_LOOP;
            marks->column->sprite->flags.bits.mode = ANIM_LOOP;
            break;
        case MARKS_IDLE:
            marks->row->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            marks->column->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
    }
    marks->column->pos.x = x;
    marks->row->pos.z = y - 0x500;
}

extern const u8 gHeapTagBarrelObjs[];
extern const u8 gHeapTagBarrelWindow[];
extern const u8 gHeapTagBarrelDrawTask[];
extern const u8 gHeapTagBarrelMario[];
extern const u8 gHeapTagBarrelLuigi[];
extern const u8 gHeapTagBarrelMarks[];
extern const u8 gHeapTagBarrelClock[];
extern const u8 gHeapTagBarrelBoard[];
extern const u8 gBarrelTiles[];
extern const u8 gBarrelHudMap[];
extern const u8 gBarrelBoardMap[];
extern const u8 gBarrelCellTiles[];
extern const u8 gBarrelPalettesBright[];
extern const u8 gBarrelPalettes[];
extern const u8 gBarrelCellPalette[];
extern const u8 gBarrelCellPaletteBright[];

/* barrel_mario_init, barrel_luigi_init, barrel_clock_init and barrel_draw_task_init, inline */
static inline void bro_set_sprite(struct BarrelBro *bro, u32 spriteId)
{
    mini_obj_create_sprite(&bro->base, 0, spriteId, 1, 0, 3);
    mini_obj_set_records(&bro->base, gSpriteFrameBaseByMode);
    bro->base.frame = MINI_BRO_RIGHT;
    mini_obj_update_frame(&bro->base);
}

static inline struct BarrelBro *mario_init(struct BarrelBro *mario)
{
    mini_obj_init(&mario->base, BARREL_OBJ_MARIO);
    mario->base.vtable = gClassBarrelMario;
    bro_set_sprite(mario, SPRITE_MINI_MARIO);
    mario->base.pos.x = BARREL_MARIO_X(0);
    mario->base.pos.z = BARREL_MARIO_Y;
    mario->line = 0;
    mario->moves = 0;
    mario->flags = 0;
    return mario;
}

static inline struct BarrelBro *luigi_init(struct BarrelBro *luigi)
{
    mini_obj_init(&luigi->base, BARREL_OBJ_LUIGI);
    luigi->base.vtable = gClassBarrelLuigi;
    bro_set_sprite(luigi, SPRITE_MINI_LUIGI);
    luigi->base.pos.x = BARREL_LUIGI_X;
    luigi->base.pos.z = BARREL_LUIGI_Y(0);
    luigi->line = 0;
    luigi->moves = 0;
    luigi->flags = 0;
    return luigi;
}

static inline struct BarrelClock *clock_init(struct BarrelClock *clock)
{
    mini_obj_init(&clock->base, BARREL_OBJ_CLOCK);
    clock->base.vtable = gClassBarrelClock;
    barrel_clock_wind_up(clock);
    barrel_clock_hide(clock);
    return clock;
}

static inline struct MiniDrawTask *draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag)
{
    task_insert(&drawTask->task, prio, tag);
    drawTask->task.vtable = gClassBarrelDrawTask;
    drawTask->scrollY = 0;
    drawTask->scrollX = 0;
    return drawTask;
}

/* Makes the game: graphics, backgrounds and palettes, the text window, the two brothers, the bars,
   the clock and the board. On the first visit it greets the player and offers the tutorial first. */
struct BarrelGame *barrel_game_init(struct BarrelGame *game, u8 prio, const u8 *tag)
{
    u16 found;
    u32 zero;
    struct MiniDrawTask *task;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassBarrelGame;
    timer_init_default(&game->timer);
    script_gates_open_all();
    MINIGAME_FADE(&game->timer, FADE_FROM_BLACK, gHeapTagBarrelFade);
    game->flags = 0;
    if (game_flag_get(FLAG_BARREL_VISITED) == 0)
    {
        game_flag_set(FLAG_BARREL_VISITED, 1);
        game->flags |= BARREL_GAME_OFFER_TUTORIAL | BARREL_GAME_FIRST_TEXT;
    }
    if (game_flag_get(FLAG_BARREL_WON) != 0)
        game->flags |= BARREL_GAME_WON;
    // the brothers, their cheers and their other poses, then the barrels and Bink
    LOAD_SPRITE(0, SPRITE_MINI_MARIO);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &found, -1);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI);
    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &found, -1);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_YES);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_YES);
    LOAD_SPRITE(0, SPRITE_MINI_MARIO_NOD);
    LOAD_SPRITE(0, SPRITE_MINI_LUIGI_NOD);
    LOAD_SPRITE(4, SPRITE_BARREL_GAME);
    obj_palettes_load(4, SPRITE_BARREL_GAME, 0, 0, 0, &found, -1);

    game->objs = mini_obj_list_init(heap_new(sizeof(struct MiniObjList), 0, gHeapTagBarrelObjs, 0));
    game->window =
        dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagBarrelWindow, 0), 1, 2, 0x17, 0xE);
    dialog_set_sound(game->window, SE_BINK_TALK);
    // backgrounds: tiles at VRAM + 0 (BG2, BG3) and + 0x4000 (BG0), maps at + 0x7000 (BG2),
    // + 0x6800 (BG3) and + 0x7800 (BG0, cleared)
    vram_load_packed(gBarrelTiles, (void *)VRAM);
    vram_load_packed(gBarrelHudMap, HUD_MAP);
    vram_load_packed(gBarrelBoardMap, BOARD_MAP);
    vram_load_packed(gBarrelCellTiles, (void *)(VRAM + 0x4000));
    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gBarrelPalettesBright, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPaletteBright + 1, BG_PALETTE(15));
    }
    else
    {
        vram_load_packed(gBarrelPalettes, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPalette, BG_PALETTE(15));
    }
    zero = 0;
    cpu_set(&zero, CELL_MAP,
            CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x800 / 4); // fill 0x200 words
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(15);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(13);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON;

    task = draw_task_init(heap_new(sizeof(struct MiniDrawTask), 0, gHeapTagBarrelDrawTask, 0), 8,
                          gHeapTagBarrelDrawTask);
    game->drawTask = task;
    task->task.parent = &game->task;
    game->state = BARREL_GAME_START;
    game->step = BARREL_MENU_ASK;
    {
        struct MiniObjList *list = game->objs;
        struct BarrelBro *mario = mario_init(heap_new(sizeof(struct BarrelBro), 0, gHeapTagBarrelMario, 0));

        game->mario = mario;
        mini_obj_list_append(list, &mario->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct BarrelBro *luigi = luigi_init(heap_new(sizeof(struct BarrelBro), 0, gHeapTagBarrelLuigi, 0));

        game->luigi = luigi;
        mini_obj_list_append(list, &luigi->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct BarrelMarks *marks =
            barrel_marks_init(heap_new(sizeof(struct BarrelMarks), 0, gHeapTagBarrelMarks, 0), game->objs);
        game->marks = marks;
        mini_obj_list_append(list, &marks->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct BarrelClock *clock =
            clock_init(heap_new(sizeof(struct BarrelClock), 0, gHeapTagBarrelClock, 0));

        game->clock = clock;
        mini_obj_list_append(list, &clock->base);
    }
    game->view = scroller_init(heap_new(sizeof(struct Scroller), 0, gHeapTagBarrelView, 0), 0xD);
    game->board =
        barrel_board_init(heap_new(sizeof(struct BarrelBoard), 0, gHeapTagBarrelBoard, 0), game->objs);
    game->bestScore = BARREL_GAME_WIN_SCORE - 1;
    game_flag_set(FLAG_BARREL_NEW_BEST, 0);
    write_var(VAR_BARREL_BEST_SCORE, 0);
    game->board->bestScore = read_var(VAR_BARREL_RECORD);
    if (game->board->bestScore < BARREL_GAME_WIN_SCORE - 1)
        game->board->bestScore = BARREL_GAME_WIN_SCORE - 1;
    mini_obj_list_place_sprites(game->objs, 0, 0);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF; // upload every palette
    return game;
}

/* One frame of the game. */
void barrel_game_step(struct BarrelGame *game)
{
    rand_scaled(0, 2);
    switch (game->state)
    {
    case BARREL_GAME_START:
        gSys.palMask = -1; /* reload every palette */
        music_play(0, SONG_MINIGAME, -1);
        game->state = BARREL_GAME_FADE_IN;
        /* fall through */
    case BARREL_GAME_FADE_IN:
        if (timer_tick(&game->timer))
            game->state = BARREL_GAME_MENU;
        break;
    case BARREL_GAME_MENU:
        barrel_game_menu(game);
        break;
    case BARREL_GAME_TUTORIAL:
        barrel_game_tutorial(game);
        break;
    case BARREL_GAME_PLAY:
        barrel_game_play(game);
        break;
    case BARREL_GAME_PAUSED:
        barrel_game_paused(game);
        break;
    case BARREL_GAME_FADE_OUT:
        if (timer_tick(&game->timer))
            game->state = BARREL_GAME_EXIT;
        break;
    case BARREL_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        if (game == NULL)
            return;
        task_delete(&game->task);
        return;
    default:
        break;
    }
    scroller_apply(game->view);
}

extern const u8 gBarrelMarioPracticeScript[];
extern const u8 gBarrelLuigiPracticeScript[];

/* The menu before a game: a timed game, leave, practice or the tutorial. */
void barrel_game_menu(struct BarrelGame *game)
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    mini_obj_run_script(&game->mario->base);
    mini_obj_run_script(&game->luigi->base);
    bink = game->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    switch (game->step)
    {
    case BARREL_MENU_ASK:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;
        game->flags &= ~(BARREL_GAME_NO_CLOCK | BARREL_GAME_AFTER_MENU_TUTORIAL);
        if (game->flags & BARREL_GAME_FIRST_TEXT)
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_GREETING), spot.x, spot.y, flags);
            game->step = BARREL_MENU_GREETING;
            break;
        }
        if (game->flags & BARREL_GAME_WON)
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_ASK), spot.x, spot.y, flags);
        else
        {
            dialog_say(game->window, LANG_TEXT(TEXT_BARREL_FIRST_ASK), spot.x, spot.y, flags);
            if (game->flags & BARREL_GAME_OFFER_TUTORIAL)
            {
                game->flags &= ~BARREL_GAME_OFFER_TUTORIAL;
                game->window->startChoice = BARREL_ANSWER_PRACTICE;
                game->window->choice = BARREL_ANSWER_PRACTICE;
            }
        }
        game->step = BARREL_MENU_ANSWER;
        break;
    case BARREL_MENU_GREETING:
    {
        if (dialog_update(game->window) != 0)
            break;
        game->flags &= ~BARREL_GAME_FIRST_TEXT;
        game->step = BARREL_MENU_ASK;
        break;
    }
    case BARREL_MENU_ANSWER:
    {
        s32 res = dialog_update(game->window);

        switch (res)
        {
        case BARREL_ANSWER_PLAY:
        {
            struct BarrelClock *clock;

            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioToBoardScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiToBoardScript);
            game->step = BARREL_MENU_START;
            board_reset_score(game->board);
            barrel_board_show_scores(game->board);
            clock = game->clock;
            clock->seconds = BARREL_GAME_SECONDS;
            clock->frames = 1;
            if (clock->visible)
                barrel_clock_draw(clock);
            barrel_clock_draw(game->clock);
            break;
        }
        case BARREL_ANSWER_LEAVE:
        case DIALOG_CANCEL:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioNoScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiNoScript);
            game->step = BARREL_MENU_LEAVE;
            break;
        case BARREL_ANSWER_PRACTICE:
        {
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioPracticeScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiPracticeScript);
            game->flags |= BARREL_GAME_NO_CLOCK;
            game->step = BARREL_MENU_PRACTICE;
            board_reset_score(game->board);
            barrel_board_hide_scores(game->board);
            break;
        }
        case BARREL_ANSWER_TUTORIAL:
            dialog_close(game->window, 0);
            mini_obj_start_script(&game->mario->base, gBarrelMarioPracticeScript);
            mini_obj_start_script(&game->luigi->base, gBarrelLuigiPracticeScript);
            game->flags |= BARREL_GAME_AFTER_MENU_TUTORIAL;
            game->step = BARREL_MENU_TUTORIAL;
            barrel_board_hide_scores(game->board);
            break;
        }
        break;
    }
    case BARREL_MENU_PRACTICE:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_NO), spot.x, spot.y, flags);
        game->step = BARREL_MENU_START;
        break;
    case BARREL_MENU_TUTORIAL:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_RULES), spot.x, spot.y, flags);
        game->step = BARREL_MENU_START;
        break;
    case BARREL_MENU_START:
        if (dialog_update(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;
        dialog_close(game->window, 0);
        if (game->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            game->state = BARREL_GAME_TUTORIAL;
        else
            game->state = BARREL_GAME_PLAY;
        game->step = 0;
        break;
    case BARREL_MENU_LEAVE:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        dialog_say(game->window, LANG_TEXT(TEXT_BARREL_YES), spot.x, spot.y, flags);
        game->step = BARREL_MENU_GOODBYE;
        break;
    case BARREL_MENU_GOODBYE:
        if (dialog_update(game->window) != 0)
            break;
        dialog_close(game->window, 0);
        MINIGAME_FADE(&game->timer, FADE_TO_BLACK, gHeapTagBarrelFade);
        game->state = BARREL_GAME_FADE_OUT;
        break;
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    sprites_step_anims();
}
