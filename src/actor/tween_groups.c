/* agbcc: -fno-builtin */
/* Tween groups: object scripts, jump tweens, child objects and their lists, sprite creation,
 * flags and timers. */

#include "global.h"
#include "struct/sprite_pos.h"
#include "struct/sprite_bits12.h"
#include "struct/sprite_bits11.h"
#include "struct/big_obj.h"
#include "struct/sprite_flags11.h"
#include "struct/sys.h"
#include "struct/obj_class.h"
#include "struct/sprite.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"

extern struct Sys gSys;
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

/* BigObj.unk56 while jumping */
#define BIGOBJ_ANIM_JUMP_UP 2
#define BIGOBJ_ANIM_JUMP_DOWN 3

/* BigObj.jumpFlags */
#define BIGOBJ_JUMP_ACTIVE 2  /* a jump is in progress */
#define BIGOBJ_JUMP_RISING 4  /* still before the top of the arc */
#define BIGOBJ_JUMP_ONE_WAY 8 /* only half an arc: a rise that stays up, or a drop to the ground */

extern u8 *gUnk_03000FC0;
extern const u8 gClassEac8[];
extern u8 gBigObjTag[];

extern u16 gUnk_02000010[];
extern u16 gUnk_02000014[];
extern u16 gUnk_02000018[];
extern u16 gUnk_0200001C[];
extern u32 gObjGroup500bClasses[];
extern u32 gObjGroup5001Classes[];
extern u8 gTweenGroup5005Tag[];
extern u8 gObjScript082139ee[];
extern s16 gAnimLangChildC[];
extern s16 gAnimLangChildCFlagged[];
extern u8 gObjScript08213b74[];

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

/* byte 0x12 of a sprite, with its bits 1-2 */
struct SpriteMode12
{
    u32 bit0 : 1;
    u32 mode : 2;
    u32 bit3 : 1;
    u32 bit4 : 1;
    u32 hi : 3;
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

typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));

extern s16 gUnk_0300102C;
void obj_set_home_params(struct Obj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag);

/* Eased (cubic) from `from` to `to` over n frames, at frame t: from + (to - from) * (3s^2 - 2s^3)
 * with s = t / n. Each of the two terms fetches the divide routine into its own pointer. */
static inline s32 tween_ease(s32 from, s32 to, s32 n, s32 t)
{
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 from3;
    s32 first;
    s32 second;

    if (n <= 0)
        n = 1;
    if (t < 0)
        t = 0;
    if (t > n)
        t = n;
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    from3 = from * 3;
    first = divide(divide((to * 3 - from3) * t, n) * t, n);
    divide2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    second = divide2(divide2(divide2((from - to) * 2 * t, n) * t, n) * t, n);
    return second + first + from;
}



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

u32 obj_script_step(struct BigObj *obj)
{
    s16 cmd;
    s32 next;
    s32 angle;
    s32 sin;
    s32 cos;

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
                    obj_set_home_params((struct Obj *)obj, obj->unk18 + (((s16 *)obj->unk44)[obj->unk48] << 8),
                                        obj->unk1C + (((s16 *)obj->unk44)[obj->unk48 + 1] << 8),
                                        obj->unk20 + (((s16 *)obj->unk44)[obj->unk48 + 2] << 8), (u8)1);
                else
                {
                    s32 x = ((s16 *)obj->unk44)[obj->unk48] << 8;
                    s32 y = ((s16 *)obj->unk44)[obj->unk48 + 1] << 8;
                    s32 z = ((s16 *)obj->unk44)[obj->unk48 + 2] << 8;
                    u8 four = cmd == 4;

                    obj_set_home_params((struct Obj *)obj, x, y, z, four);
                }
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48 + 3];
                obj->unk48 += 4;
                next = 3;
                goto set_state;
            case 0x14:
                obj->unk56 = 1;
                obj_set_home_params((struct Obj *)obj, ((s16 *)obj->unk44)[obj->unk48] << 8, obj->unk1C, obj->unk20, (u8)1);
                obj->jumpLength = ((s16 *)obj->unk44)[obj->unk48 + 1];
                obj->unk48 += 2;
                next = 3;
                goto set_state;
            case 5:
            case 0x18:
                obj_set_home_params((struct Obj *)obj, ((s16 *)obj->unk44)[obj->unk48] << 8, obj->unk1C,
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
                obj->unk18 = tween_ease(obj->unk30, obj->unk24, (s16)obj->jumpLength, (s16)obj->jumpFrame);
                obj->unk1C = tween_ease(obj->unk34, obj->unk28, (s16)obj->jumpLength, (s16)obj->jumpFrame);
                obj->unk20 = tween_ease(obj->unk38, obj->unk2C, (s16)obj->jumpLength, (s16)obj->jumpFrame);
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
            angle = tween_ease(0, (s16)obj->unk4E, (s16)obj->jumpLength, (s16)obj->jumpFrame);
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
    obj_load_record(sprite, *(s16 *)((u8 *)table + (gSys.lang << 1)), 0, 0, 0);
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

  obj_refresh_triples((struct Obj *)table);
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

  obj_load_record((void *) ((struct BigObj *) obj->unkC)->unk10, gAnimLangChildC[gSys.lang], 0, 0, 0);
  obj_refresh_children((struct Obj *)obj);
  return obj;
}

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
        obj_set_class_38fa((struct Obj *)children[i], 6, i * 8);
        children[i]->unk44 = script;
        children[i]->unk48 = 0;
    }
    if (flagged)
    {
        obj_load_record((void *)children[3]->unk10, gAnimLangChildCFlagged[gSys.lang], 0, 0, 0);
        big_obj_set_fields_18(children[3], 0x3C00, -0x1000, 0);
    }
    else
    {
        obj_load_record((void *)children[3]->unk10, gAnimLangChildC[gSys.lang], 0, 0, 0);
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
u8 get_flag_bit(u32 flagId)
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
u8 obj_is_idle(struct TweenObj *obj)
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
u8 timer_tick(struct Timer *timer)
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
u8 obj_children_done(u32 *obj)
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

struct Obj
{
    u32 unk0;
    struct Obj *unk4;
    struct Obj *unk8;
    const void *unkC;
    void *unk10;
    void *unk14;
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
    u32 unk40;
    const void *unk44;
    u16 unk48;
    u16 unk4A;
    u16 unk4C;
    u8 filler4E[0x52 - 0x4E];
    u16 unk52;
    u16 unk54;
    u16 unk56;
    u16 unk58;
    u16 unk5A;
    u8 filler5C[0x64 - 0x5C];
    void *unk64;
};

struct ObjList
{
    struct Obj *head;
    struct Obj *tail;
    u32 count;
};

/* two groups of three child objects after the first word */
struct Triples
{
    u32 unk0;
    struct Obj *kids[2][3];
};

/* The four 2-bit priority fields of a sprite's attribute byte (Sprite.unk1F). */
struct Prio4Bits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

extern const u8 gTweenGroupVtable[];
extern const u8 gClassEad8[];
extern const u8 gClassEae8[];
extern const u8 gUnk_082138FA[];
extern const u8 gObjScript08213a04[];
extern const void *gChildTableByLang[];
extern const u8 gObjScript08213936[];
extern const u8 gObjScript08213b8a[];
extern const s16 gAnimLangSingleChild[];
extern const u8 gPackedGfxBufferTag[];
extern void (*gUnk_03000C84)(const void *src, void *dst);

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

static inline void obj_run_behavior(struct Obj *child)
{
    if (child != 0)
    {
        struct ObjClass *cls = (struct ObjClass *)child->unkC;

        cls->unkC((u8 *)child + cls->unk8, 3);
    }
}
void cpu_fast_set(void *src, void *dst, u32 control);

/* Gives the object's child its class for the current language: the entry of gChildTableByLang at the language index in gSys (lang8C0), then clears the child's counters. */
void obj_set_child_table(struct Obj *obj)
{
    const void **langTable = gChildTableByLang;
    const void **langEntry = langTable + gSys.lang;
    struct Obj *child = (struct Obj *)obj->unkC;

    child->unk44 = *langEntry;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Shows the last three decimal digits of value on three digit sprites: each digit (0-9) is
 * loaded as that sprite's animation, hundreds on obj->unk8, tens on obj->unk4, ones on obj->unk0. */
void obj_load_scaled_anims(struct Obj *obj, u32 value)
{
    s32 (*div)(s32, s32);
    s32 (*mod)(s32, s32);
    s32 digit;

    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    mod = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424);
    digit = div(mod(value, 1000), 100);
    obj_load_record(obj->unk8->unk10, digit, 0, 0, 0);
    digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(
        MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(value, 100), 10);
    obj_load_record(obj->unk4->unk10, digit, 0, 0, 0);
    digit = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(value, 10);
    obj_load_record(((struct Obj *)obj->unk0)->unk10, digit, 0, 0, 0);
}

/* Sets up the object's four child sprites (its first four words, each a child pointer). Each child is
 * placed in class 6 at offset 8 per child index, then gets the child script gObjScript08213b8a and its
 * unk48 cleared. */
void obj_init_children_sprites(struct Obj *obj)
{
    struct Obj **children = (struct Obj **)obj;
    u32 i = 0;
    const void *script = gObjScript08213b8a;

    obj_set_class_38fa(children[0], 6, i * 8);
    children[0]->unk44 = script;
    children[0]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[1], 6, i * 8);
    children[1]->unk44 = script;
    children[1]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[2], 6, i * 8);
    children[2]->unk44 = script;
    children[2]->unk48 = 0;
    i++;
    obj_set_class_38fa(children[3], 6, i * 8);
    children[3]->unk44 = script;
    children[3]->unk48 = 0;
}

/* Runs one script step on each of a group's four children (pointers stored at the start of the group object), then updates each child's sprite position with no camera offset. */
void obj_refresh_children(struct Obj *group)
{
    struct Obj **children = (struct Obj **)group;

    obj_script_step((struct BigObj *)children[0]);
    update_obj_sprite_pos((struct BigObj *)children[0], 0, 0);
    obj_script_step((struct BigObj *)children[1]);
    update_obj_sprite_pos((struct BigObj *)children[1], 0, 0);
    obj_script_step((struct BigObj *)children[2]);
    update_obj_sprite_pos((struct BigObj *)children[2], 0, 0);
    obj_script_step((struct BigObj *)children[3]);
    update_obj_sprite_pos((struct BigObj *)children[3], 0, 0);
}

/* Runs the behaviour of each of the group's four children, then frees the group if bit 0 of flags is set. */
void obj_run_children_free(struct Obj *group, u32 flags)
{
    obj_run_behavior((struct Obj *)group->unk0);
    obj_run_behavior(group->unk4);
    obj_run_behavior(group->unk8);
    obj_run_behavior((struct Obj *)group->unkC);
    if ((flags & 1) != 0)
    {
        heap_free_b(group);
    }
}

/* Returns 1 when all six children of the triples have finished: a child counts as finished when it has no
 * script left (unk44 == NULL) or its state is 1. Returns 0 at the first child that is still running. */
u8 obj_triples_done(struct Obj *triples)
{
    s32 group, slot;
    for (group = 0; group < 2; group++)
        for (slot = 0; slot < 3; slot++)
        {
            struct Obj *child = ((struct Triples *)triples)->kids[group][slot];
            u32 done, state;
            if (!child->unk44)
                goto finished;
            state = child->unk40;
            done = 0;
            if (state == 1)
            {
finished:
                done = 1;
            }
            if (!done)
                return 0;
        }
    return 1;
}

/* point a child at a script and restart it */
static inline void child_set_script(struct Obj *child, const u8 *script)
{
    child->unk44 = script;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Points all six children of the triples at gObjScript08213a04 and restarts them. */
void obj_init_triples_class(struct Obj *triples)
{
    s32 group;
    s32 slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            child_set_script(((struct Triples *)triples)->kids[group][slot], gObjScript08213a04);
        }
    }
}

/* Gives child `slot` (1 to 3) of `group` (0 or 1) the script gObjScript08213a04 and clears its
 * counters. The children sit in obj->unk4 as a 2 x 3 table of object pointers (struct Triples). */
void obj_set_child_class_3a04(struct Obj *obj, u32 group, u32 slot)
{
    u32 index = slot - 1;
    u32 offset = (group * 3 + index) * 4;
    struct Obj **kids = &obj->unk4;
    struct Obj *child = *(struct Obj **)((u8 *)kids + offset);

    child->unk44 = gObjScript08213a04;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Runs each object's behaviour and updates its sprite position, for the 6 pointers in the two triples that
 * start at unk4 (3 pointers per triple). obj_run_triples_free does the same, then frees obj. */
void obj_refresh_triples(struct Obj *obj)
{
    s32 triple = 0;
    u32 base = (u32)&obj->unk4;
    s32 nextTriple;

    while (1)
    {
        s32 twice = triple << 1;
        struct Obj **entry;
        struct Obj **first;

        nextTriple = triple + 1;
        entry = (struct Obj **)(((twice + triple) << 2) + base);
        first = entry;

        obj_script_step((struct BigObj *)(*entry));
        update_obj_sprite_pos((struct BigObj *)(*entry++), 0, 0);
        obj_script_step((struct BigObj *)(*entry));
        update_obj_sprite_pos((struct BigObj *)(*entry), 0, 0);
        obj_script_step((struct BigObj *)first[2]);
        update_obj_sprite_pos((struct BigObj *)first[2], 0, 0);
        triple = nextTriple;
        if (triple > 1)
        {
            break;
        }
    }
}

/* Runs the behaviour of the 6 objects held in the two triples of pointers that start at unk4
 * (3 pointers per triple), then frees obj when bit 0 of flags is set. */
void obj_run_triples_free(struct Obj *obj, u32 flags)
{
    s32 triple = 0;
    u32 base = (u32)&obj->unk4;
    s32 next;

    while (1)
    {
        s32 twice = triple << 1;
        struct Obj **entry;
        struct Obj **first;

        next = triple + 1;
        entry = (struct Obj **)(((twice + triple) << 2) + base);
        first = entry;
        obj_run_behavior(*entry);
        obj_run_behavior(entry[1]);
        obj_run_behavior(first[2]);
        triple = next;
        if (triple > 1)
        {
            break;
        }
    }
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 if the object's first slot (unk0) is empty, 0 otherwise. */
u8 obj_slot0_is_empty(struct Obj *obj)
{
    u32 empty = 0;

    if (obj->unk0 == 0)
    {
        empty = 1;
    }
    return empty;
}

/* Starts an object that has a single child: marks it started (unk0 = 1), loads the record for the
   animation of the current language (gSys[0x8C0]) into the child's sprite, and gives the child the
   single-child object script with its counters cleared. */
void obj_init_single(struct Obj *obj)
{
    struct Obj *child;
    void *sprite;
    s32 anim;

    obj->unk0 = 1;
    sprite = obj->unk4->unk10;
    anim = gAnimLangSingleChild[gSys.lang];
    obj_load_record(sprite, anim, 0, 0, 0);
    child = obj->unk4;
    child->unk44 = gObjScript08213936;
    child->unk48 = 0;
    child->unk40 = 0;
}

/* Waits for the object's three child objects (unk4..unk10 slots). While the object is in its waiting state (unk0 == 1),
 * each child that is not finished gets one script step and a sprite position update. A child is finished when it has no
 * script (unk44 == NULL) or its state (unk40) is 1. When all three are finished, the object leaves the waiting state. */
void obj_wait_children_done(struct Obj *obj)
{
    struct Obj **children;
    u32 finishedCount, finished, state;
    s32 i;

    if (obj->unk0 == 0)
        return;
    if (obj->unk0 != 1)
        return;
    finishedCount = 0;
    children = (struct Obj **)&obj->unk4;
    for (i = 0; i < 3; i++)
    {
        struct Obj *child = children[i];
        if (!child->unk44)
            goto childDone;
        state = child->unk40;
        finished = 0;
        if (state == 1)
        {
childDone:
            finished = 1;
        }
        if (finished)
            finishedCount++;
        else
        {
            obj_script_step((struct BigObj *)children[i]);
            update_obj_sprite_pos((struct BigObj *)children[i], 0, 0);
        }
    }
    if (finishedCount == 3)
        obj->unk0 = 0;
}

/* Runs the behaviour of the group's three child objects (unk4, unk8, unkC), then frees the group
 * when flags bit 0 is set. The register variable pins the group in r5, which the match needs. */
void obj_run_children3_free(struct Obj *group, u32 flags)
{
  struct Obj *parent;
  register struct Obj **slot asm("r4") = (struct Obj **) (&group->unk4);
  obj_run_behavior(group->unk4);
  obj_run_behavior(slot[1]);
  obj_run_behavior((struct Obj *) group->unkC);
  if (flags & 1)
  {
    heap_free_b(group);
  }
}

/* Updates the on-screen position of every object in the list (update_obj_sprite_pos), using the camera
 * position camX, camY. */
void obj_list_update_pos(struct ObjList *list, u32 camX, u32 camY)
{
    struct Obj *node = list->head;

    while (node != 0)
    {
        update_obj_sprite_pos((struct BigObj *)node, camX, camY);
        node = node->unk8;
    }
}

/* Destroys a tween group: switches it to the gClassEad8 class, runs its child list's destroy
 * behavior (obj_list_drain), and frees the object itself when bit 0 of flags is set. */
void tween_groups_obj_destroy(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEad8;
    obj_list_drain((struct ObjList *)obj);
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Sets obj up as an empty list: both links cleared, tween-group vtable installed. Returns obj. */
void *obj_init_empty(struct Obj *obj)
{
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk8 = 0;
    obj->unkC = gTweenGroupVtable;
    return obj;
}

/* Clears the low two bits of unk5A, copies the position triple at unk18 to unk30, stores (a, b, c)
   as the home triple at unk24, and sets bit 0 of unk5A when flag is non-zero. */
void obj_set_home_params(struct Obj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag)
{
    u32 flagValue = flag.value;
    struct Triple *saved;
    struct Triple *pos;
    struct Triple *home;

    obj->unk5A &= 0xFFFC;
    saved = (struct Triple *)&obj->unk30;
    pos = (struct Triple *)&obj->unk18;
    saved->x = pos->x;
    saved->y = pos->y;
    saved->z = pos->z;
    home = (struct Triple *)&obj->unk24;
    home->x = a;
    home->y = b;
    home->z = c;
    if (flagValue != 0)
    {
        obj->unk5A |= 1;
    }
}

/* Switches the object to class `mode` and stores `offset`. Also resets unk44 (to gUnk_082138FA)
 * and the two u16 fields unk48 and unk4C to 0. */
void obj_set_class_38fa(struct Obj *obj, u32 mode, u32 offset)
{
    obj->unk4C = 0;
    obj->unk4A = offset;
    obj->unk44 = gUnk_082138FA;
    obj->unk48 = 0;
    obj->unk40 = mode;
}

/* Sets the object's home position (homeX, homeY, homeZ, with the home flag), then starts a tween move of
 * dist / target (tween_groups_obj_start_move, oneWay as its last argument) and switches the object to mode 4. */
void obj_setup_move(struct Obj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 dist, u32 target, ByteArg homeFlag, ByteArg oneWay)
{
    u32 f = homeFlag.value;
    u32 ram = oneWay.value;

    obj_set_home_params(obj, homeX, homeY, homeZ, (u8)f);
    tween_groups_obj_start_move((struct BigObj *)obj, dist, target, (u8)ram);
    obj_set_class_38fa(obj, 4, target);
}

/* Puts the object in a board slot: sets its home position (homeX, homeY, homeZ, with homeFlag), then switches it to class mode 3 with offset. */
void obj_setup_slot(struct Obj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 offset, ByteArg homeFlag)
{
    obj_set_home_params(obj, homeX, homeY, homeZ, homeFlag.value);
    obj_set_class_38fa(obj, 3, offset);
}

/* Starts a jump tween on obj (height, length, oneWay), then switches it to class mode 2 with length as its offset. */
void tween_start_set_cls38fa(struct Obj *obj, u32 height, u32 length, u8 oneWay)
{
    tween_groups_obj_start_move((struct BigObj *)obj, height, length, oneWay);
    obj_set_class_38fa(obj, 2, length);
}

/* Sets the object to class mode 6 with offset (see obj_set_class_38fa). */
void obj_init_class_38fa(struct Obj *obj, u32 offset)
{
    obj_set_class_38fa(obj, 6, offset);
}

/* Points the object at a new script table (unk44) and resets its script step (unk48) to 0. */
void obj_set_table_44(struct Obj *obj, void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
}

/* Points obj at its script table, restarts the script at the first command (state 0) and runs the first step. Returns the step's result (1 when the script is finished). */
u32 obj_set_table_and_init(struct Obj *obj, const void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
    obj->unk40 = 0;
    return obj_script_step((struct BigObj *)obj);
}

/* Points the object at its table (unk44) and clears its two counters (unk40, unk48). */
void obj_set_table_fields(struct Obj *obj, void *table)
{
    obj->unk44 = table;
    obj->unk48 = 0;
    obj->unk40 = 0;
}

/* Returns 1 when the object is finished: it has no table left (unk44 is null), or its state (unk40) is 1. Otherwise 0. */
u8 obj_is_done(struct Obj *obj)
{
    if (obj->unk44 == 0)
    {
        return 1;
    }
    if (obj->unk40 == 1)
    {
        return 1;
    }
    return 0;
}

/* Releases the object's sprites: unk10 and unk14, each only when it is set. The fields are left as they are. */
void obj_release_sprites(struct Obj *obj)
{
    if (obj->unk10 != 0)
    {
        obj_release_slots(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        obj_release_slots(obj->unk14);
    }
}

/* Refreshes the object's two sprites (unk10 and unk14), each only when it is set. */
void obj_update_sprites(struct Obj *obj)
{
    if (obj->unk10 != 0)
    {
        sprite_update_cd0(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        sprite_update_cd0(obj->unk14);
    }
}

/* Stores the object's position: x, y and z go to its fields at 0x18, 0x1C and 0x20. */
void obj_set_fields_18(struct Obj *obj, s32 x, s32 y, s32 z)
{
    obj->unk18 = x;
    obj->unk1C = y;
    obj->unk20 = z;
}

/* Saves the object's current mode fields (unk52, unk56) into their previous-frame slots (unk54, unk58),
   so the next frame can tell whether the animation mode changed. */
void obj_copy_mode_fields(struct Obj *obj)
{
    obj->unk54 = obj->unk52;
    obj->unk58 = obj->unk56;
}

/* Gives obj its sprite: makes it from the bank and sprite index, loads the sprite's
   animation record, updates it, and sets the sprite's 2-bit priority. */
void obj_create_sprite_14(struct Obj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId, u32 prio)
{
    obj->unk14 = create_obj_de4(bank, spriteIndex, withSize, -1, -1, -1, -1);
    obj_load_record(obj->unk14, recordId, -1, 0, 0);
    sprite_update_cd0(obj->unk14);
    ((struct Lo2Bits *)&((struct Sprite *)obj->unk14)->unk1F)->lo2 = prio & 3;
    ((struct Sprite *)obj->unk14)->unkE = 0xFFFF;
}

void obj_create_sprite_10(struct Obj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    struct Prio4Bits *bits;

    /* Creates the object's sprite from a bank/index pair, loads its animation
       record, and gives all four of its parts the same priority. */
    obj->unk10 = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record(obj->unk10, anim, -1, 0, 0);
    sprite_update_cd0(obj->unk10);
    bits = (struct Prio4Bits *)&((struct Sprite *)obj->unk10)->unk1F;
    bits->f6 = prio;
    bits->f4 = prio;
    bits->f2 = prio;
    bits->f0 = prio;
    ((struct Sprite *)obj->unk10)->unkE = 0;
    obj->unk14 = 0;
}

/* Points the object at its frame table (gFrameRecordOffsets or gSpriteFrameBaseByMode), which the animation code indexes by mode. */
void obj_set_frame_table(struct Obj *obj, void *table)
{
    obj->unk64 = table;
}

/* Releases the object's two sprite handles (unk10 and unk14). unkC is set to the class gClassEac8 while they are
 * released and to gClassEae8 after. With bit 0 of flags set the object itself is freed too. */
void obj_destroy_sprites(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEac8;
    if (obj->unk10 != 0)
    {
        release_obj_131c(obj->unk10);
    }
    if (obj->unk14 != 0)
    {
        release_obj_131c(obj->unk14);
    }
    obj->unkC = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 if any bit of mask is set in the gate flags (gUnk_0300102C), otherwise 0. */
u8 gate_flag_set(u16 mask)
{
    u32 bits = gUnk_0300102C & mask;
    return (-bits | bits) >> 31;
}

/* Clears all the gate flags (gUnk_0300102C), so every gate_flag_set check reads 0 again. */
void clear_gate_flags(void)
{
    gUnk_0300102C = 0;
}

/* Counts the objects in a list whose kind (unk0) equals the given kind. */
s32 obj_list_count_value(struct ObjList *list, u32 kind)
{
    struct Obj *node = list->head;
    u32 count = 0;

    while (node != 0)
    {
        if (node->unk0 == kind)
        {
            count++;
        }
        node = node->unk8;
    }
    return count;
}

/* Empties a list: takes the head node off one at a time (fixing the links of its neighbours, the
 * count and the tail or head when it was the last), then runs that node's behaviour. */
void obj_list_drain(struct ObjList *list)
{
    while (list->head != 0)
    {
        struct Obj *node = list->head;
        struct Obj *prev = node->unk4;

        if (prev != 0)
        {
            if (node->unk8 != 0)
            {
                prev->unk8 = node->unk8;
                node->unk8->unk4 = node->unk4;
            }
            else
            {
                prev->unk8 = 0;
                list->tail = node->unk4;
            }
        }
        else
        {
            if (node->unk8 != 0)
            {
                node->unk8->unk4 = prev;
                list->head = node->unk8;
            }
            else
            {
                list->tail = 0;
                list->head = 0;
            }
        }
        list->count--;
        obj_run_behavior(node);
    }
}

// Unlinks node from list: its neighbours' unk4 (previous) and unk8 (next) links are joined
// around it, head and tail are updated when it was an end, and count goes down. Then the
// node's class handler (unkC) runs on the node's block at cls->unk8 with mode 3.
void obj_list_remove_call(struct ObjList *list, struct Obj *node)
{
    struct Obj *prev = node->unk4;

    if (prev != 0)
    {
        if (node->unk8 != 0)
        {
            prev->unk8 = node->unk8;
            node->unk8->unk4 = node->unk4;
        }
        else
        {
            prev->unk8 = 0;
            list->tail = node->unk4;
        }
    }
    else
    {
        if (node->unk8 != 0)
        {
            node->unk8->unk4 = prev;
            list->head = node->unk8;
        }
        else
        {
            list->tail = 0;
            list->head = 0;
        }
    }
    list->count--;
    if (node != 0)
    {
        struct ObjClass *cls = (struct ObjClass *)node->unkC;

        cls->unkC((u8 *)node + cls->unk8, 3);
    }
}

/* Takes node out of the doubly linked list (unk4 = previous, unk8 = next): its neighbours are joined,
 * list->head or list->tail moves when node was an end, and list->count drops by one. */
void obj_list_unlink(struct ObjList *list, struct Obj *node)
{
    struct Obj *prev = node->unk4;

    if (prev != 0)
    {
        if (node->unk8 != 0)
        {
            prev->unk8 = node->unk8;
            node->unk8->unk4 = node->unk4;
        }
        else
        {
            prev->unk8 = 0;
            list->tail = node->unk4;
        }
    }
    else
    {
        if (node->unk8 != 0)
        {
            node->unk8->unk4 = prev;
            list->head = node->unk8;
        }
        else
        {
            list->tail = 0;
            list->head = 0;
        }
    }
    list->count--;
}

/* Appends obj to the end of the list (the links are unk4 = previous, unk8 = next) and counts it.
 * Does nothing if obj is already in the list. */
void list_insert(struct ObjList *list, struct Obj *obj)
{
    struct Obj *cur = list->head;

    while (cur != 0)
    {
        if (cur == obj)
        {
            return;
        }
        cur = cur->unk8;
    }
    if (list->head == 0)
    {
        obj->unk8 = 0;
        obj->unk4 = 0;
        list->tail = obj;
        list->head = obj;
    }
    else
    {
        list->tail->unk8 = obj;
        obj->unk4 = list->tail;
        obj->unk8 = 0;
        list->tail = obj;
    }
    list->count++;
}

/* Destroys a list object: switches its class to gClassEad8, drains its child list (obj_list_drain) and,
 * when flags bit 0 is set, frees the object. */
void list_destroy(struct Obj *list, u32 flags)
{
    list->unkC = gClassEad8;
    obj_list_drain((struct ObjList *)list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

/* Initialises a new object: sets its class to gClassEad8 and clears its first three words (unk0, unk4, unk8). */
void init_vt_08cdead8(struct Obj *obj)
{
    obj->unkC = gClassEad8;
    obj->unk4 = 0;
    obj->unk0 = 0;
    obj->unk8 = 0;
}

/* Switches the object to the gClassEae8 class, then frees the object when flags bit 0 is set. */
void obj_class_eae8_free(struct Obj *obj, u32 flags)
{
    obj->unkC = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Sets up an object as a gClassEae8 object: class pointer (unkC) to gClassEae8, the two pointers unk4 and unk8
 * cleared, and unk0 set to the given value. */
void init_vt_08cdeae8(struct Obj *obj, u32 value)
{
    obj->unkC = gClassEae8;
    obj->unk8 = 0;
    obj->unk4 = 0;
    obj->unk0 = value;
}

/* Fills the whole BG and OBJ palettes (256 colours each) with one colour, using CpuFastSet. */
void palette_fill(u16 color)
{
    u32 value = color | (color << 16);

    cpu_fast_set(&value, (void *)BG_PLTT, 0x01000080);
    value = color | (color << 16);
    cpu_fast_set(&value, (void *)OBJ_PLTT, 0x01000080);
}

/* Copies packed graphics from src to dst: the size is read from the packed header, the data is decompressed
   into a temporary buffer (gUnk_03000C84 is the RAM copy of the decompressor), then copied to VRAM and the
   buffer is freed. */
void vram_load_packed(const u8 *src, void *dst)
{
    u32 len = read_varlen_plus1((u8 *)src);
    void *buf = heap_alloc_raw(1, len, gPackedGfxBufferTag);

    gUnk_03000C84(src, buf);
    dma_copy_or_queue(buf, dst, len, 0x10, 2);
    heap_free(buf);
}
