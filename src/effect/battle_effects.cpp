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
#include "effect/fx_enemies.h"
#include "effect/fx_flashes.h"
#include "effect/fx_heroes.h"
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
    s16 picture;  /* gEffectPictureIds entry of its tiles; its palette follows */
    u16 count;    /* points to spawn */
    s16 duration; /* frames to run, 0: until the points are gone */
    s16 params[1];
};

/* What follows the header of an effect in gEffectScriptTable: what the entry does, not which effect it is
 * (enum BroEffect has effect numbers). The entry of EFFECT_NONE is its header alone, so the word read as its
 * kind is the next entry's sprite count, 1. */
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

    FX_OP_LIGHT_START = 0xFFFB,  /* color */
    FX_OP_LIGHT_CIRCLE = 0xFFFA, /* x, y, h, radius */
    FX_OP_LIGHT_STOP = 0xFFF9,
    FX_OP_LIGHT_POINTS = 0xFFF8,   /* an entry of gEffectScriptTable */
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
    FX_OP_PALETTE_ANIM_STOP = 0xFFEA,  /* 1: the old colors come back */
    FX_OP_OWNER_ACTION = 0xFFE9,       /* arg, action */
};

struct TileStrip
{
    s16 count;
    s16 first;
    s16 second;
};

void (*gEffectRoutineTable[])(u32 x, u32 y, u32 z, u32 mirrored) = {
#include "data/effect/battle_effects/gEffectRoutineTable.inc"
};

s32 (*gParticleInitFns[])(SpriteNode *node, s16 *data, EffectTask *task) = {
#include "data/effect/battle_effects/gParticleInitFns.inc"
};

void (*gParticleStepFns[])(SpriteNode *node, s16 *data, EffectTask *task) = {
#include "data/effect/battle_effects/gParticleStepFns.inc"
};

u8 gObjWidths[] = {
#include "data/effect/battle_effects/gObjWidths.inc"
};

u8 gObjHeights[] = {
#include "data/effect/battle_effects/gObjHeights.inc"
};

/* The two highest bits of NodeEffectScript.kind: how the particles are seen */
#define VIEW_FLAT 0

/* the farther the smaller; every other value: seen from PARTICLE_EYE_HEIGHT above as well */
#define VIEW_LEVEL 0x40

#define PARTICLE_EYE_HEIGHT (48 * ONE_PIXEL)
#define PARTICLE_FARTHEST   (1024 * ONE_PIXEL)

static void fx_dim_countdown(TaskNode *task);
static void actor_end_fx_action(Sprite *sprite, ActorPart *part);
static void fx_script_start(EffectTask *task);
static void fx_sequence_start(EffectTask *task);
static void fx_sequence_step(EffectTask *task);
static void fx_spawn_list_start(EffectTask *task);
static void fx_spawn_list_step(EffectTask *fx);
static void fx_keyframes_step(EffectTask *fx);
static void fx_sprite_start(EffectTask *task);
static void fx_sprite_step(EffectTask *task);

static void actor_apply_keyframes(Actor *obj, u32 offsetTrack, u32 sizeTrack);
static void fx_particles_start(EffectTask *task);
static void fx_particles_step(EffectTask *task);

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

static void fx_move_map_start(EffectTask *task);
static void fx_picture_load_map(TaskNode *task);
static void fx_picture_scroll(s32 x, s32 y);
static void fx_picture_scroll_step(TaskNode *task);
static void fx_picture_copy_tiles(TaskNode *task);
static void sprite_copy_tile_strip(Sprite *obj, void *args);

/* Starts a point model: `step` draws it at (x, y, z) each frame for `frames` frames, as `count` sprites of
 * spriteId. Its data starts with the state, `stateWords` words. Behind it come the points: `count` of them on
 * a unit circle, unless noPoints is set (then they are part of the state). */
void point_model_spawn(u32 x, u32 y, u32 z, u32 frames, void (*step)(PointModel *), u32 spriteId, u32 anim,
                       u32 noPoints, u32 count, u32 mirrored, u32 flipX, const s32 *state, u32 stateWords)
{
    PointModel *model = model_task_add(step);

    model->x = x;
    model->y = y;
    model->z = z;
    model->timer = frames;
    model->mirrored = mirrored;

    Sprite *sprite = sprite_create(spriteId, anim, 2, 1);
    sprite->flipX = flipX;
    model->sprite = sprite;
    u32 total = count;

    u32 *out = heap_alloc_block(HEAP_EWRAM, (count * 3 + stateWords) << 2, "yBEE");
    model->data = out;
    while (stateWords-- != 0)
        *out++ = *state++;

    if (!noPoints)
    {
        while (count-- != 0)
        {
            u32 *q;

            *(q = out++) = gCosineTable[DIV(count << 8, total) & 0xFF] / 64;
            *(q = out++) = 0;
            s32 angle = DIV(count << 8, total);
            u32 *p = out;
            s32 value = gSineTable[angle & 0xFF];
            out = p + 1;

            if (value < 0)
                value += 63;
            *p = value >> 6;
        }
    }
}

/* ==========================================================================
 * Starting an effect: its kind and its place
 * ========================================================================== */

/* Starts the effect `type` at (x, y, h) for `owner`, which may be NULL. Types of 0xFFE9 and up are single
 * commands (enum FxOp), other types above 0xF000 an entry of gEffectRoutineTable, lower ones the place of
 * the effect in gEffectScriptTable. Returns the task that runs the effect, if it needs one. */
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, Actor *owner)
{
    TaskNode *countdown;
    ActorPart *part;
    void (*routine)(EffectTask *);
    s16 *cursor;
    s32 skipWords;
    u32 mirror;
    u32 spriteId;
    u32 anim;

    /* type 0 is no effect at all */
    if (type == 0)
        return NULL;

    /* the effect is mirrored when the owner's sprite is */
    if (owner != NULL)
        mirror = owner->sprite->flipX;
    else
        mirror = 0;

    switch (type)
    {
    case FX_OP_OWNER_HIDE:
        /* hiding needs an owner that has a part and a sprite */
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

        /* the enemy goes down: it leaves the ring, and the battle reacts */
        part->goingDown = 0;
        part_leave_ring(part);
        battle_raise_events_and_pause(BATTLE_EVENT_ENEMY_GONE);
        break;

    case FX_OP_DIM:
        /* the screen dims around (x, y); the countdown lights it again */
        battle_fade_start_background(4, x, y);
        countdown = blocking_task_add(fx_dim_countdown);
        countdown->timer = h;
        return countdown;

    case FX_OP_DIM_END:
        /* the dimming ends: the screen is lit again */
        battle_fade_resume(1, -1);
        break;

    default:
        /* a routine from gEffectRoutineTable, given the place and the mirror flag */
        if ((type & FX_ROUTINE) == FX_ROUTINE)
        {
            gEffectRoutineTable[type & 0xFFF](x, y - h, -y, mirror);
            break;
        }

        /* the script entry: its first word is how far to skip, then the kind */
        cursor = (s16 *)&gEffectScriptTable[type];

        skipWords = *cursor++;
        cursor += skipWords;
        switch (*cursor++)
        {
        case FX_KIND_NOTHING:
        case FX_KIND_NOTHING_2:
            return NULL;

        case FX_KIND_SINGLE:
            /* a single effect, placed with its offsets */
            return effect_spawn_at(cursor[0], mirror ? x - cursor[1] : x + cursor[1], y + cursor[2],
                                   h + cursor[3], owner);

        case FX_KIND_SCRIPT:
            /* a script runs its commands one step at a time */
            routine = fx_script_start;
            break;

        case FX_KIND_SEQUENCE:
            /* a sequence starts its effects one after another */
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
            /* Luigi's action is the second pair in the entry */
            if (owner->part->id == PART_ID_LUIGI)
                cursor += 2;

            /* the owner's sprite and action are remembered, to go back to them */
            spriteId = owner->sprite->spriteId | ((owner->sprite->bank + 1) << 12);
            anim = owner->sprite->anim;
            owner->returnSprite = 0;
            owner->returnAction = 0;

            /* the owner plays the action of the effect */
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
            /* a strip of the owner's sprite tiles is copied */
            if (owner != NULL)
                sprite_copy_tile_strip(owner->sprite, cursor);

            return NULL;

        default:
            for (;;)
                ;
        }

        EffectTask local;
        EffectTask *task;
        EffectTask *next;

        /* the effect's task starts with the place and the script */
        local.x = x;
        local.y = y;
        local.z = h;
        local.script = cursor;
        local.owner = owner;
        local.timer = 0;
        local.fn = routine;
        routine(&local);

        /* the routine wants more frames: it becomes a task */
        if (local.fn != NULL)
        {
            task = blocking_task_add(local.fn);
            next = task->next;
            *task = local;
            task->next = next;
            return task;
        }

        break;
    }

    return NULL;
}

/* ==========================================================================
 * Effect scripts: the commands they run
 * ========================================================================== */

/* Runs commands of an effect script (enum FxOp) until one asks for a wait. */
static void fx_script_step(EffectTask *fx)
{
    for (;;)
    {
        /* the script waits while its timer runs */
        if (fx->timer > 0)
        {
            fx->timer--;
            return;
        }

        /* a wait code holds the script until its condition is true */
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

        /* the next command is read with its arguments */
        s16 *args = fx->script;
        u16 op = *args++;
        switch (op)
        {
        case FX_OP_OWNER_REMOVE:
            if (fx->owner != NULL)
            {
                ActorPart *part = fx->owner->part;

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
                battle_fade_start_background(4, args[0], args[1]);
                TaskNode *countdown = blocking_task_add(fx_dim_countdown);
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
            /* light shapes: start them, then draw circles or polygons */
            light_shape_start(args[0]);
            args++;
            break;

        case FX_OP_LIGHT_CIRCLE:
            /* a circle of light at an offset from the place */
            light_shape_draw_circle(fx->x + args[0], fx->y + args[1], fx->z + args[2], args[3]);
            args += 4;
            break;

        case FX_OP_LIGHT_POINTS:
        {
            /* the points are taken from a row of the table */
            u16 row = args[0];

            light_shape_load_points(&gEffectScriptTable[row + 2]);
            args++;
            break;
        }

        case FX_OP_LIGHT_SCALE:
            /* the polygon is scaled */
            light_shape_scale(args[0], args[1], args[2]);
            args += 3;
            break;

        case FX_OP_LIGHT_ROTATE_X:
            /* the polygon turns around the x, y or z axis */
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
            /* a polygon of light at an offset from the place */
            light_shape_draw_polygon(fx->x + args[0], fx->y + args[1], fx->z + args[2]);
            args += 3;
            break;

        case FX_OP_LIGHT_STOP:
            light_shape_stop();
            break;

        case FX_OP_PICTURE_SHOW:
            /* a picture is shown on the background */
            fx_picture_show(args[0]);
            args++;
            break;

        case FX_OP_PICTURE_REMOVE:
            fx_picture_remove();
            break;

        case FX_OP_PICTURE_SCROLL:
            /* the picture scrolls by (x, y) each frame */
            fx_picture_scroll(args[0], args[1]);
            args += 2;
            break;

        case FX_OP_PICTURE_TILES:
            /* the tiles of the picture are animated at each VBlank */
            vblank_task_add(fx_picture_copy_tiles, args);
            args += 3;
            break;

        case FX_OP_OWNER_TILES:
            /* a strip of the owner's sprite tiles is copied */
            if (fx->owner != NULL)
                sprite_copy_tile_strip(fx->owner->sprite, args);

            args += 3;
            break;

        case FX_OP_SOUND:
            play_sound(args[0], -1);
            args++;
            break;

        case FX_OP_PALETTE_ANIM_START:
        {
            /* the palette animation starts on the owner's sprite */
            Actor *owner = fx->owner;
            TaskNode *replace = late_task_add(sprite_palette_anim_replace, owner->sprite);

            replace->paletteAnim = args[0];
            args++;
            break;
        }

        case FX_OP_PALETTE_ANIM_STOP:
            /* the palette animation of the owner stops */
            sprite_palette_anim_stop(fx->owner->sprite, args[0]);
            args++;
            break;

        case FX_OP_OWNER_ACTION:
            /* the owner plays the action at once */
            sprite_set_action(fx->owner, args[1], args[0], 0);
            args += 2;
            break;

        default:
            /* any other value is an effect to spawn */
            effect_spawn_at(op, fx->x + args[0], fx->y + args[1], fx->z + args[2], fx->owner);
            args += 3;
            break;
        }

        /* the next command comes after this many frames */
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
static void fx_dim_countdown(TaskNode *task)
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
static void actor_end_fx_action(Sprite *sprite, ActorPart *part)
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

static void fx_script_start(EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_script_step;
    task->fn(task);
}

static void fx_sequence_start(EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_sequence_step;
    task->fn(task);
}

/* ==========================================================================
 * Sequences of effects and spawn lists
 * ========================================================================== */

/* Starts effects one after the other at the same place: pairs of an effect and the frames until the next
 * one. */
static void fx_sequence_step(EffectTask *task)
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

static void fx_spawn_list_start(EffectTask *task)
{
    task->timer = *task->script++;
    task->fn = fx_spawn_list_step;
    task->fn(task);
}

/* Starts the effects of a list, each when its time has come. A record is the effect, its offset (x, y,
 * h), which is mirrored with the owner, and the frames until the next one; below 0 ends the list. */
static void fx_spawn_list_step(EffectTask *fx)
{
    while (fx->timer == 0)
    {
        s16 *rec = fx->script;
        u16 type = rec[0];

        /* a dim record has no owner: it goes at its own place */
        if (type == FX_OP_DIM)
        {
            effect_spawn_at(type, rec[1], rec[2], rec[3], NULL);
        }
        else
        {
            s32 x = fx->x;
            Actor *owner = fx->owner;

            /* the x offset is mirrored when the owner faces the other way */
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

/* ==========================================================================
 * Keyframes: moving and resizing a sprite
 * ========================================================================== */

/* Moves the owner's sprite along up to three tracks of keyframes: x is the key of its offset (dx, dy,
 * last frame), y the key of its size (width, height, last frame) and z the key of its action (frame,
 * action). The objects that belong to the owner move with it. */
static void fx_keyframes_step(EffectTask *fx)
{
    /* on the first frame the three track numbers come from the script */
    if (++fx->timer == 1)
    {
        s16 *script = fx->script;

        fx->x = script[0] + 1;
        fx->y = script[1] + 1;
        fx->z = script[2] + 1;
    }

    /* the owner's sprite moves and resizes by the two tracks */
    Actor *owner = fx->owner;
    s32 timer = fx->timer;
    s32 offsetTrack = fx->x;
    s32 sizeTrack = fx->y;
    s32 actionTrack = fx->z;
    actor_apply_keyframes(owner, offsetTrack, sizeTrack);

    /* an owner that is its data's own object also moves its children and the data's record list */
    if (owner->part != NULL && &owner->part->body == owner)
    {
        for (Actor *child = owner->child; child != NULL; child = child->child)
        {
            if (child->attached)
                actor_apply_keyframes(child, offsetTrack, sizeTrack);
        }

        ActorPart *listHead = owner->part;
        ActorPart *first = listHead->link;
        if (first != NULL)
        {
            for (ActorPart *cur = first; cur != listHead; cur = cur->link)
            {
                if (cur->body.sprite != owner->sprite)
                    actor_apply_keyframes(&cur->body, offsetTrack, sizeTrack);
            }
        }
    }

    /* past the key's last frame, the track moves on to the next key */
    if (offsetTrack != 0)
    {
        const s16 *key = &gEffectScriptTable[offsetTrack + 1];

        if (key[2] < 0)
            fx->x = 0;
        else if (key[2] < timer)
            fx->x += 3;
    }

    /* the size track moves on the same way */
    if (sizeTrack != 0)
    {
        const s16 *key = &gEffectScriptTable[sizeTrack + 1];

        if (key[2] < 0)
            fx->y = 0;
        else if (key[2] < timer)
            fx->y += 3;
    }

    /* the action track sets the owner's action at its key frame */
    if (actionTrack != 0)
    {
        const s16 *key = &gEffectScriptTable[actionTrack + 1];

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

    /* when all three tracks are at their end, the effect is over */
    if (fx->x == 0 && fx->y == 0 && fx->z == 0)
        fx->fn = NULL;
}

/* A sprite (id, animation) that is gone when its animation is over. */
static void fx_sprite_start(EffectTask *task)
{
    Sprite *sprite = sprite_create(task->script[0], task->script[1], 2, 1);

    sprite_show(sprite);
    task->sprite = sprite;
    task->fn = fx_sprite_step;
    task->fn(task);
}

static void fx_sprite_step(EffectTask *task)
{
    Sprite *sprite = task->sprite;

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
static void actor_apply_keyframes(Actor *obj, u32 offsetTrack, u32 sizeTrack)
{
    Sprite *sprite = obj->sprite;

    if (sprite == NULL)
        return;

    if (offsetTrack != 0)
    {
        const s16 *offset = &gEffectScriptTable[offsetTrack + 1];

        if (sprite->flipX)
            sprite->x -= offset[0];
        else
            sprite->x += offset[0];

        sprite->y += offset[1];
    }

    if (sizeTrack != 0)
    {
        const s16 *size = &gEffectScriptTable[sizeTrack + 1];

        sprite->scaleX = size[0];
        sprite->scaleY = size[1];
    }
}

/* ==========================================================================
 * Particles: stars, fountains and spirals
 * ========================================================================== */

/* A star in a random direction from the middle, at least params[0] away. It flies toward the viewer or
 * away. */
s32 particle_starfield_init(SpriteNode *node, s16 *src, EffectTask *task)
{
    u32 rnd = mt19937_next();
    u32 elev = rnd & 0xFF;

    rnd >>= 8;
    s32 vert = elev * elev;
    s32 horiz = gSqrt(~(vert * vert));

    u32 heading = rnd & 0xFF;
    rnd >>= 8;
    s32 dirX = (horiz * (gCosineTable[heading & 0xFF] / 64)) / 256;
    s32 dirY = (horiz * (gSineTable[heading & 0xFF] / 64)) / 256;

    s32 dist = (rnd & 0xFF) + src[0];
    rnd >>= 8;
    if ((rnd & 1) != 0)
        vert = -vert;

    node->x = (dirX * dist) / 8192;
    node->y = vert * dist / 8192;
    node->z = (dirY * dist) / 8192 + src[1] * ONE_PIXEL;
    node->vx = 0;
    node->vy = 0;

    s32 t = src[2];
    node->vz = t << 8;
    node->life = 1;
    return 1;
}

void particle_starfield_step(SpriteNode *node, s16 *params, EffectTask *task)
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
s32 particle_fountain_init(SpriteNode *node, s16 *src, EffectTask *task)
{
    node->x = 0;
    node->z = 0;
    node->y = -4 * ONE_PIXEL;

    u32 rnd = mt19937_next();
    u32 riseScale = -((rnd & 0xFF) + 0x300) >> 2;
    node->vy = (src[0] * riseScale) >> 8;

    rnd >>= 8;
    u32 heading = rnd & 0xFF;
    rnd >>= 8;
    u32 speedScale = ((rnd & 0xFF) + 0x300) >> 2;
    s32 speed = (src[1] * speedScale) >> 8;
    node->vx = speed * (gCosineTable[heading & 0xFF] / 64) / 256;
    node->vz = speed * (gSineTable[heading & 0xFF] / 64) / 256;
    node->life = 1;

    return 5;
}

/* Falls and bounces to 3/4 of the height until it is slower than params[3]. */
void particle_fountain_step(SpriteNode *node, s16 *params, EffectTask *task)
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
void particle_spiral_step(SpriteNode *node, s16 *params, EffectTask *task)
{
    node->y -= node->vy;
    node->vx += node->count;
    node->vz += params[3];
    node->vy = (node->vy * params[4]) / 256;
    node->count = (node->count * params[5]) / 256;

    s16 angle = node->vz;
    s32 radius = node->vx;
    node->x = (radius * (gCosineTable[angle & 0xFF] / 64)) / 256;
    node->z = (radius * (gSineTable[angle & 0xFF] / 64)) / 256;
    node->life--;
}

/* Speed up, turn speed and life are 1 to 2 times those in params. */
s32 particle_spiral_init(SpriteNode *node, s16 *params, EffectTask *task)
{
    node->y = 0;
    u32 rnd = mt19937_next();
    node->life = (((rnd & 0xFF) + Q8(1.0)) * params[0]) >> 8;
    rnd >>= 8;
    node->vy = (((rnd & 0xFF) + Q8(1.0)) * params[1]) >> 8;

    rnd >>= 8;
    node->count = (((rnd & 0xFF) + Q8(1.0)) * params[2]) >> 8;
    node->vx = 0;
    rnd >>= 8;
    node->vz = rnd;
    return (rnd & 1) + 1;
}

/* Turns the point (a, b) by an angle of 256 to a full turn. */
static void rotate(s32 *a, s32 *b, s32 angle)
{
    s32 old = *a;

    *a = (old * (gCosineTable[angle & 0xFF] / 64) - *b * (gSineTable[angle & 0xFF] / 64)) / 256;
    *b = (*b * (gCosineTable[angle & 0xFF] / 64) + old * (gSineTable[angle & 0xFF] / 64)) / 256;
}

/* Circles in a tilted plane, slowly closing in: vx is the radius, vy the angle. */
void particle_orbit_step(SpriteNode *node, s16 *params, EffectTask *task)
{
    s32 radius = node->vx;
    s32 angle = node->vy;

    radius = (radius * 254) / 256;
    angle += 4;
    s32 x = radius * (gCosineTable[angle & 0xFF] / 64);
    s32 y = radius * (gSineTable[angle & 0xFF] / 64);
    s32 z = 0;
    rotate(&y, &z, 20);
    rotate(&z, &x, 20);

    node->x = x;
    node->y = y;
    node->z = z;
    node->vx = radius;
    node->vy = angle;
    node->life--;
}

/* ==========================================================================
 * Particle clouds: start, step and draw
 * ========================================================================== */

/* A cloud of particles. Their tiles come from a picture of the archive; they use OBJ palette 15, which is
 * given back when the last cloud has gone (gWorld->palette15Users). */
static void fx_particles_start(EffectTask *task)
{
    NodeEffectScript *script = (NodeEffectScript *)task->script;

    queue_tile_upload(2, ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[script->picture]), OBJ_TILES(832),
                      8 * TILE_SIZE_4BPP, NULL, 0);
    MEM_COPY(ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[script->picture + 1 + (gSys.gbPlayer != 0)]),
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
static void fx_particles_step(EffectTask *task)
{
    s16 *script;
    s16 kind;
    s16 view;
    Vec3 origin;
    SpriteNode *node;
    SpriteNode *prev;
    SpriteNode *next;
    u16 *oam = gSys.oamCur;

    /* the kind of particle comes from the script */
    script = task->script;
    kind = script[0];

    s16 duration = ((NodeEffectScript *)script)->duration;

    /* when the duration is over, the particles are removed */
    if (duration != 0 && duration < ++task->frame)
    {
        node = task->nodes;
        while (node != NULL)
        {
            SpriteNode *next = node->next;

            sprite_node_release(node);
            node = next;
        }

        if (gWorld->palette15Users != 0 && --gWorld->palette15Users == 0)
        {
            /* Gives OBJ palette 15 its own colors back. */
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

    /* the particle's parameters start after the header */
    script += 4;
    view = kind & 0xC0;
    kind &= 0x3F;

    /* the origin of the cloud, on the screen */
    origin.x = task->x;
    origin.y = task->y;
    origin.z = task->z;
    world_to_screen(&origin.x, &origin.y, &origin.z, 0);
    s32 ret = -1;

    /* each frame new particles are added while the timer lasts */
    while (task->timer != 0)
    {
        task->timer--;
        SpriteNode *added = sprite_node_alloc_empty();
        added->next = task->nodes;
        task->nodes = added;

        /* the init routine returns how many particles may start this frame */
        if (ret < 0)
            ret = gParticleInitFns[kind](added, script, task);
        else
            gParticleInitFns[kind](added, script, task);

        if (--ret <= 0)
            break;
    }

    /* every particle moves; dead ones are unlinked and freed */
    prev = NULL;

    for (node = task->nodes; node != NULL; node = next)
    {
        s32 depth;

        next = node->next;

        /* a living particle moves one step and gets its depth */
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

        /* the position on the screen */
        s32 x = node->x;
        s32 y = node->y;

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

        /* only particles on the screen are drawn */
        if (x >= -8 && y >= -8 && x <= SCREEN_WIDTH && y <= SCREEN_HEIGHT)
        {
            /* one small sprite per particle, in palette 15 */
            oam[0] = OAM_Y(y);
            oam[1] = OAM_X(x);
            oam[2] = OAM_PALETTE(15) | 0x340;

            /* the tile of the particle depends on its depth */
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

    /* the task goes on while particles are left */
    if (task->nodes != NULL)
        return;

    /* the last effect that uses palette 15 gives it back */
    if (--gWorld->palette15Users == 0)
    {
        /* Gives OBJ palette 15 its own colors back. */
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

/* ==========================================================================
 * Chains: links that fall to the ground
 * ========================================================================== */

/* The links fall to the ground, held together by chain_links_step. */
void chain_step_and_draw(ChainLink *links, s32 count)
{
    s32 i;

    /* each link falls; on the ground it stops */
    for (i = 0; i < count; i++)
    {
        links[i].vz -= 86;

        /* a link that reaches the ground stops there */
        if (links[i].z < 0 && links[i].vz < 0)
        {
            links[i].vx = 0;
            links[i].vy = 0;
            links[i].vz = 0;
            links[i].z = 0;
        }
    }

    /* the links are held together, then drawn */
    chain_links_step(links, count);
    OamNode *spr = gActiveObjList->oamCur;
    u32 flags = 0;

    /* the links are drawn one by one */
    for (i = 0; i < count; i++)
    {
        s32 pos[3];
        u32 bits = flags & 0x3FF;

        pos[0] = links[i].x / ONE_PIXEL;
        pos[1] = links[i].y / ONE_PIXEL;
        pos[2] = links[i].z / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        pos[0] -= 4;
        pos[1] -= 4;
        u32 pal = 1;

        if (pos[0] >= -4 && pos[1] >= -4 && pos[0] <= 244 && pos[1] <= 164)
        {
            /* 8x8 pixels */
            s32 shape = 0;
            s32 size = 0;

            /* the sprite is placed at the link */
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

/* ==========================================================================
 * Light shapes: circles and polygons
 * ========================================================================== */

/* Starts the light: a circle or polygon in one color is blended over the scene. It is BG2 with a full
 * tile of that color, seen only inside window 0; an HBlank DMA gives the window its edges for each line. */
static void light_shape_start(u16 color)
{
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
        u32 *p = (u32 *)BG_TILES(1, 512) - 1; /* the last tile of the map is of color 14 */
        for (s32 i = 0; i < 8; i++)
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
    if (gWorld->savedIrq != NULL)
    {
        gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
        u32 *out = gWorkBuf->lines.windows[gWorld->lineBuffer];
        u32 radiusSq = radius * radius;

        for (s32 row = 0; row < SCREEN_HEIGHT; row++)
        {
            s32 half = y - row;

            /* half the width of the circle on this line */
            half *= half;
            half = radiusSq - half;
            if (half <= 0)
            {
                *out++ = 0;
                continue;
            }

            half = gSqrt(half);
            s32 right = x + half;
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
    if (gWorld->savedIrq != NULL)
    {
        s32 i;
        Vec3 *points = gWorkBuf->points;
        s32 count = gWorld->pointCount;
        s32 reverseOrder = scaleX * scaleZ;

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
                Vec3 swap = points[i];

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
    if (gWorld->savedIrq != NULL)
    {
        s32 i;
        Vec3 *points = gWorkBuf->points;
        s32 count = gWorld->pointCount;
        s32 cosine = gCosineTable[angle & 0xFF] / 64;
        s32 sine = gSineTable[angle & 0xFF] / 64;

        for (i = 0; i < count; i++)
        {
            s32 y = points[i].y;
            s32 z = points[i].z;

            points[i].y = (y * cosine - z * sine) / 256;
            points[i].z = (z * cosine + y * sine) / 256;
        }

        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                Vec3 swap = points[i];

                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* The same around the y axis, but the points keep their order. */
static void light_shape_rotate_y(s32 angle)
{
    if (gWorld->savedIrq != NULL)
    {
        Vec3 *points = gWorkBuf->points;
        s32 count = gWorld->pointCount;
        s32 cosine = gCosineTable[angle & 0xFF] / 64;
        s32 sine = gSineTable[angle & 0xFF] / 64;

        for (s32 i = 0; i < count; i++)
        {
            s32 z = points[i].z;
            s32 x = points[i].x;

            points[i].z = (z * cosine - x * sine) / 256;
            points[i].x = (x * cosine + z * sine) / 256;
        }
    }
}

/* The same around the z axis. */
static void light_shape_rotate_z(s32 angle)
{
    if (gWorld->savedIrq != NULL)
    {
        s32 i;
        Vec3 *points = gWorkBuf->points;
        s32 count = gWorld->pointCount;
        s32 cosine = gCosineTable[angle & 0xFF] / 64;
        s32 sine = gSineTable[angle & 0xFF] / 64;

        for (i = 0; i < count; i++)
        {
            s32 x = points[i].x;
            s32 y = points[i].y;

            points[i].x = (x * cosine - y * sine) / 256;
            points[i].y = (y * cosine + x * sine) / 256;
        }

        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                Vec3 swap = points[i];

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
    Vec3 cur;
    u8 *ends; /* [0] in window 0, [2] in window 1 */

    /* without a saved interrupt there is nothing to draw */
    if (gWorld->savedIrq == NULL)
        return;

    /* the two line tables take turns */
    gWorld->lineBuffer ^= 1;
    u8 *rows = (u8 *)gWorkBuf->lines.windows[gWorld->lineBuffer];
    Vec3 *points = gWorkBuf->points;
    u32 count = gWorld->pointCount;
    gMemFill(-1, rows, SCREEN_HEIGHT * 4);
    Vec3 *point = points + count - 1;

    /* the polygon is closed: its last point comes first */
    Vec3 *screen = &cur;
    screen->x = point->x / ONE_PIXEL + x;
    screen->y = point->y / ONE_PIXEL + y;
    screen->z = point->z / ONE_PIXEL + z;
    gWorld->battleMap->world_to_screen(&screen->x, &screen->y, &screen->z, 0);

    /* each edge goes from the previous point to this one */
    while (count-- != 0)
    {
        s32 y1;
        s32 x1;
        s32 y0;
        s32 x0;

        point = points++;
        s32 prevX = cur.x;
        s32 prevY = cur.y;

        screen = &cur;
        screen->x = point->x / ONE_PIXEL + x;
        screen->y = point->y / ONE_PIXEL + y;
        screen->z = point->z / ONE_PIXEL + z;
        gWorld->battleMap->world_to_screen(&screen->x, &screen->y, &screen->z, 0);

        /* the edge runs from its upper end to its lower end; the side is noted */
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

        /* only edges that reach into the screen are drawn */
        if (y1 > 0 && y0 < SCREEN_HEIGHT)
        {
            s32 err;
            s32 step;
            s32 dx = x1 - x0;

            y1++;
            s32 dy = y1 - y0;

            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }

            /* an edge that starts above the screen is walked down to the top */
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

            /* the edge is cut at the bottom of the screen */
            if (y1 > SCREEN_HEIGHT)
                y1 = SCREEN_HEIGHT;

            /* one step for each line of the screen the edge covers */
            for (y1 -= y0; --y1 != 0;)
            {
                u8 column;

                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }

                /* the column is kept inside the screen */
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

/* ==========================================================================
 * The battle map and pictures on BG2
 * ========================================================================== */

/* The path holds the offset (x, y) and the frames until the next one; below 0 puts the map back. */
static void fx_move_map_step(EffectTask *task)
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
 * and those for the Game Boy Player. The colors it replaces are saved. */
static void fx_picture_show(u32 index)
{
    gWorld->shownPicture = index;
    queue_tile_upload(2, ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[index]), BG_TILES(1, 0), -1, NULL,
                      0);

    u32 *end = (u32 *)gEffectPictures + gEffectPictureIds[index + 3];
    u32 *start = (u32 *)gEffectPictures + gEffectPictureIds[index + 2];
    s32 palSize = *end - *start;
    MEM_COPY(BG_PALETTE(8), gWorkBuf->savedPalettes[24], palSize);
    MEM_COPY(ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[index + 2 + (gSys.gbPlayer != 0)]),
             BG_PALETTE(8), palSize);

    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / PALETTE_SIZE)) & 0xFF00;
    vblank_task_add(fx_picture_load_map, NULL);
}

/* Takes the picture away and brings the colors back. */
static void fx_picture_remove(void)
{
    u32 picture = gWorld->shownPicture;
    u32 *end = (u32 *)gEffectPictures + gEffectPictureIds[picture + 3];
    u32 *start = (u32 *)gEffectPictures + gEffectPictureIds[picture + 2];
    s32 palSize = *end - *start;
    u16 *bgPal = BG_PALETTE(8);
    MEM_COPY(gWorkBuf->savedPalettes[24], bgPal, palSize);

    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    gSys.bgPalDirty |= (0xFF00 >> (8 - palSize / PALETTE_SIZE)) & 0xFF00;

    TaskNode *scroll = gWorld->scrollBlock;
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

/* ==========================================================================
 * Affine matrix of a turned square (not used)
 * ========================================================================== */

/* Not used: the affine matrix of a square turned in space. Its angles and scales are never set. */
void build_corner_affine_inverse(void)
{
    s32 spin;
    s32 turn;
    s32 yaw;
    s32 scaleX, scaleY;
    s32 tilt;
    s32 ox, ux, vx;
    s32 oy, uy, vy;
    s32 oz, uz, vz;

    /* the square: o is one corner, u and v are its two edges */
    ox = -0x800;
    oy = -0x800;
    oz = 0;
    ux = 0x800;
    uy = 0;
    uz = 0;
    vx = 0;
    vy = 0x800;
    vz = 0;

    /* the square is turned around the axes, spin first */
    rotate_unscaled(&ox, &oy, spin);
    rotate_unscaled(&ux, &uy, spin);
    rotate_unscaled(&vx, &vy, spin);
    rotate_unscaled(&oy, &oz, tilt);
    rotate_unscaled(&uy, &uz, tilt);
    rotate_unscaled(&vy, &vz, tilt);

    /* the turn is reduced by the spin */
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

    /* the edges of the square, scaled, give the matrix */
    a = (ux - ox) * scaleX / 256;
    b = (uy - ox) * scaleY / 256;
    c = (vx - ox) * scaleX / 256;
    d = (vy - ox) * scaleY / 256;
    det = (a * d - b * c) / 256;

    /* the inverse matrix, in 4.12 fixed point, if its values fit */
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

    /* the matrix goes into the next free affine slot */
    slot = gWorld->affineNext--;
    OamAffineParams *affine = &gSys.affine[gSys.oamBank][slot];
    affine->pa = pa;
    affine->pb = pb;
    affine->pc = pc;
    affine->pd = pd;
}

/* ==========================================================================
 * Setup of orbits, chains and light points
 * ========================================================================== */

s32 particle_orbit_init(SpriteNode *node, s16 *params, EffectTask *task)
{
    node->vx = 0x190;
    node->vy = -task->timer;
    node->life = 500;
    return 1;
}

/* Links of a chain, all at (x, y, z); the first one is fixed. */
ChainLink *chain_create(s32 count, s32 x, s32 y, s32 z)
{
    ChainLink *links;

    links = heap_alloc_block(HEAP_EWRAM, count * sizeof(ChainLink), "yBtB");

    for (s32 i = 0; i < count; i++)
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
    if (gWorld->savedIrq != NULL)
    {
        Vec3 *points = gWorkBuf->points;
        s32 count = *stream++;

        gWorld->pointCount = count;

        for (s32 i = 0; i < count; i++)
        {
            points[i].x = *stream++ * ONE_PIXEL;
            points[i].y = *stream++ * ONE_PIXEL;
            points[i].z = *stream++ * ONE_PIXEL;
        }
    }
}

static void light_shape_move(s32 dx, s32 dy, s32 dz)
{
    if (gWorld->savedIrq != NULL)
    {
        Vec3 *points = gWorkBuf->points;
        s32 count = gWorld->pointCount;

        for (s32 i = 0; i < count; i++)
        {
            points[i].x += dx * ONE_PIXEL;
            points[i].y += dy * ONE_PIXEL;
            points[i].z += dz * ONE_PIXEL;
        }
    }
}

/* ==========================================================================
 * Moving the battle map along a path
 * ========================================================================== */

/* Shakes or moves the battle map along a path, unless another effect does it already. */
static void fx_move_map_start(EffectTask *task)
{
    if (gWorld->mapMoves)
    {
        task->fn = NULL;
    }
    else
    {
        gWorld->mapMoves = 1;
        s16 *path = task->script;
        task->x = 0;
        task->y = 0;
        task->timer = *path++;
        task->script = path;
        task->fn = fx_move_map_step;
    }
}

/* ==========================================================================
 * Pictures: loading, scrolling and animating
 * ========================================================================== */

static void fx_picture_load_map(TaskNode *task)
{
    u32 picture = gWorld->shownPicture;
    u32 *src = (u32 *)ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[picture + 1]);
    u32 *map = BG_MAP(30);

    for (s32 i = 0; i < BG_MAP_SIZE / 4; i++)
        map[i] = src[i] + TWICE(TILEMAP_PALETTE(8));

    task->fn = NULL;
}

/* Lets the picture scroll by (x, y) a frame, in 8.8 fixed point. */
static void fx_picture_scroll(s32 x, s32 y)
{
    TaskNode *block = gWorld->scrollBlock;

    if (block == NULL)
        block = blocking_task_add(fx_picture_scroll_step);

    block->x = x;
    block->y = y;
    block->timer = REG_BUF_BG2HOFS << 8;
    block->step = REG_BUF_BG2VOFS << 8;
    gWorld->scrollBlock = block;
}

static void fx_picture_scroll_step(TaskNode *task)
{
    task->timer += task->x;
    task->step += task->y;
    REG_BUF_BG2HOFS = task->timer / 256;
    REG_BUF_BG2VOFS = task->step / 256;
}

/* Moves some of the picture's tiles, to animate it; clears them when `first` is below 0. */
static void fx_picture_copy_tiles(TaskNode *task)
{
    TileStrip *strip = task->obj;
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
static void sprite_copy_tile_strip(Sprite *obj, void *args)
{
    TileStrip *strip = args;

    if (obj == NULL)
        return;

    u8 *dst = obj->tiles;
    if (dst == NULL)
        return;

    s32 size = strip->count * 32;
    s32 first = strip->first * 32;
    s32 second = strip->second * 32;

    if (first < 0)
    {
        gMemFill(0, dst + second, size);
    }
    else
    {
        MEM_COPY(dst + first, dst + second, size);
    }
}
