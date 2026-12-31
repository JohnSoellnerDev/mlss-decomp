/* The map a battle takes place on: camera, and points of the ground on the screen. */

#include "global.h"
#include "battle/battle_bg.h"
#include "battle/battle_map.h"
#include "struct/actor.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/sprite.h"

/* Scrolls the map to where the camera is to go. */
void BattleMap::scroll()
{
    if (targetX != cameraX || targetY != cameraY)
    {
        s32 dx = (s16)(targetX - cameraX);
        s16 dy = targetY - cameraY;

        move(dx, dy);
        cameraX = targetX;
        cameraY = targetY;
    }
}

/* Puts the actor's sprite where the actor is on the screen. Its depth follows from the actor's y, unless
 * the actor sets it itself. */
void BattleMap::place_actor_sprite(struct Actor *obj)
{
    struct Sprite *entry;
    s32 px;
    s32 py;
    s32 pz;
    s32 screenY;
    s32 order;

    entry = obj->sprite;
    if (entry == NULL)
        return;

    px = obj->baseX / ONE_PIXEL;
    py = obj->baseY / ONE_PIXEL;
    pz = obj->baseZ / ONE_PIXEL;
    screenY = py - pz;
    entry->x = px - cameraX;
    entry->y = screenY - cameraY;

    if (!obj->ownDepth)
    {
        order = obj->drawGroup + (SPRITE_DEPTH_BASE - py) + obj->drawDepth;

        if (order < 0)
            entry->depth = 0;
        else
            entry->depth = order;
    }
}

BattleMap::BattleMap(u8 prio, const char *tag, u8 cfg, u32 ptr)
    : BattleBackground(prio, tag, cfg, 0, 0, (struct PaletteFader *)ptr)
{
    targetX = 0;
    cameraX = 0;
    targetY = 0;
    cameraY = 0;
}

/* Constructor of the battle's map. */
BattleMap::BattleMap(u8 prio, const char *tag, u8 cfg, s16 x, s16 y, u32 ptr)
    : BattleBackground(prio, tag, cfg, x, y, (struct PaletteFader *)ptr)
{
    targetX = 0;
    cameraX = 0;
    targetY = 0;
    cameraY = 0;
}

/* Destructor of the battle's map. */
BattleMap::~BattleMap() {}

s16 BattleMap::camera_x()
{
    return cameraX;
}

s16 BattleMap::camera_y()
{
    return cameraY;
}

void BattleMap::set_camera(s32 x, s32 y)
{
    targetX = x;
    targetY = y;
}

void BattleMap::move_camera(s32 dx, s32 dy)
{
    targetX += dx;
    targetY += dy;
}

/* Puts a sprite at a point of the battle, behind what is further down. */
void BattleMap::place_sprite(struct Sprite *sprite, u32 x, u32 y, u32 z, u32 unused)
{
    s32 relY = y - z;

    sprite->x = x - cameraX;
    sprite->y = relY - cameraY;
    sprite->depth = SPRITE_DEPTH_BASE - y;
}

/* Puts a sprite at a point of the map, with a depth of its own. */
void BattleMap::place_sprite_flat(struct Sprite *sprite, s32 x, s32 y, s32 z)
{
    sprite->x = x - cameraX;
    sprite->y = y - cameraY;
    sprite->depth = z + SPRITE_DEPTH_BASE;
}

void BattleMap::world_to_screen(s32 *x, s32 *y, s32 *z, u32 hide)
{
    s32 screenX = *x;
    s32 mapY = *y;
    s32 screenY = mapY - *z;

    screenX -= cameraX;
    *x = screenX;
    screenY -= cameraY;
    *y = screenY;
    *z = SPRITE_DEPTH_BASE - mapY;
}

void BattleMap::point_to_screen(s32 *x, s32 *y, s32 *z, u32 e)
{
    *x -= cameraX;
    *y -= cameraY;
    *z += SPRITE_DEPTH_BASE;
}

void BattleMap::screen_to_map(s32 *x, s32 *y)
{
    *x += cameraX;
    *y += cameraY;
}
