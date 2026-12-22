#ifndef GUARD_SYSTEM_LINK_WINDOW_H
#define GUARD_SYSTEM_LINK_WINDOW_H

#include "global.h"
#include "struct/task.h"

struct MovingSprite;
struct ScreenTimer;
struct SplinePath;
struct Swing;

/* A fade of the whole screen to or from black or white (anim_task_start) */
struct ScreenFade
{
    struct Task task;
    u16 duration;
    u16 counter;
    u8 mode; /* 0 from black, 1 to black, 2 from white, 3 to white */
};

/* A picture loaded for the link cable (canvas_init) */
struct AnimGfx
{
    u8 *gfx;      /* 0xA000 bytes */
    u8 *gfxHalf;  /* gfx + 0x5000, copied to VRAM at vramOfs */
    void *buf8;   /* 0x280 bytes */
    u16 vramOfs;
    u16 unkE;
    u8 unk10;
    void *tableA; /* RAM copy of canvas_tiles_routine .. gRamRoutinesRomEnd */
    void *tableB; /* RAM copy of clear_spans_routine .. canvas_tiles_routine */
};

/* Link window scene with its session buffers, link key checks, on-screen timer and animation tasks, and
 * the vector math in the same run. */

void link_window_open(u32 mode);
void serial_free_buffers(void);
void serial_alloc_buffers(u32 unused);
void serial_realloc_buffers(void);
void start_scene_or_textbox(void);
void update_link_slot(void);
void set_link_slot_mask(u32 mask);
struct MovingSprite *init_vt_08cdd758(struct MovingSprite *obj, u8 kind, const u8 *tag, u16 arg4, u16 index,
                                      u8 pal, u8 arg7);
/* Moves a spline path on by its speed and writes the current position; returns 1 while the path runs on. */
u8 poll_spline_path(struct SplinePath *obj, s32 *out_x, s32 *out_y);
void vec4_normalize(s32 *v);
void rotate_vec(struct Swing *v, u8 angle, s32 *outX, s32 *outY, s32 *outZ);
void vec3_normalize_0801B540(s32 *vec);
void store_record(struct Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX,
                  u16 scaleY, u16 scaleZ);
void quat_mul_pure_fixed(s32 *q, s32 vx, s32 vy, s32 vz);
void quat_mul_fixed(s32 *q, s32 *p);
u32 *record4_set(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3);
void record4_zero(u32 *rec);
void init_anim_record(struct SplinePath *path, const void *points, u16 count, s16 speed);
void *clear_anim_record(struct SplinePath *path);
void anim_push_frame(struct MovingSprite *sprite);
void set_blend_shadow(u32 unused, s32 mode, u32 elapsed, u32 total);
void anim_tick(struct ScreenFade *obj);
void anim_task_stop(struct ScreenFade *fade, u32 prio);
struct ScreenFade *anim_task_start(struct ScreenFade *fade, u32 prio, const u8 *tag, u32 mode, u32 duration);
void init_vt_08cdd758_remove(struct MovingSprite *sprite, u32 kind);
void timer_draw(struct ScreenTimer *timer);
void obj_set_bytes_26_27(struct ScreenTimer *timer, u8 value);
void timer_set_time(struct ScreenTimer *timer, s8 minutes, s8 seconds, s8 frames);
void anim_set_gfx(struct ScreenTimer *timer, u16 firstTile, u8 palette);
void anim_task_free(struct ScreenTimer *timer, u32 prio);
struct ScreenTimer *anim_task_create(struct ScreenTimer *timer, u8 prio, const u8 *tag);
void anim_global_free(void);
void anim_global_create(u32 prio);
struct AnimGfx *canvas_init(struct AnimGfx *obj, u16 vramOfs, u16 b, u8 c);

#endif /* GUARD_SYSTEM_LINK_WINDOW_H */
