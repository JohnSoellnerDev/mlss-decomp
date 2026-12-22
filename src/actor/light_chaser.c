/* The Boo of the mine cart game, which floats at Mario and vanishes in the light, and the sign at the end of
 * Mario's track. */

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

#define BOO_ANIM_CHASE 2
#define BOO_ANIM_LIT 7

enum BooState
{
    BOO_GONE = 0,
    BOO_CHASE = 2,
    BOO_FALL = 4,
    BOO_POOF = 5,
    BOO_IN_LIGHT = 6,
};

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
    obj->u.boo.phase = RANDOM(0xFF);
    cart_obj_create_sprite(obj, 0);
    obj->u.boo.puff = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->u.boo.puff, CART_ANIM_PUFF, -1, NULL, 0);
    obj->u.boo.puff->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->u.boo.puff, obj->priority);
    return obj;
}

/* It bobs towards Mario and hurts him. In the light it shakes, and after 30 frames it shrinks to a puff;
 * returns 1 when that is over. */
u32 cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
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
        if (!obj->u.boo.puff->flags.bits.animDone)
        {
            obj->u.boo.puff->x = obj->sprite->x;
            obj->u.boo.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.hidden = 1;
            return 0;
        }
        obj->u.boo.puff->flags.bits.hidden = 1;
        obj->state = BOO_GONE;
        return 1;
    case BOO_FALL:
    {
        s32 fall;

        obj->pos.y += obj->speedY;
        fall = (s16)gravity + obj->accelY;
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
            if (obj->sprite->scaleX <= 0x20)
            {
                obj->u.boo.puff->x = obj->sprite->x;
                obj->u.boo.puff->y = obj->sprite->y;
                sprite_turn_on(obj->u.boo.puff);
                obj->state = BOO_POOF;
                return 0;
            }
        }
        obj->u.boo.shake = 4 - obj->u.boo.shake;
        obj->pos.x += ((s8)obj->u.boo.shake - 2) << 8;
        return 0;
    case BOO_CHASE:
    {
        s32 heightOffset = 0x2000;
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
            obj->pos.y += obj->speedY;
            obj->pos.y += gSineTable[obj->u.boo.phase & 0xFF] / 64 * 2;
            obj->u.boo.phase += 2;
        }
        else
        {
            /* growing in */
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }
        if (obj->speedX > 0)
            obj->sprite->oam.flip.x = 1;
        else
            obj->sprite->oam.flip.x = 0;
        return 0;
    }
    }
    return 0;
}

/* Animations of the sign; the ones of CART_LEVEL_ENDLESS say nothing about the next level */
#define SIGN_ANIM_ENDLESS 0x3B
#define SIGN_ANIM_DONE 0x2F
#define SIGN_ANIM_ENDLESS_DONE 0x3C
#define SIGN_ANIM_CAPTION(level) (0x2F + (level))
#define SIGN_ANIM_CAPTION_5 0xA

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
    obj->u.overlay.sprite->flags.bits.hidden = 1;

    obj->u.overlay.sprite->x = cart_obj_get_sprite(obj)->x;
    obj->u.overlay.sprite->y = cart_obj_get_sprite(obj)->y;
    obj->u.overlay.sprite->depth = 0x13;

    overlay_copy_priorities(obj);
    return obj;
}

enum SignState
{
    SIGN_IDLE = 0,
    SIGN_WATCH_BROS = 1,
    SIGN_WAIT_BROS = 2, /* both are past it, but still move */
    SIGN_LEVEL_END = 3,
};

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
            obj->u.overlay.sprite->flags.bits.hidden = 0;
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
        obj->pos.y = tile_ring_ground_y(ground, obj->pos.x) << 8;
        return CART_OBJ_KEEP;
    case SIGN_WAIT_BROS:
        if (gCartGame->mario->state != HERO_STATE_PAST_SIGN ||
            gCartGame->luigi->state != HERO_STATE_PAST_SIGN)
            return CART_OBJ_KEEP;
        return CART_OBJ_DONE;
    case SIGN_LEVEL_END:
        if (obj->u.overlay.sprite != NULL)
            cart_obj_set_anim(obj, SIGN_ANIM_DONE);
        else
            cart_obj_set_anim(obj, SIGN_ANIM_ENDLESS_DONE);
        cart_obj_get_sprite(obj)->flags.bits.mode = ANIM_HOLD_LAST;
        return CART_OBJ_KEEP;
    }
    return CART_OBJ_KEEP;
}
