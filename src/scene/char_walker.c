/* Walker object that follows hero A through its walk and jump states, and a tracker that matches
 * the hero's speed. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "gfx/sprite_parts.h"
#include "scene/char_walker.h"
#include "globals.h"
#include "struct/trans_obj.h"

enum WalkerState
{
    WALKER_STAND = 0,
    WALKER_WALK = 1,
    WALKER_JUMP_START = 2,
    WALKER_JUMP_AIR = 3,
    WALKER_JUMP_LAND = 4,
    WALKER_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

/* Sprite animations used by the walker. */
enum WalkerAnim
{
    WALKER_ANIM_WALK = 0,
    WALKER_ANIM_STAND = 1,
    WALKER_ANIM_JUMP_START = 2,
    WALKER_ANIM_JUMP_AIR = 3,
    WALKER_ANIM_JUMP_LAND = 4
};

#define WALKER_JUMP_X 0x37F00 /* x (24.8) past which the walker jumps */

/*
 * Per-frame animation state machine of a walker that follows char A: it walks
 * while it moves, stands when it stops, and once past WALKER_JUMP_X it jumps
 * (start, air and land phases, each on a timer) and then walks on.
 */
void obj_state_load_step(struct TransObj *obj)
{
    s32 vx;

    switch (obj->state)
    {
    case WALKER_STAND:
        if (obj->speedX == 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_WALK, 0, NULL, 0);
        if (obj->pos.x >= WALKER_JUMP_X)
            obj->state = WALKER_WALK_PAST;
        else
            obj->state = WALKER_WALK;
        break;
    case WALKER_WALK:
        if (obj->pos.x >= WALKER_JUMP_X)
        {
            obj->speedY = -gGamePtr->jumpSpeed;
            obj_load_record(obj->sprite, WALKER_ANIM_JUMP_START, 0, NULL, 0);
            obj->u.mover.timer = 10;
            obj->state = WALKER_JUMP_START;
            break;
        }
        vx = obj->speedX;
        if (vx != 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_STAND, 0, NULL, 0);
        obj->state = vx; /* WALKER_STAND */
        break;
    case WALKER_WALK_PAST:
        vx = obj->speedX;
        if (vx != 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_STAND, 0, NULL, 0);
        obj->state = vx; /* WALKER_STAND */
        break;
    case WALKER_JUMP_START:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_JUMP_AIR, 0, NULL, 0);
        obj->u.mover.timer = 60;
        obj->state += 1;
        break;
    case WALKER_JUMP_AIR:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_JUMP_LAND, 0, NULL, 0);
        obj->u.mover.timer = 10;
        obj->state += 1;
        break;
    case WALKER_JUMP_LAND:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_WALK, 0, NULL, 0);
        obj->state = WALKER_WALK_PAST;
        break;
    default:
        break;
    }
}

/* Makes the object follow hero A. Phase 0 waits until the hero starts moving; phase 1 speeds up by 2 a
 * frame to the hero's speed and, once the hero stops and the object is close enough behind him, goes to
 * phase 2, which stops it and waits again. */
void obj_track_char_a(struct TransObj *obj)
{
    struct TransObj *hero;
    u16 heroSpeed;
    s16 speedNow;

    hero = gGamePtr->heroA;
    switch ((s16)obj->u.mover.phase)
    {
    case 0:
        if (hero->speedX > 0)
            obj->u.mover.phase = 1;
        break;
    case 1:
        heroSpeed = hero->speedX;
        speedNow = heroSpeed;
        if (speedNow == 0)
        {
            if ((hero->pos.x - obj->pos.x) <= 0x3BFF)
                obj->u.mover.phase = 2;
        }
        else if (obj->speedX >= speedNow)
            obj->speedX = heroSpeed;
        else
            obj->speedX += 2;
        break;
    case 2:
        obj->speedX = 0;
        obj->u.mover.phase = 0;
        break;
    }
}
