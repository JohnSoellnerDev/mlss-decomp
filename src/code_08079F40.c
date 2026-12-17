#include "global.h"
#include "ram_routines.h"
#include "struct/sprite_entry.h"
#include "struct/slot_sprite.h"
#include "struct/frame_rec.h"
#include "actor/actor_candidates.h"
#include "actor/link_anim.h"
#include "effect/particle_points.h"
#include "gfx/screen_wipe.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "text/text_window.h"

struct Actor;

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
    task_remove((struct ListNode *)obj, freeMem);
}

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 160
#define FX8(n) ((n) << 8)

extern u8 gUnk_03000ED0;
extern u32 gUnk_03000F6C;
extern const u8 gShapeTaskClass[];
extern const u8 gHeapTagKindSpriteBuf[];

u32 mt19937_next(void);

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

/* gUnk_03000BD4: bits 1-2 nonzero selects the alternate palettes */
struct PalMode
{
    u8 b0 : 1;
    u8 alt : 2;
    u8 rest : 5;
};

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
        obj_release((struct PoolObj *)obj);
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
u32 check_and_place(struct SpriteObj *obj, struct Actor *slot)
{
    u32 result;

    result = lookup_slot((struct Actor *)obj, slot);
    if (result != 0)
    {
        return result;
    }
    obj_list_remove(obj);
    set_slot_value(0xE3, -1);
    effect_spawn_at(0x2AA6, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct ActorObj *)obj);
    obj_release((struct PoolObj *)obj);
    obj->main->phaseTimer = 1;
    obj->main->unk113 = 1;
    return -1;
}

/* Plays effect 0x2AA6 at the child's position, releases the child, clears the object's callback, plays slot 0x55 off, and clears the mode counter gUnk_03000ED0 (see mode_counter_tick). */
void place_child_and_clear(struct SpriteObj *obj)
{
    struct SpriteObj *child = obj->child;

    effect_spawn_at(0x2AA6, child->posX / 0x100, child->posY / 0x100, child->posZ / 0x100, (struct ActorObj *)child);
    obj_release((struct PoolObj *)obj->child);
    obj->callback = NULL;
    set_slot_value(0x55, -1);
    gUnk_03000ED0 = 0;
}

/* Releases the sprite object when its entry has flag 8 (active); otherwise leaves it alone. */
void remove_if_active(struct SpriteObj *obj)
{
    if (obj->entry->flags & 8)
    {
        obj_release((struct PoolObj *)obj);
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
    effect_spawn_at(0x2A8B, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct ActorObj *)obj);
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
    effect_spawn_at(0x2A58, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct ActorObj *)obj);
    obj->callback = anim16_timer6_mode0;
}

/* Starts sprite action 0x13, spawns effect 0x29D2 at the object's position (in whole pixels), sets
 * slot 0x10C, and hands the object to set_anim_14_spawn_child as its callback. */
void anim_13_place_29d2(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0x13, 0, 0);
    effect_spawn_at(0x29D2, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct ActorObj *)obj);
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
    obj->callback = (void (*)(struct SpriteObj *))countdown_set_anim_0b_place_part;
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

extern s16 gShapeTable[];
/* Corner (a, b) rotated by the 256-step angle ang, in 1/256 pixels. */
#define WIPE_ROT_X(a, b, ang) ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

/* Turns the point (*pa, *pb) by the 256-step angle a (nothing to do for 0). The table values are
   used at 1/64 and the products divided by 256. */
static inline void wipe_rotate(s32 *pa, s32 *pb, u8 a)
{
    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - *pb * (gSineTable[a] / 64)) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + a0 * (gSineTable[a] / 64)) / 256;
    }
}

extern u8 gSys[];
