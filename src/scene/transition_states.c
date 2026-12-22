/* The steps of the mine cart game: the title and the light at the start of a level, the level itself, its
 * end, GAME OVER and the tutorial. The second half holds the counter and the constructors, destructors and
 * small methods of the game's objects. */

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/cart_mode.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "struct/sys.h"
#include "actor/hero_chasers.h"
#include "actor/light_chaser.h"
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "minigame/jump_rope.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "scene/char_walker.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/lang_text.h"
#include "scene/digit_counter.h"
#include "struct/cart_obj.h"
#include "struct/task.h"

/* One frame of the title of a level: it slides in, holds for a second and leaves to the right. */
u32 cart_title_update(struct CartTitle *title)
{
    switch ((s16)title->state)
    {
    case TITLE_NONE:
        return TITLE_BUSY;
    case TITLE_SLIDE_IN:
        title->speed -= title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;
        if (title->speed >= 0)
            return TITLE_BUSY;
        title->timer = 0;
        title->state++;
        /* fall through */
    case TITLE_HOLD:
        title->timer++;
        if ((s16)title->timer >= 60)
        {
            play_sound(SOUND_CART_START, -1);
            title->timer = 0;
            title->state++;
            return TITLE_LEAVES;
        }
        return TITLE_BUSY;
    case TITLE_SLIDE_OUT:
        title->speed += title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;
        if (title->x < SCREEN_WIDTH << 8)
            return TITLE_BUSY;
        sprite_delete(title->sprite);
        title->sprite = NULL;
        return TITLE_GONE;
    }
    return TITLE_BUSY;
}

/* Shows the title in the game's language. */
void cart_title_start(struct CartTitle *title)
{
    title->sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
    switch (gSys.lang)
    {
    case 0:
        sprite_set_anim(title->sprite, 0x1C, -1, NULL, 0);
        break;
    case 1:
        sprite_set_anim(title->sprite, 0x1D, -1, NULL, 0);
        break;
    case 2:
        sprite_set_anim(title->sprite, 0x1E, -1, NULL, 0);
        break;
    case 3:
        sprite_set_anim(title->sprite, 0x1F, -1, NULL, 0);
        break;
    case 4:
        sprite_set_anim(title->sprite, 0x20, -1, NULL, 0);
        break;
    default:
        sprite_set_anim(title->sprite, 0x1B, -1, NULL, 0);
        break;
    }
    sprite_turn_on(title->sprite);
    title->sprite->x = title->x >> 8;
    title->sprite->y = title->y >> 8;
    title->state = TITLE_SLIDE_IN;
}

/* The level is played. */
struct CartPlayStep
{
    struct CartStep base;
    s32 bars; /* 8.8: height of the black bars that close the picture (so in the others) */
};

/* The end of the last level */
struct CartClearStep
{
    struct CartStep base;
    u32 unk08;
    s32 bars;
    s32 timer;
    struct ZoomBanner *banner; /* in level 1 and the endless mode; else NULL */
};

/* GAME OVER */
struct CartGameOverStep
{
    struct CartStep base;
    struct DropBanner *endlessBanner; /* in the endless mode, else NULL */
    struct DropBanner *banner;        /* in the levels 1-5, else NULL */
    s32 bars;
    s32 timer;
};

/* CartStep.state of the tutorial. *_TEXT shows a text, *_READ waits until it was read; after a failed exercise
 * black bars close and open the picture (*_CLOSE, *_OPEN). */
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

/* The tutorial. The saved values are those from before the exercise. */
struct CartTutorialStep
{
    struct CartStep base;
    s32 timer;
    struct Vec2 savedMario;
    struct Vec2 savedLuigi;
    s32 savedCounter;
    struct Vec2 savedMarioDropper;
    struct Vec2 savedLuigiDropper;
    struct DialogWindow *window;
    u8 filler34[4];
    struct CartObj *mark; /* what to take; the exercise fails 48 pixels behind it */
    s32 savedScale;       /* the light's */
    s32 bars;
    struct Vec2 savedGuide;
    struct CartObj *guide; /* explains; the texts appear at it */
};

/* --- Methods the steps have inline; the functions of the same names (cart_*) are further down --- */

/* The first object of a kind (enum CartObjKind), NULL: none */
static inline struct CartObj *find_obj(struct CartGame *game, s32 kind)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (game->objects[i] != NULL && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return NULL;
}

static inline struct CartObj *find_variant(struct CartGame *game, s32 kind, s32 variant)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (game->objects[i] != NULL && game->objects[i]->kind == kind &&
            game->objects[i]->variant == variant)
            return game->objects[i];
    }
    return NULL;
}

/* Index of a free entry in the list of objects, -1: none */
static inline s32 find_free_slot(struct CartGame *game)
{
    s32 i;

    for (i = 0; i < CART_OBJS; i++)
    {
        if (game->objects[i] == NULL)
            return i;
    }
    return -1;
}

static inline void hero_set_pos(struct CartObj *hero, struct Vec2 *pos)
{
    hero->pos = *pos;
    hero->prev = *pos;
}

static inline u32 hero_in_air(struct CartObj *hero)
{
    s32 y = hero->pos.y;
    s32 floorY = hero->u.hero.floorY;

    return y < floorY;
}

static inline void hero_reset(struct CartObj *hero)
{
    hero->sprite->rotation = 0;
    hero->sprite->flags.bits.hidden = 0;
    hero->u.hero.flags &= 0xFFFF & ~HERO_FLAG_HURT;
    hero->speedX = 0;
}

static inline void hero_move_by_speed(struct CartObj *hero, s32 gravity)
{
    cart_obj_move_by_speed(hero, gravity);
}

static inline void hero_keep_above_ground(struct CartObj *hero, struct TileRing *ground)
{
    s32 y = tile_ring_ground_y(ground, hero->pos.x) << 8;

    hero->u.hero.floorY = y;
    if (hero->pos.y > y)
    {
        hero->pos.y = y;
        hero->speedX = hero->pos.x - hero->prev.x;
        hero->speedY = y - hero->prev.y;
        hero->prev.x = hero->pos.x;
        hero->prev.y = y;
    }
    else
    {
        cart_obj_update_speed(hero);
    }
}

static inline void hero_show_won(struct CartObj *hero)
{
    if (hero->kind == CART_OBJ_MARIO)
        cart_obj_set_anim(hero, CART_ANIM_MARIO_WON);
    else
        cart_obj_set_anim(hero, CART_ANIM_LUIGI_WON);
}

static inline void hero_show_lost(struct CartObj *hero)
{
    if (hero->kind == CART_OBJ_MARIO)
        cart_obj_set_anim(hero, CART_ANIM_MARIO_LOST);
    else
        cart_obj_set_anim(hero, CART_ANIM_LUIGI_LOST);
}

/* Puts a dropper back to where it waits. */
static inline void dropper_set_pos(struct CartObj *dropper, struct Vec2 *pos)
{
    dropper->pos = *pos;
    dropper->prev = *pos;
    dropper->speedX = 0;
    dropper->speedY = 0;
    dropper->state = DROP_STATE_IDLE;
}

static inline u32 guide_stands(struct CartObj *guide)
{
    return guide->state == GUIDE_STAND;
}

static inline s32 counter_get(struct CartCounter *counter)
{
    return (s16)counter->value;
}

static inline void counter_set(struct CartCounter *counter, s16 value)
{
    if (value < 0)
        counter->value = 0;
    else
        counter->value = value;
    cart_counter_show(counter);
}

static inline void counter_delete(struct CartCounter *counter)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (counter->digits[i] != NULL)
            sprite_delete(counter->digits[i]);
    }
    heap_delete(counter);
}

/* Puts the light around Mario. */
static inline void light_mario(struct CartGame *game)
{
    struct Vec2 pos;

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_follow_mario(game->light, &pos);
}

/* Blends BG2, the darkness, over the picture, or switches it off. */
static inline void set_blend(s32 on)
{
    if (on != 0)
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

static inline struct CartStep *play_step_init(struct CartPlayStep *step)
{
    cart_step_init(&step->base);
    step->base.klass = &gCartPlayStepClass;
    step->bars = 0;
    return &step->base;
}

static inline struct CartStep *clear_step_init(struct CartClearStep *step)
{
    cart_step_init(&step->base);
    step->base.klass = &gCartClearStepClass;
    step->banner = NULL;
    return &step->base;
}

static inline struct CartStep *setup_step_init(struct CartStep *step)
{
    cart_step_init(step);
    step->klass = &gCartSetupStepClass;
    return step;
}

/* --- The black bars that close the picture and how the game leaves the screen --- */

#define BARS_CLOSED (SCREEN_HEIGHT / 2 << 8) // they meet in the middle
#define BARS_SPEED (2 << 8)

/* Starts closing the picture; the step then counts `bars` up. */
static inline void bars_start(s32 *bars)
{
    *bars = 0;
    gCartLines->barLines = 0;
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);
    hblank_irq_on();
}

/* The picture is open again. */
static inline void bars_end(void)
{
    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);
    hblank_irq_on();
}

#define BLDCNT_DARKEN_ALL (BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN)
#define BLDY_BLACK 0x1F

/* Makes the screen black at once. */
static inline void black_out(void)
{
    REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = BLDY_BLACK;
    REG_BLDY = REG_BUF_BLDY;
    BG_PALETTE(0)[0] = 0;
}

/* What the game leaves for the screen after it: the normal picture or a black one */
static inline void leave_screen(void)
{
    if (gCartMode.keepBlend)
    {
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
    }
    else
    {
        black_out();
    }
}

extern const u8 gHeapTagCartTutorialStep[];
extern const u8 gHeapTagCartReadyStep[];

/* The first step of a level: loads it, puts the brothers on their tracks and starts the tutorial or the
 * level. */
s32 cart_setup_step_run(struct CartStep *step, struct CartGame *game)
{
    struct CartObj *mario;
    struct CartObj *luigi;
    struct Vec2 centre;
    struct Vec2 pos;

    cart_game_load_level(game);
    gSys.palMask = -1;
    mario = game->mario;
    mario->pos.y = mario->u.hero.floorY = tile_ring_ground_y(&game->tileBufs[MARIO_GROUND], mario->pos.x)
                                          << 8;
    mario->state = HERO_STATE_WAIT;
    luigi = game->luigi;
    luigi->pos.y = luigi->u.hero.floorY = tile_ring_ground_y(&game->tileBufs[LUIGI_GROUND], luigi->pos.x)
                                          << 8;
    luigi->state = HERO_STATE_WAIT;

    centre.x = SCREEN_WIDTH / 2 << 8;
    centre.y = game->luigi->pos.y;
    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_set(game->light, &centre, &pos, 50);
    cart_light_grow_to(game->light, 0xFE01);
    cart_light_turn_on(game->light);
    music_play(0, MUSIC_CART, -1);

    hblank_irq_off();
    set_irq_callback(IRQ_SLOT_VBLANK, cart_irq_vblank);
    set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank);
    hblank_irq_on();

    if (step != NULL)
        OBJ_CALL(step, destroy, 3);
    if (game->level == 0)
    {
        set_blend(game->flags & CART_FLAG_BLEND);
        cart_light_turn_off(game->light);
        game->step = cart_tutorial_step_init(
            heap_new(sizeof(struct CartTutorialStep), 1, gHeapTagCartTutorialStep, 0));
    }
    else
    {
        game->step =
            cart_ready_step_init(heap_new(sizeof(struct CartReadyStep), 1, gHeapTagCartReadyStep, 0));
    }
    return 1;
}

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

extern const u8 gHeapTagCartPlayStep[];
struct CartGame;

/* The start of a level: the title comes and goes, and the light closes in on the brothers. */
s32 cart_ready_step_run(struct CartReadyStep *step, struct CartGame *game)
{
    cart_game_update_objects(game);
    switch (step->base.state)
    {
    case READY_BLEND:
        set_blend(game->flags & CART_FLAG_BLEND);
        step->base.state++;
        /* fall through */
    case READY_TITLE:
        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        cart_title_start(game->title);
        step->base.state++;
        /* fall through */
    case READY_TITLE_WAIT:
        if (cart_title_update(game->title) != TITLE_LEAVES)
            break;
        step->bg2Priority = REG_BUF_BG2CNT & BGCNT_PRIORITY_MASK;
        step->stepX = (gCartGame->luigi->pos.x - (SCREEN_WIDTH / 2 << 8)) / LIGHT_FRAMES;
        step->stepY = (gCartGame->luigi->pos.y - (SCREEN_HEIGHT / 2 << 8)) / LIGHT_FRAMES;
        step->radius = 160 << 8;
        step->shrink = ((160 - 50) << 8) / LIGHT_FRAMES;
        step->timer = 30;
        step->base.state++;
        /* fall through */
    case READY_LIGHT:
        if (cart_title_update(game->title) != TITLE_GONE)
        {
            if (step->radius <= 50 << 8)
                step->radius = 50 << 8;
            cart_light_build_rows(game->light, &game->mario->pos);
            game->light->offset.x += step->stepX;
            game->light->offset.y += step->stepY;
            step->radius -= step->shrink;
            MARIO_FACE_LIGHT(game);
            break;
        }
        step->base.state++;
        /* fall through */
    case READY_GO:
        cart_game_set_stopped(game, 0);
        OBJ_CALL(&step->base, destroy, 3);
        if (game->level == 0)
        {
            cart_light_turn_off(game->light);
            game->step = cart_tutorial_step_init(
                heap_new(sizeof(struct CartTutorialStep), 1, gHeapTagCartTutorialStep, 0));
        }
        else
        {
            game->step = play_step_init(heap_new(sizeof(struct CartPlayStep), 1, gHeapTagCartPlayStep, 0));
        }
        break;
    }
    return 1;
}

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

extern const struct CartLevel gCartLevels[];

extern const u8 gHeapTagCartClearStep[];
extern const u8 gHeapTagCartGameOverStep[];
extern const u8 gHeapTagCartNextStep[];

struct TileRing;

/* The level is played until it is won or lost. The question whether to quit pauses it. */
s32 cart_play_step_run(struct CartPlayStep *step, struct CartGame *game)
{
    s32 result;

    switch (step->base.state)
    {
    case PLAY_RUN:
        result = cart_game_update_objects(game);
        if (result != CART_PLAYING)
            cart_save_results();
        if (result == CART_NEXT_LEVEL)
        {
            if (gCartMode.level >= CART_LEVEL_ENDLESS && gCartGame->level >= 5)
            {
                game_var_write(CART_VAR_WON, 1);
                OBJ_CALL(&step->base, destroy, 3);
                game->step =
                    clear_step_init(heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0));
            }
            else
            {
                OBJ_CALL(&step->base, destroy, 3);
                game->step = cart_next_step_init(
                    heap_new(sizeof(struct CartNextStep), 1, gHeapTagCartNextStep, 0), game);
            }
        }
        else if (result == CART_CLEARED)
        {
            game_var_write(CART_VAR_WON, 1);
            OBJ_CALL(&step->base, destroy, 3);
            game->step = clear_step_init(heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0));
            return 1;
        }
        else if (result == CART_LOST)
        {
            if (gCartMode.level >= CART_LEVEL_ENDLESS)
            {
                if (counter_get(gCartGame->counter) == 0)
                    game_var_write(CART_VAR_WON, 0);
                else
                    game_var_write(CART_VAR_WON, 1);
            }
            else
            {
                game_var_write(CART_VAR_WON, 0);
            }
            OBJ_CALL(&step->base, destroy, 3);
            game->step = cart_game_over_step_init(
                heap_new(sizeof(struct CartGameOverStep), 1, gHeapTagCartGameOverStep, 0));
            return 1;
        }
        break;

    case PLAY_QUIT_CLEAR_BG0:
        tile_ring_free_buffers(&game->tileBufs[CART_BACK]);
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        game->flags &= 0xFFFF & ~CART_FLAG_BG0;
        step->base.state++;
        break;

    case PLAY_QUIT_OPEN:
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        STORE_NEW(
            game->window,
            window_obj_setup(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 28, 13));
        window_set_sound(game->window, SOUND_CART_WINDOW);
        win_set_layout(game->window, LANG_TEXT(TEXT_CART_QUIT), 53, 61);
        step->base.state++;
        break;

    case PLAY_QUIT_ASK:
        result = obj_flush_anim(game->window);
        if (result != -1)
        {
            obj_release_and_flush(game->window, 0);
            if (result == 1)
            {
                step->base.state = PLAY_LEAVE;
            }
            else if (result == 2 || result == 999)
            {
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                step->base.state++;
            }
        }
        break;

    case PLAY_QUIT_CLOSE:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        step->base.state++;
        break;

    case PLAY_QUIT_RESTORE_BG0:
        tile_ring_init_packed(&game->tileBufs[CART_BACK], gCartLevels[game->level].mapBack, 96, 32, 0, 0,
                              (u32)BG_MAP(28), NULL);
        tile_ring_copy_to_vram(&game->tileBufs[CART_BACK]);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        game->flags |= CART_FLAG_BG0;
        step->base.state = PLAY_RUN;
        break;

    case PLAY_LEAVE:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        bars_start(&step->bars);
        step->base.state = PLAY_LEAVE_CLOSE;
        break;

    case PLAY_LEAVE_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += 2 << 8;
        if (step->bars <= BARS_CLOSED)
            break;
        game_var_write(CART_VAR_WON, 0);
        leave_screen();
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }
    return 1;
}

/* Slides the window down out of the screen. */
static inline void window_slide_out(struct DialogWindow *window)
{
    obj_slide_setup(window, 0, SCREEN_HEIGHT, 30);
}

/* The brothers' places before an exercise; when it fails they start over from there. */
#define SAVE_BROS(step, game)                \
    (step)->savedMario = (game)->mario->pos; \
    (step)->savedLuigi = (game)->luigi->pos

#define PUT_BROS_BACK(step, game)                     \
    (game)->light->offset.x = 0;                      \
    (game)->light->offset.y = 0;                      \
    light_mario(game);                                \
    hero_set_pos((game)->mario, &(step)->savedMario); \
    hero_set_pos((game)->luigi, &(step)->savedLuigi)

#define ALLOW_JUMPS()                                              \
    gCartGame->mario->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP; \
    gCartGame->luigi->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP

#define FORBID_JUMPS()                                   \
    gCartGame->mario->u.hero.flags |= HERO_FLAG_NO_JUMP; \
    gCartGame->luigi->u.hero.flags |= HERO_FLAG_NO_JUMP

/* The tutorial: explains the light, the jumps, the diamonds, the droppers and the batteries one after the
 * other, and repeats each exercise until it works. */
s32 cart_tutorial_step_run(struct CartTutorialStep *step, struct CartGame *game)
{
    struct CartCounter *counter;
    struct CartStep **next;

    switch (step->base.state)
    {
    case TUTORIAL_START:
        step->window = game->window;
        cart_game_set_stopped(game, 1);
        cart_light_turn_off(game->light);
        cart_light_allow_change(game->light, 0);
        game->light->flags |= CART_LIGHT_NO_WOBBLE;
        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        REG_BUF_BG0CNT &= ~BGCNT_PRIORITY_MASK;
        step->base.state = TUTORIAL_PRACTICE_WAIT;
        /* fall through */
    case TUTORIAL_PRACTICE_WAIT:
        step->timer = 60;
        step->base.state = TUTORIAL_PRACTICE_TEXT;
        break;
    case TUTORIAL_PRACTICE_TEXT:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_PRACTICE));
        step->base.state = TUTORIAL_LIGHT_FIRST_TEXT;
        break;
    case TUTORIAL_LIGHT_FIRST_TEXT:
        if (cart_tutorial_text_running(step) != 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LIGHT_FIRST));
        step->base.state++;
        break;
    case TUTORIAL_LIGHT_HIDE_TEXT:
        if (cart_tutorial_text_running(step) != 0)
            break;
        window_slide_out(game->window);
        step->timer = 30;
        step->base.state = TUTORIAL_LIGHT_HIDE;
        /* fall through */
    case TUTORIAL_LIGHT_HIDE:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        step->base.state = TUTORIAL_LIGHT_ON;
        break;
    case TUTORIAL_LIGHT_ON:
    {
        struct Vec2 pos;

        if ((gSys.keys[0].pressed & A_BUTTON) == 0)
            break;
        play_sound(SOUND_CART_LIGHT_ON, -1);
        game->light->offset.x += 60 << 8;
        VEC2_COPY(&pos, &game->mario->pos);
        pos.x -= game->scroll.x;
        pos.y -= game->scroll.y;
        cart_light_follow_mario(game->light, &pos);
        cart_light_turn_on(game->light);
        obj_release_and_flush(game->window, 1);
        step->timer = 60;
        step->base.state = TUTORIAL_LIGHT_MOVE_TEXT;
        break;
    }
    case TUTORIAL_LIGHT_MOVE_TEXT:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_MOVE_LIGHT));
        step->base.state = TUTORIAL_LIGHT_MOVE_READ;
        break;
    case TUTORIAL_LIGHT_MOVE_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        game->flags |= CART_FLAG_LIGHT_KEYS;
        window_slide_out(game->window);
        step->timer = 180;
        step->base.state++;
        /* fall through */
    case TUTORIAL_LIGHT_MOVE:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_LIGHT_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LIGHT_LUIGI));
        step->base.state++;
        break;
    case TUTORIAL_LIGHT_LUIGI_READ:
        if (obj_flush_anim(game->window) != 0)
            break;
        game->flags |= CART_FLAG_LIGHT_KEYS;
        window_slide_out(game->window);
        step->base.state++;
        break;
    case TUTORIAL_LIGHT_LUIGI:
    {
        struct Vec2 pos;
        struct Vec2 *ofs;
        s32 dx;
        s32 dy;

        obj_slide_advance(game->window);
        VEC2_COPY(&pos, &game->mario->pos);
        pos.x += cart_light_get_offset(game->light)->x;
        ofs = cart_light_get_offset(game->light);
        pos.y += ofs->y;
        dx = game->luigi->pos.x - pos.x;
        dy = game->luigi->pos.y - pos.y;
        if (SQRT(dx * dx + dy * dy) >= 16 << 8)
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_LIGHT_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LIGHT_DONE));
        step->base.state++;
        break;
    }
    case TUTORIAL_LIGHT_DONE_READ:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case TUTORIAL_JUMPS_TEXT:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_NOW_JUMPS));
        step->base.state++;
        break;
    case TUTORIAL_JUMPS_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        step->base.state = TUTORIAL_MARIO_JUMP_TEXT;
        break;
    case TUTORIAL_MARIO_JUMP_TEXT:
        FORBID_JUMPS();
        cart_game_set_stopped(game, 0);
        cart_game_set_stopped(game, 1);
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_MARIO_JUMP));
        step->base.state++;
        break;
    case TUTORIAL_MARIO_JUMP_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        window_slide_out(game->window);
        step->timer = 30;
        step->base.state++;
        break;
    case TUTORIAL_MARIO_JUMP:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= CART_FLAG_JUMP_KEYS;
        ALLOW_JUMPS();
        if (hero_in_air(game->luigi))
        {
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_WRONG_BROTHER));
            game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
            step->base.state = TUTORIAL_NOT_LUIGI;
            break;
        }
        if (hero_in_air(game->mario))
            step->base.state = TUTORIAL_MARIO_JUMP_LAND;
        break;
    case TUTORIAL_NOT_LUIGI:
        obj_flush_anim(game->window);
        if (hero_in_air(game->luigi))
            break;
        step->base.state = TUTORIAL_MARIO_JUMP_TEXT;
        break;
    case TUTORIAL_MARIO_JUMP_LAND:
        if (hero_in_air(game->mario))
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
        FORBID_JUMPS();
        step->base.state++;
        /* fall through */
    case TUTORIAL_LUIGI_JUMP_WAIT:
        step->base.state++;
        /* fall through */
    case TUTORIAL_LUIGI_JUMP_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LUIGI_JUMP));
        step->base.state++;
        /* fall through */
    case TUTORIAL_LUIGI_JUMP_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        window_slide_out(game->window);
        step->timer = 30;
        step->base.state++;
        /* fall through */
    case TUTORIAL_LUIGI_JUMP:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= CART_FLAG_JUMP_KEYS;
        ALLOW_JUMPS();
        if (hero_in_air(game->mario))
        {
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_WRONG_BROTHER));
            game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
            step->base.state++;
            break;
        }
        if (hero_in_air(game->luigi))
            step->base.state = TUTORIAL_LUIGI_JUMP_LAND;
        break;
    case TUTORIAL_NOT_MARIO:
        obj_flush_anim(game->window);
        if (hero_in_air(game->mario))
            break;
        step->base.state = TUTORIAL_LUIGI_JUMP_TEXT;
        break;
    case TUTORIAL_LUIGI_JUMP_LAND:
        if (hero_in_air(game->luigi))
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_JUMPS_DONE));
        step->base.state++;
        /* fall through */
    case TUTORIAL_JUMPS_DONE_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        step->base.state = TUTORIAL_DIAMONDS_TEXT;
        break;
    case TUTORIAL_DIAMONDS_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_NOW_DIAMONDS));
        step->base.state++;
        /* fall through */
    case TUTORIAL_DIAMONDS_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        step->base.state = TUTORIAL_MARIO_DIAMOND_TEXT;
        break;
    case TUTORIAL_MARIO_DIAMOND_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_MARIO_DIAMOND));
        step->base.state++;
        /* fall through */
    case TUTORIAL_MARIO_DIAMOND_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        window_slide_out(game->window);
        step->base.state = TUTORIAL_MARIO_DIAMOND_START;
        break;
    case TUTORIAL_MARIO_DIAMOND_START:
        cart_game_set_stopped(game, 0);
        game->mario->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        game->luigi->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        SAVE_BROS(step, game);
        step->mark = find_variant(game, CART_OBJ_DIAMOND, 0);
        step->savedGuide = step->guide->pos;
        step->timer = 90;
        step->base.state++;
        /* fall through */
    case TUTORIAL_MARIO_DIAMOND:
        obj_slide_advance(game->window);
        if (game->mario->pos.x > step->mark->pos.x + (48 << 8))
        {
            cart_game_set_stopped(game, 1);
            if (!guide_stands(step->guide))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_FAILED));
            step->base.state = TUTORIAL_MARIO_DIAMOND_FAILED;
            break;
        }
        if (counter_get(game->counter) != 1)
            break;
        cart_game_set_stopped(game, 1);
        if (!guide_stands(step->guide))
            break;
        step->base.state++;
        break;
    case TUTORIAL_MARIO_DIAMOND_TAKEN:
        step->mark = find_variant(game, CART_OBJ_DIAMOND, 1);
        step->base.state = TUTORIAL_LUIGI_DIAMOND_TEXT;
        break;
    case TUTORIAL_MARIO_DIAMOND_FAILED:
        if (cart_tutorial_text_running(step) != 0)
            break;
        bars_start(&step->bars);
        step->base.state = TUTORIAL_MARIO_DIAMOND_CLOSE;
        break;
    case TUTORIAL_MARIO_DIAMOND_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        obj_release_and_flush(game->window, 1);
        PUT_BROS_BACK(step, game);
        step->guide->pos = step->savedGuide;
        step->base.state = TUTORIAL_MARIO_DIAMOND_OPEN;
        break;
    case TUTORIAL_MARIO_DIAMOND_OPEN:
        gCartLines->barLines = step->bars >> 8;
        step->bars -= BARS_SPEED;
        if (step->bars >= 0)
            break;
        bars_end();
        step->base.state = TUTORIAL_DIAMONDS_TEXT;
        break;
    case TUTORIAL_LUIGI_DIAMOND_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LUIGI_DIAMOND));
        step->base.state++;
        break;
    case TUTORIAL_LUIGI_DIAMOND_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        window_slide_out(game->window);
        SAVE_BROS(step, game);
        step->savedGuide = step->guide->pos;
        cart_game_set_stopped(game, 0);
        step->base.state++;
        break;
    case TUTORIAL_LUIGI_DIAMOND:
        obj_slide_advance(game->window);
        if (game->luigi->pos.x > step->mark->pos.x + (48 << 8))
        {
            cart_game_set_stopped(game, 1);
            if (!guide_stands(step->guide))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_FAILED));
            step->base.state = TUTORIAL_LUIGI_DIAMOND_FAILED;
            break;
        }
        if (counter_get(game->counter) != 2)
            break;
        cart_game_set_stopped(game, 1);
        if (!guide_stands(step->guide))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_DIAMONDS_DONE));
        step->base.state++;
        break;
    case TUTORIAL_DIAMONDS_DONE_READ:
        if (cart_tutorial_text_running(step) != 0)
            break;
        step->base.state = TUTORIAL_DROPPERS_TEXT;
        break;
    case TUTORIAL_LUIGI_DIAMOND_FAILED:
        if (cart_tutorial_text_running(step) != 0)
            break;
        bars_start(&step->bars);
        step->base.state++;
        break;
    case TUTORIAL_LUIGI_DIAMOND_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        obj_release_and_flush(game->window, 1);
        PUT_BROS_BACK(step, game);
        step->guide->pos = step->savedGuide;
        step->base.state++;
        break;
    case TUTORIAL_LUIGI_DIAMOND_OPEN:
        gCartLines->barLines = step->bars >> 8;
        step->bars -= BARS_SPEED;
        if (step->bars >= 0)
            break;
        bars_end();
        step->base.state = TUTORIAL_LUIGI_DIAMOND_TEXT;
        break;
    case TUTORIAL_DROPPERS_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_DANGERS));
        step->base.state++;
        /* fall through */
    case TUTORIAL_DROPPERS_READ:
        if (obj_flush_anim(game->window) != 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_DODGE));
        step->base.state++;
        /* fall through */
    case TUTORIAL_DROPPERS_START:
        if (obj_flush_anim(game->window) != 0)
            break;
        SAVE_BROS(step, game);
        step->savedCounter = counter_get(game->counter);
        step->savedMarioDropper = find_obj(game, CART_OBJ_MARIO_DROPPER)->pos;
        step->savedLuigiDropper = find_obj(game, CART_OBJ_LUIGI_DROPPER)->pos;
        step->savedGuide = step->guide->pos;
        step->timer = 660;
        cart_game_set_stopped(game, 0);
        window_slide_out(game->window);
        step->base.state++;
        break;
    case TUTORIAL_DROPPERS:
        obj_slide_advance(game->window);
        if (--step->timer < 0)
        {
            cart_game_set_stopped(game, 1);
            if (!guide_stands(step->guide))
                break;
            step->base.state = TUTORIAL_BATTERY_START;
            break;
        }
        if (counter_get(game->counter) != 0)
            break;
        cart_game_set_stopped(game, 1);
        if (!guide_stands(step->guide))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_FAILED));
        step->base.state++;
        break;
    case TUTORIAL_DROPPERS_FAILED:
        if (cart_tutorial_text_running(step) != 0)
            break;
        bars_start(&step->bars);
        step->base.state++;
        break;
    case TUTORIAL_DROPPERS_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        obj_release_and_flush(game->window, 1);
        dropper_set_pos(find_obj(game, CART_OBJ_MARIO_DROPPER), &step->savedMarioDropper);
        dropper_set_pos(find_obj(game, CART_OBJ_LUIGI_DROPPER), &step->savedLuigiDropper);
        PUT_BROS_BACK(step, game);
        counter_set(game->counter, step->savedCounter);
        step->guide->pos = step->savedGuide;
        step->base.state++;
        break;
    case TUTORIAL_DROPPERS_OPEN:
        gCartLines->barLines = step->bars >> 8;
        step->bars -= BARS_SPEED;
        if (step->bars >= 0)
            break;
        bars_end();
        step->base.state = TUTORIAL_DROPPERS_TEXT;
        break;
    case TUTORIAL_BATTERY_START:
        SAVE_BROS(step, game);
        step->savedScale = cart_light_get_scale(game->light);
        step->savedGuide = step->guide->pos;
        step->base.state = TUTORIAL_BATTERY_TEXT;
        break;
    case TUTORIAL_BATTERY_TEXT:
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_BATTERY));
        step->mark = find_obj(game, CART_OBJ_BATTERY);
        step->base.state++;
        break;
    case TUTORIAL_BATTERY_READ:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        cart_light_allow_change(game->light, 1);
        cart_game_set_stopped(game, 0);
        game->light->flags &= ~CART_LIGHT_GROWING;
        step->base.state++;
        /* fall through */
    case TUTORIAL_BATTERY:
        if (game->mario->pos.x > step->mark->pos.x + (48 << 8))
        {
            cart_game_set_stopped(game, 1);
            if (!guide_stands(step->guide))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_FAILED));
            step->base.state++;
            break;
        }
        if ((game->light->flags & CART_LIGHT_GROWING) == 0)
            break;
        step->timer = 20;
        step->base.state = TUTORIAL_OVER_TEXT;
        break;
    case TUTORIAL_BATTERY_FAILED:
        if (obj_flush_anim(game->window) != 0)
            break;
        bars_start(&step->bars);
        step->base.state++;
        break;
    case TUTORIAL_BATTERY_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        obj_release_and_flush(game->window, 1);
        PUT_BROS_BACK(step, game);
        game->light->scale = step->savedScale;
        step->guide->pos = step->savedGuide;
        step->base.state = TUTORIAL_BATTERY_OPEN;
        break;
    case TUTORIAL_BATTERY_OPEN:
        gCartLines->barLines = step->bars >> 8;
        step->bars -= BARS_SPEED;
        if (step->bars >= 0)
            break;
        bars_end();
        step->base.state = TUTORIAL_BATTERY_TEXT;
        break;
    case TUTORIAL_OVER_TEXT:
        if (--step->timer > 0)
            break;
        cart_game_set_stopped(game, 1);
        if (!guide_stands(step->guide))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_PRACTICE_OVER));
        step->base.state++;
        /* fall through */
    case TUTORIAL_OVER_READ:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        step->timer = 0;
        step->base.state++;
        /* fall through */
    case TUTORIAL_OVER_WAIT:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case TUTORIAL_END:
        cart_game_set_stopped(game, 0);
        if (game->levelRecord == 0)
            write_var(VAR_CART_LEVEL_RECORD, 1);
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        counter = game->counter;
        next = &game->step;
        if (counter != NULL)
            counter_delete(game->counter);
        game->counter = NULL;
        OBJ_CALL(&step->base, destroy, 3);
        *next = clear_step_init(heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0));
        return 1;
    }
    cart_game_update_objects(game);
    return 1;
}

extern const u8 gHeapTagCartGameOverBanner[];

extern const u8 gHeapTagCartClearedBanner[];

extern const u8 gHeapTagCartSetupStep[];

/* Makes the step that ends a level. */
struct CartStep *cart_next_step_init(struct CartNextStep *step, struct CartGame *game)
{
    step->base.state = 0;
    step->base.klass = &gCartNextStepClass;
    step->timer = 0;
    step->unk14 = 0;
    step->bars = 0;
    step->marioSign = find_obj(game, CART_OBJ_MARIO_SIGN);
    step->luigiSign = find_obj(game, CART_OBJ_LUIGI_SIGN);
    slide_banner_start(game->clearBanner);
    game->diamonds = game->counter->value;
    return &step->base;
}

/* While a level ends, the brothers go on falling to the ground. */
#define MOVE_BROS(game)                                                     \
    hero_move_by_speed((game)->mario, (game)->gravity);                     \
    hero_move_by_speed((game)->luigi, (game)->gravity);                     \
    hero_keep_above_ground((game)->mario, &(game)->tileBufs[MARIO_GROUND]); \
    hero_keep_above_ground((game)->luigi, &(game)->tileBufs[LUIGI_GROUND]); \
    OBJ_CALL((game)->mario, placeSprite, &(game)->scroll);                  \
    OBJ_CALL((game)->luigi, placeSprite, &(game)->scroll)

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

/* The end of a level: shows the banner, turns the signs, closes the picture and sets up the next level.
 * */
u32 cart_next_step_run(struct CartNextStep *step, struct CartGame *game)
{
    switch (step->base.state)
    {
    case NEXT_START:
        game->flags &= 0xFFFF & ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        hero_reset(game->mario);
        hero_reset(game->luigi);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case NEXT_WAIT:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case NEXT_LAND:
        if (hero_in_air(game->mario) || hero_in_air(game->luigi))
            break;
        step->base.state++;
        /* fall through */
    case NEXT_BANNER:
        if (slide_banner_step(game->clearBanner) == 0)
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
    case NEXT_SIGNS:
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
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        black_out();
        cart_game_free_level(game);
        music_stop(0);
        if (++game->level >= CART_LEVEL_ENDLESS)
        {
            game->level = CART_LEVEL_ENDLESS;
            REG_BUF_BLDY = 0;
            OBJ_CALL(&step->base, destroy, 3);
            return 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        game->step = setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagCartSetupStep, 0));
        return 1;
    }

    MOVE_BROS(game);
    return 1;
}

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

#define CLEAR_BARS_SPEED (4 << 8)

/* The end of the last level: the brothers cheer in full light under a banner. Returns 0 at the end. */
u32 cart_clear_step_run(struct CartClearStep *step, struct CartGame *game)
{
    u32 done;

    switch (step->base.state)
    {
    case CLEAR_START:
        game->flags &= 0xFFFF & ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        hero_reset(game->mario);
        hero_reset(game->luigi);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case CLEAR_WAIT:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case CLEAR_LIGHT:
    {
        s32 radius = game->light->radius + 4;

        cart_light_set_radius(game->light, radius);
        light_mario(game);
        if (radius <= SCREEN_WIDTH)
            break;
    }
        hero_show_won(game->mario);
        hero_show_won(game->luigi);
        if (CART_LEVEL == 1 || CART_LEVEL == CART_LEVEL_ENDLESS)
            step->banner =
                zoom_banner_init(heap_new(sizeof(struct ZoomBanner), 1, gHeapTagCartClearedBanner, 0));
        else
            slide_banner_start(game->clearBanner);
        step->base.state++;
        break;
    case CLEAR_BANNER:
        if (CART_LEVEL == 1 || CART_LEVEL == CART_LEVEL_ENDLESS)
            done = zoom_banner_step(step->banner);
        else
            done = slide_banner_step(game->clearBanner);
        if (done == 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        bars_start(&step->bars);
        step->base.state++;
        break;
    case CLEAR_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += CLEAR_BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case CLEAR_END:
        if (--step->timer > 0)
            break;
        leave_screen();
        if (step->banner != NULL)
            zoom_banner_destroy(step->banner, 3);
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

    MOVE_BROS(game);
    return 1;
}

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

/* The level is lost: GAME OVER. Returns 0 at the end. */
u32 cart_game_over_step_run(struct CartGameOverStep *step, struct CartGame *game)
{
    u32 done;

    switch (step->base.state)
    {
    case OVER_START:
        game->flags &= 0xFFFF & ~(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
        hero_reset(game->mario);
        hero_reset(game->luigi);
        step->base.state++;
        /* fall through */
    case OVER_LAND:
        if (hero_in_air(game->mario) || hero_in_air(game->luigi))
            break;
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case OVER_WAIT:
        if (--step->timer > 0)
            break;
        hero_show_lost(gCartGame->mario);
        hero_show_lost(gCartGame->luigi);
        step->base.state++;
        /* fall through */
    case OVER_BANNER:
        if (gCartMode.level < CART_LEVEL_ENDLESS)
            done = game_over_banner_step(step->banner);
        else
            done = level6_game_over_banner_step(step->endlessBanner);
        if (done == 0)
            break;
        bars_start(&step->bars);
        step->base.state++;
        /* fall through */
    case OVER_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += CLEAR_BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case OVER_BLACK:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case OVER_END:
        set_irq_callback(IRQ_SLOT_HBLANK, NULL);
        hblank_irq_off();
        leave_screen();
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

    MOVE_BROS(game);
    return 1;
}

/* Destructor. flags bit 0: free its memory too (so in the others below). */
void cart_game_over_step_destroy(struct CartGameOverStep *step, u32 flags)
{
    step->base.klass = &gCartGameOverStepClass;
    if (step->endlessBanner != NULL)
        level6_game_over_banner_destroy(step->endlessBanner, 3);
    if (step->banner != NULL)
        game_over_banner_destroy(step->banner, 3);
    step->base.klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

/* Makes the GAME OVER step with its banner. */
struct CartStep *cart_game_over_step_init(struct CartGameOverStep *step)
{
    struct DropBanner *buf;

    step->base.state = 0;
    step->base.klass = &gCartGameOverStepClass;
    step->bars = 0;
    step->timer = 0;
    step->endlessBanner = NULL;
    step->banner = NULL;
    if (gCartMode.level <= 5)
    {
        buf = heap_new(sizeof(struct DropBanner), 1, gHeapTagCartGameOverBanner, 0);
        step->banner = game_over_banner_init(buf);
    }
    else
    {
        buf = heap_new(sizeof(struct DropBanner), 1, gHeapTagCartGameOverBanner, 0);
        step->endlessBanner = level6_game_over_banner_init(buf);
    }
    return &step->base;
}

/* Shows a text at the guide. */
void cart_tutorial_show_text(struct CartTutorialStep *step, u8 *text)
{
    s32 x = (step->guide->pos.x - gCartGame->scroll.x) >> 8;

    win_draw_text(gCartGame->window, text, x, 0x50, 1);
}

/* Runs the text window; 1 until its text was read. */
s32 cart_tutorial_text_running(struct CartTutorialStep *step)
{
    if (obj_flush_anim(step->window) != 0)
    {
        return 1;
    }
    return 0;
}

/* Makes the tutorial step. */
struct CartStep *cart_tutorial_step_init(struct CartTutorialStep *step)
{
    step->base.state = 0;
    step->base.klass = &gCartTutorialStepClass;
    step->timer = 0;
    step->savedCounter = 0;
    step->window = NULL;
    step->mark = NULL;
    step->guide = find_obj(gCartGame, CART_OBJ_GUIDE);
    return &step->base;
}

/* Makes the step that starts a level. */
struct CartStep *cart_ready_step_init(struct CartReadyStep *step)
{
    step->base.state = 0;
    step->base.klass = &gCartReadyStepClass;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 126 << 8;
    step->unk14 = 0;
    return &step->base;
}

/* The constructor of the steps' base class */
void cart_step_init(struct CartStep *step)
{
    step->klass = &gCartStepClass;
    step->state = 0;
}

void cart_title_destroy(struct CartTitle *title, u32 flags)
{
    if (title->sprite != NULL)
        sprite_delete(title->sprite);
    if (flags & 1)
        heap_delete(title);
}

/* Makes the title: it covers half the screen in 30 frames and slows down to 0 on the way. */
struct CartTitle *cart_title_init(struct CartTitle *title)
{
    s32 accel = 30;

    title->accel = accel;
    title->x = 0;
    title->y = 60 << 8;
    title->speed = SQRT(2 * (SCREEN_WIDTH / 2 << 8) * accel);
    title->unk18 = 0;
    title->sprite = NULL;
    title->timer = 0;
    title->state = TITLE_NONE;
    return title;
}

/* Shows the counter's three digits. */
void cart_counter_show(struct CartCounter *counter)
{
    sprite_set_anim(counter->digits[0], counter->value / 100 + counter->firstRecord, 0, NULL, 0);
    sprite_set_anim(counter->digits[1], counter->value / 10 % 10 + counter->firstRecord, 0, NULL, 0);
    sprite_set_anim(counter->digits[2], counter->value % 10 + counter->firstRecord, 0, NULL, 0);
}

/* Stops the shaking or blinking. */
void cart_counter_stop_effect(struct CartCounter *counter)
{
    counter->effect = COUNTER_EFFECT_NONE;
}

/* Adds value, which can be negative; for 100 frames the counter then shakes or blinks. */
void cart_counter_add(struct CartCounter *counter, s16 value)
{
    if (counter->value + value < 0)
        counter->value = 0;
    else
        counter->value = counter->value + value;
    if (value < 0)
    {
        counter->effectTimer = 100;
        counter->effect = COUNTER_EFFECT_SHAKE;
    }
    else if (value > 0)
    {
        counter->effectTimer = 100;
        counter->effect = COUNTER_EFFECT_BLINK;
    }
    cart_counter_show(counter);
}

s16 cart_counter_get(struct CartCounter *counter)
{
    return counter->value;
}

void cart_counter_set(struct CartCounter *counter, s16 value)
{
    counter_set(counter, value);
}

void cart_counter_destroy(struct CartCounter *counter, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (counter->digits[i] != NULL)
            sprite_delete(counter->digits[i]);
    }
    if (flags & 1)
        heap_delete(counter);
}

/* Moves the guide of the tutorial along Mario's track. */
s32 cart_guide_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg)
{
    s16 step;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        return 0;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        break;
    default:
        cart_guide_animate(obj);
        cart_guide_follow_mario(obj);
        obj->speedX += obj->accelX;
        step = gravity;
        obj->speedY = step + obj->speedY;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        if (obj->pos.y > tile_ring_ground_y(ground, obj->pos.x) << 8)
        {
            obj->speedY = 0;
            obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
        }
        break;
    }
    return 0;
}

s32 cart_guide_stands(struct CartObj *obj)
{
    return guide_stands(obj);
}

/* Makes the guide jump like the brothers do. */
void cart_guide_jump(struct CartObj *obj)
{
    obj->speedY = -gCartGame->jumpSpeed;
    sprite_set_anim(obj->sprite, 2, 0, NULL, 0);
    obj->u.mover.timer = 10;
    obj->state = GUIDE_JUMP_START;
}

void cart_guide_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartGuideClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_guide_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartGuideClass;
    obj->u.mover.param = param;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Update of a flame: it falls to the ground and stays there. */
s32 cart_flame_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg)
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

void cart_flame_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartFlameClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartFlameClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void cart_lamp_place_sprite(void)
{
}

/* Update of a lamp, which only shows its sprite near the screen. */
s32 cart_lamp_update(struct CartObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg)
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

void cart_lamp_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLampClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLampClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void cart_battery_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartBatteryClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartBatteryClass;
    obj->u.battery.param = param;
    obj->u.battery.home = obj->pos;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the sprite, and its splash on the surface of the water. */
void cart_cheep_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.overlay.sprite != NULL)
    {
        obj->u.overlay.sprite->x = (-scroll->x + obj->pos.x) >> 8;
        obj->u.overlay.sprite->y = (-scroll->y + (gCartLines->surfaceY << 8)) >> 8;
    }
}

void cart_cheep_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartCheepClass;
    cart_obj_destroy(obj, flags);
}

/* Update of the sign at the end of Luigi's track, which turns once the level is over. */
s32 cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ground, u16 speed, u32 unused, u8 msg)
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

void cart_luigi_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLuigiSignClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLuigiSignClass;
    obj->u.param = param;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the sprite and the caption on it. */
void cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.overlay.sprite != NULL)
    {
        obj->u.overlay.sprite->x = (-scroll->x + obj->pos.x) >> 8;
        obj->u.overlay.sprite->y = (-scroll->y + obj->pos.y) >> 8;
    }
}

void cart_mario_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartMarioSignClass;
    if (obj->u.overlay.sprite != NULL)
    {
        sprite_delete(obj->u.overlay.sprite);
        obj->u.overlay.sprite = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* Update of an invisible goal line: takes out each brother who passes it. Returns 1 once both have. */
s32 cart_diamond_goal_update(struct CartObj *obj)
{
    struct CartObj *hero;
    s32 count;

    switch (obj->state)
    {
    case 0:
        return 0;
    case 1:
        count = 0;
        hero = gCartGame->mario;
        if (obj->pos.x - hero->pos.x < 0)
        {
            count = 1;
            hero->state = HERO_STATE_GONE;
        }
        hero = gCartGame->luigi;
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

void cart_diamond_goal_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartDiamondGoalClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartDiamondGoalClass;
    obj->u.param = param;
    obj->state = 1;
    return obj;
}

/* How far a pole comes back to the right of where it left: 512-1023 pixels */
#define POLE_GAP() (((mt19937_next() & 0x1FF) + 512) << 8)

/* Update of a pole in the foreground: drifts left, and comes back a random distance further right. */
s32 cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - scroll->x < -(32 << 8))
        obj->pos.x += POLE_GAP();
    return 0;
}

/* Creates the sprite of a pole; variant 1 is a bigger one. */
void cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = 0x140;
        cart_obj_get_sprite(obj)->scaleY = 0x140;
    }
    obj->pos.y = 160 << 8;
    OBJ_CALL(obj, showSprite);
}

void cart_pole_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartPoleClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartPoleClass;
    obj->u.pole.param = param;
    obj->u.pole.drift = 0;
    obj->u.pole.unk4 = 0;
    obj->pos.x += POLE_GAP();
    return obj;
}

/* An object that does nothing and has no sprite */
s32 cart_empty_obj_update(void)
{
    return 0;
}

void cart_empty_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartEmptyObjClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartEmptyObjClass;
    obj->u.param = param;
    return obj;
}

void cart_boo_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartBooClass;
    if (obj->u.boo.child != NULL)
        OBJ_CALL(obj->u.boo.child, destroy, 3);
    cart_obj_destroy(obj, flags);
}

void cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
}

void cart_late_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLateDiamondClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a diamond that gets its sprite only near the screen. */
struct CartObj *cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLateDiamondClass;
    obj->u.param = param;
    obj->state = 0;
    return obj;
}

void cart_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
}

void cart_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartDiamondClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartDiamondClass;
    obj->u.param = param;
    obj->state = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* The light stuns the bat for 30 frames. */
void cart_homing_bat_stun(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, BAT_ANIM_STUNNED);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 30;
    obj->state = HOMING_BAT_STUNNED;
}

void cart_homing_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartHomingBatClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartHomingBatClass;
    obj->u.mover.param = param;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = HOMING_BAT_WAIT;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Lets the bat fall in an arc; speed pulls it up again. */
void cart_ground_bat_dive(struct CartObj *obj, s32 speed)
{
    obj->speedY = 200;
    obj->accelY = -speed;
    obj->u.mover.phase = 0;
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = GROUND_BAT_FALL;
}

/* The light stuns the bat for 30 frames. */
void cart_ground_bat_stun(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, BAT_ANIM_STUNNED);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 30;
    obj->state = GROUND_BAT_STUNNED;
}

void cart_ground_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartGroundBatClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a bat; 4 of 10 are of variant 1. */
struct CartObj *cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartGroundBatClass;
    obj->u.mover.param = param;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->variant = (u32)RANDOM(10) > 5;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

void cart_luigi_dropper_set_pos(struct CartObj *obj, struct Vec2 *pos)
{
    dropper_set_pos(obj, pos);
}

/* Places the sprite and the dust at it. */
void cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
}

/* Creates the sprite at three quarters of its size. */
void cart_dropper_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    cart_obj_get_sprite(obj)->scaleX = 0xC0;
    cart_obj_get_sprite(obj)->scaleY = 0xC0;
}

void cart_luigi_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLuigiDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    cart_obj_destroy(obj, flags);
}

/* Makes a dropper with the dust it raises where it lands. */
struct CartObj *cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLuigiDropperClass;
    obj->u.dropper.param = param;
    obj->state = DROP_STATE_IDLE;
    obj->u.dropper.timer = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_dropper_create_sprite(obj);
    obj->u.dropper.dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1;
    return obj;
}

void cart_mario_dropper_set_pos(struct CartObj *obj, struct Vec2 *pos)
{
    dropper_set_pos(obj, pos);
}

void cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    cart_obj_place_sprite(obj, scroll);
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
}

void cart_mario_dropper_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartMarioDropperClass;
    if (obj->u.dropper.dust != NULL)
    {
        sprite_delete(obj->u.dropper.dust);
        obj->u.dropper.dust = NULL;
    }
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartMarioDropperClass;
    obj->u.dropper.param = param;
    obj->state = DROP_STATE_IDLE;
    obj->u.dropper.timer = 0;
    obj->u.dropper.groundY = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_obj_create_sprite(obj, 0);
    obj->u.dropper.dust = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, CART_ANIM_DROPPER_DUST, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1;
    return obj;
}

void cart_hero_show_lost(struct CartObj *obj)
{
    hero_show_lost(obj);
}

void cart_hero_show_won(struct CartObj *obj)
{
    hero_show_won(obj);
}

void cart_hero_place_sprite(struct CartObj *obj, struct Vec2 *scroll)
{
    if ((obj->u.hero.flags & HERO_FLAG_FIXED) == 0)
        cart_obj_place_sprite(obj, scroll);
}

/* Lets the sprite follow the camera, or keeps it where it is on the screen. */
void cart_hero_follow_camera(struct CartObj *obj, u32 enable)
{
    if (enable != 0)
        obj->u.hero.flags &= 0xFFFF & ~HERO_FLAG_FIXED;
    else
        obj->u.hero.flags |= HERO_FLAG_FIXED;
}

s32 cart_hero_in_air(struct CartObj *obj)
{
    if (obj->pos.y < obj->u.hero.floorY)
        return 1;
    return 0;
}

void cart_hero_set_pos(struct CartObj *obj, struct Vec2 *pos)
{
    hero_set_pos(obj, pos);
}

/* Upright, visible, not hurt and at rest */
void cart_hero_reset(struct CartObj *obj)
{
    hero_reset(obj);
}

void cart_hero_stop(struct CartObj *obj)
{
    obj->speedX = 0;
}

/* Lets him run at the level's speed; Luigi is a little slower. */
void cart_hero_start_run(struct CartObj *obj)
{
    if (obj->kind == CART_OBJ_MARIO)
        obj->speedX = gCartLevels[gCartGame->level].walkSpeed;
    else
        obj->speedX = gCartLevels[gCartGame->level].walkSpeed - 100;
    obj->state = HERO_STATE_GROUND;
}

void cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *ground)
{
    obj->pos.y = obj->u.hero.floorY = tile_ring_ground_y(ground, obj->pos.x) << 8;
    obj->state = HERO_STATE_WAIT;
}

/* Keeps him on or above the ground; his speed becomes what he really moved. */
void cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *ground)
{
    hero_keep_above_ground(obj, ground);
}

void cart_hero_move_by_speed(struct CartObj *obj, u32 unused, s32 extraY)
{
    cart_obj_move_by_speed(obj, extraY);
}

/* Stops his fall at y = limit. */
void cart_hero_clamp_y(struct CartObj *obj, s32 limit)
{
    if (obj->pos.y > limit)
    {
        obj->pos.y = limit;
        obj->speedY = 0;
    }
}

void cart_hero_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartHeroClass;
    if (obj->u.hero.child != NULL)
    {
        cart_obj_free_sprite(obj->u.hero.child);
        if (obj->u.hero.child != NULL)
            OBJ_CALL(obj->u.hero.child, destroy, 3);
    }
    cart_obj_destroy(obj, flags);
}

/* Makes a brother in his cart. */
struct CartObj *cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 flags)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartHeroClass;
    obj->state = HERO_STATE_NONE;
    obj->u.hero.param = 0;
    obj->u.hero.flags = flags;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Counts down until the last sound can be played again. */
void cart_game_update_sound(struct CartGame *game)
{
    if ((s16)--game->cooldownFrames < 0)
        game->cooldownSound = 0;
}

/* Plays a sound, but not the same one again within 90 frames. */
void cart_game_play_sound(struct CartGame *game, s32 sound)
{
    if (game->cooldownSound != sound)
    {
        game->cooldownSound = sound;
        game->cooldownFrames = 90;
        play_sound(sound, -1);
    }
}

void cart_game_set_blend(void *unused, s32 mode)
{
    set_blend(mode);
}

void cart_game_set_step(struct CartGame *game, struct CartStep *step)
{
    game->step = step;
}

struct CartObj *cart_game_find_variant(struct CartGame *game, s32 kind, s32 variant)
{
    return find_variant(game, kind, variant);
}

struct CartObj *cart_game_find_obj(struct CartGame *game, s32 kind)
{
    return find_obj(game, kind);
}

/* Adds an object to the game. There must be a free place. */
struct CartObj *cart_game_spawn(struct CartGame *game, const struct CartSpawn *spawn)
{
    s32 slot = find_free_slot(game);

    return game->objects[slot] = cart_obj_create(game, spawn);
}

s32 cart_game_find_free_slot(struct CartGame *game)
{
    return find_free_slot(game);
}

void cart_game_light_mario(struct CartGame *game)
{
    light_mario(game);
}

/* Runs the game's step; when it returns 0, the game is over and removed. */
void cart_game_update(struct CartGame *game)
{
    if (OBJ_CALL(game->step, run, game) == 0 && game != NULL)
        cart_game_destroy(game, 3);
}

/* HBlank interrupt: the edges of the light, and the backdrop's colour unless BG0 covers it. */
void cart_irq_hblank(void)
{
    u16 scanline = REG_VCOUNT;
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - scanline;
    REG_WIN0H = gCartLines->win0h[scanline];
    if ((gCartGame->flags & CART_FLAG_BG0) == 0)
        *(vu16 *)BG_PLTT = gCartLines->color[scanline];
}

/* VBlank interrupt: the first line's light and the parts of the maps that have scrolled in. */
void cart_irq_vblank(void)
{
    REG_WIN0H = gCartLines->win0h[0];
    tile_ring_copy_to_vram(&gCartGame->tileBufs[MARIO_GROUND]);
    tile_ring_copy_to_vram(&gCartGame->tileBufs[LUIGI_GROUND]);
    if ((gCartGame->flags & CART_FLAG_BG0) != 0)
        tile_ring_copy_to_vram(&gCartGame->tileBufs[CART_BACK]);
    gSys.bgPalDirty |= 0x7FFF;
}

/* Makes the task that draws the game. */
struct Task *cart_draw_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gCartDrawTaskClass;
    return task;
}

void cart_game_over_step_nop(void)
{
}

void cart_clear_step_nop(void)
{
}

void cart_clear_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

struct CartStep *cart_clear_step_init(struct CartClearStep *step)
{
    return clear_step_init(step);
}

void cart_next_step_nop(void)
{
}

void cart_next_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void cart_tutorial_step_nop(void)
{
}

void cart_tutorial_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void cart_play_step_nop(void)
{
}

void cart_play_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

struct CartStep *cart_play_step_init(struct CartPlayStep *step)
{
    return play_step_init(step);
}

void cart_ready_step_nop(void)
{
}

void cart_ready_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if (flags & 1)
        heap_delete(step);
}

void cart_setup_step_nop(void)
{
}

void cart_setup_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
        heap_delete(step);
}

struct CartStep *cart_setup_step_init(struct CartStep *step)
{
    return setup_step_init(step);
}
