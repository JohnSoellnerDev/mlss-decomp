/* The light chaser of the second transition scene, which floats at Mario and vanishes in the light, and the
 * sign at the end of a level. */

#include "global.h"
#include "struct/cart_mode.h"
#include "struct/sprite.h"
#include "struct/cart_game.h"
#include "system/ram_routines.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "actor/light_chaser.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "struct/cart_obj.h"

struct TileRing;

enum
{
    LIGHT_CHASER_GONE = 0,
    LIGHT_CHASER_CHASE = 2,
    LIGHT_CHASER_FALL = 4,
    LIGHT_CHASER_POOF = 5,
    LIGHT_CHASER_IN_LIGHT = 6,
};

struct CartObj *cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    cart_obj_init(obj, spawn);
    obj->klass = &gCartBooClass;
    obj->u.boo.param = kind;
    obj->u.boo.child = 0;
    obj->state = LIGHT_CHASER_GONE;
    obj->u.boo.lightTimer = 0;
    obj->u.boo.shake = 0;
    obj->u.boo.puff = NULL;
    obj->u.boo.phase = RANDOM(0xFF);
    cart_obj_create_sprite(obj, 0);
    obj->u.boo.puff = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.boo.puff, 0x27, -1, NULL, 0);
    obj->u.boo.puff->depth = obj->depth;
    obj->u.boo.puff->priority.bits.prio0 = obj->priority;
    obj->u.boo.puff->priority.bits.prio1 = obj->priority;
    obj->u.boo.puff->priority.bits.prio2 = obj->priority;
    obj->u.boo.puff->priority.bits.prio3 = obj->priority;
    return obj;
}

/* It bobs towards Mario and hurts him. In the light it shakes and after 30 frames shrinks to a puff; returns 1
 * when that is over. */
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = LIGHT_CHASER_CHASE;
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
    case LIGHT_CHASER_POOF:
        if (!obj->u.boo.puff->flags.bits.animDone)
        {
            obj->u.boo.puff->x = obj->sprite->x;
            obj->u.boo.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.hidden = 1;
            return 0;
        }
        obj->u.boo.puff->flags.bits.hidden = 1;
        obj->state = LIGHT_CHASER_GONE;
        return 1;
    case LIGHT_CHASER_FALL:
    {
        s32 t;

        obj->pos.y += obj->speedY;
        t = (s16)gravity + obj->accelY;
        obj->speedY += t;
        obj->accelY = 0;
        break;
    }
    case LIGHT_CHASER_IN_LIGHT:
        if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos) == 0)
        {
            cart_obj_set_anim(obj, 2);
            obj->state = LIGHT_CHASER_CHASE;
            return 0;
        }
        obj->u.boo.lightTimer += 1;
        if (obj->u.boo.lightTimer > 0x1D)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;
            if (obj->sprite->scaleX <= 0x20)
            {
                obj->u.boo.puff->x = obj->sprite->x;
                obj->u.boo.puff->y = obj->sprite->y;
                sprite_turn_on(obj->u.boo.puff);
                obj->state = LIGHT_CHASER_POOF;
                return 0;
            }
        }
        obj->u.boo.shake = 4 - obj->u.boo.shake;
        obj->pos.x += ((s8)obj->u.boo.shake - 2) << 8;
        return 0;
    case LIGHT_CHASER_CHASE:
    {
        s32 heightOffset = 0x2000;
        s32 dx;
        s32 dy;
        s32 dist;
        s32 t;

        if (cart_light_hits(gCartGame->light, &obj->pos, &gCartGame->mario->pos) != 0)
        {
            obj->u.boo.lightTimer = 0;
            cart_obj_set_anim(obj, 7);
            obj->state = LIGHT_CHASER_IN_LIGHT;
            return 0;
        }
        if (cart_obj_overlap(obj, gCartGame->mario) != 0)
        {
            OBJ_CALL(gCartGame->mario, update, ground, gravity, scroll, CART_MSG_HURT);
        }
        if (obj->sprite->scaleX > 0xFF)
        {
            /* full size: move half a pixel a frame towards Mario */
            obj->sprite->scaleX = 0x100;
            obj->sprite->scaleY = 0x100;
            dx = gCartGame->mario->pos.x - obj->pos.x;
            dy = gCartGame->mario->pos.y - (obj->pos.y + heightOffset);
            dist = SQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            t = obj->pos.y + obj->speedY;
            obj->pos.y = t;
            obj->pos.y = t + (gSineTable[obj->u.boo.phase & 0xFF] / 0x40 << 1);
            obj->u.boo.phase += 2;
        }
        else
        {
            /* growing in */
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }
        if (obj->speedX > 0)
        {
            obj->sprite->oam.flip.x = 1;
        }
        else
        {
            obj->sprite->oam.flip.x = 0;
        }
        return 0;
    }
    }
    return 0;
}

/* The caption depends on the level; above game mode 5 there is none. */
struct CartObj *cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind)
{
    struct Sprite *sprite;

    cart_obj_init(obj, spawn);
    obj->klass = &gCartMarioSignClass;
    obj->u.overlay.value = kind;
    cart_obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = NULL;
    if (gCartMode.level > 5)
    {
        cart_obj_set_anim(obj, 0x3B);
        return obj;
    }
    obj->u.overlay.sprite = sprite_new(4, 0x5008, 0, -1, -1, -1, -1);
    if ((u8)(gCartGame->level - 1) <= 4)
    {
        if (gCartGame->level == 5)
            sprite_set_anim(obj->u.overlay.sprite, 0xA, -1, NULL, 0);
        else
            sprite_set_anim(obj->u.overlay.sprite, gCartGame->level + 0x2F, -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(obj->u.overlay.sprite, 0x30, -1, NULL, 0);
    }
    sprite_turn_on(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.hidden = 1;

    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->x = sprite->x;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->y = sprite->y;
    obj->u.overlay.sprite->depth = 0x13;

    overlay_copy_priorities(obj);
    return obj;
}

enum
{
    SIGN_IDLE = 0,
    SIGN_WATCH_HEROES = 1,
    SIGN_WAIT_HEROES = 2, /* both are past it, but still move */
    SIGN_LEVEL_END = 3,
};

#define SE_LEVEL_END 0xAC

/* Tells each hero who is past it. Returns CART_OBJ_DONE when both are past and have stopped. */
u32 cart_mario_sign_update(struct CartObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg)
{
    struct CartObj *hero;
    struct Sprite *sprite;

    switch (msg)
    {
    case CART_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        sprite = obj->u.overlay.sprite;
        if (sprite != NULL)
            sprite->flags.bits.hidden = 0;
        obj->state = SIGN_WATCH_HEROES;
        return CART_OBJ_KEEP;
    case CART_MSG_LEAVE:
        cart_obj_free_sprite(obj);
        return CART_OBJ_KEEP;
    case CART_MSG_LEVEL_END:
        play_sound(SE_LEVEL_END, -1);
        obj->state = SIGN_LEVEL_END;
        return CART_OBJ_KEEP;
    }

    switch (obj->state)
    {
    case SIGN_IDLE:
        return CART_OBJ_KEEP;
    case SIGN_WATCH_HEROES:
        obj->u.overlay.value = 0;
        hero = gCartGame->mario;
        if (hero->pos.x > obj->pos.x)
        {
            OBJ_CALL(hero, update, 0, 0, 0, CART_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }
        hero = gCartGame->luigi;
        if (hero->pos.x > obj->pos.x)
        {
            OBJ_CALL(hero, update, 0, 0, 0, CART_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }
        if (obj->u.overlay.value > 1)
            obj->state = SIGN_WAIT_HEROES;
        obj->pos.y = tile_ring_ground_y(ctx, obj->pos.x) << 8;
        return CART_OBJ_KEEP;
    case SIGN_WAIT_HEROES:
        if (gCartGame->mario->state != 8 || gCartGame->luigi->state != 8)
            return CART_OBJ_KEEP;
        return CART_OBJ_DONE;
    case SIGN_LEVEL_END:
        if (obj->u.overlay.sprite != NULL)
            cart_obj_set_anim(obj, 0x2F);
        else
            cart_obj_set_anim(obj, 0x3C);
        cart_obj_get_sprite(obj)->flags.bits.mode = ANIM_HOLD_LAST;
        return CART_OBJ_KEEP;
    }
    return CART_OBJ_KEEP;
}
