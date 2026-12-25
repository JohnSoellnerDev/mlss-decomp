/* The mine cart game (struct CartGame): set-up, loading a level, updating and creating its objects, the
 * results, the interrupts. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_banners.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_common.h"
#include "minigame/cart_game.h"
#include "minigame/cart_light.h"
#include "minigame/cart_objects.h"
#include "minigame/cart_steps.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/tile_ring.h"
#include "script/script_vars.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/dialog_window.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gCartGameClass[];

/* Saves the level reached and the diamonds, and the records when they are beaten. */
void cart_save_results(void)
{
    u16 level;

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
        write_var(VAR_CART_LEVEL, CART_LEVEL_ENDLESS);
    else
        write_var(VAR_CART_LEVEL, gCartGame->level);

    level = read_var(VAR_CART_LEVEL);
    if (level > gCartGame->levelRecord)
        write_var(VAR_CART_LEVEL_RECORD, level);

    write_var(VAR_CART_DIAMONDS, cart_counter_get(gCartGame->counter));
    if (cart_counter_get(gCartGame->counter) > gCartGame->diamondRecord)
        write_var(VAR_CART_DIAMOND_RECORD, cart_counter_get(gCartGame->counter));
    game_var_write(CART_VAR_RESULT_LEVEL, gCartGame->level);
}

/* HBlank interrupt while black bars close the picture: darkens the lines of the bars, and between them shows
 * the light like cart_irq_hblank. */
void cart_irq_hblank_bars(void)
{
    u8 line = REG_VCOUNT;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - line;

    if (line <= gCartLines->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG_ALL;
        REG_BLDY = 31;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else if (line > SCREEN_HEIGHT - gCartLines->barLines)
    {
        REG_BLDCNT = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_OBJ | BLDCNT_TGT1_BG_ALL;
        REG_BLDY = 31;
        REG_WIN0H = 0;
        REG_DISPCNT &= ~DISPCNT_WIN0_ON;
    }
    else
    {
        REG_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BLDCNT = BLDCNT_TGT2_ALL | BLDCNT_EFFECT_BLEND | BLDCNT_TGT1_BG2;
        REG_WIN0H = gCartLines->win0h[line];
    }

    if (!(gCartGame->flags & CART_FLAG_BG0))
        BACKDROP_COLOR = gCartLines->color[line];
}

/* 1 when the boxes of two objects touch. Each box is centred on its object. */
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b)
{
    s32 aHalfW = a->width >> 1;
    s32 aHalfH = a->height >> 1;
    s32 bHalfW = b->width >> 1;
    s32 bHalfH = b->height >> 1;
    s32 dx;
    s16 dy;
    s16 aTop;
    s16 bTop;

    dx = (u16)(CART_DISTANCE(a->pos.x, b->pos.x) >> 8);
    aTop = (a->pos.y >> 8) - aHalfH;
    bTop = (b->pos.y >> 8) - bHalfH;
    dy = CART_DISTANCE(aTop, bTop);

    if ((s16)dx > aHalfW + bHalfW)
        return 0;
    if (dy > aHalfH + bHalfH)
        return 0;
    return 1;
}

extern const struct CartLevel gCartLevels[];

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gCartPaletteBright[];
extern const u8 gHeapTagCartDrawTask[];
extern const u8 gHeapTagCartUnpack[];
extern const u8 gHeapTagCartLines[];
extern const u8 gHeapTagCartLight[];
extern const u8 gHeapTagCartStep[];

/* Makes a palette of the BG buffer brighter: num / 2 times every channel */
#define BRIGHTEN_PALETTE(pal, num)                                            \
    {                                                                         \
        s32 i;                                                                \
                                                                              \
        for (i = 0; i < 16; i++)                                              \
        {                                                                     \
            u16 *color = (u16 *)(i * 2 + (pal) * PALETTE_SIZE + BG_PLTT_BUF); \
            u16 old = *color;                                                 \
            u16 r, g, b;                                                      \
                                                                              \
            b = BLUE(old) * (num) / 2;                                        \
            if (b > 31)                                                       \
                b = 31;                                                       \
                                                                              \
            g = GREEN(old) * (num) / 2;                                       \
            if (g > 31)                                                       \
                g = 31;                                                       \
                                                                              \
            r = RED(old) * (num) / 2;                                         \
            if (r > 31)                                                       \
                r = 31;                                                       \
            *color = r | (g << 5) | (b << 10);                                \
        }                                                                     \
    }

static inline struct Task *draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gCartDrawTaskClass;
    return task;
}

/* Constructor of the mine cart game: loads its graphics, makes the light and starts with the step that sets
 * the level up. */
struct CartGame *cart_game_init(struct CartGame *game, u8 prio, const u8 *tag)
{
    s32 mode;
    s32 pal;
    s32 i;
    u8 *unpacked;
    const u8 *packedGfx;
    u16 *src;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gCartGameClass;
    tile_ring_clear_buffers(&game->tileBufs[MARIO_GROUND]);
    tile_ring_clear_buffers(&game->tileBufs[LUIGI_GROUND]);
    tile_ring_clear_buffers(&game->tileBufs[CART_BACK]);
    REG_BUF_DISPCNT = 0;
    game->flags = 0;

    mode = gCartMode.level;
    if (mode >= CART_LEVEL_ENDLESS)
    {
        game->level = 1;
        game->flags |= CART_FLAG_ENDLESS;
    }
    else
    {
        game->level = mode;
    }

    game->heroSpeed = gCartLevels[game->level].walkSpeed;
    game->heroSlowSpeed = gCartLevels[game->level].walkSpeed - 100;
    game->startGravity = 14;
    game->jumpSpeed = 500;
    game->unused3 = 0;
    game->unused4 = 0;

    game->light = NULL;
    game->unused = 0;
    game->mario = NULL;
    game->luigi = NULL;
    game->title = NULL;
    game->clearBanner = NULL;

    game->levelRecord = read_var(VAR_CART_LEVEL_RECORD);
    game->diamondRecord = read_var(VAR_CART_DIAMOND_RECORD);
    game->cooldownSound = 0;
    game->cooldownFrames = 0;
    game->diamonds = 0;

    game->drawTask = NEW(
        draw_task_init(heap_new(sizeof(struct Task), 1, gHeapTagCartDrawTask, 0), 8, gHeapTagCartDrawTask));
    game->drawTask->parent = &game->task;
    gCartGame = game;

    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = 31;
    REG_BLDY = REG_BUF_BLDY;

    REG_DISPCNT = REG_BUF_DISPCNT & ~DISPCNT_BG2_ON;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(23);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(24) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(29);

    packedGfx = CART_BG_TILES;
    unpacked = heap_new_array(read_packed_length(packedGfx), 1, gHeapTagCartUnpack, 0);
    gRamDecompressRoutine(packedGfx, unpacked);
    CpuFastCopy(unpacked, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    if (unpacked != NULL)
        heap_delete_array(unpacked);

    if (gSys.gbPlayer == 1)
        CpuFastCopy(gCartPaletteBright, BG_PALETTE(0), BG_PLTT_SIZE);
    else
        CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);

    BG_PALETTE(0)[0] = RGB(16, 12, 0);

    for (pal = 0; pal < 16; pal++)
    {
        if (pal == 0 || pal == 2)
            BRIGHTEN_PALETTE(pal, 3)
        else
            BRIGHTEN_PALETTE(pal, 5)
    }

    CpuFastCopy(gCartDarknessMap, BG_MAP(24), 2 * BG_MAP_SIZE);
    gSys.bgPalDirty |= BG_PALETTES_BUT_TEXT;

    src = BG_PALETTE(0);

    for (i = 0; i < 64; i++)
    {
        s32 color = src[i];
        s32 r, g, b;

        b = BLUE(color) * 2;
        if (b > 31)
            b = 31;

        g = GREEN(color);
        if (g > 31)
            g = 31;

        r = RED(color) >> 1;
        if (r > 31)
            r = 31;
        game->dimPalette[i] = r | (g << 5) | (b << 10);
    }

    gCartLines = heap_alloc_block(0, sizeof(struct CartLines), gHeapTagCartLines);
    game->light = NEW(cart_light_init(heap_new(sizeof(struct CartLight), 0, gHeapTagCartLight, 0)));
    gSys.oamSwap = 1;
    game->counter = NULL;

    {
        game->step = NEW(setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagCartStep, 0)));
    }

    return game;
}

/* Destructor of the game: turns its interrupts off, frees everything and lets the room go on. */
void cart_game_destroy(struct CartGame *game, u32 flags)
{
    s32 i;

    game->task.vtable = gCartGameClass;
    music_stop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    cart_game_free_level(game);
    if (game->drawTask != NULL)
        task_remove(game->drawTask, 3);

    dma_cancel_request((u32)gCartLines->win0h);
    if (game->light != NULL)
        cart_light_destroy(game->light, 3);

    heap_free(gCartLines);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.oamSwap = 0;
    task_resume(game->task.parent);
    minigame_free_sprites();
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP;

    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&game->tileBufs[i], 2);

    task_remove(&game->task, flags);
}

extern const u8 gHeapTagCartTitle[];
extern const u8 gHeapTagCartClearBanner[];
extern const u8 gHeapTagCartCounter[];

/* Loads the level: the colours of the sky, the maps, the title, banner and counter, and all its objects. */
void cart_game_load_level(struct CartGame *game)
{
    s32 i;
    s32 j;
    s32 red;
    s32 green;
    s32 redStep;
    s32 greenStep;
    s32 objIndex;
    const struct CartSpawn *spawn;
    struct DialogWindow **window;

    if (game->level == 0)
        game->flags &= CART_FLAG_BG0;
    else
        game->flags |= CART_FLAG_BG0;

    red = FIXED(31);
    green = FIXED(24);
    redStep = 34;
    greenStep = 26;
    for (i = 0; i < CART_LINES; i++)
    {
        gCartLines->color[i] = (red >> 8) | ((green >> 8) << 5);
        red -= redStep;
        green -= greenStep;
    }

    for (j = 0; j < CART_LINES; j++)
        gCartLines->win0h[j] = 0;

    game->bg1OffsetX = 0;
    game->bg1OffsetY = 0;
    game->bg3OffsetX = 0;
    game->bg3OffsetY = 0;
    game->gravity = game->startGravity;
    game->scroll.pos.x = 0;
    game->scroll.pos.y = 0;
    game->unused2 = 0;

    game->waterLine = gCartLevels[game->level].waterLine;
    tile_ring_init_packed(&game->tileBufs[MARIO_GROUND], gCartLevels[game->level].marioMap,
                          gCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(23),
                          gCartLevels[game->level].marioSurfaces);
    tile_ring_init_packed(&game->tileBufs[LUIGI_GROUND], gCartLevels[game->level].luigiMap,
                          gCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(29),
                          gCartLevels[game->level].luigiSurfaces);

    game->title = NEW(cart_title_init(heap_new(sizeof(struct CartTitle), 1, gHeapTagCartTitle, 0)));
    game->clearBanner =
        NEW(slide_banner_init(heap_new(sizeof(struct SlideBanner), 1, gHeapTagCartClearBanner, 0)));
    game->counter = NEW(cart_counter_init(heap_new(sizeof(struct CartCounter), 1, gHeapTagCartCounter, 0)));

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
        cart_counter_set(game->counter, game->diamonds);

    window = &game->window;
    *window = NULL;

    if ((game->flags & CART_FLAG_BG0) == 0)
    {
        *window = dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 28, 13);
        window_set_sound(*window, SOUND_CART_WINDOW);
    }
    else
    {
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        tile_ring_init_packed(&game->tileBufs[CART_BACK], gCartLevels[game->level].mapBack, 96, 32, 0, 0,
                              (u32)BG_MAP(28), NULL);
    }

    if (gCartMode.bg2On)
        game->flags |= CART_FLAG_BLEND;

    spawn = gCartLevels[game->level].spawns;
    for (objIndex = 0; objIndex < CART_OBJS && (spawn->x != 0 || spawn->y != 0); objIndex++)
    {
        game->objects[objIndex] = cart_obj_create(game, spawn);
        spawn++;
    }

    for (; objIndex < CART_OBJS; objIndex++)
        game->objects[objIndex] = NULL;

    game->mario = game->objects[0];
    game->luigi = game->objects[1];
}

extern const u8 gHeapTagCartMario[];
extern const u8 gHeapTagCartLuigi[];
extern const u8 gHeapTagCartBoo[];
extern const u8 gHeapTagCartPole[];
extern const u8 gHeapTagCartMarioDropper[];
extern const u8 gHeapTagCartLuigiDropper[];
extern const u8 gHeapTagCartGroundBat[];
extern const u8 gHeapTagCartDiamond[];
extern const u8 gHeapTagCartHomingBat[];
extern const u8 gHeapTagCartDiamondGoal[];
extern const u8 gHeapTagCartMarioSign[];
extern const u8 gHeapTagCartLuigiSign[];
extern const u8 gHeapTagCartCheep[];
extern const u8 gHeapTagCartLamp[];
extern const u8 gHeapTagCartBattery[];
extern const u8 gHeapTagCartFlame[];
extern const u8 gHeapTagCartGuide[];

/* Frees everything cart_game_load_level made. */
void cart_game_free_level(struct CartGame *game)
{
    s32 j;
    s32 i;
    struct CartObj *obj;

    for (i = 0; i < CART_OBJS; i++)
    {
        obj = game->objects[i];
        if (obj != NULL)
            OBJ_CALL(obj, destroy, 3);
        game->objects[i] = NULL;
    }

    if (game->counter != NULL)
    {
        cart_counter_destroy(game->counter, 3);
        game->counter = NULL;
    }

    if (game->title != NULL)
    {
        cart_title_destroy(game->title, 3);
        game->title = NULL;
    }

    if (game->clearBanner != NULL)
    {
        slide_banner_destroy(game->clearBanner, 3);
        game->clearBanner = NULL;
    }

    if (game->window != NULL)
    {
        dialog_destroy(game->window, 3);
        game->window = NULL;
    }

    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&game->tileBufs[j]);
}

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move,
 * and what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 cart_game_update_objects(struct CartGame *game)
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = CART_PLAYING;
    cart_game_update_sound(game);
    cam = game->scroll.pos;

    if (!(game->flags & CART_FLAG_STOPPED))
    {
        s32 dx = game->mario->pos.x - game->luigi->pos.x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                game->luigi->speedX += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                game->luigi->speedX -= mt19937_next() % 3;
        }
    }

    cart_game_center_camera(game);

    {
        struct CartObj **hero = &game->mario;

        if (UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_FRAME))
            result = CART_LOST;
        cart_game_move_light(game);
        cart_hero_keep_above_ground(*hero, &game->tileBufs[MARIO_GROUND]);
    }

    {
        struct CartObj **hero = &game->luigi;

        if (UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_FRAME))
            result = CART_LOST;
        cart_hero_keep_above_ground(*hero, &game->tileBufs[LUIGI_GROUND]);
    }

    for (i = 2; i < CART_OBJS; i++)
    {
        struct CartObj *obj = game->objects[i];

        if (obj == NULL)
            continue;

        if (obj_in_view(&game->scroll.pos, obj))
        {
            if (!obj_is_near(obj))
            {
                obj_set_near(obj);
                OBJ_CALL(obj, update, NULL, 0, &game->scroll.pos, CART_MSG_ENTER);
            }
        }
        else if (obj_is_near(obj))
        {
            obj_clear_near(obj);
            OBJ_CALL(obj, update, NULL, 0, &game->scroll.pos, CART_MSG_LEAVE);
        }

        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (obj_is_near(obj))
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_POLE:
            if (obj->variant == 1)
                obj->u.pole.drift = (game->scroll.pos.x - cam.x) * 3;
            else
                obj->u.pole.drift = (game->scroll.pos.x - cam.x) * 3 / 2;

            OBJ_CALL(obj, update, NULL, 0, &game->scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_MARIO_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, SOUND_CART_HIT);
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                }

                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LUIGI_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->luigi;

                if (cart_obj_overlap(obj, *hero) && !(game->flags & CART_FLAG_STOPPED))
                {
                    cart_game_play_sound(game, SOUND_CART_HIT);
                    UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_HURT);
                }

                UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_GROUND_BAT:
            if (obj_is_near(obj))
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
                if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                    REMOVE_OBJ(i);
            }
            break;

        case CART_OBJ_HOMING_BAT:
            if (obj_is_near(obj))
            {
                if (cart_obj_overlap(game->objects[i], game->mario))
                    UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
                if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                    REMOVE_OBJ(i);
            }
            break;

        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (obj_is_near(obj))
            {
                if (obj->variant == 1)
                {
                    u32 r = UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        REMOVE_OBJ(i);
                    }
                    else if (r == CART_OBJ_MISSED)
                    {
                        result = CART_LOST;
                    }
                }
                else
                {
                    u32 r = UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        REMOVE_OBJ(i);
                    }
                    else if (r == CART_OBJ_MISSED)
                    {
                        result = CART_LOST;
                    }
                }
            }
            break;

        case CART_OBJ_MARIO_SIGN:
            if (obj_is_near(obj) && UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
            {
                if (gCartGame->flags & CART_FLAG_ENDLESS)
                {
                    if (cart_counter_get(gCartGame->counter) >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_NEXT_LEVEL;
                    else
                        result = CART_LOST;
                }
                else
                {
                    if (cart_counter_get(gCartGame->counter) >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_CLEARED;
                    else
                        result = CART_LOST;
                }

                cart_counter_stop_effect(gCartGame->counter);
            }
            break;

        case CART_OBJ_LUIGI_SIGN:
            if (obj_is_near(obj))
                UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_CHEEP:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->mario;

                if (cart_obj_overlap(obj, *hero))
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LAMP:
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_BATTERY:
        {
            u32 hit = cart_obj_overlap(obj, game->mario);

            if (hit)
            {
                play_sound(SOUND_CART_BATTERY, -1);
                cart_light_grow_to(game->light, CART_LIGHT_FULL_SCALE);
                REMOVE_OBJ(i);
            }
            else
            {
                UPDATE_OBJ(obj, MARIO_GROUND, hit);
            }
            break;
        }

        case CART_OBJ_FLAME:
            UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_GUIDE:
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < CART_OBJS; j++)
    {
        struct CartObj *o = game->objects[j];

        if (o != NULL)
            OBJ_CALL(o, placeSprite, &game->scroll.pos);
    }

    cart_counter_update(game->counter);
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;
    if (result == CART_LOST)
        return CART_LOST;
    return CART_PLAYING;
}

/* Lets the player move the light, turns Mario towards it and puts it around him. */
void cart_game_move_light(struct CartGame *game)
{
    struct Vec2 pos;

    if (game->flags & CART_FLAG_LIGHT_KEYS)
    {
        cart_light_update(game->light, 1);
        if (HERO_NOT_HURT(game->mario))
            MARIO_FACE_LIGHT(game);
    }

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
    cart_light_follow_mario(game->light, &pos);
}

/* Centres the camera between the brothers, within the level. */
void cart_game_center_camera(struct CartGame *game)
{
    s32 dx = game->mario->pos.x - game->luigi->pos.x;

    game->scroll.pos.x = game->luigi->pos.x + dx / 2 - PIXELS(SCREEN_WIDTH / 2);
    if (game->scroll.pos.x < 0)
    {
        game->scroll.pos.x = 0;
    }
    else
    {
        if (game->scroll.pos.x >> 8 >= (gCartLevels[game->level].width - 1) << 8)
            game->scroll.pos.x = (gCartLevels[game->level].width - 1) << 16;
    }

    if (game->scroll.pos.y < 0)
        game->scroll.pos.y = 0;
    else if (game->scroll.pos.y >> 8 >= 96)
        game->scroll.pos.y = PIXELS(96);
}

/* Makes an object of a level. NULL for a kind that does not exist. */
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn)
{
    struct CartObj *obj;
    const void *heapTag;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        heapTag = gHeapTagCartMario;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_LUIGI:
        heapTag = gHeapTagCartLuigi;
        obj = cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, NULL, 0, NULL, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_BOO:
        obj = cart_boo_init(CART_OBJ_NEW(CartBooData, gHeapTagCartBoo), spawn, 0);
        return obj;

    case CART_OBJ_POLE:
        obj = cart_pole_init(CART_OBJ_NEW(CartPoleData, gHeapTagCartPole), spawn, 0);
        cart_pole_create_sprite(obj);
        return obj;

    case CART_OBJ_MARIO_DROPPER:
        obj = cart_mario_dropper_init(CART_OBJ_NEW(CartDropperData, gHeapTagCartMarioDropper), spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_DROPPER:
        obj = cart_luigi_dropper_init(CART_OBJ_NEW(CartDropperData, gHeapTagCartLuigiDropper), spawn, 0);
        return obj;

    case CART_OBJ_GROUND_BAT:
        obj = cart_ground_bat_init(CART_OBJ_NEW(CartMoverData, gHeapTagCartGroundBat), spawn, 0);
        return obj;

    case CART_OBJ_HOMING_BAT:
        obj = cart_homing_bat_init(CART_OBJ_NEW(CartMoverData, gHeapTagCartHomingBat), spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND:
        obj = cart_diamond_init(CART_OBJ_NEW(CartPlainData, gHeapTagCartDiamond), spawn, 0);
        return obj;

    case CART_OBJ_LATE_DIAMOND:
        obj = cart_late_diamond_init(CART_OBJ_NEW(CartPlainData, gHeapTagCartDiamond), spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND_GOAL:
        obj = cart_diamond_goal_init(CART_OBJ_NEW(CartPlainData, gHeapTagCartDiamondGoal), spawn, 0);
        return obj;

    case CART_OBJ_MARIO_SIGN:
        obj = cart_mario_sign_init(CART_OBJ_NEW(CartOverlayData, gHeapTagCartMarioSign), spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_SIGN:
        obj = cart_luigi_sign_init(CART_OBJ_NEW(CartPlainData, gHeapTagCartLuigiSign), spawn, 0);
        return obj;

    case CART_OBJ_CHEEP:
        obj = cart_cheep_init(CART_OBJ_NEW(CartCheepData, gHeapTagCartCheep), spawn, 0);
        return obj;

    case CART_OBJ_BATTERY:
        obj = cart_battery_init(CART_OBJ_NEW(CartBatteryData, gHeapTagCartBattery), spawn, 0);
        return obj;

    case CART_OBJ_LAMP:
        obj = cart_lamp_init(CART_OBJ_NEW(CartLampData, gHeapTagCartLamp), spawn, 0);
        return obj;

    case CART_OBJ_FLAME:
        obj = cart_flame_init(CART_OBJ_NEW(CartPlainData, gHeapTagCartFlame), spawn, 0);
        return obj;

    case CART_OBJ_GUIDE:
        obj = cart_guide_init(CART_OBJ_NEW(CartMoverData, gHeapTagCartGuide), spawn, 0);
        return obj;

    default:
        return NULL;
    }
}

/* Stops both brothers, or lets them run again with the keys for jumps and light. */
void cart_game_set_stopped(struct CartGame *game, u32 stopped)
{
    if (stopped)
    {
        game->flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        game->flags |= CART_FLAG_STOPPED;
        cart_hero_stop(game->mario);
        cart_hero_stop(game->luigi);
    }
    else
    {
        game->flags |= CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS;
        game->flags &= ~CART_FLAG_STOPPED;
        cart_hero_start_run(game->mario);
        cart_hero_start_run(game->luigi);
    }
}

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void cart_draw_task_update(struct Task *task)
{
    struct CartGame *game = (struct CartGame *)task->parent;
    u16 *oam;
    s32 waterLine;
    s32 scrollX;
    u16 phase;
    s32 row;

    sprites_step_anims();
    sprites_draw();
    oam = gSys.oamCur;
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;

    tile_ring_scroll(&game->tileBufs[MARIO_GROUND], (game->bg1OffsetX + game->scroll.pos.x) >> 8,
                     (game->bg1OffsetY + game->scroll.pos.y) >> 8);
    tile_ring_scroll(&game->tileBufs[LUIGI_GROUND], (game->bg3OffsetX + game->scroll.pos.x) >> 8,
                     (game->bg3OffsetY + game->scroll.pos.y) >> 8);
    if (game->flags & CART_FLAG_BG0)
    {
        tile_ring_scroll(&game->tileBufs[CART_BACK], (game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8,
                         (game->bg3OffsetY + game->scroll.pos.y) / 4 >> 8);
        REG_BUF_BG0HOFS = (game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8;
        REG_BUF_BG0VOFS = (game->bg3OffsetY + game->scroll.pos.y) / 4 >> 8;
    }

    REG_BUF_BG1HOFS = (game->bg1OffsetX + game->scroll.pos.x) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.pos.y) >> 8;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + game->scroll.pos.x) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + game->scroll.pos.y) >> 8;

    waterLine = game->waterLine;
    scrollX = game->scroll.pos.x >> 8;

    if (waterLine != 0)
    {
        gCartLines->wavePhase += 4;
        phase = gCartLines->wavePhase;
        gCartLines->surfaceY = (SINE(phase >> 1) * 2 + PIXELS(waterLine)) >> 8;

        /* BUG: surfaceY is no address, meant was probably waveScroll */
        MEM_FILL(0, (void *)(u32)gCartLines->surfaceY, sizeof(gCartLines->waveScroll));

        for (row = gCartLines->surfaceY; row < SCREEN_HEIGHT; row++)
        {
            gCartLines->waveScroll[row] = scrollX + (COSINE(phase) >> 7);
            phase += 4;
        }
    }
}
