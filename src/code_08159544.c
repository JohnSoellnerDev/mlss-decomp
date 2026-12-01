#include "global.h"
#include "ram_routines.h"

struct SpriteObj
{
    u16 x;
    u16 y;
    u16 unk04;
    u16 unk06;
    u8 filler08[0x0C - 0x08];
    u16 unk0C;
    u8 filler0E[0x12 - 0x0E];
    u8 unk12;
};

struct Pos16
{
    u16 x;
    u16 y;
};

struct CamPos
{
    s32 x;
    s32 y;
};

struct ObjPair
{
    s32 first;
    s32 second;
};

struct ScrollSub
{
    s32 unk00;
    s32 unk04;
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

struct ClassVt
{
    u8 filler0[8];
    s16 thisOffset;
    u16 filler0A;
    void (*fn0C)(void *self, u32 mode);
};

struct TransObj
{
    union
    {
        u16 half;
        s32 word;
    } unk00;
    s32 unk04;
    union
    {
        u16 half;
        s32 word;
    } unk08;
    s32 unk0C;
    s32 unk10;
    union
    {
        u16 half;
        s16 shalf;
        s32 word;
    } unk14;
    union
    {
        u16 half;
        s16 shalf;
        s32 word;
    } unk18;
    union
    {
        s16 half;
        u16 uhalf;
        s32 word;
    } unk1C;
    union
    {
        s16 half;
        u16 uhalf;
        s32 word;
    } unk20;
    union
    {
        u8 byte;
        s32 word;
        u8 bytes[4];
    } unk24;
    u8 filler28[0x30 - 0x28];
    const void *klass30;
    union
    {
        struct TransObj *child;
        struct SpriteObj *sprite;
        s32 word;
        struct
        {
            s16 kind;
            u16 unk36;
        } pair;
    } unk34;
    union
    {
        u16 half;
        s32 word;
    } unk38;
    union
    {
        u16 half;
        s32 word;
    } unk3C;
    struct Pos16 *unk40;
    u8 filler44[0x4C - 0x44];
    struct ScrollSub *unk4C;
};

extern const u8 gTransitionClassE0c0[];
extern const u8 gClassE100[];
extern const u8 gClassE140[];
extern const u8 gClassE180[];
extern const u8 gClassE1c0[];
extern const u8 gClassE200[];
extern const u8 gClassE240[];
extern const u8 gClassE300[];
extern const u8 gClassE340[];
extern const u8 gClassE380[];

void sprite_set_pos_rel_cam(struct TransObj *obj, void *cam);
void obj_reset(struct TransObj *obj, u32 flags);
void obj_init_from_record(struct TransObj *obj, u32 arg);
void obj_create_sprite(struct TransObj *obj, u32 zero);
void release_obj_131c(void *p);
u32 mt19937_next(void);
struct SpriteObj *obj_get_sprite(struct TransObj *obj);
void obj_set_sprite_kind(struct TransObj *obj, u32 kind);
u32 rand_below(u32 n, u32 r);

extern u8 *gGamePtr;

/* Gives the transition object the E0C0 class, then resets it (obj_reset; arg is its flags). */
void set_class_e0c0(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gTransitionClassE0c0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record, sets its class to gTransitionClassE0c0,
 * stores kind in its sprite pair and creates the sprite. Returns obj. */
struct TransObj *set_class_e0c0_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->klass30 = gTransitionClassE0c0;
    obj->unk34.pair.kind = kind;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Places the object and its sprite at the camera-relative position: the sprite's x and y are the object's x and y minus the camera, in 8.8 fixed point (>> 8). */
void transition_states_obj_sync_sprite_pos(struct TransObj *obj, struct CamPos *cam)
{
    struct SpriteObj *sprite;

    sprite_set_pos_rel_cam(obj, cam);
    sprite = obj->unk34.sprite;
    if (sprite != 0)
    {
        s32 camX = cam->x;

        sprite->x = (obj->unk04 - camX) >> 8;
        sprite = obj->unk34.sprite;
        {
            s32 camY = cam->y;

            sprite->y = (obj->unk08.word - camY) >> 8;
        }
    }
}

/* Switches a transition object to the E100 class: sets its class, frees the child object it owns
   (if any) and resets the object with flags. */
void set_class_e100(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE100;
    if (obj->unk34.child != 0)
    {
        release_obj_131c(obj->unk34.child);
        obj->unk34.child = 0;
    }
    obj_reset(obj, flags);
}

/* Transition phase update: in phase 1 the object checks the two characters (gGamePtr+0x1C98
 * and +0x1C9C). A character the object is still left of gets state 6; once the object is
 * left of both it moves on to phase 2. Returns 1 in phase 2 (done), else 0. */
s32 obj_phase_update(struct TransObj *obj)
{
    struct TransObj *hero;
    s32 count;

    s32 state = obj->unk24.byte;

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
    count = 0;
    hero = *(struct TransObj **)(gGamePtr + 0x1C98);
    if (obj->unk04 - hero->unk04 < 0)
    {
        count = 1;
        hero->unk24.byte = 6;
    }
    hero = *(struct TransObj **)(gGamePtr + 0x1C9C);
    if (obj->unk04 - hero->unk04 < 0)
    {
        count += 1;
        hero->unk24.byte = 6;
    }
    if (count > 1)
    {
        obj->unk24.byte = 2;
    }
    goto ret_zero;

ret_one:
    return 1;

ret_zero:
    return 0;
}

/* Gives the transition object the E140 class (gClassE140), then resets it with arg. */
void set_class_e140(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE140;
    obj_reset(obj, arg);
}

/* Initialises obj from record, gives it the class-E140 behaviour table with the given kind, sets its +0x24 flag byte to 1, and returns obj. */
struct TransObj *set_class_e140_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->klass30 = gClassE140;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 1;
    return obj;
}

/* Scrolls the object left by its speed (unk34.pair.kind, 8.8 fixed point like unk04). Once it is more than
 * 0x2000 (32 px) behind the scroll position, it is moved on by a random 0x200-0x3FF px so it comes round
 * again. Always returns 0. */
s32 obj_scroll_recycle(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX)
{
    s32 speed = obj->unk34.pair.kind;

    obj->unk04 -= speed;
    if (obj->unk04 - *scrollX < -0x2000)
    {
        obj->unk04 += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    }
    return 0;
}

/* Creates the object's sprite, sized 0x140 x 0x140 when byte 2 of unk24 is 1, sets unk08 to 0xA000, then
 * calls the class's fn34 on the sub-object at the class's thisOffset30. */
void transition_states_obj_setup_sprites(struct TransObj *obj)
{
    const struct ObjClass *klass;
    void *sub;

    obj_create_sprite(obj, 0);
    if (obj->unk24.bytes[2] == 1)
    {
        obj_get_sprite(obj)->unk04 = 0x140;
        obj_get_sprite(obj)->unk06 = 0x140;
    }
    obj->unk08.word = 0xA000;
    klass = obj->klass30;
    sub = (u8 *)obj + klass->thisOffset30;
    klass->fn34(sub);
}

/* Gives the transition object the E300 class (gClassE300) and resets it with flags arg
 * (obj_reset). set_class_e300_ex is the variant that also takes a record. */
void set_class_e300(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE300;
    obj_reset(obj, arg);
}

/* Initialises a transition object from its record and sets it to class E300 with the given kind. It clears
 * the child/kind pair and unk38, and adds a random 0x200..0x3FF (in 8.8 fixed point) to unk04 so each
 * object starts at its own offset. */
struct TransObj *set_class_e300_ex(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->klass30 = gClassE300;
    obj->unk3C.half = kind;
    obj->unk34.pair.kind = 0;
    obj->unk38.half = 0;
    obj->unk04 += ((mt19937_next() & 0x1FF) + 0x200) << 8;
    return obj;
}

/* Placeholder method for a transition class that has nothing to do: always returns 0. */
s32 stub_return_zero_08159764(void)
{
    return 0;
}

/* Gives a transition object the E340 class and resets it with the given flags (see obj_reset). */
void set_class_e340(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE340;
    obj_reset(obj, flags);
}

/* Initializes obj from the record at recAddr, sets its class to gClassE340 and stores kind in its pair.
   Returns obj. */
struct TransObj *obj_set_class_e340_val(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->klass30 = gClassE340;
    obj->unk34.pair.kind = kind;
    return obj;
}

/* Switches obj to the gClassE380 class, has its child (if it has one) run its mode-3 handler (fn0C),
 * then resets obj with arg. */
void set_class_e380(struct TransObj *obj, u32 arg)
{
    struct TransObj *child;
    const struct ClassVt *vt;

    obj->klass30 = gClassE380;
    child = obj->unk34.child;
    if (child != 0)
    {
        vt = child->klass30;
        vt->fn0C((u8 *)child + vt->thisOffset, 3);
    }
    obj_reset(obj, arg);
}

/* Positions the transition object's sprite relative to the camera. */
void obj_prepare_a(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Puts a transition object in class gClassE180, then resets it from animation record `record`. */
void set_class_e180(struct TransObj *obj, u32 record)
{
    obj->klass30 = gClassE180;
    obj_reset(obj, record);
}

/* Initialises a transition object from its init record, sets its class to gClassE180, stores kind in its
 * sprite pair and clears the byte at unk24. Returns obj. */
struct TransObj *set_class_e180_ex(struct TransObj *obj, u32 record, u16 kind)
{
    obj_init_from_record(obj, record);
    obj->klass30 = gClassE180;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 0;
    return obj;
}

/* Positions a transition object's sprite relative to the camera (sprite_set_pos_rel_cam). */
void transition_states_obj_prepare_b(struct TransObj *obj, void *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
}

/* Gives a transition object the E1C0 class and resets it with the given flags (see obj_reset). */
void set_class_e1c0(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE1c0;
    obj_reset(obj, flags);
}

/* Initialises a transition object from its init record (obj_init_from_record), sets its class to
 * gClassE1c0 and its kind, clears unk24 and creates its sprite. Returns obj. */
struct TransObj *set_class_e1c0_ex(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->klass30 = gClassE1c0;
    obj->unk34.pair.kind = kind;
    obj->unk24.byte = 0;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Enters state 4 of a TransObj: its sprite (if any) goes to kind 1 with frame word 0, then the
 * 30-frame countdown (unk34 pair's unk36) is set and the state byte is written as 4. */
void obj_enter_state4(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->unk0C = 0;
    }
    obj->unk34.pair.unk36 = 0x1E;
    obj->unk24.byte = 4;
}

/* Gives the transition object the E200 class (gClassE200) and resets it with flags arg
 * (obj_reset). Same as set_class_e300 for the E200 class. */
void obj_setup_e200(struct TransObj *obj, u32 arg)
{
    obj->klass30 = gClassE200;
    obj_reset(obj, arg);
}

/* Sets up a transition object from its record, gives it the E200 class and the
 * sprite kind, and creates its sprite. Returns obj. */
struct TransObj *obj_create_e200(struct TransObj *obj, u32 arg, u16 kind)
{
    obj_init_from_record(obj, arg);
    obj->klass30 = gClassE200;
    obj->unk34.pair.kind = kind;
    obj->unk34.pair.unk36 = 0;
    obj->unk38.half = 0;
    obj->unk24.byte = 2;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Starts a fall: sets unk18 to 0xC8, sets unk20 to -speed (the object drops at that speed), clears unk38
   and the sprite's unk0C, then sets the state byte (unk24) to 4. */
void obj_start_fall(struct TransObj *obj, s32 speed)
{
    obj->unk18.half = 0xC8;
    obj->unk20.half = -speed;
    obj->unk38.half = 0;
    obj_get_sprite(obj)->unk0C = 0;
    obj->unk24.byte = 4;
}

/* Enters transition state 2: if the object has a sprite, it switches to sprite kind 1 and resets that
   sprite's frame; then it sets the 30-frame countdown (unk34 pair's unk36) and the state byte to 2. */
void obj_enter_state2(struct TransObj *obj)
{
    if (obj_get_sprite(obj) != 0)
    {
        obj_set_sprite_kind(obj, 1);
        obj_get_sprite(obj)->unk0C = 0;
    }
    obj->unk34.pair.unk36 = 0x1E;
    obj->unk24.byte = 2;
}

/* Gives the transition object the E240 class, then resets it (obj_reset; flags is its flags). */
void obj_setup_e240(struct TransObj *obj, u32 flags)
{
    obj->klass30 = gClassE240;
    obj_reset(obj, flags);
}

/* Sets up a transition object of class E240 from the record at recAddr, with the given kind and a sprite. Byte
 * 0x26 is set at random (true for 4 in 10 rolls). */
struct TransObj *obj_create_e240_random(struct TransObj *obj, u32 recAddr, u16 kind)
{
    obj_init_from_record(obj, recAddr);
    obj->klass30 = gClassE240;
    obj->unk34.pair.kind = kind;
    obj->unk34.pair.unk36 = 0;
    obj->unk38.half = 0;
    obj->unk24.bytes[2] = rand_below(0xA, mt19937_next()) > 5;
    obj_create_sprite(obj, 0);
    return obj;
}

/* Sets obj's two position pairs from src: first goes to unk04 and unk0C, second to unk08 and unk10.
   Then clears the half-words at 0x14 and 0x18 and the byte at 0x24. */
void obj_init_from_pair_a(struct TransObj *obj, struct ObjPair *src)
{
    s32 second = src->second;
    s32 first = src->first;

    obj->unk04 = first;
    obj->unk08.word = second;
    obj->unk0C = first;
    obj->unk10 = second;
    obj->unk14.half = 0;
    obj->unk18.half = 0;
    obj->unk24.byte = 0;
}

/* Places obj relative to the camera, then copies the sprite's x and y into the position block at
 * obj->unk40 when it has one. */
void obj_update_sub_pos_e280(struct TransObj *obj, struct CamPos *cam)
{
    sprite_set_pos_rel_cam(obj, cam);
    if (obj->unk40 != 0)
    {
        obj->unk40->x = obj_get_sprite(obj)->x;
        obj->unk40->y = obj_get_sprite(obj)->y;
    }
}
