/* agbcc: -fno-builtin */
/* Party stats screen: tweens, window waves, stat numbers, OAM sprite helpers, and opening of
 * party menus. */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/pause_menu.h"
#include "struct/gear_row.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/bro_stats.h"
#include "struct/tile_info.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "menu/party_overview.h"
#include "menu/party_stats.h"
#include "menu/screen_redraw.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"
#include "menu/draw_sprite_inline.h"
#include "structs.h"
#include "menu/char_menu.h"
#include "system/save_game.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"

// BgLayer.state of the slider: odd while the slider moves, even while it rests.
enum SlideState
{
    SLIDE_MOVE_LEFT = 1,
    SLIDE_MOVE_RIGHT = 3,
};

// One OAM entry (attributes 0-2 and the affine parameter), as draw_number_tiles writes it
struct OamAttrs
{
    u32 y : 8;
    u32 affineMode : 2;
    u32 objMode : 2;
    u32 mosaic : 1;
    u32 bpp : 1;
    u32 shape : 2;
    u32 x : 9;
    u32 matrixNum : 5;
    u32 size : 2;
    u16 tileNum : 10;
    u16 priority : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

// First digit tile of each digit font (draw_decimal_sprites flags & 3)
struct DigitTileBases
{
    u32 tile[3];
};
extern const struct DigitTileBases gDigitTileBases;

extern const u16 gScreenLangTileTable[];
u32 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag);
extern const u8 gTimeTemplate[];

/* draw_sprite, inlined where it's called with constants: writes one OAM entry and returns the
 * next one, unless the sprite is entirely above the screen (y negative and below its height
 * from gTimeTemplate[shape][size]). */
static inline u16 *draw_sprite_inline_u(u16 *oam, s16 x, u16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio,
                                        u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gTimeTemplate, sizeof heights);
    if ((s16)y < 0 && y < heights[shape][size])
        return oam;
    attrY = y & 0xFF;
    attrX = x & 0x1FF;
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

extern const u8 gWindowWaveTable[];

/* One frame of the screen's window wave (drawn while waveFlag is set). The I/O register shadows at
   0x02000000 get: WIN0V (gWin0VShadow) top = gWindowWaveTable[frame of waveSrc] down to line 160;
   every 5th frame BLDALPHA (gBldAlphaShadow) one more step of EVB (blendHi, up to 8); and BG0VOFS
   (gBg0VOfsShadow) 0xE0, which after 16 frames speeds up on a parabola. After 26 frames the wave
   ends: BG0CNT (gBg0CntShadow) = 0x1A08 and BLDCNT/BLDALPHA (gBldCntShadow) cleared. Returns the
   frame mod 5. */
u32 screen_wave_frame(struct PauseMenu *screen)
{
    u8 wave[20];
    s32 scroll_y;
    u8 *frame;
    u8 *counter;
    vu16 *blend;
    u16 win0v;
    u32 step;
    register u32 phase asm("r0");

    memcpy(wave, gWindowWaveTable, 0x14);
    scroll_y = 0xE0;
    frame = &screen->pageTitle->frame;
    win0v = (wave[*frame] << 8) | 0xA0;
    gWin0VShadow = win0v;
    step = *frame;
    step %= 5;
    phase = step;
    if ((u8)step == 0)
    {
        counter = &screen->blendHi;
        if (++*counter > 8)
            *counter = 8;
        gBldAlphaShadow = (*counter << 8) | screen->blendLo;
    }
    counter = &screen->waveTimer;
    if (++*counter > 0x10)
    {
        scroll_y = (*counter - 0x10) * (*counter - 0x10) + 0xE0;
        if (scroll_y > 0x60 && *counter > 0x1A)
        {
            screen->busy = 0;
            gBg0CntShadow = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
            scroll_y = 0;
            blend = &gBldCntShadow;
            *blend++ = 0;
            *blend = 0;
        }
    }
    gBg0VOfsShadow = scroll_y;
    return phase;
}

void tween_move_to(screen, index, mode, relative, x, y, speed) struct PauseMenu *screen;
u8 index;
u32 mode;
u32 relative;
s32 x;
s32 y;
u16 speed;
{
    s32 dx;
    s32 dy;
    s32 dxPixels;
    s32 dyPixels;
    s32 angle;
    u32 spd = speed;

    x <<= 8;
    y <<= 8;
    if (relative == 1)
    {
        x += screen->tweens[index].x;
        y += screen->tweens[index].y;
    }
    screen->tweens[index].startX = screen->tweens[index].x;
    screen->tweens[index].startY = screen->tweens[index].y;
    screen->tweens[index].endX = x;
    screen->tweens[index].endY = y;
    dx = screen->tweens[index].endX - screen->tweens[index].startX;
    dy = screen->tweens[index].startY - screen->tweens[index].endY;
    dxPixels = dx / 0x100;
    dyPixels = dy / 0x100;
    if (dx < -0x1000 || dx > 0x1000 || dy < -0x1000 || dy > 0x1000)
    {
        dx = dxPixels;
        dy = dyPixels;
    }
    angle = (u16)arc_tan2((s16)dy, (s16)dx);
    screen->tweens[index].angle = angle / 0x100 + ((angle / 0x80) & 1);
    if (mode == 1)
    {
        u16 s;
        s32 vel;
        s16 v;

        if ((s16)spd == 0)
            s = screen->tweens[index].speed;
        else
            s = spd;
        vel = (s16)s;
        v = (gSineTable[screen->tweens[index].angle] * vel) / 0x4000 +
            (((gSineTable[screen->tweens[index].angle] * vel) / 0x2000) & 1);
        screen->tweens[index].velX = v;
        v = -((gCosineTable[screen->tweens[index].angle] * vel) / 0x4000 +
              (((gCosineTable[screen->tweens[index].angle] * vel) / 0x2000) & 1));
        screen->tweens[index].velY = v;
        screen->tweens[index].stepX = screen->tweens[index].velX;
        screen->tweens[index].stepY = screen->tweens[index].velY;
    }
    else
    {
        s32 vel;

        screen->tweens[index].duration = spd;
        vel = (s16)((SQRT(dxPixels * dxPixels + dyPixels * dyPixels) << 8) / screen->tweens[index].duration);
        screen->tweens[index].stepX = (gSineTable[screen->tweens[index].angle] * vel) / 0x4000;
        screen->tweens[index].stepY = -((gCosineTable[screen->tweens[index].angle] * vel) / 0x4000);
    }
    do
    {
        screen->tweens[index].frame = 0;
    } while (0);
    screen->tweens[index].mode = mode;
}

/*
 * Advances one of the screen's tweens by a frame. Mode 2 (interpolate) moves from start to end over
 * `duration` frames; any other active mode moves by its velocity, and each axis stops at its end once it
 * gets there. Returns 1 when the tween has just finished, 0 while it is still moving, and 0xFF when it is
 * idle (no mode set).
 */
u8 tween_step(struct PauseMenu *screen, u8 index)
{
    u8 done;

    if (screen->tweens[index].shown && screen->tweens[index].mode != 0)
    {
        screen->tweens[index].frame++;
        if (screen->tweens[index].mode == 2)
        {
            screen->tweens[index].x =
                screen->tweens[index].startX +
                DIV((screen->tweens[index].endX - screen->tweens[index].startX) * screen->tweens[index].frame,
                    screen->tweens[index].duration);
            screen->tweens[index].y =
                screen->tweens[index].startY +
                DIV((screen->tweens[index].endY - screen->tweens[index].startY) * screen->tweens[index].frame,
                    screen->tweens[index].duration);
            screen->tweens[index].sprite->x = screen->tweens[index].x / 256;
            screen->tweens[index].sprite->y = screen->tweens[index].y / 256;
            if (screen->tweens[index].frame >= screen->tweens[index].duration)
            {
                screen->tweens[index].duration = 0;
                screen->tweens[index].stepX = 0;
                screen->tweens[index].stepY = 0;
                screen->tweens[index].mode = 0;
                return 1;
            }
        }
        else
        {
            screen->tweens[index].x += screen->tweens[index].velX;
            screen->tweens[index].y += screen->tweens[index].velY;
            screen->tweens[index].sprite->x = screen->tweens[index].x / 256;
            screen->tweens[index].sprite->y = screen->tweens[index].y / 256;
            done = 0;
            if ((screen->tweens[index].endX >= screen->tweens[index].startX &&
                 screen->tweens[index].endX - 0x100 <= screen->tweens[index].x) ||
                (screen->tweens[index].endX <= screen->tweens[index].startX &&
                 screen->tweens[index].endX + 0x100 >= screen->tweens[index].x))
            {
                screen->tweens[index].x = screen->tweens[index].endX;
                screen->tweens[index].sprite->x = screen->tweens[index].x / 256;
                done = 1;
            }
            if ((screen->tweens[index].endY >= screen->tweens[index].startY &&
                 screen->tweens[index].endY - 0x100 <= screen->tweens[index].y) ||
                (screen->tweens[index].endY <= screen->tweens[index].startY &&
                 screen->tweens[index].endY + 0x100 >= screen->tweens[index].y))
            {
                screen->tweens[index].y = screen->tweens[index].endY;
                screen->tweens[index].sprite->y = screen->tweens[index].y / 256;
                done |= 2;
            }
            if (done == 3)
            {
                screen->tweens[index].duration = 0;
                screen->tweens[index].stepX = 0;
                screen->tweens[index].stepY = 0;
                screen->tweens[index].mode = 0;
                return 1;
            }
        }
    }
    return screen->tweens[index].mode == 0 ? 0xFF : 0;
}

// Copies the drawing state of each of the screen's 12 tweens' sprites (position,
// tile and palette, flag bits) into the tween's saved fields.
void tween_save_sprite_state(struct PauseMenu *screen)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if (screen->tweens[i].height != 0)
        {
            screen->tweens[i].savedX = screen->tweens[i].sprite->x;
            screen->tweens[i].savedY = screen->tweens[i].sprite->y;
            screen->tweens[i].savedSpriteId = SPRITE_ID(screen->tweens[i].sprite);
            screen->tweens[i].savedSpeed = screen->tweens[i].speed;
            screen->tweens[i].savedAnim = screen->tweens[i].sprite->animCount;
            screen->tweens[i].savedFrame = screen->tweens[i].sprite->frameCount;
            screen->tweens[i].savedHeight = screen->tweens[i].height;
            screen->tweens[i].savedAnimSpeed = screen->tweens[i].sprite->animSpeed;
            screen->tweens[i].savedShown = screen->tweens[i].shown;
            screen->tweens[i].savedHold = screen->tweens[i].sprite->flags.bits.hold;
            screen->tweens[i].savedFlipX = screen->tweens[i].sprite->oam.bits.flipX;
            screen->tweens[i].savedPrio0 = screen->tweens[i].sprite->priority.bits.prio0;
            screen->tweens[i].savedPrio1 = screen->tweens[i].sprite->priority.bits.prio1;
            screen->tweens[i].savedPrio2 = screen->tweens[i].sprite->priority.bits.prio2;
            screen->tweens[i].savedPrio3 = screen->tweens[i].sprite->priority.bits.prio3;
            screen->tweens[i].savedDepth = screen->tweens[i].sprite->depth;
        }
    }
}

/* Draws the level of both brothers (party entries 0x3C bytes apart). */
static inline u16 *bro_levels_draw(u16 *oam)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        oam = draw_decimal_sprites(8, gParty->bros[i].level, oam, 0xA8 - i * 0x60, 0x38, 2, -1, -1);
    }
    return oam;
}

// Per-frame update of the menu screen: steps transitions, slides the slider,
// repositions the current page's sprites, then draws the page into OAM.
void screen_view_update(struct Task *task)
{
    struct PauseMenu *screen;
    u16 langTiles[5];
    u16 *oam;
    s32 i;
    s32 j;
    s32 k;
    u32 flag222a;
    u32 flag220;
    u32 flag222b;

    memcpy(langTiles, gScreenLangTileTable, 0xA);
    screen = (struct PauseMenu *)task->parent;
    oam = gSys.oamCur;
    if (screen->task.state <= 4)
    {
        return;
    }
    if (screen->transActive != 0)
    {
        menu_transition_step(screen);
    }
    if (screen->redraw != 0)
    {
        screen_pending_redraw(screen);
    }
    if (!gSys.oamHold)
    {
        if (screen->layers->state == SLIDE_MOVE_LEFT)
        {
            if (!screen->cursor->flags.bits.refresh)
            {
                obj_release_slots(screen->cursor);
            }
            obj_release_slots(screen->bros[0]);
            obj_release_slots(screen->bros[1]);
            screen->title->y -= screen->slideStep;
            if (screen->slideMin > screen->title->y)
            {
                screen->title->y = screen->slideMin;
            }
        }
        else if (screen->layers->state == SLIDE_MOVE_RIGHT)
        {
            obj_release_slots(screen->cursor);
            obj_release_slots(screen->bros[0]);
            obj_release_slots(screen->bros[1]);
            screen->title->y += screen->slideStep;
            if (screen->slideMax < screen->title->y)
            {
                screen->title->y = screen->slideMax;
            }
        }

        if (screen->transActive != 0)
        {
            switch (screen->page)
            {
            case PAUSE_PAGE_ITEMS:
                screen->cursor->x = 0x4E;
                screen->cursor->y = screen->itemRow[screen->itemList] * 0xB + 0xC;
                if (screen->itemCount[screen->itemList] != 0)
                {
                    sprite_update_cd0(screen->cursor);
                }
                screen->bros[0]->x = 0x84;
                screen->bros[1]->x = 0x14;
                screen->bros[0]->y = 0x7C;
                screen->bros[1]->y = 0x7C;
                sprite_update_cd0(screen->bros[0]);
                sprite_update_cd0(screen->bros[1]);
                break;
            case PAUSE_PAGE_GEAR:
                obj_load_record(screen->bro, screen->gearBro + 1, 0, NULL, 0);
                sprite_update_cd0(screen->bro);
                screen->cursor->x = 0x68;
                flag222a = test_flag(gSaveData->roomFlags, NULL, 0x222);
                flag220 = test_flag(gSaveData->roomFlags, NULL, 0x220);
                flag222b = test_flag(gSaveData->roomFlags, NULL, 0x222);
                {
                    s32 left = 0x2C;

                    screen->cursor->y = left - (u8)flag222a * 8 - (u8)flag220 * 16 +
                                        screen->gearList * (0x20 - (u8)flag222b * 8);
                }
                sprite_update_cd0(screen->cursor);
                break;
            case PAUSE_PAGE_STATUS:
                obj_load_record(screen->bro, screen->statusBro + 1, 0, NULL, 0);
                sprite_update_cd0(screen->bro);
                break;
            case PAUSE_PAGE_MAP:
                for (i = 0; i < 2; i++)
                {
                    if (screen->marks[i] != NULL)
                    {
                        sprite_update_cd0(screen->marks[i]);
                    }
                }
                if (screen->mark != NULL)
                {
                    sprite_update_cd0(screen->mark);
                }
                for (j = 0; j < 4; j++)
                {
                    if (screen->keys[j] != NULL)
                    {
                        sprite_update_cd0(screen->keys[j]);
                    }
                }
                for (k = 0; k < 7; k++)
                {
                    if (screen->beans[k] != NULL)
                    {
                        sprite_update_cd0(screen->beans[k]);
                    }
                }
                if (screen->mapForm != 0xFF)
                {
                    setup_obj_10bc(screen->cursor, 7, langTiles[gSys.lang], 1, -1, -1, -1, -1);
                    obj_load_record(screen->cursor, screen->mapForm, -1, NULL, 0);
                    sprite_update_cd0(screen->cursor);
                    screen->cursor->x = 0xDA;
                    screen->cursor->y = 0xA;
                }
                break;
            case PAUSE_PAGE_OVERVIEW:
                if (screen->cursor->spriteId == (langTiles[gSys.lang] & 0xFFF) && screen->mapForm != 0xFF)
                {
                    setup_obj_10bc(screen->cursor, 5, 0x6000, 1, -1, -1, -1, -1);
                }
                obj_load_record(screen->cursor, 0, -1, NULL, 0);
                screen->cursor->x = 0x18;
                screen->cursor->y = 0x46 - screen->rowCount * 8 + screen->row * 0x18;
                sprite_update_cd0(screen->cursor);
                screen->cursor->flags.bits.hold = 0;
                screen->cursor->flags.bits.mode = 0;
                screen->bros[0]->x = 0xCC;
                screen->bros[1]->x = 0x6C;
                screen->bros[0]->y = 0x50;
                screen->bros[1]->y = 0x50;
                sprite_update_cd0(screen->bros[0]);
                sprite_update_cd0(screen->bros[1]);
                screen->title->flags.bits.hold = 0;
                break;
            }
        }

        if (screen->page == PAUSE_PAGE_OVERVIEW && !(screen->layers->state % 2) && screen->waveFlag == 0)
        {
            oam = bro_levels_draw(oam);
        }
        if (screen->page == PAUSE_PAGE_ITEMS && !(screen->layers->state % 2))
        {
            oam = obj_draw_list(screen, oam);
        }
        if (screen->page == PAUSE_PAGE_MAP && !(screen->layers->state % 2))
        {
            oam = screen_helpers_obj_draw_grid(screen, oam);
        }
        if (screen->mode != 0xFF)
        {
            for (j = 0; j < 12; j++)
            {
                if (screen->tweens[j].sprite != NULL)
                {
                    if (screen->tweens[j].shown)
                    {
                        sprite_update_cd0(screen->tweens[j].sprite);
                    }
                    else
                    {
                        obj_release_slots(screen->tweens[j].sprite);
                    }
                }
            }
        }

        update_obj_list();
        obj_list_pass_0a8c();
        gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
        oam = gSpriteEmitRoutine(gObjLists.buf3C, oam);
        if (!(screen->layers->state % 2))
        {
            switch (screen->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                oam = draw_party_overview(screen, oam);
                break;
            case PAUSE_PAGE_ITEMS:
                oam = draw_cursor_row(screen, oam);
                break;
            case PAUSE_PAGE_GEAR:
                oam = obj_draw_scroll_list(screen, oam);
                break;
            case PAUSE_PAGE_STATUS:
                oam = draw_member_status_page(screen, oam);
                break;
            }
        }
        gSys.oamCur = oam;
    }
    if (screen->waveFlag != 0)
    {
        screen_wave_frame(screen);
    }
}

/* Fills the w x h block of tiles at (x, y) of a 64-byte-wide tilemap, in pixels /8. With mode 0 every
 * cell gets 0; otherwise the cells get start, start+1, ... in row order. */
void tilemap_fill_block(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode)
{
    u16 i;
    u16 j;
    u16 *row;

    x = x >> 3;
    y = y >> 3;
    w = w + x;
    h = h + y;

    for (i = y; i < h; i++)
    {
        for (j = x; j < w; j++)
        {
            row = (u16 *)((i << 6) + (u32)map);
            if (mode == 0)
            {
                row[j] = mode;
            }
            else
            {
                row[j] = start++;
            }
        }
    }
}

/* Returns the 4bpp tile number (0-1023, 32 bytes each) of VRAM address addr, relative to the char base
 * block that BG0CNT selects. Same as vram_tile_index in system/save_game.c. */
u32 vram_addr_to_tile_num(u32 unused, u32 addr)
{
    return ((addr - ((gBg0CntShadow & 0xC) << 12)) << 17) >> 22;
}

/* Releases the object slots of the menu's cursor. */
void release_obj_slots(struct PauseMenu *ctx)
{
    obj_release_slots(ctx->cursor);
}

/* Refreshes the menu's cursor. */
void update_sprite_obj(struct PauseMenu *ctx)
{
    sprite_update_cd0(ctx->cursor);
}

/* Stub that always returns 0 (false / no action). */
u32 stub_return_0(struct PauseMenu *screen)
{
    return 0;
}

/* Loads animation record animId, at frame cell, into the sprite of tween slot tweenIndex. */
void set_tween_anim(struct PauseMenu *ctx, u8 tweenIndex, u32 animId, s32 cell)
{
    obj_load_record(ctx->tweens[tweenIndex].sprite, animId, cell, NULL, 0);
}

/* Makes sure tween slot idx has a sprite for spriteId (bank = (spriteId >> 12) - 1). A missing sprite is created
 * and loads record 0; an existing one is set up again for spriteId. */
void ensure_tween_sprite(struct PauseMenu *ctx, u8 idx, s32 spriteId)
{
    struct TweenEntry *entry = &ctx->tweens[idx];
    void *sprite = entry->sprite;

    if (sprite == NULL)
    {
        void *created = create_obj_de4((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
        entry->sprite = created;
        obj_load_record(created, 0, -1, NULL, (u32)sprite);
    }
    else
    {
        setup_obj_10bc(sprite, (spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
    }
}

/* Returns 1 when the unpack queue is empty (gUnpackQueueCount is the number of jobs waiting in it), else
 * 0. */
u32 unpack_queue_empty(void)
{
    if (gUnpackQueueCount == 0)
    {
        return 1;
    }
    return 0;
}

/* Gives stats tween `index` a sprite for resource id `resourceId` (bits 12-15: bank + 1, bits 0-11:
 * entry). */
void stats_tween_create_sprite(struct PauseMenu *stats, u8 index, s32 resourceId)
{
    stats->tweens[index].sprite = create_obj_de4((resourceId >> 12) - 1, resourceId, 1, -1, -1, -1, -1);
}

/* Checks the palette fade that start_sub_obj started (busy). Returns 1 while
 * display_fade_running still reports it busy; once it has finished, clears busy and returns 0. */
u8 stats_sub_obj_busy(struct PauseMenu *ctx)
{
    u32 busy;

    if ((u8)display_fade_running(ctx->fader) != 0)
    {
        busy = 1;
    }
    else
    {
        ctx->busy = 0;
        busy = 0;
    }
    return busy;
}

/* Starts the stats screen's sub-object: fades its palette out to the fade colour over 8 frames on all
 * BG and OBJ rows (mode 4 = PALETTE_FADE_OUT), and marks the context as running (busy). */
void start_sub_obj(struct PauseMenu *ctx)
{
    display_start_fade(ctx->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    ctx->busy = 1;
}

// Starts the stats screen's sub-object display: flags every palette bank for reload (gSys.palMask = -1),
// fades the sub-object's palette back in from colour 0 over 8 frames on all BG and OBJ rows, writes the
// saved display word to 0x02000000 and marks the context as running.
void start_sub_obj_display(struct PauseMenu *ctx)
{
    gSys.palMask = -1;
    display_start_fade(ctx->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    REG_BUF_DISPCNT = ctx->dispcnt;
    ctx->busy = 1;
}

/* Sets the WIN0V or WIN1V shadow (index 0 or 1; WIN1V follows gWin0VShadow) from a signed value.
 * Zero or negative stores the magnitude alone; positive packs the window edges as (0xA0 - magnitude) on top
 * and 0xA0 (the bottom of the 160-line screen) below. */
void window_v_shadow_set(void *unused, s16 value, u8 index)
{
    s32 absValue = value;
    u16 magnitude;

    if (value < 0)
    {
        absValue = -value;
    }
    magnitude = absValue;
    if (value <= 0)
    {
        (&gWin0VShadow)[index] = magnitude;
    }
    else
    {
        (&REG_BUF_WIN0V)[index] = ((0xA0 - magnitude) << 8) | 0xA0;
    }
}

/* Draw callback for the brothers' level numbers. The screen argument is unused; the sprites go
   into the OAM list at oam, and the next free OAM index is returned. */
u16 *draw_bro_levels(struct PauseMenu *screen, u16 *oam)
{
    return bro_levels_draw(oam);
}

/* HBlank interrupt: stops DMA0, then restarts it to write the window value at gWinLineTablePtr into WIN0H
 * (0x04000040) on every line (repeat, destination fixed). */
void window_irq_callback(void)
{
    vu32 *dma = (vu32 *)REG_ADDR_DMA0SAD;
    vu16 *cntH = (vu16 *)REG_ADDR_DMA0CNT_H;

    *cntH = 0;
    dma[0] = (u32)gWinLineTablePtr;
    dma[1] = 0x04000040;
    dma[2] = 0xA2400001;
}

/* Adds a window child to the task list at priority kind, gives it the window child class and returns it. */
struct PauseMenu *window_child_init(struct PauseMenu *window, u8 kind, u8 *data)
{
    task_insert(&window->task, kind, data);
    window->task.vtable = gWindowChildClass;
    return window;
}

u16 *draw_decimal_sprites(u32 flags, u32 value, u16 *oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing)
{
    u8 fl = flags;
    u16 left = x;
    u16 top = y;
    u16 w = width;
    u16 count;
    u8 step;
    s32 i;
    s32 pad;
    s32 half;
    u32 attr0;

    count = decimal_digits(value);
    if (spacing == -1)
        step = 8;
    else
        step = spacing;
    i = 0;
    if (i < count)
    {
        pad = (w - count) * step;
        half = pad >> 1;
        attr0 = 0x8000;
        attr0 |= top;
        do
        {
            s32 place = 1;
            struct DigitTileBases bases = gDigitTileBases;
            u16 px = left + i * step;
            s32 j;
            u16 tile;
            u32 pal;
            u32 attr2;

            if (w != count)
            {
                switch (fl & 0x18)
                {
                case 0x10:
                    px += pad;
                    break;
                case 8:
                    px += half;
                    break;
                }
            }
            for (j = 0; j < count - i - 1; j++)
                place *= 10;
            tile = bases.tile[fl & 3] + DIV(value, place) * 2 + 0x20;
            value -= DIV(value, place) * place;
            if (palette != -1)
                pal = (u8)palette;
            else if (fl & 4)
                pal = 4;
            else
            {
                u8 bit = fl & 2;

                pal = bit != 0;
            }
            oam[0] = attr0;
            oam[1] = px;
            attr2 = pal << 12;
            attr2 |= 0x400;
            attr2 |= tile;
            oam[2] = attr2;
            oam += 4;
            i++;
        } while (i < count);
    }
    return oam;
}

/*
 * Draws a decimal number as one OAM sprite per digit, starting at (x, y) and 8 pixels apart. The
 * number is shown in a field of `width` digits: flag 0x10 right-aligns it in that field, 0x08 centres it.
 * Flag 1 picks the second tile set (0x35 instead of 0x21) and flag 4 the palette 4. Returns the digit count.
 */
u8 draw_number_tiles(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width)
{
    u16 digits;
    s32 i;
    u8 digitWidth = 8;

    digits = decimal_digits(value);
    for (i = 0; i < digits; i++)
    {
        s32 placeValue = 1;
        s32 j;

        oam->y = y;
        oam->objMode = 0;
        oam->bpp = 0;
        oam->shape = 2;
        oam->x = x + i * digitWidth;
        if (width != digits)
        {
            switch (flags & 0x18)
            {
            case 0x10:
                oam->x += (width - digits) * 8;
                break;
            case 8:
                oam->x += ((width - digits) * 8) >> 1;
                break;
            }
        }
        oam->size = 0;
        for (j = 0; j < digits - i - 1; j++)
            placeValue *= 10;
        if (flags & 1)
            oam->tileNum = DIV(value, placeValue) * 2 + 0x35;
        else
            oam->tileNum = DIV(value, placeValue) * 2 + 0x21;
        value -= DIV(value, placeValue) * placeValue;
        oam->priority = 1;
        if (flags & 4)
            oam->paletteNum = 4;
        else
            oam->paletteNum = 0;
        oam++;
    }
    return digits;
}

/* Draws a save slot's play time as hh:mm (hours capped at 99, minutes at 59, both padded to two
   digits) with the slot's value (its unkA8) drawn before the clock. Returns the OAM cursor. */
u16 *text_sprites_b(u16 *oam, u8 hours, u8 minutes, u16 value)
{
    oam = draw_decimal_sprites(0x10, value, oam, 0x88, 0x28, 4, -1, 7);
    if (hours > 99)
        oam = draw_decimal_sprites(2, 99, oam, 0xBA, 0x28, 1, -1, -1);
    else
    {
        if (hours < 10)
            oam = draw_decimal_sprites(2, 0, oam, 0xBA, 0x28, 1, -1, -1);
        oam = draw_decimal_sprites(0x12, hours, oam, 0xBA, 0x28, 2, -1, 6);
    }
    if (minutes > 59)
        oam = draw_decimal_sprites(2, 59, oam, 0xC8, 0x28, 1, -1, -1);
    else
    {
        if (minutes < 10)
            oam = draw_decimal_sprites(2, 0, oam, 0xC8, 0x28, 1, -1, -1);
        oam = draw_decimal_sprites(0x12, minutes, oam, 0xC8, 0x28, 2, -1, 6);
    }
    oam = draw_sprite_inline(oam, 0xC5, 0x28, 0, 2, 0, 0x4A, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0x7C, 0x20, 0, 1, 3, 0xAC, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0xBC, 0x20, 0, 0, 2, 0xCC, 2, 1, 0, 0);
    return oam;
}

/* Draws the status icon for each of the two party members (column i, 0x28
   apart): a set flag picks the highlighted tile and palette 3 instead of
   tile 0xC0 and palette 2. Returns the advanced OAM pointer. */
u16 *draw_member_status(u16 *oam, u8 member0Active, u8 member1Active)
{
    u16 tiles[2] = { member0Active ? 0xD4 : 0xC0, member1Active ? 0xD4 : 0xC0 };
    u8 pals[2] = { member0Active ? 3 : 2, member1Active ? 3 : 2 };
    s32 i;
    int flip;
    flip = 0;
    for (i = 0; i < 2; i++)
    {
        oam =
            draw_sprite_inline_u(oam, 0xAC - (i * 0x28), 0x44, 0, flip, 2, tiles[i] + 0x20, 3, pals[i], 0, 0);
        oam = draw_sprite_inline_u(oam, 0xAC - (i * 0x28), 0x64, 0, 1, 1, tiles[i] + 0x30, 3, pals[i], 0, 0);
    }

    return oam;
}

/* Draws the two values as number boxes, the first one at the right (x 0xA0), the second 0x28 to its left.
 * With onlyFirst set, only the first is drawn. Returns the OAM pointer after the last sprite. */
u16 *draw_two_values(u16 *oam, u8 first, u8 second, u8 onlyFirst)
{
    u8 values[2];
    s32 i;
    u16 y;

    values[0] = first;
    values[1] = second;
    for (i = 0; i < 2; i++)
    {
        if (i != 0 && onlyFirst)
            break;
        y = 0x60;
        oam = draw_sprite_inline_u(oam, 0xA0 - i * 0x28, y, 0, 1, 1, 0x98, 0, 0, 0, 0);
        oam = draw_decimal_sprites(0x10, values[i], oam, (u16)(0xB9 - i * 0x28), 0x59, 2, -1, -1);
    }
    return oam;
}

/* GearRow.stat1 / stat2 kinds used here: the bonuses to the max HP and to the defense. */
#define GEAR_STAT_HP_MAX 100
#define GEAR_STAT_DEF 103

u16 *draw_stat(u16 *oam, u8 member, u8 stat)
{
    s32 x = (((stat - 100) & 2) >> 1) * 0x68;

    switch (stat)
    {
    case 100:
        oam = draw_decimal_sprites(8, gParty->bros[member].maxHp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_DEF:
        oam = draw_decimal_sprites(8, gParty->bros[member].def, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case 101:
        oam = draw_decimal_sprites(8, gParty->bros[member].maxBp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case 102:
        oam = draw_decimal_sprites(8, gParty->bros[member].pow, oam, x + 0x48, 100, 3, -1, -1);
        break;
    }
    oam = draw_sprite_inline(oam, x + 0x40, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
    return oam;
}

// Draws the stats screen's two numbers for one bro in a gear row: max HP and the unk22 stat, each
// with the gear's bonus added, and an arrow up or down when it differs from the value in effect.
// The row's markers come last. Skipped when the bro doesn't wear that gear, or when it is
// already shown and nothing changed (unless forced).
u16 *draw_party_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->gearCount[gear] == 1 && gParty->bros[bro ^ 1].gear[1] == gear && !forceDraw)
        return oam;
    if (((gRowTable[gear].wearers11 >> bro) & 1) == 0)
        return oam;

    if (gRowTable[gear].stat1 == GEAR_STAT_HP_MAX)
        value = gParty->bros[bro].maxHpBase + gRowTable[gear].amount1;
    else if (gRowTable[gear].stat2 == GEAR_STAT_HP_MAX)
        value = gParty->bros[bro].maxHpBase + gRowTable[gear].amount2;
    else
        value = gParty->bros[bro].maxHpBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_decimal_sprites(8, value, oam, 0x48, 100, 3, -1, -1);
        if (gParty->bros[bro].maxHp < value)
            oam = draw_sprite_inline_u(oam, 0x40, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
        else if (gParty->bros[bro].maxHp > value)
            oam = draw_sprite_inline_u(oam, 0x40, 100, 0, 2, 0, 0x6E, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }

    if (gRowTable[gear].stat1 == GEAR_STAT_DEF)
        value = gParty->bros[bro].defBase + gRowTable[gear].amount1;
    else if (gRowTable[gear].stat2 == GEAR_STAT_DEF)
        value = gParty->bros[bro].defBase + gRowTable[gear].amount2;
    else
        value = gParty->bros[bro].defBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_decimal_sprites(8, value, oam, 0xB0, 100, 3, -1, -1);
        if (gParty->bros[bro].def < value)
            oam = draw_sprite_inline_u(oam, 0xA8, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
        else if (gParty->bros[bro].def > value)
            oam = draw_sprite_inline_u(oam, 0xA8, 100, 0, 2, 0, 0x6E, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }

    oam = draw_markers(oam, gRowTable[prevGear].stat2, gRowTable[gear].stat2);
    return oam;
}

extern const u8 gPartyMenuObjTag[];
extern const u8 gMenuObjTagFlagged[];
#define GEAR_KIND_BP_MAX 101
#define GEAR_KIND_POW 102

/* Icons beside a number: the value is above, below or equal to the member's base. */
#define ICON_ABOVE_BASE 0x6C
#define ICON_BELOW_BASE 0x6E
#define ICON_EQUAL_BASE 0x4D

/*
 * Draws the BP and the second stat of a party member on the stats panel, adding the gear bonuses
 * of the member's gear row (gRowTableC) and marking the stat rows of the previous and current
 * gear. Each value is capped at 999; a value above or below the base gets an arrow icon. Nothing
 * is drawn when the other member wears the same gear and force is 0.
 */
u16 *draw_party_stats_2(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force)
{
    s32 value;

    if (gParty->gearCCount[row] == 1 && gParty->bros[member ^ 1].gear[0] == row && !force)
        return oam;

    if (gRowTableC[row].stat1 == GEAR_KIND_BP_MAX)
        value = gParty->bros[member].maxBpBase + gRowTableC[row].amount1;
    else if (gRowTableC[row].stat2 == GEAR_KIND_BP_MAX)
        value = gParty->bros[member].maxBpBase + gRowTableC[row].amount2;
    else
        value = gParty->bros[member].maxBpBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_decimal_sprites(8, value, oam, 0x48, 100, 3, -1, -1);
        if (gParty->bros[member].maxBp < value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (gParty->bros[member].maxBp > value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (gRowTableC[row].stat1 == GEAR_KIND_POW)
        value = gParty->bros[member].powBase + gRowTableC[row].amount1;
    else if (gRowTableC[row].stat2 == GEAR_KIND_POW)
        value = gParty->bros[member].powBase + gRowTableC[row].amount2;
    else
        value = gParty->bros[member].powBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_decimal_sprites(8, value, oam, 0xB0, 100, 3, -1, -1);
        if (gParty->bros[member].pow < value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (gParty->bros[member].pow > value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (prevRow == 0xFF)
        oam = draw_markers(oam, 0xFF, gRowTableC[row].stat2);
    else
        oam = draw_markers(oam, gRowTableC[prevRow].stat2, gRowTableC[row].stat2);
    return oam;
}

/* Draws the gear markers of a stat row: the row being left (prev, 0xFF for none) gets its icon
 * and a cursor unless it is the current row (cur); the current row gets its icon too. An
 * index of 100 or more has no icon. */
u16 *draw_markers(u16 *oam, u8 prev, u8 cur)
{
    if (prev < 100)
    {
        if (prev != cur && prev != 0xFF)
            oam = draw_sprite_inline(oam, 0x20, 0x78, 0, 0, 1, 0x148, 0, 0, 0, 0);
        if (gTileInfoTbl[prev].unk4 != 0)
            oam = draw_sprite_inline(oam, 8, 0x74, 0, 1, 2, gTileInfoTbl[prev].unk4 * 8 - 0x260, 2, 2, 0, 0);
    }
    if (cur < 100 && prev != cur && gTileInfoTbl[cur].unk4 != 0)
        oam = draw_sprite_inline(oam, 0x70, 0x74, 0, 1, 2, gTileInfoTbl[cur].unk4 * 8 - 0x260, 2, 2, 0, 0);
    return oam;
}

/* Unpacks the HUD tile graphics for the current language (ROM table entry lang + 7) into the
   HUD context's tile buffer at +0x840. */
void refresh_hud_tiles(u8 *ctx)
{
    void *tiles = (void *)rom_table_entry(gSys.lang + 7, NULL);
    unpack_to_block(tiles, ctx + 0x840, 0);
}
/* Writes one OAM entry for a sprite at (x, y) and returns the next entry. Nothing is written when the
   sprite lies entirely above the screen: y is negative and above the limit gTimeTemplate[shape][size]
   (sprite heights, indexed by shape and size). */
u16 *draw_sprite(oam, x, y, mode, shape, size, tile, prio, palette, flipH, flipV)
u16 *oam;
s16 x;
s16 y;
u8 mode;
u8 shape;
u8 size;
u16 tile;
u8 prio;
u8 palette;
u8 flipH;
u8 flipV;
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gTimeTemplate, sizeof heights);
    if (y < 0 && y < heights[shape][size])
        return oam;
    attrY = y & 0xFF;
    attrX = x & 0x1FF;
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* Packs one GBA OAM entry's three attributes into oam[0..2] and returns the next entry (oam + 4,
 * skipping the affine parameter halfword). Each field is ORed in as given, unmasked. */
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette)
{
    /* attr0: Y 0-7, affine/double-size 8-9, mode 10-11, mosaic 12, 256 colours 13, shape 14-15 */
    oam[0] = y | (shape << 14 | is8bpp << 13 | mosaic << 12 | objMode << 10 | affineMode << 8);
    /* attr1: X 0-8, affine matrix (or H/V flip in bits 12-13) 9-13, size 14-15 */
    oam[1] = x | (size << 14 | matrixOrFlip << 9);
    /* attr2: tile 0-9, priority 10-11, palette 12-15 */
    oam[2] = tile | (palette << 12 | priority << 10);
    return oam + 4;
}

/* Opens a menu on a new heap object: the party menu window (flag 0), or the flagged menu (flag 1).
 * slot is the cursor's entry index, or -1 when none is selected. */
void create_menu_object(u32 slot, u32 flag)
{
    if (flag == 0)
    {
        void *window = heap_alloc2(0x260, 0, gPartyMenuObjTag, 0);
        window_obj_init(window, 8, (u8 *)gPartyMenuObjTag, slot, -2, flag);
    }
    else
    {
        void *menu = heap_alloc2(0x128, 0, gMenuObjTagFlagged, 0);
        menu_obj_open(menu, 8, (void *)gMenuObjTagFlagged, -2);
    }
}
