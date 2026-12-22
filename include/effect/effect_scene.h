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

/* Effect scene: the scrolling tile ring with its ground lookups, the effect scene setup, and the drop,
 * banner and sliding-sprite effects. */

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
    struct Task *frameTask; /* runs update_objects_frame */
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

extern const struct TaskClass gClassE980;
extern const struct TaskDesc gFrameUpdateClass;
extern const struct EffectChildClass gClassE9e8;
extern const struct EffectChildClass gClassE9a0; /* stops at the ground */
extern const struct EffectStateClass gEffectStateClass;
extern const struct EffectStateClass gUnknownEffectStateTable;
extern const struct EffectStateClass gClassEa60; /* base class of the two above */
extern const struct ObjListOwnerClass gClassEa78;

void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                     s32 vramDest, struct Surface *surfaces);
void obj_fill_tilemap32(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                        struct Surface *surfaces);
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y);
struct Surface classify_tile_code(void *obj, u16 tile, s32 row);
struct Surface obj_classify_row(struct TileRing *obj, u32 col);
s16 view_coord(struct TileRing *obj, s32 pos);
s16 scan_special_run(struct TileRing *obj, s32 xpos, s32 ypos);
s32 tile_step_by_mode(struct TileRing *obj, s32 pos);
s32 view_angle(struct TileRing *obj, s32 x, s32 y);
void obj_build_tile_table(struct TileRing *obj);
struct Surface scan_classify_rows_down(struct TileRing *obj, u32 x, u32 y);
struct Surface scan_classify_rows_up(struct TileRing *obj, u32 x, u32 y);
struct Surface tile_col_entry(struct TileRing *obj, u32 x);
void dma3_copy_tilemap(struct TileRing *obj);
void obj_free_tile_bufs(struct TileRing *obj);
void obj_free_tiles(struct TileRing *obj, u32 flags);
struct TileRing *obj_clear_tile_ptrs(struct TileRing *obj);
void obj_task_update(struct EffectScene *scene);
void update_objects_frame(void);
void effect_release_cls980(struct EffectScene *scene, u32 flags);
struct EffectScene *effect_ctor_cls980(struct EffectScene *scene, u8 prio, const u8 *tag);
void init_bg_gfx(struct EffectScene *scene);
u32 pos_in_view_box(struct EffectScene *scene, struct EffectChild *child);
struct Task *obj_add_task(struct Task *task, u8 prio, const u8 *tag);
void obj_step_clamped(struct EffectChild *child);
void stub_nop_08161ff8(void);
struct EffectChild *obj_init_ex(struct EffectChild *child, const struct EffectChildInit *init,
                                struct TileRing *ground, s32 gravity);
void obj_effect_child_method(struct EffectChild *child);
void obj_advance_pos(struct EffectChild *child);
void obj_set_pos_pair(struct EffectChild *child, struct Vec2 *pos);
void obj_sprite_pos_rel_cam(struct EffectChild *child, struct Vec2 *camera);
void sprites_obj_refresh_sprite(struct EffectChild *child, u32 show);
void obj_release_child_131c(struct EffectChild *child);
void obj_create_child(struct EffectChild *child, u32 withSize);
s32 stub_return_zero_08162174(void);
void obj_release_both(struct EffectChild *child, u32 flags);
struct EffectChild *effect_sub_init_cls9e8(struct EffectChild *child, const struct EffectChildInit *init,
                                           s32 gravity);
s32 effect_step(struct EffectState *state, struct EffectScene *scene);
void obj_set_class_ea60(struct EffectState *state, u32 flags);
struct EffectState *obj_init_class_ea30(struct EffectState *state);
void stub_nop_081623c4(void);
void obj_set_class_ea60_b(struct EffectState *state, u32 flags);
void obj_init_class_ea48(struct EffectState *state);
s32 stub_return_zero_081623f8(void);
void obj_set_class_ea60_c(struct EffectState *state, u32 flags);
void obj_init_class_ea60(struct EffectState *state);
void effect_dma_callback(void);
void obj_set_class_ea78(struct ObjListOwner *owner, u32 flags);
struct ObjListOwner *init_cls_ea78(struct ObjListOwner *owner);
void stub_nop_081624b0(void);
void obj_set_class_ea88(struct BaseObj *obj, u32 flags);
void obj_set_class_ea88_keep(struct BaseObj *obj);

#endif /* GUARD_EFFECT_EFFECT_SCENE_H */
