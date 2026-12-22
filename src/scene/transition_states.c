/* Transition state machines and their transition object classes: setup, per-frame steps,
 * sprites and state changes. */

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/cart_mode.h"
#include "struct/vec.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "struct/sys.h"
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

/* The title that slides in from the left at the start of a level, holds, then slides out to the right
   (cart_title_update); cart_title_start creates its sprite. Positions and speeds are 8.8. */
struct CartTitle
{
    u16 timer; /* frames it has held */
    u8 filler02[2];
    struct Sprite *sprite;
    u16 state; /* 1: slide in, 2: hold, 3: slide out */
    u8 filler0A[2];
    s32 x;
    s32 y;
    s32 speed;
    s32 unk18;
    s32 accel;
};

u32 cart_title_update(struct CartTitle *title)
{
    switch ((s16)title->state)
    {
    case 0:
        return 0;
    case 1: /* slide in */
        title->speed -= title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;
        if (title->speed >= 0)
            return 0;
        title->timer = 0;
        title->state += 1;
        /* fall through */
    case 2: /* hold */
        title->timer += 1;
        if ((s16)title->timer > 59)
        {
            play_sound(0x4B, -1);
            title->timer = 0;
            title->state += 1;
            return 3;
        }
        return 0;
    case 3: /* slide out */
        title->speed += title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;
        if (title->x < (240 << 8))
            return 0;
        sprite_delete(title->sprite);
        title->sprite = NULL;
        return 2;
    }
    return 0;
}

/* Creates obj's sprite with the record for the game's language (0x1C-0x20 for languages 0-4,
   0x1B otherwise), puts it at obj's position in whole pixels and starts cart_title_update
   (state 1). */
void cart_title_start(struct CartTitle *title)
{
    title->sprite = sprite_new(4, 0x5005, 1, -1, -1, -1, -1);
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
    title->state = 1;
}

/* The heroes run (cart_play_step_run): the level is played until it is lost or won,
 * or left from the menu window. */
struct CartPlayStep
{
    struct CartStep base;
    s32 irisRadius; /* 8.8, of the circle that opens over the scene when it is left */
};

/* The end of the last level (cart_clear_step_run): the light slides away and a banner or the end effect
 * runs, then the screen closes. */
struct CartClearStep
{
    struct CartStep base;
    u32 unk08;
    s32 irisRadius; /* 8.8 */
    s32 timer;
    struct ZoomBanner *banner; /* game modes 1 and 6 */
};

/* The level is lost (cart_game_over_step_run). */
struct CartGameOverStep
{
    struct CartStep base;
    struct DropBanner *level6Banner; /* level 6 */
    struct DropBanner *banner; /* levels 1-5 */
    s32 irisRadius; /* 8.8 */
    s32 timer;
};

/* The tutorial (cart_tutorial_step_run): texts, and in between short exercises that start over from the saved
 * positions when they fail. */
struct CartTutorialStep
{
    struct CartStep base;
    s32 timer;
    struct Vec2 savedA;
    struct Vec2 savedB;
    s32 savedCounter;
    struct Vec2 savedDropA; /* of the objects of the kinds 5 and 6 */
    struct Vec2 savedDropB;
    struct DialogWindow *window;
    u8 filler34[4];
    struct CartObj *mark; /* the exercise fails once Mario is 48 px past it */
    s32 savedScale;        /* the light's */
    s32 irisRadius;        /* 8.8 */
    struct Vec2 savedFocus;
    struct CartObj *focus; /* the object of kind 0x13; the texts appear at its x */
};

extern const u8 gHeapTagCartTutorialStep[];
extern const u8 gHeapTagCartReadyStep[];

// Sets up a scene transition: places both heroes at their start views, points the iris at
// Mario, turns the hblank interrupt on, runs the step's first hook, sets the screen's window
// layers for a mode-2 or mode-0 transition, and allocates the transition's sprite object.
s32 cart_setup_step_run(struct CartStep *step, struct CartGame *scene)
{
    struct CartObj *mario;
    struct CartObj *luigi;
    struct Vec2 ref;
    struct Vec2 pos;
    u16 mode;

    cart_game_load_level(scene);
    gSys.palMask = -1;
    mario = scene->mario;
    mario->pos.y = mario->u.hero.floorY = tile_ring_ground_y(&scene->tileBufs[0], mario->pos.x) << 8;
    mario->state = 9;
    luigi = scene->luigi;
    luigi->pos.y = luigi->u.hero.floorY = tile_ring_ground_y(&scene->tileBufs[1], luigi->pos.x) << 8;
    luigi->state = 9;
    ref.x = 0x7800;
    ref.y = scene->luigi->pos.y;
    VEC2_COPY(&pos, &scene->mario->pos);
    pos.x -= scene->scroll.x;
    pos.y -= scene->scroll.y;
    cart_light_set(scene->light, &ref, &pos, 0x32);
    cart_light_grow_to(scene->light, 0xFE01);
    cart_light_turn_on(scene->light);
    music_play(0, 0x16, -1);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, cart_irq_vblank);
    set_irq_callback(4, cart_irq_hblank);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    if (step != NULL)
    {
        OBJ_CALL(step, destroy, 3);
    }
    if (scene->level == 0)
    {
        mode = scene->flags & 2;
        if (mode != 0)
        {
            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
            REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
            REG_BUF_WININ = WIN_ALL_LAYERS;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_ALL;
            REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 16);
            REG_BUF_WIN0H = 0;
            REG_BUF_WIN0V = WIN_RANGE(0, 160);
        }
        else
        {
            REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        cart_light_turn_off(scene->light);
        scene->step = cart_tutorial_step_init(
            heap_new(sizeof(struct CartTutorialStep), 1, gHeapTagCartTutorialStep, 0));
    }
    else
    {
        scene->step =
            cart_ready_step_init(heap_new(sizeof(struct CartReadyStep), 1, gHeapTagCartReadyStep, 0));
    }
    return 1;
}

extern const u8 gHeapTagCartPlayStep[];
struct CartGame;

/* Iris transition, one of two variants: state 0 sets up the window and palette (or fades it when skipping),
 * state 1 shows the iris sprite, state 2 waits for the fall animation then aims the iris at the player,
 * state 3 closes the iris in on the player and picks the sprite kind from its distance, and state 4 hands
 * over to the transition's own object. */
s32 cart_ready_step_run(struct CartReadyStep *step, struct CartGame *game)
{
    u16 skip_flag;

    s32 lightX;
    struct CartPlayStep *playStep;

    cart_game_update_objects(game);
    switch (step->base.state)
    {
    case 0:
        skip_flag = game->flags & 2;
        if (skip_flag != 0)
        {
            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
            REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
            REG_BUF_WININ = WIN_ALL_LAYERS;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_ALL;
            REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 16);
            REG_BUF_WIN0H = 0;
            REG_BUF_WIN0V = WIN_RANGE(0, 160);
        }
        else
        {
            REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        step->base.state++;
    case 1:
        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        cart_title_start(game->title);
        step->base.state++;
    case 2:
        if (cart_title_update(game->title) != 3)
            break;
        step->bg2Priority = REG_BUF_BG2CNT & 3;
        step->stepX = (gCartGame->luigi->pos.x - 0x7800) / 50;
        step->stepY = (gCartGame->luigi->pos.y - 0x5000) / 50;
        step->radius = 0xA000;
        step->shrink = 0x233;
        step->timer = 0x1E;
        step->base.state++;
    case 3:
        if (cart_title_update(game->title) != 2)
        {
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            cart_light_build_rows(game->light, &game->mario->pos);
            game->light->offset.x += step->stepX;
            game->light->offset.y += step->stepY;
            step->radius -= step->shrink;
            lightX = game->light->offset.x >> 8;
            if (lightX > 10)
                cart_obj_set_anim(game->mario, 0);
            else if (lightX > 4)
                cart_obj_set_anim(game->mario, 4);
            else if (lightX > -5)
                cart_obj_set_anim(game->mario, 5);
            else
                cart_obj_set_anim(game->mario, 6);
            break;
        }
        step->base.state++;
    case 4:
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
            playStep = heap_new(sizeof(struct CartPlayStep), 1, gHeapTagCartPlayStep, 0);
            cart_step_init(&playStep->base);
            playStep->base.klass = &gCartPlayStepClass;
            playStep->irisRadius = 0;
            game->step = &playStep->base;
        }
        break;
    }
    return 1;
}

extern const struct CartLevel gCartLevels[];

extern const u8 gHeapTagCartClearStep[];
extern const u8 gHeapTagCartGameOverStep[];
extern const u8 gHeapTagCartNextStep[];

struct TileRing;

s32 cart_play_step_run(struct CartPlayStep *step, struct CartGame *game)
{
    s32 status;
    u16 soundId;

    switch (step->base.state)
    {
    case 0:
        status = cart_game_update_objects(game);
        if (status != 0)
            cart_save_results();
        if (status == 1)
        {
            if (gCartMode.level > 5 && gCartGame->level > 4)
            {
                struct CartClearStep *next;

                game_var_write(0x1D, 1);
                OBJ_CALL(&step->base, destroy, 3);
                next = heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0);
                cart_step_init(&next->base);
                next->base.klass = &gCartClearStepClass;
                next->banner = NULL;
                game->step = &next->base;
            }
            else
            {
                OBJ_CALL(&step->base, destroy, 3);
                game->step = cart_next_step_init(
                    heap_new(sizeof(struct CartNextStep), 1, gHeapTagCartNextStep, 0), game);
            }
        }
        else if (status == 2)
        {
            /* the same as above; this copy is cross-jumped into it */
            struct CartClearStep *next;

            game_var_write(0x1D, 1);
            OBJ_CALL(&step->base, destroy, 3);
            next = heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0);
            cart_step_init(&next->base);
            next->base.klass = &gCartClearStepClass;
            next->banner = NULL;
            game->step = &next->base;
            return 1;
        }
        else if (status == 3)
        {
            if (gCartMode.level > 5)
            {
                if ((s16)gCartGame->counter->value == 0)
                    game_var_write(0x1D, 0);
                else
                    game_var_write(0x1D, 1);
            }
            else
                game_var_write(0x1D, 0);
            OBJ_CALL(&step->base, destroy, 3);
            game->step = cart_game_over_step_init(
                heap_new(sizeof(struct CartGameOverStep), 1, gHeapTagCartGameOverStep, 0));
            return 1;
        }
        break;

    case 1:
        tile_ring_free_buffers(&game->tileBufs[2]);
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        game->flags &= 0xFFFF & ~CART_FLAG_BG0;
        step->base.state++;
        break;

    case 2:
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        STORE_NEW(game->window,
                  window_obj_setup(heap_new(sizeof(struct DialogWindow), 0, gHeapTagWindowObj, 0), 0, 2, 0x1C,
                                   0xD));
        /* the constant in a variable: a plain constant store adds the field offset first */
        soundId = 0x6F;

        game->window->soundId = soundId;
        win_set_layout(game->window, LANG_TEXT(0x11C518), 0x35, 0x3D);
        step->base.state++;
        break;

    case 3:
        status = obj_flush_anim(game->window);
        if (status != -1)
        {
            obj_release_and_flush(game->window, 0);
            if (status == 1)
                step->base.state = 0xA;
            else if (status == 2 || status == 999)
            {
                REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
                step->base.state++;
            }
        }
        break;

    case 4:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
        step->base.state++;
        break;

    case 5:
        tile_ring_init_packed(&game->tileBufs[2], gCartLevels[game->level].mapBack, 0x60, 0x20, 0, 0,
                              0x0600E000, NULL);
        tile_ring_copy_to_vram(&game->tileBufs[2]);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(28);
        REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        game->flags |= CART_FLAG_BG0;
        step->base.state = 0;
        break;

    case 10:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= 2;
        REG_IME = 1;
        set_irq_callback(4, cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= 2;
        REG_IME = 1;
        step->base.state = 0xB;
        break;

    case 11:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        game_var_write(0x1D, 0);
        if (gCartMode.keepBlend)
        {
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        else
        {
            REG_BUF_BLDCNT = 0xDF;
            REG_BLDCNT = REG_BUF_BLDCNT;
            REG_BUF_BLDY = 0x1F;
            REG_BLDY = REG_BUF_BLDY;
            BG_PALETTE(0)[0] = 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }
    return 1;
}

static inline struct CartObj *ddf_find_kind_sub(struct CartGame *game, s32 kind, s32 sub)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind && game->objects[i]->variant == sub)
            return game->objects[i];
    }
    return 0;
}

static inline struct CartObj *ddf_find_kind(struct CartGame *game, s32 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return 0;
}

/* Puts a character back at a saved position (its previous position too). */
static inline void ddf_char_put(struct CartObj *o, struct Vec2 *pos)
{
    o->pos = *pos;
    o->prev = *pos;
}

static inline u32 ddf_char_falling(struct CartObj *o)
{
    s32 y = o->pos.y;
    s32 limit = o->u.hero.floorY;

    return y < limit;
}

static inline u32 ddf_char_idle(struct CartObj *o)
{
    return o->state == 0;
}

static inline s32 ddf_counter_get(struct CartCounter *c)
{
    return (s16)c->value;
}

static inline void ddf_counter_set(struct CartCounter *c, s16 value)
{
    if (value < 0)
        c->value = 0;
    else
        c->value = value;
    cart_counter_show(c);
}

/* Switches the hblank interrupt handler to the iris window, with the interrupt off. */
static inline void ddf_hblank_iris(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, cart_irq_hblank_bars);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= 2;
    REG_IME = 1;
}

/* Switches the hblank interrupt handler back to cart_irq_hblank. */
static inline void ddf_hblank_line(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, cart_irq_hblank);
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= 2;
    REG_IME = 1;
}

/* Puts the light around Mario. */
static inline void trans_place_cam_obj(struct CartGame *game)
{
    struct Vec2 pos;

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_follow_mario(game->light, &pos);
}

s32 cart_tutorial_step_run(struct CartTutorialStep *step, struct CartGame *game)
{
    s32 j;
    struct CartObj *ch;
    struct CartCounter *counter;
    struct CartStep **next;
    struct CartClearStep *clearStep;
    s32 mask;

    mask = -5;
    switch (step->base.state)
    {
    case 0:
        step->window = game->window;
        cart_game_set_stopped(game, 1);
        cart_light_turn_off(game->light);
        cart_light_allow_change(game->light, 0);
        game->light->flags |= 0x20;
        REG_BUF_DISPCNT |=
            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        REG_BUF_BG0CNT &= ~BGCNT_PRIORITY_MASK;
        step->base.state = 0x14;
    case 0x14:
        step->timer = 0x3C;
        step->base.state = 0x1E;
        break;
    case 0x1E:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C43C));
        step->base.state = 0x15;
        break;
    case 0x15:
        if (cart_tutorial_text_done(step) != 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11CA54));
        step->base.state++;
        break;
    case 0x16:
        if (cart_tutorial_text_done(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0x1E;
        step->base.state = 0x20;
    case 0x20:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        step->base.state = 0x21;
        break;
    case 0x21:
    {
        struct Vec2 pos;

        if ((gSys.keys[0].pressed & 1) == 0)
            break;
        play_sound(0x54, -1);
        game->light->offset.x += 0x3C00;
        VEC2_COPY(&pos, &game->mario->pos);
        pos.x -= game->scroll.x;
        pos.y -= game->scroll.y;
        cart_light_follow_mario(game->light, &pos);
        cart_light_turn_on(game->light);
        obj_release_and_flush(game->window, 1);
        step->timer = 0x3C;
        step->base.state = 0x1F;
        break;
    }
    case 0x1F:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C464));
        step->base.state = 0x17;
        break;
    case 0x17:
        if (cart_tutorial_text_done(step) != 0)
            break;
        game->flags |= CART_FLAG_LIGHT_KEYS;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0xB4;
        step->base.state++;
    case 0x18:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_LIGHT_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C478));
        step->base.state++;
        break;
    case 0x19:
        if (obj_flush_anim(game->window) != 0)
            break;
        game->flags |= CART_FLAG_LIGHT_KEYS;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state++;
        break;
    case 0x1A:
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
        if (SQRT(dx * dx + dy * dy) > 0xFFF)
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_LIGHT_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(0x11CA40));
        step->base.state++;
        break;
    }
    case 0x1B:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        step->timer = 0x3C;
        step->base.state++;
    case 0x1C:
        if (--step->timer > 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C9DC));
        step->base.state++;
        break;
    case 0x1D:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->base.state = 0x28;
        break;
    case 0x28:
        gCartGame->mario->u.hero.flags |= HERO_FLAG_NO_JUMP;
        gCartGame->luigi->u.hero.flags |= HERO_FLAG_NO_JUMP;
        for (j = 0; j < 2; j++)
            cart_game_set_stopped(game, j);
        cart_tutorial_show_text(step, LANG_TEXT(0x11C9F0));
        step->base.state++;
        break;
    case 0x29:
        if (cart_tutorial_text_done(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0x1E;
        step->base.state++;
        break;
    case 0x2A:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= CART_FLAG_JUMP_KEYS;
        gCartGame->mario->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        gCartGame->luigi->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        if (ddf_char_falling(game->luigi))
        {
            cart_tutorial_show_text(step, LANG_TEXT(0x11C3B0));
            game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
            step->base.state = 0x32;
            break;
        }
        if (ddf_char_falling(game->mario))
            step->base.state = 0x2B;
        break;
    case 0x32:
        obj_flush_anim(game->window);
        if (ddf_char_falling(game->luigi))
            break;
        step->base.state = 0x28;
        break;
    case 0x2B:
        if (ddf_char_falling(game->mario))
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
        gCartGame->mario->u.hero.flags |= HERO_FLAG_NO_JUMP;
        gCartGame->luigi->u.hero.flags |= HERO_FLAG_NO_JUMP;
        step->base.state++;
    case 0x2C:
        step->base.state++;
    case 0x2D:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C39C));
        step->base.state++;
    case 0x2E:
        if (cart_tutorial_text_done(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0x1E;
        step->base.state++;
    case 0x2F:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= CART_FLAG_JUMP_KEYS;
        gCartGame->mario->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        gCartGame->luigi->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        if (ddf_char_falling(game->mario))
        {
            cart_tutorial_show_text(step, LANG_TEXT(0x11C3B0));
            game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
            step->base.state++;
            break;
        }
        if (ddf_char_falling(game->luigi))
            step->base.state = 0x5A;
        break;
    case 0x30:
        obj_flush_anim(game->window);
        if (ddf_char_falling(game->mario))
            break;
        step->base.state = 0x2D;
        break;
    case 0x5A:
        if (ddf_char_falling(game->luigi))
            break;
        game->flags &= 0xFFFF & ~CART_FLAG_JUMP_KEYS;
        cart_tutorial_show_text(step, LANG_TEXT(0x11CA04));
        step->base.state++;
    case 0x5B:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->base.state = 0x64;
        break;
    case 0x64:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C3C4));
        step->base.state++;
    case 0x65:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->base.state = 0x66;
        break;
    case 0x66:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C3D8));
        step->base.state++;
    case 0x67:
        if (cart_tutorial_text_done(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state = 0x6E;
        break;
    case 0x6E:
        cart_game_set_stopped(game, 0);
        game->mario->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        game->luigi->u.hero.flags &= 0xFFFF & ~HERO_FLAG_NO_JUMP;
        step->savedA = game->mario->pos;
        step->savedB = game->luigi->pos;
        step->mark = ddf_find_kind_sub(game, CART_OBJ_DIAMOND, 0);
        step->savedFocus = step->focus->pos;
        step->timer = 0x5A;
        step->base.state++;
    case 0x6F:
        obj_slide_advance(game->window);
        if (game->mario->pos.x > step->mark->pos.x + 0x3000)
        {
            cart_game_set_stopped(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(0x11CA18));
            step->base.state = 0x71;
            break;
        }
        if (ddf_counter_get(game->counter) != 1)
            break;
        cart_game_set_stopped(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        step->base.state++;
        break;
    case 0x70:
        step->mark = ddf_find_kind_sub(game, CART_OBJ_DIAMOND, 1);
        step->base.state = 0x78;
        break;
    case 0x71:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        ddf_hblank_iris();
        step->base.state = 0x72;
        break;
    case 0x72:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        trans_place_cam_obj(game);
        ddf_char_put(game->mario, &step->savedA);
        ddf_char_put(game->luigi, &step->savedB);
        step->focus->pos = step->savedFocus;
        step->base.state = 0x73;
        break;
    case 0x73:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x64;
        break;
    case 0x78:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C3EC));
        step->base.state++;
        break;
    case 0x79:
        if (cart_tutorial_text_done(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->savedA = game->mario->pos;
        step->savedB = game->luigi->pos;
        step->savedFocus = step->focus->pos;
        cart_game_set_stopped(game, 0);
        step->base.state++;
        break;
    case 0x7A:
        obj_slide_advance(game->window);
        if (game->luigi->pos.x > step->mark->pos.x + 0x3000)
        {
            cart_game_set_stopped(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(0x11CA18));
            step->base.state = 0x7C;
            break;
        }
        if (ddf_counter_get(game->counter) != 2)
            break;
        cart_game_set_stopped(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11CA2C));
        step->base.state++;
        break;
    case 0x7B:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->base.state = 0x82;
        break;
    case 0x7C:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x7D:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        trans_place_cam_obj(game);
        ddf_char_put(game->mario, &step->savedA);
        ddf_char_put(game->luigi, &step->savedB);
        step->focus->pos = step->savedFocus;
        step->base.state++;
        break;
    case 0x7E:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x78;
        break;
    case 0x82:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C414));
        step->base.state++;
    case 0x83:
        if (obj_flush_anim(game->window) != 0)
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C428));
        step->base.state++;
    case 0x84:
        if (obj_flush_anim(game->window) != 0)
            break;
        step->savedA = game->mario->pos;
        step->savedB = game->luigi->pos;
        step->savedCounter = ddf_counter_get(game->counter);
        step->savedDropA = ddf_find_kind(game, CART_OBJ_MARIO_DROPPER)->pos;
        step->savedDropB = ddf_find_kind(game, CART_OBJ_LUIGI_DROPPER)->pos;
        step->savedFocus = step->focus->pos;
        step->timer = 0x294;
        cart_game_set_stopped(game, 0);
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state++;
        break;
    case 0x85:
        obj_slide_advance(game->window);
        if (--step->timer < 0)
        {
            cart_game_set_stopped(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            step->base.state = 0x8B;
            break;
        }
        if (ddf_counter_get(game->counter) != 0)
            break;
        cart_game_set_stopped(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11CA18));
        step->base.state++;
        break;
    case 0x86:
        if (cart_tutorial_text_done(step) != 0)
            break;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x87:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        ch = ddf_find_kind(game, CART_OBJ_MARIO_DROPPER);
        ch->pos = step->savedDropA;
        ch->prev = step->savedDropA;
        ch->speedX = 0;
        ch->speedY = 0;
        ch->state = 0;
        ch = ddf_find_kind(game, CART_OBJ_LUIGI_DROPPER);
        ch->pos = step->savedDropB;
        ch->prev = step->savedDropB;
        ch->speedX = 0;
        ch->speedY = 0;
        ch->state = 0;
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        trans_place_cam_obj(game);
        ddf_char_put(game->mario, &step->savedA);
        ddf_char_put(game->luigi, &step->savedB);
        ddf_counter_set(game->counter, step->savedCounter);
        step->focus->pos = step->savedFocus;
        step->base.state++;
        break;
    case 0x88:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x82;
        break;
    case 0x8B:
        step->savedA = game->mario->pos;
        step->savedB = game->luigi->pos;
        step->savedScale = cart_light_get_scale(game->light);
        step->savedFocus = step->focus->pos;
        step->base.state = 0x8C;
        break;
    case 0x8C:
        cart_tutorial_show_text(step, LANG_TEXT(0x11C504));
        step->mark = ddf_find_kind(game, CART_OBJ_BATTERY);
        step->base.state++;
        break;
    case 0x8D:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        cart_light_allow_change(game->light, 1);
        cart_game_set_stopped(game, 0);
        game->light->flags &= mask;
        step->base.state++;
    case 0x8E:
        if (game->mario->pos.x > step->mark->pos.x + 0x3000)
        {
            cart_game_set_stopped(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            cart_tutorial_show_text(step, LANG_TEXT(0x11CA18));
            step->base.state++;
            break;
        }
        if ((game->light->flags & 4) == 0)
            break;
        step->timer = 0x14;
        step->base.state = 0x96;
        break;
    case 0x8F:
        if (obj_flush_anim(game->window) != 0)
            break;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x90:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        trans_place_cam_obj(game);
        ddf_char_put(game->mario, &step->savedA);
        ddf_char_put(game->luigi, &step->savedB);
        game->light->scale = step->savedScale;
        step->focus->pos = step->savedFocus;
        step->base.state = 0x91;
        break;
    case 0x91:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x8C;
        break;
    case 0x96:
        if (--step->timer > 0)
            break;
        cart_game_set_stopped(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        cart_tutorial_show_text(step, LANG_TEXT(0x11C9C8));
        step->base.state++;
    case 0x97:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        step->timer = 0;
        step->base.state++;
    case 0x98:
        if (--step->timer > 0)
            break;
        step->base.state++;
    case 0x99:
        cart_game_set_stopped(game, 0);
        if (game->levelRecord == 0)
            write_var(0x1CDF, 1);
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        counter = game->counter;
        next = &game->step;
        if (counter != NULL)
        {
            register struct CartCounter *c asm("r4") = counter;
            struct Sprite *digit;

            for (j = 0; j < 3; j++)
            {
                if ((digit = c->digits[j]) != NULL)
                    sprite_delete(digit);
            }
            heap_delete(counter);
        }
        game->counter = NULL;
        OBJ_CALL(&step->base, destroy, 3);
        clearStep = heap_new(sizeof(struct CartClearStep), 1, gHeapTagCartClearStep, 0);
        cart_step_init(&clearStep->base);
        clearStep->base.klass = &gCartClearStepClass;
        clearStep->banner = NULL;
        *next = &clearStep->base;
        return 1;
    }
    cart_game_update_objects(game);
    return 1;
}

extern const u8 gHeapTagCartGameOverBanner[];

extern const u8 gHeapTagCartLevel6Banner[];

#define BLDCNT_DARKEN_ALL 0xDF // darken BG0-3 and sprites
#define BLDY_BLACK 0x1F // as dark as it goes

extern const u8 gHeapTagCartSetupStep[];

static inline void trans_reset_char(struct CartObj *o)
{
    o->sprite->rotation = 0;
    o->sprite->flags.bits.hidden = 0;
    o->u.hero.flags &= 0xFFFF & ~HERO_FLAG_HURT;
    o->speedX = 0;
}

static inline void trans_track_view(struct CartObj *o, void *view)
{
    s32 vy = tile_ring_ground_y(view, o->pos.x) << 8;
    o->u.hero.floorY = vy;
    if (o->pos.y > vy)
    {
        o->pos.y = vy;
        o->speedX = o->pos.x - o->prev.x;
        o->speedY = vy - o->prev.y;
        o->prev.x = o->pos.x;
        o->prev.y = vy;
    }
    else
    {
        cart_obj_update_speed(o);
    }
}

/* First object of the given kind in the game's object pool, or 0. */
static inline struct CartObj *trans_find_kind(struct CartGame *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return 0;
}

/* Makes the step that ends a level (cart_next_step_run): finds the two signs, sets up the two
 * sliding sprites and keeps the counter's value for the next level. */
struct CartStep *cart_next_step_init(struct CartNextStep *step, struct CartGame *scene)
{
    step->base.state = 0;
    step->base.klass = &gCartNextStepClass;
    step->timer = 0;
    step->unk14 = 0;
    step->fade = 0;
    step->signA = trans_find_kind(scene, CART_OBJ_MARIO_SIGN);
    step->signB = trans_find_kind(scene, CART_OBJ_LUIGI_SIGN);
    slide_banner_start(scene->clearBanner);
    scene->diamonds = scene->counter->value;
    return &step->base;
}

static inline u32 trans_char_falling(struct CartObj *o)
{
    s32 y = o->pos.y;
    s32 limit = o->u.hero.floorY;

    return y < limit;
}

static inline void trans_sync_cam(struct CartObj *o, struct CartGame *game)
{
    OBJ_CALL(o, placeSprite, &game->scroll);
}

/* While the scene waits, the heroes go on moving under gravity. */
#define CART_MOVE_BROS(scene)                                \
    {                                                        \
        s32 speed = scene->gravity;                          \
                                                             \
        cart_obj_move_by_speed(scene->mario, speed);         \
        speed = scene->gravity;                              \
        cart_obj_move_by_speed(scene->luigi, speed);         \
        trans_track_view(scene->mario, &scene->tileBufs[0]); \
        trans_track_view(scene->luigi, &scene->tileBufs[1]); \
        trans_sync_cam(scene->mario, scene);                 \
        trans_sync_cam(scene->luigi, scene);                 \
    }

/* One frame of a scene transition: 0-3 fall through (reset both characters, wait 45 frames,
 * wait until both have landed, run the effect, then start the closing animations), 4 waits 65
 * frames and turns on the HBlank iris window, 5 closes the iris, blacks the screen out and ends
 * the scene, starting the next one unless it was the last. Returns 0 once the last has ended. */
u32 cart_next_step_run(struct CartNextStep *step, struct CartGame *scene)
{
    struct CartStep *setupStep;
    switch (step->base.state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->mario);
        trans_reset_char(scene->luigi);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 1:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case 2:
        if (trans_char_falling(scene->mario) || trans_char_falling(scene->luigi))
            break;
        step->base.state++;
        /* fall through */
    case 3:
        if (slide_banner_step(scene->clearBanner) == 0)
            break;
        OBJ_CALL(scene->mario, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(scene->luigi, update, &scene->tileBufs[1], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 CART_MSG_LEVEL_END);
        step->timer = 65;
        step->base.state++;
        break;
    case 4:
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, CART_MSG_FRAME);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, CART_MSG_FRAME);
        if (--step->timer > 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        step->fade = 0;
        gCartLines->barLines = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 5:
        gCartLines->barLines = step->fade >> 8;
        step->fade += 0x200;
        if (step->fade <= 0x5000)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BLDCNT = REG_BUF_BLDCNT;
        REG_BUF_BLDY = BLDY_BLACK;
        REG_BLDY = REG_BUF_BLDY;
        BG_PALETTE(0)[0] = 0;
        cart_game_free_level(scene);
        music_stop(0);
        if (++scene->level > 5)
        {
            scene->level = 6;
            REG_BUF_BLDY = 0;
            OBJ_CALL(&step->base, destroy, 3);
            return 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        setupStep = heap_new(sizeof(struct CartStep), 1, gHeapTagCartSetupStep, 0);

        cart_step_init(setupStep);
        setupStep->klass = &gCartSetupStepClass;
        scene->step = setupStep;
        return 1;
    default:
        break;
    }

    CART_MOVE_BROS(scene);
    return 1;
}

/* One frame of a scene transition, like cart_next_step_run but with a camera object that
 * slides in from the left (state 2) before the effect runs: 0-1 reset both characters and wait
 * 45 frames, 2 slides the camera object across the screen and then sets both characters' closing
 * sprites, 3 runs the effect and turns on the HBlank iris window, 4 closes the iris, 5 waits 60
 * frames, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 cart_clear_step_run(struct CartClearStep *step, struct CartGame *scene)
{
    u32 done;

    switch (step->base.state)
    {
    case 0:
        scene->flags = scene->flags & 0xFFF6;
        trans_reset_char(scene->mario);
        trans_reset_char(scene->luigi);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 1:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case 2:
    {
        s32 camX = scene->light->radius + 4;

        cart_light_set_radius(scene->light, camX);
        trans_place_cam_obj(scene);
        if (camX <= 240)
            break;
    }
        if (scene->mario->kind == 0)
            cart_obj_set_anim(scene->mario, 0xB);
        else
            cart_obj_set_anim(scene->mario, 0xC);
        if (scene->luigi->kind == 0)
            cart_obj_set_anim(scene->luigi, 0xB);
        else
            cart_obj_set_anim(scene->luigi, 0xC);
        if (CART_LEVEL == 1 || CART_LEVEL == 6)
            step->banner =
                zoom_banner_init(heap_new(sizeof(struct ZoomBanner), 1, gHeapTagCartLevel6Banner, 0));
        else
            slide_banner_start(scene->clearBanner);
        step->base.state++;
        break;
    case 3:
        if (CART_LEVEL == 1 || CART_LEVEL == 6)
            done = zoom_banner_step(step->banner);
        else
            done = slide_banner_step(scene->clearBanner);
        if (done == 0)
            break;
        REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
        REG_BUF_BLDY = BLDY_BLACK;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        break;
    case 4:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x400;
        if (step->irisRadius <= 0x5000)
            break;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case 5:
        if (--step->timer > 0)
            break;
        if (gCartMode.keepBlend)
        {
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDCNT = REG_BUF_BLDCNT;
            REG_BUF_BLDY = BLDY_BLACK;
            REG_BLDY = REG_BUF_BLDY;
            BG_PALETTE(0)[0] = 0;
        }
        if (step->banner != NULL)
            zoom_banner_destroy(step->banner, 3);
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

    CART_MOVE_BROS(scene);
    return 1;
}

/* One frame of a scene transition, like cart_next_step_run but with the record's own two
 * effects: 0-1 reset both characters and wait until both have landed, 2 waits 45 frames and sets
 * both characters' closing sprites, 3 runs the effect (effD in game modes up to 5, else effA) and
 * turns on the HBlank iris window, 4 closes the iris, 5 waits 60 frames, 6 turns the HBlank
 * handler off again, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 cart_game_over_step_run(struct CartGameOverStep *step, struct CartGame *scene)
{
    u32 done;

    switch (step->base.state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->mario);
        trans_reset_char(scene->luigi);
        step->base.state++;
        /* fall through */
    case 1:
        if (trans_char_falling(scene->mario) || trans_char_falling(scene->luigi))
            break;
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 2:
        if (--step->timer > 0)
            break;
        if (gCartGame->mario->kind == 0)
            cart_obj_set_anim(gCartGame->mario, 0xD);
        else
            cart_obj_set_anim(gCartGame->mario, 0xE);
        if (gCartGame->luigi->kind == 0)
            cart_obj_set_anim(gCartGame->luigi, 0xD);
        else
            cart_obj_set_anim(gCartGame->luigi, 0xE);
        step->base.state++;
        /* fall through */
    case 3:
        if (gCartMode.level <= 5)
            done = game_over_banner_step(step->banner);
        else
            done = level6_game_over_banner_step(step->level6Banner);
        if (done == 0)
            break;
        step->irisRadius = 0;
        gCartLines->barLines = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, cart_irq_hblank_bars);
        REG_IME = 0;
        REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        /* fall through */
    case 4:
        gCartLines->barLines = step->irisRadius >> 8;
        step->irisRadius += 0x400;
        if (step->irisRadius <= 0x5000)
            break;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case 5:
        if (--step->timer > 0)
            break;
        step->base.state++;
        /* fall through */
    case 6:
        /* remove the HBlank handler again */
        set_irq_callback(IRQ_SLOT_HBLANK, NULL);
        REG_IME = 0;
        REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        if (gCartMode.keepBlend)
        {
            REG_BUF_BLDCNT = 0;
            REG_BUF_BLDY = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
            REG_BLDCNT = REG_BUF_BLDCNT;
            REG_BUF_BLDY = BLDY_BLACK;
            REG_BLDY = REG_BUF_BLDY;
            BG_PALETTE(0)[0] = 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

    CART_MOVE_BROS(scene);
    return 1;
}

/* Destroys the game-over step with its banner; flags bit 0 also frees the step. */
void cart_game_over_step_destroy(struct CartGameOverStep *step, u32 flags)
{
    step->base.klass = &gCartGameOverStepClass;
    if (step->level6Banner != NULL)
    {
        level6_game_over_banner_destroy(step->level6Banner, 3);
    }
    if (step->banner != NULL)
    {
        game_over_banner_destroy(step->banner, 3);
    }
    step->base.klass = &gCartStepClass;
    if (flags & 1)
    {
        heap_delete(step);
    }
}

/* Makes the game-over step and its banner: banner in levels 1-5, level6Banner in level 6. */
struct CartStep *cart_game_over_step_init(struct CartGameOverStep *step)
{
    struct DropBanner *buf;

    step->base.state = 0;
    step->base.klass = &gCartGameOverStepClass;
    step->irisRadius = 0;
    step->timer = 0;
    step->level6Banner = NULL;
    step->banner = NULL;
    if (gCartMode.level <= 5)
    {
        buf = heap_new(sizeof(struct DropBanner), 1, gHeapTagCartGameOverBanner, 0);
        step->banner = game_over_banner_init(buf);
    }
    else
    {
        buf = heap_new(sizeof(struct DropBanner), 1, gHeapTagCartGameOverBanner, 0);
        step->level6Banner = level6_game_over_banner_init(buf);
    }
    return &step->base;
}

/* Draws the text `arg` for a scroll object at the sub-object's screen X (its X minus the camera X, scaled
   down by 256), on the row y = 0x50. */
void cart_tutorial_show_text(struct CartTutorialStep *step, u8 *text)
{
    s32 x = (step->focus->pos.x - gCartGame->scroll.x) >> 8;

    win_draw_text(gCartGame->window, text, x, 0x50, 1);
}

/* Returns 1 once the transition object's animation has finished (obj_flush_anim gives a nonzero
 * result for its class), 0 while it is still running. */
s32 cart_tutorial_text_done(struct CartTutorialStep *step)
{
    if (obj_flush_anim(step->window) != 0)
    {
        return 1;
    }
    return 0;
}

/* The first object of a kind (enum CartObjKind) */
static inline struct CartObj *find_object(struct CartGame *game, s32 kind)
{
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] != NULL && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return NULL;
}

/* Makes the tutorial step; its focus is the scene's object of kind CART_OBJ_GUIDE. */
struct CartStep *cart_tutorial_step_init(struct CartTutorialStep *step)
{
    step->base.state = 0;
    step->base.klass = &gCartTutorialStepClass;
    step->timer = 0;
    step->savedCounter = 0;
    step->window = NULL;
    step->mark = NULL;
    step->focus = find_object(gCartGame, CART_OBJ_GUIDE);
    return &step->base;
}

/* Makes the step that starts a level (cart_ready_step_run). */
struct CartStep *cart_ready_step_init(struct CartReadyStep *step)
{
    step->base.state = 0;
    step->base.klass = &gCartReadyStepClass;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 0x7E00;
    step->unk14 = 0;
    return &step->base;
}

/* Resets the object's class to gCartStepClass and clears its first word. */
void cart_step_init(struct CartStep *step)
{
    step->klass = &gCartStepClass;
    step->state = 0;
}

/* Releases the title's sprite; flags bit 0 also frees the title. */
void cart_title_destroy(struct CartTitle *title, u32 flags)
{
    if (title->sprite != NULL)
    {
        sprite_delete(title->sprite);
    }
    if (flags & 1)
    {
        heap_delete(title);
    }
}

/* Sets up the title: it covers 240 px in 30 frames and slows down to 0 on the way (speed is the square
 * root of 2 * distance * accel). */
struct CartTitle *cart_title_init(struct CartTitle *title)
{
    s32 frames = 0x1E;
    s32 timer;

    title->accel = frames;
    title->x = 0;
    title->y = 0x3C00;
    timer = SQRT(frames * 0xF000);
    title->speed = timer;
    title->unk18 = 0;
    title->sprite = NULL;
    title->timer = 0;
    title->state = 0;
    return title;
}

/* Shows the counter's value: loads the record of each digit into its sprite. */
void cart_counter_show(struct CartCounter *counter)
{
    struct Sprite *digit;
    s32 hundreds;
    s32 tens;
    s32 ones;

    digit = counter->digits[0];
    hundreds = counter->value / 0x64;
    sprite_set_anim(digit, hundreds + counter->firstRecord, 0, NULL, 0);
    digit = counter->digits[1];
    tens = (counter->value / 0xA) % 0xA;
    sprite_set_anim(digit, tens + counter->firstRecord, 0, NULL, 0);
    digit = counter->digits[2];
    ones = counter->value % 0xA;
    sprite_set_anim(digit, ones + counter->firstRecord, 0, NULL, 0);
}

/* Stops the counter's shaking or blinking. */
void cart_counter_stop_effect(struct CartCounter *counter)
{
    counter->effect = COUNTER_EFFECT_NONE;
}

/* Adds value to the counter, not below 0, and redraws it; for 100 frames it shakes after a drop or
 * blinks after a rise. */
void cart_counter_add(struct CartCounter *counter, s16 value)
{
    if (counter->value + value < 0)
    {
        counter->value = 0;
    }
    else
    {
        counter->value = counter->value + value;
    }
    if (value < 0)
    {
        counter->effectTimer = 0x64;
        counter->effect = COUNTER_EFFECT_SHAKE;
    }
    else if (value > 0)
    {
        counter->effectTimer = 0x64;
        counter->effect = COUNTER_EFFECT_BLINK;
    }
    cart_counter_show(counter);
}

/* The counter's value. */
s16 cart_counter_get(struct CartCounter *counter)
{
    return counter->value;
}

/* Sets the counter's value (0 when negative) and redraws it. */
void cart_counter_set(struct CartCounter *counter, s16 value)
{
    if (value < 0)
    {
        counter->value = 0;
    }
    else
    {
        counter->value = value;
    }
    cart_counter_show(counter);
}

/* Releases the counter's sprites; flags bit 0 also frees the counter. */
void cart_counter_destroy(struct CartCounter *counter, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (counter->digits[i] != NULL)
        {
            sprite_delete(counter->digits[i]);
        }
    }
    if (flags & 1)
    {
        heap_delete(counter);
    }
}

/* Advances a transition object one frame: accelerates its speed, moves it, and keeps it on the
 * ground height from tile_ring_ground_y. Modes 3 and 4 hand the frame to the object's class callbacks. */
s32 cart_guide_update(struct CartObj *obj, struct TileRing *view, u16 speed, u32 unused, u8 msg)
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
        obj->speedX = obj->speedX + obj->accelX;
        step = speed;
        obj->speedY = step + obj->speedY;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        if (obj->pos.y > tile_ring_ground_y(view, obj->pos.x) << 8)
        {
            obj->speedY = 0;
            obj->pos.y = tile_ring_ground_y(view, obj->pos.x) << 8;
        }
        break;
    }
    return 0;
}

/* Returns 1 when the object's byte at +0x24 is zero, otherwise 0. */
s32 cart_guide_stands(struct CartObj *obj)
{
    return obj->state == 0;
}

/* Sets up a timed transition: its start offset is the negated jumpSpeed of gCartGame, it loads
 * record 2 into the object's sprite, and it runs for 10 frames in state 2. */
void cart_guide_jump(struct CartObj *obj)
{
    obj->speedY = -gCartGame->jumpSpeed;
    sprite_set_anim(obj->sprite, 2, 0, NULL, 0);
    obj->u.mover.timer = 0xA;
    obj->state = 2;
}

/* Gives a transition object the Df80 class and resets it with the given flags (see cart_obj_destroy). */
void cart_guide_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartGuideClass;
    cart_obj_destroy(obj, flags);
}

/* Makes the tutorial's focus object (class Df80) with its sprite. */
struct CartObj *cart_guide_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartGuideClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Update of an object that only moves: gains its acceleration, moves, and stays on the ground under it. */
s32 cart_flame_update(struct CartObj *obj, struct TileRing *ctx, u16 baseSpeed, u32 unused, u8 msg)
{
    s32 step = baseSpeed;
    s32 viewLimit;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        return 0;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        break;
    default:
        obj->speedX = obj->speedX + obj->accelX;
        step = (s16)step;
        step += obj->accelY;
        obj->speedY = obj->speedY + step;
        obj->pos.x += obj->speedX;
        obj->pos.y += obj->speedY;
        viewLimit = tile_ring_ground_y(ctx, obj->pos.x) << 8;
        if (obj->pos.y > viewLimit)
        {
            obj->pos.y = tile_ring_ground_y(ctx, obj->pos.x) << 8;
        }
        break;
    }
    return 0;
}

/* Gives the transition object the Dfc0 class (gCartFlameClass), then resets it with arg. */
void cart_flame_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartFlameClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a flame (class Dfc0) with its sprite. */
struct CartObj *cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartFlameClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Empty no-op: a callback slot that does nothing. */
void cart_lamp_place_sprite(void)
{
}

/* Update of an object that does nothing: shows its sprite near the screen and hides it when it leaves
 * (state 1). */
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

/* Gives the transition object the E040 class, then resets it with flags. */
void cart_lamp_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLampClass;
    cart_obj_destroy(obj, flags);
}

/* Sets up a transition object as class E040 with the given kind (the record is arg): inits it
 * from the record, sets the class and kind, and creates its sprite. Returns obj. */
struct CartObj *cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLampClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Puts a transition object in class gCartBatteryClass, then resets it from animation record `record`. */
void cart_battery_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartBatteryClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a battery (class E000) with its sprite; its start position is its home spot. */
struct CartObj *cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    u32 x;
    s32 y;
    cart_obj_init(obj, spawn);
    obj->klass = &gCartBatteryClass;
    obj->u.battery.param = kind;
    x = obj->pos.x;
    y = obj->pos.y;
    obj->u.battery.home.x = x;
    obj->u.battery.home.y = y;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's sprite on screen: positions the object relative to the camera, then sets the sprite's
 * x from the object's 8.8 x position and its y from the scroll value in gCartLines, both minus the camera. */
void cart_cheep_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;
    s32 camY;

    cart_obj_place_sprite(obj, cam);
    sprite = obj->u.overlay.sprite;
    if (sprite != NULL)
    {
        s32 camX = cam->x;

        sprite->x = (obj->pos.x - camX) >> 8;
        sprite = obj->u.overlay.sprite;
        camY = cam->y;

        sprite->y = ((gCartLines->surfaceY << 8) - camY) >> 8;
    }
}

void cart_cheep_destroy(struct CartObj *obj, u32 flags)
{
    // Sets the object's class to gCartCheepClass, then resets it (flags bit 0 also frees it).
    obj->klass = &gCartCheepClass;
    cart_obj_destroy(obj, flags);
}

/* Update of the end sign on Luigi's ground: stands on the ground and, once the level ends, shows
 * sprite kind 0x3C, whose animation holds its last frame. */
s32 cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    struct Sprite *sprite;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        break;
    case CART_MSG_LEVEL_END:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->pos.y = tile_ring_ground_y(ctx, obj->pos.x) << 8;
            break;
        case 2:
            cart_obj_set_anim(obj, 0x3c);
            sprite = cart_obj_get_sprite(obj);
            sprite->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        }
    }
    return 0;
}

/* Gives the transition object the E0C0 class, then resets it (cart_obj_destroy; arg is its flags). */
void cart_luigi_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLuigiSignClass;
    cart_obj_destroy(obj, flags);
}

/* Initialises a transition object from its init record, sets its class to gCartLuigiSignClass,
 * stores kind in its sprite pair and creates the sprite. Returns obj. */
struct CartObj *cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLuigiSignClass;
    obj->u.param = kind;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object and its sprite at the camera-relative position: the sprite's x and y are the object's
 * x and y minus the camera, in 8.8 fixed point (>> 8). */
void cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;
    s32 camY;

    cart_obj_place_sprite(obj, cam);
    sprite = obj->u.overlay.sprite;
    if (sprite != NULL)
    {
        s32 camX = cam->x;

        sprite->x = (obj->pos.x - camX) >> 8;
        sprite = obj->u.overlay.sprite;
        camY = cam->y;

        sprite->y = (obj->pos.y - camY) >> 8;
    }
}

/* Switches a transition object to the E100 class: sets its class, frees the child object it owns
   (if any) and resets the object with flags. */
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

/* Update of the coin goal: each hero past it gets state 6; returns 1 once both are. */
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
            hero->state = 6;
        }
        hero = gCartGame->luigi;
        if (obj->pos.x - hero->pos.x < 0)
        {
            count++;
            hero->state = 6;
        }
        if (count > 1)
            obj->state = 2;
        return 0;
    case 2:
        return 1;
    }
    return 0;
}

/* Gives the transition object the E140 class (gCartDiamondGoalClass), then resets it with arg. */
void cart_diamond_goal_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartDiamondGoalClass;
    cart_obj_destroy(obj, flags);
}

/* Initialises obj from record, gives it the class-E140 behaviour table with the given kind, sets its +0x24
 * flag byte to 1, and returns obj. */
struct CartObj *cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartDiamondGoalClass;
    obj->u.param = kind;
    obj->state = 1;
    return obj;
}

/* Update of a cloud: drifts left; once it is more than 32 px left of the screen it comes back 512-1023
 * px further right. */
s32 cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - scroll->x < -0x2000)
    {
        obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates a cloud's sprite (1.25 times as big when variant is 1), puts it at y 160 and shows it. */
void cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = 0x140;
        cart_obj_get_sprite(obj)->scaleY = 0x140;
    }
    obj->pos.y = 0xA000;
    OBJ_CALL(obj, showSprite);
}

/* Gives the transition object the E300 class (gCartPoleClass) and resets it with flags arg
 * (cart_obj_destroy). cart_pole_init is the variant that also takes a record. */
void cart_pole_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartPoleClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a cloud (class E300), moved right by a random 512-1023 px. */
struct CartObj *cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartPoleClass;
    obj->u.pole.param = kind;
    obj->u.pole.drift = 0;
    obj->u.pole.unk4 = 0;
    obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 cart_empty_obj_update(void)
{
    return 0;
}

/* Gives a transition object the E340 class and resets it with the given flags (see cart_obj_destroy). */
void cart_empty_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartEmptyObjClass;
    cart_obj_destroy(obj, flags);
}

/* Makes an object of class E340, without a sprite. */
struct CartObj *cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartEmptyObjClass;
    obj->u.param = kind;
    return obj;
}

/* Switches obj to the gCartBooClass class, has its child (if it has one) run its mode-3 handler (fn0C),
 * then resets obj with arg. */
void cart_boo_destroy(struct CartObj *obj, u32 flags)
{
    struct CartObj *child;

    obj->klass = &gCartBooClass;
    child = obj->u.boo.child;
    if (child != NULL)
    {
        OBJ_CALL(child, destroy, 3);
    }
    cart_obj_destroy(obj, flags);
}

/* Positions the transition object's sprite relative to the camera. */
void cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
}

/* Puts a transition object in class gCartLateDiamondClass, then resets it from animation record `record`. */
void cart_late_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLateDiamondClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a coin of class E180, without a sprite yet. */
struct CartObj *cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLateDiamondClass;
    obj->u.param = kind;
    obj->state = 0;
    return obj;
}

/* Positions a transition object's sprite relative to the camera (cart_obj_place_sprite). */
void cart_diamond_place_sprite(struct CartObj *obj, void *cam)
{
    cart_obj_place_sprite(obj, cam);
}

/* Gives a transition object the E1C0 class and resets it with the given flags (see cart_obj_destroy). */
void cart_diamond_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartDiamondClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a coin (class E1c0) with its sprite. */
struct CartObj *cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartDiamondClass;
    obj->u.param = kind;
    obj->state = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Stuns a flyer in the light: sprite kind 1, state 4 for 30 frames. */
void cart_homing_bat_stun(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, 1);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 0x1E;
    obj->state = 4;
}

/* Gives the transition object the E200 class (gCartHomingBatClass) and resets it with flags arg
 * (cart_obj_destroy). Same as cart_pole_destroy for the E200 class. */
void cart_homing_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartHomingBatClass;
    cart_obj_destroy(obj, flags);
}

/* Sets up a transition object from its record, gives it the E200 class and the
 * sprite kind, and creates its sprite. Returns obj. */
struct CartObj *cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartHomingBatClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = 2;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Knocks a flyer away: y speed 200, falling with -speed; its bob and its sprite's rotation stop. */
void cart_ground_bat_dive(struct CartObj *obj, s32 speed)
{
    obj->speedY = 0xC8;
    obj->accelY = -speed;
    obj->u.mover.phase = 0;
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = 4;
}

/* Stuns a walker in the light: sprite kind 1, state 2 for 30 frames. */
void cart_ground_bat_stun(struct CartObj *obj)
{
    if (cart_obj_get_sprite(obj) != NULL)
    {
        cart_obj_set_anim(obj, 1);
        cart_obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 0x1E;
    obj->state = 2;
}

/* Gives the transition object the E240 class, then resets it (cart_obj_destroy; flags is its flags). */
void cart_ground_bat_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartGroundBatClass;
    cart_obj_destroy(obj, flags);
}

/* Makes a walker (class E240) with its sprite; variant is 1 for 4 in 10. */
struct CartObj *cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartGroundBatClass;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->variant = (u32)rand_below(0xA, mt19937_next()) > 5;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Puts a dropper back at a position, at rest in state 0. */
void cart_luigi_dropper_set_pos(struct CartObj *obj, struct Vec2 *src)
{
    s32 second = src->y;
    s32 first = src->x;

    obj->pos.x = first;
    obj->pos.y = second;
    obj->prev.x = first;
    obj->prev.y = second;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->state = 0;
}

/* Places the object's sprite relative to the camera and its dust sprite with it. */
void cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    cart_obj_place_sprite(obj, cam);
    if (obj->u.dropper.dust != NULL)
    {
        obj->u.dropper.dust->x = cart_obj_get_sprite(obj)->x;
        obj->u.dropper.dust->y = cart_obj_get_sprite(obj)->y;
    }
}

/* Creates the object's sprite, then sets the sprite's u16 fields at +0x04 and +0x06 to 0xC0. */
void cart_dropper_create_sprite(struct CartObj *obj)
{
    struct Sprite *sprite;

    cart_obj_create_sprite(obj, 0);
    sprite = cart_obj_get_sprite(obj);
    sprite->scaleX = 0xC0;
    sprite = cart_obj_get_sprite(obj);
    sprite->scaleY = 0xC0;
}

/* Resets a scene object to the gCartLuigiDropperClass class: drops its sub-sprite (if it has one), then runs the
 * common cart_obj_destroy with flags. */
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

/* Makes the dropper on Luigi's ground (class E280): its sprite and a hidden dust sprite (record 0x1B). */
struct CartObj *cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLuigiDropperClass;
    obj->u.dropper.param = kind;
    obj->state = 0;
    obj->u.dropper.timer = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_dropper_create_sprite(obj);
    obj->u.dropper.dust = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, 0x1B, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1;
    return obj;
}

/* Puts the object at a position, at rest in state 0. */
void cart_mario_dropper_set_pos(struct CartObj *obj, struct Vec2 *pair)
{
    s32 second = pair->y;
    s32 first = pair->x;
    obj->pos.x = first;
    obj->pos.y = second;
    obj->prev.x = first;
    obj->prev.y = second;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->state = 0;
}

/* Places the object's sprite relative to the camera and its dust sprite with it. */
void cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;

    cart_obj_place_sprite(obj, cam);
    if (obj->u.dropper.dust != NULL)
    {
        sprite = cart_obj_get_sprite(obj);
        obj->u.dropper.dust->x = sprite->x;
        sprite = cart_obj_get_sprite(obj);
        obj->u.dropper.dust->y = sprite->y;
    }
}

/* Gives the object the class E2c0, releases its dust sprite and resets it (flags bit 0 frees it). */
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

/* Initialises a scene object from its record, sets its class and kind, creates its sprite (bank 4, 0x5008) with
   animation 0x1B, and sets bit 0x20 in the sprite's flags. */
struct CartObj *cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartMarioDropperClass;
    obj->u.dropper.param = kind;
    obj->state = 0;
    obj->u.dropper.timer = 0;
    obj->u.dropper.groundY = 0;
    obj->u.dropper.dust = NULL;
    obj->u.dropper.shadow = NULL;
    cart_obj_create_sprite(obj, 0);
    obj->u.dropper.dust = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.dropper.dust, 0x1B, -1, NULL, 0);
    sprite_turn_on(obj->u.dropper.dust);
    obj->u.dropper.dust->flags.bits.hidden = 1;
    return obj;
}

/* Sets the object's sprite kind to 0xD, or to 0xE when its kind flag byte is nonzero. */
void cart_hero_show_anim_d(struct CartObj *obj)
{
    if (obj->kind == 0)
    {
        cart_obj_set_anim(obj, 0xD);
    }
    else
    {
        cart_obj_set_anim(obj, 0xE);
    }
}

/* Sets the object's sprite kind to 0xB, or to 0xC when its kind flag byte is nonzero. */
void cart_hero_show_anim_b(struct CartObj *obj)
{
    if (obj->kind == 0)
    {
        cart_obj_set_anim(obj, 0xB);
    }
    else
    {
        cart_obj_set_anim(obj, 0xC);
    }
}

/* Places a hero's sprite relative to the camera, unless it is fixed on screen (HERO_FLAG_FIXED). */
void cart_hero_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    if ((obj->u.hero.flags & HERO_FLAG_FIXED) == 0)
    {
        cart_obj_place_sprite(obj, cam);
    }
}

/* Lets a hero's sprite follow the camera (enable) or stay where it is on screen. */
void cart_hero_follow_camera(struct CartObj *obj, u32 enable)
{
    if (enable != 0)
    {
        obj->u.hero.flags &= 0xFFFF & ~HERO_FLAG_FIXED;
    }
    else
    {
        obj->u.hero.flags |= HERO_FLAG_FIXED;
    }
}

/* 1 while the hero is above the ground. */
s32 cart_hero_in_air(struct CartObj *obj)
{
    if (obj->pos.y < obj->u.hero.floorY)
    {
        return 1;
    }
    return 0;
}

/* Puts the hero at a position, without changing his speed or state. */
void cart_hero_set_pos(struct CartObj *obj, struct Vec2 *pair)
{
    s32 second = pair->y;
    s32 first = pair->x;
    obj->pos.x = first;
    obj->pos.y = second;
    obj->prev.x = first;
    obj->prev.y = second;
}

/* Sets the hero upright and visible, no longer hurt, x speed 0. */
void cart_hero_reset(struct CartObj *obj)
{
    obj->sprite->rotation = 0;
    obj->sprite->flags.bits.hidden = 0;
    obj->u.hero.flags &= 0xFFFF & ~HERO_FLAG_HURT;
    obj->speedX = 0;
}

// Zeroes the s16 field at 0x14 of a scene object (its meaning is still unknown, so it keeps the unk name).
void cart_hero_stop(struct CartObj *obj)
{
    obj->speedX = 0;
}

/* Sets a character object's X offset from the scene state's base value (gSceneStateTable, row
   gCartGame->level). When the object's flag at 0x25 is set, the offset is 100 units less
   (the character is shifted to the other side of the base). The state is set to 2. */
void cart_hero_start_run(struct CartObj *obj)
{
    s32 offset;

    if (obj->kind == 0)
    {
        offset = gCartLevels[gCartGame->level].walkSpeed;
    }
    else
    {
        offset = gCartLevels[gCartGame->level].walkSpeed - 0x64;
    }
    obj->speedX = offset;
    obj->state = 2;
}

/* Puts a hero on the ground under him, state 9. */
void cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *pos)
{
    s32 view = tile_ring_ground_y(pos, obj->pos.x) << 8;
    obj->u.hero.floorY = view;
    obj->pos.y = view;
    obj->state = 9;
}

/* Keeps a hero on or above the ground (kept in floorY): when he is below, he is snapped up and his
 * speed set from the move, otherwise the speed is updated. */
void cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *pos)
{
    s32 view = tile_ring_ground_y(pos, obj->pos.x) << 8;

    obj->u.hero.floorY = view;
    if (obj->pos.y > view)
    {
        obj->pos.y = view;
        obj->speedX = obj->pos.x - obj->prev.x;
        obj->speedY = view - obj->prev.y;
        obj->prev.x = obj->pos.x;
        obj->prev.y = view;
    }
    else
    {
        cart_obj_update_speed(obj);
    }
}

/* Moves the object by its speed; `extraY` is added to its Y movement. `unused` is ignored. */
void cart_hero_move_by_speed(struct CartObj *obj, u32 unused, s32 extraY)
{
    cart_obj_move_by_speed(obj, extraY);
}

/* Keeps the object at or above y = limit; when it is stopped there its y speed becomes 0. */
void cart_hero_clamp_y(struct CartObj *obj, s32 limit)
{
    if (obj->pos.y > limit)
    {
        obj->pos.y = limit;
        obj->speedY = 0;
    }
}

/* Teardown when the object leaves the e3c0 class: switches it to gCartHeroClass, releases its child sprite and
 * tears the child down through the child's class vtable (mode 3), then resets the object. */
void cart_hero_destroy(struct CartObj *obj, u32 flags)
{
    struct CartObj *child;

    obj->klass = &gCartHeroClass;
    if (obj->u.hero.child != NULL)
    {
        cart_obj_free_sprite(obj->u.hero.child);
        child = obj->u.hero.child;
        if (child != NULL)
        {
            OBJ_CALL(child, destroy, 3);
        }
    }
    cart_obj_destroy(obj, flags);
}

/* Sets up an object of the e3c0 class from its record, stores flags, clears its state and creates its
 * sprite (sprite 0). Returns obj. */
struct CartObj *cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 flags)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartHeroClass;
    obj->state = 0;
    obj->u.hero.param = 0;
    obj->u.hero.flags = flags;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    cart_obj_create_sprite(obj, 0);
    return obj;
}

/* Counts down the cooldown of the sound set by cart_game_play_sound; when it runs out, clears the sound id. */
void cart_game_update_sound(struct CartGame *game)
{
    if ((s16)--game->cooldownFrames < 0)
    {
        game->cooldownSound = 0;
    }
}

/* Plays sound `sound` (play_sound) and starts its 90-frame cooldown, unless it is already the
   sound that is cooling down. Hitting a hero with a field object calls this with sound 0x46. */
void cart_game_play_sound(struct CartGame *game, s32 sound)
{
    if (game->cooldownSound != sound)
    {
        game->cooldownSound = sound;
        game->cooldownFrames = 0x5A;
        play_sound(sound, -1);
    }
}

void cart_game_set_blend(void *unused, s32 mode)
{
    /* Sets up the window and blend shadows for a shadow effect. With mode != 0, turns on BG2 and WIN0 in the
       DISPCNT shadow (0x02000000), and writes the WININ/WINOUT shadows (REG_BUF_WININ). Otherwise turns BG2
       off and writes mode into the BLDCNT and BLDALPHA shadows (REG_BUF_BLDCNT). */
    if (mode != 0)
    {
        REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
        REG_BUF_DISPCNT |= DISPCNT_WIN0_ON;
        REG_BUF_WININ = WIN_ALL_LAYERS;
        REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_ALL;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 16);
        REG_BUF_WIN0H = 0;
        REG_BUF_WIN0V = WIN_RANGE(0, 160);
    }
    else
    {
        REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
    }
}

/* Stores the transition scene object (value) in the game's transition slot. */
void cart_game_set_step(struct CartGame *game, struct CartStep *step)
{
    game->step = step;
}

/* The scene's first object of the given kind and variant, or NULL. */
struct CartObj *cart_game_find_variant(struct CartGame *game, s32 kind, s32 sub)
{
    s32 j;
    s32 i = 0;
    struct CartObj **entry = game->objects;
    struct CartObj *obj;

    do
    {
        for (j = 0; j < 4; j++)
        {
            obj = entry[j];
            if (obj != NULL && obj->kind == kind && obj->variant == sub)
                return obj;
        }
        entry += 4;
        i += 4;
    } while (i <= 0xFF);
    return NULL;
}

/* Returns the first object in the game's pool (256 slots at objects) whose kind (kind) is kind, or 0. */
struct CartObj *cart_game_find_obj(struct CartGame *game, s32 kind)
{
    s32 i = 0;
    struct CartObj **slot = game->objects;
    struct CartObj *obj;

    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != NULL && obj->kind == kind)
            return obj;
        slot++;
    }
    return NULL;
}

/* Index of a free entry in the scene's object list, -1: none */
static inline s32 find_free_object(struct CartGame *game)
{
    s32 i;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] == NULL)
            return i;
    }
    return -1;
}

/* Creates an object from record in the first free slot of the game's object pool (objects, 0x100
   entries), stores it there and returns it. */
struct CartObj *cart_game_spawn(struct CartGame *game, const struct CartSpawn *spawn)
{
    s32 slot = find_free_object(game);

    return game->objects[slot] = cart_obj_create(game, spawn);
}

/* Returns the index of the first empty entry in the game's object pool (CartGame.objects,
   0x100 entries), or -1 if the pool is full. */
s32 cart_game_find_free_slot(struct CartGame *game)
{
    struct CartObj **entry;
    s32 slot;

    slot = 0;
    entry = game->objects;
    for (; slot <= 0xFF; slot++)
    {
        if (entry[0] == NULL)
            return slot;
        entry++;
    }
    return -1;
}

/* Puts the light around Mario (trans_place_cam_obj). */
void cart_game_light_mario(struct CartGame *game)
{
    struct Vec2 pos;

    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.x;
    pos.y -= game->scroll.y;
    cart_light_follow_mario(game->light, &pos);
}

/* Runs the scene's step; when it returns 0 the scene is over and is torn down. */
void cart_game_update(struct CartGame *game)
{
    if (OBJ_CALL(game->step, run, game) == 0 && game != NULL)
    {
        cart_game_destroy(game, 3);
    }
}

/* HBlank handler of the second transition scene: BG2 shows its row 0x80, window 0 gets the light's
 * edges for the line and, unless BG0 is a layer, the backdrop its colour for the line. */
void cart_irq_hblank(void)
{
    u16 scanline = REG_VCOUNT;
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - scanline;
    REG_WIN0H = gCartLines->win0h[scanline];
    if ((gCartGame->flags & CART_FLAG_BG0) == 0)
    {
        *(vu16 *)BG_PLTT = gCartLines->color[scanline];
    }
}

/* VBlank handler: sets window 0 for the first line, copies the tilemaps to VRAM (BG0's only when it is
 * a layer) and marks the palettes dirty. */
void cart_irq_vblank(void)
{
    *(u16 *)0x04000040 = gCartLines->win0h[0];
    tile_ring_copy_to_vram(&gCartGame->tileBufs[0]);
    tile_ring_copy_to_vram(&gCartGame->tileBufs[1]);
    if ((gCartGame->flags & CART_FLAG_BG0) != 0)
    {
        tile_ring_copy_to_vram(&gCartGame->tileBufs[2]);
    }
    gSys.bgPalDirty |= 0x7FFF;
}

/* Inserts obj into the task list with the given kind, then gives it the scene display class
 * (gCartDrawTaskClass). Returns obj. */
struct Task *cart_draw_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gCartDrawTaskClass;
    return task;
}

/* Empty placeholder with no arguments. Nothing runs here, so it is safe to call from any hook slot. */
void cart_game_over_step_nop(void)
{
}

/* Empty placeholder callback: does nothing. */
void cart_clear_step_nop(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void cart_clear_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Makes the step that ends the last level. */
struct CartStep *cart_clear_step_init(struct CartClearStep *step)
{
    cart_step_init(&step->base);
    step->base.klass = &gCartClearStepClass;
    step->banner = NULL;
    return &step->base;
}

/* Empty placeholder callback: does nothing. */
void cart_next_step_nop(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void cart_next_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Empty placeholder method: does nothing. */
void cart_tutorial_step_nop(void)
{
}

/* Resets the object's class to gCartStepClass. flags bit 0 also frees the object. */
void cart_tutorial_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Empty placeholder callback: does nothing. */
void cart_play_step_nop(void)
{
}

/* Resets the object's class to gCartStepClass. When flags bit 0 is set, also frees the object. */
void cart_play_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Makes the step in which the level is played. */
struct CartStep *cart_play_step_init(struct CartPlayStep *step)
{
    cart_step_init(&step->base);
    step->base.klass = &gCartPlayStepClass;
    step->irisRadius = 0;
    return &step->base;
}

/* Empty placeholder callback: does nothing. */
void cart_ready_step_nop(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void cart_ready_step_destroy(struct CartStep *step, u32 flags)
{
    step->klass = &gCartStepClass;
    if ((flags & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as nop_method_1). */
void cart_setup_step_nop(void)
{
}

/* Resets the object's class to gCartStepClass. When free_flag bit 0 is set, also frees the object. */
void cart_setup_step_destroy(struct CartStep *step, u32 free_flag)
{
    step->klass = &gCartStepClass;
    if ((free_flag & 1) != 0)
    {
        heap_delete(step);
    }
}

/* Initializes a transition object: resets it, then tags it with the transition class
 * (gCartSetupStepClass). */
struct CartStep *cart_setup_step_init(struct CartStep *step)
{
    cart_step_init(step);
    step->klass = &gCartSetupStepClass;
    return step;
}
