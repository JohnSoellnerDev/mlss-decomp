/* Slot puzzle minigame: the 6x6 grid of sliding tiles, its HUD counters, cursor and bonus phase
 * objects. */

#include "global.h"
#include "struct/effect_obj.h"
#include "struct/sys.h"
#include "struct/sprite_flags12.h"
#include "struct/slot_child.h"
#include "math/vec3_lerp.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "minigame/slot_puzzle.h"
#include "system/agb_main.h"
#include "stack_arg.h"
#include "minigame/jump_rope.h"
#include "scene/obj_blocks.h"
#include "system/link_window.h"
#include "text/text_window.h"

extern struct Sys gSys;
extern const s16 gLanguageRowOffsets[];

// The BG tilemap obj_draw_counter draws in (VRAM screen block 14, 32 cells a row). Its rows from
// 20 on are off screen and hold the pieces it copies: the digits 0-9 (2 cells high) at
// (16..25, 20), and the label in each language at the rows gLanguageRowOffsets gives.
#define COUNTER_MAP_WIDTH 32
#define COUNTER_MAP ((u16 *)(VRAM + 0x7000))
#define COUNTER_MAP_CELL(x, y) (COUNTER_MAP + (y) * COUNTER_MAP_WIDTH + (x))

extern const u8 gHeapTagHudCounterA[];
extern const u8 gHeapTagHudCounterB[];
extern const u8 gRowFillValuesLow[];
extern const u8 gRowFillValuesMid[];
extern const u8 gRowFillValuesCycle[];
void obj_setup_slot(void *obj, u32 x, u32 y, u32 z, u32 offset, SlotFlagArg flag);

struct Obj;

/* The sprite record of a grid piece (Obj.sprite). */
struct PieceSprite
{
    u8 filler0[0x12];
    u8 mode1 : 1;
    u8 mode2 : 2;      /* 1 while the counter's head animates */
    u8 bit3 : 1;
    u8 animDone : 1;
    u8 rest12 : 3;
    u8 filler13[0x1F - 0x13];
    u8 vis : 2;        /* 2: shown, 3: hidden */
    u8 rest1F : 6;
};

/* A grid piece (heap object made by obj_init_big). */
struct Piece
{
    u32 kind;
    u8 filler4[0x10 - 0x4];
    struct PieceSprite *sprite;
    u8 filler14[0x50 - 0x14];
    u16 depth;
    u16 state;         /* 1: dropping in, 2: flying out, 0: idle */
};

struct HudCounter
{
    struct Piece *sprite0;
    struct Piece *sprite1;
    struct Piece *slots[6][6];
    u8 filler98[0x10];
    s32 unkA8[6];      /* row clear timers */
    s32 unkC0[6];      /* column clear timers; spawn tick/row/col while refilling */
    s32 unkD8;         /* score */
    s32 unkDC;         /* best score */
    s32 level;
    s32 fillCount;
    u16 unkE8;
    u16 unkEA;
    u8 grid[6][6];
};

// A value placed in the grid, with the random key it is shuffled by.
struct FillEntry
{
    u16 value;
    u16 key;
};

// Draws the counter (obj->unk6C, 0-999) on the BG tilemap: the current language's 4x2-cell label
// at (23, 0) and the three digits, each 1x2 cells, at (25, 2), (26, 2) and (27, 2). Sets byte 0x74.
void obj_draw_counter(struct EffectObj *obj)
{
    u16 *label;
    u16 *dst;
    u16 *digitTile;
    u16 *pos;
    s32 n;
    s32 digit;

    *((u8 *)obj + 0x74) = 1;
    label = COUNTER_MAP + gLanguageRowOffsets[gSys.lang] * COUNTER_MAP_WIDTH;
    dst = COUNTER_MAP_CELL(23, 0);
    dst[0] = label[0];
    dst[1] = label[1];
    dst[2] = label[2];
    dst[3] = label[3];
    *COUNTER_MAP_CELL(23, 1) = label[COUNTER_MAP_WIDTH + 0];
    *COUNTER_MAP_CELL(24, 1) = label[COUNTER_MAP_WIDTH + 1];
    *COUNTER_MAP_CELL(25, 1) = label[COUNTER_MAP_WIDTH + 2];
    *COUNTER_MAP_CELL(26, 1) = label[COUNTER_MAP_WIDTH + 3];

    // hundreds
    n = obj->unk6C;
    digit = 0;
    while (n > 99)
    {
        n -= 100;
        digit++;
    }
    digitTile = COUNTER_MAP + digit;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(25, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
    // tens
    digit = 0;
    while (n > 9)
    {
        n -= 10;
        digit++;
    }
    digitTile = COUNTER_MAP + digit;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(26, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
    // ones
    digitTile = COUNTER_MAP + n;
    digitTile += 20 * COUNTER_MAP_WIDTH + 16;
    pos = COUNTER_MAP_CELL(27, 2);
    pos[0] = digitTile[0];
    pos[COUNTER_MAP_WIDTH] = digitTile[COUNTER_MAP_WIDTH];
}

/* Clears the object's byte at +0x74, then restores the counter's tiles: the 8 halfwords at VRAM
 * 0x0600700C are copied to 0x0600702E (through a register save) and written back to their
 * original rows, so the counter's graphics come back. */
void obj_restore_counter_tiles(struct EffectObj *obj)
{
    u16 *src;
    vu16 *dst;
    u16 tile0, tile1, tile2, tile3, tile4, tile5, tile6, tile7;

    *((u8 *)obj + 0x74) = 0;
    src = (u16 *)0x0600700C;
    dst = (vu16 *)0x0600702E;
    dst[0] = tile0 = src[0];
    dst[1] = tile1 = src[1];
    dst[2] = tile2 = src[2];
    dst[3] = tile3 = src[3];
    dst += 0x20;
    src += 0x20;
    *dst = tile4 = *src;
    dst++;
    src++;
    *dst = tile5 = *src;
    dst++;
    src++;
    *dst = tile6 = *src;
    dst++;
    src++;
    *dst = tile7 = *src;
    src += 0x30;
    src[0] = tile0;
    src[1] = tile1;
    src[2] = tile2;
    src[3] = tile3;
    src += 0x20;
    *(vu16 *)src = tile4;
    src++;
    *(vu16 *)src = tile5;
    src++;
    *(vu16 *)src = tile6;
    src++;
    *(vu16 *)src = tile7;
}

/* Sets up a HUD counter: its two sprites (added to list; sprite0 at scale 0x100), an empty 6x6 slot grid,
 * cleared row and column timers, score, best score and level, and unkE8 at 0x80. */
struct HudCounter *obj_create_hud_counter(struct HudCounter *obj, void *list)
{
    s32 i;
    s32 j;
    u16 *scalePtr;
    s32 scale;

    obj->sprite0 = (struct Piece *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagHudCounterA, 0), 2);
    list_insert(list, (struct Obj *)obj->sprite0);
    obj_create_sprite_10((struct Obj *)obj->sprite0, 4, 0x5009, 0, 5, 2);
    obj_set_fields_18((struct Obj *)obj->sprite0, 0xD000, 0, 0x4C00);
    scalePtr = (u16 *)((u8 *)obj->sprite0 + 0x50);
    scale = 0x100;
    *scalePtr = scale;
    obj->sprite1 = (struct Piece *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagHudCounterB, 0), 3);
    list_insert(list, (struct Obj *)obj->sprite1);
    obj_create_sprite_10((struct Obj *)obj->sprite1, 4, 0x5009, 0, 8, 3);
    obj_set_fields_18((struct Obj *)obj->sprite1, 0xFA00, 0, 0x9000);
    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < 6; j++)
        {
            obj->slots[i][j] = NULL;
        }
    }
    for (i = 0; i < 6; i++)
    {
        obj->unkA8[i] = 0;
    }
    for (i = 0; i < 6; i++)
    {
        obj->unkC0[i] = 0;
    }
    obj->unkE8 = 0x80;
    obj->unkDC = 0;
    obj->unkD8 = 0;
    obj->level = 0;
    obj->fillCount = 0;
    obj->unkEA = 0;
    return obj;
}

// Fills the 6x6 grid of a board from a 36-byte table. Each cell gets a random key; with
// shuffle set the cells are sorted by key, so the table's values land in random order.
// With reset set, the board's flags and column timers are cleared first.
void obj_build_jitter_table(struct HudCounter *obj, const u8 *src, u8 shuffle, u8 reset)
{
    struct FillEntry cells[36];
    struct FillEntry swap;
    s32 i;
    s32 j;

    if (reset)
    {
        obj->unkE8 |= 0x200;
        obj->unkE8 &= 0xFE80;
        obj->unkC0[0] = 0;
        obj->unkC0[1] = 0;
        obj->unkC0[2] = 0;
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
            obj->grid[i][j] = cells[i * 6 + j].value;
        }
    }
}

/* Places every occupied grid slot of the HUD counter: slot (row, col) goes to x =
 * 0x4600 + col * 0x1000 and to a row offset of (6 - row) * 16 counted from the top
 * row. Sets the counter's flag bits in unkE8 and marks unkC0[0] as set up. */
void obj_setup_slots_6x3(struct HudCounter *counter)
{
    s32 row;
    s32 col;

    counter->unkE8 |= 0x400;
    counter->unkE8 &= 0xFE80;
    for (row = 0; row < 6; row++)
    {
        for (col = 0; col < 6; col++)
        {
            if (counter->slots[row][col] != NULL)
                obj_setup_slot(counter->slots[row][col], 0x4600 + col * 0x1000, 0, 0x9A00, (6 - row) * 16, (u8)0);
        }
    }
    counter->unkC0[0] = 1;
}
/*
 * Refills one row of the board: each cell gets a random key and a value picked by level
 * (levels 0-7 use the low table, 8-15 the mid table, above that a table that rotates with
 * fillCount). The cells are then sorted by key, which shuffles them, and written into the row.
 */
void obj_fill_row_shuffled(struct HudCounter *obj, s32 row)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (obj->level <= 7)
            tier = 0;
        else if (obj->level <= 15)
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
            j = (obj->fillCount + i) & 7;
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
        obj->grid[row][i] = cells[i].value;
    obj->fillCount++;
}

/* Fills column col of the grid with six values, the column version of obj_fill_row_shuffled: the
 * value set depends on the level (low, mid, or cycling through gRowFillValuesCycle by fillCount).
 * The values are shuffled by random keys, then written down the column, and fillCount advances. */
void obj_fill_col_shuffled(struct HudCounter *obj, s32 col)
{
    struct FillEntry cells[6];
    struct FillEntry swap;
    s32 i;
    s32 j;
    s32 tier;

    for (i = 0; i < 6; i++)
    {
        cells[i].key = rand_scaled(0, 60000);
        if (obj->level <= 7)
            tier = 0;
        else if (obj->level <= 15)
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
            j = (obj->fillCount + i) & 7;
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
        obj->grid[i][col] = cells[i].value;
    obj->fillCount++;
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
static inline void piece_set_value(struct Piece *piece, u8 value)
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
        obj_load_record((struct RecObj *)piece->sprite, value - 1, 0, 0, 0);
    }
}

/* Starts a piece's clear animation. */
#define START_CLEAR_ANIM(piece) do { obj_load_record((struct RecObj *)(piece)->sprite, 4, 0, 0, 0); } while (0)

void obj_setup_move(void *obj, u32 x, u32 z, u32 y, s32 dist, s32 target, SlotFlagArg flag, SlotFlagArg useRam);
extern const u8 gHeapTagSpawnChild[];
extern const u8 gCounterScriptStage3[];
extern const u8 gCounterScriptStage4[];
void owner_update_children(struct HudCounter *obj, void *list)
{
    s32 result;
    s32 count;
    s32 col;
    s32 row;
    s32 lines;
    s32 colsCleared;
    s32 rowsCleared;
    u32 kind;
    struct Piece *piece;

    rowsCleared = 0;
    colsCleared = 0;
    lines = 0;
    for (row = 0; row < 6; row++)
    {
        for (col = 0; col < 6; col++)
        {
            if (obj->slots[row][col] != NULL)
                obj_script_step((struct BigObj *)obj->slots[row][col]);
        }
    }

    if (obj->unkE8 & 0x400)
    {
        for (row = 0, count = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
            {
                if (obj->slots[row][col] != NULL)
                {
                    if (obj_is_done((struct Obj *)obj->slots[row][col]))
                    {
                        obj_list_remove_call(list, (struct Obj *)obj->slots[row][col]);
                        obj->slots[row][col] = NULL;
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
            obj->unkC0[0] = 0;
            obj->unkE8 &= ~0x400;
        }
    }
    else if (obj->unkE8 & 0x200)
    {
        if (obj->unkC0[1] <= 5 && ++obj->unkC0[0] > 15)
        {
            row = obj->unkC0[1];
            col = obj->unkC0[2];
            if (obj->grid[row][col] != 0)
            {
                struct Piece *child = (struct Piece *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpawnChild, 0), 0);

                list_insert(list, (struct Obj *)child);
                obj_create_sprite_10((struct Obj *)child, 4, 0x5009, 0, 0, 2);
                obj_set_fields_18((struct Obj *)child, 0xC800, 0, 0x3400);
                obj_setup_move(child, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                child->depth = 5 - col;
                child->state = 1;
                piece_set_value(child, obj->grid[row][col]);
                obj->slots[row][col] = child;
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            if (++obj->unkC0[2] > 5)
            {
                set_slot_value(0xA7, -1);
                obj->unkC0[0] = 0;
                obj->unkC0[1]++;
                obj->unkC0[2] = 0;
            }
        }
        count = 0;
        for (row = 0; row < 6; row++)
        {
            for (col = 0; col < 6; col++)
            {
                if (obj->slots[row][col] != NULL && obj->slots[row][col]->state == 1)
                {
                    if (obj_is_done((struct Obj *)obj->slots[row][col]))
                    {
                        obj->slots[row][col]->state = 0;
                        obj->slots[row][col]->sprite->vis = 3;
                    }
                    else
                    {
                        count++;
                    }
                }
            }
        }
        if (obj->unkC0[1] > 5 && count == 0)
        {
            obj->unkE8 &= ~0x200;
            obj->unkC0[0] = obj->unkC0[1] = obj->unkC0[2] = 0;
            obj_load_record((struct RecObj *)obj->sprite0->sprite, 5, 0, 0, 0);
        }
    }
    else if (obj->unkE8 & 0x40)
    {
        if (obj->unkE8 & 1)
        {
            result = 0;
            for (row = 0; row < 6; row++)
            {
                if (obj->unkA8[row] == 0)
                    continue;
                for (col = 0; col < 6; col++)
                {
                    piece = obj->slots[row][col];
                    if (obj_is_done((struct Obj *)piece))
                    {
                        switch (piece->state)
                        {
                        case 1:
                            piece_set_value(piece, obj->grid[row][col]);
                            piece->sprite->vis = 2;
                            obj_set_fields_18((struct Obj *)piece, 0xC800, 0, 0x3400);
                            obj_setup_move(piece, 0x4600, 0, row * 0x1000 + 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                            piece->depth = 5 - col;
                            piece->state = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->vis = 3;
                            obj_setup_slot(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, col * 16, (u8)0);
                            piece->state = 0;
                            break;
                        }
                    }
                }
                if (--obj->unkA8[row] == 0)
                    result = 2;
                grid_draw_cells(8, row * 2 + 5, 6, 1, (obj->unkA8[row] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                set_slot_value(0xA7, -1);
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            else if (result == 2)
            {
                obj->unkE8 &= ~0x7F;
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 5, 0, 0, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (obj->sprite0->sprite->animDone)
            {
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 7, 0, 0, 0);
            }
        }
        else
        {
            result = 0;
            for (col = 0; col < 6; col++)
            {
                if (obj->unkC0[col] == 0)
                    continue;
                for (row = 0; row < 6; row++)
                {
                    piece = obj->slots[row][col];
                    if (obj_is_done((struct Obj *)piece))
                    {
                        switch (piece->state)
                        {
                        case 1:
                            piece_set_value(piece, obj->grid[row][col]);
                            piece->sprite->vis = 2;
                            obj_set_fields_18((struct Obj *)piece, 0xC800, 0, 0x3400);
                            obj_setup_move(piece, col * 0x1000 + 0x4600, 0, 0x3A00, -0x20, 0x20, (u8)0, (u8)0);
                            piece->depth = 5 - col;
                            piece->state = 2;
                            result = 1;
                            break;
                        case 2:
                            piece->sprite->vis = 3;
                            obj_setup_slot(piece, col * 0x1000 + 0x4600, 0, row * 0x1000 + 0x3A00, row * 16, (u8)0);
                            piece->state = 0;
                            break;
                        }
                    }
                }
                if (--obj->unkC0[col] == 0)
                    result = 2;
                grid_draw_cells(col * 2 + 8, 5, 1, 6, (obj->unkC0[col] >> 2) % 6 * 2);
            }
            if (result == 1)
            {
                set_slot_value(0xA7, -1);
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 6, 0, 0, 0);
                obj->sprite0->sprite->mode2 = 1;
            }
            else if (result == 2)
            {
                obj->unkE8 &= ~0x7F;
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 5, 0, 0, 0);
                grid_draw_cells(8, 5, 6, 6, 0);
            }
            else if (obj->sprite0->sprite->animDone)
            {
                obj_load_record((struct RecObj *)obj->sprite0->sprite, 7, 0, 0, 0);
            }
        }
    }
    else if (obj->unkE8 & 1)
    {
        for (row = 0; row < 6; row++)
        {
            if (obj->unkA8[row] != 0 && --obj->unkA8[row] == 0)
            {
                if (obj->unkE8 & 2)
                    obj_setup_row_slots_a((struct SlotObj *)obj, row);
                else
                    obj_setup_row_slots_b((struct SlotObj *)obj, row);
                break;
            }
        }
    }
    else if (obj->unkE8 & 8)
    {
        for (col = 0; col < 6; col++)
        {
            if (obj->unkC0[col] != 0 && --obj->unkC0[col] == 0)
            {
                if (obj->unkE8 & 0x10)
                    obj_setup_row_slots_c((struct SlotObj *)obj, col);
                else
                    obj_fill_slot_group((struct SlotObj *)obj, col);
                break;
            }
        }
    }

    if (!owner_has_children((struct OwnerSlots *)obj))
    {
        for (row = 0; row < 6; row++)
        {
            if (obj->slots[row][0] == NULL)
                continue;
            kind = obj->slots[row][0]->kind;
            for (count = 1; count < 6; count++)
            {
                if (obj->slots[row][count] == NULL || obj->slots[row][count]->kind != kind)
                    goto row_checked;
            }
        row_checked:
            if (count == 6)
            {
                for (col = 0; col < 6; col++)
                {
                    obj->slots[row][col]->kind = 8;
                    START_CLEAR_ANIM(obj->slots[row][col]);
                    obj_setup_slot(obj->slots[row][col], 0xA600, 0, row * 0x1000 + 0x3A00, (6 - col) * 16, (u8)0);
                    obj->slots[row][col]->state = 1;
                }
                obj->unkA8[row] = 0x82;
                obj->unkE8 |= 0x41;
                lines++;
                rowsCleared++;
                if (!(obj->unkE8 & 0x800))
                    obj_fill_row_shuffled(obj, row);
            }
        }
    }
    if (!owner_has_children((struct OwnerSlots *)obj))
    {
        for (col = 0; col < 6; col++)
        {
            if (obj->slots[0][col] == NULL)
                continue;
            kind = obj->slots[0][col]->kind;
            for (count = 1; count < 6; count++)
            {
                if (obj->slots[count][col] == NULL || obj->slots[count][col]->kind != kind)
                    goto col_checked;
            }
        col_checked:
            if (count == 6)
            {
                for (row = 0; row < 6; row++)
                {
                    obj->slots[row][col]->kind = 8;
                    START_CLEAR_ANIM(obj->slots[row][col]);
                    obj_setup_slot(obj->slots[row][col], col * 0x1000 + 0x4600, 0, 0x9A00, (6 - row) * 16, (u8)0);
                    obj->slots[row][col]->state = 1;
                }
                obj->unkC0[col] = 0x82;
                obj->unkE8 |= 0x48;
                lines++;
                colsCleared++;
                if (!(obj->unkE8 & 0x800))
                    obj_fill_col_shuffled(obj, col);
            }
        }
    }

    switch (lines)
    {
    case 0:
        break;
    case 1:
        obj->unkD8 += 1;
        break;
    case 2:
        obj->unkD8 += 4;
        break;
    case 3:
        if (obj->unkE8 & 0x1000)
            obj_set_table_fields((struct Obj *)obj->sprite1, (void *)gCounterScriptStage3);
        obj->unkD8 += 8;
        break;
    case 4:
        if (obj->unkE8 & 0x1000)
            obj_set_table_fields((struct Obj *)obj->sprite1, (void *)gCounterScriptStage4);
        obj->unkD8 += 16;
        break;
    }
    if (rowsCleared != 0)
        set_slot_value(0x7A, -1);
    else if (colsCleared != 0)
        set_slot_value(0x7B, -1);
    obj->level += lines;
    if (obj->unkE8 & 0x1000)
    {
        if (obj->unkD8 > obj->unkDC)
        {
            obj->unkDC = obj->unkD8;
            obj->unkE8 |= 0x100;
        }
        draw_two_numbers((struct SlotObj *)obj);
    }
    obj_script_step((struct BigObj *)obj->sprite1);
}

struct SlotLink
{
    u8 filler0[0x10];
    s16 offset;
    u8 filler12[2];
    void (*routine)(void *, u32);
};

struct SlotObj
{
    struct SlotChild *child0; /* the board's: its sprite holds the HUD text spot */
    u8 filler4[0xC - 0x4];
    const void *classPtr;
    u8 filler10[0x18 - 0x10];
    struct SlotLink *link;
    void *list1C;           /* the HUD's object list */
    void *window20;         /* the HUD's text window */
    u8 filler24[0x28 - 0x24];
    void *scriptA;          /* parts B and C, stepped every frame */
    void *scriptB;
    struct SlotObj *board;
    u8 filler34[0x38 - 0x34];
    void *shadowSrc;
    void *counters;         /* struct HudSprite */
    u32 timer40;
    u32 state;
    u32 stage48;            /* slot_hud_obj_run_stage's step */
    u8 filler4C[0x50 - 0x4C];
    u16 flags50;
    u8 filler52[0x56 - 0x52];
    u16 mode;
    u16 prevMode;
    u8 filler5A[0x6C - 0x5A];
    struct SlotChild *childA;
    struct SlotChild *childB;
    u8 filler74[0xA8 - 0x74];
    void *slotsA8[12];
    s32 numD8;
    s32 numDC;
    s32 numE0;
    u8 fillerE4[0xE8 - 0xE4];
    u16 flagsE8;
};

struct SlotOwner
{
    u8 filler0[0xE8];
    u16 state;
};
void obj_copy_mode_fields(struct Obj *obj);
struct BigObj;
struct BigObj *obj_init_big(struct BigObj *obj, u32 kind);
struct ObjList;
void list_insert(struct ObjList *list, struct Obj *obj);
void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio);

extern const u8 gClassEc78[];
extern const u8 gHeapTagSpritePair0[];
extern const u8 gHeapTagSpritePair1[];
extern u16 gUnk_02000050[];
struct Timer;
u8 timer_tick(struct Timer *timer);
void palette_fill(u16 color);
struct TweenObj;
void obj_copy_pos_to_shadow(struct TweenObj *obj);

struct HudSprite
{
    u8 filler0[0xC];
    const void *classPtr;
    u8 filler10[0x18 - 0x10];
    u32 unk18;
    u8 filler1C[0x20 - 0x1C];
    u32 unk20;
    u8 filler24[0x52 - 0x24];
    u16 unk52;      // the cursor's direction: 0 up, 2 right, 4 down, 6 left
    u8 filler54[0x56 - 0x54];
    u16 unk56;      // 1 once it starts a move
    u8 filler58[0x68 - 0x58];
    u32 unk68;
    s32 unk6C;      // the row or column the cursor is on (0-5)
    u32 unk70;      // number of moves
    u16 unk74;      // bit 0: no shifting the row/column, bit 1: no moving
};

// Where the slot puzzle's row cursor draws its 2x2 marks in the BG map (two map rows per board row).
#define SLOT_MAP ((u16 *)0x0600680C)
// Where the slot puzzle's column cursor draws its 2x2 marks in the BG map (two map columns per board column).
#define SLOT_COLUMN_MAP ((u16 *)0x06006900)

// The HUD's BG map (32 entries a row). Off screen it keeps the tiles the HUD copies from: each
// language's 4x2-tile labels at row gLanguageRowOffsets[lang], the digits 0-9 (2 tiles tall) at
// HUD_DIGITS.
#define HUD_MAP ((u16 *)0x06007000)
#define HUD_MAP_AT(row, col) (HUD_MAP + (row) * 32 + (col))
#define HUD_DIGITS 0x290

void obj_update_frame_flags(struct BigObj *obj);
u32 obj_script_step(struct BigObj *obj);
u8 gate_flag_set(u16 mask);
u8 obj_is_done(struct Obj *obj);
void obj_set_table_fields(struct Obj *obj, void *table);
extern const u8 gSlotHudUpScript[];
extern const u8 gSlotHudDownScript[];
extern const u8 gSlotHudLeftScript[];
extern const u8 gSlotHudRightScript[];

/* TRUE while any of the twelve slot objects is still alive. */
static inline u8 slots_in_use(struct SlotObj *obj)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if (obj->slotsA8[i] != 0)
            return TRUE;
    }
    return FALSE;
}

/* Two neighbouring slots of a group: one holds the object that is moving in, the other is the slot it
   fills. Which half is which depends on the group's direction (row_c fills from b into a, fill_slot_group
   from a into b). */
struct SlotPair
{
    void *a;
    u8 filler4[0x14];
    void *b;
};

/* Moves every object of row `group` one column to the left where that cell is empty (starting its
   slide with obj_setup_slot). If anything moved it claims slot 97 and sets the row's slotsA8 entry
   to 8, otherwise it releases slot 97 and clears the entry. */
void obj_setup_row_slots_a(struct SlotObj *obj, s32 group)
{
    u32 spawned;
    s32 col;

    spawned = 0;
    for (col = 1; col < 6; col++)
    {
        u32 row;
        u32 srcOfs;
        u32 dstOfs;
        u8 *cells;
        void **src;
        void **dst;
        u32 cur;

        row = group * 0x18;
        cells = (u8 *)obj + 8;
        dstOfs = row + (col - 1) * 4;
        dst = (void **)(cells + dstOfs);
        cur = (u32)*dst;
        srcOfs = col * 4;
        srcOfs += row;
        src = (void **)(cells + srcOfs);
        if (cur == 0 && *src != 0)
        {
            obj_setup_slot(*src, (col << 12) + 0x3600, 0, (group << 12) + 0x3A00, 8, (u8)cur);
            *dst = *src;
            ((struct SlotObj *)*dst)->flags50 = 6 - col;
            *src = (void *)cur;
            spawned++;
        }
    }
    if (spawned != 0)
    {
        obj_claim_slot_97((struct HudObj *)obj);
        obj->slotsA8[group] = (void *)8;
        obj->flagsE8 |= 3;
    }
    else
    {
        obj_release_slot_97((struct HudObj *)obj);
        obj->slotsA8[group] = (void *)spawned;
        obj->flagsE8 &= 0xFF80;
    }
}

void obj_setup_row_slots_b(struct SlotObj *obj, s32 group)
{
    u32 spawned;
    u8 *t;
    u32 shift;
    u32 order;
    void **s;
    s32 col;
    u32 ofs;
    u32 row;
    u8 *b;
    u32 cur;

    spawned = 0;
    col = 4;
    row = group * 0x18;
    order = 0x9600;
    ofs = row + 0x14;
    t = (u8 *)obj + 8;
    shift = group << 12;
    b = (u8 *)(row + (u32)t);
    s = (void **)(b + 0x10);
    for (; col >= 0; col--)
    {
        struct SlotObj **a = (struct SlotObj **)(t + ofs);
        void **next;

        cur = (u32)*a;
        if (cur == 0 && *s != 0)
        {
            obj_setup_slot(*s, order, 0, shift + 0x3A00, 8, (u8)cur);
            *a = *s;
            (*a)->flags50 = 4 - col;
            *s = (void *)cur;
            spawned++;
        }
        order -= 0x1000;
        ofs -= 4;
        next = s - 1;
        s = next;
    }
    if (spawned != 0)
    {
        obj_claim_slot_97((struct HudObj *)obj);
        obj->slotsA8[group] = (void *)8;
        obj->flagsE8 |= 5;
    }
    else
    {
        obj_release_slot_97((struct HudObj *)obj);
        obj->slotsA8[group] = (void *)spawned;
        obj->flagsE8 &= 0xFF80;
    }
}

/* One row group of the slot board: every empty slot among its five pairs takes the object waiting
   behind it (its flags50 gets the group's limit), and the group's count and flagsE8 bits are updated. */
void obj_setup_row_slots_c(struct SlotObj *obj, s32 group)
{
    struct SlotPair *pair;
    u8 *base;
    u8 *row;
    s32 i;
    u32 spawned;
    u32 shift;
    s32 limit;
    u32 ofs;
    u32 order;
    u32 cur;
    register void *next asm("r0");

    spawned = 0;
    cur = 0;
    ofs = group << 2;
    base = (u8 *)obj - 0x10;
    row = (u8 *)(ofs + (u32)base);
    pair = (struct SlotPair *)(row + 0x18);
    order = 0x3A00;
    shift = group << 12;
    limit = 5 - group;
    for (i = 4; i >= 0; i--)
    {
        cur = (u32)pair->a;
        if (cur == 0 && (next = pair->b) != 0)
        {
            obj_setup_slot(next, shift + 0x4600, 0, order, 8, (u8)cur);
            pair->a = pair->b;
            ((struct SlotObj *)pair->a)->flags50 = limit;
            pair->b = (void *)cur;
            spawned++;
        }
        pair = (struct SlotPair *)((u8 *)pair + 0x18);
        order += 0x1000;
    }
    if (spawned != 0)
    {
        u8 *counts;
        u16 flags;

        obj_claim_slot_97((struct HudObj *)obj);
        counts = (u8 *)obj + 0xC0;
        *(u32 *)(counts + ofs) = 8;
        flags = 0x18 | obj->flagsE8;
        obj->flagsE8 = flags;
    }
    else
    {
        u8 *counts;

        obj_release_slot_97((struct HudObj *)obj);
        counts = (u8 *)obj + 0xC0;
        *(u32 *)(counts + ofs) = spawned;
        obj->flagsE8 &= 0xFF80;
    }
}

/* Fills the empty slots of one group from the back: an empty slot takes the object waiting in its
   pair, which then moves into the slot. The group's counter becomes 8 (and the slot-97 sound is
   claimed) when anything moved, otherwise it is 0 and the sound is released. */
void obj_fill_slot_group(struct SlotObj *obj, s32 group)
{
    struct SlotPair *pair;
    u8 *pairBase;
    u8 *table;
    s32 i;
    u32 spawned;
    u32 slotShift;
    s32 row;
    u32 groupOfs;
    u32 order;
    u32 occupant;

    spawned = 0;
    i = 4;
    groupOfs = group << 2;
    table = (u8 *)obj + 8;
    pairBase = (u8 *)(groupOfs + (u32)table);
    pair = (struct SlotPair *)(pairBase + 0x60);
    order = 0x8A00;
    slotShift = group << 12;
    row = 5 - group;
    for (; i >= 0; i--)
    {
        occupant = (u32)pair->b;
        if (occupant == 0 && pair->a != 0)
        {
            obj_setup_slot(pair->a, slotShift + 0x4600, 0, order, 8, (u8)occupant);
            pair->b = pair->a;
            *(u16 *)((u8 *)pair->b + 0x50) = row;
            pair->a = (void *)occupant;
            spawned++;
        }
        pair = (struct SlotPair *)((u8 *)pair - 0x18);
        order -= 0x1000;
    }
    if (spawned != 0)
    {
        u8 *counters;
        u16 flags;

        obj_claim_slot_97((struct HudObj *)obj);
        counters = (u8 *)obj + 0xC0;
        *(u32 *)(counters + groupOfs) = 8;
        flags = 0x28 | *(u16 *)((u8 *)obj + 0xE8);
        *(u16 *)((u8 *)obj + 0xE8) = flags;
    }
    else
    {
        u8 *counters;

        obj_release_slot_97((struct HudObj *)obj);
        counters = (u8 *)obj + 0xC0;
        *(u32 *)(counters + groupOfs) = spawned;
        *(u16 *)((u8 *)obj + 0xE8) &= 0xFF80;
    }
}


/* Draws the HUD's two numbers (numD8 and numDC, 0-999) as three 2-tile-tall digits each, copied
   from the digit tiles at HUD_DIGITS: the upper one at row 5, the lower one at row 15, column 2. */
void draw_two_numbers(struct SlotObj *obj)
{
    u16 *src;
    u16 *dst;
    s32 value;
    s32 digit;

    value = obj->numD8;
    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    src = HUD_MAP + digit;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(5, 2);
    dst[0] = src[0];
    dst[0x20] = src[0x20];
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    src = HUD_MAP + digit;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(5, 3);
    dst[0] = src[0];
    dst[0x20] = src[0x20];
    src = HUD_MAP + value;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(5, 4);
    dst[0] = src[0];
    dst[0x20] = src[0x20];

    value = obj->numDC;
    digit = 0;
    while (value > 99)
    {
        value -= 100;
        digit++;
    }
    src = HUD_MAP + digit;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(15, 2);
    dst[0] = src[0];
    dst[0x20] = src[0x20];
    digit = 0;
    while (value > 9)
    {
        value -= 10;
        digit++;
    }
    src = HUD_MAP + digit;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(15, 3);
    dst[0] = src[0];
    dst[0x20] = src[0x20];
    src = HUD_MAP + value;
    src += HUD_DIGITS;
    dst = HUD_MAP_AT(15, 4);
    dst[0] = src[0];
    dst[0x20] = src[0x20];
}

/* Draws the labels of the HUD's two numbers in the current language, then the numbers. The upper
   number gets the 4x2 label at column 12 of the language's label row. For languages 2-4 the lower
   number gets the one at column 8; for the others column 8's label goes two rows higher and the
   lower number gets column 12's label too. */
void hud_update_tiles(struct SlotObj *obj)
{
    obj->flagsE8 |= 0x1000;
    switch (gSys.lang)
    {
    case 2:
    case 3:
    case 4:
    {
        u16 *label = HUD_MAP + gLanguageRowOffsets[gSys.lang] * 0x20;
        u16 *dst;

        label += 0xC;
        dst = HUD_MAP_AT(3, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(4, 0) = label[0x20];
        *HUD_MAP_AT(4, 1) = label[0x21];
        *HUD_MAP_AT(4, 2) = label[0x22];
        *HUD_MAP_AT(4, 3) = label[0x23];
    }
    {
        u16 *label = HUD_MAP + gLanguageRowOffsets[gSys.lang] * 0x20;
        u16 *dst;

        label += 8;
        dst = HUD_MAP_AT(13, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(14, 0) = label[0x20];
        *HUD_MAP_AT(14, 1) = label[0x21];
        *HUD_MAP_AT(14, 2) = label[0x22];
        *HUD_MAP_AT(14, 3) = label[0x23];
    }
        break;
    default:
    {
        u16 *label = HUD_MAP + gLanguageRowOffsets[gSys.lang] * 0x20;
        u16 *dst;

        label += 0xC;
        dst = HUD_MAP_AT(3, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(4, 0) = label[0x20];
        *HUD_MAP_AT(4, 1) = label[0x21];
        *HUD_MAP_AT(4, 2) = label[0x22];
        *HUD_MAP_AT(4, 3) = label[0x23];
    }
    {
        u16 *label = HUD_MAP + gLanguageRowOffsets[gSys.lang] * 0x20;
        u16 *dst;

        label += 8;
        dst = HUD_MAP_AT(11, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(12, 0) = label[0x20];
        *HUD_MAP_AT(12, 1) = label[0x21];
        *HUD_MAP_AT(12, 2) = label[0x22];
        *HUD_MAP_AT(12, 3) = label[0x23];
    }
    {
        u16 *label = HUD_MAP + gLanguageRowOffsets[gSys.lang] * 0x20;
        u16 *dst;

        label += 0xC;
        dst = HUD_MAP_AT(13, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(14, 0) = label[0x20];
        *HUD_MAP_AT(14, 1) = label[0x21];
        *HUD_MAP_AT(14, 2) = label[0x22];
        *HUD_MAP_AT(14, 3) = label[0x23];
    }
        break;
    }
    draw_two_numbers(obj);
}

/* Copies a 4x2 tile block of the HUD map from src to dst. */
static inline void hud_copy_block(u16 *src, u16 *dst)
{
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst[0x20] = src[0x20];
    dst[0x21] = src[0x21];
    dst[0x22] = src[0x22];
    dst[0x23] = src[0x23];
}

void obj_reset_hud_tiles(struct SlotObj *obj)
{
    obj->flagsE8 &= ~0x1000;
    hud_copy_block(HUD_MAP_AT(0, 6), HUD_MAP_AT(3, 0));
    {
        u16 *label = HUD_MAP_AT(0, 6);
        u16 *dst;

        dst = HUD_MAP_AT(11, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(12, 0) = label[0x20];
        *HUD_MAP_AT(12, 1) = label[0x21];
        *HUD_MAP_AT(12, 2) = label[0x22];
        *HUD_MAP_AT(12, 3) = label[0x23];
    }
    {
        u16 *label = HUD_MAP_AT(0, 6);
        u16 *dst;

        dst = HUD_MAP_AT(13, 0);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(14, 0) = label[0x20];
        *HUD_MAP_AT(14, 1) = label[0x21];
        *HUD_MAP_AT(14, 2) = label[0x22];
        *HUD_MAP_AT(14, 3) = label[0x23];
    }
    {
        u16 *label = HUD_MAP_AT(0, 6);
        u16 *dst;

        dst = HUD_MAP_AT(5, 2);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(6, 2) = label[0x20];
        *HUD_MAP_AT(6, 3) = label[0x21];
        *HUD_MAP_AT(6, 4) = label[0x22];
        *HUD_MAP_AT(6, 5) = label[0x23];
    }
    {
        u16 *label = HUD_MAP_AT(0, 6);
        u16 *dst;

        dst = HUD_MAP_AT(15, 2);
        dst[0] = label[0];
        dst[1] = label[1];
        dst[2] = label[2];
        dst[3] = label[3];
        *HUD_MAP_AT(16, 2) = label[0x20];
        *HUD_MAP_AT(16, 3) = label[0x21];
        *HUD_MAP_AT(16, 4) = label[0x22];
        *HUD_MAP_AT(16, 5) = label[0x23];
    }
}

/* Frame update of the slot puzzle's column cursor. Holding LEFT/RIGHT moves it to the column beside
   it (columns 0-5); holding A and pressing UP/DOWN shifts the whole column that way
   (obj_setup_row_slots_c moves it up, obj_fill_slot_group down) once no slot is still moving, and
   draws the column's arrow mark. While gate flag 1 is set the plain mark is drawn. */
void obj_update_slot(struct HudSprite *cursor, struct SlotObj *board)
{
    obj_copy_mode_fields((struct Obj *)cursor);
    obj_script_step((struct BigObj *)cursor);
    if (gate_flag_set(1))
    {
        s32 col = cursor->unk6C * 2 + 8;
        u16 *src = (u16 *)0x060068BC;
        u16 *dst = SLOT_COLUMN_MAP + col;

        dst[0] = src[0];
        dst[1] = src[1];
        dst[0x20] = *(u16 *)0x060068FC;
        dst[0x21] = *(u16 *)0x060068FE;
    }
    if (obj_is_done((struct Obj *)cursor) && !(board->flagsE8 & 0x80))
    {
        if ((gSys.keys[0].held & A_BUTTON) && (((u8)cursor->unk74 ^ 1) & 1))
        {
            cursor->unk52 = 4;
            if (!slots_in_use(board))
            {
                if (gSys.keys[0].pressed & DPAD_UP)
                {
                    obj_setup_row_slots_c(board, cursor->unk6C);
                    {
                        s32 col = cursor->unk6C * 2 + 8;
                        u16 *src = (u16 *)0x0600693C;
                        u16 *dst = SLOT_COLUMN_MAP + col;

                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[0x20] = *(u16 *)0x0600697C;
                        dst[0x21] = *(u16 *)0x0600697E;
                    }
                    obj_set_table_fields((struct Obj *)cursor, (void *)gSlotHudUpScript);
                }
                else if (gSys.keys[0].pressed & DPAD_DOWN)
                {
                    obj_fill_slot_group(board, cursor->unk6C);
                    {
                        s32 col = cursor->unk6C * 2 + 8;
                        u16 *src = (u16 *)0x060069BC;
                        u16 *dst = SLOT_COLUMN_MAP + col;

                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[0x20] = *(u16 *)0x060069FC;
                        dst[0x21] = *(u16 *)0x060069FE;
                    }
                    obj_set_table_fields((struct Obj *)cursor, (void *)gSlotHudDownScript);
                }
            }
        }
        else if (!(cursor->unk74 & 2))
        {
            if (gSys.keys[0].held & DPAD_LEFT)
            {
                if (cursor->unk6C > 0)
                {
                    cursor->unk6C--;
                    obj_setup_slot(cursor, (cursor->unk6C << 12) + 0x4800, 0, 0x2400, 8, (u8)0);
                    cursor->unk56 = 1;
                    cursor->unk52 = 6;
                    obj_script_step((struct BigObj *)cursor);
                    cursor->unk70++;
                }
            }
            else if (gSys.keys[0].held & DPAD_RIGHT)
            {
                if (cursor->unk6C <= 4)
                {
                    cursor->unk6C++;
                    obj_setup_slot(cursor, (cursor->unk6C << 12) + 0x4800, 0, 0x2400, 8, (u8)0);
                    cursor->unk56 = 1;
                    cursor->unk52 = 2;
                    obj_script_step((struct BigObj *)cursor);
                    cursor->unk70++;
                }
            }
            else
            {
                cursor->unk52 = 4;
            }
        }
    }
    obj_update_frame_flags((struct BigObj *)cursor);
}

/* Frame update of the slot puzzle's row cursor. Holding UP/DOWN moves it to the row above or below
   (rows 0-5); holding A and pressing LEFT/RIGHT shifts the whole row that way (once no slot is
   still moving) and draws the row's arrow mark. While gate flag 2 is set the plain mark is drawn. */
void obj_update_slot_2(struct HudSprite *cursor, struct SlotObj *board)
{
    obj_copy_mode_fields((struct Obj *)cursor);
    obj_script_step((struct BigObj *)cursor);
    if (gate_flag_set(2))
    {
        s32 col = cursor->unk6C * 0x40 + 0xC0;
        u16 *src = (u16 *)0x06006D04;
        u16 *dst = SLOT_MAP + col;

        dst[0] = src[0];
        dst[1] = src[1];
        dst[0x20] = *(u16 *)0x06006D44;
        dst[0x21] = *(u16 *)0x06006D46;
    }
    if (obj_is_done((struct Obj *)cursor) && !(board->flagsE8 & 0x80))
    {
        if ((gSys.keys[0].held & A_BUTTON) && (((u8)cursor->unk74 ^ 1) & 1))
        {
            cursor->unk52 = 2;
            if (!slots_in_use(board))
            {
                if (gSys.keys[0].pressed & DPAD_LEFT)
                {
                    obj_setup_row_slots_a(board, cursor->unk6C);
                    {
                        s32 col = cursor->unk6C * 0x40 + 0xC0;
                        u16 *src = (u16 *)0x06006D08;
                        u16 *dst = SLOT_MAP + col;

                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[0x20] = *(u16 *)0x06006D48;
                        dst[0x21] = *(u16 *)0x06006D4A;
                    }
                    obj_set_table_fields((struct Obj *)cursor, (void *)gSlotHudLeftScript);
                }
                else if (gSys.keys[0].pressed & DPAD_RIGHT)
                {
                    obj_setup_row_slots_b(board, cursor->unk6C);
                    {
                        s32 col = cursor->unk6C * 0x40 + 0xC0;
                        u16 *src = (u16 *)0x06006D0C;
                        u16 *dst = SLOT_MAP + col;

                        dst[0] = src[0];
                        dst[1] = src[1];
                        dst[0x20] = *(u16 *)0x06006D4C;
                        dst[0x21] = *(u16 *)0x06006D4E;
                    }
                    obj_set_table_fields((struct Obj *)cursor, (void *)gSlotHudRightScript);
                }
            }
        }
        else if (!(cursor->unk74 & 2))
        {
            if (gSys.keys[0].held & DPAD_UP)
            {
                if (cursor->unk6C > 0)
                {
                    cursor->unk6C--;
                    obj_setup_slot(cursor, 0x3000, 0, (cursor->unk6C << 12) + 0x3C00, 8, (u8)0);
                    cursor->unk56 = 1;
                    cursor->unk52 = 0;
                    obj_script_step((struct BigObj *)cursor);
                    cursor->unk70++;
                }
            }
            else if (gSys.keys[0].held & DPAD_DOWN)
            {
                if (cursor->unk6C <= 4)
                {
                    cursor->unk6C++;
                    obj_setup_slot(cursor, 0x3000, 0, (cursor->unk6C << 12) + 0x3C00, 8, (u8)0);
                    cursor->unk56 = 1;
                    cursor->unk52 = 4;
                    obj_script_step((struct BigObj *)cursor);
                    cursor->unk70++;
                }
            }
            else
            {
                cursor->unk52 = 2;
            }
        }
    }
    obj_update_frame_flags((struct BigObj *)cursor);
}

// Sets obj up as the HUD's sprite pair (class gClassEc78): two child objects, each with a sprite
// of sprite set 0x5009 (animations 0x11 and 0x10) and its flag bit 4 set (obj_update_sprite_mode
// clears it while A is held), placed at +0x18 = 0x6E00 and +0x20 = 0x5C00; both children go into
// list. Ends by releasing the children's sprite slots (obj_release_child_sprites).
struct SlotObj *obj_init_sprite_pair(struct SlotObj *obj, void *list)
{
    u8 *sprite;

    obj_init_big((struct BigObj *)obj, 0xA);
    obj->classPtr = gClassEc78;
    obj->childA = (struct SlotChild *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpritePair0, 0), 0xB);
    list_insert(list, (struct Obj *)obj->childA);
    obj_create_sprite_10((struct Obj *)obj->childA, 4, 0x5009, 0, 0x11, 2);
    obj->childA->unk18 = 0x6E00;
    sprite = obj->childA->sprite;
    sprite[0x12] |= 0x10;

    obj->childB = (struct SlotChild *)obj_init_big(heap_alloc2(0x6C, 0, gHeapTagSpritePair1, 0), 0xC);
    list_insert(list, (struct Obj *)obj->childB);
    obj_create_sprite_10((struct Obj *)obj->childB, 4, 0x5009, 0, 0x10, 2);
    obj->childB->unk20 = 0x5C00;
    sprite = obj->childB->sprite;
    sprite[0x12] |= 0x10;

    obj_release_child_sprites((struct HudObj *)obj);
    return obj;
}

/* Per-frame update of the HUD sprite pair (see obj_init_sprite_pair): mode 5 while A is held and
 * owner->state bit 7 is clear, else mode 0. On a change, mode 5 clears both sprites' flag bit 4
 * (set at init) and their 2-bit mode field, mode 0 sets that field to 1. Then childB->unk18 follows
 * x and childA->unk20 follows y - 0x500. */
void obj_update_sprite_mode(struct SlotObj *obj, struct SlotOwner *owner, u32 x, u32 y)
{
    obj_copy_mode_fields((struct Obj *)obj);
    if ((gSys.keys[0].held & A_BUTTON) && !(owner->state & 0x80))
        obj->mode = 5;
    else
        obj->mode = 0;
    if (obj->prevMode != obj->mode)
    {
        switch (obj->mode)
        {
        case 5:
            ((struct SpriteFlags12 *)(obj->childA->sprite + 0x12))->bit4 = 0;
            ((struct SpriteFlags12 *)(obj->childB->sprite + 0x12))->bit4 = 0;
            ((struct SpriteFlags12 *)(obj->childA->sprite + 0x12))->mode = 0;
            ((struct SpriteFlags12 *)(obj->childB->sprite + 0x12))->mode = 0;
            break;
        case 0:
            ((struct SpriteFlags12 *)(obj->childA->sprite + 0x12))->mode = 1;
            ((struct SpriteFlags12 *)(obj->childB->sprite + 0x12))->mode = 1;
            break;
        }
    }
    obj->childB->unk18 = x;
    obj->childA->unk20 = y - 0x500;
}

struct HudScene
{
    u8 filler0[0x18];
    const void *classPtr;
    void *list;
    void *window;
    void *task;
    void *spriteA;
    void *spriteB;
    void *hud;
    void *pair;
    void *clearBlock;
    void *counters;
    u32 timer40;
    u32 unk44;
    u32 unk48;
    u32 limit;
    u16 flags50;
};

struct HudTask
{
    u8 filler0[0x14];
    struct HudScene *scene;
    const void *classPtr;
    u32 unk1C;
    u32 unk20;
};

extern const u8 gClassScene[];
extern const u8 gClassTask[];
extern const u8 gClassSpriteA[];
extern const u8 gClassSpriteB[];
extern const u8 gClassCounter[];
extern const u8 gAnim9fc0[];
extern const u8 gHeapTagSceneList[];
extern const u8 gHeapTagHudWindow[];
extern const u8 gHeapTagHudTask[];
extern const u8 gHeapTagHudSpriteA[];
extern const u8 gHeapTagHudSpriteB[];
extern const u8 gHeapTagHudPair[];
extern const u8 gHeapTagHudCounters[];
extern const u8 gHeapTagHudCounterObj[];
extern const u8 gSpriteFrameBaseByMode[];
extern const u8 gMinigameResultLabels[];
extern const u8 gHudScreenMap7000[];
extern const u8 gHudScreenMap6800[];
extern const u8 gSparkleStars[];
extern const u8 gUnidentifiedDitherStrip0821b851[];
extern const u8 gUnidentifiedDitherStrip0821b735[];
extern const u8 gUnk_0821BA20[];
extern const u8 gUnk_0821BA44[];
extern u8 gUnk_02000080[];
extern u8 gUnk_02000260[];
void timer_init_default(struct Timer *timer);
void clear_gate_flags(void);
void timer_set(struct Timer *timer, u32 frames);
u8 get_flag_bit(u32 flagId);
void tween_groups_set_flag_bit(u16 index, u8 value);
void *obj_init_empty(struct Obj *obj);
void vram_load_packed(const u8 *src, void *dst);
void cpu_set(const void *src, void *dst, u32 control);
struct TweenObj *obj_clear(struct TweenObj *obj, u16 flags);
void obj_list_update_pos(struct ObjList *list, u32 camX, u32 camY);
void obj_set_frame_table(struct Obj *obj, void *table);

struct HudCounterObj
{
    u8 filler0[0xDC];
    s32 value;
};

/* Sprite of a HUD figure: sprite id, frame table and frame mode 2. */
static inline void hud_sprite_setup(struct HudSprite *sprite, u32 id)
{
    obj_create_sprite_10((struct Obj *)sprite, 0, id, 1, 0, 3);
    obj_set_frame_table((struct Obj *)sprite, (void *)gSpriteFrameBaseByMode);
    sprite->unk52 = 2;
    obj_update_frame_flags((struct BigObj *)sprite);
}

/* Builds a minigame scene: its task and timer, the sprite graphics it uses, the text window, the
   background graphics and display setup, the two brothers' sprites, the sprite pair, the
   counters and the HUD counter (which starts at the saved var 0x1CE2, at least 9). On the first
   visit (flag 0x1F2) it sets the scene's flags 0x11. */
struct HudScene *scene_build_hud(struct HudScene *scene, u8 prio, u8 *taskArg)
{
    u32 found;
    u32 zero;
    s32 spriteId;
    s32 noParent;
    struct Sys *sys;
    u16 winPrio;

    task_insert((struct ListNode *)scene, prio, taskArg);
    scene->classPtr = gClassScene;
    timer_init_default((struct Timer *)(&scene->timer40));
    clear_gate_flags();
    timer_set((struct Timer *)(&scene->timer40), 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnim9fc0, 0), 8, gAnim9fc0, 0, 0x20);
    scene->flags50 = 0;
    if (get_flag_bit(0x1F2) == 0)
    {
        tween_groups_set_flag_bit(0x1F2, 1);
        scene->flags50 |= 0x11;
    }
    if (get_flag_bit(0x1F3) != 0)
        scene->flags50 |= 8;

    // tiles and palettes of the sprites 0x1001, 0x1002, 0x105F, 0x107D, 0x105D, 0x107B and 0x5009
    spriteId = 0x1001;
    noParent = -1;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    find_or_alloc_obj_slots(0, spriteId, 0, 0, 0, &found, noParent);
    spriteId++;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    find_or_alloc_obj_slots(0, spriteId, 0, 0, 0, &found, noParent);
    spriteId += 0x5D;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    spriteId += 0x1E;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    spriteId -= 0x20;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    spriteId += 0x1E;
    lookup_or_alloc_13b4(0, spriteId, noParent, 1);
    lookup_or_alloc_14b8(0, spriteId, noParent, 1);
    spriteId = 0x5009;
    lookup_or_alloc_13b4(4, spriteId, noParent, 1);
    lookup_or_alloc_14b8(4, spriteId, noParent, 1);
    find_or_alloc_obj_slots(4, spriteId, 0, 0, 0, &found, noParent);

    scene->list = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagSceneList, 0));
    {
        void *window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagHudWindow, 0), 1, 2, 0x17, 0xE);
        scene->window = window;
        winPrio = 0x93;
        *(u16 *)((u8 *)window + 0xA2) = winPrio;
    }

    // backgrounds: tiles at VRAM + 0 (BG2, BG3) and + 0x4000 (BG0), maps at + 0x7000 (BG2),
    // + 0x6800 (BG3) and + 0x7800 (BG0, cleared)
    vram_load_packed(gMinigameResultLabels, (void *)VRAM);
    vram_load_packed(gHudScreenMap7000, (void *)(VRAM + 0x7000));
    vram_load_packed(gHudScreenMap6800, (void *)(VRAM + 0x6800));
    vram_load_packed(gSparkleStars, (void *)(VRAM + 0x4000));
    sys = &gSys;
    if (sys->linkMode == 1)
    {
        vram_load_packed(gUnidentifiedDitherStrip0821b851, gUnk_02000080);
        vram_load_packed(gUnk_0821BA44 + 1, gUnk_02000260);
    }
    else
    {
        vram_load_packed(gUnidentifiedDitherStrip0821b735, gUnk_02000080);
        vram_load_packed(gUnk_0821BA20, gUnk_02000260);
    }
    zero = 0;
    cpu_set(&zero, (void *)(VRAM + 0x7800), 0x05000200); // fill 0x200 words
    /* shadows of the display registers, written by address */
    *(u16 *)0x02000008 = 0xF04;  // BG0CNT: priority 0, tiles 0x4000, map 0x7800
    *(u16 *)0x0200000C = 0xE02;  // BG2CNT: priority 2, tiles 0, map 0x7000
    *(u16 *)0x0200000E = 0xD03;  // BG3CNT: priority 3, tiles 0, map 0x6800
    *(u16 *)0x02000000 = 0x1F40; // DISPCNT: mode 0, 1D sprites, BG0-3 and sprites on

    {
        struct HudTask *task = (struct HudTask *)heap_alloc2(0x24, 0, gHeapTagHudTask, 0);
        task_insert((struct ListNode *)task, 8, (u8 *)gHeapTagHudTask);
        task->classPtr = gClassTask;
        task->unk20 = 0;
        task->unk1C = 0;
        scene->task = task;
        task->scene = scene;
    }
    scene->unk44 = 0;
    scene->unk48 = 0;

    // the two brothers
    {
        void *list = scene->list;
        struct HudSprite *sprite = heap_alloc2(0x78, 0, gHeapTagHudSpriteA, 0);
        obj_init_big((struct BigObj *)sprite, 0);
        sprite->classPtr = gClassSpriteA;
        hud_sprite_setup(sprite, 0x1001);
        sprite->unk18 = 0x4800;
        sprite->unk20 = 0x2400;
        sprite->unk6C = 0;
        sprite->unk70 = 0;
        sprite->unk74 = 0;
        scene->spriteA = sprite;
        list_insert(list, (struct Obj *)sprite);
    }
    {
        void *list = scene->list;
        struct HudSprite *sprite = heap_alloc2(0x78, 0, gHeapTagHudSpriteB, 0);
        obj_init_big((struct BigObj *)sprite, 1);
        sprite->classPtr = gClassSpriteB;
        hud_sprite_setup(sprite, 0x1002);
        sprite->unk18 = 0x3000;
        sprite->unk20 = 0x3C00;
        sprite->unk6C = 0;
        sprite->unk70 = 0;
        sprite->unk74 = 0;
        scene->spriteB = sprite;
        list_insert(list, (struct Obj *)sprite);
    }
    {
        void *list = scene->list;
        void *pair = obj_init_sprite_pair(heap_alloc2(0x74, 0, gHeapTagHudPair, 0), scene->list);
        scene->pair = pair;
        list_insert(list, pair);
    }
    {
        void *list = scene->list;
        struct HudSprite *counters = heap_alloc2(0x78, 0, gHeapTagHudCounters, 0);
        obj_init_big((struct BigObj *)counters, 0xD);
        counters->classPtr = gClassCounter;
        obj_init_counters((struct HudObj *)counters);
        obj_restore_counter_tiles((struct EffectObj *)counters);
        scene->counters = counters;
        list_insert(list, (struct Obj *)counters);
    }
    scene->clearBlock = obj_clear(heap_alloc2(0x30, 0, gHeapTagHudCounterB, 0), 0xD);
    scene->hud = obj_create_hud_counter(heap_alloc2(0x110, 0, gHeapTagHudCounterObj, 0), scene->list);
    scene->limit = 9;
    tween_groups_set_flag_bit(0x1EC, 0);
    write_var(0x1CDC, 0);
    ((struct HudCounterObj *)scene->hud)->value = (u16)read_var(0x1CE2);
    if (((struct HudCounterObj *)scene->hud)->value <= 8)
        ((struct HudCounterObj *)scene->hud)->value = 9;
    obj_list_update_pos(scene->list, 0, 0);
    *(u16 *)gUnk_02000080 = 0;
    gSys.bgPalDirty = 0xFFFF; // upload every palette
    return scene;
}

// The slot HUD object's per-frame state machine: 0 reloads every palette and starts song 3 on music
// player 0, 1 waits out the timer, 2-5 run the HUD's stages, 6 waits again, and 7 blacks out the
// palette, stops the music, clears the BLDCNT/BLDY shadows and deletes the object.
void slot_hud_obj_run_state(struct SlotObj *obj)
{
    struct SlotLink *link;
    struct Sys *sys;
    u16 *blend;

    rand_scaled(0, 2);
    switch (obj->state)
    {
    case 0:
        sys = &gSys;
        sys->palMask = -1; /* reload every palette */
        set_slot_target(0, 3, -1);
        obj->state = 1;
        /* fall through */
    case 1:
        if (timer_tick((struct Timer *)(&obj->timer40)))
            obj->state = 2;
        break;
    case 2:
        slot_hud_obj_run_stage(obj);
        break;
    case 3:
        obj_phase_slide_a((struct SlideHud *)obj);
        break;
    case 4:
        obj_phase_count_b((struct SlideHud *)obj);
        break;
    case 5:
        slot_hud_obj_state4_if_flag8((struct HudObj *)obj);
        break;
    case 6:
        if (timer_tick((struct Timer *)(&obj->timer40)))
            obj->state = 7;
        break;
    case 7:
        palette_fill(0);
        slot_reset(0);
        blend = gUnk_02000050; /* BLDCNT shadow, then BLDY */
        *blend = 0;
        blend += 2;
        *blend = 0;
        if (obj == NULL)
            return;
        link = obj->link;
        link->routine((u8 *)obj + link->offset, 3); /* delete */
        return;
    default:
        break;
    }
    obj_copy_pos_to_shadow(obj->shadowSrc);
}

extern const u8 gText[];
extern const u8 gPartBScriptAfterARelease[];
extern const u8 gPartCScriptAfterARelease[];
extern const u8 gPartBScriptWindowLayout[];
extern const u8 gPartCScriptWindowLayout[];
extern const u8 gPartBScriptModes34[];
extern const u8 gPartCScriptModes34[];
/*
 * Runs the slot HUD's message stages: each stage waits for the window and the scripts to finish,
 * draws one line of text (from the language table in gText) above the board, then moves on.
 * Stage 2 picks the result: a win, a loss/lock, or one of the two mode results.
 */
void slot_hud_obj_run_stage(struct SlotObj *obj)
{
    s16 *anchor;
    s32 textX;
    s32 textY;
    u32 drawFlags;

    obj_script_step(obj->scriptA);
    obj_script_step(obj->scriptB);
    anchor = (s16 *)obj->board->child0->sprite;
    textX = anchor[0];
    textY = anchor[1] - 0x18;
    drawFlags = 0;
    switch (obj->stage48)
    {
    case 0:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (!obj_is_done(obj->scriptA))
            break;
        obj->flags50 &= 0xFFF9;
        if (obj->flags50 & 1)
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C590);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
            obj->stage48 = 1;
            break;
        }
        if (obj->flags50 & 8)
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C93C);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
        }
        else
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C928);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
            if (obj->flags50 & 0x10)
            {
                obj->flags50 &= 0xFFEF;
                ((struct HudSprite *)obj->window20)->unk6C = 3;
                ((struct HudSprite *)obj->window20)->unk68 = 3;
            }
        }
        obj->stage48 = 2;
        break;
    case 1:
    {
        s32 res = obj_flush_anim(obj->window20);

        if (res != 0)
            break;
        obj->flags50 &= 0xFFFE;
        obj->stage48 = res;
        break;
    }
    case 2:
    {
        s32 res = obj_flush_anim(obj->window20);

        switch (res)
        {
        case 1:
        {
            struct SlotObj *board;
            struct HudSprite *counters;

            obj_release_and_flush(obj->window20, 0);
            obj_set_table_fields(obj->scriptA, (void *)gPartBScriptAfterARelease);
            obj_set_table_fields(obj->scriptB, (void *)gPartCScriptAfterARelease);
            obj->stage48 = 6;
            board = obj->board;
            board->numD8 = 0;
            board->numE0 = 0;
            board->flagsE8 &= 0xFEFF;
            hud_update_tiles(obj->board);
            counters = obj->counters;
            counters->unk6C = 0xB4;
            counters->unk70 = res;
            if ((u8)counters->unk74 != 0)
                obj_draw_counter((struct EffectObj *)counters);
            obj_draw_counter(obj->counters);
            break;
        }
        case 2:
        case 999:
            obj_release_and_flush(obj->window20, 0);
            obj_set_table_fields(obj->scriptA, (void *)gPartBScriptWindowLayout);
            obj_set_table_fields(obj->scriptB, (void *)gPartCScriptWindowLayout);
            obj->stage48 = 7;
            break;
        case 3:
        {
            struct SlotObj *board;

            obj_release_and_flush(obj->window20, 0);
            obj_set_table_fields(obj->scriptA, (void *)gPartBScriptModes34);
            obj_set_table_fields(obj->scriptB, (void *)gPartCScriptModes34);
            obj->flags50 |= 4;
            obj->stage48 = 4;
            board = obj->board;
            board->numD8 = 0;
            board->numE0 = 0;
            board->flagsE8 &= 0xFEFF;
            obj_reset_hud_tiles(obj->board);
            break;
        }
        case 4:
            obj_release_and_flush(obj->window20, 0);
            obj_set_table_fields(obj->scriptA, (void *)gPartBScriptModes34);
            obj_set_table_fields(obj->scriptB, (void *)gPartCScriptModes34);
            obj->flags50 |= 2;
            obj->stage48 = 5;
            obj_reset_hud_tiles(obj->board);
            break;
        }
        break;
    }
    case 4:
        if (!obj_is_done(obj->scriptA))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C5E0);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
        }
        obj->stage48 = 6;
        break;
    case 5:
        if (!obj_is_done(obj->scriptA))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C680);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
        }
        obj->stage48 = 6;
        break;
    case 6:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        if (!obj_is_done(obj->scriptA))
            break;
        obj_release_and_flush(obj->window20, 0);
        if (obj->flags50 & 2)
            obj->state = 3;
        else
            obj->state = 4;
        obj->stage48 = 0;
        break;
    case 7:
        if (!obj_is_done(obj->scriptA))
            break;
        {
            void *win = obj->window20;
            const u32 *text = (const u32 *)(gText + 0x11C5CC);

            win_draw_text(win, (u8 *)text[gSys.lang], textX, textY, drawFlags);
        }
        obj->stage48 = 8;
        break;
    case 8:
        if (obj_flush_anim(obj->window20) != 0)
            break;
        obj_release_and_flush(obj->window20, 0);
        timer_set((struct Timer *)(&obj->timer40), 0x20);
        anim_task_start(heap_alloc2(0x24, 0, gAnim9fc0, 0), 8, gAnim9fc0, 1, 0x20);
        obj->state = 6;
        break;
    }
    obj_list_update_pos(obj->list1C, 0, 0);
    update_obj_list();
}
