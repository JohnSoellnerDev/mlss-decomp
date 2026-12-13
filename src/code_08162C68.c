#include "global.h"
#include "ram_routines.h"
struct EffectObj
{
    u32 unk00;
    s32 unk04;
    s32 unk08;
    void *unk0C;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    s32 unk44;
};
struct SpritePos
{
    s16 x;
    s16 y;
};


struct Timer
{
    u16 limit;   /* frames to count to */
    u16 counter; /* frames counted so far */
};

struct TweenObj
{
    s32 unk0;  /* x (1/256 px) */
    s32 unk4;  /* y */
    s32 unk8;  /* tween target x */
    s32 unkC;  /* tween target y */
    s32 unk10; /* tween start x */
    s32 unk14; /* tween start y */
    u32 unk18; /* x in pixels */
    u32 unk1C; /* y in pixels */
    u16 unk20;
    u8 filler22[2];
    s32 unk24; /* 0 idle, 1 eased tween, 2 linear tween */
    s32 unk28; /* tween length (frames) */
    s32 unk2C; /* frames done */
};

static inline s32 tween_term2(s32 from, s32 to, s32 n, s32 t)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((from * -3 + to * 3) * t, n) * t, n);
}

static inline s32 tween_term3(s32 from, s32 to, s32 n, s32 t)
{
    return MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((from - to) * 2 * t, n) * t, n) * t, n);
}

/* Linear from `from` to `to` over n frames, at frame t. */
static inline s32 tween_lerp(s32 from, s32 to, s32 n, s32 t)
{
    if (n <= 0)
        n = 1;
    if (t < 0)
        t = 0;
    if (t > n)
        t = n;
    return from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((to - from) * t, n);
}

struct BigObj
{
    u32 unk0;
    u32 unk4;
    u32 unk8;
    u32 unkC;
    u32 unk10;
    u32 unk14;
    u32 unk18;
    u32 unk1C;
    u32 unk20;
    u32 unk24;
    u32 unk28;
    u32 unk2C;
    u32 unk30;
    u32 unk34;
    u32 unk38;
    u32 unk3C;      /* jump height offset (1/256 px, negative is up) */
    u32 unk40;
    u32 unk44;
    u16 unk48;
    u16 jumpLength; /* frames the jump lasts */
    u16 jumpFrame;  /* frames into the jump */
    u16 unk4E;
    u16 unk50;
    u16 unk52;
    u16 unk54;
    u16 unk56;      /* animation mode (BIGOBJ_ANIM_*), indexes the frame table at unk64 */
    u16 unk58;
    u16 jumpFlags;  /* BIGOBJ_JUMP_* */
    u32 jumpPeak;   /* height offset at the top of the arc (1/256 px) */
    u32 jumpCurve;  /* (half the arc's length)^2 * 256 / its height: unk3C = peak -/+ t^2 * 65536 / jumpCurve */
    u32 unk64;
    u32 unk68;
};

/* BigObj.unk56 while jumping */
#define BIGOBJ_ANIM_JUMP_UP 2
#define BIGOBJ_ANIM_JUMP_DOWN 3

/* BigObj.jumpFlags */
#define BIGOBJ_JUMP_ACTIVE 2  /* a jump is in progress */
#define BIGOBJ_JUMP_RISING 4  /* still before the top of the arc */
#define BIGOBJ_JUMP_ONE_WAY 8 /* only half an arc: a rise that stays up, or a drop to the ground */

extern u8 *gUnk_03000FC0;
extern u8 gClassEac8[];
extern u8 gBigObjTag[];
void heap_free_b(void *p);
void release_obj_131c(void *p);

extern u16 gUnk_02000010[];
extern u16 gUnk_02000014[];
extern u16 gUnk_02000018[];
extern u16 gUnk_0200001C[];
extern u32 gObjGroup500bClasses[];
extern u32 gObjGroup5001Classes[];
extern u8 gTweenGroup5005Tag[];
u32 lookup_or_alloc_13b4(u32 a, u32 key, s32 b, s32 c);
void lookup_or_alloc_14b8(u32 a, u32 key, s32 b, s32 c);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
extern u8 gObjScript082139ee[];
extern s16 gAnimLangChildC[];
extern s16 gAnimLangChildCFlagged[];
void obj_set_class_38fa(void *obj, u32 mode, u32 offset);
extern u8 gObjScript08213b74[];
u32 obj_script_step(struct BigObj *obj);

void obj_release_slots(void *sprite);
void sprite_update_cd0(void *sprite);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

/* Falling effect. In state 0 gravity adds 0x14 to the vertical speed (unk10) each frame and moves the
   height (unk08). When the height passes the floor (0x4FFF) it bounces at -2/3 of its speed; once the
   bounce is under a pixel it stops and goes to state 1 with a wait of 0x50 frames. State 1 counts that
   wait down and returns 1 when it is over. The sprite's position is the height and x/y plus their offsets. */
s32 effect_step_d(struct EffectObj *obj)
{
    s32 vel;
    register s32 y asm("r1");
    switch (obj->unk30)
    {
    case 0:
        vel = obj->unk10 + 0x14;
        obj->unk10 = vel;
        y = obj->unk08 + vel;
        obj->unk08 = y;
        if (y > 0x4FFF)
        {
            obj->unk10 = (-vel * 2) / 3;
            if ((obj->unk10 >> 8) == 0)
                goto finish;
        }
        ((struct SpritePos *)obj->unk00)->x = (obj->unk04 + obj->unk14) >> 8;
        ((struct SpritePos *)obj->unk00)->y = (obj->unk08 + obj->unk18) >> 8;
        break;
    case 1:
        if (--obj->unk2C <= 0)
            return 1;
        break;
    }
    return 0;
finish:
    obj->unk2C = 0x50;
    obj->unk30 = 1;
    return 0;
}

/* Releases the sprite whose pointer is the object's first word, then frees the object when free_flag bit 0 is set. */
void obj_release_child_free_c(void *obj, u32 free_flag)
{
    release_obj_131c(*(void **)obj);
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up a freshly allocated BigObj (0x6C bytes): kind goes in unk0, the class and tag pointers are set,
   and the position, sprite, animation and jump fields all start at zero. Returns obj. */
struct BigObj *obj_init_big(struct BigObj *obj, u32 kind)
{
    u32 *words;
    u16 *halves;

    obj->unk8 = 0;
    obj->unk4 = 0;
    obj->unk0 = kind;
    obj->unkC = (u32)gClassEac8;
    obj->unk40 = 1;
    obj->unk14 = 0;
    obj->unk10 = 0;
    words = &obj->unk18;
    obj->unk18 = 0;
    words[1] = 0;
    words[2] = 0;
    words += 3;
    obj->unk24 = 0;
    words[1] = 0;
    words[2] = 0;
    words += 3;
    obj->unk30 = 0;
    words[1] = 0;
    words[2] = 0;
    obj->unk3C = 0;
    obj->unk44 = 0;
    halves = (u16 *)(words + 6);
    halves[0] = 0;
    halves += 3;
    halves[0] = 0;
    halves -= 1;
    halves[0] = 0;
    halves -= 1;
    halves[0] = 0;
    halves += 3;
    halves[0] = 0;
    halves += 2;
    halves[0] = 0;
    halves -= 1;
    halves[0] = 0;
    halves += 3;
    halves[0] = 0;
    halves -= 1;
    halves[0] = 0;
    halves += 2;
    halves[0] = 0;
    obj->jumpCurve = 0;
    obj->jumpPeak = 0;
    obj->unk64 = 0;
    obj->unk68 = (u32)gBigObjTag;
    return obj;
}

/* Puts the object's sprites on screen: their x and y come from the object's 8.8 fixed-point
 * position minus the camera. A sprite whose y is past 208 is moved off to x 0x178. */
void update_obj_sprite_pos(struct BigObj *obj, u32 camX, u32 camY)
{
    struct SpritePos *spriteA;
    struct SpritePos *spriteB;
    struct SpritePos *spriteA2;
    struct SpritePos *spriteB2;
    struct SpritePos *spriteA3;
    s32 screenX;
    s32 screenY;
    s32 height;

    spriteA = (struct SpritePos *)obj->unk10;
    if (spriteA != 0)
    {
        spriteB = (struct SpritePos *)obj->unk14;
        if (spriteB != 0)
        {
            screenX = ((s32)obj->unk18 >> 8) - camX;
            spriteB->x = screenX;
            spriteA->x = screenX;
            spriteA2 = (struct SpritePos *)obj->unk10;
            spriteB2 = (struct SpritePos *)obj->unk14;
            screenY = (((s32)obj->unk1C + (s32)obj->unk20) >> 8) - camY;
            spriteB2->y = screenY;
            spriteA2->y = screenY;
            spriteA3 = (struct SpritePos *)obj->unk10;
            screenY = ((s32)obj->unk3C >> 8) + *(u16 *)&spriteA3->y;
        }
        else
        {
            screenX = ((s32)obj->unk18 >> 8) - camX;
            spriteA->x = screenX;
            screenY = (s32)obj->unk1C + (s32)obj->unk3C + (s32)obj->unk20;
            spriteA3 = (struct SpritePos *)obj->unk10;
            screenY = (screenY >> 8) - camY;
        }
        spriteA3->y = screenY;
        spriteA3 = (struct SpritePos *)obj->unk10;
        if (spriteA3->y > 208)
        {
            spriteA3->x = 0x178;
        }
        height = obj->unk20;
        *(u16 *)((u8 *)obj->unk10 + 0xE) = obj->unk50 - ((height >> 8) - 0x400);
    }
}

/* Chooses the sprite's animation from the jump height offset (unk3C, negative is up): the higher the
 * jump, the higher the record (2, then 1, then 0). The sprite's own record is only reloaded when it differs.
 * Once the object is back on the ground its sprite slots are released. */
void obj_set_anim_from_offset(struct BigObj *obj)
{
    if ((s32)obj->unk3C < -0x1400)
    {
        if (*(u8 *)(obj->unk14 + 0x21) != 2)
            obj_load_record((void *)obj->unk14, 2, 0, 0, 0);
        sprite_update_cd0((void *)obj->unk14);
    }
    else if ((s32)obj->unk3C < -0xA00)
    {
        if (*(u8 *)(obj->unk14 + 0x21) != 1)
            obj_load_record((void *)obj->unk14, 1, 0, 0, 0);
        sprite_update_cd0((void *)obj->unk14);
    }
    else if ((s32)obj->unk3C < 0)
    {
        if (*(u8 *)(obj->unk14 + 0x21) != 0)
            obj_load_record((void *)obj->unk14, 0, 0, 0, 0);
        sprite_update_cd0((void *)obj->unk14);
    }
    else
    {
        obj_release_slots((void *)obj->unk14);
    }
}

struct SpriteBits11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SpriteBits12
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi : 3;
};

/* byte 0x12 of a sprite, with its bits 1-2 */
struct SpriteMode12
{
    u32 bit0 : 1;
    u32 mode : 2;
    u32 bit3 : 1;
    u32 bit4 : 1;
    u32 hi : 3;
};

/* byte 0x11 of a sprite */
struct SpriteFlags11
{
    u32 lo6 : 6;
    u32 bit6 : 1;
    u32 bit7 : 1;
};

struct Triple
{
    s32 x;
    s32 y;
    s32 z;
};

static inline void vec3_set(s32 *v, s32 x, s32 y, s32 z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

/* d = a - b */
static inline void triple_sub(struct Triple *d, struct Triple *a, struct Triple *b)
{
    d->x = a->x - b->x;
    d->y = a->y - b->y;
    d->z = a->z - b->z;
}

/* a += b */
static inline void triple_add(struct Triple *a, struct Triple *b)
{
    a->x += b->x;
    a->y += b->y;
    a->z += b->z;
}

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

extern s16 gUnk_0300102C;
void obj_set_home_params(struct BigObj *obj, u32 x, u32 y, u32 z, ByteArg flag);
void tween_groups_obj_start_move(struct BigObj *obj, s32 height, s32 length, u8 oneWay);
void tween_groups_obj_step_move(struct BigObj *obj);
void setup_obj_10bc(void *obj, u32 bank, u32 index, s32 withSize, s32 tiles, s32 unused, s32 size, s32 index2);
void set_slot_value(u32 id, s32 value);

/* Eased (cubic) from `from` to `to` over n frames, at frame t. */
static inline s32 tween_ease(s32 from, s32 to, s32 n, s32 t)
{
    if (n <= 0)
        n = 1;
    if (t < 0)
        t = 0;
    if (t > n)
        t = n;
    return tween_term2(from, to, n, t) + tween_term3(from, to, n, t) + from;
}

void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

void obj_set_anim_from_offset(struct BigObj *obj);

/* Shows the object's current animation frame on its sprite (unk10): the frame at step unk52 of the
 * animation at unk68 gives an index into the record table at unk64 for the animation mode (unk56),
 * and its top bit is the sprite's mirror flag. Then places the child sprite (unk14) when it has one. */
void obj_update_frame_flags(struct BigObj *obj)
{
    u8 *recordTable;
    u8 *frames;
    s32 mode;
    u32 mirror;
    s32 mask;

    recordTable = (u8 *)obj->unk64;
    if (recordTable == 0)
        goto done;
    frames = (u8 *)obj->unk68;
    if (frames == 0)
        goto done;
    if (obj->unk56 == obj->unk58 && obj->unk52 == obj->unk54)
        goto done;
    mode = obj->unk56;
    if (mode < 0)
        goto done;
    if (mode > 3 && mode != 5)
        goto done;
    {
        register u32 frame asm("r3") = frames[obj->unk52];
        mask = 0x7F;
        mirror = frame >> 7;
        obj_load_record((void *)obj->unk10, (mask & frame) + recordTable[mode], 0, 0, 0);
    }
    ((struct SpriteBits11 *)((u8 *)obj->unk10 + 0x11))->bit6 = mirror;
    if (obj->unk56 != 0)
        goto done;
    ((struct SpriteBits12 *)((u8 *)obj->unk10 + 0x12))->bit4 = 1;

done:
    if (obj->unk14 != 0)
        obj_set_anim_from_offset(obj);
}

/* Not matching yet, register allocation only: in the eased blocks of states 3/4 the original spills n
 * and uses from r8 / to r5 in the middle block; case 6 keeps the command pointer in r8; the case
 * 5/0x18 flag byte is stored address-first; state 5 loads iwram_sqrt before iwram_div, with the
 * offset in r9 and `to` in r10. */
NONMATCH("asm/code_08162C68/obj_script_step.s", u32 obj_script_step(struct BigObj *obj))
{
    s16 cmd;
    s32 next;
    s32 angle;
    s32 sin;
    s32 cos;
    /* frame count and first term, shared by the three eased blocks of states 3/4 */
    s32 n;
    s32 a;

    if (obj->unk44 == 0)
        return 1;
    for (;;)
    {
        switch (obj->unk40)
        {
        case 0:
            obj->jumpFrame = 0;
            cmd = ((s16 *)obj->unk44)[obj->unk48++];
            switch (cmd)
            {
            case 0:
                obj->unk56 = 0;
                next = 1;
            set_state:
                obj->unk40 = next;
                break;
            case 1:
                obj->unk56 = 0;
                vec3_set((s32 *)&obj->unk18, ((s16 *)obj->unk44)[obj->unk48] * 256,
                         ((s16 *)obj->unk44)[obj->unk48 + 1] * 256, ((s16 *)obj->unk44)[obj->unk48 + 2] * 256);
                obj->unk48 += 3;
                break;
            case 8:
                obj->unk52 = ((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 2:
            case 0x17:
                tween_groups_obj_start_move(obj, ((s16 *)obj->unk44)[obj->unk48], ((s16 *)obj->unk44)[obj->unk48 + 1],
                                            cmd == 0x17);
                obj->unk48 += 2;
                next = 2;
                goto set_state;
            case 3:
            case 4:
            case 0x15:
                obj->unk56 = 1;
                if (cmd == 0x15)
                    obj_set_home_params(obj, obj->unk18 + (((s16 *)obj->unk44)[obj->unk48] << 8),
                                        obj->unk1C + (((s16 *)obj->unk44)[obj->unk48 + 1] << 8),
                                        obj->unk20 + (((s16 *)obj->unk44)[obj->unk48 + 2] << 8), (u8)1);
                else
                    obj_set_home_params(obj, ((s16 *)obj->unk44)[obj->unk48] << 8,
                                        ((s16 *)obj->unk44)[obj->unk48 + 1] << 8,
                                        ((s16 *)obj->unk44)[obj->unk48 + 2] << 8, (u8)(cmd == 4));
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48 + 3];
                obj->unk48 += 4;
                next = 3;
                goto set_state;
            case 0x14:
                obj->unk56 = 1;
                obj_set_home_params(obj, ((s16 *)obj->unk44)[obj->unk48] << 8, obj->unk1C, obj->unk20, (u8)1);
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48 + 1];
                obj->unk48 += 2;
                next = 3;
                goto set_state;
            case 5:
            case 0x18:
                obj_set_home_params(obj, ((s16 *)obj->unk44)[obj->unk48] << 8, obj->unk1C,
                                    ((s16 *)obj->unk44)[obj->unk48 + 1] << 8, (u8)0);
                tween_groups_obj_start_move(obj, ((s16 *)obj->unk44)[obj->unk48 + 2],
                                            ((s16 *)obj->unk44)[obj->unk48 + 3], cmd == 0x18);
                obj->unk48 += 4;
                next = 4;
                goto set_state;
            case 6:
            {
                u16 i = obj->unk48;
                s16 *args = (s16 *)obj->unk44;

                vec3_set((s32 *)&obj->unk24, args[i] * 256, 0, args[i + 1] * 256);
                triple_sub((struct Triple *)&obj->unk30, (struct Triple *)&obj->unk18, (struct Triple *)&obj->unk24);
                obj->unk4E = args[obj->unk48 + 2];
            }
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48 + 3];
                obj->unk48 += 4;
                next = 5;
                goto set_state;
            case 9:
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48++];
                next = 6;
                goto set_state;
            case 7:
                obj->unk48 = 0;
                break;
            case 10:
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48++];
                next = 7;
                goto set_state;
            case 11:
                gUnk_0300102C |= ((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 12:
                gUnk_0300102C &= ~((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 13:
                setup_obj_10bc((void *)obj->unk10, ((s16 *)obj->unk44)[obj->unk48], ((s16 *)obj->unk44)[obj->unk48 + 1],
                               ((s16 *)obj->unk44)[obj->unk48 + 2], -1, -1, -1, -1);
                obj_load_record((void *)obj->unk10, ((s16 *)obj->unk44)[obj->unk48 + 3], -1, 0, 0);
                sprite_update_cd0((void *)obj->unk10);
                obj->unk48 += 4;
                break;
            case 14:
                obj_load_record((void *)obj->unk10, ((s16 *)obj->unk44)[obj->unk48++], -1, 0, 0);
                sprite_update_cd0((void *)obj->unk10);
                break;
            case 15:
                if (((s16 *)obj->unk44)[obj->unk48++] != 0)
                    sprite_update_cd0((void *)obj->unk10);
                else
                    obj_release_slots((void *)obj->unk10);
                break;
            case 16:
                ((struct SpriteMode12 *)((u8 *)obj->unk10 + 0x12))->mode = ((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 17:
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48++];
                ((struct SpriteMode12 *)((u8 *)obj->unk10 + 0x12))->mode = 1;
                ((struct SpriteMode12 *)((u8 *)obj->unk10 + 0x12))->bit4 = 0;
                next = 8;
                goto set_state;
            case 18:
                ((struct SpriteMode12 *)((u8 *)obj->unk10 + 0x12))->bit4 = ((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 0x16:
                ((struct SpriteFlags11 *)((u8 *)obj->unk10 + 0x11))->bit6 = ((s16 *)obj->unk44)[obj->unk48++];
                break;
            case 19:
                set_slot_value(((s16 *)obj->unk44)[obj->unk48++], -1);
                break;
            }
            continue;
        case 1:
            return 1;
        case 2:
            if ((s16)++obj->jumpFrame > (s16)obj->jumpLength)
            {
                obj->unk56 = 0;
                obj->unk3C = 0;
                obj->unk40 = 0;
                if (obj->jumpFlags & BIGOBJ_JUMP_RISING)
                    obj->unk1C += obj->jumpPeak;
                continue;
            }
            tween_groups_obj_step_move(obj);
            return 0;
        case 3:
        case 4:
            if ((s16)++obj->jumpFrame > (s16)obj->jumpLength)
            {
                obj->unk56 = 0;
                obj->unk3C = 0;
                obj->unk40 = 0;
                if ((obj->jumpFlags & (BIGOBJ_JUMP_RISING | BIGOBJ_JUMP_ACTIVE)) == (BIGOBJ_JUMP_RISING | BIGOBJ_JUMP_ACTIVE))
                    obj->unk1C += obj->jumpPeak;
                continue;
            }
            if (obj->jumpFlags & 1)
            {
                {
                    s32 from;
                    s32 to;
                    s32 t;

                    from = obj->unk30;
                    to = obj->unk24;
                    n = (s16)obj->jumpLength;
                    t = (s16)obj->jumpFrame;
                    if (n <= 0)
                        n = 1;
                    if (t < 0)
                        t = 0;
                    if (t > n)
                        t = n;
                    a = tween_term2(from, to, n, t);
                    obj->unk18 = tween_term3(from, to, n, t) + a + from;
                }
                {
                    s32 from;
                    s32 to;
                    s32 t;

                    from = obj->unk34;
                    to = obj->unk28;
                    n = (s16)obj->jumpLength;
                    t = (s16)obj->jumpFrame;
                    if (n <= 0)
                        n = 1;
                    if (t < 0)
                        t = 0;
                    if (t > n)
                        t = n;
                    a = tween_term2(from, to, n, t);
                    obj->unk1C = tween_term3(from, to, n, t) + a + from;
                }
                {
                    s32 from;
                    s32 to;
                    s32 t;

                    from = obj->unk38;
                    to = obj->unk2C;
                    n = (s16)obj->jumpLength;
                    t = (s16)obj->jumpFrame;
                    if (n <= 0)
                        n = 1;
                    if (t < 0)
                        t = 0;
                    if (t > n)
                        t = n;
                    a = tween_term2(from, to, n, t);
                    obj->unk20 = tween_term3(from, to, n, t) + a + from;
                }
            }
            else
            {
                obj->unk18 = tween_lerp(obj->unk30, obj->unk24, (s16)obj->jumpLength, (s16)obj->jumpFrame);
                obj->unk1C = tween_lerp(obj->unk34, obj->unk28, (s16)obj->jumpLength, (s16)obj->jumpFrame);
                obj->unk20 = tween_lerp(obj->unk38, obj->unk2C, (s16)obj->jumpLength, (s16)obj->jumpFrame);
            }
            if (obj->jumpFlags & BIGOBJ_JUMP_ACTIVE)
                tween_groups_obj_step_move(obj);
            return 0;
        case 5:
            if ((s16)++obj->jumpFrame > (s16)obj->jumpLength)
            {
                obj->unk40 = 0;
                continue;
            }
            {
                s32 to = (s16)obj->unk4E;
                s32 n = (s16)obj->jumpLength;
                s32 t = (s16)obj->jumpFrame;
                s32 a;

                if (n <= 0)
                    n = 1;
                if (t < 0)
                    t = 0;
                if (t > n)
                    t = n;
                a = tween_term2(0, to, n, t);
                angle = tween_term3(0, to, n, t) + a;
            }
            sin = gSineTable[angle & 0xFF] / 64;
            cos = gCosineTable[angle & 0xFF] / 64;
            obj->unk18 = ((s32)obj->unk30 * cos + (s32)obj->unk38 * sin) >> 8;
            obj->unk20 = (-(s32)obj->unk30 * sin + (s32)obj->unk38 * cos) >> 8;
            triple_add((struct Triple *)&obj->unk18, (struct Triple *)&obj->unk24);
            return 0;
        case 6:
            if ((s16)++obj->jumpFrame > (s16)obj->jumpLength)
            {
                obj->unk40 = 0;
                continue;
            }
            return 0;
        case 7:
            /* wait until the flags in jumpLength are clear (next is then 0) */
            if ((next = (s16)(gUnk_0300102C & obj->jumpLength)) != 0)
                break;
            goto set_state;
        case 8:
            if (((struct SpriteBits12 *)((u8 *)obj->unk10 + 0x12))->bit4)
            {
                if ((s16)++obj->jumpFrame >= (s16)obj->jumpLength)
                {
                    obj->unk40 = 0;
                    continue;
                }
                obj_load_record((void *)obj->unk10, *((u8 *)obj->unk10 + 0x21), -1, 0, 0);
                sprite_update_cd0((void *)obj->unk10);
                ((struct SpriteMode12 *)((u8 *)obj->unk10 + 0x12))->mode = 1;
            }
            return 0;
        default:
            continue;
        }
        return 0;
    }
}
END_NONMATCH

/* Starts a parabolic jump of `height` (pixels, negative is up) lasting `length` frames, stepped by
 * tween_groups_obj_step_move. oneWay makes it half an arc: with height < 0 a rise that stays up,
 * otherwise a drop of `height` pixels (the ground moves down and the offset starts that far up). */
void tween_groups_obj_start_move(struct BigObj *obj, s32 height, s32 length, u8 oneWay)
{
    s16 *jumpLength;
    s32 half;
    u16 *flags;
    register s32 zero asm("r6");

    jumpLength = &obj->jumpLength;
    zero = 0;
    *jumpLength = length | zero;
    zero = 0;
    if (oneWay)
    {
        obj->jumpCurve = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((*jumpLength * *jumpLength) << 8, height);
        if (height < 0)
        {
            obj->jumpPeak = height << 8;
            obj->unk56 = BIGOBJ_ANIM_JUMP_UP;
            flags = &obj->jumpFlags;
            *flags |= BIGOBJ_JUMP_RISING;
        }
        else
        {
            obj->jumpPeak = -height << 8;
            obj->unk1C -= obj->jumpPeak;
            obj->unk3C = obj->jumpPeak;
            obj->unk56 = BIGOBJ_ANIM_JUMP_DOWN;
            obj->jumpFlags &= (u16)~BIGOBJ_JUMP_RISING;
        }
        obj->jumpFlags |= BIGOBJ_JUMP_ONE_WAY | BIGOBJ_JUMP_ACTIVE;
    }
    else
    {
        half = length / 2;
        obj->jumpCurve = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((half * half) << 8, height);
        obj->jumpPeak = height << 8;
        obj->unk56 = BIGOBJ_ANIM_JUMP_UP;
        flags = &obj->jumpFlags;
        *flags |= BIGOBJ_JUMP_RISING | BIGOBJ_JUMP_ACTIVE;
        *flags |= zero;
        *flags &= (u16)~BIGOBJ_JUMP_ONE_WAY;
    }
}

/* One frame of the jump tween_groups_obj_start_move started: sets the height offset unk3C on the
 * parabola peak -/+ t^2 * 65536 / jumpCurve, t being the frames from the top of the arc. A full arc
 * passes its top halfway (and switches to the falling animation there); a one-way rise has its top
 * at the end, a one-way drop at the start. */
void tween_groups_obj_step_move(struct BigObj *obj)
{
    s32 fromTop;
    s32 halfLength;

    if (obj->jumpFlags & BIGOBJ_JUMP_ONE_WAY)
    {
        if (obj->jumpFlags & BIGOBJ_JUMP_RISING)
        {
            fromTop = (s16)obj->jumpFrame - (s16)obj->jumpLength;
        }
        else
        {
            fromTop = (s16)obj->jumpFrame;
            obj->unk3C = obj->jumpPeak + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((fromTop * fromTop) << 16, obj->jumpCurve);
            return;
        }
    }
    else
    {
        halfLength = (s16)obj->jumpLength / 2;
        if (obj->jumpFlags & BIGOBJ_JUMP_RISING)
        {
            if (halfLength < (s16)obj->jumpFrame)
            {
                obj->jumpFlags &= (u16)~BIGOBJ_JUMP_RISING;
                obj->unk56 = BIGOBJ_ANIM_JUMP_DOWN;
            }
        }
        fromTop = (s16)obj->jumpFrame - halfLength;
    }
    obj->unk3C = obj->jumpPeak - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((fromTop * fromTop) << 16, obj->jumpCurve);
}

u32 *create_obj_group_5005(u32 *table)
{
  s32 i;
  s32 n;
  s32 *counter;
  u32 *entry;
  u8 **new_var3;
  s32 slot;
  s32 zero;
  struct BigObj *obj;
  u8 *new_var2;
  *table = 0;
  lookup_or_alloc_13b4(4, 0x5005, -1, 1);
  lookup_or_alloc_14b8(4, 0x5005, -1, 1);
  find_or_alloc_obj_slots(4, 0x5005, 0, 0, 0, &slot, -1);
  counter = &i;
  n = 0;
  zero = 0;
  do
  {
    i = n;
    new_var3 = &new_var2;
    new_var2 = ((u8 *) table) + 4;
    entry = &((u32 *) (*new_var3))[i];
    obj = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup5005Tag, 0), 0);
    *entry = (u32) obj;
    obj->unk10 = (u32) create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    obj_load_record((void *) obj->unk10, 0, -1, 0, zero);
    sprite_update_cd0((void *) obj->unk10);
    *((u8 *) (obj->unk10 + 0x1F)) = 0;
    *((u16 *) (obj->unk10 + 0xE)) = zero;
    obj->unk14 = zero;
    obj_release_slots((void *) ((struct BigObj *) (*entry))->unk10);
    n = i + 1;
  }
  while (n <= 2);

  return table;
}

struct PairChild
{
    u8 filler0[0x10];
    void *unk10;
    u8 filler14[0x2C];
    u32 unk40;
    u32 unk44;
    u16 unk48;
};

struct PairObj
{
    u32 unk0;
    struct PairChild *unk4;
    struct PairChild *unk8;
    struct PairChild *unkC;
};

extern u8 gSys[];
extern s16 gAnimLangPairChildA[];
extern s16 gAnimLangPairChildB[];
extern u8 gObjScript08213904[];
extern u8 gObjScript08213964[];

static inline void set_pair_child_table(struct PairChild *child, u8 *table)
{
    child->unk44 = (u32)table;
    child->unk48 = 0;
    child->unk40 = 0;
}

static inline void load_pair_record(void *sprite, s16 *table)
{
    obj_load_record(sprite, *(s16 *)((u8 *)table + (gSys[0x8C0] << 1)), 0, 0, 0);
}

/* Shows the rope-jump level banner for `level` (1..ROPE_JUMP_LEVELS): its first part gets the
   current language's record from gAnimLangPairChildA (gSys[0x8C0] is the language). For levels
   1-4 the second part gets the language's record from gAnimLangPairChildB and the third the
   level's digit (record level + 0x44). Each shown part starts its script from the beginning. */
void obj_init_pair(struct PairObj *banner, u32 level)
{
    banner->unk0 = 1;
    load_pair_record(banner->unk4->unk10, gAnimLangPairChildA);
    set_pair_child_table(banner->unk4, gObjScript08213904);
    if (level - 1 <= 3)
    {
        load_pair_record(banner->unk8->unk10, gAnimLangPairChildB);
        set_pair_child_table(banner->unk8, gObjScript08213964);
        obj_load_record(banner->unkC->unk10, level + 0x44, 0, 0, 0);
        set_pair_child_table(banner->unkC, gObjScript08213964);
    }
}

extern u8 gTweenGroup5001Tag[];
void obj_refresh_triples(u32 *table);

/* The table create_obj_group_5001 fills: 2 rows of 3 objects */
struct ObjGroup5001
{
    u32 unk0;
    u32 cells[6];
};

/* The four 2-bit fields of a sprite's byte 0x1F */
struct SpriteAttr1F
{
    u8 field0 : 2;
    u8 field2 : 2;
    u8 field4 : 2;
    u8 field6 : 2;
};

static inline void restart_slot_from_table(struct PairChild **slot, u32 *classes, s32 offset)
{
    set_pair_child_table(*slot, *(u8 **)(offset + (u32)classes));
    obj_script_step((struct BigObj *)*slot);
    set_pair_child_table(*slot, gObjScript082139ee);
}

/* Builds the 2x3 grid of tween objects for group 0x5001 into table[1..6]: each gets a
 * big object with a sprite (loaded from record row + 0x10) and its class table entry. */
u32 *create_obj_group_5001(u32 *table)
{
  s32 row;
  s32 col;
  s32 slot;
  int flag;
  s32 offset;
  u32 *slots;
  u32 *slot_ptr;
  struct BigObj *obj;
  struct SpriteAttr1F *attr;
  lookup_or_alloc_13b4(4, 0x5001, -1, 1);
  lookup_or_alloc_14b8(4, 0x5001, -1, 1);
  find_or_alloc_obj_slots(4, 0x5001, 0, 0, 0, &slot, -1);
  for (row = 0; row <= 1; row++)
  {
    for (col = 0; col <= 2; col++)
    {
      slots = (u32 *) (((u8 *) table) + 4);
      offset = ((row * 3) + col) << 2;
      slot_ptr = (u32 *) (((u8 *) slots) + offset);
      obj = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup5001Tag, 0), 0);
      *slot_ptr = (u32) obj;
      obj->unk10 = (u32) create_obj_de4(4, 0x5001, 0, -1, -1, -1, -1);
      obj_load_record((void *) obj->unk10, row + 0x10, -1, 0, 0);
      sprite_update_cd0((void *) obj->unk10);
      attr = (struct SpriteAttr1F *) (obj->unk10 + 0x1F);
      flag = 1;
      attr->field6 = flag;
      attr->field4 = flag;
      attr->field2 = flag;
      attr->field0 = flag;
      *((u16 *) (obj->unk10 + 0xE)) = 0;
      obj->unk14 = 0;
      set_pair_child_table((struct PairChild *) (*slot_ptr), *((u8 **) (((u8 *) gObjGroup5001Classes) + offset)));
    }

  }

  obj_refresh_triples(table);
  return table;
}

void init_obj_table_classes(u32 *table)
{
    s32 row = 0;
    u32 base = (u32)(table + 1);
    s32 next;

    while (1)
    {
        s32 twice = row << 1;
        s32 off;
        s32 ofs;
        struct PairChild **entry;
        struct PairChild **first;
        register u32 *classes asm("r6");

        next = row + 1;
        off = (twice + row) << 2;
        entry = (struct PairChild **)(off + base);
        first = entry;
        classes = gObjGroup5001Classes;
        restart_slot_from_table(entry, classes, off);
        entry++;
        ofs = off + 4;
        restart_slot_from_table(entry, classes, ofs);
        ofs = off + 8;
        restart_slot_from_table(first + 2, classes, ofs);
        row = next;
        if (row > 1)
        {
            break;
        }
    }
}
extern u8 gTweenGroup500bTag[];
void obj_refresh_children(struct BigObj *obj);

/* Builds the four-part object group 0x500B: its tables are reserved first, then each part is a heap
   object (gTweenGroup500bTag) with its own sprite (created from gObjGroup500bClasses) and record.
   The group's language label is loaded last, and the children are refreshed. */
struct BigObj *create_obj_group_500b(struct BigObj *obj)
{
  s32 i;
  s32 classOfs;
  s32 found;
  int one;
  u32 *children;
  struct BigObj *child;
  struct SpriteAttr1F *attr;
  lookup_or_alloc_13b4(4, 0x500B, -1, 1);
  lookup_or_alloc_14b8(4, 0x500B, -1, 1);
  find_or_alloc_obj_slots(4, 0x500A, 0, 0, 0, &found, -1);
  children = (u32 *) obj;
  for (i = 0; i <= 3; i++)
  {
    classOfs = i << 2;
    child = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup500bTag, 0), 0);
    one = 1;
    children[i] = (u32) child;
    child->unk10 = (u32) create_obj_de4(4, 0x500B, 0, -one, -one, -one, -one);
    obj_load_record((void *) child->unk10, 0, -one, 0, 0);
    sprite_update_cd0((void *) child->unk10);
    attr = (struct SpriteAttr1F *) (0x1F + child->unk10);
    attr->field6 = 1;
    attr->field4 = 1;
    attr->field2 = 1;
    attr->field0 = 1;
    *((u16 *) (child->unk10 + 0xE)) = 0;
    child->unk14 = 0;
    set_pair_child_table((struct PairChild *) children[i], *((u8 **) (((u8 *) gObjGroup500bClasses) + classOfs)));
  }

  obj_load_record((void *) ((struct BigObj *) obj->unkC)->unk10, gAnimLangChildC[gSys[0x8C0]], 0, 0, 0);
  obj_refresh_children(obj);
  return obj;
}

extern u32 gObjGroup500bClasses[];
extern s16 gAnimLangChildC[];

/* obj_set_fields_18, inlined */
static inline void big_obj_set_fields_18(struct BigObj *obj, s32 x, s32 y, s32 z)
{
    obj->unk18 = x;
    obj->unk1C = y;
    obj->unk20 = z;
}

/*
 * Sets up the four parts of object group 0x500B: each part gets its class word from gObjGroup500bClasses and its
 * script, then runs the script step and the class setup (mode 6, offset i * 8). The last part's label is loaded
 * from the language table, and the flagged variant also moves that part to its alternate position.
 */
void obj_init_children_classes(struct BigObj **children, u8 flagged)
{
    s32 i;
    u32 *classWord;
    struct BigObj *child;
    u32 script;

    for (i = 0; i < 4; i++)
    {
        classWord = (u32 *)((u8 *)gObjGroup500bClasses + (i << 2));
        child = children[i];
        child->unk44 = *classWord;
        child->unk48 = 0;
        child->unk40 = 0;
        script = (u32)gObjScript08213b74;
        obj_script_step(children[i]);
        obj_set_class_38fa(children[i], 6, i * 8);
        children[i]->unk44 = script;
        children[i]->unk48 = 0;
    }
    if (flagged)
    {
        obj_load_record((void *)children[3]->unk10, gAnimLangChildCFlagged[gSys[0x8C0]], 0, 0, 0);
        big_obj_set_fields_18(children[3], 0x3C00, -0x1000, 0);
    }
    else
    {
        obj_load_record((void *)children[3]->unk10, gAnimLangChildC[gSys[0x8C0]], 0, 0, 0);
    }
}

u32 obj_tween_step(struct TweenObj *obj)
{
    s32 a[2];

    switch (obj->unk24)
    {
    case 0:
        return 1;
    case 1:
        if (++obj->unk2C > obj->unk28)
        {
            obj->unk24 = 0;
            return 1;
        }
        {
            s32 from = obj->unk10;
            s32 to = obj->unk8;
            s32 n = obj->unk28;
            s32 t = obj->unk2C;

            if (n <= 0)
                n = 1;
            if (t < 0)
                t = 0;
            if (t > n)
                t = n;
            a[0] = tween_term2(from, to, n, t);
            obj->unk0 = a[0] + tween_term3(from, to, n, t) + from;
        }
        {
            s32 from = obj->unk14;
            s32 to = obj->unkC;
            s32 n = obj->unk28;
            s32 t = obj->unk2C;

            if (n <= 0)
                n = 1;
            if (t < 0)
                t = 0;
            if (t > n)
                t = n;
            a[1] = tween_term2(from, to, n, t);
            obj->unk4 = a[1] + tween_term3(from, to, n, t) + from;
        }
        break;
    case 2:
        if (++obj->unk2C > obj->unk28)
        {
            obj->unk24 = 0;
            return 1;
        }
        obj->unk0 = tween_lerp(obj->unk10, obj->unk8, obj->unk28, obj->unk2C);
        obj->unk4 = tween_lerp(obj->unk14, obj->unkC, obj->unk28, obj->unk2C);
        break;
    }
    do
    {
        obj->unk18 = obj->unk0 >> 8;
        obj->unk1C = obj->unk4 >> 8;
    } while (0);
    return 0;
}

/* Returns the save-block word that holds save flag `flagId` (0x000-0x1B5F): the flag words sit at
 * gUnk_03000FC0 + 0x20, 32 flags each. */
u32 *flag_word_ptr(u16 flagId)
{
    return (u32 *)(gUnk_03000FC0 + 0x20 + ((flagId >> 5) << 2));
}

/* Reads save flag `flagId` (0x000-0x1B5F) from the save block (gUnk_03000FC0, flag words at +0x20).
 * Returns 0 or 1. */
u32 get_flag_bit(u32 flagId)
{
    u32 packed = flagId << 16;
    u32 bit = (packed & 0x1F0000) >> 16;
    u8 *saveBlock = gUnk_03000FC0;
    u32 index = (packed >> 21) << 2;
    u32 *word;
    saveBlock += 0x20;
    word = (u32 *)(saveBlock + index);
    return (*word >> bit) & 1;
}

/* Sets save-block flag `flag` (bit flag & 0x1F of the word at save + 0x20 + (flag >> 5) * 4) to value & 1.
 * The same bits set_flag writes for flags below 0x1B60. */
void tween_groups_set_flag_bit(u16 flag, u8 value)
{
    u32 *word = (u32 *)(gUnk_03000FC0 + 0x20 + ((flag >> 5) << 2));
    u32 bit = flag & 0x1F;

    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* Copies the scroll position (unk18 = x, unk1C = y) into the BG shadow registers of each layer whose
 * bit is set in unk20 (bit 0 BG0, bit 1 BG1, bit 2 BG2, bit 3 BG3). Each shadow is an HOFS/VOFS pair. */
void obj_copy_pos_to_shadow(struct TweenObj *obj)
{
    vu16 *shadow;

    if (obj->unk20 & 1)
    {
        shadow = gUnk_02000010;
        *shadow++ = obj->unk18;
        *shadow = obj->unk1C;
    }
    if (obj->unk20 & 2)
    {
        shadow = gUnk_02000014;
        *shadow++ = obj->unk18;
        *shadow = obj->unk1C;
    }
    if (obj->unk20 & 4)
    {
        shadow = gUnk_02000018;
        *shadow++ = obj->unk18;
        *shadow = obj->unk1C;
    }
    if (obj->unk20 & 8)
    {
        shadow = gUnk_0200001C;
        *shadow++ = obj->unk18;
        *shadow = obj->unk1C;
    }
}

/* Returns 1 when the object is not tweening (TweenObj.unk24 is 0), else 0. */
u32 obj_is_idle(struct TweenObj *obj)
{
    u32 idle = 0;
    if (obj->unk24 == 0)
    {
        idle = 1;
    }
    return idle;
}

/* Starts a linear tween of obj from its current position to (x, y). The tween lasts as many frames as the
 * distance in pixels (the square root of dx^2 + dy^2, at least 1), and no frames have run yet. */
void obj_start_tween_len(struct TweenObj *obj, u32 x, u32 y)
{
    s32 dx;
    s32 dy;
    s32 len;

    obj->unk10 = obj->unk0;
    obj->unk14 = obj->unk4;
    obj->unk8 = x;
    obj->unkC = y;
    dx = ((s32)obj->unk0 - (s32)x) >> 8;
    dy = ((s32)obj->unk4 - (s32)y) >> 8;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    obj->unk28 = len;
    if (len < 0)
    {
        obj->unk28 = 1;
    }
    obj->unk2C = 0;
    obj->unk24 = 2;
}

/* Starts a tween of obj from its current position to (x, y) over `frames` frames, none run yet. The
 * tween is eased (unk24 1) when phase2 is 0, linear (unk24 2) otherwise. */
void obj_start_tween(struct TweenObj *obj, u32 x, u32 y, u32 frames, u32 phase2)
{
    obj->unk10 = obj->unk0;
    obj->unk14 = obj->unk4;
    obj->unk8 = x;
    obj->unkC = y;
    obj->unk28 = frames;
    obj->unk2C = 0;
    if (phase2 == 0)
    {
        obj->unk24 = 1;
    }
    else
    {
        obj->unk24 = 2;
    }
}

/* Puts the tween object at (x, y), 1/256 px, with its tween start and target there too, in pixels
   (x >> 8, y >> 8), and stops any tween (state 0, idle). */
void obj_set_pos(struct TweenObj *obj, u32 x, u32 y)
{
    obj->unk10 = x;
    obj->unk8 = x;
    obj->unk0 = x;
    obj->unk14 = y;
    obj->unkC = y;
    obj->unk4 = y;
    obj->unk18 = (s32)x >> 8;
    obj->unk1C = (s32)y >> 8;
    obj->unk24 = 0;
}

/* Frees mem when bit 0 of flags is set; the flags come from the caller's free-on-release argument. */
void free_if_bit0(void *mem, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(mem);
    }
}

/* Resets a tween object: stores flags in unk20 and zeroes its position, tween target and start, and
 * the tween state. Returns obj. */
struct TweenObj *obj_clear(struct TweenObj *obj, u16 flags)
{
    obj->unk20 = flags;
    obj->unk24 = 0;
    obj->unk1C = 0;
    obj->unk18 = 0;
    obj->unk14 = 0;
    obj->unk10 = 0;
    obj->unkC = 0;
    obj->unk8 = 0;
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk2C = 0;
    obj->unk28 = 0;
    return obj;
}

/* Returns 1 if the timer has reached its limit (counter >= limit), else 0. Doesn't count. */
u32 cmp_u16_pair_ge(struct Timer *timer)
{
    u32 result = 0;
    if (timer->counter >= timer->limit)
    {
        result = 1;
    }
    return result;
}

/* Counts the timer up by one frame toward its limit. Returns 1 once the counter has reached the
 * limit (this tick or earlier), else 0. */
u32 timer_tick(struct Timer *timer)
{
    u16 counter = timer->counter;
    u16 limit = timer->limit;
    u32 next;
    if (counter >= limit)
    {
        return 1;
    }
    next = counter + 1;
    timer->counter = next;
    if ((u16)next >= limit)
    {
        return 1;
    }
    return 0;
}

/* Sets the timer to count up to limit frames (at least one) and restarts the counter at 0. */
void timer_set(struct Timer *timer, u32 frames)
{
    u16 value = frames;
    timer->limit = value;
    if (value == 0)
    {
        timer->limit = 1;
    }
    timer->counter = 0;
}

/* Frees block only when bit 0 of flags is set. */
void free_if_bit0_b(void *block, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(block);
    }
}

/* Sets the timer to count 16 frames and clears its counter. Used by objects that start a default wait. */
void timer_init_default(struct Timer *timer)
{
    timer->limit = 0x10;
    timer->counter = 0;
}

/* Returns 1 when all four children in obj are done: a child is done when its unk44 is 0 or its
 * unk40 is 1. Returns 0 as soon as one child is still busy. */
u32 obj_children_done(u32 *obj)
{
    struct PairChild *child;
    u32 done;
    u32 state;

    child = (struct PairChild *)obj[0];
    if (child->unk44 == 0)
    {
        goto set0;
    }
    state = child->unk40;
    done = 0;
    if (state == 1)
    {
set0:
        done = 1;
    }
    if (!done)
    {
        return 0;
    }
    child = (struct PairChild *)obj[1];
    if (child->unk44 == 0)
    {
        goto set1;
    }
    state = child->unk40;
    done = 0;
    if (state == 1)
    {
set1:
        done = 1;
    }
    if (!done)
    {
        return 0;
    }
    child = (struct PairChild *)obj[2];
    if (child->unk44 == 0)
    {
        goto set2;
    }
    state = child->unk40;
    done = 0;
    if (state == 1)
    {
set2:
        done = 1;
    }
    if (!done)
    {
        return 0;
    }
    child = (struct PairChild *)obj[3];
    if (child->unk44 == 0)
    {
        goto set3;
    }
    state = child->unk40;
    done = 0;
    if (state == 1)
    {
set3:
        done = 1;
    }
    if (done)
    {
        return 1;
    }
    return 0;
}
