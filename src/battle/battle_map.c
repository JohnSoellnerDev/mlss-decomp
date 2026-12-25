/* The map a battle takes place on: camera, and points of the ground on the screen. */

#include "global.h"
#include "battle/battle_bg.h"
#include "battle/battle_map.h"
#include "struct/actor.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/sprite.h"

/* Scrolls the map to where the camera is to go. */
void battle_map_scroll(struct BattleMap *obj)
{
    if (obj->targetX != obj->cameraX || obj->targetY != obj->cameraY)
    {
        s32 dx = (s16)(obj->targetX - obj->cameraX);
        s16 dy = obj->targetY - obj->cameraY;

        battle_bg_move(obj, dx, dy);
        obj->cameraX = obj->targetX;
        obj->cameraY = obj->targetY;
    }
}

/* Puts the actor's sprite where the actor is on the screen. Its depth follows from the actor's y, unless
 * the actor sets it itself. */
void battle_map_place_actor_sprite(struct BattleMap *camera, struct Actor *obj)
{
    struct Sprite *entry;
    s32 px;
    s32 py;
    s32 pz;
    s32 screenY;
    s32 order;
    s32 base;

    entry = obj->sprite;
    if (entry == NULL)
        return;

    px = TO_PIXELS(obj->baseX);
    py = TO_PIXELS(obj->baseY);
    pz = TO_PIXELS(obj->baseZ);
    screenY = py - pz;
    entry->x = px - camera->cameraX;
    entry->y = screenY - camera->cameraY;

    if (!obj->flags.ownDepth)
    {
        base = SPRITE_DEPTH_BASE;
        order = obj->drawGroup + base - py + obj->drawDepth;
        if (order < 0)
            entry->depth = 0;
        else
            entry->depth = order;
    }
}

void battle_map_screen_to_map(struct BattleMap *camera, s32 *x, s32 *y)
{
    *x += camera->cameraX;
    *y += camera->cameraY;
}

void battle_map_point_to_screen(struct BattleMap *camera, s32 *x, s32 *y, s32 *z, u32 e)
{
    *x -= camera->cameraX;
    *y -= camera->cameraY;
    *z += SPRITE_DEPTH_BASE;
}

void battle_map_world_to_screen(struct BattleMap *camera, s32 *x, s32 *y, s32 *z, u32 hide)
{
    s32 screenX = *x;
    s32 mapY = *y;
    s32 screenY = mapY - *z;

    screenX -= camera->cameraX;
    *x = screenX;
    screenY -= camera->cameraY;
    *y = screenY;
    *z = SPRITE_DEPTH_BASE - mapY;
}

/* Puts a sprite at a point of the map, with a depth of its own. */
void battle_map_place_sprite_flat(struct BattleMap *camera, struct Sprite *sprite, s32 x, s32 y, s32 z)
{
    sprite->x = x - camera->cameraX;
    sprite->y = y - camera->cameraY;
    sprite->depth = z + SPRITE_DEPTH_BASE;
}

/* Puts a sprite at a point of the battle, behind what is further down. */
void battle_map_place_sprite(struct BattleMap *camera, struct Sprite *sprite, u32 x, u32 y, u32 z, u32 unused)
{
    s32 relY = y - z;

    sprite->x = x - camera->cameraX;
    sprite->y = relY - camera->cameraY;
    sprite->depth = SPRITE_DEPTH_BASE - y;
}

void battle_map_move_camera(struct BattleMap *obj, s32 dx, s32 dy)
{
    obj->targetX += dx;
    obj->targetY += dy;
}

void battle_map_set_camera(struct BattleMap *obj, s32 x, s32 y)
{
    obj->targetX = x;
    obj->targetY = y;
}

s16 battle_map_camera_y(struct BattleMap *obj)
{
    return obj->cameraY;
}

s16 battle_map_camera_x(struct BattleMap *obj)
{
    return obj->cameraX;
}

/* Destructor of the battle's map. */
void battle_map_destroy(struct BattleMap *obj, u32 flags)
{
    obj->task.vtable = gBattleMapClass;
    battle_bg_destroy(obj, flags);
}

static inline struct BattleMap *battle_map_setup(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, s16 x,
                                                 s16 y, u32 ptr)
{
    battle_bg_init(obj, prio, tag, cfg, x, y, (void *)ptr);
    obj->task.vtable = gBattleMapClass;
    obj->targetX = 0;
    obj->cameraX = 0;
    obj->targetY = 0;
    obj->cameraY = 0;

    return obj;
}

/* Constructor of the battle's map. */
struct BattleMap *battle_map_init(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, s16 x, s16 y,
                                  u32 ptr)
{
    return battle_map_setup(obj, prio, tag, cfg, x, y, ptr);
}

struct BattleMap *battle_map_init_at_origin(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, u32 ptr)
{
    return battle_map_setup(obj, prio, tag, cfg, 0, 0, ptr);
}
