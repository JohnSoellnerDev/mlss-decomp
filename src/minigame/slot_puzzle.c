/* Slot puzzle minigame: the 6x6 grid of sliding tiles, its HUD counters, cursor and bonus phase
 * objects. */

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
#include "globals.h"
#include "struct/task.h"
#include "struct/sprite.h"

extern const s16 gLanguageRowOffsets[];

/* The BG map with the board and the marks of the two cursors; off screen it has the arrows for the marks. */
#define BOARD_MAP ((u16 *)(VRAM + 0x6800))

/* The BG map with the scores and the clock. Off screen it has the labels in each language (4x2 tiles at row
 * gLanguageRowOffsets[lang]) and the digits 0 to 9 (1x2 tiles, from (16, 20) on). */
#define HUD_MAP ((u16 *)(VRAM + 0x7000))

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

extern const u8 gHeapTagHudCounterA[];
extern const u8 gHeapTagHudCounterB[];
extern const u8 gRowFillValuesLow[];
extern const u8 gRowFillValuesMid[];
extern const u8 gRowFillValuesCycle[];
void mini_obj_move_to(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);

// A value placed in the grid, with the random key it is shuffled by.
struct FillEntry
{
    u16 value;
    u16 key;
};

/* Draws the clock's seconds (0-999) with its label on the BG map, and marks it as visible. */
void obj_draw_counter(struct SlotClock *clock)
{
    clock->visible = 1;
    copy_map_tiles_4x2(HUD_MAP, 0, gLanguageRowOffsets[gSys.lang], 23, 0);
    draw_hud_number(clock->seconds, 25, 2);
}

/* Takes the clock off the BG map again: copies blank cells over its label and digits. */
void obj_restore_counter_tiles(struct SlotClock *clock)
{
    clock->visible = 0;
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 23, 0);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 25, 2);
}

/* Makes the board: empty and locked, with the dealer at its right. */
struct SlotBoard *obj_create_hud_counter(struct SlotBoard *board, struct MiniObjList *list)
{
    s32 i;
    s32 j;
    u16 *scalePtr;
    s32 scale;

    board->dealer = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagHudCounterA, 0), 2);
    mini_obj_list_append(list, board->dealer);
    mini_obj_create_sprite(board->dealer, 4, 0x5009, 0, 5, 2);
    mini_obj_set_pos(board->dealer, 0xD000, 0, 0x4C00);
    scalePtr = &board->dealer->depth;
    scale = 0x100;
    *scalePtr = scale;
    board->cheer = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagHudCounterB, 0), 3);
    mini_obj_list_append(list, board->cheer);
    mini_obj_create_sprite(board->cheer, 4, 0x5009, 0, 8, 3);
    mini_obj_set_pos(board->cheer, 0xFA00, 0, 0x9000);
    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < 6; j++)
        {
            board->pieces[i][j] = NULL;
        }
    }
    for (i = 0; i < 6; i++)
    {
        board->timers[SLOT_ROWS][i] = 0;
    }
    for (i = 0; i < 6; i++)
    {
        board->timers[SLOT_COLUMNS][i] = 0;
    }
    board->flags = SLOT_BOARD_LOCKED;
    board->bestScore = 0;
    board->score = 0;
    board->linesCleared = 0;
    board->linesDealt = 0;
    board->soundOn = 0;
    return board;
}

// Fills the 6x6 grid of a board from a 36-byte table. Each cell gets a random key; with
// shuffle set the cells are sorted by key, so the table's values land in random order.
// With reset set, the board's flags and column timers are cleared first.
void obj_build_jitter_table(struct SlotBoard *board, const u8 *src, u8 shuffle, u8 reset)
{
    struct FillEntry cells[36];
    struct FillEntry swap;
    s32 i;
    s32 j;

    if (reset)
    {
        board->flags |= SLOT_BOARD_DEALING;
        board->flags &= ~(SLOT_BOARD_MOVING | SLOT_BOARD_NEW_BEST);
        board->timers[SLOT_COLUMNS][0] = 0;
        board->timers[SLOT_COLUMNS][1] = 0;
        board->timers[SLOT_COLUMNS][2] = 0;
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
            board->values[i][j] = cells[i * 6 + j].value;
        }
    }
}

/* Empties the board: every piece falls out at the bottom, the lowest row first. */
void obj_setup_slots_6x3(struct SlotBoard *board)
{
    s32 row;
    s32 col;

    board->flags |= SLOT_BOARD_EMPTYING;
    board->flags &= ~(SLOT_BOARD_MOVING | SLOT_BOARD_NEW_BEST);
    for (row = 0; row < 6; row++)
    {
        for (col = 0; col < 6; col++)
        {
            if (board->pieces[row][col] != NULL)
                mini_obj_move_to(board->pieces[row][col], 0x4600 + col * 0x1000, 0, 0x9A00, (6 - row) * 16,
                                 (u8)0);
        }
    }
    board->timers[SLOT_COLUMNS][0] = 1;
}

/*
 * Refills one row of the board: each cell gets a random key and a value picked by level
 * (levels 0-7 use the low table, 8-15 the mid table, above that a table that rotates with
 * fillCount). The cells are then sorted by key, which shuffles them, and written into the row.
 */
void obj_fill_row_shuffled(struct SlotBoard *board, s32 row)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (board->linesCleared <= 7)
            tier = 0;
        else if (board->linesCleared <= 15)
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
            j = (board->linesDealt + i) & 7;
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
        board->values[row][i] = cells[i].value;
    board->linesDealt++;
}

/* Fills column col of the grid with six values, the column version of obj_fill_row_shuffled: the
 * value set depends on the level (low, mid, or cycling through gRowFillValuesCycle by fillCount).
 * The values are shuffled by random keys, then written down the column, and fillCount advances. */
void obj_fill_col_shuffled(struct SlotBoard *board, s32 col)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (board->linesCleared <= 7)
            tier = 0;
        else if (board->linesCleared <= 15)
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
            j = (board->linesDealt + i) & 7;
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
            u16 *p = (u16 *)(0x06007800 + (my + i * 2) * 64 + (mx + j * 2) * 2);

            p[0] = tl;
            p[1] = tr;
            p[32] = bl;
            p[33] = br;
        }
    }
}

// Gives a piece the look of grid value `value` (1-5).
static inline void piece_set_value(struct MiniObj *piece, u8 value)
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
        sprite_set_anim(piece->sprite, value - 1, 0, 0, 0);
    }
}

/* Starts a piece's clear animation. */
#define START_CLEAR_ANIM(piece)                       \
    do                                                \
    {                                                 \
        sprite_set_anim((piece)->sprite, 4, 0, 0, 0); \
    } while (0)

void mini_obj_jump_to(struct MiniObj *obj, u32 x, u32 z, u32 y, s32 dist, s32 target, SlotFlagArg flag,
                      SlotFlagArg useRam);
extern const u8 gHeapTagSpawnChild[];
extern const u8 gCounterScriptStage3[];
extern const u8 gCounterScriptStage4[];

/* One frame of the board: moves its pieces and goes on with what is under way (emptying, dealing, clearing
   lines, sliding). Then clears each row and column of six equal pieces and counts the score: 1, 4, 8 and
   16 points for one to four lines at once. */
void owner_update_children(struct SlotBoard *board, struct MiniObjList *list)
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
    for (row = 0; row < 6; row++)
    {
        for (col = 0; col < 6; col++)
        {
            if (board->pieces[row][col] != NULL)
                mini_obj_run_script(board->pieces[row][col]);
        }
    }

    if (board->flags & SLOT_BOARD_EMPTYING)
    {
        for (row = 0, count = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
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
            board->timers[SLOT_COLUMNS][0] = 0;
            board->flags &= ~SLOT_BOARD_EMPTYING;
        }
    }
    else if (board->flags & SLOT_BOARD_DEALING)
    {
        if (board->timers[SLOT_COLUMNS][1] <= 5 && ++board->timers[SLOT_COLUMNS][0] > 15)
        {
            row = board->timers[SLOT_COLUMNS][1];
            col = board->timers[SLOT_COLUMNS][2];
            if (board->values[row][col] != 0)
            {
                struct MiniObj *child =
                    mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagSpawnChild, 0), 0);

                mini_obj_list_append(list, child);
                mini_obj_create_sprite(child, 4, 0x5009, 0, 0, 2);
                mini_obj_set_pos(child, 0xC800, 0, 0x3400);
                mini_obj_jump_to(child, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0,
                                 (u8)0);
                child->depth = 5 - col;
                child->frame = 1;
                piece_set_value(child, board->values[row][col]);
                board->pieces[row][col] = child;
                sprite_set_anim(board->dealer->sprite, 6, 0, NULL, 0);
                board->dealer->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            if (++board->timers[SLOT_COLUMNS][2] > 5)
            {
                play_sound(0xA7, -1);
                board->timers[SLOT_COLUMNS][0] = 0;
                board->timers[SLOT_COLUMNS][1]++;
                board->timers[SLOT_COLUMNS][2] = 0;
            }
        }
        count = 0;
        for (row = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
            {
                if (board->pieces[row][col] != NULL && board->pieces[row][col]->frame == 1)
                {
                    if (mini_obj_is_done(board->pieces[row][col]))
                    {
                        board->pieces[row][col]->frame = 0;
                        board->pieces[row][col]->sprite->priority.bits.prio0 = 3;
                    }
                    else
                    {
                        count++;
                    }
                }
            }
        }
        if (board->timers[SLOT_COLUMNS][1] > 5 && count == 0)
        {
            board->flags &= ~SLOT_BOARD_DEALING;
            board->timers[SLOT_COLUMNS][0] = board->timers[SLOT_COLUMNS][1] = board->timers[SLOT_COLUMNS][2] =
                0;
            sprite_set_anim(board->dealer->sprite, 5, 0, NULL, 0);
        }
    }
    else if (board->flags & SLOT_BOARD_CLEARING)
    {
        if (board->flags & SLOT_BOARD_ROW)
        {
            result = 0;
            for (row = 0; row < 6; row++)
            {
                if (board->timers[SLOT_ROWS][row] == 0)
                    continue;
                for (col = 0; col < 6; col++)
                {
                    piece = board->pieces[row][col];
                    if (mini_obj_is_done(piece))
                    {
                        switch (piece->frame)
                        {
                        case 1:
                            piece_set_value(piece, board->values[row][col]);
                            piece->sprite->priority.bits.prio0 = 2;
                            mini_obj_set_pos(piece, 0xC800, 0, 0x3400);
                            mini_obj_jump_to(piece, 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0,
                                             (u8)0);
                            piece->depth = 5 - col;
                            piece->frame = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->priority.bits.prio0 = 3;
                            mini_obj_move_to(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, col * 16,
                                             (u8)0);
                            piece->frame = 0;
                            break;
                        }
                    }
                }
                if (--board->timers[SLOT_ROWS][row] == 0)
                    result = 2;
                grid_draw_cells(8, row * 2 + 5, 6, 1, (board->timers[SLOT_ROWS][row] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                play_sound(0xA7, -1);
                sprite_set_anim(board->dealer->sprite, 6, 0, NULL, 0);
                board->dealer->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            else if (result == 2)
            {
                board->flags &= ~SLOT_BOARD_MOVING;
                sprite_set_anim(board->dealer->sprite, 5, 0, NULL, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (board->dealer->sprite->flags.bits.hold)
            {
                sprite_set_anim(board->dealer->sprite, 7, 0, NULL, 0);
            }
        }
        else
        {
            result = 0;
            for (col = 0; col < 6; col++)
            {
                if (board->timers[SLOT_COLUMNS][col] == 0)
                    continue;
                for (row = 0; row < 6; row++)
                {
                    piece = board->pieces[row][col];
                    if (mini_obj_is_done(piece))
                    {
                        switch (piece->frame)
                        {
                        case 1:
                            piece_set_value(piece, board->values[row][col]);
                            piece->sprite->priority.bits.prio0 = 2;
                            mini_obj_set_pos(piece, 0xC800, 0, 0x3400);
                            mini_obj_jump_to(piece, col * 0x1000 + 0x4600, 0, 0x3A00, -0x20, 0x20, (u8)0,
                                             (u8)0);
                            piece->depth = 5 - col;
                            piece->frame = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->priority.bits.prio0 = 3;
                            mini_obj_move_to(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, row * 16,
                                             (u8)0);
                            piece->frame = 0;
                            break;
                        }
                    }
                }
                if (--board->timers[SLOT_COLUMNS][col] == 0)
                    result = 2;
                grid_draw_cells(col * 2 + 8, 5, 1, 6, (board->timers[SLOT_COLUMNS][col] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                play_sound(0xA7, -1);
                sprite_set_anim(board->dealer->sprite, 6, 0, NULL, 0);
                board->dealer->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            else if (result == 2)
            {
                board->flags &= ~SLOT_BOARD_MOVING;
                sprite_set_anim(board->dealer->sprite, 5, 0, NULL, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (board->dealer->sprite->flags.bits.hold)
            {
                sprite_set_anim(board->dealer->sprite, 7, 0, NULL, 0);
            }
        }
    }
    else if (board->flags & SLOT_BOARD_ROW)
    {
        for (row = 0; row < 6; row++)
        {
            if (board->timers[SLOT_ROWS][row] != 0 && --board->timers[SLOT_ROWS][row] == 0)
            {
                if (board->flags & SLOT_BOARD_LEFT)
                    obj_setup_row_slots_a(board, row);
                else
                    obj_setup_row_slots_b(board, row);
                break;
            }
        }
    }
    else if (board->flags & SLOT_BOARD_COLUMN)
    {
        for (col = 0; col < 6; col++)
        {
            if (board->timers[SLOT_COLUMNS][col] != 0 && --board->timers[SLOT_COLUMNS][col] == 0)
            {
                if (board->flags & SLOT_BOARD_UP)
                    obj_setup_row_slots_c(board, col);
                else
                    obj_fill_slot_group(board, col);
                break;
            }
        }
    }

    if (!owner_has_children(board))
    {
        for (row = 0; row < 6; row++)
        {
            if (board->pieces[row][0] == NULL)
                continue;
            kind = board->pieces[row][0]->kind;
            for (count = 1; count < 6; count++)
            {
                if (board->pieces[row][count] == NULL || board->pieces[row][count]->kind != kind)
                    goto row_checked;
            }
        row_checked:
            if (count == 6)
            {
                for (col = 0; col < 6; col++)
                {
                    board->pieces[row][col]->kind = 8;
                    START_CLEAR_ANIM(board->pieces[row][col]);
                    mini_obj_move_to(board->pieces[row][col], 0xA600, 0, row * 0x1000 + 0x3A00,
                                     (6 - col) * 16, (u8)0);
                    board->pieces[row][col]->frame = 1;
                }
                board->timers[SLOT_ROWS][row] = 0x82;
                board->flags |= SLOT_BOARD_CLEARING | SLOT_BOARD_ROW;
                lines++;
                rowsCleared++;
                if (!(board->flags & SLOT_BOARD_NO_REFILL))
                    obj_fill_row_shuffled(board, row);
            }
        }
    }
    if (!owner_has_children(board))
    {
        for (col = 0; col < 6; col++)
        {
            if (board->pieces[0][col] == NULL)
                continue;
            kind = board->pieces[0][col]->kind;
            for (count = 1; count < 6; count++)
            {
                if (board->pieces[count][col] == NULL || board->pieces[count][col]->kind != kind)
                    goto col_checked;
            }
        col_checked:
            if (count == 6)
            {
                for (row = 0; row < 6; row++)
                {
                    board->pieces[row][col]->kind = 8;
                    START_CLEAR_ANIM(board->pieces[row][col]);
                    mini_obj_move_to(board->pieces[row][col], col * 0x1000 + 0x4600, 0, 0x9A00,
                                     (6 - row) * 16, (u8)0);
                    board->pieces[row][col]->frame = 1;
                }
                board->timers[SLOT_COLUMNS][col] = 0x82;
                board->flags |= SLOT_BOARD_CLEARING | SLOT_BOARD_COLUMN;
                lines++;
                colsCleared++;
                if (!(board->flags & SLOT_BOARD_NO_REFILL))
                    obj_fill_col_shuffled(board, col);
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
        if (board->flags & SLOT_BOARD_SCORE_SHOWN)
            mini_obj_start_script(board->cheer, gCounterScriptStage3);
        board->score += 8;
        break;
    case 4:
        if (board->flags & SLOT_BOARD_SCORE_SHOWN)
            mini_obj_start_script(board->cheer, gCounterScriptStage4);
        board->score += 16;
        break;
    }
    if (rowsCleared != 0)
        play_sound(0x7A, -1);
    else if (colsCleared != 0)
        play_sound(0x7B, -1);
    board->linesCleared += lines;
    if (board->flags & SLOT_BOARD_SCORE_SHOWN)
    {
        if (board->score > board->bestScore)
        {
            board->bestScore = board->score;
            board->flags |= SLOT_BOARD_NEW_BEST;
        }
        draw_two_numbers(board);
    }
    mini_obj_run_script(board->cheer);
}

extern const u8 gHeapTagSpritePair0[];
extern const u8 gHeapTagSpritePair1[];

extern const u8 gSlotHudUpScript[];
extern const u8 gSlotHudDownScript[];
extern const u8 gSlotHudLeftScript[];
extern const u8 gSlotHudRightScript[];

/* Whether a line is still moving. */
static inline u8 slots_in_use(struct SlotBoard *board)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if (board->timers[0][i] != 0)
            return TRUE;
    }
    return FALSE;
}

/* Slides the pieces of a row left by one cell where there is room, with the sliding sound. */
void obj_setup_row_slots_a(struct SlotBoard *board, s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = 1; col < SLOT_BOARD_SIZE; col++)
    {
        if (board->pieces[row][col - 1] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], (col << 12) + 0x3600, 0, (row << 12) + 0x3A00, 8,
                             (u8)0);
            board->pieces[row][col - 1] = board->pieces[row][col];
            board->pieces[row][col - 1]->depth = 6 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        obj_claim_slot_97(board);
        board->timers[SLOT_ROWS][row] = 8;
        board->flags |= SLOT_BOARD_ROW | SLOT_BOARD_LEFT;
    }
    else
    {
        obj_release_slot_97(board);
        board->timers[SLOT_ROWS][row] = 0;
        board->flags &= ~SLOT_BOARD_MOVING;
    }
}

/* Slides the pieces of a row right by one cell where there is room, with the sliding sound. */
void obj_setup_row_slots_b(struct SlotBoard *board, s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = 4; col >= 0; col--)
    {
        if (board->pieces[row][col + 1] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], (col << 12) + 0x5600, 0, (row << 12) + 0x3A00, 8,
                             (u8)0);
            board->pieces[row][col + 1] = board->pieces[row][col];
            board->pieces[row][col + 1]->depth = 4 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        obj_claim_slot_97(board);
        board->timers[SLOT_ROWS][row] = 8;
        board->flags |= SLOT_BOARD_ROW | SLOT_BOARD_RIGHT;
    }
    else
    {
        obj_release_slot_97(board);
        board->timers[SLOT_ROWS][row] = 0;
        board->flags &= ~SLOT_BOARD_MOVING;
    }
}

/* Slides the pieces of a column up by one cell where there is room, with the sliding sound. */
void obj_setup_row_slots_c(struct SlotBoard *board, s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = 1; row < SLOT_BOARD_SIZE; row++)
    {
        if (board->pieces[row - 1][col] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], (col << 12) + 0x4600, 0, (row << 12) + 0x2A00, 8,
                             (u8)0);
            board->pieces[row - 1][col] = board->pieces[row][col];
            board->pieces[row - 1][col]->depth = 5 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        obj_claim_slot_97(board);
        board->timers[SLOT_COLUMNS][col] = 8;
        board->flags |= SLOT_BOARD_COLUMN | SLOT_BOARD_UP;
    }
    else
    {
        obj_release_slot_97(board);
        board->timers[SLOT_COLUMNS][col] = 0;
        board->flags &= ~SLOT_BOARD_MOVING;
    }
}

/* Slides the pieces of a column down by one cell where there is room, with the sliding sound. */
void obj_fill_slot_group(struct SlotBoard *board, s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = 4; row >= 0; row--)
    {
        if (board->pieces[row + 1][col] == NULL && board->pieces[row][col] != NULL)
        {
            mini_obj_move_to(board->pieces[row][col], (col << 12) + 0x4600, 0, (row << 12) + 0x4A00, 8,
                             (u8)0);
            board->pieces[row + 1][col] = board->pieces[row][col];
            board->pieces[row + 1][col]->depth = 5 - col;
            board->pieces[row][col] = NULL;
            moved++;
        }
    }
    if (moved != 0)
    {
        obj_claim_slot_97(board);
        board->timers[SLOT_COLUMNS][col] = 8;
        board->flags |= SLOT_BOARD_COLUMN | SLOT_BOARD_DOWN;
    }
    else
    {
        obj_release_slot_97(board);
        board->timers[SLOT_COLUMNS][col] = 0;
        board->flags &= ~SLOT_BOARD_MOVING;
    }
}

/* Draws the score (upper) and the best score (lower) on the HUD map, three digits each. */
void draw_two_numbers(struct SlotBoard *board)
{
    draw_hud_number(board->score, 2, 5);
    draw_hud_number(board->bestScore, 2, 15);
}

/* Shows the score and the best score with their labels. In the languages 2 to 4 the best score has a label
   of its own; in the others it is a word above the score's label. */
void hud_update_tiles(struct SlotBoard *board)
{
    board->flags |= SLOT_BOARD_SCORE_SHOWN;
    switch (gSys.lang)
    {
    case 2:
    case 3:
    case 4:
        copy_map_tiles_4x2(HUD_MAP, 12, gLanguageRowOffsets[gSys.lang], 0, 3);
        copy_map_tiles_4x2(HUD_MAP, 8, gLanguageRowOffsets[gSys.lang], 0, 13);
        break;
    default:
        copy_map_tiles_4x2(HUD_MAP, 12, gLanguageRowOffsets[gSys.lang], 0, 3);
        copy_map_tiles_4x2(HUD_MAP, 8, gLanguageRowOffsets[gSys.lang], 0, 11);
        copy_map_tiles_4x2(HUD_MAP, 12, gLanguageRowOffsets[gSys.lang], 0, 13);
        break;
    }
    draw_two_numbers(board);
}

/* Takes the two scores and their labels off the HUD map. */
void obj_reset_hud_tiles(struct SlotBoard *board)
{
    board->flags &= ~SLOT_BOARD_SCORE_SHOWN;
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 3);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 11);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 0, 13);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 2, 5);
    copy_map_tiles_4x2(HUD_MAP, 6, 0, 2, 15);
}

/* One frame of Mario: LEFT and RIGHT walk to another column, UP and DOWN slide the column while A is held.
   An arrow at the column shows the slide until gate flag 1. */
void obj_update_slot(struct SlotCursor *cursor, struct SlotBoard *board)
{
    mini_obj_keep_frame(&cursor->base);
    mini_obj_run_script(&cursor->base);
    if (script_gate_is_closed(1))
        copy_map_tiles_2x2(BOARD_MAP, 30, 2, cursor->line * 2 + 8, 4);
    if (mini_obj_is_done(&cursor->base) && !(board->flags & SLOT_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && (((u8)cursor->flags ^ 1) & 1))
        {
            cursor->base.frame = 4;
            if (!slots_in_use(board))
            {
                if (gSys.keys[0].pressed & DPAD_UP)
                {
                    obj_setup_row_slots_c(board, cursor->line);
                    copy_map_tiles_2x2(BOARD_MAP, 30, 4, cursor->line * 2 + 8, 4);
                    mini_obj_start_script(&cursor->base, gSlotHudUpScript);
                }
                else if (gSys.keys[0].pressed & DPAD_DOWN)
                {
                    obj_fill_slot_group(board, cursor->line);
                    copy_map_tiles_2x2(BOARD_MAP, 30, 6, cursor->line * 2 + 8, 4);
                    mini_obj_start_script(&cursor->base, gSlotHudDownScript);
                }
            }
        }
        else if (!(cursor->flags & SLOT_CURSOR_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_LEFT)
            {
                if (cursor->line > 0)
                {
                    cursor->line--;
                    mini_obj_move_to(&cursor->base, (cursor->line << 12) + 0x4800, 0, 0x2400, 8, (u8)0);
                    cursor->base.anim = 1;
                    cursor->base.frame = 6;
                    mini_obj_run_script(&cursor->base);
                    cursor->moves++;
                }
            }
            else if (gSys.keys[0].held & DPAD_RIGHT)
            {
                if (cursor->line <= 4)
                {
                    cursor->line++;
                    mini_obj_move_to(&cursor->base, (cursor->line << 12) + 0x4800, 0, 0x2400, 8, (u8)0);
                    cursor->base.anim = 1;
                    cursor->base.frame = 2;
                    mini_obj_run_script(&cursor->base);
                    cursor->moves++;
                }
            }
            else
            {
                cursor->base.frame = 4;
            }
        }
    }
    mini_obj_update_frame(&cursor->base);
}

/* One frame of Luigi: UP and DOWN walk to another row, LEFT and RIGHT slide the row while A is held. An
   arrow at the row shows the slide until gate flag 2. */
void obj_update_slot_2(struct SlotCursor *cursor, struct SlotBoard *board)
{
    mini_obj_keep_frame(&cursor->base);
    mini_obj_run_script(&cursor->base);
    if (script_gate_is_closed(2))
        copy_map_tiles_2x2(BOARD_MAP, 2, 20, 6, cursor->line * 2 + 6);
    if (mini_obj_is_done(&cursor->base) && !(board->flags & SLOT_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && (((u8)cursor->flags ^ 1) & 1))
        {
            cursor->base.frame = 2;
            if (!slots_in_use(board))
            {
                if (gSys.keys[0].pressed & DPAD_LEFT)
                {
                    obj_setup_row_slots_a(board, cursor->line);
                    copy_map_tiles_2x2(BOARD_MAP, 4, 20, 6, cursor->line * 2 + 6);
                    mini_obj_start_script(&cursor->base, gSlotHudLeftScript);
                }
                else if (gSys.keys[0].pressed & DPAD_RIGHT)
                {
                    obj_setup_row_slots_b(board, cursor->line);
                    copy_map_tiles_2x2(BOARD_MAP, 6, 20, 6, cursor->line * 2 + 6);
                    mini_obj_start_script(&cursor->base, gSlotHudRightScript);
                }
            }
        }
        else if (!(cursor->flags & SLOT_CURSOR_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_UP)
            {
                if (cursor->line > 0)
                {
                    cursor->line--;
                    mini_obj_move_to(&cursor->base, 0x3000, 0, (cursor->line << 12) + 0x3C00, 8, (u8)0);
                    cursor->base.anim = 1;
                    cursor->base.frame = 0;
                    mini_obj_run_script(&cursor->base);
                    cursor->moves++;
                }
            }
            else if (gSys.keys[0].held & DPAD_DOWN)
            {
                if (cursor->line <= 4)
                {
                    cursor->line++;
                    mini_obj_move_to(&cursor->base, 0x3000, 0, (cursor->line << 12) + 0x3C00, 8, (u8)0);
                    cursor->base.anim = 1;
                    cursor->base.frame = 4;
                    mini_obj_run_script(&cursor->base);
                    cursor->moves++;
                }
            }
            else
            {
                cursor->base.frame = 2;
            }
        }
    }
    mini_obj_update_frame(&cursor->base);
}

/* Makes the two bars that mark the cursors' row and column, hidden at first. */
struct SlotMarks *obj_init_sprite_pair(struct SlotMarks *marks, struct MiniObjList *list)
{
    struct Sprite *sprite;

    mini_obj_init(&marks->base, 0xA);
    marks->base.vtable = gClassEc78;
    marks->row = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagSpritePair0, 0), 0xB);
    mini_obj_list_append(list, marks->row);
    mini_obj_create_sprite(marks->row, 4, 0x5009, 0, 0x11, 2);
    marks->row->pos.x = 0x6E00;
    sprite = marks->row->sprite;
    sprite->flags.bits.hold = 1;

    marks->column = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagSpritePair1, 0), 0xC);
    mini_obj_list_append(list, marks->column);
    mini_obj_create_sprite(marks->column, 4, 0x5009, 0, 0x10, 2);
    marks->column->pos.z = 0x5C00;
    sprite = marks->column->sprite;
    sprite->flags.bits.hold = 1;

    obj_release_child_sprites(marks);
    return marks;
}

/* Moves the bars to the cursors: x of the column, y of the row. They light up (animation 5) while A is
   held and the board isn't locked. */
void obj_update_sprite_mode(struct SlotMarks *marks, struct SlotBoard *board, u32 x, u32 y)
{
    mini_obj_keep_frame(&marks->base);
    if ((gSys.keys[0].held & A_BUTTON) && !(board->flags & SLOT_BOARD_LOCKED))
        marks->base.anim = 5;
    else
        marks->base.anim = 0;
    if (marks->base.prevAnim != marks->base.anim)
    {
        switch (marks->base.anim)
        {
        case 5:
            marks->row->sprite->flags.bits.hold = 0;
            marks->column->sprite->flags.bits.hold = 0;
            marks->row->sprite->flags.bits.mode = ANIM_LOOP;
            marks->column->sprite->flags.bits.mode = ANIM_LOOP;
            break;
        case 0:
            marks->row->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            marks->column->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
    }
    marks->column->pos.x = x;
    marks->row->pos.z = y - 0x500;
}

extern const u8 gHeapTagSceneList[];
extern const u8 gHeapTagHudWindow[];
extern const u8 gHeapTagHudTask[];
extern const u8 gHeapTagHudSpriteA[];
extern const u8 gHeapTagHudSpriteB[];
extern const u8 gHeapTagHudPair[];
extern const u8 gHeapTagHudCounters[];
extern const u8 gHeapTagHudCounterObj[];
extern const u8 gMinigameResultLabels[];
extern const u8 gHudScreenMap7000[];
extern const u8 gHudScreenMap6800[];
extern const u8 gSparkleStars[];
extern const u8 gUnidentifiedDitherStrip0821b851[];
extern const u8 gUnidentifiedDitherStrip0821b735[];
extern const u8 gSlotPuzzleGfxSolo[];
extern const u8 gSlotPuzzleGfxLink[];

/* Sprite of a HUD figure: sprite id, frame table and frame mode 2. */
static inline void hud_sprite_setup(struct SlotCursor *sprite, u32 id)
{
    mini_obj_create_sprite(&sprite->base, 0, id, 1, 0, 3);
    mini_obj_set_records(&sprite->base, gSpriteFrameBaseByMode);
    sprite->base.frame = 2;
    mini_obj_update_frame(&sprite->base);
}

/* Makes the slot puzzle: graphics, backgrounds and palettes, the text window, the two brothers, the bars,
   the clock and the board. On the first visit it greets the player and offers the tutorial first. */
struct SlotGame *scene_build_hud(struct SlotGame *game, u8 prio, const u8 *tag)
{
    u32 found;
    u32 zero;
    s32 spriteId;
    u16 soundId;
    struct MiniDrawTask *task;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gClassScene;
    timer_init_default(&game->timer);
    script_gates_open_all();
    timer_set(&game->timer, 0x20);
    anim_task_start(heap_alloc2(sizeof(struct ScreenFade), 0, gAnim9fc0, 0), 8, gAnim9fc0, 0, 0x20);
    game->flags = 0;
    if (game_flag_get(0x1F2) == 0)
    {
        game_flag_set(0x1F2, 1);
        game->flags |= SLOT_GAME_OFFER_TUTORIAL | SLOT_GAME_FIRST_TEXT;
    }
    if (game_flag_get(0x1F3) != 0)
        game->flags |= SLOT_GAME_WON;
    // tiles and palettes of the marks 0x1001, 0x1002, 0x105F, 0x107D, 0x105D, 0x107B and 0x5009
    spriteId = 0x1001;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    find_or_alloc_obj_slots(0, spriteId, 0, 0, 0, &found, -1);
    spriteId++;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    find_or_alloc_obj_slots(0, spriteId, 0, 0, 0, &found, -1);
    spriteId += 0x5D;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    spriteId += 0x1E;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    spriteId -= 0x20;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    spriteId += 0x1E;
    lookup_or_alloc_13b4(0, spriteId, -1, 1);
    lookup_or_alloc_14b8(0, spriteId, -1, 1);
    spriteId = 0x5009;
    lookup_or_alloc_13b4(4, spriteId, -1, 1);
    lookup_or_alloc_14b8(4, spriteId, -1, 1);
    find_or_alloc_obj_slots(4, spriteId, 0, 0, 0, &found, -1);

    game->objs = mini_obj_list_init(heap_alloc2(sizeof(struct MiniObjList), 0, gHeapTagSceneList, 0));
    game->window =
        window_obj_setup(heap_alloc2(sizeof(struct DialogWindow), 0, gHeapTagHudWindow, 0), 1, 2, 0x17, 0xE);
    soundId = 0x93;
    game->window->soundId = soundId;
    // backgrounds: tiles at VRAM + 0 (BG2, BG3) and + 0x4000 (BG0), maps at + 0x7000 (BG2),
    // + 0x6800 (BG3) and + 0x7800 (BG0, cleared)
    vram_load_packed(gMinigameResultLabels, (void *)VRAM);
    vram_load_packed(gHudScreenMap7000, (void *)(VRAM + 0x7000));
    vram_load_packed(gHudScreenMap6800, (void *)(VRAM + 0x6800));
    vram_load_packed(gSparkleStars, (void *)(VRAM + 0x4000));
    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gUnidentifiedDitherStrip0821b851, BG_PALETTE(0));
        vram_load_packed(gSlotPuzzleGfxLink + 1, BG_PALETTE(15));
    }
    else
    {
        vram_load_packed(gUnidentifiedDitherStrip0821b735, BG_PALETTE(0));
        vram_load_packed(gSlotPuzzleGfxSolo, BG_PALETTE(15));
    }
    zero = 0;
    cpu_set(&zero, (void *)(VRAM + 0x7800),
            CPU_SET_SRC_FIXED | CPU_SET_32BIT | 0x800 / 4); // fill 0x200 words
    /* shadows of the display registers, written by address */
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(15);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(13);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON;

    task = heap_alloc2(sizeof(struct MiniDrawTask), 0, gHeapTagHudTask, 0);
    task_insert(&task->task, 8, gHeapTagHudTask);
    task->task.vtable = gClassTask;
    task->scrollY = 0;
    task->scrollX = 0;
    game->drawTask = task;
    task->task.parent = &game->task;
    game->state = SLOT_GAME_START;
    game->step = 0;
    // the two brothers
    {
        struct MiniObjList *list = game->objs;
        struct SlotCursor *cursor = heap_alloc2(sizeof(struct SlotCursor), 0, gHeapTagHudSpriteA, 0);
        mini_obj_init(&cursor->base, 0);
        cursor->base.vtable = gClassSpriteA;
        hud_sprite_setup(cursor, 0x1001);
        cursor->base.pos.x = 0x4800;
        cursor->base.pos.z = 0x2400;
        cursor->line = 0;
        cursor->moves = 0;
        cursor->flags = 0;
        game->mario = cursor;
        mini_obj_list_append(list, &cursor->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct SlotCursor *cursor = heap_alloc2(sizeof(struct SlotCursor), 0, gHeapTagHudSpriteB, 0);
        mini_obj_init(&cursor->base, 1);
        cursor->base.vtable = gClassSpriteB;
        hud_sprite_setup(cursor, 0x1002);
        cursor->base.pos.x = 0x3000;
        cursor->base.pos.z = 0x3C00;
        cursor->line = 0;
        cursor->moves = 0;
        cursor->flags = 0;
        game->luigi = cursor;
        mini_obj_list_append(list, &cursor->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct SlotMarks *marks =
            obj_init_sprite_pair(heap_alloc2(sizeof(struct SlotMarks), 0, gHeapTagHudPair, 0), game->objs);
        game->marks = marks;
        mini_obj_list_append(list, &marks->base);
    }
    {
        struct MiniObjList *list = game->objs;
        struct SlotClock *clock = heap_alloc2(sizeof(struct SlotClock), 0, gHeapTagHudCounters, 0);
        mini_obj_init(&clock->base, 0xD);
        clock->base.vtable = gClassCounter;
        obj_init_counters(clock);
        obj_restore_counter_tiles(clock);
        game->clock = clock;
        mini_obj_list_append(list, &clock->base);
    }
    game->view = scroller_init(heap_alloc2(sizeof(struct Scroller), 0, gHeapTagHudCounterB, 0), 0xD);
    game->board = obj_create_hud_counter(heap_alloc2(sizeof(struct SlotBoard), 0, gHeapTagHudCounterObj, 0),
                                         game->objs);
    game->bestScore = 9;
    game_flag_set(0x1EC, 0);
    write_var(0x1CDC, 0);
    game->board->bestScore = read_var(0x1CE2);
    if (game->board->bestScore <= 8)
        game->board->bestScore = 9;
    mini_obj_list_place_sprites(game->objs, 0, 0);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = 0xFFFF; // upload every palette
    return game;
}

/* One frame of the slot puzzle. */
void slot_hud_obj_run_state(struct SlotGame *game)
{
    rand_scaled(0, 2);
    switch (game->state)
    {
    case SLOT_GAME_START:
        gSys.palMask = -1; /* reload every palette */
        music_play(0, 3, -1);
        game->state = SLOT_GAME_FADE_IN;
        /* fall through */
    case SLOT_GAME_FADE_IN:
        if (timer_tick(&game->timer))
            game->state = SLOT_GAME_MENU;
        break;
    case SLOT_GAME_MENU:
        slot_hud_obj_run_stage(game);
        break;
    case SLOT_GAME_TUTORIAL:
        obj_phase_slide_a(game);
        break;
    case SLOT_GAME_PLAY:
        obj_phase_count_b(game);
        break;
    case SLOT_GAME_PAUSED:
        slot_hud_obj_state4_if_flag8(game);
        break;
    case SLOT_GAME_FADE_OUT:
        if (timer_tick(&game->timer))
            game->state = SLOT_GAME_EXIT;
        break;
    case SLOT_GAME_EXIT:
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

extern const u8 gPartBScriptModes34[];
extern const u8 gPartCScriptModes34[];

/* The menu before a game: a timed game, leave, practice or the tutorial. */
void slot_hud_obj_run_stage(struct SlotGame *game)
{
    struct Sprite *anchor;
    s32 textX;
    s32 textY;
    u32 drawFlags;

    mini_obj_run_script(&game->mario->base);
    mini_obj_run_script(&game->luigi->base);
    anchor = game->board->dealer->sprite;
    textX = anchor->x;
    textY = anchor->y - 0x18;
    drawFlags = 0;
    switch (game->step)
    {
    case 0:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;
        game->flags &= ~(SLOT_GAME_NO_CLOCK | SLOT_GAME_AFTER_MENU_TUTORIAL);
        if (game->flags & SLOT_GAME_FIRST_TEXT)
        {
            win_draw_text(game->window, LANG_TEXT(0x11C590), textX, textY, drawFlags);
            game->step = 1;
            break;
        }
        if (game->flags & SLOT_GAME_WON)
            win_draw_text(game->window, LANG_TEXT(0x11C93C), textX, textY, drawFlags);
        else
        {
            win_draw_text(game->window, LANG_TEXT(0x11C928), textX, textY, drawFlags);
            if (game->flags & SLOT_GAME_OFFER_TUTORIAL)
            {
                game->flags &= ~SLOT_GAME_OFFER_TUTORIAL;
                game->window->startChoice = 3;
                game->window->choice = 3;
            }
        }
        game->step = 2;
        break;
    case 1:
    {
        s32 res = obj_flush_anim(game->window);

        if (res != 0)
            break;
        game->flags &= ~SLOT_GAME_FIRST_TEXT;
        game->step = res;
        break;
    }
    case 2:
    {
        s32 res = obj_flush_anim(game->window);

        switch (res)
        {
        case 1:
        {
            struct SlotBoard *board;
            struct SlotClock *clock;

            obj_release_and_flush(game->window, 0);
            mini_obj_start_script(&game->mario->base, gPartBScriptAfterARelease);
            mini_obj_start_script(&game->luigi->base, gPartCScriptAfterARelease);
            game->step = 6;
            board = game->board;
            board->score = 0;
            board->linesCleared = 0;
            board->flags &= ~SLOT_BOARD_NEW_BEST;
            hud_update_tiles(game->board);
            clock = game->clock;
            clock->seconds = SLOT_GAME_SECONDS;
            clock->frames = res;
            if (clock->visible)
                obj_draw_counter(clock);
            obj_draw_counter(game->clock);
            break;
        }
        case 2:
        case DIALOG_CANCEL:
            obj_release_and_flush(game->window, 0);
            mini_obj_start_script(&game->mario->base, gPartBScriptWindowLayout);
            mini_obj_start_script(&game->luigi->base, gPartCScriptWindowLayout);
            game->step = 7;
            break;
        case 3:
        {
            struct SlotBoard *board;

            obj_release_and_flush(game->window, 0);
            mini_obj_start_script(&game->mario->base, gPartBScriptModes34);
            mini_obj_start_script(&game->luigi->base, gPartCScriptModes34);
            game->flags |= SLOT_GAME_NO_CLOCK;
            game->step = 4;
            board = game->board;
            board->score = 0;
            board->linesCleared = 0;
            board->flags &= ~SLOT_BOARD_NEW_BEST;
            obj_reset_hud_tiles(game->board);
            break;
        }
        case 4:
            obj_release_and_flush(game->window, 0);
            mini_obj_start_script(&game->mario->base, gPartBScriptModes34);
            mini_obj_start_script(&game->luigi->base, gPartCScriptModes34);
            game->flags |= SLOT_GAME_AFTER_MENU_TUTORIAL;
            game->step = 5;
            obj_reset_hud_tiles(game->board);
            break;
        }
        break;
    }
    case 4:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C5E0), textX, textY, drawFlags);
        game->step = 6;
        break;
    case 5:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C680), textX, textY, drawFlags);
        game->step = 6;
        break;
    case 6:
        if (obj_flush_anim(game->window) != 0)
            break;
        if (!mini_obj_is_done(&game->mario->base))
            break;
        obj_release_and_flush(game->window, 0);
        if (game->flags & SLOT_GAME_AFTER_MENU_TUTORIAL)
            game->state = SLOT_GAME_TUTORIAL;
        else
            game->state = SLOT_GAME_PLAY;
        game->step = 0;
        break;
    case 7:
        if (!mini_obj_is_done(&game->mario->base))
            break;
        win_draw_text(game->window, LANG_TEXT(0x11C5CC), textX, textY, drawFlags);
        game->step = 8;
        break;
    case 8:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 0);
        timer_set(&game->timer, 0x20);
        anim_task_start(heap_alloc2(sizeof(struct ScreenFade), 0, gAnim9fc0, 0), 8, gAnim9fc0, 1, 0x20);
        game->state = SLOT_GAME_FADE_OUT;
        break;
    }
    mini_obj_list_place_sprites(game->objs, 0, 0);
    update_obj_list();
}
