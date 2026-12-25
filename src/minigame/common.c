/* What the minigames share: objects that a script moves about (struct MiniObj) and lists of them, the banner,
 * the miss marks, a number with a label, the scroller, timers and flags. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/common.h"
#include "struct/cart_obj.h"
#include "struct/game_vars.h"
#include "struct/mini_obj.h"
#include "struct/rope_jump.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/unpack.h"

/* ==========================================================================
 * Objects of the minigames
 * ========================================================================== */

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

static inline void vec_set(struct Vec3 *vec, s32 x, s32 y, s32 z)
{
    vec->x = x;
    vec->y = y;
    vec->z = z;
}

static inline void vec_copy(struct Vec3 *dst, const struct Vec3 *src)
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

#define SPRITE_NUMBER_LABEL 0x500B

/* MiniObj.anim while jumping */
#define MINI_OBJ_ANIM_JUMP_UP   2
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

    vec_set(&obj->pos, 0, 0, 0);
    vec_set(&obj->target, 0, 0, 0);
    vec_set(&obj->start, 0, 0, 0);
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
    struct Sprite *spriteA = obj->sprite;
    struct Sprite *spriteA2;
    struct Sprite *spriteB2;
    struct Sprite *spriteA3;
    s32 screenX;
    s32 screenY;
    s32 z;

    if (spriteA != NULL)
    {
        struct Sprite *spriteB = obj->shadow;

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
            spriteA3->x = 376;

        z = obj->pos.z;
        obj->sprite->depth = obj->depth - ((z >> 8) - 1024);
    }
}

/* The higher the object, the smaller its shadow; on the ground there is none. */
void mini_obj_update_shadow(struct MiniObj *obj)
{
    if (obj->jumpY < -PIXELS(20))
    {
        if (obj->shadow->anim != 2)
            sprite_set_anim(obj->shadow, 2, 0, NULL, 0);
        sprite_turn_on(obj->shadow);
    }
    else if (obj->jumpY < -PIXELS(10))
    {
        if (obj->shadow->anim != 1)
            sprite_set_anim(obj->shadow, 1, 0, NULL, 0);
        sprite_turn_on(obj->shadow);
    }
    else if (obj->jumpY < 0)
    {
        if (obj->shadow->anim != 0)
            sprite_set_anim(obj->shadow, 0, 0, NULL, 0);
        sprite_turn_on(obj->shadow);
    }
    else
    {
        sprite_turn_off(obj->shadow);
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
static inline void vec3_add(struct Vec3 *a, struct Vec3 *b)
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
    const u8 *recordTable = obj->records;

    if (recordTable != NULL)
    {
        const u8 *frames = obj->frames;

        if (frames != NULL && (obj->anim != obj->prevAnim || obj->frame != obj->prevFrame))
        {
            s32 mode = obj->anim;

            if (mode >= 0 && (mode <= 3 || mode == 5))
            {
                u32 record = 0x7F & frames[obj->frame];
                u32 mirror = frames[obj->frame] >> 7;

                sprite_set_anim(obj->sprite, record + recordTable[mode], 0, NULL, 0);
                obj->sprite->oam.flipX = mirror;
                if (obj->anim == 0)
                    obj->sprite->flags.hold = 1;
            }
        }
    }

    if (obj->shadow != NULL)
        mini_obj_update_shadow(obj);
}

/* The arguments of a script's command: the n-th without leaving it, and the next one */
#define ARG(obj, n)   ((obj)->script[(obj)->scriptPos + (n)])
#define NEXT_ARG(obj) ((obj)->script[(obj)->scriptPos++])

static inline s32 mini_obj_next_arg(struct MiniObj *obj)
{
    return NEXT_ARG(obj);
}

/* Runs the script until the object has to wait. Returns 1 once the script is over. */
bool mini_obj_run_script(struct MiniObj *obj)
{
    struct Sprite *sprite;
    s16 cmd;
    s32 closedGates;
    s32 angle;
    s32 sin;
    s32 cos;

    if (obj->script == NULL)
        return true;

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
                vec_set(&obj->pos, ARG(obj, 0) * 256, ARG(obj, 1) * 256, ARG(obj, 2) * 256);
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
                {
                    mini_obj_set_move(obj, obj->pos.x + PIXELS(ARG(obj, 0)), obj->pos.y + PIXELS(ARG(obj, 1)),
                                      obj->pos.z + PIXELS(ARG(obj, 2)), true);
                }
                else
                {
                    s32 x = PIXELS(ARG(obj, 0));
                    s32 y = PIXELS(ARG(obj, 1));
                    s32 z = PIXELS(ARG(obj, 2));
                    u8 eased = cmd == MINI_OBJ_CMD_MOVE_EASED;

                    mini_obj_set_move(obj, x, y, z, eased);
                }

                obj->duration = ARG(obj, 3);
                obj->scriptPos += 4;
                obj->state = MINI_OBJ_MOVE;
                break;

            case MINI_OBJ_CMD_MOVE_X:
                obj->anim = 1;
                mini_obj_set_move(obj, PIXELS(ARG(obj, 0)), obj->pos.y, obj->pos.z, true);
                obj->duration = ARG(obj, 1);
                obj->scriptPos += 2;

                obj->state = MINI_OBJ_MOVE;
                break;

            case MINI_OBJ_CMD_JUMP_TO:
            case MINI_OBJ_CMD_JUMP_TO_ONE_WAY:
                mini_obj_set_move(obj, PIXELS(ARG(obj, 0)), obj->pos.y, PIXELS(ARG(obj, 1)), false);
                mini_obj_start_jump(obj, ARG(obj, 2), ARG(obj, 3), cmd == MINI_OBJ_CMD_JUMP_TO_ONE_WAY);
                obj->scriptPos += 4;
                obj->state = MINI_OBJ_JUMP_AND_MOVE;
                break;

            case MINI_OBJ_CMD_CIRCLE:
            {
                u16 i = obj->scriptPos;
                const s16 *args = obj->script;

                vec_set(&obj->target, args[i] * 256, 0, args[i + 1] * 256);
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
                sprite_change(obj->sprite, ARG(obj, 0), ARG(obj, 1), ARG(obj, 2), -1, -1, -1, -1);
                sprite_set_anim(obj->sprite, ARG(obj, 3), -1, NULL, 0);
                sprite_turn_on(obj->sprite);
                obj->scriptPos += 4;
                break;

            case MINI_OBJ_CMD_SET_RECORD:
                sprite_set_anim(obj->sprite, NEXT_ARG(obj), -1, NULL, 0);
                sprite_turn_on(obj->sprite);
                break;

            case MINI_OBJ_CMD_SHOW:
                if (NEXT_ARG(obj) != 0)
                    sprite_turn_on(obj->sprite);
                else
                    sprite_turn_off(obj->sprite);
                break;

            case MINI_OBJ_CMD_SET_ANIM_MODE:
                sprite = obj->sprite;
                sprite->flags.mode = mini_obj_next_arg(obj);
                break;

            case MINI_OBJ_CMD_PLAY_ANIM:
                obj->duration = NEXT_ARG(obj);
                obj->sprite->flags.mode = ANIM_HOLD_LAST;
                obj->sprite->flags.hold = 0;
                obj->state = MINI_OBJ_ANIM_REPEAT;
                break;

            case MINI_OBJ_CMD_HOLD_ANIM:
                sprite = obj->sprite;
                sprite->flags.hold = mini_obj_next_arg(obj);
                break;

            case MINI_OBJ_CMD_MIRROR:
                sprite = obj->sprite;
                sprite->oam.flipX = mini_obj_next_arg(obj);
                break;

            case MINI_OBJ_CMD_PLAY_SOUND:
                play_sound(NEXT_ARG(obj), -1);
                break;
            }
            continue;

        case MINI_OBJ_STOPPED:
            return true;

        case MINI_OBJ_JUMP:
            if (++obj->time > obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = MINI_OBJ_NEXT_COMMAND;

                if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
                    obj->pos.y += obj->jumpPeak;
                continue;
            }

            mini_obj_jump_step(obj);
            return false;

        case MINI_OBJ_MOVE:
        case MINI_OBJ_JUMP_AND_MOVE:
            if (++obj->time > obj->duration)
            {
                obj->anim = 0;
                obj->jumpY = 0;
                obj->state = MINI_OBJ_NEXT_COMMAND;

                if ((obj->jumpFlags & (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE)) ==
                    (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE))
                {
                    obj->pos.y += obj->jumpPeak;
                }
                continue;
            }

            if (obj->jumpFlags & MINI_OBJ_MOVE_EASED)
            {
                obj->pos.x = tween_ease(obj->start.x, obj->target.x, obj->duration, obj->time);
                obj->pos.y = tween_ease(obj->start.y, obj->target.y, obj->duration, obj->time);
                obj->pos.z = tween_ease(obj->start.z, obj->target.z, obj->duration, obj->time);
            }
            else
            {
                obj->pos.x = tween_lerp(obj->start.x, obj->target.x, obj->duration, obj->time);
                obj->pos.y = tween_lerp(obj->start.y, obj->target.y, obj->duration, obj->time);
                obj->pos.z = tween_lerp(obj->start.z, obj->target.z, obj->duration, obj->time);
            }

            if (obj->jumpFlags & MINI_OBJ_JUMP_ACTIVE)
                mini_obj_jump_step(obj);
            return false;

        case MINI_OBJ_CIRCLE:
            if (++obj->time > obj->duration)
            {
                obj->state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }

            angle = tween_ease(0, obj->angle, obj->duration, obj->time);
            sin = SINE(angle);
            cos = COSINE(angle);
            obj->pos.x = (obj->start.x * cos + obj->start.z * sin) >> 8;
            obj->pos.z = (-obj->start.x * sin + obj->start.z * cos) >> 8;
            vec3_add(&obj->pos, &obj->target);
            return false;

        case MINI_OBJ_WAIT:
            if (++obj->time > obj->duration)
            {
                obj->state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }

            return false;

        case MINI_OBJ_WAIT_GATE:
            closedGates = (s16)(gScriptGates & obj->duration);
            if (closedGates != 0)
                return false;

            obj->state = closedGates;
            continue;

        case MINI_OBJ_ANIM_REPEAT:
            if (obj->sprite->flags.hold)
            {
                if (++obj->time >= obj->duration)
                {
                    obj->state = MINI_OBJ_NEXT_COMMAND;
                    continue;
                }

                sprite_set_anim(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                sprite_turn_on(obj->sprite);
                obj->sprite->flags.mode = ANIM_HOLD_LAST;
            }

            return false;

        default:
            continue;
        }

        return false;
    }
}

/* A jump of `height` pixels, negative is up. oneWay makes it half an arc: a rise that stays up, or a drop. */
void mini_obj_start_jump(struct MiniObj *obj, s32 height, s32 length, u8 oneWay)
{
    obj->duration = length;

    if (oneWay)
    {
        obj->jumpCurve = DIV((obj->duration * obj->duration) << 8, height);

        if (height < 0)
        {
            obj->jumpPeak = PIXELS(height);
            obj->anim = MINI_OBJ_ANIM_JUMP_UP;
            obj->jumpFlags |= MINI_OBJ_JUMP_RISING;
        }
        else
        {
            obj->jumpPeak = PIXELS(-height);
            obj->pos.y -= obj->jumpPeak;
            obj->jumpY = obj->jumpPeak;
            obj->anim = MINI_OBJ_ANIM_JUMP_DOWN;
            obj->jumpFlags &= ~MINI_OBJ_JUMP_RISING;
        }

        obj->jumpFlags |= MINI_OBJ_JUMP_ONE_WAY | MINI_OBJ_JUMP_ACTIVE;
    }
    else
    {
        s32 half = length / 2;

        obj->jumpCurve = DIV((half * half) << 8, height);
        obj->jumpPeak = PIXELS(height);
        obj->anim = MINI_OBJ_ANIM_JUMP_UP;
        obj->jumpFlags |= MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE;
        obj->jumpFlags |= oneWay;
        obj->jumpFlags &= ~MINI_OBJ_JUMP_ONE_WAY;
    }
}

/* jumpY = peak -/+ t^2 * 65536 / jumpCurve, t being the frames from the top of the arc. */
void mini_obj_jump_step(struct MiniObj *obj)
{
    s32 fromTop;

    if (obj->jumpFlags & MINI_OBJ_JUMP_ONE_WAY)
    {
        if (obj->jumpFlags & MINI_OBJ_JUMP_RISING)
        {
            fromTop = obj->time - obj->duration;
        }
        else
        {
            fromTop = obj->time;
            obj->jumpY = obj->jumpPeak + DIV((fromTop * fromTop) << 16, obj->jumpCurve);
            return;
        }
    }
    else
    {
        s32 halfLength = obj->duration / 2;

        if (obj->jumpFlags & MINI_OBJ_JUMP_RISING && halfLength < obj->time)
        {
            obj->jumpFlags &= ~MINI_OBJ_JUMP_RISING;
            obj->anim = MINI_OBJ_ANIM_JUMP_DOWN;
        }

        fromTop = obj->time - halfLength;
    }

    obj->jumpY = obj->jumpPeak - DIV((fromTop * fromTop) << 16, obj->jumpCurve);
}

/* ==========================================================================
 * The banner, misses and numbers
 * ========================================================================== */

/* The part starts hidden: its slots are given back until a script shows it. */
static inline void banner_part_init(struct Banner *banner, s32 i)
{
    struct MiniObj *obj;

    obj = banner->parts[i] =
        NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagBannerPart, 0), 0));
    obj->sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->sprite, 0, -1, NULL, 0);
    sprite_turn_on(obj->sprite);
    sprite_set_priorities(obj->sprite, 0);
    obj->sprite->depth = 0;
    obj->shadow = NULL;
    sprite_turn_off(banner->parts[i]->sprite);
}

struct Banner *banner_init(struct Banner *banner)
{
    s32 i;
    u16 slot;

    banner->active = false;
    sprite_load_tiles(4, SPRITE_CART_BANNERS, -1, 1);
    sprite_load_tile_map(4, SPRITE_CART_BANNERS, -1, 1);
    obj_palettes_load(4, SPRITE_CART_BANNERS, 0, 0, 0, &slot, -1);

    for (i = 0; i < BANNER_PARTS; i++)
        banner_part_init(banner, i);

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
        sprite_set_anim(banner->parts[2]->sprite, level + 68, 0, NULL, 0);
        play_script(banner->parts[2], gBannerLevelNumberScript);
    }
}

extern u8 gHeapTagMissMark[];

struct MissMarks *miss_marks_init(struct MissMarks *marks)
{
    s32 row;
    s32 col;
    u16 slot;
    struct MiniObj *obj;

    sprite_load_tiles(4, SPRITE_BORDER_BRO, -1, 1);
    sprite_load_tile_map(4, SPRITE_BORDER_BRO, -1, 1);
    obj_palettes_load(4, SPRITE_BORDER_BRO, 0, 0, 0, &slot, -1);

    for (row = 0; row <= 1; row++)
    {
        for (col = 0; col < 3; col++)
        {
            obj = marks->marks[row][col] =
                NEW(mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagMissMark, 0), 0));

            obj->sprite = sprite_new(4, SPRITE_BORDER_BRO, 0, -1, -1, -1, -1);
            sprite_set_anim(obj->sprite, row + 16, -1, NULL, 0);
            sprite_turn_on(obj->sprite);
            sprite_set_priorities(obj->sprite, 1);
            obj->sprite->depth = 0;
            obj->shadow = NULL;

            play_script(marks->marks[row][col], gMissMarkPlaceScripts[row][col]);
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
    u16 found;
    struct MiniObj *child;

    sprite_load_tiles(4, SPRITE_NUMBER_LABEL, -1, 1);
    sprite_load_tile_map(4, SPRITE_NUMBER_LABEL, -1, 1);
    obj_palettes_load(4, SPRITE_CART_WATER, 0, 0, 0, &found, -1); /* the label has the same palettes */

    for (i = 0; i < 4; i++)
    {
        number->parts[i] =
            NEW(child = mini_obj_init(heap_new(sizeof(struct MiniObj), 0, gHeapTagNumberLabelPart, 0), 0));

        child->sprite = sprite_new(4, SPRITE_NUMBER_LABEL, 0, -1, -1, -1, -1);
        sprite_set_anim(child->sprite, 0, -1, NULL, 0);
        sprite_turn_on(child->sprite);
        sprite_set_priorities(child->sprite, 1);
        child->sprite->depth = 0;
        child->shadow = NULL;

        play_script(number->parts[i], gNumberLabelPlaceScripts[i]);
    }

    sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL, 0);
    number_label_update(number);
    return number;
}

/* mini_obj_set_pos, inline */
static inline void set_pos(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    obj->pos.x = x;
    obj->pos.y = y;
    obj->pos.z = z;
}

/* The parts start one after the other. The word for the record needs more room than the one for the score. */
void number_label_show(struct NumberLabel *number, u8 isRecord)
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

    if (isRecord)
    {
        sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelOtherTextRecords[gSys.lang], 0,
                        NULL, 0);
        set_pos(number->parts[NUMBER_LABEL_TEXT], PIXELS(60), -PIXELS(16), 0);
    }
    else
    {
        sprite_set_anim(number->parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL,
                        0);
    }
}

/* ==========================================================================
 * Scrolling, and the flags of the games
 * ========================================================================== */

bool scroller_step(struct Scroller *obj)
{
    switch (obj->state)
    {
    case SCROLL_IDLE:
        return true;

    case SCROLL_EASED:
        if (++obj->time > obj->length)
        {
            obj->state = SCROLL_IDLE;
            return true;
        }

        obj->x = tween_ease(obj->startX, obj->targetX, obj->length, obj->time);
        obj->y = tween_ease(obj->startY, obj->targetY, obj->length, obj->time);
        break;

    case SCROLL_LINEAR:
        if (++obj->time > obj->length)
        {
            obj->state = SCROLL_IDLE;
            return true;
        }

        obj->x = tween_lerp(obj->startX, obj->targetX, obj->length, obj->time);
        obj->y = tween_lerp(obj->startY, obj->targetY, obj->length, obj->time);
        break;
    }

    obj->pixelX = obj->x >> 8;
    obj->pixelY = obj->y >> 8;
    return false;
}

u32 *game_flag_word(u16 flagId)
{
    return &gGameVars->flags[flagId >> 5];
}

bool game_flag_get(u16 flagId)
{
    u32 bit = flagId & 0x1F;

    return (gGameVars->flags[flagId >> 5] >> bit) & 1;
}

void game_flag_set(u16 flag, u8 value)
{
    u32 *word = &gGameVars->flags[flag >> 5];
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

bool scroller_is_idle(struct Scroller *obj)
{
    bool idle = false;

    if (obj->state == SCROLL_IDLE)
        idle = true;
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
        obj->length = 1;

    obj->time = 0;
    obj->state = SCROLL_LINEAR;
}

void scroller_scroll_to(struct Scroller *obj, u32 x, u32 y, u32 frames, u32 linear)
{
    obj->startX = obj->x;
    obj->startY = obj->y;
    obj->targetX = x;
    obj->targetY = y;
    obj->length = frames;
    obj->time = 0;

    if (!linear)
        obj->state = SCROLL_EASED;
    else
        obj->state = SCROLL_LINEAR;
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
        heap_delete(mem);
}

struct Scroller *scroller_init(struct Scroller *obj, u16 layers)
{
    obj->layers = layers;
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

/* ==========================================================================
 * The timer
 * ========================================================================== */

bool timer_is_done(struct Timer *timer)
{
    bool result = false;

    if (timer->counter >= timer->limit)
        result = true;
    return result;
}

/* Counts the timer up by one frame toward its limit. Returns 1 once the counter has reached the
 * limit (this tick or earlier), else 0. */
bool timer_tick(struct Timer *timer)
{
    u16 counter = timer->counter;
    u16 limit = timer->limit;

    if (counter >= limit)
        return true;

    timer->counter = counter + 1;
    if (timer->counter >= limit)
        return true;
    return false;
}

/* Sets the timer to count up to limit frames (at least one) and restarts the counter at 0. */
void timer_set(struct Timer *timer, u16 frames)
{
    timer->limit = frames;
    if (frames == 0)
        timer->limit = 1;
    timer->counter = 0;
}

void timer_destroy(void *block, u32 flags)
{
    if (flags & 1)
        heap_delete(block);
}

/* Sets the timer to count 16 frames and clears its counter. Used by objects that start a default wait. */
void timer_init_default(struct Timer *timer)
{
    timer->limit = 16;
    timer->counter = 0;
}

/* ==========================================================================
 * Numbers, misses and the banner
 * ========================================================================== */

/* Whether an object's script has ended (or it has none). */
static inline bool obj_script_done(struct MiniObj *obj)
{
    u32 state;
    bool done;

    if (obj->script == NULL || (state = obj->state, done = false, state == MINI_OBJ_STOPPED))
        done = true;
    return done;
}

bool number_label_is_done(struct NumberLabel *number)
{
    s32 i;

    for (i = 0; i < 3; i++)
    {
        if (!obj_script_done(number->parts[i]))
            return false;
    }

    if (obj_script_done(number->parts[NUMBER_LABEL_TEXT]))
        return true;
    return false;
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
    s32 digit = DIV(MOD(value, 1000), 100);

    sprite_set_anim(number->parts[2]->sprite, digit, 0, NULL, 0);
    digit = DIV(MOD(value, 100), 10);
    sprite_set_anim(number->parts[1]->sprite, digit, 0, NULL, 0);
    digit = MOD(value, 10);
    sprite_set_anim(number->parts[0]->sprite, digit, 0, NULL, 0);
}

void number_label_hide(struct NumberLabel *number)
{
    s32 i;

    for (i = 0; i < 4; i++)
    {
        const s16 *script = gNumberLabelHideScript;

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
        heap_delete(number);
}

bool miss_marks_are_done(struct MissMarks *obj)
{
    s32 group, slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            if (!obj_script_done(obj->marks[group][slot]))
                return false;
        }
    }

    return true;
}

void miss_marks_hide(struct MissMarks *obj)
{
    s32 group;
    s32 slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
            play_script(obj->marks[group][slot], gMissMarkTakeScript);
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
        heap_delete(obj);
}

bool banner_is_done(struct Banner *banner)
{
    bool empty = false;

    if (banner->active == 0)
        empty = true;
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
        heap_delete(banner);
}

/* ==========================================================================
 * Objects of the minigames and their lists
 * ========================================================================== */

void mini_obj_list_place_sprites(struct MiniObjList *list, u32 camX, u32 camY)
{
    struct MiniObj *node;

    for (node = list->head; node != NULL; node = node->next)
        mini_obj_place_sprites(node, camX, camY);
}

void mini_obj_list_destroy(struct MiniObjList *list, u32 flags)
{
    list->vtable = gMiniObjListBaseClass;
    mini_obj_list_clear(list);
    if ((flags & 1) != 0)
        heap_delete(list);
}

struct MiniObjList *mini_obj_list_init(struct MiniObjList *list)
{
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
    list->vtable = gMiniObjListClass;

    return list;
}

void mini_obj_set_move(struct MiniObj *obj, u32 x, u32 y, u32 z, BoolSlotArg eased)
{
    u32 isEased = eased.value;

    obj->jumpFlags &= ~(MINI_OBJ_MOVE_EASED | MINI_OBJ_JUMP_ACTIVE);
    vec_copy(&obj->start, &obj->pos);
    vec_set(&obj->target, x, y, z);

    if (isEased)
        obj->jumpFlags |= MINI_OBJ_MOVE_EASED;
}

void mini_obj_set_state(struct MiniObj *obj, u32 state, u32 frames)
{
    obj->time = 0;
    obj->duration = frames;
    obj->script = gMiniObjEndScript;
    obj->scriptPos = 0;

    obj->state = state;
}

void mini_obj_jump_to(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 height, u32 frames, BoolArg eased,
                      BoolArg oneWay)
{
    u8 isEased = eased.value;
    u32 isOneWay = oneWay.value;

    mini_obj_set_move(obj, x, y, z, isEased);
    mini_obj_start_jump(obj, height, frames, isOneWay);
    mini_obj_set_state(obj, MINI_OBJ_JUMP_AND_MOVE, frames);
}

void mini_obj_move_to(struct MiniObj *obj, u32 x, u32 y, u32 z, u32 frames, BoolSlotArg eased)
{
    u8 isEased = eased.value;

    mini_obj_set_move(obj, x, y, z, isEased);
    mini_obj_set_state(obj, MINI_OBJ_MOVE, frames);
}

void mini_obj_jump(struct MiniObj *obj, u32 height, u32 frames, u8 oneWay)
{
    mini_obj_start_jump(obj, height, frames, oneWay);
    mini_obj_set_state(obj, MINI_OBJ_JUMP, frames);
}

void mini_obj_wait(struct MiniObj *obj, u32 frames)
{
    mini_obj_set_state(obj, MINI_OBJ_WAIT, frames);
}

void mini_obj_set_script(struct MiniObj *obj, const void *script)
{
    obj->script = script;
    obj->scriptPos = 0;
}

bool mini_obj_run_new_script(struct MiniObj *obj, const void *script)
{
    play_script(obj, script);
    return mini_obj_run_script(obj);
}

void mini_obj_start_script(struct MiniObj *obj, const void *script)
{
    play_script(obj, script);
}

bool mini_obj_is_done(struct MiniObj *obj)
{
    if (obj->script == NULL)
        return true;
    if (obj->state == MINI_OBJ_STOPPED)
        return true;
    return false;
}

void mini_obj_hide(struct MiniObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_off(obj->sprite);
    if (obj->shadow != NULL)
        sprite_turn_off(obj->shadow);
}

void mini_obj_show(struct MiniObj *obj)
{
    if (obj->sprite != NULL)
        sprite_turn_on(obj->sprite);
    if (obj->shadow != NULL)
        sprite_turn_on(obj->shadow);
}

void mini_obj_set_pos(struct MiniObj *obj, s32 x, s32 y, s32 z)
{
    set_pos(obj, x, y, z);
}

void mini_obj_keep_frame(struct MiniObj *obj)
{
    obj->prevFrame = obj->frame;
    obj->prevAnim = obj->anim;
}

void mini_obj_create_shadow(struct MiniObj *obj, u32 bank, u32 spriteIndex, u32 withSize, u32 recordId,
                            u32 prio)
{
    obj->shadow = sprite_new(bank, spriteIndex, withSize, -1, -1, -1, -1);
    sprite_set_anim(obj->shadow, recordId, -1, NULL, 0);
    sprite_turn_on(obj->shadow);
    obj->shadow->priority.prio0 = prio & 3;
    obj->shadow->depth = DEPTH_LAST;
}

void mini_obj_create_sprite(struct MiniObj *obj, u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    obj->sprite = sprite_new(bank, index, withSize, -1, -1, -1, -1);
    sprite_set_anim(obj->sprite, anim, -1, NULL, 0);
    sprite_turn_on(obj->sprite);
    sprite_set_priorities(obj->sprite, prio);
    obj->sprite->depth = 0;
    obj->shadow = NULL;
}

void mini_obj_set_records(struct MiniObj *obj, const u8 *records)
{
    obj->records = records;
}

void mini_obj_destroy(struct MiniObj *obj, u32 flags)
{
    obj->vtable = gMiniObjClass;
    if (obj->sprite != NULL)
        sprite_delete(obj->sprite);
    if (obj->shadow != NULL)
        sprite_delete(obj->shadow);

    obj->vtable = gMiniObjBaseClass;
    if ((flags & 1) != 0)
        heap_delete(obj);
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
            count++;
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
            return;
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
        heap_delete(list);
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
        heap_delete(obj);
}

void mini_obj_base_init(struct MiniObj *obj, u32 value)
{
    obj->vtable = gMiniObjBaseClass;
    obj->next = NULL;
    obj->prev = NULL;
    obj->kind = value;
}

/* ==========================================================================
 * Palettes and VRAM
 * ========================================================================== */

/* Fills the whole BG and OBJ palettes (256 colours each) with one colour, using CpuFastSet. */
void palette_fill(u16 color)
{
    u32 value = color | (color << 16);

    cpu_fast_set(&value, (void *)BG_PLTT, CPU_SET_SRC_FIXED | BG_PLTT_SIZE / 4);
    value = color | (color << 16);
    cpu_fast_set(&value, (void *)OBJ_PLTT, CPU_SET_SRC_FIXED | BG_PLTT_SIZE / 4);
}

/* Copies packed graphics from src to dst: the size is read from the packed header, the data is decompressed
 * into a temporary buffer (gRamDecompressRoutine is the RAM copy of the decompressor), then copied to VRAM
 * and the buffer is freed. */
void vram_load_packed(const u8 *src, void *dst)
{
    u32 len = read_packed_length(src);
    void *buf = heap_alloc_block(1, len, gPackedGfxBufferTag);

    gRamDecompressRoutine(src, buf);
    dma_copy_or_queue(buf, dst, len, 16, DMA_AT_ONCE);
    heap_free(buf);
}
