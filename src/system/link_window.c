/* The start of the field and of the first scene, then small helpers of the game: spline paths, quaternions,
   fades, the on-screen timer and the canvas. */

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/screen_timer.h"
#include "struct/spline_path.h"
#include "system/ram_routines.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "text/window.h"
#include "scene/scene_obj.h"
#include "scene/scene_overlay.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite_parts.h"
#include "struct/text_obj.h"
#include "system/save_slots.h"
#include "struct/save_file.h"
#include "struct/task.h"

/* A sprite that moves to the right by a pixel a frame. Not used. */
struct MovingSprite
{
    struct Task task;
    u8 x;
    u8 y;
    u16 tile;
    u8 palette;
    u8 priority;
};

extern const u8 gFadeTaskClass[];
extern const u8 gMovingSpriteClass[];
extern const u8 gScreenTimerClass[];
extern const u8 gHeapTagFieldStart[];
extern const u8 gMovingSpriteGlyph[];
extern const u8 gHeapTagMovingSprite[];
extern const u8 gHeapTagFormatScreen[];
extern const u8 gHeapTagLogoScene[];

extern const u8 gScreenTimerGlyphs[];
extern const u8 gHeapTagScreenTimer[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

extern const u8 gHeapTagCanvasBitmap[];
extern const u8 gHeapTagCanvasSpans[];
extern const u8 gHeapTagCanvasTilesRoutine[];
extern const u8 gHeapTagCanvasClearRoutine[];

/* room_init, with its last two arguments written to the stack as structs of one byte */
#define ROOM_INIT(room, prio, tag, id, arg5, arg6)                                       \
    (((struct Room * (*)(struct Room *, u32, const u8 *, u32, SlotFlagArg, SlotFlagArg)) \
          room_init)(room, prio, tag, id, arg5, arg6))

#define FIRST_ROOM 0x73 /* where a new game starts */
#define SAVED_ROOM -1
#define KEYS_FORMAT (A_BUTTON | B_BUTTON | SELECT_BUTTON | R_BUTTON | L_BUTTON)

/* Starts the field: a new game in Mario and Luigi's house, a loaded one where it was saved. */
void field_start(u32 fromSave)
{
    struct Room *room = heap_new(sizeof(struct Room), 0, gHeapTagFieldStart, 0);
    s32 id = SAVED_ROOM;

    if (!fromSave)
        id = FIRST_ROOM;
    ROOM_INIT(room, 8, gHeapTagFieldStart, id, (u8)1, (u8)0);
}

/* Frees what lasts from the start of a game to its end: the variables and flags of the scripts and the
   on-screen timer. */
void session_free(void)
{
    if (gSaveSlotCtl.bits.sessionOpen)
    {
        script_reader_free();
        game_vars_free();
        screen_timer_close();
        CpuFill32(0, &gSaveSlotCtl, sizeof(gSaveSlotCtl));
        gSaveSlotCtl.bits.sessionOpen = 0;
    }
}

void session_alloc(u32 unused)
{
    if (!gSaveSlotCtl.bits.sessionOpen)
    {
        screen_timer_open(1);
        game_vars_alloc();
        script_reader_alloc();
        gSaveSlotCtl.bits.sessionOpen = 1;
    }
}

void session_restart(void)
{
    session_free();
    if (gTextCursor != NULL)
    {
        text_system_close();
    }
    session_alloc(0);
}

/* The first scene of the game: the logos, or the screen that erases all save data when L, R, A, B and SELECT
   are held. */
void start_logo_or_format(void)
{
    if (gSys.keys[0].held == KEYS_FORMAT)
    {
        struct FormatScreen *screen = heap_new(sizeof(struct FormatScreen), 0, gHeapTagFormatScreen, 0);

        format_screen_create(screen, 8, gHeapTagFormatScreen);
    }
    else
    {
        void *scene = heap_new(0x4C, 0, gHeapTagLogoScene, 0);

        logos_init(scene, 8, gHeapTagLogoScene);
    }
}

/* Plays a sound when a key of the mask is pressed. Scripts set the mask. */
void key_sound_update(void)
{
    if ((gSys.keys[0].pressed & gKeySoundMask) != 0)
    {
        play_sound(0x50, -1);
    }
}

void key_sound_set_mask(u32 mask)
{
    gKeySoundMask = mask;
}

/* Makes a glyph with two colours into a tile and shows it as a sprite that moves to the right. Not used. */
struct MovingSprite *moving_sprite_create(struct MovingSprite *obj, u8 kind, const u8 *tag, u16 y,
                                          u16 tileOffset, u8 colour, u8 priority)
{
    u8 *tile;
    u8 *out;
    const u8 *bitRow;
    u32 color;
    u8 bit;
    u32 row;
    s32 pair;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gMovingSpriteClass;
    obj->y = y;
    obj->tile = tileOffset / 0x20;
    obj->palette = colour >> 4;
    obj->priority = priority;
    color = colour & 0xF;
    tile = heap_new_array(0x20, 0, gHeapTagMovingSprite, 0);
    out = tile;
    bitRow = gMovingSpriteGlyph;
    for (row = 0; row < 8; row++, bitRow++)
    {
        bit = 0x80;
        for (pair = 0; pair < 4; pair++, out++)
        {
            if (*bitRow & bit)
                *out = color;
            else
                *out = 0;
            bit >>= 1;
            if (*bitRow & bit)
                *out |= color << 4;
            bit >>= 1;
        }
    }
    CpuFastCopy(tile, OBJ_TILES(0) + tileOffset, 0x20);
    if (tile != NULL)
    {
        heap_delete_array(tile);
    }
    return obj;
}

/* Moves a path on and writes the position, in 1/256 pixels. Each control point (the first and the last count
   for those beyond the ends) is weighted with the cubic B-spline of its distance. Returns 0 at the end. */
u8 spline_path_step(struct SplinePath *obj, s32 *out_x, s32 *out_y)
{
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 point;
    s32 dist;
    s32 weight;
    s32 near;
    s32 far;

    if (obj->points != NULL)
    {
        sumX = 0;
        sumY = 0;
        for (i = -2; i <= obj->count + 1; i++)
        {
            point = i < 0 ? 0 : i;
            if (i > obj->count - 1)
                point = obj->count - 1;
            dist = obj->pos - (i << 16);
            if (dist < 0)
            {
                dist = -dist;
            }
            if (dist <= 0xFFFF)
            {
                near = dist >> 8;
                weight = ((3 * near * near * near >> 8) - 6 * near * near + 0x40000) / 6;
            }
            else if (dist <= 0x1FFFF)
            {
                far = (dist - 0x20000) >> 8;
                weight = (-far * far * far) / 6 >> 8;
            }
            else
            {
                weight = 0;
            }
            sumX += weight * obj->points[point].x;
            sumY += weight * obj->points[point].y;
        }
        *out_x = sumX / 256;
        *out_y = sumY / 256;
        obj->pos += obj->count * obj->speed;
        if (obj->pos >= (obj->count << 16))
        {
            obj->pos = obj->count << 16;
            *out_x = obj->points[obj->count - 1].x << 8;
            *out_y = ((s16 *)obj->points)[obj->count * 2 - 1] << 8;
            obj->points = NULL;
            return 0;
        }
        return 1;
    }
    return 0;
}

/* Quaternions are x, y, z, w in 8.8 fixed point. A zero one stays as it is. */
void quat_normalize(s32 *v)
{
    s32 i;
    s32 len;

    len = SQRT(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
    if (len != 0)
    {
        for (i = 0; i < 4; i++)
            v[i] = (v[i] << 16) / len / 0x100;
    }
}

/* Turns the arm by an angle (0x100: a full turn) around the axis, as q^-1 * arm * q with the quaternion of half
   the angle. */
void swing_rotate(struct Swing *v, u8 angle, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 c;
    s32 ax;
    s32 ay;
    s32 az;
    s32 x;
    s32 y;
    s32 z;
    s32 w;
    s32 t0;
    s32 t1;
    s32 t2;

    ax = (v->axis[0] * (gSineTable[angle >> 1] / 0x40)) / 0x100;
    ay = (v->axis[1] * (gSineTable[angle >> 1] / 0x40)) / 0x100;
    az = (v->axis[2] * (gSineTable[angle >> 1] / 0x40)) / 0x100;
    c = gCosineTable[angle >> 1] / 0x40;
    x = -ax;
    y = -ay;
    z = -az;
    t0 = c * v->arm[0] + y * v->arm[2] - z * v->arm[1];
    t1 = c * v->arm[1] - x * v->arm[2] + z * v->arm[0];
    t2 = c * v->arm[2] + x * v->arm[1] - y * v->arm[0];
    w = -x * v->arm[0] - y * v->arm[1] - z * v->arm[2];
    x = (w * ax + t0 * c + t1 * az - t2 * ay) / 0x100;
    y = (w * ay - t0 * az + t1 * c + t2 * ax) / 0x100;
    z = (w * az + t0 * ay - t1 * ax + t2 * c) / 0x100;
    *outX = (x * v->scale[0]) / 0x10000;
    *outY = (y * v->scale[1]) / 0x10000;
    *outZ = (z * v->scale[2]) / 0x10000;
}

void vec3_normalize(s32 *vec)
{
    s32 i;
    s32 len;

    len = SQRT(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]);
    if (len != 0)
    {
        for (i = 0; i < 3; i++)
            vec[i] = (vec[i] << 16) / len / 0x100;
    }
}

void swing_init(struct Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX,
                u16 scaleY, u16 scaleZ)
{
    swing->arm[0] = dx;
    swing->arm[1] = dy;
    swing->arm[2] = dz;
    swing->axis[0] = axisX;
    swing->axis[1] = axisY;
    swing->axis[2] = axisZ;
    swing->scale[0] = scaleX;
    swing->scale[1] = scaleY;
    swing->scale[2] = scaleZ;
}

/* q = q * (v, 0) */
void quat_mul_vec(s32 *q, s32 vx, s32 vy, s32 vz)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];

    q[0] = (qw * vx + qy * vz - qz * vy) / 0x100;
    q[1] = (qw * vy - qx * vz + qz * vx) / 0x100;
    q[2] = (qw * vz + qx * vy - qy * vx) / 0x100;
    q[3] = (-qx * vx - qy * vy - qz * vz) / 0x100;
}

/* q = q * p */
void quat_mul(s32 *q, s32 *p)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];
    s32 px = p[0];

    q[0] = (px * qw + p[3] * qx + p[2] * qy - p[1] * qz) / 0x100;
    q[1] = (qw * p[1] - qx * p[2] + qy * p[3] + qz * px) / 0x100;
    q[2] = (qw * p[2] + qx * p[1] - qy * px + qz * p[3]) / 0x100;
    q[3] = (qw * p[3] - qx * px - qy * p[1] - qz * p[2]) / 0x100;
}

u32 *quat_set(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3)
{
    rec[0] = w0;
    rec[1] = w1;
    rec[2] = w2;
    rec[3] = w3;
    return rec;
}

void quat_clear(u32 *rec)
{
    rec[0] = 0;
    rec[1] = 0;
    rec[2] = 0;
    rec[3] = 0;
}

/* Starts one segment before the first point, where it weighs all. */
void spline_path_start(struct SplinePath *path, const void *points, u16 count, s16 speed)
{
    path->points = points;
    path->count = count;
    path->speed = speed;
    path->pos = -0x10000;
}

void *spline_path_clear(struct SplinePath *path)
{
    path->points = NULL;
    path->count = 0;
    path->speed = 0;
    path->pos = 0;
    return path;
}

void moving_sprite_update(struct MovingSprite *sprite)
{
    u16 *oam;

    sprite->x++;
    oam = gSys.oamCur;
    *oam++ = sprite->y;
    *oam++ = sprite->x;
    *oam = (sprite->palette << 12) | (sprite->priority << 10) | sprite->tile;
    oam += 2;
    gSys.oamCur = oam;
}

void fade_task_set_blend(struct FadeTask *fade, s32 mode, s32 elapsed, s32 total)
{
    switch (mode)
    {
    case FADE_FROM_BLACK:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = 0x10 - elapsed * 16 / total;
        break;
    case FADE_TO_BLACK:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        REG_BUF_BLDY = elapsed * 16 / total;
        break;
    case FADE_FROM_WHITE:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        REG_BUF_BLDY = 0x10 - elapsed * 16 / total;
        break;
    case FADE_TO_WHITE:
        REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
        REG_BUF_BLDY = elapsed * 16 / total;
        break;
    }
}

void fade_task_update(struct FadeTask *obj)
{
    obj->counter++;
    fade_task_set_blend(obj, obj->mode, obj->counter, obj->duration);
    if (obj->counter >= obj->duration && obj != NULL)
    {
        obj->task.vtable = gFadeTaskClass;
        task_remove(&obj->task, 3);
    }
}

void fade_task_destroy(struct FadeTask *fade, u32 prio)
{
    fade->task.vtable = gFadeTaskClass;
    task_remove(&fade->task, prio);
}

/* Fades the screen over a number of frames (0: at once); the task frees itself at the end. */
struct FadeTask *fade_task_create(struct FadeTask *fade, u8 prio, const u8 *tag, u32 mode, u16 duration)
{
    task_insert(&fade->task, prio, tag);
    fade->task.vtable = gFadeTaskClass;
    if (duration == 0)
    {
        fade_task_set_blend(fade, mode, 1, 1);
        copy_shadow_to_io();
        if (fade != NULL)
        {
            fade_task_destroy(fade, 3);
        }
    }
    else
    {
        fade->duration = duration;
        fade->mode = mode;
        fade->counter = 0;
    }
    return fade;
}

void moving_sprite_destroy(struct MovingSprite *sprite, u32 kind)
{
    sprite->task.vtable = gMovingSpriteClass;
    task_remove(&sprite->task, kind);
}

/* Counts the timer and draws it as mm:ss:hh. A digit is two tiles of the font, one above the other; the colons
   sit a pixel higher. */
void screen_timer_update(struct ScreenTimer *timer)
{
    u8 digits[8];
    u8 n;
    u8 tileOfs;
    s16 *oam;
    u16 x;
    u16 y;
    u16 dy;
    s32 i;

    if (!timer->stopped)
    {
        if (timer->dir > 0)
        {
            if (++timer->frames == 60)
            {
                timer->frames = 0;
                if (++timer->seconds == 60)
                {
                    timer->seconds = 0;
                    if (++timer->minutes == 100)
                    {
                        timer->minutes = 0;
                        timer->frames = 59;
                        timer->seconds = 59;
                        timer->minutes = 99;
                        timer->hundredths = 99;
                        timer->dir = 0;
                    }
                }
            }
        }
        else if (timer->dir < 0)
        {
            if (--timer->frames < 0)
            {
                timer->frames = 59;
                if (--timer->seconds < 0)
                {
                    timer->seconds = 59;
                    if (--timer->minutes < 0)
                    {
                        timer->dir = 0;
                        timer->hundredths = 0;
                        timer->minutes = 0;
                        timer->seconds = 0;
                        timer->frames = 0;
                    }
                }
            }
            if (timer->frames + timer->seconds + timer->minutes == 0)
            {
                timer->hundredths = 0;
                timer->dir = 0;
            }
        }
    }

    if (timer->tile == SCREEN_TIMER_NO_TILE)
        return;
    if (!timer->shown)
        return;

    digits[2] = digits[5] = 0x20;
    tileOfs = 0;
    for (n = timer->minutes; n > 9; n -= 10)
        tileOfs += 2;
    digits[0] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[1] = tileOfs;
    tileOfs = 0;
    for (n = timer->seconds; n > 9; n -= 10)
        tileOfs += 2;
    digits[3] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[4] = tileOfs;
    n = DIV(timer->frames * 100, 60);
    timer->hundredths = n;
    tileOfs = 0;
    for (; n > 9; n -= 10)
        tileOfs += 2;
    digits[6] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[7] = tileOfs;

    oam = gSys.oamCur;
    x = timer->x;
    for (i = 0; i < 8; i++, x += 8)
    {
        dy = (i == 2 || i == 5) ? 0xFFFF : 0;
        y = timer->y;
        oam[0] = ((y + dy) & 0xFF) | 0x8000;
        oam[1] = x & 0x1FF;
        oam[2] = (timer->palette << 12) | ((timer->tile >> 5) + digits[i]);
        oam += 4;
    }
    gSys.oamCur = oam;
}

void screen_timer_show_at(struct ScreenTimer *timer, u8 pos)
{
    timer->x = pos;
    timer->y = pos;
    timer->shown = 1;
}

/* Sets the time; the timer stands still. */
void screen_timer_set_time(struct ScreenTimer *timer, s8 minutes, s8 seconds, s8 frames)
{
    timer->minutes = minutes;
    timer->seconds = seconds;
    timer->frames = frames;
    timer->hundredths = DIV(frames * 100, 60);
    timer->dir = 0;
    timer->stopped = 0;
}

/* Sets the place in the OBJ VRAM and the palette, and copies the digits there. */
void screen_timer_set_gfx(struct ScreenTimer *timer, u16 firstTile, u8 palette)
{
    u32 size;

    timer->tile = firstTile;
    if (firstTile != SCREEN_TIMER_NO_TILE)
    {
        size = read_packed_length(gScreenTimerGlyphs);
        dma_copy_or_queue(timer->glyphs, OBJ_TILES(0) + firstTile, size, 0x20, 0);
    }
    timer->palette = palette;
}

void screen_timer_destroy(struct ScreenTimer *timer, u32 prio)
{
    timer->task.vtable = gScreenTimerClass;
    if (timer->glyphs != NULL)
    {
        heap_delete_array(timer->glyphs);
    }
    task_remove(&timer->task, prio);
}

/* Makes the timer, hidden and at zero. */
struct ScreenTimer *screen_timer_create(struct ScreenTimer *timer, u8 prio, const u8 *tag)
{
    task_insert(&timer->task, prio, tag);
    timer->task.vtable = gScreenTimerClass;
    timer->glyphs = heap_new_array(read_packed_length(gScreenTimerGlyphs), 1, gHeapTagScreenTimer, 0);
    gRamDecompressRoutine(gScreenTimerGlyphs, timer->glyphs);
    timer->tile = 0;
    timer->minutes = 0;
    timer->seconds = 0;
    timer->frames = 0;
    timer->hundredths = 0;
    timer->shown = 0;
    return timer;
}

void screen_timer_close(void)
{
    if (gScreenTimer != NULL)
    {
        screen_timer_destroy(gScreenTimer, 3);
        gScreenTimer = NULL;
    }
}

/* Makes the timer unless there is one, asleep. */
void screen_timer_open(u32 prio)
{
    if (gScreenTimer == NULL)
    {
        gScreenTimer = screen_timer_create(heap_new(sizeof(struct ScreenTimer), 0, gHeapTagScreenTimer, 0),
                                           prio, gHeapTagScreenTimer);
        task_pause(&gScreenTimer->task);
    }
}

/* The end of the routine, counted from another symbol: the original had a name of its own for it. */
#define CLEAR_SPANS_ROUTINE_END (oam_nodes_clear_routine + 0x9C)

/* Makes a canvas whose tiles and tile map go to the given places in VRAM, and copies the two routines that work
   on it to RAM. */
struct Canvas *canvas_init(struct Canvas *canvas, u16 tilesVram, u16 mapVram, u8 palette)
{
    void *buf;

    canvas->bitmap = heap_new_array(2 * CANVAS_TILES_SIZE, 1, gHeapTagCanvasBitmap, 1);
    canvas->tiles = canvas->bitmap + CANVAS_TILES_SIZE;
    canvas->spans = heap_new_array(0x280, 0, gHeapTagCanvasSpans, 1);
    {
        u32 size = gRamRoutinesRomEnd - canvas_tiles_routine;

        buf = heap_new_array(size, 0, gHeapTagCanvasTilesRoutine, 0);
        canvas->makeTiles = buf;
        CpuCopy32(canvas_tiles_routine, buf, size);
    }
    {
        u32 size = CLEAR_SPANS_ROUTINE_END - clear_spans_routine;

        buf = heap_new_array(size, 0, gHeapTagCanvasClearRoutine, 0);
        canvas->clearSpans = buf;
        CpuCopy32(clear_spans_routine, buf, size);
    }
    canvas->tilesVram = tilesVram;
    canvas->mapVram = mapVram;
    canvas->palette = palette;
    dma_copy_or_queue(canvas->tiles, (void *)(VRAM + tilesVram), CANVAS_TILES_SIZE, 0x20, 0);
    return canvas;
}
