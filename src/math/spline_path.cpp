/* Paths through points with a turn at each (splines and quaternions), the sprite that flies along one, and a
 * task that fades the screen by a blend. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "math/spline_path.h"
#include "struct/field_obj.h"
#include "struct/spline_path.h"
#include "struct/sys.h"
#include "system/fade_task.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

extern const u8 gMovingSpriteGlyph[] = {
#include "data/math/spline_path/gMovingSpriteGlyph.inc"
};

/* Makes a glyph with two colors into a tile and shows it as a sprite that moves to the right. Not used. */
MovingSprite::MovingSprite(u8 prio, const char *tag, u16 y, u16 tileOffset, u8 color, u8 priority)
    : Task(prio, tag)
{
    this->y = y;
    this->tile = tileOffset / TILE_SIZE_4BPP;
    palette = color >> 4;
    this->priority = priority;

    /* the low nibble of color is the glyph's pixel color, the high nibble the palette */
    u32 pixelColor = color & 0xF;
    u8 *tile = new (HEAP_IWRAM, "CGDW", false) u8[TILE_SIZE_4BPP];
    u8 *out = tile;

    /* each row of the glyph is 8 bits: every pair of bits makes one byte of two pixels */
    const u8 *bitRow = gMovingSpriteGlyph;
    for (u32 row = 0; row < 8; row++, bitRow++)
    {
        u8 bit = 0x80;

        for (s32 pair = 0; pair < 4; pair++, out++)
        {
            if (*bitRow & bit)
                *out = pixelColor;
            else
                *out = 0;

            bit >>= 1;
            if (*bitRow & bit)
                *out |= pixelColor << 4;

            bit >>= 1;
        }
    }

    CpuFastCopy(tile, OBJ_TILES(0) + tileOffset, TILE_SIZE_4BPP);
    delete[] tile;
}

MovingSprite::~MovingSprite() {}

/* Moves a path on and writes the position, in 1/256 pixels. Each control point (the first and the last count
   for those beyond the ends) is weighted with the cubic B-spline of its distance. Returns 0 at the end. */
bool SplinePath::step(s32 *outX, s32 *outY)
{
    /* there are points left: one step of the path */
    if (points != NULL)
    {
        s32 sumX = 0;
        s32 sumY = 0;

        /* each control point near the position adds its weight */
        for (s32 i = -2; i <= count + 1; i++)
        {
            s32 weight;
            s32 point = i < 0 ? 0 : i;

            /* past the last point, the last point is used again */
            if (i > count - 1)
                point = count - 1;

            /* the distance from the point, with 65536 for one point */
            s32 dist = pos - (i << 16);
            dist = abs(dist);

            /* within one point: the first part of the cubic B-spline */
            if (dist < 1 << 16)
            {
                s32 near = dist >> 8;

                weight = ((3 * near * near * near >> 8) - 6 * near * near + 4 * 256 * 256) / 6;
            }
            else if (dist < 2 << 16)
            {
                s32 far = (dist - (2 << 16)) >> 8;

                weight = (-far * far * far) / 6 >> 8;
            }
            else
            {
                weight = 0;
            }

            /* the weighted points are added up */
            sumX += weight * points[point][0];
            sumY += weight * points[point][1];
        }

        *outX = sumX / 256;
        *outY = sumY / 256;

        /* the position moves on by the speed */
        pos += count * speed;

        /* the end of the path: the last point is the position, and the path is done */
        if (pos >= count << 16)
        {
            pos = count << 16;
            *outX = points[count - 1][0] * ONE_PIXEL;
            *outY = points[count - 1][1] * ONE_PIXEL;
            points = NULL;
            return false;
        }

        return true;
    }

    return false;
}

/* Quaternions are x, y, z, w in 8.8 fixed point. A zero one stays as it is. */
void quat_normalize(s32 *quat)
{
    s32 len = gSqrt(quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3]);

    if (len == 0)
        return;

    quat[0] = quat[0] * 65536 / len / 256;
    quat[1] = quat[1] * 65536 / len / 256;
    quat[2] = quat[2] * 65536 / len / 256;
    quat[3] = quat[3] * 65536 / len / 256;
}

/* Turns the arm by an angle (0x100: a full turn) around the axis, as q^-1 * arm * q with the quaternion of
 * half the angle. mid is q^-1 * arm. */
void swing_rotate(Swing *swing, u8 angle, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 ax = (swing->axis[0] * (gSineTable[(angle >> 1) & 0xFF] / 64)) / 256;
    s32 ay = (swing->axis[1] * (gSineTable[(angle >> 1) & 0xFF] / 64)) / 256;
    s32 az = (swing->axis[2] * (gSineTable[(angle >> 1) & 0xFF] / 64)) / 256;
    s32 cosine = gCosineTable[(angle >> 1) & 0xFF] / 64;

    s32 x = -ax;
    s32 y = -ay;
    s32 z = -az;
    s32 midX = cosine * swing->arm[0] + y * swing->arm[2] - z * swing->arm[1];
    s32 midY = cosine * swing->arm[1] - x * swing->arm[2] + z * swing->arm[0];
    s32 midZ = cosine * swing->arm[2] + x * swing->arm[1] - y * swing->arm[0];
    s32 midW = -x * swing->arm[0] - y * swing->arm[1] - z * swing->arm[2];

    x = (midW * ax + midX * cosine + midY * az - midZ * ay) / 256;
    y = (midW * ay - midX * az + midY * cosine + midZ * ax) / 256;
    z = (midW * az + midX * ay - midY * ax + midZ * cosine) / 256;
    *outX = (x * swing->scale[0]) / (256 * 256);
    *outY = (y * swing->scale[1]) / (256 * 256);
    *outZ = (z * swing->scale[2]) / (256 * 256);
}

/* Fades the screen over a number of frames (0: at once); the task frees itself at the end. */
FadeTask::FadeTask(u8 prio, const char *tag, u32 mode, u16 duration) : Task(prio, tag)
{
    if (duration == 0)
    {
        set_blend(mode, 1, 1);
        copy_shadow_to_io();
        delete this;
    }
    else
    {
        this->duration = duration;
        this->mode = mode;
        counter = 0;
    }
}

FadeTask::~FadeTask() {}

void FadeTask::run()
{
    counter++;
    set_blend(mode, counter, duration);
    if (counter >= duration)
        delete this;
}

void FadeTask::set_blend(s32 mode, s32 elapsed, s32 total)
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

void MovingSprite::run()
{
    x++;
    u16 *oam = gSys.oamCur;
    *oam++ = y;
    *oam++ = x;
    *oam = (palette << 12) | (priority << 10) | tile;
    oam += 2;
    gSys.oamCur = oam;
}

SplinePath::SplinePath()
{
    points = NULL;
    count = 0;
    speed = 0;
    pos = 0;
}

/* Starts one segment before the first point, where it weighs all. */
void SplinePath::start(const s16 (*points)[2], u16 count, s16 speed)
{
    this->points = points;
    this->count = count;
    this->speed = speed;
    pos = -1 << 16;
}

void quat_clear(u32 *quat)
{
    quat[0] = 0;
    quat[1] = 0;
    quat[2] = 0;
    quat[3] = 0;
}

u32 *quat_set(u32 *quat, u32 x, u32 y, u32 z, u32 w)
{
    quat[0] = x;
    quat[1] = y;
    quat[2] = z;
    quat[3] = w;
    return quat;
}

/* q = q * p */
void quat_mul(s32 *q, s32 *p)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];

    s32 px = p[0];
    q[0] = (px * qw + p[3] * qx + p[2] * qy - p[1] * qz) / 256;
    q[1] = (qw * p[1] - qx * p[2] + qy * p[3] + qz * px) / 256;
    q[2] = (qw * p[2] + qx * p[1] - qy * px + qz * p[3]) / 256;
    q[3] = (qw * p[3] - qx * px - qy * p[1] - qz * p[2]) / 256;
}

/* q = q * (v, 0) */
void quat_mul_vec(s32 *q, s32 vx, s32 vy, s32 vz)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];

    q[0] = (qw * vx + qy * vz - qz * vy) / 256;
    q[1] = (qw * vy - qx * vz + qz * vx) / 256;
    q[2] = (qw * vz + qx * vy - qy * vx) / 256;
    q[3] = (-qx * vx - qy * vy - qz * vz) / 256;
}

void swing_init(Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX, u16 scaleY,
                u16 scaleZ)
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

void vec3_normalize(s32 *vec)
{
    s32 len = gSqrt(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]);

    if (len == 0)
        return;

    vec[0] = vec[0] * 65536 / len / 256;
    vec[1] = vec[1] * 65536 / len / 256;
    vec[2] = vec[2] * 65536 / len / 256;
}
