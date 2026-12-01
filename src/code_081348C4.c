#include "global.h"
#include "ram_routines.h"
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


void heap_free_b(void *p);
void release_obj_131c(void *p);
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

struct ModelCtx
{
    u8 filler0[0x28];
    u16 unk28;
    u16 unk2A;
};

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];

struct Mat4
{
    s32 m[16];
    const void *cb40;
};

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

void update_obj_list(void);
void obj_list_pass_0a8c(void);

struct ListNode
{
    struct ListNode *prev;
    struct ListNode *next;
};

struct ObjList
{
    struct ListNode *head;
    struct ListNode *tail;
    u32 count;
    const void *vtable;
};

struct VtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)(void *);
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

struct ObjRecord
{
    u16 unk00;
    u16 unk02;
    u8 filler04[0xC - 0x04];
    u16 unk0C;
    u16 unk0E;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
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
    struct ObjRecord *unk08;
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
    struct ObjRecord *unk08;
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

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

void init_appear_obj_base(struct AnimSub *sub);
void list_drain(struct ObjList *list);
s8 blend_fade_step(struct ObjCallback8 *obj);
s8 blend_timer_done(struct ObjCallback8 *obj);
s32 lerp_step_081359D8(s32 from, s32 to, s32 steps, s32 step);
s32 is_state_busy(void);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void release_item_8(struct AnimSub *sub);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_release_slots(void *sprite);
void obj_list_push_default(struct AppearObj *obj);
void sprite_set_action(struct AppearObj *obj, u32 action, u32 arg, u32 extra);
void start_motion(struct AppearObj *obj);
void wait_for_index(struct AppearObj *obj);
void obj_appear_sprite(struct AppearObj *obj);
void part_fly_drop(struct AppearObj *obj);
void part_fade_3(struct AppearObj *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct AppearObj *owner);
void obj_track_target(u8 *target);
void set_slot_value(u32 id, s32 value);
u32 mt19937_next(void);
void anim_update_frame(struct AnimSub *sub);
void obj_zone_update(struct AnimSub *sub);
void obj_list_remove(struct AppearObj *obj);
void sound_stop_song(u32 song);
void anim_place_record(struct AnimSub *sub, s32 off_x, s32 off_y);
void sub_08135940(struct ObjCallback8 *obj, u16 a, u16 b);

/* Once the object's pose shows (flag 8), plays action 0x10 and moves on to wait_for_index. */
void enter_wait_index_state(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        obj->unk4C = wait_for_index;
    }
}

void task_create_list_48(void (*fn)(), struct AppearObj *obj);
void part_refresh_tiles(struct AppearObj *obj);
void part_spawn_timed(struct AppearObj *obj);
// Starts the tile update: restores OBJ palette 15 from the copy saved in gWorkBuf + 0x3CD0, saves
// the model context's palette-owner mask (unk2A) in unk28 and sets every owner bit, then starts
// part_refresh_tiles and hands the object over to part_spawn_timed.
void part_setup_render(struct AppearObj *obj)
{
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000460, gWorkBuf + 0x3CD0, 0x20);
    gModelCtx->unk28 = gModelCtx->unk2A;
    gModelCtx->unk2A |= 0xFFFF;
    task_create_list_48(part_refresh_tiles, obj);
    obj->unk4C = part_spawn_timed;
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
            sprite_set_action(obj, 0xC, 0, 0);
            set_slot_value(0xD5, -1);
            obj->unk4C = part_fade_3;
        }
        else
        {
            obj->unkAC = 0;
            sprite_set_action(obj, 0xE, 0, 0);
            obj->unk4C = part_fly_drop;
        }
    }
}

/* Fade step that follows part_fade_2 while the part rises: each frame the record's fade counter (unk0C)
 * grows by 0x1400. After unkA4 frames the part has moved one step (unk18 -= 0x1000), one more step is
 * counted in unkAC, the fade counter and frame count are reset, action 0xD plays, and the part goes back
 * to part_fade_2. */
void part_fade_3(struct AppearObj *obj)
{
    obj->unk08->unk0C = obj->unk08->unk0C + 0x1400;
    obj->unkA8 = obj->unkA8 + 1;
    if (obj->unkA8 >= obj->unkA4)
    {
        obj->unkAC = obj->unkAC + 1;
        obj->unk08->unk0C = 0;
        obj->unkA8 = 0;
        obj->unk18 = obj->unk18 + 0xFFFFF000;
        obj->unk4C = part_fade_2;
        sprite_set_action(obj, 0xD, 0, 0);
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
        sprite_set_action(obj, 0xC, 0, 0);
        set_slot_value(0xD5, -1);
        obj->unk4C = part_fade_3;
    }
}

/* When the pose's flag 0x08 is set: spawns effect 0x2734 at the object's position in pixels (y + 2), sets its unk8C and unk94 values, plays action 0xB, clears slot value 0x69 and hands over to part_drop_wait. */
void obj_appear_sprite(struct AppearObj *obj)
{
    if (obj->unk08->flags12 & 8)
    {
        effect_spawn_at(0x2734, obj->unk38 / 0x100, obj->unk3C / 0x100 + 2, obj->unk40 / 0x100, obj);
        obj->unk8C = 0x800;
        obj->unk94 = 0x80;
        sprite_set_action(obj, 0xB, 0, 0);
        set_slot_value(0x69, -1);
        obj->unk4C = part_drop_wait;
    }
}

/* Init for an appear object with no pending entry (unk80 == 0): starts sprite action 0xA and sets its callback to obj_appear_sprite. */
void obj_init_unindexed(struct AppearObj *obj)
{
    if (obj->unk80 == 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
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
        start_motion(obj);
        sprite_set_action(obj, 9, 0, 0);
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

void appear_motion_obj_fall_step(struct AppearObj *obj);
void appear_motion_obj_orbit_step(struct AppearObj *obj);
void obj_orbit_step_fixed(struct AppearObj *obj);
/* Gives a newly appearing object its follow mode: on first use it picks a random mode (0-3) and direction, then
 * sets its position and motion for that mode: 0 and 1 fall beside a part of the world, 2 orbits the midpoint of
 * two world objects, 3 orbits at a fixed point. Sets slot 0xDB to -1 in each case. */
u32 obj_pick_follow_mode(struct AppearObj *obj)
{
    s32 followMode;
    s32 *centreX;

    if (obj->unk9C == 0)
    {
        obj->unk9C = 0x200;
        obj->unkA0 = mt19937_next() & 3;
        obj->unkA4 = mt19937_next() & 1;
    }
    obj->unkAC = 0;
    if (obj->unkA4 != 0)
    {
        obj->unk9C = -obj->unk9C;
    }
    followMode = obj->unkA0;
    switch (followMode)
    {
    case 0:
    case 1:
        obj->unk2C = ((struct WorldParts *)gWorld)->parts[followMode + 6] + 8;
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default(obj);
        obj->unkAC = 8;
        obj->unkA4 = obj->unk38;
        obj->unkA8 = obj->unk3C;
        obj->unk84 = *(s32 *)(*(u8 **)((u8 *)obj->unk2C + 0x28) + 0xD8);
        obj->unk88 = *(s32 *)(*(u8 **)((u8 *)obj->unk2C + 0x28) + 0xDC);
        obj->unkAE = obj->unk9C;
        obj->unk4C = appear_motion_obj_fall_step;
        set_slot_value(0xDB, -1);
        break;
    case 2:
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default(obj);
        centreX = &obj->unk84;
        {
            u8 *first;
            u8 *second;

            first = *(u8 **)(gWorld + 0x70);
            second = *(u8 **)(gWorld + 0x74);
            *centreX = (*(s32 *)(first + 0x40) + *(s32 *)(second + 0x40)) / 2;
            obj->unk88 = (*(s32 *)(first + 0x44) + *(s32 *)(second + 0x44)) / 2;
        }
        obj->unk8C = (obj->unk38 - obj->unk84) / 0x100;
        obj->unkAC = 8;
        obj->unk98 = 0;
        obj->unk4C = appear_motion_obj_orbit_step;
        set_slot_value(0xDB, -1);
        break;
    case 3:
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default(obj);
        obj->unk84 = obj->unk38 / 0x100 - 0x54;
        obj->unkAC = 8;
        obj->unk98 = 0;
        obj->unk4C = obj_orbit_step_fixed;
        set_slot_value(0xDB, -1);
        break;
    }
    return 1;
}

void obj_list_push_default(struct AppearObj *obj);
/*
 * Motion state set up by obj_pick_follow_mode (modes 0 and 1): the object flies along the line from
 * its start point (unkA4, unkA8) through the target point (unk84, unk88), moving unk9C per frame in x.
 * Past x = -32 px it turns round and flies back; back at the start it leaves the list, stops and
 * silences its sound (0xDB). Every 8 frames it drops a trail effect.
 */
void appear_motion_obj_fall_step(struct AppearObj *obj)
{
    s32 lineDx;
    s32 lineDy;
    s32 effectTimer;

    lineDx = obj->unkA4 - obj->unk84;
    lineDy = obj->unkA8 - obj->unk88;
    effectTimer = obj->unkAC - 1;
    obj->unkAC = effectTimer;
    if ((effectTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        obj->unkAC = 8;
    }

    /* x moves at constant speed, y follows the line */
    obj->unk10 -= obj->unk9C;
    obj->unk14 = lineDy * (obj->unk10 - obj->unkA4) / lineDx + obj->unkA8;

    if (obj->unk10 / 0x100 < -0x20)
    {
        /* off the left edge: turn round */
        obj_list_remove(obj);
        obj->unk9C = -obj->unk9C;
        obj_list_push_default(obj);
    }
    else if (obj->unk10 > obj->unkA4)
    {
        /* back where it started: done */
        obj_list_remove(obj);
        obj->unk4C = 0;
        sound_stop_song(0xDB);
    }
}

/*
 * Motion state set up by obj_pick_follow_mode (mode 2): the object circles the
 * point between the two heroes (unk84, unk88), radius unk8C px in x and 16 px
 * in y. Its angle (unk98, 0x100 per sine-table step) moves unk9C per frame;
 * after a full turn either way it leaves the list, stops and silences its
 * sound (0xDB). Every 8 frames it drops a trail effect (0x27A9 once past half
 * a turn, 0x27B2 before).
 */
void appear_motion_obj_orbit_step(struct AppearObj *obj)
{
    s32 angle;
    s32 cos;
    s32 sin;
    s32 trailTimer;

    angle = (obj->unk98 / 0x100) & 0xFF;
    trailTimer = obj->unkAC - 1;
    obj->unkAC = trailTimer;
    if ((trailTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        obj->unkAC = 8;
    }
    cos = gCosineTable[angle];
    obj->unk10 = (cos / 0x40) * obj->unk8C + obj->unk84;
    sin = gSineTable[angle];
    obj->unk14 = (sin / 0x40) * 0x10 + obj->unk88;
    obj->unk98 += obj->unk9C;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->unk98 + 0x10000) > 0x20000)
    {
        obj_list_remove(obj);
        obj->unk4C = 0;
        sound_stop_song(0xDB);
    }
}

void obj_list_remove(struct AppearObj *obj);
void sound_stop_song(u32 song);
/*
 * Motion state set up by obj_pick_follow_mode (mode 3), like appear_motion_obj_orbit_step but
 * around the fixed point (84, 108) px: radius unk84 px in x (its start x minus 84) and 32 px in
 * y. Its angle (unk98, 0x100 per sine-table step) moves unk9C per frame; after a full turn
 * either way it leaves the list, stops and silences its sound (0xDB). Every 8 frames it drops a
 * trail effect (0x27A9 once past half a turn, 0x27B2 before).
 */
void obj_orbit_step_fixed(struct AppearObj *obj)
{
    s32 angle;
    s32 cos;
    s32 sin;
    s32 trailTimer;

    angle = (obj->unk98 / 0x100) & 0xFF;
    trailTimer = obj->unkAC - 1;
    obj->unkAC = trailTimer;
    if ((trailTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, obj);
        }
        obj->unkAC = 8;
    }
    cos = gCosineTable[angle];
    obj->unk10 = (cos / 0x40) * obj->unk84 + (84 << 8);
    sin = gSineTable[angle];
    obj->unk14 = (sin / 0x40) * 0x20 + (108 << 8);
    obj->unk98 += obj->unk9C;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->unk98 + 0x10000) > 0x20000)
    {
        obj_list_remove(obj);
        obj->unk4C = NULL;
        sound_stop_song(0xDB);
    }
}

/* One frame of the straight move obj_integrate_and_speed sets up: moves the position (unk10/14/18)
 * the fraction step / remaining of the way to the target (unk84/88/8C), where remaining (unk80) is
 * the distance still to go and step (unk7E) the distance per frame, then counts remaining down.
 * Returns 1 once there was no distance left at the start of the frame. */
s32 obj_step_toward_target_081350A0(struct AppearObj *obj)
{
    s32 remaining = obj->unk80;
    s32 dx = obj->unk84 - obj->unk10;
    s32 dy = obj->unk88 - obj->unk14;
    s32 dh = obj->unk8C - obj->unk18;
    s32 step = obj->unk7E;

    if (remaining < step)
    {
        step = remaining;
    }
    if (dx != 0)
    {
        obj->unk10 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, remaining);
    }
    if (dy != 0)
    {
        obj->unk14 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, remaining);
    }
    if (dh != 0)
    {
        obj->unk18 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dh * step, remaining);
    }
    obj->unk80 -= step;
    if (remaining != 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a motion: when flag 0x20 is clear the target is taken relative to the
 * object's position. If no index was preset, the index comes from the distance to
 * the target (a quarter of the way there) divided by motionSpeed. Then the motion
 * is armed: speed and start cleared, progress at 1.0 (0x100). */
void obj_integrate_and_speed(struct MotionObj *m)
{
    s32 motionIndex = m->motionStart << 8;
    s32 tx = m->tgtX;
    s32 ty = m->tgtY;
    s32 th = m->tgtH;

    if (!(m->flags & 0x20))
    {
        tx += m->x;
        ty += m->y;
        th += m->h;
    }
    m->tgtX = tx;
    m->tgtY = ty;
    m->tgtH = th;
    if (motionIndex == 0)
    {
        s32 dist;

        tx = (tx - m->x) / 4;
        ty = (ty - m->y) / 4;
        th = (th - m->h) / 4;
        dist = ((s32 (*)(s32))gMathRoutines)(tx * tx + ty * ty + th * th);
        motionIndex = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dist << 6, m->motionSpeed / 16);
    }
    m->index = motionIndex;
    *(s8 *)&m->flags &= ~0x20;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->motionProgress = 0x100;
}

/* Advances the object's height by one frame: the accumulator takes the
 * per-frame speed, and the height is base + accumulator, clamped at the
 * limit. Returns 1 once the limit is reached (and stops the speed). */
u32 obj_step_accum_clamp(struct AppearObj *obj)
{
    s16 accum;
    s32 height;

    obj->unk92 = obj->unk92 + obj->unk94;
    accum = obj->unk92;
    height = obj->unk40 + accum;
    obj->unk18 = height;
    if (obj->unk98 < height)
    {
        return 0;
    }
    obj->unk18 = obj->unk98;
    obj->unk94 = 0;
    return 1;
}

/* Each frame the appearing object's part tracks its target: if the part's slot (+0xEC) is -1 it
 * walks toward the first target record (+0x138) when that record's flag (+0x226) is set; otherwise
 * it walks toward the record at -0x128 when the flag at -0x3A is set. */
void sub_08135290(struct AppearObj *obj)
{
    u8 *part;

    part = obj->unk28;
    if (*(s16 *)(part + 0xEC) == -1)
    {
        if (*(s16 *)(part + 0x226) != 0)
        {
            obj_track_target(part + 0x138);
        }
    }
    else
    {
        if (*(s16 *)(part - 0x3A) != 0)
        {
            obj_track_target(part - 0x128);
        }
    }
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

/* Replaces the item's sprite with a new one from the given bank and index, plays record anim on it and gives all four of its priority fields prio. */
void item_attach_sprite_8(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    struct FxBits1FLow *bits;

    release_item_8(sub);
    sub->unk1C = anim;
    sub->unk08 = create_obj_de4(bank, index, with_size, -1, -1, -1, -1);
    obj_load_record(sub->unk08, anim, -1, 0, 0);
    sprite_update_cd0(sub->unk08);
    bits = (struct FxBits1FLow *)sub->unk08;
    bits->d = prio;
    bits->c = prio;
    bits->b = prio;
    bits->a = prio;
    ((struct FxRecE *)sub->unk08)->unkE = 0;
}

struct RecFlags11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Advances a sub-object's animation: when its mode or frame position changed, loads the sprite
   record for the current mode and frame (frame byte: low 7 bits the record, top bit the mirror flag). */
void anim_update_frame(struct AnimSub *sub)
{
    u8 *recordBases = (u8 *)sub->unk14;

    if (recordBases != NULL)
    {
        u8 *frames = (u8 *)sub->unk10;

        if (frames != NULL && (*((s8 *)sub + 0x1C) != *((s8 *)sub + 0x1D) || (sub->unk1E >> 8) != (sub->unk20 >> 8)))
        {
            s32 mode = *((s8 *)sub + 0x1C);

            if (mode <= 3)
            {
                if (mode >= 0)
                {
                    register u32 frame asm("r3") = frames[sub->unk1E >> 8];
                    u32 record = 0x7F & frame;
                    u32 mirror = frame >> 7;

                    obj_load_record(sub->unk08, record + recordBases[mode], 0, sub->unk38, sub->unk3C);
                    ((struct RecFlags11 *)sub->unk08)->bit6 = mirror;
                    if (*((s8 *)sub + 0x1C) == 0)
                        sub->unk23 = 1;
                }
            }
            *((u8 *)sub + 0x1D) = *((u8 *)sub + 0x1C);
            sub->unk20 = sub->unk1E;
        }
    }
}

/* Places the sub's sprite record from its 8.8 fixed-point position, minus the origin offset (off_x, off_y),
 * copies that position to the linked record if there is one, then applies the sub's Y offset and sets unk0E. */
void anim_place_record(struct AnimSub *sub, s32 off_x, s32 off_y)
{
    s32 y;

    sub->unk08->unk00 = sub->unk28 / 256 - off_x;
    y = sub->unk2C + sub->unk30;
    sub->unk08->unk02 = y / 256 - off_y;
    if (sub->unk0C != NULL)
    {
        sub->unk0C->unk00 = sub->unk08->unk00;
        sub->unk0C->unk02 = sub->unk08->unk02;
    }
    sub->unk08->unk02 += sub->unk34 / 256;
    sub->unk08->unk0E = sub->unk24 - (sub->unk30 / 256 - 0x400);
}

/* One frame of the scene's object list: runs every object's update (its vt40 slot 10 function), updates
   the list, sorts it with the copied sort routine (gUnk_03000D48), then calls the copied emit routine
   (gUnk_03000D4C) to write the objects' OAM entries and keeps the pointer it returns in sys + 0x880. */
void scene_obj_list_pass(struct ObjList *head)
{
    struct ListObj *obj;
    struct ListOwner *list;
    void **emitHook;
    u8 *sys;
    u32 owner;

    for (obj = (struct ListObj *)head->head; obj != NULL; obj = (struct ListObj *)obj->link.next)
    {
        obj->vt40->slot10.fn((u8 *)obj + obj->vt40->slot10.offset);
    }
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)((list = (struct ListOwner *)gUnk_0203FFB8)->owner,
        list->owner + 0xA14);
    emitHook = (void **)&gUnk_03000D4C;
    owner = list->owner;
    sys = (u8 *)gSys;
    *(u32 *)(sys + 0x880) = ((u32 (*)(u32, u32))*emitHook)(owner, *(u32 *)(sys + 0x880));
}

/* Returns how many entries the object list holds (its count field). */
u32 list_get_head_tail_count(struct ObjList *list)
{
    return list->count;
}

/* Returns the last node of the object list (its tail). */
struct ListNode *sub_081354D0(struct ObjList *list)
{
    return list->tail;
}

/* Returns the first node of the object list (its head). */
struct ListNode *sub_081354D4(struct ObjList *list)
{
    return list->head;
}

/* Returns 1 when node is in the list's chain of nodes from head, 0 otherwise. */
u32 list_contains_node(struct ObjList *list, struct ListNode *node)
{
    struct ListNode *cur = list->head;
    while (cur != NULL)
    {
        if (cur == node)
        {
            return 1;
        }
        cur = cur->next;
    }
    return 0;
}

/* Empties list by unlinking nodes from the head one at a time until none are left. Each
 * unlink fixes up the neighbours' prev/next links and the list's head and tail, and drops the count. */
void list_drain(struct ObjList *list)
{
    struct ListNode *node;

    while (list->head != NULL)
    {
        node = list->head;
        if (list_contains_node(list, node))
        {
            if (node->prev != NULL)
            {
                if (node->next != NULL)
                {
                    node->prev->next = node->next;
                    node->next->prev = node->prev;
                }
                else
                {
                    node->prev->next = NULL;
                    list->tail = node->prev;
                }
            }
            else
            {
                if (node->next != NULL)
                {
                    node->next->prev = NULL;
                    list->head = node->next;
                }
                else
                {
                    list->tail = NULL;
                    list->head = NULL;
                }
            }
            list->count--;
        }
    }
}

/* Unlinks node from list if the list holds it, fixing up head and tail, and decrements the count. */
void list_remove_node(struct ObjList *list, struct ListNode *node)
{
    if (list_contains_node(list, node))
    {
        if (node->prev != NULL)
        {
            if (node->next != NULL)
            {
                node->prev->next = node->next;
                node->next->prev = node->prev;
            }
            else
            {
                node->prev->next = NULL;
                list->tail = node->prev;
            }
        }
        else
        {
            if (node->next != NULL)
            {
                node->next->prev = NULL;
                list->head = node->next;
            }
            else
            {
                list->tail = NULL;
                list->head = NULL;
            }
        }
        list->count--;
    }
}

/* Appends node to the tail of list unless the list already holds it; the count goes up by one. */
void sub_08135590(struct ObjList *list, struct ListNode *node)
{
    if (!list_contains_node(list, node))
    {
        if (list->head == NULL)
        {
            node->next = NULL;
            node->prev = NULL;
            list->tail = node;
            list->head = node;
        }
        else
        {
            list->tail->next = node;
            node->prev = list->tail;
            node->next = NULL;
            list->tail = node;
        }
        list->count++;
    }
}

/* Empties the list (its vtable is reset to gVtDe08 first) and, when flags bit 0 is set, frees the list
 * object itself. */
void obj_list_drain_free(struct ObjList *obj, u32 flags)
{
    obj->vtable = gVtDe08;
    list_drain(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up an empty object list: vtable gVtDe08, no head or tail, count 0. */
void init_obj_list_vt_de08(struct ObjList *list)
{
    list->vtable = gVtDe08;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

/* Returns 1 when the sub has nothing going on: no unk18 pointer, or its unk22 count is 0. Else 0. */
u32 obj_is_idle_08135604(struct AnimSub *sub)
{
    if (sub->unk18 == NULL)
    {
        return 1;
    }
    if (sub->unk22 == 0)
    {
        return 1;
    }
    return 0;
}

static inline void item_load_record(struct ItemObj *item, s32 record, s32 b, u32 c, u32 d)
{
    obj_load_record(item, record, b, c, d);
}

// Picks the animation record for the zone the sub's position is in. Zones 0-2 load
// the zone's record on the item when it differs from the current one and keep the
// sprite updated; zone 3 (past the last threshold) releases the item's slots.
void obj_zone_update(struct AnimSub *sub)
{
 struct ItemObj *item = sub->unk0C;
 if (item != NULL) {
  s32 zone = 0;
  const s32 *zoneTable = gZoneTable;
  s32 pos = sub->unk34;
  register s32 cbArg asm("r5") = 0;
  if (pos < zoneTable[0]) {
   if (item->unk21 != zoneTable[1]) item_load_record(item, zoneTable[1], -1, 0, 0);
   sprite_update_cd0(sub->unk0C);
  } else if ((zone = 1), pos < zoneTable[2]) {
   if (item->unk21 != zoneTable[3]) item_load_record(item, zoneTable[3], -1, 0, cbArg);
   sprite_update_cd0(sub->unk0C);
  } else if ((zone = 2), pos < zoneTable[4]) {
   if (item->unk21 != zoneTable[5]) item_load_record(item, zoneTable[5], -1, 0, cbArg);
   sprite_update_cd0(sub->unk0C);
  } else zone = 3;
  if (zone > 2) obj_release_slots(sub->unk0C);
 }
}

/* Refreshes an animated sub-object: advances its frame, updates the record it shows for its zone, and
 * places it on screen with no offset. Always returns 0. */
u32 anim_refresh(struct AnimSub *sub)
{
    anim_update_frame(sub);
    obj_zone_update(sub);
    anim_place_record(sub, 0, 0);
    return 0;
}

/* Entry point the animation task calls each frame: runs anim_refresh on the sub-object. Returns 0. */
u32 anim_refresh_entry(struct AnimSub *sub)
{
    return anim_refresh(sub);
}

/* Returns the sub's 8-bit field at 0x1C (set by sub_081356DC). */
u8 obj_field_accessors_10_30(struct AnimSub *sub)
{
    return sub->unk1C;
}

/* Sets the sub's position (unk38 = x, unk3C = y) that obj_load_record uses to place the record on screen. */
void sub_081356D4(struct AnimSub *sub, u32 x, u32 y)
{
    sub->unk38 = x;
    sub->unk3C = y;
}

/* Setter for the byte at AnimSub.unk1C (its meaning is not known yet). */
void sub_081356DC(struct AnimSub *sub, u8 value)
{
    sub->unk1C = value;
}

/* Returns the sub's bottom edge: y (unk2C) plus height (unk30). */
u32 sub_081356E0(struct AnimSub *sub)
{
    return sub->unk2C + sub->unk30;
}

// Returns the sub's height (unk30). sub_08135708 sets it together with the x (unk28) and y (unk2C) position.
u32 sub_081356EC(struct AnimSub *sub)
{
    return sub->unk30;
}

/* Returns the sub's y position (unk2C), the value sub_08135708 sets. */
u32 sub_081356F0(struct AnimSub *sub)
{
    return sub->unk2C;
}

/* Returns the sub's x position (unk28). Paired with sub_081356F0 (y) and sub_081356EC (h). */
u32 sub_081356F4(struct AnimSub *sub)
{
    return sub->unk28;
}

/* Copies the sub's position (unk28 x, unk2C y, unk30 h) into out[0..2]. */
void sub_081356F8(struct AnimSub *sub, u32 *out)
{
    out[0] = sub->unk28;
    out[1] = sub->unk2C;
    out[2] = sub->unk30;
}

/* Sets the sub's position: x (unk28), y (unk2C) and h (unk30), the values sub_081356F8 copies out. */
void sub_08135708(struct AnimSub *sub, u32 x, u32 y, u32 h)
{
    sub->unk28 = x;
    sub->unk2C = y;
    sub->unk30 = h;
}

/* Returns the sub's 16-bit field at 0x1E (set by sub_0813571C; sub_08135714 reads its high byte). */
u16 sub_08135710(struct AnimSub *sub)
{
    return sub->unk1E;
}

/* Returns the high byte of the sub's 16-bit field at 0x1E (set by sub_0813571C). */
u32 sub_08135714(struct AnimSub *sub)
{
    return sub->unk1E >> 8;
}

/* Sets the sub's 16-bit field at 0x1E (read back by sub_08135710). */
void sub_0813571C(struct AnimSub *sub, u16 value)
{
    sub->unk1E = value;
}

/* Sets AnimSub.unk1E (a 16-bit field) to the value in its high byte (value << 8). */
void sub_08135720(struct AnimSub *sub, u32 value)
{
    sub->unk1E = value << 8;
}

/* Sets the sub's 32-bit field at 0x10 (unk10). */
void sub_08135728(struct AnimSub *sub, u32 v)
{
    sub->unk10 = v;
}

/* Setter for AnimSub.unk14 (its meaning is not known yet). */
void sub_0813572C(struct AnimSub *sub, u32 value)
{
    sub->unk14 = value;
}

/* Releases the item sprite in sub's slot C (the one item_attach_sprite_c creates) and clears the slot.
   Does nothing when the slot is empty. */
void release_item_c(struct AnimSub *sub)
{
    if (sub->unk0C != NULL)
    {
        release_obj_131c(sub->unk0C);
        sub->unk0C = NULL;
    }
}

/* Frees the object record held in the sub's unk08 slot, if any, and clears the slot. */
void release_item_8(struct AnimSub *sub)
{
    if (sub->unk08 != NULL)
    {
        release_obj_131c(sub->unk08);
        sub->unk08 = NULL;
    }
}

void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);

/* Replaces the item sprite attached to sub: releases the old one, creates a sprite from (bank, index, withSize),
   loads record recordId into it, updates it, and sets its low two flag bits from p5&3. The sprite's unkE is set to -1. */
void item_attach_sprite_c(struct AnimSub *sub, u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags)
{
    release_item_c(sub);
    sub->unk0C = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record(sub->unk0C, recordId, -1, 0, 0);
    sprite_update_cd0(sub->unk0C);
    ((struct FxBits1FLow *)sub->unk0C)->a = flags & 3;
    ((struct FxRecE *)sub->unk0C)->unkE = 0xFFFF;
}

/* Resets an appear sub to its base state: no records or items attached, the two unknown-object init
 * tables set as its tables, the markers unk1C = -1 and unk1D = 0xFF, and every other field zero. */
void init_appear_obj_base(struct AnimSub *sub)
{
    sub->unk00 = 0;
    sub->unk04 = 0;
    sub->unk08 = NULL;
    sub->unk0C = NULL;
    sub->unk10 = (u32)gUnknownObjInitTableA;
    sub->unk14 = (u32)gUnknownObjInitTableB;
    sub->unk18 = NULL;
    sub->unk20 = 0;
    sub->unk1E = 0;
    sub->unk1D = 0xFF;
    sub->unk1C = -1;
    sub->unk24 = 0;
    sub->unk28 = 0;
    sub->unk2C = 0;
    sub->unk30 = 0;
    sub->unk34 = 0;
    sub->unk22 = 0;
    sub->unk23 = 0;
}

/* Frees the appear sub's two attached item objects (sprites at unk08 and unk0C), then the sub itself
 * when flags bit 0 is set. The sub's vtable is reset to gAppearSubClass first. */
void release_items_free(struct AnimSub *sub, u32 flags)
{
    sub->vtable = gAppearSubClass;
    release_item_8(sub);
    release_item_c(sub);
    if (flags & 1)
    {
        heap_free_b(sub);
    }
}

void item_attach_sprite_8(struct AnimSub *sub, u32 p1, u32 p2, u32 p3, u32 p4, u32 p5);
/* Sets up an appear sub as an item: vtable, base fields, then an item sprite from (bank, index, with_size) that
 * plays anim at priority prio. Returns sub. */
struct AnimSub *init_appear_sub_item(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    sub->vtable = gAppearSubClass;
    init_appear_obj_base(sub);
    item_attach_sprite_8(sub, bank, index, with_size, anim, prio);
    return sub;
}

/* Sets up an appear sub with the appear vtable and the base field values, and returns it. */
struct AnimSub *init_appear_sub_base(struct AnimSub *sub)
{
    sub->vtable = gAppearSubClass;
    init_appear_obj_base(sub);
    return sub;
}

/* Runs one frame of a brightness fade: counts obj->unk2 up, and while the fade runs writes the
 * BLDCNT effect for obj->unk0 (fade out from 16 for modes 0/2, fade in for 1/3) and the BLDY
 * level interpolated over obj->unk4 frames. Returns 1 once the fade is done. */
s8 blend_fade_step(struct ObjCallback8 *obj)
{
    u16 level;

    level = 0x10;
    if ((s8)blend_timer_done(obj) != 0)
    {
        return 1;
    }
    obj->unk2 = obj->unk2 + 1;
    switch (obj->unk0)
    {
    case 0:
    case 2:
        level = lerp_step_081359D8(0x10, 0, obj->unk4, obj->unk2);
        break;
    case 1:
    case 3:
        level = lerp_step_081359D8(0, 0x10, obj->unk4, obj->unk2);
        break;
    }
    REG_BLDCNT = gBldcntModeTable[obj->unk0];
    REG_BLDY = level;
    return (s8)blend_timer_done(obj);
}

/* Returns 1 once the blend has run for its full duration (elapsed >= duration), else 0. */
s8 blend_timer_done(struct ObjCallback8 *obj)
{
    if (obj->unk2 >= obj->unk4)
    {
        return 1;
    }
    return 0;
}

/* Starts a brightness fade on obj: mode (clamped to 0..3) picks the BLDCNT effect in
 * gBldcntModeTable, and frames is the fade length. With frames == 0 it runs one fade step at once. */
void sub_08135940(struct ObjCallback8 *obj, u16 mode, u16 frames)
{
    if (mode > 3)
    {
        mode = 3;
    }
    obj->unk0 = mode;
    obj->unk2 = 0;
    obj->unk4 = frames;
    if (frames == 0)
    {
        obj->unk4 = 1;
        blend_fade_step(obj);
    }
}

/* Resets an ObjCallback8's blend: BLDCNT mode 0 and elapsed frames 0, with the total set to 0x10 frames. Used by init_obj_callback_8. */
void sub_0813596C(struct ObjCallback8 *obj)
{
    obj->unk0 = 0;
    obj->unk2 = 0;
    obj->unk4 = 0x10;
}

/* Resets an ObjCallback8's vtable to the callback class. flags bit 0 also frees the object's memory. */
void obj_callback_8_free(struct ObjCallback8 *obj, u32 flags)
{
    obj->vtable = gAppearCallback8Class;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up an ObjCallback8 as a blend callback and starts a fade (mode, frames) on it, see sub_08135940. */
struct ObjCallback8 *init_obj_callback_8_timer(struct ObjCallback8 *obj, u16 mode, u16 frames)
{
    obj->vtable = gAppearCallback8Class;
    sub_08135940(obj, mode, frames);
    return obj;
}

/* Sets the callback class of obj and resets its state (sub_0813596C): counters cleared, unk4 = 0x10. Returns obj. */
struct ObjCallback8 *init_obj_callback_8(struct ObjCallback8 *obj)
{
    obj->vtable = gAppearCallback8Class;
    sub_0813596C(obj);
    return obj;
}

/* Linear interpolation from `from` to `to` over `steps` steps: returns from + (to - from) * step / steps.
 * steps is at least 1 and step is clamped to 0..steps, so the result stays between from and to.
 * The division goes through the BIOS-style routine at gMathRoutines. */
s32 lerp_step_081359D8(s32 from, s32 to, s32 steps, s32 step)
{
    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step >= steps)
    {
        step = steps;
    }
    return from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((to - from) * step, steps);
}

/* Eased interpolation from `from` to `to` over `steps` steps: at step `step` the value is
 * from + (to - from) * (3u^2 - 2u^3) with u = step / steps (smoothstep), so it starts and ends
 * slowly. step is clamped to 0..steps. The divisions go through the BIOS-style routine at
 * gMathRoutines. */
s32 interp_cubic_steps(s32 from, s32 to, s32 steps, s32 step)
{
    s32 off;
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 from3;
    s32 first;
    s32 second;

    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step >= steps)
    {
        step = steps;
    }
    off = (u32)iwram_div - (u32)iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide = (s32 (*)(s32, s32))((u8 *)divide + off);
    from3 = from * 3;
    first = divide(divide((to * 3 - from3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 = (s32 (*)(s32, s32))((u8 *)divide2 + off);
    second = divide2(divide2(divide2((from - to) * (step << 1), steps) * step, steps) * step, steps);
    return first + from + second;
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

// Copies the 16 entries of p into m, then resets p's callback word.
static inline void mat4_copy(struct Mat4 *m, struct Mat4 *p)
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
    mat4_copy(m, &out);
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
void mat4_apply_rotate_zxy(struct Mat4 *m, u32 angleX, u32 angleY, u32 angleZ)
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
void mat4_apply_rotate_yxz(struct Mat4 *m, u32 x, u32 y, u32 z)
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
