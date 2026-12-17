#include "global.h"
#include "ram_routines.h"
#include "struct/obj_flags77.h"
#include "struct/model_ctx.h"
#include "struct/part_obj.h"
#include "struct/obj_list.h"
#include "struct/vt_slot.h"
#include "struct/mat4.h"
#include "struct/rec_flags11.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/obj_appear_motion.h"
#include "actor/part_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "math/matrix.h"
struct MotionObj
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x79 - 0x1C];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index;          /* motion left to the target: 0 = arrived */
    s32 tgtX;           /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};


extern const u8 gVtDe08[];
extern const u8 gAppearSubClass[];
extern const u8 gAppearCallback8Class[];
extern const u8 gAppearCallback40Class[];
extern const u8 gUnknownObjInitTableA[];
extern const u8 gUnknownObjInitTableB[];
extern const u16 gBldcntModeTable[];
extern const s32 gZoneTable[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
extern u8 *gWorld;

/* gWorld's part table: the 6 enemy parts, then the two heroes ([6] and [7]) */
struct WorldParts
{
    u8 filler0[0x58];
    u8 *parts[8];
};

struct ListOwner
{
    u8 filler0[0x3C];
    u32 owner;
};
extern u8 gSys[];

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];

// Constructs r from its 16 entries, row by row (the callback word first).
static inline void mat4_build(struct Mat4 *r,
                              s32 m0, s32 m1, s32 m2, s32 m3,
                              s32 m4, s32 m5, s32 m6, s32 m7,
                              s32 m8, s32 m9, s32 m10, s32 m11,
                              s32 m12, s32 m13, s32 m14, s32 m15)
{
    r->cb40 = gAppearCallback40Class;
    r->m[0] = m0; r->m[1] = m1; r->m[2] = m2; r->m[3] = m3;
    r->m[4] = m4; r->m[5] = m5; r->m[6] = m6; r->m[7] = m7;
    r->m[8] = m8; r->m[9] = m9; r->m[10] = m10; r->m[11] = m11;
    r->m[12] = m12; r->m[13] = m13; r->m[14] = m14; r->m[15] = m15;
}


struct ListNode
{
    struct ListNode *prev;
    struct ListNode *next;
};

struct ObjVt
{
    u8 filler0[0x10];
    struct VtSlot slot10;
};

struct ListObj
{
    struct ListNode link;
    u8 filler08[0x40 - 0x08];
    const struct ObjVt *vt40;
};

struct ObjCallback8
{
    u16 unk0;  /* BLDCNT effect mode (0..3), index into gBldcntModeTable */
    u16 unk2;  /* frames elapsed in the current blend */
    u16 unk4;  /* total frames the blend runs for */
    u8 filler6[0x8 - 0x6];
    const void *vtable;
};

struct ItemObj
{
    u16 unk00;
    u16 unk02;
    u8 filler04[0x21 - 0x04];
    u8 unk21;
};

struct AppearObj
{
    u8 filler0[0x8];
    struct PartObj *unk08;
    u8 filler0C[0x10 - 0x0C];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    void *unk28;
    void *unk2C;
    u8 filler30[0x38 - 0x30];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    void (*unk4C)(struct AppearObj *obj);
    u8 filler50[0x79 - 0x50];
    u8 unk79;
          u16 unk7A;
      u16 unk7C;
      s16 unk7E;
      u32 unk80;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    s32 unk94;
    s32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 unkAC;
    u16 unkAE;
};

struct AnimSub
{
    u32 unk00;
    u32 unk04;
    struct PartObj *unk08;
    struct ItemObj *unk0C;
    u32 unk10;
    u32 unk14;
    void *unk18;
    u8 unk1C;
    u8 unk1D;
    u16 unk1E;
    u16 unk20;
    u8 unk22;
    u8 unk23;
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    const void *vtable;
};

struct Pair7A
{
    u16 a;
    u16 filler2;
    u16 b;
};

u32 mt19937_next(void);

struct FxRecE
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0xE - 0x4];
    u16 unkE;
};

struct FxBits1FLow
{
    u8 filler0[0x1F];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

static inline void item_load_record(struct ItemObj *item, s32 record, s32 b, u32 c, u32 d)
{
    obj_load_record((struct RecObj *)item, record, b, (void (*)(void *, s32))c, d);
}

/* Multiplies two 4x4 matrices (row-major m[]): out = lhs * rhs, stored through mat4_build. */
struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs)
{
    mat4_build(out,
               lhs->m[0] * rhs->m[0] + lhs->m[1] * rhs->m[4] + lhs->m[2] * rhs->m[8] + lhs->m[3] * rhs->m[12],
               lhs->m[0] * rhs->m[1] + lhs->m[1] * rhs->m[5] + lhs->m[2] * rhs->m[9] + lhs->m[3] * rhs->m[13],
               lhs->m[0] * rhs->m[2] + lhs->m[1] * rhs->m[6] + lhs->m[2] * rhs->m[10] + lhs->m[3] * rhs->m[14],
               lhs->m[0] * rhs->m[3] + lhs->m[1] * rhs->m[7] + lhs->m[2] * rhs->m[11] + lhs->m[3] * rhs->m[15],
               lhs->m[4] * rhs->m[0] + lhs->m[5] * rhs->m[4] + lhs->m[6] * rhs->m[8] + lhs->m[7] * rhs->m[12],
               lhs->m[4] * rhs->m[1] + lhs->m[5] * rhs->m[5] + lhs->m[6] * rhs->m[9] + lhs->m[7] * rhs->m[13],
               lhs->m[4] * rhs->m[2] + lhs->m[5] * rhs->m[6] + lhs->m[6] * rhs->m[10] + lhs->m[7] * rhs->m[14],
               lhs->m[4] * rhs->m[3] + lhs->m[5] * rhs->m[7] + lhs->m[6] * rhs->m[11] + lhs->m[7] * rhs->m[15],
               lhs->m[8] * rhs->m[0] + lhs->m[9] * rhs->m[4] + lhs->m[10] * rhs->m[8] + lhs->m[11] * rhs->m[12],
               lhs->m[8] * rhs->m[1] + lhs->m[9] * rhs->m[5] + lhs->m[10] * rhs->m[9] + lhs->m[11] * rhs->m[13],
               lhs->m[8] * rhs->m[2] + lhs->m[9] * rhs->m[6] + lhs->m[10] * rhs->m[10] + lhs->m[11] * rhs->m[14],
               lhs->m[8] * rhs->m[3] + lhs->m[9] * rhs->m[7] + lhs->m[10] * rhs->m[11] + lhs->m[11] * rhs->m[15],
               lhs->m[12] * rhs->m[0] + lhs->m[13] * rhs->m[4] + lhs->m[14] * rhs->m[8] + lhs->m[15] * rhs->m[12],
               lhs->m[12] * rhs->m[1] + lhs->m[13] * rhs->m[5] + lhs->m[14] * rhs->m[9] + lhs->m[15] * rhs->m[13],
               lhs->m[12] * rhs->m[2] + lhs->m[13] * rhs->m[6] + lhs->m[14] * rhs->m[10] + lhs->m[15] * rhs->m[14],
               lhs->m[12] * rhs->m[3] + lhs->m[13] * rhs->m[7] + lhs->m[14] * rhs->m[11] + lhs->m[15] * rhs->m[15]);
    return out;
}

// Copies the 16 entries of the temporary p into m, then resets p's callback word.
static inline void mat4_copy_temp(struct Mat4 *m, struct Mat4 *p)
{
    m->m[0] = p->m[0]; m->m[1] = p->m[1]; m->m[2] = p->m[2]; m->m[3] = p->m[3];
    m->m[4] = p->m[4]; m->m[5] = p->m[5]; m->m[6] = p->m[6]; m->m[7] = p->m[7];
    m->m[8] = p->m[8]; m->m[9] = p->m[9]; m->m[10] = p->m[10]; m->m[11] = p->m[11];
    m->m[12] = p->m[12]; m->m[13] = p->m[13]; m->m[14] = p->m[14]; m->m[15] = p->m[15];
    p->cb40 = gAppearCallback40Class;
}

// m = m * sc, through a temporary on the stack.
static inline void mat4_mul_into(struct Mat4 *m, struct Mat4 *sc)
{
    struct Mat4 out;
    mat4_mul(&out, m, sc);
    mat4_copy_temp(m, &out);
}

// The rotation builders construct their matrices with mat4_build (defined above mat4_mul).
#define mat4_set mat4_build

/* Scales m by x, y, z: multiplies it by a diagonal scale matrix (0x100 = 1.0 in fixed point). */
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 scale;
    s32 zero = 0, one = 0x100;
    scale.cb40 = gAppearCallback40Class;
    scale.m[0] = x;
    scale.m[1] = zero;
    scale.m[2] = zero;
    scale.m[3] = zero;
    scale.m[4] = zero;
    scale.m[5] = y;
    scale.m[6] = zero;
    scale.m[7] = zero;
    scale.m[8] = zero;
    scale.m[9] = zero;
    scale.m[10] = z;
    scale.m[11] = zero;
    scale.m[12] = zero;
    scale.m[13] = zero;
    scale.m[14] = zero;
    scale.m[15] = one;
    mat4_mul_into(m, &scale);
    scale.cb40 = gAppearCallback40Class;
}

/* Multiplies m by a rotation: z first, then x, then y (the ZXY order). Angles are 0-255 for a full turn. */
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ)
{
    struct Mat4 rotX;
    struct Mat4 rotY;
    struct Mat4 rotZ;
    struct Mat4 rotZXY;
    struct Mat4 rotZX;
    s32 sinX = gSineTable[angleX & 0xFF] / 0x40;
    s32 cosX = gCosineTable[angleX & 0xFF] / 0x40;
    s32 sinY = gSineTable[angleY & 0xFF] / 0x40;
    s32 cosY = gCosineTable[angleY & 0xFF] / 0x40;
    s32 sinZ = gSineTable[angleZ & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[angleZ & 0xFF] / 0x40;

    mat4_build(&rotX, 0x100, 0, 0, 0,
                      0, cosX, sinX, 0,
                      0, -sinX, cosX, 0,
                      0, 0, 0, 0x100);
    mat4_build(&rotY, cosY, 0, -sinY, 0,
                      0, 0x100, 0, 0,
                      sinY, 0, cosY, 0,
                      0, 0, 0, 0x100);
    mat4_build(&rotZ, cosZ, sinZ, 0, 0,
                      -sinZ, cosZ, 0, 0,
                      0, 0, 0x100, 0,
                      0, 0, 0, 0x100);
    mat4_mul(&rotZX, &rotZ, &rotX);
    mat4_mul(&rotZXY, &rotZX, &rotY);
    mat4_mul_into(m, &rotZXY);
    rotZXY.cb40 = gAppearCallback40Class;
    rotZX.cb40 = gAppearCallback40Class;
    rotZ.cb40 = gAppearCallback40Class;
    rotY.cb40 = gAppearCallback40Class;
    rotX.cb40 = gAppearCallback40Class;
}

/* Multiplies m by a rotation of angles x, y, z (256 units to a turn, about the X, Y and Z axes),
 * composed as Ry * Rx * Rz. */
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 rx;
    struct Mat4 ry;
    struct Mat4 rz;
    struct Mat4 ryxz;
    struct Mat4 ryx;
    s32 sinX = gSineTable[x & 0xFF] / 0x40;
    s32 cosX = gCosineTable[x & 0xFF] / 0x40;
    s32 sinY = gSineTable[y & 0xFF] / 0x40;
    s32 cosY = gCosineTable[y & 0xFF] / 0x40;
    s32 sinZ = gSineTable[z & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[z & 0xFF] / 0x40;

    mat4_set(&rx, 0x100, 0, 0, 0,
                  0, cosX, sinX, 0,
                  0, -sinX, cosX, 0,
                  0, 0, 0, 0x100);
    mat4_set(&ry, cosY, 0, -sinY, 0,
                  0, 0x100, 0, 0,
                  sinY, 0, cosY, 0,
                  0, 0, 0, 0x100);
    mat4_set(&rz, cosZ, sinZ, 0, 0,
                  -sinZ, cosZ, 0, 0,
                  0, 0, 0x100, 0,
                  0, 0, 0, 0x100);
    mat4_mul(&ryx, &ry, &rx);
    mat4_mul(&ryxz, &ryx, &rz);
    mat4_mul_into(m, &ryxz);
    ryxz.cb40 = gAppearCallback40Class;
    ryx.cb40 = gAppearCallback40Class;
    rz.cb40 = gAppearCallback40Class;
    ry.cb40 = gAppearCallback40Class;
    rx.cb40 = gAppearCallback40Class;
}
