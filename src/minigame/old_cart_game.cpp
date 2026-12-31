/* The earlier mine cart game: its steps, loading a level, the carts and all other objects, and its banners. */

#include "global.h"
#include "actor/pickup_steps.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_common.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/old_cart_banners.h"
#include "minigame/old_cart_classes.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "minigame/old_cart_objects.h"
#include "minigame/old_cart_steps.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"

struct Sprite;

#define SOUND_OLD_CART_BATTERY 0x51

struct TileRing;

/* Sounds */
#define SOUND_OLD_CART_JUMP 0x2F

#define SOUND_OLD_CART_DIAMOND   0x30
#define SOUND_OLD_CART_LANDING   0x44
#define SOUND_OLD_CART_LEVEL_END 0x59
#define OLD_ANIM_DROPPER_SHADOW  0x20

extern const u8 gSlotTable[];

#define OLD_CHEEP_JUMP_SPEED -1000
#define CHEEP_TRIGGER_DIST   (40 * ONE_PIXEL)

/* Animations of SPRITE_CART_BANNERS: the first of the letters of each banner */
#define OLD_ANIM_CLEARED 5

#define OLD_ANIM_LEVEL_CLEAR 10

/* The letters of a banner appear one after the other. */
#define BANNER_Y 60

#define BANNER_PART_DELAY 5

/* The animation of the digit 0 */
#define SCORE_DIGIT_RECORD 0xA

/* A place outside the screen */
#define SPRITE_OFFSCREEN 0xFFF0

/* OldCartTitle.state */
enum OldCartTitleState
{
    TITLE_SLIDE_IN,
    TITLE_HOLD,
    TITLE_SLIDE_OUT,
};

/* OldCartFinalBanner.state */
enum OldCartFinalBannerState
{
    SPIN_WAIT,
    SPIN_TURN,
};

/* CartStep.state of the start of a level */
enum OldCartReadyState
{
    READY_START,
    READY_SHOW_TITLE,
    READY_TITLE_WAIT,
    READY_LIGHT, /* while the title leaves, the light moves from the middle of the screen to Luigi */
    READY_GO,
};

#define LIGHT_FRAMES 30

/* CartStep.state of the end of a level */
enum OldCartNextState
{
    NEXT_BANNER,
    NEXT_CHEER,
    NEXT_CLOSE,
};

/* CartStep.state of the end of the game */
enum OldCartEndState
{
    END_RUN, /* the brothers run out of the screen */
    END_CLOSE,
    END_BLACK,
    END_BANNER, /* only after the last level */
    END_BANNER_CLOSE,
};

#define END_BARS_SPEED (4 * ONE_PIXEL)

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

/* Copies the tile layers to VRAM and moves the waves. */
static void old_cart_irq_vblank(void)
{
    u16 phase;
    s32 line;

    gOldCartGame->marioGround.copy_to_vram();
    gOldCartGame->luigiGround.copy_to_vram();
    gOldCartGame->back.copy_to_vram();
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    gSys.bgPalDirty |= 0xF;

    if (gOldCartGame->waterLine != 0)
    {
        gOldCartGame->wavePhase += 2;
        gOldCartLines->waterLine = (gSineTable[(gOldCartGame->wavePhase / 2) & 0xFF] / 64 * 2 +
                                    gOldCartGame->waterLine * ONE_PIXEL) >>
                                   8;
        phase = gOldCartGame->wavePhase;
        for (line = gOldCartLines->waterLine; line < SCREEN_HEIGHT; line++)
        {
            gOldCartGame->waveOffsets[line] = (gCosineTable[phase & 0xFF] / 64) >> 8;
            phase++;
        }
    }
}

/* Scrolls BG2 for the light, and below the water line changes to the dark colours and shifts the ground. */
static void old_cart_irq_hblank(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < SCREEN_HEIGHT)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, sizeof(gOldCartGame->waterPalette));
            REG_BG1HOFS = (gOldCartGame->scroll.pos.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }

        if (!(gOldCartGame->light->flags & OLD_CART_LIGHT_ON))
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
static void old_cart_irq_hblank_bars(void)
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
        else if (!(gOldCartGame->light->flags & OLD_CART_LIGHT_ON))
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
static u32 old_cart_obj_overlap(struct CartObj *a, struct CartObj *b)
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

OldCartDrawTask::OldCartDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Makes the game with its three tile layers, its light, its counter and its banners. */
OldCartGame::OldCartGame(u8 prio, const char *tag) : Task(prio, tag)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;

    level = gCartMode.level;
    heroSpeed = gOldCartLevels[level].walkSpeed;
    heroSlowSpeed = gOldCartLevels[level].walkSpeed - 100;
    startGravity = 18;
    jumpSpeed = 650;
    unused2 = 0;
    unused3 = 0;
    light = NULL;
    unused4 = 0;
    mario = NULL;
    luigi = NULL;
    title = NULL;
    endBanner = NULL;
    flags = 0;

    drawTask = new (1, "OTKD", 0) OldCartDrawTask(8, "OTKD");
    drawTask->parent = this;
    gOldCartGame = this;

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

    src = gCartTiles;
    buf = new (1, "WORK", 0) u8[read_packed_length(src)];
    gRamDecompressRoutine(src, buf);
    CpuFastCopy(buf, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    delete[] buf;

    CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);
    BG_PALETTE(0)[0] = 0;
    for (i = 0; i < 128; i++)
    {
        /* Twice as bright */
        u16 v = BG_PALETTE(0)[i];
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
        BG_PALETTE(0)[i] = r | (g << 5) | (b << 10);
    }

    CpuFastCopy(gCartDarknessMap, BG_MAP(18), 2 * BG_MAP_SIZE);
    gSys.bgPalDirty |= 0xFF;

    for (j = 0; j < 64; j++)
    {
        const u16 *c = &gCartPalette[j];
        u16 b = (*c & 0xFC00) << 1;
        u16 g = (*c & 0x3E0) >> 1;
        u16 r = (*c & 0x1F) >> 1;
        waterPalette[j] = (b & 0xFC00) | (g & 0x3E0) | (r & 0x1F);
    }

    light = new (0, "LIGH", 0) OldCartLight();
    gSys.oamSwap = 1;
    counter = new (1, "SCOR", 0) OldCartCounter();
    gOldCartLines = heap_alloc_block(1, sizeof(struct OldCartLines), "HBWK");
    step = new (1, "phaz", 0) OldCartSetupStep;

    for (k = 0; k < SCREEN_HEIGHT; k++)
    {
        gOldCartLines->lines[k].scrollX = 0;
        gOldCartLines->lines[k].scrollY = 128;
        gOldCartLines->lines[k].blend = 0;
    }
}

OldCartGame::~OldCartGame()
{
    music_stop(0);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    hblank_irq_off();

    set_irq_callback(IRQ_SLOT_HBLANK, NULL);
    free_level();

    delete counter;
    delete drawTask;
    delete light;

    heap_free(gOldCartLines);
    gSys.bgPalDirty = ALL_PALETTES;
    gSys.oamSwap = 0;
    parent->resume();
    minigame_free_sprites();
}

/* Loads the maps, colours and objects of the current level. */
void OldCartGame::load_level()
{
    const struct CartSpawn *spawn;
    s32 i;

    bg1OffsetX = 0;
    bg1OffsetY = 0;
    bg3OffsetX = 0;
    bg3OffsetY = 0;
    gravity = startGravity;
    scroll.pos.x = 0;
    scroll.pos.y = 0;
    unused = 0;
    waterLine = gOldCartLevels[level].waterLine;

    spawn = gOldCartLevels[level].spawns;
    for (i = 0; i < CART_OBJS && (spawn->x != 0 || spawn->y != 0); i++)
    {
        objects[i] = create_obj(spawn);
        spawn++;
    }

    for (; i < CART_OBJS; i++)
        objects[i] = NULL;

    mario = (struct OldCartHero *)objects[0];
    luigi = (struct OldCartHero *)objects[1];

    marioGround.init_packed(gOldCartLevels[level].marioMap, gOldCartLevels[level].width * 32, 32, 0, 0,
                            (u32)BG_MAP(20), gOldCartLevels[level].marioSurfaces);
    luigiGround.init_packed(gOldCartLevels[level].luigiMap, gOldCartLevels[level].width * 32, 32, 0, 0,
                            (u32)BG_MAP(17), gOldCartLevels[level].luigiSurfaces);
    back.init_packed(gOldCartLevels[level].mapBack, 96, 32, 0, 0, (u32)BG_MAP(30), NULL);

    title = new (1, "STOB", 0) OldCartTitle();
    endBanner = new (1, "GOAL", 0) OldCartEndBanner();
    window = NULL;

    if (level >= 4)
        gCartMode.bg2On = 0;
}

void OldCartGame::free_level()
{
    struct CartObj *obj;
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        obj = objects[i];
        delete obj;
        objects[i] = NULL;
    }

    if (title != NULL)
    {
        delete title;
        title = NULL;
    }

    if (endBanner != NULL)
    {
        delete endBanner;
        endBanner = NULL;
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

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move, and
 * what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 OldCartGame::update_objects()
{
    s32 result;
    struct Vec2 oldScroll;
    struct Vec2 pos;
    s32 i;
    s32 dx;
    s32 j;

    result = CART_PLAYING;
    oldScroll = scroll.pos;
    dx = mario->pos.x - luigi->pos.x;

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

    center_camera();

    struct OldCartHero **hero = &mario;
    u32 flags;
    u32 lightMoves;

    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
    flags = this->flags;

    lightMoves = CART_FLAG_JUMP_KEYS;
    lightMoves &= flags;
    if (lightMoves)
    {
        light->update(gCartMode.lightMoves);

        if ((((*hero)->heroFlags ^ HERO_FLAG_HURT) & HERO_FLAG_HURT) != 0)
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

        pos = mario->pos;
        pos.x -= scroll.pos.x;
        pos.y -= scroll.pos.y;
        light->follow_mario(&pos);
    }

    mario->keep_above_ground(&marioGround);

    luigi->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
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
                ((struct OldCartPole *)obj)->drift = (scroll.pos.x - oldScroll.x) * 3;
            else
                ((struct OldCartPole *)obj)->drift = (scroll.pos.x - oldScroll.x) * 3 / 2;

            obj->update(NULL, 0, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_MARIO_DROPPER:
            if (obj->is_near())
            {
                struct OldCartHero **hero = &mario;

                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LUIGI_DROPPER:
            if (obj->is_near())
            {
                struct OldCartHero **hero = &luigi;

                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&luigiGround, gravity, &scroll.pos, CART_MSG_HURT);
                obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_GROUND_BAT:
            if (obj->is_near())
            {
                if (old_cart_obj_overlap(objects[i], mario))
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
            if (light->hits(&obj->pos, &mario->pos))
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_LIT);
            if (old_cart_obj_overlap(objects[i], mario))
                mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            if (obj->is_near())
            {
                if (obj->variant == 1)
                {
                    if (obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME))
                    {
                        struct CartObj *obj = objects[i];

                        delete obj;
                        objects[i] = NULL;
                    }
                }
                else if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
                {
                    struct CartObj *obj = objects[i];

                    delete obj;
                    objects[i] = NULL;
                }
            }
            break;

        case CART_OBJ_DIAMOND_GOAL:
            if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
            {
                struct CartObj *obj = objects[i];

                delete obj;
                objects[i] = NULL;

                mario->state = HERO_STATE_GONE;
                luigi->state = HERO_STATE_GONE;
                result = CART_CLEARED;
            }
            break;

        case CART_OBJ_MARIO_SIGN:
            if (obj->is_near() && obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
            {
                result = CART_NEXT_LEVEL;
                gOldCartGame->counter->stop_effect();
            }
            break;

        case CART_OBJ_LUIGI_SIGN:
            if (obj->is_near())
                obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_CHEEP:
            if (obj->is_near())
            {
                struct OldCartHero **hero = &mario;

                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_LAMP:
            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_BATTERY:
            if (old_cart_obj_overlap(obj, mario))
            {
                play_sound(SOUND_OLD_CART_BATTERY, -1);
                light->grow_to(0x100 * 256);

                struct CartObj *obj = objects[i];

                delete obj;
                objects[i] = NULL;
            }
            else
            {
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }
            break;

        case CART_OBJ_FLAME:
            obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;
        }
    }

    for (j = 0; j < CART_OBJS; j++)
    {
        struct CartObj *obj = objects[j];

        if (obj != NULL)
            obj->place_sprite(&scroll.pos);
    }

    counter->update();
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;
    return CART_PLAYING;
}

/* Has DMA3 copy the light's lines for the interrupts, then runs the current step. The last step returns 0,
 * that ends the game. */
void OldCartGame::run()
{
    DmaCopy32(3, light, gOldCartLines->lines, sizeof(gOldCartLines->lines));
    if (step->run(this) == 0 && this != NULL)
        delete this;
}

/* Keeps the middle between the brothers on the screen. */
void OldCartGame::center_camera()
{
    s32 dx = mario->pos.x - luigi->pos.x;

    scroll.pos.x = luigi->pos.x + dx / 2 - SCREEN_WIDTH / 2 * ONE_PIXEL;
    scroll.pos.y = (luigi->pos.y + mario->pos.y) / 2 - 140 * ONE_PIXEL;

    if (scroll.pos.x < 0)
    {
        scroll.pos.x = 0;
    }
    else
    {
        if (scroll.pos.x >> 8 >= (gOldCartLevels[level].width - 1) << 8)
            scroll.pos.x = (gOldCartLevels[level].width - 1) << 16;
    }

    if (scroll.pos.y < 0)
        scroll.pos.y = 0;
    else if (scroll.pos.y >> 8 >= 96)
        scroll.pos.y = 96 * ONE_PIXEL;
}

/* Index of a free entry in the list of objects, -1: none */
s32 OldCartGame::find_free_slot()
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] == NULL)
            return i;
    }

    return -1;
}

struct CartObj *OldCartGame::spawn(const struct CartSpawn *spawn)
{
    s32 slot = find_free_slot();

    return objects[slot] = create_obj(spawn);
}

struct CartObj *OldCartGame::find_obj(s32 kind)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] != NULL && objects[i]->kind == kind)
            return objects[i];
    }

    return NULL;
}

void OldCartGame::set_step(struct OldCartStep *step)
{
    this->step = step;
}

struct CartObj *OldCartGame::create_obj(const struct CartSpawn *spawn)
{
    struct CartObj *obj;

    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        obj = new (1, "MARI", 0) OldCartHero(spawn, 0);
        obj->update(0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_LUIGI:
        obj = new (1, "LUIG", 0) OldCartHero(spawn, 0);
        obj->update(0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_BOO:
        obj = new (1, "TELE", 0) OldCartBoo(spawn, 0);
        return obj;

    case CART_OBJ_POLE:
        obj = new (1, "POLE", 0) OldCartPole(spawn, 0);
        ((struct OldCartPole *)obj)->create_sprite();
        return obj;

    case CART_OBJ_MARIO_DROPPER:
        obj = new (1, "DSNA", 0) OldCartMarioDropper(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_DROPPER:
        obj = new (1, "DSNB", 0) OldCartLuigiDropper(spawn, 0);
        return obj;

    case CART_OBJ_GROUND_BAT:
        obj = new (1, "KOUM", 0) OldCartGroundBat(spawn, 0);
        return obj;

    case CART_OBJ_HOMING_BAT:
        obj = new (1, "KOUB", 0) OldCartHomingBat(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND:
        obj = new (1, "COIN", 0) OldCartDiamond(spawn, 0);
        return obj;

    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = new (1, "COIN", 0) OldCartLateDiamond(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND_GOAL:
        obj = new (1, "CGOA", 0) OldCartDiamondGoal(spawn, 0);
        return obj;

    case CART_OBJ_MARIO_SIGN:
        obj = new (1, "JUMP", 0) OldCartMarioSign(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_SIGN:
        obj = new (1, "JUMB", 0) OldCartLuigiSign(spawn, 0);
        return obj;

    case CART_OBJ_CHEEP:
        obj = new (1, "PUKU", 0) OldCartCheep(spawn, 0);
        return obj;

    case CART_OBJ_BATTERY:
        obj = new (1, "DENC", 0) OldCartBattery(spawn, 0);
        return obj;

    case CART_OBJ_LAMP:
        obj = new (1, "LAMP", 0) OldCartLamp(spawn, 0);
        return obj;

    case CART_OBJ_FLAME:
        obj = new (1, "FLAM", 0) OldCartFlame(spawn, 0);
        return obj;

    default:
        return NULL;
    }
}

void OldCartGame::next_level()
{
    set_step(new (1, "PHAZ", 0) OldCartNextStep(this));
    endBanner->show();
}

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void OldCartDrawTask::run()
{
    struct OldCartGame *game = (struct OldCartGame *)parent;
    u16 *oamCur;

    sprites_step_anims();
    sprites_draw();
    oamCur = gSys.oamCur;
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oamCur = gWriteOamNodes(gObjLists.oamNodes, oamCur);

    gSys.oamCur = oamCur;

    game->marioGround.scroll((game->bg1OffsetX + game->scroll.pos.x) >> 8,
                             (game->bg1OffsetY + game->scroll.pos.y) >> 8);
    game->luigiGround.scroll((game->bg3OffsetX + game->scroll.pos.x) >> 8,
                             (game->bg3OffsetY + game->scroll.pos.y) >> 8);
    game->back.scroll((game->bg3OffsetX + game->scroll.pos.x) / 4 >> 8,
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

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 150 frames. */
u32 OldCartHero::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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
            hurtTimer = 150;
            gOldCartGame->counter->add(-3);
            savedAnim = get_sprite()->anim;

            if (kind == CART_OBJ_MARIO)
                set_anim(CART_ANIM_MARIO_HURT);
            else
                set_anim(CART_ANIM_LUIGI_HURT);
        }
        break;

    case CART_MSG_PAST_SIGN:
        state = HERO_STATE_PAST_SIGN;
        break;

    case CART_MSG_LEVEL_END:
        if (kind == CART_OBJ_MARIO)
            play_sound(gSlotTable[rand_below(36, mt19937_next())], -1);
        speedY = -1000;
        state = HERO_STATE_GROUND;
        break;

    default:
        return move(ground, gravity, scroll);
    }

    return 0;
}

OldCartHero::OldCartHero(const struct CartSpawn *spawn, u16 flags) : CartObj(spawn)
{
    state = HERO_STATE_NONE;
    param = 0;
    heroFlags = flags;
    unused = 0;
    child = NULL;
    floorY = 0;
    create_sprite(0);
}

OldCartHero::~OldCartHero()
{
    if (child != NULL)
    {
        child->free_sprite();
        delete child;
    }
}

void OldCartHero::clamp_y(s32 limit)
{
    if (pos.y > limit)
    {
        pos.y = limit;
        speedY = 0;
    }
}

/* Moves a brother: he jumps with his key, follows the slope of the ground, slides off where it is too steep,
 * and blinks while hurt. */
u32 OldCartHero::move(struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;

    case HERO_STATE_GROUND:
        if (kind == CART_OBJ_MARIO)
        {
            if (gSys.keys[0].pressed & A_BUTTON)
                heroFlags |= HERO_FLAG_JUMP_HELD;
            else
                heroFlags &= ~HERO_FLAG_JUMP_HELD;
        }
        else if (kind == CART_OBJ_LUIGI)
        {
            if (gSys.keys[0].pressed & B_BUTTON)
                heroFlags |= HERO_FLAG_JUMP_HELD;
            else
                heroFlags &= ~HERO_FLAG_JUMP_HELD;
        }

        if (heroFlags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_OLD_CART_JUMP, -1);
            speedY = -gOldCartGame->jumpSpeed;
            state = HERO_STATE_AIR;
        }
        else if (pos.y >= this->floorY)
        {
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
                gOldCartGame->light->start_wobble(speedY);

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
        else if (timer < 130)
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

void OldCartHero::move_by_speed(struct TileRing *unused, s32 extraY)
{
    CartObj::move_by_speed(extraY);
}

void OldCartHero::keep_above_ground(struct TileRing *ground)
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

void OldCartHero::put_on_ground(struct TileRing *ground)
{
    pos.y = floorY = ground->ground_y(pos.x) * ONE_PIXEL;
    state = HERO_STATE_WAIT;
}

/* Luigi runs a little slower than Mario. */
void OldCartHero::start_run()
{
    if (kind == CART_OBJ_MARIO)
        speedX = gOldCartLevels[gOldCartGame->level].walkSpeed;
    else
        speedX = gOldCartLevels[gOldCartGame->level].walkSpeed - 100;

    state = HERO_STATE_GROUND;
}

void OldCartHero::reset()
{
    sprite->rotation = 0;
}

OldCartMarioDropper::OldCartMarioDropper(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    state = DROP_STATE_IDLE;
    timer = 0;
    groundY = 0;
    dust = NULL;
    shadow = NULL;
    create_sprite(0);

    shadow = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(shadow, 28, -1, NULL, 0);
    sprite_turn_on(shadow);
    shadow->hidden = 1; /* hidden until armed */
    shadow->depth = depth;

    shadow->prio0 = priority - 1;
    shadow->prio1 = priority - 1;
    shadow->prio2 = priority - 1;
    shadow->prio3 = priority - 1;

    dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(dust);
    dust->hidden = 1; /* hidden until it lands */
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

/* Update of the dropper over Mario's track, whose shadow warns of it. It waits until it is at most 129 pixels
 * right of him, shakes for 15 frames and falls; where it lands the light wobbles and dust shows for 20
 * frames. */
u32 OldCartMarioDropper::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        shadow->hidden = 0;
        state = DROP_STATE_ARMED;
        break;

    case CART_MSG_LEAVE:
        free_sprite();
        state = DROP_STATE_IDLE;
        break;

    case CART_MSG_CREATED:
    case 2:
        break;

    default:
        groundY = ground->ground_y(pos.x) * ONE_PIXEL;

        switch (state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            if (pos.x - gOldCartGame->mario->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
                break;
            }

            shadow->hidden = 0;
            shadow->depth = 10;
            shadow->prio0 = get_sprite()->prio0 - 1;
            break;

        case DROP_STATE_SHAKING:
            if (--timer > 0)
                break;

            set_anim(CART_ANIM_DROPPER_FALL);

            cart_obj_fall(this, gravity);

            if (pos.y > groundY)
            {
                shadow->hidden = 1;
                play_sound(SOUND_OLD_CART_LANDING, -1);

                get_sprite()->prio0 = priority - 1;
                get_sprite()->prio1 = priority - 1;
                get_sprite()->prio2 = priority - 1;

                dust->hidden = 0;
                gOldCartGame->light->start_wobble(speedY);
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
        }
        break;
    }

    return 0;
}

OldCartMarioDropper::~OldCartMarioDropper()
{
    if (dust != NULL)
    {
        sprite_delete(dust);
        dust = NULL;
    }

    if (shadow != NULL)
    {
        sprite_delete(shadow);
        shadow = NULL;
    }
}

void OldCartMarioDropper::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (dust != NULL)
    {
        dust->x = get_sprite()->x;
        dust->y = get_sprite()->y;
    }

    if (shadow != NULL)
    {
        shadow->x = (-scroll->x + pos.x) >> 8;
        shadow->y = ((-scroll->y + groundY) >> 8) + 8;
    }
}

OldCartLuigiDropper::OldCartLuigiDropper(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    state = DROP_STATE_IDLE;
    timer = 0;
    dust = NULL;
    shadow = NULL;
    create_sprite();

    shadow = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(shadow, OLD_ANIM_DROPPER_SHADOW, -1, NULL, 0);
    sprite_turn_on(shadow);
    shadow->depth = 0;
    shadow->prio0 = 2;
    shadow->prio1 = 2;
    shadow->prio2 = 2;
    shadow->hidden = 1;

    dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(dust);
    dust->hidden = 1;
}

/* The same over Luigi's track, without the wobble. */
u32 OldCartLuigiDropper::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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
        free_sprite();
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
            if (pos.x - gOldCartGame->luigi->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
            }
            else
            {
                shadow->hidden = 0;
            }
            break;

        case DROP_STATE_SHAKING:
            if (--timer > 0)
                break;

            set_anim(CART_ANIM_DROPPER_FALL);

            cart_obj_fall(this, gravity);

            if (pos.y > groundY)
            {
                shadow->hidden = 1;
                play_sound(SOUND_OLD_CART_LANDING, -1);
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
        }
        break;
    }

    return 0;
}

OldCartLuigiDropper::~OldCartLuigiDropper()
{
    if (dust != NULL)
    {
        sprite_delete(dust);
        dust = NULL;
    }

    if (shadow != NULL)
    {
        sprite_delete(shadow);
        shadow = NULL;
    }
}

/* It hangs and swings until Mario is near, then falls to the ground and glides at him. The light drives it
 * away. Returns 1 when it is gone. */
u32 OldCartGroundBat::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = OLD_GROUND_BAT_HANG;
        break;

    case CART_MSG_LEAVE:
        free_sprite();
        pos.y = -160;
        state = OLD_GROUND_BAT_DONE;
        break;

    default:
        if (state == OLD_GROUND_BAT_GONE)
            break;

        if (state == OLD_GROUND_BAT_HANG)
        {
            phase += 4;
            get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;

            if (variant == 1)
            {
                if (pos.x - gOldCartGame->mario->pos.x >= 180 * ONE_PIXEL)
                    break;
            }
            else if (pos.x - gOldCartGame->mario->pos.x >= -40 * ONE_PIXEL)
            {
                break;
            }

            knock_away(gravity);
        }
        else if (state == OLD_GROUND_BAT_KNOCKED)
        {
            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;

            cart_obj_fall(this, gravity);

            if (!is_near())
            {
                pos.x = 0;
                state = OLD_GROUND_BAT_DONE;
            }
        }
        else if (state == OLD_GROUND_BAT_FALL)
        {
            if (gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
            {
                walk_to_mario();
            }
            else
            {
                if (get_sprite() != NULL)
                {
                    set_anim(OLD_ANIM_BAT_FLY);
                    if (pos.x > gOldCartGame->mario->pos.x)
                        get_sprite()->flipX = 0;
                    else
                        get_sprite()->flipX = 1;
                }

                get_sprite()->rotation = 0;

                cart_obj_fall(this, gravity);

                if (pos.y >= ground->ground_y(pos.x) * ONE_PIXEL - 16 * ONE_PIXEL)
                {
                    if (pos.x > gOldCartGame->mario->pos.x)
                        speedX = -400;
                    else
                        speedX = 400;

                    speedY = 0;
                    state = OLD_GROUND_BAT_GLIDE;
                }
            }

            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;
        }
        else if (state == OLD_GROUND_BAT_GLIDE)
        {
            if (gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
            {
                walk_to_mario();
            }
            else
            {
                phase += 6;
                pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;

                cart_obj_fall(this, gravity);

                if (!is_near())
                {
                    pos.x = 0;
                    state = OLD_GROUND_BAT_DONE;
                }
            }
        }
        else if (state == OLD_GROUND_BAT_DONE)
        {
            pos.y = -100;
            return 1;
        }
        break;
    }

    return 0;
}

/* It hangs and swings until Mario is near, then keeps turning towards him as it flies. The light drives it
 * away. Returns 1 when it is gone. */
u32 OldCartHomingBat::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    s32 angle;

    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        break;

    case CART_MSG_LEAVE:
        break;

    case CART_MSG_LIT:
        if (state == HOMING_BAT_WAIT)
            break;
        if (state == HOMING_BAT_KNOCKED)
            break;

        /* 2 px a frame away from Mario */
        if (pos.x > gOldCartGame->mario->pos.x)
            speedX = 0x200;
        else
            speedX = -0x200;

        accelX = 0;
        speedY = 0;

        if (get_sprite() != NULL)
        {
            set_anim(OLD_ANIM_BAT_FLY);
            get_sprite()->rotation = 0;
        }

        state = HOMING_BAT_KNOCKED;
        break;

    default:
        switch (state)
        {
        case HOMING_BAT_GONE:
            break;

        case HOMING_BAT_WAIT:
            if (variant == 0)
            {
                if (pos.x - gOldCartGame->mario->pos.x < -50 * ONE_PIXEL)
                {
                    /* It flies off at an angle of 64: straight down at first */
                    accelX = 64 * ONE_PIXEL;
                    set_anim(OLD_ANIM_BAT_FLY);
                    get_sprite()->rotation = 0;
                    state = HOMING_BAT_CHASE;
                }
                else
                {
                    phase += 4;
                    get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;
                }
            }
            else if (pos.x - gOldCartGame->mario->pos.x < 100 * ONE_PIXEL)
            {
                /* It flies off at an angle of 64: straight down at first */
                accelX = 64 * ONE_PIXEL;
                set_anim(OLD_ANIM_BAT_FLY);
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
            dx = gOldCartGame->mario->pos.x - pos.x;
            bobY += 32 * ONE_PIXEL;

            angle = atan2_angle(dx, gOldCartGame->mario->pos.y - bobY);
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
            if (pos.x - gOldCartGame->mario->pos.x > 0)
                get_sprite()->flipX = 0;
            else
                get_sprite()->flipX = 1;
            break;
        }

        case HOMING_BAT_KNOCKED:
            cart_obj_fall(this, gravity);

            /* gone once it is more than 256 px left of the scrollX or 300 px right of it */
            if (pos.x - scroll->x < -256 * ONE_PIXEL || pos.x - scroll->x > 300 * ONE_PIXEL)
            {
                pos.x = 0;
                state = HOMING_BAT_GONE;
                return 1;
            }

            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;
            break;
        }
        break;
    }

    return 0;
}

/* A diamond waits for the brother of its colour, who takes it by touching it. */
u32 OldCartDiamond::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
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

        speedX = (gOldCartGame->mario->pos.x + gOldCartGame->mario->speedX * 90 - pos.x) / 90;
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
            if (old_cart_obj_overlap(this, gOldCartGame->mario))
            {
                play_sound(SOUND_OLD_CART_DIAMOND, -1);
                gOldCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gOldCartGame->mario->speedX;
                pos.x = gOldCartGame->mario->pos.x;
                get_sprite()->depth = 19;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;
            }
        }
        else if (variant == 1)
        {
            if (old_cart_obj_overlap(this, gOldCartGame->luigi))
            {
                play_sound(SOUND_OLD_CART_DIAMOND, -1);
                gOldCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gOldCartGame->luigi->speedX;
                pos.x = gOldCartGame->luigi->pos.x;
                get_sprite()->depth = 29;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;
            }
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

/* The same with a sprite that exists only near the screen. */
u32 OldCartLateDiamond::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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

        speedX = (gOldCartGame->mario->pos.x + gOldCartGame->mario->speedX * 90 - pos.x) / 90;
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
            if (old_cart_obj_overlap(this, gOldCartGame->mario))
            {
                play_sound(SOUND_OLD_CART_DIAMOND, -1);
                gOldCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gOldCartGame->mario->speedX;
                pos.x = gOldCartGame->mario->pos.x;
                get_sprite()->depth = 19;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;
            }
        }
        else if (variant == 1)
        {
            if (old_cart_obj_overlap(this, gOldCartGame->luigi))
            {
                play_sound(SOUND_OLD_CART_DIAMOND, -1);
                gOldCartGame->counter->add(1);

                speedY = PICKUP_JUMP_SPEED;
                speedX = gOldCartGame->luigi->speedX;
                pos.x = gOldCartGame->luigi->pos.x;
                get_sprite()->depth = 29;
                set_anim(CART_ANIM_DIAMOND_TAKEN);
                state = PICKUP_COLLECTED;
            }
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

OldCartBoo::OldCartBoo(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    child = NULL;
    state = DROP_STATE_IDLE;
    lightTimer = 0;
    shake = 0;
    puff = NULL;
    phase = 0;
    create_sprite(0);

    puff = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(puff, CART_ANIM_PUFF, -1, NULL, 0);
    puff->depth = depth;

    puff->prio0 = priority;
    puff->prio1 = priority;
    puff->prio2 = priority;
    puff->prio3 = priority;
}

/* Update of the Boo: it comes for Mario until Mario's light is on it for half a second, then it shrinks and
 * is gone. */
u32 OldCartBoo::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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
        if (!gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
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

        if (gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
        {
            lightTimer = 0;
            set_anim(BOO_ANIM_LIT);
            state = BOO_IN_LIGHT;
            return 0;
        }

        if (old_cart_obj_overlap(this, gOldCartGame->mario))
            gOldCartGame->mario->update(ground, gravity, scroll, CART_MSG_HURT);
        if (sprite->scaleX >= 0x100)
        {
            /* full size: move half a pixel a frame towards Mario */
            sprite->scaleX = 0x100;
            sprite->scaleY = 0x100;

            dx = gOldCartGame->mario->pos.x - pos.x;
            dy = gOldCartGame->mario->pos.y - (pos.y + heightOffset);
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

/* The sign at the end of Mario's track has the level's number on it. */
OldCartMarioSign::OldCartMarioSign(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    value = param;
    create_sprite(0);
    caption = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);

    if (gOldCartGame->level <= 3)
        sprite_set_anim(caption, 48 + gOldCartGame->level, -1, NULL, 0);

    else
        sprite_set_anim(caption, 48, -1, NULL, 0);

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

/* Stops each brother who is past it once they have enough diamonds. Returns CART_OBJ_DONE when both have
 * stopped. */
u32 OldCartMarioSign::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct CartObj *bro;

    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        caption->hidden = 0;
        state = SIGN_WATCH_BROS;
        break;

    case CART_MSG_LEAVE:
        free_sprite();
        break;

    case CART_MSG_LEVEL_END:
        play_sound(SOUND_OLD_CART_LEVEL_END, -1);
        state = SIGN_LEVEL_END;
        break;

    default:
        switch (state)
        {
        case SIGN_IDLE:
            break;

        case SIGN_WATCH_BROS:
            value = 0;

            if (gOldCartGame->mario->pos.x > pos.x &&
                gOldCartGame->counter->get() >= gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->mario->speedX = 0;
                bro = gOldCartGame->mario;
                if (bro->pos.y >= gOldCartGame->marioGround.ground_y(bro->pos.x) * ONE_PIXEL)
                {
                    value++;
                    gOldCartGame->mario->update(NULL, 0, NULL, CART_MSG_PAST_SIGN);
                }
            }

            if (gOldCartGame->luigi->pos.x > pos.x &&
                gOldCartGame->counter->get() >= gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->luigi->speedX = 0;
                bro = gOldCartGame->luigi;
                if (bro->pos.y >= gOldCartGame->luigiGround.ground_y(bro->pos.x) * ONE_PIXEL)
                {
                    value++;
                    gOldCartGame->luigi->update(NULL, 0, NULL, CART_MSG_PAST_SIGN);
                }
            }

            if (value > 1)
                state = SIGN_WAIT_BROS;
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            break;

        case SIGN_WAIT_BROS:
            if (gOldCartGame->mario->state == HERO_STATE_PAST_SIGN &&
                gOldCartGame->luigi->state == HERO_STATE_PAST_SIGN)
            {
                return CART_OBJ_DONE;
            }
            break;

        case SIGN_LEVEL_END:
            set_anim(SIGN_ANIM_DONE);
            get_sprite()->endMode = ANIM_HOLD_LAST;
            break;
        }
        break;
    }

    return CART_OBJ_KEEP;
}

/* Update of the Cheep Cheep: it sways in the water until Mario is near, then leaps out. */
u32 OldCartCheep::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        show_sprite();
        state = CHEEP_SWAY;
        break;

    case CART_MSG_LEAVE:
        free_sprite();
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

            if (gOldCartGame->mario->pos.x - pos.x > -CHEEP_TRIGGER_DIST)
            {
                set_anim(CHEEP_ANIM_LEAP);
                accelX = 0;
                accelY = 0;
                speedY = OLD_CHEEP_JUMP_SPEED;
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

            if (gOldCartGame->mario->pos.x - pos.x > 0)
                get_sprite()->flipX = 1;
            else
                get_sprite()->flipX = 0;
            break;
        }
        break;
    }

    return CART_OBJ_KEEP;
}

/* Update of the battery: it hops on its place. */
u32 OldCartBattery::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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

OldCartCounter::OldCartCounter()
{
    s32 i;

    value = 0;

    for (i = 3; i > 0; i--)
        digits[i - 1] = NULL;

    effect = SCORE_EFFECT_NONE;
    effectTimer = 0;
    shake = 0;
    swingPhase = 0;
    markerX = 232 * ONE_PIXEL;
    markerY = 20 * ONE_PIXEL;

    for (i = 0; i < 3; i++)
    {
        digits[i] = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
        sprite_set_anim(digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_turn_on(digits[i]);
        digits[i]->x = 216 + i * 8;
        digits[i]->y = 16;
    }

    marker = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(marker, CART_ANIM_DIAMOND_TAKEN, -1, NULL, 0);
    sprite_turn_on(marker);
    marker->x = SPRITE_OFFSCREEN;
    marker->y = SPRITE_OFFSCREEN;
}

/* Shows the number of diamonds and runs the effect that shows a change of it. */
void OldCartCounter::update()
{
    s32 i;
    s16 digit;

    digit = value / 100;
    if (digit != digits[0]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[0], digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    digit = value / 10;
    if (digit != digits[1]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[1], digit % 10 + SCORE_DIGIT_RECORD, 0, NULL, 0);

    digit = value % 10;
    if (digit != digits[2]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[2], digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    switch (effect)
    {
    case SCORE_EFFECT_NONE:
        break;

    case SCORE_EFFECT_SHAKE:
        if (--effectTimer == 0)
        {
            effect = SCORE_EFFECT_NONE;
        }
        else
        {
            marker->x = SPRITE_OFFSCREEN;
            marker->y = SPRITE_OFFSCREEN;
            shake = 4 - shake;

            for (i = 0; i < 3; i++)
                digits[i]->x += shake - 2;
        }
        break;

    case SCORE_EFFECT_SWING:
        if (--effectTimer == 0)
        {
            marker->x = SPRITE_OFFSCREEN;
            marker->y = SPRITE_OFFSCREEN;
            effect = SCORE_EFFECT_NONE;
        }
        else
        {
            swingPhase++;
            i = markerX;
            i += gCosineTable[swingPhase & 0xFF] / 64 * 8;
            marker->x = i >> 8;
            marker->y = markerY >> 8;
        }
        break;
    }
}

OldCartPopBanner::OldCartPopBanner()
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(parts[i], i, -1, NULL, 0);
        parts[i]->x = 88 + i * 16;
        parts[i]->y = BANNER_Y;
        shown[i] = 0;
        delay[i] = i * BANNER_PART_DELAY;

        phase[i] = 0;
    }

    timer = 150;
    unused = 0;
}

s32 OldCartPopBanner::update()
{
    s32 i;

    if (--timer < 0)
    {
        for (i = 0; i < 5; i++)
            sprite_turn_off(parts[i]);

        return BANNER_GONE;
    }

    do
    {
        for (i = 0; i < 5; i++)
        {
            if (--delay[i] <= 0 && shown[i] == 0)
            {
                s16 turn;
                u16 width;

                phase[i] += 4;
                turn = gCosineTable[phase[i] & 0xFF] / 64;
                if (turn != 0)
                    width = turn;
                else
                    width = 10;

                parts[i]->scaleX = width;

                if (phase[i] > 256)
                {
                    shown[i] = 1;
                    parts[i]->scaleX = 0x100;
                }
            }
        }
    } while (0);

    return BANNER_BUSY;
}

OldCartTitle::OldCartTitle()
{
    s32 i;

    accel = 30;
    x = -32 * ONE_PIXEL;
    y = 60 * ONE_PIXEL;
    speed = gSqrt(accel * (SCREEN_WIDTH * ONE_PIXEL));
    speedY = 0;

    for (i = 0; i < 5; i++)
    {
        parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(parts[i], i, -1, NULL, 0);
        parts[i]->x = (x >> 8) + i * 16;
        parts[i]->y = y >> 8;
        shown[i] = 0;
        delay[i] = i * BANNER_PART_DELAY;

        phase[i] = 0;
    }

    timer = 0;
    state = SPIN_WAIT;
}

/* The title slides in ever more slowly until it stands, waits a second and leaves faster and faster. */
s32 OldCartTitle::update()
{
    s32 i;

    switch (state)
    {
    case TITLE_SLIDE_IN:
        speed -= accel;
        x += speed;

        for (i = 0; i < 5; i++)
            parts[i]->x = (x >> 8) + i * 16;

        if (speed < 0)
        {
            timer = 0;
            state = TITLE_HOLD;
        }

        return BANNER_BUSY;

    case TITLE_HOLD:
        if (++timer >= 60)
        {
            timer = 0;
            state = TITLE_SLIDE_OUT;
            return BANNER_LEAVING;
        }

        return BANNER_BUSY;

    case TITLE_SLIDE_OUT:
        speed += accel;
        x += speed;

        for (i = 0; i < 5; i++)
            parts[i]->x = (x >> 8) + i * 16;

        if (x >= SCREEN_WIDTH * ONE_PIXEL)
        {
            for (i = 0; i < 5; i++)
                sprite_turn_off(parts[i]);

            return BANNER_GONE;
        }

        return BANNER_BUSY;
    }

    return BANNER_BUSY;
}

OldCartEndBanner::OldCartEndBanner()
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);

        if (i > 3)
            parts[i]->x = 40 + (i + 1) * 16;
        else
            parts[i]->x = 40 + i * 16;

        parts[i]->y = BANNER_Y;
        sprite_set_anim(parts[i], OLD_ANIM_LEVEL_CLEAR + i, -1, NULL, 0);
        shown[i] = 0;
        delay[i] = i * BANNER_PART_DELAY;

        phase[i] = 0;
    }

    timer = 1000;
}

/* Returns 1 for the first 50 frames, then 0, and 2 when 200 of its 1000 frames are over. */
s32 OldCartEndBanner::update()
{
    s32 i;
    s16 left;

    left = --timer;
    if (left < 800)
        return 2;
    if (left > 950)
        return 1;

    do
    {
        for (i = 0; i < 9; i++)
        {
            if (--delay[i] <= 0 && shown[i] == 0)
            {
                s16 turn;
                u16 width;

                phase[i] += 4;
                turn = gCosineTable[phase[i] & 0xFF] / 64;
                if (turn != 0)
                    width = turn;
                else
                    width = 10;

                parts[i]->scaleX = width;

                if (phase[i] > 256)
                {
                    shown[i] = 1;
                    parts[i]->scaleX = 0x100;
                }
            }
        }
    } while (0);

    return 0;
}

OldCartFinalBanner::OldCartFinalBanner()
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
        parts[i]->x = 80 + i * 16;
        parts[i]->y = BANNER_Y;
        sprite_set_anim(parts[i], OLD_ANIM_CLEARED + i, -1, NULL, 0);
        sprite_turn_on(parts[i]);
        shown[i] = 0;
        delay[i] = i * BANNER_PART_DELAY;

        phase[i] = 0;
    }

    state = SPIN_WAIT;
    timer = 90;
}

/* Returns 1 when it has been shown long enough. */
s32 OldCartFinalBanner::update()
{
    s32 i;

    switch (state)
    {
    case SPIN_WAIT:
        if (--timer <= 0)
        {
            timer = 200;
            state++;
        }
        break;

    case SPIN_TURN:
        for (i = 0; i < 5; i++)
        {
            if (--delay[i] <= 0 && shown[i] == 0)
            {
                s16 turn;
                u16 width;

                phase[i] += 4;
                turn = gCosineTable[phase[i] & 0xFF] / 64;
                if (turn != 0)
                    width = turn;
                else
                    width = 10;

                parts[i]->scaleX = width;

                if (phase[i] > 256)
                {
                    shown[i] = 1;
                    parts[i]->scaleX = 0x100;
                }
            }
        }

        if (--timer <= 0)
            return 1;
        break;
    }

    return 0;
}

/* Loads the level and puts the brothers on their tracks, with the light as big as it gets. */
s32 OldCartSetupStep::run(struct OldCartGame *game)
{
    struct OldCartHero *mario;
    struct OldCartHero *luigi;
    struct Vec2 ref;
    struct Vec2 pos;

    game->load_level();
    gSys.palMask = -1;

    mario = game->mario;
    mario->put_on_ground(&game->marioGround);

    luigi = game->luigi;
    luigi->put_on_ground(&game->luigiGround);

    ref.x = SCREEN_WIDTH / 2 * ONE_PIXEL;
    ref.y = game->luigi->pos.y;
    pos = game->mario->pos;
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
    game->light->set(&ref, &pos, 126);
    game->light->turn_on();

    music_play(0, SONG_OLD_CART, -1);

    hblank_irq_off();

    set_irq_callback(IRQ_SLOT_VBLANK, old_cart_irq_vblank);
    set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank);

    hblank_irq_on();

    delete this;

    game->set_step(new (1, "PHAZ", 0) OldCartReadyStep);
    return 1;
}

void OldCartLuigiDropper::create_sprite()
{
    CartObj::create_sprite(0);
    get_sprite()->scaleX = 0xC0;
    get_sprite()->scaleY = 0xC0;
}

void OldCartLuigiDropper::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (shadow != NULL)
    {
        shadow->x = (-scroll->x + pos.x) >> 8;
        shadow->y = ((-scroll->y + groundY) >> 8) + 8;
    }

    if (dust != NULL)
    {
        dust->x = get_sprite()->x;
        dust->y = get_sprite()->y;
    }
}

OldCartGroundBat::OldCartGroundBat(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    timer = 0;
    phase = 0;
    create_sprite(0);
}

OldCartGroundBat::~OldCartGroundBat() {}

/* The light drives it away from Mario. */
void OldCartGroundBat::walk_to_mario()
{
    if (get_sprite() != NULL)
    {
        set_anim(OLD_ANIM_BAT_FLY);
        get_sprite()->rotation = 0;
    }

    if (pos.x > gOldCartGame->mario->pos.x)
        speedX = 0x200;
    else
        speedX = -0x200;

    speedY = 0;
    state = OLD_GROUND_BAT_KNOCKED;
}

/* It lets go of the ceiling and falls. */
void OldCartGroundBat::knock_away(s32 gravity)
{
    speedY = 100;
    accelY = -gravity;
    phase = 0;
    get_sprite()->rotation = 0;

    state = OLD_GROUND_BAT_FALL;
}

OldCartHomingBat::OldCartHomingBat(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    timer = 0;
    phase = 0;
    state = HOMING_BAT_WAIT;
    create_sprite(0);
}

OldCartHomingBat::~OldCartHomingBat() {}

/* Mario's diamonds are a little bigger. */
OldCartDiamond::OldCartDiamond(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    state = 0;

    create_sprite(0);
    if (variant == 0)
    {
        sprite->scaleX = 0x120;
        sprite->scaleY = 0x120;
    }
}

OldCartDiamond::~OldCartDiamond() {}

void OldCartDiamond::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

OldCartLateDiamond::OldCartLateDiamond(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = 0;
}

OldCartLateDiamond::~OldCartLateDiamond() {}

void OldCartLateDiamond::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

OldCartBoo::~OldCartBoo()
{
    delete child;
}

OldCartEmptyObj::OldCartEmptyObj(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
}

OldCartEmptyObj::~OldCartEmptyObj() {}

u32 OldCartEmptyObj::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    return 0;
}

OldCartPole::OldCartPole(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    drift = 0;
    unused = 0;
    pos.x += ((mt19937_next() & 0x1FF) + 512) * ONE_PIXEL;
}

OldCartPole::~OldCartPole() {}

/* The nearer poles are a quarter bigger. */
void OldCartPole::create_sprite()
{
    CartObj::create_sprite(0);
    if (variant == 1)
    {
        get_sprite()->scaleX = 0x100 * 5 / 4;
        get_sprite()->scaleY = 0x100 * 5 / 4;
    }

    pos.y = 160 * ONE_PIXEL;
    show_sprite();
}

/* A pole in front of the picture passes faster than the ground. When it has left the screen it comes back 512
 * to 1023 pixels further right. */
u32 OldCartPole::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    pos.x -= drift;
    if (pos.x - scroll->x < -32 * ONE_PIXEL)
        pos.x += ((mt19937_next() & 0x1FF) + 512) * ONE_PIXEL;
    return 0;
}

OldCartDiamondGoal::OldCartDiamondGoal(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = GOAL_WATCH_BROS;
}

OldCartDiamondGoal::~OldCartDiamondGoal() {}

/* An invisible line at the end of the last level. Returns 1 a frame after both brothers have passed it. */
u32 OldCartDiamondGoal::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    struct CartObj *hero;
    s32 count;

    switch (state)
    {
    case GOAL_OFF:
        return 0;

    case GOAL_WATCH_BROS:
        count = 0;
        hero = gOldCartGame->mario;
        if (pos.x - hero->pos.x < 0)
        {
            count = 1;
            hero->state = HERO_STATE_GONE;
        }

        hero = gOldCartGame->luigi;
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

OldCartMarioSign::~OldCartMarioSign()
{
    if (caption != NULL)
    {
        sprite_delete(caption);
        caption = NULL;
    }
}

void OldCartMarioSign::place_sprite(struct Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
    if (caption != NULL)
    {
        caption->x = (-scroll->x + pos.x) >> 8;
        caption->y = (-scroll->y + pos.y) >> 8;
    }
}

OldCartLuigiSign::OldCartLuigiSign(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartLuigiSign::~OldCartLuigiSign() {}

/* The sign on Luigi's track turns when the level ends. */
u32 OldCartLuigiSign::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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

OldCartCheep::OldCartCheep(const struct CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    create_sprite(0);
}

OldCartCheep::~OldCartCheep() {}

OldCartBattery::OldCartBattery(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    home = pos;
    create_sprite(0);
}

OldCartBattery::~OldCartBattery() {}

OldCartLamp::OldCartLamp(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartLamp::~OldCartLamp() {}

u32 OldCartLamp::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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

void OldCartLamp::place_sprite(struct Vec2 *scroll) {}

OldCartFlame::OldCartFlame(const struct CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartFlame::~OldCartFlame() {}

/* A flame runs along the ground. */
u32 OldCartFlame::update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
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

OldCartCounter::~OldCartCounter()
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (digits[i] != NULL)
            sprite_delete(digits[i]);
    }

    sprite_delete(marker);
}

void OldCartCounter::set(s16 value)
{
    if (value < 0)
        this->value = 0;
    else
        this->value = value;
}

s16 OldCartCounter::get()
{
    return value;
}

/* Adds to the diamonds, but not below 0. The digits shake when it gets less, the diamond swings when it gets
 * more. */
void OldCartCounter::add(s16 delta)
{
    if (value + delta < 0)
        value = 0;
    else
        value = value + delta;

    if (delta < 0)
    {
        effectTimer = 100;
        effect = SCORE_EFFECT_SHAKE;
    }
    else if (delta > 0)
    {
        effectTimer = 100;
        effect = SCORE_EFFECT_SWING;
    }
}

void OldCartCounter::stop_effect()
{
    marker->hidden = 1;
    effect = SCORE_EFFECT_NONE;
}

OldCartPopBanner::~OldCartPopBanner()
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartPopBanner::show()
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(parts[i]);
}

OldCartTitle::~OldCartTitle()
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartTitle::show()
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(parts[i]);
}

/* The start of a level: the title comes and goes, and the light closes in on Mario. */
s32 OldCartReadyStep::run(struct OldCartGame *game)
{
    struct OldCartTitle *banner;

    game->update_objects();

    switch (state)
    {
    case READY_START:
        REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
        unused = 0;
        state++;
        /* fall through */

    case READY_SHOW_TITLE:
        banner = game->title;
        banner->show();

        state++;
        /* fall through */

    case READY_TITLE_WAIT:
        if (game->title->update() != BANNER_LEAVING)
            break;

        /* Luigi runs a little slower than Mario. */
        game->mario->start_run();

        /* Luigi runs a little slower than Mario. */
        game->luigi->start_run();

        if (gCartMode.bg2On)
            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;

        bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        if (gCartMode.shade == 3)
            REG_BUF_BG2CNT &= ~BGCNT_PRIORITY_MASK;

        stepX = (gOldCartGame->luigi->pos.x - SCREEN_WIDTH / 2 * ONE_PIXEL) / LIGHT_FRAMES;
        stepY = (gOldCartGame->luigi->pos.y - SCREEN_HEIGHT / 2 * ONE_PIXEL) / LIGHT_FRAMES;
        radius = 126 * ONE_PIXEL;
        shrink = (76 << 8) / LIGHT_FRAMES;
        timer = LIGHT_FRAMES;

        state++;
        /* fall through */

    case READY_LIGHT:
        game->title->update();

        if (--timer > 0)
        {
            game->flags |= CART_FLAG_JUMP_KEYS;
            game->light->set_radius(radius >> 8);
            game->light->build_rows(&game->mario->pos);
            game->light->offset.x += stepX;
            game->light->offset.y += stepY;

            radius -= shrink;
            if (radius <= 50 * ONE_PIXEL)
                radius = 50 * ONE_PIXEL;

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
        if (game->title->update() == BANNER_GONE)
        {
            delete this;

            game->set_step(new (1, "PHAZ", 0) OldCartPlayStep);
        }
        break;
    }

    return 1;
}

/* The level itself: goes on to the next level or to the end of the game. */
s32 OldCartPlayStep::run(struct OldCartGame *game)
{
    s32 result;

    if (state == 0)
    {
        result = game->update_objects();
        if (result == CART_NEXT_LEVEL)
        {
            delete this;
            game->set_step(new (1, "PHAZ", 0) OldCartNextStep(game));
        }
        else if (result == CART_CLEARED)
        {
            delete this;

            game->set_step(new (1, "PHAZ", 0) OldCartEndStep);
        }
    }

    return 1;
}

OldCartEndBanner::~OldCartEndBanner()
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartEndBanner::show()
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (parts[i] != NULL)
            sprite_turn_on(parts[i]);
    }
}

OldCartFinalBanner::~OldCartFinalBanner()
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

OldCartStep::OldCartStep()
{
    state = 0;
}

OldCartNextStep::OldCartNextStep(struct OldCartGame *game)
{
    timer = 0;
    unused = 0;
    bars = 0;
    marioSign = game->find_obj(CART_OBJ_MARIO_SIGN);
    luigiSign = game->find_obj(CART_OBJ_LUIGI_SIGN);
    game->endBanner->show();
}

/* The end of a level: the banner shows, the brothers jump, the signs turn, then the picture closes. Returns 0
 * after the last level. */
s32 OldCartNextStep::run(struct OldCartGame *game)
{
    switch (state)
    {
    case NEXT_BANNER:
        game->flags &= ~CART_FLAG_JUMP_KEYS;
        if (game->endBanner->update() != 2)
            break;

        game->mario->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        game->luigi->update(&game->luigiGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        marioSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        luigiSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        timer = 65;

        state++;
        break;

    case NEXT_CHEER:

        game->mario->move_by_speed(&game->marioGround, game->gravity);
        game->luigi->move_by_speed(&game->luigiGround, game->gravity);
        game->mario->keep_above_ground(&game->marioGround);

        game->luigi->keep_above_ground(&game->luigiGround);

        game->mario->place_sprite(&game->scroll.pos);
        game->luigi->place_sprite(&game->scroll.pos);
        marioSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_FRAME);
        luigiSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_FRAME);
        if (--timer > 0)
            break;

        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars = 0;
        gOldCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case NEXT_CLOSE:
        gOldCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        game->free_level();
        music_stop(0);

        if (++game->level > 4)
        {
            REG_BUF_BLDY = 0;
            delete this;
            return 0;
        }

        delete this;
        game->set_step(new (1, "PHAZ", 0) OldCartSetupStep);

        break;
    }

    return 1;
}

/* The end of the game: the brothers run on out of the screen, or after the last level a banner shows; then
 * the picture closes. Returns 0 when it is black. */
s32 OldCartEndStep::run(struct OldCartGame *game)
{
    s32 marioX;
    s32 luigiX;

    switch (state)
    {
    case END_RUN:
        if (game->level > 3)
        {
            game->mario->sprite->rotation = 0;
            game->luigi->sprite->rotation = 0;
            banner = new (1, "CLEA", 0) OldCartFinalBanner();
            state = END_BANNER;
            break;
        }

        game->mario->move_by_speed(&game->marioGround, game->gravity);
        game->luigi->move_by_speed(&game->luigiGround, game->gravity);
        game->mario->keep_above_ground(&game->marioGround);

        game->luigi->keep_above_ground(&game->luigiGround);

        game->mario->place_sprite(&game->scroll.pos);
        game->luigi->place_sprite(&game->scroll.pos);
        marioX = game->mario->pos.x - game->scroll.pos.x;
        luigiX = game->luigi->pos.x - game->scroll.pos.x;
        if (marioX < (SCREEN_WIDTH + 20) * ONE_PIXEL || luigiX < (SCREEN_WIDTH + 20) * ONE_PIXEL)
            break;

        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        fade = 0;
        gOldCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case END_CLOSE:
        gOldCartLines->barLines = fade >> 8;
        fade += END_BARS_SPEED;
        if (fade <= BARS_CLOSED)
            break;

        timer = 60;
        state++;
        /* fall through */

    case END_BLACK:
        if (--timer > 0)
            break;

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
        }

        delete this;
        return 0;

    case END_BANNER:
        game->update_objects();
        if (banner->update() == 0)
            break;

        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        fade = 0;
        gOldCartLines->barLines = 0;

        hblank_irq_off();

        set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank_bars);

        hblank_irq_on();

        state++;
        break;

    case END_BANNER_CLOSE:
        game->update_objects();
        gOldCartLines->barLines = fade >> 8;

        fade += END_BARS_SPEED;
        if (fade > BARS_CLOSED)
        {
            timer = 60;
            state = END_BLACK;
        }
        break;
    }

    return 1;
}

OldCartReadyStep::OldCartReadyStep()
{
    unused = 0;
    timer = 0;
    radius = 126 * ONE_PIXEL;
    unused2 = 0;
}
