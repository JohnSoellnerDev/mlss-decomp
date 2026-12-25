#ifndef GUARD_MINIGAME_TILE_RING_TEST_H
#define GUARD_MINIGAME_TILE_RING_TEST_H

#include "global.h"

struct BaseObj;
struct ObjListOwner;
struct ObjListOwnerClass;
struct RingTest;
struct RingTestObj;
struct RingTestObjClass;
struct RingTestState;
struct RingTestStateClass;
struct Task;
struct TaskClass;
struct TaskDesc;
struct TileRing;
struct Vec2;

/* Where the object starts and what it shows */
struct RingTestObjInit
{
    s16 x; /* px */
    s16 y;
    s16 unused;
    s16 spriteId;
    s8 anim;
    u8 filler9[3];
};

extern const struct TaskClass gRingTestClass;
extern const struct TaskDesc gRingTestDrawTaskClass;
extern const struct RingTestObjClass gRingTestObjClass;
extern const struct RingTestObjClass gRingTestGroundObjClass; /* stops at the ground */
extern const struct RingTestStateClass gRingTestStateClass;
extern const struct RingTestStateClass gRingTestIdleStateClass;
extern const struct RingTestStateClass gRingTestStateBaseClass; /* base class of the two above */
extern const struct ObjListOwnerClass gObjListOwnerClass;

void ring_test_update(struct RingTest *scene);
void ring_test_draw_task_update(void);
void ring_test_destroy(struct RingTest *scene, u32 flags);
struct RingTest *ring_test_init(struct RingTest *scene, u8 prio, const u8 *tag);
void ring_test_load_bg(struct RingTest *scene);
bool ring_test_obj_in_view(struct RingTest *scene, struct RingTestObj *child);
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

#endif /* GUARD_MINIGAME_TILE_RING_TEST_H */
