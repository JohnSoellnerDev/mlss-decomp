/* The walker and the flyer, two enemies of the second transition scene that go for Mario. */

#include "global.h"
#include "struct/cart_game.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "scene/scene_setup.h"
#include "effect/effect_scene.h"
#include "system/ram_routines.h"
#include "globals.h"
#include "actor/hero_chasers.h"
#include "struct/sprite.h"
#include "struct/cart_obj.h"

enum GroundBatState
{
    GROUND_BAT_GONE,
    GROUND_BAT_KNOCKED, /* flies away from Mario */
    GROUND_BAT_STUNNED,
    GROUND_BAT_HANG,
    GROUND_BAT_FALL,
    GROUND_BAT_GLIDE, /* over the floor at Mario */
    GROUND_BAT_DONE,
};

/* It hangs and swings until Mario is near, drops to the floor and glides at him. In the light it is stunned,
 * then flies away. Returns 1 when it is gone. */
u32 cart_ground_bat_update(struct CartObj *obj, void *view, u16 gravity, u32 unused, u32 msg)
{
    register u32 grav asm("r8") = gravity;

    switch ((u8)msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = GROUND_BAT_HANG;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->pos.y = -0xA0;
        obj->state = GROUND_BAT_DONE;
        break;
    default:
        if (obj->state == GROUND_BAT_GONE)
            break;
        if (obj->state == GROUND_BAT_HANG)
        {
            MOVER_SWING(obj);
            if (obj->variant == 1)
            {
                if (obj->pos.x - gCartGame->mario->pos.x <= 0xB3FF)
                    cart_ground_bat_dive(obj, (s16)grav);
            }
            else if (obj->pos.x - gCartGame->mario->pos.x < 0)
            {
                cart_ground_bat_dive(obj, (s16)grav);
            }
        }
        else if (obj->state == GROUND_BAT_STUNNED)
        {
            if ((s16)--obj->u.mover.timer < 0)
            {
                if (obj->pos.x > gCartGame->mario->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = -0x200;
                obj->speedY = 0;
                obj->state = GROUND_BAT_KNOCKED;
            }
        }
        else if (obj->state == GROUND_BAT_KNOCKED)
        {
            s32 y;
            s32 fall;

            obj->u.mover.phase += 4;
            y = obj->pos.y + MOVER_BOB(obj);
            obj->speedX += obj->accelX;
            fall = (s16)grav + obj->accelY;
            obj->speedY += fall;
            obj->pos.x += obj->speedX;
            obj->pos.y = y + obj->speedY;
            if ((obj->flags & CART_OBJ_NEAR_SCREEN) == 0)
            {
                obj->pos.x = 0;
                obj->state = GROUND_BAT_DONE;
            }
        }
        else if (obj->state == GROUND_BAT_FALL)
        {
            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos) != 0)
            {
                cart_ground_bat_stun(obj);
            }
            else
            {
                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, 4);
                    if (obj->pos.x > gCartGame->mario->pos.x)
                        cart_obj_get_sprite(obj)->oam.flip.x = 0;
                    else
                        cart_obj_get_sprite(obj)->oam.flip.x = 1;
                }
                cart_obj_get_sprite(obj)->rotation = 0;
                cart_obj_fall(obj, grav);
                if (obj->pos.y >= (tile_ring_ground_y(view, obj->pos.x) << 8) - 0x1000)
                {
                    if (obj->pos.x > gCartGame->mario->pos.x)
                        obj->speedX = -0x190;
                    else
                        obj->speedX = 0x190;
                    obj->speedY = 0;
                    obj->state = GROUND_BAT_GLIDE;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
        }
        else if (obj->state == GROUND_BAT_GLIDE)
        {
            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos) != 0)
            {
                cart_ground_bat_stun(obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->u.mover.phase += 6;
                y = obj->pos.y + MOVER_BOB(obj);
                obj->speedX += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->speedY += fall;
                obj->pos.x += obj->speedX;
                obj->pos.y = y + obj->speedY;
                if ((obj->flags & CART_OBJ_NEAR_SCREEN) == 0)
                {
                    obj->pos.x = 0;
                    obj->state = GROUND_BAT_DONE;
                }
            }
        }
        else if (obj->state == GROUND_BAT_DONE)
        {
            obj->pos.y = -100;
            return 1;
        }
        break;
    }
    return 0;
}

enum HomingBatState
{
    HOMING_BAT_GONE,
    HOMING_BAT_CHASE,
    HOMING_BAT_WAIT,
    HOMING_BAT_KNOCKED,
    HOMING_BAT_STUNNED,
    HOMING_BAT_DONE,
};

static inline void cart_homing_bat_start_chase(struct CartObj *obj)
{
    obj->accelX = 0x4000;
    cart_obj_set_anim(obj, 4);
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = HOMING_BAT_CHASE;
}

/* It hangs and swings until Mario is near, then turns towards him as it flies. In the light it is stunned,
 * then flies away. Returns 1 when it is gone. */
u32 cart_homing_bat_update(struct CartObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg)
{
    s32 angle;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = HOMING_BAT_DONE;
        break;
    case CART_MSG_LIT:
        break;
    default:
        switch (obj->state)
        {
        case HOMING_BAT_GONE:
            break;
        case HOMING_BAT_WAIT:
            if (obj->variant == 0)
            {
                if (obj->pos.x - gCartGame->mario->pos.x < -0x3200)
                {
                    cart_homing_bat_start_chase(obj);
                }
                else
                {
                    MOVER_SWING(obj);
                }
            }
            else if (obj->pos.x - gCartGame->mario->pos.x < 0x6400)
            {
                cart_homing_bat_start_chase(obj);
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
            dx = gCartGame->mario->pos.x - obj->pos.x;
            bobY += 0x2000;
            angle = atan2_angle(dx, gCartGame->mario->pos.y - bobY);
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
            if (obj->pos.x - gCartGame->mario->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flip.x = 0;
            else
                cart_obj_get_sprite(obj)->oam.flip.x = 1;
            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos) != 0)
                cart_homing_bat_stun(obj);
            if ((obj->flags & CART_OBJ_NEAR_SCREEN) == 0)
            {
                obj->pos.x = 0;
                obj->state = HOMING_BAT_DONE;
            }
            break;
        }
        case HOMING_BAT_STUNNED:
            if ((s16)--obj->u.mover.timer <= 0)
            {
                /* 2 px a frame away from Mario */
                if (obj->pos.x > gCartGame->mario->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = -0x200;
                obj->accelX = 0;
                obj->speedY = 0;
                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, 1);
                    cart_obj_get_sprite(obj)->rotation = 0;
                }
                obj->state = HOMING_BAT_KNOCKED;
            }
            break;
        case HOMING_BAT_KNOCKED:
            cart_obj_fall(obj, gravity);
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *view < -0x10000 || obj->pos.x - *view > 0x12C00)
            {
                obj->pos.x = 0;
                obj->state = HOMING_BAT_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
            break;
        case HOMING_BAT_DONE:
            obj->pos.x = 0;
            return 1;
        }
        break;
    }
    return 0;
}
