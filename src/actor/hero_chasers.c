/* The walker and the flyer, two enemies of the second transition scene that go for hero A. */

#include "global.h"
#include "struct/game_state.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "scene/scene_setup.h"
#include "effect/effect_scene.h"
#include "system/ram_routines.h"
#include "globals.h"
#include "actor/hero_chasers.h"
#include "struct/sprite.h"
#include "struct/trans_obj.h"

enum WalkerState
{
    WALKER_GONE,
    WALKER_KNOCKED, /* flies away from hero A */
    WALKER_STUNNED,
    WALKER_HANG,
    WALKER_FALL,
    WALKER_GLIDE, /* over the floor at hero A */
    WALKER_DONE,
};

/* It hangs and swings until hero A is near, drops to the floor and glides at him. In the light it is stunned,
 * then flies away. Returns 1 when it is gone. */
u32 trans_walker_update(struct TransObj *obj, void *view, u16 gravity, u32 unused, u32 msg)
{
    register u32 grav asm("r8") = gravity;

    switch ((u8)msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = WALKER_HANG;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->pos.y = -0xA0;
        obj->state = WALKER_DONE;
        break;
    default:
        if (obj->state == WALKER_GONE)
            break;
        if (obj->state == WALKER_HANG)
        {
            MOVER_SWING(obj);
            if (obj->variant == 1)
            {
                if (obj->pos.x - gGamePtr->heroA->pos.x <= 0xB3FF)
                    trans_walker_start_fall(obj, (s16)grav);
            }
            else if (obj->pos.x - gGamePtr->heroA->pos.x < 0)
            {
                trans_walker_start_fall(obj, (s16)grav);
            }
        }
        else if (obj->state == WALKER_STUNNED)
        {
            if ((s16)--obj->u.mover.timer < 0)
            {
                if (obj->pos.x > gGamePtr->heroA->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = -0x200;
                obj->speedY = 0;
                obj->state = WALKER_KNOCKED;
            }
        }
        else if (obj->state == WALKER_KNOCKED)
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
            if ((obj->flags & TRANS_OBJ_NEAR_SCREEN) == 0)
            {
                obj->pos.x = 0;
                obj->state = WALKER_DONE;
            }
        }
        else if (obj->state == WALKER_FALL)
        {
            if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
            {
                trans_walker_stun(obj);
            }
            else
            {
                if (obj_get_sprite(obj) != NULL)
                {
                    obj_set_sprite_kind(obj, 4);
                    if (obj->pos.x > gGamePtr->heroA->pos.x)
                        obj_get_sprite(obj)->oam.flip.x = 0;
                    else
                        obj_get_sprite(obj)->oam.flip.x = 1;
                }
                obj_get_sprite(obj)->rotation = 0;
                trans_obj_fall(obj, grav);
                if (obj->pos.y >= (tile_ring_ground_y(view, obj->pos.x) << 8) - 0x1000)
                {
                    if (obj->pos.x > gGamePtr->heroA->pos.x)
                        obj->speedX = -0x190;
                    else
                        obj->speedX = 0x190;
                    obj->speedY = 0;
                    obj->state = WALKER_GLIDE;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
        }
        else if (obj->state == WALKER_GLIDE)
        {
            if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
            {
                trans_walker_stun(obj);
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
                if ((obj->flags & TRANS_OBJ_NEAR_SCREEN) == 0)
                {
                    obj->pos.x = 0;
                    obj->state = WALKER_DONE;
                }
            }
        }
        else if (obj->state == WALKER_DONE)
        {
            obj->pos.y = -100;
            return 1;
        }
        break;
    }
    return 0;
}

enum FlyerState
{
    FLYER_GONE,
    FLYER_CHASE,
    FLYER_WAIT,
    FLYER_KNOCKED,
    FLYER_STUNNED,
    FLYER_DONE,
};

static inline void trans_flyer_start_chase(struct TransObj *obj)
{
    obj->accelX = 0x4000;
    obj_set_sprite_kind(obj, 4);
    obj_get_sprite(obj)->rotation = 0;
    obj->state = FLYER_CHASE;
}

/* It hangs and swings until hero A is near, then turns towards him as it flies. In the light it is stunned,
 * then flies away. Returns 1 when it is gone. */
u32 trans_flyer_update(struct TransObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg)
{
    s32 angle;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = FLYER_DONE;
        break;
    case TRANS_MSG_LIT:
        break;
    default:
        switch (obj->state)
        {
        case FLYER_GONE:
            break;
        case FLYER_WAIT:
            if (obj->variant == 0)
            {
                if (obj->pos.x - gGamePtr->heroA->pos.x < -0x3200)
                {
                    trans_flyer_start_chase(obj);
                }
                else
                {
                    MOVER_SWING(obj);
                }
            }
            else if (obj->pos.x - gGamePtr->heroA->pos.x < 0x6400)
            {
                trans_flyer_start_chase(obj);
            }
            else
            {
                MOVER_SWING(obj);
            }
            break;
        case FLYER_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->u.mover.phase += 2;
            bobY = obj->pos.y + MOVER_BOB(obj);
            obj->pos.y = bobY;
            /* turn towards a point 32 px below hero A, both angles wrapped to -127..127 */
            dx = gGamePtr->heroA->pos.x - obj->pos.x;
            bobY += 0x2000;
            angle = atan2_angle(dx, gGamePtr->heroA->pos.y - bobY);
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
            /* face hero A */
            if (obj->pos.x - gGamePtr->heroA->pos.x > 0)
                obj_get_sprite(obj)->oam.flip.x = 0;
            else
                obj_get_sprite(obj)->oam.flip.x = 1;
            if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
                trans_flyer_stun(obj);
            if ((obj->flags & TRANS_OBJ_NEAR_SCREEN) == 0)
            {
                obj->pos.x = 0;
                obj->state = FLYER_DONE;
            }
            break;
        }
        case FLYER_STUNNED:
            if ((s16)--obj->u.mover.timer <= 0)
            {
                /* 2 px a frame away from hero A */
                if (obj->pos.x > gGamePtr->heroA->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = -0x200;
                obj->accelX = 0;
                obj->speedY = 0;
                if (obj_get_sprite(obj) != NULL)
                {
                    obj_set_sprite_kind(obj, 1);
                    obj_get_sprite(obj)->rotation = 0;
                }
                obj->state = FLYER_KNOCKED;
            }
            break;
        case FLYER_KNOCKED:
            trans_obj_fall(obj, gravity);
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *view < -0x10000 || obj->pos.x - *view > 0x12C00)
            {
                obj->pos.x = 0;
                obj->state = FLYER_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y += MOVER_BOB(obj);
            break;
        case FLYER_DONE:
            obj->pos.x = 0;
            return 1;
        }
        break;
    }
    return 0;
}
