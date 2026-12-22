#ifndef GUARD_EFFECT_EFFECT_SCENE_H
#define GUARD_EFFECT_EFFECT_SCENE_H

#include "global.h"
#include "struct/obj_list.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "struct/vtable.h"

struct Sprite;
struct Surface;
struct TileRing;

/* The tile ring (a scrolling background with its ground), and the effect scene: an unused demo of it with
 * one falling object. The banners are in banner_effects.h. */

struct EffectScene;
struct EffectState;
struct EffectChild;

struct EffectStateClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct EffectState *self, u32 flags);
    OBJ_METHOD(s32, step, struct EffectState *self,
               struct EffectScene *scene); /* nonzero: the scene is over */
};

/* What the effect scene does each frame. */
struct EffectState
{
    s32 state;
    const struct EffectStateClass *klass;
};

struct EffectChildClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct EffectChild *self, u32 flags);
    OBJ_METHOD(void, update, struct EffectChild *self, struct Vec2 *camera);
    OBJ_METHOD(void, createSprite, struct EffectChild *self, u32 withSize);
    OBJ_METHOD(void, removeSprite, struct EffectChild *self);
    OBJ_METHOD(void, refreshSprite, struct EffectChild *self, u32 show);
    OBJ_METHOD(void, placeSprite, struct EffectChild *self, struct Vec2 *camera);
    OBJ_METHOD(void, moveBySpeed, struct EffectChild *self);
    OBJ_METHOD(void, updateSpeed, struct EffectChild *self);
};

/* Where an effect child starts and what it shows */
struct EffectChildInit
{
    s16 x; /* px */
    s16 y;
    s16 unk4;
    s16 spriteId;
    s8 record;
    u8 filler9[3];
};

/* An object of the effect scene: a sprite that falls onto the ground of BG1. Positions are 24.8 fixed
 * point. */
struct EffectChild
{
    struct EffectChildInit init;
    struct Sprite *sprite;
    s32 gravity;
    struct Vec2 pos;
    struct Vec2 prev; /* the position one frame ago */
    s32 speedX;
    s32 speedY;
    const struct EffectChildClass *klass;
    struct TileRing *ground;
};

/* The effect scene: a task with a scrolling background and one child. */
struct EffectScene
{
    struct Task task;
    struct Task *frameTask; /* runs object_pass_task_update */
    struct EffectState *state;
    struct Vec2 camera;     /* 24.8 fixed point */
    struct TileRing *tilesA; /* BG1 */
    struct TileRing *tilesB; /* BG3 */
    u8 filler34[8];
    struct EffectChild *child;
    u32 unk40;
    u32 unk44;
};

struct ObjListOwner;

struct ObjListOwnerClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct ObjListOwner *self, u32 flags);
};

/* An object that owns an object list. */
struct ObjListOwner
{
    struct ObjList *list;
    const struct ObjListOwnerClass *klass;
};

extern const struct TaskClass gEffectSceneClass;
extern const struct TaskDesc gObjectPassTaskClass;
extern const struct EffectChildClass gEffectChildClass;
extern const struct EffectChildClass gEffectGroundChildClass; /* stops at the ground */
extern const struct EffectStateClass gEffectStateClass;
extern const struct EffectStateClass gEffectIdleStateClass;
extern const struct EffectStateClass gEffectStateBaseClass; /* base class of the two above */
extern const struct ObjListOwnerClass gObjListOwnerClass;

void tile_ring_init_packed(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                           s32 vramDest, struct Surface *surfaces);
void tile_ring_init(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                    struct Surface *surfaces);
void tile_ring_scroll(struct TileRing *ring, u32 x, u32 y);
struct Surface tile_ring_tile_surface(void *unused, u16 tile, s32 row);
struct Surface tile_ring_scan_column(struct TileRing *ring, u32 col);
s16 tile_ring_ground_y(struct TileRing *ring, s32 pos);
s16 tile_ring_ground_y_below(struct TileRing *ring, s32 xpos, s32 ypos);
s32 tile_ring_slope_step(struct TileRing *ring, s32 pos);
s32 tile_ring_ground_angle(struct TileRing *ring, s32 x, s32 y);
void tile_ring_scan_surfaces(struct TileRing *ring);
struct Surface tile_ring_surface_above(struct TileRing *ring, u32 x, u32 y);
struct Surface tile_ring_surface_below(struct TileRing *ring, u32 x, u32 y);
struct Surface tile_ring_column_surface(struct TileRing *ring, u32 x);
void tile_ring_copy_to_vram(struct TileRing *ring);
void tile_ring_free_buffers(struct TileRing *ring);
void tile_ring_destroy(struct TileRing *ring, u32 flags);
struct TileRing *tile_ring_clear_buffers(struct TileRing *ring);
void effect_scene_update(struct EffectScene *scene);
void object_pass_task_update(void);
void effect_scene_destroy(struct EffectScene *scene, u32 flags);
struct EffectScene *effect_scene_init(struct EffectScene *scene, u8 prio, const u8 *tag);
void effect_scene_load_bg(struct EffectScene *scene);
u32 effect_child_in_view(struct EffectScene *scene, struct EffectChild *child);
struct Task *object_pass_task_init(struct Task *task, u8 prio, const u8 *tag);
void effect_ground_child_move(struct EffectChild *child);
void effect_ground_child_update(void);
struct EffectChild *effect_ground_child_init(struct EffectChild *child, const struct EffectChildInit *init,
                                             struct TileRing *ground, s32 gravity);
void effect_child_update_speed(struct EffectChild *child);
void effect_child_move(struct EffectChild *child);
void effect_child_set_pos(struct EffectChild *child, struct Vec2 *pos);
void effect_child_place_sprite(struct EffectChild *child, struct Vec2 *camera);
void effect_child_refresh_sprite(struct EffectChild *child, u32 show);
void effect_child_remove_sprite(struct EffectChild *child);
void effect_child_create_sprite(struct EffectChild *child, u32 withSize);
s32 effect_child_update(void);
void effect_child_destroy(struct EffectChild *child, u32 flags);
struct EffectChild *effect_child_init(struct EffectChild *child, const struct EffectChildInit *init,
                                      s32 gravity);
s32 effect_state_step(struct EffectState *state, struct EffectScene *scene);
void effect_state_destroy(struct EffectState *state, u32 flags);
struct EffectState *effect_state_init(struct EffectState *state);
void effect_idle_state_step(void);
void effect_idle_state_destroy(struct EffectState *state, u32 flags);
void effect_idle_state_init(struct EffectState *state);
s32 effect_state_base_step(void);
void effect_state_base_destroy(struct EffectState *state, u32 flags);
void effect_state_base_init(struct EffectState *state);
void effect_scene_copy_tilemaps(void);
void obj_list_owner_destroy(struct ObjListOwner *owner, u32 flags);
struct ObjListOwner *obj_list_owner_init(struct ObjListOwner *owner);
void base_obj_nop(void);
void base_obj_destroy(struct BaseObj *obj, u32 flags);
void base_obj_init(struct BaseObj *obj);

#endif /* GUARD_EFFECT_EFFECT_SCENE_H */
