/* The base class of the objects of both mine cart games. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_obj.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"
#include "system/heap.h"

struct Sprite;

/* Makes an object from its entry in the level. It gets its sprite later. */
struct CartObj *cart_obj_init(struct CartObj *obj, const struct CartSpawn *spawn)
{
    obj->klass = &gCartObjClass;
    obj->pos.x = obj->prev.x = PIXELS(spawn->x);
    obj->pos.y = obj->prev.y = PIXELS(spawn->y);

    obj->speedX = 0;
    obj->speedY = 0;
    obj->accelX = 0;
    obj->accelY = 0;
    obj->state = 0;

    obj->kind = spawn->kind;
    obj->variant = spawn->variant;
    obj->spriteBank = spawn->spriteBank;
    obj->width = spawn->width;
    obj->height = spawn->height;
    obj->spriteId = spawn->spriteId;
    obj->anim = spawn->anim;
    obj->depth = spawn->depth;
    obj->priority = spawn->priority;
    obj->sprite = NULL;
    obj->flags = 0;

    return obj;
}

/* Nothing happens when it already has its sprite or has none at all. */
void cart_obj_create_sprite(struct CartObj *obj, u32 unused)
{
    struct Sprite *sprite;

    sprite = obj->sprite;
    if (sprite != NULL)
        return;
    if (obj->spriteId == CART_SPRITE_NONE)
        return;

    obj->sprite = sprite_new(obj->spriteBank, obj->spriteId, 0, -1, -1, -1, -1);
    obj->sprite->depth = obj->depth;
    SPRITE_SET_PRIORITIES(obj->sprite, obj->priority);
    obj->sprite->x = obj->pos.x >> 8;
    obj->sprite->y = obj->pos.y >> 8;
    sprite_set_anim(obj->sprite, obj->anim, -1, NULL, (u32)sprite);
}

struct Sprite *cart_obj_get_sprite(struct CartObj *obj)
{
    return obj->sprite;
}

void cart_obj_hide_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_off(obj->sprite);
}

void cart_obj_show_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_on(obj->sprite);
}

void cart_obj_nop(void)
{
}

void cart_obj_init_class(struct CartObj *obj)
{
    obj->klass = &gCartObjClass;
}

void cart_obj_set_anim(struct CartObj *obj, s16 kind)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite != NULL && sprite->anim != kind)
        sprite_set_anim(sprite, kind, 0, NULL, 0);
}

void cart_obj_place_sprite(struct CartObj *obj, struct Vec2 *cam)
{
    if (obj->sprite != NULL)
    {
        obj->sprite->x = (-cam->x + obj->pos.x) >> 8;
        obj->sprite->y = (-cam->y + obj->pos.y) >> 8;
    }
}

/* Sets the speed to how far it moved since the last call. */
void cart_obj_update_speed(struct CartObj *obj)
{
    s32 x = obj->pos.x;
    s32 y;

    obj->speedX = x - obj->prev.x;
    y = obj->pos.y;
    obj->speedY = y - obj->prev.y;
    obj->prev.x = x;
    obj->prev.y = y;
}

void cart_obj_move_by_speed(struct CartObj *obj, s32 extraY)
{
    obj->pos.x += obj->speedX;
    obj->pos.y = obj->pos.y + obj->speedY + extraY;
}

void cart_obj_free_sprite(struct CartObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_delete(obj->sprite);
        obj->sprite = NULL;
    }
}

void cart_obj_destroy(struct CartObj *obj, u32 flags)
{
    obj->klass = &gCartObjClass;
    cart_obj_free_sprite(obj);
    if (flags & 1)
        heap_delete(obj);
}

/* Nothing uses the second flag. */
void cart_obj_clear_flag_2(struct CartObj *obj)
{
    obj->flags &= 0xFD;
}

void cart_obj_set_flag_2(struct CartObj *obj)
{
    obj->flags |= 2;
}

u8 cart_obj_test_flag_2(struct CartObj *obj)
{
    return obj->flags & 2;
}

void cart_obj_clear_near(struct CartObj *obj)
{
    obj->flags &= ~CART_OBJ_NEAR_SCREEN;
}

void cart_obj_set_near(struct CartObj *obj)
{
    obj->flags |= CART_OBJ_NEAR_SCREEN;
}

u32 cart_obj_is_near(struct CartObj *obj)
{
    return obj->flags & CART_OBJ_NEAR_SCREEN;
}
