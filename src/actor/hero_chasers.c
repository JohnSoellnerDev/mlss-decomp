/* Bob and homing objects that chase hero A or are knocked away from it. */

#include "global.h"
#include "struct/game_state.h"
#include "struct/cam_target.h"
#include "struct/char_obj.h"
#include "struct/homing_obj.h"
#include "struct/homing_sprite.h"
#include "scene/transition_scene.h"
#include "scene/transition_states.h"
#include "scene/scene_setup.h"
#include "effect/effect_scene.h"
#include "ram_routines.h"
#include "structs.h"

struct ModeTable
{
    u8 filler0[0x30];
    s16 off30;
    u8 filler32[0x34 - 0x32];
    void (*fn34)(void *);
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *);
};

/* An object that bobs in place until hero A comes near, then walks at it (obj_behavior_e220).
   Positions are 24.8 fixed point, the u16 speeds are read as s16. */
struct BobObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    u8 filler0C[0x14 - 0x0C];
    u16 vx;
    u8 filler16[2];
    u16 vy;
    u8 filler1A[2];
    u16 accelX;
    u8 filler1E[2];
    u16 accelY; /* added to the frame's gravity */
    u8 filler22[2];
    u8 state;
    u8 filler25;
    u8 unk26; /* 1: starts once hero A is less than 180 px left of it, else once it is past it */
    u8 filler27[0x2E - 0x27];
    u8 unk2E; /* bit 0 clear: gone */
    u8 filler2F;
    struct ModeTable *table;
    u8 filler34[2];
    u16 timer;
    u16 bobPhase; /* index into gCosineTable for the up-and-down bob */
};

struct BobSprite
{
    u8 filler0[0xC];
    u16 offsetY;
    u8 filler0E[0x11 - 0x0E];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};
extern struct GameState *gGamePtr;
extern s16 gCosineTable[];

/* Behaviour of a bob object (a sprite that bobs, falls and is knocked away from hero A). States: 0 idle,
 * 1 knocked (falling after a hit), 2 stunned (timer counting down), 3 waiting, 4 falling towards the
 * floor, 5 bouncing off it, 6 done. Returns 1 when the object is finished. */
u32 obj_behavior_e220(struct BobObj *obj, void *view, u16 gravity, u32 unused, u32 msg)
{
    struct ModeTable *table;
    register u32 grav asm("r8") = gravity;

    switch ((u8)msg)
    {
    case 3:
        table = obj->table;
        table->fn34((u8 *)obj + table->off30);
        obj->state = 3;
        break;
    case 4:
        table = obj->table;
        table->fn3C((u8 *)obj + table->off38);
        obj->y = -0xA0;
        obj->state = 6;
        break;
    default:
        if (obj->state == 0)
            break;
        if (obj->state == 3)
        {
            obj->bobPhase += 4;
            ((struct BobSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
            if (obj->unk26 == 1)
            {
                if (obj->x - gGamePtr->charA->x <= 0xB3FF)
                    obj_start_fall((struct TransObj *)obj, (s16)grav);
            }
            else if (obj->x - gGamePtr->charA->x < 0)
            {
                obj_start_fall((struct TransObj *)obj, (s16)grav);
            }
        }
        else if (obj->state == 2)
        {
            s32 timer;

            timer = obj->timer;
            timer--;
            obj->timer = timer;
            if ((s16)timer < 0)
            {
                if (obj->x > gGamePtr->charA->x)
                    obj->vx = 0x200;
                else
                    obj->vx = 0xFE00;
                obj->vy = 0;
                obj->state = 1;
            }
        }
        else if (obj->state == 1)
        {
            s32 y;
            s32 fall;

            obj->bobPhase += 4;
            y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->vx += obj->accelX;
            fall = (s16)grav + obj->accelY;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            obj->y = y + (s16)obj->vy;
            if ((obj->unk2E & 1) == 0)
            {
                obj->x = 0;
                obj->state = 6;
            }
        }
        else if (obj->state == 4)
        {
            if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->x, &gGamePtr->charA->x) != 0)
            {
                obj_enter_state2((struct TransObj *)obj);
            }
            else
            {
                s32 fall;

                if (obj_get_sprite((struct TransObj *)obj) != (struct SpriteObj *)0)
                {
                    obj_set_sprite_kind((struct TransObj *)obj, 4);
                    if (obj->x > gGamePtr->charA->x)
                        ((struct BobSprite *)obj_get_sprite((struct TransObj *)obj))->bit6 = 0;
                    else
                        ((struct BobSprite *)obj_get_sprite((struct TransObj *)obj))->bit6 = 1;
                }
                ((struct BobSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                obj->vx += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y += (s16)obj->vy;
                if (obj->y >= ((s32)(view_coord(view, obj->x) << 16) >> 8) - 0x1000)
                {
                    if (obj->x > gGamePtr->charA->x)
                        obj->vx = 0xFE70;
                    else
                        obj->vx = 400;
                    obj->vy = 0;
                    obj->state = 5;
                }
            }
            obj->bobPhase += 4;
            obj->y += (gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1;
        }
        else if (obj->state == 5)
        {
            if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->x, &gGamePtr->charA->x) != 0)
            {
                obj_enter_state2((struct TransObj *)obj);
            }
            else
            {
                s32 y;
                s32 fall;

                obj->bobPhase += 6;
                y = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
                obj->vx += obj->accelX;
                fall = (s16)grav + obj->accelY;
                obj->vy = obj->vy + fall;
                obj->x += (s16)obj->vx;
                obj->y = y + (s16)obj->vy;
                if ((obj->unk2E & 1) == 0)
                {
                    obj->x = 0;
                    obj->state = 6;
                }
            }
        }
        else if (obj->state == 6)
        {
            obj->y = -100;
            return 1;
        }
        break;
    }
    return 0;
}


/* Messages an object's behavior gets besides the per-frame update (0). */
enum {
    OBJ_MSG_START = 3,
    OBJ_MSG_FREE = 4,
    OBJ_MSG_JUMP_TO_HERO_A = 6, // jump so it comes down where hero A will be in 90 frames
    OBJ_MSG_JUMP_AWAY = 0x12,   // jump and fall out of the screen
};

enum HomingState {
    HOMING_GONE,
    HOMING_CHASE,
    HOMING_WAIT,
    HOMING_KNOCKED,
    HOMING_STUNNED,
    HOMING_DONE,
};

/* the hero it chases */
#define HOMING_TARGET ((struct HomingObj *)gGamePtr->charA)
extern s16 gSineTable[];
s32 atan2_angle(s32 x, s32 y);

/* Behaviour of a homing object (the thing that chases hero A): waits near the hero, then chases it, is
 * knocked away when hit, and is done once it leaves the view. Returns 1 when the object is finished. */
u32 obj_behavior_e1e0(struct HomingObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg)
{
    s32 y;
    s32 angle;
    s32 fall;

    switch (msg)
    {
    case OBJ_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        break;
    case OBJ_MSG_FREE:
        obj->klass->unk3C((u8 *)obj + obj->klass->unk38);
        obj->state = HOMING_DONE;
        break;
    case 7:
        break;
    default:
        switch (obj->state)
        {
        case HOMING_GONE:
            break;
        case HOMING_WAIT:
            if (obj->waitBehind == 0)
            {
                if (obj->x - HOMING_TARGET->x < -0x3200)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind((struct TransObj *)obj, 4);
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            else
            {
                if (obj->x - HOMING_TARGET->x < 0x6400)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind((struct TransObj *)obj, 4);
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            obj->bobPhase += 2;
            bobY = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->y = bobY;
            /* turn towards a point 32 px below hero A, both angles wrapped to -127..127 */
            dx = HOMING_TARGET->x - obj->x;
            bobY += 0x2000;
            angle = atan2_angle(dx, HOMING_TARGET->y - bobY);
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            angle = ((s16)obj->heading >> 8) - angle;
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            if (angle < 0)
                obj->heading += 0x96;
            else
                obj->heading -= 0x96;
            obj->vx = gCosineTable[obj->heading >> 8] / 64;
            obj->vy = gSineTable[obj->heading >> 8] / 64;
            /* face hero A */
            if (obj->x - HOMING_TARGET->x > 0)
                ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->flipX = 0;
            else
                ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->flipX = 1;
            if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->x, &HOMING_TARGET->x) != 0)
                obj_enter_state4((struct TransObj *)obj);
            if ((obj->unk2E & 1) == 0)
            {
                obj->x = 0;
                obj->state = HOMING_DONE;
            }
            break;
        }
        case HOMING_STUNNED:
            if ((s16)--obj->stunTimer <= 0)
            {
                /* 2 px a frame away from hero A */
                if (obj->x > HOMING_TARGET->x)
                    obj->vx = 0x200;
                else
                    obj->vx = 0xFE00;
                obj->heading = 0;
                obj->vy = 0;
                if (obj_get_sprite((struct TransObj *)obj) != (struct SpriteObj *)0)
                {
                    obj_set_sprite_kind((struct TransObj *)obj, 1);
                    ((struct HomingSprite *)obj_get_sprite((struct TransObj *)obj))->offsetY = 0;
                }
                obj->state = HOMING_KNOCKED;
            }
            break;
        case HOMING_KNOCKED:
            obj->vx = obj->vx + obj->heading;
            fall = (s16)gravity;
            fall += obj->extraGravity;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            y = obj->y + (s16)obj->vy;
            obj->y = y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->x - *view < -0x10000 || obj->x - *view > 0x12C00)
            {
                obj->x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->bobPhase += 4;
            obj->y = y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            break;
        case HOMING_DONE:
            obj->x = 0;
            return 1;
        }
        break;
    }
    return 0;
}
