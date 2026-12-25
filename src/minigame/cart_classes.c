/* The mine cart game: the short functions of its title, counter, objects, carts and steps. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_common.h"
#include "minigame/cart_game.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/cart_steps.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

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

struct CartGame;

struct TileRing;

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
    title->y = PIXELS(60);
    title->speed = SQRT(2 * PIXELS(SCREEN_WIDTH / 2) * accel);
    title->speedY = 0;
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
        if (obj->pos.y > PIXELS(tile_ring_ground_y(ground, obj->pos.x)))
        {
            obj->speedY = 0;
            obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
        }
        break;
    }

    return 0;
}

bool cart_guide_stands(struct CartObj *obj)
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
        if (obj->pos.y > PIXELS(tile_ring_ground_y(ground, obj->pos.x)))
            obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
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
    obj->u.plain.param = param;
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
    obj->u.lamp.param = param;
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
        obj->u.overlay.sprite->y = (-scroll->y + PIXELS(gCartLines->surfaceY)) >> 8;
    }
}

void cart_cheep_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartCheepClass;
    cart_obj_destroy(obj, flags);
}

/* Update of the sign at the end of Luigi's track, which turns once the level is over. */
s32 cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg)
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

void cart_luigi_sign_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartLuigiSignClass;
    cart_obj_destroy(obj, flags);
}

struct CartObj *cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartLuigiSignClass;
    obj->u.plain.param = param;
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
    case GOAL_OFF:
        return 0;

    case GOAL_WATCH_BROS:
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
            obj->state = GOAL_PASSED;
        return 0;

    case GOAL_PASSED:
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
    obj->u.plain.param = param;
    obj->state = GOAL_WATCH_BROS;

    return obj;
}

/* How far a pole comes back to the right of where it left: 512-1023 pixels */
#define POLE_GAP() (PIXELS((mt19937_next() & 0x1FF) + 512))

/* Update of a pole in the foreground: drifts left, and comes back a random distance further right. */
s32 cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll)
{
    obj->pos.x -= obj->u.pole.drift;
    if (obj->pos.x - scroll->x < -PIXELS(32))
        obj->pos.x += POLE_GAP();
    return 0;
}

/* Creates the sprite of a pole; variant 1 is a bigger one. */
void cart_pole_create_sprite(struct CartObj *obj)
{
    cart_obj_create_sprite(obj, 0);
    if (obj->variant == 1)
    {
        cart_obj_get_sprite(obj)->scaleX = FIXED(1.25);
        cart_obj_get_sprite(obj)->scaleY = FIXED(1.25);
    }

    obj->pos.y = PIXELS(160);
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
    obj->u.pole.unused = 0;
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
    obj->u.plain.param = param;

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
    obj->u.plain.param = param;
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
    obj->u.plain.param = param;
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
    cart_obj_get_sprite(obj)->scaleX = FIXED(0.75);
    cart_obj_get_sprite(obj)->scaleY = FIXED(0.75);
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
    obj->u.dropper.dust->flags.hidden = 1;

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
    obj->u.dropper.dust->flags.hidden = 1;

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
        obj->u.hero.flags &= ALL_BUT(HERO_FLAG_FIXED);
    else
        obj->u.hero.flags |= HERO_FLAG_FIXED;
}

bool cart_hero_in_air(struct CartObj *obj)
{
    if (obj->pos.y < obj->u.hero.floorY)
        return true;
    return false;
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
    obj->pos.y = obj->u.hero.floorY = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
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
    obj->u.hero.unused = 0;
    obj->u.hero.child = NULL;
    obj->u.hero.floorY = 0;
    cart_obj_create_sprite(obj, 0);

    return obj;
}

/* Counts down until the last sound can be played again. */
void cart_game_update_sound(struct CartGame *game)
{
    if (--game->cooldownFrames < 0)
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
        BACKDROP_COLOR = gCartLines->color[scanline];
}

/* VBlank interrupt: the first line's light and the parts of the maps that have scrolled in. */
void cart_irq_vblank(void)
{
    REG_WIN0H = gCartLines->win0h[0];
    tile_ring_copy_to_vram(&gCartGame->tileBufs[MARIO_GROUND]);
    tile_ring_copy_to_vram(&gCartGame->tileBufs[LUIGI_GROUND]);
    if ((gCartGame->flags & CART_FLAG_BG0) != 0)
        tile_ring_copy_to_vram(&gCartGame->tileBufs[CART_BACK]);
    gSys.bgPalDirty |= BG_PALETTES_BUT_TEXT;
}

/* Makes the task that draws the game. */
struct Task *cart_draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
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
