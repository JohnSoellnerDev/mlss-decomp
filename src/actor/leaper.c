/* The Cheep Cheep of the mine cart game, which leaps out of the water at Mario, and the battery that hops on
 * its spot. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "actor/leaper.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "struct/cart_obj.h"

/* Makes a Cheep Cheep, see-through under water, and its splash. */
struct CartObj *cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartCheepClass;
    obj->u.overlay.value = kind;
    cart_obj_create_sprite(obj, 0);
    obj->sprite->oam.bits.objMode = 1;
    obj->u.overlay.sprite = sprite_new(4, SPRITE_CART_WATER, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.overlay.sprite, 2, -1, NULL, 0);
    sprite_turn_on(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.hidden = 1;
    obj->u.overlay.sprite->x = SCREEN_WIDTH / 2;
    obj->u.overlay.sprite->y = SCREEN_HEIGHT / 2;
    obj->u.overlay.sprite->depth = 0x13;

    overlay_copy_priorities(obj);
    return obj;
}

#define CHEEP_ANIM_LEAP 0x35

enum CheepState
{
    CHEEP_IDLE = 0,
    CHEEP_SWAY = 1,
    CHEEP_LEAP = 2,
};

#define CHEEP_JUMP_SPEED -800
#define CHEEP_TRIGGER_DIST (40 << 8)

/* It sways below the surface until Mario is within 40 pixels, then leaps. The splash shows once. */
u32 cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = CHEEP_SWAY;
        break;
    case CART_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.overlay.sprite->flags.bits.hidden = 1;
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
            if (gCartGame->mario->pos.x - obj->pos.x > -CHEEP_TRIGGER_DIST)
            {
                cart_obj_set_anim(obj, CHEEP_ANIM_LEAP);
                obj->accelX = 0;
                obj->accelY = 0;
                obj->speedY = CHEEP_JUMP_SPEED;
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
            else if ((obj->pos.y >> 8) < gCartLines->surfaceY)
            {
                if ((((u8)obj->u.overlay.value ^ 1) & 1) != 0)
                {
                    obj->u.overlay.sprite->flags.bits.hidden = 0;
                    obj->sprite->oam.bits.objMode = 0;
                    obj->u.overlay.value |= 1;
                }
                else if (obj->u.overlay.sprite->flags.bits.animDone)
                {
                    obj->u.overlay.sprite->flags.bits.hidden = 1;
                }
            }
            if (gCartGame->mario->pos.x - obj->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flip.x = 1;
            else
                cart_obj_get_sprite(obj)->oam.flip.x = 0;
            break;
        }
        break;
    }
    return CART_OBJ_KEEP;
}

#define BATTERY_JUMP_SPEED -500

enum BatteryState
{
    BATTERY_IDLE = 0,
    BATTERY_HOP = 1,
    BATTERY_LEFT = 2,
};

/* It hops on its spot while it is near the screen. */
u32 cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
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
