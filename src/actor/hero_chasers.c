/* Bob and homing objects that chase hero A or are knocked away from it. */

#include "global.h"
#include "struct/game_state.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "scene/scene_setup.h"
#include "effect/effect_scene.h"
#include "system/ram_routines.h"
#include "structs.h"
#include "globals.h"
#include "actor/hero_chasers.h"
#include "struct/sprite.h"
#include "struct/trans_obj.h"

/* Behaviour of a bob object (a sprite that bobs, falls and is knocked away from hero A). States: 0 idle,
 * 1 knocked (falling after a hit), 2 stunned (timer counting down), 3 waiting, 4 falling towards the
 * floor, 5 bouncing off it, 6 done. Returns 1 when the object is finished. */
u32 obj_behavior_e220(struct TransObj *obj, void *view, u16 gravity, u32 unused, u32 msg)
{
    register u32 grav asm("r8") = gravity;

    switch ((u8)msg)
    {
    case 3:
        OBJ_CALL(obj, showSprite);
        obj->state = 3;
        break;
    case 4:
        OBJ_CALL(obj, hideSprite);
        obj->pos.y = -0xA0;
        obj->state = 6;
        break;
    default:
        if (obj->state == 0)
            break;
        if (obj->state == 3)
        {
            obj->u.mover.phase += 4;
            obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
            if (obj->variant == 1)
            {
                if (obj->pos.x - gGamePtr->heroA->pos.x <= 0xB3FF)
                    obj_start_fall(obj, (s16)grav);
            }
            else if (obj->pos.x - gGamePtr->heroA->pos.x < 0)
            {
                obj_start_fall(obj, (s16)grav);
            }
        }
        else if (obj->state == 2)
        {
            if ((s16)--obj->u.mover.timer < 0)
            {
                if (obj->pos.x > gGamePtr->heroA->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = 0xFE00;
                obj->speedY = 0;
                obj->state = 1;
            }
        }
        else if (obj->state == 1)
        {
            s32 y;
            s32 fall;

            obj->u.mover.phase += 4;
            y = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
            obj->speedX += obj->accelX;
            fall = (s16)grav + obj->accelY;
            obj->speedY += fall;
            obj->pos.x += (s16)obj->speedX;
            obj->pos.y = y + (s16)obj->speedY;
            if ((obj->flags & 1) == 0)
            {
                obj->pos.x = 0;
                obj->state = 6;
            }
        }
        else if (obj->state == 4)
        {
            if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
            {
                obj_enter_state2(obj);
            }
            else
            {
                s32 fall;

                if (obj_get_sprite(obj) != NULL)
                {
                    obj_set_sprite_kind(obj, 4);
                    if (obj->pos.x > gGamePtr->heroA->pos.x)
                        obj_get_sprite(obj)->oam.flip.x = 0;
                    else
                        obj_get_sprite(obj)->oam.flip.x = 1;
                }
                obj_get_sprite(obj)->rotation = 0;
                obj->speedX += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->speedY += fall;
                obj->pos.x += (s16)obj->speedX;
                obj->pos.y += (s16)obj->speedY;
                if (obj->pos.y >= ((view_coord(view, obj->pos.x) << 16) >> 8) - 0x1000)
                {
                    if (obj->pos.x > gGamePtr->heroA->pos.x)
                        obj->speedX = 0xFE70;
                    else
                        obj->speedX = 400;
                    obj->speedY = 0;
                    obj->state = 5;
                }
            }
            obj->u.mover.phase += 4;
            obj->pos.y += (gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1;
        }
        else if (obj->state == 5)
        {
            if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
            {
                obj_enter_state2(obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->u.mover.phase += 6;
                y = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
                obj->speedX += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->speedY += fall;
                obj->pos.x += (s16)obj->speedX;
                obj->pos.y = y + (s16)obj->speedY;
                if ((obj->flags & 1) == 0)
                {
                    obj->pos.x = 0;
                    obj->state = 6;
                }
            }
        }
        else if (obj->state == 6)
        {
            obj->pos.y = -100;
            return 1;
        }
        break;
    }
    return 0;
}

enum HomingState
{
    HOMING_GONE,
    HOMING_CHASE,
    HOMING_WAIT,
    HOMING_KNOCKED,
    HOMING_STUNNED,
    HOMING_DONE,
};

/* Behaviour of a homing object (the thing that chases hero A): waits near the hero, then chases it, is
 * knocked away when hit, and is done once it leaves the view. Returns 1 when the object is finished. */
u32 obj_behavior_e1e0(struct TransObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg)
{
    s32 y;
    s32 angle;
    s32 fall;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = HOMING_DONE;
        break;
    case TRANS_MSG_LIT:
        break;
    default:
        switch (obj->state)
        {
        case HOMING_GONE:
            break;
        case HOMING_WAIT:
            if (obj->variant == 0)
            {
                if (obj->pos.x - gGamePtr->heroA->pos.x < -0x3200)
                {
                    obj->accelX = 0x4000;
                    obj_set_sprite_kind(obj, 4);
                    obj_get_sprite(obj)->rotation = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->u.mover.phase += 4;
                    obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
                }
            }
            else
            {
                if (obj->pos.x - gGamePtr->heroA->pos.x < 0x6400)
                {
                    obj->accelX = 0x4000;
                    obj_set_sprite_kind(obj, 4);
                    obj_get_sprite(obj)->rotation = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->u.mover.phase += 4;
                    obj_get_sprite(obj)->rotation = (gCosineTable[obj->u.mover.phase & 0xFF] / 512) << 8;
                }
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->pos.x += (s16)obj->speedX;
            obj->pos.y += (s16)obj->speedY;
            obj->u.mover.phase += 2;
            bobY = obj->pos.y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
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
                obj_enter_state4(obj);
            if ((obj->flags & 1) == 0)
            {
                obj->pos.x = 0;
                obj->state = HOMING_DONE;
            }
            break;
        }
        case HOMING_STUNNED:
            if ((s16)--obj->u.mover.timer <= 0)
            {
                /* 2 px a frame away from hero A */
                if (obj->pos.x > gGamePtr->heroA->pos.x)
                    obj->speedX = 0x200;
                else
                    obj->speedX = 0xFE00;
                obj->accelX = 0;
                obj->speedY = 0;
                if (obj_get_sprite(obj) != NULL)
                {
                    obj_set_sprite_kind(obj, 1);
                    obj_get_sprite(obj)->rotation = 0;
                }
                obj->state = HOMING_KNOCKED;
            }
            break;
        case HOMING_KNOCKED:
            obj->speedX += obj->accelX;
            fall = (s16)gravity;
            fall += obj->accelY;
            obj->speedY += fall;
            obj->pos.x += (s16)obj->speedX;
            y = obj->pos.y + (s16)obj->speedY;
            obj->pos.y = y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->pos.x - *view < -0x10000 || obj->pos.x - *view > 0x12C00)
            {
                obj->pos.x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->u.mover.phase += 4;
            obj->pos.y = y + ((gCosineTable[obj->u.mover.phase & 0xFF] / 64) >> 1);
            break;
        case HOMING_DONE:
            obj->pos.x = 0;
            return 1;
        }
        break;
    }
    return 0;
}
