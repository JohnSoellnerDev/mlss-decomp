#ifndef GUARD_MINIGAME_TILE_RING_H
#define GUARD_MINIGAME_TILE_RING_H

#include "global.h"
#include "minigame/tile_ring_test.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"

extern void (*gRamDecompressRoutine)(const void *src, void *dst);

struct RingTestObjClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct RingTestObj *self, u32 flags);
    OBJ_METHOD(void, update, struct RingTestObj *self, struct Vec2 *camera);
    OBJ_METHOD(void, createSprite, struct RingTestObj *self, u32 withSize);
    OBJ_METHOD(void, removeSprite, struct RingTestObj *self);
    OBJ_METHOD(void, refreshSprite, struct RingTestObj *self, u32 show);
    OBJ_METHOD(void, placeSprite, struct RingTestObj *self, struct Vec2 *camera);
    OBJ_METHOD(void, moveBySpeed, struct RingTestObj *self);
    OBJ_METHOD(void, updateSpeed, struct RingTestObj *self);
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

/* What the test does each frame. */
struct RingTestState
{
    s32 state;
    const struct RingTestStateClass *klass;
};

/* The test: a task with two scrolling backgrounds and one object */
struct RingTest
{
    struct Task task;
    struct Task *frameTask; /* runs ring_test_draw_task_update */
    struct RingTestState *state;

    struct Vec2 camera;      /* 24.8 fixed point */
    struct TileRing *tilesA; /* BG1 */
    struct TileRing *tilesB; /* BG3 */
    u8 filler34[8];

    struct RingTestObj *child;
    u32 unused;
    u32 unused2;
};

struct RingTestStateClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct RingTestState *self, u32 flags);
    OBJ_METHOD(s32, step, struct RingTestState *self,
               struct RingTest *scene); /* nonzero: the scene is over */
};

/* An object that owns an object list. */
struct ObjListOwner
{
    struct ObjList *list;
    const struct ObjListOwnerClass *klass;
};

struct ObjListOwnerClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct ObjListOwner *self, u32 flags);
};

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

#endif /* GUARD_MINIGAME_TILE_RING_H */
