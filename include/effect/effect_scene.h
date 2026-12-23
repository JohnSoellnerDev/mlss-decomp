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

/* The tile ring (a scrolling background with its ground), and an unused test of it with one falling object.
 * The banners are in banner_effects.h. */

struct RingTest;
struct RingTestState;
struct RingTestObj;

struct RingTestStateClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct RingTestState *self, u32 flags);
    OBJ_METHOD(s32, step, struct RingTestState *self,
               struct RingTest *scene); /* nonzero: the scene is over */
};

/* What the test does each frame. */
struct RingTestState
{
    s32 state;
    const struct RingTestStateClass *klass;
};

struct RingTestObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct RingTestObj *self, u32 flags);
    OBJ_METHOD(void, update, struct RingTestObj *self, struct Vec2 *camera);
    OBJ_METHOD(void, createSprite, struct RingTestObj *self, u32 withSize);
    OBJ_METHOD(void, removeSprite, struct RingTestObj *self);
    OBJ_METHOD(void, refreshSprite, struct RingTestObj *self, u32 show);
    OBJ_METHOD(void, placeSprite, struct RingTestObj *self, struct Vec2 *camera);
    OBJ_METHOD(void, moveBySpeed, struct RingTestObj *self);
    OBJ_METHOD(void, updateSpeed, struct RingTestObj *self);
};

/* Where the object starts and what it shows */
struct RingTestObjInit
{
    s16 x; /* px */
    s16 y;
    s16 unused;
    s16 spriteId;
    s8 record;
    u8 filler9[3];
};

/* An object that falls onto the ground of BG1. Positions are 24.8. */
struct RingTestObj
{
    struct RingTestObjInit init;
    struct Sprite *sprite;
    s32 gravity;
    struct Vec2 pos;
    struct Vec2 prev; /* the position one frame ago */
    s32 speedX;
    s32 speedY;
    const struct RingTestObjClass *klass;
    struct TileRing *ground;
};

/* The test: a task with two scrolling backgrounds and one object */
struct RingTest
{
    struct Task task;
    struct Task *frameTask; /* runs ring_test_draw_task_update */
    struct RingTestState *state;
    struct Vec2 camera;     /* 24.8 fixed point */
    struct TileRing *tilesA; /* BG1 */
    struct TileRing *tilesB; /* BG3 */
    u8 filler34[8];
    struct RingTestObj *child;
    u32 unused;
    u32 unused2;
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

extern const struct TaskClass gRingTestClass;
extern const struct TaskDesc gRingTestDrawTaskClass;
extern const struct RingTestObjClass gRingTestObjClass;
extern const struct RingTestObjClass gRingTestGroundObjClass; /* stops at the ground */
extern const struct RingTestStateClass gRingTestStateClass;
extern const struct RingTestStateClass gRingTestIdleStateClass;
extern const struct RingTestStateClass gRingTestStateBaseClass; /* base class of the two above */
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
void ring_test_update(struct RingTest *scene);
void ring_test_draw_task_update(void);
void ring_test_destroy(struct RingTest *scene, u32 flags);
struct RingTest *ring_test_init(struct RingTest *scene, u8 prio, const u8 *tag);
void ring_test_load_bg(struct RingTest *scene);
u32 ring_test_obj_in_view(struct RingTest *scene, struct RingTestObj *child);
struct Task *ring_test_draw_task_init(struct Task *task, u8 prio, const u8 *tag);
void ring_test_ground_obj_move(struct RingTestObj *child);
void ring_test_ground_obj_update(void);
struct RingTestObj *ring_test_ground_obj_init(struct RingTestObj *child, const struct RingTestObjInit *init,
                                              struct TileRing *ground, s32 gravity);
void ring_test_obj_update_speed(struct RingTestObj *child);
void ring_test_obj_move(struct RingTestObj *child);
void ring_test_obj_set_pos(struct RingTestObj *child, struct Vec2 *pos);
void ring_test_obj_place_sprite(struct RingTestObj *child, struct Vec2 *camera);
void ring_test_obj_refresh_sprite(struct RingTestObj *child, u32 show);
void ring_test_obj_remove_sprite(struct RingTestObj *child);
void ring_test_obj_create_sprite(struct RingTestObj *child, u32 withSize);
s32 ring_test_obj_update(void);
void ring_test_obj_destroy(struct RingTestObj *child, u32 flags);
struct RingTestObj *ring_test_obj_init(struct RingTestObj *child, const struct RingTestObjInit *init,
                                       s32 gravity);
s32 ring_test_state_step(struct RingTestState *state, struct RingTest *scene);
void ring_test_state_destroy(struct RingTestState *state, u32 flags);
struct RingTestState *ring_test_state_init(struct RingTestState *state);
void ring_test_idle_state_step(void);
void ring_test_idle_state_destroy(struct RingTestState *state, u32 flags);
void ring_test_idle_state_init(struct RingTestState *state);
s32 ring_test_state_base_step(void);
void ring_test_state_base_destroy(struct RingTestState *state, u32 flags);
void ring_test_state_base_init(struct RingTestState *state);
void ring_test_copy_tilemaps(void);
void obj_list_owner_destroy(struct ObjListOwner *owner, u32 flags);
struct ObjListOwner *obj_list_owner_init(struct ObjListOwner *owner);
void base_obj_nop(void);
void base_obj_destroy(struct BaseObj *obj, u32 flags);
void base_obj_init(struct BaseObj *obj);

#endif /* GUARD_EFFECT_EFFECT_SCENE_H */
