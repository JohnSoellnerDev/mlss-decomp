/* agbcc: -fno-builtin */
/* Party stats menu: tweens, window waves, stat numbers, OAM sprite helpers, and opening of
 * party menus. */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/pause_menu.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/tile_info.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_draw.h"
#include "menu/menu_objects.h"
#include "menu/party_overview.h"
#include "menu/party_stats.h"
#include "menu/screen_redraw.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "text/text_window.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"
#include "menu/char_menu.h"
#include "system/save_game.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/menu_sound.h"
#include "struct/sprite.h"

// One OAM entry (attributes 0-2 and the affine parameter), as draw_number_attrs writes it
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

// First digit tile of each digit font (draw_number_sprites flags & 3)
struct DigitTileBases
{
    u32 tile[3];
};
extern const struct DigitTileBases gDigitTileBases;

extern const u16 gMapButtonSprites[];
extern const u8 gSpriteHeights[];

/* draw_sprite, inlined where it's called with constants: writes one OAM entry and returns the
 * next one, unless the sprite is entirely above the menu (y negative and below its height
 * from gSpriteHeights[shape][size]). */
static inline u16 *draw_sprite_inline(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio,
                                      u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gSpriteHeights, sizeof(heights));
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

extern const u8 gTitleWaveTops[];

/* One frame of the menu's window wave (drawn while waveFlag is set). The I/O register shadows at
   0x02000000 get: WIN0V (REG_BUF_WIN0V) top = gTitleWaveTops[frame of waveSrc] down to line 160;
   every 5th frame BLDALPHA (REG_BUF_BLDALPHA) one more step of EVB (blendHi, up to 8); and BG0VOFS
   (REG_BUF_BG0VOFS) 0xE0, which after 16 frames speeds up on a parabola. After 26 frames the wave
   ends: BG0CNT (REG_BUF_BG0CNT) = 0x1A08 and BLDCNT/BLDALPHA (REG_BUF_BLDCNT) cleared. Returns the
   frame mod 5. */
u32 pause_title_wave_step(struct PauseMenu *menu)
{
    u8 wave[20];
    s32 scroll_y;
    u8 *counter;
    u16 win0v;
    u32 step;
    register u32 phase asm("r0");

    memcpy(wave, gTitleWaveTops, 0x14);
    scroll_y = 0xE0;
    win0v = (wave[menu->pageTitle->frame] << 8) | 0xA0;
    REG_BUF_WIN0V = win0v;
    step = menu->pageTitle->frame;
    step %= 5;
    phase = step;
    if ((u8)step == 0)
    {
        counter = &menu->blendHi;
        if (++*counter > 8)
            *counter = 8;
        REG_BUF_BLDALPHA = (*counter << 8) | menu->blendLo;
    }
    counter = &menu->waveTimer;
    if (++*counter > 0x10)
    {
        scroll_y = (*counter - 0x10) * (*counter - 0x10) + 0xE0;
        if (scroll_y > 0x60 && *counter > 0x1A)
        {
            menu->busy = 0;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
            scroll_y = 0;
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDALPHA = 0;
        }
    }
    REG_BUF_BG0VOFS = scroll_y;
    return phase;
}

void tween_move_to(struct PauseMenu *menu, u8 index, u32 mode, u32 relative, s32 x, s32 y, s32 speedArg)
{
    u16 speed = speedArg;
    s32 dx;
    s32 dy;
    s32 dxPixels;
    s32 dyPixels;
    s32 angle;
    s16 spd = speed;

    x <<= 8;
    y <<= 8;
    if (relative == 1)
    {
        x += menu->tweens[index].x;
        y += menu->tweens[index].y;
    }
    menu->tweens[index].startX = menu->tweens[index].x;
    menu->tweens[index].startY = menu->tweens[index].y;
    menu->tweens[index].endX = x;
    menu->tweens[index].endY = y;
    dx = menu->tweens[index].endX - menu->tweens[index].startX;
    dy = menu->tweens[index].startY - menu->tweens[index].endY;
    dxPixels = dx / 0x100;
    dyPixels = dy / 0x100;
    if (dx < -0x1000 || dx > 0x1000 || dy < -0x1000 || dy > 0x1000)
    {
        dx = dxPixels;
        dy = dyPixels;
    }
    angle = arc_tan2(dy, dx);
    menu->tweens[index].angle = angle / 0x100 + ((angle / 0x80) & 1);
    if (mode == 1)
    {
        s16 s;
        s32 vel;
        s16 v;

        if (spd == 0)
            s = menu->tweens[index].speed;
        else
            s = spd;
        vel = s;
        v = (gSineTable[menu->tweens[index].angle] * vel) / 0x4000 +
            (((gSineTable[menu->tweens[index].angle] * vel) / 0x2000) & 1);
        menu->tweens[index].velX = v;
        v = -((gCosineTable[menu->tweens[index].angle] * vel) / 0x4000 +
              (((gCosineTable[menu->tweens[index].angle] * vel) / 0x2000) & 1));
        menu->tweens[index].velY = v;
        menu->tweens[index].stepX = menu->tweens[index].velX;
        menu->tweens[index].stepY = menu->tweens[index].velY;
    }
    else
    {
        s32 vel;

        menu->tweens[index].duration = spd;
        vel = (s16)((SQRT(dxPixels * dxPixels + dyPixels * dyPixels) << 8) / menu->tweens[index].duration);
        menu->tweens[index].stepX = (gSineTable[menu->tweens[index].angle] * vel) / 0x4000;
        menu->tweens[index].stepY = -((gCosineTable[menu->tweens[index].angle] * vel) / 0x4000);
    }
    do
    {
        menu->tweens[index].frame = 0;
    } while (0);
    menu->tweens[index].mode = mode;
}

/*
 * Advances one of the menu's tweens by a frame. Mode 2 (interpolate) moves from start to end over
 * `duration` frames; any other active mode moves by its velocity, and each axis stops at its end once it
 * gets there. Returns 1 when the tween has just finished, 0 while it is still moving, and 0xFF when it is
 * idle (no mode set).
 */
u8 tween_step(struct PauseMenu *menu, u8 index)
{
    u8 done;

    if (menu->tweens[index].shown && menu->tweens[index].mode != 0)
    {
        menu->tweens[index].frame++;
        if (menu->tweens[index].mode == 2)
        {
            menu->tweens[index].x =
                menu->tweens[index].startX +
                DIV((menu->tweens[index].endX - menu->tweens[index].startX) * menu->tweens[index].frame,
                    menu->tweens[index].duration);
            menu->tweens[index].y =
                menu->tweens[index].startY +
                DIV((menu->tweens[index].endY - menu->tweens[index].startY) * menu->tweens[index].frame,
                    menu->tweens[index].duration);
            menu->tweens[index].sprite->x = menu->tweens[index].x / 256;
            menu->tweens[index].sprite->y = menu->tweens[index].y / 256;
            if (menu->tweens[index].frame >= menu->tweens[index].duration)
            {
                menu->tweens[index].duration = 0;
                menu->tweens[index].stepX = 0;
                menu->tweens[index].stepY = 0;
                menu->tweens[index].mode = 0;
                return 1;
            }
        }
        else
        {
            menu->tweens[index].x += menu->tweens[index].velX;
            menu->tweens[index].y += menu->tweens[index].velY;
            menu->tweens[index].sprite->x = menu->tweens[index].x / 256;
            menu->tweens[index].sprite->y = menu->tweens[index].y / 256;
            done = 0;
            if ((menu->tweens[index].endX >= menu->tweens[index].startX &&
                 menu->tweens[index].endX - 0x100 <= menu->tweens[index].x) ||
                (menu->tweens[index].endX <= menu->tweens[index].startX &&
                 menu->tweens[index].endX + 0x100 >= menu->tweens[index].x))
            {
                menu->tweens[index].x = menu->tweens[index].endX;
                menu->tweens[index].sprite->x = menu->tweens[index].x / 256;
                done = 1;
            }
            if ((menu->tweens[index].endY >= menu->tweens[index].startY &&
                 menu->tweens[index].endY - 0x100 <= menu->tweens[index].y) ||
                (menu->tweens[index].endY <= menu->tweens[index].startY &&
                 menu->tweens[index].endY + 0x100 >= menu->tweens[index].y))
            {
                menu->tweens[index].y = menu->tweens[index].endY;
                menu->tweens[index].sprite->y = menu->tweens[index].y / 256;
                done |= 2;
            }
            if (done == 3)
            {
                menu->tweens[index].duration = 0;
                menu->tweens[index].stepX = 0;
                menu->tweens[index].stepY = 0;
                menu->tweens[index].mode = 0;
                return 1;
            }
        }
    }
    return menu->tweens[index].mode == 0 ? 0xFF : 0;
}

// Copies the drawing state of each of the menu's 12 tweens' sprites (position,
// tile and palette, flag bits) into the tween's saved fields.
void tween_save_sprite_state(struct PauseMenu *menu)
{
    s32 i;

    for (i = 0; i < 12; i++)
    {
        if (menu->tweens[i].height != 0)
        {
            menu->tweens[i].savedX = menu->tweens[i].sprite->x;
            menu->tweens[i].savedY = menu->tweens[i].sprite->y;
            menu->tweens[i].savedSpriteId = SPRITE_ID(menu->tweens[i].sprite);
            menu->tweens[i].savedSpeed = menu->tweens[i].speed;
            menu->tweens[i].savedAnim = menu->tweens[i].sprite->animCount;
            menu->tweens[i].savedFrame = menu->tweens[i].sprite->frameCount;
            menu->tweens[i].savedHeight = menu->tweens[i].height;
            menu->tweens[i].savedAnimSpeed = menu->tweens[i].sprite->animSpeed;
            menu->tweens[i].savedShown = menu->tweens[i].shown;
            menu->tweens[i].savedHold = menu->tweens[i].sprite->flags.bits.hold;
            menu->tweens[i].savedFlipX = menu->tweens[i].sprite->oam.bits.flipX;
            menu->tweens[i].savedPrio0 = menu->tweens[i].sprite->priority.bits.prio0;
            menu->tweens[i].savedPrio1 = menu->tweens[i].sprite->priority.bits.prio1;
            menu->tweens[i].savedPrio2 = menu->tweens[i].sprite->priority.bits.prio2;
            menu->tweens[i].savedPrio3 = menu->tweens[i].sprite->priority.bits.prio3;
            menu->tweens[i].savedDepth = menu->tweens[i].sprite->depth;
        }
    }
}

/* Draws the level of both brothers (party entries 0x3C bytes apart). */
static inline u16 *bro_levels_draw_inline(u16 *oam)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[i].level, oam, 0xA8 - i * 0x60, 0x38, 2, -1,
                                  -1);
    }
    return oam;
}

// Per-frame update of the menu menu: steps transitions, slides the slider,
// repositions the current page's sprites, then draws the page into OAM.
void pause_menu_draw(struct Task *task)
{
    s32 num;
    struct PauseMenu *menu;
    u16 langTiles[5];
    u16 *oam;
    s32 i;
    s32 j;
    s32 k;

    memcpy(langTiles, gMapButtonSprites, 0xA);
    menu = (struct PauseMenu *)task->parent;
    oam = gSys.oamCur;
    if (menu->task.state <= 4)
    {
        return;
    }
    if (menu->transActive != 0)
    {
        pause_transition_step(menu);
    }
    if (menu->redraw != 0)
    {
        pause_texts_redraw(menu);
    }
    if (!gSys.oamHold)
    {
        if (menu->layers->state == SLIDE_TO_PAGE)
        {
            if (!menu->cursor->flags.bits.hidden)
            {
                sprite_turn_off(menu->cursor);
            }
            for (num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);
            menu->title->y -= menu->slideStep;
            if (menu->slideMin > menu->title->y)
            {
                menu->title->y = menu->slideMin;
            }
        }
        else if (menu->layers->state == SLIDE_TO_OVERVIEW)
        {
            sprite_turn_off(menu->cursor);
            for (num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);
            menu->title->y += menu->slideStep;
            if (menu->slideMax < menu->title->y)
            {
                menu->title->y = menu->slideMax;
            }
        }

        if (menu->transActive != 0)
        {
            switch (menu->page)
            {
            case PAUSE_PAGE_ITEMS:
                menu->cursor->x = 0x4E;
                menu->cursor->y = menu->itemRow[menu->itemList] * 0xB + 0xC;
                if (menu->itemCount[menu->itemList] != 0)
                {
                    sprite_turn_on(menu->cursor);
                }
                menu->bros[0]->x = 0x84;
                menu->bros[1]->x = 0x14;
                menu->bros[0]->y = 0x7C;
                menu->bros[1]->y = 0x7C;
                for (num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);
                break;
            case PAUSE_PAGE_GEAR:
                sprite_set_anim(menu->bro, menu->gearBro + 1, 0, NULL, 0);
                sprite_turn_on(menu->bro);
                menu->cursor->x = 0x68;
                GEAR_CURSOR_PLACE(menu);
                sprite_turn_on(menu->cursor);
                break;
            case PAUSE_PAGE_STATUS:
                sprite_set_anim(menu->bro, menu->statusBro + 1, 0, NULL, 0);
                sprite_turn_on(menu->bro);
                break;
            case PAUSE_PAGE_MAP:
                for (i = 0; i < 2; i++)
                {
                    if (menu->marks[i] != NULL)
                    {
                        sprite_turn_on(menu->marks[i]);
                    }
                }
                if (menu->mark != NULL)
                {
                    sprite_turn_on(menu->mark);
                }
                for (j = 0; j < 4; j++)
                {
                    if (menu->starPieces[j] != NULL)
                    {
                        sprite_turn_on(menu->starPieces[j]);
                    }
                }
                for (k = 0; k < 7; k++)
                {
                    if (menu->neonEggs[k] != NULL)
                    {
                        sprite_turn_on(menu->neonEggs[k]);
                    }
                }
                if (menu->mapForm != 0xFF)
                {
                    sprite_change(menu->cursor, 7, langTiles[gSys.lang], 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->cursor, menu->mapForm, -1, NULL, 0);
                    sprite_turn_on(menu->cursor);
                    menu->cursor->x = 0xDA;
                    menu->cursor->y = 0xA;
                }
                break;
            case PAUSE_PAGE_OVERVIEW:
                if (menu->cursor->spriteId == (langTiles[gSys.lang] & 0xFFF) && menu->mapForm != 0xFF)
                {
                    sprite_change(menu->cursor, 5, 0x6000, 1, -1, -1, -1, -1);
                }
                sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
                menu->cursor->x = 0x18;
                menu->cursor->y = 0x46 - menu->rowCount * 8 + menu->row * 0x18;
                sprite_turn_on(menu->cursor);
                menu->cursor->flags.bits.hold = 0;
                menu->cursor->flags.bits.mode = ANIM_LOOP;
                menu->bros[0]->x = 0xCC;
                menu->bros[1]->x = 0x6C;
                menu->bros[0]->y = 0x50;
                menu->bros[1]->y = 0x50;
                for (num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);
                menu->title->flags.bits.hold = 0;
                break;
            }
        }

        if (menu->page == PAUSE_PAGE_OVERVIEW && !(menu->layers->state % 2) && menu->waveFlag == 0)
        {
            oam = bro_levels_draw_inline(oam);
        }
        if (menu->page == PAUSE_PAGE_ITEMS && !(menu->layers->state % 2))
        {
            oam = pause_items_draw_labels(menu, oam);
        }
        if (menu->page == PAUSE_PAGE_MAP && !(menu->layers->state % 2))
        {
            oam = pause_map_draw_labels(menu, oam);
        }
        if (menu->mode != PAUSE_MODE_PLAYER)
        {
            for (j = 0; j < 12; j++)
            {
                if (menu->tweens[j].sprite != NULL)
                {
                    if (menu->tweens[j].shown)
                    {
                        sprite_turn_on(menu->tweens[j].sprite);
                    }
                    else
                    {
                        sprite_turn_off(menu->tweens[j].sprite);
                    }
                }
            }
        }

        sprites_step_anims();
        sprites_draw();
        WRITE_OAM_NODES(oam);
        if (!(menu->layers->state % 2))
        {
            switch (menu->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                oam = pause_overview_draw(menu, oam);
                break;
            case PAUSE_PAGE_ITEMS:
                oam = pause_items_draw(menu, oam);
                break;
            case PAUSE_PAGE_GEAR:
                oam = pause_gear_draw(menu, oam);
                break;
            case PAUSE_PAGE_STATUS:
                oam = pause_status_draw(menu, oam);
                break;
            }
        }
        gSys.oamCur = oam;
    }
    if (menu->waveFlag != 0)
    {
        pause_title_wave_step(menu);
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
    return ((addr - ((REG_BUF_BG0CNT & 0xC) << 12)) << 17) >> 22;
}

/* Releases the object slots of the menu's cursor. */
void pause_cursor_hide(struct PauseMenu *menu)
{
    sprite_turn_off(menu->cursor);
}

/* Refreshes the menu's cursor. */
void pause_cursor_show(struct PauseMenu *menu)
{
    sprite_turn_on(menu->cursor);
}

/* Stub that always returns 0 (false / no action). */
u8 pause_menu_return_0(struct PauseMenu *menu)
{
    return 0;
}

/* Loads animation record animId, at frame cell, into the sprite of tween slot tweenIndex. */
void tween_set_anim(struct PauseMenu *menu, u8 tweenIndex, u32 animId, s32 cell)
{
    sprite_set_anim(menu->tweens[tweenIndex].sprite, animId, cell, NULL, 0);
}

/* Makes sure tween slot idx has a sprite for spriteId (bank = (spriteId >> 12) - 1). A missing sprite is created
 * and loads record 0; an existing one is set up again for spriteId. */
void tween_set_sprite(struct PauseMenu *menu, u8 idx, s32 spriteId)
{
    struct TweenEntry *entry = &menu->tweens[idx];
    void *sprite = entry->sprite;

    if (sprite == NULL)
    {
        void *created = sprite_new((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
        entry->sprite = created;
        sprite_set_anim(created, 0, -1, NULL, (u32)sprite);
    }
    else
    {
        sprite_change(sprite, (spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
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
void tween_create_sprite(struct PauseMenu *menu, u8 index, s32 resourceId)
{
    menu->tweens[index].sprite = sprite_new((resourceId >> 12) - 1, resourceId, 1, -1, -1, -1, -1);
}

/* Checks the palette fade that pause_fade_out started (busy). Returns 1 while
 * palette_fade_state still reports it busy; once it has finished, clears busy and returns 0. */
u8 pause_fade_busy(struct PauseMenu *menu)
{
    u32 busy;

    if ((u8)palette_fade_state(menu->fader) != 0)
    {
        busy = 1;
    }
    else
    {
        menu->busy = 0;
        busy = 0;
    }
    return busy;
}

/* Starts the stats menu's sub-object: fades its palette out to the fade colour over 8 frames on all
 * BG and OBJ rows (mode 4 = PALETTE_FADE_OUT), and marks the context as running (busy). */
void pause_fade_out(struct PauseMenu *menu)
{
    palette_fade_start(menu->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    menu->busy = 1;
}

// Starts the stats menu's sub-object display: flags every palette bank for reload (gSys.palMask = -1),
// fades the sub-object's palette back in from colour 0 over 8 frames on all BG and OBJ rows, writes the
// saved display word to 0x02000000 and marks the context as running.
void pause_fade_in(struct PauseMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    REG_BUF_DISPCNT = menu->dispcnt;
    menu->busy = 1;
}

/* Sets the WIN0V or WIN1V shadow (index 0 or 1; WIN1V follows REG_BUF_WIN0V) from a signed value.
 * Zero or negative stores the magnitude alone; positive packs the window edges as (0xA0 - magnitude) on top
 * and 0xA0 (the bottom of the 160-line menu) below. */
void window_v_follow(void *unused, s16 value, u8 index)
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
        (&REG_BUF_WIN0V)[index] = magnitude;
    }
    else
    {
        (&REG_BUF_WIN0V)[index] = ((0xA0 - magnitude) << 8) | 0xA0;
    }
}

/* Draw callback for the brothers' level numbers. The menu argument is unused; the sprites go
   into the OAM list at oam, and the next free OAM index is returned. */
u16 *draw_bro_levels(struct PauseMenu *menu, u16 *oam)
{
    return bro_levels_draw_inline(oam);
}

/* HBlank interrupt: stops DMA0, then restarts it to write the window value at gCircleWindowNext into WIN0H
 * (0x04000040) on every line (repeat, destination fixed). */
void pause_circle_window_vblank(void)
{
    DMA_START(0, gCircleWindowNext, REG_ADDR_WIN0H, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* Adds a window child to the task list at priority kind, gives it the window child class and returns it. */
struct PauseMenu *pause_menu_view_init(struct PauseMenu *menu, u8 kind, const u8 *tag)
{
    task_insert(&menu->task, kind, tag);
    menu->task.vtable = gPauseMenuViewClass;
    return menu;
}

u16 *draw_number_sprites(u8 flags, u32 value, u16 *oam, u16 x, u16 y, u16 width, s32 palette, s32 spacing)
{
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
        pad = (width - count) * step;
        half = pad >> 1;
        attr0 = 0x8000;
        attr0 |= y;
        do
        {
            s32 place = 1;
            struct DigitTileBases bases = gDigitTileBases;
            u16 px = x + i * step;
            s32 j;
            u16 tile;
            u8 pal;
            u32 attr2;

            if (width != count)
            {
                switch (flags & 0x18)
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
            tile = bases.tile[flags & 3] + DIV(value, place) * 2 + 0x20;
            value -= DIV(value, place) * place;
            if (palette != -1)
                pal = palette;
            else if (flags & 4)
                pal = 4;
            else
            {
                u8 bit = flags & 2;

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
u8 draw_number_attrs(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width)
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
   digits) with the slot's value drawn before the clock. Returns the OAM cursor. */
u16 *draw_coins_and_time(u16 *oam, u8 hours, u8 minutes, u16 value)
{
    oam = draw_number_sprites(NUMBER_RIGHT, value, oam, 0x88, 0x28, 4, -1, 7);
    if (hours > 99)
        oam = draw_number_sprites(NUMBER_FONT_2, 99, oam, 0xBA, 0x28, 1, -1, -1);
    else
    {
        if (hours < 10)
            oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 0xBA, 0x28, 1, -1, -1);
        oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, hours, oam, 0xBA, 0x28, 2, -1, 6);
    }
    if (minutes > 59)
        oam = draw_number_sprites(NUMBER_FONT_2, 59, oam, 0xC8, 0x28, 1, -1, -1);
    else
    {
        if (minutes < 10)
            oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 0xC8, 0x28, 1, -1, -1);
        oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, minutes, oam, 0xC8, 0x28, 2, -1, 6);
    }
    oam = draw_sprite_inline(oam, 0xC5, 0x28, 0, 2, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0x7C, 0x20, 0, 1, 3, 0xAC, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0xBC, 0x20, 0, 0, 2, 0xCC, 2, 1, 0, 0);
    return oam;
}

/* Draws the status icon for each of the two party members (column i, 0x28
   apart): a set flag picks the highlighted tile and palette 3 instead of
   tile 0xC0 and palette 2. Returns the advanced OAM pointer. */
u16 *draw_file_portraits(u16 *oam, u8 member0Active, u8 member1Active)
{
    u16 tiles[2] = { member0Active ? 0xD4 : 0xC0, member1Active ? 0xD4 : 0xC0 };
    u8 pals[2] = { member0Active ? 3 : 2, member1Active ? 3 : 2 };
    s32 i;
    int flip;
    flip = 0;
    for (i = 0; i < 2; i++)
    {
        oam = draw_sprite_inline(oam, 0xAC - (i * 0x28), 0x44, 0, flip, 2, tiles[i] + 0x20, 3, pals[i], 0, 0);
        oam = draw_sprite_inline(oam, 0xAC - (i * 0x28), 0x64, 0, 1, 1, tiles[i] + 0x30, 3, pals[i], 0, 0);
    }

    return oam;
}

/* Draws the two values as number boxes, the first one at the right (x 0xA0), the second 0x28 to its left.
 * With onlyFirst set, only the first is drawn. Returns the OAM pointer after the last sprite. */
u16 *draw_file_levels(u16 *oam, u8 first, u8 second, u8 onlyFirst)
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
        oam = draw_sprite_inline(oam, 0xA0 - i * 0x28, y, 0, 1, 1, 0x98, 0, 0, 0, 0);
        oam = draw_number_sprites(NUMBER_RIGHT, values[i], oam, 0xB9 - i * 0x28, 0x59, 2, -1, -1);
    }
    return oam;
}

u16 *draw_raised_stat(u16 *oam, u8 member, u8 stat)
{
    s32 x = (((stat - GEAR_STAT_MAX_HP) & 2) >> 1) * 0x68;

    switch (stat)
    {
    case GEAR_STAT_MAX_HP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[member].maxHp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_DEF:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[member].def, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_MAX_BP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[member].maxBp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_POW:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[member].pow, oam, x + 0x48, 100, 3, -1, -1);
        break;
    }
    oam = draw_sprite_inline(oam, x + 0x40, 100, 0, 2, 0, TILE_RISES, 2, 2, 0, 0);
    return oam;
}

// Draws the stats menu's two numbers for one bro in a gear row: max HP and the unk22 stat, each
// with the gear's bonus added, and an arrow up or down when it differs from the value in effect.
// The row's markers come last. Skipped when the bro doesn't wear that gear, or when it is
// already shown and nothing changed (unless forced).
u16 *draw_pants_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->pantsCount[gear] == 1 && gParty->bros[bro ^ 1].gear[WORN_PANTS] == gear && !forceDraw)
        return oam;
    if (((gPantsTable[gear].wearers >> bro) & 1) == 0)
        return oam;

    if (gPantsTable[gear].stat1 == GEAR_STAT_MAX_HP)
        value = gParty->bros[bro].maxHpBase + gPantsTable[gear].amount1;
    else if (gPantsTable[gear].stat2 == GEAR_STAT_MAX_HP)
        value = gParty->bros[bro].maxHpBase + gPantsTable[gear].amount2;
    else
        value = gParty->bros[bro].maxHpBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, 0x48, 100, 3, -1, -1);
        if (gParty->bros[bro].maxHp < value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, TILE_RISES, 2, 2, 0, 0);
        else if (gParty->bros[bro].maxHp > value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, TILE_FALLS, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, TILE_SAME, 2, 0, 0, 0);
    }

    if (gPantsTable[gear].stat1 == GEAR_STAT_DEF)
        value = gParty->bros[bro].defBase + gPantsTable[gear].amount1;
    else if (gPantsTable[gear].stat2 == GEAR_STAT_DEF)
        value = gParty->bros[bro].defBase + gPantsTable[gear].amount2;
    else
        value = gParty->bros[bro].defBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, 0xB0, 100, 3, -1, -1);
        if (gParty->bros[bro].def < value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, TILE_RISES, 2, 2, 0, 0);
        else if (gParty->bros[bro].def > value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, TILE_FALLS, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, TILE_SAME, 2, 0, 0, 0);
    }

    oam = draw_gear_effects(oam, gPantsTable[prevGear].stat2, gPantsTable[gear].stat2);
    return oam;
}

extern const u8 gHeapTagPauseMenu[];
extern const u8 gHeapTagSaveMenu[];
#define GEAR_KIND_BP_MAX 101
#define GEAR_KIND_POW 102

/* Icons beside a number: the value is above, below or equal to the member's base. */
#define ICON_ABOVE_BASE 0x6C
#define ICON_BELOW_BASE 0x6E
#define ICON_EQUAL_BASE 0x4D

/*
 * Draws the BP and the second stat of a party member on the stats panel, adding the gear bonuses
 * of the member's gear row (gBadgeTable) and marking the stat rows of the previous and current
 * gear. Each value is capped at 999; a value above or below the base gets an arrow icon. Nothing
 * is drawn when the other member wears the same gear and force is 0.
 */
u16 *draw_badge_stats(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force)
{
    s32 value;

    if (gParty->badgeCount[row] == 1 && gParty->bros[member ^ 1].gear[WORN_BADGE] == row && !force)
        return oam;

    if (gBadgeTable[row].stat1 == GEAR_KIND_BP_MAX)
        value = gParty->bros[member].maxBpBase + gBadgeTable[row].amount1;
    else if (gBadgeTable[row].stat2 == GEAR_KIND_BP_MAX)
        value = gParty->bros[member].maxBpBase + gBadgeTable[row].amount2;
    else
        value = gParty->bros[member].maxBpBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, 0x48, 100, 3, -1, -1);
        if (gParty->bros[member].maxBp < value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (gParty->bros[member].maxBp > value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (gBadgeTable[row].stat1 == GEAR_KIND_POW)
        value = gParty->bros[member].powBase + gBadgeTable[row].amount1;
    else if (gBadgeTable[row].stat2 == GEAR_KIND_POW)
        value = gParty->bros[member].powBase + gBadgeTable[row].amount2;
    else
        value = gParty->bros[member].powBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, 0xB0, 100, 3, -1, -1);
        if (gParty->bros[member].pow < value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (gParty->bros[member].pow > value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (prevRow == 0xFF)
        oam = draw_gear_effects(oam, 0xFF, gBadgeTable[row].stat2);
    else
        oam = draw_gear_effects(oam, gBadgeTable[prevRow].stat2, gBadgeTable[row].stat2);
    return oam;
}

/* Draws the gear markers of a stat row: the row being left (prev, 0xFF for none) gets its icon
 * and a cursor unless it is the current row (cur); the current row gets its icon too. An
 * index of 100 or more has no icon. */
u16 *draw_gear_effects(u16 *oam, u8 prev, u8 cur)
{
    if (prev < 100)
    {
        if (prev != cur && prev != 0xFF)
            oam = draw_sprite_inline(oam, 0x20, 0x78, 0, 0, 1, 0x148, 0, 0, 0, 0);
        if (gGearEffectTexts[prev].icon != 0)
            oam = draw_sprite_inline(oam, 8, 0x74, 0, 1, 2, gGearEffectTexts[prev].icon * 8 - 0x260, 2, 2, 0,
                                     0);
    }
    if (cur < 100 && prev != cur && gGearEffectTexts[cur].icon != 0)
        oam =
            draw_sprite_inline(oam, 0x70, 0x74, 0, 1, 2, gGearEffectTexts[cur].icon * 8 - 0x260, 2, 2, 0, 0);
    return oam;
}

/* Unpacks the HUD tile graphics for the current language (ROM table entry lang + 7) into the
   HUD context's tile buffer at +0x840. */
void label_tiles_unpack(u8 *ctx)
{
    const void *tiles = menu_gfx_get(gSys.lang + 7, NULL);
    unpack_to(tiles, ctx + 0x840, 0);
}

/* Writes one OAM entry for a sprite at (x, y) and returns the next entry. Nothing is written when the
   sprite lies entirely above the menu: y is negative and above the limit gSpriteHeights[shape][size]
   (sprite heights, indexed by shape and size). */
u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH,
                 u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gSpriteHeights, sizeof(heights));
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

/* Opens a menu on a new heap object: the party menu window (flag 0), or the save menu (flag 1).
 * slot is the cursor's entry index, or -1 when none is selected. */
void menu_open(u32 slot, u32 flag)
{
    if (flag == 0)
    {
        void *window = heap_new(0x260, 0, gHeapTagPauseMenu, 0);
        pause_menu_init(window, 8, gHeapTagPauseMenu, slot, -2, flag);
    }
    else
    {
        void *menu = heap_new(0x128, 0, gHeapTagSaveMenu, 0);
        save_menu_create(menu, 8, gHeapTagSaveMenu, -2);
    }
}
