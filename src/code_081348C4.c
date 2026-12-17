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

/* Once the object's pose shows (flag 8), plays action 0x10 and moves on to wait_for_index. */
void enter_wait_index_state(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x10, 0, 0);
        obj->unk4C = (void (*)(struct AppearObj *))wait_for_index;
    }
}

// Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves
// the model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, then starts
// part_refresh_tiles and hands the object over to part_spawn_timed.
void part_setup_render(struct AppearObj *obj)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->unk28 = gModelCtx->unk2A;
    gModelCtx->unk2A |= 0xFFFF;
    task_create_list_48(part_refresh_tiles, obj);
    obj->unk4C = (void (*)(struct AppearObj *))part_spawn_timed;
}

/* Fade step of an appearing part, once its record has flag 8 set (flags12 bit 3): while its counter
 * (unkAC) is below the target (unk9C), the part moves one step up (unk18 += 0x1000), plays action 0xC,
 * queues sound 0xD5 and goes on to part_fade_3. When the counter has reached the target it is
 * reset, plays action 0xE and goes on to part_fly_drop. */
void part_fade_2(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        if ((s16)obj->unkAC < obj->unk9C)
        {
            obj->unk18 = obj->unk18 + 0x1000;
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            set_slot_value(0xD5, -1);
            obj->unk4C = part_fade_3;
        }
        else
        {
            obj->unkAC = 0;
            sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
            obj->unk4C = (void (*)(struct AppearObj *))part_fly_drop;
        }
    }
}

/* Fade step that follows part_fade_2 while the part rises: each frame the record's fade counter (unk0C)
 * grows by 0x1400. After unkA4 frames the part has moved one step (unk18 -= 0x1000), one more step is
 * counted in unkAC, the fade counter and frame count are reset, action 0xD plays, and the part goes back
 * to part_fade_2. */
void part_fade_3(struct AppearObj *obj)
{
    obj->unk08->unkC = obj->unk08->unkC + 0x1400;
    obj->unkA8 = obj->unkA8 + 1;
    if (obj->unkA8 >= obj->unkA4)
    {
        obj->unkAC = obj->unkAC + 1;
        obj->unk08->unkC = 0;
        obj->unkA8 = 0;
        obj->unk18 = obj->unk18 + 0xFFFFF000;
        obj->unk4C = part_fade_2;
        sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    }
}

/* Falling step of a dropping part. Its height (unk18) moves by the fall speed (unk8C), and the
 * speed drops by unk94 each frame. When the speed runs out, the part lands one 0x1000 step
 * lower, starts its 12-frame fade counter, plays action 0xC and sound 0xD5, and goes on to
 * part_fade_3. */
void part_drop_wait(struct AppearObj *obj)
{
    obj->unk18 = obj->unk18 + obj->unk8C;
    obj->unk8C = obj->unk8C - obj->unk94;
    if (obj->unk8C <= 0)
    {
        obj->unk18 = obj->unk18 + 0x1000;
        obj->unkA4 = 0xC;
        obj->unkA8 = 0;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        set_slot_value(0xD5, -1);
        obj->unk4C = part_fade_3;
    }
}

/* When the pose's flag 0x08 is set: spawns effect 0x2734 at the object's position in pixels (y + 2), sets its unk8C and unk94 values, plays action 0xB, clears slot value 0x69 and hands over to part_drop_wait. */
void obj_appear_sprite(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        effect_spawn_at(0x2734, obj->unk38 / 0x100, obj->unk3C / 0x100 + 2, obj->unk40 / 0x100, (struct ActorObj *)obj);
        obj->unk8C = 0x800;
        obj->unk94 = 0x80;
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        set_slot_value(0x69, -1);
        obj->unk4C = part_drop_wait;
    }
}

/* Init for an appear object with no pending entry (unk80 == 0): starts sprite action 0xA and sets its callback to obj_appear_sprite. */
void obj_init_unindexed(struct AppearObj *obj)
{
    if (obj->unk80 == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->unk4C = obj_appear_sprite;
    }
}

/* When the game state is idle, starts the object's motion: target X (unkA4 in whole pixels, stored in 1/256
 * units), target Y 0x6A00, target height unk40, speed 0x280, then plays sprite action 9 and hands the object
 * over to obj_init_unindexed. */
void obj_start_motion_when_idle(struct AppearObj *obj)
{
    s32 busy = is_state_busy();
    s32 flags;
    if (busy == 0)
    {
        obj->unk84 = obj->unkA4 << 8;
        obj->unk88 = 0x6A00;
        obj->unk8C = obj->unk40;
        flags = obj->unk79;
        flags = flags | 0x20;
        obj->unk79 = flags;
        obj->unk7C = 0x280;
        obj->unk7A = busy;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        obj->unk4C = obj_init_unindexed;
    }
}

/* Arms an appearing object: on first use it gets a random timer (1-4, in unk9C) and the values 0x28 and 0x8C in
 * unkA0 and unkA4. Then it clears unkAC and hands the object to obj_start_motion_when_idle. Returns 1. */
u32 obj_randomize_timer(struct AppearObj *obj)
{
    if (obj->unk9C == 0)
    {
        obj->unk9C = (mt19937_next() & 3) + 1;
        obj->unkA0 = 0x28;
        obj->unkA4 = 0x8C;
    }
    obj->unkAC = 0;
    obj->unk4C = obj_start_motion_when_idle;
    return 1;
}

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
