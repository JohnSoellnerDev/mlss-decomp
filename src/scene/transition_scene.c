/* An older version of the mine cart game (scene_setup.c), which nothing starts: Mario and Luigi collect *
 * diamonds through five levels, and Mario's light is a picture on BG2 instead of a window. At the end of the
 * * file is the base class of the objects, which both versions share. */

#include "global.h"
#include "struct/vec.h"
#include "struct/sys.h"
#include "struct/cart_mode.h"
#include "struct/vtable.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "effect/effect_scene.h"
#include "scene/cart_common.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "scene/transition_scene.h"
#include "system/agb_main.h"
#include "gfx/sprite_parts.h"
#include "minigame/jump_rope.h"
#include "scene/sprite_nodes.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "actor/hero_chasers.h"
#include "actor/leaper.h"
#include "actor/light_chaser.h"
#include "actor/pickup_steps.h"
#include "scene/digit_counter.h"
#include "struct/cart_game.h"
#include "struct/tile_ring.h"
#include "struct/cart_obj.h"
#include "struct/task.h"

/* The game. In a level with water the interrupts use darker colours below the water line and shift BG1 there
 * by the waves. Positions and scrolls are 24.8. */
struct OldCartGame
{
    struct Task task;
    struct TileRing tileBufs[3]; /* BG1 (Mario's ground), BG3 (Luigi's ground), BG0 */
    s32 bg1OffsetX; /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct CartObj *objects[256];
    struct CartObj *mario; /* the first two objects again */
    struct CartObj *luigi;
    s16 gravity; /* passed to every object's update */
    u8 filler1CA2[2];
    struct Vec2 scroll; /* BG1's */
    u8 filler1CAC[4];
    u16 unk1CB0;
    u8 unk1CB2;
    u8 unk1CB3;
    u16 flags; /* CART_FLAG_JUMP_KEYS: Mario's light moves */
    u8 filler1CB6[2];
    struct OldCartCounter *counter;
    struct OldCartLight *light;
    u16 unk1CC0;
    s16 waterLine;           /* scanline; 0: no water */
    u16 waterPalette[0x40];  /* used below the water line: the level's palette at half brightness */
    u16 waveOffsets[0xA0];   /* added to BG1's horizontal scroll, per scanline */
    u16 wavePhase;           /* +2 each frame */
    u8 filler1E86[2];
    struct OldCartTitle *title;
    struct OldCartEndBanner *endBanner;
    struct DialogWindow *window;
    struct CartStep *step; /* the step running now */
    u16 heroSpeed;           /* the level's walkSpeed */
    u16 heroSlowSpeed;       /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed;           /* upward speed a jump starts with */
    u8 filler1EA0[2];
    u8 level;                /* index into gOldCartLevels (gCartMode & 0x1F) */
    u8 filler1EA3;
    struct Task *drawTask; /* runs old_cart_draw_task_update */
};

extern struct OldCartGame *gOldCartGame;

struct Sprite;

struct OldCartLine
{
    u16 scrollX;               /* BG2HOFS */
    u16 scrollY;               /* BG2VOFS */
    u16 blend; /* BLDALPHA: EVA | EVB << 8 */
    u16 unk6;
};

#define OLD_CART_LIGHT_ON 1      /* the lines give BG2's scroll and blend */
#define OLD_CART_LIGHT_GROWING 4 /* scale grows towards targetScale, else it shrinks */

/* The circle of light around Mario. BG2 is a picture of it, which the HBlank interrupt scrolls and blends line
 * by line. Positions are 24.8. */
struct OldCartLight
{
    struct OldCartLine lines[0xA0];
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, seen from Mario; the D-pad moves it */
    s16 wobbleX; /* added to the offset each frame of the wobble */
    u8 filler512[2];
    s16 wobbleY;
    u8 filler516[2];
    s16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler51A[2];
    s16 unk51C; /* copy of wobbleY */
    u8 filler51E[2];
    u16 unk520;
    u8 filler522[2];
    struct Sprite *sprite;

    s16 flags; /* OLD_CART_LIGHT_* */
    u8 filler52E[2];

    s32 radius; /* pixels */
    s32 scale; /* 16.16 */
    s32 targetScale;
    s32 scaleStep;
    s32 unk53C;
};

/* A test for the HBlank interrupt; `!(flags & OLD_CART_LIGHT_ON)` gives other code. */
#define OLD_LIGHT_IS_OFF(light) ((((u8)(light)->flags ^ OLD_CART_LIGHT_ON) & OLD_CART_LIGHT_ON) != 0)

/* What the interrupts read (gOldCartLines) */
struct OldCartLines
{
    s16 waterLine; /* first line of the water, with the waves */
    u16 barLines; /* height of the black bars at the top and bottom of the screen, scanlines */
    struct OldCartLine lines[0xA0]; /* per scanline: BG2HOFS, BG2VOFS, BLDALPHA */
};

/* The counter of the diamonds at the top right */
struct OldCartCounter
{
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    struct Sprite *marker; /* the diamond that swings beside it, at SPRITE_OFFSCREEN when unused */
    s32 markerX; /* 8.8, the middle of its swing */
    s32 markerY;
    s16 value;
    u8 effect; /* enum OldCartCounterEffect */
    u8 effectTimer; /* frames left of it */
    u8 shake; /* SCORE_EFFECT_SHAKE: 0 or 4, the digits move by it - 2 each frame */
    u8 swingPhase; /* SCORE_EFFECT_SWING: gCosineTable index */
};

/* Sounds */
#define SOUND_OLD_CART_JUMP 0x2F
#define SOUND_OLD_CART_DIAMOND 0x30
#define SOUND_OLD_CART_LANDING 0x44
#define SOUND_OLD_CART_BATTERY 0x51
#define SOUND_OLD_CART_LEVEL_END 0x59

/* Animations of SPRITE_CART_OBJS that only this version has */
#define OLD_ANIM_BAT_FLY 0x16
#define OLD_ANIM_DROPPER_SHADOW 0x20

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

enum OldCartCounterEffect
{
    SCORE_EFFECT_NONE = 0,
    SCORE_EFFECT_SHAKE = 1, /* the digits jitter 2 px left and right */
    SCORE_EFFECT_SWING = 2, /* the marker swings left and right around its base x */
};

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

/* The title at the start of a level: five letters that slide in from the left, wait and leave on the right */
struct OldCartTitle
{
    u16 timer; /* frames it has waited on screen */
    u8 filler02[2];
    struct Sprite *parts[5]; /* left to right */
    u16 delay[5];
    s16 shown[5];
    s16 phase[5];
    s16 state; /* enum OldCartTitleState */
    s32 x; /* of the leftmost part, 8.8 */
    s32 y;
    s32 speed; /* 8.8 px a frame */
    s32 unk44;
    s32 accel;
};

/* What the updates of the banners return */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2, /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

/* The banner at the end of a level: two words of nine letters that turn into view one after the other */
struct OldCartEndBanner
{
    u16 timer; /* frames left, from 1000 */
    u8 filler02[2];
    struct Sprite *parts[9]; /* left to right */
    u16 shown[9]; /* it has turned */
    u16 delay[9]; /* frames before it starts to turn */
    u16 phase[9]; /* of its turn: gCosineTable index, +4 a frame */
};

/* Five letters that turn into view the same way. Nothing shows it. */
struct OldCartPopBanner
{
    u16 timer;
    u8 filler02[2];
    struct Sprite *parts[5];
    u16 delay[5];
    s16 shown[5];
    s16 phase[5];
    s16 unk36;
};

/* The banner after the last level: its five letters turn into view after a wait. */
struct OldCartFinalBanner
{
    struct Sprite *parts[5];
    s16 shown[5];
    u16 phase[5];
    u16 delay[5];
    u8 filler32[0x3A - 0x32];
    s16 state; /* enum OldCartFinalBannerState */
    u16 timer;
};

/* The step at the end of the game */
struct OldCartEndStep
{
    struct CartStep base;
    s32 unk08;
    s32 fade; /* 8.8 */
    s32 timer;
    struct OldCartFinalBanner *banner;
};

extern struct OldCartLines *gOldCartLines;
extern const u8 gOldCartGameClass[];

extern const u8 gOldCartDrawTaskClass[];
extern const u8 gHeapTagOldCartDrawTask[];
extern const u8 gHeapTagOldCartUnpack[];
extern const u8 gHeapTagOldCartLight[];
extern const u8 gHeapTagOldCartCounter[];
extern const u8 gHeapTagOldCartLines[];
extern const u8 gHeapTagOldCartStep[];
extern const struct CartLevel gOldCartLevels[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* The light is on and full size; the picture is blended by the shade of the game mode. */
struct OldCartLight *old_cart_light_init(struct OldCartLight *light)
{
    struct OldCartLine *lines;
    s32 i;

    light->scroll.x = 0;
    light->scroll.y = 0;
    light->offset.x = 0;
    light->offset.y = -(100 << 8);
    light->wobbleX = 0;
    light->wobbleY = 0;
    light->wobblePhase = 0;
    light->unk51C = 0;
    light->unk520 = 0;
    light->sprite = NULL;
    light->flags = 0;
    light->radius = 80;
    light->scale = CART_LIGHT_FULL_SCALE;
    light->unk53C = 0;
    light->targetScale = light->scale;

    lines = light->lines;
    for (i = 0; i < SCREEN_HEIGHT; i++)
    {
        lines[i].scrollX = 0;
        lines[i].scrollY = i;
        if (gCartMode.shade > 1)
        {
            /* darker away from the middle line */
            s32 dist = i - SCREEN_HEIGHT / 2;

            if (dist < 0)
                dist = -dist;
            lines[i].blend = BLDALPHA_BLEND(16, 16 - dist / 5);
        }
        else if (gCartMode.shade == 1)
        {
            s32 fade = gCartMode.alpha;

            lines[i].blend = BLDALPHA_BLEND(fade, 16 - fade);
        }
        else
        {
            lines[i].blend = 0;
        }
    }
    return light;
}

/* The light moves 4 pixels a frame with the D-pad. */
void old_cart_light_move_by_keys(struct OldCartLight *light)
{
    if (gSys.keys[0].held & DPAD_RIGHT)
        light->offset.x += 4 << 8;
    if (gSys.keys[0].held & DPAD_LEFT)
        light->offset.x -= 4 << 8;
    if (gSys.keys[0].held & DPAD_DOWN)
        light->offset.y += 4 << 8;
    if (gSys.keys[0].held & DPAD_UP)
        light->offset.y -= 4 << 8;
}

/* The light gets weaker all the time unless a battery is filling it up. */
void old_cart_light_update(struct OldCartLight *light, u8 enable)
{
    old_cart_light_move_by_keys(light);
    if (light->flags & OLD_CART_LIGHT_ON && enable)
    {
        if (light->flags & OLD_CART_LIGHT_GROWING)
        {
            light->scale += light->scaleStep;
            if (light->scale >= light->targetScale)
            {
                light->scale = light->targetScale;
                light->flags &= ~OLD_CART_LIGHT_GROWING;
            }
        }
        else
        {
            light->scale -= 0x20;
            if (light->scale < 0)
                light->scale = 0;
        }
    }
}

/* Keeps the light on the screen, wobbles it for a while after a landing, and places it at its offset from
 * Mario. */
void old_cart_light_follow_mario(struct OldCartLight *light, struct Vec2 *target)
{
    s32 x = light->offset.x + target->x;
    s32 y = light->offset.y + target->y;
    s32 wobble;

    if (x > SCREEN_WIDTH << 8)
        light->offset.x = (SCREEN_WIDTH << 8) - target->x;
    else if (x < 0)
        light->offset.x = -target->x;
    if (y > SCREEN_HEIGHT << 8)
        light->offset.y = (SCREEN_HEIGHT << 8) - target->y;
    else if (y < 0)
        light->offset.y = -target->y;
    if (light->wobblePhase > 0)
    {
        light->wobblePhase += 12;
        if (light->wobblePhase > 0xFF)
            light->wobblePhase = 0;
        wobble = gCosineTable[(u8)light->wobblePhase] / 64 * 3;
        light->unk51C = wobble;
        light->wobbleY = wobble;
        light->offset.x += light->wobbleX;
        light->offset.y += light->wobbleY;
    }
    light->scroll.x = -(target->x + light->offset.x);
    light->scroll.y = -(target->y + light->offset.y);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
        old_cart_light_build_rows(light, target);
}

/* Scrolls every line of BG2 so that the round picture gets the radius of the light and lies at its centre. */
void old_cart_light_build_rows(struct OldCartLight *light, struct Vec2 *pos)
{
    s32 cx = (pos->x + light->offset.x) >> 8;
    s32 cy = (pos->y + light->offset.y) >> 8;
    s32 r = (light->radius * (light->scale / 256)) / 256;
    s32 i;
    struct OldCartLine *lines = light->lines;

    for (i = 0; i < SCREEN_HEIGHT; i++)
    {
        if (i < cy - r || i > cy + r)
        {
            lines[i].scrollX = 0;
            lines[i].scrollY = 128 - i;
        }
        else
        {
            s32 dy = i - cy;
            s32 halfWidth = SQRT(r * r - dy * dy);
            lines[i].scrollX = 128 - cx;
            lines[i].scrollY = halfWidth - i;
        }
    }
}

void old_cart_light_set_radius(struct OldCartLight *light, s32 radius)
{
    light->radius = radius;
}

/* Lets the light grow for ten frames. */
void old_cart_light_grow_to(struct OldCartLight *light, s32 scale)
{
    light->flags |= OLD_CART_LIGHT_GROWING;
    light->targetScale = scale;
    light->scaleStep = (scale - light->scale) / 10;
}

void old_cart_light_build_rows_at_origin(struct OldCartLight *light)
{
    struct Vec2 origin;

    origin.x = origin.y = 0;
    old_cart_light_build_rows(light, &origin);
}

void old_cart_light_turn_off(struct OldCartLight *light)
{
    light->flags &= ~OLD_CART_LIGHT_ON;
}

void old_cart_light_turn_on(struct OldCartLight *light)
{
    light->flags |= OLD_CART_LIGHT_ON;
}

void old_cart_light_start_wobble(struct OldCartLight *light, s32 step)
{
    light->wobblePhase = 1;
    light->wobbleY = step;
}

/* Whether something is in the light: at most three quarters of its radius from its centre. */
s32 old_cart_light_hits(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *origin)
{
    s32 originX;
    s32 originY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 dist;
    s32 *factor;

    originX = origin->x + light->offset.x;
    originY = origin->y + light->offset.y;
    dx = target->x - originX;
    dy = target->y - originY;
    dist = SQRT(dx * dx + dy * dy);
    factor = &light->radius;
    radius = light->scale / 256 * *factor;
    radius = (radius * 3) / 4;
    if (dist < radius)
        return 1;
    return 0;
}

/* Puts the light on `target`, with Mario at `anchor`. */
void old_cart_light_set(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *anchor, s32 zoom)
{
    light->radius = zoom;
    light->offset = *anchor;
    light->offset.x = target->x - light->offset.x;
    light->offset.y = target->y - light->offset.y;
    old_cart_light_build_rows(light, anchor);
    old_cart_light_turn_on(light);
}

void old_cart_light_nop(void)
{
}

void old_cart_light_destroy(struct OldCartLight *light, u32 flags)
{
    if (light->sprite != NULL)
        sprite_delete(light->sprite);
    if (flags & 1)
        heap_delete(light);
}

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
            ((gSineTable[(gOldCartGame->wavePhase / 2) & 0xFF] / 64) * 2 + (gOldCartGame->waterLine << 8)) >>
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
void old_cart_irq_hblank(void)
{
    u8 scanline = REG_VCOUNT;

    if (scanline < SCREEN_HEIGHT)
    {
        if (gOldCartGame->waterLine != 0 && scanline >= gOldCartLines->waterLine)
        {
            DmaCopy32(0, gOldCartGame->waterPalette, BG_PLTT, sizeof(gOldCartGame->waterPalette));
            REG_BG1HOFS = (gOldCartGame->scroll.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }
        if (OLD_LIGHT_IS_OFF(gOldCartGame->light))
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
            REG_BG1HOFS = (gOldCartGame->scroll.x >> 8) + gOldCartGame->waveOffsets[scanline];
        }
        if (scanline <= (s16)gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDY = BLDY_BLACK;
        }
        else if (scanline > SCREEN_HEIGHT - (s16)gOldCartLines->barLines)
        {
            REG_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDY = BLDY_BLACK;
        }
        else if (OLD_LIGHT_IS_OFF(gOldCartGame->light))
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

/* --- Methods the steps have inline; the functions of the same names (old_cart_*) are further down --- */

static inline struct CartObj *find_obj(struct OldCartGame *game, s32 kind)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (game->objects[i] != NULL && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return NULL;
}

/* Index of a free entry in the list of objects, -1: none */
static inline s32 find_free_slot(struct OldCartGame *game)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (game->objects[i] == NULL)
            return i;
    }
    return -1;
}

static inline struct CartStep *setup_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartSetupStepClass;
    return step;
}

static inline struct CartStep *play_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartPlayStepClass;
    return step;
}

static inline struct CartStep *end_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartEndStepClass;
    return step;
}

/* Starts closing the picture with black bars. */
static inline void bars_start(s32 *bars)
{
    *bars = 0;
    gOldCartLines->barLines = 0;
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank_bars);
    hblank_irq_on();
}

/* Twice as bright */
static inline u16 palette_scale2(u16 v)
{
    u32 b = ((v >> 10) & 0x1F) << 1;
    u32 g;
    u32 r;

    if (b > 0x1F)
        b = 0x1F;
    g = ((v >> 5) & 0x1F) << 1;
    if (g > 0x1F)
        g = 0x1F;
    r = (v & 0x1F) << 1;
    if (r > 0x1F)
        r = 0x1F;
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

/* Creates the task that draws the game. */
static inline void create_draw_task(struct Task **slot, struct Task *parent)
{
    struct Task *task = heap_new(sizeof(struct Task), 1, gHeapTagOldCartDrawTask, 0);

    task_insert(task, 8, gHeapTagOldCartDrawTask);
    task->vtable = gOldCartDrawTaskClass;
    *slot = task;
    task->parent = parent;
}

/* Makes the game with its three tile layers, its light, its counter and its banners. */
struct OldCartGame *old_cart_game_init(struct OldCartGame *game, u8 kind, const u8 *tag)
{
    const u8 *src;
    void *buf;
    s32 i;
    s32 j;
    s32 k;

    task_insert(&game->task, kind, tag);
    game->task.vtable = gOldCartGameClass;
    tile_ring_clear_buffers(&game->tileBufs[0]);
    tile_ring_clear_buffers(&game->tileBufs[1]);
    tile_ring_clear_buffers(&game->tileBufs[2]);
    game->level = gCartMode.level;
    game->heroSpeed = gOldCartLevels[game->level].walkSpeed;
    game->heroSlowSpeed = gOldCartLevels[game->level].walkSpeed - 100;
    game->startGravity = 0x12;
    game->jumpSpeed = 0x28A;
    game->unk1CB2 = 0;
    game->unk1CB3 = 0;
    game->light = NULL;
    game->unk1CC0 = 0;
    game->mario = NULL;
    game->luigi = NULL;
    game->title = NULL;
    game->endBanner = NULL;
    game->flags = 0;
    create_draw_task(&game->drawTask, &game->task);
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

    src = gCartTilesPack + 0x81F4;
    buf = heap_new_array(read_packed_length(src), 1, gHeapTagOldCartUnpack, 0);
    gRamDecompressRoutine(src, buf);
    CpuFastCopy(buf, (void *)VRAM, 0x8000);
    if (buf != NULL)
        heap_delete_array(buf);
    CpuFastCopy(gCartPalette, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0;
    for (i = 0; i < 0x80; i++)
    {
        u16 *color = &BG_PALETTE(0)[i];

        *color = palette_scale2(*color);
    }

    CpuFastCopy(gCartDarknessMap, BG_MAP(18), 0x1000);
    gSys.bgPalDirty |= 0xFF;
    for (j = 0; j < 0x40; j++)
        game->waterPalette[j] = palette_half(&gCartPalette[j]);
    STORE_NEW(game->light,
              old_cart_light_init(heap_new(sizeof(struct OldCartLight), 0, gHeapTagOldCartLight, 0)));
    gSys.oamSwap = 1;
    STORE_NEW(game->counter,
              old_cart_counter_init(heap_new(sizeof(struct OldCartCounter), 1, gHeapTagOldCartCounter, 0)));
    gOldCartLines = heap_alloc_block(1, sizeof(struct OldCartLines), gHeapTagOldCartLines);
    STORE_NEW(game->step, setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartStep, 0)));
    for (k = 0; k < SCREEN_HEIGHT; k++)
    {
        gOldCartLines->lines[k].scrollX = 0;
        gOldCartLines->lines[k].scrollY = 0x80;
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
    gSys.bgPalDirty = 0xFFFF;
    gSys.oamSwap = 0;
    task_resume(game->task.parent);
    minigame_free_sprites();
    for (i = 2; i >= 0; i--)
        tile_ring_destroy(&game->tileBufs[i], 2);
    task_remove(&game->task, flags);
}

extern const u8 gSlotTable[];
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
    game->scroll.x = 0;
    game->scroll.y = 0;
    game->unk1CB0 = 0;
    game->waterLine = gOldCartLevels[game->level].waterLine;

    spawn = gOldCartLevels[game->level].spawns;
    for (i = 0; i < CART_OBJS && *(u32 *)spawn != 0; i++)
    {
        game->objects[i] = old_cart_obj_create(game, spawn);
        spawn++;
    }
    for (; i < CART_OBJS; i++)
        game->objects[i] = NULL;

    game->mario = game->objects[0];
    game->luigi = game->objects[1];

    tile_ring_init_packed(&game->tileBufs[MARIO_GROUND], gOldCartLevels[game->level].mapA,
                          gOldCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(20),
                          gOldCartLevels[game->level].surfacesA);
    tile_ring_init_packed(&game->tileBufs[LUIGI_GROUND], gOldCartLevels[game->level].mapB,
                          gOldCartLevels[game->level].width * 32, 32, 0, 0, (u32)BG_MAP(17),
                          gOldCartLevels[game->level].surfacesB);
    tile_ring_init_packed(&game->tileBufs[CART_BACK], gOldCartLevels[game->level].mapBack, 96, 32, 0, 0,
                          (u32)BG_MAP(30), NULL);

    STORE_NEW(game->title,
              old_cart_title_init(heap_new(sizeof(struct OldCartTitle), 1, gHeapTagOldCartTitle, 0)));
    STORE_NEW(game->endBanner, old_cart_end_banner_init(heap_new(sizeof(struct OldCartEndBanner), 1,
                                                                 gHeapTagOldCartGoalBanner, 0)));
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
        window_destroy(game->window, 3);
        game->window = NULL;
    }
    for (j = 0; j < 3; j++)
        tile_ring_free_buffers(&game->tileBufs[j]);
}

/* One frame of the level: Luigi drifts towards Mario, both brothers and all objects near the screen move,
 * and what * touches a brother hurts him or is collected. Returns an enum CartResult. */
s32 old_cart_game_update_objects(struct OldCartGame *game)
{
    s32 result;
    struct Vec2 oldScroll;
    struct Vec2 pos;
    s32 i;
    s32 dx;
    s32 j;

    result = CART_PLAYING;
    oldScroll = game->scroll;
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
            pos.x -= game->scroll.x;
            pos.y -= game->scroll.y;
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
        if (obj_in_view(&game->scroll, obj))
        {
            if (!obj_is_near(obj))
            {
                obj_set_near(obj);
                OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_ENTER);
            }
        }
        else if (obj_is_near(obj))
        {
            obj_clear_near(obj);
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_LEAVE);
        }

        switch (obj->kind)
        {
        case CART_OBJ_BOO:
            if (obj_is_near(obj))
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
            break;
        case CART_OBJ_POLE:
            if (obj->variant == 1)
                obj->u.pole.drift = (game->scroll.x - oldScroll.x) * 3;
            else
                obj->u.pole.drift = (game->scroll.x - oldScroll.x) * 3 / 2;
            OBJ_CALL(obj, update, NULL, 0, &game->scroll, CART_MSG_FRAME);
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
                    REMOVE_OBJ(i);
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
                old_cart_light_grow_to(game->light, 0x10000);
                REMOVE_OBJ(i);
            }
            else
                UPDATE_OBJ(obj, MARIO_GROUND, CART_MSG_FRAME);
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
            OBJ_CALL(obj, placeSprite, &game->scroll);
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

    game->scroll.x = game->luigi->pos.x + dx / 2 - (SCREEN_WIDTH / 2 << 8);
    game->scroll.y = (game->luigi->pos.y + game->mario->pos.y) / 2 - (140 << 8);

    if (game->scroll.x < 0)
        game->scroll.x = 0;
    else
    {
        if (game->scroll.x >> 8 >= (gOldCartLevels[game->level].width - 1) << 8)
            game->scroll.x = (gOldCartLevels[game->level].width - 1) << 16;
    }

    if (game->scroll.y < 0)
        game->scroll.y = 0;
    else if (game->scroll.y >> 8 >= 96)
        game->scroll.y = 96 << 8;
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
        obj = old_cart_boo_init(heap_new(0x44, 1, gHeapTagOldCartBoo, 0), spawn, 0);
        return obj;
    case CART_OBJ_POLE:
        obj = old_cart_pole_init(heap_new(0x40, 1, gHeapTagOldCartPole, 0), spawn, 0);
        old_cart_pole_create_sprite(obj);
        return obj;
    case CART_OBJ_MARIO_DROPPER:
        obj = old_cart_mario_dropper_init(heap_new(0x44, 1, gHeapTagOldCartMarioDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_DROPPER:
        obj = old_cart_luigi_dropper_init(heap_new(0x44, 1, gHeapTagOldCartLuigiDropper, 0), spawn, 0);
        return obj;
    case CART_OBJ_GROUND_BAT:
        obj = old_cart_ground_bat_init(heap_new(0x3C, 1, gHeapTagOldCartGroundBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_HOMING_BAT:
        obj = old_cart_homing_bat_init(heap_new(0x3C, 1, gHeapTagOldCartHomingBat, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND:
        obj = old_cart_diamond_init(heap_new(0x38, 1, gHeapTagOldCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_LATE_DIAMOND:
        /* shares kind 8's heap tag */
        obj = old_cart_late_diamond_init(heap_new(0x38, 1, gHeapTagOldCartDiamond, 0), spawn, 0);
        return obj;
    case CART_OBJ_DIAMOND_GOAL:
        obj = old_cart_diamond_goal_init(heap_new(0x38, 1, gHeapTagOldCartDiamondGoal, 0), spawn, 0);
        return obj;
    case CART_OBJ_MARIO_SIGN:
        obj = old_cart_mario_sign_init(heap_new(0x3C, 1, gHeapTagOldCartMarioSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_LUIGI_SIGN:
        obj = old_cart_luigi_sign_init(heap_new(0x38, 1, gHeapTagOldCartLuigiSign, 0), spawn, 0);
        return obj;
    case CART_OBJ_CHEEP:
        obj = old_cart_cheep_init(heap_new(0x38, 1, gHeapTagOldCartCheep, 0), spawn, 0);
        return obj;
    case CART_OBJ_BATTERY:
        obj = old_cart_battery_init(heap_new(0x40, 1, gHeapTagOldCartBattery, 0), spawn, 0);
        return obj;
    case CART_OBJ_LAMP:
        obj = old_cart_lamp_init(heap_new(0x3C, 1, gHeapTagOldCartLamp, 0), spawn, 0);
        return obj;
    case CART_OBJ_FLAME:
        obj = old_cart_flame_init(heap_new(0x38, 1, gHeapTagOldCartFlame, 0), spawn, 0);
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
    s32 bg0ScrollX;
    s32 bg0ScrollY;

    sprites_step_anims();
    sprites_draw();
    oamCur = gSys.oamCur;
    WRITE_OAM_NODES(oamCur);
    gSys.oamCur = oamCur;

    tile_ring_scroll(&game->tileBufs[MARIO_GROUND], (game->bg1OffsetX + game->scroll.x) >> 8,
                     (game->bg1OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[LUIGI_GROUND], (game->bg3OffsetX + game->scroll.x) >> 8,
                     (game->bg3OffsetY + game->scroll.y) >> 8);
    tile_ring_scroll(&game->tileBufs[CART_BACK], (game->bg3OffsetX + game->scroll.x) / 4 >> 8,
                     (game->bg3OffsetY + game->scroll.y) / 4 >> 8);

    REG_BUF_BG1HOFS = (game->bg1OffsetX + game->scroll.x) >> 8;
    REG_BUF_BG1VOFS = (game->bg1OffsetY + game->scroll.y) >> 8;
    REG_BUF_BG3HOFS = (game->bg3OffsetX + *(vs32 *)&game->scroll) >> 8;
    REG_BUF_BG3VOFS = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) >> 8;
    bg0ScrollX = (game->bg3OffsetX + *(vs32 *)&game->scroll) / 4 >> 8;
    REG_BUF_BG0HOFS = bg0ScrollX;
    bg0ScrollY = (game->bg3OffsetY + *(vs32 *)&game->scroll.y) / 4 >> 8;
    REG_BUF_BG0VOFS = bg0ScrollY;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                     BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_OBJ;
}

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 150 frames. */
u32 old_cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                         u8 msg)
{
    s32 notHurt;
    switch (msg)
    {
    case CART_MSG_CREATED:
        OBJ_CALL(hero, showSprite);
        break;

    case 2:
        break;

    case CART_MSG_HURT:
        notHurt = hero->u.hero.flags ^ HERO_FLAG_HURT;
        if ((u16)notHurt & HERO_FLAG_HURT)
        {
            u16 hurt = HERO_FLAG_HURT;

            hero->u.hero.flags |= hurt;
            hero->u.hero.hurtTimer = 150;
            old_cart_counter_add(gOldCartGame->counter, -3);
            hero->u.hero.savedAnim = cart_obj_get_sprite(hero)->anim;
            if (hero->kind == CART_OBJ_MARIO)
                cart_obj_set_anim(hero, 40);
            else
                cart_obj_set_anim(hero, 41);
        }
        break;

    case CART_MSG_PAST_SIGN:
        hero->state = HERO_STATE_PAST_SIGN;
        break;

    case CART_MSG_LEVEL_END:
        if (hero->kind == CART_OBJ_MARIO)
            play_sound(gSlotTable[rand_below(36, mt19937_next())], -1);
        hero->speedY = -1000;
        hero->state = HERO_STATE_GROUND;
        break;

    default:
        return old_cart_hero_move(hero, ground, gravity, scroll);
    }

    return 0;
}

/* A brother jumps when his own button is pressed. */
#define CHECK_JUMP_KEY(bro, button)                 \
    if (gSys.keys[0].pressed & (button))            \
        (bro)->u.hero.flags |= HERO_FLAG_JUMP_HELD; \
    else                                            \
        (bro)->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;

/* Moves a brother: he jumps with his key, follows the slope of the ground, slides off where it is too steep,
 * and * blinks while hurt. */
u32 old_cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;
    case HERO_STATE_GROUND:
        if (hero->kind == CART_OBJ_MARIO)
        {
            CHECK_JUMP_KEY(hero, A_BUTTON);
        }
        else if (hero->kind == CART_OBJ_LUIGI)
        {
            CHECK_JUMP_KEY(hero, B_BUTTON);
        }
        if (hero->u.hero.flags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_OLD_CART_JUMP, -1);
            hero->speedY = -gOldCartGame->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else if (hero->pos.y >= hero->u.hero.floorY)
        {
            if (hero->kind == CART_OBJ_MARIO)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            else if (hero->kind == CART_OBJ_LUIGI)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - 0x400, hero->pos.x + 0x400);
            cart_obj_get_sprite(hero)->rotation = angle << 8;
        }
        break;
    case HERO_STATE_AIR:
        if (hero->pos.y >= hero->u.hero.floorY)
        {
            s32 slope;

            hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
            if (hero->kind == CART_OBJ_MARIO)
                old_cart_light_start_wobble(gOldCartGame->light, hero->speedY);
            slope = tile_ring_ground_angle(ground, hero->pos.x - 0x800, hero->pos.x + 0x800);
            if (slope <= 0x30 || slope >= 0xD0)
                hero->state = HERO_STATE_GROUND;
            else
            {
                hero->speedX = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;
    case HERO_STATE_SLOPE:
        if ((hero->pos.y >> 8) > 0xFF)
        {
            hero->state = HERO_STATE_FELL;
            hero->speedY = 0;
        }
        hero->speedX = 0;
        hero->accelX = 0;
        hero->accelY = 0;
        cart_obj_get_sprite(hero)->rotation = hero->sprite->rotation - 0x100;
        break;
    case HERO_STATE_FELL:
        hero->state = HERO_STATE_GONE;
        break;
    case HERO_STATE_PAST_SIGN:
    {
        s32 floorY;

        cart_obj_get_sprite(hero)->rotation = 0;
        hero->speedX = 0;
        floorY = hero->u.hero.floorY;
        if (hero->pos.y > floorY)
        {
            hero->pos.y = floorY;
            hero->speedY = 0;
        }
        break;
    }
    }
    old_cart_hero_move_by_speed(hero, ground, gravity);
    if (cart_obj_get_sprite(hero) != NULL && (hero->u.hero.flags & HERO_FLAG_HURT))
    {
        if (hero->u.hero.child != NULL)
        {
            if (OBJ_CALL(hero->u.hero.child, update, ground, gravity, scroll, CART_MSG_FRAME))
            {
                if (hero->u.hero.child != NULL)
                    OBJ_CALL(hero->u.hero.child, destroy, 3);
                hero->u.hero.child = NULL;
            }
            else
                OBJ_CALL(hero->u.hero.child, placeSprite, scroll);
        }
        timer = (s16)--hero->u.hero.hurtTimer;
        if (timer < 0)
        {
            hero->u.hero.flags &= ~HERO_FLAG_HURT;
            cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
        }
        else if (timer < 130)
        {
            cart_obj_set_anim(hero, hero->u.hero.savedAnim);
            if (hero->u.hero.hurtTimer & 8)
                cart_obj_get_sprite(hero)->flags.bits.hidden = 0;
            else
                cart_obj_get_sprite(hero)->flags.bits.hidden = 1;
        }
    }
    return 0;
}

struct CartObj *old_cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartMarioDropperClass;
    obj->u.dropper.param = kind;
    obj->state = DROP_STATE_IDLE;
    obj->u.dropper.timer = 0;
    obj->u.dropper.groundY = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_obj_create_sprite(obj, 0);

    obj->u.dropper.shadow = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.shadow, 0x1C, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.shadow);
    obj->u.dropper.shadow->flags.bits.hidden = 1; /* hidden until armed */
    obj->u.dropper.shadow->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.dropper.shadow, obj->priority - 1);

    obj->u.dropper.dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1; /* hidden until it lands */
    return obj;
}

/* Update of the dropper over Mario's track, whose shadow warns of it. It waits until it is at most 129
 * pixels right * of him, shakes for 15 frames and falls; where it lands the light wobbles and dust shows for
 * 20 frames. */
u32 old_cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity,
                                  struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.dropper.shadow->flags.bits.hidden = 0;
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->state = DROP_STATE_IDLE;
        break;
    case CART_MSG_CREATED:
    case 2:
        break;
    default:
        obj->u.dropper.groundY = tile_ring_ground_y(ground, obj->pos.x) << 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            if (obj->pos.x - gOldCartGame->mario->pos.x < 130 << 8)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
                break;
            }
            obj->u.dropper.shadow->flags.bits.hidden = 0;
            obj->u.dropper.shadow->depth = 10;
            obj->u.dropper.shadow->priority.bits.prio0 = cart_obj_get_sprite(obj)->priority.bits.prio0 - 1;
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                obj->u.dropper.shadow->flags.bits.hidden = 1;
                play_sound(SOUND_OLD_CART_LANDING, -1);
                cart_obj_get_sprite(obj)->priority.bits.prio0 = obj->priority - 1;
                cart_obj_get_sprite(obj)->priority.bits.prio1 = obj->priority - 1;
                cart_obj_get_sprite(obj)->priority.bits.prio2 = obj->priority - 1;
                obj->u.dropper.dust->flags.bits.hidden = 0;
                old_cart_light_start_wobble(gOldCartGame->light, obj->speedY);
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        }
        break;
    }
    return 0;
}

struct CartObj *old_cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLuigiDropperClass;
    obj->u.dropper.param = kind;
    obj->state = DROP_STATE_IDLE;
    obj->u.dropper.timer = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    old_cart_dropper_create_sprite(obj);

    obj->u.dropper.shadow = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.shadow, OLD_ANIM_DROPPER_SHADOW, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.shadow);
    obj->u.dropper.shadow->depth = 0;
    obj->u.dropper.shadow->priority.bits.prio0 = 2;
    obj->u.dropper.shadow->priority.bits.prio1 = 2;
    obj->u.dropper.shadow->priority.bits.prio2 = 2;
    obj->u.dropper.shadow->flags.bits.hidden = 1;

    obj->u.dropper.dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1;
    return obj;
}

/* The same over Luigi's track, without the wobble. */
u32 old_cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused,
                                  u8 msg)
{
    switch (msg)
    {
    case CART_MSG_CREATED:
    case 2:
        break;
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = DROP_STATE_ARMED;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->state = DROP_STATE_IDLE;
        break;
    default:
        obj->u.dropper.groundY = tile_ring_ground_y(ground, obj->pos.x) << 8;
        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;
        case DROP_STATE_ARMED:
            if (obj->pos.x - gOldCartGame->luigi->pos.x < 130 << 8)
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
            }
            else
            {
                obj->u.dropper.shadow->flags.bits.hidden = 0;
            }
            break;
        case DROP_STATE_SHAKING:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                obj->u.dropper.shadow->flags.bits.hidden = 1;
                play_sound(SOUND_OLD_CART_LANDING, -1);
                obj->u.dropper.dust->flags.bits.hidden = 0;
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;
        case DROP_STATE_LANDED:
            if ((s16)--obj->u.dropper.timer > 0)
                break;
            obj->u.dropper.dust->flags.bits.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;
        }
        break;
    }
    return 0;
}

enum OldGroundBatState
{
    OLD_GROUND_BAT_GONE,
    OLD_GROUND_BAT_KNOCKED,
    OLD_GROUND_BAT_HANG,
    OLD_GROUND_BAT_FALL,
    OLD_GROUND_BAT_GLIDE,
    OLD_GROUND_BAT_DONE,
};

/* It hangs and swings until Mario is near, then falls to the ground and glides at him. The light drives it
 * away. * Returns 1 when it is gone. */
u32 old_cart_ground_bat_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = OLD_GROUND_BAT_HANG;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        obj->pos.y = -0xA0;
        obj->state = OLD_GROUND_BAT_DONE;
        break;
    default:
        if (obj->state == OLD_GROUND_BAT_GONE)
            break;
        if (obj->state == OLD_GROUND_BAT_HANG)
        {
            MOVER_SWING(obj);
            if (obj->variant == 1)
            {
                if (obj->pos.x - gOldCartGame->mario->pos.x >= 180 << 8)
                    break;
            }
            else if (obj->pos.x - gOldCartGame->mario->pos.x >= -(40 << 8))
                break;
            old_cart_ground_bat_knock_away(obj, (s16)gravity);
        }
        else if (obj->state == OLD_GROUND_BAT_KNOCKED)
        {
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
            cart_obj_fall(obj, gravity);
            if (!(obj->flags & CART_OBJ_NEAR_SCREEN))
            {
                obj->pos.x = 0;
                obj->state = OLD_GROUND_BAT_DONE;
            }
        }
        else if (obj->state == OLD_GROUND_BAT_FALL)
        {
            if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos))
            {
                old_cart_ground_bat_walk_to_mario(obj);
            }
            else
            {
                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, OLD_ANIM_BAT_FLY);
                    if (obj->pos.x > gOldCartGame->mario->pos.x)
                        cart_obj_get_sprite(obj)->oam.flip.x = 0;
                    else
                        cart_obj_get_sprite(obj)->oam.flip.x = 1;
                }
                cart_obj_get_sprite(obj)->rotation = 0;
                cart_obj_fall(obj, gravity);
                if (obj->pos.y >= (tile_ring_ground_y(ground, obj->pos.x) << 8) - (16 << 8))
                {
                    if (obj->pos.x > gOldCartGame->mario->pos.x)
                        obj->speedX = -400;
                    else
                        obj->speedX = 400;
                    obj->speedY = 0;
                    obj->state = OLD_GROUND_BAT_GLIDE;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
        }
        else if (obj->state == OLD_GROUND_BAT_GLIDE)
        {
            if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos))
            {
                old_cart_ground_bat_walk_to_mario(obj);
            }
            else
            {
                obj->u.mover.phase += 6;
                obj->pos.y += MOVER_BOB(obj);
                cart_obj_fall(obj, gravity);
                if (!(obj->flags & CART_OBJ_NEAR_SCREEN))
                {
                    obj->pos.x = 0;
                    obj->state = OLD_GROUND_BAT_DONE;
                }
            }
        }
        else if (obj->state == OLD_GROUND_BAT_DONE)
        {
            obj->pos.y = -100;
            return 1;
        }
        break;
    }
    return 0;
}

/* It flies off at an angle of 64: straight down at first */
static inline void old_homing_bat_start_chase(struct CartObj *obj)
{
    obj->accelX = 0x4000;
    cart_obj_set_anim(obj, OLD_ANIM_BAT_FLY);
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = HOMING_BAT_CHASE;
}

/* It hangs and swings until Mario is near, then keeps turning towards him as it flies. The light drives it
 * away. * Returns 1 when it is gone. */
u32 old_cart_homing_bat_update(struct CartObj *obj, u32 unused, u16 gravity, s32 *scrollX, u8 msg)
{
    s32 angle;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        break;
    case CART_MSG_LIT:
        if (obj->state == HOMING_BAT_WAIT)
            break;
        if (obj->state == HOMING_BAT_KNOCKED)
            break;
        /* 2 px a frame away from Mario */
        if (obj->pos.x > gOldCartGame->mario->pos.x)
            obj->speedX = 0x200;
        else
            obj->speedX = -0x200;
        obj->accelX = 0;
        obj->speedY = 0;
        if (cart_obj_get_sprite(obj) != NULL)
        {
            cart_obj_set_anim(obj, OLD_ANIM_BAT_FLY);
            cart_obj_get_sprite(obj)->rotation = 0;
        }
        obj->state = HOMING_BAT_KNOCKED;
        break;
    default:
        switch (obj->state)
        {
        case HOMING_BAT_GONE:
            break;
        case HOMING_BAT_WAIT:
            if (obj->variant == 0)
            {
                if (obj->pos.x - gOldCartGame->mario->pos.x < -(50 << 8))
                {
                    old_homing_bat_start_chase(obj);
                }
                else
                {
                    MOVER_SWING(obj);
                }
            }
            else if (obj->pos.x - gOldCartGame->mario->pos.x < 100 << 8)
            {
                old_homing_bat_start_chase(obj);
            }
            else
            {
                MOVER_SWING(obj);
            }
            break;
        case HOMING_BAT_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->u.mover.phase += 2;
            bobY = obj->pos.y + MOVER_BOB(obj);
            obj->pos.y = bobY;
            /* turn towards a point 32 px below Mario, both angles wrapped to -127..127 */
            dx = gOldCartGame->mario->pos.x - obj->pos.x;
            bobY += 0x2000;
            angle = atan2_angle(dx, gOldCartGame->mario->pos.y - bobY);
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            angle = ((s16)obj->accelX >> 8) - angle;
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            if (angle < 0)
                obj->accelX += 0x96;
            else
                obj->accelX -= 0x96;
            obj->speedX = gCosineTable[obj->accelX >> 8] / 64;
            obj->speedY = gSineTable[obj->accelX >> 8] / 64;
            /* face Mario */
            if (obj->pos.x - gOldCartGame->mario->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flip.x = 0;
            else
                cart_obj_get_sprite(obj)->oam.flip.x = 1;
            break;
        }
        case HOMING_BAT_KNOCKED:
            cart_obj_fall(obj, gravity);
            /* gone once it is more than 256 px left of the scrollX or 300 px right of it */
            if (obj->pos.x - *scrollX < -(256 << 8) || obj->pos.x - *scrollX > 300 << 8)
            {
                obj->pos.x = 0;
                obj->state = HOMING_BAT_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
            break;
        }
        break;
    }
    return 0;
}

/* A brother takes a diamond of his colour. */
#define TAKE_DIAMOND(obj, hero, depth)              \
    play_sound(SOUND_OLD_CART_DIAMOND, -1);         \
    old_cart_counter_add(gOldCartGame->counter, 1); \
    PICKUP_POP_OUT(obj, hero, depth)

/* A diamond waits for the brother of its colour, who takes it by touching it. */
u32 old_cart_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        cart_obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return CART_OBJ_KEEP;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_TO_MARIO:
        if (obj->state == PICKUP_LANDING)
            return CART_OBJ_KEEP;
        pickup_jump_to(obj, gOldCartGame->mario);
        return CART_OBJ_KEEP;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return CART_OBJ_KEEP;
    case PICKUP_COLLECTED:
        cart_obj_fall(obj, gravity);
        if (PICKUP_AT_TOP(obj))
        {
            obj->state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }
        return CART_OBJ_KEEP;
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->mario))
            {
                TAKE_DIAMOND(obj, gOldCartGame->mario, 0x13);
            }
        }
        else if (obj->variant == 1)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->luigi))
            {
                TAKE_DIAMOND(obj, gOldCartGame->luigi, 0x1D);
            }
        }
        return CART_OBJ_KEEP;
    case PICKUP_LEAVING:
        cart_obj_fall(obj, gravity);
        if (obj->pos.y > 256 << 8)
            return CART_OBJ_DONE;
        return CART_OBJ_KEEP;
    case PICKUP_LANDING:
        pickup_land(obj, ground, gravity);
        return CART_OBJ_KEEP;
    }
    return CART_OBJ_KEEP;
}

/* The same with a sprite that exists only near the screen. */
u32 old_cart_late_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3,
                                 u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        cart_obj_create_sprite(obj, 0);
        OBJ_CALL(obj, showSprite);
        cart_obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return CART_OBJ_KEEP;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_TO_MARIO:
        if (obj->state == PICKUP_LANDING)
            return CART_OBJ_KEEP;
        pickup_jump_to(obj, gOldCartGame->mario);
        return CART_OBJ_KEEP;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return CART_OBJ_KEEP;
    case PICKUP_COLLECTED:
        cart_obj_fall(obj, gravity);
        if (PICKUP_AT_TOP(obj))
        {
            obj->state = PICKUP_IDLE;
            return CART_OBJ_DONE;
        }
        return CART_OBJ_KEEP;
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->mario))
            {
                TAKE_DIAMOND(obj, gOldCartGame->mario, 0x13);
            }
        }
        else if (obj->variant == 1)
        {
            if (old_cart_obj_overlap(obj, gOldCartGame->luigi))
            {
                TAKE_DIAMOND(obj, gOldCartGame->luigi, 0x1D);
            }
        }
        return CART_OBJ_KEEP;
    case PICKUP_LEAVING:
        cart_obj_fall(obj, gravity);
        if (obj->pos.y > 256 << 8)
            return CART_OBJ_DONE;
        return CART_OBJ_KEEP;
    case PICKUP_LANDING:
        pickup_land(obj, ground, gravity);
        return CART_OBJ_KEEP;
    }
    return CART_OBJ_KEEP;
}

struct CartObj *old_cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartBooClass;
    obj->u.boo.param = param;
    obj->u.boo.child = NULL;
    obj->state = DROP_STATE_IDLE;
    obj->u.boo.lightTimer = 0;
    obj->u.boo.shake = 0;
    obj->u.boo.puff = NULL;
    obj->u.boo.phase = 0;
    cart_obj_create_sprite(obj, 0);
    obj->u.boo.puff = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.boo.puff, CART_ANIM_PUFF, -1, NULL, 0);
    obj->u.boo.puff->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.boo.puff, obj->priority);
    return obj;
}

/* Update of the Boo: it comes for Mario until Mario's light is on it for half a second, then it shrinks and
 * is gone. */
u32 old_cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                        u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = BOO_CHASE;
        return 0;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return 0;
    case CART_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (obj->state)
    {
    case BOO_POOF:
        if (!obj->u.boo.puff->flags.bits.animDone)
        {
            obj->u.boo.puff->x = obj->sprite->x;
            obj->u.boo.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.hidden = 1;
            return 0;
        }
        obj->u.boo.puff->flags.bits.hidden = 1;
        obj->state = BOO_GONE;
        return 1;
    case BOO_FALL:
    {
        s32 fall;

        obj->pos.y += obj->speedY;
        fall = (s16)gravity + obj->accelY;
        obj->speedY += fall;
        obj->accelY = 0;
        break;
    }
    case BOO_IN_LIGHT:
        if (!old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos))
        {
            cart_obj_set_anim(obj, BOO_ANIM_CHASE);
            obj->state = BOO_CHASE;
            return 0;
        }
        obj->u.boo.lightTimer += 1;
        if (obj->u.boo.lightTimer >= 30)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;
            if (obj->sprite->scaleX <= 0x20)
            {
                obj->u.boo.puff->x = obj->sprite->x;
                obj->u.boo.puff->y = obj->sprite->y;
                sprite_turn_on(obj->u.boo.puff);
                obj->state = BOO_POOF;
                return 0;
            }
        }
        obj->u.boo.shake = 4 - obj->u.boo.shake;
        obj->pos.x += ((s8)obj->u.boo.shake - 2) << 8;
        return 0;
    case BOO_CHASE:
    {
        s32 heightOffset = 0x2000;
        s32 dx;
        s32 dy;
        s32 dist;

        if (old_cart_light_hits(gOldCartGame->light, &obj->pos, &gOldCartGame->mario->pos))
        {
            obj->u.boo.lightTimer = 0;
            cart_obj_set_anim(obj, BOO_ANIM_LIT);
            obj->state = BOO_IN_LIGHT;
            return 0;
        }
        if (old_cart_obj_overlap(obj, gOldCartGame->mario))
            OBJ_CALL(gOldCartGame->mario, update, ground, gravity, scroll, CART_MSG_HURT);
        if (obj->sprite->scaleX > 0xFF)
        {
            /* full size: move half a pixel a frame towards Mario */
            obj->sprite->scaleX = 0x100;
            obj->sprite->scaleY = 0x100;
            dx = gOldCartGame->mario->pos.x - obj->pos.x;
            dy = gOldCartGame->mario->pos.y - (obj->pos.y + heightOffset);
            dist = SQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->pos.y += gSineTable[obj->u.boo.phase & 0xFF] / 64 * 2;
            obj->u.boo.phase += 2;
        }
        else
        {
            /* growing in */
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }
        if (obj->speedX > 0)
            obj->sprite->oam.flip.x = 1;
        else
            obj->sprite->oam.flip.x = 0;
        return 0;
    }
    }
    return 0;
}

/* The number of the level on the sign */
#define SIGN_ANIM_CAPTION(level) (0x30 + (level))

/* The sign at the end of Mario's track has the level's number on it. */
struct CartObj *old_cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartMarioSignClass;
    obj->u.overlay.value = param;
    cart_obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    if (gOldCartGame->level <= 3)
        sprite_set_anim(obj->u.overlay.sprite, SIGN_ANIM_CAPTION(gOldCartGame->level), -1, NULL, 0);

    else
        sprite_set_anim(obj->u.overlay.sprite, SIGN_ANIM_CAPTION(0), -1, NULL, 0);

    sprite_turn_on(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.hidden = 1;
    obj->u.overlay.sprite->x = cart_obj_get_sprite(obj)->x;
    obj->u.overlay.sprite->y = cart_obj_get_sprite(obj)->y;
    obj->u.overlay.sprite->depth = 0x13;

    overlay_copy_priorities(obj);
    return obj;
}

/* Stops each brother who is past it once they have enough diamonds. Returns CART_OBJ_DONE when both have
 * stopped. */
u32 old_cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg)
{
    struct CartObj *bro;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->u.overlay.sprite->flags.bits.hidden = 0;
        obj->state = SIGN_WATCH_BROS;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    case CART_MSG_LEVEL_END:
        play_sound(SOUND_OLD_CART_LEVEL_END, -1);
        obj->state = SIGN_LEVEL_END;
        break;
    default:
        switch (obj->state)
        {
        case SIGN_IDLE:
            break;
        case SIGN_WATCH_BROS:
            obj->u.overlay.value = 0;
            if (gOldCartGame->mario->pos.x > obj->pos.x &&
                old_cart_counter_get(gOldCartGame->counter) >=
                    gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->mario->speedX = 0;
                bro = gOldCartGame->mario;
                if (bro->pos.y >= tile_ring_ground_y(&gOldCartGame->tileBufs[MARIO_GROUND], bro->pos.x) << 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gOldCartGame->mario, update, NULL, 0, NULL, CART_MSG_PAST_SIGN);
                }
            }
            if (gOldCartGame->luigi->pos.x > obj->pos.x &&
                old_cart_counter_get(gOldCartGame->counter) >=
                    gOldCartLevels[gOldCartGame->level].diamondGoal)
            {
                gOldCartGame->luigi->speedX = 0;
                bro = gOldCartGame->luigi;
                if (bro->pos.y >= tile_ring_ground_y(&gOldCartGame->tileBufs[LUIGI_GROUND], bro->pos.x) << 8)
                {
                    obj->u.overlay.value++;
                    OBJ_CALL(gOldCartGame->luigi, update, NULL, 0, NULL, CART_MSG_PAST_SIGN);
                }
            }
            if (obj->u.overlay.value > 1)
                obj->state = SIGN_WAIT_BROS;
            obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
            break;
        case SIGN_WAIT_BROS:
            if (gOldCartGame->mario->state == HERO_STATE_PAST_SIGN &&
                gOldCartGame->luigi->state == HERO_STATE_PAST_SIGN)
                return CART_OBJ_DONE;
            break;
        case SIGN_LEVEL_END:
            cart_obj_set_anim(obj, SIGN_ANIM_DONE);
            cart_obj_get_sprite(obj)->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
        break;
    }
    return CART_OBJ_KEEP;
}

#define OLD_CHEEP_JUMP_SPEED -1000
#define CHEEP_TRIGGER_DIST (40 << 8)

/* Update of the Cheep Cheep: it sways in the water until Mario is near, then leaps out. */
u32 old_cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = CHEEP_SWAY;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    default:
        switch (obj->state)
        {
        case CHEEP_IDLE:
            break;
        case CHEEP_SWAY:
            obj->pos.x += obj->speedX;
            obj->speedX = gCosineTable[(u8)obj->accelX] / 64 * 2 / 3;
            obj->accelX = (obj->accelX + 1) & 0xFF;
            if (obj->speedX > 0)
                cart_obj_get_sprite(obj)->oam.flip.x = 1;
            else
                cart_obj_get_sprite(obj)->oam.flip.x = 0;
            if (gOldCartGame->mario->pos.x - obj->pos.x > -CHEEP_TRIGGER_DIST)
            {
                cart_obj_set_anim(obj, CHEEP_ANIM_LEAP);
                obj->accelX = 0;
                obj->accelY = 0;
                obj->speedY = OLD_CHEEP_JUMP_SPEED;
                obj->speedX = 0;
                obj->state = CHEEP_LEAP;
            }
            break;
        case CHEEP_LEAP:
            cart_obj_fall(obj, gravity);
            if (obj->speedY > 0)
            {
                SPRITE_SET_PRIORITIES(cart_obj_get_sprite(obj), 2);
            }
            if (gOldCartGame->mario->pos.x - obj->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flip.x = 1;
            else
                cart_obj_get_sprite(obj)->oam.flip.x = 0;
            break;
        }
        break;
    }
    return CART_OBJ_KEEP;
}

/* Update of the battery: it hops on its place. */
u32 old_cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->speedY = BATTERY_JUMP_SPEED;
        obj->state = BATTERY_HOP;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = BATTERY_LEFT;
        break;
    case CART_MSG_HURT:
        break;
    default:
        if (obj->state == BATTERY_HOP)
        {
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.battery.home.y)
            {
                obj->pos = obj->u.battery.home;
                obj->speedY = BATTERY_JUMP_SPEED;
            }
        }
        break;
    }
    return CART_OBJ_KEEP;
}

struct OldCartCounter *old_cart_counter_init(struct OldCartCounter *counter)
{
    s32 i;

    counter->value = 0;
    for (i = 3; i > 0; i--)
        counter->digits[i - 1] = NULL;
    counter->effect = SCORE_EFFECT_NONE;
    counter->effectTimer = 0;
    counter->shake = 0;
    counter->swingPhase = 0;
    counter->markerX = 0xE800;
    counter->markerY = 0x1400;
    for (i = 0; i < 3; i++)
    {
        counter->digits[i] = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
        sprite_set_anim(counter->digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_turn_on(counter->digits[i]);
        counter->digits[i]->x = 216 + i * 8;
        counter->digits[i]->y = 16;
    }
    counter->marker = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(counter->marker, CART_ANIM_DIAMOND_TAKEN, -1, NULL, 0);
    sprite_turn_on(counter->marker);
    counter->marker->x = SPRITE_OFFSCREEN;
    counter->marker->y = SPRITE_OFFSCREEN;
    return counter;
}

/* Shows the number of diamonds and runs the effect that shows a change of it. */
void old_cart_counter_update(struct OldCartCounter *counter)
{
    s32 i;
    struct Sprite *hundreds;
    struct Sprite *tens;
    struct Sprite *ones;
    s32 value;
    s32 digit;
    s32 x;

    value = counter->value;
    digit = (s16)(value / 100);
    hundreds = counter->digits[0];
    if (digit != hundreds->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(hundreds, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    value = counter->value;
    digit = (s16)(value / 10);
    tens = counter->digits[1];
    if (digit != tens->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(tens, (s16)(digit % 10) + SCORE_DIGIT_RECORD, 0, NULL, 0);

    value = counter->value;
    digit = (s16)(value % 10);
    ones = counter->digits[2];
    if (digit != ones->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(ones, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    switch (counter->effect)
    {
    case SCORE_EFFECT_NONE:
        break;
    case SCORE_EFFECT_SHAKE:
        if (--counter->effectTimer == 0)
        {
            counter->effect = SCORE_EFFECT_NONE;
        }
        else
        {
            counter->marker->x = SPRITE_OFFSCREEN;
            counter->marker->y = SPRITE_OFFSCREEN;
            counter->shake = 4 - counter->shake;
            for (i = 0; i < 3; i++)
                counter->digits[i]->x += counter->shake - 2;
        }
        break;
    case SCORE_EFFECT_SWING:
        if (--counter->effectTimer == 0)
        {
            counter->marker->x = SPRITE_OFFSCREEN;
            counter->marker->y = SPRITE_OFFSCREEN;
            counter->effect = SCORE_EFFECT_NONE;
        }
        else
        {
            counter->swingPhase++;
            x = counter->markerX;
            x = x + (gCosineTable[counter->swingPhase] / 0x40) * 8;
            counter->marker->x = x >> 8;
            counter->marker->y = counter->markerY >> 8;
        }
        break;
    }
}

extern const u8 gHeapTagOldCartNewStep[];

/* Luigi runs a little slower than Mario. */
static inline void hero_start_run(struct CartObj *obj)
{
    if (obj->kind == CART_OBJ_MARIO)
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed;
    else
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed - 100;
    obj->state = HERO_STATE_GROUND;
}

/* Turns a part of a banner once around its upright axis when its delay is over; it appears by that. */
#define TURN_PART(banner, i)                                            \
    if ((s16)--(banner)->delay[i] <= 0 && (s16)(banner)->shown[i] == 0) \
    {                                                                   \
        (banner)->phase[i] += 4;                                        \
        turn = gCosineTable[(banner)->phase[i] & 0xFF] / 64;            \
        if (turn != 0)                                                  \
            width = turn;                                               \
        else                                                            \
            width = 10;                                                 \
        (banner)->parts[i]->scaleX = width;                             \
        if ((s16)(banner)->phase[i] > 0x100)                            \
        {                                                               \
            (banner)->shown[i] = 1;                                     \
            (banner)->parts[i]->scaleX = 0x100;                         \
        }                                                               \
    }

/* The same as one statement */
#define TURN_BANNER_PART(banner, i) \
    do                              \
    {                               \
        TURN_PART(banner, i)        \
    } while (0)

struct OldCartPopBanner *old_cart_pop_banner_init(struct OldCartPopBanner *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(banner->parts[i], i, -1, NULL, 0);
        banner->parts[i]->x = 88 + i * 16;
        banner->parts[i]->y = BANNER_Y;
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;
        banner->phase[i] = 0;
    }
    banner->timer = 150;
    banner->unk36 = 0;
    return banner;
}

s32 old_cart_pop_banner_update(struct OldCartPopBanner *banner)
{
    s32 i;
    s16 turn;
    u16 width;

    if ((s16)--banner->timer < 0)
    {
        for (i = 0; i < 5; i++)
            sprite_turn_off(banner->parts[i]);
        return BANNER_GONE;
    }
    for (i = 0; i < 5; i++)
        TURN_BANNER_PART(banner, i);
    return BANNER_BUSY;
}

struct OldCartTitle *old_cart_title_init(struct OldCartTitle *banner)
{
    s32 i;

    banner->accel = 30;
    banner->x = -(32 << 8);
    banner->y = 60 << 8;
    banner->speed = SQRT(banner->accel * (SCREEN_WIDTH << 8));
    banner->unk44 = 0;
    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(banner->parts[i], i, -1, NULL, 0);
        banner->parts[i]->x = (banner->x >> 8) + i * 16;
        banner->parts[i]->y = banner->y >> 8;
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;
        banner->phase[i] = 0;
    }
    banner->timer = 0;
    banner->state = SPIN_WAIT;
    return banner;
}

/* The title slides in ever more slowly until it stands, waits a second and leaves faster and faster. */
s32 old_cart_title_update(struct OldCartTitle *banner)
{
    s32 i;

    switch (banner->state)
    {
    case TITLE_SLIDE_IN:
        banner->speed -= banner->accel;
        banner->x += banner->speed;
        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 16;
        if (banner->speed < 0)
        {
            banner->timer = 0;
            banner->state = TITLE_HOLD;
        }
        return BANNER_BUSY;
    case TITLE_HOLD:
        if ((s16)++banner->timer >= 60)
        {
            banner->timer = 0;
            banner->state = TITLE_SLIDE_OUT;
            return BANNER_LEAVING;
        }
        return BANNER_BUSY;
    case TITLE_SLIDE_OUT:
        banner->speed += banner->accel;
        banner->x += banner->speed;
        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 16;
        if (banner->x >= SCREEN_WIDTH << 8)
        {
            for (i = 0; i < 5; i++)
                sprite_turn_off(banner->parts[i]);
            return BANNER_GONE;
        }
        return BANNER_BUSY;
    }
    return BANNER_BUSY;
}

struct OldCartEndBanner *old_cart_end_banner_init(struct OldCartEndBanner *banner)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        if (i > 3)
            banner->parts[i]->x = 40 + (i + 1) * 16;
        else
            banner->parts[i]->x = 40 + i * 16;
        banner->parts[i]->y = BANNER_Y;
        sprite_set_anim(banner->parts[i], OLD_ANIM_LEVEL_CLEAR + i, -1, NULL, 0);
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;
        banner->phase[i] = 0;
    }
    banner->timer = 1000;
    return banner;
}

/* Returns 1 for the first 50 frames, then 0, and 2 when 200 of its 1000 frames are over. */
s32 old_cart_end_banner_update(struct OldCartEndBanner *banner)
{
    s32 i;
    s16 left;
    s16 turn;
    u16 width;

    left = --banner->timer;
    if (left < 800)
        return 2;
    if (left > 950)
        return 1;
    for (i = 0; i < 9; i++)
        TURN_BANNER_PART(banner, i);
    return 0;
}

struct OldCartFinalBanner *old_cart_final_banner_init(struct OldCartFinalBanner *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
        banner->parts[i]->x = 80 + i * 16;
        banner->parts[i]->y = BANNER_Y;
        sprite_set_anim(banner->parts[i], OLD_ANIM_CLEARED + i, -1, NULL, 0);
        sprite_turn_on(banner->parts[i]);
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;
        banner->phase[i] = 0;
    }
    banner->state = SPIN_WAIT;
    banner->timer = 90;
    return banner;
}

/* Returns 1 when it has been shown long enough. */
s32 old_cart_final_banner_update(struct OldCartFinalBanner *banner)
{
    s32 i;
    s16 turn;
    u16 width;

    switch (banner->state)
    {
    case SPIN_WAIT:
        if ((s16)--banner->timer <= 0)
        {
            banner->timer = 200;
            banner->state++;
        }
        break;
    case SPIN_TURN:
        for (i = 0; i < 5; i++)
        {
            TURN_PART(banner, i)
        }
        if ((s16)--banner->timer <= 0)
            return 1;
        break;
    }
    return 0;
}

/* Loads the level and puts the brothers on their tracks, with the light as big as it gets. */
s32 old_cart_setup_step_run(struct CartStep *prevStep, struct OldCartGame *game)
{
    struct CartObj *mario;
    struct CartObj *luigi;
    struct Vec2 ref;
    struct Vec2 pos;

    old_cart_game_load_level(game);
    gSys.palMask = -1;
    mario = game->mario;
    mario->pos.y = mario->u.hero.floorY = tile_ring_ground_y(&game->tileBufs[MARIO_GROUND], mario->pos.x)
                                          << 8;
    mario->state = HERO_STATE_WAIT;
    luigi = game->luigi;
    luigi->pos.y = luigi->u.hero.floorY = tile_ring_ground_y(&game->tileBufs[LUIGI_GROUND], luigi->pos.x)
                                          << 8;
    luigi->state = HERO_STATE_WAIT;
    ref.x = SCREEN_WIDTH / 2 << 8;
    ref.y = game->luigi->pos.y;
    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    old_cart_light_set(game->light, &ref, &pos, 126);
    old_cart_light_turn_on(game->light);
    music_play(0, 1, -1);
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_VBLANK, old_cart_irq_vblank);
    set_irq_callback(IRQ_SLOT_HBLANK, old_cart_irq_hblank);
    hblank_irq_on();
    if (prevStep != NULL)
        OBJ_CALL(prevStep, destroy, 3);

    game->step =
        old_cart_ready_step_init(heap_new(sizeof(struct CartReadyStep), 1, gHeapTagOldCartNewStep, 0));
    return 1;
}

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

/* The start of a level: the title comes and goes, and the light closes in on Mario. */
s32 old_cart_ready_step_run(struct CartReadyStep *step, struct OldCartGame *game)
{
    s32 i;
    struct OldCartTitle *banner;

    old_cart_game_update_objects(game);
    switch (step->base.state)
    {
    case READY_START:
        REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
        step->unk08 = 0;
        step->base.state++;
        /* fall through */
    case READY_SHOW_TITLE:
        banner = game->title;
        for (i = 0; i < 5; i++)
            sprite_turn_on(banner->parts[i]);
        step->base.state++;
        /* fall through */
    case READY_TITLE_WAIT:
        if (old_cart_title_update(game->title) != BANNER_LEAVING)
            break;
        hero_start_run(game->mario);
        hero_start_run(game->luigi);
        if (gCartMode.bg2On)
            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
        step->bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        if (gCartMode.shade == 3)
            REG_BUF_BG2CNT &= ~BGCNT_PRIORITY_MASK;
        step->stepX = (gOldCartGame->luigi->pos.x - (SCREEN_WIDTH / 2 << 8)) / LIGHT_FRAMES;
        step->stepY = (gOldCartGame->luigi->pos.y - (SCREEN_HEIGHT / 2 << 8)) / LIGHT_FRAMES;
        step->radius = 126 << 8;
        step->shrink = ((126 - 50) << 8) / LIGHT_FRAMES;
        step->timer = LIGHT_FRAMES;
        step->base.state++;
        /* fall through */
    case READY_LIGHT:
        old_cart_title_update(game->title);
        if (--step->timer > 0)
        {
            game->flags |= CART_FLAG_JUMP_KEYS;
            old_cart_light_set_radius(game->light, step->radius >> 8);
            old_cart_light_build_rows(game->light, &game->mario->pos);
            game->light->offset.x += step->stepX;
            game->light->offset.y += step->stepY;
            step->radius -= step->shrink;
            if (step->radius <= 50 << 8)
                step->radius = 50 << 8;
            MARIO_FACE_LIGHT(game);
            break;
        }
        step->base.state++;
        /* fall through */
    case READY_GO:
        if (old_cart_title_update(game->title) == BANNER_GONE)
        {
            OBJ_CALL(&step->base, destroy, 3);
            game->step = play_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0));
        }
        break;
    }
    return 1;
}

/* The level itself: goes on to the next level or to the end of the game. */
s32 old_cart_play_step_run(struct CartStep *step, struct OldCartGame *game)
{
    s32 result;

    if (step->state == 0)
    {
        result = old_cart_game_update_objects(game);
        if (result == CART_NEXT_LEVEL)
        {
            OBJ_CALL(step, destroy, 3);
            game->step = old_cart_next_step_init(
                heap_new(sizeof(struct CartNextStep), 1, gHeapTagOldCartNewStep, 0), game);
        }
        else if (result == CART_CLEARED)
        {
            OBJ_CALL(step, destroy, 3);
            game->step = end_step_init(heap_new(sizeof(struct OldCartEndStep), 1, gHeapTagOldCartNewStep, 0));
        }
    }
    return 1;
}

struct CartStep *old_cart_next_step_init(struct CartNextStep *step, struct OldCartGame *game)
{
    s32 i;
    struct OldCartEndBanner *banner;

    step->base.state = 0;
    step->base.klass = &gOldCartNextStepClass;
    step->timer = 0;
    step->unk14 = 0;
    step->bars = 0;
    step->marioSign = find_obj(game, CART_OBJ_MARIO_SIGN);
    step->luigiSign = find_obj(game, CART_OBJ_LUIGI_SIGN);
    banner = game->endBanner;
    for (i = 0; i < 9; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_turn_on(banner->parts[i]);
    }
    return &step->base;
}

extern const u8 gHeapTagOldCartClearBanner[];

/* CartStep.state of the end of a level */
enum OldCartNextState
{
    NEXT_BANNER,
    NEXT_CHEER,
    NEXT_CLOSE,
};

/* The end of a level: the banner shows, the brothers jump, the signs turn, then the picture closes. Returns
 * 0 after * the last level. */
s32 old_cart_next_step_run(struct CartNextStep *step, struct OldCartGame *game)
{
    switch (step->base.state)
    {
    case NEXT_BANNER:
        game->flags &= ~CART_FLAG_JUMP_KEYS;
        if (old_cart_end_banner_update(game->endBanner) != 2)
            break;
        OBJ_CALL(game->mario, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(game->luigi, update, &game->tileBufs[LUIGI_GROUND], game->gravity, &game->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->marioSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->luigiSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll,
                 CART_MSG_LEVEL_END);
        step->timer = 65;
        step->base.state++;
        break;
    case NEXT_CHEER:
        MOVE_BROS(game);
        OBJ_CALL(step->marioSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll,
                 CART_MSG_FRAME);
        OBJ_CALL(step->luigiSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll,
                 CART_MSG_FRAME);
        if (--step->timer > 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars_start(&step->bars);
        step->base.state++;
        break;
    case NEXT_CLOSE:
        gOldCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        old_cart_game_free_level(game);
        music_stop(0);
        if (++game->level > 4)
        {
            REG_BUF_BLDY = 0;
            OBJ_CALL(&step->base, destroy, 3);
            return 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        game->step = setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0));
        break;
    }
    return 1;
}

/* CartStep.state of the end of the game */
enum OldCartEndState
{
    END_RUN, /* the brothers run out of the screen */
    END_CLOSE,
    END_BLACK,
    END_BANNER, /* only after the last level */
    END_BANNER_CLOSE,
};

#define END_BARS_SPEED (4 << 8)

/* The end of the game: the brothers run on out of the screen, or after the last level a banner shows; then
 * the * picture closes. Returns 0 when it is black. */
s32 old_cart_end_step_run(struct OldCartEndStep *step, struct OldCartGame *game)
{
    s32 marioX;
    s32 luigiX;

    switch (step->base.state)
    {
    case END_RUN:
        if (game->level > 3)
        {
            game->mario->sprite->rotation = 0;
            game->luigi->sprite->rotation = 0;
            step->banner = old_cart_final_banner_init(
                heap_new(sizeof(struct OldCartFinalBanner), 1, gHeapTagOldCartClearBanner, 0));
            step->base.state = END_BANNER;
            break;
        }
        MOVE_BROS(game);
        marioX = game->mario->pos.x - game->scroll.x;
        luigiX = game->luigi->pos.x - game->scroll.x;
        if (marioX < (SCREEN_WIDTH + 20) << 8 || luigiX < (SCREEN_WIDTH + 20) << 8)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars_start(&step->fade);
        step->base.state++;
        break;
    case END_CLOSE:
        gOldCartLines->barLines = step->fade >> 8;
        step->fade += END_BARS_SPEED;
        if (step->fade <= BARS_CLOSED)
            break;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case END_BLACK:
        if (--step->timer > 0)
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
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    case END_BANNER:
        old_cart_game_update_objects(game);
        if (old_cart_final_banner_update(step->banner) == 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars_start(&step->fade);
        step->base.state++;
        break;
    case END_BANNER_CLOSE:
        old_cart_game_update_objects(game);
        gOldCartLines->barLines = step->fade >> 8;
        step->fade += END_BARS_SPEED;
        if (step->fade > BARS_CLOSED)
        {
            step->timer = 60;
            step->base.state = END_BLACK;
        }
        break;
    }
    return 1;
}

struct CartStep *old_cart_ready_step_init(struct CartReadyStep *step)
{
    step->base.state = 0;
    step->base.klass = &gOldCartReadyStepClass;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 126 << 8;
    step->unk14 = 0;
    return &step->base;
}

void old_cart_step_init(struct CartStep *step)
{
    step->klass = &gOldCartStepClass;
    step->state = 0;
}

void old_cart_final_banner_destroy(struct OldCartFinalBanner *banner, u32 freeFlags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_delete(banner->parts[i]);
    }
    if (freeFlags & 1)
        heap_delete(banner);
}

void old_cart_end_banner_show(struct OldCartEndBanner *banner)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_turn_on(banner->parts[i]);
    }
}

void old_cart_end_banner_destroy(struct OldCartEndBanner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_delete(banner->parts[i]);
    }
    if (flags & 1)
        heap_delete(banner);
}

void old_cart_title_show(struct OldCartTitle *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(banner->parts[i]);
}

void old_cart_title_destroy(struct OldCartTitle *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_delete(banner->parts[i]);
    }
    if (flags & 1)
        heap_delete(banner);
}

void old_cart_pop_banner_show(struct OldCartPopBanner *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
        sprite_turn_on(banner->parts[i]);
}

void old_cart_pop_banner_destroy(struct OldCartPopBanner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (banner->parts[i] != NULL)
            sprite_delete(banner->parts[i]);
    }
    if (flags & 1)
        heap_delete(banner);
}

void old_cart_counter_stop_effect(struct OldCartCounter *counter)
{
    counter->marker->flags.bits.hidden = 1;
    counter->effect = SCORE_EFFECT_NONE;
}

/* Adds to the diamonds, but not below 0. The digits shake when it gets less, the diamond swings when it gets
 * more. */
void old_cart_counter_add(struct OldCartCounter *counter, s16 delta)
{
    if (counter->value + delta < 0)
        counter->value = 0;
    else
        counter->value = counter->value + delta;
    if (delta < 0)
    {
        counter->effectTimer = 100;
        counter->effect = SCORE_EFFECT_SHAKE;
    }
    else if (delta > 0)
    {
        counter->effectTimer = 100;
        counter->effect = SCORE_EFFECT_SWING;
    }
}

s16 old_cart_counter_get(struct OldCartCounter *counter)
{
    return counter->value;
}

void old_cart_counter_set(struct OldCartCounter *counter, s16 value)
{
    if (value < 0)
        counter->value = 0;
    else
        counter->value = value;
}

void old_cart_counter_destroy(struct OldCartCounter *counter, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (counter->digits[i] != NULL)
        {
            sprite_delete(counter->digits[i]);
        }
    }
    sprite_delete(counter->marker);
    if (flags & 1)
        heap_delete(counter);
}

/* A flame runs along the ground. */
s32 old_cart_flame_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        return 0;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        break;
    default:
        cart_obj_fall(obj, gravity);
        if (obj->pos.y > tile_ring_ground_y(ground, obj->pos.x) << 8)
            obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
        break;
    }
    return 0;
}

void old_cart_flame_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartFlameClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartFlameClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_lamp_place_sprite(void)
{
}

s32 old_cart_lamp_update(struct CartObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 1;
        break;
    }
    return 0;
}

void old_cart_lamp_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLampClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLampClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_battery_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartBatteryClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartBatteryClass;
    obj->u.battery.param = param;
    obj->u.battery.home = obj->pos;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_cheep_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartCheepClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartCheepClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* The sign on Luigi's track turns when the level ends. */
s32 old_cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ground, u16 speed, u32 unused, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = SIGN_WATCH_BROS;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    case CART_MSG_LEVEL_END:
        obj->state = SIGN_WAIT_BROS;
        break;
    default:
        switch (obj->state)
        {
        case SIGN_IDLE:
            break;
        case SIGN_WATCH_BROS:
            obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
            break;
        case SIGN_WAIT_BROS:
            cart_obj_set_anim(obj, SIGN_ANIM_ENDLESS_DONE);
            cart_obj_get_sprite(obj)->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
    }
    return 0;
}

void old_cart_luigi_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLuigiSignClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLuigiSignClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.overlay.sprite != NULL)
    {
        obj->u.overlay.sprite->x = (-scroll->x + obj->pos.x) >> 8;
        obj->u.overlay.sprite->y = (-scroll->y + obj->pos.y) >> 8;
    }
}

void old_cart_mario_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartMarioSignClass;
    if (obj->u.overlay.sprite != NULL)
    {
        sprite_delete(obj->u.overlay.sprite);
        obj->u.overlay.sprite = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* An invisible line at the end of the last level. Returns 1 a frame after both brothers have passed it. */
s32 old_cart_diamond_goal_update(struct CartObj *obj)
{
    struct CartObj *hero;
    s32 count;

    switch (obj->state)
    {
    case 0:
        return 0;
    case 1:
        count = 0;
        hero = gOldCartGame->mario;
        if (obj->pos.x - hero->pos.x < 0)
        {
            count = 1;
            hero->state = HERO_STATE_GONE;
        }
        hero = gOldCartGame->luigi;
        if (obj->pos.x - hero->pos.x < 0)
        {
            count++;
            hero->state = HERO_STATE_GONE;
        }
        if (count > 1)
            obj->state = 2;
        return 0;
    case 2:
        return 1;
    }
    return 0;
}

void old_cart_diamond_goal_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartDiamondGoalClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartDiamondGoalClass;
    obj->u.param = param;
    obj->state = 1;
    return obj;
}

/* A pole in front of the picture passes faster than the ground. When it has left the screen it comes back
 * 512 to * 1023 pixels further right. */
u32 old_cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - *scrollX < -(32 << 8))
        obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return 0;
}

/* The nearer poles are a quarter bigger. */
void old_cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = 0x100 * 5 / 4;
        cart_obj_get_sprite(obj)->scaleY = 0x100 * 5 / 4;
    }
    obj->pos.y = 160 << 8;
    OBJ_CALL(obj, showSprite);
}

void old_cart_pole_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartPoleClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartPoleClass;
    obj->u.pole.param = kind;
    obj->u.pole.drift = 0;
    obj->u.pole.unk4 = 0;
    obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

s32 old_cart_empty_obj_update(void)
{
    return 0;
}

void old_cart_empty_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartEmptyObjClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartEmptyObjClass;
    obj->u.param = param;
    return obj;
}

void old_cart_boo_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartBooClass;
    if (obj->u.boo.child != NULL)
        OBJ_CALL(obj->u.boo.child, destroy, 3);
    cart_obj_destroy(obj, flags);
}

void old_cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
}

void old_cart_late_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLateDiamondClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartLateDiamondClass;
    obj->u.param = param;
    obj->state = 0;
    return obj;
}

void old_cart_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
}

void old_cart_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartDiamondClass;
    cart_obj_destroy(obj, flags);
}

/* Mario's diamonds are a little bigger. */
struct CartObj *old_cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartDiamondClass;
    obj->u.param = kind;
    obj->state = 0;
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 0)
    {
        obj->sprite->scaleX = 0x120;
        obj->sprite->scaleY = 0x120;
    }
    return obj;
}

void old_cart_homing_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartHomingBatClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartHomingBatClass;
    obj->u.mover.param = param;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = HOMING_BAT_WAIT;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* It lets go of the ceiling and falls. */
void old_cart_ground_bat_knock_away(struct CartObj *obj, s32 gravity)
{
    obj->speedY = 100;
    obj->accelY = -gravity;
    obj->u.mover.phase = 0;
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = OLD_GROUND_BAT_FALL;
}

/* The light drives it away from Mario. */
void old_cart_ground_bat_walk_to_mario(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, OLD_ANIM_BAT_FLY);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    if (obj->pos.x > gOldCartGame->mario->pos.x)
        obj->speedX = 0x200;
    else
        obj->speedX = -0x200;
    obj->speedY = 0;
    obj->state = OLD_GROUND_BAT_KNOCKED;
}

void old_cart_ground_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartGroundBatClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartGroundBatClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.dropper.shadow != NULL)
    {
        obj->u.dropper.shadow->x = (-scroll->x + obj->pos.x) >> 8;
        obj->u.dropper.shadow->y = ((-scroll->y + obj->u.dropper.groundY) >> 8) + 8;
    }
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
}

void old_cart_dropper_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    cart_obj_get_sprite(obj)->scaleX = 0xC0;
    cart_obj_get_sprite(obj)->scaleY = 0xC0;
}

void old_cart_luigi_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartLuigiDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        sprite_delete(obj->u.dropper.shadow);
        obj->u.dropper.shadow = NULL;
    }
    cart_obj_destroy(obj, flags);
}

void old_cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        obj->u.dropper.shadow->x = (-scroll->x + obj->pos.x) >> 8;
        obj->u.dropper.shadow->y = ((-scroll->y + obj->u.dropper.groundY) >> 8) + 8;
    }
}

void old_cart_mario_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartMarioDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    if (obj->u.dropper.shadow != NULL)
    {
        sprite_delete(obj->u.dropper.shadow);
        obj->u.dropper.shadow = NULL;
    }
    cart_obj_destroy(obj, flags);
}

void old_cart_hero_reset(struct CartObj *obj)
{
    obj->sprite->rotation = 0;
}

/* Luigi runs a little slower than Mario. */
void old_cart_hero_start_run(struct CartObj *obj)
{
    if (obj->kind == CART_OBJ_MARIO)
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed;
    else
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed - 100;
    obj->state = HERO_STATE_GROUND;
}

void old_cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *ground)
{
    obj->pos.y = obj->u.hero.floorY = tile_ring_ground_y(ground, obj->pos.x) << 8;
    obj->state = HERO_STATE_WAIT;
}

void old_cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *ground)
{
    hero_keep_above_ground(obj, ground);
}

void old_cart_hero_move_by_speed(struct CartObj *obj, struct TileRing *unused, s32 extraY)
{
    cart_obj_move_by_speed(obj, extraY);
}

void old_cart_hero_clamp_y(struct CartObj *obj, s32 limit)
{
    if (obj->pos.y > limit)
    {
        obj->pos.y = limit;
        obj->speedY = 0;
    }
}

void old_cart_hero_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gOldCartHeroClass;
    if (obj->u.hero.child != NULL)
    {
        cart_obj_free_sprite(obj->u.hero.child);
        if (obj->u.hero.child != NULL)
            OBJ_CALL(obj->u.hero.child, destroy, 3);
    }
    cart_obj_destroy(obj, flags);
}

struct CartObj *old_cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 flags)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gOldCartHeroClass;
    obj->state = HERO_STATE_NONE;
    obj->u.hero.param = 0;
    obj->u.hero.flags = flags;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void old_cart_game_next_level(struct OldCartGame *game)
{
    struct CartNextStep *step = heap_new(sizeof(struct CartNextStep), 1, gHeapTagOldCartNewStep, 0);

    game->step = old_cart_next_step_init(step, game);
    old_cart_end_banner_show(game->endBanner);
}

void old_cart_game_set_step(struct OldCartGame *game, struct CartStep *step)
{
    game->step = step;
}

struct CartObj *old_cart_game_find_obj(struct OldCartGame *game, s32 kind)
{
    s32 i = 0;
    struct CartObj **slot = game->objects;
    struct CartObj *obj;

    for (; i < CART_OBJS; i++)
    {
        obj = slot[0];
        if (obj != NULL && obj->kind == kind)
            return obj;
        slot++;
    }
    return NULL;
}

struct CartObj *old_cart_game_spawn(struct OldCartGame *game, const struct CartSpawn *spawn)
{
    s32 slot = find_free_slot(game);

    return game->objects[slot] = old_cart_obj_create(game, spawn);
}

s32 old_cart_game_find_free_slot(struct OldCartGame *game)
{
    s32 slot;

    for (slot = 0; slot < CART_OBJS; slot++)
    {
        if (game->objects[slot] == NULL)
            return slot;
    }
    return -1;
}

/* Has DMA3 copy the light's lines for the interrupts, then runs the current step. The last step returns 0,
 * that ends * the game. */
void old_cart_game_update(struct OldCartGame *game)
{
    DmaCopy32(3, game->light, gOldCartLines->lines, sizeof(gOldCartLines->lines));
    if (OBJ_CALL(game->step, run, game) == 0 && game != NULL)
        old_cart_game_destroy(game, 3);
}

struct Task *old_cart_draw_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gOldCartDrawTaskClass;
    return task;
}

void old_cart_end_step_nop(void)
{
}

void old_cart_end_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

struct CartStep *old_cart_end_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartEndStepClass;
    return step;
}

void old_cart_next_step_nop(void)
{
}

void old_cart_next_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void old_cart_play_step_nop(void)
{
}

void old_cart_play_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

struct CartStep *old_cart_play_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartPlayStepClass;
    return step;
}

void old_cart_ready_step_nop(void)
{
}

void old_cart_ready_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void old_cart_setup_step_nop(void)
{
}

void old_cart_setup_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gOldCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

struct CartStep *old_cart_setup_step_init(struct CartStep *step)
{
    old_cart_step_init(step);
    step->klass = &gOldCartSetupStepClass;
    return step;
}

/* Makes an object from its entry in the level. It gets its sprite later. */
struct CartObj *cart_obj_init(struct CartObj *obj, const struct CartSpawn *spawn)
{
    obj->klass = &gCartObjClass;
    obj->pos.x = obj->prev.x = spawn->x << 8;
    obj->pos.y = obj->prev.y = spawn->y << 8;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->accelX = 0;
    obj->accelY = 0;
    obj->state = 0;
    obj->kind = spawn->kind;
    obj->variant = spawn->variant;
    obj->spriteBank = spawn->spriteBank;
    obj->width = spawn->width;
    obj->height = spawn->height;
    obj->spriteId = spawn->spriteId;
    obj->anim = spawn->anim;
    obj->depth = spawn->depth;
    obj->priority = spawn->priority;
    obj->sprite = NULL;
    obj->flags = 0;
    return obj;
}

/* Nothing happens when it already has its sprite or has none at all. */
void cart_obj_create_sprite(struct CartObj *obj, u32 unused)
{
    struct Sprite *sprite;

    sprite = obj->sprite;
    if (sprite != NULL)
        return;
    if (obj->spriteId == CART_SPRITE_NONE)
        return;
    obj->sprite = sprite_new(obj->spriteBank, obj->spriteId, 0, -1, -1, -1, -1);
    obj->sprite->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->sprite, obj->priority);
    obj->sprite->x = obj->pos.x >> 8;
    obj->sprite->y = obj->pos.y >> 8;
    sprite_set_anim(obj->sprite, obj->anim, -1, NULL, (u32)sprite);
}

struct Sprite *cart_obj_get_sprite(struct CartObj *obj)
{
    return obj->sprite;
}

void cart_obj_hide_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_off(obj->sprite);
}

void cart_obj_show_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_on(obj->sprite);
}

void cart_obj_nop(void)
{
}

void cart_obj_init_class(struct CartObj *obj)
{
    obj->klass = &gCartObjClass;
}

void cart_obj_set_anim(struct CartObj *obj, s16 kind)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite != NULL && sprite->anim != kind)
        sprite_set_anim(sprite, kind, 0, NULL, 0);
}

void cart_obj_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    if (obj->sprite != NULL)
    {
        obj->sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Sets the speed to how far it moved since the last call. */
void cart_obj_update_speed(struct CartObj *obj)
{
    s32 x = obj->pos.x;
    s32 y;

    obj->speedX = x - obj->prev.x;
    y = obj->pos.y;
    obj->speedY = y - obj->prev.y;
    obj->prev.x = x;
    obj->prev.y = y;
}

void cart_obj_move_by_speed(struct CartObj *obj, s32 extraY)
{
    obj->pos.x += obj->speedX;
    obj->pos.y = obj->pos.y + obj->speedY + extraY;
}

void cart_obj_free_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_delete(obj->sprite);
        obj->sprite = NULL;
    }
}

void cart_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartObjClass;
    cart_obj_free_sprite(obj);
    if (flags & 1)
        heap_delete(obj);
}

/* Nothing uses the second flag. */
void cart_obj_clear_flag_2(struct CartObj *obj)
{
    obj->flags &= 0xFD;
}

void cart_obj_set_flag_2(struct CartObj *obj)
{
    obj->flags |= 2;
}

u8 cart_obj_test_flag_2(struct CartObj *obj)
{
    return obj->flags & 2;
}

void cart_obj_clear_near(struct CartObj *obj)
{
    obj->flags &= ~CART_OBJ_NEAR_SCREEN;
}

void cart_obj_set_near(struct CartObj *obj)
{
    obj->flags |= CART_OBJ_NEAR_SCREEN;
}

u32 cart_obj_is_near(struct CartObj *obj)
{
    return obj->flags & CART_OBJ_NEAR_SCREEN;
}
