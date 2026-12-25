#ifndef GUARD_MINIGAME_CART_STEPS_H
#define GUARD_MINIGAME_CART_STEPS_H

#include "global.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_banners.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_light.h"
#include "minigame/cart_objects.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/vec.h"

struct CartGameOverStep;
struct CartTutorialStep;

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
    u32 unused;
    s32 bars;
    s32 timer;
    struct ZoomBanner *banner; /* in level 1 and the endless mode; else NULL */
};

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
        {
            return game->objects[i];
        }
    }

    return NULL;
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

static inline bool guide_stands(struct CartObj *guide)
{
    return guide->state == GUIDE_STAND;
}

static inline void counter_set(struct CartCounter *counter, s16 value)
{
    if (value < 0)
        counter->value = 0;
    else
        counter->value = value;

    cart_counter_show(counter);
}

/* Puts the light around Mario. */
static inline void light_mario(struct CartGame *game)
{
    struct Vec2 pos;

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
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

void cart_step_init(struct CartStep *step);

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

extern const struct CartLevel gCartLevels[];

/* The texts of the mine cart game (LANG_TEXT) */
#define TEXT_CART_LUIGI_JUMP    0x11C39C
#define TEXT_CART_WRONG_BROTHER 0x11C3B0
#define TEXT_CART_NOW_DIAMONDS  0x11C3C4
#define TEXT_CART_MARIO_DIAMOND 0x11C3D8
#define TEXT_CART_LUIGI_DIAMOND 0x11C3EC
#define TEXT_CART_DANGERS       0x11C414
#define TEXT_CART_DODGE         0x11C428
#define TEXT_CART_PRACTICE      0x11C43C
#define TEXT_CART_MOVE_LIGHT    0x11C464
#define TEXT_CART_LIGHT_LUIGI   0x11C478
#define TEXT_CART_BATTERY       0x11C504
#define TEXT_CART_QUIT          0x11C518

#define TEXT_CART_PRACTICE_OVER 0x11C9C8
#define TEXT_CART_NOW_JUMPS     0x11C9DC
#define TEXT_CART_MARIO_JUMP    0x11C9F0
#define TEXT_CART_JUMPS_DONE    0x11CA04
#define TEXT_CART_FAILED        0x11CA18
#define TEXT_CART_DIAMONDS_DONE 0x11CA2C
#define TEXT_CART_LIGHT_DONE    0x11CA40
#define TEXT_CART_LIGHT_FIRST   0x11CA54
#define SOUND_CART_LIGHT_ON     0x54

s32 cart_setup_step_run(struct CartStep *step, struct CartGame *game);
s32 cart_ready_step_run(struct CartReadyStep *step, struct CartGame *game);
s32 cart_play_step_run(struct CartPlayStep *step, struct CartGame *game);
s32 cart_tutorial_step_run(struct CartTutorialStep *step, struct CartGame *game);
struct CartStep *cart_next_step_init(struct CartNextStep *step, struct CartGame *game);
u32 cart_next_step_run(struct CartNextStep *step, struct CartGame *game);

u32 cart_clear_step_run(struct CartClearStep *step, struct CartGame *game);
u32 cart_game_over_step_run(struct CartGameOverStep *step, struct CartGame *game);
void cart_game_over_step_destroy(struct CartGameOverStep *step, u32 flags);
struct CartStep *cart_game_over_step_init(struct CartGameOverStep *step);

void cart_tutorial_show_text(struct CartTutorialStep *step, u8 *text);
s32 cart_tutorial_text_running(struct CartTutorialStep *step);
struct CartStep *cart_tutorial_step_init(struct CartTutorialStep *step);
struct CartStep *cart_ready_step_init(struct CartReadyStep *step);

#endif /* GUARD_MINIGAME_CART_STEPS_H */
