/* agbcc: -fno-builtin */
/* Tween groups: object scripts, jump tweens, child objects and their lists, sprite creation,
 * flags and timers. */

#include "global.h"
#include "struct/mini_obj.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "stack_arg.h"
#include "system/ram_routines.h"
#include "actor/tween_groups.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

/* Linear from `from` to `to` over n frames, at frame t. */
static inline s32 tween_lerp(s32 from, s32 to, s32 n, s32 t)
{
    if (n <= 0)
        n = 1;
    if (t < 0)
        t = 0;
    if (t > n)
        t = n;
    return from + DIV((to - from) * t, n);
}

/* MiniObj.anim while jumping */
#define MINI_OBJ_ANIM_JUMP_UP 2
#define MINI_OBJ_ANIM_JUMP_DOWN 3

extern const struct MiniObjClass gClassEac8[];
extern u8 gBigObjTag[];

extern u32 gObjGroup500bClasses[];
extern u32 gObjGroup5001Classes[];
extern u8 gTweenGroup5005Tag[];
extern u8 gObjScript082139ee[];
extern s16 gAnimLangChildC[];
extern s16 gAnimLangChildCFlagged[];
extern u8 gObjScript08213b74[];

/* Sets up a freshly allocated BigObj (0x6C bytes): kind goes in unk0, the class and tag pointers are set,
   and the position, sprite, animation and jump fields all start at zero. Returns obj. */
struct MiniObj *obj_init_big(struct MiniObj *obj, u32 kind)
{
    u32 *words;
    u16 *halves;

    obj->next = NULL;
    obj->prev = NULL;
    obj->kind = kind;
    obj->vtable = gClassEac8;
    obj->state = 1;
    obj->shadow = NULL;
    obj->sprite = NULL;
    words = &obj->pos.x;
    obj->pos.x = 0;
    words[1] = 0;
    words[2] = 0;
    words += 3;
    obj->target.x = 0;
    words[1] = 0;
    words[2] = 0;
    words += 3;
    obj->start.x = 0;
    words[1] = 0;
    words[2] = 0;
    obj->jumpY = 0;
    obj->script = NULL;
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
    obj->records = NULL;
    obj->frames = gBigObjTag;
    return obj;
}

/* Puts the object's sprites on screen: their x and y come from the object's 8.8 fixed-point
 * position minus the camera. A sprite whose y is past 208 is moved off to x 0x178. */
void update_obj_sprite_pos(struct MiniObj *obj, u32 camX, u32 camY)
{
    struct Sprite *spriteA;
    struct Sprite *spriteB;
    struct Sprite *spriteA2;
    struct Sprite *spriteB2;
    struct Sprite *spriteA3;
    s32 screenX;
    s32 screenY;
    s32 height;

    spriteA = obj->sprite;
    if (spriteA != NULL)
    {
        spriteB = obj->shadow;
        if (spriteB != NULL)
        {
            screenX = (obj->pos.x >> 8) - camX;
            spriteB->x = screenX;
            spriteA->x = screenX;
            spriteA2 = obj->sprite;
            spriteB2 = obj->shadow;
            screenY = ((obj->pos.y + obj->pos.z) >> 8) - camY;
            spriteB2->y = screenY;
            spriteA2->y = screenY;
            spriteA3 = obj->sprite;
            screenY = (obj->jumpY >> 8) + (u16)spriteA3->y;
        }
        else
        {
            screenX = (obj->pos.x >> 8) - camX;
            spriteA->x = screenX;
            screenY = obj->pos.y + obj->jumpY + obj->pos.z;
            spriteA3 = obj->sprite;
            screenY = (screenY >> 8) - camY;
        }
        spriteA3->y = screenY;
        spriteA3 = obj->sprite;
        if (spriteA3->y > 208)
        {
            spriteA3->x = 0x178;
        }
        height = obj->pos.z;
        obj->sprite->depth = obj->depth - ((height >> 8) - 0x400);
    }
}

/* Chooses the sprite's animation from the jump height offset (unk3C, negative is up): the higher the
 * jump, the higher the record (2, then 1, then 0). The sprite's own record is only reloaded when it differs.
 * Once the object is back on the ground its sprite slots are released. */
void obj_set_anim_from_offset(struct MiniObj *obj)
{
    if (obj->jumpY < -0x1400)
    {
        if (obj->shadow->anim != 2)
            obj_load_record(obj->shadow, 2, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else if (obj->jumpY < -0xA00)
    {
        if (obj->shadow->anim != 1)
            obj_load_record(obj->shadow, 1, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else if (obj->jumpY < 0)
    {
        if (obj->shadow->anim != 0)
            obj_load_record(obj->shadow, 0, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else
    {
        obj_release_slots(obj->shadow);
    }
}

/* Sprite.flags with word bitfields: storing a halfword into mode or bit4 this way keeps the whole
 * halfword load (the byte view loads only its low byte) */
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

extern s16 gGateFlags;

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
void obj_update_frame_flags(struct MiniObj *obj)
{
    const u8 *recordTable;
    const u8 *frames;
    s32 mode;
    u32 mirror;
    s32 mask;

    recordTable = obj->records;
    if (recordTable == NULL)
        goto done;
    frames = obj->frames;
    if (frames == NULL)
        goto done;
    if (obj->anim == obj->prevAnim && obj->frame == obj->prevFrame)
        goto done;
    mode = obj->anim;
    if (mode < 0)
        goto done;
    if (mode > 3 && mode != 5)
        goto done;
    {
        register u32 frame asm("r3") = frames[obj->frame];
        mask = 0x7F;
        mirror = frame >> 7;
        obj_load_record(obj->sprite, (mask & frame) + recordTable[mode], 0, NULL, 0);
    }
    obj->sprite->oam.flip.x = mirror;
    if (obj->anim != 0)
        goto done;
    obj->sprite->flags.bits.hold = 1;

done:
    if (obj->shadow != NULL)
        obj_set_anim_from_offset(obj);
}

/* The next word of the object's script. */
static inline s32 group_script_arg(struct MiniObj *obj)
{
    return obj->script[obj->scriptPos++];
}

u32 obj_script_step(struct MiniObj *obj)
{
    struct Sprite *sprite;
    s16 cmd;
    s32 next;
    s32 angle;
    s32 sin;
    s32 cos;

    if (obj->script == NULL)
        return 1;
    for (;;)
    {
        switch (obj->state)
        {
        case 0:
            obj->time = 0;
            cmd = obj->script[obj->scriptPos++];
            switch (cmd)
            {
            case 0:
                obj->anim = 0;
                next = 1;
            set_state:
                obj->state = next;
                break;
            case 1:
                obj->anim = 0;
                vec3_set(&obj->pos.x, obj->script[obj->scriptPos] * 256,
                         obj->script[obj->scriptPos + 1] * 256, obj->script[obj->scriptPos + 2] * 256);
                obj->scriptPos += 3;
                break;
            case 8:
                obj->frame = obj->script[obj->scriptPos++];
                break;
            case 2:
            case 0x17:
                tween_groups_obj_start_move(obj, obj->script[obj->scriptPos], obj->script[obj->scriptPos + 1],
                                            cmd == 0x17);
                obj->scriptPos += 2;
                next = 2;
                goto set_state;
            case 3:
            case 4:
            case 0x15:
                obj->anim = 1;
                if (cmd == 0x15)
                    obj_set_home_params(obj, obj->pos.x + (obj->script[obj->scriptPos] << 8),
                                        obj->pos.y + (obj->script[obj->scriptPos + 1] << 8),
                                        obj->pos.z + (obj->script[obj->scriptPos + 2] << 8), (u8)1);
                else
                {
                    s32 x = obj->script[obj->scriptPos] << 8;
                    s32 y = obj->script[obj->scriptPos + 1] << 8;
                    s32 z = obj->script[obj->scriptPos + 2] << 8;
                    u8 four = cmd == 4;

                    obj_set_home_params(obj, x, y, z, four);
                }
                obj->duration = obj->script[obj->scriptPos + 3];
                obj->scriptPos += 4;
                next = 3;
                goto set_state;
            case 0x14:
                obj->anim = 1;
                obj_set_home_params(obj, obj->script[obj->scriptPos] << 8, obj->pos.y, obj->pos.z, (u8)1);
                obj->duration = obj->script[obj->scriptPos + 1];
                obj->scriptPos += 2;
                next = 3;
                goto set_state;
            case 5:
            case 0x18:
                obj_set_home_params(obj, obj->script[obj->scriptPos] << 8, obj->pos.y,
                                    obj->script[obj->scriptPos + 1] << 8, (u8)0);
                tween_groups_obj_start_move(obj, obj->script[obj->scriptPos + 2],
                                            obj->script[obj->scriptPos + 3], cmd == 0x18);
                obj->scriptPos += 4;
                next = 4;
                goto set_state;
            case 6:
            {
                u16 i = obj->scriptPos;
                const s16 *args = obj->script;

                vec3_set(&obj->target.x, args[i] * 256, 0, args[i + 1] * 256);
                triple_sub(&obj->start, &obj->pos, &obj->target);
                obj->angle = args[obj->scriptPos + 2];
            }
                obj->duration = obj->script[obj->scriptPos + 3];
                obj->scriptPos += 4;
                next = 5;
                goto set_state;
            case 9:
                obj->duration = obj->script[obj->scriptPos++];
                next = 6;
                goto set_state;
            case 7:
                obj->scriptPos = 0;
                break;
            case 10:
                obj->duration = obj->script[obj->scriptPos++];
                next = 7;
                goto set_state;
            case 11:
                gGateFlags |= obj->script[obj->scriptPos++];
                break;
            case 12:
                gGateFlags &= ~obj->script[obj->scriptPos++];
                break;
            case 13:
                setup_obj_10bc(obj->sprite, obj->script[obj->scriptPos], obj->script[obj->scriptPos + 1],
                               obj->script[obj->scriptPos + 2], -1, -1, -1, -1);
                obj_load_record(obj->sprite, obj->script[obj->scriptPos + 3], -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                obj->scriptPos += 4;
                break;
            case 14:
                obj_load_record(obj->sprite, obj->script[obj->scriptPos++], -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                break;
            case 15:
                if (obj->script[obj->scriptPos++] != 0)
                    sprite_update_cd0(obj->sprite);
                else
                    obj_release_slots(obj->sprite);
                break;
            case 16:
                sprite = obj->sprite;
                sprite->flags.bits.mode = group_script_arg(obj);
                break;
            case 17:
                obj->duration = obj->script[obj->scriptPos++];
                obj->sprite->flags.bits.mode = 1;
                obj->sprite->flags.bits.hold = 0;
                next = 8;
                goto set_state;
            case 18:
                sprite = obj->sprite;
                sprite->flags.bits.hold = group_script_arg(obj);
                break;
            case 0x16:
                sprite = obj->sprite;
                sprite->oam.bits.flipX = group_script_arg(obj);
                break;
            case 19:
                set_slot_value(obj->script[obj->scriptPos++], -1);
                break;
            }
            continue;
        case 1:
            return 1;
        case 2:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = 0;
                if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
                    obj->pos.y += obj->jumpPeak;
                continue;
            }
            tween_groups_obj_step_move(obj);
            return 0;
        case 3:
        case 4:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = 0;
                if ((obj->jumpFlags & (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE)) ==
                    (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE))
                    obj->pos.y += obj->jumpPeak;
                continue;
            }
            if (obj->jumpFlags & 1)
            {
                obj->pos.x = tween_ease(obj->start.x, obj->target.x, (s16)obj->duration, (s16)obj->time);
                obj->pos.y = tween_ease(obj->start.y, obj->target.y, (s16)obj->duration, (s16)obj->time);
                obj->pos.z = tween_ease(obj->start.z, obj->target.z, (s16)obj->duration, (s16)obj->time);
            }
            else
            {
                obj->pos.x = tween_lerp(obj->start.x, obj->target.x, (s16)obj->duration, (s16)obj->time);
                obj->pos.y = tween_lerp(obj->start.y, obj->target.y, (s16)obj->duration, (s16)obj->time);
                obj->pos.z = tween_lerp(obj->start.z, obj->target.z, (s16)obj->duration, (s16)obj->time);
            }
            if (obj->jumpFlags & MINI_OBJ_JUMP_ACTIVE)
                tween_groups_obj_step_move(obj);
            return 0;
        case 5:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->state = 0;
                continue;
            }
            angle = tween_ease(0, (s16)obj->angle, (s16)obj->duration, (s16)obj->time);
            sin = gSineTable[angle & 0xFF] / 64;
            cos = gCosineTable[angle & 0xFF] / 64;
            obj->pos.x = (obj->start.x * cos + obj->start.z * sin) >> 8;
            obj->pos.z = (-obj->start.x * sin + obj->start.z * cos) >> 8;
            triple_add(&obj->pos, &obj->target);
            return 0;
        case 6:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->state = 0;
                continue;
            }
            return 0;
        case 7:
            /* wait until the flags in unk4A (jumpLength) are clear (next is then 0) */
            if ((next = (s16)(gGateFlags & obj->duration)) != 0)
                break;
            goto set_state;
        case 8:
            if (obj->sprite->flags.bits.hold)
            {
                if ((s16)++obj->time >= (s16)obj->duration)
                {
                    obj->state = 0;
                    continue;
                }
                obj_load_record(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                obj->sprite->flags.bits.mode = 1;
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
void tween_groups_obj_start_move(struct MiniObj *obj, s32 height, s32 length, u8 oneWay)
{
    s16 *jumpLength;
    s32 half;
    u16 *flags;
    register s32 zero asm("r6");

    jumpLength = &obj->duration;
    zero = 0;
    *jumpLength = length | zero;
    zero = 0;
    if (oneWay)
    {
        obj->jumpCurve = DIV((*jumpLength * *jumpLength) << 8, height);
        if (height < 0)
        {
            obj->jumpPeak = height << 8;
            obj->anim = MINI_OBJ_ANIM_JUMP_UP;
            flags = &obj->jumpFlags;
            *flags |= MINI_OBJ_JUMP_RISING;
        }
        else
        {
            obj->jumpPeak = -height << 8;
            obj->pos.y -= obj->jumpPeak;
            obj->jumpY = obj->jumpPeak;
            obj->anim = MINI_OBJ_ANIM_JUMP_DOWN;
            obj->jumpFlags &= ~MINI_OBJ_JUMP_RISING;
        }
        obj->jumpFlags |= MINI_OBJ_JUMP_ONE_WAY | MINI_OBJ_JUMP_ACTIVE;
    }
    else
    {
        half = length / 2;
        obj->jumpCurve = DIV((half * half) << 8, height);
        obj->jumpPeak = height << 8;
        obj->anim = MINI_OBJ_ANIM_JUMP_UP;
        flags = &obj->jumpFlags;
        *flags |= MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE;
        *flags |= zero;
        *flags &= ~MINI_OBJ_JUMP_ONE_WAY;
    }
}

/* One frame of the jump tween_groups_obj_start_move started: sets the height offset unk3C on the
 * parabola peak -/+ t^2 * 65536 / jumpCurve, t being the frames from the top of the arc. A full arc
 * passes its top halfway (and switches to the falling animation there); a one-way rise has its top
 * at the end, a one-way drop at the start. */
void tween_groups_obj_step_move(struct MiniObj *obj)
{
    s32 fromTop;
    s32 halfLength;

    if (obj->jumpFlags & MINI_OBJ_JUMP_ONE_WAY)
    {
        if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
        {
            fromTop = (s16)obj->time - (s16)obj->duration;
        }
        else
        {
            fromTop = (s16)obj->time;
            obj->jumpY = obj->jumpPeak + DIV((fromTop * fromTop) << 16, obj->jumpCurve);
            return;
        }
    }
    else
    {
        halfLength = (s16)obj->duration / 2;
        if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
        {
            if (halfLength < (s16)obj->time)
            {
                obj->jumpFlags &= ~MINI_OBJ_JUMP_RISING;
                obj->anim = MINI_OBJ_ANIM_JUMP_DOWN;
            }
        }
        fromTop = (s16)obj->time - halfLength;
    }
    obj->jumpY = obj->jumpPeak - DIV((fromTop * fromTop) << 16, obj->jumpCurve);
}

struct Banner *create_obj_group_5005(struct Banner *banner)
{
    s32 i;
    s32 n;
    s32 *counter;
    struct MiniObj *volatile *part;
    s32 slot;
    s32 zero;
    struct MiniObj *obj;
    struct MiniObj **parts;

    banner->active = FALSE;
    lookup_or_alloc_13b4(4, 0x5005, -1, 1);
    lookup_or_alloc_14b8(4, 0x5005, -1, 1);
    find_or_alloc_obj_slots(4, 0x5005, 0, 0, 0, &slot, -1);
    counter = &i;
    n = 0;
    zero = 0;
    do
    {
        i = n;
        parts = banner->parts;
        part = &(*&parts)[i];
        obj = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup5005Tag, 0), 0);
        *part = obj;
        obj->sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        obj_load_record(obj->sprite, 0, -1, NULL, zero);
        sprite_update_cd0(obj->sprite);
        obj->sprite->priority.byte = 0;
        obj->sprite->depth = zero;
        obj->shadow = (struct Sprite *)zero;
        obj_release_slots((*part)->sprite);
        n = i + 1;
    } while (n <= 2);

    return banner;
}

extern s16 gAnimLangPairChildA[];
extern s16 gAnimLangPairChildB[];
extern u8 gObjScript08213904[];
extern u8 gObjScript08213964[];

static inline void set_pair_child_table(struct MiniObj *child, const void *table)
{
    child->script = table;
    child->scriptPos = 0;
    child->state = 0;
}

static inline void load_pair_record(void *sprite, s16 *table)
{
    obj_load_record(sprite, *(s16 *)((u8 *)table + (gSys.lang << 1)), 0, 0, 0);
}

/* Shows the rope-jump level banner for `level` (1..ROPE_JUMP_LEVELS): its first part gets the
   current language's record from gAnimLangPairChildA (gSys.lang). For levels
   1-4 the second part gets the language's record from gAnimLangPairChildB and the third the
   level's digit (record level + 0x44). Each shown part starts its script from the beginning. */
void obj_init_pair(struct Banner *banner, u32 level)
{
    banner->active = 1;
    load_pair_record(banner->parts[0]->sprite, gAnimLangPairChildA);
    set_pair_child_table(banner->parts[0], gObjScript08213904);
    if (level - 1 <= 3)
    {
        load_pair_record(banner->parts[1]->sprite, gAnimLangPairChildB);
        set_pair_child_table(banner->parts[1], gObjScript08213964);
        obj_load_record(banner->parts[2]->sprite, level + 0x44, 0, NULL, 0);
        set_pair_child_table(banner->parts[2], gObjScript08213964);
    }
}

extern u8 gTweenGroup5001Tag[];

static inline void restart_slot_from_table(struct MiniObj **slot, u32 *classes, s32 offset)
{
    set_pair_child_table(*slot, *(u8 **)(offset + (u32)classes));
    obj_script_step(*slot);
    set_pair_child_table(*slot, gObjScript082139ee);
}

/* Builds the 2x3 grid of tween objects for group 0x5001 into table[1..6]: each gets a
 * big object with a sprite (loaded from record row + 0x10) and its class table entry. */
struct MissMarks *create_obj_group_5001(struct MissMarks *marks)
{
    s32 row;
    s32 col;
    s32 slot;
    s32 offset;
    struct MiniObj **mark;
    struct MiniObj *obj;

    lookup_or_alloc_13b4(4, 0x5001, -1, 1);
    lookup_or_alloc_14b8(4, 0x5001, -1, 1);
    find_or_alloc_obj_slots(4, 0x5001, 0, 0, 0, &slot, -1);
    for (row = 0; row <= 1; row++)
    {
        for (col = 0; col <= 2; col++)
        {
            mark = &marks->marks[0][0];
            offset = ((row * 3) + col) << 2;
            mark = (struct MiniObj **)((u8 *)mark + offset);
            obj = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup5001Tag, 0), 0);
            *mark = obj;
            obj->sprite = create_obj_de4(4, 0x5001, 0, -1, -1, -1, -1);
            obj_load_record(obj->sprite, row + 0x10, -1, NULL, 0);
            sprite_update_cd0(obj->sprite);
            sprite_set_priorities(obj->sprite, 1);
            obj->sprite->depth = 0;
            obj->shadow = NULL;
            set_pair_child_table(*mark, *((u8 **)(((u8 *)gObjGroup5001Classes) + offset)));
        }
    }

    obj_refresh_triples(marks);
    return marks;
}

void init_obj_table_classes(struct MissMarks *obj)
{
    s32 row = 0;
    u32 base = (u32)obj->marks;
    s32 next;

    while (1)
    {
        s32 twice = row << 1;
        s32 off;
        s32 ofs;
        struct MiniObj **entry;
        struct MiniObj **first;
        register u32 *classes asm("r6");

        next = row + 1;
        off = (twice + row) << 2;
        entry = (struct MiniObj **)(off + base);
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
struct NumberLabel *create_obj_group_500b(struct NumberLabel *number)
{
    s32 i;
    s32 classOfs;
    s32 found;
    struct MiniObj **children;
    struct MiniObj *child;
    lookup_or_alloc_13b4(4, 0x500B, -1, 1);
    lookup_or_alloc_14b8(4, 0x500B, -1, 1);
    find_or_alloc_obj_slots(4, 0x500A, 0, 0, 0, &found, -1);
    children = number->parts;
    for (i = 0; i <= 3; i++)
    {
        classOfs = i << 2;
        child = obj_init_big(heap_alloc2(0x6C, 0, gTweenGroup500bTag, 0), 0);
        children[i] = child;
        child->sprite = create_obj_de4(4, 0x500B, 0, -1, -1, -1, -1);
        obj_load_record(child->sprite, 0, -1, NULL, 0);
        sprite_update_cd0(child->sprite);
        sprite_set_priorities(child->sprite, 1);
        child->sprite->depth = 0;
        child->shadow = NULL;
        set_pair_child_table(children[i], *((u8 **)(((u8 *)gObjGroup500bClasses) + classOfs)));
    }

    obj_load_record(number->parts[NUMBER_LABEL_TEXT]->sprite, gAnimLangChildC[gSys.lang], 0, NULL, 0);
    obj_refresh_children(number);
    return number;
}

/* obj_set_fields_18, inlined */
static inline void big_obj_set_fields_18(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
}

/*
 * Sets up the four parts of object group 0x500B: each part gets its class word from gObjGroup500bClasses and its
 * script, then runs the script step and the class setup (mode 6, offset i * 8). The last part's label is loaded
 * from the language table, and the flagged variant also moves that part to its alternate position.
 */
void obj_init_children_classes(struct NumberLabel *number, u8 flagged)
{
    s32 i;
    u32 *classWord;
    struct MiniObj *child;
    const void *script;

    for (i = 0; i < 4; i++)
    {
        classWord = (u32 *)((u8 *)gObjGroup500bClasses + (i << 2));
        child = number->parts[i];
        child->script = (const s16 *)*classWord;
        child->scriptPos = 0;
        child->state = 0;
        script = gObjScript08213b74;
        obj_script_step(number->parts[i]);
        obj_set_class_38fa(number->parts[i], 6, i * 8);
        number->parts[i]->script = script;
        number->parts[i]->scriptPos = 0;
    }
    if (flagged)
    {
        obj_load_record(number->parts[NUMBER_LABEL_TEXT]->sprite, gAnimLangChildCFlagged[gSys.lang], 0, NULL,
                        0);
        big_obj_set_fields_18(number->parts[NUMBER_LABEL_TEXT], 0x3C00, -0x1000, 0);
    }
    else
    {
        obj_load_record(number->parts[NUMBER_LABEL_TEXT]->sprite, gAnimLangChildC[gSys.lang], 0, NULL, 0);
    }
}

u32 obj_tween_step(struct Scroller *obj)
{
    switch (obj->state)
    {
    case SCROLL_IDLE:
        return 1;
    case SCROLL_EASED:
        if (++obj->time > obj->length)
        {
            obj->state = SCROLL_IDLE;
            return 1;
        }
        obj->x = tween_ease(obj->startX, obj->targetX, obj->length, obj->time);
        obj->y = tween_ease(obj->startY, obj->targetY, obj->length, obj->time);
        break;
    case SCROLL_LINEAR:
        if (++obj->time > obj->length)
        {
            obj->state = SCROLL_IDLE;
            return 1;
        }
        obj->x = tween_lerp(obj->startX, obj->targetX, obj->length, obj->time);
        obj->y = tween_lerp(obj->startY, obj->targetY, obj->length, obj->time);
        break;
    }
    obj->pixelX = obj->x >> 8;
    obj->pixelY = obj->y >> 8;
    return 0;
}

/* Returns the word that holds game flag `flagId` (0-0x1B5F). */
u32 *flag_word_ptr(u16 flagId)
{
    return &gSaveData->flags[flagId >> 5];
}

/* Reads game flag `flagId` (0-0x1B5F). Returns 0 or 1. */
u8 get_flag_bit(u32 flagId)
{
    u16 flag = flagId;
    u32 bit = flag & 0x1F;

    return (gSaveData->flags[flag >> 5] >> bit) & 1;
}

/* Sets game flag `flag` (0-0x1B5F) to value & 1, like set_flag. */
void tween_groups_set_flag_bit(u16 flag, u8 value)
{
    u32 *word = &gSaveData->flags[flag >> 5];
    u32 bit = flag & 0x1F;

    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

/* Copies the scroll position (unk18 = x, unk1C = y) into the BG shadow registers of each layer whose
 * bit is set in unk20 (bit 0 BG0, bit 1 BG1, bit 2 BG2, bit 3 BG3). Each shadow is an HOFS/VOFS pair. */
void obj_copy_pos_to_shadow(struct Scroller *obj)
{
    vu16 *shadow;

    if (obj->layers & 1)
    {
        shadow = &gBg0HOfsShadow;
        *shadow++ = obj->pixelX;
        *shadow = obj->pixelY;
    }
    if (obj->layers & 2)
    {
        shadow = &gBg1HOfsShadow;
        *shadow++ = obj->pixelX;
        *shadow = obj->pixelY;
    }
    if (obj->layers & 4)
    {
        shadow = &gBg2HOfsShadow;
        *shadow++ = obj->pixelX;
        *shadow = obj->pixelY;
    }
    if (obj->layers & 8)
    {
        shadow = &gBg3HOfsShadow;
        *shadow++ = obj->pixelX;
        *shadow = obj->pixelY;
    }
}

/* Returns 1 when the object is not tweening (TweenObj.unk24 is 0), else 0. */
u8 obj_is_idle(struct Scroller *obj)
{
    u32 idle = 0;
    if (obj->state == SCROLL_IDLE)
    {
        idle = 1;
    }
    return idle;
}

/* Starts a linear tween of obj from its current position to (x, y). The tween lasts as many frames as the
 * distance in pixels (the square root of dx^2 + dy^2, at least 1), and no frames have run yet. */
void obj_start_tween_len(struct Scroller *obj, u32 x, u32 y)
{
    s32 dx;
    s32 dy;
    s32 len;

    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->targetX = x;
    obj->targetY = y;
    dx = (obj->x - (s32)x) >> 8;
    dy = (obj->y - (s32)y) >> 8;
    len = SQRT(dx * dx + dy * dy);
    obj->length = len;
    if (len < 0)
    {
        obj->length = 1;
    }
    obj->time = 0;
    obj->state = SCROLL_LINEAR;
}

/* Starts a tween of obj from its current position to (x, y) over `frames` frames, none run yet. The
 * tween is eased (unk24 1) when phase2 is 0, linear (unk24 2) otherwise. */
void obj_start_tween(struct Scroller *obj, u32 x, u32 y, u32 frames, u32 phase2)
{
    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->targetX = x;
    obj->targetY = y;
    obj->length = frames;
    obj->time = 0;
    if (phase2 == 0)
    {
        obj->state = SCROLL_EASED;
    }
    else
    {
        obj->state = SCROLL_LINEAR;
    }
}

/* Puts the tween object at (x, y), 1/256 px, with its tween start and target there too, in pixels
   (x >> 8, y >> 8), and stops any tween (state 0, idle). */
void obj_set_pos(struct Scroller *obj, u32 x, u32 y)
{
    obj->startX = x;
    obj->targetX = x;
    obj->x = x;
    obj->startY = y;
    obj->targetY = y;
    obj->y = y;
    obj->pixelX = (s32)x >> 8;
    obj->pixelY = (s32)y >> 8;
    obj->state = SCROLL_IDLE;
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
struct Scroller *obj_clear(struct Scroller *obj, u16 flags)
{
    obj->layers = flags;
    obj->state = SCROLL_IDLE;
    obj->pixelY = 0;
    obj->pixelX = 0;
    obj->startY = 0;
    obj->startX = 0;
    obj->targetY = 0;
    obj->targetX = 0;
    obj->y = 0;
    obj->x = 0;
    obj->time = 0;
    obj->length = 0;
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
u8 obj_children_done(struct NumberLabel *number)
{
    struct MiniObj *child;
    u32 done;
    u32 state;

    child = number->parts[0];
    if (child->script == NULL)
    {
        goto set0;
    }
    state = child->state;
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
    child = number->parts[1];
    if (child->script == NULL)
    {
        goto set1;
    }
    state = child->state;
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
    child = number->parts[2];
    if (child->script == NULL)
    {
        goto set2;
    }
    state = child->state;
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
    child = number->parts[NUMBER_LABEL_TEXT];
    if (child->script == NULL)
    {
        goto set3;
    }
    state = child->state;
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

extern const struct MiniObjClass gTweenGroupVtable[];
extern const struct MiniObjClass gClassEad8[];
extern const struct MiniObjClass gClassEae8[];
extern const s16 gTweenDefaultData[];
extern const s16 gObjScript08213a04[];
extern const void *gChildTableByLang[];
extern const s16 gObjScript08213936[];
extern const u8 gObjScript08213b8a[];
extern const s16 gAnimLangSingleChild[];
extern const u8 gPackedGfxBufferTag[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

static inline void obj_run_behavior(struct MiniObj *child)
{
    if (child != 0)
    {
        const struct MiniObjClass *cls = child->vtable;

        cls->destroy.fn((u8 *)child + cls->destroy.thisOffset, 3);
    }
}

/* Gives the object's child its class for the current language: the entry of gChildTableByLang at the
 * language index in gSys, then clears the child's counters. */
void obj_set_child_table(struct NumberLabel *number)
{
    const void **langTable = gChildTableByLang;
    const void **langEntry = langTable + gSys.lang;
    struct MiniObj *child = number->parts[NUMBER_LABEL_TEXT];

    child->script = *langEntry;
    child->scriptPos = 0;
    child->state = 0;
}

/* Shows the last three decimal digits of value on three digit sprites: each digit (0-9) is
 * loaded as that sprite's animation, hundreds on obj->unk8, tens on obj->unk4, ones on obj->unk0. */
void obj_load_scaled_anims(struct NumberLabel *number, u32 value)
{
    s32 digit;

    digit = DIV(MOD(value, 1000), 100);
    obj_load_record(number->parts[2]->sprite, digit, 0, NULL, 0);
    digit = DIV(MOD(value, 100), 10);
    obj_load_record(number->parts[1]->sprite, digit, 0, NULL, 0);
    digit = MOD(value, 10);
    obj_load_record(number->parts[0]->sprite, digit, 0, NULL, 0);
}

/* Sets up the object's four child sprites (its first four words, each a child pointer). Each child is
 * placed in class 6 at offset 8 per child index, then gets the child script gObjScript08213b8a and its
 * unk48 cleared. */
void obj_init_children_sprites(struct NumberLabel *number)
{
    struct MiniObj **children = number->parts;
    u32 i = 0;
    const void *script = gObjScript08213b8a;

    obj_set_class_38fa(children[0], 6, i * 8);
    children[0]->script = script;
    children[0]->scriptPos = 0;
    i++;
    obj_set_class_38fa(children[1], 6, i * 8);
    children[1]->script = script;
    children[1]->scriptPos = 0;
    i++;
    obj_set_class_38fa(children[2], 6, i * 8);
    children[2]->script = script;
    children[2]->scriptPos = 0;
    i++;
    obj_set_class_38fa(children[3], 6, i * 8);
    children[3]->script = script;
    children[3]->scriptPos = 0;
}

/* Runs one script step on each of a group's four children (pointers stored at the start of the group
 * object), then updates each child's sprite position with no camera offset. */
void obj_refresh_children(struct NumberLabel *number)
{
    struct MiniObj **children = number->parts;

    obj_script_step(children[0]);
    update_obj_sprite_pos(children[0], 0, 0);
    obj_script_step(children[1]);
    update_obj_sprite_pos(children[1], 0, 0);
    obj_script_step(children[2]);
    update_obj_sprite_pos(children[2], 0, 0);
    obj_script_step(children[3]);
    update_obj_sprite_pos(children[3], 0, 0);
}

/* Runs the behaviour of each of the group's four children, then frees the group if bit 0 of flags is set. */
void obj_run_children_free(struct NumberLabel *number, u32 flags)
{
    obj_run_behavior(number->parts[0]);
    obj_run_behavior(number->parts[1]);
    obj_run_behavior(number->parts[2]);
    obj_run_behavior(number->parts[NUMBER_LABEL_TEXT]);
    if ((flags & 1) != 0)
    {
        heap_free_b(number);
    }
}

/* Returns 1 when all six children of the triples have finished: a child counts as finished when it has no
 * script left (unk44 == NULL) or its state is 1. Returns 0 at the first child that is still running. */
u8 obj_triples_done(struct MissMarks *obj)
{
    s32 group, slot;
    for (group = 0; group < 2; group++)
        for (slot = 0; slot < 3; slot++)
        {
            struct MiniObj *child = obj->marks[group][slot];
            u32 done, state;
            if (!child->script)
                goto finished;
            state = child->state;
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
static inline void child_set_script(struct MiniObj *child, const s16 *script)
{
    child->script = script;
    child->scriptPos = 0;
    child->state = 0;
}

/* Points all six children of the triples at gObjScript08213a04 and restarts them. */
void obj_init_triples_class(struct MissMarks *obj)
{
    s32 group;
    s32 slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            child_set_script(obj->marks[group][slot], gObjScript08213a04);
        }
    }
}

/* Gives child `slot` (1 to 3) of `group` (0 or 1) the script gObjScript08213a04 and clears its
 * counters. The children sit in obj->unk4 as a 2 x 3 table of object pointers (struct Triples). */
void obj_set_child_class_3a04(struct MissMarks *obj, u32 group, u32 slot)
{
    u32 index = slot - 1;
    u32 offset = (group * 3 + index) * 4;
    struct MiniObj **kids = &obj->marks[0][0];
    struct MiniObj *child = *(struct MiniObj **)((u8 *)kids + offset);

    child->script = gObjScript08213a04;
    child->scriptPos = 0;
    child->state = 0;
}

/* Runs each object's behaviour and updates its sprite position, for the 6 pointers in the two triples that
 * start at unk4 (3 pointers per triple). obj_run_triples_free does the same, then frees obj. */
void obj_refresh_triples(struct MissMarks *obj)
{
    s32 triple = 0;
    u32 base = (u32)obj->marks;
    s32 nextTriple;

    while (1)
    {
        s32 twice = triple << 1;
        struct MiniObj **entry;
        struct MiniObj **first;

        nextTriple = triple + 1;
        entry = (struct MiniObj **)(((twice + triple) << 2) + base);
        first = entry;

        obj_script_step(*entry);
        update_obj_sprite_pos(*entry++, 0, 0);
        obj_script_step(*entry);
        update_obj_sprite_pos(*entry, 0, 0);
        obj_script_step(first[2]);
        update_obj_sprite_pos(first[2], 0, 0);
        triple = nextTriple;
        if (triple > 1)
        {
            break;
        }
    }
}

/* Runs the behaviour of the 6 objects held in the two triples of pointers that start at unk4
 * (3 pointers per triple), then frees obj when bit 0 of flags is set. */
void obj_run_triples_free(struct MissMarks *obj, u32 flags)
{
    s32 triple = 0;
    u32 base = (u32)obj->marks;
    s32 next;

    while (1)
    {
        s32 twice = triple << 1;
        struct MiniObj **entry;
        struct MiniObj **first;

        next = triple + 1;
        entry = (struct MiniObj **)(((twice + triple) << 2) + base);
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
u8 obj_slot0_is_empty(struct Banner *banner)
{
    u32 empty = 0;

    if (banner->active == 0)
    {
        empty = 1;
    }
    return empty;
}

/* Starts an object that has a single child: marks it started (unk0 = 1), loads the record for the
   animation of the current language (gSys.lang) into the child's sprite, and gives the child the
   single-child object script with its counters cleared. */
void obj_init_single(struct Banner *banner)
{
    struct MiniObj *child;

    banner->active = 1;
    obj_load_record(banner->parts[0]->sprite, gAnimLangSingleChild[gSys.lang], 0, NULL, 0);
    child = banner->parts[0];
    child->script = gObjScript08213936;
    child->scriptPos = 0;
    child->state = 0;
}

/* Waits for the object's three child objects (unk4..unk10 slots). While the object is in its waiting state (unk0 == 1),
 * each child that is not finished gets one script step and a sprite position update. A child is finished when it has no
 * script (unk44 == NULL) or its state (unk40) is 1. When all three are finished, the object leaves the waiting state. */
void obj_wait_children_done(struct Banner *banner)
{
    struct MiniObj **children;
    u32 finishedCount, finished, state;
    s32 i;

    if (banner->active == 0)
        return;
    if (banner->active != 1)
        return;
    finishedCount = 0;
    children = banner->parts;
    for (i = 0; i < 3; i++)
    {
        struct MiniObj *child = children[i];
        if (!child->script)
            goto childDone;
        state = child->state;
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
            obj_script_step(children[i]);
            update_obj_sprite_pos(children[i], 0, 0);
        }
    }
    if (finishedCount == 3)
        banner->active = 0;
}

/* Runs the behaviour of the group's three child objects (unk4, unk8, unkC), then frees the group
 * when flags bit 0 is set. The register variable pins the group in r5, which the match needs. */
void obj_run_children3_free(struct Banner *banner, u32 flags)
{
    register struct MiniObj **slot asm("r4") = banner->parts;
    obj_run_behavior(banner->parts[0]);
    obj_run_behavior(slot[1]);
    obj_run_behavior(banner->parts[2]);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Updates the on-screen position of every object in the list (update_obj_sprite_pos), using the camera
 * position camX, camY. */
void obj_list_update_pos(struct MiniObjList *list, u32 camX, u32 camY)
{
    struct MiniObj *node = list->head;

    while (node != NULL)
    {
        update_obj_sprite_pos(node, camX, camY);
        node = node->next;
    }
}

/* Destroys a tween group: switches it to the gClassEad8 class, runs its child list's destroy
 * behavior (obj_list_drain), and frees the object itself when bit 0 of flags is set. */
void tween_groups_obj_destroy(struct MiniObjList *list, u32 flags)
{
    list->vtable = gClassEad8;
    obj_list_drain(list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

/* Sets obj up as an empty list: both links cleared, tween-group vtable installed. Returns obj. */
struct MiniObjList *obj_init_empty(struct MiniObjList *list)
{
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    list->vtable = gTweenGroupVtable;
    return list;
}

/* Clears the low two bits of unk5A, copies the position triple at unk18 to unk30, stores (a, b, c)
   as the home triple at unk24, and sets bit 0 of unk5A when flag is non-zero. */
void obj_set_home_params(struct MiniObj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag)
{
    u32 flagValue = flag.value;
    struct Triple *saved;
    struct Triple *pos;
    struct Triple *home;

    obj->jumpFlags &= 0xFFFC;
    saved = &obj->start;
    pos = &obj->pos;
    saved->x = pos->x;
    saved->y = pos->y;
    saved->z = pos->z;
    home = &obj->target;
    home->x = a;
    home->y = b;
    home->z = c;
    if (flagValue != 0)
    {
        obj->jumpFlags |= 1;
    }
}

/* Switches the object to class `mode` and stores `offset`. Also resets unk44 (to gTweenDefaultData)
 * and the two u16 fields unk48 and unk4C to 0. */
void obj_set_class_38fa(struct MiniObj *obj, u32 mode, u32 offset)
{
    obj->time = 0;
    obj->duration = offset;
    obj->script = gTweenDefaultData;
    obj->scriptPos = 0;
    obj->state = mode;
}

/* Sets the object's home position (homeX, homeY, homeZ, with the home flag), then starts a tween move of
 * dist / target (tween_groups_obj_start_move, oneWay as its last argument) and switches the object to mode 4. */
void obj_setup_move(struct MiniObj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 dist, u32 target,
                    ByteArg homeFlag, ByteArg oneWay)
{
    u32 f = homeFlag.value;
    u32 ram = oneWay.value;

    obj_set_home_params(obj, homeX, homeY, homeZ, (u8)f);
    tween_groups_obj_start_move(obj, dist, target, ram);
    obj_set_class_38fa(obj, 4, target);
}

/* Puts the object in a board slot: sets its home position (homeX, homeY, homeZ, with homeFlag), then
 * switches it to class mode 3 with offset. */
void obj_setup_slot(struct MiniObj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 offset, ByteArg homeFlag)
{
    obj_set_home_params(obj, homeX, homeY, homeZ, homeFlag.value);
    obj_set_class_38fa(obj, 3, offset);
}

/* Starts a jump tween on obj (height, length, oneWay), then switches it to class mode 2 with length as its
 * offset. */
void tween_start_set_cls38fa(struct MiniObj *obj, u32 height, u32 length, u8 oneWay)
{
    tween_groups_obj_start_move(obj, height, length, oneWay);
    obj_set_class_38fa(obj, 2, length);
}

/* Sets the object to class mode 6 with offset (see obj_set_class_38fa). */
void obj_init_class_38fa(struct MiniObj *obj, u32 offset)
{
    obj_set_class_38fa(obj, 6, offset);
}

/* Points the object at a new script table (unk44) and resets its script step (unk48) to 0. */
void obj_set_table_44(struct MiniObj *obj, const void *table)
{
    obj->script = table;
    obj->scriptPos = 0;
}

/* Points obj at its script table, restarts the script at the first command (state 0) and runs the first
 * step. Returns the step's result (1 when the script is finished). */
u32 obj_set_table_and_init(struct MiniObj *obj, const void *table)
{
    obj->script = table;
    obj->scriptPos = 0;
    obj->state = 0;
    return obj_script_step(obj);
}

/* Points the object at its table (unk44) and clears its two counters (unk40, unk48). */
void obj_set_table_fields(struct MiniObj *obj, const void *table)
{
    obj->script = table;
    obj->scriptPos = 0;
    obj->state = 0;
}

/* Returns 1 when the object is finished: it has no table left (unk44 is null), or its state (unk40) is 1.
 * Otherwise 0. */
u8 obj_is_done(struct MiniObj *obj)
{
    if (obj->script == NULL)
    {
        return 1;
    }
    if (obj->state == 1)
    {
        return 1;
    }
    return 0;
}

/* Releases the object's sprites: unk10 and unk14, each only when it is set. The fields are left as they
 * are. */
void obj_release_sprites(struct MiniObj *obj)
{
    if (obj->sprite != NULL)
    {
        obj_release_slots(obj->sprite);
    }
    if (obj->shadow != NULL)
    {
        obj_release_slots(obj->shadow);
    }
}

/* Refreshes the object's two sprites (unk10 and unk14), each only when it is set. */
void obj_update_sprites(struct MiniObj *obj)
{
    if (obj->sprite != NULL)
    {
        sprite_update_cd0(obj->sprite);
    }
    if (obj->shadow != NULL)
    {
        sprite_update_cd0(obj->shadow);
    }
}

/* Stores the object's position: x, y and z go to its fields at 0x18, 0x1C and 0x20. */
void obj_set_fields_18(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
}

/* Saves the object's current mode fields (unk52, unk56) into their previous-frame slots (unk54, unk58),
   so the next frame can tell whether the animation mode changed. */
void obj_copy_mode_fields(struct MiniObj *obj)
{
    obj->prevFrame = obj->frame;
    obj->prevAnim = obj->anim;
}

/* Gives obj its sprite: makes it from the bank and sprite index, loads the sprite's
   animation record, updates it, and sets the sprite's 2-bit priority. */
void obj_create_sprite_14(struct MiniObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                          u32 prio)
{
    obj->shadow = create_obj_de4(bank, spriteIndex, withSize, -1, -1, -1, -1);
    obj_load_record(obj->shadow, recordId, -1, NULL, 0);
    sprite_update_cd0(obj->shadow);
    obj->shadow->priority.bits.prio0 = prio & 3;
    obj->shadow->depth = 0xFFFF;
}

void obj_create_sprite_10(struct MiniObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    /* Creates the object's sprite from a bank/index pair, loads its animation
       record, and gives all four of its parts the same priority. */
    obj->sprite = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record(obj->sprite, anim, -1, NULL, 0);
    sprite_update_cd0(obj->sprite);
    sprite_set_priorities(obj->sprite, prio);
    obj->sprite->depth = 0;
    obj->shadow = NULL;
}

/* Points the object at its frame table (gFrameRecordOffsets or gSpriteFrameBaseByMode), which the
 * animation code indexes by mode. */
void obj_set_frame_table(struct MiniObj *obj, const u8 *table)
{
    obj->records = table;
}

/* Releases the object's two sprite handles (unk10 and unk14). unkC is set to the class gClassEac8 while they are
 * released and to gClassEae8 after. With bit 0 of flags set the object itself is freed too. */
void obj_destroy_sprites(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEac8;
    if (obj->sprite != NULL)
    {
        release_obj_131c(obj->sprite);
    }
    if (obj->shadow != NULL)
    {
        release_obj_131c(obj->shadow);
    }
    obj->vtable = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Returns 1 if any bit of mask is set in the gate flags (gGateFlags), otherwise 0. */
u8 gate_flag_set(u16 mask)
{
    u32 bits = gGateFlags & mask;
    return (-bits | bits) >> 31;
}

/* Clears all the gate flags (gGateFlags), so every gate_flag_set check reads 0 again. */
void clear_gate_flags(void)
{
    gGateFlags = 0;
}

/* Counts the objects in a list whose kind (unk0) equals the given kind. */
s32 obj_list_count_value(struct MiniObjList *list, u32 kind)
{
    struct MiniObj *node = list->head;
    u32 count = 0;

    while (node != NULL)
    {
        if (node->kind == kind)
        {
            count++;
        }
        node = node->next;
    }
    return count;
}

/* Empties a list: takes the head node off one at a time (fixing the links of its neighbours, the
 * count and the tail or head when it was the last), then runs that node's behaviour. */
void obj_list_drain(struct MiniObjList *list)
{
    while (list->head != NULL)
    {
        struct MiniObj *node = list->head;
        struct MiniObj *prev = node->prev;

        if (prev != NULL)
        {
            if (node->next != NULL)
            {
                prev->next = node->next;
                node->next->prev = node->prev;
            }
            else
            {
                prev->next = NULL;
                list->tail = node->prev;
            }
        }
        else
        {
            if (node->next != NULL)
            {
                node->next->prev = 0;
                list->head = node->next;
            }
            else
            {
                list->tail = NULL;
                list->head = NULL;
            }
        }
        list->count--;
        obj_run_behavior(node);
    }
}

// Unlinks node from list: its neighbours' unk4 (previous) and unk8 (next) links are joined
// around it, head and tail are updated when it was an end, and count goes down. Then the
// node's class handler (unkC) runs on the node's block at cls->unk8 with mode 3.
void obj_list_remove_call(struct MiniObjList *list, struct MiniObj *node)
{
    struct MiniObj *prev = node->prev;

    if (prev != NULL)
    {
        if (node->next != NULL)
        {
            prev->next = node->next;
            node->next->prev = node->prev;
        }
        else
        {
            prev->next = NULL;
            list->tail = node->prev;
        }
    }
    else
    {
        if (node->next != NULL)
        {
            node->next->prev = 0;
            list->head = node->next;
        }
        else
        {
            list->tail = NULL;
            list->head = NULL;
        }
    }
    list->count--;
    if (node != NULL)
    {
        const struct MiniObjClass *cls = node->vtable;

        cls->destroy.fn((u8 *)node + cls->destroy.thisOffset, 3);
    }
}

/* Takes node out of the doubly linked list (unk4 = previous, unk8 = next): its neighbours are joined,
 * list->head or list->tail moves when node was an end, and list->count drops by one. */
void obj_list_unlink(struct MiniObjList *list, struct MiniObj *node)
{
    struct MiniObj *prev = node->prev;

    if (prev != NULL)
    {
        if (node->next != NULL)
        {
            prev->next = node->next;
            node->next->prev = node->prev;
        }
        else
        {
            prev->next = NULL;
            list->tail = node->prev;
        }
    }
    else
    {
        if (node->next != NULL)
        {
            node->next->prev = 0;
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

/* Appends obj to the end of the list (the links are unk4 = previous, unk8 = next) and counts it.
 * Does nothing if obj is already in the list. */
void list_insert(struct MiniObjList *list, struct MiniObj *obj)
{
    struct MiniObj *cur = list->head;

    while (cur != NULL)
    {
        if (cur == obj)
        {
            return;
        }
        cur = cur->next;
    }
    if (list->head == NULL)
    {
        obj->next = NULL;
        obj->prev = NULL;
        list->tail = obj;
        list->head = obj;
    }
    else
    {
        list->tail->next = obj;
        obj->prev = list->tail;
        obj->next = NULL;
        list->tail = obj;
    }
    list->count++;
}

/* Destroys a list object: switches its class to gClassEad8, drains its child list (obj_list_drain) and,
 * when flags bit 0 is set, frees the object. */
void list_destroy(struct MiniObjList *list, u32 flags)
{
    list->vtable = gClassEad8;
    obj_list_drain(list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

/* Initialises a new object: sets its class to gClassEad8 and clears its first three words (unk0, unk4,
 * unk8). */
void init_vt_08cdead8(struct MiniObjList *list)
{
    list->vtable = gClassEad8;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

/* Switches the object to the gClassEae8 class, then frees the object when flags bit 0 is set. */
void obj_class_eae8_free(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gClassEae8;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

/* Sets up an object as a gClassEae8 object: class pointer (unkC) to gClassEae8, the two pointers unk4 and unk8
 * cleared, and unk0 set to the given value. */
void init_vt_08cdeae8(struct MiniObj *obj, u32 value)
{
    obj->vtable = gClassEae8;
    obj->next = NULL;
    obj->prev = NULL;
    obj->kind = value;
}

/* Fills the whole BG and OBJ palettes (256 colours each) with one colour, using CpuFastSet. */
void palette_fill(u16 color)
{
    u32 value = color | (color << 16);

    cpu_fast_set(&value, (void *)BG_PLTT, CPU_SET_SRC_FIXED | 0x200 / 4);
    value = color | (color << 16);
    cpu_fast_set(&value, (void *)OBJ_PLTT, CPU_SET_SRC_FIXED | 0x200 / 4);
}

/* Copies packed graphics from src to dst: the size is read from the packed header, the data is decompressed
   into a temporary buffer (gRamDecompressRoutine is the RAM copy of the decompressor), then copied to VRAM and the
   buffer is freed. */
void vram_load_packed(const u8 *src, void *dst)
{
    u32 len = read_varlen_plus1(src);
    void *buf = heap_alloc_raw(1, len, gPackedGfxBufferTag);

    gRamDecompressRoutine(src, buf);
    dma_copy_or_queue(buf, dst, len, 0x10, 2);
    heap_free(buf);
}
