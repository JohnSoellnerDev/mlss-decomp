#include "global.h"
struct ObjCore
{
    u8 filler0[0xC];
    u16 unk0C;
    u8 filler0E[4];
    u8 unk12;
};
struct SubObj
{
    u16 unk00;
    u16 unk02;
    u8 filler04[0xE];
    u8 unk12;
};
// TileRing.cursor: where the next tile goes in the 32x32 ring
struct RingCursor
{
    u8 col : 5;
    u8 row : 5;
    u8 rest : 6;
    u8 filler2[2];
};

struct TileRing
{
    u16 ring[0x400];
    struct RingCursor cursor;
    u16 *mapBuf;         /* the unpacked map (obj_setup_tiles) */
    u16 *srcMap;
    s32 unk80C;
    s32 unk810;
    s32 lastX;
    s32 lastY;
    u16 tileCol;
    u16 tileRow;
    u16 mapW;
    u16 mapH;
};

struct SceneObj
{
    struct ObjCore *core;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s16 unk14;
    u8 filler16[2];
    s16 unk18;
    u8 filler1A[2];
    u16 unk1C;
    u8 filler1E[6];
    u8 unk24;
    u8 unk25; /* kind: the pool lookups (pool_find_kind1_2) match objects by it */
    u8 unk26;
    u8 filler27;
    u8 unk28;
    u8 unk29;
    u8 filler2A[6];
    const void *unk30;
    u16 unk34;
    u16 unk36;
    u32 unk38;
    struct SceneObj *unk3C;
    struct SubObj *unk40;
    s32 unk44;
};
struct GameVars
{
    u8 filler0[0x1898];
    void *unk1898[0x100];
    struct SceneObj *unk1C98;
    u8 filler1C9C[0x1CAC - 0x1C9C];
    void *unk1CAC;
    u8 filler1CB0[4];
    void *unk1CB4;
    s32 unk1CB8;
    s32 unk1CBC;
    u8 filler1CC0[4];
    u16 unk1CC4;
    u8 filler1CC6[0x1F20 - 0x1CC6];
    u8 unk1F20;
    u8 filler1F21[7];
    s16 unk1F28;
    u16 unk1F2A;
};


struct SpriteObj
{
    u16 x;
    u16 y;
    u16 unk04;
    u16 unk06;
    u8 filler08[4];
    u16 unk0C;
    u16 unk0E;
    u8 filler10[2];
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 unk1F;
    u8 filler20;
    u8 unk21;
};

struct Attr1F
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct Bits12Field
{
    u8 b0 : 1;
    u8 mode : 2;
};

struct ClassVt
{
    u8 filler0[8];
    s16 thisOffset;
    u16 filler0A;
    void (*fn0C)(void *self, u32 mode);
};

/* One object's init data from the level table; obj_init_from_record copies it into the TransObj. */
struct InitRecord
{
    s16 x;      /* pixels; the object keeps 8.8 fixed point */
    s16 y;
    u8 unk4;    /* -> obj->filler27[1] */
    u8 unk5;    /* -> obj->filler27[2] */
    u8 unk6;    /* -> obj->unk26 */
    u8 unk7;    /* sprite bank -> obj->filler27[0] */
    u8 unk8;    /* sprite id (0xFF: none) -> obj->filler27[3] */
    u8 unk9;    /* animation -> obj->filler27[4] */
    u8 unkA;    /* the sprite's unk0E -> obj->filler27[5] */
    u8 unkB;    /* 2-bit value for the sprite's unk1F -> obj->filler27[6] */
    u8 unkC;    /* -> obj->filler25 */
};

struct ChildPtrs
{
    void *c00;
    void *c04;
    void *c08;
    void *c0C;
};

struct ObjClass
{
    u8 filler0[0x30];
    s16 thisOffset30;
    u16 filler32;
    void (*fn34)(void *self);
    s16 thisOffset38;
    u16 filler3A;
    void (*fn3C)(void *self);
};

struct ChildRec
{
    void *unk00;
    const void *klass04;
    u8 filler08[0x18 - 0x08];
    const void *vt18;
};

struct CamPos
{
    s32 x;
    s32 y;
};

struct TransObj
{
    struct SpriteObj *sprite;
    s32 posX;
    s32 posY;
    s32 prevX;
    s32 prevY;
    s16 speedX;
    u8 filler16[2];
          s16 speedY;
      u8 unk1A;     /* set to 1 (speed down) or 2 (speed up) by obj_add_speed_y */
      u8 unk1B;     /* timer, set to 100 by obj_add_speed_y */
      u16 unk1C;    /* acceleration X per frame */
      u8 filler1E[2];
      u16 unk20;    /* acceleration Y per frame */
      u8 filler22[2];
    u8 state;
    u8 filler25;
    u8 unk26;
    /* copied from the InitRecord by obj_init_from_record, used by obj_create_sprite:
     * [0] sprite bank, [3] sprite id (0xFF: none), [4] animation, [5] the sprite's unk0E,
     * [6] the 2-bit value put in all four fields of the sprite's unk1F; [1], [2] unknown */
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    const void *behavior;
    union
    {
        struct TransObj *child;
        struct SpriteObj *sprite;
        struct
        {
            s16 kind;
            u16 unk36;
        } pair;
    } slot34;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
    } slot38;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
        struct SpriteObj *sprite;
    } slot3C;
    union
    {
        u16 half;
        struct TransObj *child;
        struct SpriteObj *sprite;
    } slot40;
    s32 unk44;
};

struct LayerSetupRec
{
    u8 filler0[0x1C];
    u16 unk1C;
    u8 filler1E[2];
};
extern const struct LayerSetupRec gSceneLayerSetupTable[];

extern const u8 gClassE940[];
extern const u8 gClassE4e0[];
extern const u8 gClassE520[];
extern const u8 gClassE560[];
extern const u8 gClassE5a0[];
extern u8 *gUnk_03001020;
extern const u8 gClassE5e0[];
extern const u8 gClassE660[];
extern const u8 gTransitionChildVtableE820[];
extern const u8 gTransitionChildVtableE860[];
extern const u8 gTransitionChildVtableE6a0[];
extern const u8 gTransitionChildVtableE6e0[];
extern const u8 gTransitionChildVtableE720[];
extern const u8 gTransitionChildVtableE760[];
extern const u8 gTransitionChildVtableE8e0[];
extern const u8 gClassE620[];
extern const u8 gClassE7a0[];
extern const u8 gClassE7e0[];
extern const u8 gClassE440[];
extern const u8 gClassE480[];
extern const u8 gClassE4c0[];
extern const u8 gClassE430[];
extern const u8 gReleaseVtableE920[];
extern const u8 gClassE8a0[];
extern struct GameVars *gGamePtr;
void obj_set_sprite_kind(struct TransObj *obj, s16 kind);

u32 mt19937_next(void);
u32 view_coord(u32 a, s32 b);
void heap_free_b(void *p);
void task_insert(void *node, u8 kind);
void obj_reset_e920(struct ChildRec *obj);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *transition_children_obj_init_scan_pool(void *obj, u8 *game);
void obj_free_ptr_fields_d(void *p);
extern const u8 gTransitionTagPhaz[];
void release_obj_131c(void *sprite);
void obj_release_slots(void *sprite);
void sprite_update_cd0(void *sprite);
void sprite_set_pos_rel_cam(struct TransObj *obj, struct CamPos *cam);
void obj_move_by_speed(struct TransObj *obj, s32 dy);
void obj_reset(struct TransObj *obj, u32 flags);
struct SpriteObj *obj_get_sprite(struct TransObj *obj);
void obj_update_speed(struct TransObj *obj);
void obj_sync_sprites_a(struct TransObj *obj, struct CamPos *cam);
void obj_release_sprite(struct TransObj *obj);
struct TransObj *obj_init_from_record(struct TransObj *obj, u32 arg);
void obj_create_sprite(struct TransObj *obj, u32 zero);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);

/* Adds delta to the counter kept in speedY (it never goes below 0; obj_get_pos18 reads it back).
 * A negative delta sets unk1A to 1 and a positive one sets it to 2, with unk1B set to 100 either way. */
void obj_step_pos18(struct TransObj *obj, s16 delta)
{
    if (obj->speedY + delta < 0)
    {
        obj->speedY = 0;
    }
    else
    {
        obj->speedY = obj->speedY + delta;
    }
    if (delta < 0)
    {
        obj->unk1B = 100;
        obj->unk1A = 1;
    }
    else if (delta > 0)
    {
        obj->unk1B = 100;
        obj->unk1A = 2;
    }
}
/* Returns the object's vertical speed (TransObj.speedY, at +0x18). */
s16 obj_get_pos18(struct TransObj *obj)
{
    return obj->speedY;
}

/* Stores value in speedY, but never a negative one: a negative value is stored as 0. */
void obj_store_nonneg_u16_18(struct TransObj *obj, s16 value)
{
    if (value < 0)
    {
        obj->speedY = 0;
    }
    else
    {
        obj->speedY = value;
    }
}
/* Releases the four child sprites of an object (c00, c04, c08, c0C; the null ones are skipped except
 * c0C), then frees the block itself when flags bit 0 is set. */
void obj_release_children_4(struct ChildPtrs *children, u32 flags)
{
    if (children->c00 != 0)
    {
        release_obj_131c(children->c00);
    }
    if (children->c04 != 0)
    {
        release_obj_131c(children->c04);
    }
    if (children->c08 != 0)
    {
        release_obj_131c(children->c08);
    }
    release_obj_131c(children->c0C);
    if (flags & 1)
    {
        heap_free_b(children);
    }
}

/* Moves a transition object one frame. Mode 3 and 4 hand the frame to the object's behavior (its fn34 or fn3C
 * callback, each on the sub-object at the given offset). Any other mode accelerates the object by its speed
 * (speedX and speedY gain unk1C and unk20 each frame) and moves it, and when it has fallen below the view's
 * bottom edge it is put back on that edge. */
s32 obj_move_dispatch(struct TransObj *obj, u32 ctx, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    s32 step = speed;
    s32 viewLimitY;

    if (mode == 3)
    {
        goto call_fn34;
    }
    if (mode == 4)
    {
        goto call_fn3c;
    }
    obj->speedX = obj->speedX + obj->unk1C;
    step = (s16)speed;
    step += obj->unk20;
    obj->speedY = obj->speedY + step;
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
    viewLimitY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
    if (obj->posY > viewLimitY)
    {
        obj->posY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
    }
    goto done;

call_fn34:
    klass = obj->behavior;
    klass->fn34((u8 *)obj + klass->thisOffset30);
    goto done;

call_fn3c:
    klass = obj->behavior;
    klass->fn3C((u8 *)obj + klass->thisOffset38);

done:
    return 0;
}

/* Switches obj to the gClassE4e0 class, then resets it. flags bit 0 also frees obj (see obj_reset). */
void set_class_e4e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE4e0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its behavior to gClassE4e0,
 * stores kind in its slot pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e4e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gClassE4e0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Empty placeholder method: does nothing. */
void stub_nop_0815fbf4(void)
{
}

/* Frame dispatch for the children of a transition object, by mode. Mode 3 calls the behavior's
 * fn34 on its sub-object (at thisOffset30); mode 4 calls fn3C on the sub-object at thisOffset38
 * and then sets the object's state to 1. Other modes do nothing. */
s32 transition_children_obj_dispatch_by_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 mode)
{
    const struct ObjClass *klass;
    void *sub;

    switch (mode)
    {
    case 3:
        klass = obj->behavior;
        sub = (u8 *)obj + klass->thisOffset30;
        klass->fn34(sub);
        break;
    case 4:
        klass = obj->behavior;
        sub = (u8 *)obj + klass->thisOffset38;
        klass->fn3C(sub);
        obj->state = 1;
        break;
    }
    return 0;
}

/* Gives a transition object the class-E560 behaviour table, then resets it with the given flags (see obj_reset). */
void set_class_e560(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE560;
    obj_reset(obj, flags);
}

/* Initialises obj from the init record at recAddr, gives it the class-E560 behaviour table with the given kind, creates its sprite, and returns obj. */
struct TransObj *set_class_e560_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->behavior = gClassE560;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives the transition object the E520 behaviour table, then resets it (obj_reset; arg is its flags). */
void set_class_e520(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE520;
    obj_reset(obj, flags);
}

/* Sets up a class E520 transition object from the level record at recAddr, with the given drift
 * speed. Its start position is kept in slot38/slot3C, and the object gets its sprite. */
struct TransObj *set_class_e520_ex(struct TransObj *obj, u32 recAddr, u16 speed)
{
    s32 startX;
    s32 startY;

    obj_init_from_record(obj, recAddr);
    obj->behavior = gClassE520;
    obj->slot34.pair.kind = speed;
    startX = obj->posX;
    startY = obj->posY;
    obj->slot38.word = startX;
    obj->slot3C.word = startY;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Gives a transition object the E5A0 behavior and resets it with the given flags (see obj_reset). */
void set_class_e5a0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE5a0;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E5A0 behaviour table with the given kind, creates its sprite, and returns obj. */
struct TransObj *set_class_e5a0_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->behavior = gClassE5a0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Applies a mode change to a transition object: mode 3 runs its class's fn34 hook and sets state 1,
 * mode 4 releases its sprite, mode 0xC sets state 2. Any other mode runs the step for the current
 * state: state 1 puts posY on the ground under posX (view_coord), state 2 sets sprite kind 0x3C and
 * sprite mode 1. Always returns 0. */
s32 obj_set_state_by_mode(struct TransObj *obj, u32 ctx, u16 speed, u32 unused, u8 mode)
{
    const struct ObjClass *klass;
    struct SpriteObj *sprite;

    switch (mode)
    {
    case 3:
        klass = obj->behavior;
        klass->fn34((u8 *)obj + klass->thisOffset30);
        obj->state = 1;
        break;
    case 4:
        obj_release_sprite(obj);
        break;
    case 0xc:
        obj->state = 2;
        break;
    default:
        switch (obj->state)
        {
        case 0:
            break;
        case 1:
            obj->posY = (s32)(view_coord(ctx, obj->posX) << 16) >> 8;
            break;
        case 2:
            obj_set_sprite_kind(obj, 0x3c);
            sprite = obj_get_sprite(obj);
            ((struct Bits12Field *)&sprite->unk12)->mode = 1;
            break;
        }
    }
    return 0;
}

/* Gives a transition object the E5e0 class and resets it with the given flags (see obj_reset). */
void set_class_e5e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE5e0;
    obj_reset(obj, flags);
}

/* Sets up a transition object from the init record at recAddr, gives it the E5e0 behavior and the sprite
 * kind, then creates its sprite. Returns obj. */
struct TransObj *set_class_e5e0_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->behavior = gClassE5e0;
    obj->slot34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object's own sprite relative to the camera, then the sprite in its slot34 (the child's sprite) at the same place. */
void transition_children_obj_sync_sprite_pos(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot34.sprite != 0)
    {
        obj->slot34.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot34.sprite->y = (-cam->y + obj->posY) >> 8;
    }
}

/* Gives the object the E620 class. A child object it already holds is released first, then the
 * object is reset with flags. */
void set_class_e620(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE620;
    if (obj->slot34.child != 0)
    {
        release_obj_131c(obj->slot34.child);
        obj->slot34.child = 0;
    }
    obj_reset(obj, flags);
}

/* In state 1, this char checks the two chars in the scene's slots 0x1C98 and 0x1C9C: each one this
 * char is left of goes to state 6, and when both are, this char goes to state 2. Returns 1 when this
 * char is already in state 2. */
s32 obj_check_chars(struct TransObj *obj)
{
    struct TransObj *other;
    s32 behind;

    s32 state = obj->state;

    if (state == 1)
    {
        goto phase_one;
    }
    if (state <= 1)
    {
        goto ret_zero;
    }
    if (state == 2)
    {
        goto ret_one;
    }
    goto ret_zero;

phase_one:
    behind = 0;
    other = *(struct TransObj **)(gUnk_03001020 + 0x1C98);
    if (obj->posX - other->posX < 0)
    {
        behind = 1;
        other->state = 6;
    }
    other = *(struct TransObj **)(gUnk_03001020 + 0x1C9C);
    if (obj->posX - other->posX < 0)
    {
        behind += 1;
        other->state = 6;
    }
    if (behind > 1)
    {
        obj->state = 2;
    }
    goto ret_zero;

ret_one:
    return 1;

ret_zero:
    return 0;
}

/* Gives the object the E660 behaviour table, then resets it (obj_reset; flags is its flags). */
void set_class_e660(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE660;
    obj_reset(obj, flags);
}

/* Initialises obj from record, gives it the class-E660 behaviour table with the given kind, sets its state to 1, and returns obj. */
struct TransObj *set_class_e660_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->behavior = gClassE660;
    obj->slot34.pair.kind = kind;
    obj->state = 1;
    return obj;
}

/* Per-frame drift to the left: moves the object by its speed (slot34.pair.kind). Once it is more than
 * 0x2000 left of the scroll position, it wraps back to the right by a random 0x200..0x3FF (8.8 fixed point). */
u32 obj_drift_x(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    obj->posX -= obj->slot34.pair.kind;
    if (obj->posX - *scrollX < -0x2000)
    {
        obj->posX += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Finishes a TransObj's sprite: creates it, makes it 320 pixels wide and high when unk26 is 1, puts the
 * object at y 160 (8.8 fixed point, 0xA000), and runs the class's fn34 on its sub-block. */
void obj_finish_sprites(struct TransObj *obj)
{
    const struct ObjClass *cls;

    obj_create_sprite(obj, 0);
    if (obj->unk26 == 1)
    {
        obj_get_sprite(obj)->unk04 = 0x140;
        obj_get_sprite(obj)->unk06 = 0x140;
    }
    obj->posY = 0xA000;
    cls = obj->behavior;
    cls->fn34((u8 *)obj + cls->thisOffset30);
}

/* Gives a transition object the E820 child vtable as its behavior and resets it with the given flags (see obj_reset). */
void set_class_e820(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE820;
    obj_reset(obj, flags);
}

/* Sets up a transition child object from its record and kind: it gets the E820 behavior table, kind goes in
 * slot3C, slot34 and slot38 are cleared, and posX is moved on by a random 0x200-0x3FF px (8.8 fixed point). */
struct TransObj *set_class_e820_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->behavior = gTransitionChildVtableE820;
    obj->slot3C.half = kind;
    obj->slot34.pair.kind = 0;
    obj->slot38.half = 0;
    obj->posX += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 stub_return_zero_0815ffac(void)
{
    return 0;
}

/* Gives a transition child object the E860 behaviour table, then resets it from animation record `record`. */
void set_class_e860(struct TransObj *obj, u32 record)
{
    obj->behavior = gTransitionChildVtableE860;
    obj_reset(obj, record);
}

/* Initialises obj from its init record, gives it the gTransitionChildVtableE860 class and stores kind in its slot pair. Returns obj. */
struct TransObj *obj_set_class_e860_val(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gTransitionChildVtableE860;
    obj->slot34.pair.kind = kind;
    return obj;
}

/* Switches obj to the gClassE8a0 class (sibling of set_class_e380): its child, if it has one, runs its mode-3 handler,
 * then obj is reset with flags. */
void set_class_e8a0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->behavior = gClassE8a0;
    child = obj->slot34.child;
    if (child != 0)
    {
        const struct ClassVt *vt = child->behavior;

        vt->fn0C((u8 *)child + vt->thisOffset, 3);
    }
    obj_reset(obj, flags);
}

/* Prepares a transform object for drawing by placing its sprite relative to the camera. */
void obj_prepare(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition child object the E6A0 behaviour table, then resets it from animation record `record`. */
void set_class_e6a0(struct TransObj *obj, u32 record)
{
    obj->behavior = gTransitionChildVtableE6a0;
    obj_reset(obj, record);
}

/* Initialises a transition object from its init record, makes it a child with the
 * gTransitionChildVtableE6a0 behavior, stores kind in its slot pair and resets its state. Returns obj. */
struct TransObj *set_class_e6a0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gTransitionChildVtableE6a0;
    obj->slot34.pair.kind = kind;
    obj->state = 0;
    return obj;
}

/* Places the object on screen relative to the camera (sprite_set_pos_rel_cam). */
void obj_prepare_2(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives the object the E6E0 transition-child behaviour table, then resets it (obj_reset; flags is its flags). */
void set_class_e6e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE6e0;
    obj_reset(obj, flags);
}

/* Sets up a transition child from its init record in the level table, gives it the
 * e6e0 behaviour and the given kind, and creates its sprite. An object whose unk26 is 0
 * has its sprite parked at the fixed position 0x120, 0x120. Returns obj. */
struct TransObj *set_class_e6e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gTransitionChildVtableE6e0;
    obj->slot34.pair.kind = kind;
    obj->state = 0;
    obj_create_sprite(obj, 0);
    if (obj->unk26 == 0)
    {
        obj->sprite->unk04 = 0x120;
        obj->sprite->unk06 = 0x120;
    }
    return obj;
}

/* Gives a transition child the E720 class and resets it with the given flags (see obj_reset). */
void set_class_e720(struct TransObj *obj, u32 flags)
{
    obj->behavior = gTransitionChildVtableE720;
    obj_reset(obj, flags);
}

/* Sets up a transition child as class E720 from its init record (record), with kind stored in the
 * pair at slot34. The child starts in state 2 and gets its sprite. Returns obj. */
struct TransObj *set_class_e720_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gTransitionChildVtableE720;
    obj->slot34.pair.kind = kind;
    obj->slot34.pair.unk36 = 0;
    obj->slot38.half = 0;
    obj->state = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Moves obj into state 3: sets its speedY to 100, stores -arg in unk20, clears slot38 and the sprite's unk0C. */
void obj_init_state3(struct TransObj *obj, s32 arg)
{
    obj->speedY = 0x64;
    obj->unk20 = -arg;
    obj->slot38.half = 0;
    obj_get_sprite(obj)->unk0C = 0;
    obj->state = 3;
}

/* Sets the object walking toward the lead character (the scene's entry at 0x1C98): it turns to
   face that side at speed 0x200 (or -0x200), stops vertically, and goes into state 1. Its sprite
   is switched to kind 0x16 first if it has one. */
void obj_set_dir_to_char_a(struct TransObj *obj)
{
    struct TransObj *leadChar;

    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 0x16);
        obj_get_sprite(obj)->unk0C = 0;
    }
    leadChar = *(struct TransObj **)(gUnk_03001020 + 0x1C98);
    if (obj->posX > leadChar->posX)
    {
        obj->speedX = 0x200;
    }
    else
    {
        obj->speedX = -0x200;
    }
    obj->speedY = 0;
    obj->state = 1;
}

/* Gives a transition child object the E760 behaviour table, then resets it from animation record `record`. */
void set_class_e760(struct TransObj *obj, u32 record)
{
    obj->behavior = gTransitionChildVtableE760;
    obj_reset(obj, record);
}

/* Initialises a transition child from its init record, with the given kind, and creates its sprite. */
struct TransObj *set_class_e760_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->behavior = gTransitionChildVtableE760;
    obj->slot34.pair.kind = kind;
    obj->slot34.pair.unk36 = 0;
    obj->slot38.half = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object on screen relative to the camera, then copies its position onto its two
 * attached sprites: slot 3C (lowered 8 px below the object's centre) and slot 40 (same as the
 * object's own sprite). */
void obj_sync_sprites_a(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot3C.sprite != 0)
    {
        obj->slot3C.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot3C.sprite->y = ((-cam->y + obj->slot38.word) >> 8) + 8;
    }
    if (obj->slot40.sprite != 0)
    {
        obj->slot40.sprite->x = obj_get_sprite(obj)->x;
        obj->slot40.sprite->y = obj_get_sprite(obj)->y;
    }
}

/* Creates the object's sprite and sets its scale (unk04/unk06, 0x100 = full size) to 0xC0 (three quarters). */
void obj_finish_sprites_c0(struct TransObj *obj)
{
    obj_create_sprite(obj, 0);
    obj_get_sprite(obj)->unk04 = 0xC0;
    obj_get_sprite(obj)->unk06 = 0xC0;
}

/* Switches the object to the gClassE7a0 class: releases its two child
 * objects (slot40, then slot3C) and resets it with the given flags. */
void set_class_e7a0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE7a0;
    if (obj->slot40.child != 0)
    {
        release_obj_131c(obj->slot40.child);
        obj->slot40.child = 0;
    }
    if (obj->slot3C.child != 0)
    {
        release_obj_131c(obj->slot3C.child);
        obj->slot3C.child = 0;
    }
    obj_reset(obj, flags);
}

/* Places the object on screen relative to the camera, then copies its position onto its two attached
 * sprites: slot 40 (same as the object's own sprite) first, then slot 3C (lowered 8 px below the object's
 * centre). The sibling obj_sync_sprites_a does the same two steps in the other order. */
void obj_sync_sprites_b(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->slot40.sprite != 0)
    {
        obj->slot40.sprite->x = obj_get_sprite(obj)->x;
        obj->slot40.sprite->y = obj_get_sprite(obj)->y;
    }
    if (obj->slot3C.sprite != 0)
    {
        obj->slot3C.sprite->x = (-cam->x + obj->posX) >> 8;
        obj->slot3C.sprite->y = ((-cam->y + obj->slot38.word) >> 8) + 8;
    }
}

/* Gives obj the gClassE7e0 behaviour: releases its two child objects, then resets it with flags. */
void set_class_e7e0(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE7e0;
    if (obj->slot40.child != 0)
    {
        release_obj_131c(obj->slot40.child);
        obj->slot40.child = 0;
    }
    if (obj->slot3C.child != 0)
    {
        release_obj_131c(obj->slot3C.child);
        obj->slot3C.child = 0;
    }
    obj_reset(obj, flags);
}

/* Zeroes the u16 at +0x0C of obj's sprite (the field trans_reset_char resets too). */
void clear_child_u16_0c(struct TransObj *obj)
{
    obj->sprite->unk0C = 0;
}

/* Sets the object's horizontal speed from the current level's entry in gSceneLayerSetupTable (unk1C),
 * 0x64 less when filler25 is set, then moves the object to state 2. */
void sub_081602FC(struct TransObj *obj)
{
    s32 speed;

    if (obj->filler25 == 0)
    {
        speed = gSceneLayerSetupTable[*((u8 *)gUnk_03001020 + 0x1EA2)].unk1C;
    }
    else
    {
        speed = gSceneLayerSetupTable[*((u8 *)gUnk_03001020 + 0x1EA2)].unk1C - 0x64;
    }
    obj->speedX = speed;
    obj->state = 2;
}

/* Puts the object on the ground under its x: view_coord gives the height at posX, stored in 8.8 fixed
 * point in both unk44 and posY. Then the state becomes 9. */
void set_pos_from_view_coord(struct TransObj *obj, u32 view)
{
    s32 ground = (s16)view_coord(view, obj->posX) << 8;

    obj->unk44 = ground;
    obj->posY = ground;
    obj->state = 9;
}

/* Keeps the object on or above the ground height under it (view_coord, in 8.8 fixed point). The ground height
 * is also stored in unk44. If the object has sunk below it, it is snapped up and its speed is set from the move;
 * otherwise the normal speed update runs. */
void obj_update_y_limit(struct TransObj *obj, u32 view)
{
    s32 ground = (s16)view_coord(view, obj->posX) << 8;

    obj->unk44 = ground;
    if (obj->posY > ground)
    {
        s32 x;

        obj->posY = ground;
        x = obj->posX;
        obj->speedX = x - obj->prevX;
        obj->speedY = ground - obj->prevY;
        obj->prevX = x;
        obj->prevY = ground;
    }
    else
    {
        obj_update_speed(obj);
    }
}

/* Moves the object by its speed, with dy as an extra vertical offset (see obj_move_by_speed). */
void obj_apply_092c(struct TransObj *obj, u32 unused, s32 dy)
{
    obj_move_by_speed(obj, dy);
}

/* Clamps the object's Y position to maxY when it has gone past it (further down the screen); its vertical speed is stopped too. */
void clamp_max_reset_timer(struct TransObj *obj, s32 maxY)
{
    if (obj->posY > maxY)
    {
        obj->posY = maxY;
        obj->speedY = 0;
    }
}

/* Switches obj to the e8e0 class: installs its behaviour table, releases the sprite of its child
   (the child's class gets mode 3 first), then resets the object with flags. */
void set_class_e8e0(struct TransObj *obj, u32 flags)
{
    struct TransObj *child;

    obj->behavior = gTransitionChildVtableE8e0;
    if (obj->slot3C.child != 0)
    {
        obj_release_sprite(obj->slot3C.child);
        child = obj->slot3C.child;
        if (child != 0)
        {
            const struct ClassVt *vt = child->behavior;

            vt->fn0C((u8 *)child + vt->thisOffset, 3);
        }
    }
    obj_reset(obj, flags);
}

/* Initialises obj as a transition child of the e8e0 class from an init record (obj_init_from_record):
 * slot34 gets kind 0 in its pair's kind and the given kind in unk36, state and the other slots are
 * cleared, then the sprite is created. */
struct TransObj *set_class_e8e0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->behavior = gTransitionChildVtableE8e0;
    obj->state = 0;
    obj->slot34.pair.kind = 0;
    obj->slot34.pair.unk36 = kind;
    obj->slot40.half = 0;
    obj->slot3C.word = 0;
    obj->unk44 = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Starts the transition's child list: allocates its 0x1C-byte table, stores the child scan pool that
 * uses it at game+0x1E94, and frees the previous pool's pointer fields (game+0x1E8C). */
void transition_child_init(u8 *game)
{
    void *table = heap_alloc2(0x1C, 1, gTransitionTagPhaz, 0);

    *(void **)(game + 0x1E94) = transition_children_obj_init_scan_pool(table, game);
    obj_free_ptr_fields_d(*(void **)(game + 0x1E8C));
}

/* Sets the transition's child slot (game+0x1E94) to child; see transition_spawn_child. */
void store_at_1e94(u8 *game, void *child)
{
    *(void **)(game + 0x1E94) = child;
}

struct SceneObj *pool_find_kind1_2(struct GameVars *game, s32 kind)
{
    s32 i = 0;
    void **slot = game->unk1898;
    struct SceneObj *obj;

    /* Returns the first object in the game's object pool (unk1898, 0x100 slots) whose kind (unk25)
       is kind, or 0 if there is none. */
    for (; i <= 0xFF; i++)
    {
        obj = slot[0];
        if (obj != 0 && obj->unk25 == kind) return obj;
        slot++;
    }
    return 0;
}

void *obj_spawn_by_kind(void *game, u8 *spec);
/* Spawns an object of the kind described by spec in the first free slot of the game's object pool
   (unk1898, 0x100 entries), stores it there and returns it. */
void *sub_081604EC(struct GameVars *game, u8 *spec)
{
    s32 i;
    s32 slot;

    for (i = 0; i < 0x100; i++)
    {
        if (game->unk1898[i] == 0)
        {
            slot = i;
            goto found;
        }
    }
    slot = -1;
found:
    return game->unk1898[slot] = obj_spawn_by_kind(game, spec);
}

/* Index of the first empty slot in the game's object pool (GameVars.unk1898, 0x100 entries), or -1 if the pool is full. */
s32 pool_first_free_slot_3(struct GameVars *game)
{
    s32 slot;

    for (slot = 0; slot < 0x100; slot++)
    {
        if (game->unk1898[slot] == 0)
            return slot;
    }
    return -1;
}

extern void *gUnk_0300101C;
void transition_exit(void *obj, u32 task);
/*
 * Runs once per frame for the scroll effect: DMA3 copies the hblank line table
 * (gUnk_0300101C, its lines start at +4) into the registers, then calls the scene's
 * frame handler. If the handler returns 0, the transition is over and transition_exit tears it down.
 */
void game_dma3_scroll(struct GameVars *gv)
{
    vu32 *dma3;
    u8 *scene;
    u8 *handler;
    u32 done;

    dma3 = (vu32 *)0x040000D4;
    dma3[0] = gv->unk1CBC;
    dma3[1] = (u32)gUnk_0300101C + 4;
    dma3[2] = 0x84000140;
    (void)dma3[2];
    scene = *(u8 **)((u8 *)gv + 0x1E94);
    handler = *(u8 **)(scene + 4);
    done = ((u32 (*)(void *, void *))*(void **)(handler + 0x14))(scene + *(s16 *)(handler + 0x10), gv);
    if (done == 0 && gv != NULL)
    {
        transition_exit(gv, 3);
    }
}

/* Inserts a transition child task at priority kind and sets its class to gClassE430 (the scene's child
 * task class). Returns obj. */
struct ChildRec *init_vt_08cde430(struct ChildRec *obj, u8 kind)
{
    task_insert(obj, kind);
    obj->vt18 = gClassE430;
    return obj;
}

// Empty callback slot: does nothing. Its caller isn't identified yet, so it keeps the address-based name.
void stub_nop_08160640(void)
{
}

/* Release handler for objects of the E920 class: switches the object to gReleaseVtableE920, then
 * frees its memory when flags bit 0 (free) is set. */
void obj_class_e920_free(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E440 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e440(struct ChildRec *obj)
{
    obj_reset_e920(obj);
    obj->klass04 = gClassE440;
    return obj;
}

/* Empty callback: a slot in a handler table that does nothing. */
void stub_nop_0816067c(void)
{
}

/* Destructor for a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0 is set. */
void obj_class_e920_free_2(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_081606a0(void)
{
}

/* Resets the child's class to gReleaseVtableE920. When flags bit 0 is set, also frees the child. */
void obj_class_e920_free_3(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E480 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e480(struct ChildRec *obj)
{
    obj_reset_e920(obj);
    obj->klass04 = gClassE480;
    return obj;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081606dc(void)
{
}

/* Releases a ChildRec: sets its class to gReleaseVtableE920, then frees the object when flags bit 0 is set. */
void obj_class_e920_free_4(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Empty placeholder method: does nothing. */
void stub_nop_08160700(void)
{
}

/* Releases a child record: resets its class pointer (klass04) to gReleaseVtableE920, and frees the
 * record itself when flags bit 0 is set. */
void obj_class_e920_free_5(struct ChildRec *obj, u32 flags)
{
    obj->klass04 = gReleaseVtableE920;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Resets a child record and gives it the E4C0 class (its klass04 vtable pointer). Returns the record. */
struct ChildRec *init_child_e4c0(struct ChildRec *child)
{
    obj_reset_e920(child);
    child->klass04 = gClassE4c0;
    return child;
}

/* Sets up a TransObj from its level-table record: position (8.8 fixed point), speed and state
 * cleared, and the sprite fields copied for obj_create_sprite. */
struct TransObj *obj_init_from_record(struct TransObj *obj, u32 recAddr)
{
    struct InitRecord *rec = (struct InitRecord *)recAddr;

    obj->behavior = gClassE940;
    obj->posX = obj->prevX = rec->x << 8;
    obj->posY = obj->prevY = rec->y << 8;
    obj->speedX = 0;
    obj->speedY = 0;
    obj->unk1C = 0;
    obj->unk20 = 0;
    obj->state = 0;
    obj->filler25 = rec->unkC;
    obj->unk26 = rec->unk6;
    obj->filler27[0] = rec->unk7;
    obj->filler27[1] = rec->unk4;
    obj->filler27[2] = rec->unk5;
    obj->filler27[3] = rec->unk8;
    obj->filler27[4] = rec->unk9;
    obj->filler27[5] = rec->unkA;
    obj->filler27[6] = rec->unkB;
    obj->sprite = NULL;
    obj->flags2E = 0;
    return obj;
}

/* Creates the object's sprite from its record (filler27) unless it already has one or the record
 * has no sprite (id 0xFF): sets its unk0E and the four unk1F fields, puts it at the object's
 * position in pixels and loads its animation. */
void obj_create_sprite(struct TransObj *obj, u32 unused)
{
    struct SpriteObj *sprite;

    sprite = obj->sprite;
    if (sprite != NULL)
    {
        return;
    }
    if (obj->filler27[3] == 0xFF)
    {
        return;
    }
    obj->sprite = create_obj_de4(obj->filler27[0], obj->filler27[3], 0, -1, -1, -1, -1);
    obj->sprite->unk0E = obj->filler27[5];
    ((struct Attr1F *)&obj->sprite->unk1F)->f0 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->unk1F)->f2 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->unk1F)->f4 = obj->filler27[6];
    ((struct Attr1F *)&obj->sprite->unk1F)->f6 = obj->filler27[6];
    obj->sprite->x = obj->posX >> 8;
    obj->sprite->y = obj->posY >> 8;
    /* the last argument is 0: the old, empty sprite pointer */
    obj_load_record(obj->sprite, obj->filler27[4], -1, 0, (u32)sprite);
}

/* Returns the object's sprite (the unk34 union read as a sprite pointer). */
struct SpriteObj *obj_get_sprite(struct TransObj *obj)
{
    return obj->sprite;
}

/* Releases the object's sprite slots, if it has a sprite. */
void obj_free_sprite_slots(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        obj_release_slots(obj->sprite);
    }
}

/* Advances the object's sprite animation, if it has a sprite. */
void obj_update_sprite(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        sprite_update_cd0(obj->sprite);
    }
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081608a8(void)
{
}

/* Gives the object the gClassE940 behavior (its class table of callbacks). */
void obj_set_class_e940(struct TransObj *obj)
{
    obj->behavior = gClassE940;
}

/* Loads record `kind` into the object's sprite, unless that record is already the one loaded
 * (sprite->unk21 is the loaded record's group). Objects without a sprite are skipped. */
void obj_set_sprite_kind(struct TransObj *obj, s16 kind)
{
    struct SpriteObj *sprite = obj->sprite;

    if (sprite != 0)
    {
        if (sprite->unk21 != kind)
        {
            obj_load_record(sprite, kind, 0, 0, 0);
        }
    }
}

/* Places the object's sprite on screen: its world position (posX, posY) minus the camera position, in pixels (>> 8). */
void sprite_set_pos_rel_cam(struct TransObj *obj, struct CamPos *cam)
{
    if (obj->sprite != 0)
    {
        obj->sprite->x = (-cam->x + obj->posX) >> 8;
        obj->sprite->y = (-cam->y + obj->posY) >> 8;
    }
}

/* Sets speedX/speedY to how far the object moved since the last call (posX/posY minus prevX/prevY),
 * then saves its current position as the new prevX/prevY. */
void obj_update_speed(struct TransObj *obj)
{
    s32 x = obj->posX;
    s32 y;

    obj->speedX = x - obj->prevX;
    y = obj->posY;
    obj->speedY = y - obj->prevY;
    obj->prevX = x;
    obj->prevY = y;
}

/* Advances obj by one frame of its speed: posX by speedX, and posY by speedY plus the extra vertical
 * offset extraY (in the object's fixed-point units). */
void obj_move_by_speed(struct TransObj *obj, s32 extraY)
{
    obj->posX += obj->speedX;
    obj->posY = obj->posY + obj->speedY + extraY;
}

/* Frees the object's sprite (its list entry and slots, via release_obj_131c) and clears the pointer. Objects without a sprite are skipped. */
void obj_release_sprite(struct TransObj *obj)
{
    if (obj->sprite != 0)
    {
        release_obj_131c(obj->sprite);
        obj->sprite = 0;
    }
}

/* Resets obj to the class-E940 behaviour table and releases its sprite; when flags bit 0 is set, also frees the object. */
void obj_reset(struct TransObj *obj, u32 flags)
{
    obj->behavior = gClassE940;
    obj_release_sprite(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Clears bit 1 (0x2) of the object's flags2E. sub_08160990 sets the same bit. */
void obj_bit2e_ops(struct TransObj *obj)
{
    obj->flags2E &= 0xFD;
}

/* Sets bit 1 (0x2) of the object's flags2E. obj_bit2e_ops clears it, sub_0816099C reads it. */
void sub_08160990(struct TransObj *obj)
{
    obj->flags2E |= 2;
}

/* Returns the object's flags2E bit 1 (0x2), which sub_08160990 sets and obj_bit2e_ops clears. */
u8 sub_0816099C(struct TransObj *obj)
{
    return obj->flags2E & 2;
}

/* Clears bit 0 (0x1) of the object's flags2E (the "near the screen" flag). sub_081609B8 sets it, sub_081609C4 reads it. */
void sub_081609AC(struct TransObj *obj)
{
    obj->flags2E &= 0xFE;
}

/* Sets bit 0 (near the screen) of the object's flags2E. sub_081609AC clears it, sub_081609C4 reads it. */
void sub_081609B8(struct TransObj *obj)
{
    obj->flags2E |= 1;
}

/* Returns bit 0 (0x1) of the object's flags2E: set while the object is near the screen (sub_081609B8 sets it, sub_081609AC clears it). */
u32 sub_081609C4(struct TransObj *obj)
{
    return obj->flags2E & 1;
}

void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
extern const u8 gTileBufferTag[];
extern void (*gUnk_03000C84)(const void *src, void *dst);
void obj_build_tile_table(struct TileRing *ring);
/* Sets up the tile ring for a packed map: unpacks the map into a heap buffer, allocates the per-column table, and fills the ring's 32x32 tiles from the map at the camera's tile position (x, y in pixels). */
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 unk810)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;
    u16 **pMapBuf;
    s32 *pColTable;

    ring->srcMap = (u16 *)packedMap;
    pMapBuf = &ring->mapBuf;
    *pMapBuf = heap_alloc((s16)mapH * (s16)mapW * 2, 1, gTileBufferTag, 0);
    pColTable = &ring->unk80C;
    *pColTable = (s32)heap_alloc((s16)mapW * 4, 1, gTileBufferTag, 0);
    gUnk_03000C84(packedMap, ring->mapBuf);
    ring->srcMap = ring->mapBuf;
    ring->unk810 = unk810;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    obj_build_tile_table(ring);
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] = ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Fills the whole 32x32 tile ring from srcMap (mapW x mapH tiles, already unpacked) at the camera's
 * tile position (x, y in pixels), and sets the ring's position and cursor to match. obj_setup_tiles
 * does the same after unpacking. */
void obj_fill_tilemap32(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 unk810, s32 unk80C)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;

    ring->srcMap = srcMap;
    ring->unk810 = unk810;
    ring->unk80C = unk80C;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] = ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

static inline u32 ring_index(u32 c)
{
    return (((c >> 5) & 0x1F) << 5) + (c & 0x1F);
}

static inline u32 ring_row_next(u32 c)
{
    return (c & 0xFFFFFC1F) | ((((c >> 5) + 1) & 0x1F) << 5);
}

static inline u32 ring_col_next(u32 c)
{
    return (c & 0xFFFFFFE0) | (((c & 0x1F) + 1) & 0x1F);
}

/* Scrolls the tile ring to the new camera position (x, y in pixels): each tile column or row that scrolls into view is copied from the source map into the ring, wrapping around the ring's 32x32 tiles, and the ring's cursor moves with it. */
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y)
{
    struct RingCursor cursor;
    s32 i;

    if (x > obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol + 0x20) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col++;
            obj->tileCol++;
        }
    }
    else if (x < obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol - 1) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col--;
            obj->tileCol--;
        }
    }

    if (y > obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow + 0x20) % obj->mapH;

            cursor = obj->cursor;
            cursor.row += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row++;
            obj->tileRow++;
        }
    }
    else if (y < obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow - 1) % obj->mapH;

            cursor = obj->cursor;
            cursor.row--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row--;
            obj->tileRow--;
        }
    }

    obj->lastX = x;
    obj->lastY = y;
    obj->tileCol = obj->lastX / 8;
    obj->tileRow = obj->lastY / 8;
}
