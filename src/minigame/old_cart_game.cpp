/* The earlier mine cart game: its steps, loading a level, the carts and all other objects, and its banners. */

#include "global.h"
#include "minigame/pickup_steps.h"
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
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "minigame/old_cart_objects.h"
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

OldCartLines *gOldCartLines;
OldCartGame *gOldCartGame;

#define SOUND_OLD_CART_BATTERY 0x51

/* Sounds */
#define SOUND_OLD_CART_JUMP 0x2F

#define SOUND_OLD_CART_DIAMOND   0x30
#define SOUND_OLD_CART_LANDING   0x44
#define SOUND_OLD_CART_LEVEL_END 0x59
#define OLD_ANIM_DROPPER_SHADOW  0x20

#include "data/minigame/old_cart_game/gOldCartLevels_refs.inc"

CartLevel gOldCartLevels[] = {
#include "data/minigame/old_cart_game/gOldCartLevels.inc"
};

u8 gSlotTable[] = {
#include "data/minigame/old_cart_game/gSlotTable.inc"
};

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

/* ==========================================================================
 * Interrupts: the light, the water and the bars
 * ========================================================================== */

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
        u16 phase = gOldCartGame->wavePhase;

        for (s32 line = gOldCartLines->waterLine; line < SCREEN_HEIGHT; line++)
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
        /* below the water line: the water colours, and the background waves */
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, sizeof(gOldCartGame->waterPalette));
            REG_BG1HOFS = (gOldCartGame->scroll.pos.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }

        /* the black bars at the top and at the bottom darken the picture */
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
            /* the light: this line's scroll and blend come from the line table */
            REG_BG2HOFS = gOldCartLines->lines[scanline].scrollX;
            REG_BG2VOFS = gOldCartLines->lines[scanline].scrollY;
            REG_BLDALPHA = gOldCartLines->lines[scanline].blend;
            REG_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
        }
    }
}

/* ==========================================================================
 * Touching: whether two boxes overlap
 * ========================================================================== */

/* Whether the boxes of two objects touch */
static u32 old_cart_obj_overlap(CartObj *a, CartObj *b)
{
    s32 aHalfW = a->width >> 1;
    s32 aHalfH = a->height >> 1;
    s32 bHalfW = b->width >> 1;
    s32 bHalfH = b->height >> 1;
    s16 dx, dy;

    if (a->pos.x > b->pos.x)
        dx = (a->pos.x - b->pos.x) >> 8;
    else if (a->pos.x < b->pos.x)
        dx = (b->pos.x - a->pos.x) >> 8;
    else
        dx = 0;

    s16 aTop = (a->pos.y >> 8) - aHalfH;
    s16 bTop = (b->pos.y >> 8) - bHalfH;
    if (aTop > bTop)
        dy = aTop - bTop;
    else if (aTop < bTop)
        dy = bTop - aTop;
    else
        dy = 0;

    if (dx > aHalfW + bHalfW)
        return 0;
    if (dy > aHalfH + bHalfH)
        return 0;

    return 1;
}

OldCartDrawTask::OldCartDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* ==========================================================================
 * The game: its layers, light and palettes
 * ========================================================================== */

/* Makes the game with its three tile layers, its light, its counter and its banners. */
OldCartGame::OldCartGame(u8 prio, const char *tag) : Task(prio, tag)
{
    /* the level and its speeds come from the level table */
    level = gCartMode.level;
    heroSpeed = gOldCartLevels[level].walkSpeed;
    heroSlowSpeed = gOldCartLevels[level].walkSpeed - 100;

    /* the gravity and the jump speed of the brothers */
    startGravity = 18;
    jumpSpeed = 650;
    unused2 = 0;
    unused3 = 0;

    /* nothing is made yet: the objects come later */
    light = NULL;
    unused4 = 0;
    mario = NULL;
    luigi = NULL;
    title = NULL;
    endBanner = NULL;
    flags = 0;

    drawTask = new (HEAP_EWRAM, "OTKD", false) OldCartDrawTask(8, "OTKD");
    drawTask->parent = this;
    gOldCartGame = this;

    /* the picture starts dark: the blend darkens every layer */
    REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = BLDY_BLACK;
    REG_BLDY = REG_BUF_BLDY;

    /* layer 2 is off for now; the others are on */
    REG_DISPCNT = REG_BUF_DISPCNT & ~DISPCNT_BG2_ON;
    REG_BUF_DISPCNT |= DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(30);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(20);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x256;
    REG_BUF_BG3CNT = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(17);

    /* the tiles are unpacked into a buffer, then copied to VRAM */
    const u8 *src = gCartTiles;
    void *buf = new (HEAP_EWRAM, "WORK", false) u8[read_packed_length(src)];
    gRamDecompressRoutine(src, buf);

    CpuFastCopy(buf, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    delete[] buf;
    CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);
    BG_PALETTE(0)[0] = 0;

    for (s32 i = 0; i < 128; i++)
    {
        /* Twice as bright */
        u16 v = BG_PALETTE(0)[i];
        u32 b = BLUE(v) << 1;

        if (b > 31)
            b = 31;

        u32 g = GREEN(v) << 1;
        if (g > 31)
            g = 31;

        u32 r = RED(v) << 1;
        if (r > 31)
            r = 31;
        BG_PALETTE(0)[i] = r | (g << 5) | (b << 10);
    }

    /* the darkness map goes to BG 18, and the palettes are marked for upload */
    CpuFastCopy(gCartDarknessMap, BG_MAP(18), 2 * BG_MAP_SIZE);
    gSys.bgPalDirty |= 0xFF;

    /* the water's palette: blue is stronger, red and green are darker */
    for (s32 j = 0; j < 64; j++)
    {
        const u16 *c = &gCartPalette[j];
        u16 b = (*c & 0xFC00) << 1;
        u16 g = (*c & 0x3E0) >> 1;
        u16 r = (*c & 0x1F) >> 1;

        waterPalette[j] = (b & 0xFC00) | (g & 0x3E0) | (r & 0x1F);
    }

    /* the light, the counter and the line table for the interrupts */
    light = new (HEAP_IWRAM, "LIGH", false) OldCartLight();
    gSys.oamSwap = 1;
    counter = new (HEAP_EWRAM, "SCOR", false) OldCartCounter();
    gOldCartLines = heap_alloc_block(HEAP_EWRAM, sizeof(OldCartLines), "HBWK");
    step = new (HEAP_EWRAM, "phaz", false) OldCartSetupStep;

    /* every line of the picture starts with no scroll and no blend */
    for (s32 k = 0; k < SCREEN_HEIGHT; k++)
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

    const CartSpawn *spawn = gOldCartLevels[level].spawns;

    /* the objects come from the spawn list, up to the first empty entry */
    for (i = 0; i < CART_OBJS && (spawn->x != 0 || spawn->y != 0); i++)
    {
        objects[i] = create_obj(spawn);
        spawn++;
    }

    for (; i < CART_OBJS; i++)
        objects[i] = NULL;

    /* the first two objects are the brothers */
    mario = (OldCartHero *)objects[0];
    luigi = (OldCartHero *)objects[1];

    marioGround.init_packed(gOldCartLevels[level].marioMap, gOldCartLevels[level].width * 32, 32, 0, 0,
                            VRAM + 20 * BG_MAP_SIZE, gOldCartLevels[level].marioSurfaces);
    luigiGround.init_packed(gOldCartLevels[level].luigiMap, gOldCartLevels[level].width * 32, 32, 0, 0,
                            VRAM + 17 * BG_MAP_SIZE, gOldCartLevels[level].luigiSurfaces);
    back.init_packed(gOldCartLevels[level].mapBack, 96, 32, 0, 0, VRAM + 30 * BG_MAP_SIZE, NULL);

    title = new (HEAP_EWRAM, "STOB", false) OldCartTitle();
    endBanner = new (HEAP_EWRAM, "GOAL", false) OldCartEndBanner();
    window = NULL;

    /* the second background is off from level 4 on */
    if (level >= 4)
        gCartMode.bg2On = 0;
}

/* ==========================================================================
 * Freeing a level, and one frame of its objects
 * ========================================================================== */

/* Deletes the objects of the level, the title, the end banner and the window, and frees the ground
 * buffers. */
void OldCartGame::free_level()
{
    CartObj *obj;
    s32 i;

    /* every object is deleted and its slot cleared */
    for (i = 0; i < CART_OBJS; i++)
    {
        obj = objects[i];
        delete obj;
        objects[i] = NULL;
    }

    /* the title and the end banner are removed if they are still there */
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

    /* the ground and background buffers are freed */
    marioGround.free_buffers();
    luigiGround.free_buffers();
    back.free_buffers();
}

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move, and
 * what touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 OldCartGame::update_objects()
{
    s32 result = CART_PLAYING;
    Vec2 oldScroll = scroll.pos;
    s32 dx = mario->pos.x - luigi->pos.x;

    /* Luigi drifts towards Mario: he speeds up a little when behind, and slows down when ahead */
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

    /* the camera follows the brothers */
    center_camera();
    OldCartHero **hero = &mario;
    u32 flags;
    u32 lightMoves;

    /* Mario moves first, with the frame message */
    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
    flags = this->flags;

    /* the light moves only while the jump keys are active */
    lightMoves = CART_FLAG_JUMP_KEYS;
    lightMoves &= flags;
    if (lightMoves)
    {
        Vec2 pos;

        /* the light moves as the level says */
        light->update(gCartMode.lightMoves);

        /* Mario aims the light with his picture, unless he is hurt */
        if (!((*hero)->heroFlags & HERO_FLAG_HURT))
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

        /* the light follows Mario, in screen coordinates */
        pos = mario->pos;
        pos.x -= scroll.pos.x;
        pos.y -= scroll.pos.y;
        light->follow_mario(&pos);
    }

    /* the brothers stay above the ground */
    mario->keep_above_ground(&marioGround);
    luigi->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
    luigi->keep_above_ground(&luigiGround);

    /* objects 0 and 1 are the brothers; the others are the objects */
    for (s32 i = 2; i < CART_OBJS; i++)
    {
        CartObj *obj = objects[i];
        bool inView;

        if (obj == NULL)
            continue;

        /* an object is in view when it is on the screen, with a margin of 32 pixels */
        if (obj->pos.x >= scroll.pos.x - 32 * ONE_PIXEL &&
            obj->pos.x <= scroll.pos.x + (SCREEN_WIDTH + 32) * ONE_PIXEL)
            inView = true;
        else
            inView = false;

        if (inView)
        {
            /* an object coming into view is told it has entered */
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

        /* each kind of object has its own update */
        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (obj->is_near())
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);

            break;

        case CART_OBJ_POLE:
            /* the pole drifts with the scrolling of the picture */
            if (obj->variant == 1)
                ((OldCartPole *)obj)->drift = (scroll.pos.x - oldScroll.x) * 3;
            else
                ((OldCartPole *)obj)->drift = (scroll.pos.x - oldScroll.x) * 3 / 2;

            obj->update(NULL, 0, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_MARIO_DROPPER:
            if (obj->is_near())
            {
                OldCartHero **hero = &mario;

                /* the dropper hurts Mario when they touch */
                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);

                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }

            break;

        case CART_OBJ_LUIGI_DROPPER:
            if (obj->is_near())
            {
                OldCartHero **hero = &luigi;

                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&luigiGround, gravity, &scroll.pos, CART_MSG_HURT);

                obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }

            break;

        case CART_OBJ_GROUND_BAT:
            if (obj->is_near())
            {
                /* a bat that touches Mario hurts him */
                if (old_cart_obj_overlap(objects[i], mario))
                    mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);

                /* a bat that is gone is removed */
                if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
                {
                    CartObj *obj = objects[i];

                    delete obj;
                    objects[i] = NULL;
                }
            }

            break;

        case CART_OBJ_HOMING_BAT:
            /* a bat in the light is told it is lit */
            if (light->hits(&obj->pos, &mario->pos))
                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_LIT);
            if (old_cart_obj_overlap(objects[i], mario))
                mario->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);

            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_DIAMOND:
        case CART_OBJ_LATE_DIAMOND:
            /* a diamond is only worked on while it is near the screen */
            if (obj->is_near())
            {
                /* the variant decides whose track the diamond is on */
                if (obj->variant == 1)
                {
                    if (obj->update(&luigiGround, gravity, &scroll.pos, CART_MSG_FRAME))
                    {
                        CartObj *obj = objects[i];

                        delete obj;
                        objects[i] = NULL;
                    }
                }
                else if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
                {
                    CartObj *obj = objects[i];

                    delete obj;
                    objects[i] = NULL;
                }
            }

            break;

        case CART_OBJ_DIAMOND_GOAL:
            /* the goal at the end of the last level: the brothers are gone and the level is cleared */
            if (obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME))
            {
                CartObj *obj = objects[i];

                delete obj;
                objects[i] = NULL;
                mario->state = HERO_STATE_GONE;
                luigi->state = HERO_STATE_GONE;
                result = CART_CLEARED;
            }

            break;

        case CART_OBJ_MARIO_SIGN:
            /* when Mario's sign is done, the next level begins */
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
                OldCartHero **hero = &mario;

                /* a Cheep Cheep that touches Mario hurts him */
                if (old_cart_obj_overlap(obj, *hero))
                    (*hero)->update(&marioGround, gravity, &scroll.pos, CART_MSG_HURT);

                obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            }

            break;

        case CART_OBJ_LAMP:
            obj->update(&marioGround, gravity, &scroll.pos, CART_MSG_FRAME);
            break;

        case CART_OBJ_BATTERY:
            /* a battery that Mario touches makes the light bigger, and is taken */
            if (old_cart_obj_overlap(obj, mario))
            {
                play_sound(SOUND_OLD_CART_BATTERY, -1);
                light->grow_to(0x100 * 256);
                CartObj *obj = objects[i];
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

    /* after the updates, every object is placed on the screen */
    for (s32 j = 0; j < CART_OBJS; j++)
    {
        CartObj *obj = objects[j];

        if (obj != NULL)
            obj->place_sprite(&scroll.pos);
    }

    /* the diamond counter is updated */
    counter->update();

    /* the result of this frame: the next level, the level cleared, or still playing */
    if (result == CART_NEXT_LEVEL)
        return CART_NEXT_LEVEL;
    if (result == CART_CLEARED)
        return CART_CLEARED;

    return CART_PLAYING;
}

/* ==========================================================================
 * The steps, the camera and the object list
 * ========================================================================== */

/* Has DMA3 copy the light's lines for the interrupts, then runs the current step. The last step returns 0,
 * that ends the game. */
void OldCartGame::run()
{
    DmaCopy32(3, light, gOldCartLines->lines, sizeof(gOldCartLines->lines));
    if (step->run(this) == 0)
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

CartObj *OldCartGame::spawn(const CartSpawn *spawn)
{
    s32 slot = find_free_slot();

    return objects[slot] = create_obj(spawn);
}

CartObj *OldCartGame::find_obj(s32 kind)
{
    for (s32 i = 0; i < CART_OBJS; i++)
    {
        if (objects[i] != NULL && objects[i]->kind == kind)
            return objects[i];
    }

    return NULL;
}

void OldCartGame::set_step(OldCartStep *step)
{
    this->step = step;
}

/* ==========================================================================
 * Making the objects of a level
 * ========================================================================== */

/* Makes the object of a spawn entry, or returns NULL for a kind that is not known. */
CartObj *OldCartGame::create_obj(const CartSpawn *spawn)
{
    CartObj *obj;

    /* each kind of object is made from its own class */
    switch (spawn->kind)
    {
    case CART_OBJ_MARIO:
        obj = new (HEAP_EWRAM, "MARI", false) OldCartHero(spawn, 0);

        /* the brother gets the created message at once */
        obj->update(0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_LUIGI:
        obj = new (HEAP_EWRAM, "LUIG", false) OldCartHero(spawn, 0);
        obj->update(0, 0, 0, CART_MSG_CREATED);
        return obj;

    case CART_OBJ_BOO:
        obj = new (HEAP_EWRAM, "TELE", false) OldCartBoo(spawn, 0);
        return obj;

    case CART_OBJ_POLE:
        obj = new (HEAP_EWRAM, "POLE", false) OldCartPole(spawn, 0);
        ((OldCartPole *)obj)->create_sprite();
        return obj;

    case CART_OBJ_MARIO_DROPPER:
        obj = new (HEAP_EWRAM, "DSNA", false) OldCartMarioDropper(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_DROPPER:
        obj = new (HEAP_EWRAM, "DSNB", false) OldCartLuigiDropper(spawn, 0);
        return obj;

    case CART_OBJ_GROUND_BAT:
        obj = new (HEAP_EWRAM, "KOUM", false) OldCartGroundBat(spawn, 0);
        return obj;

    case CART_OBJ_HOMING_BAT:
        obj = new (HEAP_EWRAM, "KOUB", false) OldCartHomingBat(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND:
        obj = new (HEAP_EWRAM, "COIN", false) OldCartDiamond(spawn, 0);
        return obj;

    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = new (HEAP_EWRAM, "COIN", false) OldCartLateDiamond(spawn, 0);
        return obj;

    case CART_OBJ_DIAMOND_GOAL:
        obj = new (HEAP_EWRAM, "CGOA", false) OldCartDiamondGoal(spawn, 0);
        return obj;

    case CART_OBJ_MARIO_SIGN:
        obj = new (HEAP_EWRAM, "JUMP", false) OldCartMarioSign(spawn, 0);
        return obj;

    case CART_OBJ_LUIGI_SIGN:
        obj = new (HEAP_EWRAM, "JUMB", false) OldCartLuigiSign(spawn, 0);
        return obj;

    case CART_OBJ_CHEEP:
        obj = new (HEAP_EWRAM, "PUKU", false) OldCartCheep(spawn, 0);
        return obj;

    case CART_OBJ_BATTERY:
        obj = new (HEAP_EWRAM, "DENC", false) OldCartBattery(spawn, 0);
        return obj;

    case CART_OBJ_LAMP:
        obj = new (HEAP_EWRAM, "LAMP", false) OldCartLamp(spawn, 0);
        return obj;

    case CART_OBJ_FLAME:
        obj = new (HEAP_EWRAM, "FLAM", false) OldCartFlame(spawn, 0);
        return obj;

    default:
        return NULL;
    }
}

void OldCartGame::next_level()
{
    set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartNextStep(this));
    endBanner->show();
}

/* ==========================================================================
 * Drawing the frame
 * ========================================================================== */

/* Draws a frame: the sprites, the scrolled layers and, in a level with water, the waves below its surface. */
void OldCartDrawTask::run()
{
    OldCartGame *game = (OldCartGame *)parent;

    sprites_step_anims();
    sprites_draw();
    u16 *oamCur = gSys.oamCur;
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

/* ==========================================================================
 * The brothers: moving on the ground and in the air
 * ========================================================================== */

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 150 frames. */
u32 OldCartHero::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
        show_sprite();
        break;

    case 2:
        break;

    case CART_MSG_HURT:
        if (!(heroFlags & HERO_FLAG_HURT))
        {
            heroFlags |= HERO_FLAG_HURT;
            hurtTimer = 150;
            gOldCartGame->counter->add(-3);
            savedAnim = get_sprite()->anim;

            /* Mario and Luigi have their own hurt animation */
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
        /* Mario plays a random sound when the level ends */
        if (kind == CART_OBJ_MARIO)
            play_sound(gSlotTable[rand_below(36, mt19937_next())], -1);

        /* the brother jumps up at the end of the level */
        speedY = -1000;
        state = HERO_STATE_GROUND;
        break;

    default:
        return move(ground, gravity, scroll);
    }

    return 0;
}

OldCartHero::OldCartHero(const CartSpawn *spawn, u16 flags) : CartObj(spawn)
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
u32 OldCartHero::move(TileRing *ground, s16 gravity, Vec2 *scroll)
{
    switch (state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;

    case HERO_STATE_GROUND:
        /* on the ground: a press of A makes Mario jump, B makes Luigi jump */
        if (kind == CART_OBJ_MARIO)
        {
            if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
                heroFlags |= HERO_FLAG_JUMP_HELD;
            else
                heroFlags &= ~HERO_FLAG_JUMP_HELD;
        }
        else if (kind == CART_OBJ_LUIGI)
        {
            if (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON)
                heroFlags |= HERO_FLAG_JUMP_HELD;
            else
                heroFlags &= ~HERO_FLAG_JUMP_HELD;
        }

        /* a jump starts: the sound plays and the brother goes up */
        if (heroFlags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_OLD_CART_JUMP, -1);
            speedY = -gOldCartGame->jumpSpeed;
            state = HERO_STATE_AIR;
        }
        else if (pos.y >= this->floorY)
        {
            s32 angle;

            /* on the ground, the sprite tilts with the slope under the brother */
            if (kind == CART_OBJ_MARIO)
                angle = -ground->ground_angle(pos.x - 8 * ONE_PIXEL, pos.x + 8 * ONE_PIXEL);
            else if (kind == CART_OBJ_LUIGI)
                angle = -ground->ground_angle(pos.x - 4 * ONE_PIXEL, pos.x + 4 * ONE_PIXEL);

            get_sprite()->rotation = angle << 8;
        }

        break;

    case HERO_STATE_AIR:
        /* landing on the ground */
        if (pos.y >= this->floorY)
        {
            heroFlags &= ~HERO_FLAG_JUMP_HELD;

            /* Mario's landing makes the light wobble */
            if (kind == CART_OBJ_MARIO)
                gOldCartGame->light->start_wobble(speedY);

            /* a slope that is too steep: the brother slides */
            s32 slope = ground->ground_angle(pos.x - 8 * ONE_PIXEL, pos.x + 8 * ONE_PIXEL);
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
        /* a brother sliding far down falls out of the picture */
        if ((pos.y >> 8) >= 256)
        {
            state = HERO_STATE_FELL;
            speedY = 0;
        }

        /* while sliding, he does not move by himself */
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
        /* past the sign: upright and standing still */
        get_sprite()->rotation = 0;
        speedX = 0;
        s32 floorY = this->floorY;
        clamp_y(floorY);
        break;
    }
    }

    /* the speed moves the brother */
    move_by_speed(ground, gravity);

    /* a hurt brother blinks until the hurt time is over */
    if (get_sprite() != NULL && (heroFlags & HERO_FLAG_HURT))
    {
        /* his child object goes on too */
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

        /* the hurt time counts down */
        s32 timer = --hurtTimer;
        if (timer < 0)
        {
            heroFlags &= ~HERO_FLAG_HURT;
            get_sprite()->hidden = 0;
        }
        else if (timer < 130)
        {
            /* the last 130 frames: he blinks */
            set_anim(savedAnim);

            if (hurtTimer & 8)
                get_sprite()->hidden = 0;
            else
                get_sprite()->hidden = 1;
        }
    }

    return 0;
}

void OldCartHero::move_by_speed(TileRing *unused, s32 extraY)
{
    CartObj::move_by_speed(extraY);
}

void OldCartHero::keep_above_ground(TileRing *ground)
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

void OldCartHero::put_on_ground(TileRing *ground)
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

/* ==========================================================================
 * Droppers that fall on the brothers
 * ========================================================================== */

OldCartMarioDropper::OldCartMarioDropper(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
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
static void cart_obj_fall(CartObj *obj, s16 gravity)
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
u32 OldCartMarioDropper::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        /* entering: the dropper and its shadow are shown, and it is armed */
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
        /* the ground under the dropper: it falls until there */
        groundY = ground->ground_y(pos.x) * ONE_PIXEL;

        switch (state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            /* when Mario comes within 130 pixels, the dropper starts to shake */
            if (pos.x - gOldCartGame->mario->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
                break;
            }

            /* until then its shadow shows where it will land */
            shadow->hidden = 0;
            shadow->depth = 10;
            shadow->prio0 = get_sprite()->prio0 - 1;
            break;

        case DROP_STATE_SHAKING:
            /* it shakes for 15 frames, then it falls */
            if (--timer > 0)
                break;

            set_anim(CART_ANIM_DROPPER_FALL);
            cart_obj_fall(this, gravity);

            /* the dropper lands: the shadow goes off, the sound plays */
            if (pos.y > groundY)
            {
                shadow->hidden = 1;
                play_sound(SOUND_OLD_CART_LANDING, -1);
                get_sprite()->prio0 = priority - 1;
                get_sprite()->prio1 = priority - 1;
                get_sprite()->prio2 = priority - 1;

                /* dust shows, and the light wobbles */
                dust->hidden = 0;
                gOldCartGame->light->start_wobble(speedY);
                timer = 20;
                state = DROP_STATE_LANDED;
            }

            break;

        case DROP_STATE_LANDED:
            /* the dust goes away after 20 frames */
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

void OldCartMarioDropper::place_sprite(Vec2 *scroll)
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

OldCartLuigiDropper::OldCartLuigiDropper(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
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
u32 OldCartLuigiDropper::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
            /* when Luigi comes within 130 pixels, it shakes */
            if (pos.x - gOldCartGame->luigi->pos.x < 130 * ONE_PIXEL)
            {
                timer = 15;
                set_anim(CART_ANIM_DROPPER_SHAKE);
                state = DROP_STATE_SHAKING;
            }
            else
            {
                /* until then its shadow shows where it will land */
                shadow->hidden = 0;
            }

            break;

        case DROP_STATE_SHAKING:
            if (--timer > 0)
                break;

            /* it falls with its falling animation */
            set_anim(CART_ANIM_DROPPER_FALL);
            cart_obj_fall(this, gravity);

            /* the landing: dust shows for 20 frames */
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

/* ==========================================================================
 * Bats: hanging, swooping and homing in
 * ========================================================================== */

/* It hangs and swings until Mario is near, then falls to the ground and glides at him. The light drives it
 * away. Returns 1 when it is gone. */
u32 OldCartGroundBat::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
        /* a bat that is gone does nothing */
        if (state == OLD_GROUND_BAT_GONE)
            break;

        /* hanging: it swings until Mario is near, then it lets go */
        if (state == OLD_GROUND_BAT_HANG)
        {
            /* the swing: the sprite turns with a cosine */
            phase += 4;
            get_sprite()->rotation = (gCosineTable[phase & 0xFF] / 512) << 8;

            /* the variant 1 bat lets go from 180 pixels away */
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
            /* knocked off: it sways while it falls */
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
            /* in the light it is driven away from Mario; otherwise it flies down */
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

                /* near the ground it turns to glide at Mario */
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

            /* it bobs up and down as it flies */
            phase += 4;
            pos.y += (gCosineTable[phase & 0xFF] / 64) >> 1;
        }
        else if (state == OLD_GROUND_BAT_GLIDE)
        {
            /* gliding: the light drives it away; otherwise it glides and bobs on */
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
            /* it is put above the screen and reports that it is gone */
            pos.y = -100;
            return 1;
        }

        break;
    }

    return 0;
}

/* It hangs and swings until Mario is near, then keeps turning towards him as it flies. The light drives it
 * away. Returns 1 when it is gone. */
u32 OldCartHomingBat::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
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
            pos.x += speedX;
            pos.y += speedY;
            phase += 2;
            s32 bobY = pos.y + ((gCosineTable[phase & 0xFF] / 64) >> 1);
            pos.y = bobY;

            /* turn towards a point 32 px below Mario, both angles wrapped to -127..127 */
            s32 dx = gOldCartGame->mario->pos.x - pos.x;

            bobY += 32 * ONE_PIXEL;
            s32 angle = atan2_angle(dx, gOldCartGame->mario->pos.y - bobY);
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

/* ==========================================================================
 * Diamonds that the brothers collect
 * ========================================================================== */

/* A diamond waits for the brother of its colour, who takes it by touching it. */
u32 OldCartDiamond::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
        /* collected: it jumps up and falls, then it is gone */
        cart_obj_fall(this, gravity);

        /* when it is back on the ground, it is done */
        if (speedYBytes[1] == 0)
        {
            state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }

        return CART_OBJ_KEEP;

    case PICKUP_WAITING:
        /* Mario takes a variant 0 diamond, Luigi a variant 1 one, by touching it */
        if (variant == 0)
        {
            if (old_cart_obj_overlap(this, gOldCartGame->mario))
            {
                /* a sound, and the counter goes up by one */
                play_sound(SOUND_OLD_CART_DIAMOND, -1);
                gOldCartGame->counter->add(1);
                speedY = PICKUP_JUMP_SPEED;
                speedX = gOldCartGame->mario->speedX;

                /* the diamond starts where the brother is */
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
        /* leaving: it falls out of the picture */
        cart_obj_fall(this, gravity);
        if (pos.y > 256 * ONE_PIXEL)
            return CART_OBJ_DONE;

        return CART_OBJ_KEEP;

    case PICKUP_LANDING:
        cart_obj_fall(this, gravity);

        /* when it reaches the ground, it lands and waits again */
        if (pos.y > ground->ground_y(pos.x) * ONE_PIXEL)
        {
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            state = PICKUP_WAITING;
        }

        return CART_OBJ_KEEP;
    }

    return CART_OBJ_KEEP;
}

/* ==========================================================================
 * Diamonds that exist only near the screen
 * ========================================================================== */

/* The same with a sprite that exists only near the screen. */
u32 OldCartLateDiamond::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        /* its sprite is only made while it is near the screen */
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

        if (speedYBytes[1] == 0)
        {
            state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }

        return CART_OBJ_KEEP;

    case PICKUP_WAITING:
        /* Mario or Luigi takes it by touching it, as in the diamond */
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
        /* leaving: it falls out of the picture */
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

/* ==========================================================================
 * The Boo that chases Mario
 * ========================================================================== */

OldCartBoo::OldCartBoo(const CartSpawn *spawn, u16 param) : CartObj(spawn)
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
u32 OldCartBoo::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
        /* the Boo puffs into a cloud, then it is gone */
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
        /* falling: it falls with gravity */
        pos.y += speedY;
        s32 accel = gravity + accelY;
        speedY += accel;
        accelY = 0;
        break;
    }

    case BOO_IN_LIGHT:
        /* the light has left it: it chases Mario again */
        if (!gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
        {
            set_anim(BOO_ANIM_CHASE);
            state = BOO_CHASE;
            return 0;
        }

        lightTimer += 1;

        /* after half a second in the light, it shrinks */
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

        /* while it is in the light, it shakes from side to side */
        shake = 4 - shake;
        pos.x += (shake - 2) * ONE_PIXEL;
        return 0;

    case BOO_CHASE:
    {
        s32 heightOffset = 32 * ONE_PIXEL;

        /* the light on the Boo starts the timer; it is lit */
        if (gOldCartGame->light->hits(&pos, &gOldCartGame->mario->pos))
        {
            lightTimer = 0;
            set_anim(BOO_ANIM_LIT);
            state = BOO_IN_LIGHT;
            return 0;
        }

        /* the Boo hurts Mario when they touch */
        if (old_cart_obj_overlap(this, gOldCartGame->mario))
            gOldCartGame->mario->update(ground, gravity, scroll, CART_MSG_HURT);

        /* at full size the Boo moves towards Mario */
        if (sprite->scaleX >= 0x100)
        {
            /* full size: move half a pixel a frame towards Mario */
            sprite->scaleX = 0x100;
            sprite->scaleY = 0x100;

            s32 dx = gOldCartGame->mario->pos.x - pos.x;
            s32 dy = gOldCartGame->mario->pos.y - (pos.y + heightOffset);
            s32 dist = gSqrt(dx * dx + dy * dy);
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

        /* it faces the way it moves */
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
OldCartMarioSign::OldCartMarioSign(const CartSpawn *spawn, u16 param) : CartObj(spawn)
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

    Sprite *sprite;
    sprite = get_sprite();
    caption->prio0 = sprite->prio0;
    sprite = get_sprite();
    caption->prio1 = sprite->prio1;

    sprite = get_sprite();
    caption->prio2 = sprite->prio2;
    sprite = get_sprite();
    caption->prio3 = sprite->prio3;
}

/* ==========================================================================
 * The signs, the Cheep Cheep and the battery
 * ========================================================================== */

/* Stops each brother who is past it once they have enough diamonds. Returns CART_OBJ_DONE when both have
 * stopped. */
u32 OldCartMarioSign::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    CartObj *bro;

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
        /* the level ends: the sign's sound plays and it goes to its level end state */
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

            /* Mario is past the sign and there are enough diamonds: he stops */
            if (gOldCartGame->mario->pos.x > pos.x &&
                gOldCartGame->counter->get() >= gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->mario->speedX = 0;

                /* Mario stands on the ground: he counts as past the sign */
                bro = gOldCartGame->mario;
                if (bro->pos.y >= gOldCartGame->marioGround.ground_y(bro->pos.x) * ONE_PIXEL)
                {
                    value++;
                    gOldCartGame->mario->update(NULL, 0, NULL, CART_MSG_PAST_SIGN);
                }
            }

            /* the same for Luigi */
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

            /* both are past the sign: the sign waits for them to stop */
            if (value > 1)
                state = SIGN_WAIT_BROS;

            /* the sign sits on the ground */
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            break;

        case SIGN_WAIT_BROS:
            /* when both have stopped, the sign is done */
            if (gOldCartGame->mario->state == HERO_STATE_PAST_SIGN &&
                gOldCartGame->luigi->state == HERO_STATE_PAST_SIGN)
            {
                return CART_OBJ_DONE;
            }

            break;

        case SIGN_LEVEL_END:
            /* at the end of the level the sign shows its done picture */
            set_anim(SIGN_ANIM_DONE);
            get_sprite()->endMode = ANIM_HOLD_LAST;
            break;
        }

        break;
    }

    return CART_OBJ_KEEP;
}

/* Update of the Cheep Cheep: it sways in the water until Mario is near, then leaps out. */
u32 OldCartCheep::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
            /* it sways from side to side in the water */
            pos.x += speedX;
            speedX = gCosineTable[accelX & 0xFF] / 64 * 2 / 3;
            accelX = (accelX + 1) & 0xFF;

            if (speedX > 0)
                get_sprite()->flipX = 1;
            else
                get_sprite()->flipX = 0;

            /* when Mario comes near, it leaps out of the water */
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
            /* leaping: gravity pulls it down */
            cart_obj_fall(this, gravity);

            /* when it falls, it is drawn in front */
            if (speedY > 0)
            {
                get_sprite()->prio0 = 2;
                get_sprite()->prio1 = 2;
                get_sprite()->prio2 = 2;
                get_sprite()->prio3 = 2;
            }

            /* it faces Mario */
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
u32 OldCartBattery::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
        /* hopping: it falls with gravity */
        if (state == BATTERY_HOP)
        {
            cart_obj_fall(this, gravity);

            /* below its home: it is put back there and hops again */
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

/* ==========================================================================
 * The diamond counter
 * ========================================================================== */

/* Makes the diamond counter: three digit sprites, and a diamond sprite that swings beside them. */
OldCartCounter::OldCartCounter()
{
    value = 0;

    /* the digits start empty */
    for (s32 i = 3; i > 0; i--)
        digits[i - 1] = NULL;

    /* no effect is running */
    effect = SCORE_EFFECT_NONE;
    effectTimer = 0;
    shake = 0;
    swingPhase = 0;

    /* the marker swings around this point */
    markerX = 232 * ONE_PIXEL;
    markerY = 20 * ONE_PIXEL;

    /* three digits, at the top right of the screen */
    for (s32 i = 0; i < 3; i++)
    {
        digits[i] = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
        sprite_set_anim(digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_turn_on(digits[i]);
        digits[i]->x = 216 + i * 8;
        digits[i]->y = 16;
    }

    /* the marker is a diamond, kept off the screen */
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
    s16 digit = value / 100;

    /* each digit shows its own number: the hundreds, the tens and the units */
    if (digit != digits[0]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[0], digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    digit = value / 10;
    if (digit != digits[1]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[1], digit % 10 + SCORE_DIGIT_RECORD, 0, NULL, 0);

    digit = value % 10;
    if (digit != digits[2]->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(digits[2], digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    /* the effect: a shake or a swing, as add() set it */
    switch (effect)
    {
    case SCORE_EFFECT_NONE:
        break;

    case SCORE_EFFECT_SHAKE:
        /* the digits shake for a while */
        if (--effectTimer == 0)
        {
            effect = SCORE_EFFECT_NONE;
        }
        else
        {
            marker->x = SPRITE_OFFSCREEN;
            marker->y = SPRITE_OFFSCREEN;

            /* the digits move to left and right by turns */
            shake = 4 - shake;
            for (i = 0; i < 3; i++)
                digits[i]->x += shake - 2;
        }

        break;

    case SCORE_EFFECT_SWING:
        /* the swing is over: the marker goes away */
        if (--effectTimer == 0)
        {
            marker->x = SPRITE_OFFSCREEN;
            marker->y = SPRITE_OFFSCREEN;
            effect = SCORE_EFFECT_NONE;
        }
        else
        {
            /* the marker swings left and right along a cosine */
            swingPhase++;
            i = markerX;
            i += gCosineTable[swingPhase & 0xFF] / 64 * 8;
            marker->x = i >> 8;
            marker->y = markerY >> 8;
        }

        break;
    }
}

/* ==========================================================================
 * Banners: the pop banner, the title, the end banner
 * ========================================================================== */

OldCartPopBanner::OldCartPopBanner()
{
    for (s32 i = 0; i < 5; i++)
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

/* One frame of the pop banner: its five parts grow one after the other, then it is gone. Returns
 * BANNER_BUSY while it runs. */
s32 OldCartPopBanner::update()
{
    /* when the time is over, all five parts are turned off */
    if (--timer < 0)
    {
        for (s32 i = 0; i < 5; i++)
            sprite_turn_off(parts[i]);

        return BANNER_GONE;
    }

    /* each part waits for its delay, then grows */
    for (s32 i = 0; i < 5; i++)
    {
        /* once its delay is over, the part swings open until it is shown */
        if (--delay[i] <= 0 && shown[i] == 0)
        {
            phase[i] += 4;
            s16 width = gCosineTable[phase[i] & 0xFF] / 64;
            width = width != 0 ? width : 10;
            parts[i]->scaleX = width;

            /* a part at full width is shown at full size */
            if (phase[i] > 256)
            {
                shown[i] = 1;
                parts[i]->scaleX = 0x100;
            }
        }
    }

    return BANNER_BUSY;
}

OldCartTitle::OldCartTitle()
{
    accel = 30;
    x = -32 * ONE_PIXEL;
    y = 60 * ONE_PIXEL;
    speed = gSqrt(accel * (SCREEN_WIDTH * ONE_PIXEL));
    speedY = 0;

    for (s32 i = 0; i < 5; i++)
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
    switch (state)
    {
    case TITLE_SLIDE_IN:
        /* the title slides in, each frame a little slower */
        speed -= accel;
        x += speed;
        for (s32 i = 0; i < 5; i++)
            parts[i]->x = (x >> 8) + i * 16;

        /* when it stops, it waits */
        if (speed < 0)
        {
            timer = 0;
            state = TITLE_HOLD;
        }

        return BANNER_BUSY;

    case TITLE_HOLD:
        /* it stands still for a second */
        if (++timer >= 60)
        {
            timer = 0;
            state = TITLE_SLIDE_OUT;
            return BANNER_LEAVING;
        }

        return BANNER_BUSY;

    case TITLE_SLIDE_OUT:
        /* now it slides out, faster and faster */
        speed += accel;
        x += speed;
        for (s32 i = 0; i < 5; i++)
            parts[i]->x = (x >> 8) + i * 16;

        /* off the right edge, the parts are turned off */
        if (x >= SCREEN_WIDTH * ONE_PIXEL)
        {
            for (s32 i = 0; i < 5; i++)
                sprite_turn_off(parts[i]);

            return BANNER_GONE;
        }

        return BANNER_BUSY;
    }

    return BANNER_BUSY;
}

OldCartEndBanner::OldCartEndBanner()
{
    for (s32 i = 0; i < 9; i++)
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
    s16 left = --timer;

    if (left < 800)
        return 2;
    if (left > 950)
        return 1;

    for (s32 i = 0; i < 9; i++)
    {
        if (--delay[i] <= 0 && shown[i] == 0)
        {
            phase[i] += 4;
            s16 width = gCosineTable[phase[i] & 0xFF] / 64;
            width = width != 0 ? width : 10;
            parts[i]->scaleX = width;

            if (phase[i] > 256)
            {
                shown[i] = 1;
                parts[i]->scaleX = 0x100;
            }
        }
    }

    return 0;
}

OldCartFinalBanner::OldCartFinalBanner()
{
    for (s32 i = 0; i < 5; i++)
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
    switch (state)
    {
    case SPIN_WAIT:
        /* a short wait, then the turn starts and runs for 200 frames */
        if (--timer <= 0)
        {
            timer = 200;
            state++;
        }

        break;

    case SPIN_TURN:
        for (s32 i = 0; i < 5; i++)
        {
            if (--delay[i] <= 0 && shown[i] == 0)
            {
                phase[i] += 4;

                /* the width follows a cosine, so each part looks as if it turns */
                s16 width = gCosineTable[phase[i] & 0xFF] / 64;
                width = width != 0 ? width : 10;
                parts[i]->scaleX = width;

                if (phase[i] > 256)
                {
                    shown[i] = 1;
                    parts[i]->scaleX = 0x100;
                }
            }
        }

        /* the turn is over: the banner has been shown long enough */
        if (--timer <= 0)
            return 1;

        break;
    }

    return 0;
}

/* ==========================================================================
 * Setting up a level's brothers and light
 * ========================================================================== */

/* Loads the level and puts the brothers on their tracks, with the light as big as it gets. */
s32 OldCartSetupStep::run(OldCartGame *game)
{
    Vec2 ref;
    Vec2 pos;

    game->load_level();
    gSys.palMask = -1;
    game->mario->put_on_ground(&game->marioGround);
    game->luigi->put_on_ground(&game->luigiGround);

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
    game->set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartReadyStep);
    return 1;
}

/* ==========================================================================
 * Sprites and moves of the droppers and bats
 * ========================================================================== */

void OldCartLuigiDropper::create_sprite()
{
    CartObj::create_sprite(0);
    get_sprite()->scaleX = 0xC0;
    get_sprite()->scaleY = 0xC0;
}

void OldCartLuigiDropper::place_sprite(Vec2 *scroll)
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

OldCartGroundBat::OldCartGroundBat(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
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

OldCartHomingBat::OldCartHomingBat(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    timer = 0;
    phase = 0;
    state = HOMING_BAT_WAIT;
    create_sprite(0);
}

OldCartHomingBat::~OldCartHomingBat() {}

/* ==========================================================================
 * Diamond sprites, poles and the goal line
 * ========================================================================== */

/* Mario's diamonds are a little bigger. */
OldCartDiamond::OldCartDiamond(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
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

void OldCartDiamond::place_sprite(Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

OldCartLateDiamond::OldCartLateDiamond(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = 0;
}

OldCartLateDiamond::~OldCartLateDiamond() {}

void OldCartLateDiamond::place_sprite(Vec2 *scroll)
{
    CartObj::place_sprite(scroll);
}

OldCartBoo::~OldCartBoo()
{
    delete child;
}

OldCartEmptyObj::OldCartEmptyObj(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
}

OldCartEmptyObj::~OldCartEmptyObj() {}

u32 OldCartEmptyObj::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    return 0;
}

OldCartPole::OldCartPole(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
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
u32 OldCartPole::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    pos.x -= drift;
    if (pos.x - scroll->x < -32 * ONE_PIXEL)
        pos.x += ((mt19937_next() & 0x1FF) + 512) * ONE_PIXEL;

    return 0;
}

OldCartDiamondGoal::OldCartDiamondGoal(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    state = GOAL_WATCH_BROS;
}

OldCartDiamondGoal::~OldCartDiamondGoal() {}

/* An invisible line at the end of the last level. Returns 1 a frame after both brothers have passed it. */
u32 OldCartDiamondGoal::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
{
    CartObj *hero;
    s32 count;

    switch (state)
    {
    case GOAL_OFF:
        return 0;

    case GOAL_WATCH_BROS:
        count = 0;

        /* a brother is past the line when he is right of it */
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

        /* both brothers are past: the next frame reports it */
        if (count > 1)
            state = GOAL_PASSED;

        return 0;

    case GOAL_PASSED:
        return 1;
    }

    return 0;
}

/* ==========================================================================
 * Helpers of the signs and the small objects
 * ========================================================================== */

OldCartMarioSign::~OldCartMarioSign()
{
    if (caption != NULL)
    {
        sprite_delete(caption);
        caption = NULL;
    }
}

void OldCartMarioSign::place_sprite(Vec2 *scroll)
{
    CartObj::place_sprite(scroll);

    if (caption != NULL)
    {
        caption->x = (-scroll->x + pos.x) >> 8;
        caption->y = (-scroll->y + pos.y) >> 8;
    }
}

OldCartLuigiSign::OldCartLuigiSign(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartLuigiSign::~OldCartLuigiSign() {}

/* The sign on Luigi's track turns when the level ends. */
u32 OldCartLuigiSign::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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
            /* while the brothers run, the sign sits on the ground under it */
            pos.y = ground->ground_y(pos.x) * ONE_PIXEL;
            break;

        case SIGN_WAIT_BROS:
            /* the sign's endless animation ends and holds its last frame */
            set_anim(SIGN_ANIM_ENDLESS_DONE);
            get_sprite()->endMode = ANIM_HOLD_LAST;
            break;
        }
    }

    return 0;
}

OldCartCheep::OldCartCheep(const CartSpawn *spawn, u16 kind) : CartObj(spawn)
{
    param = kind;
    create_sprite(0);
}

OldCartCheep::~OldCartCheep() {}

OldCartBattery::OldCartBattery(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    home = pos;
    create_sprite(0);
}

OldCartBattery::~OldCartBattery() {}

OldCartLamp::OldCartLamp(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartLamp::~OldCartLamp() {}

u32 OldCartLamp::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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

void OldCartLamp::place_sprite(Vec2 *scroll) {}

OldCartFlame::OldCartFlame(const CartSpawn *spawn, u16 param) : CartObj(spawn)
{
    this->param = param;
    create_sprite(0);
}

OldCartFlame::~OldCartFlame() {}

/* A flame runs along the ground. */
u32 OldCartFlame::update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg)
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

/* ==========================================================================
 * Counter helpers: set, get, add and the effect
 * ========================================================================== */

OldCartCounter::~OldCartCounter()
{
    for (s32 i = 0; i < 3; i++)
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
        value += delta;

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

/* ==========================================================================
 * Showing and hiding the banners and the title
 * ========================================================================== */

OldCartPopBanner::~OldCartPopBanner()
{
    for (s32 i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartPopBanner::show()
{
    for (s32 i = 0; i < 5; i++)
        sprite_turn_on(parts[i]);
}

OldCartTitle::~OldCartTitle()
{
    for (s32 i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartTitle::show()
{
    for (s32 i = 0; i < 5; i++)
        sprite_turn_on(parts[i]);
}

/* ==========================================================================
 * The ready step: the title and the light
 * ========================================================================== */

/* The start of a level: the title comes and goes, and the light closes in on Mario. */
s32 OldCartReadyStep::run(OldCartGame *game)
{
    game->update_objects();

    switch (state)
    {
    case READY_START:
        REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
        unused = 0;
        state++;

        /* fall through */

    case READY_SHOW_TITLE:
        game->title->show();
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
            game->set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartPlayStep);
        }

        break;
    }

    return 1;
}

/* ==========================================================================
 * The play step and the step classes
 * ========================================================================== */

/* The level itself: goes on to the next level or to the end of the game. */
s32 OldCartPlayStep::run(OldCartGame *game)
{
    if (state == 0)
    {
        s32 result = game->update_objects();

        if (result == CART_NEXT_LEVEL)
        {
            delete this;
            game->set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartNextStep(game));
        }
        else if (result == CART_CLEARED)
        {
            delete this;
            game->set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartEndStep);
        }
    }

    return 1;
}

OldCartEndBanner::~OldCartEndBanner()
{
    for (s32 i = 0; i < 9; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

void OldCartEndBanner::show()
{
    for (s32 i = 0; i < 9; i++)
    {
        if (parts[i] != NULL)
            sprite_turn_on(parts[i]);
    }
}

OldCartFinalBanner::~OldCartFinalBanner()
{
    for (s32 i = 0; i < 5; i++)
    {
        if (parts[i] != NULL)
            sprite_delete(parts[i]);
    }
}

OldCartStep::OldCartStep()
{
    state = 0;
}

OldCartNextStep::OldCartNextStep(OldCartGame *game)
{
    timer = 0;
    unused = 0;
    bars = 0;
    marioSign = game->find_obj(CART_OBJ_MARIO_SIGN);
    luigiSign = game->find_obj(CART_OBJ_LUIGI_SIGN);
    game->endBanner->show();
}

/* ==========================================================================
 * The end of a level
 * ========================================================================== */

/* The end of a level: the banner shows, the brothers jump, the signs turn, then the picture closes. Returns 0
 * after the last level. */
s32 OldCartNextStep::run(OldCartGame *game)
{
    switch (state)
    {
    case NEXT_BANNER:
        /* the jump keys go off, so the light stops moving */
        game->flags &= ~CART_FLAG_JUMP_KEYS;
        if (game->endBanner->update() != 2)
            break;

        /* the brothers and the signs get the level end message */
        game->mario->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        game->luigi->update(&game->luigiGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        marioSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);
        luigiSign->update(&game->marioGround, game->gravity, &game->scroll.pos, CART_MSG_LEVEL_END);

        /* the brothers cheer for 65 frames */
        timer = 65;

        state++;
        break;

    case NEXT_CHEER:
        /* the brothers move on while they cheer */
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

        /* when the cheer is over, the picture closes with black bars */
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
        /* the bars close in: the picture shrinks to the middle */
        gOldCartLines->barLines = bars >> 8;
        bars += BARS_SPEED;
        if (bars <= BARS_CLOSED)
            break;

        /* the bars have closed: the level is freed and the music stops */
        game->free_level();
        music_stop(0);

        /* the level goes up; after the last one the run is over */
        if (++game->level > 4)
        {
            REG_BUF_BLDY = 0;
            delete this;
            return 0;
        }

        delete this;

        /* the next level is set up */
        game->set_step(new (HEAP_EWRAM, "PHAZ", false) OldCartSetupStep);
        break;
    }

    return 1;
}

/* ==========================================================================
 * The end of the game
 * ========================================================================== */

/* The end of the game: the brothers run on out of the screen, or after the last level a banner shows; then
 * the picture closes. Returns 0 when it is black. */
s32 OldCartEndStep::run(OldCartGame *game)
{
    s32 marioX;
    s32 luigiX;

    switch (state)
    {
    case END_RUN:
        /* after the last level, a final banner replaces the running */
        if (game->level > 3)
        {
            game->mario->sprite->rotation = 0;
            game->luigi->sprite->rotation = 0;
            banner = new (HEAP_EWRAM, "CLEA", false) OldCartFinalBanner();
            state = END_BANNER;
            break;
        }

        /* the brothers run on out of the screen */
        game->mario->move_by_speed(&game->marioGround, game->gravity);
        game->luigi->move_by_speed(&game->luigiGround, game->gravity);
        game->mario->keep_above_ground(&game->marioGround);
        game->luigi->keep_above_ground(&game->luigiGround);
        game->mario->place_sprite(&game->scroll.pos);
        game->luigi->place_sprite(&game->scroll.pos);

        /* when both are past the screen's right edge, the picture closes */
        marioX = game->mario->pos.x - game->scroll.pos.x;
        luigiX = game->luigi->pos.x - game->scroll.pos.x;
        if (marioX < (SCREEN_WIDTH + 20) * ONE_PIXEL || luigiX < (SCREEN_WIDTH + 20) * ONE_PIXEL)
            break;

        /* the picture goes dark, and the bars start to close in */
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

        /* a second of black before the end */
        timer = 60;
        state++;

        /* fall through */

    case END_BLACK:
        if (--timer > 0)
            break;

        /* the blend stays dark if the mode keeps it, otherwise it is set again */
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
        /* the objects go on while the final banner shows */
        game->update_objects();
        if (banner->update() == 0)
            break;

        /* the banner is over: the bars start to close, as before */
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
        /* the objects go on while the bars close */
        game->update_objects();
        gOldCartLines->barLines = fade >> 8;

        fade += END_BARS_SPEED;

        /* once closed: a second of black, then the end */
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
