/* The earlier mine cart game: the short functions of its banners, counter, objects, carts and steps. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_common.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/old_cart_classes.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_steps.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/heap.h"
#include "system/task.h"

struct Sprite;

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

struct TileRing;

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
    counter->marker->flags.hidden = 1;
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
            sprite_delete(counter->digits[i]);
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
        if (obj->pos.y > PIXELS(tile_ring_ground_y(ground, obj->pos.x)))
            obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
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
    obj->u.plain.param = param;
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
    obj->u.lamp.param = param;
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
    obj->u.plain.param = kind;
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
            obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
            break;
        case SIGN_WAIT_BROS:
            cart_obj_set_anim(obj, SIGN_ANIM_ENDLESS_DONE);
            cart_obj_get_sprite(obj)->flags.mode = ANIM_HOLD_LAST;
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
    obj->u.plain.param = param;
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
    obj->u.plain.param = param;
    obj->state = 1;
    return obj;
}

/* A pole in front of the picture passes faster than the ground. When it has left the screen it comes back 512
 * to 1023 pixels further right. */
u32 old_cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - *scrollX < -PIXELS(32))
        obj->pos.x += PIXELS((mt19937_next() & 0x1FF) + 0x200);
    return 0;
}

/* The nearer poles are a quarter bigger. */
void old_cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = FIXED(1) * 5 / 4;
        cart_obj_get_sprite(obj)->scaleY = FIXED(1) * 5 / 4;
    }
    obj->pos.y = PIXELS(160);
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
    obj->u.pole.unused = 0;
    obj->pos.x += PIXELS((mt19937_next() & 0x1FF) + 0x200);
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
    obj->u.plain.param = param;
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
    obj->u.plain.param = param;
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
    obj->u.plain.param = kind;
    obj->state = 0;
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 0)
    {
        obj->sprite->scaleX = FIXED(1.125);
        obj->sprite->scaleY = FIXED(1.125);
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
        obj->speedX = FIXED(2);
    else
        obj->speedX = -FIXED(2);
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
    cart_obj_get_sprite(obj)->scaleX = FIXED(0.75);
    cart_obj_get_sprite(obj)->scaleY = FIXED(0.75);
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
    obj->pos.y = obj->u.hero.floorY = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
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
    obj->u.hero.unused = 0;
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
 * that ends the game. */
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
