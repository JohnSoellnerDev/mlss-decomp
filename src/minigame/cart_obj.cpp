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
CartObj::CartObj(const struct CartSpawn *spawn)
{
    pos.x = prev.x = spawn->x * ONE_PIXEL;
    pos.y = prev.y = spawn->y * ONE_PIXEL;

    speedX = 0;
    speedY = 0;
    accelX = 0;
    accelY = 0;
    state = 0;

    kind = spawn->kind;
    variant = spawn->variant;
    spriteBank = spawn->spriteBank;
    width = spawn->width;
    height = spawn->height;
    spriteId = spawn->spriteId;
    anim = spawn->anim;
    depth = spawn->depth;
    priority = spawn->priority;
    sprite = NULL;
    flags = 0;
}

/* Nothing happens when it already has its sprite or has none at all. */
void CartObj::create_sprite(u32 unused)
{
    struct Sprite *sprite;

    sprite = this->sprite;
    if (sprite != NULL)
        return;
    if (spriteId == CART_SPRITE_NONE)
        return;

    this->sprite = sprite_new(spriteBank, spriteId, 0, -1, -1, -1, -1);
    this->sprite->depth = depth;

    this->sprite->prio0 = priority;
    this->sprite->prio1 = priority;
    this->sprite->prio2 = priority;
    this->sprite->prio3 = priority;

    this->sprite->x = pos.x >> 8;
    this->sprite->y = pos.y >> 8;
    sprite_set_anim(this->sprite, anim, -1, NULL, (u32)sprite);
}

CartObj::~CartObj()
{
    free_sprite();
}

void CartObj::free_sprite()
{
    if (sprite != NULL)
    {
        sprite_delete(sprite);
        sprite = NULL;
    }
}

void CartObj::move_by_speed(s32 extraY)
{
    pos.x += speedX;
    pos.y = pos.y + speedY + extraY;
}

/* Sets the speed to how far it moved since the last call. */
void CartObj::update_speed()
{
    s32 x = pos.x;
    s32 y;

    speedX = x - prev.x;
    y = pos.y;
    speedY = y - prev.y;
    prev.x = x;
    prev.y = y;
}

void CartObj::place_sprite(struct Vec2 *cam)
{
    if (sprite != NULL)
    {
        sprite->x = (-cam->x + pos.x) >> 8;
        sprite->y = (-cam->y + pos.y) >> 8;
    }
}

void CartObj::set_anim(s16 kind)
{
    struct Sprite *sprite = this->sprite;

    if (sprite != NULL && sprite->anim != kind)
        sprite_set_anim(sprite, kind, 0, NULL, 0);
}

CartObj::CartObj() {}

void cart_obj_nop(void) {}

void CartObj::show_sprite()
{
    if (sprite != NULL)
        sprite_turn_on(sprite);
}

void CartObj::hide_sprite()
{
    if (sprite != NULL)
        sprite_turn_off(sprite);
}

struct Sprite *CartObj::get_sprite()
{
    return sprite;
}
