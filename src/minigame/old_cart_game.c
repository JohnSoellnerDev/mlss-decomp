/* The earlier mine cart game: interrupts, set-up, loading a level, updating and creating its objects. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "minigame/cart_common.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/old_cart_banners.h"
#include "minigame/old_cart_classes.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "minigame/old_cart_objects.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

struct Sprite;

#define SOUND_OLD_CART_BATTERY 0x51

static inline bool light_is_off(struct OldCartLight *light)
{
    return !(light->flags & OLD_CART_LIGHT_ON);
}

extern const u8 gOldCartGameClass[];
extern const u8 gHeapTagOldCartDrawTask[];
extern const u8 gHeapTagOldCartUnpack[];
extern const u8 gHeapTagOldCartLight[];
extern const u8 gHeapTagOldCartCounter[];
extern const u8 gHeapTagOldCartLines[];
extern const u8 gHeapTagOldCartStep[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Copies the tile layers to VRAM and moves the waves. */
void old_cart_irq_vblank(void)
{
    u16 phase;
    s32 line;

    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[MARIO_GROUND]);
    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[LUIGI_GROUND]);
    tile_ring_copy_to_vram(&gOldCartGame->tileBufs[CART_BACK]);
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;

    if (gOldCartGame->waterLine != 0)
    {
        gOldCartGame->wavePhase += 2;
        gOldCartLines->waterLine =
            (SINE(gOldCartGame->wavePhase / 2) * 2 + PIXELS(gOldCartGame->waterLine)) >> 8;
        phase = gOldCartGame->wavePhase;
        for (line = gOldCartLines->waterLine; line < SCREEN_HEIGHT; line++)
        {
            gOldCartGame->waveOffsets[line] = COSINE(phase) >> 8;
            phase++;
        }
    }
}

/* Scrolls BG2 for the light, and below the water line changes to the dark colours and shifts the ground. */
void old_cart_irq_hblank(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < SCREEN_HEIGHT)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, sizeof(gOldCartGame->waterPalette));
            REG_BG1HOFS = (gOldCartGame->scroll.pos.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }

        if (light_is_off(gOldCartGame->light))
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 128 - scanline;
        }
        else
        {
            REG_BG2HOFS = gOldCartLines->lines[scanline].scrollX;
            REG_BG2VOFS = gOldCartLines->lines[scanline].scrollY;
            REG_BLDALPHA = gOldCartLines->lines[scanline].blend;
        }
    }
}

/* The same with the black bars that close the picture. */
void old_cart_irq_hblank_bars(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < SCREEN_HEIGHT)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, sizeof(gOldCartGame->waterPalette));
            REG_BG1HOFS = (gOldCartGame->scroll.pos.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }

        if (scanline <= gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDY = BLDY_BLACK;
        }
        else if (scanline > SCREEN_HEIGHT - gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDY = BLDY_BLACK;
        }
        else if (light_is_off(gOldCartGame->light))
        {
            REG_BG2HOFS = 0;
            REG_BG2VOFS = 128 - scanline;
        }
        else
        {
            REG_BG2HOFS = gOldCartLines->lines[scanline].scrollX;
            REG_BG2VOFS = gOldCartLines->lines[scanline].scrollY;
            REG_BLDALPHA = gOldCartLines->lines[scanline].blend;
            REG_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
        }
    }
}

/* Whether the boxes of two objects touch */
u32 old_cart_obj_overlap(struct CartObj *a, struct CartObj *b)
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

/* Twice as bright */
static inline u16 palette_scale2(u16 v)
{
    u32 b = BLUE(v) << 1;
    u32 g;
    u32 r;

    if (b > 31)
        b = 31;

    g = GREEN(v) << 1;
    if (g > 31)
        g = 31;

    r = RED(v) << 1;
    if (r > 31)
        r = 31;
    return r | (g << 5) | (b << 10);
}

/* Half as bright */
static inline u16 palette_half(const u16 *c)
{
    u16 b = (*c & 0xFC00) << 1;
    u16 g = (*c & 0x3E0) >> 1;
    u16 r = (*c & 0x1F) >> 1;

    return (b & 0xFC00) | (g & 0x3E0) | (r & 0x1F);
}

static inline struct Task *draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gOldCartDrawTaskClass;
    return task;
}

/* Makes the game with its three tile layers, its light, its counter and its banners. */
struct OldCartGame *old_cart_game_init(struct OldCartGame *game, u8 prio, const u8 *tag)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;

    task_insert(&game->task, prio, tag);
    game->task.vtable = gOldCartGameClass;

    tile_ring_clear_buffers(&game->tileBufs[0]);
    tile_ring_clear_buffers(&game->tileBufs[1]);
    tile_ring_clear_buffers(&game->tileBufs[2]);

    game->level = gCartMode.level;
    game->heroSpeed = gOldCartLevels[game->level].walkSpeed;
    game->heroSlowSpeed = gOldCartLevels[game->level].walkSpeed - 100;
    game->startGravity = 18;
    game->jumpSpeed = 650;
    game->unused2 = 0;
    game->unused3 = 0;
    game->light = NULL;
    game->unused4 = 0;
    game->mario = NULL;
    game->luigi = NULL;
    game->title = NULL;
    game->endBanner = NULL;
    game->flags = 0;

    game->drawTask = NEW(draw_task_init(heap_new(sizeof(struct Task), 1, gHeapTagOldCartDrawTask, 0), 8,
                                        gHeapTagOldCartDrawTask));
    game->drawTask->parent = &game->task;
    gOldCartGame = game;

    REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = BLDY_BLACK;
    REG_BLDY = REG_BUF_BLDY;

    REG_DISPCNT = REG_BUF_DISPCNT & ~DISPCNT_BG2_ON;
    REG_BUF_DISPCNT |= DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(30);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(20);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(17);

    src = CART_BG_TILES;
    buf = heap_new_array(read_packed_length(src), 1, gHeapTagOldCartUnpack, 0);
    gRamDecompressRoutine(src, buf);
    CpuFastCopy(buf, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    if (buf != NULL)
        heap_delete_array(buf);

    CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);
    BG_PALETTE(0)[0] = 0;
    for (i = 0; i < 128; i++)
    {
        u16 *color = &BG_PALETTE(0)[i];

        *color = palette_scale2(*color);
    }

    CpuFastCopy(gCartDarknessMap, BG_MAP(18), 2 * BG_MAP_SIZE);
    gSys.bgPalDirty |= 0xFF;

    for (j = 0; j < 64; j++)
        game->waterPalette[j] = palette_half(&gCartPalette[j]);

    game->light = NEW(old_cart_light_init(heap_new(sizeof(struct OldCartLight), 0, gHeapTagOldCartLight, 0)));
    gSys.oamSwap = 1;
    game->counter =
        NEW(old_cart_counter_init(heap_new(sizeof(struct OldCartCounter), 1, gHeapTagOldCartCounter, 0)));
    gOldCartLines = heap_alloc_block(1, sizeof(struct OldCartLines), gHeapTagOldCartLines);
    game->step = NEW(old_setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartStep, 0)));

    for (k = 0; k < SCREEN_HEIGHT; k++)
    {
        gOldCartLines->lines[k].scrollX = 0;
        gOldCartLines->lines[k].scrollY = 128;
        gOldCartLines->lines[k].blend = 0;
    }

    return game;
}

void old_cart_game_destroy(struct OldCartGame *game, u32 flags)
{
    s32 i;

    game->task.vtable = gOldCartGameClass;
    music_stop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    old_cart_game_free_level(game);

    if (game->counter != NULL)
        old_cart_counter_destroy(game->counter, 3);
    if (game->drawTask != NULL)
        task_remove(game->drawTask, 3);
    if (game->light != NULL)
        old_cart_light_destroy(game->light, 3);

    heap_free(gOldCartLines);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.oamSwap = 0;
    task_resume(game->task.parent);
    minigame_free_sprites();

    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&game->tileBufs[i], 2);

    task_remove(&game->task, flags);
}

struct TileRing;

extern const u8 gHeapTagOldCartMario[];
extern const u8 gHeapTagOldCartLuigi[];
extern const u8 gHeapTagOldCartBoo[];
extern const u8 gHeapTagOldCartPole[];
extern const u8 gHeapTagOldCartMarioDropper[];
extern const u8 gHeapTagOldCartLuigiDropper[];
extern const u8 gHeapTagOldCartGroundBat[];
extern const u8 gHeapTagOldCartHomingBat[];
extern const u8 gHeapTagOldCartDiamond[];
extern const u8 gHeapTagOldCartDiamondGoal[];
extern const u8 gHeapTagOldCartMarioSign[];
extern const u8 gHeapTagOldCartLuigiSign[];
extern const u8 gHeapTagOldCartCheep[];
extern const u8 gHeapTagOldCartBattery[];
extern const u8 gHeapTagOldCartLamp[];
extern const u8 gHeapTagOldCartFlame[];

extern const u8 gHeapTagOldCartTitle[];
extern const u8 gHeapTagOldCartGoalBanner[];

/* Loads the maps, colours and objects of the current level. */
void old_cart_game_load_level(struct OldCartGame *game)
{
    const struct CartSpawn *spawn;
    s32 i;

    game->bg1OffsetX = 0;
    game->bg1OffsetY = 0;
    game->bg3OffsetX = 0;
    game->bg3OffsetY = 0;
    game->gravity = game->startGravity;
    game->scroll.pos.x = 0;
    game->scroll.pos.y = 0;
    game->unused = 0;
    game->waterLine = gOldCartLevels[game->level].waterLine;

    spawn = gOldCartLevels[game->level].spawns;
    for (i = 0; i < CART_OBJS && (spawn->x != 0 || spawn->y != 0); i++)
    {
        game->objects[i] = old_cart_obj_create(game, spawn);
        spawn++;
    }

    for (; i < CART_OBJS; i++)
        game->objects[i] = NULL;

    game->mario = game->objects[0];
    game->luigi = game->objects[1];

    tile_ring_init_packed(&game->tileBufs[MARIO_GROUND], gOldCartLevels[game->level].marioMap,
                          gOldCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(20),
                          gOldCartLevels[game->level].marioSurfaces);
    tile_ring_init_packed(&game->tileBufs[LUIGI_GROUND], gOldCartLevels[game->level].luigiMap,
                          gOldCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(17),
                          gOldCartLevels[game->level].luigiSurfaces);
    tile_ring_init_packed(&game->tileBufs[CART_BACK], gOldCartLevels[game->level].mapBack, 96, 32, 0, 0,
                          (u32)BG_MAP(30), NULL);

    game->title = NEW(old_cart_title_init(heap_new(sizeof(struct OldCartTitle), 1, gHeapTagOldCartTitle, 0)));
    game->endBanner = NEW(
        old_cart_end_banner_init(heap_new(sizeof(struct OldCartEndBanner), 1, gHeapTagOldCartGoalBanner, 0)));
    game->window = NULL;

    if (game->level >= 4)
        gCartMode.bg2On = 0;
}

void old_cart_game_free_level(struct OldCartGame *game)
{
    s32 j;
    struct CartObj *obj;
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        obj = game->objects[i];
        if (obj != NULL)
            OBJ_CALL(obj, destroy, 3);
        game->objects[i] = NULL;
    }

    if (game->title != NULL)
    {
        old_cart_title_destroy(game->title, 3);
        game->title = NULL;
    }

    if (game->endBanner != NULL)
    {
        old_cart_end_banner_destroy(game->endBanner, 3);
        game->endBanner = NULL;
    }

    if (game->window != NULL)
    {
        dialog_destroy(game->window, 3);
        game->window = NULL;
    }

    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&game->tileBufs[j]);
}

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move, and
 * what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 old_cart_game_update_objects(struct OldCartGame *game)
{
    s32 result;
    struct Vec2 oldScroll;
    struct Vec2 pos;
    s32 i;
    s32 dx;
    s32 j;

    result = CART_PLAYING;
    oldScroll = game->scroll.pos;
    dx = game->mario->pos.x - game->luigi->pos.x;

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

    old_cart_game_center_camera(game);

    {
        struct CartObj **hero = &game->mario;
        u32 flags;
        u32 lightMoves;

        UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_FRAME);
        flags = game->flags;

        lightMoves = CART_FLAG_JUMP_KEYS;
        lightMoves &= flags;
        if (lightMoves)
        {
            old_cart_light_update(game->light, gCartMode.lightMoves);

            if (HERO_NOT_HURT(*hero))
            {
                MARIO_FACE_LIGHT(game);
            }

            VEC2_COPY(&pos, &game->mario->pos);
            pos.x -= game->scroll.pos.x;
            pos.y -= game->scroll.pos.y;
            old_cart_light_follow_mario(game->light, &pos);
        }

        old_cart_hero_keep_above_ground(game->mario, &game->tileBufs[MARIO_GROUND]);
    }

    {
        struct CartObj **hero = &game->luigi;

        UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_FRAME);
        old_cart_hero_keep_above_ground(*hero, &game->tileBufs[LUIGI_GROUND]);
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
                obj->u.pole.drift = (game->scroll.pos.x - oldScroll.x) * 3;
            else
                obj->u.pole.drift = (game->scroll.pos.x - oldScroll.x) * 3 / 2;

            OBJ_CALL(obj, update, NULL, 0, &game->scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_MARIO_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->mario;

                if (old_cart_obj_overlap(obj, *hero))
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LUIGI_DROPPER:
            if (obj_is_near(obj))
            {
                struct CartObj **hero = &game->luigi;

                if (old_cart_obj_overlap(obj, *hero))
                    UPDATE_OBJ(*hero, LUIGI_GROUND, CART_MSG_HURT);
                UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_GROUND_BAT:
            if (obj_is_near(obj))
            {
                if (old_cart_obj_overlap(game->objects[i], game->mario))
                    UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
                if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                    REMOVE_OBJ(i);
            }
            break;

        case CART_OBJ_HOMING_BAT:
            if (old_cart_light_hits(game->light, &obj->pos, &game->mario->pos))
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_LIT);
            if (old_cart_obj_overlap(game->objects[i], game->mario))
                UPDATE_OBJ(game->mario, MARIO_GROUND, CART_MSG_HURT);
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (obj_is_near(obj))
            {
                if (obj->variant == 1)
                {
                    if (UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME))
                        REMOVE_OBJ(i);
                }
                else if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
                {
                    REMOVE_OBJ(i);
                }
            }
            break;

        case CART_OBJ_DIAMOND_GOAL:
            if (UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
            {
                REMOVE_OBJ(i);
                game->mario->state = HERO_STATE_GONE;
                game->luigi->state = HERO_STATE_GONE;
                result = CART_CLEARED;
            }
            break;

        case CART_OBJ_MARIO_SIGN:
            if (obj_is_near(obj) && UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME))
            {
                result = CART_NEXT_LEVEL;
                old_cart_counter_stop_effect(gOldCartGame->counter);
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

                if (old_cart_obj_overlap(obj, *hero))
                    UPDATE_OBJ(*hero, MARIO_GROUND, CART_MSG_HURT);
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LAMP:
            UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;

        case CART_OBJ_BATTERY:
            if (old_cart_obj_overlap(obj, game->mario))
            {
                play_sound(SOUND_OLD_CART_BATTERY, -1);
                old_cart_light_grow_to(game->light, FIXED(1) * 256);
                REMOVE_OBJ(i);
            }
            else
            {
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_FLAME:
            UPDATE_OBJ(obj, LUIGI_GROUND, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < CART_OBJS; j++)
    {
        struct CartObj *obj = game->objects[j];

        if (obj != NULL)
            OBJ_CALL(obj, placeSprite, &game->scroll.pos);
    }

    old_cart_counter_update(game->counter);
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;
    return CART_PLAYING;
}

/* Keeps the middle between the brothers on the screen. */
void old_cart_game_center_camera(struct OldCartGame *game)
{
    s32 dx = game->mario->pos.x - game->luigi->pos.x;

    game->scroll.pos.x = game->luigi->pos.x + dx / 2 - PIXELS(SCREEN_WIDTH / 2);
    game->scroll.pos.y = (game->luigi->pos.y + game->mario->pos.y) / 2 - PIXELS(140);

    if (game->scroll.pos.x < 0)
    {
        game->scroll.pos.x = 0;
    }
    else
    {
        if (game->scroll.pos.x >> 8 >= (gOldCartLevels[game->level].width - 1) << 8)
            game->scroll.pos.x = (gOldCartLevels[game->level].width - 1) << 16;
    }

    if (game->scroll.pos.y < 0)
        game->scroll.pos.y = 0;
    else if (game->scroll.pos.y >> 8 >= 96)
        game->scroll.pos.y = PIXELS(96);
}

struct CartObj *old_cart_obj_create(struct OldCartGame *game, const struct CartSpawn *spawn)
{
    struct CartObj *obj;
    const u8 *heapTag;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        heapTag = gHeapTagOldCartMario;
        obj = old_cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, 0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_LUIGI:
        heapTag = gHeapTagOldCartLuigi;
        obj = old_cart_hero_init(heap_new(sizeof(struct CartObj), 1, heapTag, 0), spawn, 0);
        OBJ_CALL(obj, update, 0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_BOO:
        obj = old_cart_boo_init(CART_OBJ_NEW(CartBooData, gHeapTagOldCartBoo), spawn, 0);
        return obj;

    case CART_OBJ_POLE:
        obj = old_cart_pole_init(CART_OBJ_NEW(CartPoleData, gHeapTagOldCartPole), spawn, 0);
        old_cart_pole_create_sprite(obj);
        return obj;

    case CART_OBJ_MARIO_DROPPER:
        obj =
            old_cart_mario_dropper_init(CART_OBJ_NEW(CartDropperData, gHeapTagOldCartMarioDropper), spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_DROPPER:
        obj =
            old_cart_luigi_dropper_init(CART_OBJ_NEW(CartDropperData, gHeapTagOldCartLuigiDropper), spawn, 0);
        return obj;

    case CART_OBJ_GROUND_BAT:
        obj = old_cart_ground_bat_init(CART_OBJ_NEW(CartMoverData, gHeapTagOldCartGroundBat), spawn, 0);
        return obj;

    case CART_OBJ_HOMING_BAT:
        obj = old_cart_homing_bat_init(CART_OBJ_NEW(CartMoverData, gHeapTagOldCartHomingBat), spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND:
        obj = old_cart_diamond_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartDiamond), spawn, 0);
        return obj;

    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = old_cart_late_diamond_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartDiamond), spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND_GOAL:
        obj = old_cart_diamond_goal_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartDiamondGoal), spawn, 0);
        return obj;

    case CART_OBJ_MARIO_SIGN:
        obj = old_cart_mario_sign_init(CART_OBJ_NEW(CartOverlayData, gHeapTagOldCartMarioSign), spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_SIGN:
        obj = old_cart_luigi_sign_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartLuigiSign), spawn, 0);
        return obj;

    case CART_OBJ_CHEEP:
        obj = old_cart_cheep_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartCheep), spawn, 0);
        return obj;

    case CART_OBJ_BATTERY:
        obj = old_cart_battery_init(CART_OBJ_NEW(CartBatteryData, gHeapTagOldCartBattery), spawn, 0);
        return obj;

    case CART_OBJ_LAMP:
        obj = old_cart_lamp_init(CART_OBJ_NEW(CartLampData, gHeapTagOldCartLamp), spawn, 0);
        return obj;

    case CART_OBJ_FLAME:
        obj = old_cart_flame_init(CART_OBJ_NEW(CartPlainData, gHeapTagOldCartFlame), spawn, 0);
        return obj;

    default:
        return NULL;
    }
}

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void old_cart_draw_task_update(struct Task *task)
{
    struct OldCartGame *game = (struct OldCartGame *)task->parent;
    u16 *oamCur;

    sprites_step_anims();
    sprites_draw();
    oamCur = gSys.oamCur;
    WRITE_OAM_NODES(oamCur);
    gSys.oamCur = oamCur;

    tile_ring_scroll(&game->tileBufs[MARIO_GROUND], (game->bg1OffsetX + game->scroll.pos.x) >> 8,
                     (game->bg1OffsetY + game->scroll.pos.y) >> 8);
    tile_ring_scroll(&game->tileBufs[LUIGI_GROUND], (game->bg3OffsetX + game->scroll.pos.x) >> 8,
                     (game->bg3OffsetY + game->scroll.pos.y) >> 8);
    tile_ring_scroll(&game->tileBufs[CART_BACK], (game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8,
                     (game->bg3OffsetY + game->scroll.pos.y) / 4 >> 8);

    REG_BUF_BG1HOFS = (game->bg1OffsetX + game->scroll.pos.x) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.pos.y) >> 8;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + game->scroll.pos.x) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + game->scroll.pos.y) >> 8;
    REG_BUF_BG0HOFS = (game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8;
    REG_BUF_BG0VOFS = (game->bg3OffsetY + game->scroll.pos.y) / 4 >> 8;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                     BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
}
