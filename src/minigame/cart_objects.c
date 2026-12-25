/* The mine cart game: Boo, the sign at the end, the Cheep Cheep, the battery, and the guide of the
 * tutorial. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "minigame/cart_game.h"
#include "minigame/cart_light.h"
#include "minigame/cart_obj.h"
#include "minigame/cart_objects.h"
#include "minigame/old_cart_objects.h"
#include "minigame/tile_ring.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"
#include "system/sound.h"

struct TileRing;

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

#define GUIDE_JUMP_X PIXELS(895)

/* Makes a Boo with the puff it vanishes in. */
struct CartObj *cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartBooClass;
    obj->u.boo.param = kind;
    obj->u.boo.child = NULL;
    obj->state = BOO_GONE;
    obj->u.boo.lightTimer = 0;
    obj->u.boo.shake = 0;
    obj->u.boo.puff = NULL;
    obj->u.boo.phase = RANDOM(255);
    cart_obj_create_sprite(obj, 0);

    obj->u.boo.puff = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.boo.puff, CART_ANIM_PUFF, -1, NULL, 0);
    obj->u.boo.puff->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.boo.puff, obj->priority);

    return obj;
}

/* It bobs towards Mario and hurts him. In the light it shakes, and after 30 frames it shrinks to a puff;
 * returns 1 when that is over. */
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = BOO_CHASE;
        return 0;

    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return 0;

    case CART_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (obj->state)
    {
    case BOO_POOF:
        if (!obj->u.boo.puff->flags.animDone)
        {
            obj->u.boo.puff->x = obj->sprite->x;
            obj->u.boo.puff->y = obj->sprite->y;
            obj->sprite->flags.hidden = 1;
            return 0;
        }

        obj->u.boo.puff->flags.hidden = 1;
        obj->state = BOO_GONE;
        return 1;

    case BOO_FALL:
    {
        s32 fall;

        obj->pos.y += obj->speedY;
        fall = gravity + obj->accelY;
        obj->speedY += fall;
        obj->accelY = 0;
        break;
    }

    case BOO_IN_LIGHT:
        if (!cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos))
        {
            cart_obj_set_anim(obj, BOO_ANIM_CHASE);
            obj->state = BOO_CHASE;
            return 0;
        }

        obj->u.boo.lightTimer += 1;
        if (obj->u.boo.lightTimer >= 30)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;

            if (obj->sprite->scaleX <= FIXED(0.125))
            {
                obj->u.boo.puff->x = obj->sprite->x;
                obj->u.boo.puff->y = obj->sprite->y;
                sprite_turn_on(obj->u.boo.puff);
                obj->state = BOO_POOF;
                return 0;
            }
        }

        obj->u.boo.shake = 4 - obj->u.boo.shake;
        obj->pos.x += PIXELS(obj->u.boo.shake - 2);
        return 0;

    case BOO_CHASE:
    {
        s32 heightOffset = PIXELS(32);
        s32 dx;
        s32 dy;
        s32 dist;

        if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos))
        {
            obj->u.boo.lightTimer = 0;
            cart_obj_set_anim(obj, BOO_ANIM_LIT);
            obj->state = BOO_IN_LIGHT;
            return 0;
        }

        if (cart_obj_overlap(obj, gCartGame->mario))
            OBJ_CALL(gCartGame->mario, update, ground, gravity, scroll, CART_MSG_HURT);
        if (obj->sprite->scaleX >= FIXED(1))
        {
            /* full size: move half a pixel a frame towards Mario */
            obj->sprite->scaleX = FIXED(1);
            obj->sprite->scaleY = FIXED(1);

            dx = gCartGame->mario->pos.x - obj->pos.x;
            dy = gCartGame->mario->pos.y - (obj->pos.y + heightOffset);
            dist = SQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;

            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            obj->pos.y += obj->speedY;
            obj->pos.y += SINE(obj->u.boo.phase) * 2;

            obj->u.boo.phase += 2;
        }
        else
        {
            /* growing in */
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }

        if (obj->speedX > 0)
            obj->sprite->oam.flipX = 1;
        else
            obj->sprite->oam.flipX = 0;

        return 0;
    }
    }

    return 0;
}

/* Animations of the sign; the ones of CART_LEVEL_ENDLESS say nothing about the next level */
#define SIGN_ANIM_CAPTION(level) (47 + (level))
#define SIGN_ANIM_CAPTION_5      0xA

/* Makes the sign with the caption of the level; the endless level has none. */
struct CartObj *cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartMarioSignClass;
    obj->u.overlay.value = kind;
    cart_obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = NULL;

    if (gCartMode.level >= CART_LEVEL_ENDLESS)
    {
        cart_obj_set_anim(obj, SIGN_ANIM_ENDLESS);
        return obj;
    }

    obj->u.overlay.sprite = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);

    if (gCartGame->level >= 1 && gCartGame->level <= 5)
    {
        if (gCartGame->level == 5)
            sprite_set_anim(obj->u.overlay.sprite, SIGN_ANIM_CAPTION_5, -1, NULL, 0);
        else
            sprite_set_anim(obj->u.overlay.sprite, SIGN_ANIM_CAPTION(gCartGame->level), -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(obj->u.overlay.sprite, SIGN_ANIM_CAPTION(1), -1, NULL, 0);
    }

    sprite_turn_on(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.hidden = 1;

    obj->u.overlay.sprite->x = cart_obj_get_sprite(obj)->x;
    obj->u.overlay.sprite->y = cart_obj_get_sprite(obj)->y;
    obj->u.overlay.sprite->depth = 19;

    COPY_PRIORITIES(obj, obj->u.overlay.sprite)
    return obj;
}

#define SOUND_LEVEL_END 0xAC

/* Tells each brother who is past it. Returns CART_OBJ_DONE when both are past it and stand. */
u32 cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u32 unused2, u32 unused3, u8 msg)
{
    struct CartObj *bro;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        if (obj->u.overlay.sprite != NULL)
            obj->u.overlay.sprite->flags.hidden = 0;

        obj->state = SIGN_WATCH_BROS;
        return CART_OBJ_KEEP;

    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return CART_OBJ_KEEP;

    case CART_MSG_LEVEL_END:
        play_sound(SOUND_LEVEL_END, -1);
        obj->state = SIGN_LEVEL_END;
        return CART_OBJ_KEEP;
    }

    switch (obj->state)
    {
    case SIGN_IDLE:
        return CART_OBJ_KEEP;

    case SIGN_WATCH_BROS:
        obj->u.overlay.value = 0;
        bro = gCartGame->mario;
        if (bro->pos.x > obj->pos.x)
        {
            OBJ_CALL(bro, update, NULL, 0, NULL, CART_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }

        bro = gCartGame->luigi;
        if (bro->pos.x > obj->pos.x)
        {
            OBJ_CALL(bro, update, NULL, 0, NULL, CART_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }

        if (obj->u.overlay.value > 1)
            obj->state = SIGN_WAIT_BROS;
        obj->pos.y = PIXELS(tile_ring_ground_y(ground, obj->pos.x));
        return CART_OBJ_KEEP;

    case SIGN_WAIT_BROS:
        if (gCartGame->mario->state != HERO_STATE_PAST_SIGN ||
            gCartGame->luigi->state != HERO_STATE_PAST_SIGN)
        {
            return CART_OBJ_KEEP;
        }

        return CART_OBJ_DONE;

    case SIGN_LEVEL_END:
        if (obj->u.overlay.sprite != NULL)
            cart_obj_set_anim(obj, SIGN_ANIM_DONE);
        else
            cart_obj_set_anim(obj, SIGN_ANIM_ENDLESS_DONE);

        cart_obj_get_sprite(obj)->flags.mode = ANIM_HOLD_LAST;
        return CART_OBJ_KEEP;
    }

    return CART_OBJ_KEEP;
}

/* Makes a Cheep Cheep, see-through under water, and its splash. */
struct CartObj *cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartCheepClass;
    obj->u.cheep.splashed = kind;
    cart_obj_create_sprite(obj, 0);
    obj->sprite->oam.objMode = OBJ_MODE_BLEND;

    obj->u.cheep.splash = sprite_new(4, SPRITE_CART_WATER, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.cheep.splash, 2, -1, NULL, 0);
    sprite_turn_on(obj->u.cheep.splash);
    obj->u.cheep.splash->flags.hidden = 1;
    obj->u.cheep.splash->x = SCREEN_WIDTH / 2;
    obj->u.cheep.splash->y = SCREEN_HEIGHT / 2;
    obj->u.cheep.splash->depth = 19;

    COPY_PRIORITIES(obj, obj->u.cheep.splash)
    return obj;
}

#define CHEEP_JUMP_SPEED   -800
#define CHEEP_TRIGGER_DIST PIXELS(40)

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
        obj->u.cheep.splash->flags.hidden = 1;
        break;

    default:
        switch (obj->state)
        {
        case CHEEP_IDLE:
            break;

        case CHEEP_SWAY:
            obj->pos.x += obj->speedX;
            obj->speedX = COSINE((u8)obj->accelX) * 2 / 3;
            obj->accelX = (obj->accelX + 1) & 0xFF;

            if (obj->speedX > 0)
                cart_obj_get_sprite(obj)->oam.flipX = 1;
            else
                cart_obj_get_sprite(obj)->oam.flipX = 0;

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
                if (is_even(obj->u.cheep.splashed))
                {
                    obj->u.cheep.splash->flags.hidden = 0;
                    obj->sprite->oam.objMode = 0;
                    obj->u.cheep.splashed |= 1;
                }
                else if (obj->u.cheep.splash->flags.animDone)
                {
                    obj->u.cheep.splash->flags.hidden = 1;
                }
            }

            if (gCartGame->mario->pos.x - obj->pos.x > 0)
                cart_obj_get_sprite(obj)->oam.flipX = 1;
            else
                cart_obj_get_sprite(obj)->oam.flipX = 0;
            break;
        }
        break;
    }

    return CART_OBJ_KEEP;
}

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
        if (--obj->u.mover.timer > 0)
            break;

        sprite_set_anim(obj->sprite, GUIDE_ANIM_JUMP_AIR, 0, NULL, 0);
        obj->u.mover.timer = 60;
        obj->state += 1;
        break;

    case GUIDE_JUMP_AIR:
        if (--obj->u.mover.timer > 0)
            break;

        sprite_set_anim(obj->sprite, GUIDE_ANIM_JUMP_LAND, 0, NULL, 0);
        obj->u.mover.timer = 10;
        obj->state += 1;
        break;

    case GUIDE_JUMP_LAND:
        if (--obj->u.mover.timer > 0)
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
            if (mario->pos.x - obj->pos.x < PIXELS(60))
                obj->u.mover.phase = GUIDE_FOLLOW_STOP;
        }
        else if (obj->speedX >= speedNow)
        {
            obj->speedX = speed;
        }
        else
        {
            obj->speedX += 2;
        }
        break;

    case GUIDE_FOLLOW_STOP:
        obj->speedX = 0;
        obj->u.mover.phase = GUIDE_FOLLOW_WAIT;
        break;
    }
}
