/* The mine cart game: its steps, from the setup of a level over tutorial and play to the end or Game Over. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_banners.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_common.h"
#include "minigame/cart_game.h"
#include "minigame/cart_light.h"
#include "minigame/cart_steps.h"
#include "minigame/dialog_window.h"
#include "minigame/minigame_start.h"
#include "minigame/tile_ring.h"
#include "script/script_vars.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/dialog_window.h"
#include "struct/lang_text.h"
#include "struct/songs.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* GAME OVER */
struct CartGameOverStep
{
    struct CartStep base;
    struct DropBanner *endlessBanner; /* in the endless mode, else NULL */
    struct DropBanner *banner;        /* in the levels 1-5, else NULL */
    s32 bars;
    s32 timer;
};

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

/* ==========================================================================
 * Set-up, ready, play and the tutorial
 * ========================================================================== */

/* cart_game_set_step, inlined */
static inline void set_step(struct CartGame *game, struct CartStep *step)
{
    game->step = step;
}

static inline s32 counter_get(struct CartCounter *counter)
{
    return (s16)counter->value;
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
    mario->pos.y = mario->u.hero.floorY =
        PIXELS(tile_ring_ground_y(&game->tileBufs[MARIO_GROUND], mario->pos.x));
    mario->state = HERO_STATE_WAIT;

    luigi = game->luigi;
    luigi->pos.y = luigi->u.hero.floorY =
        PIXELS(tile_ring_ground_y(&game->tileBufs[LUIGI_GROUND], luigi->pos.x));
    luigi->state = HERO_STATE_WAIT;

    centre.x = PIXELS(SCREEN_WIDTH / 2);
    centre.y = game->luigi->pos.y;
    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
    cart_light_set(game->light, &centre, &pos, 50);
    cart_light_grow_to(game->light, 255 * 255);
    cart_light_turn_on(game->light);
    music_play(0, SONG_CART, -1);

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
        set_step(game, cart_tutorial_step_init(
                           heap_new(sizeof(struct CartTutorialStep), 1, gHeapTagCartTutorialStep, 0)));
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
        step->stepX = (gCartGame->luigi->pos.x - PIXELS(SCREEN_WIDTH / 2)) / LIGHT_FRAMES;
        step->stepY = (gCartGame->luigi->pos.y - PIXELS(SCREEN_HEIGHT / 2)) / LIGHT_FRAMES;
        step->radius = PIXELS(160);
        step->shrink = ((160 - 50) << 8) / LIGHT_FRAMES;
        step->timer = 30;

        step->base.state++;
        /* fall through */

    case READY_LIGHT:
        if (cart_title_update(game->title) != TITLE_GONE)
        {
            if (step->radius <= PIXELS(50))
                step->radius = PIXELS(50);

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
            set_step(game, cart_tutorial_step_init(
                               heap_new(sizeof(struct CartTutorialStep), 1, gHeapTagCartTutorialStep, 0)));
        }
        else
        {
            set_step(game, play_step_init(heap_new(sizeof(struct CartPlayStep), 1, gHeapTagCartPlayStep, 0)));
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

extern const u8 gHeapTagCartClearStep[];
extern const u8 gHeapTagCartGameOverStep[];
extern const u8 gHeapTagCartNextStep[];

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
                set_step(game, cart_next_step_init(
                                   heap_new(sizeof(struct CartNextStep), 1, gHeapTagCartNextStep, 0), game));
            }
        }
        else if (result == CART_CLEARED)
        {
            game_var_write(CART_VAR_WON, 1);
            OBJ_CALL(&step->base, destroy, 3);

            set_step(game,
                     clear_step_init(heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0)));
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
            set_step(game, cart_game_over_step_init(
                               heap_new(sizeof(struct CartGameOverStep), 1, gHeapTagCartGameOverStep, 0)));
            return 1;
        }
        break;

    case PLAY_QUIT_CLEAR_BG0:
        tile_ring_free_buffers(&game->tileBufs[CART_BACK]);
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        game->flags &= ALL_BUT(CART_FLAG_BG0);
        step->base.state++;
        break;

    case PLAY_QUIT_OPEN:
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        game->window =
            NEW(dialog_init(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 28, 13));
        window_set_sound(game->window, SOUND_CART_WINDOW);
        dialog_open(game->window, LANG_TEXT(TEXT_CART_QUIT), 53, 61);

        step->base.state++;
        break;

    case PLAY_QUIT_ASK:
        result = dialog_update(game->window);
        if (result != DIALOG_BUSY)
        {
            dialog_close(game->window, 0);

            if (result == DIALOG_YES)
            {
                step->base.state = PLAY_LEAVE;
            }
            else if (result == DIALOG_NO || result == DIALOG_CANCEL)
            {
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                step->base.state++;
            }
        }
        break;

    case PLAY_QUIT_CLOSE:
        if (game->window != NULL)
            dialog_destroy(game->window, 3);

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
            dialog_destroy(game->window, 3);

        game->window = NULL;
        bars_start(&step->bars);
        step->base.state = PLAY_LEAVE_CLOSE;
        break;

    case PLAY_LEAVE_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += PIXELS(2);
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
    dialog_slide_to(window, 0, SCREEN_HEIGHT, 30);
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

#define ALLOW_JUMPS()                                             \
    gCartGame->mario->u.hero.flags &= ALL_BUT(HERO_FLAG_NO_JUMP); \
    gCartGame->luigi->u.hero.flags &= ALL_BUT(HERO_FLAG_NO_JUMP)

#define FORBID_JUMPS()                                   \
    gCartGame->mario->u.hero.flags |= HERO_FLAG_NO_JUMP; \
    gCartGame->luigi->u.hero.flags |= HERO_FLAG_NO_JUMP

/* The tutorial: explains the light, the jumps, the diamonds, the droppers and the batteries one after the
 * other, and repeats each exercise until it works. */
s32 cart_tutorial_step_run(struct CartTutorialStep *step, struct CartGame *game)
{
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
        dialog_slide_step(game->window);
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
        game->light->offset.x += PIXELS(60);
        VEC2_COPY(&pos, &game->mario->pos);
        pos.x -= game->scroll.pos.x;
        pos.y -= game->scroll.pos.y;
        cart_light_follow_mario(game->light, &pos);
        cart_light_turn_on(game->light);
        dialog_close(game->window, 1);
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
        dialog_slide_step(game->window);
        if (--step->timer > 0)
            break;

        game->flags &= ALL_BUT(CART_FLAG_LIGHT_KEYS);
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LIGHT_LUIGI));
        step->base.state++;
        break;

    case TUTORIAL_LIGHT_LUIGI_READ:
        if (dialog_update(game->window) != 0)
            break;

        game->flags |= CART_FLAG_LIGHT_KEYS;
        window_slide_out(game->window);
        step->base.state++;
        break;

    case TUTORIAL_LIGHT_LUIGI:
    {
        struct Vec2 pos;
        s32 dx;
        s32 dy;

        dialog_slide_step(game->window);
        VEC2_COPY(&pos, &game->mario->pos);
        pos.x += cart_light_get_offset(game->light)->x;
        pos.y += cart_light_get_offset(game->light)->y;
        dx = game->luigi->pos.x - pos.x;
        dy = game->luigi->pos.y - pos.y;
        if (SQRT(dx * dx + dy * dy) >= PIXELS(16))
            break;

        game->flags &= ALL_BUT(CART_FLAG_LIGHT_KEYS);
        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_LIGHT_DONE));
        step->base.state++;
        break;
    }

    case TUTORIAL_LIGHT_DONE_READ:
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 1);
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
        dialog_slide_step(game->window);
        if (--step->timer > 0)
            break;

        game->flags |= CART_FLAG_JUMP_KEYS;
        ALLOW_JUMPS();

        if (hero_in_air(game->luigi))
        {
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_WRONG_BROTHER));
            game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS);
            step->base.state = TUTORIAL_NOT_LUIGI;
            break;
        }

        if (hero_in_air(game->mario))
            step->base.state = TUTORIAL_MARIO_JUMP_LAND;
        break;

    case TUTORIAL_NOT_LUIGI:
        dialog_update(game->window);
        if (hero_in_air(game->luigi))
            break;
        step->base.state = TUTORIAL_MARIO_JUMP_TEXT;
        break;

    case TUTORIAL_MARIO_JUMP_LAND:
        if (hero_in_air(game->mario))
            break;

        game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS);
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
        dialog_slide_step(game->window);
        if (--step->timer > 0)
            break;

        game->flags |= CART_FLAG_JUMP_KEYS;
        ALLOW_JUMPS();

        if (hero_in_air(game->mario))
        {
            cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_WRONG_BROTHER));
            game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS);
            step->base.state++;
            break;
        }

        if (hero_in_air(game->luigi))
            step->base.state = TUTORIAL_LUIGI_JUMP_LAND;
        break;

    case TUTORIAL_NOT_MARIO:
        dialog_update(game->window);
        if (hero_in_air(game->mario))
            break;
        step->base.state = TUTORIAL_LUIGI_JUMP_TEXT;
        break;

    case TUTORIAL_LUIGI_JUMP_LAND:
        if (hero_in_air(game->luigi))
            break;

        game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS);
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
        game->mario->u.hero.flags &= ALL_BUT(HERO_FLAG_NO_JUMP);
        game->luigi->u.hero.flags &= ALL_BUT(HERO_FLAG_NO_JUMP);
        SAVE_BROS(step, game);
        step->mark = find_variant(game, CART_OBJ_DIAMOND, 0);
        step->savedGuide = step->guide->pos;
        step->timer = 90;

        step->base.state++;
        /* fall through */

    case TUTORIAL_MARIO_DIAMOND:
        dialog_slide_step(game->window);
        if (game->mario->pos.x > step->mark->pos.x + PIXELS(48))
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

        dialog_close(game->window, 1);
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
        dialog_slide_step(game->window);
        if (game->luigi->pos.x > step->mark->pos.x + PIXELS(48))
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

        dialog_close(game->window, 1);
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
        if (dialog_update(game->window) != 0)
            break;

        cart_tutorial_show_text(step, LANG_TEXT(TEXT_CART_DODGE));
        step->base.state++;
        /* fall through */

    case TUTORIAL_DROPPERS_START:
        if (dialog_update(game->window) != 0)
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
        dialog_slide_step(game->window);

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

        dialog_close(game->window, 1);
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
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 1);
        cart_light_allow_change(game->light, 1);
        cart_game_set_stopped(game, 0);
        game->light->flags &= ~CART_LIGHT_GROWING;

        step->base.state++;
        /* fall through */

    case TUTORIAL_BATTERY:
        if (game->mario->pos.x > step->mark->pos.x + PIXELS(48))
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
        if (dialog_update(game->window) != 0)
            break;

        bars_start(&step->bars);
        step->base.state++;
        break;

    case TUTORIAL_BATTERY_CLOSE:
        gCartLines->barLines = step->bars >> 8;
        step->bars += BARS_SPEED;
        if (step->bars <= BARS_CLOSED)
            break;

        dialog_close(game->window, 1);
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
        if (dialog_update(game->window) != 0)
            break;

        dialog_close(game->window, 1);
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
            dialog_destroy(game->window, 3);

        game->window = NULL;
        if (game->counter != NULL)
            counter_delete(game->counter);

        game->counter = NULL;
        OBJ_CALL(&step->base, destroy, 3);
        set_step(game, clear_step_init(heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0)));
        return 1;
    }

    cart_game_update_objects(game);
    return 1;
}

/* ==========================================================================
 * After a level
 * ========================================================================== */

extern const u8 gHeapTagCartGameOverBanner[];

extern const u8 gHeapTagCartClearedBanner[];

extern const u8 gHeapTagCartSetupStep[];

/* Makes the step that ends a level. */
struct CartStep *cart_next_step_init(struct CartNextStep *step, struct CartGame *game)
{
    step->base.state = 0;
    step->base.klass = &gCartNextStepClass;
    step->timer = 0;
    step->unused = 0;
    step->bars = 0;
    step->marioSign = find_obj(game, CART_OBJ_MARIO_SIGN);
    step->luigiSign = find_obj(game, CART_OBJ_LUIGI_SIGN);
    slide_banner_start(game->clearBanner);
    game->diamonds = game->counter->value;

    return &step->base;
}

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
        game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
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

        OBJ_CALL(game->mario, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll.pos,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(game->luigi, update, &game->tileBufs[LUIGI_GROUND], game->gravity, &game->scroll.pos,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->marioSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll.pos,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->luigiSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll.pos,
                 CART_MSG_LEVEL_END);
        step->timer = 65;

        step->base.state++;
        break;

    case NEXT_SIGNS:
        OBJ_CALL(step->marioSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll.pos,
                 CART_MSG_FRAME);
        OBJ_CALL(step->luigiSign, update, &game->tileBufs[MARIO_GROUND], game->gravity, &game->scroll.pos,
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
        set_step(game, setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagCartSetupStep, 0)));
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

#define CLEAR_BARS_SPEED PIXELS(4)

/* The end of the last level: the brothers cheer in full light under a banner. Returns 0 at the end. */
u32 cart_clear_step_run(struct CartClearStep *step, struct CartGame *game)
{
    u32 done;

    switch (step->base.state)
    {
    case CLEAR_START:
        game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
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

        if (gCartMode.level == 1 || gCartMode.level == CART_LEVEL_ENDLESS)
        {
            step->banner =
                zoom_banner_init(heap_new(sizeof(struct ZoomBanner), 1, gHeapTagCartClearedBanner, 0));
        }
        else
        {
            slide_banner_start(game->clearBanner);
        }

        step->base.state++;
        break;

    case CLEAR_BANNER:
        if (gCartMode.level == 1 || gCartMode.level == CART_LEVEL_ENDLESS)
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
        game->flags &= ALL_BUT(CART_FLAG_JUMP_KEYS | CART_FLAG_LIGHT_KEYS);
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
            done = endless_over_banner_step(step->endlessBanner);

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
        endless_over_banner_destroy(step->endlessBanner, 3);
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
        step->endlessBanner = endless_over_banner_init(buf);
    }

    return &step->base;
}

/* ==========================================================================
 * Texts of the tutorial, and starting the steps
 * ========================================================================== */

/* Shows a text at the guide. */
void cart_tutorial_show_text(struct CartTutorialStep *step, u8 *text)
{
    s32 x = (step->guide->pos.x - gCartGame->scroll.pos.x) >> 8;

    dialog_say(gCartGame->window, text, x, 80, 1);
}

/* Runs the text window; 1 until its text was read. */
s32 cart_tutorial_text_running(struct CartTutorialStep *step)
{
    if (dialog_update(step->window) != 0)
        return 1;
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
    step->unused = 0;
    step->timer = 0;
    step->radius = PIXELS(126);
    step->unused2 = 0;

    return &step->base;
}

/* The constructor of the steps' base class */
void cart_step_init(struct CartStep *step)
{
    step->klass = &gCartStepClass;
    step->state = 0;
}
