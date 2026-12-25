/* The mine cart game: Mario and Luigi in their carts, and the droppers that go with them. */

#include "global.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_light.h"
#include "minigame/cart_obj.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/sound.h"

struct TileRing;

/* Update of a brother. When hurt he loses three diamonds and cannot be hurt again for 100 frames. */
u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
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
            hero->u.hero.hurtTimer = 100;
            hero->u.hero.savedAnim = cart_obj_get_sprite(hero)->anim;

            if (hero->kind == CART_OBJ_MARIO)
                cart_obj_set_anim(hero, CART_ANIM_MARIO_HURT);
            else
                cart_obj_set_anim(hero, CART_ANIM_LUIGI_HURT);

            cart_counter_add(gCartGame->counter, -3);
        }
        break;

    case CART_MSG_PAST_SIGN:
        hero->state = HERO_STATE_PAST_SIGN;
        break;

    case CART_MSG_LEVEL_END:
        hero->speedY = -1000;
        hero->state = HERO_STATE_GROUND;
        break;

    default:
        return cart_hero_move(hero, ground, gravity, scroll);
    }

    return 0;
}

/* A brother jumps when his own button is pressed. */
#define CHECK_JUMP_KEY(bro, button)                      \
    if (!((bro)->u.hero.flags & HERO_FLAG_NO_JUMP))      \
    {                                                    \
        if (gSys.keys[0].pressed & (button))             \
            (bro)->u.hero.flags |= HERO_FLAG_JUMP_HELD;  \
        else                                             \
            (bro)->u.hero.flags &= ~HERO_FLAG_JUMP_HELD; \
    }

/* Moves a brother: he jumps with his key, follows the slope of the ground, slides off where it is too steep,
 * and blinks while hurt. */
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll)
{
    s32 angle;
    s32 timer;

    switch (hero->state)
    {
    case HERO_STATE_NONE:
    case HERO_STATE_WAIT:
        break;

    case HERO_STATE_GROUND:
        if (gCartGame->flags & CART_FLAG_JUMP_KEYS)
        {
            if (hero->kind == CART_OBJ_MARIO)
            {
                CHECK_JUMP_KEY(hero, A_BUTTON);
            }
            else if (hero->kind == CART_OBJ_LUIGI)
            {
                CHECK_JUMP_KEY(hero, B_BUTTON);
            }
        }

        if (hero->u.hero.flags & HERO_FLAG_JUMP_HELD)
        {
            play_sound(SOUND_CART_JUMP, -1);
            hero->speedY = -gCartGame->jumpSpeed;
            hero->state = HERO_STATE_AIR;
        }
        else
        {
            hero->pos.y = hero->u.hero.floorY;
            hero->speedY = 0;

            if (hero->kind == CART_OBJ_MARIO)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - PIXELS(8), hero->pos.x + PIXELS(8));
            else if (hero->kind == CART_OBJ_LUIGI)
                angle = -tile_ring_ground_angle(ground, hero->pos.x - PIXELS(4), hero->pos.x + PIXELS(4));

            cart_obj_get_sprite(hero)->rotation = angle << 8;
        }
        break;

    case HERO_STATE_AIR:
        if (hero->pos.y >= hero->u.hero.floorY)
        {
            s32 slope;

            hero->u.hero.flags &= ~HERO_FLAG_JUMP_HELD;
            if (hero->kind == CART_OBJ_MARIO)
                cart_light_start_wobble(gCartGame->light, hero->speedY);

            slope = tile_ring_ground_angle(ground, hero->pos.x - PIXELS(8), hero->pos.x + PIXELS(8));
            if (slope <= 48 || slope >= 208)
            {
                hero->state = HERO_STATE_GROUND;
            }
            else
            {
                hero->speedX = 0;
                hero->state = HERO_STATE_SLOPE;
            }
        }
        break;

    case HERO_STATE_SLOPE:
        if ((hero->pos.y >> 8) >= 256)
        {
            hero->state = HERO_STATE_FELL;
            hero->speedY = 0;
        }

        hero->speedX = 0;
        hero->accelX = 0;
        hero->accelY = 0;
        cart_obj_get_sprite(hero)->rotation = hero->sprite->rotation - 256;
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

    cart_hero_move_by_speed(hero, (u32)ground, gravity);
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
            {
                OBJ_CALL(hero->u.hero.child, placeSprite, scroll);
            }
        }

        timer = --hero->u.hero.hurtTimer;
        if (timer < 0)
        {
            hero->u.hero.flags &= ~HERO_FLAG_HURT;
            cart_obj_get_sprite(hero)->flags.hidden = 0;
        }
        else if (timer < 70)
        {
            cart_obj_set_anim(hero, hero->u.hero.savedAnim);
            if (hero->u.hero.hurtTimer & 8)
                cart_obj_get_sprite(hero)->flags.hidden = 0;
            else
                cart_obj_get_sprite(hero)->flags.hidden = 1;
        }
    }

    return 0;
}

/* Update of the dropper over Mario's track. It waits until it is at most 129 pixels right of him, shakes for
 * 15 frames and falls; where it lands the light wobbles and dust shows for 20 frames. */
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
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
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;

    default:
        obj->u.dropper.groundY = PIXELS(tile_ring_ground_y(ground, obj->pos.x));

        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            if (obj->pos.x - gCartGame->mario->pos.x < PIXELS(130))
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
            }
            break;

        case DROP_STATE_SHAKING:
            if (--obj->u.dropper.timer > 0)
                break;

            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);

                cart_obj_get_sprite(obj)->priority.prio0 = obj->priority;
                cart_obj_get_sprite(obj)->priority.prio1 = obj->priority;
                cart_obj_get_sprite(obj)->priority.prio2 = obj->priority;
                obj->u.dropper.dust->flags.hidden = 0;

                cart_light_start_wobble(gCartGame->light, obj->speedY);
                obj->u.dropper.timer = 20;

                obj->state = DROP_STATE_LANDED;
            }
            break;

        case DROP_STATE_LANDED:
            if (--obj->u.dropper.timer > 0)
                break;

            obj->u.dropper.dust->flags.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;

        default:
            break;
        }
        break;
    }

    return 0;
}

/* The same over Luigi's track, without the wobble. */
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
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
        OBJ_CALL(obj, hideSprite);
        obj->u.dropper.dust->flags.hidden = 1;
        obj->state = DROP_STATE_IDLE;
        break;

    default:
        obj->u.dropper.groundY = PIXELS(tile_ring_ground_y(ground, obj->pos.x));

        switch (obj->state)
        {
        case DROP_STATE_IDLE:
        case DROP_STATE_DONE:
            break;

        case DROP_STATE_ARMED:
            if (obj->pos.x - gCartGame->luigi->pos.x < PIXELS(130))
            {
                obj->u.dropper.timer = 15;
                cart_obj_set_anim(obj, CART_ANIM_DROPPER_SHAKE);
                obj->state = DROP_STATE_SHAKING;
            }
            break;

        case DROP_STATE_SHAKING:
            if (--obj->u.dropper.timer > 0)
                break;

            cart_obj_set_anim(obj, CART_ANIM_DROPPER_FALL);
            cart_obj_fall(obj, gravity);
            if (obj->pos.y > obj->u.dropper.groundY)
            {
                play_sound(SOUND_CART_LANDING, -1);
                obj->u.dropper.dust->flags.hidden = 0;
                obj->u.dropper.timer = 20;
                obj->state = DROP_STATE_LANDED;
            }
            break;

        case DROP_STATE_LANDED:
            if (--obj->u.dropper.timer > 0)
                break;

            obj->u.dropper.dust->flags.hidden = 1;
            obj->state = DROP_STATE_DONE;
            break;

        default:
            break;
        }
        break;
    }

    return 0;
}
