/* "Barrel", Bink's game: the board of barrels, the bros who shift its rows and columns, the clock and the
 * marks. */

#include "global.h"
#include "gfx/sprite.h"
#include "math/vec3_lerp.h"
#include "minigame/barrel_board.h"
#include "minigame/barrel_game.h"
#include "minigame/bg_map.h"
#include "minigame/common.h"
#include "struct/mini_obj.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/sound.h"

extern const s16 gBarrelLabelRows[];

/* ==========================================================================
 * The clock
 * ========================================================================== */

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
extern const u8 gBarrelRefillEasy[];
extern const u8 gBarrelRefillMedium[];
extern const u8 gBarrelRefillHard[];

/* A value placed in the grid, with the random key it is shuffled by. */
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

/* ==========================================================================
 * Filling and emptying the board
 * ========================================================================== */

/* Makes the board: empty and locked, with Bink at its right. */
struct BarrelBoard *barrel_board_init(struct BarrelBoard *board, struct MiniObjList *list)
{
    s32 i;
    s32 j;

    board->bink =
        NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelBink, 0), BARREL_OBJ_BINK));
    mini_obj_list_append(list, board->bink);
    mini_obj_create_sprite(board->bink, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK, 2);
    mini_obj_set_pos(board->bink, CELLS(13), 0, PIXELS(76));
    board->bink->depth = 256;
    board->cheeringBink =
        mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelView, 0), BARREL_OBJ_CHEERING_BINK);

    mini_obj_list_append(list, board->cheeringBink);
    mini_obj_create_sprite(board->cheeringBink, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK_CHEER, 3);
    mini_obj_set_pos(board->cheeringBink, PIXELS(250), 0, CELLS(9));

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
            board->pieces[i][j] = NULL;
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        board->timers[BARREL_ROWS][i] = 0;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        board->timers[BARREL_COLUMNS][i] = 0;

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
    if (board->linesCleared < 16)
        return 1;
    return 2;
}

/* Fills the board from a table, with `shuffle` in random order. With throwIn Bink then throws the pieces in
 * one by one, otherwise only the values for the next pieces change. */
void barrel_board_deal(struct BarrelBoard *board, const u8 *src, u8 shuffle, u8 throwIn)
{
    struct BarrelDraw cells[BARREL_CELLS];
    struct BarrelDraw swap;
    s32 i;
    s32 j;

    if (throwIn)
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
            cells[i * BARREL_BOARD_SIZE + j].key = rand_between(0, 60000);
        }
    }

    if (shuffle)
    {
        SHUFFLE_DRAWS(cells, BARREL_CELLS, i, j, swap);
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
            board->values[i][j] = cells[i * BARREL_BOARD_SIZE + j].value;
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
            {
                mini_obj_move_to(board->pieces[row][col], BARREL_X(col), 0, BARREL_BELOW_SCREEN_Y,
                                 (BARREL_BOARD_SIZE - row) * 16, MOVE_STEADY);
            }
        }
    }

    DEAL_TIME(board) = 1;
}

/*
 * Deals new barrels to one row: the six values of the level (the hard ones take turns: linesDealt), shuffled
 * by sorting them by random keys.
 */
void barrel_board_refill_row(struct BarrelBoard *board, s32 row)
{
    struct BarrelDraw cells[BARREL_BOARD_SIZE];
    struct BarrelDraw swap;
    s32 i;
    s32 j;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        cells[i].key = rand_between(0, 60000);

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
        cells[i].key = rand_between(0, 60000);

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

/* Draws a w x h block of grid cells (2x2 tiles each, palette 15) on the BG map, starting at
 * map tile (mx, my). Callers pass map coordinates so constants reach the unrolled loops. */
static inline void grid_draw_cells(s32 mx, s32 my, s32 w, s32 h, s32 tile)
{
    u16 tl = tile | TILEMAP_PALETTE(15);
    u16 tr = (tile + 1) | TILEMAP_PALETTE(15);
    u16 bl = (tile + 12) | TILEMAP_PALETTE(15);
    u16 br = (tile + 13) | TILEMAP_PALETTE(15);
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

/* Gives a piece the look of grid value `value` (1-5). */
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

/* mini_obj_jump_to for a call whose last two arguments are constants (struct/stack_arg.h) */
#define JUMP_TO(obj, x, y, z, height, frames, eased, oneWay)                                            \
    (((void (*)(struct MiniObj *, u32, u32, u32, u32, u32, BoolSlotArg, BoolSlotArg))mini_obj_jump_to)( \
        obj, x, y, z, height, frames, (u8)(eased), (u8)(oneWay)))

/* Bink's throw ends in a cell */
#define THROW_BARREL(piece, column, row) \
    JUMP_TO(piece, BARREL_X(column), 0, BARREL_Y(row), -32, 32, false, false)

#define ROLL_BARREL(piece)                                              \
    do                                                                  \
    {                                                                   \
        sprite_set_anim((piece)->sprite, BARREL_ANIM_ROLL, 0, NULL, 0); \
    } while (0)

static inline void bink_throws(struct BarrelBoard *board)
{
    sprite_set_anim(board->bink->sprite, BARREL_ANIM_BINK_THROW, 0, NULL, 0);
    board->bink->sprite->flags.mode = ANIM_HOLD_LAST;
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
        if (DEAL_ROW(board) < BARREL_BOARD_SIZE && ++DEAL_TIME(board) >= 16)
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
                        board->pieces[row][col]->sprite->priority.prio0 = 3;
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

                            piece->sprite->priority.prio0 = 2;
                            mini_obj_set_pos(piece, BINK_THROW_X, 0, BINK_THROW_Y);
                            THROW_BARREL(piece, 0, row);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;

                        case BARREL_THROWN_IN:
                            piece->sprite->priority.prio0 = 3;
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
            else if (board->bink->sprite->flags.hold)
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
                            piece->sprite->priority.prio0 = 2;
                            mini_obj_set_pos(piece, BINK_THROW_X, 0, BINK_THROW_Y);
                            THROW_BARREL(piece, col, 0);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;

                        case BARREL_THROWN_IN:
                            piece->sprite->priority.prio0 = 3;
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
            else if (board->bink->sprite->flags.hold)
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
            for (count = 1; count < BARREL_BOARD_SIZE;)
            {
                if (board->pieces[row][count] != NULL && board->pieces[row][count]->kind == kind)
                    count++;
                else
                    break;
            }

            if (count == BARREL_BOARD_SIZE)
            {
                for (col = 0; col < BARREL_BOARD_SIZE; col++)
                {
                    board->pieces[row][col]->kind = BARREL_OBJ_COLOR5;
                    ROLL_BARREL(board->pieces[row][col]);
                    mini_obj_move_to(board->pieces[row][col], PIXELS(166), 0, BARREL_Y(row),
                                     (BARREL_BOARD_SIZE - col) * 16, MOVE_STEADY);
                    board->pieces[row][col]->frame = BARREL_UNDER_WAY;
                }

                board->timers[BARREL_ROWS][row] = 130;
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
            for (count = 1; count < BARREL_BOARD_SIZE;)
            {
                if (board->pieces[count][col] != NULL && board->pieces[count][col]->kind == kind)
                    count++;
                else
                    break;
            }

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

                board->timers[BARREL_COLUMNS][col] = 130;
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

/* ==========================================================================
 * Sliding rows and columns
 * ========================================================================== */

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

/* ==========================================================================
 * The scores
 * ========================================================================== */

/* Draws the score (upper) and the best score (lower) on the HUD map, three digits each. */
void barrel_board_draw_scores(struct BarrelBoard *board)
{
    draw_hud_number(board->score, 2, 5);
    draw_hud_number(board->bestScore, 2, 15);
}

/* Shows the score and the best score with their labels. In German, Italian and Spanish the best score has a
 * label of its own; in the others it is a word above the score's label. */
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

/* ==========================================================================
 * Mario and Luigi
 * ========================================================================== */

/* These gates are closed while a brother pushes his line. */
#define BARREL_GATE_MARIO 1
#define BARREL_GATE_LUIGI 2

static inline bool bro_may_slide(struct BarrelBro *bro)
{
    return !(bro->flags & BARREL_BRO_NO_SLIDE);
}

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
        if ((gSys.keys[0].held & A_BUTTON) && bro_may_slide(bro))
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
        if ((gSys.keys[0].held & A_BUTTON) && bro_may_slide(bro))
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

/* ==========================================================================
 * The marks of the cursors
 * ========================================================================== */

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
    marks->row->pos.x = PIXELS(110);
    sprite = marks->row->sprite;
    sprite->flags.hold = 1;

    marks->column = NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBarrelColumnMark, 0),
                                      BARREL_OBJ_COLUMN_MARK));
    mini_obj_list_append(list, marks->column);
    mini_obj_create_sprite(marks->column, 4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_COLUMN_MARK, 2);
    marks->column->pos.z = PIXELS(92);
    sprite = marks->column->sprite;
    sprite->flags.hold = 1;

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
            marks->row->sprite->flags.hold = 0;
            marks->column->sprite->flags.hold = 0;
            marks->row->sprite->flags.mode = ANIM_LOOP;
            marks->column->sprite->flags.mode = ANIM_LOOP;
            break;

        case MARKS_IDLE:
            marks->row->sprite->flags.mode = ANIM_HOLD_LAST;
            marks->column->sprite->flags.mode = ANIM_HOLD_LAST;
            break;
        }
    }

    marks->column->pos.x = x;
    marks->row->pos.z = y - PIXELS(5);
}
