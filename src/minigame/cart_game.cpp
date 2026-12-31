/* The mine cart game (struct CartGame): its steps from the setup of a level to Game Over, loading a level,
 * Mario and Luigi in their carts, the bats, the diamonds and the other objects. */

#include "global.h"
#include "actor/pickup_steps.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_banners.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_common.h"
#include "minigame/cart_diamonds.h"
#include "minigame/cart_game.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_light.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/cart_steps.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/old_cart_objects.h"
#include "minigame/tile_ring.h"
#include "script/script_vars.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/dialog_window.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

extern const struct CartLevel gCartLevels[];
extern const u8 gCartPaletteBright[];

struct TileRing;

#define SOUND_DIAMOND 0x3B

/* Sprite animations used by the walker. */
enum GuideAnim
{
    GUIDE_ANIM_WALK = 0,
    GUIDE_ANIM_STAND = 1,
    GUIDE_ANIM_JUMP_START = 2,
    GUIDE_ANIM_JUMP_AIR = 3,
    GUIDE_ANIM_JUMP_LAND = 4
};

/* CartGuide.phase */
enum GuideFollow
{
    GUIDE_FOLLOW_WAIT,
    GUIDE_FOLLOW_RUN,
    GUIDE_FOLLOW_STOP,
};

#define GUIDE_JUMP_X (895 * ONE_PIXEL)

/* Animations of the sign; the ones of CART_LEVEL_ENDLESS say nothing about the next level */
#define SIGN_ANIM_CAPTION_5 0xA

#define SOUND_LEVEL_END    0xAC
#define CHEEP_JUMP_SPEED   -800
#define CHEEP_TRIGGER_DIST (40 * ONE_PIXEL)

/* CartStep.state of the tutorial. *_TEXT shows a text, *_READ waits until it was read; after a failed
 * exercise black bars close and open the picture (*_CLOSE, *_OPEN). */
enum CartTutorialState
{
    TUTORIAL_START = 0,

    TUTORIAL_PRACTICE_WAIT = 0x14,
    TUTORIAL_LIGHT_FIRST_TEXT,
    TUTORIAL_LIGHT_HIDE_TEXT,
    TUTORIAL_LIGHT_MOVE_READ,
    TUTORIAL_LIGHT_MOVE,
    TUTORIAL_LIGHT_LUIGI_READ,
    TUTORIAL_LIGHT_LUIGI,
    TUTORIAL_LIGHT_DONE_READ,
    TUTORIAL_JUMPS_TEXT,
    TUTORIAL_JUMPS_READ,
    TUTORIAL_PRACTICE_TEXT,
    TUTORIAL_LIGHT_MOVE_TEXT,
    TUTORIAL_LIGHT_HIDE,
    TUTORIAL_LIGHT_ON,

    TUTORIAL_MARIO_JUMP_TEXT = 0x28,
    TUTORIAL_MARIO_JUMP_READ,
    TUTORIAL_MARIO_JUMP,
    TUTORIAL_MARIO_JUMP_LAND,
    TUTORIAL_LUIGI_JUMP_WAIT,
    TUTORIAL_LUIGI_JUMP_TEXT,
    TUTORIAL_LUIGI_JUMP_READ,
    TUTORIAL_LUIGI_JUMP,
    TUTORIAL_NOT_MARIO,
    TUTORIAL_NOT_LUIGI = 0x32,
    TUTORIAL_LUIGI_JUMP_LAND = 0x5A,
    TUTORIAL_JUMPS_DONE_READ,

    TUTORIAL_DIAMONDS_TEXT = 0x64,
    TUTORIAL_DIAMONDS_READ,
    TUTORIAL_MARIO_DIAMOND_TEXT,
    TUTORIAL_MARIO_DIAMOND_READ,
    TUTORIAL_MARIO_DIAMOND_START = 0x6E,
    TUTORIAL_MARIO_DIAMOND,
    TUTORIAL_MARIO_DIAMOND_TAKEN,
    TUTORIAL_MARIO_DIAMOND_FAILED,
    TUTORIAL_MARIO_DIAMOND_CLOSE,
    TUTORIAL_MARIO_DIAMOND_OPEN,

    TUTORIAL_LUIGI_DIAMOND_TEXT = 0x78,
    TUTORIAL_LUIGI_DIAMOND_READ,
    TUTORIAL_LUIGI_DIAMOND,
    TUTORIAL_DIAMONDS_DONE_READ,
    TUTORIAL_LUIGI_DIAMOND_FAILED,
    TUTORIAL_LUIGI_DIAMOND_CLOSE,
    TUTORIAL_LUIGI_DIAMOND_OPEN,

    TUTORIAL_DROPPERS_TEXT = 0x82,
    TUTORIAL_DROPPERS_READ,
    TUTORIAL_DROPPERS_START,
    TUTORIAL_DROPPERS,
    TUTORIAL_DROPPERS_FAILED,
    TUTORIAL_DROPPERS_CLOSE,
    TUTORIAL_DROPPERS_OPEN,

    TUTORIAL_BATTERY_START = 0x8B,
    TUTORIAL_BATTERY_TEXT,
    TUTORIAL_BATTERY_READ,
    TUTORIAL_BATTERY,
    TUTORIAL_BATTERY_FAILED,
    TUTORIAL_BATTERY_CLOSE,
    TUTORIAL_BATTERY_OPEN,

    TUTORIAL_OVER_TEXT = 0x96,
    TUTORIAL_OVER_READ,
    TUTORIAL_OVER_WAIT,
    TUTORIAL_END,
};

/* CartStep.state of the start of a level */
enum CartReadyState
{
    READY_BLEND,
    READY_TITLE,
    READY_TITLE_WAIT,
    READY_LIGHT, /* while the title leaves, the light moves from the middle of the screen to Luigi */
    READY_GO,
};

#define LIGHT_FRAMES 50

struct CartGame;

/* CartStep.state while a level is played. The window takes the place of BG0. */
enum CartPlayState
{
    PLAY_RUN,
    PLAY_QUIT_CLEAR_BG0, /* SELECT was pressed: ask whether to quit */
    PLAY_QUIT_OPEN,
    PLAY_QUIT_ASK,
    PLAY_QUIT_CLOSE,
    PLAY_QUIT_RESTORE_BG0,
    PLAY_LEAVE = 10,
    PLAY_LEAVE_CLOSE,
};

/* CartStep.state of the end of a level */
enum CartNextState
{
    NEXT_START,
    NEXT_WAIT,
    NEXT_LAND, /* both brothers have to be on the ground */
    NEXT_BANNER,
    NEXT_SIGNS,
    NEXT_CLOSE,
};

/* CartStep.state of the end of the last level */
enum CartClearState
{
    CLEAR_START,
    CLEAR_WAIT,
    CLEAR_LIGHT, /* the light grows over the whole screen */
    CLEAR_BANNER,
    CLEAR_CLOSE,
    CLEAR_END,
};

#define CLEAR_BARS_SPEED (4 * ONE_PIXEL)

/* CartStep.state when the level is lost */
enum CartGameOverState
{
    OVER_START,
    OVER_LAND,
    OVER_WAIT,
    OVER_BANNER,
    OVER_CLOSE,
    OVER_BLACK,
    OVER_END,
};

static struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn);

static void hblank_irq_off(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
}

static void hblank_irq_on(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
}

/* Saves the level reached and the diamonds, and the records when they are beaten. */
static void cart_save_results(void)
{
    u16 level;

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
        write_var(VAR_CART_LEVEL, CART_LEVEL_ENDLESS);
    else
        write_var(VAR_CART_LEVEL, gCartGame->level);

    level = read_var(VAR_CART_LEVEL);
    if (level > gCartGame->levelRecord)
        write_var(VAR_CART_LEVEL_RECORD, level);

    write_var(VAR_CART_DIAMONDS, gCartGame->counter->get());
    if (gCartGame->counter->get() > gCartGame->diamondRecord)
        write_var(VAR_CART_DIAMOND_RECORD, gCartGame->counter->get());
    game_var_write(CART_VAR_RESULT_LEVEL, gCartGame->level);
}

/* HBlank interrupt while black bars close the picture: darkens the lines of the bars, and between them shows
 * the light like cart_irq_hblank. */
static void cart_irq_hblank_bars(void)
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
static u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b)
{
    s32 aHalfW = a->width >> 1;
    s32 aHalfH = a->height >> 1;
    s32 bHalfW = b->width >> 1;
    s32 bHalfH = b->height >> 1;
    s32 dx;
    s16 dy;
    s16 aTop;
    s16 bTop;

    dx = (u16)((a->pos.x > b->pos.x   ? a->pos.x - b->pos.x
                : a->pos.x < b->pos.x ? b->pos.x - a->pos.x
                                      : 0) >>
               8);
    aTop = (a->pos.y >> 8) - aHalfH;
    bTop = (b->pos.y >> 8) - bHalfH;
    dy = aTop > bTop ? aTop - bTop : aTop < bTop ? bTop - aTop : 0;

    if ((s16)dx > aHalfW + bHalfW)
        return 0;
    if (dy > aHalfH + bHalfH)
        return 0;
    return 1;
}

/* Makes the task that draws the game. */
CartDrawTask::CartDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Constructor of the mine cart game: loads its graphics, makes the light and starts with the step that sets
 * the level up. */
CartGame::CartGame(u8 prio, const char *tag) : Task(prio, tag)
{
    s32 mode;
    s32 pal;
    s32 i;
    u8 *unpacked;
    const u8 *packedGfx;
    u16 *src;

    REG_BUF_DISPCNT = 0;
    flags = 0;

    mode = gCartMode.level;
    if (mode >= CART_LEVEL_ENDLESS)
    {
        level = 1;
        flags |= CART_FLAG_ENDLESS;
    }
    else
    {
        level = mode;
    }

    heroSpeed = gCartLevels[level].walkSpeed;
    heroSlowSpeed = gCartLevels[level].walkSpeed - 100;
    startGravity = 14;
    jumpSpeed = 500;
    unused3 = 0;
    unused4 = 0;

    light = NULL;
    unused = 0;
    mario = NULL;
    luigi = NULL;
    title = NULL;
    clearBanner = NULL;

    levelRecord = read_var(VAR_CART_LEVEL_RECORD);
    diamondRecord = read_var(VAR_CART_DIAMOND_RECORD);
    cooldownSound = 0;
    cooldownFrames = 0;
    diamonds = 0;

    drawTask = new (1, "OTKD", 0) CartDrawTask(8, "OTKD");
    drawTask->parent = this;
    gCartGame = this;

    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = 31;
    REG_BLDY = REG_BUF_BLDY;

    REG_DISPCNT = REG_BUF_DISPCNT & ~DISPCNT_BG2_ON;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(23);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(24) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(29);

    packedGfx = gCartTiles;
    unpacked = new (1, "WORK", 0) u8[read_packed_length(packedGfx)];
    gRamDecompressRoutine(packedGfx, unpacked);
    CpuFastCopy(unpacked, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    delete[] unpacked;

    if (gSys.gbPlayer == 1)
        CpuFastCopy(gCartPaletteBright, BG_PALETTE(0), BG_PLTT_SIZE);
    else
        CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);

    BG_PALETTE(0)[0] = RGB(16, 12, 0);

    for (pal = 0; pal < 16; pal++)
    {
        if (pal == 0 || pal == 2)
        {
            s32 i;

            for (i = 0; i < 16; i++)
            {
                u16 *color = (u16 *)(i * 2 + pal * PALETTE_SIZE + BG_PLTT_BUF);
                u16 old = *color;
                u16 r, g, b;

                b = BLUE(old) * 3 / 2;
                if (b > 31)
                    b = 31;

                g = GREEN(old) * 3 / 2;
                if (g > 31)
                    g = 31;

                r = RED(old) * 3 / 2;
                if (r > 31)
                    r = 31;
                *color = r | (g << 5) | (b << 10);
            }
        }

        else
        {
            s32 i;

            for (i = 0; i < 16; i++)
            {
                u16 *color = (u16 *)(i * 2 + pal * PALETTE_SIZE + BG_PLTT_BUF);
                u16 old = *color;
                u16 r, g, b;

                b = BLUE(old) * 5 / 2;
                if (b > 31)
                    b = 31;

                g = GREEN(old) * 5 / 2;
                if (g > 31)
                    g = 31;

                r = RED(old) * 5 / 2;
                if (r > 31)
                    r = 31;
                *color = r | (g << 5) | (b << 10);
            }
        }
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
        dimPalette[i] = r | (g << 5) | (b << 10);
    }

    gCartLines = heap_alloc_block(0, sizeof(struct CartLines), "HBWK");
    light = new (0, "LIGH", 0) CartLight();
    gSys.oamSwap = 1;
    counter = NULL;

    step = new (1, "phaz", 0) CartSetupStep;
}

/* Destructor of the game: turns its interrupts off, frees everything and lets the room go on. */
CartGame::~CartGame()
{
    music_stop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    hblank_irq_off();

    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    free_level();
    delete drawTask;

    dma_cancel_request((u32)gCartLines->win0h);
    delete light;

    heap_free(gCartLines);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.oamSwap = 0;
    parent->resume();
    minigame_free_sprites();
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP;
}

/* Loads the level: the colours of the sky, the maps, the title, banner and counter, and all its objects. */
void CartGame::load_level()
{
    s32 i;
    s32 j;
    s32 red;
    s32 green;
    s32 redStep;
    s32 greenStep;
    s32 objIndex;
    const struct CartSpawn *spawn;

    if (level == 0)
        flags &= CART_FLAG_BG0;
    else
        flags |= CART_FLAG_BG0;

    red = 0x1F00;
    green = 0x1800;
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

    bg1OffsetX = 0;
    bg1OffsetY = 0;
    bg3OffsetX = 0;
    bg3OffsetY = 0;
    gravity = startGravity;
    scroll.pos.x = 0;
    scroll.pos.y = 0;
    unused2 = 0;

    waterLine = gCartLevels[level].waterLine;
    marioGround.init_packed(gCartLevels[level].marioMap, gCartLevels[level].width * 32, 32, 0, 0,
                            (u32)BG_MAP(23), gCartLevels[level].marioSurfaces);
    luigiGround.init_packed(gCartLevels[level].luigiMap, gCartLevels[level].width * 32, 32, 0, 0,
                            (u32)BG_MAP(29), gCartLevels[level].luigiSurfaces);

    title = new (1, "STOB", 0) CartTitle();
    clearBanner = new (1, "GOAL", 0) SlideBanner();
    counter = new (1, "SCOR", 0) CartCounter();

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
        counter->set(diamonds);

    window = NULL;

    if ((flags & CART_FLAG_BG0) == 0)
    {
        window = new (0, "K_MS", 0) DialogWindow(0, 2, 28, 13);
        window->set_sound(SOUND_CART_WINDOW);
    }
    else
    {
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        back.init_packed(gCartLevels[level].mapBack, 96, 32, 0, 0, (u32)BG_MAP(28), NULL);
    }

    if (gCartMode.bg2On)
        flags |= CART_FLAG_BLEND;

    spawn = gCartLevels[level].spawns;
    for (objIndex = 0; objIndex < CART_OBJS && (spawn->x != 0 || spawn->y != 0); objIndex++)
    {
        objects[objIndex] = cart_obj_create(this, spawn);
        spawn++;
    }

    for (; objIndex < CART_OBJS; objIndex++)
        objects[objIndex] = NULL;

    mario = (struct CartHero *)objects[0];
    luigi = (struct CartHero *)objects[1];
}

/* Frees everything CartGame::load_level made. */
void CartGame::free_level()
{
    s32 i;
    struct CartObj *obj;

    for (i = 0; i < CART_OBJS; i++)
    {
        obj = objects[i];
        delete obj;
        objects[i] = NULL;
    }

    if (counter != NULL)
    {
        delete counter;
        counter = NULL;
    }

    if (title != NULL)
    {
        delete title;
        title = NULL;
    }

    if (clearBanner != NULL)
    {
        delete clearBanner;
        clearBanner = NULL;
    }

    if (window != NULL)
    {
        delete window;
        window = NULL;
    }

    marioGround.free_buffers();
    luigiGround.free_buffers();
    back.free_buffers();
}

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move,
 * and what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 CartGame::update_objects()
{
    s32 result;
    struct Vec2 cam;
    s32 i;
    s32 j;

    result = CART_PLAYING;
    update_sound();
    cam = scroll.pos;

    if (!(flags & CART_FLAG_STOPPED))
    {
        s32 dx = mario->pos.x - luigi->pos.x;

        if (dx > 0)
        {
            if ((dx >> 8) > 0)
                luigi->speedX += mt19937_next() % 3;
        }
        else if (dx < 0)
        {
            if ((-dx >> 8) > 0)
                luigi->speedX -= mt19937_next() % 3;
        }
    }

    center_camera();

    if (mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
        result = CART_LOST;
    move_light();
    mario->keep_above_ground(&marioGround);

    if (luigi->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME))
        result = CART_LOST;
    luigi->keep_above_ground(&luigiGround);

    for (i = 2; i < CART_OBJS; i++)
    {
        struct CartObj *obj = objects[i];
        bool inView;

        if (obj == NULL)
            continue;

        if (obj->pos.x >= scroll.pos.x - 32 * ONE_PIXEL &&
            obj->pos.x <= scroll.pos.x + (SCREEN_WIDTH + 32) * ONE_PIXEL)
            inView = true;
        else
            inView = false;

        if (inView)
        {
            if (!obj->is_near())
            {
                obj->set_near();

                obj->update(NULL, 0, &scroll.pos, CART_MSG_ENTER);
            }
        }
        else if (obj->is_near())
        {
            obj->clear_near();

            obj->update(NULL, 0, &scroll.pos, CART_MSG_LEAVE);
        }

        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (obj->is_near())
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_POLE:
            if (obj->variant == 1)
                ((struct CartPole *)obj)->drift = (scroll.pos.x - cam.x) * 3;
            else
                ((struct CartPole *)obj)->drift = (scroll.pos.x - cam.x) * 3 / 2;

            obj->update(NULL, 0, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_MARIO_DROPPER:
            if (obj->is_near())
            {
                struct CartHero **hero = &mario;

                if (cart_obj_overlap(obj, *hero) && !(flags & CART_FLAG_STOPPED))
                {
                    play_sound_once(SOUND_CART_HIT);
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                }

                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LUIGI_DROPPER:
            if (obj->is_near())
            {
                struct CartHero **hero = &luigi;

                if (cart_obj_overlap(obj, *hero) && !(flags & CART_FLAG_STOPPED))
                {
                    play_sound_once(SOUND_CART_HIT);
                    (*hero)->update(&luigiGround, gravity, &scroll.pos, CART_MSG_HURT);
                }

                obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_GROUND_BAT:
            if (obj->is_near())
            {
                if (cart_obj_overlap(objects[i], mario))
                    mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
                {
                    struct CartObj *obj = objects[i];

                    delete obj;
                    objects[i] = NULL;
                }
            }
            break;

        case CART_OBJ_HOMING_BAT:
            if (obj->is_near())
            {
                if (cart_obj_overlap(objects[i], mario))
                    mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
                {
                    struct CartObj *obj = objects[i];

                    delete obj;
                    objects[i] = NULL;
                }
            }
            break;

        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (obj->is_near())
            {
                if (obj->variant == 1)
                {
                    u32 r = obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        struct CartObj *obj = objects[i];

                        delete obj;
                        objects[i] = NULL;
                    }
                    else if (r == CART_OBJ_MISSED)
                    {
                        result = CART_LOST;
                    }
                }
                else
                {
                    u32 r = obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);

                    if (r == CART_OBJ_DONE)
                    {
                        struct CartObj *obj = objects[i];

                        delete obj;
                        objects[i] = NULL;
                    }
                    else if (r == CART_OBJ_MISSED)
                    {
                        result = CART_LOST;
                    }
                }
            }
            break;

        case CART_OBJ_MARIO_SIGN:
            if (obj->is_near() && obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
            {
                if (gCartGame->flags & CART_FLAG_ENDLESS)
                {
                    if (gCartGame->counter->get() >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_NEXT_LEVEL;
                    else
                        result = CART_LOST;
                }
                else
                {
                    if (gCartGame->counter->get() >= gCartLevels[gCartGame->level].diamondGoal)
                        result = CART_CLEARED;
                    else
                        result = CART_LOST;
                }

                gCartGame->counter->stop_effect();
            }
            break;

        case CART_OBJ_LUIGI_SIGN:
            if (obj->is_near())
                obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_CHEEP:
            if (obj->is_near())
            {
                struct CartHero **hero = &mario;

                if (cart_obj_overlap(obj, *hero))
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LAMP:
            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_BATTERY:
        {
            u32 hit = cart_obj_overlap(obj, mario);

            if (hit)
            {
                play_sound(SOUND_CART_BATTERY, -1);
                light->grow_to(CART_LIGHT_FULL_SCALE);

                struct CartObj *obj = objects[i];

                delete obj;
                objects[i] = NULL;
            }
            else
            {
                obj->update(&marioGround, gravity, &scroll.pos, hit);
            }
            break;
        }

        case CART_OBJ_FLAME:
            obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_GUIDE:
            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < CART_OBJS; j++)
    {
        struct CartObj *o = objects[j];

        if (o != NULL)
            o->place_sprite(&scroll.pos);
    }

    counter->update();
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;
    if (result == CART_LOST)
        return CART_LOST;
    return CART_PLAYING;
}

/* VBlank interrupt: the first line's light and the parts of the maps that have scrolled in. */
static void cart_irq_vblank(void)
{
    REG_WIN0H = gCartLines->win0h[0];
    gCartGame->marioGround.copy_to_vram();
    gCartGame->luigiGround.copy_to_vram();
    if ((gCartGame->flags & CART_FLAG_BG0) != 0)
        gCartGame->back.copy_to_vram();
    gSys.bgPalDirty |= BG_PALETTES_BUT_TEXT;
}

/* HBlank interrupt: the edges of the light, and the backdrop's colour unless BG0 covers it. */
static void cart_irq_hblank(void)
{
    u16 scanline = REG_VCOUNT;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - scanline;
    REG_WIN0H = gCartLines->win0h[scanline];

    if ((gCartGame->flags & CART_FLAG_BG0) == 0)
        BACKDROP_COLOR = gCartLines->color[scanline];
}

/* Runs the game's step; when it returns 0, the game is over and removed. */
void CartGame::run()
{
    if (step->run(this) == 0 && this != NULL)
        delete this;
}

/* Puts the light around Mario. */
void CartGame::light_mario()
{
    struct Vec2 pos;

    pos = mario->pos;
    pos.x -= scroll.pos.x;
    pos.y -= scroll.pos.y;
    light->follow_mario(&pos);
}

/* Lets the player move the light, turns Mario towards it and puts it around him. */
void CartGame::move_light()
{
    if (flags & CART_FLAG_LIGHT_KEYS)
    {
        light->update(1);
        if (((mario->heroFlags ^ HERO_FLAG_HURT) & HERO_FLAG_HURT) != 0)
        {
            s32 lightX = light->offset.x >> 8;

            if (lightX > 10)
                mario->set_anim(CART_ANIM_AIM_FAR_RIGHT);
            else if (lightX > 4)
                mario->set_anim(CART_ANIM_AIM_RIGHT);
            else if (lightX > -5)
                mario->set_anim(CART_ANIM_AIM_UP);
            else
                mario->set_anim(CART_ANIM_AIM_LEFT);
        }
    }

    light_mario();
}

/* Centres the camera between the brothers, within the level. */
void CartGame::center_camera()
{
    s32 dx = mario->pos.x - luigi->pos.x;

    scroll.pos.x = luigi->pos.x + dx / 2 - SCREEN_WIDTH / 2 * ONE_PIXEL;
    if (scroll.pos.x < 0)
    {
        scroll.pos.x = 0;
    }
    else
    {
        if (scroll.pos.x >> 8 >= (gCartLevels[level].width - 1) << 8)
            scroll.pos.x = (gCartLevels[level].width - 1) << 16;
    }

    if (scroll.pos.y < 0)
        scroll.pos.y = 0;
    else if (scroll.pos.y >> 8 >= 96)
        scroll.pos.y = 96 * ONE_PIXEL;
}

/* Index of a free entry in the list of objects, -1: none */
s32 CartGame::find_free_slot()
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] == NULL)
            return i;
    }

    return -1;
}

/* Adds an object to the game. There must be a free place. */
struct CartObj *CartGame::spawn(const struct CartSpawn *spawn)
{
    s32 slot = find_free_slot();

    return objects[slot] = cart_obj_create(this, spawn);
}

/* The first object of a kind (enum CartObjKind), NULL: none */
struct CartObj *CartGame::find_obj(s32 kind)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] != NULL && objects[i]->kind == kind)
            return objects[i];
    }

    return NULL;
}

struct CartObj *CartGame::find_variant(s32 kind, s32 variant)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] != NULL && objects[i]->kind == kind && objects[i]->variant == variant)
        {
            return objects[i];
        }
    }

    return NULL;
}

void CartGame::set_step(struct CartStep *step)
{
    this->step = step;
}

void cart_game_set_blend(void *unused, s32 mode)
{
    /* Blends BG2, the darkness, over the picture, or switches it off. */
    if (mode != 0)
    {
        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_ALL;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 16);
        REG_BUF_WIN0H = 0;
        REG_BUF_WIN0V = WIN_RANGE(0, SCREEN_HEIGHT);
    }
    else
    {
        REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
    }
}

/* Plays a sound, but not the same one again within 90 frames. */
void CartGame::play_sound_once(s32 sound)
{
    if (cooldownSound != sound)
    {
        cooldownSound = sound;
        cooldownFrames = 90;
        play_sound(sound, -1);
    }
}

/* Counts down until the last sound can be played again. */
void CartGame::update_sound()
{
    if (--cooldownFrames < 0)
        cooldownSound = 0;
}

/* Makes an object of a level. NULL for a kind that does not exist. */
static struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn)
{
    struct CartObj *obj;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        obj = new (1, "MARI", 0) CartHero(spawn, 0);
        obj->update(NULL, 0, NULL, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_LUIGI:
        obj = new (1, "LUIG", 0) CartHero(spawn, 0);
        obj->update(NULL, 0, NULL, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_BOO:
        obj = new (1, "TELE", 0) CartBoo(spawn, 0);
        return obj;

    case CART_OBJ_POLE:
        obj = new (1, "POLE", 0) CartPole(spawn, 0);
        ((struct CartPole *)obj)->create_sprite();
        return obj;

    case CART_OBJ_MARIO_DROPPER:
        obj = new (1, "DSNA", 0) CartMarioDropper(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_DROPPER:
        obj = new (1, "DSNB", 0) CartLuigiDropper(spawn, 0);
        return obj;

    case CART_OBJ_GROUND_BAT:
        obj = new (1, "KOUM", 0) CartGroundBat(spawn, 0);
        return obj;

    case CART_OBJ_HOMING_BAT:
        obj = new (1, "KOUB", 0) CartHomingBat(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND:
        obj = new (1, "COIN", 0) CartDiamond(spawn, 0);
        return obj;

    case CART_OBJ_LATE_DIAMOND:
        obj = new (1, "COIN", 0) CartLateDiamond(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND_GOAL:
        obj = new (1, "CGOA", 0) CartDiamondGoal(spawn, 0);
        return obj;

    case CART_OBJ_MARIO_SIGN:
        obj = new (1, "JUMP", 0) CartMarioSign(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_SIGN:
        obj = new (1, "JUMB", 0) CartLuigiSign(spawn, 0);
        return obj;

    case CART_OBJ_CHEEP:
        obj = new (1, "PUKU", 0) CartCheep(spawn, 0);
        return obj;

    case CART_OBJ_BATTERY:
        obj = new (1, "DENC", 0) CartBattery(spawn, 0);
        return obj;

    case CART_OBJ_LAMP:
        obj = new (1, "LAMP", 0) CartLamp(spawn, 0);
        return obj;

    case CART_OBJ_FLAME:
        obj = new (1, "FLAM", 0) CartFlame(spawn, 0);
        return obj;

    case CART_OBJ_GUIDE:
        obj = new (1, "HANI", 0) CartGuide(spawn, 0);
        return obj;

    default:
        return NULL;
    }
}

/* Stops both brothers, or lets them run again with the keys for jumps and light. */
void CartGame::set_stopped(u32 stopped)
{
    if (stopped)
    {
        flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        flags |= CART_FLAG_STOPPED;
        mario->stop();
        luigi->stop();
    }
    else
    {
        flags |= CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS;
        flags &= ~CART_FLAG_STOPPED;
        mario->start_run();
        luigi->start_run();
    }
}

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void CartDrawTask::run()
{
    struct CartGame *game = (struct CartGame *)parent;
    u16 *oam;
    s32 waterLine;
    s32 scrollX;
    u16 phase;
    s32 row;

    sprites_step_anims();
    sprites_draw();
    oam = gSys.oamCur;
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);

    gSys.oamCur = oam;

    game->marioGround.scroll((game->bg1OffsetX + game->scroll.pos.x) >> 8,
                             (game->bg1OffsetY + game->scroll.pos.y) >> 8);
    game->luigiGround.scroll((game->bg3OffsetX + game->scroll.pos.x) >> 8,
                             (game->bg3OffsetY + game->scroll.pos.y) >> 8);
    if (game->flags & CART_FLAG_BG0)
    {
        game->back.scroll((game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8,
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
        gCartLines->surfaceY = (gSineTable[(phase >> 1) & 0xFF] / 64 * 2 + waterLine * ONE_PIXEL) >> 8;

        /* BUG: surfaceY is no address, meant was probably waveScroll */
        gMemFill(0, (void *)gCartLines->surfaceY, sizeof(gCartLines->waveScroll));

        for (row = gCartLines->surfaceY; row < SCREEN_HEIGHT; row++)
        {
            gCartLines->waveScroll[row] = scrollX + ((gCosineTable[phase & 0xFF] / 64) >> 7);
            phase += 4;
        }
    }
}

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 100 frames. */
u32 CartHero::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 notHurt;

    switch (msg)
    {
    case CART_MSG_CREATED:
        show_sprite();
        break;

    case 2:
        break;

    case CART_MSG_HURT:
        notHurt = heroFlags ^ HERO_FLAG_HURT;
        if ((u16)notHurt & HERO_FLAG_HURT)
        {
            u16 hurt = HERO_FLAG_HURT;

            heroFlags |= hurt;
            hurtTimer = 100;
            savedAnim = get_sprite()->anim;

            if (kind == CART_OBJ_MARIO)
                set_anim(CART_ANIM_MARIO_HURT);
            else
                set_anim(CART_ANIM_LUIGI_HURT);

            gCartGame->counter->add(-3);
        }
        break;

    case CART_MSG_PAST_SIGN:
        state = HERO_STATE_PAST_SIGN;
        break;

    case CART_MSG_LEVEL_END:
        speedY = -1000;
        state = HERO_STATE_GROUND;
        break;

    default:
        return move(ground, gravity, scroll);
    }

    return 0;
}

/* Makes a brother in his cart. */
CartHero::CartHero(const struct CartSpawn *spawn, u16 flags) : CartObj(spawn)
{
    state = HERO_STATE_NONE;
    param = 0;
    heroFlags = flags;
    unused = 0;
    child = NULL;
    floorY = 0;
    create_sprite(0);
}

CartHero::~CartHero()
{
    if (child != NULL)
    {
        child->free_sprite();
        delete child;
    }
}

/* Stops his fall at y = limit. */
void CartHero::clamp_y(s32 limit)
{
    if (pos.y > limit)
    {
        pos.y = limit;
        speedY = 0;
    }
}

/* Moves a brother: he jumps with his key, follows the slope of the ground, slides off where it is too steep,
 * and blinks while hurt. */
u32 CartHero::move(struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;

    case HERO_STATE_GROUND:
        if (gCartGame->flags & CART_FLAG_JUMP_KEYS)
        {
            if (kind == CART_OBJ_MARIO)
            {
                if (!(heroFlags & HERO_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & A_BUTTON)
                        heroFlags |= HERO_FLAG_JUMP_HELD;
                    else
                        heroFlags &= ~HERO_FLAG_JUMP_HELD;
                }
            }
            else if (kind == CART_OBJ_LUIGI)
            {
                if (!(heroFlags & HERO_FLAG_NO_JUMP))
                {
                    if (gSys.keys[0].pressed & B_BUTTON)
                        heroFlags |= HERO_FLAG_JUMP_HELD;
                    else
                        heroFlags &= ~HERO_FLAG_JUMP_HELD;
                }
            }
        }

        if (heroFlags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_CART_JUMP, -1);
            speedY = -gCartGame->jumpSpeed;
            state = HERO_STATE_AIR;
        }
        else
        {
            pos.y = this->floorY;
            speedY = 0;

            if (kind == CART_OBJ_MARIO)
                angle = -ground->ground_angle(pos.x - 8 * ONE_PIXEL, pos.x + 8 * ONE_PIXEL);
            else if (kind == CART_OBJ_LUIGI)
                angle = -ground->ground_angle(pos.x - 4 * ONE_PIXEL, pos.x + 4 * ONE_PIXEL);

            get_sprite()->rotation = angle << 8;
        }
        break;

    case HERO_STATE_AIR:
        if (pos.y >= this->floorY)
        {
            s32 slope;

            heroFlags &= ~HERO_FLAG_JUMP_HELD;
            if (kind == CART_OBJ_MARIO)
                gCartGame->light->start_wobble(speedY);

            slope = ground->ground_angle(pos.x - 8 * ONE_PIXEL, pos.x + 8 * ONE_PIXEL);
            if (slope <= 48 || slope >= 208)
            {
                state = HERO_STATE_GROUND;
            }
            else
            {
                speedX = 0;
                state = HERO_STATE_SLOPE;
            }
        }
        break;

    case HERO_STATE_SLOPE:
        if ((pos.y >> 8) >= 256)
        {
            state = HERO_STATE_FELL;
            speedY = 0;
        }

        speedX = 0;
        accelX = 0;
        accelY = 0;
        get_sprite()->rotation = sprite->rotation - 256;
        break;

    case HERO_STATE_FELL:
        state = HERO_STATE_GONE;
        break;

    case HERO_STATE_PAST_SIGN:
    {
        s32 floorY;

        get_sprite()->rotation = 0;
        speedX = 0;

        floorY = this->floorY;
        clamp_y(floorY);
        break;
    }
    }

    move_by_speed(ground, gravity);
    if (get_sprite() != NULL && (heroFlags & HERO_FLAG_HURT))
    {
        if (child != NULL)
        {
            if (child->update(ground, gravity, scroll, CART_MSG_FRAME))
            {
                delete child;
                child = NULL;
            }
            else
            {
                child->place_sprite(scroll);
            }
        }

        timer = --hurtTimer;
        if (timer < 0)
        {
            heroFlags &= ~HERO_FLAG_HURT;
            get_sprite()->hidden = 0;
        }
        else if (timer < 70)
        {
            set_anim(savedAnim);
            if (hurtTimer & 8)
                get_sprite()->hidden = 0;
            else
                get_sprite()->hidden = 1;
        }
    }

    return 0;
}

void CartHero::move_by_speed(struct TileRing *unused, s32 extraY)
{
    CartObj::move_by_speed(extraY);
}

/* Keeps him on or above the ground; his speed becomes what he really moved. */
void CartHero::keep_above_ground(struct TileRing *ground)
{
    floorY = ground->ground_y(pos.x) * ONE_PIXEL;
    if (pos.y > floorY)
    {
        pos.y = floorY;
        speedX = pos.x - prev.x;
        speedY = floorY - prev.y;
        prev.x = pos.x;
        prev.y = floorY;
    }
    else
        CartObj::update_speed();
}

void CartHero::put_on_ground(struct TileRing *ground)
{
    pos.y = floorY = ground->ground_y(pos.x) * ONE_PIXEL;
    state = HERO_STATE_WAIT;
}

/* Lets him run at the level's speed; Luigi is a little slower. */
void CartHero::start_run()
{
    if (kind == CART_OBJ_MARIO)
        speedX = gCartLevels[gCartGame->level].walkSpeed;
    else
        speedX = gCartLevels[gCartGame->level].walkSpeed - 100;

    state = HERO_STATE_GROUND;
}

void CartHero::stop()
{
    speedX = 0;
}

/* Upright, visible, not hurt and at rest */
void CartHero::reset()
{
    sprite->rotation = 0;
    sprite->hidden = 0;
    heroFlags &= ~HERO_FLAG_HURT;
    speedX = 0;
}

void CartObj::set_pos(struct Vec2 *pos)
{
    this->pos = *pos;
    prev = *pos;
}

bool CartHero::in_air()
{
    if (pos.y < floorY)
        return true;
    return false;
}

/* Lets the sprite follow the camera, or keeps it where it is on the screen. */
void CartHero::follow_camera(u32 enable)
{
    if (enable != 0)
        heroFlags &= ~HERO_FLAG_FIXED;
    else
        heroFlags |= HERO_FLAG_FIXED;
}

void CartHero::place_sprite(struct Vec2 *scroll)
{
    if ((heroFlags & HERO_FLAG_FIXED) == 0)
        CartObj::place_sprite(scroll);
}

void CartHero::show_won()
{
    if (kind == CART_OBJ_MARIO)
        set_anim(CART_ANIM_MARIO_WON);
    else
        set_anim(CART_ANIM_LUIGI_WON);
}

void CartHero::show_lost()
{
    if (kind == CART_OBJ_MARIO)
        set_anim(CART_ANIM_MARIO_LOST);
    else
        set_anim(CART_ANIM_LUIGI_LOST);
}

/* One step of an object that falls */
static void cart_obj_fall(class CartObj *obj, s16 gravity)
{
    obj->speedX += obj->accelX;
    s32 accel = gravity + obj->accelY;
    obj->speedY += accel;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
}

/* Update of the dropper over Mario's track. It waits until it is at most 129 pixels right of him, shakes for
 * 15 frames and falls; where it lands the light wobbles and dust shows for 20 frames. */
u32 CartMarioDropper::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;

    case CART_MSG_ENTER:
        show_sprite();
        state = DROP_STATE_ARMED;
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        dust->hidden = 1;
        state = DROP_STATE_IDLE;
        break;

    default:
        groundY = ground->ground_y(pos.x) * ONE_PIXEL;

        switch (state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            if (pos.x - gCartGame->mario->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
            }
            break;

        case DROP_STATE_SHAKING:
            if (--timer > 0)
                break;

            set_anim(CART_ANIM_DROPPER_FALL);

            cart_obj_fall(this, gravity);

            if (pos.y > groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);

                get_sprite()->prio0 = priority;
                get_sprite()->prio1 = priority;
                get_sprite()->prio2 = priority;
                dust->hidden = 0;

                gCartGame->light->start_wobble(speedY);
                timer = 20;

                state = DROP_STATE_LANDED;
            }
            break;

        case DROP_STATE_LANDED:
            if (--timer > 0)
                break;

            dust->hidden = 1;
            state = DROP_STATE_DONE;
            break;

        default:
            break;
        }
        break;
    }

    return 0;
}

CartMarioDropper::CartMarioDropper(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = DROP_STATE_IDLE;
    timer = 0;
    groundY = 0;
    dust = NULL;
    shadow = NULL;
    create_sprite(0);

    dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(dust);
    dust->hidden = 1;
}

CartMarioDropper::~CartMarioDropper()
{
    if (dust != NULL)
    {
        sprite_delete(dust);
        dust = NULL;
    }
}

void CartMarioDropper::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (dust != NULL)
    {
        dust->x = get_sprite()->x;
        dust->y = get_sprite()->y;
    }
}

void CartMarioDropper::set_pos(struct Vec2 *pos)
{
    CartObj::set_pos(pos);
    speedX = 0;
    speedY = 0;
    state = DROP_STATE_IDLE;
}

/* The same over Luigi's track, without the wobble. */
u32 CartLuigiDropper::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;

    case CART_MSG_ENTER:
        show_sprite();
        state = DROP_STATE_ARMED;
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        dust->hidden = 1;
        state = DROP_STATE_IDLE;
        break;

    default:
        groundY = ground->ground_y(pos.x) * ONE_PIXEL;

        switch (state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            if (pos.x - gCartGame->luigi->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
            }
            break;

        case DROP_STATE_SHAKING:
            if (--timer > 0)
                break;

            set_anim(CART_ANIM_DROPPER_FALL);

            cart_obj_fall(this, gravity);

            if (pos.y > groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);
                dust->hidden = 0;
                timer = 20;
                state = DROP_STATE_LANDED;
            }
            break;

        case DROP_STATE_LANDED:
            if (--timer > 0)
                break;

            dust->hidden = 1;
            state = DROP_STATE_DONE;
            break;

        default:
            break;
        }
        break;
    }

    return 0;
}

/* Makes a dropper with the dust it raises where it lands. */
CartLuigiDropper::CartLuigiDropper(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = DROP_STATE_IDLE;
    timer = 0;
    dust = NULL;
    shadow = NULL;
    create_sprite();

    dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(dust);
    dust->hidden = 1;
}

CartLuigiDropper::~CartLuigiDropper()
{
    if (dust != NULL)
    {
        sprite_delete(dust);
        dust = NULL;
    }
}

/* It hangs and swings until Mario is near, dives to the ground and glides at him. The light stuns it, then
 * it flies away. Returns 1 when it is gone. */
u32 CartGroundBat::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = GROUND_BAT_HANG;
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        pos.y = -160;
        state = GROUND_BAT_DONE;
        break;

    default:
        if (state == GROUND_BAT_GONE)
            break;

        if (state == GROUND_BAT_HANG)
        {
            /* Both branches are the same; the original probably told two cases apart here that swing
             * alike. */
            if (phase != 0)
            {
                phase += 4;
                get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;
            }
            else
            {
                phase += 4;
                get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;
            }

            if (variant == 1)
            {
                if (pos.x - gCartGame->mario->pos.x < 180 * ONE_PIXEL)
                    dive(gravity);
            }
            else if (pos.x - gCartGame->mario->pos.x < 0)
            {
                dive(gravity);
            }
        }
        else if (state == GROUND_BAT_STUNNED)
        {
            if (--timer < 0)
            {
                if (pos.x > gCartGame->mario->pos.x)
                    speedX = 0x200;
                else
                    speedX = -0x200;

                speedY = 0;
                state = GROUND_BAT_KNOCKED;
            }
        }
        else if (state == GROUND_BAT_KNOCKED)
        {
            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;

            cart_obj_fall(this, gravity);

            if (!is_near())
            {
                pos.x = 0;
                state = GROUND_BAT_DONE;
            }
        }
        else if (state == GROUND_BAT_FALL)
        {
            if (gCartGame->light->hits(&pos, &gCartGame->mario->pos))
            {
                stun();
            }
            else
            {
                if (get_sprite() != NULL)
                {
                    set_anim(BAT_ANIM_FLY);
                    if (pos.x > gCartGame->mario->pos.x)
                        get_sprite()->flipX = 0;
                    else
                        get_sprite()->flipX = 1;
                }

                get_sprite()->rotation = 0;

                cart_obj_fall(this, gravity);

                if (pos.y >= ground->ground_y(pos.x) * ONE_PIXEL - 16 * ONE_PIXEL)
                {
                    if (pos.x > gCartGame->mario->pos.x)
                        speedX = -0x190;
                    else
                        speedX = 0x190;

                    speedY = 0;
                    state = GROUND_BAT_GLIDE;
                }
            }

            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;
        }
        else if (state == GROUND_BAT_GLIDE)
        {
            if (gCartGame->light->hits(&pos, &gCartGame->mario->pos))
            {
                stun();
            }
            else
            {
                phase += 6;
                pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;

                cart_obj_fall(this, gravity);

                if (!is_near())
                {
                    pos.x = 0;
                    state = GROUND_BAT_DONE;
                }
            }
        }
        else if (state == GROUND_BAT_DONE)
        {
            pos.y = -100;
            return 1;
        }
        break;
    }

    return 0;
}

/* It hangs and swings until Mario is near, then keeps turning towards him as it flies. The light stuns it,
 * then it flies away. Returns 1 when it is gone. */
u32 CartHomingBat::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 angle;

    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        state = HOMING_BAT_DONE;
        break;

    case CART_MSG_LIT:
        break;

    default:
        switch (state)
        {
        case HOMING_BAT_GONE:
            break;

        case HOMING_BAT_WAIT:
            if (variant == 0)
            {
                if (pos.x - gCartGame->mario->pos.x < -50 * ONE_PIXEL)
                {
                    accelX = 64 * ONE_PIXEL;
                    set_anim(BAT_ANIM_FLY);
                    get_sprite()->rotation = 0;
                    state = HOMING_BAT_CHASE;
                }
                else
                {
                    phase += 4;
                    get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;
                }
            }
            else if (pos.x - gCartGame->mario->pos.x < 100 * ONE_PIXEL)
            {
                accelX = 64 * ONE_PIXEL;
                set_anim(BAT_ANIM_FLY);
                get_sprite()->rotation = 0;
                state = HOMING_BAT_CHASE;
            }
            else
            {
                phase += 4;
                get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;
            }
            break;

        case HOMING_BAT_CHASE:
        {
            s32 dx;
            s32 bobY;

            pos.x += speedX;
            pos.y += speedY;
            phase += 2;
            bobY = pos.y + ((gCosineTable[phase & 0xFF] / 64) >> 1);
            pos.y = bobY;

            /* turn towards a point 32 px below Mario, both angles wrapped to -127..127 */
            dx = gCartGame->mario->pos.x - pos.x;
            bobY += 32 * ONE_PIXEL;

            angle = atan2_angle(dx, gCartGame->mario->pos.y - bobY);
            if (angle >= 128)
                angle -= 256;
            else if (angle < -127)
                angle = 256 - angle;

            angle = (accelX >> 8) - angle;
            if (angle >= 128)
                angle -= 256;
            else if (angle < -127)
                angle = 256 - angle;

            if (angle < 0)
                accelX += 150;
            else
                accelX -= 150;

            speedX = gCosineTable[(accelX >> 8) & 0xFF] / 64;
            speedY = gSineTable[(accelX >> 8) & 0xFF] / 64;

            /* face Mario */
            if (pos.x - gCartGame->mario->pos.x > 0)
                get_sprite()->flipX = 0;
            else
                get_sprite()->flipX = 1;

            if (gCartGame->light->hits(&pos, &gCartGame->mario->pos))
                stun();
            if (!is_near())
            {
                pos.x = 0;
                state = HOMING_BAT_DONE;
            }
            break;
        }

        case HOMING_BAT_STUNNED:
            if (--timer <= 0)
            {
                /* 2 px a frame away from Mario */
                if (pos.x > gCartGame->mario->pos.x)
                    speedX = 0x200;
                else
                    speedX = -0x200;

                accelX = 0;
                speedY = 0;

                if (get_sprite() != NULL)
                {
                    set_anim(BAT_ANIM_STUNNED);
                    get_sprite()->rotation = 0;
                }

                state = HOMING_BAT_KNOCKED;
            }
            break;

        case HOMING_BAT_KNOCKED:
            cart_obj_fall(this, gravity);

            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (pos.x - scroll->x < -256 * ONE_PIXEL || pos.x - scroll->x > 300 * ONE_PIXEL)
            {
                pos.x = 0;
                state = HOMING_BAT_GONE;
                return 1;
            }

            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;
            break;

        case HOMING_BAT_DONE:
            pos.x = 0;
            return 1;
        }
        break;
    }

    return 0;
}

/* Returns CART_OBJ_DONE once the diamond has popped out of the brother who took it, and in the endless level
 * CART_OBJ_MISSED when it is more than 48 pixels behind him. */
u32 CartDiamond::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct CartObj *bro;
    struct CartGame *game;

    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        get_sprite()->animSpeed = 8;
        state = PICKUP_WAITING;
        return CART_OBJ_KEEP;

    case CART_MSG_LEAVE:
        return CART_OBJ_KEEP;

    case CART_MSG_JUMP_AWAY:
        speedY = PICKUP_JUMP_SPEED;
        state = PICKUP_LEAVING;
        return CART_OBJ_KEEP;

    case CART_MSG_JUMP_TO_MARIO:
        if (state == PICKUP_LANDING)
            return CART_OBJ_KEEP;

        speedX = (gCartGame->mario->pos.x + gCartGame->mario->speedX * 90 - pos.x) / 90;
        speedY = PICKUP_JUMP_SPEED;
        state = PICKUP_LANDING;

        return CART_OBJ_KEEP;
    }

    switch (state)
    {
    case PICKUP_IDLE:
        return CART_OBJ_KEEP;

    case PICKUP_COLLECTED:
        cart_obj_fall(this, gravity);

        if (((s8 *)&speedY)[1] == 0)
        {
            state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }

        return CART_OBJ_KEEP;

    case PICKUP_WAITING:
        if (variant == 0)
        {
            if (cart_obj_overlap(this, gCartGame->mario))
            {
                play_sound(SOUND_DIAMOND, -1);
                gCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gCartGame->mario->speedX;
                pos.x = gCartGame->mario->pos.x;
                get_sprite()->depth = 19;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;

                return CART_OBJ_KEEP;
            }

            game = gCartGame;
            bro = game->mario;
        }
        else if (variant == 1)
        {
            if (cart_obj_overlap(this, gCartGame->luigi))
            {
                play_sound(SOUND_DIAMOND, -1);
                gCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gCartGame->luigi->speedX;
                pos.x = gCartGame->luigi->pos.x;
                get_sprite()->depth = 29;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;

                return CART_OBJ_KEEP;
            }

            game = gCartGame;
            bro = game->luigi;
        }
        else
        {
            return CART_OBJ_KEEP;
        }

        if (bro->pos.x - pos.x > 48 * ONE_PIXEL && (game->flags & CART_FLAG_ENDLESS))
            return CART_OBJ_MISSED;
        return CART_OBJ_KEEP;

    case PICKUP_LEAVING:
        cart_obj_fall(this, gravity);

        if (pos.y > 256 * ONE_PIXEL)
            return CART_OBJ_DONE;
        return CART_OBJ_KEEP;

    case PICKUP_LANDING:
        cart_obj_fall(this, gravity);

        if (pos.y > ground->ground_y(pos.x) * ONE_PIXEL)
        {
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            state = PICKUP_WAITING;
        }

        return CART_OBJ_KEEP;
    }

    return CART_OBJ_KEEP;
}

/* The same for a diamond whose sprite only exists near the screen; it can be missed. */
u32 CartLateDiamond::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        create_sprite(0);
        show_sprite();
        get_sprite()->animSpeed = 8;
        state = PICKUP_WAITING;
        return CART_OBJ_KEEP;

    case CART_MSG_LEAVE:
        free_sprite();
        return CART_OBJ_KEEP;

    case CART_MSG_JUMP_AWAY:
        speedY = PICKUP_JUMP_SPEED;
        state = PICKUP_LEAVING;
        return CART_OBJ_KEEP;

    case CART_MSG_JUMP_TO_MARIO:
        if (state == PICKUP_LANDING)
            return CART_OBJ_KEEP;

        speedX = (gCartGame->mario->pos.x + gCartGame->mario->speedX * 90 - pos.x) / 90;
        speedY = PICKUP_JUMP_SPEED;
        state = PICKUP_LANDING;

        return CART_OBJ_KEEP;
    }

    switch (state)
    {
    case PICKUP_IDLE:
        return CART_OBJ_KEEP;

    case PICKUP_COLLECTED:
        cart_obj_fall(this, gravity);

        if (((s8 *)&speedY)[1] == 0)
        {
            state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }

        return CART_OBJ_KEEP;

    case PICKUP_WAITING:
        if (variant == 0)
        {
            if (!cart_obj_overlap(this, gCartGame->mario))
                return CART_OBJ_KEEP;

            play_sound(SOUND_DIAMOND, -1);
            gCartGame->counter->add(1);

            speedY = PICKUP_JUMP_SPEED;
            speedX = gCartGame->mario->speedX;
            pos.x = gCartGame->mario->pos.x;
            get_sprite()->depth = 19;
            set_anim(CART_ANIM_DIAMOND_TAKEN);
            state = PICKUP_COLLECTED;
        }
        else if (variant == 1)
        {
            if (!cart_obj_overlap(this, gCartGame->luigi))
                return CART_OBJ_KEEP;

            play_sound(SOUND_DIAMOND, -1);
            gCartGame->counter->add(1);

            speedY = PICKUP_JUMP_SPEED;
            speedX = gCartGame->luigi->speedX;
            pos.x = gCartGame->luigi->pos.x;
            get_sprite()->depth = 29;
            set_anim(CART_ANIM_DIAMOND_TAKEN);
            state = PICKUP_COLLECTED;
        }

        return CART_OBJ_KEEP;

    case PICKUP_LEAVING:
        cart_obj_fall(this, gravity);

        if (pos.y > 256 * ONE_PIXEL)
            return CART_OBJ_DONE;
        return CART_OBJ_KEEP;

    case PICKUP_LANDING:
        cart_obj_fall(this, gravity);

        if (pos.y > ground->ground_y(pos.x) * ONE_PIXEL)
        {
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            state = PICKUP_WAITING;
        }

        return CART_OBJ_KEEP;
    }

    return CART_OBJ_KEEP;
}

/* Makes a Boo with the puff it vanishes in. */
CartBoo::CartBoo(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    child = NULL;
    state = BOO_GONE;
    lightTimer = 0;
    shake = 0;
    puff = NULL;
    phase = rand_below(255, mt19937_next());
    create_sprite(0);

    puff = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(puff, CART_ANIM_PUFF, -1, NULL, 0);
    puff->depth = depth;

    puff->prio0 = priority;
    puff->prio1 = priority;
    puff->prio2 = priority;
    puff->prio3 = priority;
}

/* It bobs towards Mario and hurts him. In the light it shakes, and after 30 frames it shrinks to a puff;
 * returns 1 when that is over. */
u32 CartBoo::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = BOO_CHASE;
        return 0;

    case CART_MSG_LEAVE:
        free_sprite();
        return 0;

    case CART_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (state)
    {
    case BOO_POOF:
        if (!puff->animDone)
        {
            puff->x = sprite->x;
            puff->y = sprite->y;
            sprite->hidden = 1;
            return 0;
        }

        puff->hidden = 1;
        state = BOO_GONE;
        return 1;

    case BOO_FALL:
    {
        pos.y += speedY;
        s32 accel = gravity + accelY;
        speedY += accel;
        accelY = 0;
        break;
    }

    case BOO_IN_LIGHT:
        if (!gCartGame->light->hits(&pos, &gCartGame->mario->pos))
        {
            set_anim(BOO_ANIM_CHASE);
            state = BOO_CHASE;
            return 0;
        }

        lightTimer += 1;
        if (lightTimer >= 30)
        {
            sprite->scaleX -= 4;
            sprite->scaleY -= 4;

            if (sprite->scaleX <= 0x20)
            {
                puff->x = sprite->x;
                puff->y = sprite->y;
                sprite_turn_on(puff);
                state = BOO_POOF;
                return 0;
            }
        }

        shake = 4 - shake;
        pos.x += (shake - 2) * ONE_PIXEL;
        return 0;

    case BOO_CHASE:
    {
        s32 heightOffset = 32 * ONE_PIXEL;
        s32 dx;
        s32 dy;
        s32 dist;

        if (gCartGame->light->hits(&pos, &gCartGame->mario->pos))
        {
            lightTimer = 0;
            set_anim(BOO_ANIM_LIT);
            state = BOO_IN_LIGHT;
            return 0;
        }

        if (cart_obj_overlap(this, gCartGame->mario))
            gCartGame->mario->update(ground, gravity, scroll, CART_MSG_HURT);
        if (sprite->scaleX >= 0x100)
        {
            /* full size: move half a pixel a frame towards Mario */
            sprite->scaleX = 0x100;
            sprite->scaleY = 0x100;

            dx = gCartGame->mario->pos.x - pos.x;
            dy = gCartGame->mario->pos.y - (pos.y + heightOffset);
            dist = gSqrt(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;

            speedX = dx;
            speedY = dy;
            pos.x += speedX;
            pos.y += speedY;
            pos.y += gSineTable[phase & 0xFF] / 64 * 2;

            phase += 2;
        }
        else
        {
            /* growing in */
            sprite->scaleX += 4;
            sprite->scaleY += 4;
        }

        if (speedX > 0)
            sprite->flipX = 1;
        else
            sprite->flipX = 0;

        return 0;
    }
    }

    return 0;
}

/* Makes the sign with the caption of the level; the endless level has none. */
CartMarioSign::CartMarioSign(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    value = kind;
    create_sprite(0);
    caption = NULL;

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
    {
        set_anim(SIGN_ANIM_ENDLESS);
        return;
    }

    caption = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);

    if (gCartGame->level >= 1 && gCartGame->level <= 5)
    {
        if (gCartGame->level == 5)
            sprite_set_anim(caption, SIGN_ANIM_CAPTION_5, -1, NULL, 0);
        else
            sprite_set_anim(caption, 47 + gCartGame->level, -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(caption, 48, -1, NULL, 0);
    }

    sprite_turn_on(caption);
    caption->hidden = 1;

    caption->x = get_sprite()->x;
    caption->y = get_sprite()->y;
    caption->depth = 19;

    struct Sprite *sprite;

    sprite = get_sprite();
    caption->prio0 = sprite->prio0;
    sprite = get_sprite();
    caption->prio1 = sprite->prio1;
    sprite = get_sprite();
    caption->prio2 = sprite->prio2;
    sprite = get_sprite();
    caption->prio3 = sprite->prio3;
}

/* Tells each brother who is past it. Returns CART_OBJ_DONE when both are past it and stand. */
u32 CartMarioSign::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct CartObj *bro;

    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        if (caption != NULL)
            caption->hidden = 0;

        state = SIGN_WATCH_BROS;
        return CART_OBJ_KEEP;

    case CART_MSG_LEAVE:
        free_sprite();
        return CART_OBJ_KEEP;

    case CART_MSG_LEVEL_END:
        play_sound(SOUND_LEVEL_END, -1);
        state = SIGN_LEVEL_END;
        return CART_OBJ_KEEP;
    }

    switch (state)
    {
    case SIGN_IDLE:
        return CART_OBJ_KEEP;

    case SIGN_WATCH_BROS:
        value = 0;
        bro = gCartGame->mario;
        if (bro->pos.x > pos.x)
        {
            bro->update(NULL, 0, NULL, CART_MSG_PAST_SIGN);
            value++;
        }

        bro = gCartGame->luigi;
        if (bro->pos.x > pos.x)
        {
            bro->update(NULL, 0, NULL, CART_MSG_PAST_SIGN);
            value++;
        }

        if (value > 1)
            state = SIGN_WAIT_BROS;
        pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
        return CART_OBJ_KEEP;

    case SIGN_WAIT_BROS:
        if (gCartGame->mario->state != HERO_STATE_PAST_SIGN ||
            gCartGame->luigi->state != HERO_STATE_PAST_SIGN)
        {
            return CART_OBJ_KEEP;
        }

        return CART_OBJ_DONE;

    case SIGN_LEVEL_END:
        if (caption != NULL)
            set_anim(SIGN_ANIM_DONE);
        else
            set_anim(SIGN_ANIM_ENDLESS_DONE);

        get_sprite()->endMode = ANIM_HOLD_LAST;
        return CART_OBJ_KEEP;
    }

    return CART_OBJ_KEEP;
}

/* Makes a Cheep Cheep, see-through under water, and its splash. */
CartCheep::CartCheep(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    splashed = kind;
    create_sprite(0);
    this->sprite->objMode = OBJ_MODE_BLEND;

    splash = sprite_new(4, SPRITE_CART_WATER, 0, -1, -1, -1, -1);
    sprite_set_anim(splash, 2, -1, NULL, 0);
    sprite_turn_on(splash);
    splash->hidden = 1;
    splash->x = SCREEN_WIDTH / 2;
    splash->y = SCREEN_HEIGHT / 2;
    splash->depth = 19;

    struct Sprite *sprite;

    sprite = get_sprite();
    splash->prio0 = sprite->prio0;
    sprite = get_sprite();
    splash->prio1 = sprite->prio1;
    sprite = get_sprite();
    splash->prio2 = sprite->prio2;
    sprite = get_sprite();
    splash->prio3 = sprite->prio3;
}

/* It sways below the surface until Mario is within 40 pixels, then leaps. The splash shows once. */
u32 CartCheep::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = CHEEP_SWAY;
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        splash->hidden = 1;
        break;

    default:
        switch (state)
        {
        case CHEEP_IDLE:
            break;

        case CHEEP_SWAY:
            pos.x += speedX;
            speedX = gCosineTable[accelX & 0xFF] / 64 * 2 / 3;
            accelX = (accelX + 1) & 0xFF;

            if (speedX > 0)
                get_sprite()->flipX = 1;
            else
                get_sprite()->flipX = 0;

            if (gCartGame->mario->pos.x - pos.x > -CHEEP_TRIGGER_DIST)
            {
                set_anim(CHEEP_ANIM_LEAP);
                accelX = 0;
                accelY = 0;
                speedY = CHEEP_JUMP_SPEED;
                speedX = 0;

                state = CHEEP_LEAP;
            }
            break;

        case CHEEP_LEAP:
            cart_obj_fall(this, gravity);

            if (speedY > 0)
            {
                get_sprite()->prio0 = 2;
                get_sprite()->prio1 = 2;
                get_sprite()->prio2 = 2;
                get_sprite()->prio3 = 2;
            }
            else if ((pos.y >> 8) < gCartLines->surfaceY)
            {
                if (!(splashed & 1))
                {
                    splash->hidden = 0;
                    sprite->objMode = 0;
                    splashed |= 1;
                }
                else if (splash->animDone)
                {
                    splash->hidden = 1;
                }
            }

            if (gCartGame->mario->pos.x - pos.x > 0)
                get_sprite()->flipX = 1;
            else
                get_sprite()->flipX = 0;
            break;
        }
        break;
    }

    return CART_OBJ_KEEP;
}

/* It hops on its spot while it is near the screen. */
u32 CartBattery::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        speedY = BATTERY_JUMP_SPEED;
        state = BATTERY_HOP;
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        state = BATTERY_LEFT;
        break;

    case CART_MSG_HURT:
        break;

    default:
        if (state == BATTERY_HOP)
        {
            cart_obj_fall(this, gravity);

            if (pos.y > home.y)
            {
                pos = home;
                speedY = BATTERY_JUMP_SPEED;
            }
        }
        break;
    }

    return CART_OBJ_KEEP;
}

/* Shows what the guide does: he walks while he moves, stands when he stops, and jumps once when he comes to
 * GUIDE_JUMP_X. */
void CartGuide::animate()
{
    switch (state)
    {
    case GUIDE_STAND:
        if (speedX == 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_WALK, 0, NULL, 0);
        if (pos.x >= GUIDE_JUMP_X)
            state = GUIDE_WALK_PAST;
        else
            state = GUIDE_WALK;
        break;

    case GUIDE_WALK:
        if (pos.x >= GUIDE_JUMP_X)
        {
            speedY = -gCartGame->jumpSpeed;
            sprite_set_anim(sprite, GUIDE_ANIM_JUMP_START, 0, NULL, 0);
            timer = 10;
            state = GUIDE_JUMP_START;
            break;
        }

        if (speedX != 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        state = GUIDE_STAND;
        break;

    case GUIDE_WALK_PAST:
        if (speedX != 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        state = GUIDE_STAND;
        break;

    case GUIDE_JUMP_START:
        if (--timer > 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_JUMP_AIR, 0, NULL, 0);
        timer = 60;
        state += 1;
        break;

    case GUIDE_JUMP_AIR:
        if (--timer > 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_JUMP_LAND, 0, NULL, 0);
        timer = 10;
        state += 1;
        break;

    case GUIDE_JUMP_LAND:
        if (--timer > 0)
            break;

        sprite_set_anim(sprite, GUIDE_ANIM_WALK, 0, NULL, 0);
        state = GUIDE_WALK_PAST;
        break;

    default:
        break;
    }
}

/* Lets the guide follow Mario: he waits until Mario runs, speeds up to his speed, and stops behind him when
 * Mario has stopped. */
void CartGuide::follow_mario()
{
    struct CartHero *mario;
    s16 speedNow;

    mario = gCartGame->mario;

    switch (phase)
    {
    case GUIDE_FOLLOW_WAIT:
        if (mario->speedX > 0)
            phase = GUIDE_FOLLOW_RUN;
        break;

    case GUIDE_FOLLOW_RUN:
        speedNow = mario->speedX;
        if (speedNow == 0)
        {
            if (mario->pos.x - pos.x < 60 * ONE_PIXEL)
                phase = GUIDE_FOLLOW_STOP;
        }
        else if (speedX >= speedNow)
        {
            speedX = speedNow;
        }
        else
        {
            speedX += 2;
        }
        break;

    case GUIDE_FOLLOW_STOP:
        speedX = 0;
        phase = GUIDE_FOLLOW_WAIT;
        break;
    }
}

/* Makes the counter, at 0, in the upper right corner of the screen. */
CartCounter::CartCounter()
{
    s32 i;

    value = 0;
    digits[2] = NULL;
    digits[1] = NULL;
    digits[0] = NULL;
    effect = COUNTER_EFFECT_NONE;
    effectTimer = 0;
    shake = 0;
    framesShown = 0;

    x = 232 * ONE_PIXEL;
    y = 20 * ONE_PIXEL;

    firstRecord = 0;
    blinkTimer = 0;

    for (i = 0; i < 3; i++)
    {
        digits[i] = sprite_new(4, SPRITE_CART_DIGITS, 0, -1, -1, -1, -1);
        sprite_set_anim(digits[i], COUNTER_DIGITS_BLINK, -1, NULL, 0);
        sprite_turn_on(digits[i]);
        digits[i]->x = 216 + i * 8;
        digits[i]->y = 16;
    }

    show();
}

/* One frame of the counter: shakes it, or switches its colour every six frames. */
void CartCounter::update()
{
    s32 i;

    switch (effect)
    {
    case COUNTER_EFFECT_NONE:
        break;

    case COUNTER_EFFECT_SHAKE:
        effectTimer -= 1;
        if (effectTimer <= 0)
        {
            effect = COUNTER_EFFECT_NONE;
        }
        else
        {
            shake = 4 - shake;
            for (i = 0; i < 3; i++)
                digits[i]->x += shake - 2;
        }
        break;

    case COUNTER_EFFECT_BLINK:
        effectTimer -= 1;
        if (effectTimer <= 0)
        {
            blinkTimer = 0;
            firstRecord = 0;
            effect = COUNTER_EFFECT_NONE;
            show();
        }
        else
        {
            blinkTimer -= 1;
            if (blinkTimer < 0)
            {
                firstRecord = COUNTER_DIGITS_BLINK - firstRecord;
                blinkTimer = 5;
                show();
            }

            framesShown += 1;
        }
        break;
    }
}

/* One frame of the title of a level: it slides in, holds for a second and leaves to the right. */
u32 CartTitle::update()
{
    switch (state)
    {
    case TITLE_NONE:
        return TITLE_BUSY;

    case TITLE_SLIDE_IN:
        speed -= accel;
        x += speed;
        sprite->x = x >> 8;

        if (speed >= 0)
            return TITLE_BUSY;

        timer = 0;
        state++;
        /* fall through */

    case TITLE_HOLD:
        timer++;
        if (timer >= 60)
        {
            play_sound(SOUND_CART_START, -1);
            timer = 0;
            state++;
            return TITLE_LEAVES;
        }

        return TITLE_BUSY;

    case TITLE_SLIDE_OUT:
        speed += accel;
        x += speed;
        sprite->x = x >> 8;
        if (x < SCREEN_WIDTH * ONE_PIXEL)
            return TITLE_BUSY;

        sprite_delete(sprite);
        sprite = NULL;
        return TITLE_GONE;
    }

    return TITLE_BUSY;
}

/* Shows the title in the game's language. */
void CartTitle::start()
{
    sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

    switch (gSys.lang)
    {
    case LANG_ENGLISH:
        sprite_set_anim(sprite, 28, -1, NULL, 0);
        break;
    case LANG_FRENCH:
        sprite_set_anim(sprite, 29, -1, NULL, 0);
        break;
    case LANG_GERMAN:
        sprite_set_anim(sprite, 30, -1, NULL, 0);
        break;
    case LANG_ITALIAN:
        sprite_set_anim(sprite, 31, -1, NULL, 0);
        break;
    case LANG_SPANISH:
        sprite_set_anim(sprite, 32, -1, NULL, 0);
        break;
    default:
        sprite_set_anim(sprite, 27, -1, NULL, 0);
        break;
    }

    sprite_turn_on(sprite);
    sprite->x = x >> 8;
    sprite->y = y >> 8;
    state = TITLE_SLIDE_IN;
}

/* Creates the sprite at three quarters of its size. */
void CartLuigiDropper::create_sprite()
{
    CartObj::create_sprite(0);
    get_sprite()->scaleX = 0xC0;
    get_sprite()->scaleY = 0xC0;
}

/* Places the sprite and the dust at it. */
void CartLuigiDropper::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (dust != NULL)
    {
        dust->x = get_sprite()->x;
        dust->y = get_sprite()->y;
    }
}

void CartLuigiDropper::set_pos(struct Vec2 *pos)
{
    CartObj::set_pos(pos);
    speedX = 0;
    speedY = 0;
    state = DROP_STATE_IDLE;
}

/* Makes a bat; 4 of 10 are of variant 1. */
CartGroundBat::CartGroundBat(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    timer = 0;
    phase = 0;
    variant = rand_below(10, mt19937_next()) > 5;
    create_sprite(0);
}

CartGroundBat::~CartGroundBat() {}

/* The light stuns the bat for 30 frames. */
void CartGroundBat::stun()
{
    if (get_sprite() != NULL)
    {
        set_anim(BAT_ANIM_STUNNED);
        get_sprite()->rotation = 0;
    }

    timer = 30;
    state = GROUND_BAT_STUNNED;
}

/* Lets the bat fall in an arc; speed pulls it up again. */
void CartGroundBat::dive(s32 speed)
{
    speedY = 200;
    accelY = -speed;
    phase = 0;
    get_sprite()->rotation = 0;

    state = GROUND_BAT_FALL;
}

CartHomingBat::CartHomingBat(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    timer = 0;
    phase = 0;
    state = HOMING_BAT_WAIT;
    create_sprite(0);
}

CartHomingBat::~CartHomingBat() {}

/* The light stuns the bat for 30 frames. */
void CartHomingBat::stun()
{
    if (get_sprite() != NULL)
    {
        set_anim(BAT_ANIM_STUNNED);
        get_sprite()->rotation = 0;
    }

    timer = 30;
    state = HOMING_BAT_STUNNED;
}

CartDiamond::CartDiamond(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = 0;
    create_sprite(0);
}

CartDiamond::~CartDiamond() {}

void CartDiamond::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

/* Makes a diamond that gets its sprite only near the screen. */
CartLateDiamond::CartLateDiamond(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = 0;
}

CartLateDiamond::~CartLateDiamond() {}

void CartLateDiamond::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

CartBoo::~CartBoo()
{
    delete child;
}

CartEmptyObj::CartEmptyObj(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
}

CartEmptyObj::~CartEmptyObj() {}

/* An object that does nothing and has no sprite */
u32 CartEmptyObj::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    return 0;
}

CartPole::CartPole(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    drift = 0;
    unused = 0;
    pos.x += ((mt19937_next() & 0x1FF) + 512) * ONE_PIXEL;
}

CartPole::~CartPole() {}

/* Creates the sprite of a pole; variant 1 is a bigger one. */
void CartPole::create_sprite()
{
    CartObj::create_sprite(0);
    if (variant == 1)
    {
        get_sprite()->scaleX = 0x140;
        get_sprite()->scaleY = 0x140;
    }

    pos.y = 160 * ONE_PIXEL;
    show_sprite();
}

/* Update of a pole in the foreground: drifts left, and comes back a random distance further right. */
u32 CartPole::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    pos.x -= drift;
    if (pos.x - scroll->x < -32 * ONE_PIXEL)
        pos.x += ((mt19937_next() & 0x1FF) + 512) * ONE_PIXEL;
    return 0;
}

CartDiamondGoal::CartDiamondGoal(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = GOAL_WATCH_BROS;
}

CartDiamondGoal::~CartDiamondGoal() {}

/* Update of an invisible goal line: takes out each brother who passes it. Returns 1 once both have. */
u32 CartDiamondGoal::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct CartObj *hero;
    s32 count;

    switch (state)
    {
    case GOAL_OFF:
        return 0;

    case GOAL_WATCH_BROS:
        count = 0;
        hero = gCartGame->mario;
        if (pos.x - hero->pos.x < 0)
        {
            count = 1;
            hero->state = HERO_STATE_GONE;
        }

        hero = gCartGame->luigi;
        if (pos.x - hero->pos.x < 0)
        {
            count++;
            hero->state = HERO_STATE_GONE;
        }

        if (count > 1)
            state = GOAL_PASSED;
        return 0;

    case GOAL_PASSED:
        return 1;
    }

    return 0;
}

CartMarioSign::~CartMarioSign()
{
    if (caption != NULL)
    {
        sprite_delete(caption);
        caption = NULL;
    }
}

/* Places the sprite and the caption on it. */
void CartMarioSign::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (caption != NULL)
    {
        caption->x = (-scroll->x + pos.x) >> 8;
        caption->y = (-scroll->y + pos.y) >> 8;
    }
}

CartLuigiSign::CartLuigiSign(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

CartLuigiSign::~CartLuigiSign() {}

/* Update of the sign at the end of Luigi's track, which turns once the level is over. */
u32 CartLuigiSign::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = SIGN_WATCH_BROS;
        break;

    case CART_MSG_LEAVE:
        free_sprite();
        break;

    case CART_MSG_LEVEL_END:
        state = SIGN_WAIT_BROS;
        break;

    default:
        switch (state)
        {
        case SIGN_IDLE:
            break;

        case SIGN_WATCH_BROS:
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            break;

        case SIGN_WAIT_BROS:
            set_anim(SIGN_ANIM_ENDLESS_DONE);
            get_sprite()->endMode = ANIM_HOLD_LAST;
            break;
        }
    }

    return 0;
}

CartCheep::~CartCheep() {}

/* Places the sprite, and its splash on the surface of the water. */
void CartCheep::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (splash != NULL)
    {
        splash->x = (-scroll->x + pos.x) >> 8;
        splash->y = (-scroll->y + gCartLines->surfaceY * ONE_PIXEL) >> 8;
    }
}

CartBattery::CartBattery(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    home = pos;
    create_sprite(0);
}

CartBattery::~CartBattery() {}

CartLamp::CartLamp(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

CartLamp::~CartLamp() {}

/* Update of a lamp, which only shows its sprite near the screen. */
u32 CartLamp::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        break;

    case CART_MSG_LEAVE:
        hide_sprite();
        state = 1;
        break;
    }

    return 0;
}

void CartLamp::place_sprite(struct Vec2 *scroll) {}

CartFlame::CartFlame(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

CartFlame::~CartFlame() {}

/* Update of a flame: it falls to the ground and stays there. */
u32 CartFlame::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        return 0;

    case CART_MSG_LEAVE:
        hide_sprite();
        break;

    default:
        cart_obj_fall(this, gravity);

        if (pos.y > ground->ground_y(pos.x) * ONE_PIXEL)
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
        break;
    }

    return 0;
}

CartGuide::CartGuide(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    timer = 0;
    phase = 0;
    create_sprite(0);
}

CartGuide::~CartGuide() {}

/* Makes the guide jump like the brothers do. */
void CartGuide::jump()
{
    speedY = -gCartGame->jumpSpeed;
    sprite_set_anim(sprite, 2, 0, NULL, 0);
    timer = 10;
    state = GUIDE_JUMP_START;
}

bool CartGuide::stands()
{
    return state == GUIDE_STAND;
}

/* Moves the guide of the tutorial along Mario's track. */
u32 CartGuide::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        return 0;

    case CART_MSG_LEAVE:
        hide_sprite();
        break;

    default:
        animate();
        follow_mario();
        speedX += accelX;
        speedY = gravity + speedY;

        pos.x += speedX;
        pos.y += speedY;
        if (pos.y > ground->ground_y(pos.x) * ONE_PIXEL)
        {
            speedY = 0;
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
        }
        break;
    }

    return 0;
}

CartCounter::~CartCounter()
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (digits[i] != NULL)
            sprite_delete(digits[i]);
    }
}

void CartCounter::set(s16 value)
{
    if (value < 0)
        this->value = 0;
    else
        this->value = value;
    show();
}

s16 CartCounter::get()
{
    return value;
}

/* Adds value, which can be negative; for 100 frames the counter then shakes or blinks. */
void CartCounter::add(s16 value)
{
    if (this->value + value < 0)
        this->value = 0;
    else
        this->value = this->value + value;

    if (value < 0)
    {
        effectTimer = 100;
        effect = COUNTER_EFFECT_SHAKE;
    }
    else if (value > 0)
    {
        effectTimer = 100;
        effect = COUNTER_EFFECT_BLINK;
    }

    show();
}

/* Stops the shaking or blinking. */
void CartCounter::stop_effect()
{
    effect = COUNTER_EFFECT_NONE;
}

/* The first step of a level: loads it, puts the brothers on their tracks and starts the tutorial or the
 * level. */
s32 CartSetupStep::run(struct CartGame *game)
{
    struct CartHero *mario;
    struct CartHero *luigi;
    struct Vec2 centre;
    struct Vec2 pos;

    game->load_level();
    gSys.palMask = -1;

    mario = game->mario;
    mario->put_on_ground(&game->marioGround);

    luigi = game->luigi;
    luigi->put_on_ground(&game->luigiGround);

    centre.x = SCREEN_WIDTH / 2 * ONE_PIXEL;
    centre.y = game->luigi->pos.y;
    pos = game->mario->pos;
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
    game->light->set(&centre, &pos, 50);
    game->light->grow_to(255 * 255);
    game->light->turn_on();
    music_play(0, SONG_CART, -1);

    hblank_irq_off();

    set_irq_callback(IRQ_SLOT_VBLANK, cart_irq_vblank);
    set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);

    hblank_irq_on();

    delete this;

    if (game->level == 0)
    {
        /* Blends BG2, the darkness, over the picture, or switches it off. */
        cart_game_set_blend(0, game->flags & CART_FLAG_BLEND);

        game->light->turn_off();
        game->set_step(new (1, "PTUT", 0) CartTutorialStep);
    }
    else
    {
        game->set_step(new (1, "PGET", 0) CartReadyStep);
    }

    return 1;
}

/* The start of a level: the title comes and goes, and the light closes in on the brothers. */
s32 CartReadyStep::run(struct CartGame *game)
{
    game->update_objects();

    switch (state)
    {
    case READY_BLEND:

        /* Blends BG2, the darkness, over the picture, or switches it off. */
        cart_game_set_blend(0, game->flags & CART_FLAG_BLEND);

        state++;
        /* fall through */

    case READY_TITLE:
        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        game->title->start();
        state++;
        /* fall through */

    case READY_TITLE_WAIT:
        if (game->title->update() != TITLE_LEAVES)
            break;

        bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        stepX = (gCartGame->luigi->pos.x - SCREEN_WIDTH / 2 * ONE_PIXEL) / LIGHT_FRAMES;
        stepY = (gCartGame->luigi->pos.y - SCREEN_HEIGHT / 2 * ONE_PIXEL) / LIGHT_FRAMES;
        radius = 160 * ONE_PIXEL;
        shrink = (110 << 8) / LIGHT_FRAMES;
        timer = 30;

        state++;
        /* fall through */

    case READY_LIGHT:
        if (game->title->update() != TITLE_GONE)
        {
            if (radius <= 50 * ONE_PIXEL)
                radius = 50 * ONE_PIXEL;

            game->light->build_rows(&game->mario->pos);
            game->light->offset.x += stepX;
            game->light->offset.y += stepY;
            radius -= shrink;

            s32 lightX = game->light->offset.x >> 8;

            if (lightX > 10)
                game->mario->set_anim(CART_ANIM_AIM_FAR_RIGHT);
            else if (lightX > 4)
                game->mario->set_anim(CART_ANIM_AIM_RIGHT);
            else if (lightX > -5)
                game->mario->set_anim(CART_ANIM_AIM_UP);
            else
                game->mario->set_anim(CART_ANIM_AIM_LEFT);

            break;
        }

        state++;
        /* fall through */

    case READY_GO:
        game->set_stopped(0);
        delete this;

        if (game->level == 0)
        {
            game->light->turn_off();
            game->set_step(new (1, "PTUT", 0) CartTutorialStep);
        }
        else
        {
            game->set_step(new (1, "PGAM", 0) CartPlayStep);
        }
        break;
    }

    return 1;
}

static void cart_reset_blend(void)
{
    if (gCartMode.keepBlend)
    {
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
    }
    else
    {
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BLDCNT = REG_BUF_BLDCNT;
        REG_BUF_BLDY = BLDY_BLACK;
        REG_BLDY = REG_BUF_BLDY;
        BG_PALETTE(0)[0] = 0;
    }
}

/* The level is played until it is won or lost. The question whether to quit pauses it. */
s32 CartPlayStep::run(struct CartGame *game)
{
    s32 result;

    switch (state)
    {
    case PLAY_RUN:
        result = game->update_objects();
        if (result != CART_PLAYING)
            cart_save_results();
        if (result == CART_NEXT_LEVEL)
        {
            if (gCartMode.level >= CART_LEVEL_ENDLESS && gCartGame->level >= 5)
            {
                game_var_write(CART_VAR_WON, 1);
                delete this;

                game->set_step(new (1, "PCLE", 0) CartClearStep);
            }
            else
            {
                delete this;
                game->set_step(new (1, "PNEX", 0) CartNextStep(game));
            }
        }
        else if (result == CART_CLEARED)
        {
            game_var_write(CART_VAR_WON, 1);
            delete this;

            game->set_step(new (1, "PCLE", 0) CartClearStep);
            return 1;
        }
        else if (result == CART_LOST)
        {
            if (gCartMode.level >= CART_LEVEL_ENDLESS)
            {
                if (gCartGame->counter->get() == 0)
                    game_var_write(CART_VAR_WON, 0);
                else
                    game_var_write(CART_VAR_WON, 1);
            }
            else
            {
                game_var_write(CART_VAR_WON, 0);
            }

            delete this;
            game->set_step(new (1, "PGOVE", 0) CartGameOverStep);
            return 1;
        }
        break;

    case PLAY_QUIT_CLEAR_BG0:
        game->back.free_buffers();
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        game->flags &= ~CART_FLAG_BG0;
        state++;
        break;

    case PLAY_QUIT_OPEN:
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        game->window = new (0, "K_MS", 0) DialogWindow(0, 2, 28, 13);
        game->window->set_sound(SOUND_CART_WINDOW);
        game->window->open(gTextCartQuit[gSys.lang], 53, 61);

        state++;
        break;

    case PLAY_QUIT_ASK:
        result = game->window->update();
        if (result != DIALOG_BUSY)
        {
            game->window->close(0);

            if (result == DIALOG_YES)
            {
                state = PLAY_LEAVE;
            }
            else if (result == DIALOG_NO || result == DIALOG_CANCEL)
            {
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                state++;
            }
        }
        break;

    case PLAY_QUIT_CLOSE:
        delete game->window;

        game->window = NULL;
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        state++;
        break;

    case PLAY_QUIT_RESTORE_BG0:
        game->back.init_packed(gCartLevels[game->level].mapBack, 96, 32, 0, 0, (u32)BG_MAP(28), NULL);
        game->back.copy_to_vram();
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        game->flags |= CART_FLAG_BG0;

        state = PLAY_RUN;
        break;

    case PLAY_LEAVE:
        delete game->window;

        game->window = NULL;
        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state = PLAY_LEAVE_CLOSE;
        break;

    case PLAY_LEAVE_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += 2 * ONE_PIXEL;
        if (bars <= BARS_CLOSED)
            break;

        game_var_write(CART_VAR_WON, 0);

        /* What the game leaves for the screen after it: the normal picture or a black one */
        cart_reset_blend();

        delete this;
        return 0;
    }

    return 1;
}

/* The tutorial: explains the light, the jumps, the diamonds, the droppers and the batteries one after the
 * other, and repeats each exercise until it works. */
s32 CartTutorialStep::run(struct CartGame *game)
{
    struct CartObj *dropper;

    switch (state)
    {
    case TUTORIAL_START:
        window = game->window;
        game->set_stopped(1);
        game->light->turn_off();
        game->light->allow_change(0);
        game->light->flags |= CART_LIGHT_NO_WOBBLE;

        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        REG_BUF_BG0CNT &= ~BGCNT_PRIORITY_MASK;

        state = TUTORIAL_PRACTICE_WAIT;
        /* fall through */

    case TUTORIAL_PRACTICE_WAIT:
        timer = 60;
        state = TUTORIAL_PRACTICE_TEXT;
        break;

    case TUTORIAL_PRACTICE_TEXT:
        if (--timer > 0)
            break;

        show_text(gTextCartPractice[gSys.lang]);
        state = TUTORIAL_LIGHT_FIRST_TEXT;
        break;

    case TUTORIAL_LIGHT_FIRST_TEXT:
        if (text_running() != 0)
            break;

        show_text(gTextCartLightFirst[gSys.lang]);
        state++;
        break;

    case TUTORIAL_LIGHT_HIDE_TEXT:
        if (text_running() != 0)
            break;

        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        timer = 30;
        state = TUTORIAL_LIGHT_HIDE;
        /* fall through */

    case TUTORIAL_LIGHT_HIDE:
        game->window->slide_step();
        if (--timer > 0)
            break;
        state = TUTORIAL_LIGHT_ON;
        break;

    case TUTORIAL_LIGHT_ON:
    {
        struct Vec2 pos;

        if ((gSys.keys[0].pressed & A_BUTTON) == 0)
            break;

        play_sound(SOUND_CART_LIGHT_ON, -1);
        game->light->offset.x += 60 * ONE_PIXEL;
        pos = game->mario->pos;
        pos.x -= game->scroll.pos.x;
        pos.y -= game->scroll.pos.y;
        game->light->follow_mario(&pos);
        game->light->turn_on();
        game->window->close(1);
        timer = 60;

        state = TUTORIAL_LIGHT_MOVE_TEXT;
        break;
    }

    case TUTORIAL_LIGHT_MOVE_TEXT:
        if (--timer > 0)
            break;

        show_text(gTextCartMoveLight[gSys.lang]);
        state = TUTORIAL_LIGHT_MOVE_READ;
        break;

    case TUTORIAL_LIGHT_MOVE_READ:
        if (text_running() != 0)
            break;

        game->flags |= CART_FLAG_LIGHT_KEYS;
        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        timer = 180;
        state++;
        /* fall through */

    case TUTORIAL_LIGHT_MOVE:
        game->window->slide_step();
        if (--timer > 0)
            break;

        game->flags &= ~CART_FLAG_LIGHT_KEYS;
        show_text(gTextCartLightLuigi[gSys.lang]);
        state++;
        break;

    case TUTORIAL_LIGHT_LUIGI_READ:
        if (game->window->update() != 0)
            break;

        game->flags |= CART_FLAG_LIGHT_KEYS;
        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        state++;
        break;

    case TUTORIAL_LIGHT_LUIGI:
    {
        struct Vec2 pos;
        s32 dx;
        s32 dy;

        game->window->slide_step();
        pos = game->mario->pos;
        pos.x += game->light->get_offset()->x;
        pos.y += game->light->get_offset()->y;
        dx = game->luigi->pos.x - pos.x;
        dy = game->luigi->pos.y - pos.y;
        if (gSqrt(dx * dx + dy * dy) >= 16 * ONE_PIXEL)
            break;

        game->flags &= ~CART_FLAG_LIGHT_KEYS;
        show_text(gTextCartLightDone[gSys.lang]);
        state++;
        break;
    }

    case TUTORIAL_LIGHT_DONE_READ:
        if (game->window->update() != 0)
            break;

        game->window->close(1);
        timer = 60;
        state++;
        /* fall through */

    case TUTORIAL_JUMPS_TEXT:
        if (--timer > 0)
            break;

        show_text(gTextCartNowJumps[gSys.lang]);
        state++;
        break;

    case TUTORIAL_JUMPS_READ:
        if (text_running() != 0)
            break;
        state = TUTORIAL_MARIO_JUMP_TEXT;
        break;

    case TUTORIAL_MARIO_JUMP_TEXT:
        gCartGame->mario->heroFlags |= HERO_FLAG_NO_JUMP;
        gCartGame->luigi->heroFlags |= HERO_FLAG_NO_JUMP;
        game->set_stopped(0);
        game->set_stopped(1);
        show_text(gTextCartMarioJump[gSys.lang]);

        state++;
        break;

    case TUTORIAL_MARIO_JUMP_READ:
        if (text_running() != 0)
            break;

        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        timer = 30;
        state++;
        break;

    case TUTORIAL_MARIO_JUMP:
        game->window->slide_step();
        if (--timer > 0)
            break;

        game->flags |= CART_FLAG_JUMP_KEYS;
        gCartGame->mario->heroFlags &= ~HERO_FLAG_NO_JUMP;
        gCartGame->luigi->heroFlags &= ~HERO_FLAG_NO_JUMP;

        if (game->luigi->in_air())
        {
            show_text(gTextCartWrongBrother[gSys.lang]);
            game->flags &= ~CART_FLAG_JUMP_KEYS;
            state = TUTORIAL_NOT_LUIGI;
            break;
        }

        if (game->mario->in_air())
            state = TUTORIAL_MARIO_JUMP_LAND;
        break;

    case TUTORIAL_NOT_LUIGI:
        game->window->update();
        if (game->luigi->in_air())
            break;
        state = TUTORIAL_MARIO_JUMP_TEXT;
        break;

    case TUTORIAL_MARIO_JUMP_LAND:
        if (game->mario->in_air())
            break;

        game->flags &= ~CART_FLAG_JUMP_KEYS;
        gCartGame->mario->heroFlags |= HERO_FLAG_NO_JUMP;
        gCartGame->luigi->heroFlags |= HERO_FLAG_NO_JUMP;
        state++;
        /* fall through */

    case TUTORIAL_LUIGI_JUMP_WAIT:
        state++;
        /* fall through */

    case TUTORIAL_LUIGI_JUMP_TEXT:
        show_text(gTextCartLuigiJump[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_LUIGI_JUMP_READ:
        if (text_running() != 0)
            break;

        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        timer = 30;
        state++;
        /* fall through */

    case TUTORIAL_LUIGI_JUMP:
        game->window->slide_step();
        if (--timer > 0)
            break;

        game->flags |= CART_FLAG_JUMP_KEYS;
        gCartGame->mario->heroFlags &= ~HERO_FLAG_NO_JUMP;
        gCartGame->luigi->heroFlags &= ~HERO_FLAG_NO_JUMP;

        if (game->mario->in_air())
        {
            show_text(gTextCartWrongBrother[gSys.lang]);
            game->flags &= ~CART_FLAG_JUMP_KEYS;
            state++;
            break;
        }

        if (game->luigi->in_air())
            state = TUTORIAL_LUIGI_JUMP_LAND;
        break;

    case TUTORIAL_NOT_MARIO:
        game->window->update();
        if (game->mario->in_air())
            break;
        state = TUTORIAL_LUIGI_JUMP_TEXT;
        break;

    case TUTORIAL_LUIGI_JUMP_LAND:
        if (game->luigi->in_air())
            break;

        game->flags &= ~CART_FLAG_JUMP_KEYS;
        show_text(gTextCartJumpsDone[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_JUMPS_DONE_READ:
        if (text_running() != 0)
            break;
        state = TUTORIAL_DIAMONDS_TEXT;
        break;

    case TUTORIAL_DIAMONDS_TEXT:
        show_text(gTextCartNowDiamonds[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_DIAMONDS_READ:
        if (text_running() != 0)
            break;
        state = TUTORIAL_MARIO_DIAMOND_TEXT;
        break;

    case TUTORIAL_MARIO_DIAMOND_TEXT:
        show_text(gTextCartMarioDiamond[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_MARIO_DIAMOND_READ:
        if (text_running() != 0)
            break;

        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        state = TUTORIAL_MARIO_DIAMOND_START;
        break;

    case TUTORIAL_MARIO_DIAMOND_START:
        game->set_stopped(0);
        game->mario->heroFlags &= ~HERO_FLAG_NO_JUMP;
        game->luigi->heroFlags &= ~HERO_FLAG_NO_JUMP;
        savedMario = game->mario->pos;
        savedLuigi = game->luigi->pos;
        mark = game->find_variant(CART_OBJ_DIAMOND, 0);
        savedGuide = guide->pos;
        timer = 90;

        state++;
        /* fall through */

    case TUTORIAL_MARIO_DIAMOND:
        game->window->slide_step();
        if (game->mario->pos.x > mark->pos.x + 48 * ONE_PIXEL)
        {
            game->set_stopped(1);
            if (!guide->stands())
                break;

            show_text(gTextCartFailed[gSys.lang]);
            state = TUTORIAL_MARIO_DIAMOND_FAILED;
            break;
        }

        if (game->counter->get() != 1)
            break;

        game->set_stopped(1);
        if (!guide->stands())
            break;
        state++;
        break;

    case TUTORIAL_MARIO_DIAMOND_TAKEN:
        mark = game->find_variant(CART_OBJ_DIAMOND, 1);
        state = TUTORIAL_LUIGI_DIAMOND_TEXT;
        break;

    case TUTORIAL_MARIO_DIAMOND_FAILED:
        if (text_running() != 0)
            break;

        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state = TUTORIAL_MARIO_DIAMOND_CLOSE;
        break;

    case TUTORIAL_MARIO_DIAMOND_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        game->window->close(1);

        game->light->offset.x = 0;
        game->light->offset.y = 0;
        game->light_mario();
        game->mario->set_pos(&savedMario);

        game->luigi->set_pos(&savedLuigi);

        guide->pos = savedGuide;
        state = TUTORIAL_MARIO_DIAMOND_OPEN;
        break;

    case TUTORIAL_MARIO_DIAMOND_OPEN:
        gCartLines->barLines = bars >> 8;
        bars -= BARS_SPEED;
        if (bars >= 0)
            break;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);

        hblank_irq_on();

        state = TUTORIAL_DIAMONDS_TEXT;
        break;

    case TUTORIAL_LUIGI_DIAMOND_TEXT:
        show_text(gTextCartLuigiDiamond[gSys.lang]);
        state++;
        break;

    case TUTORIAL_LUIGI_DIAMOND_READ:
        if (text_running() != 0)
            break;

        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        savedMario = game->mario->pos;
        savedLuigi = game->luigi->pos;
        savedGuide = guide->pos;
        game->set_stopped(0);

        state++;
        break;

    case TUTORIAL_LUIGI_DIAMOND:
        game->window->slide_step();
        if (game->luigi->pos.x > mark->pos.x + 48 * ONE_PIXEL)
        {
            game->set_stopped(1);
            if (!guide->stands())
                break;

            show_text(gTextCartFailed[gSys.lang]);
            state = TUTORIAL_LUIGI_DIAMOND_FAILED;
            break;
        }

        if (game->counter->get() != 2)
            break;

        game->set_stopped(1);
        if (!guide->stands())
            break;

        show_text(gTextCartDiamondsDone[gSys.lang]);
        state++;
        break;

    case TUTORIAL_DIAMONDS_DONE_READ:
        if (text_running() != 0)
            break;
        state = TUTORIAL_DROPPERS_TEXT;
        break;

    case TUTORIAL_LUIGI_DIAMOND_FAILED:
        if (text_running() != 0)
            break;

        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case TUTORIAL_LUIGI_DIAMOND_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        game->window->close(1);

        game->light->offset.x = 0;
        game->light->offset.y = 0;
        game->light_mario();
        game->mario->set_pos(&savedMario);

        game->luigi->set_pos(&savedLuigi);

        guide->pos = savedGuide;
        state++;
        break;

    case TUTORIAL_LUIGI_DIAMOND_OPEN:
        gCartLines->barLines = bars >> 8;
        bars -= BARS_SPEED;
        if (bars >= 0)
            break;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);

        hblank_irq_on();

        state = TUTORIAL_LUIGI_DIAMOND_TEXT;
        break;

    case TUTORIAL_DROPPERS_TEXT:
        show_text(gTextCartDangers[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_DROPPERS_READ:
        if (game->window->update() != 0)
            break;

        show_text(gTextCartDodge[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_DROPPERS_START:
        if (game->window->update() != 0)
            break;

        savedMario = game->mario->pos;
        savedLuigi = game->luigi->pos;
        savedCounter = game->counter->get();
        savedMarioDropper = game->find_obj(CART_OBJ_MARIO_DROPPER)->pos;
        savedLuigiDropper = game->find_obj(CART_OBJ_LUIGI_DROPPER)->pos;
        savedGuide = guide->pos;
        timer = 660;
        game->set_stopped(0);
        game->window->slide_to(0, SCREEN_HEIGHT, 30);

        state++;
        break;

    case TUTORIAL_DROPPERS:
        game->window->slide_step();

        if (--timer < 0)
        {
            game->set_stopped(1);
            if (!guide->stands())
                break;
            state = TUTORIAL_BATTERY_START;
            break;
        }

        if (game->counter->get() != 0)
            break;

        game->set_stopped(1);
        if (!guide->stands())
            break;

        show_text(gTextCartFailed[gSys.lang]);
        state++;
        break;

    case TUTORIAL_DROPPERS_FAILED:
        if (text_running() != 0)
            break;

        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case TUTORIAL_DROPPERS_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        game->window->close(1);
        dropper = game->find_obj(CART_OBJ_MARIO_DROPPER);
        dropper->pos = savedMarioDropper;
        dropper->prev = savedMarioDropper;
        dropper->speedX = 0;
        dropper->speedY = 0;
        dropper->state = DROP_STATE_IDLE;

        dropper = game->find_obj(CART_OBJ_LUIGI_DROPPER);
        dropper->pos = savedLuigiDropper;
        dropper->prev = savedLuigiDropper;
        dropper->speedX = 0;
        dropper->speedY = 0;
        dropper->state = DROP_STATE_IDLE;

        game->light->offset.x = 0;
        game->light->offset.y = 0;
        game->light_mario();
        game->mario->set_pos(&savedMario);

        game->luigi->set_pos(&savedLuigi);

        game->counter->set(savedCounter);

        guide->pos = savedGuide;

        state++;
        break;

    case TUTORIAL_DROPPERS_OPEN:
        gCartLines->barLines = bars >> 8;
        bars -= BARS_SPEED;
        if (bars >= 0)
            break;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);

        hblank_irq_on();

        state = TUTORIAL_DROPPERS_TEXT;
        break;

    case TUTORIAL_BATTERY_START:
        savedMario = game->mario->pos;
        savedLuigi = game->luigi->pos;
        savedScale = game->light->get_scale();
        savedGuide = guide->pos;
        state = TUTORIAL_BATTERY_TEXT;
        break;

    case TUTORIAL_BATTERY_TEXT:
        show_text(gTextCartBattery[gSys.lang]);
        mark = game->find_obj(CART_OBJ_BATTERY);
        state++;
        break;

    case TUTORIAL_BATTERY_READ:
        if (game->window->update() != 0)
            break;

        game->window->close(1);
        game->light->allow_change(1);
        game->set_stopped(0);
        game->light->flags &= ~CART_LIGHT_GROWING;

        state++;
        /* fall through */

    case TUTORIAL_BATTERY:
        if (game->mario->pos.x > mark->pos.x + 48 * ONE_PIXEL)
        {
            game->set_stopped(1);
            if (!guide->stands())
                break;

            show_text(gTextCartFailed[gSys.lang]);
            state++;
            break;
        }

        if ((game->light->flags & CART_LIGHT_GROWING) == 0)
            break;

        timer = 20;
        state = TUTORIAL_OVER_TEXT;
        break;

    case TUTORIAL_BATTERY_FAILED:
        if (game->window->update() != 0)
            break;

        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case TUTORIAL_BATTERY_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        game->window->close(1);

        game->light->offset.x = 0;
        game->light->offset.y = 0;
        game->light_mario();
        game->mario->set_pos(&savedMario);

        game->luigi->set_pos(&savedLuigi);

        game->light->scale = savedScale;
        guide->pos = savedGuide;

        state = TUTORIAL_BATTERY_OPEN;
        break;

    case TUTORIAL_BATTERY_OPEN:
        gCartLines->barLines = bars >> 8;
        bars -= BARS_SPEED;
        if (bars >= 0)
            break;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);

        hblank_irq_on();

        state = TUTORIAL_BATTERY_TEXT;
        break;

    case TUTORIAL_OVER_TEXT:
        if (--timer > 0)
            break;

        game->set_stopped(1);
        if (!guide->stands())
            break;

        show_text(gTextCartPracticeOver[gSys.lang]);
        state++;
        /* fall through */

    case TUTORIAL_OVER_READ:
        if (game->window->update() != 0)
            break;

        game->window->close(1);
        timer = 0;
        state++;
        /* fall through */

    case TUTORIAL_OVER_WAIT:
        if (--timer > 0)
            break;
        state++;
        /* fall through */

    case TUTORIAL_END:
        game->set_stopped(0);
        if (game->levelRecord == 0)
            write_var(VAR_CART_LEVEL_RECORD, 1);
        delete game->window;

        game->window = NULL;
        delete game->counter;
        game->counter = NULL;
        delete this;
        game->set_step(new (1, "PCLE", 0) CartClearStep);
        return 1;
    }

    game->update_objects();
    return 1;
}

/* Shows the counter's three digits. */
void CartCounter::show()
{
    sprite_set_anim(digits[0], value / 100 + firstRecord, 0, NULL, 0);
    sprite_set_anim(digits[1], value / 10 % 10 + firstRecord, 0, NULL, 0);
    sprite_set_anim(digits[2], value % 10 + firstRecord, 0, NULL, 0);
}

/* Makes the title: it covers half the screen in 30 frames and slows down to 0 on the way. */
CartTitle::CartTitle()
{
    accel = 30;
    x = 0;
    y = 60 * ONE_PIXEL;
    speed = gSqrt(2 * (SCREEN_WIDTH / 2 * ONE_PIXEL) * accel);
    speedY = 0;
    sprite = NULL;
    timer = 0;

    state = TITLE_NONE;
}

CartTitle::~CartTitle()
{
    if (sprite != NULL)
        sprite_delete(sprite);
}

/* The constructor of the steps' base class */
CartStep::CartStep()
{
    state = 0;
}

/* Makes the step that ends a level. */
CartNextStep::CartNextStep(struct CartGame *game)
{
    timer = 0;
    unused = 0;
    bars = 0;
    marioSign = game->find_obj(CART_OBJ_MARIO_SIGN);
    luigiSign = game->find_obj(CART_OBJ_LUIGI_SIGN);
    game->clearBanner->start();
    game->diamonds = game->counter->get();
}

/* The end of a level: shows the banner, turns the signs, closes the picture and sets up the next level.
 * */
s32 CartNextStep::run(struct CartGame *game)
{
    switch (state)
    {
    case NEXT_START:
        game->flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        game->mario->reset();

        game->luigi->reset();

        timer = 45;

        state++;
        /* fall through */

    case NEXT_WAIT:
        if (--timer > 0)
            break;
        state++;
        /* fall through */

    case NEXT_LAND:
        if (game->mario->in_air() || game->luigi->in_air())
            break;
        state++;
        /* fall through */

    case NEXT_BANNER:
        if (game->clearBanner->step() == 0)
            break;

        game->mario->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        game->luigi->update(&game->luigiGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        marioSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        luigiSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        timer = 65;

        state++;
        break;

    case NEXT_SIGNS:
        marioSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_FRAME);
        luigiSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_FRAME);
        if (--timer > 0)
            break;

        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case NEXT_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        /* Makes the screen black at once. */
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BLDCNT = REG_BUF_BLDCNT;
        REG_BUF_BLDY = BLDY_BLACK;
        REG_BLDY = REG_BUF_BLDY;
        BG_PALETTE(0)[0] = 0;

        game->free_level();
        music_stop(0);

        if (++game->level >= CART_LEVEL_ENDLESS)
        {
            game->level = CART_LEVEL_ENDLESS;
            REG_BUF_BLDY = 0;
            delete this;
            return 0;
        }

        delete this;
        game->set_step(new (1, "PINI", 0) CartSetupStep);
        return 1;
    }

    game->mario->move_by_speed(&game->marioGround, game->gravity);
    game->luigi->move_by_speed(&game->luigiGround, game->gravity);

    struct CartHero *hero = game->mario;
    struct TileRing *ground = &game->marioGround;
    hero->keep_above_ground(ground);

    game->luigi->keep_above_ground(&game->luigiGround);

    game->mario->place_sprite(&game->scroll.pos);
    game->luigi->place_sprite(&game->scroll.pos);
    return 1;
}

/* Makes the step that starts a level. */
CartReadyStep::CartReadyStep()
{
    unused = 0;
    timer = 0;
    radius = 126 * ONE_PIXEL;
    unused2 = 0;
}

/* Makes the tutorial step. */
CartTutorialStep::CartTutorialStep()
{
    timer = 0;
    savedCounter = 0;
    window = NULL;
    mark = NULL;
    guide = (struct CartGuide *)gCartGame->find_obj(CART_OBJ_GUIDE);
}

/* Runs the text window; 1 until its text was read. */
s32 CartTutorialStep::text_running()
{
    if (window->update() != 0)
        return 1;
    return 0;
}

/* Shows a text at the guide. */
void CartTutorialStep::show_text(u8 *text)
{
    s32 x = (guide->pos.x - gCartGame->scroll.pos.x) >> 8;

    gCartGame->window->say(text, x, 80, 1);
}

/* The end of the last level: the brothers cheer in full light under a banner. Returns 0 at the end. */
s32 CartClearStep::run(struct CartGame *game)
{
    u32 done;

    switch (state)
    {
    case CLEAR_START:
        game->flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        game->mario->reset();

        game->luigi->reset();

        timer = 45;

        state++;
        /* fall through */

    case CLEAR_WAIT:
        if (--timer > 0)
            break;
        state++;
        /* fall through */

    case CLEAR_LIGHT:
    {
        s32 radius = game->light->radius + 4;

        game->light->set_radius(radius);
        game->light_mario();
        if (radius <= SCREEN_WIDTH)
            break;
    }

        game->mario->show_won();

        game->luigi->show_won();

        if (gCartMode.level == 1 || gCartMode.level == CART_LEVEL_ENDLESS)
        {
            banner = new (1, "CLEA", 0) ZoomBanner();
        }
        else
        {
            game->clearBanner->start();
        }

        state++;
        break;

    case CLEAR_BANNER:
        if (gCartMode.level == 1 || gCartMode.level == CART_LEVEL_ENDLESS)
            done = banner->step();
        else
            done = game->clearBanner->step();

        if (done == 0)
            break;

        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case CLEAR_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += CLEAR_BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        timer = 60;
        state++;
        /* fall through */

    case CLEAR_END:
        if (--timer > 0)
            break;

        /* What the game leaves for the screen after it: the normal picture or a black one */
        cart_reset_blend();

        delete banner;

        delete this;
        return 0;
    }

    game->mario->move_by_speed(&game->marioGround, game->gravity);
    game->luigi->move_by_speed(&game->luigiGround, game->gravity);

    struct CartHero *hero = game->mario;
    struct TileRing *ground = &game->marioGround;
    hero->keep_above_ground(ground);

    game->luigi->keep_above_ground(&game->luigiGround);

    game->mario->place_sprite(&game->scroll.pos);
    game->luigi->place_sprite(&game->scroll.pos);
    return 1;
}

/* Makes the GAME OVER step with its banner. */
CartGameOverStep::CartGameOverStep()
{
    bars = 0;
    timer = 0;
    endlessBanner = NULL;
    banner = NULL;

    if (gCartMode.level <= 5)
    {
        banner = new (1, "GOVR", 0) GameOverBanner;
    }
    else
    {
        endlessBanner = new (1, "GOVR", 0) EndlessOverBanner;
    }
}

/* Destructor. flags bit 0: free its memory too (so in the others below). */
CartGameOverStep::~CartGameOverStep()
{
    delete endlessBanner;
    delete banner;
}

/* The level is lost: GAME OVER. Returns 0 at the end. */
s32 CartGameOverStep::run(struct CartGame *game)
{
    u32 done;

    switch (state)
    {
    case OVER_START:
        game->flags &= ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        game->mario->reset();

        game->luigi->reset();

        state++;
        /* fall through */

    case OVER_LAND:
        if (game->mario->in_air() || game->luigi->in_air())
            break;

        timer = 45;
        state++;
        /* fall through */

    case OVER_WAIT:
        if (--timer > 0)
            break;

        gCartGame->mario->show_lost();

        gCartGame->luigi->show_lost();

        state++;
        /* fall through */

    case OVER_BANNER:
        if (gCartMode.level < CART_LEVEL_ENDLESS)
            done = banner->step();
        else
            done = endlessBanner->step();

        if (done == 0)
            break;

        bars = 0;
        gCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        /* fall through */

    case OVER_CLOSE:
        gCartLines->barLines = bars >> 8;
        bars += CLEAR_BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        timer = 60;
        state++;
        /* fall through */

    case OVER_BLACK:
        if (--timer > 0)
            break;
        state++;
        /* fall through */

    case OVER_END:
        set_irq_callback(IRQ_SLOT_HBLANK, NULL);

        hblank_irq_off();

        /* What the game leaves for the screen after it: the normal picture or a black one */
        cart_reset_blend();

        delete this;
        return 0;
    }

    game->mario->move_by_speed(&game->marioGround, game->gravity);
    game->luigi->move_by_speed(&game->luigiGround, game->gravity);

    struct CartHero *hero = game->mario;
    struct TileRing *ground = &game->marioGround;
    hero->keep_above_ground(ground);

    game->luigi->keep_above_ground(&game->luigiGround);

    game->mario->place_sprite(&game->scroll.pos);
    game->luigi->place_sprite(&game->scroll.pos);
    return 1;
}
