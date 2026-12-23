/* Paths through points with a turn at each (splines and quaternions), and the sprite that flies along one. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "math/spline_path.h"
#include "struct/field_obj.h"
#include "struct/spline_path.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

extern const u8 gMovingSpriteGlyph[];
extern const u8 gHeapTagMovingSprite[];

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
        heap_delete_array(tile);
    return obj;
}

/* Moves a path on and writes the position, in 1/256 pixels. Each control point (the first and the last count
   for those beyond the ends) is weighted with the cubic B-spline of its distance. Returns 0 at the end. */
bool spline_path_step(struct SplinePath *obj, s32 *out_x, s32 *out_y)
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
                dist = -dist;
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
            return false;
        }
        return true;
    }
    return false;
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

/* Turns the arm by an angle (0x100: a full turn) around the axis, as q^-1 * arm * q with the quaternion of
 * half the angle. */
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
