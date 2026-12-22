#ifndef GUARD_SYSTEM_LINK_WINDOW_H
#define GUARD_SYSTEM_LINK_WINDOW_H

#include "global.h"
#include "struct/canvas.h"
#include "struct/task.h"

struct MovingSprite;
struct ScreenTimer;
struct SplinePath;
struct Swing;

/* FadeTask.mode */
enum FadeMode
{
    FADE_FROM_BLACK,
    FADE_TO_BLACK,
    FADE_FROM_WHITE,
    FADE_TO_WHITE
};

/* A fade of the whole screen to or from black or white */
struct FadeTask
{
    struct Task task;
    u16 duration;
    u16 counter;
    u8 mode; /* enum FadeMode */
};

void field_start(u32 fromSave);
void session_free(void);
void session_alloc(u32 unused);
void session_restart(void);
void start_logo_or_format(void);
void key_sound_update(void);
void key_sound_set_mask(u32 mask);
struct MovingSprite *moving_sprite_create(struct MovingSprite *obj, u8 kind, const u8 *tag, u16 y,
                                          u16 tileOffset, u8 colour, u8 priority);
u8 spline_path_step(struct SplinePath *obj, s32 *out_x, s32 *out_y);
void quat_normalize(s32 *v);
void swing_rotate(struct Swing *v, u8 angle, s32 *outX, s32 *outY, s32 *outZ);
void vec3_normalize(s32 *vec);
void swing_init(struct Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX,
                u16 scaleY, u16 scaleZ);
void quat_mul_vec(s32 *q, s32 vx, s32 vy, s32 vz);
void quat_mul(s32 *q, s32 *p);
u32 *quat_set(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3);
void quat_clear(u32 *rec);
void spline_path_start(struct SplinePath *path, const void *points, u16 count, s16 speed);
void *spline_path_clear(struct SplinePath *path);
void moving_sprite_update(struct MovingSprite *sprite);
void fade_task_set_blend(struct FadeTask *fade, s32 mode, s32 elapsed, s32 total);
void fade_task_update(struct FadeTask *obj);
void fade_task_destroy(struct FadeTask *fade, u32 prio);
struct FadeTask *fade_task_create(struct FadeTask *fade, u8 prio, const u8 *tag, u32 mode, u16 duration);
void moving_sprite_destroy(struct MovingSprite *sprite, u32 kind);
void screen_timer_update(struct ScreenTimer *timer);
void screen_timer_show_at(struct ScreenTimer *timer, u8 pos);
void screen_timer_set_time(struct ScreenTimer *timer, s8 minutes, s8 seconds, s8 frames);
void screen_timer_set_gfx(struct ScreenTimer *timer, u16 firstTile, u8 palette);
void screen_timer_destroy(struct ScreenTimer *timer, u32 prio);
struct ScreenTimer *screen_timer_create(struct ScreenTimer *timer, u8 prio, const u8 *tag);
void screen_timer_close(void);
void screen_timer_open(u32 prio);
struct Canvas *canvas_init(struct Canvas *canvas, u16 tilesVram, u16 mapVram, u8 palette);

#endif /* GUARD_SYSTEM_LINK_WINDOW_H */
