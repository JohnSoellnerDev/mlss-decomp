/* Transition state machines and their transition object classes: setup, per-frame steps,
 * sprites and state changes. */

#include "global.h"
#include "struct/vec2.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "struct/sys.h"
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "structs.h"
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
#include "struct/iris_obj.h"
#include "struct/trans_level.h"
#include "struct/trans_obj.h"
#include "struct/trans_step.h"
#include "struct/task.h"

/* The title that slides in from the left at the start of a level, holds, then slides out to the right
   (obj_anim_fall_step); obj_create_sprite_record creates its sprite. Positions and speeds are 8.8. */
struct SlideSprite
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

u32 obj_anim_fall_step(struct SlideSprite *title)
{
    s32 state = (s16)title->state;

    if (state != 1)
    {
        if (state <= 1)
            return 0;
        if (state == 2)
            goto hold;
        if (state == 3)
            goto slide_out;
        return 0;
    }
    /* slide in */
    title->speed -= title->accel;
    title->x += title->speed;
    title->sprite->x = title->x >> 8;
    if (title->speed >= 0)
        return 0;
    title->timer = 0;
    title->state += 1;
hold:
    title->timer += 1;
    if ((s16)title->timer > 59)
    {
        set_slot_value(0x4B, -1);
        title->timer = 0;
        title->state += 1;
        return 3;
    }
    return 0;
slide_out:
    title->speed += title->accel;
    title->x += title->speed;
    title->sprite->x = title->x >> 8;
    if (title->x < (240 << 8))
        return 0;
    release_obj_131c(title->sprite);
    title->sprite = NULL;
    return 2;
}

/* Creates obj's sprite with the record for the game's language (0x1C-0x20 for languages 0-4,
   0x1B otherwise), puts it at obj's position in whole pixels and starts obj_anim_fall_step
   (state 1). */
void obj_create_sprite_record(struct SlideSprite *title)
{
    title->sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    switch (gSys.lang)
    {
    case 0:
        obj_load_record(title->sprite, 0x1C, -1, NULL, 0);
        break;
    case 1:
        obj_load_record(title->sprite, 0x1D, -1, NULL, 0);
        break;
    case 2:
        obj_load_record(title->sprite, 0x1E, -1, NULL, 0);
        break;
    case 3:
        obj_load_record(title->sprite, 0x1F, -1, NULL, 0);
        break;
    case 4:
        obj_load_record(title->sprite, 0x20, -1, NULL, 0);
        break;
    default:
        obj_load_record(title->sprite, 0x1B, -1, NULL, 0);
        break;
    }
    sprite_update_cd0(title->sprite);
    title->sprite->x = title->x >> 8;
    title->sprite->y = title->y >> 8;
    title->state = 1;
}

/* The heroes run (transition_states_transition_step_b): the level is played until it is lost or won,
 * or left from the menu window. */
struct TransPlayStep
{
    struct TransStep base;
    s32 irisRadius; /* 8.8, of the circle that opens over the scene when it is left */
};

/* The end of the last level (transition_step_c): the light slides away and a banner or the end effect
 * runs, then the screen closes. */
struct TransClearStep
{
    struct TransStep base;
    u32 unk08;
    s32 irisRadius; /* 8.8 */
    s32 timer;
    struct ZoomBanner *banner; /* game modes 1 and 6 */
};

/* The level is lost (transition_states_transition_step_d). */
struct TransGameOverStep
{
    struct TransStep base;
    struct DropBanner *effectA; /* game modes above 5 */
    struct DropBanner *effectD; /* the others */
    s32 irisRadius; /* 8.8 */
    s32 timer;
};

/* The tutorial (obj_step_ddf00): texts, and in between short exercises that start over from the saved
 * positions when they fail. */
struct TransTutorialStep
{
    struct TransStep base;
    s32 timer;
    struct Vec2 savedA;
    struct Vec2 savedB;
    s32 savedCounter;
    struct Vec2 savedDropA; /* of the objects of the kinds 5 and 6 */
    struct Vec2 savedDropB;
    void *window;
    u8 filler34[4];
    struct TransObj *mark; /* the exercise fails once hero A is 48 px past it */
    s32 savedScale;        /* the light's */
    s32 irisRadius;        /* 8.8 */
    struct Vec2 savedFocus;
    struct TransObj *focus; /* the object of kind 0x13; the texts appear at its x */
};

extern const u8 gHeapTagTransitionSprite[];
extern const u8 gHeapTagTransitionBasic[];

// Sets up a scene transition: places both heroes at their start views, points the iris at
// hero A, turns the hblank interrupt on, runs the step's first hook, sets the screen's window
// layers for a mode-2 or mode-0 transition, and allocates the transition's sprite object.
s32 transition_setup_scene(struct TransStep *step, struct GameState *scene)
{
    struct Sys *sys;
    struct TransObj *heroA;
    struct TransObj *heroB;
    struct Vec2 ref;
    struct Vec2 pos;
    struct Vec2 *rel;
    u16 mode;

    scene_build_state(scene);
    sys = &gSys;
    sys->palMask = -1;
    heroA = scene->heroA;
    heroA->pos.y = heroA->u.hero.floorY = view_coord(&scene->tileBufs[0], heroA->pos.x) << 8;
    heroA->state = 9;
    heroB = scene->heroB;
    heroB->pos.y = heroB->u.hero.floorY = view_coord(&scene->tileBufs[1], heroB->pos.x) << 8;
    heroB->state = 9;
    ref.x = 0x7800;
    ref.y = scene->heroB->pos.y;
    *&pos = scene->heroA->pos;
    pos.x -= scene->scroll.x;
    rel = &pos;
    rel->y -= scene->scroll.y;
    obj_set_iris(scene->light, &ref, rel, 0x32);
    obj_set_value_steps(scene->light, 0xFE01);
    obj_set_flag_01(scene->light);
    set_slot_target(0, 0x16, -1);
    REG_IME = 0;
    gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
    set_irq_callback(2, irq_copy_tilemaps);
    set_irq_callback(4, irq_hblank_line);
    REG_IME = 0;
    gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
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
            *(vu16 *)0x02000000 |= 0x400;
            *(vu16 *)0x02000000 |= 0x2000;
            *(vu16 *)0x02000048 = 0x3F;
            *(vu16 *)0x0200004A = 0x1F;
            *(vu16 *)0x02000050 = 0x3F44;
            *(vu16 *)0x02000052 = 0x1008;
            gWin0HShadow = 0;
            *(vu16 *)0x02000044 = 0xA0;
        }
        else
        {
            *(vu16 *)0x02000000 &= 0xFBFF;
            *(vu16 *)0x02000050 = mode;
            *(vu16 *)0x02000054 = mode;
        }
        obj_clear_flag_01(scene->light);
        scene->step = obj_init_find_type13(heap_alloc2(0x50, 1, gHeapTagTransitionSprite, 0));
    }
    else
    {
        scene->step = obj_init_basic(heap_alloc2(0x28, 1, gHeapTagTransitionBasic, 0));
    }
    return 1;
}

extern const u8 gHeapTagTransitionRec[];
struct GameState;

/* Iris transition, one of two variants: state 0 sets up the window and palette (or fades it when skipping),
 * state 1 shows the iris sprite, state 2 waits for the fall animation then aims the iris at the player,
 * state 3 closes the iris in on the player and picks the sprite kind from its distance, and state 4 hands
 * over to the transition's own object. */
s32 transition_step_a(struct TransIrisStep *step, struct GameState *game)
{
    u16 skip_flag;
    /* u32: with typed pointers the compiler loads the objects only once */
    u32 *light;
    u32 *player;
    s32 lightX;
    struct TransPlayStep *playStep;

    transition_scene_update(game);
    switch (step->base.state)
    {
    case 0:
        skip_flag = game->flags & 2;
        if (skip_flag != 0)
        {
            *(vu16 *)0x02000000 |= 0x400;
            *(vu16 *)0x02000000 |= 0x2000;
            *(vu16 *)0x02000048 = 0x3F;
            *(vu16 *)0x0200004A = 0x1F;
            *(vu16 *)0x02000050 = 0x3F44;
            *(vu16 *)0x02000052 = 0x1008;
            *(vu16 *)0x02000040 = 0;
            *(vu16 *)0x02000044 = 0xA0;
        }
        else
        {
            *(vu16 *)0x02000000 &= 0xFBFF;
            *(vu16 *)0x02000050 = skip_flag;
            *(vu16 *)0x02000054 = skip_flag;
        }
        step->base.state++;
    case 1:
        *(u16 *)0x02000000 |= 0x1B40;
        obj_create_sprite_record(game->title);
        step->base.state++;
    case 2:
        if (obj_anim_fall_step(game->title) != 3)
            break;
        step->bg2Priority = gBg2CntShadow & 3;
        player = (u32 *)&gGamePtr->heroB;
        step->stepX = (((struct TransObj *)*player)->pos.x - 0x7800) / 50;
        step->stepY = (((struct TransObj *)*player)->pos.y - 0x5000) / 50;
        step->radius = 0xA000;
        step->shrink = 0x233;
        step->timer = 0x1E;
        step->base.state++;
    case 3:
        if (obj_anim_fall_step(game->title) != 2)
        {
            if (step->radius <= 0x3200)
                step->radius = 0x3200;
            light = (u32 *)&game->light;
            obj_build_iris_rows((struct IrisObj *)*light, &game->heroA->pos);
            ((struct IrisObj *)*light)->offset.x += step->stepX;
            ((struct IrisObj *)*light)->offset.y += step->stepY;
            step->radius -= step->shrink;
            lightX = ((struct IrisObj *)*light)->offset.x >> 8;
            if (lightX > 10)
                obj_set_sprite_kind(game->heroA, 0);
            else if (lightX > 4)
                obj_set_sprite_kind(game->heroA, 4);
            else if (lightX > -5)
                obj_set_sprite_kind(game->heroA, 5);
            else
                obj_set_sprite_kind(game->heroA, 6);
            break;
        }
        step->base.state++;
    case 4:
        game_set_chars_active(game, 0);
        OBJ_CALL(&step->base, destroy, 3);
        if (game->level == 0)
        {
            obj_clear_flag_01(game->light);
            game->step = obj_init_find_type13(heap_alloc2(0x50, 1, gHeapTagTransitionSprite, 0));
        }
        else
        {
            playStep = heap_alloc2(0xC, 1, gHeapTagTransitionRec, 0);
            obj_reset_e400(&playStep->base);
            playStep->base.klass = &gTransitionClassDf20;
            playStep->irisRadius = 0;
            game->step = &playStep->base;
        }
        break;
    }
    return 1;
}

extern const struct TransLevel gSceneStateTable_083CCAC0[];

/* gIrisHblankBuf: the iris window hblank_iris_window draws */
struct IrisWindow
{
    u32 unk0 : 16;
    u32 size : 16; /* radius, pixels */
};

/* the transition's window object (window_obj_setup) */
struct TransWindow
{
    u8 filler0[0xA2];
    u16 unkA2;
};

/* gGameMode's low 5 bits, signed */
#define GAME_MODE_S5 ((s32)((u32)gGameMode[0] << 27) >> 27)
extern const u8 gHeapTagTransitionObjDec0[];
extern const u8 gHeapTagTransitionObjDea0[];
extern const u8 gHeapTagScanPoolObj[];

struct TileRing;

s32 transition_states_transition_step_b(struct TransPlayStep *step, struct GameState *game)
{
    s32 status;
    void **win;
    u8 skip;
    vu16 *reg; /* DISPCNT shadow, then the blend shadows (one variable, as in transition_step_d) */

    switch (step->base.state)
    {
    case 0:
        status = transition_scene_update(game);
        if (status != 0)
            sync_script_vars();
        if (status == 1)
        {
            if (GAME_MODE_S5 > 5 && gGamePtr->level > 4)
            {
                struct TransClearStep *next;

                game_var_write(0x1D, 1);
                OBJ_CALL(&step->base, destroy, 3);
                next = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
                obj_reset_e400(&next->base);
                next->base.klass = &gTransitionClassDec0;
                next->banner = NULL;
                game->step = &next->base;
            }
            else
            {
                OBJ_CALL(&step->base, destroy, 3);
                game->step =
                    transition_states_obj_init_scan_pool(heap_alloc2(0x1C, 1, gHeapTagScanPoolObj, 0), game);
            }
        }
        else if (status == 2)
        {
            /* the same as above; this copy is cross-jumped into it */
            struct TransClearStep *next;

            game_var_write(0x1D, 1);
            OBJ_CALL(&step->base, destroy, 3);
            next = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
            obj_reset_e400(&next->base);
            next->base.klass = &gTransitionClassDec0;
            next->banner = NULL;
            game->step = &next->base;
            return 1;
        }
        else if (status == 3)
        {
            if (GAME_MODE_S5 > 5)
            {
                if ((s16)gGamePtr->counter->value == 0)
                    game_var_write(0x1D, 0);
                else
                    game_var_write(0x1D, 1);
            }
            else
            {
                game_var_write(0x1D, 0);
            }
            OBJ_CALL(&step->base, destroy, 3);
            game->step = obj_init_alloc(heap_alloc2(0x18, 1, gHeapTagTransitionObjDea0, 0));
            return 1;
        }
        break;

    case 1:
        obj_free_tile_bufs(&game->tileBufs[2]);
        reg = (vu16 *)0x02000000;
        *reg &= 0xFEFF;
        game->flags &= 0xFFFF & ~GAME_FLAG_BG0;
        step->base.state++;
        break;

    case 2:
        *(vu16 *)0x02000000 |= 0x100;
        win = &game->window;
        *win = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindowObj, 0), 0, 2, 0x1C, 0xD);
        {
            /* the constant in a variable: a plain constant store adds the field offset first */
            u16 valA2 = 0x6F;

            ((struct TransWindow *)*win)->unkA2 = valA2;
        }
        win_set_layout(*win, ((const struct LangText *)(gText + 0x11C518))->text[gSys.lang], 0x35, 0x3D);
        step->base.state++;
        break;

    case 3:
        status = obj_flush_anim(game->window);
        if (status != -1)
        {
            obj_release_and_flush(game->window, 0);
            if (status == 1)
            {
                step->base.state = 0xA;
            }
            else if (status == 2 || status == 999)
            {
                *(vu16 *)0x02000000 &= 0xFEFF;
                step->base.state++;
            }
        }
        break;

    case 4:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        *(vu16 *)0x02000000 &= 0xFEFF;
        step->base.state++;
        break;

    case 5:
        obj_setup_tiles(&game->tileBufs[2], gSceneStateTable_083CCAC0[game->level].mapBack, 0x60, 0x20, 0, 0,
                        0x0600E000, 0);
        dma3_copy_tilemap(&game->tileBufs[2]);
        gBg0CntShadow = 0x1C03;
        *(vu16 *)0x02000000 |= 0x100;
        game->flags |= GAME_FLAG_BG0;
        step->base.state = 0;
        break;

    case 10:
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        step->irisRadius = 0;
        ((struct IrisWindow *)gIrisHblankBuf)->size = 0;
        REG_IME = 0;
        gDispStatShadow &= 0xFFEF;
        REG_IE &= 0xFFFD;
        REG_IF |= 2;
        REG_IME = 1;
        set_irq_callback(4, hblank_iris_window);
        REG_IME = 0;
        gDispStatShadow |= 0x10;
        REG_IE |= 2;
        REG_IF |= 2;
        REG_IME = 1;
        step->base.state = 0xB;
        break;

    case 11:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        game_var_write(0x1D, 0);
        skip = gGameMode[1] & 0x80;
        if (skip)
        {
            vu16 *bld = &gBldCntShadow;

            *bld = 0;
            bld += 2;
            *bld = 0;
        }
        else
        {
            reg = &gBldCntShadow;
            *reg = 0xDF;
            REG_BLDCNT = *reg;
            reg += 2;
            *reg = 0x1F;
            REG_BLDY = *reg;
            *(u16 *)gBgPaletteShadow = skip;
        }
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }
    return 1;
}

#define DDF_TEXT(ofs) (((const struct LangText *)(gText + (ofs)))->text[gSys.lang])

static inline struct TransObj *ddf_find_kind_sub(struct GameState *game, s32 kind, s32 sub)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind && game->objects[i]->variant == sub)
            return game->objects[i];
    }
    return 0;
}

static inline struct TransObj *ddf_find_kind(struct GameState *game, s32 kind)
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
static inline void ddf_char_put(struct TransObj *o, struct Vec2 *pos)
{
    o->pos = *pos;
    o->prev = *pos;
}

static inline u32 ddf_char_falling(struct TransObj *o)
{
    s32 y = o->pos.y;
    s32 limit = o->u.hero.floorY;

    return y < limit;
}

static inline u32 ddf_char_idle(struct TransObj *o)
{
    return o->state == 0;
}

static inline s32 ddf_counter_get(struct DigitCounter *c)
{
    return (s16)c->value;
}

static inline void ddf_counter_set(struct DigitCounter *c, s16 value)
{
    if (value < 0)
        c->value = 0;
    else
        c->value = value;
    obj_update_digits(c);
}

/* Switches the hblank interrupt handler to the iris window, with the interrupt off. */
static inline void ddf_hblank_iris(void)
{
    REG_IME = 0;
    gDispStatShadow &= 0xFFEF;
    REG_IE &= 0xFFFD;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, hblank_iris_window);
    REG_IME = 0;
    gDispStatShadow |= 0x10;
    REG_IE |= 2;
    REG_IF |= 2;
    REG_IME = 1;
}

/* Switches the hblank interrupt handler back to irq_hblank_line. */
static inline void ddf_hblank_line(void)
{
    REG_IME = 0;
    gDispStatShadow &= 0xFFEF;
    REG_IE &= 0xFFFD;
    REG_IF |= 2;
    REG_IME = 1;
    set_irq_callback(4, irq_hblank_line);
    REG_IME = 0;
    gDispStatShadow |= 0x10;
    REG_IE |= 2;
    REG_IF |= 2;
    REG_IME = 1;
}

/* Puts the camera back over character A. */
static inline void ddf_cam_to_char(struct GameState *game)
{
    struct Vec2 pos;
    struct Vec2 *rel;

    *&pos = game->heroA->pos;
    pos.x -= game->scroll.x;
    rel = &pos;
    rel->y -= game->scroll.y;
    obj_place_on_screen(game->light, rel);
}

s32 obj_step_ddf00(struct TransTutorialStep *step, struct GameState *game)
{
    struct TransObj *ch;
    struct DigitCounter *counter;
    struct TransStep **next;
    struct TransClearStep *clearStep;
    s32 mask;

    mask = -5;
    switch (step->base.state)
    {
    case 0:
        step->window = game->window;
        game_set_chars_active(game, 1);
        obj_clear_flag_01(game->light);
        obj_set_flag_08(game->light, 0);
        game->light->flags |= 0x20;
        *(vu16 *)0x02000000 |= 0x1B40;
        *(vu16 *)0x02000008 &= 0xFFFC;
        step->base.state = 0x14;
    case 0x14:
        step->timer = 0x3C;
        step->base.state = 0x1E;
        break;
    case 0x1E:
        if (--step->timer > 0)
            break;
        obj_update_scroll(step, DDF_TEXT(0x11C43C));
        step->base.state = 0x15;
        break;
    case 0x15:
        if (obj_is_ready(step) != 0)
            break;
        obj_update_scroll(step, DDF_TEXT(0x11CA54));
        step->base.state++;
        break;
    case 0x16:
        if (obj_is_ready(step) != 0)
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
        set_slot_value(0x54, -1);
        game->light->offset.x += 0x3C00;
        *&pos = game->heroA->pos;
        pos.x -= game->scroll.x;
        pos.y -= game->scroll.y;
        obj_place_on_screen(game->light, &pos);
        obj_set_flag_01(game->light);
        obj_release_and_flush(game->window, 1);
        step->timer = 0x3C;
        step->base.state = 0x1F;
        break;
    }
    case 0x1F:
        if (--step->timer > 0)
            break;
        obj_update_scroll(step, DDF_TEXT(0x11C464));
        step->base.state = 0x17;
        break;
    case 0x17:
        if (obj_is_ready(step) != 0)
            break;
        game->flags |= GAME_FLAG_LIGHT_KEYS;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0xB4;
        step->base.state++;
    case 0x18:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags &= 0xFFFF & ~GAME_FLAG_LIGHT_KEYS;
        obj_update_scroll(step, DDF_TEXT(0x11C478));
        step->base.state++;
        break;
    case 0x19:
        if (obj_flush_anim(game->window) != 0)
            break;
        game->flags |= GAME_FLAG_LIGHT_KEYS;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state++;
        break;
    case 0x1A:
    {
        struct Vec2 pos;
        struct Vec2 *rel;
        struct Vec2 *ofs;
        s32 dx;
        s32 dy;

        obj_slide_advance(game->window);
        *&pos = game->heroA->pos;
        pos.x += obj_ofs_addr(game->light)->x;
        ofs = obj_ofs_addr(game->light);
        rel = &pos;
        rel->y += ofs->y;
        dx = game->heroB->pos.x - pos.x;
        dy = game->heroB->pos.y - rel->y;
        if (((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy) > 0xFFF)
            break;
        game->flags &= 0xFFFF & ~GAME_FLAG_LIGHT_KEYS;
        obj_update_scroll(step, DDF_TEXT(0x11CA40));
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
        obj_update_scroll(step, DDF_TEXT(0x11C9DC));
        step->base.state++;
        break;
    case 0x1D:
        if (obj_is_ready(step) != 0)
            break;
        step->base.state = 0x28;
        break;
    case 0x28:
        gGamePtr->heroA->u.hero.flags |= CHAR_FLAG_NO_JUMP;
        gGamePtr->heroB->u.hero.flags |= CHAR_FLAG_NO_JUMP;
        game_set_chars_active(game, 0);
        game_set_chars_active(game, 1);
        obj_update_scroll(step, DDF_TEXT(0x11C9F0));
        step->base.state++;
        break;
    case 0x29:
        if (obj_is_ready(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0x1E;
        step->base.state++;
        break;
    case 0x2A:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= GAME_FLAG_JUMP_KEYS;
        gGamePtr->heroA->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        gGamePtr->heroB->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        if (ddf_char_falling(game->heroB))
        {
            obj_update_scroll(step, DDF_TEXT(0x11C3B0));
            game->flags &= 0xFFFF & ~GAME_FLAG_JUMP_KEYS;
            step->base.state = 0x32;
            break;
        }
        if (ddf_char_falling(game->heroA))
            step->base.state = 0x2B;
        break;
    case 0x32:
        obj_flush_anim(game->window);
        if (ddf_char_falling(game->heroB))
            break;
        step->base.state = 0x28;
        break;
    case 0x2B:
        if (ddf_char_falling(game->heroA))
            break;
        game->flags &= 0xFFFF & ~GAME_FLAG_JUMP_KEYS;
        gGamePtr->heroA->u.hero.flags |= CHAR_FLAG_NO_JUMP;
        gGamePtr->heroB->u.hero.flags |= CHAR_FLAG_NO_JUMP;
        step->base.state++;
    case 0x2C:
        step->base.state++;
    case 0x2D:
        obj_update_scroll(step, DDF_TEXT(0x11C39C));
        step->base.state++;
    case 0x2E:
        if (obj_is_ready(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->timer = 0x1E;
        step->base.state++;
    case 0x2F:
        obj_slide_advance(game->window);
        if (--step->timer > 0)
            break;
        game->flags |= GAME_FLAG_JUMP_KEYS;
        gGamePtr->heroA->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        gGamePtr->heroB->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        if (ddf_char_falling(game->heroA))
        {
            obj_update_scroll(step, DDF_TEXT(0x11C3B0));
            game->flags &= 0xFFFF & ~GAME_FLAG_JUMP_KEYS;
            step->base.state++;
            break;
        }
        if (ddf_char_falling(game->heroB))
            step->base.state = 0x5A;
        break;
    case 0x30:
        obj_flush_anim(game->window);
        if (ddf_char_falling(game->heroA))
            break;
        step->base.state = 0x2D;
        break;
    case 0x5A:
        if (ddf_char_falling(game->heroB))
            break;
        game->flags &= 0xFFFF & ~GAME_FLAG_JUMP_KEYS;
        obj_update_scroll(step, DDF_TEXT(0x11CA04));
        step->base.state++;
    case 0x5B:
        if (obj_is_ready(step) != 0)
            break;
        step->base.state = 0x64;
        break;
    case 0x64:
        obj_update_scroll(step, DDF_TEXT(0x11C3C4));
        step->base.state++;
    case 0x65:
        if (obj_is_ready(step) != 0)
            break;
        step->base.state = 0x66;
        break;
    case 0x66:
        obj_update_scroll(step, DDF_TEXT(0x11C3D8));
        step->base.state++;
    case 0x67:
        if (obj_is_ready(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state = 0x6E;
        break;
    case 0x6E:
        game_set_chars_active(game, 0);
        game->heroA->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        game->heroB->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_NO_JUMP;
        step->savedA = game->heroA->pos;
        step->savedB = game->heroB->pos;
        step->mark = ddf_find_kind_sub(game, TRANS_KIND_COIN, 0);
        step->savedFocus = step->focus->pos;
        step->timer = 0x5A;
        step->base.state++;
    case 0x6F:
        obj_slide_advance(game->window);
        if (game->heroA->pos.x > step->mark->pos.x + 0x3000)
        {
            game_set_chars_active(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            obj_update_scroll(step, DDF_TEXT(0x11CA18));
            step->base.state = 0x71;
            break;
        }
        if (ddf_counter_get(game->counter) != 1)
            break;
        game_set_chars_active(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        step->base.state++;
        break;
    case 0x70:
        step->mark = ddf_find_kind_sub(game, TRANS_KIND_COIN, 1);
        step->base.state = 0x78;
        break;
    case 0x71:
        if (obj_is_ready(step) != 0)
            break;
        step->irisRadius = 0;
        ((struct IrisWindow *)gIrisHblankBuf)->size = 0;
        ddf_hblank_iris();
        step->base.state = 0x72;
        break;
    case 0x72:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->heroA, &step->savedA);
        ddf_char_put(game->heroB, &step->savedB);
        step->focus->pos = step->savedFocus;
        step->base.state = 0x73;
        break;
    case 0x73:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x64;
        break;
    case 0x78:
        obj_update_scroll(step, DDF_TEXT(0x11C3EC));
        step->base.state++;
        break;
    case 0x79:
        if (obj_is_ready(step) != 0)
            break;
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->savedA = game->heroA->pos;
        step->savedB = game->heroB->pos;
        step->savedFocus = step->focus->pos;
        game_set_chars_active(game, 0);
        step->base.state++;
        break;
    case 0x7A:
        obj_slide_advance(game->window);
        if (game->heroB->pos.x > step->mark->pos.x + 0x3000)
        {
            game_set_chars_active(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            obj_update_scroll(step, DDF_TEXT(0x11CA18));
            step->base.state = 0x7C;
            break;
        }
        if (ddf_counter_get(game->counter) != 2)
            break;
        game_set_chars_active(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        obj_update_scroll(step, DDF_TEXT(0x11CA2C));
        step->base.state++;
        break;
    case 0x7B:
        if (obj_is_ready(step) != 0)
            break;
        step->base.state = 0x82;
        break;
    case 0x7C:
        if (obj_is_ready(step) != 0)
            break;
        step->irisRadius = 0;
        ((struct IrisWindow *)gIrisHblankBuf)->size = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x7D:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->heroA, &step->savedA);
        ddf_char_put(game->heroB, &step->savedB);
        step->focus->pos = step->savedFocus;
        step->base.state++;
        break;
    case 0x7E:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x78;
        break;
    case 0x82:
        obj_update_scroll(step, DDF_TEXT(0x11C414));
        step->base.state++;
    case 0x83:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_update_scroll(step, DDF_TEXT(0x11C428));
        step->base.state++;
    case 0x84:
        if (obj_flush_anim(game->window) != 0)
            break;
        step->savedA = game->heroA->pos;
        step->savedB = game->heroB->pos;
        step->savedCounter = ddf_counter_get(game->counter);
        step->savedDropA = ddf_find_kind(game, TRANS_KIND_DROPPER_A)->pos;
        step->savedDropB = ddf_find_kind(game, TRANS_KIND_DROPPER_B)->pos;
        step->savedFocus = step->focus->pos;
        step->timer = 0x294;
        game_set_chars_active(game, 0);
        obj_slide_setup(game->window, 0, 0xA0, 0x1E);
        step->base.state++;
        break;
    case 0x85:
        obj_slide_advance(game->window);
        if (--step->timer < 0)
        {
            game_set_chars_active(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            step->base.state = 0x8B;
            break;
        }
        if (ddf_counter_get(game->counter) != 0)
            break;
        game_set_chars_active(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        obj_update_scroll(step, DDF_TEXT(0x11CA18));
        step->base.state++;
        break;
    case 0x86:
        if (obj_is_ready(step) != 0)
            break;
        step->irisRadius = 0;
        ((struct IrisWindow *)gIrisHblankBuf)->size = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x87:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        ch = ddf_find_kind(game, TRANS_KIND_DROPPER_A);
        ch->pos = step->savedDropA;
        ch->prev = step->savedDropA;
        ch->speedX = 0;
        ch->speedY = 0;
        ch->state = 0;
        ch = ddf_find_kind(game, TRANS_KIND_DROPPER_B);
        ch->pos = step->savedDropB;
        ch->prev = step->savedDropB;
        ch->speedX = 0;
        ch->speedY = 0;
        ch->state = 0;
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->heroA, &step->savedA);
        ddf_char_put(game->heroB, &step->savedB);
        ddf_counter_set(game->counter, step->savedCounter);
        step->focus->pos = step->savedFocus;
        step->base.state++;
        break;
    case 0x88:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x82;
        break;
    case 0x8B:
        step->savedA = game->heroA->pos;
        step->savedB = game->heroB->pos;
        step->savedScale = obj_get_base(game->light);
        step->savedFocus = step->focus->pos;
        step->base.state = 0x8C;
        break;
    case 0x8C:
        obj_update_scroll(step, DDF_TEXT(0x11C504));
        step->mark = ddf_find_kind(game, TRANS_KIND_BATTERY);
        step->base.state++;
        break;
    case 0x8D:
        if (obj_flush_anim(game->window) != 0)
            break;
        obj_release_and_flush(game->window, 1);
        obj_set_flag_08(game->light, 1);
        game_set_chars_active(game, 0);
        game->light->flags &= mask;
        step->base.state++;
    case 0x8E:
        if (game->heroA->pos.x > step->mark->pos.x + 0x3000)
        {
            game_set_chars_active(game, 1);
            if (!ddf_char_idle(step->focus))
                break;
            obj_update_scroll(step, DDF_TEXT(0x11CA18));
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
        ((struct IrisWindow *)gIrisHblankBuf)->size = 0;
        ddf_hblank_iris();
        step->base.state++;
        break;
    case 0x90:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius += 0x200;
        if (step->irisRadius <= 0x5000)
            break;
        obj_release_and_flush(game->window, 1);
        game->light->offset.x = 0;
        game->light->offset.y = 0;
        ddf_cam_to_char(game);
        ddf_char_put(game->heroA, &step->savedA);
        ddf_char_put(game->heroB, &step->savedB);
        game->light->scale = step->savedScale;
        step->focus->pos = step->savedFocus;
        step->base.state = 0x91;
        break;
    case 0x91:
        ((struct IrisWindow *)gIrisHblankBuf)->size = step->irisRadius >> 8;
        step->irisRadius -= 0x200;
        if (step->irisRadius >= 0)
            break;
        ddf_hblank_line();
        step->base.state = 0x8C;
        break;
    case 0x96:
        if (--step->timer > 0)
            break;
        game_set_chars_active(game, 1);
        if (!ddf_char_idle(step->focus))
            break;
        obj_update_scroll(step, DDF_TEXT(0x11C9C8));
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
        game_set_chars_active(game, 0);
        if (game->levelRecord == 0)
            write_var(0x1CDF, 1);
        if (game->window != NULL)
            window_destroy(game->window, 3);
        game->window = NULL;
        counter = game->counter;
        next = &game->step;
        if (counter != NULL)
        {
            register struct DigitCounter *c asm("r4") = counter;
            struct Sprite *digit;

            if ((digit = c->digits[0]) != NULL)
                release_obj_131c(digit);
            if ((digit = c->digits[1]) != NULL)
                release_obj_131c(digit);
            if ((digit = c->digits[2]) != NULL)
                release_obj_131c(digit);
            heap_free_b(counter);
        }
        game->counter = NULL;
        OBJ_CALL(&step->base, destroy, 3);
        clearStep = heap_alloc2(0x18, 1, gHeapTagTransitionObjDec0, 0);
        obj_reset_e400(&clearStep->base);
        clearStep->base.klass = &gTransitionClassDec0;
        clearStep->banner = NULL;
        *next = &clearStep->base;
        return 1;
    }
    transition_scene_update(game);
    return 1;
}

extern const u8 gHeapTagObjInitBuf[];

extern const u8 gHeapTagTransitionAux[];

struct GameModeSigned
{
    s8 mode : 5;
};

#define BLDCNT_DARKEN_ALL 0xDF // darken BG0-3 and sprites
#define BLDY_BLACK 0x1F // as dark as it goes
#define IRQ_SLOT_HBLANK 4    // set_irq_callback

extern const u8 gHeapTagTransitionObjDf60[];

static inline void trans_reset_char(struct TransObj *o)
{
    o->sprite->rotation = 0;
    o->sprite->flags.bits.refresh = 0;
    o->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_HURT;
    o->speedX = 0;
}

static inline void trans_track_view(struct TransObj *o, void *view)
{
    s32 vy = (s32)(view_coord(view, o->pos.x) << 16) >> 8;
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
        obj_update_speed(o);
    }
}

/* First object of the given kind in the game's object pool, or 0. */
static inline struct TransObj *trans_find_kind(struct GameState *game, u8 kind)
{
    s32 i;

    for (i = 0; i <= 0xFF; i++)
    {
        if (game->objects[i] != 0 && game->objects[i]->kind == kind)
            return game->objects[i];
    }
    return 0;
}

/* Makes the step that ends a level (transition_state_step): finds the two signs, sets up the two
 * sliding sprites and keeps the counter's value for the next level. */
struct TransStep *transition_states_obj_init_scan_pool(struct TransLevelEndStep *step,
                                                       struct GameState *scene)
{
    step->base.state = 0;
    step->base.klass = &gTransitionClassDee0;
    step->timer = 0;
    step->unk14 = 0;
    step->fade = 0;
    step->signA = trans_find_kind(scene, TRANS_KIND_SIGN_A);
    step->signB = trans_find_kind(scene, TRANS_KIND_SIGN_B);
    effect_init_sprite_pair(scene->endEffect);
    scene->score = scene->counter->value;
    return &step->base;
}

static inline u32 trans_char_falling(struct TransObj *o)
{
    s32 y = o->pos.y;
    s32 limit = o->u.hero.floorY;

    return y < limit;
}

static inline void trans_sync_cam(struct TransObj *o, struct GameState *game)
{
    OBJ_CALL(o, placeSprite, &game->scroll);
}

/* One frame of a scene transition: 0-3 fall through (reset both characters, wait 45 frames,
 * wait until both have landed, run the effect, then start the closing animations), 4 waits 65
 * frames and turns on the HBlank iris window, 5 closes the iris, blacks the screen out and ends
 * the scene, starting the next one unless it was the last. Returns 0 once the last has ended. */
u32 transition_state_step(struct TransLevelEndStep *step, struct GameState *scene)
{
    vu16 *reg;

    switch (step->base.state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->heroA);
        trans_reset_char(scene->heroB);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 1:
        if (--step->timer > 0)
            goto move;
        step->base.state++;
        /* fall through */
    case 2:
        if (trans_char_falling(scene->heroA))
            goto move;
        if (trans_char_falling(scene->heroB))
            goto move;
        step->base.state++;
        /* fall through */
    case 3:
        if (effect_step_b(scene->endEffect) == 0)
            goto move;
        OBJ_CALL(scene->heroA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(scene->heroB, update, &scene->tileBufs[1], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll,
                 TRANS_MSG_LEVEL_END);
        step->timer = 65;
        step->base.state++;
        goto move;
    case 4:
        OBJ_CALL(step->signA, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, TRANS_MSG_FRAME);
        OBJ_CALL(step->signB, update, &scene->tileBufs[0], scene->gravity, &scene->scroll, TRANS_MSG_FRAME);
        if (--step->timer > 0)
            goto move;
        reg = &gBldCntShadow;
        *reg = BLDCNT_DARKEN_ALL;
        reg += 2;
        *reg = BLDY_BLACK;
        step->fade = 0;
        ((struct LineScroll *)gIrisHblankBuf)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, hblank_iris_window);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        goto move;
    case 5:
        ((struct LineScroll *)gIrisHblankBuf)->x = step->fade >> 8;
        step->fade += 0x200;
        if (step->fade <= 0x5000)
            goto move;
        gBldCntShadow = BLDCNT_DARKEN_ALL;
        REG_BLDCNT = gBldCntShadow;
        gBldYShadow = BLDY_BLACK;
        reg = &REG_BLDY;
        *reg = gBldYShadow;
        *(u16 *)gBgPaletteShadow = 0;
        scene_release_objects(scene);
        slot_reset(0);
        if (++scene->level > 5)
        {
            scene->level = 6;
            gBldYShadow = 0;
            OBJ_CALL(&step->base, destroy, 3);
            return 0;
        }
        OBJ_CALL(&step->base, destroy, 3);
        {
            struct TransStep *setupStep = heap_alloc2(8, 1, gHeapTagTransitionObjDf60, 0);

            obj_reset_e400(setupStep);
            setupStep->klass = &gTransitionClassDf60;
            scene->step = setupStep;
        }
        return 1;
    default:
        break;
    }

move:
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroA, speed);
    }
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroB, speed);
    }
    trans_track_view(scene->heroA, &scene->tileBufs[0]);
    trans_track_view(scene->heroB, &scene->tileBufs[1]);
    trans_sync_cam(scene->heroA, scene);
    trans_sync_cam(scene->heroB, scene);
    return 1;
}

static inline void trans_place_cam_obj(struct GameState *game)
{
    struct Vec2 pos;
    s32 *p;

    pos = game->heroA->pos;
    p = &pos.x;
    p[0] -= game->scroll.x;
    p[1] -= game->scroll.y;
    obj_place_on_screen(game->light, (struct Vec2 *)p);
}

struct GameModeBytes
{
    u8 flags0;
    u8 flags1;
};

/* One frame of a scene transition, like transition_state_step but with a camera object that
 * slides in from the left (state 2) before the effect runs: 0-1 reset both characters and wait
 * 45 frames, 2 slides the camera object across the screen and then sets both characters' closing
 * sprites, 3 runs the effect and turns on the HBlank iris window, 4 closes the iris, 5 waits 60
 * frames, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 transition_step_c(struct TransClearStep *step, struct GameState *scene)
{
    vu16 *reg;
    vu16 *shadow;
    u32 mode;
    u32 done;
    u8 keepBlend;

    switch (step->base.state)
    {
    case 0:
        shadow = &scene->flags;
        scene->flags = *shadow & 0xFFF6;
        trans_reset_char(scene->heroA);
        trans_reset_char(scene->heroB);
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 1:
        if (--step->timer > 0)
            goto move;
        step->base.state++;
        /* fall through */
    case 2:
    {
        s32 camX = scene->light->radius + 4;

        obj_set_behavior_table(scene->light, camX);
        trans_place_cam_obj(scene);
        if (camX <= 240)
            goto move;
    }
        if (scene->heroA->kind == 0)
            obj_set_sprite_kind(scene->heroA, 0xB);
        else
            obj_set_sprite_kind(scene->heroA, 0xC);
        if (scene->heroB->kind == 0)
            obj_set_sprite_kind(scene->heroB, 0xB);
        else
            obj_set_sprite_kind(scene->heroB, 0xC);
        mode = gGameMode[0] & 0x1F;
        if (mode == 1 || mode == 6)
            step->banner = effect_create_sprites(heap_alloc2(0x10, 1, gHeapTagTransitionAux, 0));
        else
            effect_init_sprite_pair(scene->endEffect);
        step->base.state++;
        goto move;
    case 3:
        mode = gGameMode[0] & 0x1F;
        if (mode == 1 || mode == 6)
            done = effect_step_c(step->banner);
        else
            done = effect_step_b(scene->endEffect);
        if (done == 0)
            goto move;
        reg = &gBldCntShadow;
        *reg = BLDCNT_DARKEN_ALL;
        reg += 2;
        *reg = BLDY_BLACK;
        step->irisRadius = 0;
        ((struct LineScroll *)gIrisHblankBuf)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, hblank_iris_window);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        goto move;
    case 4:
        ((struct LineScroll *)gIrisHblankBuf)->x = step->irisRadius >> 8;
        step->irisRadius += 0x400;
        if (step->irisRadius <= 0x5000)
            goto move;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case 5:
        if (--step->timer > 0)
            goto move;
        keepBlend = ((struct GameModeBytes *)gGameMode)->flags1 & 0x80;
        if (keepBlend)
        {
            vu16 *blend = &gBldCntShadow;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            shadow = &gBldCntShadow;
            *shadow = BLDCNT_DARKEN_ALL;
            reg = &REG_BLDCNT;
            *reg = *shadow;
            shadow += 2;
            *shadow = BLDY_BLACK;
            reg += 2;
            *reg = *shadow;
            *(u16 *)gBgPaletteShadow = keepBlend;
        }
        if (step->banner != NULL)
            obj_release_child_free_b(step->banner, 3);
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

move:
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroA, speed);
    }
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroB, speed);
    }
    trans_track_view(scene->heroA, &scene->tileBufs[0]);
    trans_track_view(scene->heroB, &scene->tileBufs[1]);
    trans_sync_cam(scene->heroA, scene);
    trans_sync_cam(scene->heroB, scene);
    return 1;
}

/* One frame of a scene transition, like transition_state_step but with the record's own two
 * effects: 0-1 reset both characters and wait until both have landed, 2 waits 45 frames and sets
 * both characters' closing sprites, 3 runs the effect (effD in game modes up to 5, else effA) and
 * turns on the HBlank iris window, 4 closes the iris, 5 waits 60 frames, 6 turns the HBlank
 * handler off again, restores (or clears) the blend shadows and ends. Returns 0 once it has ended. */
u32 transition_states_transition_step_d(struct TransGameOverStep *step, struct GameState *scene)
{
    vu16 *reg;
    u32 done;
    u8 keepBlend;

    switch (step->base.state)
    {
    case 0:
        scene->flags &= 0xFFF6;
        trans_reset_char(scene->heroA);
        trans_reset_char(scene->heroB);
        step->base.state++;
        /* fall through */
    case 1:
        if (trans_char_falling(scene->heroA))
            goto move;
        if (trans_char_falling(scene->heroB))
            goto move;
        step->timer = 45;
        step->base.state++;
        /* fall through */
    case 2:
        if (--step->timer > 0)
            goto move;
        if (gGamePtr->heroA->kind == 0)
            obj_set_sprite_kind(gGamePtr->heroA, 0xD);
        else
            obj_set_sprite_kind(gGamePtr->heroA, 0xE);
        if (gGamePtr->heroB->kind == 0)
            obj_set_sprite_kind(gGamePtr->heroB, 0xD);
        else
            obj_set_sprite_kind(gGamePtr->heroB, 0xE);
        step->base.state++;
        /* fall through */
    case 3:
        if (((struct GameModeSigned *)gGameMode)->mode <= 5)
            done = effect_step_d(step->effectD);
        else
            done = effect_step_a(step->effectA);
        if (done == 0)
            goto move;
        step->irisRadius = 0;
        ((struct LineScroll *)gIrisHblankBuf)->x = 0;
        /* swap in the iris window's HBlank handler with interrupts off */
        REG_IME = 0;
        gDispStatShadow &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        set_irq_callback(IRQ_SLOT_HBLANK, hblank_iris_window);
        REG_IME = 0;
        gDispStatShadow |= DISPSTAT_HBLANK_IRQ;
        REG_IE |= IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        step->base.state++;
        /* fall through */
    case 4:
        ((struct LineScroll *)gIrisHblankBuf)->x = step->irisRadius >> 8;
        step->irisRadius += 0x400;
        if (step->irisRadius <= 0x5000)
            goto move;
        step->timer = 60;
        step->base.state++;
        /* fall through */
    case 5:
        if (--step->timer > 0)
            goto move;
        step->base.state++;
        /* fall through */
    case 6:
        /* remove the HBlank handler again */
        set_irq_callback(IRQ_SLOT_HBLANK, NULL);
        REG_IME = 0;
        reg = &gDispStatShadow;
        *reg &= ~DISPSTAT_HBLANK_IRQ;
        REG_IE &= ~IRQ_HBLANK;
        REG_IF |= IRQ_HBLANK;
        REG_IME = 1;
        keepBlend = ((struct GameModeBytes *)gGameMode)->flags1 & 0x80;
        if (keepBlend)
        {
            vu16 *blend = &gBldCntShadow;

            *blend = 0;
            blend += 2;
            *blend = 0;
        }
        else
        {
            /* black screen: set the shadows and copy them to BLDCNT/BLDY */
            reg = &gBldCntShadow;
            *reg = BLDCNT_DARKEN_ALL;
            REG_BLDCNT = *reg;
            reg += 2;
            *reg = BLDY_BLACK;
            REG_BLDY = *reg;
            *(u16 *)gBgPaletteShadow = keepBlend;
        }
        OBJ_CALL(&step->base, destroy, 3);
        return 0;
    }

move:
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroA, speed);
    }
    {
        s32 speed = scene->gravity;

        obj_move_by_speed(scene->heroB, speed);
    }
    trans_track_view(scene->heroA, &scene->tileBufs[0]);
    trans_track_view(scene->heroB, &scene->tileBufs[1]);
    trans_sync_cam(scene->heroA, scene);
    trans_sync_cam(scene->heroB, scene);
    return 1;
}

/* Destroys the game-over step with its banner; flags bit 0 also frees the step. */
void transition_states_obj_destroy(struct TransGameOverStep *step, u32 flags)
{
    step->base.klass = &gTransitionClassDea0;
    if (step->effectA != NULL)
    {
        obj_release_child_free(step->effectA, 3);
    }
    if (step->effectD != NULL)
    {
        obj_release_child_free_c(step->effectD, 3);
    }
    step->base.klass = &gClassE400;
    if (flags & 1)
    {
        heap_free_b(step);
    }
}

/* Makes the game-over step and its banner: effectD in game modes up to 5, effectA above. */
struct TransStep *obj_init_alloc(struct TransGameOverStep *step)
{
    s32 mode;
    struct DropBanner *buf;

    step->base.state = 0;
    step->base.klass = &gTransitionClassDea0;
    step->irisRadius = 0;
    step->timer = 0;
    step->effectA = NULL;
    step->effectD = NULL;
    mode = (gGameMode[0] << 27) >> 27;
    if (mode <= 5)
    {
        buf = heap_alloc2(0x34, 1, gHeapTagObjInitBuf, 0);
        step->effectD = effect_init_sprites_b(buf);
    }
    else
    {
        buf = heap_alloc2(0x34, 1, gHeapTagObjInitBuf, 0);
        step->effectA = effect_init_sprites(buf);
    }
    return &step->base;
}

/* Draws the text `arg` for a scroll object at the sub-object's screen X (its X minus the camera X, scaled
   down by 256), on the row y = 0x50. */
void obj_update_scroll(struct TransTutorialStep *step, u8 *text)
{
    struct TransObj *focus = step->focus;
    struct GameState *game = gGamePtr;
    s32 *scrollX = &game->scroll.x;
    s32 focusX = focus->pos.x;
    s32 x = (focusX - *scrollX) >> 8;
    void *window = game->window;

    win_draw_text(window, text, x, 0x50, 1);
}

/* Returns 1 once the transition object's animation has finished (obj_flush_anim gives a nonzero
 * result for its class), 0 while it is still running. */
s32 obj_is_ready(struct TransTutorialStep *step)
{
    if (obj_flush_anim(step->window) != 0)
    {
        return 1;
    }
    return 0;
}

/* Makes the tutorial step; its focus is the scene's object of kind TRANS_KIND_FOCUS. */
struct TransStep *obj_init_find_type13(struct TransTutorialStep *step)
{
    struct GameState *game;
    struct TransObj **slot;
    s32 i;
    struct TransObj *found;

    step->base.state = 0;
    step->base.klass = &gTransitionClassDf00;
    step->timer = 0;
    step->savedCounter = 0;
    step->window = NULL;
    step->mark = NULL;
    game = gGamePtr;
    i = 0;
    slot = game->objects;
    for (; i <= 0xFF; i++)
    {
        if (slot[0] != NULL && slot[0]->kind == 0x13)
        {
            found = slot[0];
            goto done;
        }
        slot++;
    }
    found = NULL;
done:
    step->focus = found;
    return &step->base;
}

/* Makes the step that starts a level (transition_step_a). */
struct TransStep *obj_init_basic(struct TransIrisStep *step)
{
    step->base.state = 0;
    step->base.klass = &gTransitionClassDf40;
    step->unk08 = 0;
    step->timer = 0;
    step->radius = 0x7E00;
    step->unk14 = 0;
    return &step->base;
}

/* Resets the object's class to gClassE400 and clears its first word. */
void obj_reset_e400(struct TransStep *step)
{
    step->klass = &gClassE400;
    step->state = 0;
}

/* Releases the title's sprite; flags bit 0 also frees the title. */
void obj_release_child(struct SlideSprite *title, u32 flags)
{
    if (title->sprite != NULL)
    {
        release_obj_131c(title->sprite);
    }
    if (flags & 1)
    {
        heap_free_b(title);
    }
}

/* Sets up the title: it covers 240 px in 30 frames and slows down to 0 on the way (speed is the square
 * root of 2 * distance * accel). */
struct SlideSprite *obj_init_timer(struct SlideSprite *title)
{
    s32 frames = 0x1E;
    s32 timer;

    title->accel = frames;
    title->x = 0;
    title->y = 0x3C00;
    timer = ((s32 (*)(s32))gMathRoutines)(((frames << 4) - frames) << 12);
    title->speed = timer;
    title->unk18 = 0;
    title->sprite = NULL;
    title->timer = 0;
    title->state = 0;
    return title;
}

/* Shows the counter's value: loads the record of each digit into its sprite. */
void obj_update_digits(struct DigitCounter *counter)
{
    struct Sprite *digit;
    s32 hundreds;
    s32 tens;
    s32 ones;

    digit = counter->digits[0];
    hundreds = counter->value / 0x64;
    obj_load_record(digit, hundreds + counter->firstRecord, 0, NULL, 0);
    digit = counter->digits[1];
    tens = (counter->value / 0xA) % 0xA;
    obj_load_record(digit, tens + counter->firstRecord, 0, NULL, 0);
    digit = counter->digits[2];
    ones = counter->value % 0xA;
    obj_load_record(digit, ones + counter->firstRecord, 0, NULL, 0);
}

/* Stops the counter's shaking or blinking. */
void obj_clear_field20(struct DigitCounter *counter)
{
    counter->effect = COUNTER_EFFECT_NONE;
}

/* Adds value to the counter, not below 0, and redraws it; for 100 frames it shakes after a drop or
 * blinks after a rise. */
void obj_add_value(struct DigitCounter *counter, s16 value)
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
    obj_update_digits(counter);
}

/* The counter's value. */
s32 obj_get_value(struct DigitCounter *counter)
{
    return (s16)counter->value;
}

/* Sets the counter's value (0 when negative) and redraws it. */
void obj_set_value(struct DigitCounter *counter, s16 value)
{
    if (value < 0)
    {
        counter->value = 0;
    }
    else
    {
        counter->value = value;
    }
    obj_update_digits(counter);
}

/* Releases the counter's sprites; flags bit 0 also frees the counter. */
void obj_release_all(struct DigitCounter *counter, u32 flags)
{
    if (counter->digits[0] != NULL)
    {
        release_obj_131c(counter->digits[0]);
    }
    if (counter->digits[1] != NULL)
    {
        release_obj_131c(counter->digits[1]);
    }
    if (counter->digits[2] != NULL)
    {
        release_obj_131c(counter->digits[2]);
    }
    if (flags & 1)
    {
        heap_free_b(counter);
    }
}

/* Advances a transition object one frame: accelerates its speed, moves it, and keeps it on the
 * ground height from view_coord. Modes 3 and 4 hand the frame to the object's class callbacks. */
s32 transition_states_obj_move_step(struct TransObj *obj, struct TileRing *view, u16 speed, u32 unused,
                                    u8 msg)
{
    s32 step;

    if (msg == TRANS_MSG_ENTER)
    {
        goto call_fn34;
    }
    if (msg == TRANS_MSG_LEAVE)
    {
        goto call_fn3c;
    }
    obj_state_load_step(obj);
    obj_track_char_a(obj);
    obj->speedX = obj->speedX + obj->accelX;
    step = (s16)speed;
    obj->speedY = step + obj->speedY;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
    if (obj->pos.y > (view_coord(view, obj->pos.x) << 16) >> 8)
    {
        obj->speedY = 0;
        obj->pos.y = (view_coord(view, obj->pos.x) << 16) >> 8;
    }
    goto done;

call_fn34:
    OBJ_CALL(obj, showSprite);
    goto done;

call_fn3c:
    OBJ_CALL(obj, hideSprite);

done:
    return 0;
}

/* Returns 1 when the object's byte at +0x24 is zero, otherwise 0. */
s32 obj_byte24_is_zero(struct TransObj *obj)
{
    return obj->state == 0;
}

/* Sets up a timed transition: its start offset is the negated jumpSpeed of gGamePtr, it loads
 * record 2 into the object's sprite, and it runs for 10 frames in state 2. */
void obj_init_timed_state(struct TransObj *obj)
{
    obj->speedY = -gGamePtr->jumpSpeed;
    obj_load_record(obj->sprite, 2, 0, NULL, 0);
    obj->u.mover.timer = 0xA;
    obj->state = 2;
}

/* Gives a transition object the Df80 class and resets it with the given flags (see obj_reset). */
void set_class_df80(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionClassDf80;
    obj_reset(obj, flags);
}

/* Makes the tutorial's focus object (class Df80) with its sprite. */
struct TransObj *set_class_df80_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassDf80;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Update of an object that only moves: gains its acceleration, moves, and stays on the ground under it. */
s32 transition_states_obj_move_step_b(struct TransObj *obj, struct TileRing *ctx, u16 baseSpeed, u32 unused,
                                      u8 msg)
{
    s32 step = baseSpeed;
    s32 viewLimit;

    if (msg == TRANS_MSG_ENTER)
    {
        goto call_fn34;
    }
    if (msg == TRANS_MSG_LEAVE)
    {
        goto call_fn3c;
    }
    obj->speedX = obj->speedX + obj->accelX;
    step = (s16)step;
    step += obj->accelY;
    obj->speedY = obj->speedY + step;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
    viewLimit = (view_coord(ctx, obj->pos.x) << 16) >> 8;
    if (obj->pos.y > viewLimit)
    {
        obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
    }
    goto done;

call_fn34:
    OBJ_CALL(obj, showSprite);
    goto done;

call_fn3c:
    OBJ_CALL(obj, hideSprite);

done:
    return 0;
}

/* Gives the transition object the Dfc0 class (gTransitionClassDfc0), then resets it with arg. */
void set_class_dfc0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionClassDfc0;
    obj_reset(obj, flags);
}

/* Makes a flame (class Dfc0) with its sprite. */
struct TransObj *set_class_dfc0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassDfc0;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Empty no-op: a callback slot that does nothing. */
void stub_nop_0815939C(void)
{
}

/* Update of an object that does nothing: shows its sprite near the screen and hides it when it leaves
 * (state 1). */
s32 obj_dispatch_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = 1;
        break;
    }
    return 0;
}

/* Gives the transition object the E040 class, then resets it with flags. */
void set_class_e040(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionClassE040;
    obj_reset(obj, flags);
}

/* Sets up a transition object as class E040 with the given kind (the record is arg): inits it
 * from the record, sets the class and kind, and creates its sprite. Returns obj. */
struct TransObj *set_class_e040_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassE040;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Puts a transition object in class gTransitionClassE000, then resets it from animation record `record`. */
void set_class_e000(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionClassE000;
    obj_reset(obj, flags);
}

/* Makes a battery (class E000) with its sprite; its start position is its home spot. */
struct TransObj *set_class_e000_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassE000;
    obj->u.hopper.param = kind;
    {
        u32 x = obj->pos.x;
        s32 y = obj->pos.y;
        obj->u.hopper.home.x = x;
        obj->u.hopper.home.y = y;
    }
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's sprite on screen: positions the object relative to the camera, then sets the sprite's
 * x from the object's 8.8 x position and its y from the scroll value in gIrisHblankBuf, both minus the camera. */
void obj_sync_sprite_scroll(struct TransObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    sprite = obj->u.overlay.sprite;
    if (sprite != NULL)
    {
        s32 camX = cam->x;

        sprite->x = (obj->pos.x - camX) >> 8;
        sprite = obj->u.overlay.sprite;
        {
            s32 camY = cam->y;

            sprite->y = ((*(s16 *)gIrisHblankBuf << 8) - camY) >> 8;
        }
    }
}

void set_class_e080(struct TransObj *obj, u32 flags)
{
    // Sets the object's class to gTransitionClassE080, then resets it (flags bit 0 also frees it).
    obj->klass = &gTransitionClassE080;
    obj_reset(obj, flags);
}

/* Update of the end sign on hero B's ground: stands on the ground and, once the level ends, shows
 * sprite kind 0x3C, whose animation holds its last frame. */
s32 obj_mode_update(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg)
{
    struct Sprite *sprite;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = 1;
        break;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        break;
    case TRANS_MSG_LEVEL_END:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            break;
        case 2:
            obj_set_sprite_kind(obj, 0x3c);
            sprite = obj_get_sprite(obj);
            sprite->flags.bits.mode = 1;
            break;
        }
    }
    return 0;
}

/* Gives the transition object the E0C0 class, then resets it (obj_reset; arg is its flags). */
void set_class_e0c0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gTransitionClassE0c0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its class to gTransitionClassE0c0,
 * stores kind in its sprite pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e0c0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassE0c0;
    obj->u.param = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object and its sprite at the camera-relative position: the sprite's x and y are the object's
 * x and y minus the camera, in 8.8 fixed point (>> 8). */
void transition_states_obj_sync_sprite_pos(struct TransObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    sprite = obj->u.overlay.sprite;
    if (sprite != NULL)
    {
        s32 camX = cam->x;

        sprite->x = (obj->pos.x - camX) >> 8;
        sprite = obj->u.overlay.sprite;
        {
            s32 camY = cam->y;

            sprite->y = (obj->pos.y - camY) >> 8;
        }
    }
}

/* Switches a transition object to the E100 class: sets its class, frees the child object it owns
   (if any) and resets the object with flags. */
void set_class_e100(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE100;
    if (obj->u.overlay.sprite != NULL)
    {
        release_obj_131c(obj->u.overlay.sprite);
        obj->u.overlay.sprite = NULL;
    }
    obj_reset(obj, flags);
}

/* Update of the coin goal: each hero past it gets state 6; returns 1 once both are. */
s32 obj_phase_update(struct TransObj *obj)
{
    struct TransObj *hero;
    s32 count;

    s32 state = obj->state;

    if (state == 1)
    {
        goto phase_one;
    }
    if (state <= 1)
    {
        goto ret_zero;
    }
    if (state == 2)
    {
        goto ret_one;
    }
    goto ret_zero;

phase_one:
    count = 0;
    hero = gGamePtr->heroA;
    if (obj->pos.x - hero->pos.x < 0)
    {
        count = 1;
        hero->state = 6;
    }
    hero = gGamePtr->heroB;
    if (obj->pos.x - hero->pos.x < 0)
    {
        count += 1;
        hero->state = 6;
    }
    if (count > 1)
    {
        obj->state = 2;
    }
    goto ret_zero;

ret_one:
    return 1;

ret_zero:
    return 0;
}

/* Gives the transition object the E140 class (gClassE140), then resets it with arg. */
void set_class_e140(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE140;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E140 behaviour table with the given kind, sets its +0x24
 * flag byte to 1, and returns obj. */
struct TransObj *set_class_e140_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE140;
    obj->u.param = kind;
    obj->state = 1;
    return obj;
}

/* Update of a cloud: drifts left; once it is more than 32 px left of the screen it comes back 512-1023
 * px further right. */
s32 obj_scroll_recycle(struct TransObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll)
{
    s32 speed = obj->u.cloud.drift;

    obj->pos.x -= speed;
    if (obj->pos.x - scroll->x < -0x2000)
    {
        obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates a cloud's sprite (1.25 times as big when variant is 1), puts it at y 160 and shows it. */
void transition_states_obj_setup_sprites(struct TransObj *obj)
{
    obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        obj_get_sprite(obj)->scaleX = 0x140;
        obj_get_sprite(obj)->scaleY = 0x140;
    }
    obj->pos.y = 0xA000;
    OBJ_CALL(obj, showSprite);
}

/* Gives the transition object the E300 class (gClassE300) and resets it with flags arg
 * (obj_reset). set_class_e300_ex is the variant that also takes a record. */
void set_class_e300(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE300;
    obj_reset(obj, flags);
}

/* Makes a cloud (class E300), moved right by a random 512-1023 px. */
struct TransObj *set_class_e300_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE300;
    obj->u.cloud.param = kind;
    obj->u.cloud.drift = 0;
    obj->u.cloud.unk4 = 0;
    obj->pos.x += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 stub_return_zero_08159764(void)
{
    return 0;
}

/* Gives a transition object the E340 class and resets it with the given flags (see obj_reset). */
void set_class_e340(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE340;
    obj_reset(obj, flags);
}

/* Makes an object of class E340, without a sprite. */
struct TransObj *obj_set_class_e340_val(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE340;
    obj->u.param = kind;
    return obj;
}

/* Switches obj to the gClassE380 class, has its child (if it has one) run its mode-3 handler (fn0C),
 * then resets obj with arg. */
void set_class_e380(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->klass = &gClassE380;
    child = obj->u.chaser.child;
    if (child != NULL)
    {
        OBJ_CALL(child, destroy, 3);
    }
    obj_reset(obj, flags);
}

/* Positions the transition object's sprite relative to the camera. */
void obj_prepare_a(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Puts a transition object in class gClassE180, then resets it from animation record `record`. */
void set_class_e180(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE180;
    obj_reset(obj, flags);
}

/* Makes a coin of class E180, without a sprite yet. */
struct TransObj *set_class_e180_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE180;
    obj->u.param = kind;
    obj->state = 0;
    return obj;
}

/* Positions a transition object's sprite relative to the camera (sprite_set_pos_rel_cam). */
void transition_states_obj_prepare_b(struct TransObj *obj, void *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition object the E1C0 class and resets it with the given flags (see obj_reset). */
void set_class_e1c0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE1c0;
    obj_reset(obj, flags);
}

/* Makes a coin (class E1c0) with its sprite. */
struct TransObj *set_class_e1c0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE1c0;
    obj->u.param = kind;
    obj->state = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Stuns a flyer in the light: sprite kind 1, state 4 for 30 frames. */
void obj_enter_state4(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != NULL)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 0x1E;
    obj->state = 4;
}

/* Gives the transition object the E200 class (gClassE200) and resets it with flags arg
 * (obj_reset). Same as set_class_e300 for the E200 class. */
void obj_setup_e200(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE200;
    obj_reset(obj, flags);
}

/* Sets up a transition object from its record, gives it the E200 class and the
 * sprite kind, and creates its sprite. Returns obj. */
struct TransObj *obj_create_e200(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE200;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->state = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Knocks a flyer away: y speed 200, falling with -speed; its bob and its sprite's rotation stop. */
void obj_start_fall(struct TransObj *obj, s32 speed)
{
    obj->speedY = 0xC8;
    obj->accelY = -speed;
    obj->u.mover.phase = 0;
    obj_get_sprite(obj)->rotation = 0;
    obj->state = 4;
}

/* Stuns a walker in the light: sprite kind 1, state 2 for 30 frames. */
void obj_enter_state2(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != NULL)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->rotation = 0;
    }
    obj->u.mover.timer = 0x1E;
    obj->state = 2;
}

/* Gives the transition object the E240 class, then resets it (obj_reset; flags is its flags). */
void obj_setup_e240(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE240;
    obj_reset(obj, flags);
}

/* Makes a walker (class E240) with its sprite; variant is 1 for 4 in 10. */
struct TransObj *obj_create_e240_random(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE240;
    obj->u.mover.param = kind;
    obj->u.mover.timer = 0;
    obj->u.mover.phase = 0;
    obj->variant = (u32)rand_below(0xA, mt19937_next()) > 5;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Puts a dropper back at a position, at rest in state 0. */
void obj_init_from_pair_a(struct TransObj *obj, struct Vec2 *src)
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
void obj_update_sub_pos_e280(struct TransObj *obj, struct Vec2 *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->u.drop.dust != NULL)
    {
        obj->u.drop.dust->x = obj_get_sprite(obj)->x;
        obj->u.drop.dust->y = obj_get_sprite(obj)->y;
    }
}

struct LineTables
{
    u32 unk0;
    u16 unk4[0xE4];    /* per scanline: REG_WIN0H */
    u16 unk1CC[0xE4];  /* per scanline: backdrop colour (BG palette entry 0) */
};

/* Creates the object's sprite, then sets the sprite's u16 fields at +0x04 and +0x06 to 0xC0. */
void obj_create_sprite_c0(struct TransObj *obj)
{
    struct Sprite *sprite;
    u16 value;

    obj_create_sprite(obj, 0);
    sprite = obj_get_sprite(obj);
    value = 0xC0;
    sprite->scaleX = value;
    sprite = obj_get_sprite(obj);
    sprite->scaleY = value;
}

/* Resets a scene object to the gClassE280 class: drops its sub-sprite (if it has one), then runs the
 * common obj_reset with flags. */
void obj_reset_e280(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE280;
    if (obj->u.drop.dust != NULL)
    {
        release_obj_131c(obj->u.drop.dust);
        obj->u.drop.dust = NULL;
    }
    obj_reset(obj, flags);
}

/* Makes the dropper on hero B's ground (class E280): its sprite and a hidden dust sprite (record 0x1B). */
struct TransObj *obj_create_e280(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    struct Sprite *sub;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE280;
    obj->u.drop.param = kind;
    obj->state = 0;
    obj->u.drop.timer = 0;
    obj->u.drop.dust = NULL;
    obj->u.drop.shadow = NULL;
    obj_create_sprite_c0(obj);
    obj->u.drop.dust = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.dust, 0x1B, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.dust);
    sub = obj->u.drop.dust;
    sub->flags.bits.refresh = 1;
    return obj;
}

/* Puts the object at a position, at rest in state 0. */
void obj_init_from_pair_b(struct TransObj *obj, struct Vec2 *pair)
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
void obj_update_sub_pos_e2c0(struct TransObj *obj, struct Vec2 *cam)
{
    struct Sprite *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    if (obj->u.drop.dust != NULL)
    {
        sprite = obj_get_sprite(obj);
        obj->u.drop.dust->x = sprite->x;
        sprite = obj_get_sprite(obj);
        obj->u.drop.dust->y = sprite->y;
    }
}

/* Gives the object the class E2c0, releases its dust sprite and resets it (flags bit 0 frees it). */
void obj_reset_e2c0(struct TransObj *obj, u32 flags)
{
    obj->klass = &gClassE2c0;
    if (obj->u.drop.dust != NULL)
    {
        release_obj_131c(obj->u.drop.dust);
        obj->u.drop.dust = NULL;
    }
    obj_reset(obj, flags);
}

/* Initialises a scene object from its record, sets its class and kind, creates its sprite (bank 4, 0x5008) with
   animation 0x1B, and sets bit 0x20 in the sprite's flags. */
struct TransObj *obj_create_e2c0(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    struct Sprite *sprite;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE2c0;
    obj->u.drop.param = kind;
    obj->state = 0;
    obj->u.drop.timer = 0;
    obj->u.drop.groundY = 0;
    obj->u.drop.dust = NULL;
    obj->u.drop.shadow = NULL;
    obj_create_sprite(obj, 0);
    obj->u.drop.dust = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.drop.dust, 0x1B, -1, NULL, 0);
    sprite_update_cd0(obj->u.drop.dust);
    sprite = obj->u.drop.dust;
    sprite->flags.bits.refresh = 1;
    return obj;
}

/* Sets the object's sprite kind to 0xD, or to 0xE when its kind flag byte is nonzero. */
void obj_set_mode_flag25_de(struct TransObj *obj)
{
    if (obj->kind == 0)
    {
        obj_set_sprite_kind(obj, 0xD);
    }
    else
    {
        obj_set_sprite_kind(obj, 0xE);
    }
}

/* Sets the object's sprite kind to 0xB, or to 0xC when its kind flag byte is nonzero. */
void obj_set_mode_flag25_bc(struct TransObj *obj)
{
    if (obj->kind == 0)
    {
        obj_set_sprite_kind(obj, 0xB);
    }
    else
    {
        obj_set_sprite_kind(obj, 0xC);
    }
}

/* Places a hero's sprite relative to the camera, unless it is fixed on screen (CHAR_FLAG_FIXED). */
void obj_update_pos_e3c0(struct TransObj *obj, struct Vec2 *cam)
{
    if ((obj->u.hero.flags & CHAR_FLAG_FIXED) == 0)
    {
        sprite_set_pos_rel_cam(obj, cam);
    }
}

/* Lets a hero's sprite follow the camera (enable) or stay where it is on screen. */
void obj_set_flag36_bit11(struct TransObj *obj, u32 enable)
{
    if (enable != 0)
    {
        obj->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_FIXED;
    }
    else
    {
        obj->u.hero.flags |= CHAR_FLAG_FIXED;
    }
}

/* 1 while the hero is above the ground. */
s32 obj_pos_less_than_limit(struct TransObj *obj)
{
    if (obj->pos.y < obj->u.hero.floorY)
    {
        return 1;
    }
    return 0;
}

/* Puts the hero at a position, without changing his speed or state. */
void obj_copy_pair(struct TransObj *obj, struct Vec2 *pair)
{
    s32 second = pair->y;
    s32 first = pair->x;
    obj->pos.x = first;
    obj->pos.y = second;
    obj->prev.x = first;
    obj->prev.y = second;
}

/* Sets the hero upright and visible, no longer hurt, x speed 0. */
void obj_clear_state_flags(struct TransObj *obj)
{
    obj->sprite->rotation = 0;
    obj->sprite->flags.bits.refresh = 0;
    obj->u.hero.flags &= 0xFFFF & ~CHAR_FLAG_HURT;
    obj->speedX = 0;
}

// Zeroes the s16 field at 0x14 of a scene object (its meaning is still unknown, so it keeps the unk name).
void obj_clear_offset_14(struct TransObj *obj)
{
    obj->speedX = 0;
}

/* Sets a character object's X offset from the scene state's base value (gSceneStateTable, row
   gGamePtr->level). When the object's flag at 0x25 is set, the offset is 100 units less
   (the character is shifted to the other side of the base). The state is set to 2. */
void obj_set_char_offset(struct TransObj *obj)
{
    s32 offset;

    if (obj->kind == 0)
    {
        offset = gSceneStateTable_083CCAC0[gGamePtr->level].walkSpeed;
    }
    else
    {
        offset = gSceneStateTable_083CCAC0[gGamePtr->level].walkSpeed - 0x64;
    }
    obj->speedX = offset;
    obj->state = 2;
}

/* Puts a hero on the ground under him, state 9. */
void obj_init_value_9(struct TransObj *obj, struct TileRing *pos)
{
    s32 view = (view_coord(pos, obj->pos.x) << 16) >> 8;
    obj->u.hero.floorY = view;
    obj->pos.y = view;
    obj->state = 9;
}

/* Keeps a hero on or above the ground (kept in floorY): when he is below, he is snapped up and his
 * speed set from the move, otherwise the speed is updated. */
void obj_update_view_pos(struct TransObj *obj, struct TileRing *pos)
{
    s32 view = (view_coord(pos, obj->pos.x) << 16) >> 8;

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
        obj_update_speed(obj);
    }
}

/* Moves the object by its speed; `extraY` is added to its Y movement. `unused` is ignored. */
void obj_step_by_speed(struct TransObj *obj, u32 unused, s32 extraY)
{
    obj_move_by_speed(obj, extraY);
}

/* Keeps the object at or above y = limit; when it is stopped there its y speed becomes 0. */
void obj_clamp_value_8(struct TransObj *obj, s32 limit)
{
    if (obj->pos.y > limit)
    {
        obj->pos.y = limit;
        obj->speedY = 0;
    }
}

/* Teardown when the object leaves the e3c0 class: switches it to gClassE3c0, releases its child sprite and
 * tears the child down through the child's class vtable (mode 3), then resets the object. */
void obj_teardown_e3c0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->klass = &gClassE3c0;
    if (obj->u.hero.child != NULL)
    {
        obj_release_sprite(obj->u.hero.child);
        child = obj->u.hero.child;
        if (child != NULL)
        {
            OBJ_CALL(child, destroy, 3);
        }
    }
    obj_reset(obj, flags);
}

/* Sets up an object of the e3c0 class from its record, stores flags, clears its state and creates its
 * sprite (sprite 0). Returns obj. */
struct TransObj *obj_create_e3c0(struct TransObj *obj, const struct TransSpawn *spawn, u16 flags)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE3c0;
    obj->state = 0;
    obj->u.hero.param = 0;
    obj->u.hero.flags = flags;
    obj->u.hero.unkC = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Counts down the cooldown of the sound set by game_set_1f28; when it runs out, clears the sound id. */
void game_countdown_1f2a(struct GameState *game)
{
    if ((s16)--game->cooldownFrames < 0)
    {
        game->cooldownSound = 0;
    }
}

/* Plays sound `sound` (set_slot_value) and starts its 90-frame cooldown, unless it is already the
   sound that is cooling down. Hitting a hero with a field object calls this with sound 0x46. */
void game_set_1f28(struct GameState *game, s32 sound)
{
    if (game->cooldownSound != sound)
    {
        game->cooldownSound = sound;
        game->cooldownFrames = 0x5A;
        set_slot_value(sound, -1);
    }
}

void set_win_blend_shadow(void *unused, s32 mode)
{
    /* Sets up the window and blend shadows for a shadow effect. With mode != 0, turns on BG2 and WIN0 in the
       DISPCNT shadow (0x02000000), and writes the WININ/WINOUT shadows (gWinInShadow). Otherwise turns BG2
       off and writes mode into the BLDCNT and BLDALPHA shadows (gBldCntShadow). */
    if (mode != 0)
    {
        *(vu16 *)0x02000000 |= 0x400;
        *(vu16 *)0x02000000 |= 0x2000;
        *(vu16 *)0x02000048 = 0x3F;
        *(vu16 *)0x0200004A = 0x1F;
        *(vu16 *)0x02000050 = 0x3F44;
        *(vu16 *)0x02000052 = 0x1008;
        *(vu16 *)0x02000040 = 0;
        *(vu16 *)0x02000044 = 0xA0;
    }
    else
    {
        *(vu16 *)0x02000000 &= 0xFBFF;
        *(vu16 *)0x02000050 = mode;
        *(vu16 *)0x02000054 = mode;
    }
}

/* Stores the transition scene object (value) in the game's transition slot. */
void store_at_1cac(struct GameState *game, struct TransStep *step)
{
    game->step = step;
}

/* The scene's first object of the given kind and variant, or NULL. */
struct TransObj *pool_find_kind2(struct GameState *game, s32 kind, s32 sub)
{
    s32 i = 0;
    struct TransObj **entry = game->objects;
    struct TransObj *obj;

    do
    {
        obj = entry[0];
        if (obj != NULL && obj->kind == kind && obj->variant == sub)
            return obj;
        obj = entry[1];
        if (obj != NULL && obj->kind == kind && obj->variant == sub)
            return obj;
        obj = entry[2];
        if (obj != NULL && obj->kind == kind && obj->variant == sub)
            return obj;
        obj = entry[3];
        if (obj != NULL && obj->kind == kind && obj->variant == sub)
            return obj;
        entry += 4;
        i += 4;
    } while (i <= 0xFF);
    return NULL;
}

/* Returns the first object in the game's pool (256 slots at objects) whose kind (kind) is kind, or 0. */
struct TransObj *pool_find_by_kind(struct GameState *game, s32 kind)
{
    s32 i = 0;
    struct TransObj **slot = game->objects;
    struct TransObj *obj;

    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != NULL && obj->kind == kind)
            return obj;
        slot++;
    }
    return NULL;
}

/* Creates an object from record in the first free slot of the game's object pool (objects, 0x100
   entries), stores it there and returns it. */
struct TransObj *pool_spawn_from_record(struct GameState *game, const struct TransSpawn *spawn)
{
    s32 i;
    s32 slot;

    for (i = 0; i < 0x100; i++)
    {
        if (game->objects[i] == NULL)
        {
            slot = i;
            goto found;
        }
    }
    slot = -1;
found:
    return game->objects[slot] = obj_create(game, spawn);
}

/* Returns the index of the first empty entry in the game's object pool (GameState.objects,
   0x100 entries), or -1 if the pool is full. */
s32 pool_first_free_slot(struct GameState *game)
{
    struct TransObj **entry;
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

/* Puts the light around hero A (the same as trans_place_cam_obj). */
void transition_place_camera_obj(struct GameState *game)
{
    struct Vec2 pos;
    s32 *p;
    pos = game->heroA->pos;
    p = &pos.x;
    p[0] -= game->scroll.x;
    p[1] -= game->scroll.y;
    obj_place_on_screen(game->light, (struct Vec2 *)p);
}

/* Runs the scene's step; when it returns 0 the scene is over and is torn down. */
void transition_end_check(struct GameState *game)
{
    if (OBJ_CALL(game->step, run, game) == 0 && game != NULL)
    {
        scene_teardown(game, 3);
    }
}

/* HBlank handler of the second transition scene: BG2 shows its row 0x80, window 0 gets the light's
 * edges for the line and, unless BG0 is a layer, the backdrop its colour for the line. */
void irq_hblank_line(void)
{
    u16 scanline = REG_VCOUNT;
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0x80 - scanline;
    REG_WIN0H = ((struct LineTables *)gIrisHblankBuf)->unk4[scanline];
    if ((gGamePtr->flags & GAME_FLAG_BG0) == 0)
    {
        *(vu16 *)BG_PLTT = ((struct LineTables *)gIrisHblankBuf)->unk1CC[scanline];
    }
}

/* VBlank handler: sets window 0 for the first line, copies the tilemaps to VRAM (BG0's only when it is
 * a layer) and marks the palettes dirty. */
void irq_copy_tilemaps(void)
{
    *(u16 *)0x04000040 = *(u16 *)(gIrisHblankBuf + 4);
    dma3_copy_tilemap(&gGamePtr->tileBufs[0]);
    dma3_copy_tilemap(&gGamePtr->tileBufs[1]);
    if ((gGamePtr->flags & GAME_FLAG_BG0) != 0)
    {
        dma3_copy_tilemap(&gGamePtr->tileBufs[2]);
    }
    gSys.bgPalDirty |= 0x7FFF;
}

/* Inserts obj into the task list with the given kind, then gives it the scene display class
 * (gSceneDisplayClass). Returns obj. */
struct Task *obj_set_class_de90(struct Task *task, u8 kind, u8 *data)
{
    task_insert(task, kind, data);
    task->vtable = gSceneDisplayClass;
    return task;
}

/* Empty placeholder with no arguments. Nothing runs here, so it is safe to call from any hook slot. */
void stub_nop_0815a1b8(void)
{
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a1bc(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void obj_free_ddec0(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Makes the step that ends the last level. */
struct TransStep *obj_set_class_dec0(struct TransClearStep *step)
{
    obj_reset_e400(&step->base);
    step->base.klass = &gTransitionClassDec0;
    step->banner = NULL;
    return &step->base;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a1fc(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void obj_free_ddee0(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Empty placeholder method: does nothing. */
void stub_nop_0815a220(void)
{
}

/* Resets the object's class to gClassE400. flags bit 0 also frees the object. */
void obj_free_ddf00(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a244(void)
{
}

/* Resets the object's class to gClassE400. When flags bit 0 is set, also frees the object. */
void obj_free_ddf20(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Makes the step in which the level is played. */
struct TransStep *obj_set_class_df20(struct TransPlayStep *step)
{
    obj_reset_e400(&step->base);
    step->base.klass = &gTransitionClassDf20;
    step->irisRadius = 0;
    return &step->base;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_0815a284(void)
{
}

/* Destroys a step: base class, and freed when flags bit 0 is set. */
void obj_free_ddf40(struct TransStep *step, u32 flags)
{
    step->klass = &gClassE400;
    if ((flags & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_0815a2a8(void)
{
}

/* Resets the object's class to gClassE400. When free_flag bit 0 is set, also frees the object. */
void obj_free_ddf60(struct TransStep *step, u32 free_flag)
{
    step->klass = &gClassE400;
    if ((free_flag & 1) != 0)
    {
        heap_free_b(step);
    }
}

/* Initializes a transition object: resets it, then tags it with the transition class
 * (gTransitionClassDf60). */
struct TransStep *obj_init_class_df60(struct TransStep *step)
{
    obj_reset_e400(step);
    step->klass = &gTransitionClassDf60;
    return step;
}
