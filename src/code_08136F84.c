/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
    u8 filler0C[4];
    const void *cb10;
};

struct Mat4
{
    s32 m[16];
    const void *cb40;
};

struct TaskObj
{
    u8 filler0[0x14];
    void *owner14;
    const void *cb18;
};

struct T3dF;

struct T3dNode
{
    struct T3dNode *prev0;
    struct T3dNode *child4;
    struct T3dNode *child8;
};

struct T3dL
{
    u8 filler0[4];
    struct Vec3 unk4;
    struct Vec3 unk18;
    struct Vec3 unk2C;
    struct Mat4 unk40;
};

struct T3dC
{
    u8 filler0[8];
    struct Vec3 unk8;
    struct Vec3 unk1C;
    struct Vec3 unk30;
    struct Vec3 unk44;
    struct Mat4 unk58;
};

struct Fade
{
    u8 filler0[0x18];
    const void *cb18;
    u8 unk1C;
    u8 filler1D[7];
    struct TaskObj *unk24;
    u8 unk28;
    u8 filler29;
    u16 unk2A;
    u16 unk2C;
    u16 unk2E;
};

struct T3dF
{
    s32 unk0;
    s32 unk4;
    s32 count8;
    struct T3dNode *root;
    u8 filler10[0x10];
    struct Vec3 unk20;
    struct Vec3 unk34;
    struct Mat4 unk48;
    struct Mat4 unk8C;
    s32 unkD0;
    void *unkD4;
    s32 unkD8;
    void *unkDC;
};

struct T3dModel
{
    struct T3dC *unk0;
    struct T3dL *unk4;
    s32 unk8;
    struct T3dNode *unkC;
    struct Mat4 unk10;
};

extern const u8 gAppearCallback10Class[];
extern const u8 gAppearCallback40Class[];

void heap_free_b(void *p);
void mat4_set_identity(struct Mat4 *m);
void vec3_zero(struct Vec3 *v);
void vec3_copy(struct Vec3 *dst, struct Vec3 *src);

/* Copies the 16 entries of matrix src into dst, and tags dst with the Mat4 callback class
 * (gAppearCallback40Class). */
void mat4_clone(struct Mat4 *dst, struct Mat4 *src)
{
    dst->cb40 = gAppearCallback40Class;
    dst->m[0] = src->m[0];
    dst->m[1] = src->m[1];
    dst->m[2] = src->m[2];
    dst->m[3] = src->m[3];
    dst->m[4] = src->m[4];
    dst->m[5] = src->m[5];
    dst->m[6] = src->m[6];
    dst->m[7] = src->m[7];
    dst->m[8] = src->m[8];
    dst->m[9] = src->m[9];
    dst->m[10] = src->m[10];
    dst->m[11] = src->m[11];
    dst->m[12] = src->m[12];
    dst->m[13] = src->m[13];
    dst->m[14] = src->m[14];
    dst->m[15] = src->m[15];
}

/* Initialises m as an identity matrix with the appearance-matrix class (gAppearCallback40Class) and returns m. */
struct Mat4 *mat4_new_identity(struct Mat4 *m)
{
    m->cb40 = gAppearCallback40Class;
    mat4_set_identity(m);
    return m;
}

/* Transforms the point v by the 4x4 matrix m (row-vector form, translation in m[12..14]) and stores the
 * result in dst. The result is built in a temporary first, so dst may be the same as v. */
struct Vec3 *vec3_xform_to(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m)
{
    struct Vec3 result;

    result.cb10 = gAppearCallback10Class;
    vec3_zero(&result);
    result.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    result.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    result.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    dst->cb10 = gAppearCallback10Class;
    vec3_copy(dst, &result);
    result.cb10 = gAppearCallback10Class;
    return dst;
}

/* Transforms the point v by matrix m in place (through a temporary, see vec3_xform_to), and returns v. */
struct Vec3 *vec3_xform_inplace(struct Vec3 *point, struct Mat4 *matrix)
{
    struct Vec3 result;

    vec3_xform_to(&result, point, matrix);
    point->x = result.x;
    point->y = result.y;
    point->z = result.z;
    result.cb10 = gAppearCallback10Class;
    return point;
}

/* Scales v to unit length in Q8 (length 0x100): v = v * (0x10000 / |v|) / 0x100. */
void vec3_normalize_q24(struct Vec3 *v)
{
    s32 invLength = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v->x * v->x + v->y * v->y + v->z * v->z));

    v->x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->x * invLength, 0x100);
    v->y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->y * invLength, 0x100);
    v->z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->z * invLength, 0x100);
}

/* Length of a fixed-point 3D vector: the square root (from the game's math routine table) of x*x + y*y + z*z. */
s32 vec3_length(struct Vec3 *v)
{
    return MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v->x * v->x + v->y * v->y + v->z * v->z);
}

void *memcpy(void *dst, const void *src, unsigned long n);

static inline struct Vec3 *vec3_cross_store(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    struct Vec3 tmp;
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    tmp.cb10 = gAppearCallback10Class;
    tmp.x = x;
    tmp.y = y;
    tmp.z = z;
    memcpy(&tmp, &tmp, sizeof(tmp));
    dst->x = tmp.x;
    dst->y = tmp.y;
    dst->z = tmp.z;
    tmp.cb10 = gAppearCallback10Class;
    return dst;
}

/* v = v x other (cross product, stored back into v); returns v. */
struct Vec3 *vec3_cross_self(struct Vec3 *v, struct Vec3 *other)
{
    return vec3_cross_store(v, v, other);
}

/* dst = a x b (cross product), returns dst. */
struct Vec3 *vec3_cross_2(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    return vec3_cross_store(dst, a, b);
}

/* Dot product of two vectors: a . b. */
s32 vec3_dot(struct Vec3 *a, struct Vec3 *b)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

/* Sets all three components of a vector to zero. */
void vec3_zero(struct Vec3 *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* Scales each component of v by the Q8 factor scale (0x100 = 1.0), in place. */
struct Vec3 *vec3_scale_q8(struct Vec3 *v, s32 scale)
{
    v->x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->x * scale, 0x100);
    v->y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->y * scale, 0x100);
    v->z = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(v->z * scale, 0x100);
    return v;
}

/* Writes src multiplied by the integer factor scale into dst, tags dst with the appear callback class
 * and returns dst. */
struct Vec3 *vec3_scale(struct Vec3 *dst, struct Vec3 *src, s32 scale)
{
    s32 x = src->x * scale;
    s32 y = src->y * scale;
    s32 z = src->z * scale;

    dst->cb10 = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* a = a x b (cross product, stored back into a), returns a. A second copy of vec3_cross_self, which the
 * original also has as a separate function. */
struct Vec3 *vec3_cross_self_2(struct Vec3 *a, struct Vec3 *b)
{
    return vec3_cross_store(a, a, b);
}

/* Cross product: dst = a x b. Also sets dst's class pointer (cb10) to the Vec3 class. */
struct Vec3 *vec3_cross(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    dst->cb10 = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Writes src negated (each component) into dst, tags dst with the appear callback class and returns dst. */
struct Vec3 *vec3_neg_to(struct Vec3 *dst, struct Vec3 *src)
{
    s32 x = -src->x;
    s32 y = -src->y;
    s32 z = -src->z;

    dst->cb10 = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* a -= b, component by component (the class tag cb10 is left alone). */
void vec3_sub_self(struct Vec3 *a, struct Vec3 *b)
{
    a->x -= b->x;
    a->y -= b->y;
    a->z -= b->z;
}

/* dst = a - b, component by component. Tags dst with the Vec3 class (cb10). Returns dst. */
struct Vec3 *vec3_sub_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    s32 x = a->x - b->x;
    s32 y = a->y - b->y;
    s32 z = a->z - b->z;

    dst->cb10 = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Adds src to dst component-wise: dst += src. */
void vec3_add_self(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* Vector add: dst = a + b (componentwise), sets dst's class word, and returns dst. */
struct Vec3 *sub_08137468(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    s32 x = a->x + b->x;
    s32 y = a->y + b->y;
    s32 z = a->z + b->z;

    dst->cb10 = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Copies the x, y and z components of the vector src into dst. */
void vec3_copy(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Resets a Vec3's class pointer (cb10) to the callback-10 class. flags bit 0 also frees the vector. */
void obj_callback_10_free(struct Vec3 *obj, u32 flags)
{
    obj->cb10 = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Copies the vector src into dst, and tags dst with the Vec3 callback class (gAppearCallback10Class). Returns dst. */
struct Vec3 *vec3_clone(struct Vec3 *dst, struct Vec3 *src)
{
    dst->cb10 = gAppearCallback10Class;
    vec3_copy(dst, src);
    return dst;
}

/* Sets v to (x, y, z), tags it with the Vec3 class (gAppearCallback10Class) and returns v. */
struct Vec3 *vec3_init(struct Vec3 *v, s32 x, s32 y, s32 z)
{
    v->cb10 = gAppearCallback10Class;
    v->x = x;
    v->y = y;
    v->z = z;
    return v;
}

/* Sets v to the zero vector and tags it with gAppearCallback10Class (cb10). Returns v. */
struct Vec3 *vec3_init_zero(struct Vec3 *v)
{
    v->cb10 = gAppearCallback10Class;
    vec3_zero(v);
    return v;
}
