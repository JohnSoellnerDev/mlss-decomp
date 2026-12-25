/* Tiles, palettes and fades of the battle's screen. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "effect/model_defs.h"
#include "gfx/palette_fader.h"
#include "struct/battle_params.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "text/get_font.h"

extern u8 gShadowShapeTiles[];

/* RAM copy of tile_rect_fill, copied by tile_shape_routines_load */
extern void *gTileRectFill;

/* RAM copy of tile_shape_routines */
extern void *gTileShapeRoutines;
extern s8 gObjPaletteOwners[];

void shadow_upload_tiles(void)
{
    queue_tile_upload(2, gShadowShapeTiles, BG_TILES(1, 0), -1, NULL, 0);
}

/* Copies a palette with a little added to every colour. Two colours are added at once; a channel that
 * overflows becomes 31. */
static inline void palette_brighten(u16 *to, u16 *from)
{
    s32 n;
    u32 add = TWICE(RGB(3, 2, 1));
    u32 fix = TWICE(RGB(15, 15, 15));
    u32 *dst = (u32 *)to;
    u32 *src = (u32 *)from;

    for (n = 0; n < 8; n++)
    {
        u32 c = *src;
        /* the bit above each channel */
        int carry = ((((c & add) << 1) + ((c ^ add) & TWICE(RGB(30, 30, 30)))) & 0x84208420) >> 5;

        carry = (carry + fix) ^ fix;
        c += add;
        *dst = (c - carry) | carry;
        dst++;
        src++;
    }
}

/* Draws two tiles of a background layer as a sprite in front of everything, brightened: the ones at (x,
 * y, z). They are copied to OBJ VRAM at slot, their palette to a free OBJ palette. */
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot)
{
    u16 bgcnt;
    s32 col;
    s32 row;
    u32 idx;
    u8 *objTiles;
    u8 *chars;
    u16 *map;
    u16 tile0;
    u16 tile1;
    u32 pal;
    s32 i;
    struct OamNode *oam;
    s32 scrollX;
    s32 scrollY;

    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
    bgcnt = BG_CNT_BUF(layer);
    scrollX = BG_SCROLL_BUF(layer)[0] + 4;
    col = (x + scrollX) / 8;
    scrollY = BG_SCROLL_BUF(layer)[1] + 4;
    row = (y + scrollY) / 8;
    idx = col & 31;

    if (bgcnt & BGCNT_TXT512x256)
    {
        col &= 63;
        if (col >= 32)
            idx += BG_MAP_SIZE / 2;
    }

    idx += (row & ((bgcnt & BGCNT_TXT256x512) ? 63 : 31)) * 32;
    map = BG_MAP((bgcnt >> 8) & 0x1F);
    tile0 = map[idx];
    tile1 = map[idx + 1];
    chars = BG_TILES((bgcnt >> 2) & 3, 0);
    objTiles = OBJ_TILES(0);
    MEM_COPY(chars + TILEMAP_TILE(tile0) * TILE_SIZE_4BPP, objTiles + slot * TILE_SIZE_4BPP, TILE_SIZE_4BPP);
    MEM_COPY(chars + TILEMAP_TILE(tile1) * TILE_SIZE_4BPP, objTiles + (slot + 1) * TILE_SIZE_4BPP,
             TILE_SIZE_4BPP);

    pal = tile0 >> 12;
    for (i = 0; i < 16; i++)
    {
        if (gObjPaletteOwners[i] == pal)
            goto found;
    }

    /* No OBJ palette has it yet: take the last free one */
    for (i = 15; gObjPaletteOwners[i] != -1; i--)
        ;

    gModelCtx->palSlots[i] = PAL_SLOT_LENT;
    palette_brighten(OBJ_PALETTE(i), BG_PALETTE(pal));
    gSys.objPalDirty |= 1 << i;
    gObjPaletteOwners[i] = pal;
found:

    oam = gModelCtx->oamCur;
    oam->attr0 = OAM_Y(y) | OAM_WIDE;
    oam->attr1 = OAM_X(x) | ((tile0 & (TILEMAP_HFLIP | TILEMAP_VFLIP)) << 2);
    oam->attr2 = (slot & 0x3FF) | OAM_PALETTE(i) | OAM_PRIORITY(2);
    oam->key = 0x8FFFFFFF;
    oam->attr3 = 0;
    gModelCtx->oamUsed += 2;
    gModelCtx->oamCur = oam->next;
}

/* Marks in gObjPaletteOwners which OBJ palettes place_layer_tile may take (-1) and which not (-2). */
void layer_tile_find_free_palettes(void)
{
    s32 palette;

    for (palette = 0; palette < 16; palette++)
    {
        gObjPaletteOwners[palette] =
            gModelCtx->palSlots[palette] == OBJ_SLOT_FREE || gModelCtx->palSlots[palette] == PAL_SLOT_LENT
                ? -1
                : -2;
    }
}

bool battle_fade_running(void)
{
    if (palette_fade_state(gWorld->fader) != PALETTE_FADE_NONE)
        return true;
    return false;
}

/* Fades in from the colour of the battle's parameters. */
void battle_fade_in(void)
{
    struct BattleParams *obj;
    u32 n;

    obj = gWorld->params;
    n = 0;
    if (obj != NULL)
        n = obj->fadeColour;
    palette_fade_start(gWorld->fader, PALETTE_FADE_IN, n, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    gSys.palMask = -1;
}

void battle_clear_bg_vram(void)
{
    MEM_FILL(0, BG_TILES(1, 0), 1152 * TILE_SIZE_4BPP);
    MEM_FILL(0, BG_MAP(30), 2 * BG_MAP_SIZE);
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

/* Sets every colour to the one the battle fades in from. */
void battle_fill_palettes(void)
{
    struct BattleParams *obj;
    u32 fillValue;

    obj = gWorld->params;
    fillValue = 0;
    if (obj != NULL)
        fillValue = obj->fadeColour;
    MEM_FILL(fillValue, BG_PALETTE(0), BG_PLTT_SIZE);
    fillValue |= fillValue << 16;
    MEM_FILL(fillValue, BG_PALETTE(0), PLTT_SIZE);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.objPalDirty = -1;
    gSys.palMask = -1;
}

/* The speed (*outVx, *outVy) of a jump from the start to the end that is at its highest at topY, y
 * pointing down. Returns 0 when that is not possible. */
s32 jump_solve_speed(s32 *outVx, s32 *outVy, s32 startX, s32 startY, s32 endX, s32 endY, s32 topY,
                     s32 gravity)
{
    s32 v0;
    s32 v1;
    s32 dy;

    if (gravity <= 0)
        return 0;

    v0 = startY - topY;
    v1 = endY - topY;
    if (v0 <= 0 || v1 <= 0)
        return 0;

    v0 = SQRT((v0 << 1) * gravity);
    *outVy = -v0;

    dy = startY - endY;
    if (dy != 0)
    {
        v1 = SQRT((v1 << 1) * gravity);
        *outVx = DIV((endX - startX) * (v0 - v1) - dy, dy << 1);
    }
    else
    {
        *outVx = DIV((endX - startX) * gravity, v0) / 2;
    }

    return 1;
}

#define RLE_ROW_END 0xFF

/* Draws a run-length coded picture into tiles, clipped at the top and bottom. A row is pairs of the pixels to
 * skip and to draw, ended by RLE_ROW_END; a length of 0 ends the picture. The pixels to draw come one after
 * the other from pixels, eight in a word. It goes on with jumps, because out of a loop the compiler would
 * move the address of the routine. */
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, u32 x0, s32 row, const u32 *pixels, u8 *data)
{
    s32 drawn; /* the pixels taken from `pixels` so far */
    s32 x;
    s32 len;
    u32 *line;
    s32 end;

    if (dst == NULL || pixels == NULL || data == NULL || pitch < 0 || h < 0)
        return;

    end = h * 8;
    if (row >= end)
        return;

    drawn = 0;
    row--;
skip_row:
    row++;
    if (row < 0)
    {
    skip_run:
        if (*data++ == RLE_ROW_END)
            goto skip_row;

        len = *data++;
        if (len == 0)
            return;

        drawn += len;
        goto skip_run;
    next_row:
        row++;
        if (row >= end)
            return;
    }

    line = dst + (row & 7) + pitch * (row & ~7);
    x = x0;
draw_run:
    len = *data++;
    if (len == RLE_ROW_END)
        goto next_row;

    x += len;
    len = *data++;
    if (len == 0)
        return;

    ((void (*)(u32 *, u8, s32, s32, const u32 *, s32))(
        gTileShapeRoutines + (tile_run_copy - tile_shape_routines)))(line, pitch, x, len, pixels, drawn);
    drawn += len;
    goto draw_run;
}

/* Copies tile_rect_fill, the last of the tile shape routines, into IWRAM; returns the first free byte.
 * Without buf the one in ROM is used. */
u8 *tile_rect_fill_load(u8 *buf)
{
    u32 size;
    u8 *dst;
    u8 *src;

    if (buf == NULL)
    {
        gTileRectFill = tile_rect_fill;
        return NULL;
    }

    dst = (u8 *)(((u32)buf + 3) & -4);
    src = tile_rect_fill;
    size = tile_shape_routines_end - src;
    CpuCopy16(src, dst, size);
    gTileRectFill = dst;

    return dst + size;
}

/* The same for all tile shape routines. */
u8 *tile_shape_routines_load(u8 *buf)
{
    u8 *dst;
    u8 *src;
    u32 size;
    u32 off;

    if (buf == NULL)
    {
        gTileShapeRoutines = tile_shape_routines;
        return NULL;
    }

    dst = (u8 *)(((u32)buf + 3) & -4);
    src = tile_shape_routines;
    size = tile_shape_routines_end - src;
    CpuCopy16(src, dst, size);
    gTileShapeRoutines = dst;
    gTileRectFill = dst + (off = tile_rect_fill - src);

    return dst + size;
}
