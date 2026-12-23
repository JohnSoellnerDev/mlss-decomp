/* agbcc: -fno-builtin */
/* The view of the pause menu: the sprites that scripts move, a frame of each page, and what the menus draw numbers, stats
 * and sprites with. */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/pause_menu.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/sys.h"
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
#include "struct/menu_sound.h"
#include "struct/sprite.h"
#include "struct/save_menu.h"

/* One OAM entry, as draw_number_attrs writes it */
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

/* The first tile of each font (draw_number_sprites) */
struct DigitTileBases
{
    u32 tile[3];
};
extern const struct DigitTileBases gDigitTileBases;

extern const u16 gMapButtonSprites[];
extern const u8 gSpriteHeights[];

/* draw_sprite, inline */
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

/* One frame of the wave that brings in the title of a page: the window over BG0 opens from below, the title gets
   brighter, and after 16 frames BG0 falls away. Returns the frame, modulo 5. */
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

/* Starts moving a sprite to (x, y), or by (x, y). speedArg is its speed (0: its own) or, for TWEEN_IN_TIME, how many
   frames it takes. */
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
    if (mode == TWEEN_AT_SPEED)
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

/* Moves a sprite for a frame. Returns 1 when it has just got to its end, 0 on the way and 0xFF when it stands. */
u8 tween_step(struct PauseMenu *menu, u8 index)
{
    u8 done;

    if (menu->tweens[index].shown && menu->tweens[index].mode != TWEEN_IDLE)
    {
        menu->tweens[index].frame++;
        if (menu->tweens[index].mode == TWEEN_IN_TIME)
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
                menu->tweens[index].mode = TWEEN_IDLE;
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
                menu->tweens[index].mode = TWEEN_IDLE;
                return 1;
            }
        }
    }
    return menu->tweens[index].mode == TWEEN_IDLE ? 0xFF : 0;
}

/* Keeps the state of all the sprites while they are set up again. */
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

/* draw_bro_levels, inline */
static inline u16 *bro_levels_draw(u16 *oam)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[i].level, oam, 0xA8 - i * 0x60, 0x38, 2, -1,
                                  -1);
    }
    return oam;
}

/* Draws the pause menu: what slides in or out, the sprites, then the numbers and icons of the page. */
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
    if (menu->task.state <= PAUSE_MAKE_SPRITES)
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
            oam = bro_levels_draw(oam);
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

/* Fills w x h tiles of a tilemap that is 32 tiles wide, from the pixel (x, y) on: with mode 0 empty, otherwise with the
   tiles from start on. */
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

/* The tile number of a VRAM address, counted from the tiles of BG0 (as vram_tile_index) */
u32 vram_addr_to_tile_num(u32 unused, u32 addr)
{
    return ((addr - ((REG_BUF_BG0CNT & 0xC) << 12)) << 17) >> 22;
}

void pause_cursor_hide(struct PauseMenu *menu)
{
    sprite_turn_off(menu->cursor);
}

void pause_cursor_show(struct PauseMenu *menu)
{
    sprite_turn_on(menu->cursor);
}

u8 pause_menu_return_0(struct PauseMenu *menu)
{
    return 0;
}

void tween_set_anim(struct PauseMenu *menu, u8 index, u32 anim, s32 frame)
{
    sprite_set_anim(menu->tweens[index].sprite, anim, frame, NULL, 0);
}

/* Gives a sprite of the scripts another picture; creates it if it doesn't exist yet. */
void tween_set_sprite(struct PauseMenu *menu, u8 index, s32 spriteId)
{
    struct TweenEntry *entry = &menu->tweens[index];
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

u32 unpack_queue_empty(void)
{
    if (gUnpackQueueCount == 0)
    {
        return 1;
    }
    return 0;
}

void tween_create_sprite(struct PauseMenu *menu, u8 index, s32 spriteId)
{
    menu->tweens[index].sprite = sprite_new((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
}

/* Returns 1 as long as the palettes fade. */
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

void pause_fade_out(struct PauseMenu *menu)
{
    palette_fade_start(menu->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    menu->busy = 1;
}

void pause_fade_in(struct PauseMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    REG_BUF_DISPCNT = menu->dispcnt;
    menu->busy = 1;
}

/* Window 0 or 1 covers the upper -value lines of the screen, or the lower value lines. */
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

/* Draws the levels of the bros on the overview. */
u16 *draw_bro_levels(struct PauseMenu *menu, u16 *oam)
{
    return bro_levels_draw(oam);
}

/* At each VBlank: starts the DMA that gives WIN0 its edges in each line. */
void pause_circle_window_vblank(void)
{
    DMA_START(0, gCircleWindowNext, REG_ADDR_WIN0H, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

struct PauseMenu *pause_menu_view_init(struct PauseMenu *menu, u8 kind, const u8 *tag)
{
    task_insert(&menu->task, kind, tag);
    menu->task.vtable = gPauseMenuViewClass;
    return menu;
}

/* Draws a number, one sprite per digit, in a field of width digits (NUMBER_CENTERED, NUMBER_RIGHT). spacing is the
   distance of the digits (-1: 8 pixels), palette -1 the one of the font. */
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
                switch (flags & (NUMBER_CENTERED | NUMBER_RIGHT))
                {
                case NUMBER_RIGHT:
                    px += pad;
                    break;
                case NUMBER_CENTERED:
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

/* Draws a number like draw_number_sprites, with fixed colours and distances. Returns how many digits it has. */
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
            switch (flags & (NUMBER_CENTERED | NUMBER_RIGHT))
            {
            case NUMBER_RIGHT:
                oam->x += (width - digits) * 8;
                break;
            case NUMBER_CENTERED:
                oam->x += ((width - digits) * 8) >> 1;
                break;
            }
        }
        oam->size = 0;
        for (j = 0; j < digits - i - 1; j++)
            placeValue *= 10;
        if (flags & NUMBER_FONT_1)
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

/* Draws the coins and the play time of a file. */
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

/* Draws the faces of the bros in a file; a flag says that he looks different (other tiles and colours). */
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

/* Draws the levels of the bros in a file, or only the first one. */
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

/* Draws a stat that the gear raises, with an arrow up. */
u16 *draw_raised_stat(u16 *oam, u8 bro, u8 stat)
{
    s32 x = (((stat - GEAR_STAT_MAX_HP) & 2) >> 1) * 0x68;

    switch (stat)
    {
    case GEAR_STAT_MAX_HP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_DEF:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].def, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_MAX_BP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, x + 0x48, 100, 3, -1, -1);
        break;
    case GEAR_STAT_POW:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].pow, oam, x + 0x48, 100, 3, -1, -1);
        break;
    }
    oam = draw_sprite_inline(oam, x + 0x40, 100, 0, 2, 0, TILE_RISES, 2, 2, 0, 0);
    return oam;
}

/* What a stat is with a gear on, at most 999 */
#define STAT_WITH_GEAR(value, gear, stat, base) \
    if ((gear).stat1 == (stat))                 \
        (value) = (base) + (gear).amount1;      \
    else if ((gear).stat2 == (stat))            \
        (value) = (base) + (gear).amount2;      \
    else                                        \
        (value) = (base);                       \
    if ((value) > 999)                          \
    (value) = 999

/* Draws the new value of a stat, with an arrow in front that says whether it gets better. */
#define DRAW_NEW_STAT(oam, x, value, current)                                            \
    {                                                                                    \
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, (x) + 8, 100, 3, -1, -1); \
        if ((current) < (value))                                                         \
            oam = draw_sprite_inline(oam, x, 100, 0, 2, 0, TILE_RISES, 2, 2, 0, 0);      \
        else if ((current) > (value))                                                    \
            oam = draw_sprite_inline(oam, x, 100, 0, 2, 0, TILE_FALLS, 2, 2, 0, 0);      \
        else                                                                             \
            oam = draw_sprite_inline(oam, x, 0x6C, 0, 0, 0, TILE_SAME, 2, 0, 0, 0);      \
    }

/* Draws what HP and DEF the bro would have with other pants, and what else they do. Nothing if he cannot have them: the
   other bro wears the only ones (unless forceDraw), or they do not fit him. */
u16 *draw_pants_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->pantsCount[gear] == 1 && gParty->bros[bro ^ 1].gear[WORN_PANTS] == gear && !forceDraw)
        return oam;
    if (((gPantsTable[gear].wearers >> bro) & 1) == 0)
        return oam;

    STAT_WITH_GEAR(value, gPantsTable[gear], GEAR_STAT_MAX_HP, gParty->bros[bro].maxHpBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 0x40, value, gParty->bros[bro].maxHp)

    STAT_WITH_GEAR(value, gPantsTable[gear], GEAR_STAT_DEF, gParty->bros[bro].defBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 0xA8, value, gParty->bros[bro].def)

    oam = draw_gear_effects(oam, gPantsTable[prevGear].stat2, gPantsTable[gear].stat2);
    return oam;
}

extern const u8 gHeapTagPauseMenu[];
extern const u8 gHeapTagSaveMenu[];

/* Draws what BP and POW the bro would have with another badge, and what else it does. Nothing if the other bro wears
   the only one (unless forceDraw). */
u16 *draw_badge_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->badgeCount[gear] == 1 && gParty->bros[bro ^ 1].gear[WORN_BADGE] == gear && !forceDraw)
        return oam;

    STAT_WITH_GEAR(value, gBadgeTable[gear], GEAR_STAT_MAX_BP, gParty->bros[bro].maxBpBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 0x40, value, gParty->bros[bro].maxBp)

    STAT_WITH_GEAR(value, gBadgeTable[gear], GEAR_STAT_POW, gParty->bros[bro].powBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 0xA8, value, gParty->bros[bro].pow)

    if (prevGear == GEAR_NONE)
        oam = draw_gear_effects(oam, GEAR_NONE, gBadgeTable[gear].stat2);
    else
        oam = draw_gear_effects(oam, gBadgeTable[prevGear].stat2, gBadgeTable[gear].stat2);
    return oam;
}

/* Draws the icons of what the old and the new gear do besides raising a stat, with an arrow in between. */
u16 *draw_gear_effects(u16 *oam, u8 oldEffect, u8 newEffect)
{
    if (oldEffect < GEAR_STAT_MAX_HP)
    {
        if (oldEffect != newEffect && oldEffect != GEAR_NONE)
            oam = draw_sprite_inline(oam, 0x20, 0x78, 0, 0, 1, 0x148, 0, 0, 0, 0);
        if (gGearEffectTexts[oldEffect].icon != 0)
            oam = draw_sprite_inline(oam, 8, 0x74, 0, 1, 2, gGearEffectTexts[oldEffect].icon * 8 - 0x260, 2,
                                     2, 0, 0);
    }
    if (newEffect < GEAR_STAT_MAX_HP && oldEffect != newEffect && gGearEffectTexts[newEffect].icon != 0)
        oam = draw_sprite_inline(oam, 0x70, 0x74, 0, 1, 2, gGearEffectTexts[newEffect].icon * 8 - 0x260, 2, 2,
                                 0, 0);
    return oam;
}

/* Unpacks the letters of the language into the buffer. */
void label_tiles_unpack(u8 *buffer)
{
    const void *tiles = menu_gfx_get(gSys.lang + MENU_GFX_LABELS_LANG, NULL);
    unpack_to(tiles, buffer + 0x840, 0);
}

/* Writes a sprite to the OAM buffer. Returns the next free entry. */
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

/* Writes an OAM entry. Returns the next one. */
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette)
{
    oam[0] = y | (shape << 14 | is8bpp << 13 | mosaic << 12 | objMode << 10 | affineMode << 8);
    oam[1] = x | (size << 14 | matrixOrFlip << 9);
    oam[2] = tile | (palette << 12 | priority << 10);
    return oam + 4;
}

/* Opens the pause menu (0) or the save menu (1). The slot is given on to the pause menu. */
void menu_open(u32 slot, u32 flag)
{
    if (flag == 0)
    {
        struct PauseMenu *menu = heap_new(sizeof(struct PauseMenu), 0, gHeapTagPauseMenu, 0);
        pause_menu_init(menu, 8, gHeapTagPauseMenu, slot, -2, flag);
    }
    else
    {
        struct SaveMenu *menu = heap_new(sizeof(struct SaveMenu), 0, gHeapTagSaveMenu, 0);
        save_menu_create(menu, 8, gHeapTagSaveMenu, -2);
    }
}
