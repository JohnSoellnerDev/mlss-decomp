/* What the minigames share: objects that a script moves about (struct MiniObj) and lists of them, the banner,
 * the miss marks and the score of the jump-rope game, scrolling, timers and game flags. */

#include "global.h"
#include "struct/mini_obj.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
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

/* Lets an object play a script from its start. */
static inline void play_script(struct MiniObj *obj, const void *script)
{
    obj->script = script;
    obj->scriptPos = 0;
    obj->state = MINI_OBJ_NEXT_COMMAND;
}

static inline void vec3_set(struct Vec3 *vec, s32 x, s32 y, s32 z)
{
    vec->x = x;
    vec->y = y;
    vec->z = z;
}

static inline void vec3_copy(struct Vec3 *dst, const struct Vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static inline void mini_obj_delete(struct MiniObj *obj)
{
    if (obj != NULL)
        MINI_OBJ_DELETE(obj);
}

/* MiniObj.anim while jumping */
#define MINI_OBJ_ANIM_JUMP_UP 2
#define MINI_OBJ_ANIM_JUMP_DOWN 3

extern const struct MiniObjClass gMiniObjClass[];
extern u8 gMiniObjDefaultFrames[];

extern const s16 *const gNumberLabelPlaceScripts[4];
extern const s16 *const gMissMarkPlaceScripts[2][3];
extern u8 gHeapTagBannerPart[];
extern const s16 gMissMarkShowScript[];
extern s16 gNumberLabelTextRecords[];
extern s16 gNumberLabelOtherTextRecords[];
extern const s16 gNumberLabelShowScript[];

struct MiniObj *mini_obj_init(struct MiniObj *obj, u32 kind)
{
    obj->next = NULL;
    obj->prev = NULL;
    obj->kind = kind;
    obj->vtable = gMiniObjClass;
    obj->state = 1;
    obj->shadow = NULL;
    obj->sprite = NULL;
    vec3_set(&obj->pos, 0, 0, 0);
    vec3_set(&obj->target, 0, 0, 0);
    vec3_set(&obj->start, 0, 0, 0);
    obj->jumpY = 0;
    obj->script = NULL;
    obj->scriptPos = 0;
    obj->angle = 0;
    obj->time = 0;
    obj->duration = 0;
    obj->depth = 0;
    obj->prevFrame = 0;
    obj->frame = 0;
    obj->prevAnim = 0;
    obj->anim = 0;
    obj->jumpFlags = 0;
    obj->jumpCurve = 0;
    obj->jumpPeak = 0;
    obj->records = NULL;
    obj->frames = gMiniObjDefaultFrames;
    return obj;
}

void mini_obj_place_sprites(struct MiniObj *obj, u32 camX, u32 camY)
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

/* The higher the object, the smaller its shadow; on the ground there is none. */
void mini_obj_update_shadow(struct MiniObj *obj)
{
    if (obj->jumpY < -0x1400)
    {
        if (obj->shadow->anim != 2)
            sprite_set_anim(obj->shadow, 2, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else if (obj->jumpY < -0xA00)
    {
        if (obj->shadow->anim != 1)
            sprite_set_anim(obj->shadow, 1, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else if (obj->jumpY < 0)
    {
        if (obj->shadow->anim != 0)
            sprite_set_anim(obj->shadow, 0, 0, NULL, 0);
        sprite_update_cd0(obj->shadow);
    }
    else
    {
        obj_release_slots(obj->shadow);
    }
}

/* d = a - b */
static inline void triple_sub(struct Vec3 *d, struct Vec3 *a, struct Vec3 *b)
{
    d->x = a->x - b->x;
    d->y = a->y - b->y;
    d->z = a->z - b->z;
}

/* a += b */
static inline void triple_add(struct Vec3 *a, struct Vec3 *b)
{
    a->x += b->x;
    a->y += b->y;
    a->z += b->z;
}

extern s16 gScriptGates;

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

void mini_obj_update_frame(struct MiniObj *obj)
{
    const u8 *recordTable;
    const u8 *frames;
    s32 mode;
    u32 mirror;
    s32 mask;
    register u32 frame asm("r3");

    recordTable = obj->records;
    if (recordTable != NULL)
    {
        frames = obj->frames;
        if (frames != NULL && (obj->anim != obj->prevAnim || obj->frame != obj->prevFrame))
        {
            mode = obj->anim;
            if (mode >= 0 && (mode <= 3 || mode == 5))
            {
                frame = frames[obj->frame];
                mask = 0x7F;
                mirror = frame >> 7;
                sprite_set_anim(obj->sprite, (mask & frame) + recordTable[mode], 0, NULL, 0);
                obj->sprite->oam.flip.x = mirror;
                if (obj->anim == 0)
                {
                    obj->sprite->flags.bits.hold = 1;
                }
            }
        }
    }
    if (obj->shadow != NULL)
        mini_obj_update_shadow(obj);
}

/* The arguments of a script's command: the n-th without leaving it, and the next one */
#define ARG(obj, n) ((obj)->script[(obj)->scriptPos + (n)])
#define NEXT_ARG(obj) ((obj)->script[(obj)->scriptPos++])

static inline s32 mini_obj_next_arg(struct MiniObj *obj)
{
    return NEXT_ARG(obj);
}

/* Runs the script until the object has to wait. Returns 1 once the script is over. */
u32 mini_obj_run_script(struct MiniObj *obj)
{
    struct Sprite *sprite;
    s16 cmd;
    s32 closedGates;
    s32 angle;
    s32 sin;
    s32 cos;

    if (obj->script == NULL)
        return 1;
    for (;;)
    {
        switch (obj->state)
        {
        case MINI_OBJ_NEXT_COMMAND:
            obj->time = 0;
            cmd = NEXT_ARG(obj);
            switch (cmd)
            {
            case MINI_OBJ_CMD_END:
                obj->anim = 0;
                obj->state = MINI_OBJ_STOPPED;
                break;
            case MINI_OBJ_CMD_SET_POS:
                obj->anim = 0;
                vec3_set(&obj->pos, ARG(obj, 0) * 256, ARG(obj, 1) * 256, ARG(obj, 2) * 256);
                obj->scriptPos += 3;
                break;
            case MINI_OBJ_CMD_SET_FRAME:
                obj->frame = NEXT_ARG(obj);
                break;
            case MINI_OBJ_CMD_JUMP:
            case MINI_OBJ_CMD_JUMP_ONE_WAY:
                mini_obj_start_jump(obj, ARG(obj, 0), ARG(obj, 1), cmd == MINI_OBJ_CMD_JUMP_ONE_WAY);
                obj->scriptPos += 2;
                obj->state = MINI_OBJ_JUMP;
                break;
            case MINI_OBJ_CMD_MOVE:
            case MINI_OBJ_CMD_MOVE_EASED:
            case MINI_OBJ_CMD_MOVE_BY:
                obj->anim = 1;
                if (cmd == MINI_OBJ_CMD_MOVE_BY)
                    mini_obj_set_move(obj, obj->pos.x + (ARG(obj, 0) << 8), obj->pos.y + (ARG(obj, 1) << 8),
                                      obj->pos.z + (ARG(obj, 2) << 8), (u8)1);
                else
                {
                    s32 x = ARG(obj, 0) << 8;
                    s32 y = ARG(obj, 1) << 8;
                    s32 z = ARG(obj, 2) << 8;
                    u8 four = cmd == MINI_OBJ_CMD_MOVE_EASED;

                    mini_obj_set_move(obj, x, y, z, four);
                }
                obj->duration = ARG(obj, 3);
                obj->scriptPos += 4;
                obj->state = MINI_OBJ_MOVE;
                break;
            case MINI_OBJ_CMD_MOVE_X:
                obj->anim = 1;
                mini_obj_set_move(obj, ARG(obj, 0) << 8, obj->pos.y, obj->pos.z, (u8)1);
                obj->duration = ARG(obj, 1);
                obj->scriptPos += 2;
                obj->state = MINI_OBJ_MOVE;
                break;
            case MINI_OBJ_CMD_JUMP_TO:
            case MINI_OBJ_CMD_JUMP_TO_ONE_WAY:
                mini_obj_set_move(obj, ARG(obj, 0) << 8, obj->pos.y, ARG(obj, 1) << 8, (u8)0);
                mini_obj_start_jump(obj, ARG(obj, 2), ARG(obj, 3), cmd == MINI_OBJ_CMD_JUMP_TO_ONE_WAY);
                obj->scriptPos += 4;
                obj->state = MINI_OBJ_JUMP_AND_MOVE;
                break;
            case MINI_OBJ_CMD_CIRCLE:
            {
                u16 i = obj->scriptPos;
                const s16 *args = obj->script;

                vec3_set(&obj->target, args[i] * 256, 0, args[i + 1] * 256);
                triple_sub(&obj->start, &obj->pos, &obj->target);
                obj->angle = args[obj->scriptPos + 2];
            }
                obj->duration = ARG(obj, 3);
                obj->scriptPos += 4;
                obj->state = MINI_OBJ_CIRCLE;
                break;
            case MINI_OBJ_CMD_WAIT:
                obj->duration = NEXT_ARG(obj);
                obj->state = MINI_OBJ_WAIT;
                break;
            case MINI_OBJ_CMD_RESTART:
                obj->scriptPos = 0;
                break;
            case MINI_OBJ_CMD_WAIT_GATE:
                obj->duration = NEXT_ARG(obj);
                obj->state = MINI_OBJ_WAIT_GATE;
                break;
            case MINI_OBJ_CMD_CLOSE_GATE:
                gScriptGates |= NEXT_ARG(obj);
                break;
            case MINI_OBJ_CMD_OPEN_GATE:
                gScriptGates &= ~NEXT_ARG(obj);
                break;
            case MINI_OBJ_CMD_SET_SPRITE:
                setup_obj_10bc(obj->sprite, ARG(obj, 0), ARG(obj, 1), ARG(obj, 2), -1, -1, -1, -1);
                sprite_set_anim(obj->sprite, ARG(obj, 3), -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                obj->scriptPos += 4;
                break;
            case MINI_OBJ_CMD_SET_RECORD:
                sprite_set_anim(obj->sprite, NEXT_ARG(obj), -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                break;
            case MINI_OBJ_CMD_SHOW:
                if (NEXT_ARG(obj) != 0)
                    sprite_update_cd0(obj->sprite);
                else
                    obj_release_slots(obj->sprite);
                break;
            case MINI_OBJ_CMD_SET_ANIM_MODE:
                sprite = obj->sprite;
                sprite->flags.bits.mode = mini_obj_next_arg(obj);
                break;
            case MINI_OBJ_CMD_PLAY_ANIM:
                obj->duration = NEXT_ARG(obj);
                obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->sprite->flags.bits.hold = 0;
                obj->state = MINI_OBJ_ANIM_REPEAT;
                break;
            case MINI_OBJ_CMD_HOLD_ANIM:
                sprite = obj->sprite;
                sprite->flags.bits.hold = mini_obj_next_arg(obj);
                break;
            case MINI_OBJ_CMD_MIRROR:
                sprite = obj->sprite;
                sprite->oam.bits.flipX = mini_obj_next_arg(obj);
                break;
            case MINI_OBJ_CMD_PLAY_SOUND:
                play_sound(NEXT_ARG(obj), -1);
                break;
            }
            continue;
        case MINI_OBJ_STOPPED:
            return 1;
        case MINI_OBJ_JUMP:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = MINI_OBJ_NEXT_COMMAND;
                if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
                    obj->pos.y += obj->jumpPeak;
                continue;
            }
            mini_obj_jump_step(obj);
            return 0;
        case MINI_OBJ_MOVE:
        case MINI_OBJ_JUMP_AND_MOVE:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = MINI_OBJ_NEXT_COMMAND;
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
                mini_obj_jump_step(obj);
            return 0;
        case MINI_OBJ_CIRCLE:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }
            angle = tween_ease(0, (s16)obj->angle, (s16)obj->duration, (s16)obj->time);
            sin = gSineTable[angle & 0xFF] / 64;
            cos = gCosineTable[angle & 0xFF] / 64;
            obj->pos.x = (obj->start.x * cos + obj->start.z * sin) >> 8;
            obj->pos.z = (-obj->start.x * sin + obj->start.z * cos) >> 8;
            triple_add(&obj->pos, &obj->target);
            return 0;
        case MINI_OBJ_WAIT:
            if ((s16)++obj->time > (s16)obj->duration)
            {
                obj->state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }
            return 0;
        case MINI_OBJ_WAIT_GATE:
            closedGates = (s16)(gScriptGates & obj->duration);
            if (closedGates != 0)
                return 0;
            obj->state = closedGates;
            continue;
        case MINI_OBJ_ANIM_REPEAT:
            if (obj->sprite->flags.bits.hold)
            {
                if ((s16)++obj->time >= (s16)obj->duration)
                {
                    obj->state = MINI_OBJ_NEXT_COMMAND;
                    continue;
                }
                sprite_set_anim(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                sprite_update_cd0(obj->sprite);
                obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            }
            return 0;
        default:
            continue;
        }
        return 0;
    }
}

/* A jump of `height` pixels, negative is up. oneWay makes it half an arc: a rise that stays up, or a drop. */
void mini_obj_start_jump(struct MiniObj *obj, s32 height, s32 length, u8 oneWay)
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

/* jumpY = peak -/+ t^2 * 65536 / jumpCurve, t being the frames from the top of the arc. */
void mini_obj_jump_step(struct MiniObj *obj)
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
        if (obj->jumpFlags & MINI_OBJ_JUMP_RISING && halfLength < (s16)obj->time)
        {
            obj->jumpFlags &= ~MINI_OBJ_JUMP_RISING;
            obj->anim = MINI_OBJ_ANIM_JUMP_DOWN;
        }
        fromTop = (s16)obj->time - halfLength;
    }
    obj->jumpY = obj->jumpPeak - DIV((fromTop * fromTop) << 16, obj->jumpCurve);
}

struct Banner *banner_init(struct Banner *banner)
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
        obj = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagBannerPart, 0), 0);
        *part = obj;
        obj->sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        sprite_set_anim(obj->sprite, 0, -1, NULL, zero);
        sprite_update_cd0(obj->sprite);
        obj->sprite->priority.byte = 0;
        obj->sprite->depth = zero;
        obj->shadow = (struct Sprite *)zero;
        obj_release_slots((*part)->sprite);
        n = i + 1;
    } while (n <= 2);

    return banner;
}

extern s16 gBannerLevelNameRecords[];
extern s16 gBannerLevelNumberRecords[];
extern const s16 gBannerLevelNameScript[];
extern const s16 gBannerLevelNumberScript[];

static inline void show_language_record(struct Sprite *sprite, const s16 *records)
{
    sprite_set_anim(sprite, records[gSys.lang], 0, NULL, 0);
}

/* Level 0: the first part alone. */
void banner_show_level(struct Banner *banner, u32 level)
{
    banner->active = 1;
    show_language_record(banner->parts[0]->sprite, gBannerLevelNameRecords);
    play_script(banner->parts[0], gBannerLevelNameScript);
    if (level - 1 <= 3)
    {
        show_language_record(banner->parts[1]->sprite, gBannerLevelNumberRecords);
        play_script(banner->parts[1], gBannerLevelNumberScript);
        sprite_set_anim(banner->parts[2]->sprite, level + 0x44, 0, NULL, 0);
        play_script(banner->parts[2], gBannerLevelNumberScript);
    }
}

extern u8 gHeapTagMissMark[];

struct MissMarks *miss_marks_init(struct MissMarks *marks)
{
    s32 row;
    s32 col;
    s32 slot;
    struct MiniObj **children;
    struct MiniObj *obj;

    lookup_or_alloc_13b4(4, 0x5001, -1, 1);
    lookup_or_alloc_14b8(4, 0x5001, -1, 1);
    find_or_alloc_obj_slots(4, 0x5001, 0, 0, 0, &slot, -1);
    for (row = 0; row <= 1; row++)
    {
        for (col = 0; col <= 2; col++)
        {
            children = marks->marks[0];
            STORE_NEW(children[row * 3 + col],
                      obj = mini_obj_init(heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagMissMark, 0), 0));
            obj->sprite = create_obj_de4(4, 0x5001, 0, -1, -1, -1, -1);
            sprite_set_anim(obj->sprite, row + 0x10, -1, NULL, 0);
            sprite_update_cd0(obj->sprite);
            sprite_set_priorities(obj->sprite, 1);
            obj->sprite->depth = 0;
            obj->shadow = NULL;
            play_script(children[row * 3 + col], gMissMarkPlaceScripts[0][row * 3 + col]);
        }
    }

    miss_marks_update(marks);
    return marks;
}

void miss_marks_show(struct MissMarks *obj)
{
    s32 row;
    s32 col;

    for (row = 0; row < 2; row++)
    {
        for (col = 0; col < 3; col++)
        {
            play_script(obj->marks[row][col], gMissMarkPlaceScripts[row][col]);
            mini_obj_run_script(obj->marks[row][col]);
            play_script(obj->marks[row][col], gMissMarkShowScript);
        }
    }
}

extern u8 gHeapTagNumberLabelPart[];

struct NumberLabel *number_label_init(struct NumberLabel *number)
{
    s32 i;
    s32 found;
    struct MiniObj **children;
    struct MiniObj *child;
    lookup_or_alloc_13b4(4, 0x500B, -1, 1);
    lookup_or_alloc_14b8(4, 0x500B, -1, 1);
    find_or_alloc_obj_slots(4, 0x500A, 0, 0, 0, &found, -1);
    children = number->parts;
    for (i = 0; i <= 3; i++)
    {
        STORE_NEW(children[i], child = mini_obj_init(
                                   heap_alloc2(sizeof(struct MiniObj), 0, gHeapTagNumberLabelPart, 0), 0));
        child->sprite = create_obj_de4(4, 0x500B, 0, -1, -1, -1, -1);
        sprite_set_anim(child->sprite, 0, -1, NULL, 0);
        sprite_update_cd0(child->sprite);
        sprite_set_priorities(child->sprite, 1);
        child->sprite->depth = 0;
        child->shadow = NULL;
        play_script(children[i], gNumberLabelPlaceScripts[i]);
    }

    sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL, 0);
    number_label_update(number);
    return number;
}

static inline void set_pos(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
}

/* The parts start one after the other. The other text needs more room. */
void number_label_show(struct NumberLabel *number, u8 flagged)
{
    s32 i;
    const s16 *script;

    for (i = 0; i < 4; i++)
    {
        play_script(number->parts[i], gNumberLabelPlaceScripts[i]);
        script = gNumberLabelShowScript;
        mini_obj_run_script(number->parts[i]);
        mini_obj_set_state(number->parts[i], MINI_OBJ_WAIT, i * 8);
        number->parts[i]->script = script;
        number->parts[i]->scriptPos = 0;
    }
    if (flagged)
    {
        sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelOtherTextRecords[gSys.lang], 0,
                        NULL, 0);
        set_pos(number->parts[NUMBER_LABEL_TEXT], 0x3C00, -0x1000, 0);
    }
    else
    {
        sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL,
                        0);
    }
}

u32 scroller_step(struct Scroller *obj)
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

u32 *game_flag_word(u16 flagId)
{
    return &gSaveData->flags[flagId >> 5];
}

u8 game_flag_get(u32 flagId)
{
    u16 flag = flagId;
    u32 bit = flag & 0x1F;

    return (gSaveData->flags[flag >> 5] >> bit) & 1;
}

void game_flag_set(u16 flag, u8 value)
{
    u32 *word = &gSaveData->flags[flag >> 5];
    u32 bit = flag & 0x1F;

    *word = (*word & ~(1 << bit)) | ((value & 1) << bit);
}

void scroller_apply(struct Scroller *obj)
{
    if (obj->layers & 1)
    {
        REG_BUF_BG0HOFS = obj->pixelX;
        REG_BUF_BG0VOFS = obj->pixelY;
    }
    if (obj->layers & 2)
    {
        REG_BUF_BG1HOFS = obj->pixelX;
        REG_BUF_BG1VOFS = obj->pixelY;
    }
    if (obj->layers & 4)
    {
        REG_BUF_BG2HOFS = obj->pixelX;
        REG_BUF_BG2VOFS = obj->pixelY;
    }
    if (obj->layers & 8)
    {
        REG_BUF_BG3HOFS = obj->pixelX;
        REG_BUF_BG3VOFS = obj->pixelY;
    }
}

u8 scroller_is_idle(struct Scroller *obj)
{
    u32 idle = 0;
    if (obj->state == SCROLL_IDLE)
    {
        idle = 1;
    }
    return idle;
}

/* One pixel a frame. */
void scroller_glide_to(struct Scroller *obj, u32 x, u32 y)
{
    s32 dx;
    s32 dy;

    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->targetX = x;
    obj->targetY = y;
    dx = (obj->x - (s32)x) >> 8;
    dy = (obj->y - (s32)y) >> 8;
    obj->length = SQRT(dx * dx + dy * dy);
    if (obj->length < 0)
    {
        obj->length = 1;
    }
    obj->time = 0;
    obj->state = SCROLL_LINEAR;
}

void scroller_scroll_to(struct Scroller *obj, u32 x, u32 y, u32 frames, u32 phase2)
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

void scroller_set_pos(struct Scroller *obj, u32 x, u32 y)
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

void scroller_destroy(void *mem, u32 flags)
{
    if (flags & 1)
    {
        heap_free_b(mem);
    }
}

struct Scroller *scroller_init(struct Scroller *obj, u16 flags)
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

u32 timer_is_done(struct Timer *timer)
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
    if (counter >= limit)
    {
        return 1;
    }
    timer->counter = counter + 1;
    if ((u16)timer->counter >= limit)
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

void timer_destroy(void *block, u32 flags)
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

/* Whether an object's script has ended (or it has none). */
static inline u32 obj_script_done(struct MiniObj *obj)
{
    u32 state;
    u32 done;

    if (obj->script == NULL || (state = obj->state, done = FALSE, state == MINI_OBJ_STOPPED))
        done = TRUE;
    return done;
}

u8 number_label_is_done(struct NumberLabel *number)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (!obj_script_done(number->parts[i]))
            return 0;
    }
    if (obj_script_done(number->parts[NUMBER_LABEL_TEXT]))
        return 1;
    return 0;
}

extern const struct MiniObjClass gMiniObjListClass[];
extern const struct MiniObjClass gMiniObjListBaseClass[];
extern const struct MiniObjClass gMiniObjBaseClass[];
extern const s16 gMiniObjEndScript[];
extern const s16 gMissMarkTakeScript[];
extern const void *gNumberLabelFlashScripts[];
extern const s16 gBannerClearScript[];
extern const s16 gNumberLabelHideScript[];
extern const s16 gBannerClearRecords[];
extern const u8 gPackedGfxBufferTag[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

void number_label_flash_text(struct NumberLabel *number)
{
    play_script(number->parts[NUMBER_LABEL_TEXT], gNumberLabelFlashScripts[gSys.lang]);
}

void number_label_set_value(struct NumberLabel *number, u32 value)
{
    s32 digit;

    digit = DIV(MOD(value, 1000), 100);
    sprite_set_anim(number->parts[2]->sprite, digit, 0, NULL, 0);
    digit = DIV(MOD(value, 100), 10);
    sprite_set_anim(number->parts[1]->sprite, digit, 0, NULL, 0);
    digit = MOD(value, 10);
    sprite_set_anim(number->parts[0]->sprite, digit, 0, NULL, 0);
}

void number_label_hide(struct NumberLabel *number)
{
    const s16 *script;
    s32 i;

    for (i = 0; i < 4; i++)
    {
        script = gNumberLabelHideScript;
        mini_obj_set_state(number->parts[i], MINI_OBJ_WAIT, i * 8);
        number->parts[i]->script = script;
        number->parts[i]->scriptPos = 0;
    }
}

void number_label_update(struct NumberLabel *number)
{
    s32 i;

    for (i = 0; i < 4; i++)
    {
        mini_obj_run_script(number->parts[i]);
        mini_obj_place_sprites(number->parts[i], 0, 0);
    }
}

void number_label_destroy(struct NumberLabel *number, u32 flags)
{
    s32 i;

    for (i = 0; i < 4; i++)
        mini_obj_delete(number->parts[i]);
    if ((flags & 1) != 0)
    {
        heap_free_b(number);
    }
}

u8 miss_marks_are_done(struct MissMarks *obj)
{
    s32 group, slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            if (!obj_script_done(obj->marks[group][slot]))
                return 0;
        }
    }
    return 1;
}

void miss_marks_hide(struct MissMarks *obj)
{
    s32 group;
    s32 slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            play_script(obj->marks[group][slot], gMissMarkTakeScript);
        }
    }
}

/* One mark less; slot counts from 1. */
void miss_marks_take(struct MissMarks *obj, u32 group, u32 slot)
{
    play_script(obj->marks[group][slot - 1], gMissMarkTakeScript);
}

void miss_marks_update(struct MissMarks *obj)
{
    s32 row;
    s32 col;

    for (row = 0; row < 2; row++)
    {
        for (col = 0; col < 3; col++)
        {
            mini_obj_run_script(obj->marks[row][col]);
            mini_obj_place_sprites(obj->marks[row][col], 0, 0);
        }
    }
}

void miss_marks_destroy(struct MissMarks *obj, u32 flags)
{
    s32 row;
    s32 col;

    for (row = 0; row < 2; row++)
    {
        for (col = 0; col < 3; col++)
            mini_obj_delete(obj->marks[row][col]);
    }
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

u8 banner_is_done(struct Banner *banner)
{
    u32 empty = 0;

    if (banner->active == 0)
    {
        empty = 1;
    }
    return empty;
}

void banner_show_clear(struct Banner *banner)
{
    banner->active = 1;
    sprite_set_anim(banner->parts[0]->sprite, gBannerClearRecords[gSys.lang], 0, NULL, 0);
    play_script(banner->parts[0], gBannerClearScript);
}

void banner_update(struct Banner *banner)
{
    s32 finishedCount;
    s32 i;

    switch (banner->active)
    {
    case 0:
        return;
    case 1:
        finishedCount = 0;
        for (i = 0; i < 3; i++)
        {
            if (obj_script_done(banner->parts[i]))
            {
                finishedCount++;
            }
            else
            {
                mini_obj_run_script(banner->parts[i]);
                mini_obj_place_sprites(banner->parts[i], 0, 0);
            }
        }
        if (finishedCount == 3)
            banner->active = 0;
        break;
    }
}

void banner_destroy(struct Banner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 3; i++)
        mini_obj_delete(banner->parts[i]);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

void mini_obj_list_place_sprites(struct MiniObjList *list, u32 camX, u32 camY)
{
    struct MiniObj *node;

    for (node = list->head; node != NULL; node = node->next)
    {
        mini_obj_place_sprites(node, camX, camY);
    }
}

void mini_obj_list_destroy(struct MiniObjList *list, u32 flags)
{
    list->vtable = gMiniObjListBaseClass;
    mini_obj_list_clear(list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

struct MiniObjList *mini_obj_list_init(struct MiniObjList *list)
{
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    list->vtable = gMiniObjListClass;
    return list;
}

void mini_obj_set_move(struct MiniObj *obj, u32 a, u32 b, u32 c, SlotFlagArg flag)
{
    u32 flagValue = flag.value;

    obj->jumpFlags &= 0xFFFC;
    vec3_copy(&obj->start, &obj->pos);
    vec3_set(&obj->target, a, b, c);
    if (flagValue != 0)
    {
        obj->jumpFlags |= 1;
    }
}

void mini_obj_set_state(struct MiniObj *obj, u32 mode, u32 offset)
{
    obj->time = 0;
    obj->duration = offset;
    obj->script = gMiniObjEndScript;
    obj->scriptPos = 0;
    obj->state = mode;
}

void mini_obj_jump_to(struct MiniObj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 dist, u32 target,
                      ByteArg homeFlag, ByteArg oneWay)
{
    u8 f = homeFlag.value;
    u32 ram = oneWay.value;

    mini_obj_set_move(obj, homeX, homeY, homeZ, f);
    mini_obj_start_jump(obj, dist, target, ram);
    mini_obj_set_state(obj, MINI_OBJ_JUMP_AND_MOVE, target);
}

void mini_obj_move_to(struct MiniObj *obj, u32 homeX, u32 homeY, u32 homeZ, u32 offset, ByteArg homeFlag)
{
    mini_obj_set_move(obj, homeX, homeY, homeZ, homeFlag.value);
    mini_obj_set_state(obj, MINI_OBJ_MOVE, offset);
}

void mini_obj_jump(struct MiniObj *obj, u32 height, u32 length, u8 oneWay)
{
    mini_obj_start_jump(obj, height, length, oneWay);
    mini_obj_set_state(obj, MINI_OBJ_JUMP, length);
}

void mini_obj_wait(struct MiniObj *obj, u32 offset)
{
    mini_obj_set_state(obj, MINI_OBJ_WAIT, offset);
}

void mini_obj_set_script(struct MiniObj *obj, const void *table)
{
    obj->script = table;
    obj->scriptPos = 0;
}

u32 mini_obj_run_new_script(struct MiniObj *obj, const void *table)
{
    play_script(obj, table);
    return mini_obj_run_script(obj);
}

void mini_obj_start_script(struct MiniObj *obj, const void *table)
{
    play_script(obj, table);
}

u8 mini_obj_is_done(struct MiniObj *obj)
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

void mini_obj_hide(struct MiniObj *obj)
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

void mini_obj_show(struct MiniObj *obj)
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

void mini_obj_set_pos(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
}

void mini_obj_keep_frame(struct MiniObj *obj)
{
    obj->prevFrame = obj->frame;
    obj->prevAnim = obj->anim;
}

void mini_obj_create_shadow(struct MiniObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                            u32 prio)
{
    obj->shadow = create_obj_de4(bank, spriteIndex, withSize, -1, -1, -1, -1);
    sprite_set_anim(obj->shadow, recordId, -1, NULL, 0);
    sprite_update_cd0(obj->shadow);
    obj->shadow->priority.bits.prio0 = prio & 3;
    obj->shadow->depth = 0xFFFF;
}

void mini_obj_create_sprite(struct MiniObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    obj->sprite = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    sprite_set_anim(obj->sprite, anim, -1, NULL, 0);
    sprite_update_cd0(obj->sprite);
    sprite_set_priorities(obj->sprite, prio);
    obj->sprite->depth = 0;
    obj->shadow = NULL;
}

void mini_obj_set_records(struct MiniObj *obj, const u8 *table)
{
    obj->records = table;
}

void mini_obj_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gMiniObjClass;
    if (obj->sprite != NULL)
    {
        release_obj_131c(obj->sprite);
    }
    if (obj->shadow != NULL)
    {
        release_obj_131c(obj->shadow);
    }
    obj->vtable = gMiniObjBaseClass;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

u8 script_gate_is_closed(u16 mask)
{
    u32 bits = gScriptGates & mask;
    return (-bits | bits) >> 31;
}

void script_gates_open_all(void)
{
    gScriptGates = 0;
}

s32 mini_obj_list_count_kind(struct MiniObjList *list, u32 kind)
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

static inline void unlink_node(struct MiniObjList *list, struct MiniObj *node)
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
    else if (node->next != NULL)
    {
        node->next->prev = NULL;
        list->head = node->next;
    }
    else
    {
        list->tail = NULL;
        list->head = NULL;
    }
    list->count--;
}

void mini_obj_list_clear(struct MiniObjList *list)
{
    while (list->head != NULL)
    {
        struct MiniObj *node = list->head;

        unlink_node(list, node);
        mini_obj_delete(node);
    }
}

void mini_obj_list_delete(struct MiniObjList *list, struct MiniObj *node)
{
    unlink_node(list, node);
    mini_obj_delete(node);
}

void mini_obj_list_unlink(struct MiniObjList *list, struct MiniObj *node)
{
    unlink_node(list, node);
}

void mini_obj_list_append(struct MiniObjList *list, struct MiniObj *obj)
{
    struct MiniObj *cur;

    for (cur = list->head; cur != NULL; cur = cur->next)
    {
        if (cur == obj)
        {
            return;
        }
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

void mini_obj_list_base_destroy(struct MiniObjList *list, u32 flags)
{
    list->vtable = gMiniObjListBaseClass;
    mini_obj_list_clear(list);
    if ((flags & 1) != 0)
    {
        heap_free_b(list);
    }
}

void mini_obj_list_base_init(struct MiniObjList *list)
{
    list->vtable = gMiniObjListBaseClass;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

void mini_obj_base_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gMiniObjBaseClass;
    if ((flags & 1) != 0)
    {
        heap_free_b(obj);
    }
}

void mini_obj_base_init(struct MiniObj *obj, u32 value)
{
    obj->vtable = gMiniObjBaseClass;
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
