/* "Barrel", Bink's game: the board of barrels, the bros who shift its rows and columns, the clock and the
 * marks, and its course from the menu to the end. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/vec3_lerp.h"
#include "minigame/barrel_board.h"
#include "minigame/barrel_game.h"
#include "minigame/common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "script/script_vars.h"
#include "struct/dialog_window.h"
#include "struct/mini_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/fade_task.h"
#include "system/heap.h"
#include "system/sound.h"
#include "system/task.h"

extern const s16 gBarrelLabelRows[];

static void draw_hud_digit(s32 digit, s32 x, s32 y)
{
    u16 *src = HUD_MAP + digit;
    u16 *dst;

    src += 20 * 32 + 16;
    dst = HUD_MAP + y * 32 + x;
    dst[0] = src[0];
    dst[32] = src[32];
}

extern const u8 gBarrelRefillEasy[];
extern const u8 gBarrelRefillMedium[];
extern const u8 gBarrelRefillHard[];

/* A value placed in the grid, with the random key it is shuffled by. */
struct BarrelDraw
{
    u16 value;
    u16 key;
};

#define BARREL_CELLS (BARREL_BOARD_SIZE * BARREL_BOARD_SIZE)

/* Draws a w x h block of grid cells (2x2 tiles each, palette 15) on the BG map, starting at
 * map tile (mx, my). Callers pass map coordinates so constants reach the unrolled loops. */
static void grid_draw_cells(s32 mx, s32 my, s32 w, s32 h, s32 tile)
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
            u16 *p = CELL_MAP + (my + i * 2) * 32 + (mx + j * 2);

            p[0] = tl;
            p[1] = tr;
            p[32] = bl;
            p[33] = br;
        }
    }
}

extern const u8 gBarrelThreeLinesScript[];
extern const u8 gBarrelFourLinesScript[];
extern const u8 gBarrelMarioPushUpScript[];
extern const u8 gBarrelMarioPushDownScript[];
extern const u8 gBarrelLuigiPushLeftScript[];
extern const u8 gBarrelLuigiPushRightScript[];

/* These gates are closed while a brother pushes his line. */
#define BARREL_GATE_MARIO 1

#define BARREL_GATE_LUIGI 2

extern const u8 gBarrelTiles[];
extern const u8 gBarrelHudMap[];
extern const u8 gBarrelBoardMap[];
extern const u8 gBarrelCellTiles[];
extern const u8 gBarrelPalettesBright[];
extern const u8 gBarrelPalettes[];
extern const u8 gBarrelCellPalette[];
extern const u8 gBarrelCellPaletteBright[];

extern const u8 gBarrelLuigiTurnScript[];
extern const u8 gBarrelMarioTurnScript[];
extern const u8 gBarrelTutorialDeal1[];
extern const u8 gBarrelTutorialDeal2[];
extern const u8 gBarrelMarioPracticeScript[];
extern const u8 gBarrelLuigiPracticeScript[];
extern const u8 gBarrelDeal[];
extern const u8 gBarrelBinkRestScript[];

/* Copies a label of 4x2 tiles within the BG map; the labels in each language lie where the screen does not
 * show them. */
static void copy_label(s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = HUD_MAP + srcY * 32 + srcX;
    u16 *dst = HUD_MAP + dstY * 32 + dstX;

    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[32] = src[32];
    dst[33] = src[33];
    dst[34] = src[34];
    dst[35] = src[35];
}

/* Draws the clock's seconds (0-999) with its label on the BG map, and marks it as visible. */
void BarrelClock::draw()
{
    visible = 1;
    copy_label(0, gBarrelLabelRows[gSys.lang], 23, 0);

    /* Draws a number of up to three digits. */
    s32 value = seconds;
    s32 digit;
    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    draw_hud_digit(digit, 25, 2);
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    draw_hud_digit(digit, 26, 2);
    draw_hud_digit(value, 27, 2);
}

/* Takes the clock off the BG map again: copies blank cells over its label and digits. */
void BarrelClock::hide()
{
    visible = 0;
    copy_label(6, 0, 23, 0);
    copy_label(6, 0, 25, 2);
}

/* Makes the board: empty and locked, with Bink at its right. */
BarrelBoard::BarrelBoard(struct MiniObjList *list)
{
    s32 i;
    s32 j;

    bink = new (0, "K_DK", 0) MiniObj(BARREL_OBJ_BINK);
    list->append(bink);
    bink->create_sprite(4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK, 2);
    bink->set_pos(13 * ONE_CELL, 0, 76 * ONE_PIXEL);
    bink->depth = 256;
    cheeringBink = new (0, "K_SC", 0) MiniObj(BARREL_OBJ_CHEERING_BINK);

    list->append(cheeringBink);
    cheeringBink->create_sprite(4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_BINK_CHEER, 3);
    cheeringBink->set_pos(250 * ONE_PIXEL, 0, 9 * ONE_CELL);

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
            pieces[i][j] = NULL;
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        timers[BARREL_ROWS][i] = 0;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        timers[BARREL_COLUMNS][i] = 0;

    flags = BARREL_BOARD_LOCKED;
    bestScore = 0;
    score = 0;
    linesCleared = 0;
    linesDealt = 0;
    soundOn = 0;
}

/* Swaps two cells that are drawn in the wrong order */
static void sort_cells(struct BarrelDraw *cells, s32 i, s32 j)
{
    struct BarrelDraw swap;

    if (cells[i].key > cells[j].key)
    {
        swap = cells[i];
        cells[i] = cells[j];
        cells[j] = swap;
    }
}

/* Fills the board from a table, with `shuffle` in random order. With throwIn Bink then throws the pieces in
 * one by one, otherwise only the values for the next pieces change. */
void BarrelBoard::deal(const u8 *src, u8 shuffle, u8 throwIn)
{
    struct BarrelDraw cells[BARREL_CELLS];
    s32 i;
    s32 j;

    if (throwIn)
    {
        flags |= BARREL_BOARD_DEALING;
        flags &= ~(BARREL_BOARD_MOVING | BARREL_BOARD_NEW_BEST);
        timers[BARREL_COLUMNS][0] = 0;
        timers[BARREL_COLUMNS][1] = 0;
        timers[BARREL_COLUMNS][2] = 0;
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
        /* Sorts by the random keys. */
        for (i = 0; i < BARREL_CELLS - 1; i++)
        {
            for (j = i + 1; j < BARREL_CELLS; j++)
            {
                sort_cells(cells, i, j);
            }
        }
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        for (j = 0; j < BARREL_BOARD_SIZE; j++)
            values[i][j] = cells[i * BARREL_BOARD_SIZE + j].value;
    }
}

/* Empties the board: every piece falls out at the bottom, the lowest row first. */
void BarrelBoard::empty()
{
    s32 row;
    s32 col;

    flags |= BARREL_BOARD_EMPTYING;
    flags &= ~(BARREL_BOARD_MOVING | BARREL_BOARD_NEW_BEST);

    for (row = 0; row < BARREL_BOARD_SIZE; row++)
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (pieces[row][col] != NULL)
            {
                pieces[row][col]->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0, BARREL_BELOW_SCREEN_Y,
                                          (BARREL_BOARD_SIZE - row) * 16, MOVE_STEADY);
            }
        }
    }

    timers[BARREL_COLUMNS][0] = 1;
}

/* Makes the draw task. */
BarrelDrawTask::BarrelDrawTask(u8 prio, const char *tag) : Task(prio, tag)
{
    scrollY = 0;
    scrollX = 0;
}

/* Destroys the draw task. */
BarrelDrawTask::~BarrelDrawTask() {}

/* Makes the clock, not visible yet. */
BarrelClock::BarrelClock() : MiniObj(BARREL_OBJ_CLOCK)
{
    wind_up();
    hide();
}

/* Destroys the clock. */
BarrelClock::~BarrelClock() {}

/* One frame of the clock. */
void BarrelClock::step()
{
    if (++frames >= 60)
    {
        frames = 0;
        if (--seconds < 0)
            seconds = 0;
    }
    if (visible)
        draw();
}

/* Winds the clock up. */
void BarrelClock::wind_up()
{
    seconds = BARREL_GAME_SECONDS;
    frames = 0;
}

/* Destroys the board (its pieces belong to the object list). */
BarrelBoard::~BarrelBoard() {}

/* Gives a piece the look and the kind of a board value; 0 changes nothing. */
void BarrelBoard::set_color(struct MiniObj *piece, u32 value)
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

        sprite_set_anim(piece->sprite, value - 1, 0, NULL, 0);
    }
}

/* The difficulty that goes with the lines cleared so far, 0 to 2. */
s32 BarrelBoard::level()
{
    if (linesCleared <= 7)
        return 0;
    if (linesCleared < 16)
        return 1;
    return 2;
}

/*
 * Deals new barrels to one row: the six values of the level (the hard ones take turns: linesDealt), shuffled
 * by sorting them by random keys.
 */
void BarrelBoard::refill_row(s32 row)
{
    struct BarrelDraw cells[BARREL_BOARD_SIZE];
    s32 i;
    s32 j;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        cells[i].key = rand_between(0, 60000);

        switch (level())
        {
        case 0:
            cells[i].value = gBarrelRefillEasy[i];
            break;

        case 1:
            cells[i].value = gBarrelRefillMedium[i];
            break;

        case 2:
            j = (linesDealt + i) & 7;
            cells[i].value = gBarrelRefillHard[j];
            break;
        }
    }

    /* Sorts by the random keys. */
    for (i = 0; i < BARREL_BOARD_SIZE - 1; i++)
    {
        for (j = i + 1; j < BARREL_BOARD_SIZE; j++)
        {
            sort_cells(cells, i, j);
        }
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        values[row][i] = cells[i].value;

    linesDealt++;
}

/* The same for one column */
void BarrelBoard::refill_column(s32 col)
{
    struct BarrelDraw cells[BARREL_BOARD_SIZE];
    s32 i;
    s32 j;

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
    {
        cells[i].key = rand_between(0, 60000);

        switch (level())
        {
        case 0:
            cells[i].value = gBarrelRefillEasy[i];
            break;

        case 1:
            cells[i].value = gBarrelRefillMedium[i];
            break;

        case 2:
            j = (linesDealt + i) & 7;
            cells[i].value = gBarrelRefillHard[j];
            break;
        }
    }

    /* Sorts by the random keys. */
    for (i = 0; i < BARREL_BOARD_SIZE - 1; i++)
    {
        for (j = i + 1; j < BARREL_BOARD_SIZE; j++)
        {
            sort_cells(cells, i, j);
        }
    }

    for (i = 0; i < BARREL_BOARD_SIZE; i++)
        values[i][col] = cells[i].value;

    linesDealt++;
}

/* One frame of the board: moves its pieces and goes on with what is under way (emptying, dealing, clearing
   lines, sliding). Then clears each row and column of six equal pieces and counts the score: 1, 4, 8 and
   16 points for one to four lines at once. */
void BarrelBoard::step(struct MiniObjList *list)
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
            if (pieces[row][col] != NULL)
                pieces[row][col]->run_script();
        }
    }

    if (flags & BARREL_BOARD_EMPTYING)
    {
        for (row = 0, count = 0; row < BARREL_BOARD_SIZE; row++)
        {
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (pieces[row][col] != NULL)
                {
                    if (pieces[row][col]->is_done())
                    {
                        list->remove(pieces[row][col]);
                        pieces[row][col] = NULL;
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
            timers[BARREL_COLUMNS][0] = 0;
            flags &= ~BARREL_BOARD_EMPTYING;
        }
    }
    else if (flags & BARREL_BOARD_DEALING)
    {
        if (timers[BARREL_COLUMNS][1] < BARREL_BOARD_SIZE && ++timers[BARREL_COLUMNS][0] >= 16)
        {
            row = timers[BARREL_COLUMNS][1];
            col = timers[BARREL_COLUMNS][2];
            if (values[row][col] != 0)
            {
                struct MiniObj *child = new (0, "K_S0", 0) MiniObj(0);

                list->append(child);
                child->create_sprite(4, SPRITE_BARREL_GAME, 0, 0, 2);
                child->set_pos(BINK_THROW_X, 0, BINK_THROW_Y);
                child->jump_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0, row * BARREL_CELL + 58 * ONE_PIXEL, -32,
                               32, false, false);
                child->depth = 5 - col;
                child->frame = BARREL_UNDER_WAY;

                set_color(child, values[row][col]);

                pieces[row][col] = child;
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK_THROW, 0, NULL, 0);
                bink->sprite->endMode = ANIM_HOLD_LAST;
            }

            if (++timers[BARREL_COLUMNS][2] >= BARREL_BOARD_SIZE)
            {
                play_sound(SE_BARREL_THROW, -1);
                timers[BARREL_COLUMNS][0] = 0;
                timers[BARREL_COLUMNS][1]++;
                timers[BARREL_COLUMNS][2] = 0;
            }
        }

        count = 0;
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (pieces[row][col] != NULL && pieces[row][col]->frame == BARREL_UNDER_WAY)
                {
                    if (pieces[row][col]->is_done())
                    {
                        pieces[row][col]->frame = BARREL_AT_REST;
                        pieces[row][col]->sprite->prio0 = 3;
                    }
                    else
                    {
                        count++;
                    }
                }
            }
        }

        if (timers[BARREL_COLUMNS][1] >= BARREL_BOARD_SIZE && count == 0)
        {
            flags &= ~BARREL_BOARD_DEALING;
            timers[BARREL_COLUMNS][0] = timers[BARREL_COLUMNS][1] = timers[BARREL_COLUMNS][2] = 0;
            sprite_set_anim(bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
        }
    }
    else if (flags & BARREL_BOARD_CLEARING)
    {
        if (flags & BARREL_BOARD_ROW)
        {
            result = 0;
            for (row = 0; row < BARREL_BOARD_SIZE; row++)
            {
                if (timers[BARREL_ROWS][row] == 0)
                    continue;

                for (col = 0; col < BARREL_BOARD_SIZE; col++)
                {
                    piece = pieces[row][col];
                    if (piece->is_done())
                    {
                        switch (piece->frame)
                        {
                        case BARREL_UNDER_WAY:
                        {
                            set_color(piece, values[row][col]);
                        }

                            piece->sprite->prio0 = 2;
                            piece->set_pos(BINK_THROW_X, 0, BINK_THROW_Y);
                            piece->jump_to(70 * ONE_PIXEL, 0, row * BARREL_CELL + 58 * ONE_PIXEL, -32, 32,
                                           false, false);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;

                        case BARREL_THROWN_IN:
                            piece->sprite->prio0 = 3;
                            piece->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                           row * BARREL_CELL + 58 * ONE_PIXEL, col * 16, MOVE_STEADY);
                            piece->frame = BARREL_AT_REST;
                            break;
                        }
                    }
                }

                if (--timers[BARREL_ROWS][row] == 0)
                    result = 2;
                grid_draw_cells(8, row * 2 + 5, 6, 1, (timers[BARREL_ROWS][row] >> 2) % 6 * 2);
            }

            if (result == 1)
            {
                play_sound(SE_BARREL_THROW, -1);
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK_THROW, 0, NULL, 0);
                bink->sprite->endMode = ANIM_HOLD_LAST;
            }
            else if (result == 2)
            {
                flags &= ~BARREL_BOARD_MOVING;
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
                grid_draw_cells(8, 5, BARREL_BOARD_SIZE, BARREL_BOARD_SIZE, 0);
            }
            else if (bink->sprite->hold)
            {
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK_WAIT, 0, NULL, 0);
            }
        }
        else
        {
            result = 0;
            for (col = 0; col < BARREL_BOARD_SIZE; col++)
            {
                if (timers[BARREL_COLUMNS][col] == 0)
                    continue;

                for (row = 0; row < BARREL_BOARD_SIZE; row++)
                {
                    piece = pieces[row][col];
                    if (piece->is_done())
                    {
                        switch (piece->frame)
                        {
                        case BARREL_UNDER_WAY:
                        {
                            set_color(piece, values[row][col]);
                        }

                            piece->sprite->prio0 = 2;
                            piece->set_pos(BINK_THROW_X, 0, BINK_THROW_Y);
                            piece->jump_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0, 58 * ONE_PIXEL, -32, 32,
                                           false, false);
                            piece->depth = 5 - col;
                            piece->frame = BARREL_THROWN_IN;
                            result = 1;
                            break;

                        case BARREL_THROWN_IN:
                            piece->sprite->prio0 = 3;
                            piece->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                           row * BARREL_CELL + 58 * ONE_PIXEL, row * 16, MOVE_STEADY);
                            piece->frame = BARREL_AT_REST;
                            break;
                        }
                    }
                }

                if (--timers[BARREL_COLUMNS][col] == 0)
                    result = 2;
                grid_draw_cells(col * 2 + 8, 5, 1, 6, (timers[BARREL_COLUMNS][col] >> 2) % 6 * 2);
            }

            if (result == 1)
            {
                play_sound(SE_BARREL_THROW, -1);
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK_THROW, 0, NULL, 0);
                bink->sprite->endMode = ANIM_HOLD_LAST;
            }
            else if (result == 2)
            {
                flags &= ~BARREL_BOARD_MOVING;
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK, 0, NULL, 0);
                grid_draw_cells(8, 5, BARREL_BOARD_SIZE, BARREL_BOARD_SIZE, 0);
            }
            else if (bink->sprite->hold)
            {
                sprite_set_anim(bink->sprite, BARREL_ANIM_BINK_WAIT, 0, NULL, 0);
            }
        }
    }
    else if (flags & BARREL_BOARD_ROW)
    {
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            if (timers[BARREL_ROWS][row] != 0 && --timers[BARREL_ROWS][row] == 0)
            {
                if (flags & BARREL_BOARD_LEFT)
                    slide_left(row);
                else
                    slide_right(row);
                break;
            }
        }
    }
    else if (flags & BARREL_BOARD_COLUMN)
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (timers[BARREL_COLUMNS][col] != 0 && --timers[BARREL_COLUMNS][col] == 0)
            {
                if (flags & BARREL_BOARD_UP)
                    slide_up(col);
                else
                    slide_down(col);
                break;
            }
        }
    }

    if (!is_moving())
    {
        for (row = 0; row < BARREL_BOARD_SIZE; row++)
        {
            if (pieces[row][0] == NULL)
                continue;

            kind = pieces[row][0]->kind;
            for (count = 1; count < BARREL_BOARD_SIZE;)
            {
                if (pieces[row][count] != NULL && pieces[row][count]->kind == kind)
                    count++;
                else
                    break;
            }

            if (count == BARREL_BOARD_SIZE)
            {
                for (col = 0; col < BARREL_BOARD_SIZE; col++)
                {
                    set_color(pieces[row][col], 5);
                    pieces[row][col]->move_to(166 * ONE_PIXEL, 0, row * BARREL_CELL + 58 * ONE_PIXEL,
                                              (BARREL_BOARD_SIZE - col) * 16, MOVE_STEADY);
                    pieces[row][col]->frame = BARREL_UNDER_WAY;
                }

                timers[BARREL_ROWS][row] = 130;
                flags |= BARREL_BOARD_CLEARING | BARREL_BOARD_ROW;
                lines++;
                rowsCleared++;

                if (!(flags & BARREL_BOARD_NO_REFILL))
                    refill_row(row);
            }
        }
    }

    if (!is_moving())
    {
        for (col = 0; col < BARREL_BOARD_SIZE; col++)
        {
            if (pieces[0][col] == NULL)
                continue;

            kind = pieces[0][col]->kind;
            for (count = 1; count < BARREL_BOARD_SIZE;)
            {
                if (pieces[count][col] != NULL && pieces[count][col]->kind == kind)
                    count++;
                else
                    break;
            }

            if (count == BARREL_BOARD_SIZE)
            {
                for (row = 0; row < BARREL_BOARD_SIZE; row++)
                {
                    set_color(pieces[row][col], 5);
                    pieces[row][col]->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0, BARREL_BELOW_SCREEN_Y,
                                              (BARREL_BOARD_SIZE - row) * 16, MOVE_STEADY);
                    pieces[row][col]->frame = BARREL_UNDER_WAY;
                }

                timers[BARREL_COLUMNS][col] = 130;
                flags |= BARREL_BOARD_CLEARING | BARREL_BOARD_COLUMN;
                lines++;
                colsCleared++;

                if (!(flags & BARREL_BOARD_NO_REFILL))
                    refill_column(col);
            }
        }
    }

    switch (lines)
    {
    case 0:
        break;

    case 1:
        score += 1;
        break;

    case 2:
        score += 4;
        break;

    case 3:
        if (flags & BARREL_BOARD_SCORE_SHOWN)
            cheeringBink->start_script(gBarrelThreeLinesScript);
        score += 8;
        break;

    case 4:
        if (flags & BARREL_BOARD_SCORE_SHOWN)
            cheeringBink->start_script(gBarrelFourLinesScript);
        score += 16;
        break;
    }

    if (rowsCleared != 0)
        play_sound(SE_BARREL_ROW_CLEARED, -1);
    else if (colsCleared != 0)
        play_sound(SE_BARREL_COLUMN_CLEARED, -1);

    linesCleared += lines;

    if (flags & BARREL_BOARD_SCORE_SHOWN)
    {
        if (score > bestScore)
        {
            bestScore = score;
            flags |= BARREL_BOARD_NEW_BEST;
        }

        draw_scores();
    }

    cheeringBink->run_script();
}

/* Slides the pieces of a row left by one cell where there is room, with the sliding sound. */
void BarrelBoard::slide_left(s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = 1; col < BARREL_BOARD_SIZE; col++)
    {
        if (pieces[row][col - 1] == NULL && pieces[row][col] != NULL)
        {
            pieces[row][col]->move_to((col - 1) * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                      row * BARREL_CELL + 58 * ONE_PIXEL, 8, MOVE_STEADY);
            pieces[row][col - 1] = pieces[row][col];
            pieces[row][col - 1]->depth = 6 - col;
            pieces[row][col] = NULL;
            moved++;
        }
    }

    if (moved != 0)
    {
        start_sound();
        timers[BARREL_ROWS][row] = 8;
        flags |= BARREL_BOARD_ROW | BARREL_BOARD_LEFT;
    }
    else
    {
        stop_sound();
        timers[BARREL_ROWS][row] = 0;
        flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a row right by one cell where there is room, with the sliding sound. */
void BarrelBoard::slide_right(s32 row)
{
    u32 moved;
    s32 col;

    moved = 0;
    for (col = BARREL_BOARD_SIZE - 2; col >= 0; col--)
    {
        if (pieces[row][col + 1] == NULL && pieces[row][col] != NULL)
        {
            pieces[row][col]->move_to((col + 1) * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                      row * BARREL_CELL + 58 * ONE_PIXEL, 8, MOVE_STEADY);
            pieces[row][col + 1] = pieces[row][col];
            pieces[row][col + 1]->depth = 4 - col;
            pieces[row][col] = NULL;
            moved++;
        }
    }

    if (moved != 0)
    {
        start_sound();
        timers[BARREL_ROWS][row] = 8;
        flags |= BARREL_BOARD_ROW | BARREL_BOARD_RIGHT;
    }
    else
    {
        stop_sound();
        timers[BARREL_ROWS][row] = 0;
        flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a column up by one cell where there is room, with the sliding sound. */
void BarrelBoard::slide_up(s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = 1; row < BARREL_BOARD_SIZE; row++)
    {
        if (pieces[row - 1][col] == NULL && pieces[row][col] != NULL)
        {
            pieces[row][col]->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                      (row - 1) * BARREL_CELL + 58 * ONE_PIXEL, 8, MOVE_STEADY);
            pieces[row - 1][col] = pieces[row][col];
            pieces[row - 1][col]->depth = 5 - col;
            pieces[row][col] = NULL;
            moved++;
        }
    }

    if (moved != 0)
    {
        start_sound();
        timers[BARREL_COLUMNS][col] = 8;
        flags |= BARREL_BOARD_COLUMN | BARREL_BOARD_UP;
    }
    else
    {
        stop_sound();
        timers[BARREL_COLUMNS][col] = 0;
        flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Slides the pieces of a column down by one cell where there is room, with the sliding sound. */
void BarrelBoard::slide_down(s32 col)
{
    u32 moved;
    s32 row;

    moved = 0;
    for (row = BARREL_BOARD_SIZE - 2; row >= 0; row--)
    {
        if (pieces[row + 1][col] == NULL && pieces[row][col] != NULL)
        {
            pieces[row][col]->move_to(col * BARREL_CELL + 70 * ONE_PIXEL, 0,
                                      (row + 1) * BARREL_CELL + 58 * ONE_PIXEL, 8, MOVE_STEADY);
            pieces[row + 1][col] = pieces[row][col];
            pieces[row + 1][col]->depth = 5 - col;
            pieces[row][col] = NULL;
            moved++;
        }
    }

    if (moved != 0)
    {
        start_sound();
        timers[BARREL_COLUMNS][col] = 8;
        flags |= BARREL_BOARD_COLUMN | BARREL_BOARD_DOWN;
    }
    else
    {
        stop_sound();
        timers[BARREL_COLUMNS][col] = 0;
        flags &= ~BARREL_BOARD_MOVING;
    }
}

/* Draws the score (upper) and the best score (lower) on the HUD map, three digits each. */
void BarrelBoard::draw_scores()
{
    /* Draws a number of up to three digits. */
    s32 value = score;
    s32 digit;
    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    draw_hud_digit(digit, 2, 5);
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    draw_hud_digit(digit, 3, 5);
    draw_hud_digit(value, 4, 5);

    /* Draws a number of up to three digits. */
    value = bestScore;
    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    draw_hud_digit(digit, 2, 15);
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    draw_hud_digit(digit, 3, 15);
    draw_hud_digit(value, 4, 15);
}

/* Whether a line is still moving. */
bool BarrelBoard::is_moving()
{
    s32 i;

    for (i = 0; i < 6; i++)
    {
        if (timers[BARREL_ROWS][i] != 0)
            return true;
    }

    for (i = 0; i < 6; i++)
    {
        if (timers[BARREL_COLUMNS][i] != 0)
            return true;
    }

    return false;
}

/* Shows the score and the best score with their labels. In German, Italian and Spanish the best score has a
 * label of its own; in the others it is a word above the score's label. */
void BarrelBoard::show_scores()
{
    flags |= BARREL_BOARD_SCORE_SHOWN;

    switch (gSys.lang)
    {
    case LANG_GERMAN:
    case LANG_ITALIAN:
    case LANG_SPANISH:
        copy_label(12, gBarrelLabelRows[gSys.lang], 0, 3);
        copy_label(8, gBarrelLabelRows[gSys.lang], 0, 13);
        break;

    default:
        copy_label(12, gBarrelLabelRows[gSys.lang], 0, 3);
        copy_label(8, gBarrelLabelRows[gSys.lang], 0, 11);
        copy_label(12, gBarrelLabelRows[gSys.lang], 0, 13);
        break;
    }

    draw_scores();
}

/* Takes the two scores and their labels off the HUD map. */
void BarrelBoard::hide_scores()
{
    flags &= ~BARREL_BOARD_SCORE_SHOWN;
    copy_label(6, 0, 0, 3);
    copy_label(6, 0, 0, 11);
    copy_label(6, 0, 0, 13);
    copy_label(6, 0, 2, 5);
    copy_label(6, 0, 2, 15);
}

/* Starts a new score. */
void BarrelBoard::reset_score()
{
    score = 0;
    linesCleared = 0;
    flags &= ~BARREL_BOARD_NEW_BEST;
}

/* Starts the sliding sound unless it is playing. */
void BarrelBoard::start_sound()
{
    if (soundOn == 0)
    {
        soundOn++;
        play_sound(SE_BARREL_SLIDE, -1);
    }
}

/* Stops the sliding sound if it is playing. */
void BarrelBoard::stop_sound()
{
    if (soundOn != 0)
    {
        soundOn = 0;
        sound_stop_song(SE_BARREL_SLIDE);
    }
}

/* The same for a gate of 2x2 tiles on the board. */
static void copy_gate(s32 srcX, s32 srcY, s32 dstX, s32 dstY)
{
    u16 *src = BOARD_MAP + srcY * 32 + srcX;
    u16 *dst = BOARD_MAP + dstY * 32 + dstX;

    dst[0] = src[0];
    dst[1] = src[1];
    dst[32] = src[32];
    dst[33] = src[33];
}

/* One frame of Mario: LEFT and RIGHT walk to another column, UP and DOWN slide the column while A is held.
   An arrow at the column shows the slide while he pushes. */
void BarrelMario::step(struct BarrelBoard *board)
{
    keep_frame();
    run_script();
    if (script_gate_is_closed(BARREL_GATE_MARIO))
        copy_gate(30, 2, line * 2 + 8, 4);
    if (is_done() && !(board->flags & BARREL_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && !(flags & BARREL_BRO_NO_SLIDE))
        {
            frame = MINI_BRO_DOWN;

            if (!board->is_moving())
            {
                if (gSys.keys[0].pressed & DPAD_UP)
                {
                    board->slide_up(line);
                    copy_gate(30, 4, line * 2 + 8, 4);
                    start_script(gBarrelMarioPushUpScript);
                }
                else if (gSys.keys[0].pressed & DPAD_DOWN)
                {
                    board->slide_down(line);
                    copy_gate(30, 6, line * 2 + 8, 4);
                    start_script(gBarrelMarioPushDownScript);
                }
            }
        }
        else if (!(flags & BARREL_BRO_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_LEFT)
            {
                if (line > 0)
                {
                    line--;

                    move_to(line * BARREL_CELL + 72 * ONE_PIXEL, 0, BARREL_MARIO_Y, 8, MOVE_STEADY);
                    anim = MINI_BRO_WALK;
                    frame = MINI_BRO_LEFT;
                    run_script();
                    moves++;
                }
            }
            else if (gSys.keys[0].held & DPAD_RIGHT)
            {
                if (line < BARREL_BOARD_SIZE - 1)
                {
                    line++;

                    move_to(line * BARREL_CELL + 72 * ONE_PIXEL, 0, BARREL_MARIO_Y, 8, MOVE_STEADY);
                    anim = MINI_BRO_WALK;
                    frame = MINI_BRO_RIGHT;
                    run_script();
                    moves++;
                }
            }
            else
            {
                frame = MINI_BRO_DOWN;
            }
        }
    }

    update_frame();
}

/* Makes Mario, at the first column. */
BarrelMario::BarrelMario() : MiniObj(BARREL_OBJ_MARIO)
{
    create_sprite(0, SPRITE_MINI_MARIO, 1, 0, 3);
    set_records(gSpriteFrameBaseByMode);
    frame = MINI_BRO_RIGHT;
    update_frame();

    pos.x = 72 * ONE_PIXEL;
    pos.z = BARREL_MARIO_Y;
    line = 0;
    moves = 0;
    flags = 0;
}

/* Destroys Mario. */
BarrelMario::~BarrelMario() {}

/* Sends Mario back to the first column, where he turns around. */
void BarrelMario::go_home()
{
    keep_frame();
    move_to(72 * ONE_PIXEL, 0, BARREL_MARIO_Y, (line + 1) << 3, MOVE_STEADY);
    frame = MINI_BRO_LEFT;
    anim = MINI_BRO_WALK;
    update_frame();
    set_script(gBarrelMarioTurnScript);
    line = 0;
}

/* One frame of Luigi: UP and DOWN walk to another row, LEFT and RIGHT slide the row while A is held. An
   arrow at the row shows the slide while he pushes. */
void BarrelLuigi::step(struct BarrelBoard *board)
{
    keep_frame();
    run_script();
    if (script_gate_is_closed(BARREL_GATE_LUIGI))
        copy_gate(2, 20, 6, line * 2 + 6);
    if (is_done() && !(board->flags & BARREL_BOARD_LOCKED))
    {
        if ((gSys.keys[0].held & A_BUTTON) && !(flags & BARREL_BRO_NO_SLIDE))
        {
            frame = MINI_BRO_RIGHT;

            if (!board->is_moving())
            {
                if (gSys.keys[0].pressed & DPAD_LEFT)
                {
                    board->slide_left(line);
                    copy_gate(4, 20, 6, line * 2 + 6);
                    start_script(gBarrelLuigiPushLeftScript);
                }
                else if (gSys.keys[0].pressed & DPAD_RIGHT)
                {
                    board->slide_right(line);
                    copy_gate(6, 20, 6, line * 2 + 6);
                    start_script(gBarrelLuigiPushRightScript);
                }
            }
        }
        else if (!(flags & BARREL_BRO_NO_MOVE))
        {
            if (gSys.keys[0].held & DPAD_UP)
            {
                if (line > 0)
                {
                    line--;

                    move_to(BARREL_LUIGI_X, 0, line * BARREL_CELL + 60 * ONE_PIXEL, 8, MOVE_STEADY);
                    anim = MINI_BRO_WALK;
                    frame = MINI_BRO_UP;
                    run_script();
                    moves++;
                }
            }
            else if (gSys.keys[0].held & DPAD_DOWN)
            {
                if (line < BARREL_BOARD_SIZE - 1)
                {
                    line++;

                    move_to(BARREL_LUIGI_X, 0, line * BARREL_CELL + 60 * ONE_PIXEL, 8, MOVE_STEADY);
                    anim = MINI_BRO_WALK;
                    frame = MINI_BRO_DOWN;
                    run_script();
                    moves++;
                }
            }
            else
            {
                frame = MINI_BRO_RIGHT;
            }
        }
    }

    update_frame();
}

/* Makes Luigi, at the first row. */
BarrelLuigi::BarrelLuigi() : MiniObj(BARREL_OBJ_LUIGI)
{
    create_sprite(0, SPRITE_MINI_LUIGI, 1, 0, 3);
    set_records(gSpriteFrameBaseByMode);
    frame = MINI_BRO_RIGHT;
    update_frame();

    pos.x = BARREL_LUIGI_X;
    pos.z = 60 * ONE_PIXEL;
    line = 0;
    moves = 0;
    flags = 0;
}

/* Destroys Luigi. */
BarrelLuigi::~BarrelLuigi() {}

/* Sends Luigi back to the first row, where he turns around. */
void BarrelLuigi::go_home()
{
    keep_frame();
    move_to(BARREL_LUIGI_X, 0, 60 * ONE_PIXEL, (line + 1) << 3, MOVE_STEADY);
    frame = MINI_BRO_UP;
    anim = MINI_BRO_WALK;
    update_frame();
    set_script(gBarrelLuigiTurnScript);
    line = 0;
}

/* Makes the two bars that mark the cursors' row and column, hidden at first. */
BarrelMarks::BarrelMarks(struct MiniObjList *list) : MiniObj(BARREL_OBJ_MARKS)
{
    struct Sprite *sprite;

    row = new (0, "K_CH", 0) MiniObj(BARREL_OBJ_ROW_MARK);
    list->append(row);
    row->create_sprite(4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_ROW_MARK, 2);
    row->pos.x = 110 * ONE_PIXEL;
    sprite = row->sprite;
    sprite->hold = 1;

    column = new (0, "K_CV", 0) MiniObj(BARREL_OBJ_COLUMN_MARK);
    list->append(column);
    column->create_sprite(4, SPRITE_BARREL_GAME, 0, BARREL_ANIM_COLUMN_MARK, 2);
    column->pos.z = 92 * ONE_PIXEL;
    sprite = column->sprite;
    sprite->hold = 1;

    hide();
}

/* Moves the bars to the cursors: x of the column, y of the row. They light up (animation 5) while A is
   held and the board isn't locked. */
void BarrelMarks::step(struct BarrelBoard *board, u32 x, u32 y)
{
    keep_frame();

    if ((gSys.keys[0].held & A_BUTTON) && !(board->flags & BARREL_BOARD_LOCKED))
        anim = MARKS_PRESSED;
    else
        anim = MARKS_IDLE;

    if (prevAnim != anim)
    {
        switch (anim)
        {
        case MARKS_PRESSED:
            row->sprite->hold = 0;
            column->sprite->hold = 0;
            row->sprite->endMode = ANIM_LOOP;
            column->sprite->endMode = ANIM_LOOP;
            break;

        case MARKS_IDLE:
            row->sprite->endMode = ANIM_HOLD_LAST;
            column->sprite->endMode = ANIM_HOLD_LAST;
            break;
        }
    }

    column->pos.x = x;
    row->pos.z = y - 5 * ONE_PIXEL;
}

/* Destroys the bars. */
BarrelMarks::~BarrelMarks() {}

/* Shows both bars. */
void BarrelMarks::show()
{
    row->show();
    column->show();
}

/* Hides both bars. */
void BarrelMarks::hide()
{
    row->hide();
    column->hide();
}

/* Makes the game: graphics, backgrounds and palettes, the text window, the two brothers, the bars,
   the clock and the board. On the first visit it greets the player and offers the tutorial first. */
BarrelGame::BarrelGame(u8 prio, const char *tag) : Task(prio, tag)
{
    u16 found;

    script_gates_open_all();
    timer.set(MINIGAME_FADE_FRAMES);
    new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_FROM_BLACK, MINIGAME_FADE_FRAMES);
    flags = 0;

    if (!game_flag_get(FLAG_BARREL_VISITED))
    {
        game_flag_set(FLAG_BARREL_VISITED, 1);
        flags |= BARREL_GAME_OFFER_TUTORIAL | BARREL_GAME_FIRST_TEXT;
    }

    if (game_flag_get(FLAG_BARREL_WON))
        flags |= BARREL_GAME_WON;

    /* the brothers, their cheers and their other poses, then the barrels and Bink */
    sprite_load_tiles(0, SPRITE_MINI_MARIO, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_MARIO, -1, 1);
    obj_palettes_load(0, SPRITE_MINI_MARIO, 0, 0, 0, &found, -1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI, -1, 1);
    obj_palettes_load(0, SPRITE_MINI_LUIGI, 0, 0, 0, &found, -1);
    sprite_load_tiles(0, SPRITE_MINI_MARIO_YES, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_MARIO_YES, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI_YES, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI_YES, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_MARIO_NOD, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_MARIO_NOD, -1, 1);
    sprite_load_tiles(0, SPRITE_MINI_LUIGI_NOD, -1, 1);
    sprite_load_tile_map(0, SPRITE_MINI_LUIGI_NOD, -1, 1);

    sprite_load_tiles(4, SPRITE_BARREL_GAME, -1, 1);
    sprite_load_tile_map(4, SPRITE_BARREL_GAME, -1, 1);
    obj_palettes_load(4, SPRITE_BARREL_GAME, 0, 0, 0, &found, -1);

    objs = new (0, "K_LS", 0) MiniObjList();
    window = new (0, "K_MS", 0) DialogWindow(1, 2, 23, 14);
    window->set_sound(SE_BINK_TALK);

    /* backgrounds: tiles at VRAM + 0 (BG2, BG3) and + 0x4000 (BG0), maps at + 0x7000 (BG2),
     * + 0x6800 (BG3) and + 0x7800 (BG0, cleared) */
    vram_load_packed(gBarrelTiles, BG_TILES(0, 0));
    vram_load_packed(gBarrelHudMap, HUD_MAP);
    vram_load_packed(gBarrelBoardMap, BOARD_MAP);
    vram_load_packed(gBarrelCellTiles, BG_TILES(1, 0));

    if (gSys.gbPlayer == 1)
    {
        vram_load_packed(gBarrelPalettesBright, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPaletteBright, BG_PALETTE(15));
    }
    else
    {
        vram_load_packed(gBarrelPalettes, BG_PALETTE(0));
        vram_load_packed(gBarrelCellPalette, BG_PALETTE(15));
    }

    CpuFill32(0, CELL_MAP, BG_MAP_SIZE);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(15);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(14);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(13);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON |
                      DISPCNT_OBJ_ON;

    struct BarrelDrawTask *drawTask = new (0, "K_DR", 0) BarrelDrawTask(8, "K_DR");
    this->drawTask = drawTask;
    this->drawTask->parent = this;
    state = BARREL_GAME_START;
    step = BARREL_MENU_ASK;

    objs->append(mario = new (0, "K_MA", 0) BarrelMario());

    objs->append(luigi = new (0, "K_LU", 0) BarrelLuigi());

    objs->append(marks = new (0, "K_CR", 0) BarrelMarks(objs));

    objs->append(clock = new (0, "K_OT", 0) BarrelClock());

    view = new (0, "K_SC", 0) Scroller(13);
    board = new (0, "K_PL", 0) BarrelBoard(objs);
    bestScore = BARREL_GAME_WIN_SCORE - 1;
    game_flag_set(FLAG_BARREL_NEW_BEST, 0);
    write_var(VAR_BARREL_BEST_SCORE, 0);
    board->bestScore = read_var(VAR_BARREL_RECORD);
    if (board->bestScore < BARREL_GAME_WIN_SCORE - 1)
        board->bestScore = BARREL_GAME_WIN_SCORE - 1;

    objs->place_sprites(0, 0);
    BG_PALETTE(0)[0] = 0;
    gSys.bgPalDirty = ALL_PALETTES; /* upload every palette */
}

/* One frame of the game. */
void BarrelGame::run()
{
    rand_between(0, 2);

    switch (state)
    {
    case BARREL_GAME_START:
        gSys.palMask = -1; /* reload every palette */
        music_play(0, SONG_MINIGAME, -1);
        state = BARREL_GAME_FADE_IN;
        /* fall through */

    case BARREL_GAME_FADE_IN:
        if (timer.tick())
            state = BARREL_GAME_MENU;
        break;

    case BARREL_GAME_MENU:
        menu();
        break;

    case BARREL_GAME_TUTORIAL:
        tutorial();
        break;

    case BARREL_GAME_PLAY:
        play();
        break;

    case BARREL_GAME_PAUSED:
        paused();
        break;

    case BARREL_GAME_FADE_OUT:
        if (timer.tick())
            state = BARREL_GAME_EXIT;
        break;

    case BARREL_GAME_EXIT:
        palette_fill(0);
        music_stop(0);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;

        if (this == NULL)
            return;

        delete this;
        return;

    default:
        break;
    }

    view->apply();
}

/* The menu before a game: a timed game, leave, practice or the tutorial. */
void BarrelGame::menu()
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    mario->run_script();
    luigi->run_script();
    bink = board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;

    switch (step)
    {
    case BARREL_MENU_ASK:
        if (window->update() != 0)
            break;
        if (!mario->is_done())
            break;

        this->flags &= ~(BARREL_GAME_NO_CLOCK | BARREL_GAME_AFTER_MENU_TUTORIAL);
        if (this->flags & BARREL_GAME_FIRST_TEXT)
        {
            window->say(gTextBarrelGreeting[gSys.lang], spot.x, spot.y, flags);
            step = BARREL_MENU_GREETING;
            break;
        }

        if (this->flags & BARREL_GAME_WON)
        {
            window->say(gTextBarrelAsk[gSys.lang], spot.x, spot.y, flags);
        }
        else
        {
            window->say(gTextBarrelFirstAsk[gSys.lang], spot.x, spot.y, flags);
            if (this->flags & BARREL_GAME_OFFER_TUTORIAL)
            {
                this->flags &= ~BARREL_GAME_OFFER_TUTORIAL;
                window->startChoice = BARREL_ANSWER_TUTORIAL - 1;
                window->choice = BARREL_ANSWER_TUTORIAL - 1;
            }
        }

        step = BARREL_MENU_ANSWER;
        break;

    case BARREL_MENU_GREETING:

        if (window->update() != 0)
            break;

        this->flags &= ~BARREL_GAME_FIRST_TEXT;
        step = BARREL_MENU_ASK;
        break;

    case BARREL_MENU_ANSWER:

        switch (window->update())
        {
        case BARREL_ANSWER_PLAY:
        {
            struct BarrelClock *clock;

            window->close(0);
            mario->start_script(gBarrelMarioToBoardScript);
            luigi->start_script(gBarrelLuigiToBoardScript);
            step = BARREL_MENU_START;

            board->reset_score();

            board->show_scores();
            clock = this->clock;
            clock->seconds = BARREL_GAME_SECONDS;
            clock->frames = 1;

            if (clock->visible)
                clock->draw();
            this->clock->draw();
            break;
        }

        case BARREL_ANSWER_LEAVE:
        case DIALOG_CANCEL:
            window->close(0);
            mario->start_script(gBarrelMarioNoScript);
            luigi->start_script(gBarrelLuigiNoScript);
            step = BARREL_MENU_LEAVE;
            break;

        case BARREL_ANSWER_PRACTICE:

            window->close(0);
            mario->start_script(gBarrelMarioPracticeScript);
            luigi->start_script(gBarrelLuigiPracticeScript);
            this->flags |= BARREL_GAME_NO_CLOCK;
            step = BARREL_MENU_PRACTICE;

            board->reset_score();

            board->hide_scores();
            break;

        case BARREL_ANSWER_TUTORIAL:
            window->close(0);
            mario->start_script(gBarrelMarioPracticeScript);
            luigi->start_script(gBarrelLuigiPracticeScript);
            this->flags |= BARREL_GAME_AFTER_MENU_TUTORIAL;
            step = BARREL_MENU_TUTORIAL;
            board->hide_scores();
            break;
        }
        break;

    case BARREL_MENU_PRACTICE:
        if (!mario->is_done())
            break;

        window->say(gTextBarrelNo[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_MENU_START;
        break;

    case BARREL_MENU_TUTORIAL:
        if (!mario->is_done())
            break;

        window->say(gTextBarrelRules[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_MENU_START;
        break;

    case BARREL_MENU_START:
        if (window->update() != 0)
            break;
        if (!mario->is_done())
            break;

        window->close(0);
        if (this->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            state = BARREL_GAME_TUTORIAL;
        else
            state = BARREL_GAME_PLAY;

        step = 0;
        break;

    case BARREL_MENU_LEAVE:
        if (!mario->is_done())
            break;

        window->say(gTextBarrelYes[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_MENU_GOODBYE;
        break;

    case BARREL_MENU_GOODBYE:
        if (window->update() != 0)
            break;

        window->close(0);
        timer.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        state = BARREL_GAME_FADE_OUT;
        break;
    }

    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* The tutorial: walking first, then a row to clear with Mario, then one with Luigi. */
void BarrelGame::tutorial()
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    mario->step(board);
    luigi->step(board);

    board->step(objs);
    view->step();
    marks->step(board, mario->pos.x, luigi->pos.z);
    switch (step)
    {
    case BARREL_TUTORIAL_DEAL:
        board->deal(gBarrelTutorialDeal1, 0, 1);
        board->flags |= BARREL_BOARD_NO_REFILL;
        step = BARREL_TUTORIAL_WAIT_DEAL;
        break;

    case BARREL_TUTORIAL_WAIT_DEAL:
        if (window->update() != 0)
            break;
        if (board->is_moving())
            break;

        window->say(gTextBarrelWalk[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_TUTORIAL_WALK_TEXT;
        break;

    case BARREL_TUTORIAL_WALK_TEXT:
        if (window->update() != 0)
            break;

        window->slide_to(240, 160, 10);
        step = BARREL_TUTORIAL_WALK_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_WALK_TEXT_AWAY:
        if (!window->slide_step())
            break;

        window->close(0);
        marks->show();

        board->flags &= ~BARREL_BOARD_LOCKED;
        mario->moves = luigi->moves = 0;

        /* BUG: ~ is missing. No other flag is set here, so it does no harm. */
        mario->flags &= BARREL_BRO_NO_MOVE;
        luigi->flags &= BARREL_BRO_NO_MOVE;
        mario->flags |= BARREL_BRO_NO_SLIDE;
        luigi->flags |= BARREL_BRO_NO_SLIDE;

        step = BARREL_TUTORIAL_WALK;
        break;

    case BARREL_TUTORIAL_WALK:
        if (mario->moves <= 9)
            break;
        if (luigi->moves <= 9)
            break;

        board->flags |= BARREL_BOARD_LOCKED;
        mario->go_home();
        luigi->go_home();
        mario->flags |= BARREL_BRO_NO_MOVE;
        luigi->flags |= BARREL_BRO_NO_MOVE;

        step = BARREL_TUTORIAL_GO_HOME;
        break;

    case BARREL_TUTORIAL_GO_HOME:
        if (!mario->is_done())
            break;
        if (!luigi->is_done())
            break;

        window->say(gTextBarrelNextBarrels[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_TUTORIAL_BARRELS_TEXT;
        break;

    case BARREL_TUTORIAL_BARRELS_TEXT:
        if (window->update() != 0)
            break;

        window->say(gTextBarrelMarioMoves[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_TUTORIAL_MARIO_TEXT;
        break;

    case BARREL_TUTORIAL_MARIO_TEXT:
        if (window->update() != 0)
            break;

        window->slide_to(240, 160, 10);
        step = BARREL_TUTORIAL_MARIO_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_MARIO_TEXT_AWAY:
        if (!window->slide_step())
            break;

        board->deal(gBarrelTutorialDeal2, 0, 0);
        board->flags &= ~BARREL_BOARD_LOCKED;
        mario->flags &= ~BARREL_BRO_NO_SLIDE;

        board->reset_score();

        step = BARREL_TUTORIAL_MARIO_PLAYS;
        break;

    case BARREL_TUTORIAL_MARIO_PLAYS:
        if (board->linesCleared == 0)
            break;
        if (board->is_moving())
            break;

        mario->start_script(gBarrelMarioTurnScript);
        window->say(gTextBarrelLuigiMoves[gSys.lang], spot.x, spot.y, flags);
        board->flags |= BARREL_BOARD_LOCKED;
        mario->flags |= BARREL_BRO_NO_SLIDE;

        step = BARREL_TUTORIAL_LUIGI_TEXT;
        break;

    case BARREL_TUTORIAL_LUIGI_TEXT:
        if (window->update() != 0)
            break;

        window->slide_to(240, 160, 10);
        step = BARREL_TUTORIAL_LUIGI_TEXT_AWAY;
        break;

    case BARREL_TUTORIAL_LUIGI_TEXT_AWAY:
        if (!window->slide_step())
            break;

        board->flags &= ~BARREL_BOARD_LOCKED;
        luigi->flags &= ~BARREL_BRO_NO_SLIDE;

        board->reset_score();

        step = BARREL_TUTORIAL_LUIGI_PLAYS;
        break;

    case BARREL_TUTORIAL_LUIGI_PLAYS:
        if (board->linesCleared == 0)
            break;
        if (board->is_moving())
            break;

        board->flags |= BARREL_BOARD_LOCKED;
        window->say(gTextBarrelGoodTeacher[gSys.lang], spot.x, spot.y, flags);
        mario->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;
        luigi->flags |= BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE;

        board->reset_score();

        step = BARREL_TUTORIAL_LAST_TEXT;
        break;

    case BARREL_TUTORIAL_LAST_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        board->flags |= BARREL_BOARD_LOCKED;
        board->flags &= ~BARREL_BOARD_NO_REFILL;
        mario->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        luigi->flags &= ~(BARREL_BRO_NO_SLIDE | BARREL_BRO_NO_MOVE);
        this->flags |= BARREL_GAME_NO_CLOCK;

        state = BARREL_GAME_PLAY;
        step = BARREL_PLAY_DEAL;
        break;
    }

    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* A game: deals the board, then plays until the clock runs out, or without a clock until START or 32
   cleared lines. Afterwards the result, the best score, and back to the menu; the first win ends the
   minigame. */
void BarrelGame::play()
{
    struct Sprite *bink;
    struct DialogSpot spot;
    u32 flags;

    bink = this->board->bink->sprite;
    spot.x = bink->x;
    spot.y = bink->y - 24;
    flags = 0;
    mario->step(this->board);
    luigi->step(this->board);

    this->board->step(objs);

    view->step();
    marks->step(this->board, mario->pos.x, luigi->pos.z);
    switch (step)
    {
    case BARREL_PLAY_DEAL:
        if (this->flags & BARREL_GAME_NO_CLOCK)
            window->open_plain(gTextBarrelPracticing[gSys.lang], 64, 136);
        if (this->flags & BARREL_GAME_AFTER_MENU_TUTORIAL)
            this->flags &= ~BARREL_GAME_AFTER_MENU_TUTORIAL;
        else
            this->board->deal(gBarrelDeal, 1, 1);

        step = BARREL_PLAY_WAIT_DEAL;
        break;

    case BARREL_PLAY_WAIT_DEAL:
        if (window->update() != 0)
            break;
        if (board->is_moving())
            break;

        marks->show();

        this->board->flags &= ~BARREL_BOARD_LOCKED;
        step = BARREL_PLAY_RUN;
        break;

    case BARREL_PLAY_RUN:

        if (this->flags & BARREL_GAME_NO_CLOCK)
        {
            struct BarrelBoard *board = this->board;

            if (board->linesCleared >= BARREL_PRACTICE_LINES)
            {
                board->flags |= BARREL_BOARD_LOCKED;

                marks->hide();

                step = BARREL_PLAY_PRACTICE_OVER;
                break;
            }

            if (gSys.keys[0].pressed & START_BUTTON)
            {
                board->flags |= BARREL_BOARD_LOCKED;

                marks->hide();

                step = BARREL_PLAY_PRACTICE_STOPPED;
            }
            break;
        }

        clock->step();

        if (clock->seconds != 0)
            break;

        marks->hide();

        this->board->flags |= BARREL_BOARD_LOCKED;
        step = BARREL_PLAY_TIME_UP;
        break;

    case BARREL_PLAY_PRACTICE_OVER:
        if (!mario->is_done())
            break;
        if (!luigi->is_done())
            break;
        if (board->is_moving())
            break;

        window->say(gTextBarrelTired[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_PLAY_TIRED_TEXT;
        break;

    case BARREL_PLAY_TIRED_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        this->board->bink->start_script(gBarrelBinkRestScript);
        step = BARREL_PLAY_BINK_RESTS;
        break;

    case BARREL_PLAY_BINK_RESTS:
        if (!this->board->bink->run_script())
            break;

        window->open_plain(gTextBarrelPracticing[gSys.lang], 64, 136);

        this->board->reset_score();

        step = BARREL_PLAY_RESUME;
        break;

    case BARREL_PLAY_PRACTICE_STOPPED:
        if (!mario->is_done())
            break;
        if (!luigi->is_done())
            break;
        if (board->is_moving())
            break;

        window->say(gTextBarrelAskQuit[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_PLAY_ASK_QUIT;
        break;

    case BARREL_PLAY_ASK_QUIT:
        switch (window->update())
        {
        case DIALOG_YES:
            window->close(0);
            mario->start_script(gBarrelMarioToBoardScript);
            luigi->start_script(gBarrelLuigiToBoardScript);
            this->board->empty();

            step = BARREL_PLAY_TO_MENU;
            break;

        case DIALOG_NO:
        case DIALOG_CANCEL:
            window->open_plain(gTextBarrelPracticing[gSys.lang], 64, 136);
            mario->start_script(gBarrelMarioNoScript);
            luigi->start_script(gBarrelLuigiNoScript);
            step = BARREL_PLAY_RESUME;
            break;
        }
        break;

    case BARREL_PLAY_RESUME:
        if (window->update() != 0)
            break;
        if (!mario->is_done())
            break;

        this->board->flags &= ~BARREL_BOARD_LOCKED;
        marks->show();

        step = BARREL_PLAY_RUN;
        break;

    case BARREL_PLAY_TO_MENU:
        if (board->is_moving())
            break;

        step = BARREL_MENU_ASK;
        state = BARREL_GAME_MENU;
        break;

    case BARREL_PLAY_TIME_UP:
        if (board->is_moving())
            break;

        window->say(gTextBarrelTimeUp[gSys.lang], spot.x, spot.y, flags);
        step = BARREL_PLAY_RESULT;
        break;

    case BARREL_PLAY_RESULT:
        if (window->update() != 0)
            break;
        if (board->is_moving())
            break;

        if (bestScore < this->board->score)
        {
            bestScore = this->board->score;
            write_var(VAR_BARREL_BEST_SCORE, bestScore);
            game_flag_set(FLAG_BARREL_NEW_BEST, 1);
        }

        if (this->flags & BARREL_GAME_WON)
        {
            clock->hide();
            window->close(0);
            this->board->empty();
            step = BARREL_PLAY_TO_MENU;
            break;
        }

        if (this->board->score >= BARREL_GAME_WIN_SCORE)
        {
            window->say(gTextBarrelWon[gSys.lang], spot.x, spot.y, flags);
            game_flag_set(FLAG_BARREL_WON, 1);
            this->flags |= BARREL_GAME_WON;
            step = BARREL_PLAY_WON_TEXT;
        }
        else
        {
            window->say(gTextBarrelLost[gSys.lang], spot.x, spot.y, flags);
            step = BARREL_PLAY_LOST_TEXT;
        }
        break;

    case BARREL_PLAY_LOST_TEXT:
        if (window->update() != 0)
            break;

        clock->hide();
        this->board->empty();
        step = BARREL_PLAY_TO_MENU;
        break;

    case BARREL_PLAY_WON_TEXT:
        if (window->update() != 0)
            break;

        window->close(0);
        timer.set(MINIGAME_FADE_FRAMES);
        new (0, "K_FA", 0) FadeTask(8, "K_FA", FADE_TO_BLACK, MINIGAME_FADE_FRAMES);
        state = BARREL_GAME_FADE_OUT;
        break;
    }

    objs->place_sprites(0, 0);
    sprites_step_anims();
}

/* Destroys the minigame and frees everything it made. The best score goes to the save. */
BarrelGame::~BarrelGame()
{
    write_var(VAR_BARREL_RECORD, board->bestScore);
    delete board;
    delete view;
    delete drawTask;

    delete window;
    delete objs;

    minigame_free_sprites();
    parent->resume();
}

/* Paused: START goes back to the game. */
void BarrelGame::paused()
{
    if (gSys.keys[0].pressed & START_BUTTON)
        state = BARREL_GAME_PLAY;
}

/* Draws the sprites of the frame: sorts them, then writes them to the OAM buffer. */
void BarrelDrawTask::run()
{
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
}
