#ifndef GUARD_MINIGAME_OLD_CART_OBJECTS_H
#define GUARD_MINIGAME_OLD_CART_OBJECTS_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

struct TileRing;
struct Vec2;

u32 old_cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                         u8 msg);
u32 old_cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);

struct CartObj *old_cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 old_cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity,
                                  struct Vec2 *scroll, u8 msg);
struct CartObj *old_cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 old_cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused,
                                  u8 msg);

u32 old_cart_ground_bat_update(struct CartObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll,
                               u8 msg);
u32 old_cart_homing_bat_update(struct CartObj *obj, u32 unused, u16 gravity, s32 *scrollX, u8 msg);
u32 old_cart_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg);
u32 old_cart_late_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3,
                                 u8 msg);

struct CartObj *old_cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
u32 old_cart_boo_update(struct CartObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll,
                        u8 msg);
struct CartObj *old_cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
u32 old_cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg);

u32 old_cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
u32 old_cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);

/* The swing of a walker or a flyer that hangs, and how far it is off its path as it flies */
#define MOVER_SWING(obj)                                                                             \
    {                                                                                                \
        (obj)->u.mover.phase += 4;                                                                   \
        cart_obj_get_sprite(obj)->rotation = (gCosineTable[(obj)->u.mover.phase & 0xFF] / 512) << 8; \
    }

#define MOVER_BOB(obj) (COSINE((obj)->u.mover.phase) >> 1)

/* Draws the second sprite of an object at the same priorities as its first one. */
#define COPY_PRIORITIES(obj, second)                       \
    {                                                      \
        struct Sprite *sprite;                             \
                                                           \
        sprite = cart_obj_get_sprite(obj);                 \
        (second)->priority.prio0 = sprite->priority.prio0; \
        sprite = cart_obj_get_sprite(obj);                 \
        (second)->priority.prio1 = sprite->priority.prio1; \
        sprite = cart_obj_get_sprite(obj);                 \
        (second)->priority.prio2 = sprite->priority.prio2; \
        sprite = cart_obj_get_sprite(obj);                 \
        (second)->priority.prio3 = sprite->priority.prio3; \
    }

#endif /* GUARD_MINIGAME_OLD_CART_OBJECTS_H */
