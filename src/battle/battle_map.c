/* agbcc: -fno-builtin */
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
    u32 target = *(u32 *)&obj->targetX;

    if (target != *(u32 *)&obj->cameraX)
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
    px = obj->baseX / 0x100;
    py = obj->baseY / 0x100;
    pz = obj->baseZ / 0x100;
    screenY = py - pz;
    entry->x = px - camera->cameraX;
    entry->y = screenY - camera->cameraY;
    if (!obj->flags.bits.ownDepth)
    {
        base = 0x1F0;
        order = obj->drawGroup + base - py + (s8)obj->drawDepth;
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
    *z += 0x1F0;
}

void battle_map_world_to_screen(struct BattleMap *camera, s32 *a, s32 *b, s32 *d, u32 hide)
{
    s32 x = *a;
    s32 oldY = *b;
    s32 y = oldY - *d;

    x -= camera->cameraX;
    *a = x;
    y -= camera->cameraY;
    *b = y;
    *d = 0x1F0 - oldY;
}

/* Puts a sprite at a point of the map, with a depth of its own. */
void battle_map_place_sprite_flat(struct BattleMap *camera, u16 *entry, s32 x, s32 y, s32 z)
{
    entry[0] = x - camera->cameraX;
    entry[1] = y - camera->cameraY;
    entry[7] = z + 0x1F0;
}

/* Puts a sprite at a point of the battle, behind what is further down. */
void battle_map_place_sprite(struct BattleMap *camera, u16 *entry, u32 x, u32 y, u32 z, u32 f)
{
    s32 relY = y - z;

    entry[0] = x - camera->cameraX;
    entry[1] = relY - camera->cameraY;
    entry[7] = 0x1F0 - y;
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
void battle_map_destroy(struct BattleMap *obj, u32 kind)
{
    obj->task.vtable = gBattleMapClass;
    battle_bg_destroy(obj, kind);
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
