/* The earlier mine cart game: the carts and all other objects. */

#include "global.h"
#include "actor/pickup_steps.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/old_cart_classes.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "minigame/old_cart_objects.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

struct Sprite;

/* Sounds */
#define SOUND_OLD_CART_JUMP 0x2F
#define SOUND_OLD_CART_DIAMOND 0x30
#define SOUND_OLD_CART_LANDING 0x44
#define SOUND_OLD_CART_LEVEL_END 0x59
#define OLD_ANIM_DROPPER_SHADOW 0x20

extern const u8 gSlotTable[];

struct TileRing;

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
 * and blinks while hurt. */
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

/* Update of the dropper over Mario's track, whose shadow warns of it. It waits until it is at most 129 pixels
 * right of him, shakes for 15 frames and falls; where it lands the light wobbles and dust shows for 20
 * frames. */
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

/* It hangs and swings until Mario is near, then falls to the ground and glides at him. The light drives it
 * away. Returns 1 when it is gone. */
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
 * away. Returns 1 when it is gone. */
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
