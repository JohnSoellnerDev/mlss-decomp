/* The guide of the mine cart game's tutorial: how he walks after Mario and jumps over the gap in the
 * track. */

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

/* CartMoverData.phase of the guide */
enum GuideFollow
{
    GUIDE_FOLLOW_WAIT,
    GUIDE_FOLLOW_RUN,
    GUIDE_FOLLOW_STOP,
};

#define GUIDE_JUMP_X (895 << 8)

/* Shows what the guide does: he walks while he moves, stands when he stops, and jumps once when he comes to
 * GUIDE_JUMP_X. */
void cart_guide_animate(struct CartObj *obj)
{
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
        if (obj->speedX != 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        obj->state = GUIDE_STAND;
        break;
    case GUIDE_WALK_PAST:
        if (obj->speedX != 0)
            break;
        sprite_set_anim(obj->sprite, GUIDE_ANIM_STAND, 0, NULL, 0);
        obj->state = GUIDE_STAND;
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

/* Lets the guide follow Mario: he waits until Mario runs, speeds up to his speed, and stops behind him when
 * Mario has stopped. */
void cart_guide_follow_mario(struct CartObj *obj)
{
    struct CartObj *mario;
    u16 speed;
    s16 speedNow;

    mario = gCartGame->mario;
    switch ((s16)obj->u.mover.phase)
    {
    case GUIDE_FOLLOW_WAIT:
        if (mario->speedX > 0)
            obj->u.mover.phase = GUIDE_FOLLOW_RUN;
        break;
    case GUIDE_FOLLOW_RUN:
        speed = mario->speedX;
        speedNow = speed;
        if (speedNow == 0)
        {
            if (mario->pos.x - obj->pos.x < 60 << 8)
                obj->u.mover.phase = GUIDE_FOLLOW_STOP;
        }
        else if (obj->speedX >= speedNow)
            obj->speedX = speed;
        else
            obj->speedX += 2;
        break;
    case GUIDE_FOLLOW_STOP:
        obj->speedX = 0;
        obj->u.mover.phase = GUIDE_FOLLOW_WAIT;
        break;
    }
}
