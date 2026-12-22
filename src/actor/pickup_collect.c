/* The diamonds of the mine cart game. Variant 0 is a red one for Mario, 1 a green one for Luigi. */

#include "global.h"
#include "struct/cart_game.h"
#include "effect/effect_scene.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "actor/pickup_collect.h"
#include "scene/transition_states.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "actor/pickup_steps.h"
#include "struct/sprite.h"
#include "struct/cart_obj.h"

struct TileRing;

#define SOUND_DIAMOND 0x3B

/* The diamond counts and pops out of the brother who took it, drawn at his depth. */
#define TAKE_DIAMOND(obj, bro, depth)            \
    {                                            \
        play_sound(SOUND_DIAMOND, -1);           \
        cart_counter_add(gCartGame->counter, 1); \
        PICKUP_POP_OUT(obj, bro, depth);         \
    }

/* Returns CART_OBJ_DONE once the diamond has popped out of the brother who took it, and in the endless level
 * CART_OBJ_MISSED when it is more than 48 pixels behind him. */
u32 cart_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg)
{
    struct CartObj *bro;
    struct CartGame *game;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        cart_obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return CART_OBJ_KEEP;
    case CART_MSG_LEAVE:
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return CART_OBJ_KEEP;
    case CART_MSG_JUMP_TO_MARIO:
        if (obj->state == PICKUP_LANDING)
            return CART_OBJ_KEEP;
        pickup_jump_to(obj, gCartGame->mario);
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
            if (cart_obj_overlap(obj, gCartGame->mario))
            {
                TAKE_DIAMOND(obj, gCartGame->mario, 0x13);
                return CART_OBJ_KEEP;
            }
            game = gCartGame;
            bro = game->mario;
        }
        else if (obj->variant == 1)
        {
            if (cart_obj_overlap(obj, gCartGame->luigi))
            {
                TAKE_DIAMOND(obj, gCartGame->luigi, 0x1D);
                return CART_OBJ_KEEP;
            }
            game = gCartGame;
            bro = game->luigi;
        }
        else
        {
            return CART_OBJ_KEEP;
        }
        if (bro->pos.x - obj->pos.x > 48 << 8 && (game->flags & CART_FLAG_ENDLESS))
            return CART_OBJ_MISSED;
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

/* The same for a diamond whose sprite only exists near the screen; it can be missed. */
u32 cart_late_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg)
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
        pickup_jump_to(obj, gCartGame->mario);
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
            if (!cart_obj_overlap(obj, gCartGame->mario))
                return CART_OBJ_KEEP;
            TAKE_DIAMOND(obj, gCartGame->mario, 0x13);
        }
        else if (obj->variant == 1)
        {
            if (!cart_obj_overlap(obj, gCartGame->luigi))
                return CART_OBJ_KEEP;
            TAKE_DIAMOND(obj, gCartGame->luigi, 0x1D);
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
