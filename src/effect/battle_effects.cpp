/* The effects of a battle: effect scripts (gEffectScriptTable), particles, a shape of light, and pictures on
 * BG2. */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_vram.h"
#include "effect/battle_effects.h"
#include "effect/line_window.h"
#include "effect/model_defs.h"
#include "effect/spin_mesh.h"
#include "gfx/archive.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/anim_set.h"
#include "struct/battle_work.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/point_model.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The script of a node effect (fx_particles_step): this header, then the parameters its spawn and
 * movement routines read. */
struct NodeEffectScript
{
    u16 kind;     /* bits 0-5: which routines (gParticleInitFns/gParticleStepFns), bits 6-7: projection */
    s16 picture;  /* gPictureOffsets entry of its tiles; its palette follows */
    u16 count;    /* points to spawn */
    s16 duration; /* frames to run, 0: until the points are gone */
    s16 params[1];
};

/* What follows the header of an effect in gEffectScriptTable */
enum FxKind
{
    FX_KIND_NOTHING = 0,
    FX_KIND_NOTHING_2 = 1,
    FX_KIND_SCRIPT = 2,     /* commands (enum FxOp) and waits */
    FX_KIND_SEQUENCE = 3,   /* effects one after the other at one place */
    FX_KIND_SPAWN_LIST = 4, /* effects with places and times */
    FX_KIND_SINGLE = 5,     /* one effect with its place */
    FX_KIND_SPRITE = 6,     /* a sprite that plays its animation once */
    FX_KIND_KEYFRAMES = 7,  /* moves, resizes and animates the owner */
    FX_KIND_ACTION = 8,     /* an action of the owner: sprite and action for Mario, then for Luigi */
    FX_KIND_PARTICLES = 9,
    FX_KIND_MOVE_MAP = 10, /* shakes the battle map */
    FX_KIND_TILES = 11     /* changes some tiles of the owner's sprite */
};

/* EffectTask.timer values below 0: what to wait for before the next command */
enum FxWait
{
    FX_WAIT_END = -1,          /* the script is over */
    FX_WAIT_OWNER_IDLE = -2,   /* until the owner has no state left to run */
    FX_WAIT_NOT_BUSY = -3,     /* until is_unpacking() is false */
    FX_WAIT_OWNER_LANDED = -4, /* until the owner is at its target height */
};

#define FX_ROUTINE 0xF000 /* + an index into gEffectRoutineTable: an effect that is a function */

/* Effect script commands; any other value spawns that effect at base + (x, y, h). */
enum FxOp
{
    FX_OP_OWNER_REMOVE = 0xFFFF, /* the owner's part leaves the battle */
    FX_OP_OWNER_HIDE = 0xFFFE,   /* the owner's sprite is hidden */
    FX_OP_DIM = 0xFFFD,          /* tile, value, frames */
    FX_OP_DIM_END = 0xFFFC,

    FX_OP_LIGHT_START = 0xFFFB,  /* colour */
    FX_OP_LIGHT_CIRCLE = 0xFFFA, /* x, y, h, radius */
    FX_OP_LIGHT_STOP = 0xFFF9,
    FX_OP_LIGHT_POINTS = 0xFFF8,   /* index into gLightShapePoints */
    FX_OP_LIGHT_SCALE = 0xFFF7,    /* x, y, z */
    FX_OP_LIGHT_ROTATE_X = 0xFFF6, /* angle */
    FX_OP_LIGHT_ROTATE_Y = 0xFFF5, /* angle */
    FX_OP_LIGHT_ROTATE_Z = 0xFFF4, /* angle */
    FX_OP_LIGHT_MOVE = 0xFFF3,     /* x, y, z */
    FX_OP_LIGHT_POLYGON = 0xFFF2,  /* x, y, h */

    FX_OP_PICTURE_SHOW = 0xFFF1, /* picture */
    FX_OP_PICTURE_REMOVE = 0xFFF0,
    FX_OP_PICTURE_SCROLL = 0xFFEF, /* x, y: speed */
    FX_OP_PICTURE_TILES = 0xFFEE,  /* a struct TileStrip */
    FX_OP_OWNER_TILES = 0xFFED,    /* a struct TileStrip */

    FX_OP_SOUND = 0xFFEC,              /* sound id */
    FX_OP_PALETTE_ANIM_START = 0xFFEB, /* animation */
    FX_OP_PALETTE_ANIM_STOP = 0xFFEA,  /* 1: the old colours come back */
    FX_OP_OWNER_ACTION = 0xFFE9,       /* arg, action */
};

struct TileStrip
{
    s16 count;
    s16 first;
    s16 second;
};

extern const s16 gFxKeyframes[];
extern void (*const gEffectRoutineTable[])(u32 x, u32 y, u32 z, u32 mirrored);
extern const s16 gEffectScriptTable[];
extern s32 (*gParticleInitFns[])(struct SpriteNode *node, s16 *data, struct EffectTask *task);
extern void (*gParticleStepFns[])(struct SpriteNode *node, s16 *data, struct EffectTask *task);

/* The two highest bits of NodeEffectScript.kind: how the particles are seen */
#define VIEW_FLAT 0

/* the farther the smaller; every other value: seen from PARTICLE_EYE_HEIGHT above as well */
#define VIEW_LEVEL 0x40

#define PARTICLE_EYE_HEIGHT (48 * ONE_PIXEL)
#define PARTICLE_FARTHEST   (1024 * ONE_PIXEL)

static void fx_dim_countdown(struct TaskNode *task);
static void actor_end_fx_action(struct Sprite *sprite, struct ActorPart *part);
static void fx_script_start(struct EffectTask *task);
static void fx_sequence_start(struct EffectTask *task);
static void fx_sequence_step(struct EffectTask *task);
static void fx_spawn_list_start(struct EffectTask *task);
static void fx_spawn_list_step(struct EffectTask *fx);
static void fx_keyframes_step(struct EffectTask *fx);
static void fx_sprite_start(struct EffectTask *task);
static void fx_sprite_step(struct EffectTask *task);
static void actor_apply_keyframes(struct Actor *obj, u32 offsetTrack, u32 sizeTrack);
static void fx_particles_start(struct EffectTask *task);
static void fx_particles_step(struct EffectTask *task);
static void light_shape_start(u16 color);
static void light_shape_stop(void);
static void light_shape_draw_circle(s32 x, s32 y, s32 z, u32 radius);
static void light_shape_scale(s32 scaleX, s32 scaleY, s32 scaleZ);
static void light_shape_rotate_x(s32 angle);
static void light_shape_rotate_y(s32 angle);
static void light_shape_rotate_z(s32 angle);
static void light_shape_draw_polygon(s32 x, s32 y, s32 z);
static void fx_picture_show(u32 index);
static void fx_picture_remove(void);
static void light_shape_first_vblank(void);
static void light_shape_vblank(u32 arg0, u32 arg1, u32 arg2, u32 arg3);
static void light_shape_load_points(s16 *stream);
static void light_shape_move(s32 dx, s32 dy, s32 dz);
static void fx_move_map_start(struct EffectTask *task);
static void fx_picture_load_map(struct TaskNode *task);
static void fx_picture_scroll(s32 x, s32 y);
static void fx_picture_scroll_step(struct TaskNode *task);
static void fx_picture_copy_tiles(struct TaskNode *task);
static void sprite_copy_tile_strip(struct Sprite *obj, struct TileStrip *strip);

/* Starts a point model: `step` draws it at (x, y, z) each frame for `frames` frames, as `count` sprites of
 * spriteId. Its data starts with the state, `stateWords` words. Behind it come the points: `count` of them on
 * a unit circle, unless noPoints is set (then they are part of the state). */
void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(struct PointModel *), u32 spriteId,
                       u32 anim, u32 noPoints, u32 count, u32 mirrored, u32 flipX, const u32 *state,
                       u32 stateWords)
{
    struct PointModel *model;
    struct Sprite *sprite;
    u32 *out;
    u32 total;
    u32 *p;
    u32 *q;
    s32 angle;
    s32 value;

    model = (struct PointModel *)model_task_add(step);
    model->x = x;
    model->y = y;
    model->z = z;
    model->timer = frames;
    model->mirrored = mirrored;

    sprite = sprite_create(spriteId, anim, 2, 1);
    sprite->flipX = flipX;
    model->sprite = sprite;
    total = count;

    out = heap_alloc_block(1, (count * 3 + stateWords) << 2, "yBEE");
    model->data = out;

    while (stateWords-- != 0)
        *out++ = *state++;

    if (!noPoints)
    {
        while (count-- != 0)
        {
            *(q = out++) = gCosineTable[DIV(count << 8, total) & 0xFF] / 64;
            *(q = out++) = 0;
            angle = DIV(count << 8, total);
            p = out;
            value = gSineTable[angle & 0xFF];
            out = p + 1;

            if (value < 0)
                value += 63;
            *p = value >> 6;
        }
    }
}

/* Starts the effect `type` at (x, y, h) for `owner`, which may be NULL. Types of 0xFFE9 and up are single
 * commands (enum FxOp), other types above 0xF000 an entry of gEffectRoutineTable, lower ones the place of
 * the effect in gEffectScriptTable. Returns the task that runs the effect, if it needs one. */
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner)
{
    struct TaskNode *countdown;
    struct ActorPart *part;
    void (*routine)(struct EffectTask *);
    s16 *cursor;
    s32 skipWords;
    u32 mirror;
    u32 spriteId;
    u32 anim;

    if (type == 0)
        return NULL;

    if (owner != NULL)
        mirror = owner->sprite->flipX;
    else
        mirror = 0;

    switch (type)
    {
    case FX_OP_OWNER_HIDE:
        if (owner == NULL)
            return NULL;
        if (owner->part == NULL)
            return NULL;
        if (owner->sprite == NULL)
            return NULL;
        sprite_hide(owner->sprite);
        break;

    case FX_OP_OWNER_REMOVE:
        if (owner == NULL)
            return NULL;

        part = owner->part;
        if (part == NULL)
            return NULL;

        part->goingDown = 0;
        part_leave_ring(part);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_GONE);
        break;

    case FX_OP_DIM:
        battle_fade_start_background(4, x, y);
        countdown = blocking_task_add(fx_dim_countdown);
        countdown->timer = h;
        return countdown;

    case FX_OP_DIM_END:
        battle_fade_resume(1, -1);
        break;

    default:
        if ((type & FX_ROUTINE) == FX_ROUTINE)
        {
            gEffectRoutineTable[type & 0xFFF](x, y - h, -y, mirror);
            break;
        }

        cursor = (s16 *)&gEffectScriptTable[type];
        skipWords = *cursor++;

        cursor += skipWords;
        switch (*cursor++)
        {
        case FX_KIND_NOTHING:
        case FX_KIND_NOTHING_2:
            return NULL;

        case FX_KIND_SINGLE:
            return effect_spawn_at(cursor[0], mirror ? x - cursor[1] : x + cursor[1], y + cursor[2],
                                   h + cursor[3], owner);

        case FX_KIND_SCRIPT:
            routine = fx_script_start;
            break;

        case FX_KIND_SEQUENCE:
            routine = fx_sequence_start;
            break;

        case FX_KIND_SPAWN_LIST:
            routine = fx_spawn_list_start;
            break;

        case FX_KIND_SPRITE:
            routine = fx_sprite_start;
            break;

        case FX_KIND_KEYFRAMES:
            routine = fx_keyframes_step;
            break;

        case FX_KIND_ACTION:
            if (owner->part->id == PART_ID_LUIGI)
                cursor += 2;

            spriteId = owner->sprite->spriteId | ((owner->sprite->bank + 1) << 12);
            anim = owner->sprite->anim;
            owner->returnSprite = 0;
            owner->returnAction = 0;

            sprite_set_action(owner, cursor[1], cursor[0], 0);
            owner->returnSprite = spriteId;
            owner->returnAction = anim;

            owner->sprite->callback = (SpriteCallback)actor_end_fx_action;
            owner->sprite->callAlways = 0;
            owner->sprite->callbackArg = (s32)owner->part;
            return NULL;

        case FX_KIND_PARTICLES:
            routine = fx_particles_start;
            break;

        case FX_KIND_MOVE_MAP:
            routine = fx_move_map_start;
            break;

        case FX_KIND_TILES:
            if (owner != NULL)
                sprite_copy_tile_strip(owner->sprite, (struct TileStrip *)cursor);
            return NULL;

        default:
            for (;;)
                ;
        }

        struct EffectTask local;
        struct EffectTask *task;
        struct EffectTask *next;

        local.x = x;
        local.y = y;
        local.z = h;
        local.script = cursor;
        local.owner = owner;
        local.timer = 0;

        local.fn = routine;
        routine(&local);
        if (local.fn != NULL)
        {
            task = (struct EffectTask *)blocking_task_add(local.fn);
            next = task->next;
            *task = local;
            task->next = next;
            return task;
        }
        break;
    }

    return NULL;
}

/* Runs commands of an effect script (enum FxOp) until one asks for a wait. */
static void fx_script_step(struct EffectTask *fx)
{
    s16 *args;
    u16 op;

    for (;;)
    {
        if (fx->timer > 0)
        {
            fx->timer--;
            return;
        }

        switch (fx->timer)
        {
        case FX_WAIT_END:
            fx->fn = NULL;
            return;

        case FX_WAIT_OWNER_IDLE:
            if (fx->owner != NULL && fx->owner->state != NULL && fx->owner->side != SIDE_OUT)
                return;
            break;

        case FX_WAIT_NOT_BUSY:
            if (is_unpacking())
                return;
            break;

        case FX_WAIT_OWNER_LANDED:
            if (fx->owner != NULL && fx->owner->side != SIDE_OUT &&
                fx->owner->pos.z != fx->owner->part->homeZ)
            {
                return;
            }
            break;
        }

        args = fx->script;
        op = *args++;
        switch (op)
        {
        case FX_OP_OWNER_REMOVE:
            if (fx->owner != NULL)
            {
                struct ActorPart *part = fx->owner->part;

                if (part != NULL)
                {
                    part->goingDown = 0;
                    part_leave_ring(part);
                    battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_GONE);
                }
            }
            break;

        case FX_OP_OWNER_HIDE:
            if (fx->owner != NULL && fx->owner->part != NULL)
                sprite_hide(fx->owner->sprite);
            break;

        case FX_OP_DIM:
            /* only one at a time, until FX_OP_DIM_END */
            if (!gWorld->dimmed)
            {
                struct TaskNode *countdown;

                battle_fade_start_background(4, args[0], args[1]);
                countdown = blocking_task_add(fx_dim_countdown);
                countdown->timer = args[2];
                gWorld->dimmed = 1;
            }

            args += 3;
            break;

        case FX_OP_DIM_END:
            battle_fade_resume(1, -1);
            gWorld->dimmed = 0;
            break;

        case FX_OP_LIGHT_START:
            light_shape_start(args[0]);
            args++;
            break;

        case FX_OP_LIGHT_CIRCLE:
            light_shape_draw_circle(fx->x + args[0], fx->y + args[1], fx->z + args[2], args[3]);
            args += 4;
            break;

        case FX_OP_LIGHT_POINTS:
        {
            u16 row = args[0];

            light_shape_load_points(&gLightShapePoints[row]);
            args++;
            break;
        }

        case FX_OP_LIGHT_SCALE:
            light_shape_scale(args[0], args[1], args[2]);
            args += 3;
            break;

        case FX_OP_LIGHT_ROTATE_X:
            light_shape_rotate_x(args[0]);
            args++;
            break;

        case FX_OP_LIGHT_ROTATE_Y:
            light_shape_rotate_y(args[0]);
            args++;
            break;

        case FX_OP_LIGHT_ROTATE_Z:
            light_shape_rotate_z(args[0]);
            args++;
            break;

        case FX_OP_LIGHT_MOVE:
            light_shape_move(args[0], args[1], args[2]);
            args += 3;
            break;

        case FX_OP_LIGHT_POLYGON:
            light_shape_draw_polygon(fx->x + args[0], fx->y + args[1], fx->z + args[2]);
            args += 3;
            break;

        case FX_OP_LIGHT_STOP:
            light_shape_stop();
            break;

        case FX_OP_PICTURE_SHOW:
            fx_picture_show(args[0]);
            args++;
            break;

        case FX_OP_PICTURE_REMOVE:
            fx_picture_remove();
            break;

        case FX_OP_PICTURE_SCROLL:
            fx_picture_scroll(args[0], args[1]);
            args += 2;
            break;

        case FX_OP_PICTURE_TILES:
            vblank_task_add(fx_picture_copy_tiles, args);
            args += 3;
            break;

        case FX_OP_OWNER_TILES:
            if (fx->owner != NULL)
                sprite_copy_tile_strip(fx->owner->sprite, (struct TileStrip *)args);
            args += 3;
            break;

        case FX_OP_SOUND:
            play_sound(args[0], -1);
            args++;
            break;

        case FX_OP_PALETTE_ANIM_START:
        {
            struct Actor *owner = fx->owner;
            struct TaskNode *replace = late_task_add(sprite_palette_anim_replace, owner->sprite);

            replace->paletteAnim = args[0];
            args++;
            break;
        }

        case FX_OP_PALETTE_ANIM_STOP:
            sprite_palette_anim_stop(fx->owner->sprite, args[0]);
            args++;
            break;

        case FX_OP_OWNER_ACTION:
            sprite_set_action(fx->owner, args[1], args[0], 0);
            args += 2;
            break;

        default:
            /* any other value is an effect to spawn */
            effect_spawn_at(op, fx->x + args[0], fx->y + args[1], fx->z + args[2], fx->owner);
            args += 3;
            break;
        }

        fx->timer = *args++;
        fx->script = args;
    }
}

/* The list of the sprites that the effect script at `index` of gEffectScriptTable uses */
const u16 *fx_script_sprites(s32 *count, u32 index)
{
    *count = gEffectScriptTable[index];
    return (const u16 *)&gEffectScriptTable[index + 1];
}

/* Lights the screen again when the time is up. */
static void fx_dim_countdown(struct TaskNode *task)
{
    if (task->timer > 0)
    {
        task->timer--;
    }
    else
    {
        battle_fade_hold();
        task->fn = NULL;
    }
}

/* The action that an effect gave the actor is over: goes back to the sprite and action before it. */
static void actor_end_fx_action(struct Sprite *sprite, struct ActorPart *part)
{
    u32 image = part->body.returnSprite;
    u32 action = part->body.returnAction;

    part->body.returnSprite = 0;
    part->body.returnAction = 0;
    sprite->callback = NULL;
    sprite->callbackArg = 0;

    if (image != 0 && part->body.hold != 0)
    {
        sprite_set_action(&part->body, action, image, 0);
        part->body.hold = 0;
    }
}

static void fx_script_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_script_step;
    task->fn(task);
}

static void fx_sequence_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_sequence_step;
    task->fn(task);
}

/* Starts effects one after the other at the same place: pairs of an effect and the frames until the next
 * one. */
static void fx_sequence_step(struct EffectTask *task)
{
    while (task->timer == 0)
    {
        s16 *cmd = task->script;

        u16 type = cmd[0];

        effect_spawn_at(type, task->x, task->y, task->z, task->owner);
        task->timer = cmd[1];
        task->script = cmd + 2;
    }

    if (task->timer < 0)
        task->fn = NULL;
    else
        task->timer--;
}

static void fx_spawn_list_start(struct EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_spawn_list_step;
    task->fn(task);
}

/* Starts the effects of a list, each when its time has come. A record is the effect, its offset (x, y,
 * h), which is mirrored with the owner, and the frames until the next one; below 0 ends the list. */
static void fx_spawn_list_step(struct EffectTask *fx)
{
    while (fx->timer == 0)
    {
        s16 *rec = fx->script;
        u16 type = rec[0];

        if (type == FX_OP_DIM)
        {
            effect_spawn_at(type, rec[1], rec[2], rec[3], NULL);
        }
        else
        {
            s32 x = fx->x;
            struct Actor *owner = fx->owner;

            if (owner != NULL && owner->sprite->flipX)
                x -= rec[1];
            else
                x += rec[1];

            effect_spawn_at(type, x, fx->y + rec[2], fx->z + rec[3], owner);
        }

        fx->timer = rec[4];
        fx->script = rec + 5;
    }

    if (fx->timer < 0)
        fx->fn = NULL;
    else
        fx->timer--;
}

/* Moves the owner's sprite along up to three tracks of gFxKeyframes: x is the key of its offset (dx, dy,
 * last frame), y the key of its size (width, height, last frame) and z the key of its action (frame,
 * action). The objects that belong to the owner move with it. */
static void fx_keyframes_step(struct EffectTask *fx)
{
    struct Actor *owner;
    struct Actor *child;
    struct ActorPart *listHead;
    struct ActorPart *first;
    struct ActorPart *cur;
    s32 timer;
    s32 offsetTrack;
    s32 sizeTrack;
    s32 actionTrack;

    if (++fx->timer == 1)
    {
        s16 *script = fx->script;

        fx->x = script[0] + 1;
        fx->y = script[1] + 1;
        fx->z = script[2] + 1;
    }

    owner = fx->owner;
    timer = fx->timer;
    offsetTrack = fx->x;
    sizeTrack = fx->y;
    actionTrack = fx->z;
    actor_apply_keyframes(owner, offsetTrack, sizeTrack);

    /* an owner that is its data's own object also moves its children and the data's record list */
    if (owner->part != NULL && &owner->part->body == owner)
    {
        for (child = owner->child; child != NULL; child = child->child)
        {
            if (child->attached)
                actor_apply_keyframes(child, offsetTrack, sizeTrack);
        }

        listHead = owner->part;
        first = listHead->link;
        if (first != NULL)
        {
            for (cur = first; cur != listHead; cur = cur->link)
            {
                if (cur->body.sprite != owner->sprite)
                    actor_apply_keyframes(&cur->body, offsetTrack, sizeTrack);
            }
        }
    }

    if (offsetTrack != 0)
    {
        const s16 *key = &gFxKeyframes[offsetTrack];

        if (key[2] < 0)
            fx->x = 0;
        else if (key[2] < timer)
            fx->x += 3;
    }

    if (sizeTrack != 0)
    {
        const s16 *key = &gFxKeyframes[sizeTrack];

        if (key[2] < 0)
            fx->y = 0;
        else if (key[2] < timer)
            fx->y += 3;
    }

    if (actionTrack != 0)
    {
        const s16 *key = &gFxKeyframes[actionTrack];

        if (key[0] < timer)
        {
            /* key[2] is the next key's frame */
            if (key[2] < 0)
                fx->z = 0;
            else
                fx->z += 2;
        }
        else if (key[0] == timer)
        {
            if (!owner->sprite->hidden)
                sprite_set_action(owner, key[1], SAME_SPRITE, 0);
        }
    }

    if (fx->x == 0 && fx->y == 0 && fx->z == 0)
        fx->fn = NULL;
}

/* A sprite (id, animation) that is gone when its animation is over. */
static void fx_sprite_start(struct EffectTask *task)
{
    struct Sprite *sprite = sprite_create(task->script[0], task->script[1], 2, 1);

    sprite_show(sprite);
    task->sprite = sprite;
    task->fn = fx_sprite_step;
    task->fn(task);
}

static void fx_sprite_step(struct EffectTask *task)
{
    struct Sprite *sprite = task->sprite;

    if (!sprite->animDone)
    {
        sprite_place_at(sprite, task->x, task->y, task->z, 0);
    }
    else
    {
        hidden_sprite_release(sprite);
        task->fn = NULL;
    }
}

/* Moves and resizes the actor's sprite by a key of the offset track and one of the size track (0: none). */
static void actor_apply_keyframes(struct Actor *obj, u32 offsetTrack, u32 sizeTrack)
{
    struct Sprite *sprite = obj->sprite;

    if (sprite == NULL)
        return;

    if (offsetTrack != 0)
    {
        const s16 *offset = &gFxKeyframes[offsetTrack];

        if (sprite->flipX)
            sprite->x -= offset[0];
        else
            sprite->x += offset[0];

        sprite->y += offset[1];
    }

    if (sizeTrack != 0)
    {
        const s16 *size = &gFxKeyframes[sizeTrack];

        sprite->scaleX = size[0];
        sprite->scaleY = size[1];
    }
}

/* A star in a random direction from the middle, at least params[0] away. It flies towards the viewer or
 * away. */
u32 particle_starfield_init(struct SpriteNode *node, s16 *src)
{
    u32 rnd;
    u32 elev;
    s32 vert;
    s32 horiz;
    u32 heading;
    s32 t;
    s32 dirX;
    s32 dirY;
    s32 dist;

    rnd = mt19937_next();
    elev = rnd & 0xFF;
    rnd >>= 8;
    vert = elev * elev;
    horiz = gSqrt(~(vert * vert));

    heading = rnd & 0xFF;
    rnd >>= 8;
    dirX = (horiz * (gCosineTable[heading & 0xFF] / 64)) / 256;
    dirY = (horiz * (gSineTable[heading & 0xFF] / 64)) / 256;

    dist = (rnd & 0xFF) + src[0];
    rnd >>= 8;
    if ((rnd & 1) != 0)
        vert = -vert;

    node->x = (dirX * dist) / 8192;
    node->y = vert * dist / 8192;
    node->z = (dirY * dist) / 8192 + src[1] * ONE_PIXEL;
    node->vx = 0;
    node->vy = 0;
    t = src[2];
    node->vz = t << 8;
    node->life = 1;

    return 1;
}

void particle_starfield_step(struct SpriteNode *node, s16 *params)
{
    node->z += node->vz;

    if (node->vz < 0)
    {
        if (node->z < -32768)
            node->life = 0;
    }
    else if (params[3] * ONE_PIXEL < node->z)
    {
        node->life = 0;
    }
}

/* A drop that jumps up and drifts in a random direction, with 75 to 100% of the speeds in params. */
u32 particle_fountain_init(struct SpriteNode *node, s16 *src)
{
    u32 rnd;
    u32 riseScale;
    u32 speedScale;
    s32 speed;
    u32 heading;

    node->x = 0;
    node->z = 0;
    node->y = -4 * ONE_PIXEL;

    rnd = mt19937_next();
    riseScale = -((rnd & 0xFF) + 0x300) >> 2;
    node->vy = (src[0] * riseScale) >> 8;
    rnd >>= 8;
    heading = rnd & 0xFF;
    rnd >>= 8;
    speedScale = ((rnd & 0xFF) + 0x300) >> 2;

    speed = (src[1] * speedScale) >> 8;
    node->vx = speed * (gCosineTable[heading & 0xFF] / 64) / 256;
    node->vz = speed * (gSineTable[heading & 0xFF] / 64) / 256;
    node->life = 1;

    return 5;
}

/* Falls and bounces to 3/4 of the height until it is slower than params[3]. */
void particle_fountain_step(struct SpriteNode *node, s16 *params)
{
    node->x += node->vx;
    node->y += node->vy;
    node->z += node->vz;
    node->vy += params[2];

    if (node->y >= 0)
    {
        if (node->vy < params[3])
        {
            node->life = 0;
        }
        else
        {
            node->vy = params[3] + (-node->vy * 3) / 4;
            node->y = 0;
        }
    }
}

/* The drop spirals up and out: vx is the radius, turn its growth, vz the angle. */
void particle_spiral_step(struct SpriteNode *node, s16 *params)
{
    s16 angle;
    s32 radius;

    node->y -= node->vy;
    node->vx += node->count;
    node->vz += params[3];

    node->vy = (node->vy * params[4]) / 256;

    node->count = (node->count * params[5]) / 256;

    angle = node->vz;
    radius = node->vx;
    node->x = (radius * (gCosineTable[angle & 0xFF] / 64)) / 256;

    node->z = (radius * (gSineTable[angle & 0xFF] / 64)) / 256;
    node->life--;
}

/* Speed up, turn speed and life are 1 to 2 times those in params. */
s32 particle_spiral_init(struct SpriteNode *node, s16 *params)
{
    u32 rnd;

    node->y = 0;
    rnd = mt19937_next();
    node->life = (((rnd & 0xFF) + 0x100) * params[0]) >> 8;
    rnd >>= 8;
    node->vy = (((rnd & 0xFF) + 0x100) * params[1]) >> 8;
    rnd >>= 8;
    node->count = (((rnd & 0xFF) + 0x100) * params[2]) >> 8;

    node->vx = 0;
    rnd >>= 8;
    node->vz = rnd;

    return (rnd & 1) + 1;
}

/* Circles in a tilted plane, slowly closing in: vx is the radius, vy the angle. */
/* Turns the point (a, b) by an angle of 256 to a full turn. */
static void rotate(s32 *a, s32 *b, s32 angle)
{
    s32 old = *a;

    *a = (old * (gCosineTable[angle & 0xFF] / 64) - *b * (gSineTable[angle & 0xFF] / 64)) / 256;
    *b = (*b * (gCosineTable[angle & 0xFF] / 64) + old * (gSineTable[angle & 0xFF] / 64)) / 256;
}

void particle_orbit_step(struct SpriteNode *node)
{
    s32 radius;
    s32 angle;
    s32 x;
    s32 y;
    s32 z;

    radius = node->vx;
    angle = node->vy;
    radius = (radius * 254) / 256;
    angle += 4;

    x = radius * (gCosineTable[angle & 0xFF] / 64);
    y = radius * (gSineTable[angle & 0xFF] / 64);
    z = 0;

    rotate(&y, &z, 20);
    rotate(&z, &x, 20);

    node->x = x;
    node->y = y;
    node->z = z;
    node->vx = radius;
    node->vy = angle;
    node->life--;
}

/* A cloud of particles. Their tiles come from a picture of the archive; they use OBJ palette 15, which is
 * given back when the last cloud has gone (gWorld->palette15Users). */
static void fx_particles_start(struct EffectTask *task)
{
    struct NodeEffectScript *script = (struct NodeEffectScript *)task->script;

    queue_tile_upload(2, gPictureArchiveData + ((u32 *)gPictureArchiveData)[gPictureOffsets[script->picture]],
                      OBJ_TILES(832), 8 * TILE_SIZE_4BPP, NULL, 0);
    MEM_COPY(gPictureArchiveData +
                 ((u32 *)gPictureArchiveData)[gPictureOffsets[script->picture + 1 + (gSys.gbPlayer != 0)]],
             OBJ_PALETTE(15), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 15;
    gWorld->palette15Users++;
    task->nodes = NULL;
    task->timer = script->count;
    task->frame = 0;

    task->fn = fx_particles_step;
}

/* Adds new particles, moves all of them and draws the ones on the screen. With a depth, the farther ones
 * are drawn smaller. */
static void fx_particles_step(struct EffectTask *task)
{
    u16 *oam;
    s16 *script;
    s16 kind;
    s16 view;
    struct Vec3 origin;
    s32 ret;
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct SpriteNode *next;
    s32 depth;
    s32 x;
    s32 y;
    s16 duration;

    oam = gSys.oamCur;
    script = task->script;
    kind = script[0];

    duration = ((struct NodeEffectScript *)script)->duration;
    if (duration != 0 && duration < ++task->frame)
    {
        node = task->nodes;
        while (node != NULL)
        {
            struct SpriteNode *next = node->next;

            sprite_node_release(node);
            node = next;
        }

        if (gWorld->palette15Users != 0 && --gWorld->palette15Users == 0)
        {
            /* Gives OBJ palette 15 its own colours back. */
            u16 *pal;

            if (gSys.gbPlayer == 1 && gSpritePalettes[7] != NULL)
                pal = gSpritePalettesBright[7][1];
            else
                pal = gSpritePalettes[7][1];

            MEM_COPY(pal, OBJ_PALETTE(15), PALETTE_SIZE);
            gSys.objPalDirty |= 1 << 15;
            if (gWorld->fader->fade_state())
                MEM_COPY(pal, gWorld->fader->palettes + 31 * 16, PALETTE_SIZE);
        }

        task->fn = NULL;
        return;
    }

    script += 4;

    view = kind & 0xC0;
    kind &= 0x3F;
    origin.x = task->x;
    origin.y = task->y;
    origin.z = task->z;
    world_to_screen(&origin.x, &origin.y, &origin.z, 0);

    ret = -1;
    while (task->timer != 0)
    {
        struct SpriteNode *added;

        task->timer--;
        added = sprite_node_alloc_empty();
        added->next = task->nodes;
        task->nodes = added;

        if (ret < 0)
            ret = gParticleInitFns[kind](added, script, task);
        else
            gParticleInitFns[kind](added, script, task);

        if (--ret <= 0)
            break;
    }

    prev = NULL;
    for (node = task->nodes; node != NULL; node = next)
    {
        next = node->next;

        if (node->life != 0)
        {
            prev = node;
            gParticleStepFns[kind](node, script, task);
            depth = node->z + 128 * ONE_PIXEL;
        }
        else
        {
            /* a dead node: unlink and free it */
            if (prev != NULL)
                prev->next = next;
            else
                task->nodes = next;

            sprite_node_release(node);
            continue;
        }

        /* skip nodes behind the camera or too far away */
        if (depth <= 0)
            continue;
        if (depth > PARTICLE_FARTHEST)
            continue;

        x = node->x;
        y = node->y;

        if (view != VIEW_FLAT)
        {
            x = DIV(x << 8, depth) + origin.x;
            if (view == VIEW_LEVEL)
                y = DIV(y << 8, depth) + origin.y;
            else
                y = DIV((y + PARTICLE_EYE_HEIGHT) << 8, depth) + origin.y - PARTICLE_EYE_HEIGHT / 128;
        }
        else
        {
            x = x / 128 + origin.x;
            y = y / 128 + origin.y;
        }

        if (x >= -8 && y >= -8 && x <= SCREEN_WIDTH && y <= SCREEN_HEIGHT)
        {
            oam[0] = OAM_Y(y);
            oam[1] = OAM_X(x);
            oam[2] = OAM_PALETTE(15) | 0x340;

            if (view != VIEW_FLAT)
            {
                if (depth > PARTICLE_FARTHEST / 3)
                    oam[2] += 7;
                else if (depth > PARTICLE_FARTHEST / 5)
                    oam[2] += 6;
                else if (depth > PARTICLE_FARTHEST / 7)
                    oam[2] += 5;
                else if (depth > PARTICLE_FARTHEST / 9)
                    oam[2] += 4;
                else if (depth > PARTICLE_FARTHEST / 11)
                    oam[2] += 3;
                else if (depth > PARTICLE_FARTHEST / 13)
                    oam[2] += 2;
                else if (depth > PARTICLE_FARTHEST / 15)
                    oam[2] += 1;
            }

            oam += 4;
        }
    }

    gSys.oamCur = oam;
    if (task->nodes != NULL)
        return;

    if (--gWorld->palette15Users == 0)
    {
        /* Gives OBJ palette 15 its own colours back. */
        u16 *pal;

        if (gSys.gbPlayer == 1 && gSpritePalettes[7] != NULL)
            pal = gSpritePalettesBright[7][1];
        else
            pal = gSpritePalettes[7][1];

        MEM_COPY(pal, OBJ_PALETTE(15), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 15;
        if (gWorld->fader->fade_state())
            MEM_COPY(pal, gWorld->fader->palettes + 31 * 16, PALETTE_SIZE);
    }

    task->fn = NULL;
}

/* The links fall to the ground, held together by chain_links_step. */
void chain_step_and_draw(struct ChainLink *links, s32 count)
{
    struct OamNode *spr;
    s32 pos[3];
    s32 i;
    u32 flags;
    u32 pal;

    for (i = 0; i < count; i++)
    {
        links[i].vz -= 86;
        if (links[i].z < 0 && links[i].vz < 0)
        {
            links[i].vx = 0;
            links[i].vy = 0;
            links[i].vz = 0;
            links[i].z = 0;
        }
    }

    chain_links_step(links, count);
    spr = gActiveObjList->oamCur;
    flags = 0;
    for (i = 0; i < count; i++)
    {
        u32 bits = flags & 0x3FF;

        pos[0] = links[i].x / ONE_PIXEL;
        pos[1] = links[i].y / ONE_PIXEL;
        pos[2] = links[i].z / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        pos[0] -= 4;
        pos[1] -= 4;
        pal = 1;

        if (pos[0] >= -4 && pos[1] >= -4 && pos[0] <= 244 && pos[1] <= 164)
        {
            /* 8x8 pixels */
            s32 shape = 0;
            s32 size = 0;

            spr->attr3 = 0;
            spr->key = (pos[2] << 14) | (2 << 30);
            spr->attr0 = shape << 14;
            spr->attr1 = size << 14;
            spr->attr2 = 0;
            oam_node_set_position(spr, pos[0], pos[1]);

            spr->attr2 = (spr->attr2 & 0xFC00) | 4 | bits;
            spr->attr2 = (spr->attr2 & 0x0FFF) | OAM_PALETTE(pal) | bits;
            spr->attr2 = (spr->attr2 & ~OAM_PRIORITY(3)) | OAM_PRIORITY(spr->key >> 30);
            spr = spr->next;
        }
    }

    gActiveObjList->oamCur = spr;
}

/* Starts the light: a circle or polygon in one colour is blended over the scene. It is BG2 with a full
 * tile of that colour, seen only inside window 0; an HBlank DMA gives the window its edges for each line. */
static void light_shape_start(u16 color)
{
    s32 i;
    u32 *p;
    void (*savedIrq)(void) = gWorld->savedIrq;

    if (savedIrq == NULL)
    {
        gWorld->savedBldCnt = REG_BUF_BLDCNT;
        gWorld->savedWinOut = REG_BUF_WINOUT;
        gWorld->savedIrq = gSys.irqCallback;
        REG_BUF_BLDCNT = BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 |
                         BLDCNT_TGT2_BG2 | BLDCNT_TGT2_OBJ | BLDCNT_TGT2_BD;

        REG_BUF_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
        REG_BUF_WIN0H = 0;

        set_irq_callback(IRQ_SLOT_VBLANK, light_shape_first_vblank);
        gMemFill(0, gWorkBuf->lines.windows, 4);

        p = (u32 *)BG_TILES(1, 512) - 1; /* the last tile of the map is of colour 14 */
        for (i = 0; i < 8; i++)
            *p-- = ALL_PIXELS(14);

        BG_PALETTE(14)[14] = color;
        gSys.bgPalDirty |= 1 << 14;
        gWorld->lineBuffer = 0;
    }
}

static void light_shape_stop(void)
{
    void (*savedIrq)(void) = gWorld->savedIrq;

    if (savedIrq != NULL)
    {
        REG_BUF_BLDCNT = gWorld->savedBldCnt;
        REG_BUF_WINOUT = gWorld->savedWinOut;
        REG_BUF_WIN0H = WIN_RANGE(0, SCREEN_WIDTH);
        set_irq_callback(IRQ_SLOT_VBLANK, savedIrq);

        gWorld->savedBldCnt = 0;
        gWorld->savedWinOut = 0;
        gWorld->savedIrq = NULL;

        gMemFill(0, BG_MAP(30), SCREEN_MAP_SIZE);
        DmaStop(0);
    }
}

/* The circle around (x, y, z). A line of the table holds the edges as left << 8 | right, twice. */
static void light_shape_draw_circle(s32 x, s32 y, s32 z, u32 radius)
{
    u32 *out;
    u32 radiusSq;
    s32 row;

    if (gWorld->savedIrq != NULL)
    {
        gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
        out = gWorkBuf->lines.windows[gWorld->lineBuffer];
        radiusSq = radius * radius;
        for (row = 0; row < SCREEN_HEIGHT; row++)
        {
            s32 half = y - row;
            s32 right;

            /* half the width of the circle on this line */
            half *= half;
            half = radiusSq - half;
            if (half <= 0)
            {
                *out++ = 0;
                continue;
            }

            half = gSqrt(half);
            right = x + half;
            if (right < 0)
            {
                *out++ = 0;
                continue;
            }

            if (right > SCREEN_WIDTH)
                right = SCREEN_WIDTH;

            half = x - half; /* the left edge */
            if (half >= SCREEN_WIDTH)
            {
                *out++ = 0;
                continue;
            }

            if (half < 0)
                *out++ = WIN_BOTH(right);
            else
                *out++ = WIN_BOTH(WIN_RANGE(half, right));
        }
    }
}

/* Scales the polygon. Its points are turned round when it is mirrored, so that they stay clockwise. */
static void light_shape_scale(s32 scaleX, s32 scaleY, s32 scaleZ)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 count;
    s32 reverseOrder;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        reverseOrder = scaleX * scaleZ;

        for (i = 0; i < count; i++)
        {
            points[i].x = (points[i].x * scaleX) / 256;
            points[i].y = (points[i].y * scaleY) / 256;
            points[i].z = (points[i].z * scaleZ) / 256;
        }

        if (reverseOrder < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* Turns the polygon by an angle of 0x100 to a full turn. The points stay clockwise as in
 * light_shape_scale. */
static void light_shape_rotate_x(s32 angle)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 cosine;
    s32 sine;
    s32 y;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;

        for (i = 0; i < count; i++)
        {
            y = points[i].y;
            z = points[i].z;
            points[i].y = (y * cosine - z * sine) / 256;
            points[i].z = (z * cosine + y * sine) / 256;
        }

        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* The same around the y axis, but the points keep their order. */
static void light_shape_rotate_y(s32 angle)
{
    struct Vec3 *points;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;

        for (i = 0; i < count; i++)
        {
            z = points[i].z;
            x = points[i].x;
            points[i].z = (z * cosine - x * sine) / 256;
            points[i].x = (x * cosine + z * sine) / 256;
        }
    }
}

/* The same around the z axis. */
static void light_shape_rotate_z(s32 angle)
{
    struct Vec3 *points;
    struct Vec3 swap;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 y;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;

        for (i = 0; i < count; i++)
        {
            x = points[i].x;
            y = points[i].y;
            points[i].x = (x * cosine - y * sine) / 256;
            points[i].y = (y * cosine + x * sine) / 256;
        }

        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* Draws the edges of the polygon around (x, y, z) into the line table, each as the left or right end of
 * its lines. */
static void light_shape_draw_polygon(s32 x, s32 y, s32 z)
{
    u8 *rows;
    struct Vec3 *points;
    struct Vec3 *point;
    struct Vec3 cur;
    u32 count;
    s32 prevX;
    s32 prevY;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    u8 *ends; /* [0] in window 0, [2] in window 1 */
    s32 dx;
    s32 dy;
    s32 step;
    s32 err;
    u8 column;

    if (gWorld->savedIrq == NULL)
        return;

    gWorld->lineBuffer ^= 1;
    rows = (u8 *)gWorkBuf->lines.windows[gWorld->lineBuffer];
    points = gWorkBuf->points;
    count = gWorld->pointCount;
    gMemFill(-1, rows, SCREEN_HEIGHT * 4);
    point = points + count - 1;

    struct Vec3 *screen = &cur;
    screen->x = point->x / ONE_PIXEL + x;
    screen->y = point->y / ONE_PIXEL + y;
    screen->z = point->z / ONE_PIXEL + z;
    gWorld->battleMap->world_to_screen(&screen->x, &screen->y, &screen->z, 0);

    while (count-- != 0)
    {
        point = points++;
        prevX = cur.x;

        prevY = cur.y;

        screen = &cur;
        screen->x = point->x / ONE_PIXEL + x;
        screen->y = point->y / ONE_PIXEL + y;
        screen->z = point->z / ONE_PIXEL + z;
        gWorld->battleMap->world_to_screen(&screen->x, &screen->y, &screen->z, 0);

        if (prevY < cur.y)
        {
            x0 = prevX;
            y0 = prevY;
            x1 = cur.x;
            y1 = cur.y;
            ends = rows;
        }
        else
        {
            x0 = cur.x;
            y0 = cur.y;
            x1 = prevX;
            y1 = prevY;
            ends = rows + 1;
        }

        if (y1 > 0 && y0 < SCREEN_HEIGHT)
        {
            dx = x1 - x0;
            y1++;
            dy = y1 - y0;

            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }

            if (y0 < 0)
            {
                for (err = dx * y0; err < 0; err += dy)
                    x0 += step;

                y0 = 0;
            }
            else
            {
                err = 0;
                ends += y0 * 4;
            }

            if (y1 > SCREEN_HEIGHT)
                y1 = SCREEN_HEIGHT;
            for (y1 -= y0; --y1 != 0;)
            {
                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }

                if (x0 < 0)
                    column = 0;
                else if (x0 < SCREEN_WIDTH)
                    column = x0;
                else
                    column = SCREEN_WIDTH;

                if (ends[0] == NO_EDGE)
                {
                    ends[0] = column;
                }
                else if (ends[0] < column)
                {
                    ends[2] = column;
                }
                else
                {
                    ends[2] = ends[0];
                    ends[0] = column;
                }

                ends += 4;
            }
        }
    }
}

/* The path holds the offset (x, y) and the frames until the next one; below 0 puts the map back. */
static void fx_move_map_step(struct EffectTask *task)
{
    while (task->timer == 0)
    {
        s16 *path = task->script;

        gWorld->battleMap->move_camera(path[0] - task->x, path[1] - task->y);
        task->x = path[0];
        task->y = path[1];
        task->timer = path[2];
        task->script = path + 3;
    }

    if (task->timer < 0)
    {
        gWorld->battleMap->move_camera(-task->x, -task->y);
        gWorld->mapMoves = 0;
        task->fn = NULL;
    }
    else
    {
        task->timer--;
    }
}

/* Shows a picture of the archive on BG2: the entry is its tiles, the next one its map, then its palettes
 * and those for the Game Boy Player. The colours it replaces are saved. */
static void fx_picture_show(u32 index)
{
    s32 palSize;

    gWorld->shownPicture = index;
    queue_tile_upload(2, gPictureArchiveData + ((u32 *)gPictureArchiveData)[gPictureOffsets[index]],
                      BG_TILES(1, 0), -1, NULL, 0);

    u32 *end = (u32 *)gPictureArchiveData + gPictureOffsets[index + 3];
    u32 *start = (u32 *)gPictureArchiveData + gPictureOffsets[index + 2];
    palSize = *end - *start;

    MEM_COPY(BG_PALETTE(8), gWorkBuf->savedPalettes[24], palSize);
    MEM_COPY(gPictureArchiveData +
                 ((u32 *)gPictureArchiveData)[gPictureOffsets[index + 2 + (gSys.gbPlayer != 0)]],
             BG_PALETTE(8), palSize);

    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / PALETTE_SIZE)) & 0xFF00;
    vblank_task_add(fx_picture_load_map, NULL);
}

/* Takes the picture away and brings the colours back. */
static void fx_picture_remove(void)
{
    s32 palSize;
    u16 *bgPal;
    struct TaskNode *scroll;

    u32 picture2 = gWorld->shownPicture;
    u32 *end = (u32 *)gPictureArchiveData + gPictureOffsets[picture2 + 3];
    u32 *start = (u32 *)gPictureArchiveData + gPictureOffsets[picture2 + 2];
    palSize = *end - *start;

    bgPal = BG_PALETTE(8);
    MEM_COPY(gWorkBuf->savedPalettes[24], bgPal, palSize);

    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / PALETTE_SIZE)) & 0xFF00;
    scroll = gWorld->scrollBlock;
    if (scroll != NULL)
    {
        scroll->fn = NULL;
        gWorld->scrollBlock = NULL;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = 0;
    }

    dma_fill_or_queue(0, BG_MAP(30), BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
}

/* The same without dividing by the 256 of the sine table */
static void rotate_unscaled(s32 *a, s32 *b, s32 angle)
{
    s32 old = *a;

    *a = old * (gCosineTable[angle & 0xFF] / 64) - *b * (gSineTable[angle & 0xFF] / 64);
    *b = *b * (gCosineTable[angle & 0xFF] / 64) + old * (gSineTable[angle & 0xFF] / 64);
}

/* Not used: the affine matrix of a square turned in space. Its angles and scales are never set. */
void build_corner_affine_inverse(void)
{
    s32 spin;
    s32 turn;
    s32 yaw;
    s32 scaleX;
    s32 scaleY;
    s32 tilt;
    s32 ox, ux, vx;
    s32 oy, uy, vy;
    s32 oz, uz, vz;

    ox = -0x800;
    oy = -0x800;
    oz = 0;
    ux = 0x800;
    uy = 0;
    uz = 0;
    vx = 0;
    vy = 0x800;
    vz = 0;

    rotate_unscaled(&ox, &oy, spin);

    rotate_unscaled(&ux, &uy, spin);

    rotate_unscaled(&vx, &vy, spin);

    rotate_unscaled(&oy, &oz, tilt);

    rotate_unscaled(&uy, &uz, tilt);

    rotate_unscaled(&vy, &vz, tilt);

    turn -= spin;

    rotate_unscaled(&ox, &oy, turn);

    rotate_unscaled(&ux, &uy, turn);

    rotate_unscaled(&vx, &vy, turn);

    rotate_unscaled(&oz, &ox, yaw);

    rotate_unscaled(&uz, &ux, yaw);

    rotate_unscaled(&vz, &vx, yaw);

    s32 a, b, c, d, det;
    s32 pa, pb, pc, pd;
    u32 slot;

    a = (ux - ox) * scaleX / 256;
    b = (uy - ox) * scaleY / 256;
    c = (vx - ox) * scaleX / 256;
    d = (vy - ox) * scaleY / 256;
    det = (a * d - b * c) / 256;

    pa = DIV(d << 12, det);
    if (pa > S16_MAX)
        return;
    if (pa < -S16_MAX)
        return;

    pb = DIV(-c << 12, det);
    if (pb > S16_MAX)
        return;
    if (pb < -S16_MAX)
        return;

    pc = DIV(-b << 12, det);
    if (pc > S16_MAX)
        return;
    if (pc < -S16_MAX)
        return;

    pd = DIV(a << 12, det);
    if (pd > S16_MAX)
        return;
    if (pd < -S16_MAX)
        return;

    slot = gWorld->affineNext--;

    struct OamAffineParams *affine = &gSys.affine[gSys.oamBank][slot];

    affine->pa = pa;
    affine->pb = pb;
    affine->pc = pc;
    affine->pd = pd;
}

s32 particle_orbit_init(struct SpriteNode *node, s16 *params, struct EffectTask *task)
{
    node->vx = 0x190;
    node->vy = -task->timer;
    node->life = 500;

    return 1;
}

/* Links of a chain, all at (x, y, z); the first one is fixed. */
struct ChainLink *chain_create(s32 count, s32 x, s32 y, s32 z)
{
    struct ChainLink *links;
    s32 i;

    links = heap_alloc_block(1, count * sizeof(struct ChainLink), "yBtB");
    for (i = 0; i < count; i++)
    {
        links[i].x = x;
        links[i].y = y;
        links[i].z = z;
        links[i].len = 9 * ONE_PIXEL;
        links[i].moves = 1;
    }

    links->moves = 0;
    return links;
}

/* Clears the map of BG2 before the first frame of the light. */
static void light_shape_first_vblank(void)
{
    gWorld->savedIrq();
    REG_WIN0H = 0;
    REG_WIN1H = 0;
    gMemFill(TWICE(TILEMAP_PALETTE(14) | 511), BG_MAP(30), SCREEN_MAP_SIZE);
    set_irq_callback(IRQ_SLOT_VBLANK, light_shape_vblank);
}

static void light_shape_vblank(u32 arg0, u32 arg1, u32 arg2, u32 arg3)
{
    gWorld->savedIrq();
    DmaStop(0);
    DmaSet(0, gWorkBuf->lines.windows[gWorld->lineBuffer], REG_ADDR_WIN0H,
           DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_RELOAD, 1));
    REG_WINH = *gWorkBuf->lines.windows[gWorld->lineBuffer];
}

/* The polygon: a count, then x, y and z of each point in pixels. */
static void light_shape_load_points(s16 *stream)
{
    struct Vec3 *points;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = *stream++;
        gWorld->pointCount = count;

        for (i = 0; i < count; i++)
        {
            points[i].x = *stream++ * ONE_PIXEL;
            points[i].y = *stream++ * ONE_PIXEL;
            points[i].z = *stream++ * ONE_PIXEL;
        }
    }
}

static void light_shape_move(s32 dx, s32 dy, s32 dz)
{
    struct Vec3 *points;
    s32 count;
    s32 i;

    if (gWorld->savedIrq != NULL)
    {
        points = gWorkBuf->points;
        count = gWorld->pointCount;
        for (i = 0; i < count; i++)
        {
            points[i].x += dx * ONE_PIXEL;
            points[i].y += dy * ONE_PIXEL;
            points[i].z += dz * ONE_PIXEL;
        }
    }
}

/* Shakes or moves the battle map along a path, unless another effect does it already. */
static void fx_move_map_start(struct EffectTask *task)
{
    s16 *path;

    if (gWorld->mapMoves)
    {
        task->fn = NULL;
    }
    else
    {
        gWorld->mapMoves = 1;
        path = task->script;
        task->x = 0;
        task->y = 0;
        task->timer = *path++;
        task->script = path;

        task->fn = fx_move_map_step;
    }
}

static void fx_picture_load_map(struct TaskNode *task)
{
    s32 i;
    u32 picture = gWorld->shownPicture;
    u32 *src = (u32 *)(gPictureArchiveData + ((u32 *)gPictureArchiveData)[gPictureOffsets[picture + 1]]);
    u32 *map = BG_MAP(30);

    for (i = 0; i < BG_MAP_SIZE / 4; i++)
        map[i] = src[i] + TWICE(TILEMAP_PALETTE(8));

    task->fn = NULL;
}

/* Lets the picture scroll by (x, y) a frame, in 8.8 fixed point. */
static void fx_picture_scroll(s32 x, s32 y)
{
    struct TaskNode *block = gWorld->scrollBlock;

    if (block == NULL)
        block = blocking_task_add(fx_picture_scroll_step);
    block->x = x;
    block->y = y;
    block->timer = REG_BUF_BG2HOFS << 8;
    block->step = REG_BUF_BG2VOFS << 8;
    gWorld->scrollBlock = block;
}

static void fx_picture_scroll_step(struct TaskNode *task)
{
    task->timer += task->x;
    task->step += task->y;
    REG_BUF_BG2HOFS = task->timer / 256;
    REG_BUF_BG2VOFS = task->step / 256;
}

/* Moves some of the picture's tiles, to animate it; clears them when `first` is below 0. */
static void fx_picture_copy_tiles(struct TaskNode *task)
{
    struct TileStrip *strip = task->obj;
    s32 count = strip->count * 32;
    s32 first = strip->first * 32;
    s32 second = strip->second * 32;

    if (first < 0)
        gMemFill(0, BG_TILES(1, 0) + second, count);
    else
        MEM_COPY(BG_TILES(1, 0) + first, BG_TILES(1, 0) + second, count);

    task->fn = NULL;
}

/* Copies some of a sprite's tiles within its buffer, to animate it; clears them if `from` is below 0. */
static void sprite_copy_tile_strip(struct Sprite *obj, struct TileStrip *strip)
{
    u8 *dst;
    s32 size;
    s32 first;
    s32 second;

    if (obj == NULL)
        return;

    dst = obj->tiles;
    if (dst == NULL)
        return;

    size = strip->count * 32;
    first = strip->first * 32;
    second = strip->second * 32;

    if (first < 0)
    {
        gMemFill(0, dst + second, size);
    }
    else
    {
        MEM_COPY(dst + first, dst + second, size);
    }
}
