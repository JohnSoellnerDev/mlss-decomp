#include "global.h"
#include "ram_routines.h"

struct SpriteEntry
{
    u8 filler0[0x12];
    u8 flags;
};

struct SpriteObj
{
    u8 filler0[0x08];
    struct SpriteEntry *entry;
    u8 filler0C[0x28 - 0x0C];
    struct SpriteObj *main;
    struct SpriteObj *owner;
    struct SpriteObj *child;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct SpriteObj *obj);
    u8 filler50[0x9C - 0x50];
    u32 mode;
    u32 unkA0;
    u32 phaseTimer;
    u32 phase;
    u16 timer;
    u16 timer2;
    u8 fillerB0[0x113 - 0xB0];
    u8 unk113;
};

/*
 * A screen wipe (iris) task: iris_timer_step redraws the window shape each frame from
 * framesLeft and duration, and the task ends (calling release) when framesLeft runs out.
 */
struct ShapeTask
{
    u8 filler0[0x18];
    void *cls;
    void *buffer;           /* the shape's vertices (struct WipeVertex), or -1 when it failed */
    void (*release)(u32 arg);
    u32 releaseArg;         /* also the shape's own data: (x, y, radius) or a vertex callback */
    u8 filler28[0x32 - 0x28];
    u8 vertexCount;
    u8 kind;                /* the shape; each comes in a pair that runs in opposite directions */
    u8 filler34[0x40 - 0x34];
    s16 framesLeft;
    u16 duration;
};

/* A vertex of a wipe shape, in 8.8 fixed-point screen coordinates. */
struct WipeVertex
{
    s32 x;
    s32 y;
};

#define WIPE_VERTS(task) ((struct WipeVertex *)(task)->buffer)

void stop_dma_channel(void);
void heap_free(void *p);
void task_remove(void *node, u32 kind);

extern const u8 gShapeTaskClass[];

/* sprite_release, for iris_timer_step to inline. */
static inline void shape_task_release(struct ShapeTask *obj, u32 freeMem)
{
    obj->cls = (void *)gShapeTaskClass;
    if (obj->buffer != (void *)-1)
    {
        stop_dma_channel();
        if (obj->buffer != NULL)
        {
            heap_free(obj->buffer);
        }
        if (obj->release != NULL)
        {
            obj->release(obj->releaseArg);
        }
    }
    task_remove(obj, freeMem);
}

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 160
#define FX8(n) ((n) << 8)

extern u8 gUnk_03000ED0;
extern u32 gUnk_03000F6C;
extern const u8 gShapeTaskClass[];
extern const u8 gHeapTagKindSpriteBuf[];

void task_insert(void *node, u8 kind, u32 data);
u32 start_window_buffer(u32 a, u32 b);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void sprite_release(struct ShapeTask *obj, u32 freeMem);
void iris_timer_step(struct SpriteObj *obj);
void sprite_set_action(struct SpriteObj *obj, u32 action, u32 arg, u32 extra);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct SpriteObj *owner);
void set_anim_10_spawn_child_random(struct SpriteObj *obj);
void set_anim_14_spawn_child(struct SpriteObj *obj);
void set_slot_value(u32 id, s32 value);
void obj_release(struct SpriteObj *obj);
void stop_dma_channel(void);
void heap_free(void *p);
void task_remove(void *node, u32 kind);
void anim_15_place_2a58(struct SpriteObj *obj);
void anim_13_place_29d2(struct SpriteObj *obj);
void start_child_at_main(struct SpriteObj *obj);
void place_child_and_clear(struct SpriteObj *obj);
void wait_child_then_pass_mode(struct SpriteObj *obj);
void set_anim_f_place(struct SpriteObj *obj);
void random_anim_by_mode(struct SpriteObj *obj);
void timer2_anim0(struct SpriteObj *obj);
void anim0_count(struct SpriteObj *obj);
void start_phase_anim_d(struct SpriteObj *obj);
void phase_step(struct SpriteObj *obj);
void wait_child_anim12(struct SpriteObj *obj);
void unlink_actor_pair(struct SpriteObj *obj);
void timer_spawn_child_402f(struct SpriteObj *obj);
void spawn_child_4030_with_nodes(struct SpriteObj *obj);
void set_anim_by_alt_flag(struct SpriteObj *obj);
void timer_anim_5_or_9(struct SpriteObj *obj);
void anim16_timer6_mode0(struct SpriteObj *obj);
void countdown_set_anim_0b_place_part(struct SpriteObj *obj);
void anim_d_flagged(struct SpriteObj *obj);
void spawn_child_4059_moving(struct SpriteObj *obj);
void toggle_mode_until_timer_done(struct SpriteObj *obj);
void obj_list_remove(struct SpriteObj *obj);
u32 lookup_slot(struct SpriteObj *obj, u32 arg);
u32 mt19937_next(void);

/* A sprite parked in one of the world's two slots (update_slot_sprites); bit n of palMask set:
   it uses OBJ palette n. */
struct SlotSprite
{
    u8 filler0[0x13];
    u8 unk13;
    u16 palMask;
};

struct SlotHero
{
    u8 filler0[0x10];
    struct SlotSprite *sprite;
    u8 filler14[0x11E - 0x14];
    u16 unk11E;
};

struct SlotWorld
{
    u8 filler0[0x70];
    struct SlotHero *heroA;
    struct SlotHero *heroB;
    u8 filler78[0x220 - 0x78];
    struct SlotSprite *slots[2];
};

/* FrameSpr.flags12 bit by bit */
struct SprFlags12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hidden : 1;
    u8 hi : 2;
} __attribute__((packed));

/* The sprite an actor draws with (FrameActor.spr). */
struct FrameSpr
{
    s16 x;
    s16 y;
    u16 h4;
    u16 h6;
    u16 h8;
    u16 hA;
    u16 hC;
    u8 filler0E[0x11 - 0x0E];
    u8 lo11 : 6;
    u8 flip6 : 1;
    u8 flip7 : 1;
    u8 flags12;     /* struct SprFlags12 */
    u8 filler13[0x16 - 0x13];
    u16 anim;
    u8 filler18[0x1E - 0x18];
    u8 bank : 4;
    u8 hi1E : 4;
    u8 filler1F;
    u8 b20;
    u8 b21;
    u8 filler22;
    u8 b23;
};

struct FrameHero;

struct FrameLink
{
    u8 filler0[0x1C];
    u8 flags1C;
};

/* An actor: a node of gWorld's draw list (list78), also embedded at +8 in each hero. */
struct FrameActor
{
    struct FrameActor *next;
    u32 unk4;
    struct FrameSpr *spr;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
    struct FrameHero *owner;
    u8 filler2C[0x30 - 0x2C];
    struct FrameActor *link30;      /* the children (chained by their own link30) */
    u8 filler34[0x38 - 0x34];
    s32 savedX;
    s32 savedY;
    s32 savedZ;
    u8 filler44[0x75 - 0x44];
    u8 depth75;
    u8 filler76[0x79 - 0x76];
    u8 flags79;
    u8 filler7A[0xC7 - 0x7A];
    u8 stepXC7;
    u8 fillerC8[0xDC - 0xC8];
    u16 *stateDC;
    u8 fillerE0[0xE4 - 0xE0];
    s16 sE4;
    u8 fillerE6[0xE8 - 0xE6];
    struct FrameLink *linkE8;
    u8 fillerEC[0xEE - 0xEC];
    s16 sEE;
    u8 fillerF0[0x10A - 0xF0];
    u8 step10A;
    u8 filler10B[0x116 - 0x10B];
    u16 flags116;
};

/* A hero (gWorld->groups): a ring of heroes chained by next, with its own actor at +8. */
struct FrameHero
{
    struct FrameHero *next;
    u32 unk4;
    struct FrameActor actor;
};

struct FrameRec
{
    u8 flags;
    u8 filler1[0x1C - 1];
};

struct FrameRecTable
{
    u8 filler0[0x2C];
    struct FrameRec *recs;
};

/* gWorld as sprite_frame_update sees it. */
struct FrameWorld
{
    u8 filler0[0x0A];
    u8 lo2 : 2;
    u8 heldA : 2;
    u8 heldB : 2;
    u8 hiA : 2;
    u8 fillerB;
    u8 flagsC;
    u8 fillerD[0x14 - 0x0D];
    u16 recMask;
    u8 filler16[0x58 - 0x16];
    struct FrameHero *groups[8];    /* 6 and 7 are the two heroes */
    struct FrameActor *list78;
    u8 filler7C[0x200 - 0x7C];
    struct FrameSpr *sprites[8];
    u8 filler220[0x248 - 0x220];
    struct FrameRecTable *recTable;
    void *screen24C;
};

#define FRAME_WORLD ((struct FrameWorld *)gWorld)

/* gAnimStepTable: (dx, dy, until) triples, the step to add until the frame counter passes `until`;
   until == -1 ends the table. */
extern const s16 gAnimStepTable[];
void obj_bind_slots(struct FrameSpr *spr);
void write_screen_entry(void *screen, struct FrameActor *actor);

/* gUnk_03000BD4: bits 1-2 nonzero selects the alternate palettes */
struct PalMode
{
    u8 b0 : 1;
    u8 alt : 2;
    u8 rest : 5;
};

u8 test_flag(u8 *table, u8 *tableB, u16 id);
extern u32 gUnk_03000FC0;
extern u8 gUnk_03000BD4;
extern struct SlotWorld *gWorld;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000280[];
extern u8 *gMemRoutines;
extern u8 iwram_fill[];
extern u8 iwram_copy[];

/* Once the entry's flag 8 is set, plays sprite action 0 and clears the callback so the sprite stops running it. */
void anim0_clear_cb_if_active_c(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->callback = NULL;
    }
}

/* Counts down timer2; each time it runs out, sets slot 0x54 to -1 and reloads it with 10. If the sprite's
 * entry has flag 8, switches to action 0xD and hands over to timer2_anim0. */
void timer2_anim_d(struct SpriteObj *obj)
{
    s32 remaining;

    remaining = obj->timer2 - 1;
    obj->timer2 = remaining;
    if ((remaining << 16) <= 0)
    {
        set_slot_value(0x54, -1);
        obj->timer2 = 0xA;
    }
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->callback = timer2_anim0;
    }
}

/* State handler for a muzzle object: releases it once its child object is gone. */
void remove_if_no_child(struct SpriteObj *obj)
{
    if (obj->child == NULL)
    {
        obj_release(obj);
    }
}

/* Empty state for linked actors: the link is already dropped, so the object's update does nothing. */
void actor_link_anim_steps(struct SpriteObj *obj)
{
}

/* Hands the sprite over to anim_15_place_2a58 as its callback. Returns 1. */
u32 sub_08079FC8(struct SpriteObj *obj)
{
    obj->callback = anim_15_place_2a58;
    return 1;
}

/* Hands the sprite over to anim_13_place_29d2 as its callback. Returns 1. */
u32 sub_08079FD4(struct SpriteObj *obj)
{
    obj->callback = anim_13_place_29d2;
    return 1;
}

/* Arms the state that starts the child at the main sprite (start_child_at_main); returns 1 (done). */
u32 sub_08079FE0(struct SpriteObj *obj)
{
    obj->callback = start_child_at_main;
    return 1;
}

/* Sets the sprite's callback to place_child_and_clear, which places the child's effect and releases it on the next run; returns 1. */
u32 sub_08079FEC(struct SpriteObj *obj)
{
    obj->callback = place_child_and_clear;
    return 1;
}

/* Part step: hands the sprite to wait_child_then_pass_mode (wait for its child, then pass on the mode) and reports the step done (1). */
u32 sub_08079FF8(struct SpriteObj *obj)
{
    obj->callback = wait_child_then_pass_mode;
    return 1;
}

/* Hands the sprite over to set_anim_f_place as its callback (plays the place animation); returns 1. */
u32 sub_0807A004(struct SpriteObj *obj)
{
    obj->callback = set_anim_f_place;
    return 1;
}

/* Hands the sprite over to random_anim_by_mode as its callback. Returns 1. */
u32 sub_0807A010(struct SpriteObj *obj)
{
    obj->callback = random_anim_by_mode;
    return 1;
}

/* Tries to find a free slot for obj with lookup_slot. If none is found, takes obj off its list, clears
 * slot 0xE3, spawns effect 0x2AA6 at obj's position (pixels), releases obj, and sets its main object's
 * phase timer to 1 and unk113 to 1. Returns -1 in that case, else the slot lookup's result. */
u32 check_and_place(struct SpriteObj *obj, u32 slot)
{
    u32 result;

    result = lookup_slot(obj, slot);
    if (result != 0)
    {
        return result;
    }
    obj_list_remove(obj);
    set_slot_value(0xE3, -1);
    effect_spawn_at(0x2AA6, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    obj_release(obj);
    obj->main->phaseTimer = 1;
    obj->main->unk113 = 1;
    return -1;
}

/* Plays effect 0x2AA6 at the child's position, releases the child, clears the object's callback, plays slot 0x55 off, and clears the mode counter gUnk_03000ED0 (see mode_counter_tick). */
void place_child_and_clear(struct SpriteObj *obj)
{
    struct SpriteObj *child = obj->child;

    effect_spawn_at(0x2AA6, child->posX / 0x100, child->posY / 0x100, child->posZ / 0x100, child);
    obj_release(obj->child);
    obj->callback = NULL;
    set_slot_value(0x55, -1);
    gUnk_03000ED0 = 0;
}

/* Releases the sprite object when its entry has flag 8 (active); otherwise leaves it alone. */
void remove_if_active(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        obj_release(obj);
    }
}

/* If the sprite's entry has flag 8, start its animation for the side picked at random
 * (gUnk_03000F6C: 0 gives animation 3, 1 gives animation 8), with a 6-frame timer after which
 * timer_anim_5_or_9 chooses the next animation. */
void set_anim_3_or_8(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        if (gUnk_03000F6C == 0)
        {
            sprite_set_action(obj, 3, 0x4029, 0);
        }
        else
        {
            sprite_set_action(obj, 8, 0x4029, 0);
        }
        obj->timer = 6;
        obj->callback = timer_anim_5_or_9;
    }
}

/* Without a child, drops the callback. Otherwise takes action 0x11 and hands the object's mode to
   the child, whose callback then sets its animation from the alt flag. */
void wait_child_then_pass_mode(struct SpriteObj *obj)
{
    if (obj->child == NULL)
    {
        obj->callback = NULL;
    }
    else
    {
        sprite_set_action(obj, 0x11, 0, 0);
        obj->callback = wait_child_anim12;
        obj->child->unkA0 = obj->mode;
        obj->child->callback = set_anim_by_alt_flag;
    }
}

/* Plays the place animation (action 0xF), spawns effect 0x2A8B at the object's position,
   clears sound slot 0x119, and hands the object on to set_anim_10_spawn_child_random. */
void set_anim_f_place(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0xF, 0, 0);
    effect_spawn_at(0x2A8B, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    set_slot_value(0x119, -1);
    obj->callback = set_anim_10_spawn_child_random;
}

/* Animation step for a sprite whose entry has flag 0x08: plays the action after its current phase
   (phase + 5), waits 20 frames, then hands over to spawn_child_4030_with_nodes. */
void anim_from_phase_plus5(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, obj->phase + 5, 0, 0);
        obj->timer = 0x14;
        obj->callback = spawn_child_4030_with_nodes;
    }
}

/* Starts the place animation (action 0x15), spawns effect 0x2A58 at the object's position (in whole
   units, /0x100), and hands the object on to anim16_timer6_mode0. */
void anim_15_place_2a58(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0x15, 0, 0);
    effect_spawn_at(0x2A58, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    obj->callback = anim16_timer6_mode0;
}

/* Starts sprite action 0x13, spawns effect 0x29D2 at the object's position (in whole pixels), sets
 * slot 0x10C, and hands the object to set_anim_14_spawn_child as its callback. */
void anim_13_place_29d2(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0x13, 0, 0);
    effect_spawn_at(0x29D2, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
    set_slot_value(0x10C, -1);
    obj->callback = set_anim_14_spawn_child;
}

/* Counts timer2 down; each time it runs out it clears slot 0x54 and restarts it at 10 frames.
   Once the entry's pose reports flag 8, switches to sprite action 0 and unlinks the pair. */
void timer2_anim0(struct SpriteObj *obj)
{
    s32 left;

    left = obj->timer2 - 1;
    obj->timer2 = left;
    if ((left << 16) <= 0)
    {
        set_slot_value(0x54, -1);
        obj->timer2 = 0xA;
    }
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->callback = unlink_actor_pair;
    }
}

/* Picks a random mode (0-3), stores it in obj->mode and starts the sprite action for it
   (7, 8, 9 or 0xA). Then it arms a 4-frame countdown that places the part, and clears slot 0x42. */
void random_anim_by_mode(struct SpriteObj *obj)
{
    s32 rnd;
    s32 mode;

    rnd = mt19937_next();
    obj->mode = mode = rnd & 3;
    switch (mode)
    {
    case 0:
        sprite_set_action(obj, 7, 0, 0);
        break;
    case 1:
        sprite_set_action(obj, 8, 0, 0);
        break;
    case 2:
        sprite_set_action(obj, 9, 0, 0);
        break;
    default:
        sprite_set_action(obj, 0xA, 0, 0);
        break;
    }
    obj->callback = countdown_set_anim_0b_place_part;
    obj->timer = 4;
    set_slot_value(0x42, -1);
}

/* While the sprite's entry has flag 8 set, counts its timer down; when it runs out, switches the
   sprite to animation 9 if the side picked at random (gUnk_03000F6C, 0 or 1) is 1, else to animation 5,
   and hands over to anim_d_flagged. */
void timer_anim_5_or_9(struct SpriteObj *obj)
{
    s32 timer;

    if (obj->entry->flags & 8)
    {
        timer = obj->timer - 1;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            if (gUnk_03000F6C == 0)
            {
                sprite_set_action(obj, 5, 0x4029, 0);
            }
            else
            {
                sprite_set_action(obj, 9, 0x4029, 0);
            }
            obj->callback = anim_d_flagged;
        }
    }
}

/* Waits until the child sprite has finished (its callback is cleared). Then this sprite plays
 * action 0x12 and switches to anim0_count. */
void wait_child_anim12(struct SpriteObj *obj)
{
    if (obj->child->callback == NULL)
    {
        sprite_set_action(obj, 0x12, 0, 0);
        obj->callback = anim0_count;
    }
}

/* Sprite callback after anim_15_place_2a58: once the entry's flag 8 is set, plays action 0x16,
   sets a 6-frame timer and the mode to 0, and hands the object to timer_spawn_child_402f. */
void anim16_timer6_mode0(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0x16, 0, 0);
        obj->timer = 6;
        obj->mode = 0;
        obj->callback = timer_spawn_child_402f;
    }
}

/* Once the sprite's entry has flag 8 set, plays animation 0xD (with arg 0x4029) and hands over to
   start_phase_anim_d. */
void anim_d_flagged(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0xD, 0x4029, 0);
        obj->callback = start_phase_anim_d;
    }
}

void anim0_count(struct SpriteObj *obj)
{
    /* Once the entry's active flag is set, plays sprite action 0 and clears the callback.
       Also bumps the mode counter gUnk_03000ED0 (see mode_counter_tick). */
    if (obj->entry->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->callback = NULL;
        gUnk_03000ED0++;
    }
}

/* Starts the phase animation (action 0xD, arg 0x4029) and hands the sprite over to phase_step,
 * with the phase timer and the phase count both reset to 0. */
void start_phase_anim_d(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0xD, 0x4029, 0);
    obj->callback = phase_step;
    obj->phaseTimer = 0;
    obj->phase = 0;
}

/*
 * Callback of the phase animation (anim 0xD). phaseTimer counts down; each time it runs out, a moving
 * child is spawned, the sound slot 0x86 is set and phase advances. After the sixth phase a sprite
 * with entry flag 8 switches to toggle_mode_until_timer_done, using anim 0xA or 6 by the side in
 * gUnk_03000F6C.
 */
void phase_step(struct SpriteObj *obj)
{
    s32 ticks;
    s32 nextPhase;

    ticks = obj->phaseTimer - 1;
    obj->phaseTimer = ticks;
    if (ticks <= 0)
    {
        spawn_child_4059_moving(obj);
        set_slot_value(0x86, -1);
        obj->phaseTimer = 6;
        nextPhase = obj->phase + 1;
        obj->phase = nextPhase;
        if (nextPhase > 5)
        {
            if (obj->entry->flags & 8)
            {
                if (gUnk_03000F6C == 0)
                {
                    sprite_set_action(obj, 6, 0x4029, 0);
                }
                else
                {
                    sprite_set_action(obj, 0xA, 0x4029, 0);
                }
                obj->callback = toggle_mode_until_timer_done;
            }
        }
    }
}

/*
 * Starts a screen wipe task of the given shape that runs for duration frames: opens the
 * window buffer, allocates the shape's vertex buffer (filling in the vertices that never move:
 * screen corners and edge midpoints) and draws the first frame. Kinds 0-1 are a 10-point
 * shape, 2-3 a diamond, 4-5 a rectangle, 6-7 and 8-9 4-point shapes, 10-15 shapes drawn
 * without vertices, and 16-17 a polygon from the callback in releaseArg (called with -1 for
 * its vertex count). If the window buffer can't be had, the task is released at once.
 */
struct ShapeTask *spawn_kind_sprite(struct ShapeTask *obj, u8 taskKind, u32 taskData, u8 kind, u16 duration, u32 releaseArg, u32 window, u32 windowArg, void (*release)(u32 arg))
{
    task_insert(obj, taskKind, taskData);
    obj->cls = (void *)gShapeTaskClass;
    if ((u8)start_window_buffer(window, windowArg) == 0)
    {
        obj->buffer = (void *)-1;
        if (obj != NULL)
        {
            sprite_release(obj, 3);
        }
        return obj;
    }
    obj->buffer = NULL;
    obj->kind = kind;
    obj->duration = duration;
    obj->release = release;
    obj->releaseArg = releaseArg;
    switch (kind)
    {
    case 0:
    case 1:
        obj->vertexCount = 10;
        obj->buffer = heap_alloc_raw(1, 10 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 2:
    case 3:
        /* diamond: the edge midpoints, the others move */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[1].y = 0;
        WIPE_VERTS(obj)[3].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[5].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].x = 0;
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 4:
    case 5:
        /* rectangle: the corners and one coordinate of each edge midpoint */
        obj->vertexCount = 8;
        obj->buffer = heap_alloc_raw(1, 8 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[1].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT / 2);
        WIPE_VERTS(obj)[4].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[4].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[5].x = FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(obj)[6].x = 0;
        WIPE_VERTS(obj)[6].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[7].y = FX8(SCREEN_HEIGHT / 2);
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 6:
    case 7:
        /* three corners fixed, vertex 1 sweeps round */
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        WIPE_VERTS(obj)[0].x = 0;
        WIPE_VERTS(obj)[0].y = 0;
        WIPE_VERTS(obj)[2].x = FX8(SCREEN_WIDTH);
        WIPE_VERTS(obj)[2].y = FX8(SCREEN_HEIGHT);
        WIPE_VERTS(obj)[3].x = 0;
        WIPE_VERTS(obj)[3].y = FX8(SCREEN_HEIGHT);
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 8:
    case 9:
        obj->vertexCount = 4;
        obj->buffer = heap_alloc_raw(1, 4 * sizeof(struct WipeVertex), gHeapTagKindSpriteBuf);
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
        obj->framesLeft = duration;
        iris_timer_step((struct SpriteObj *)obj);
        break;
    case 16:
    case 17:
        obj->vertexCount = ((u8 (*)(s32))obj->releaseArg)(-1);
        obj->buffer = heap_alloc_raw(1, obj->vertexCount << 3, gHeapTagKindSpriteBuf);
        obj->framesLeft = duration;
        ((u32 (*)(struct SpriteObj *))iris_timer_step)((struct SpriteObj *)obj);
        return obj;
    default:
        return obj;
    }
    return obj;
}

void clip_edges_to_lines(struct WipeVertex *pts, s32 count);
void fill_iris_spans(s32 cx, s32 cy, s32 scale, s32 radius);
extern s16 gShapeTable[];
/* Corner (a, b) rotated by the 256-step angle ang, in 1/256 pixels. */
#define WIPE_ROT_X(a, b, ang) ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

/* Redraws the wipe shape for the frame, or releases the task when framesLeft runs out.
   Not matching yet: in cases 0/1 the original sets up the gShapeTable pointer before the angle
   and tests cos / 64 and sin / 64 on the copy; here the angle comes first and the tests use the
   loaded value. With that, the buffer pointer shared by cases 0/1 and 8/9 loses the r10 it has
   in the original to the vertexCount pointer and is spilled, so cases 8/9 keep r / 8 in ip
   instead of on the stack (12-byte frame instead of 20, other registers shifted). */
NONMATCH("asm/code_08079F40/iris_timer_step.s", void iris_timer_step(struct SpriteObj *self))
{
    struct ShapeTask *task = (struct ShapeTask *)self;
    s32 i;

    if (--task->framesLeft == -1)
    {
        if (task != NULL)
            shape_task_release(task, 3);
        return;
    }

    switch (task->kind)
    {
    case 0:
    case 1:
    {
        s32 t;
        s32 scale;

        if (task->kind == 1)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t << 6, task->duration);
        if (task->kind == 0)
            t = -t;
        for (i = 0; i < task->vertexCount; i++)
        {
            s32 x, y, px, py;
            u8 angle = t * 3;

            x = gShapeTable[i * 2];
            y = gShapeTable[i * 2 + 1];
            px = x;
            py = y;
            if (angle != 0)
            {
                px = WIPE_ROT_X(x, y, angle) / 256;
                py = WIPE_ROT_Y(x, y, angle) / 256;
            }
            px *= scale;
            py *= scale;
            px += FX8(SCREEN_WIDTH / 2);
            py += FX8(SCREEN_HEIGHT / 2);
            WIPE_VERTS(task)[i].x = px;
            WIPE_VERTS(task)[i].y = py;
        }
        clip_edges_to_lines(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case 2:
    case 3:
    {
        s32 t;
        s32 x, y;
        struct WipeVertex *v;

        if (task->kind == 2)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_WIDTH / 2), task->duration);
        y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_HEIGHT / 2), task->duration);
        v = WIPE_VERTS(task);
        v[0].x = x;
        v[0].y = y;
        v[2].x = FX8(SCREEN_WIDTH) - x;
        v[2].y = y;
        v[4].x = FX8(SCREEN_WIDTH) - x;
        v[4].y = FX8(SCREEN_HEIGHT) - y;
        v[6].x = x;
        v[6].y = FX8(SCREEN_HEIGHT) - y;
        clip_edges_to_lines(v, task->vertexCount);
        break;
    }
    case 4:
    case 5:
    {
        s32 t;
        s32 x, y;
        struct WipeVertex *v;

        if (task->kind == 4)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_WIDTH / 2), task->duration);
        y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * FX8(SCREEN_HEIGHT / 2), task->duration);
        v = WIPE_VERTS(task);
        v[1].y = y;
        v[3].x = FX8(SCREEN_WIDTH) - x;
        v[5].y = FX8(SCREEN_HEIGHT) - y;
        v[7].x = x;
        clip_edges_to_lines(v, task->vertexCount);
        break;
    }
    case 6:
    case 7:
    {
        s32 t;
        u32 angle;
        struct WipeVertex *v;

        if (task->kind == 6)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        angle = MATH_ROUTINE(u32 (*)(s32, s32), iwram_div)(t << 6, task->duration);
        v = WIPE_VERTS(task);
        v[1].x = gCosineTable[angle & 0xFF] / 64 * 0x122;
        v[1].y = gSineTable[angle & 0xFF] / 64 * 0x122;
        clip_edges_to_lines(v, task->vertexCount);
        break;
    }
    case 8:
    case 9:
    {
        s32 t;
        s32 r, a, b;

        if (task->kind == 9)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        r = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t << 10, task->duration);
        a = r * -120 / 1024;
        b = r * -80 / 1024;
        if (task->kind == 8)
            r = -r;
        WIPE_VERTS(task)[0].x = WIPE_ROT_X(a, b, r / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[0].y = WIPE_ROT_Y(a, b, r / 8) + FX8(SCREEN_HEIGHT / 2);
        a = -a;
        WIPE_VERTS(task)[1].x = WIPE_ROT_X(a, b, r / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[1].y = WIPE_ROT_Y(a, b, r / 8) + FX8(SCREEN_HEIGHT / 2);
        b = -b;
        WIPE_VERTS(task)[2].x = WIPE_ROT_X(a, b, r / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[2].y = WIPE_ROT_Y(a, b, r / 8) + FX8(SCREEN_HEIGHT / 2);
        a = -a;
        WIPE_VERTS(task)[3].x = WIPE_ROT_X(a, b, r / 8) + FX8(SCREEN_WIDTH / 2);
        WIPE_VERTS(task)[3].y = WIPE_ROT_Y(a, b, r / 8) + FX8(SCREEN_HEIGHT / 2);
        clip_edges_to_lines(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    case 10:
    case 11:
    {
        s32 t;
        s32 scale, radius;

        if (task->kind == 11)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * 0x96, task->duration);
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * 0x96, task->duration);
        fill_iris_spans(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, scale, radius);
        break;
    }
    case 12:
    case 13:
    {
        s32 t;
        s32 radius;

        if (task->kind == 13)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * 0x96, task->duration);
        fill_iris_spans(SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, 0x96, radius);
        break;
    }
    case 14:
    case 15:
    {
        s32 cx = SCREEN_WIDTH / 2;
        s32 cy = SCREEN_HEIGHT / 2;
        s32 size = 0x96;
        s16 *data = (s16 *)task->releaseArg;
        s32 t;
        s32 scale, radius;

        if (data != NULL)
        {
            cx = data[0];
            cy = data[1];
            size = data[2];
        }
        if (task->kind == 15)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * size, task->duration);
        radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(t * size, task->duration);
        fill_iris_spans(cx, cy, scale, radius);
        break;
    }
    case 16:
    case 17:
    {
        s32 t;
        s16 *pts;
        struct WipeVertex *v;

        if (task->kind == 16)
            t = task->framesLeft;
        else
            t = task->duration - task->framesLeft;
        pts = ((s16 *(*)(s32))task->releaseArg)(t);
        for (i = 0; i < task->vertexCount; i++)
        {
            v = &WIPE_VERTS(task)[i];
            v->x = *++pts << 8;
            v->y = *++pts << 8;
        }
        clip_edges_to_lines(WIPE_VERTS(task), task->vertexCount);
        break;
    }
    }
}
END_NONMATCH

/* Releases a screen-wipe task: clears its class, frees its vertex buffer (unless it failed to
   allocate, -1) and calls its release callback, then removes it from the task list. */
void sprite_release(struct ShapeTask *task, u32 freeMem)
{
    task->cls = (void *)gShapeTaskClass;
    if (task->buffer != (void *)-1)
    {
        stop_dma_channel();
        if (task->buffer != NULL)
        {
            heap_free(task->buffer);
        }
        if (task->release != NULL)
        {
            task->release(task->releaseArg);
        }
    }
    task_remove(task, freeMem);
}

void sprite_frame_update(void)
{
    s32 i;
    struct FrameActor *node;

    /* Per-frame pass over the sprite world: refreshes record flags, binds slots,
       moves grouped actors with their group leader, syncs the paired pair of heroes,
       then writes screen entries and advances the animation step table. */
    FRAME_WORLD->heldA &= ~FRAME_WORLD->heldB;
    FRAME_WORLD->heldB = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (!(FRAME_WORLD->recTable->recs[i].flags & 3))
            FRAME_WORLD->recMask &= ~bit;
        else
            FRAME_WORLD->recMask |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameSpr *sprite = FRAME_WORLD->sprites[i];

        if (!((struct SprFlags12 *)&sprite->flags12)->hidden)
        {
            if (((struct SprFlags12 *)&sprite->flags12)->b3)
                obj_bind_slots(sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameHero *grp = FRAME_WORLD->groups[i];
        struct FrameHero *ring = grp->next;

        if (ring != NULL && grp->actor.linkE8 != NULL && (grp->actor.linkE8->flags1C & 0x80))
        {
            s32 dx = grp->actor.x - grp->actor.savedX;
            s32 dy = grp->actor.y - grp->actor.savedY;
            s32 dz = grp->actor.z - grp->actor.savedZ;

            for (; ring != grp; ring = ring->next)
            {
                ring->actor.x += dx;
                ring->actor.y += dy;
                ring->actor.z += dz;
            }
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameHero *grp = FRAME_WORLD->groups[i];
        s32 dx = grp->actor.x - grp->actor.savedX;
        s32 dy = grp->actor.y - grp->actor.savedY;
        s32 dz = grp->actor.z - grp->actor.savedZ;
        struct FrameActor *child;

        for (child = grp->actor.link30; child != NULL; child = child->link30)
        {
            if (child->flags79 & 8)
            {
                child->x += dx;
                child->y += dy;
                child->z += dz;
            }
        }
    }

    if (FRAME_WORLD->flagsC & 0x80)
    {
        struct FrameHero *leadHero = FRAME_WORLD->groups[6];
        struct FrameActor *src;
        struct FrameActor *dst;
        struct FrameSpr *spr;

        if (leadHero->actor.sEE != 0)
        {
            struct FrameHero *followHero;

            src = &leadHero->actor;
            followHero = FRAME_WORLD->groups[7];
            dst = &followHero->actor;
            spr = dst->spr;
            if ((spr->anim | ((spr->bank + 1) << 12)) == 0x206D)
                followHero->actor.depth75 = leadHero->actor.depth75 + 1;
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x206E)
            {
                if (spr->b21 == 1 && spr->b23 <= 9)
                    followHero->actor.depth75 = leadHero->actor.depth75 + 1;
                else
                    dst->depth75 = src->depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x2075)
            {
                if (spr->b21 == 0)
                    followHero->actor.depth75 = leadHero->actor.depth75 + 1;
                else
                    followHero->actor.depth75 = leadHero->actor.depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) != 0x206C)
                followHero->actor.depth75 = leadHero->actor.depth75 - 1;
            else if ((spr->b21 == 2 && spr->b23 > 3) || spr->b21 == 3 || (spr->b21 == 5 && spr->b23 > 1))
                dst->depth75 = src->depth75 - 1;
            else
                dst->depth75 = src->depth75 + 1;
        }
        else
        {
            struct FrameHero *followHero;

            followHero = FRAME_WORLD->groups[7];
            src = &followHero->actor;
            dst = &leadHero->actor;
            spr = dst->spr;
            if ((spr->anim | ((spr->bank + 1) << 12)) == 0x203E)
                leadHero->actor.depth75 = followHero->actor.depth75 + 1;
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x203F)
            {
                if (spr->b21 == 1 && spr->b23 <= 9)
                    leadHero->actor.depth75 = followHero->actor.depth75 + 1;
                else
                    dst->depth75 = src->depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x2046)
            {
                if (spr->b21 == 0)
                    leadHero->actor.depth75 = followHero->actor.depth75 + 1;
                else
                    leadHero->actor.depth75 = followHero->actor.depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) != 0x203D)
                leadHero->actor.depth75 = followHero->actor.depth75 - 1;
            else if ((spr->b21 == 2 && spr->b23 > 3) || spr->b21 == 3 || (spr->b21 == 5 && spr->b23 > 1))
                dst->depth75 = src->depth75 - 1;
            else
                dst->depth75 = src->depth75 + 1;
        }
        dst->x = src->x;
        dst->y = src->y;
        dst->z = src->z;
        dst->spr->h4 = src->spr->h4;
        dst->spr->h6 = src->spr->h6;
        dst->spr->h8 = src->spr->h8;
        dst->spr->hA = src->spr->hA;
        dst->spr->hC = src->spr->hC;
        dst->spr->flip6 = src->spr->flip6;
        dst->spr->flip7 = src->spr->flip7;
        ((struct SprFlags12 *)&dst->spr->flags12)->mode = ((struct SprFlags12 *)&src->spr->flags12)->mode;
        ((struct SprFlags12 *)&dst->spr->flags12)->b4 = ((struct SprFlags12 *)&src->spr->flags12)->b4;
        dst->spr->b20 = src->spr->b20;
    }

    for (node = FRAME_WORLD->list78; node != NULL; node = node->next)
    {
        struct FrameSpr *spr;
        struct FrameHero *owner;
        struct FrameHero *hero;

        node->savedX = node->x;
        node->savedY = node->y;
        node->savedZ = node->z;
        spr = node->spr;
        if (spr == NULL || ((struct SprFlags12 *)&spr->flags12)->hidden)
            continue;
        if (node->unk4 != 0)
        {
            spr->x = 0x78;
            node->spr->y = 0x50;
            continue;
        }
        owner = node->owner;
        if (owner == NULL || &owner->actor != node)
        {
            write_screen_entry(FRAME_WORLD->screen24C, node);
            continue;
        }
        if (*owner->actor.stateDC == 0)
            continue;
        write_screen_entry(FRAME_WORLD->screen24C, node);
        hero = node->owner;
        if (hero == NULL || &hero->actor != node || hero->actor.sE4 < 0)
            continue;
        if (hero->actor.flags116 & 0x100)
        {
            const s16 *step;
            u32 frame;
            struct FrameActor *child;
            struct FrameHero *ring;

            step = gAnimStepTable;
            frame = hero->actor.step10A++;
            while (step[2] < (s32)frame)
            {
                step += 3;
                if (step[2] == -1)
                {
                    step = gAnimStepTable;
                    hero->actor.step10A = 0;
                    break;
                }
            }
            hero->actor.stepXC7 = step[0];
            hero->actor.spr->x += step[0];
            hero->actor.spr->y += step[1];
            for (child = hero->actor.link30; child != NULL; child = child->link30)
            {
                if (child->flags79 & 8)
                {
                    child->spr->x += step[0];
                    child->spr->y += step[1];
                }
            }
            if (hero->next != NULL)
            {
                for (ring = hero->next; ring != hero; ring = ring->next)
                {
                    ring->actor.spr->x += step[0];
                    ring->actor.spr->y += step[1];
                    for (child = ring->actor.link30; child != NULL; child = child->link30)
                    {
                        if (child->flags79 & 8)
                        {
                            child->spr->x += step[0];
                            child->spr->y += step[1];
                        }
                    }
                }
            }
        }
        else
        {
            hero->actor.step10A = 0;
        }
    }
}

extern u8 gSys[];
void update_slot_sprites(void)
{
    u32 palBase = (u32)gUnk_02000280;
    u32 level;
    s32 i;
    struct SlotSprite *obj;
    u32 bit;
    s32 mask;
    u8 *pal;
    struct SlotHero *hero;
    void (*copy)(u8 *, u8 *, u32);
    u32 idx;

    if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x205) == 0)
    {
        if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x204) == 0)
        {
            level = test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x203) != 0;
        }
        else
        {
            level = 2;
        }
    }
    else
    {
        level = 3;
    }
    if (level == 0)
    {
        return;
    }
    for (i = 0; i < 2; i++)
    {
        obj = gWorld->slots[i];
        if (obj == NULL || (obj->unk13 & 3) != 0)
        {
            continue;
        }
        gWorld->slots[i] = NULL;
        bit = 0;
        mask = obj->palMask;
        while (((mask >> bit) & 1) == 0)
        {
            bit++;
        }
        pal = (u8 *)((bit << 5) + palBase);
        hero = gWorld->heroA;
        if (hero->sprite != obj)
        {
            hero = gWorld->heroB;
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x1A : 0x19];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x18 : 0x17];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        else
        {
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x16 : 0x15];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x14 : 0x13];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        if ((gSys[0x888] & 6) == 0)
        {
            if (level == 1)
            {
                ((u16 *)pal)[1] = 0x214A;
            }
            else if (level == 2)
            {
                ((u16 *)pal)[1] = 0x56F7;
            }
            else if (level == 3)
            {
                ((u16 *)pal)[1] = 0x33BF;
            }
        }
        else
        {
            if (level == 1)
            {
                ((u16 *)pal)[1] = 0x14E6;
            }
            else if (level == 2)
            {
                ((u16 *)pal)[1] = 0x4A93;
            }
            else if (level == 3)
            {
                ((u16 *)pal)[1] = 0x275B;
            }
        }
    }
}
