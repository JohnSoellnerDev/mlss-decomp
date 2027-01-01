/* Tiles, palettes and fades of the battle's screen. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_vram.h"
#include "effect/model_defs.h"
#include "struct/battle_params.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "text/get_font.h"

s8 gObjPaletteOwners[16];
void *gTileShapeRoutines; /* the RAM copy of tile_shape_routines */
void *gTileRectFill;      /* tile_rect_fill in it */

#define RLE_ROW_END 0xFF

/* Draws `count` pixels of a row, from number `first` of them on. It runs from the copy in gTileShapeRoutines. */
typedef void (*TileRunRoutine)(u32 *line, u8 pitch, s32 x, s32 count, const u32 *pixels, s32 first);

/* Copies a palette of 16 colors, two at a time, and adds a bit to each; no channel goes over its maximum. */
static void palette_brighten(u16 *to, const u16 *from)
{
    u32 add = TWICE(RGB(3, 2, 1));
    u32 max = TWICE(RGB(15, 15, 15));
    u32 *dst = (u32 *)to;
    const u32 *src = (const u32 *)from;

    for (s32 i = 0; i < 8; i++)
    {
        u32 colors = *src;
        /* the bit above each channel */
        u32 carry = ((((colors & add) << 1) + ((colors ^ add) & TWICE(RGB(30, 30, 30)))) & 0x84208420) >> 5;

        carry = (carry + max) ^ max;
        colors += add;
        *dst = (colors - carry) | carry;
        dst++;
        src++;
    }
}

/* Draws two tiles of a background layer as a sprite in front of everything, brightened: the ones at (x,
 * y, z). They are copied to OBJ VRAM at slot, their palette to a free OBJ palette. */
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot)
{
    s32 i;
    OamNode *oam;

    /* the point is turned into a screen position; the tiles are looked up with the layer's scroll */
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
    u16 bgcnt = BG_CNT_BUF(layer);
    s32 scrollX = BG_SCROLL_BUF(layer)[0] + 4;
    s32 col = (x + scrollX) / 8;
    s32 scrollY = BG_SCROLL_BUF(layer)[1] + 4;
    s32 row = (y + scrollY) / 8;
    u32 idx = col & 31;

    /* a map two screens wide: the right half lies further on in the map */
    if (bgcnt & BGCNT_TXT512x256)
    {
        col &= 63;
        if (col >= 32)
            idx += BG_MAP_SIZE / 2;
    }

    /* a map two screens high: the row counts 64 tiles */
    idx += (row & ((bgcnt & BGCNT_TXT256x512) ? 63 : 31)) * 32;
    u16 *map = BG_MAP((bgcnt >> 8) & 0x1F);
    u16 tile0 = map[idx];
    u16 tile1 = map[idx + 1];
    u8 *chars = BG_TILES((bgcnt >> 2) & 3, 0);

    /* the two tiles are copied to OBJ tiles at slot */
    u8 *objTiles = OBJ_TILES(0);
    MEM_COPY(chars + TILEMAP_TILE(tile0) * TILE_SIZE_4BPP, objTiles + slot * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    MEM_COPY(chars + TILEMAP_TILE(tile1) * TILE_SIZE_4BPP, objTiles + (slot + 1) * TILE_SIZE_4BPP,
             TILE_SIZE_4BPP);
    u32 pal = tile0 >> 12;

    /* an OBJ palette that already holds this background palette is used */
    for (i = 0; i < 16; i++)
    {
        if (gObjPaletteOwners[i] == pal)
            goto found;
    }

    /* No OBJ palette has it yet: take the last free one */
    for (i = 15; gObjPaletteOwners[i] != -1; i--)
        ;

    /* the OBJ palette is lent out and gets a brighter copy of the background palette */
    gActiveObjList->palSlots[i] = PAL_SLOT_LENT;
    palette_brighten(OBJ_PALETTE(i), BG_PALETTE(pal));
    gSys.objPalDirty |= 1 << i;

    gObjPaletteOwners[i] = pal;
found:
    /* the two tiles are drawn as one sprite, flipped as the first tile is */
    oam = gActiveObjList->oamCur;
    oam->attr0 = OAM_Y(y) | OAM_WIDE;
    oam->attr1 = OAM_X(x) | ((tile0 & (TILEMAP_HFLIP | TILEMAP_VFLIP)) << 2);
    oam->attr2 = (slot & 0x3FF) | OAM_PALETTE(i) | OAM_PRIORITY(2);
    oam->key = 0x8FFFFFFF;
    oam->attr3 = 0;

    gActiveObjList->oamUsed += 2;
    gActiveObjList->oamCur = oam->next;
}

/* The same for all tile shape routines. */
u8 *tile_shape_routines_load(u8 *buf)
{
    if (buf == NULL)
    {
        gTileShapeRoutines = tile_shape_routines;
        return NULL;
    }

    u8 *dst = (u8 *)(((u32)buf + 3) & -4);
    u8 *src = tile_shape_routines;
    u32 size = tile_shape_routines_end - src;
    CpuCopy16(src, dst, size);
    gTileShapeRoutines = dst;
    gTileRectFill = dst + (tile_rect_fill - tile_shape_routines);
    return dst + size;
}

/* Copies tile_rect_fill, the last of the tile shape routines, into IWRAM; returns the first free byte.
 * Without buf the one in ROM is used. */
u8 *tile_rect_fill_load(u8 *buf)
{
    if (buf == NULL)
    {
        gTileRectFill = tile_rect_fill;
        return NULL;
    }

    u8 *dst = (u8 *)(((u32)buf + 3) & -4);
    u8 *src = tile_rect_fill;
    u32 size = tile_shape_routines_end - src;
    CpuCopy16(src, dst, size);
    gTileRectFill = dst;
    return dst + size;
}

/* Draws a run-length coded picture into tiles, clipped at the top and bottom. A row is pairs of the pixels to
 * skip and to draw, ended by RLE_ROW_END; a length of 0 ends the picture. The pixels to draw come one after
 * the other from pixels, eight in a word. */
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, u32 x0, s32 row, const u32 *pixels, u8 *data)
{
    s32 drawn; /* the pixels taken from `pixels` so far */
    s32 len;
    u32 *line;
    s32 end;

    /* nothing to draw without a destination, pixels and data */
    if (dst == NULL || pixels == NULL || data == NULL || pitch < 0 || h < 0)
        return;

    /* the picture ends after h tiles of 8 rows each */
    end = h * 8;
    if (row >= end)
        return;

    /* the rows above the top are skipped, and nothing is drawn for them */
    drawn = 0;
    row--;
skip_row:
    row++;
    if (row >= 0)
        goto draw_row;

skip_run:
    /* a run to skip adds its length to the pixels already used */
    if (*data++ != RLE_ROW_END)
    {
        len = *data++;
        if (len == 0)
            return;

        drawn += len;
        goto skip_run;
    }

    goto skip_row;
next_row:
    /* the next row; the picture ends after its last one */
    row++;
    if (row >= end)
        return;

draw_row:
    /* the row's line in the tiles: 8 rows per tile */
    line = dst + (row & 7) + pitch * (row & ~7);
    s32 x = x0;

draw_run:
    len = *data++;
    if (len != RLE_ROW_END)
    {
        /* the run starts after the skipped pixels */
        x += len;
        len = *data++;
        if (len == 0)
            return;

        /* the run's pixels are drawn by its routine; drawn counts the pixels already used */
        ((TileRunRoutine)(gTileShapeRoutines + (tile_run_copy - tile_shape_routines)))(line, pitch, x, len,
                                                                                       pixels, drawn);
        drawn += len;
        goto draw_run;
    }

    goto next_row;
}

/* The speed (*outVx, *outVy) of a jump from the start to the end that is at its highest at topY, y
 * pointing down. Returns 0 when that is not possible. */
s32 jump_solve_speed(s32 *outVx, s32 *outVy, s32 startX, s32 startY, s32 endX, s32 endY, s32 topY,
                     s32 gravity)
{
    if (gravity <= 0)
        return 0;

    s32 v0 = startY - topY;
    s32 v1 = endY - topY;
    if (v0 <= 0 || v1 <= 0)
        return 0;

    v0 = gSqrt((v0 << 1) * gravity);
    *outVy = -v0;

    s32 dy = startY - endY;
    if (dy != 0)
    {
        v1 = gSqrt((v1 << 1) * gravity);
        *outVx = DIV((endX - startX) * (v0 - v1) - dy, dy << 1);
    }
    else
    {
        *outVx = DIV((endX - startX) * gravity, v0) / 2;
    }

    return 1;
}

/* Sets every color to the one the battle fades in from. */
void battle_fill_palettes(void)
{
    BattleParams *obj = gWorld->params;
    u32 fillValue = 0;

    if (obj != NULL)
        fillValue = obj->fadeColor;

    gMemFill(fillValue, BG_PALETTE(0), BG_PLTT_SIZE);
    fillValue |= fillValue << 16;
    gMemFill(fillValue, BG_PALETTE(0), PLTT_SIZE);

    gSys.bgPalDirty = ALL_PALETTES;
    gSys.objPalDirty = -1;
    gSys.palMask = -1;
}

/* Once nothing is going on any more, the palettes are no longer reloaded every frame. */
bool battle_setup_busy(void)
{
    u8 busy = is_unpacking();

    if (busy != 0)
        return true;

    gSys.palMask = busy;
    return false;
}

void battle_clear_bg_vram(void)
{
    gMemFill(0, BG_TILES(1, 0), 1152 * TILE_SIZE_4BPP);
    gMemFill(0, BG_MAP(30), 2 * BG_MAP_SIZE);
}

/* Fades in from the color of the battle's parameters. */
void battle_fade_in(void)
{
    BattleParams *obj = gWorld->params;
    u32 n = 0;

    if (obj != NULL)
        n = obj->fadeColor;
    gWorld->fader->fade_start(PALETTE_FADE_IN, n, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    gSys.palMask = -1;
}

bool battle_fade_running(void)
{
    if (gWorld->fader->fade_state() != PALETTE_FADE_NONE)
        return true;

    return false;
}

/* Marks in gObjPaletteOwners which OBJ palettes place_layer_tile may take (-1) and which not (-2). */
void layer_tile_find_free_palettes(void)
{
    for (s32 palette = 0; palette < 16; palette++)
    {
        gObjPaletteOwners[palette] = gActiveObjList->palSlots[palette] == OBJ_SLOT_FREE ||
                                             gActiveObjList->palSlots[palette] == PAL_SLOT_LENT
                                         ? -1
                                         : -2;
    }
}
