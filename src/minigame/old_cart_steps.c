/* The earlier mine cart game: its steps. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_common.h"
#include "minigame/old_cart_banners.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "minigame/old_cart_steps.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/sound.h"

struct Sprite;

/* The step at the end of the game */
struct OldCartEndStep
{
    struct CartStep base;
    s32 unused;
    s32 fade; /* 8.8 */
    s32 timer;
    struct OldCartFinalBanner *banner;
};

/* old_cart_game_set_step, inlined */
static inline void set_step(struct OldCartGame *game, struct CartStep *step)
{
    game->step = step;
}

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

struct TileRing;

/* Luigi runs a little slower than Mario. */
static inline void hero_start_run(struct CartObj *obj)
{
    if (obj->kind == CART_OBJ_MARIO)
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed;
    else
        obj->speedX = gOldCartLevels[gOldCartGame->level].walkSpeed - 100;

    obj->state = HERO_STATE_GROUND;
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
    mario->pos.y = mario->u.hero.floorY =
        PIXELS(tile_ring_ground_y(&game->tileBufs[MARIO_GROUND], mario->pos.x));
    mario->state = HERO_STATE_WAIT;

    luigi = game->luigi;
    luigi->pos.y = luigi->u.hero.floorY =
        PIXELS(tile_ring_ground_y(&game->tileBufs[LUIGI_GROUND], luigi->pos.x));
    luigi->state = HERO_STATE_WAIT;

    ref.x = PIXELS(SCREEN_WIDTH / 2);
    ref.y = game->luigi->pos.y;
    VEC2_COPY(&pos, &game->mario->pos);
    pos.x -= game->scroll.pos.x;
    pos.y -= game->scroll.pos.y;
    old_cart_light_set(game->light, &ref, &pos, 126);
    old_cart_light_turn_on(game->light);

    music_play(0, SONG_OLD_CART, -1);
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
        step->unused = 0;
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

        step->stepX = (gOldCartGame->luigi->pos.x - PIXELS(SCREEN_WIDTH / 2)) / LIGHT_FRAMES;
        step->stepY = (gOldCartGame->luigi->pos.y - PIXELS(SCREEN_HEIGHT / 2)) / LIGHT_FRAMES;
        step->radius = PIXELS(126);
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
            if (step->radius <= PIXELS(50))
                step->radius = PIXELS(50);
            MARIO_FACE_LIGHT(game);
            break;
        }

        step->base.state++;
        /* fall through */

    case READY_GO:
        if (old_cart_title_update(game->title) == BANNER_GONE)
        {
            OBJ_CALL(&step->base, destroy, 3);
            set_step(game, play_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0)));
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
            set_step(game, old_cart_next_step_init(
                               heap_new(sizeof(struct CartNextStep), 1, gHeapTagOldCartNewStep, 0), game));
        }
        else if (result == CART_CLEARED)
        {
            OBJ_CALL(step, destroy, 3);
            set_step(game,
                     end_step_init(heap_new(sizeof(struct OldCartEndStep), 1, gHeapTagOldCartNewStep, 0)));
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
    step->unused = 0;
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

/* The end of a level: the banner shows, the brothers jump, the signs turn, then the picture closes. Returns 0
 * after the last level. */
s32 old_cart_next_step_run(struct CartNextStep *step, struct OldCartGame *game)
{
    switch (step->base.state)
    {
    case NEXT_BANNER:
        game->flags &= ~CART_FLAG_JUMP_KEYS;
        if (old_cart_end_banner_update(game->endBanner) != 2)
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

    case NEXT_CHEER:
        MOVE_BROS(game);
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
        set_step(game, old_setup_step_init(heap_new(sizeof(struct CartStep), 1, gHeapTagOldCartNewStep, 0)));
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

#define END_BARS_SPEED PIXELS(4)

/* The end of the game: the brothers run on out of the screen, or after the last level a banner shows; then
 * the picture closes. Returns 0 when it is black. */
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
            step->banner = NEW(old_cart_final_banner_init(
                heap_new(sizeof(struct OldCartFinalBanner), 1, gHeapTagOldCartClearBanner, 0)));
            step->base.state = END_BANNER;
            break;
        }

        MOVE_BROS(game);
        marioX = game->mario->pos.x - game->scroll.pos.x;
        luigiX = game->luigi->pos.x - game->scroll.pos.x;
        if (marioX < PIXELS(SCREEN_WIDTH + 20) || luigiX < PIXELS(SCREEN_WIDTH + 20))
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
    step->unused = 0;
    step->timer = 0;
    step->radius = PIXELS(126);
    step->unused2 = 0;

    return &step->base;
}

void old_cart_step_init(struct CartStep *step)
{
    step->klass = &gOldCartStepClass;
    step->state = 0;
}
