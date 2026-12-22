#ifndef GUARD_SYSTEM_LINK_WINDOW_H
#define GUARD_SYSTEM_LINK_WINDOW_H

#include "global.h"

struct AnimFrameRec;
struct AnimGfx;
struct AnimTask;
struct AnimTick;
struct SplinePath;
struct TimerObj;

/* Link window scene with its session buffers, link key checks, on-screen timer and animation tasks, and
 * the vector math in the same run. */

void link_window_open(u32 mode);
void serial_free_buffers(void);
void serial_alloc_buffers(u32 unused);
void serial_realloc_buffers(void);
void start_scene_or_textbox(void);
void update_link_slot(void);
void set_link_slot_mask(u32 mask);
struct AnimFrameRec *init_vt_08cdd758(struct AnimFrameRec *obj, u8 kind, u8 *data, u16 arg4, u16 index,
                                      u8 pal, u8 arg7);
/* Moves a spline path on by its speed and writes the current position; returns 1 while the path runs on. */
u8 poll_spline_path(struct SplinePath *obj, s32 *out_x, s32 *out_y);
void vec4_normalize(s32 *v);
void rotate_vec(s32 *v, u32 angle, s32 *outX, s32 *outY, s32 *outZ);
void vec3_normalize_0801B540(s32 *vec);
void store_record(u32 *rec, u32 dx, u32 dy, u32 dz, u32 skipX, u32 skipY, u32 skipZ, u16 scaleX, u16 scaleY,
                  u16 scaleZ);
void quat_mul_pure_fixed(s32 *q, s32 vx, s32 vy, s32 vz);
void quat_mul_fixed(s32 *q, s32 *p);
u32 *record4_set(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3);
void record4_zero(u32 *rec);
void init_anim_record(struct SplinePath *path, const void *points, u16 count, s16 speed);
void *clear_anim_record(struct SplinePath *path);
void anim_push_frame(struct AnimFrameRec *rec);
void set_blend_shadow(u32 unused, s32 mode, u32 elapsed, u32 total);
void anim_tick(struct AnimTick *obj);
void anim_task_stop(struct AnimTask *obj, u32 prio);
struct AnimTask *anim_task_start(struct AnimTask *task, u32 prio, const void *anim, u32 mode, u32 duration);
void init_vt_08cdd758_remove(struct AnimTask *obj, u32 kind);
void timer_draw(struct TimerObj *timer);
void obj_set_bytes_26_27(u8 *obj, u8 value);
void timer_set_time(u8 *timer, s8 h, s8 m, s8 s);
void anim_set_gfx(struct AnimTask *timer, u16 firstTile, u8 palette);
void anim_task_free(struct AnimTask *task, u32 prio);
struct AnimTask *anim_task_create(void *obj, u32 prio, const void *data);
void anim_global_free(void);
void anim_global_create(u32 prio);
struct AnimGfx *anim_load_gfx(struct AnimGfx *obj, u16 vramOfs, u16 b, u8 c);

#endif /* GUARD_SYSTEM_LINK_WINDOW_H */
