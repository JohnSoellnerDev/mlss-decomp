/* The view of the pause menu: moving its sprites (struct TweenEntry), drawing them, and the short functions
 * of the menu. */

#include <string.h>

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/pause_menu_pages.h"
#include "menu/pause_menu_slides.h"
#include "menu/pause_menu_texts.h"
#include "menu/pause_menu_view.h"
#include "script/script_vars.h"
#include "struct/map_units.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/ram_routines.h"
#include "system/task.h"

extern const u16 gMapButtonSprites[];

extern const u8 gTitleWaveTops[];

/* One frame of the wave that brings in the title of a page: the window over BG0 opens from below, the title
 * gets brighter, and after 16 frames BG0 falls away. It is declared with a result but returns none. */
u32 pause_title_wave_step(struct PauseMenu *menu)
{
    u8 wave[20];
    s32 scroll_y;
    u8 *counter;
    u16 win0v;

    memcpy(wave, gTitleWaveTops, sizeof(wave));
    scroll_y = 224;
    win0v = (wave[menu->pageTitle->frame] << 8) | 0xA0;
    REG_BUF_WIN0V = win0v;

    if (menu->pageTitle->frame % 5 == 0)
    {
        counter = &menu->blendHi;
        if (++*counter > 8)
            *counter = 8;
        REG_BUF_BLDALPHA = (*counter << 8) | menu->blendLo;
    }

    counter = &menu->waveTimer;
    if (++*counter > 16)
    {
        scroll_y = (*counter - 16) * (*counter - 16) + 224;
        if (scroll_y > 96 && *counter > 26)
        {
            menu->busy = PAGE_FADE_NONE;
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
            scroll_y = 0;
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDALPHA = 0;
        }
    }

    REG_BUF_BG0VOFS = scroll_y;
}

/* Divides by n, a power of two, and rounds up from a half on */
#define ROUND_DIV(x, n) ((x) / (n) + (((x) / ((n) / 2)) & 1))

#define TWEEN_RESTART(tween) \
    do                       \
    {                        \
        (tween).frame = 0;   \
    } while (0)

/* Starts moving a sprite to (x, y), or by (x, y), at a speed (0: its own) or, for TWEEN_IN_TIME, in
 * `speed` frames. */
void tween_move_to(struct PauseMenu *menu, u8 index, u32 mode, u32 relative, s32 x, s32 y, s16 speed)
{
    s32 dx;
    s32 dy;
    s32 dxPixels;
    s32 dyPixels;
    s32 angle;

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
    dxPixels = TO_PIXELS(dx);
    dyPixels = TO_PIXELS(dy);

    if (dx < -PIXELS(16) || dx > PIXELS(16) || dy < -PIXELS(16) || dy > PIXELS(16))
    {
        dx = dxPixels;
        dy = dyPixels;
    }

    angle = arc_tan2(dy, dx);
    menu->tweens[index].angle = ROUND_DIV(angle, 256);

    if (mode == TWEEN_AT_SPEED)
    {
        s16 moveSpeed;
        s32 vel;
        s16 part;

        if (speed == 0)
            moveSpeed = menu->tweens[index].speed;
        else
            moveSpeed = speed;

        vel = moveSpeed;
        part = ROUND_DIV(gSineTable[menu->tweens[index].angle] * vel, SINE_ONE);
        menu->tweens[index].velX = part;
        part = -(ROUND_DIV(gCosineTable[menu->tweens[index].angle] * vel, SINE_ONE));
        menu->tweens[index].velY = part;
        menu->tweens[index].stepX = menu->tweens[index].velX;
        menu->tweens[index].stepY = menu->tweens[index].velY;
    }
    else
    {
        s32 vel;

        menu->tweens[index].duration = speed;
        vel = (s16)((SQRT(dxPixels * dxPixels + dyPixels * dyPixels) << 8) / menu->tweens[index].duration);
        menu->tweens[index].stepX = (gSineTable[menu->tweens[index].angle] * vel) / SINE_ONE;
        menu->tweens[index].stepY = -((gCosineTable[menu->tweens[index].angle] * vel) / SINE_ONE);
    }

    TWEEN_RESTART(menu->tweens[index]);
    menu->tweens[index].mode = mode;
}

/* Moves a sprite for a frame. Returns 1 when it has just got to its end, 0 on the way and TWEEN_STANDS
 * when it does not move. */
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

            menu->tweens[index].sprite->x = TO_PIXELS(menu->tweens[index].x);
            menu->tweens[index].sprite->y = TO_PIXELS(menu->tweens[index].y);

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

            menu->tweens[index].sprite->x = TO_PIXELS(menu->tweens[index].x);
            menu->tweens[index].sprite->y = TO_PIXELS(menu->tweens[index].y);
            done = 0;

            if ((menu->tweens[index].endX >= menu->tweens[index].startX &&
                 menu->tweens[index].endX - ONE_PIXEL <= menu->tweens[index].x) ||
                (menu->tweens[index].endX <= menu->tweens[index].startX &&
                 menu->tweens[index].endX + ONE_PIXEL >= menu->tweens[index].x))
            {
                menu->tweens[index].x = menu->tweens[index].endX;
                menu->tweens[index].sprite->x = TO_PIXELS(menu->tweens[index].x);
                done = 1;
            }

            if ((menu->tweens[index].endY >= menu->tweens[index].startY &&
                 menu->tweens[index].endY - ONE_PIXEL <= menu->tweens[index].y) ||
                (menu->tweens[index].endY <= menu->tweens[index].startY &&
                 menu->tweens[index].endY + ONE_PIXEL >= menu->tweens[index].y))
            {
                menu->tweens[index].y = menu->tweens[index].endY;
                menu->tweens[index].sprite->y = TO_PIXELS(menu->tweens[index].y);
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

    return menu->tweens[index].mode == TWEEN_IDLE ? TWEEN_STANDS : 0;
}

/* Unused. Keeps the state of all the sprites that have a height. */
void tween_save_sprite_state(struct PauseMenu *menu)
{
    s32 i;

    for (i = 0; i < PAUSE_TWEENS; i++)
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

            menu->tweens[i].savedHold = menu->tweens[i].sprite->flags.hold;
            menu->tweens[i].savedFlipX = menu->tweens[i].sprite->oam.flipX;
            menu->tweens[i].savedPrio0 = menu->tweens[i].sprite->priority.prio0;
            menu->tweens[i].savedPrio1 = menu->tweens[i].sprite->priority.prio1;
            menu->tweens[i].savedPrio2 = menu->tweens[i].sprite->priority.prio2;
            menu->tweens[i].savedPrio3 = menu->tweens[i].sprite->priority.prio3;
            menu->tweens[i].savedDepth = menu->tweens[i].sprite->depth;
        }
    }
}

/* draw_bro_levels, inline */
static inline u16 *bro_levels_draw(u16 *oam)
{
    s32 i;

    for (i = 0; i < 2; i++)
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[i].level, oam, 168 - i * 96, 56, 2, -1, -1);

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

    memcpy(langTiles, gMapButtonSprites, sizeof(langTiles));
    menu = (struct PauseMenu *)task->parent;
    oam = gSys.oamCur;

    if (menu->task.state <= PAUSE_MAKE_SPRITES)
        return;

    if (menu->transActive != 0)
        pause_transition_step(menu);
    if (menu->redraw != 0)
        pause_texts_redraw(menu);

    if (!gSys.oamHold)
    {
        if (menu->layers->state == SLIDE_TO_PAGE)
        {
            if (!menu->cursor->flags.hidden)
                sprite_turn_off(menu->cursor);

            for (num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);

            menu->title->y -= menu->slideStep;
            if (menu->slideMin > menu->title->y)
                menu->title->y = menu->slideMin;
        }
        else if (menu->layers->state == SLIDE_TO_OVERVIEW)
        {
            sprite_turn_off(menu->cursor);

            for (num = 0; num < 2; num++)
                sprite_turn_off(menu->bros[num]);

            menu->title->y += menu->slideStep;
            if (menu->slideMax < menu->title->y)
                menu->title->y = menu->slideMax;
        }

        if (menu->transActive != 0)
        {
            switch (menu->page)
            {
            case PAUSE_PAGE_ITEMS:
                menu->cursor->x = 78;
                menu->cursor->y = LIST_ROW_Y(menu->itemRow[menu->itemList], 12);
                if (menu->itemCount[menu->itemList] != 0)
                    sprite_turn_on(menu->cursor);

                menu->bros[PARTY_MARIO]->x = 132;
                menu->bros[PARTY_LUIGI]->x = 20;
                menu->bros[PARTY_MARIO]->y = 124;
                menu->bros[PARTY_LUIGI]->y = 124;

                for (num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);
                break;

            case PAUSE_PAGE_GEAR:
                sprite_set_anim(menu->bro, menu->gearBro + 1, 0, NULL, 0);
                sprite_turn_on(menu->bro);
                menu->cursor->x = 104;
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
                        sprite_turn_on(menu->marks[i]);
                }

                if (menu->mark != NULL)
                    sprite_turn_on(menu->mark);

                for (j = 0; j < 4; j++)
                {
                    if (menu->starPieces[j] != NULL)
                        sprite_turn_on(menu->starPieces[j]);
                }

                for (k = 0; k < 7; k++)
                {
                    if (menu->neonEggs[k] != NULL)
                        sprite_turn_on(menu->neonEggs[k]);
                }

                if (menu->mapNames != NO_MAP)
                {
                    sprite_change(menu->cursor, 7, langTiles[gSys.lang], 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->cursor, menu->mapNames, -1, NULL, 0);
                    sprite_turn_on(menu->cursor);
                    menu->cursor->x = 218;
                    menu->cursor->y = 10;
                }
                break;

            case PAUSE_PAGE_OVERVIEW:
                if (menu->cursor->spriteId == SPRITE_ID_NUMBER(langTiles[gSys.lang]) &&
                    menu->mapNames != NO_MAP)
                {
                    sprite_change(menu->cursor, 5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
                }

                sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
                menu->cursor->x = 24;
                menu->cursor->y = 70 - menu->rowCount * 8 + menu->row * 24;
                sprite_turn_on(menu->cursor);
                menu->cursor->flags.hold = 0;
                menu->cursor->flags.mode = ANIM_LOOP;

                menu->bros[PARTY_MARIO]->x = 204;
                menu->bros[PARTY_LUIGI]->x = 108;
                menu->bros[PARTY_MARIO]->y = 80;
                menu->bros[PARTY_LUIGI]->y = 80;

                for (num = 0; num < 2; num++)
                    sprite_turn_on(menu->bros[num]);

                menu->title->flags.hold = 0;
                break;
            }
        }

        if (menu->page == PAUSE_PAGE_OVERVIEW && !(menu->layers->state % 2) && menu->waveFlag == 0)
            oam = bro_levels_draw(oam);
        if (menu->page == PAUSE_PAGE_ITEMS && !(menu->layers->state % 2))
            oam = pause_items_draw_labels(menu, oam);
        if (menu->page == PAUSE_PAGE_MAP && !(menu->layers->state % 2))
            oam = pause_map_draw_labels(menu, oam);

        if (menu->mode != PAUSE_MODE_PLAYER)
        {
            for (j = 0; j < 12; j++)
            {
                if (menu->tweens[j].sprite != NULL)
                {
                    if (menu->tweens[j].shown)
                        sprite_turn_on(menu->tweens[j].sprite);
                    else
                        sprite_turn_off(menu->tweens[j].sprite);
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
        pause_title_wave_step(menu);
}

/* Fills w x h tiles of a tilemap that is 32 tiles wide, from the pixel (x, y) on: with mode 0 empty,
 * otherwise with the tiles from start on. */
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
                row[j] = mode;
            else
                row[j] = start++;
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
        void *created = sprite_new(SPRITE_ID_BANK(spriteId), spriteId, 1, -1, -1, -1, -1);

        entry->sprite = created;
        sprite_set_anim(created, 0, -1, NULL, (u32)sprite);
    }
    else
    {
        sprite_change(sprite, SPRITE_ID_BANK(spriteId), spriteId, 1, -1, -1, -1, -1);
    }
}

bool unpack_queue_empty(void)
{
    if (gUnpackQueueCount == 0)
        return true;
    return false;
}

void tween_create_sprite(struct PauseMenu *menu, u8 index, s32 spriteId)
{
    menu->tweens[index].sprite = sprite_new(SPRITE_ID_BANK(spriteId), spriteId, 1, -1, -1, -1, -1);
}

/* Returns 1 as long as the palettes fade. */
bool pause_fade_busy(struct PauseMenu *menu)
{
    bool busy;

    if (palette_fade_state(menu->fader) != PALETTE_FADE_NONE)
    {
        busy = true;
    }
    else
    {
        menu->busy = PAGE_FADE_NONE;
        busy = false;
    }

    return busy;
}

void pause_fade_out(struct PauseMenu *menu)
{
    palette_fade_start(menu->fader, PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    menu->busy = PAGE_FADE_RUNS;
}

void pause_fade_in(struct PauseMenu *menu)
{
    gSys.palMask = -1;
    palette_fade_start(menu->fader, PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    REG_BUF_DISPCNT = menu->dispcnt;
    menu->busy = PAGE_FADE_RUNS;
}

/* Unused (win0v_follow_layer does it). Window 0 or 1 covers the upper -value lines of the screen, or the
 * lower value lines. */
void window_v_follow(void *unused, s16 value, u8 index)
{
    s32 absValue = value;
    u16 magnitude;

    if (value < 0)
        absValue = -value;
    magnitude = absValue;

    if (value <= 0)
        (&REG_BUF_WIN0V)[index] = magnitude;
    else
        (&REG_BUF_WIN0V)[index] = WIN_RANGE(SCREEN_HEIGHT - magnitude, SCREEN_HEIGHT);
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

struct Task *pause_menu_view_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gPauseMenuViewClass;
    return task;
}
