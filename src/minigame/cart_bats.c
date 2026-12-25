/* The mine cart game: the bat that waits at the ground and the one that homes in on a cart. */

#include "global.h"
#include "minigame/cart_bats.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_light.h"
#include "minigame/cart_obj.h"
#include "minigame/old_cart_objects.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"

/* It hangs and swings until Mario is near, dives to the ground and glides at him. The light stuns it, then
 * it flies away. Returns 1 when it is gone. */
u32 cart_ground_bat_update(struct CartObj *obj, void *view, s16 gravity, u32 unused, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = GROUND_BAT_HANG;
        break;

    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->pos.y = -160;
        obj->state = GROUND_BAT_DONE;
        break;

    default:
        if (obj->state == GROUND_BAT_GONE)
            break;

        if (obj->state == GROUND_BAT_HANG)
        {
            /* Both branches are the same; the original probably told two cases apart here that swing
             * alike. */
            if (obj->u.mover.phase != 0)
            {
                MOVER_SWING(obj);
            }
            else
            {
                MOVER_SWING(obj);
            }

            if (obj->variant == 1)
            {
                if (obj->pos.x - gCartGame->mario->pos.x < PIXELS(180))
                    cart_ground_bat_dive(obj, gravity);
            }
            else if (obj->pos.x - gCartGame->mario->pos.x < 0)
            {
                cart_ground_bat_dive(obj, gravity);
            }
        }
        else if (obj->state == GROUND_BAT_STUNNED)
        {
            if (--obj->u.mover.timer < 0)
            {
                if (obj->pos.x > gCartGame->mario->pos.x)
                    obj->speedX = FIXED(2);
                else
                    obj->speedX = -FIXED(2);

                obj->speedY = 0;
                obj->state = GROUND_BAT_KNOCKED;
            }
        }
        else if (obj->state == GROUND_BAT_KNOCKED)
        {
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);

            cart_obj_fall(obj, gravity);
            if (!(obj->flags & CART_OBJ_NEAR_SCREEN))
            {
                obj->pos.x = 0;
                obj->state = GROUND_BAT_DONE;
            }
        }
        else if (obj->state == GROUND_BAT_FALL)
        {
            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos))
            {
                cart_ground_bat_stun(obj);
            }
            else
            {
                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, BAT_ANIM_FLY);
                    if (obj->pos.x > gCartGame->mario->pos.x)
                        cart_obj_get_sprite(obj)->oam.flipX = 0;
                    else
                        cart_obj_get_sprite(obj)->oam.flipX = 1;
                }

                cart_obj_get_sprite(obj)->rotation = 0;
                cart_obj_fall(obj, gravity);
                if (obj->pos.y >= PIXELS(tile_ring_ground_y(view, obj->pos.x)) - PIXELS(16))
                {
                    if (obj->pos.x > gCartGame->mario->pos.x)
                        obj->speedX = -FIXED(1.5625);
                    else
                        obj->speedX = FIXED(1.5625);

                    obj->speedY = 0;
                    obj->state = GROUND_BAT_GLIDE;
                }
            }

            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
        }
        else if (obj->state == GROUND_BAT_GLIDE)
        {
            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos))
            {
                cart_ground_bat_stun(obj);
            }
            else
            {
                obj->u.mover.phase += 6;
                obj->pos.y += MOVER_BOB(obj);

                cart_obj_fall(obj, gravity);
                if (!(obj->flags & CART_OBJ_NEAR_SCREEN))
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

static inline void cart_homing_bat_start_chase(struct CartObj *obj)
{
    obj->accelX = PIXELS(64);
    cart_obj_set_anim(obj, BAT_ANIM_FLY);
    cart_obj_get_sprite(obj)->rotation = 0;
    obj->state = HOMING_BAT_CHASE;
}

/* It hangs and swings until Mario is near, then keeps turning towards him as it flies. The light stuns it,
 * then it flies away. Returns 1 when it is gone. */
u32 cart_homing_bat_update(struct CartObj *obj, u32 unused, u16 gravity, s32 *scrollX, u8 msg)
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
                if (obj->pos.x - gCartGame->mario->pos.x < -PIXELS(50))
                {
                    cart_homing_bat_start_chase(obj);
                }
                else
                {
                    MOVER_SWING(obj);
                }
            }
            else if (obj->pos.x - gCartGame->mario->pos.x < PIXELS(100))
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
            bobY += PIXELS(32);

            angle = atan2_angle(dx, gCartGame->mario->pos.y - bobY);
            if (angle >= 128)
                angle -= 256;
            else if (angle < -127)
                angle = 256 - angle;

            angle = (obj->accelX >> 8) - angle;
            if (angle >= 128)
                angle -= 256;
            else if (angle < -127)
                angle = 256 - angle;

            if (angle < 0)
                obj->accelX += 150;
            else
                obj->accelX -= 150;

            obj->speedX = COSINE(obj->accelX >> 8);
            obj->speedY = SINE(obj->accelX >> 8);

            /* face Mario */
            if (obj->pos.x - gCartGame->mario->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flipX = 0;
            else
                cart_obj_get_sprite(obj)->oam.flipX = 1;

            if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos))
                cart_homing_bat_stun(obj);
            if (!(obj->flags & CART_OBJ_NEAR_SCREEN))
            {
                obj->pos.x = 0;
                obj->state = HOMING_BAT_DONE;
            }
            break;
        }

        case HOMING_BAT_STUNNED:
            if (--obj->u.mover.timer <= 0)
            {
                /* 2 px a frame away from Mario */
                if (obj->pos.x > gCartGame->mario->pos.x)
                    obj->speedX = FIXED(2);
                else
                    obj->speedX = -FIXED(2);

                obj->accelX = 0;
                obj->speedY = 0;

                if (cart_obj_get_sprite(obj) != NULL)
                {
                    cart_obj_set_anim(obj, BAT_ANIM_STUNNED);
                    cart_obj_get_sprite(obj)->rotation = 0;
                }

                obj->state = HOMING_BAT_KNOCKED;
            }
            break;

        case HOMING_BAT_KNOCKED:
            cart_obj_fall(obj, gravity);

            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *scrollX < -PIXELS(256) || obj->pos.x - *scrollX > PIXELS(300))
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
