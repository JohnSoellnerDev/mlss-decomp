/* Walker object that follows Mario through its walk and jump states, and a tracker that matches
 * the hero's speed. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "gfx/sprite_parts.h"
#include "scene/char_walker.h"
#include "globals.h"
#include "struct/cart_obj.h"

enum GuideState
{
    GUIDE_STAND = 0,
    GUIDE_WALK = 1,
    GUIDE_JUMP_START = 2,
    GUIDE_JUMP_AIR = 3,
    GUIDE_JUMP_LAND = 4,
    GUIDE_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

/* Sprite animations used by the walker. */
enum GuideAnim
{
    GUIDE_ANIM_WALK = 0,
    GUIDE_ANIM_STAND = 1,
    GUIDE_ANIM_JUMP_START = 2,
    GUIDE_ANIM_JUMP_AIR = 3,
    GUIDE_ANIM_JUMP_LAND = 4
};

#define GUIDE_JUMP_X 0x37F00 /* x (24.8) past which the walker jumps */

/*
 * Per-frame animation state machine of a walker that follows Mario: it walks
 * while it moves, stands when it stops, and once past GUIDE_JUMP_X it jumps
 * (start, air and land phases, each on a timer) and then walks on.
 */
void cart_guide_animate(struct CartObj *obj)
{
    s32 vx;

    switch (obj->state)
    {
    case GUIDE_STAND:
        if (obj->speedX == 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_WALK, 0, NULL, 0);
        if (obj->pos.x >= GUIDE_JUMP_X)
            obj->state = GUIDE_WALK_PAST;
        else
            obj->state = GUIDE_WALK;
        break;
    case GUIDE_WALK:
        if (obj->pos.x >= GUIDE_JUMP_X)
        {
            obj->speedY = -gCartGame->jumpSpeed;
            sprite_set_anim(obj->sprite, GUIDE_ANIM_JUMP_START, 0, NULL, 0);
            obj->u.mover.timer = 10;
            obj->state = GUIDE_JUMP_START;
            break;
        }
        vx = obj->speedX;
        if (vx != 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        obj->state = vx; /* GUIDE_STAND */
        break;
    case GUIDE_WALK_PAST:
        vx = obj->speedX;
        if (vx != 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        obj->state = vx; /* GUIDE_STAND */
        break;
    case GUIDE_JUMP_START:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_JUMP_AIR, 0, NULL, 0);
        obj->u.mover.timer = 60;
        obj->state += 1;
        break;
    case GUIDE_JUMP_AIR:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_JUMP_LAND, 0, NULL, 0);
        obj->u.mover.timer = 10;
        obj->state += 1;
        break;
    case GUIDE_JUMP_LAND:
        if ((s16)--obj->u.mover.timer > 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_WALK, 0, NULL, 0);
        obj->state = GUIDE_WALK_PAST;
        break;
    default:
        break;
    }
}

/* Makes the object follow Mario. Phase 0 waits until the hero starts moving; phase 1 speeds up by 2 a
 * frame to the hero's speed and, once the hero stops and the object is close enough behind him, goes to
 * phase 2, which stops it and waits again. */
void cart_guide_follow_mario(struct CartObj *obj)
{
    struct CartObj *hero;
    u16 heroSpeed;
    s16 speedNow;

    hero = gCartGame->mario;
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
