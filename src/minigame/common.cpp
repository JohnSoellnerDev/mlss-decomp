/* What the minigames share: objects that a script moves about (class MiniObj) and lists of them, the banner,
 * the miss marks, a number with a label, the scroller, timers and flags, interpolation and small vectors. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/vec3_lerp.h"
#include "minigame/common.h"
#include "struct/cart_obj.h"
#include "struct/game_vars.h"
#include "struct/mini_obj.h"
#include "struct/rope_jump.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/unpack.h"

#define SPRITE_NUMBER_LABEL 0x500B

/* MiniObj.anim while jumping */
#define MINI_OBJ_ANIM_JUMP_UP 2

#define MINI_OBJ_ANIM_JUMP_DOWN 3

const s16 gMiniObjEndScript[] = {
#include "data/minigame/common/gMiniObjEndScript.inc"
};

const u8 gMiniObjDefaultFrames[] = {
#include "data/minigame/common/gMiniObjDefaultFrames.inc"
};

const s16 gBannerLevelNameScript[] = {
#include "data/minigame/common/gBannerLevelNameScript.inc"
};

const s16 gBannerClearScript[] = {
#include "data/minigame/common/gBannerClearScript.inc"
};

const s16 gBannerLevelNumberScript[] = {
#include "data/minigame/common/gBannerLevelNumberScript.inc"
};

const s16 gBannerLevelNameRecords[] = {
#include "data/minigame/common/gBannerLevelNameRecords.inc"
};

const s16 gBannerClearRecords[] = {
#include "data/minigame/common/gBannerClearRecords.inc"
};

const s16 gBannerLevelNumberRecords[] = {
#include "data/minigame/common/gBannerLevelNumberRecords.inc"
};

const s16 gObjGroup5001ClassRecs[] = {
#include "data/minigame/common/gObjGroup5001ClassRecs.inc"
};

#include "data/minigame/common/gMissMarkShowScript_refs.inc"

const s16 gMissMarkShowScript[] = {
#include "data/minigame/common/gMissMarkShowScript.inc"
};

const s16 gMissMarkTakeScript[] = {
#include "data/minigame/common/gMissMarkTakeScript.inc"
};

const s16 gNumberLabelTextRecords[] = {
#include "data/minigame/common/gNumberLabelTextRecords.inc"
};

const s16 gNumberLabelOtherTextRecords[] = {
#include "data/minigame/common/gNumberLabelOtherTextRecords.inc"
};

#include "data/minigame/common/gNumberLabelShowScript_refs.inc"

const s16 gNumberLabelShowScript[] = {
#include "data/minigame/common/gNumberLabelShowScript.inc"
};

const s16 gNumberLabelHideScript[] = {
#include "data/minigame/common/gNumberLabelHideScript.inc"
};

const s16 *gMissMarkPlaceScripts[2][3] = {
#include "data/minigame/common/gMissMarkPlaceScripts.inc"
};

static u32 gLerpRandSeed;
static s16 gScriptGates;

const s16 *gNumberLabelFlashScripts[] = {
#include "data/minigame/common/gNumberLabelFlashScripts.inc"
};

const s16 *gNumberLabelPlaceScripts[4] = {
#include "data/minigame/common/gNumberLabelPlaceScripts.inc"
};

/* ==========================================================================
 * Small helpers: vectors, random numbers and VRAM
 * ========================================================================== */

void vec3_set(Vec3 *dst, s32 x, s32 y, s32 z)
{
    dst->x = x;
    dst->y = y;
    dst->z = z;
}

void vec3_copy(Vec3 *dst, const Vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* dst = a + b */
void vec3_add_to(Vec3 *dst, Vec3 *a, Vec3 *b)
{
    dst->x = a->x + b->x;
    dst->y = a->y + b->y;
    dst->z = a->z + b->z;
}

void vec3_add(Vec3 *dst, Vec3 *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* dst = a - b */
void vec3_sub_to(Vec3 *dst, Vec3 *a, Vec3 *b)
{
    dst->x = a->x - b->x;
    dst->y = a->y - b->y;
    dst->z = a->z - b->z;
}

void vec3_sub(Vec3 *dst, Vec3 *src)
{
    dst->x -= src->x;
    dst->y -= src->y;
    dst->z -= src->z;
}

/* A random number from lo to hi, both included */
u32 rand_between(u32 lo, u32 hi)
{
    gLerpRandSeed = gLerpRandSeed * 0x41C64E6D + 12345;
    return MOD((gLerpRandSeed & 0x7FFFFFFF) >> 16, hi + 1 - lo) + lo;
}

/* The same, slow at both ends (3t^2 - 2t^3) */
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step)
{
    if (steps <= 0)
        steps = 1;
    if (step < 0)
        step = 0;
    if (step > steps)
        step = steps;

    s32 first = DIV(DIV((-3 * start + 3 * end) * step, steps) * step, steps);
    s32 second = DIV(DIV(DIV((2 * start - 2 * end) * step, steps) * step, steps) * step, steps);
    return second + first + start;
}

/* The value between from and to after `step` of `steps` steps. steps is at least 1, and step is kept within
 * 0..steps. */
s32 lerp_step(s32 from, s32 to, s32 steps, s32 step)
{
    if (steps <= 0)
        steps = 1;
    if (step < 0)
        step = 0;
    if (step > steps)
        step = steps;
    return from + DIV((to - from) * step, steps);
}

/* Copies packed graphics from src to dst: the size is read from the packed header, the data is decompressed
 * into a temporary buffer (gRamDecompressRoutine is the RAM copy of the decompressor), then copied to VRAM
 * and the buffer is freed. */
void vram_load_packed(const u8 *src, void *dst)
{
    u32 len = read_packed_length(src);
    void *buf = heap_alloc_block(1, len, "WORK");

    gRamDecompressRoutine(src, buf);
    dma_copy_or_queue(buf, dst, len, 16, DMA_AT_ONCE);
    heap_free(buf);
}

/* Fills the whole BG and OBJ palettes (256 colours each) with one colour. */
void palette_fill(u16 color)
{
    CpuFastFill(color | (color << 16), BG_PLTT, BG_PLTT_SIZE);
    CpuFastFill(color | (color << 16), OBJ_PLTT, BG_PLTT_SIZE);
}

/* ==========================================================================
 * Lists of mini objects
 * ========================================================================== */

MiniObjBase::MiniObjBase(u32 value)
{
    next = NULL;
    prev = NULL;
    kind = value;
}

MiniObjBase::~MiniObjBase() {}

MiniObjListBase::MiniObjListBase()
{
    tail = NULL;
    head = NULL;
    count = 0;
}

MiniObjListBase::~MiniObjListBase()
{
    clear();
}

void MiniObjListBase::append(MiniObj *obj)
{
    for (MiniObj *cur = head; cur != NULL; cur = cur->next)
    {
        if (cur == obj)
            return;
    }

    if (head == NULL)
    {
        obj->next = NULL;
        obj->prev = NULL;
        tail = obj;
        head = obj;
    }
    else
    {
        tail->next = obj;
        obj->prev = tail;
        obj->next = NULL;
        tail = obj;
    }

    count++;
}

/* Takes a node out of the list, whether it is the first, the last or one in the middle. */
void MiniObjListBase::unlink(MiniObj *node)
{
    /* a node with a node before it: the neighbours are joined */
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
            tail = node->prev;
        }
    }
    else if (node->next != NULL)
    {
        /* the first node, with a second one: the second becomes the head */
        node->next->prev = NULL;
        head = node->next;
    }
    else
    {
        tail = NULL;
        head = NULL;
    }

    /* one node less in the list */
    count--;
}

void MiniObjListBase::remove(MiniObj *node)
{
    unlink(node);
    delete node;
}

void MiniObjListBase::clear()
{
    while (head != NULL)
        remove(head);
}

s32 MiniObjList::count_kind(u32 kind)
{
    MiniObj *node = head;
    u32 count = 0;

    while (node != NULL)
    {
        if (node->kind == kind)
            count++;

        node = node->next;
    }

    return count;
}

/* ==========================================================================
 * Script gates and the basics of a mini object
 * ========================================================================== */

void script_gates_open_all(void)
{
    gScriptGates = 0;
}

u8 script_gate_is_closed(u16 mask)
{
    u32 bits = gScriptGates & mask;

    return (-bits | bits) >> 31;
}

MiniObj::~MiniObj()
{
    if (sprite != NULL)
        sprite_delete(sprite);
    if (shadow != NULL)
        sprite_delete(shadow);
}

void MiniObj::set_records(const u8 *records)
{
    this->records = records;
}

void MiniObj::create_sprite(u32 bank, u32 index, u32 withSize, u32 anim, u32 prio)
{
    sprite = sprite_new(bank, index, withSize, -1, -1, -1, -1);
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_turn_on(sprite);
    sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = prio;
    sprite->depth = 0;
    shadow = NULL;
}

void MiniObj::create_shadow(u32 bank, u32 spriteIndex, u32 withSize, u32 recordId, u32 prio)
{
    shadow = sprite_new(bank, spriteIndex, withSize, -1, -1, -1, -1);
    sprite_set_anim(shadow, recordId, -1, NULL, 0);
    sprite_turn_on(shadow);
    shadow->prio0 = prio;
    shadow->depth = DEPTH_LAST;
}

void MiniObj::keep_frame()
{
    prevFrame = frame;
    prevAnim = anim;
}

void MiniObj::set_pos(s32 x, s32 y, s32 z)
{
    pos.x = x;
    pos.y = y;
    pos.z = z;
}

void MiniObj::show()
{
    if (sprite != NULL)
        sprite_turn_on(sprite);
    if (shadow != NULL)
        sprite_turn_on(shadow);
}

void MiniObj::hide()
{
    if (sprite != NULL)
        sprite_turn_off(sprite);
    if (shadow != NULL)
        sprite_turn_off(shadow);
}

bool MiniObj::is_done()
{
    if (script == NULL)
        return true;
    if (state == MINI_OBJ_STOPPED)
        return true;

    return false;
}

/* Lets an object play a script from its start. */
void MiniObj::start_script(const s16 *script)
{
    this->script = script;
    scriptPos = 0;
    state = MINI_OBJ_NEXT_COMMAND;
}

bool MiniObj::run_new_script(const s16 *script)
{
    start_script(script);
    return run_script();
}

void MiniObj::set_script(const s16 *script)
{
    this->script = script;
    scriptPos = 0;
}

/* ==========================================================================
 * A mini object: its sprites, shadow and frame
 * ========================================================================== */

/* Makes a mini object with no sprite, at the origin, and with no script. */
MiniObj::MiniObj(u32 kind) : MiniObjBase(kind)
{
    state = 1;
    shadow = NULL;
    sprite = NULL;

    vec3_set(&pos, 0, 0, 0);
    vec3_set(&target, 0, 0, 0);
    vec3_set(&start, 0, 0, 0);
    jumpY = 0;
    set_script(NULL);

    angle = 0;
    time = 0;
    duration = 0;
    depth = 0;

    /* the frame and the animation are remembered, to see when they change */
    prevFrame = 0;
    frame = 0;
    prevAnim = 0;
    anim = 0;

    jumpFlags = 0;
    jumpCurve = 0;
    jumpPeak = 0;
    records = NULL;

    /* frames start with the default table */
    frames = gMiniObjDefaultFrames;
}

void MiniObj::place_sprites(u32 camX, u32 camY)
{
    if (sprite != NULL)
    {
        if (shadow != NULL)
        {
            sprite->x = shadow->x = (pos.x >> 8) - camX;
            sprite->y = shadow->y = ((pos.y + pos.z) >> 8) - camY;
            sprite->y += jumpY >> 8;
        }
        else
        {
            sprite->x = (pos.x >> 8) - camX;
            sprite->y = (get_screen_y() >> 8) - camY;
        }

        if (sprite->y > 208)
            sprite->x = 376;

        sprite->depth = depth - ((get_z() >> 8) - 1024);
    }
}

/* The higher the object, the smaller its shadow; on the ground there is none. */
void MiniObj::update_shadow()
{
    if (jumpY < -20 * ONE_PIXEL)
    {
        if (shadow->anim != 2)
            sprite_set_anim(shadow, 2, 0, NULL, 0);

        sprite_turn_on(shadow);
    }
    else if (jumpY < -10 * ONE_PIXEL)
    {
        if (shadow->anim != 1)
            sprite_set_anim(shadow, 1, 0, NULL, 0);

        sprite_turn_on(shadow);
    }
    else if (jumpY < 0)
    {
        if (shadow->anim != 0)
            sprite_set_anim(shadow, 0, 0, NULL, 0);

        sprite_turn_on(shadow);
    }
    else
    {
        sprite_turn_off(shadow);
    }
}

/* Turns the frame and the animation of the object into the sprite's animation, and updates its shadow. */
void MiniObj::update_frame()
{
    const u8 *recordTable = records;

    if (recordTable != NULL)
    {
        const u8 *frames = this->frames;

        /* only when the animation or the frame has changed */
        if (frames != NULL && (anim != prevAnim || frame != prevFrame))
        {
            s32 mode = anim;

            /* animation modes 0 to 3 and 5 pick a record of the sprite */
            if (mode >= 0 && (mode <= 3 || mode == 5))
            {
                /* the low 7 bits are the frame's record, the top bit mirrors the sprite */
                u32 record = 0x7F & frames[frame];
                u32 mirror = frames[frame] >> 7;

                sprite_set_anim(sprite, record + recordTable[mode], 0, NULL, 0);
                sprite->flipX = mirror;

                /* standing still holds the last frame of the animation */
                if (anim == 0)
                    sprite->hold = 1;
            }
        }
    }

    /* the shadow follows the object */
    if (shadow != NULL)
        update_shadow();
}

/* ==========================================================================
 * The script of a mini object
 * ========================================================================== */

/* Runs the script until the object has to wait. Returns 1 once the script is over. */
bool MiniObj::run_script()
{
    if (script == NULL)
        return true;

    for (;;)
    {
        s32 cos;
        s32 sin;
        s32 angle;
        s32 closedGates;
        s16 cmd;

        switch (state)
        {
        case MINI_OBJ_NEXT_COMMAND:
            /* the next command is read; it takes no time */
            time = 0;

            cmd = script[scriptPos++];
            switch (cmd)
            {
            case MINI_OBJ_CMD_END:
                /* the script is over: the object stands still */
                anim = 0;
                state = MINI_OBJ_STOPPED;
                break;

            case MINI_OBJ_CMD_SET_POS:
                /* the object jumps to a position at once, given in whole pixels */
                anim = 0;
                vec3_set(&pos, script[scriptPos] * 256, script[scriptPos + 1] * 256,
                         script[scriptPos + 2] * 256);
                scriptPos += 3;
                break;

            case MINI_OBJ_CMD_SET_FRAME:
                frame = script[scriptPos++];
                break;

            case MINI_OBJ_CMD_JUMP:
            case MINI_OBJ_CMD_JUMP_ONE_WAY:
                /* a jump with the height and the time from the script */
                start_jump(script[scriptPos], script[scriptPos + 1], cmd == MINI_OBJ_CMD_JUMP_ONE_WAY);
                scriptPos += 2;
                state = MINI_OBJ_JUMP;
                break;

            case MINI_OBJ_CMD_MOVE:
            case MINI_OBJ_CMD_MOVE_EASED:
            case MINI_OBJ_CMD_MOVE_BY:
                /* a move to a place over some frames, straight or eased */
                anim = 1;

                /* a move by an offset from where the object is */
                if (cmd == MINI_OBJ_CMD_MOVE_BY)
                {
                    set_move(pos.x + script[scriptPos] * ONE_PIXEL, pos.y + script[scriptPos + 1] * ONE_PIXEL,
                             pos.z + script[scriptPos + 2] * ONE_PIXEL, true);
                }
                else
                {
                    s32 x = script[scriptPos] * ONE_PIXEL;
                    s32 y = script[scriptPos + 1] * ONE_PIXEL;
                    s32 z = script[scriptPos + 2] * ONE_PIXEL;
                    u8 eased = cmd == MINI_OBJ_CMD_MOVE_EASED;

                    set_move(x, y, z, eased);
                }

                duration = script[scriptPos + 3];
                scriptPos += 4;
                state = MINI_OBJ_MOVE;
                break;

            case MINI_OBJ_CMD_MOVE_X:
                anim = 1;

                /* a move along x only, eased */
                set_move(script[scriptPos] * ONE_PIXEL, pos.y, pos.z, true);
                duration = script[scriptPos + 1];
                scriptPos += 2;
                state = MINI_OBJ_MOVE;
                break;

            case MINI_OBJ_CMD_JUMP_TO:
            case MINI_OBJ_CMD_JUMP_TO_ONE_WAY:
                /* a jump towards a place on the ground: the move and the jump go together */
                set_move(script[scriptPos] * ONE_PIXEL, pos.y, script[scriptPos + 1] * ONE_PIXEL, false);
                start_jump(script[scriptPos + 2], script[scriptPos + 3], cmd == MINI_OBJ_CMD_JUMP_TO_ONE_WAY);
                scriptPos += 4;
                state = MINI_OBJ_JUMP_AND_MOVE;
                break;

            case MINI_OBJ_CMD_CIRCLE:
            {
                u16 i = scriptPos;
                const s16 *args = script;

                /* the centre of the circle is given in pixels, and the object starts at its place */
                vec3_set(&target, args[i] * 256, 0, args[i + 1] * 256);
                Vec3 *d = &start;
                Vec3 *a = &pos;
                Vec3 *b = &target;
                vec3_sub_to(d, a, b);
                this->angle = args[scriptPos + 2];
            }

                /* the object goes round the centre for this many frames */
                duration = script[scriptPos + 3];
                scriptPos += 4;
                state = MINI_OBJ_CIRCLE;
                break;

            case MINI_OBJ_CMD_WAIT:
                /* the object waits for this many frames */
                duration = script[scriptPos++];
                state = MINI_OBJ_WAIT;
                break;

            case MINI_OBJ_CMD_RESTART:
                /* the script starts again from its first command */
                scriptPos = 0;
                break;

            case MINI_OBJ_CMD_WAIT_GATE:
                /* the object waits while one of the gates given is closed */
                duration = script[scriptPos++];
                state = MINI_OBJ_WAIT_GATE;
                break;

            case MINI_OBJ_CMD_CLOSE_GATE:
                /* closes the gates given */
                gScriptGates |= script[scriptPos++];
                break;

            case MINI_OBJ_CMD_OPEN_GATE:
                /* opens the gates given */
                gScriptGates &= ~script[scriptPos++];
                break;

            case MINI_OBJ_CMD_SET_SPRITE:
                /* the object gets another sprite and its animation */
                sprite_change(sprite, script[scriptPos], script[scriptPos + 1], script[scriptPos + 2], -1, -1,
                              -1, -1);
                sprite_set_anim(sprite, script[scriptPos + 3], -1, NULL, 0);
                sprite_turn_on(sprite);
                scriptPos += 4;
                break;

            case MINI_OBJ_CMD_SET_RECORD:
                /* the object shows another animation frame and is shown */
                sprite_set_anim(sprite, script[scriptPos++], -1, NULL, 0);
                sprite_turn_on(sprite);
                break;

            case MINI_OBJ_CMD_SHOW:
                /* shows or hides the sprite */
                if (script[scriptPos++] != 0)
                    sprite_turn_on(sprite);
                else
                    sprite_turn_off(sprite);

                break;

            case MINI_OBJ_CMD_SET_ANIM_MODE:
                sprite->endMode = script[scriptPos++];
                break;

            case MINI_OBJ_CMD_PLAY_ANIM:
                /* the animation plays for this many frames, then holds its last frame */
                duration = script[scriptPos++];
                sprite->endMode = ANIM_HOLD_LAST;
                sprite->hold = 0;
                state = MINI_OBJ_ANIM_REPEAT;
                break;

            case MINI_OBJ_CMD_HOLD_ANIM:
                sprite->hold = script[scriptPos++];
                break;

            case MINI_OBJ_CMD_MIRROR:
                sprite->flipX = script[scriptPos++];
                break;

            case MINI_OBJ_CMD_PLAY_SOUND:
                play_sound(script[scriptPos++], -1);
                break;
            }

            continue;

        case MINI_OBJ_STOPPED:
            return true;

        case MINI_OBJ_JUMP:
            /* the jump is over: the next command is read */
            if (++time > duration)
            {
                anim = 0;
                jumpY = 0;
                state = MINI_OBJ_NEXT_COMMAND;
                if (jumpFlags & MINI_OBJ_JUMP_RISING)
                    pos.y += jumpPeak;

                continue;
            }

            jump_step();
            return false;

        case MINI_OBJ_MOVE:
        case MINI_OBJ_JUMP_AND_MOVE:
            /* the move is over: a jump that goes with it ends too */
            if (++time > duration)
            {
                anim = 0;
                jumpY = 0;
                state = MINI_OBJ_NEXT_COMMAND;

                if ((jumpFlags & (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE)) ==
                    (MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE))
                {
                    pos.y += jumpPeak;
                }

                continue;
            }

            /* the place is on the line from start to target, eased or straight */
            if (jumpFlags & MINI_OBJ_MOVE_EASED)
            {
                pos.x = smoothstep_lerp(start.x, target.x, duration, time);
                pos.y = smoothstep_lerp(start.y, target.y, duration, time);
                pos.z = smoothstep_lerp(start.z, target.z, duration, time);
            }
            else
            {
                pos.x = lerp_step(start.x, target.x, duration, time);
                pos.y = lerp_step(start.y, target.y, duration, time);
                pos.z = lerp_step(start.z, target.z, duration, time);
            }

            /* a jump on top of the move raises the object */
            if (jumpFlags & MINI_OBJ_JUMP_ACTIVE)
                jump_step();

            return false;

        case MINI_OBJ_CIRCLE:
            if (++time > duration)
            {
                state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }

            /* the angle of the circle grows smoothly over the frames */
            angle = smoothstep_lerp(0, this->angle, duration, time);
            sin = gSineTable[angle & 0xFF] / 64;
            cos = gCosineTable[angle & 0xFF] / 64;
            pos.x = (start.x * cos + start.z * sin) >> 8;
            pos.z = (-start.x * sin + start.z * cos) >> 8;
            vec3_add(&pos, &target);
            return false;

        case MINI_OBJ_WAIT:
            if (++time > duration)
            {
                state = MINI_OBJ_NEXT_COMMAND;
                continue;
            }

            return false;

        case MINI_OBJ_WAIT_GATE:
            /* while one of the gates is closed the object waits */
            closedGates = gScriptGates & duration;
            if (closedGates != 0)
                return false;

            state = closedGates;
            continue;

        case MINI_OBJ_ANIM_REPEAT:
            /* the animation plays again and again while its sprite is held, until the time is over */
            if (sprite->hold)
            {
                if (++time >= duration)
                {
                    state = MINI_OBJ_NEXT_COMMAND;
                    continue;
                }

                sprite_set_anim(sprite, sprite->anim, -1, NULL, 0);
                sprite_turn_on(sprite);
                sprite->endMode = ANIM_HOLD_LAST;
            }

            return false;

        default:
            continue;
        }

        return false;
    }
}

/* ==========================================================================
 * Jumps, moves and waits of a mini object
 * ========================================================================== */

/* A jump of `height` pixels, negative is up. oneWay makes it half an arc: a rise that stays up, or a drop. */
void MiniObj::start_jump(s32 height, s32 length, u8 oneWay)
{
    duration = length;

    if (oneWay)
    {
        jumpCurve = DIV((duration * duration) << 8, height);

        /* negative height: the jump goes up, with the rising animation */
        if (height < 0)
        {
            jumpPeak = height * ONE_PIXEL;
            anim = MINI_OBJ_ANIM_JUMP_UP;
            jumpFlags |= MINI_OBJ_JUMP_RISING;
        }
        else
        {
            jumpPeak = -height * ONE_PIXEL;
            pos.y -= jumpPeak;
            jumpY = jumpPeak;
            anim = MINI_OBJ_ANIM_JUMP_DOWN;
            jumpFlags &= ~MINI_OBJ_JUMP_RISING;
        }

        /* the flags: a one-way jump that is in the air */
        jumpFlags |= MINI_OBJ_JUMP_ONE_WAY | MINI_OBJ_JUMP_ACTIVE;
    }
    else
    {
        /* a full arc: the rise takes half of the length, the fall the other half */
        s32 half = length / 2;

        jumpCurve = DIV((half * half) << 8, height);
        jumpPeak = height * ONE_PIXEL;
        anim = MINI_OBJ_ANIM_JUMP_UP;
        jumpFlags |= MINI_OBJ_JUMP_RISING | MINI_OBJ_JUMP_ACTIVE;
        jumpFlags |= oneWay;
        jumpFlags &= ~MINI_OBJ_JUMP_ONE_WAY;
    }
}

/* jumpY = peak -/+ t^2 * 65536 / jumpCurve, t being the frames from the top of the arc. */
void MiniObj::jump_step()
{
    s32 fromTop;

    /* a one-way jump: it rises to its top, then it only drops */
    if (jumpFlags & MINI_OBJ_JUMP_ONE_WAY)
    {
        if (jumpFlags & MINI_OBJ_JUMP_RISING)
        {
            fromTop = time - duration;
        }
        else
        {
            fromTop = time;
            jumpY = jumpPeak + DIV((fromTop * fromTop) << 16, jumpCurve);
            return;
        }
    }
    else
    {
        s32 halfLength = duration / 2;

        /* past the top: the jump falls now, and the animation turns downwards */
        if (jumpFlags & MINI_OBJ_JUMP_RISING && halfLength < time)
        {
            jumpFlags &= ~MINI_OBJ_JUMP_RISING;
            anim = MINI_OBJ_ANIM_JUMP_DOWN;
        }

        fromTop = time - halfLength;
    }

    jumpY = jumpPeak - DIV((fromTop * fromTop) << 16, jumpCurve);
}

void MiniObj::wait(u32 frames)
{
    set_state(MINI_OBJ_WAIT, frames);
}

void MiniObj::jump(u32 height, u32 frames, u8 oneWay)
{
    start_jump(height, frames, oneWay);
    set_state(MINI_OBJ_JUMP, frames);
}

void MiniObj::move_to(u32 x, u32 y, u32 z, u32 frames, bool eased)
{
    set_move(x, y, z, eased);
    set_state(MINI_OBJ_MOVE, frames);
}

void MiniObj::jump_to(u32 x, u32 y, u32 z, u32 height, u32 frames, bool eased, bool oneWay)
{
    set_move(x, y, z, eased);
    start_jump(height, frames, oneWay);
    set_state(MINI_OBJ_JUMP_AND_MOVE, frames);
}

void MiniObj::set_state(u32 state, u32 frames)
{
    time = 0;
    duration = frames;
    set_script(gMiniObjEndScript);
    this->state = state;
}

void MiniObj::set_move(u32 x, u32 y, u32 z, bool eased)
{
    jumpFlags &= ~(MINI_OBJ_MOVE_EASED | MINI_OBJ_JUMP_ACTIVE);
    Vec3 *dst = &start;
    const Vec3 *src = &pos;
    vec3_copy(dst, src);
    vec3_set(&target, x, y, z);

    if (eased)
        jumpFlags |= MINI_OBJ_MOVE_EASED;
}

MiniObjList::MiniObjList() {}

MiniObjList::~MiniObjList() {}

void MiniObjList::place_sprites(u32 camX, u32 camY)
{
    for (MiniObj *node = head; node != NULL; node = node->next)
        node->place_sprites(camX, camY);
}

/* ==========================================================================
 * Banners: the level and clear banners
 * ========================================================================== */

Banner::Banner()
{
    u16 slot;

    active = false;
    sprite_load_tiles(4, SPRITE_CART_BANNERS, -1, 1);
    sprite_load_tile_map(4, SPRITE_CART_BANNERS, -1, 1);
    obj_palettes_load(4, SPRITE_CART_BANNERS, 0, 0, 0, &slot, -1);

    for (s32 i = 0; i < BANNER_PARTS; i++)
    {
        MiniObj *obj;

        obj = parts[i] = new (0, "K_ST", 0) MiniObj(0);
        obj->create_sprite(4, SPRITE_CART_BANNERS, 1, 0, 0);
        sprite_turn_off(parts[i]->sprite);
    }
}

Banner::~Banner()
{
    for (s32 i = 0; i < 3; i++)
    {
        delete parts[i];
    }
}

/* Level 0: the first part alone. */
void Banner::show_level(u32 level)
{
    active = 1;
    sprite_set_anim(parts[0]->sprite, gBannerLevelNameRecords[gSys.lang], 0, NULL, 0);
    parts[0]->start_script(gBannerLevelNameScript);

    if (level - 1 <= 3)
    {
        sprite_set_anim(parts[1]->sprite, gBannerLevelNumberRecords[gSys.lang], 0, NULL, 0);
        parts[1]->start_script(gBannerLevelNumberScript);
        sprite_set_anim(parts[2]->sprite, level + 68, 0, NULL, 0);
        parts[2]->start_script(gBannerLevelNumberScript);
    }
}

/* One frame of the banner: its three parts run their scripts until all of them are done. */
void Banner::update()
{
    s32 finishedCount;

    switch (active)
    {
    case 0:
        return;

    case 1:
        finishedCount = 0;

        /* each of the three parts */
        for (s32 i = 0; i < 3; i++)
        {
            u32 state;
            bool done;

            /* a part without a script, or one that has stopped, is done */
            if (parts[i]->script == NULL ||
                (state = parts[i]->state, done = false, state == MINI_OBJ_STOPPED))
                done = true;

            /* a done part is counted; the others run their scripts and are placed */
            if (done)
            {
                finishedCount++;
            }
            else
            {
                parts[i]->run_script();
                parts[i]->place_sprites(0, 0);
            }
        }

        /* all three are done: the banner is off */
        if (finishedCount == 3)
            active = 0;

        break;
    }
}

void Banner::show_clear()
{
    active = 1;
    sprite_set_anim(parts[0]->sprite, gBannerClearRecords[gSys.lang], 0, NULL, 0);
    parts[0]->start_script(gBannerClearScript);
}

bool Banner::is_done()
{
    bool empty = false;

    if (active == 0)
        empty = true;
    return empty;
}

/* ==========================================================================
 * Miss marks and number labels
 * ========================================================================== */

MissMarks::MissMarks()
{
    s32 row;
    s32 col;
    u16 slot;
    MiniObj *obj;

    sprite_load_tiles(4, SPRITE_BORDER_BRO, -1, 1);
    sprite_load_tile_map(4, SPRITE_BORDER_BRO, -1, 1);
    obj_palettes_load(4, SPRITE_BORDER_BRO, 0, 0, 0, &slot, -1);

    for (row = 0; row <= 1; row++)
    {
        for (col = 0; col < 3; col++)
        {
            obj = marks[row][col] = new (0, "K_LC", 0) MiniObj(0);
            obj->create_sprite(4, SPRITE_BORDER_BRO, 0, row + 16, 1);
            marks[row][col]->start_script(gMissMarkPlaceScripts[row][col]);
        }
    }

    update();
}

MissMarks::~MissMarks()
{
    for (s32 row = 0; row < 2; row++)
    {
        for (s32 col = 0; col < 3; col++)
        {
            delete marks[row][col];
        }
    }
}

void MissMarks::show()
{
    for (s32 row = 0; row < 2; row++)
    {
        for (s32 col = 0; col < 3; col++)
        {
            marks[row][col]->start_script(gMissMarkPlaceScripts[row][col]);
            marks[row][col]->run_script();
            marks[row][col]->start_script(gMissMarkShowScript);
        }
    }
}

void MissMarks::update()
{
    for (s32 row = 0; row < 2; row++)
    {
        for (s32 col = 0; col < 3; col++)
        {
            marks[row][col]->run_script();
            marks[row][col]->place_sprites(0, 0);
        }
    }
}

/* One mark less; slot counts from 1. */
void MissMarks::take(u32 group, u32 slot)
{
    marks[group][slot - 1]->start_script(gMissMarkTakeScript);
}

void MissMarks::hide()
{
    for (s32 group = 0; group < 2; group++)
    {
        for (s32 slot = 0; slot < 3; slot++)
            marks[group][slot]->start_script(gMissMarkTakeScript);
    }
}

bool MissMarks::are_done()
{
    s32 group, slot;

    for (group = 0; group < 2; group++)
    {
        for (slot = 0; slot < 3; slot++)
        {
            u32 state;
            bool done;

            if (marks[group][slot]->script == NULL ||
                (state = marks[group][slot]->state, done = false, state == MINI_OBJ_STOPPED))
                done = true;
            if (!done)
                return false;
        }
    }

    return true;
}

NumberLabel::NumberLabel()
{
    u16 found;

    sprite_load_tiles(4, SPRITE_NUMBER_LABEL, -1, 1);
    sprite_load_tile_map(4, SPRITE_NUMBER_LABEL, -1, 1);
    obj_palettes_load(4, SPRITE_CART_WATER, 0, 0, 0, &found, -1); /* the label has the same palettes */

    for (s32 i = 0; i < 4; i++)
    {
        MiniObj *child;

        child = parts[i] = new (0, "K_SC", 0) MiniObj(0);
        child->create_sprite(4, SPRITE_NUMBER_LABEL, 0, 0, 1);
        parts[i]->start_script(gNumberLabelPlaceScripts[i]);
    }

    sprite_set_anim(parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL, 0);
    update();
}

NumberLabel::~NumberLabel()
{
    for (s32 i = 0; i < 4; i++)
    {
        delete parts[i];
    }
}

/* The parts start one after the other. The word for the record needs more room than the one for the score. */
void NumberLabel::show(u8 isRecord)
{
    for (s32 i = 0; i < 4; i++)
    {
        parts[i]->start_script(gNumberLabelPlaceScripts[i]);
        parts[i]->run_script();
        parts[i]->wait(i * 8);
        parts[i]->set_script(gNumberLabelShowScript);
    }

    if (isRecord)
    {
        sprite_set_anim(parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelOtherTextRecords[gSys.lang], 0, NULL,
                        0);
        parts[NUMBER_LABEL_TEXT]->set_pos(60 * ONE_PIXEL, -16 * ONE_PIXEL, 0);
    }
    else
    {
        sprite_set_anim(parts[NUMBER_LABEL_TEXT]->sprite, gNumberLabelTextRecords[gSys.lang], 0, NULL, 0);
    }
}

void NumberLabel::update()
{
    for (s32 i = 0; i < 4; i++)
    {
        parts[i]->run_script();
        parts[i]->place_sprites(0, 0);
    }
}

void NumberLabel::hide()
{
    for (s32 i = 0; i < 4; i++)
    {
        parts[i]->wait(i * 8);
        parts[i]->set_script(gNumberLabelHideScript);
    }
}

void NumberLabel::set_value(u32 value)
{
    s32 digit = DIV(MOD(value, 1000), 100);

    sprite_set_anim(parts[2]->sprite, digit, 0, NULL, 0);
    digit = DIV(MOD(value, 100), 10);
    sprite_set_anim(parts[1]->sprite, digit, 0, NULL, 0);
    digit = MOD(value, 10);
    sprite_set_anim(parts[0]->sprite, digit, 0, NULL, 0);
}

void NumberLabel::flash_text()
{
    parts[NUMBER_LABEL_TEXT]->start_script(gNumberLabelFlashScripts[gSys.lang]);
}

bool NumberLabel::is_done()
{
    for (s32 i = 0; i < 3; i++)
    {
        u32 state;
        bool done;

        if (parts[i]->script == NULL || (state = parts[i]->state, done = false, state == MINI_OBJ_STOPPED))
            done = true;
        if (!done)
            return false;
    }

    u32 state;
    bool done;
    if (parts[NUMBER_LABEL_TEXT]->script == NULL ||
        (state = parts[NUMBER_LABEL_TEXT]->state, done = false, state == MINI_OBJ_STOPPED))
        done = true;
    if (done)
        return true;

    return false;
}

/* ==========================================================================
 * Scrollers and timers
 * ========================================================================== */

/* One frame of the scroll: it moves on towards its target, and returns true when it has arrived. */
bool Scroller::step()
{
    switch (state)
    {
    /* when it is not moving, it is done */
    case SCROLL_IDLE:
        return true;

    case SCROLL_EASED:
        /* the scroll takes length frames, then it stops at the target */
        if (++time > length)
        {
            state = SCROLL_IDLE;
            return true;
        }

        /* an eased scroll starts and ends slowly */
        x = smoothstep_lerp(startX, targetX, length, time);
        y = smoothstep_lerp(startY, targetY, length, time);
        break;

    case SCROLL_LINEAR:
        if (++time > length)
        {
            state = SCROLL_IDLE;
            return true;
        }

        x = lerp_step(startX, targetX, length, time);
        y = lerp_step(startY, targetY, length, time);
        break;
    }

    /* the position is whole pixels for the picture */
    pixelX = x >> 8;
    pixelY = y >> 8;
    return false;
}

/* Sets the timer to count 16 frames and clears its counter. Used by objects that start a default wait. */
Timer::Timer()
{
    limit = 16;
    counter = 0;
}

Timer::~Timer() {}

/* Sets the timer to count up to limit frames (at least one) and restarts the counter at 0. */
void Timer::set(u16 frames)
{
    limit = frames;
    if (frames == 0)
        limit = 1;

    counter = 0;
}

/* Counts the timer up by one frame toward its limit. Returns 1 once the counter has reached the
 * limit (this tick or earlier), else 0. */
bool Timer::tick()
{
    u16 counter = this->counter;
    u16 limit = this->limit;

    if (counter >= limit)
        return true;

    this->counter = counter + 1;
    if (this->counter >= limit)
        return true;

    return false;
}

bool Timer::is_done()
{
    bool result = false;

    if (counter >= limit)
        result = true;
    return result;
}

Scroller::Scroller(u16 layers)
{
    this->layers = layers;
    state = SCROLL_IDLE;
    pixelY = 0;
    pixelX = 0;
    startY = 0;
    startX = 0;

    targetY = 0;
    targetX = 0;
    y = 0;
    x = 0;
    time = 0;
    length = 0;
}

Scroller::~Scroller() {}

void Scroller::set_pos(s32 x, s32 y)
{
    startX = x;
    targetX = x;
    this->x = x;
    startY = y;
    targetY = y;
    this->y = y;

    pixelX = x >> 8;
    pixelY = y >> 8;
    state = SCROLL_IDLE;
}

void Scroller::scroll_to(u32 x, u32 y, u32 frames, u32 linear)
{
    startX = this->x;
    startY = this->y;
    targetX = x;
    targetY = y;
    length = frames;
    time = 0;

    if (!linear)
        state = SCROLL_EASED;
    else
        state = SCROLL_LINEAR;
}

/* One pixel a frame. */
void Scroller::glide_to(s32 x, s32 y)
{
    startX = this->x;
    startY = this->y;
    targetX = x;
    targetY = y;
    s32 dx = (this->x - x) >> 8;
    s32 dy = (this->y - y) >> 8;
    length = gSqrt(dx * dx + dy * dy);
    if (length < 0)
        length = 1;

    time = 0;
    state = SCROLL_LINEAR;
}

bool Scroller::is_idle()
{
    bool idle = false;

    if (state == SCROLL_IDLE)
        idle = true;
    return idle;
}

void Scroller::apply()
{
    if (layers & 1)
    {
        REG_BUF_BG0HOFS = pixelX;
        REG_BUF_BG0VOFS = pixelY;
    }

    if (layers & 2)
    {
        REG_BUF_BG1HOFS = pixelX;
        REG_BUF_BG1VOFS = pixelY;
    }

    if (layers & 4)
    {
        REG_BUF_BG2HOFS = pixelX;
        REG_BUF_BG2VOFS = pixelY;
    }

    if (layers & 8)
    {
        REG_BUF_BG3HOFS = pixelX;
        REG_BUF_BG3VOFS = pixelY;
    }
}

/* ==========================================================================
 * Game flags
 * ========================================================================== */

void game_flag_set(u16 flag, u8 value)
{
    u32 *word = &gGameVars->flags[flag >> 5];
    u32 bit = flag & 0x1F;

    *word &= ~(1 << bit);
    *word |= (value & 1) << bit;
}

bool game_flag_get(u16 flagId)
{
    u32 bit = flagId & 0x1F;

    return (gGameVars->flags[flagId >> 5] >> bit) & 1;
}

u32 *game_flag_word(u16 flagId)
{
    return &gGameVars->flags[flagId >> 5];
}
