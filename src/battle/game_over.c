/* The end of a lost battle: the text falls down, a wipe closes, and the game over screen follows. */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/game_over.h"
#include "gfx/palette_fader.h"
#include "gfx/screen_wipe.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/wipe_task.h"
#include "struct/world.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SPRITE_GAME_OVER 0x7009

struct Actor;

extern u8 gHeapTagGameOverWipe[];

/* Game over, second step: once the timer has run out and nothing else is busy, shows the "game over" sprite
 * of the language (SPRITE_GAME_OVER) just above the screen and darkens every palette except its own and those
 * of the fallen heroes, whose panels go. */
void game_over_show_text(struct TaskNode *owner)
{
    s32 i;
    struct Sprite *menu;
    u32 heroMask;
    u32 menuMask;
    s32 objMask;
    u16 bgMask;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!(u8)is_unpacking())
    {
        for (i = 0; i < 8; i++)
            palette_anim_stop(gWorld->fader, i, 0);

        menu = sprite_create(SPRITE_GAME_OVER, gSys.lang, 0, 1);
        gWorld->nameSign = menu;
        sprite_show(menu);
        menu->x = 120;
        menu->y = -16; /* just above the screen, game_over_text_falls brings it down */
        menu->depth = 0;
        menu->flags.hold = 1;

        bgMask = ALL_PALETTES;
        heroMask = gWorld->heroes[0]->body.sprite->palMask;
        menuMask = menu->palMask;

        if (gWorld->heroes[1] != NULL)
            objMask = ~(gWorld->heroes[1]->body.sprite->palMask | heroMask | menuMask);
        else
            objMask = ~(heroMask | menuMask);

        battle_fade_start(PALETTE_FADE_OUT, RGB_BLACK, 64, bgMask, objMask);
        hp_panels_close();
        owner->timer = 16;
        owner->fn = game_over_wait_panels;
    }
}

/* Game over: the text comes down 16 pixels a frame until y 0x60, where its animation starts and a sound
 * plays; 0x60 frames later the screen closes. */
void game_over_text_falls(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Sprite *menu = gWorld->nameSign;
        s32 newY;

        newY = (u16)menu->y + 16;
        menu->y = newY;

        if ((s16)newY >= 96)
        {
            menu->y = 96;
            menu->flags.hold = 0;
            menu->flags.mode = ANIM_HOLD_LAST;
            owner->timer = 96;
            owner->fn = game_over_wipe_start;
            play_sound(SE_THUD, -1);
        }
    }
}

/* Game over: a circle closes around the hero who fell last. It would take 360 frames, but the next states
 * change its time so that it closes ever faster, stands still for a moment and then closes for good. */
void game_over_wipe_start(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct World *world = gWorld;
        struct Actor *pose;

        pose = &world->heroes[world->heroes[1] != NULL && world->ko.hero]->body;
        gWorkBuf->before.wipeCircle.x = TO_PIXELS(pose->baseX);
        gWorkBuf->before.wipeCircle.y = TO_PIXELS(pose->baseY - pose->baseZ) - 8;
        gWorkBuf->before.wipeCircle.radius = 240;
        world->screen.wipe =
            wipe_init(heap_new(sizeof(struct WipeTask), 0, gHeapTagGameOverWipe, 0), 7, gHeapTagGameOverWipe,
                      WIPE_CIRCLE_CLOSE, 360, &gWorkBuf->before.wipeCircle, 0, 55, game_over_wipe_done);

        owner->fn = game_over_prepare_bg;
    }
}

/* Game over: the circle closes, each frame faster (step, 8.8 frames, grows by 0x19). When the timer runs out,
 * the fallen hero's voice is heard and the circle stops for a moment. */
void game_over_wipe_close(struct TaskNode *owner)
{
    gWorld->screen.wipe->time.left = (u16)gWorld->screen.wipe->time.left - 1 - owner->step / 256;
    owner->step += 25;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        play_sound(gWorld->ko.hero ? SE_LUIGI_GAME_OVER : SE_MARIO_GAME_OVER, -1);
        owner->timer = 40;
        owner->fn = game_over_wipe_pause;
    }
}

/* The game over circle has closed: makes all palettes black and lets a task end the scene 0x20 frames
 * later. */
void game_over_wipe_done(void *shape)
{
    struct TaskNode *end;

    gWorld->fader->savedFrames = 0;
    MEM_FILL(0, BG_PALETTE(0), BG_PLTT_SIZE);
    MEM_FILL(0, OBJ_PALETTE(0), BG_PLTT_SIZE);
    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    end = late_task_add(game_over_end, NULL);
    end->timer = 32;
}

void game_over_end(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        gWorld->turnFlags.menuOpen = 0;
        owner->fn = NULL;
    }
}

/* Game over: the circle closes for good, each frame faster (see game_over_wipe_close). */
void game_over_wipe_finish(struct TaskNode *owner)
{
    struct WipeTime *time = &gWorld->screen.wipe->time;

    time->left = (u16)time->left - 1 - owner->step / 256;
    owner->step += 25;

    time = &gWorld->screen.wipe->time;
    if (time->left <= 0)
    {
        time->left = 0;
        owner->fn = NULL;
    }
}

/* Game over: makes up for the frame the wipe takes itself, so it stands still while the timer runs. */
void game_over_wipe_pause(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        gWorld->screen.wipe->time.left++;
        owner->timer--;
    }
    else
    {
        owner->step = 0;
        owner->fn = game_over_wipe_finish;
    }
}

/* Game over: puts BG2 behind and fills the first tile with colour 1, then lets the circle close for 0x40
 * frames. */
void game_over_prepare_bg(struct TaskNode *owner)
{
    REG_BUF_BG2CNT |= 1;
    REG_BUF_BG3HOFS = REG_BUF_BG3VOFS = 0;
    MEM_FILL(ALL_PIXELS(1), BG_TILES(2, 0), TILE_SIZE_4BPP);
    owner->timer = 64;

    owner->step = 0;
    owner->fn = game_over_wipe_close;
}

void game_over_wait_panels(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (((u32)gWorld->hpPanels[0] | (u32)gWorld->hpPanels[1]) == 0)
    {
        battle_fade_hold();
        owner->timer = 32;
        owner->fn = game_over_text_falls;
    }
}

/* The battle is lost: loads the "game over" sprite (SPRITE_GAME_OVER) and starts the scene as a task of its
 * own. */
void game_over_start(void)
{
    struct World *world = gWorld;
    struct TaskNode *text;

    world->ko.gameOver = 1;
    world->turnFlags.menuOpen = 1;
    load_sprite_tiles(SPRITE_GAME_OVER);
    load_sprite_tile_map(SPRITE_GAME_OVER);
    MEM_FILL(TWICE(TILEMAP_PALETTE(8)), BG_MAP(31), SCREEN_MAP_SIZE);
    text = late_task_add(game_over_show_text, NULL);
    text->timer = 0;
}
