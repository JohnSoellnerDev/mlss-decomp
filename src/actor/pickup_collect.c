/* Pickups that fall to the ground and are collected by either hero. */

#include "global.h"
#include "struct/game_state.h"
#include "effect/effect_scene.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "structs.h"
#include "actor/pickup_collect.h"
#include "scene/transition_states.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "struct/sprite.h"
#include "struct/trans_obj.h"

struct TileRing;

enum
{
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, // pops up out of the hero that took it
    PICKUP_WAITING = 2,   // lies on the ground until its hero touches it
    PICKUP_LANDING = 3,   // falls until it reaches the ground
    PICKUP_LEAVING = 4,   // falls out of the screen
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x3B
// Upward speed (-0x190 in velY's 8.8 fixed point) a pickup jumps with.
#define PICKUP_JUMP_SPEED 0xFE70

/* Behavior of a pickup that one hero collects (variant 0: hero A, 1: hero B): it falls to the
   ground and waits there; touched by its hero it plays SE_PICKUP, adds one to the scene's
   counter and pops up out of the hero until the top of its jump (returns TRANS_DONE).
   Left more than 0x3000 behind its hero it returns TRANS_MISSED. `gravity` is the frame's fall
   speed step, `ctx` gives the ground height (view_coord). */
u32 obj_behavior_e1a0(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    struct TransObj *hero;
    struct GameState *game;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return TRANS_KEEP;
    case TRANS_MSG_LEAVE:
        return TRANS_KEEP;
    case TRANS_MSG_JUMP_AWAY:
        obj->speedY = 0xFE70;
        obj->state = PICKUP_LEAVING;
        return TRANS_KEEP;
    case TRANS_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return TRANS_KEEP;
        obj->speedX = (gGamePtr->heroA->pos.x + (s16)gGamePtr->heroA->speedX * 90 - obj->pos.x) / 90;
        obj->speedY = 0xFE70;
        obj->state = PICKUP_LANDING;
        return TRANS_KEEP;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return TRANS_KEEP;
    case PICKUP_COLLECTED:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return TRANS_DONE;
        }
        return TRANS_KEEP;
    }
    case PICKUP_WAITING:
    {
        if (obj->variant == 0)
        {
            if (hitboxes_overlap(obj, gGamePtr->heroA) != 0)
            {
                set_slot_value(SE_PICKUP, -1);
                obj_add_value(gGamePtr->counter, 1);
                obj->speedY = 0xFE70;
                obj->speedX = gGamePtr->heroA->speedX;
                obj->pos.x = gGamePtr->heroA->pos.x;
                obj_get_sprite(obj)->depth = 0x13;
                obj_set_sprite_kind(obj, 0x26);
                obj->state = PICKUP_COLLECTED;
                return TRANS_KEEP;
            }
            game = gGamePtr;
            hero = game->heroA;
        }
        else if (obj->variant == 1)
        {
            if (hitboxes_overlap(obj, gGamePtr->heroB) != 0)
            {
                set_slot_value(SE_PICKUP, -1);
                obj_add_value(gGamePtr->counter, 1);
                obj->speedY = 0xFE70;
                obj->speedX = gGamePtr->heroB->speedX;
                obj->pos.x = gGamePtr->heroB->pos.x;
                obj_get_sprite(obj)->depth = 0x1D;
                obj_set_sprite_kind(obj, 0x26);
                obj->state = PICKUP_COLLECTED;
                return TRANS_KEEP;
            }
            game = gGamePtr;
            hero = game->heroB;
        }
        else
        {
            return TRANS_KEEP;
        }
        if (hero->pos.x - obj->pos.x > 0x3000 && (game->flags & 0x20) != 0)
            return TRANS_MISSED;
        return TRANS_KEEP;
    }
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        if (obj->pos.y > 0x10000)
            return TRANS_DONE;
        return TRANS_KEEP;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        if (obj->pos.y > (view_coord(ctx, obj->pos.x) << 16) >> 8)
        {
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return TRANS_KEEP;
    }
    }
    return TRANS_KEEP;
}

/* Behavior of a pickup with a sprite of its own (made on TRANS_MSG_ENTER, freed on TRANS_MSG_LEAVE)
   that one hero collects (variant 0: hero A, 1: hero B): it falls to the ground and waits there;
   touched by its hero it plays SE_PICKUP, adds one to the scene's counter and pops up
   out of the hero until the top of its jump (returns TRANS_DONE). Unlike obj_behavior_e1a0 it is
   never missed. `gravity` is the frame's fall speed step, `ctx` gives the ground height. */
u32 obj_behavior_e160(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        obj_create_sprite(obj, 0);
        OBJ_CALL(obj, showSprite);
        obj_get_sprite(obj)->animSpeed = 8;
        obj->state = PICKUP_WAITING;
        return TRANS_KEEP;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        return TRANS_KEEP;
    case TRANS_MSG_JUMP_AWAY:
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return TRANS_KEEP;
    case TRANS_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return TRANS_KEEP;
        obj->speedX = (gGamePtr->heroA->pos.x + (s16)gGamePtr->heroA->speedX * 90 - obj->pos.x) / 90;
        obj->speedY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LANDING;
        return TRANS_KEEP;
    }

    switch (obj->state)
    {
    case PICKUP_IDLE:
        return TRANS_KEEP;
    case PICKUP_COLLECTED:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0)
        {
            obj->state = PICKUP_IDLE;
            return TRANS_DONE;
        }
        return TRANS_KEEP;
    }
    case PICKUP_WAITING:
        if (obj->variant == 0)
        {
            if (hitboxes_overlap(obj, gGamePtr->heroA) == 0)
                return TRANS_KEEP;
            set_slot_value(SE_PICKUP, -1);
            obj_add_value(gGamePtr->counter, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gGamePtr->heroA->speedX;
            obj->pos.x = gGamePtr->heroA->pos.x;
            obj_get_sprite(obj)->depth = 0x13;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        else if (obj->variant == 1)
        {
            if (hitboxes_overlap(obj, gGamePtr->heroB) == 0)
                return TRANS_KEEP;
            set_slot_value(SE_PICKUP, -1);
            obj_add_value(gGamePtr->counter, 1);
            obj->speedY = PICKUP_JUMP_SPEED;
            obj->speedX = gGamePtr->heroB->speedX;
            obj->pos.x = gGamePtr->heroB->pos.x;
            obj_get_sprite(obj)->depth = 0x1D;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return TRANS_KEEP;
    case PICKUP_LEAVING:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        // Gone once it has fallen below the screen.
        if (obj->pos.y > 0x10000)
            return TRANS_DONE;
        return TRANS_KEEP;
    }
    case PICKUP_LANDING:
    {
        s32 fall;

        obj->speedX += obj->accelX;
        fall = (s16)gravity;
        fall += obj->accelY;
        obj->speedY += fall;
        obj->pos.x += obj->speedX;
        obj->pos.y += (s16)obj->speedY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->pos.y > (view_coord(ctx, obj->pos.x) << 16) >> 8)
        {
            obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return TRANS_KEEP;
    }
    }
    return TRANS_KEEP;
}
