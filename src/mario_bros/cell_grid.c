/* The grid of the playing field: what is solid at a place, and the scroll positions and scores at the
 * start */

#include "mario_bros/cell_grid.h"
#include "mario_bros/main.h"

void mb_free_cell_grid(void)
{
    struct MbField *field = &gMb.scene->field;

    if (field->cells)
    {
        mb_heap_free(&gMb.heap, field->cells);
        field->cells = NULL;
    }
}

/* The cell at a position in pixels */
u8 mb_cell_get(s16 x, s16 y)
{
    u8 *cells = gMb.scene->field.cells;

    if (x < 0)
        x += FIELD_WIDTH;
    if (x >= FIELD_WIDTH)
        x -= FIELD_WIDTH;
    x &= 0x1FF;

    if (y < 0)
        y = 0;

    x >>= 3;
    y >>= 3;
    return cells[y * CELL_COLUMNS + x];
}

void mb_cell32_put(u8 kind, u8 x, u8 y)
{
    u8 *cells = gMb.scene->field.cells;

    x >>= 3;
    y >>= 3;
    *(cells + y * CELL32_COLUMNS + x) = kind;
}

void mb_cell_set(u8 kind, s16 x, s16 y)
{
    u8 *cells = gMb.scene->field.cells;

    if (x < 0)
        x += FIELD_WIDTH;
    if (x >= FIELD_WIDTH)
        x -= FIELD_WIDTH;
    x = (x & 0x1FF) >> 3;

    if (y < 0)
        y = 0;
    *(cells + (y >> 3) * CELL_COLUMNS + x) = kind;
}

void mb_bg_scroll_to_regs(void)
{
    REG_BG0HOFS = gMb.scroll[0].x;
    REG_BG0VOFS = gMb.scroll[0].y;
    REG_BG1HOFS = gMb.scroll[1].x;
    REG_BG1VOFS = gMb.scroll[1].y;
    REG_BG2HOFS = gMb.scroll[2].x;
    REG_BG2VOFS = gMb.scroll[2].y;
    REG_BG3HOFS = gMb.scroll[3].x;
    REG_BG3VOFS = gMb.scroll[3].y;
}

void mb_reset_players(void)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        gMb.game->scores[i] = 0;
        gMb.game->lives[i] = 3;
        gMb.game->continueQueue[i] = 0;
    }

    gMb.game->redrawPanel = false;
    gMb.game->playersOver = 0;
}
