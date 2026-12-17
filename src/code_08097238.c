#include "global.h"
#include "struct/actor.h"
#include "structs.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_setup.h"
#include "hero/partner_chase.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "struct/world.h"

extern struct World *gWorld;

#define ANIM_SET_HERO_A 0x2022
#define ANIM_SET_HERO_B 0x2051
#include "ram_routines.h"
#include "struct/partner.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/sprite.h"

extern struct Sys gSys;

struct SpriteNode
{
    struct SpriteNode *next;
    s32 x;
    s32 y;
    s32 z;
    s16 vx;
    s16 vy;
    u16 vz;
};

struct SlotList
{
    u8 filler0[0x8];
    struct SpriteNode *head;
};



// Actor.flags79: the motion has finished (state_stack_advance_progress went past 0x3FFF).
#define ACTOR_MOTION_DONE 0x20

// Animations heroA and heroB play when they go back to hero_random_walk (sprite_set_action mode 1).
#define HERO_A_WALK_ANIM 0x2027
#define HERO_B_WALK_ANIM 0x2056

// Sound played (set_slot_value queues it) when a hero goes back to hero_random_walk.
#define SOUND_PAIR_END 0x3F

// Pair motion tuning in the work buffer: a motion lasts PAIR_FRAMES_BASE plus 0-2 times
// PAIR_FRAMES_STEP frames and drops PAIR_PARTICLE_COUNT falling particles.
#define PAIR_FRAMES_BASE (*(s32 *)(gWorkBuf + 0x5480))
#define PAIR_FRAMES_STEP (*(s32 *)(gWorkBuf + 0x5484))
#define PAIR_PARTICLE_COUNT (*(s32 *)(gWorkBuf + 0x5488))

// The pair motion tuning in the work buffer as state_pair_setup_motion fills it in.
struct PairTuning
{
    u8 filler0[0x5470];
    s32 unk5470;       // 3 if the partner's rate is at least the hero's timer, else 2
    s32 unk5474;
    s32 unk5478;
    s32 unk547C;
    s32 framesBase;    // PAIR_FRAMES_BASE
    s32 framesStep;    // PAIR_FRAMES_STEP
    s32 particleCount; // PAIR_PARTICLE_COUNT
    u8 filler548C[0x5498 - 0x548C];
    s32 unk5498;
    s32 unk549C;
};

#define PAIR_TUNING ((struct PairTuning *)gWorkBuf)

// Actor.handle for a motion of `frames` frames: the progress added per frame, 0x4000 being the
// whole motion (see state_stack_advance_progress). Evaluates `frames` twice.
#define MOTION_RATE(frames) \
    ((frames) != 0 ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, (frames)) : 0x4000)

struct MapEntry
{
    u8 filler0[0x2];
    u8 kind;
};

struct WorldView
{
    u8 filler0[0xC - 0x0];
    u8 flags;
    u8 fillerD[0x58 - 0xD];
    struct Partner *partners[6];
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    u8 filler78[0x7C - 0x78];
    struct ActorPart *unk7C;
    u8 filler80[0x24C - 0x80];
    void *unk24C;
    u8 filler250[0x2DC - 0x250];
    struct MapEntry *curEntry;
};

extern u8 *gParty;
extern u8 *gWorkBuf;


u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);


static inline void child_place(struct Actor *child, struct Actor *src, struct Actor *partner)
{
    s32 px = src->baseX / 0x100 + (s8)(u8)src->ofsX + 4;
    s32 py = src->baseY / 0x100 + (s8)(u8)src->ofsY;
    s32 offZ;

    place_targets(child, px, py, src->baseZ / 0x100 + (s8)(u8)src->ofsZ - 8, -1);
    if (src == (struct Actor *)((u8 *)src->part + 8)) {
        offZ = (s8)(u8)src->ofsZ;
    } else {
        find_frame_entry((struct FrameObj *)src, 0);
        offZ = (s8)src->unk47;
    }
    offZ += partner->baseZ / 0x100;
    offZ += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x640, (offZ * offZ) / 0x40 + 0x28);
    child->arcHeight = offZ;
    set_motion_offsets(child, 0x480);
}

// Waits for the pair's motion to finish, then releases the last actor of the child chain and sends
// every other child to its next pose: each one is placed relative to its partner (to this actor when
// it is the partner) and left to child_hold_settle. This actor's state ends there.
void pair_children_end(struct Actor *obj)
{
    struct Actor *child;

    state_stack_advance_progress(obj);
    if (obj->flags & ACTOR_MOTION_DONE) {
        struct Actor *last = obj->child;

        while (last->child != 0) {
            last = last->child;
        }
        obj_release((struct PoolObj *)last);
        set_slot_value(0xAE, -1);
        child = obj->child;
        while (child != 0) {
            struct Actor *partner = child->owner;

            if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                sprite_set_action((struct SpriteObj *)child, 1, ((struct MapEntry *)gWorld->curEntry)->kind + 0x4188, 0);
                child->sprite->flags.bits.mode = 1;
            }
            if (obj == partner) {
                if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                    child_place(child, obj, partner);
                }
            } else {
                if ((child->mode & 6) == 2 || (child->mode & 6) == 4) {
                    child_place(child, partner, partner);
                }
            }
            child->state = child_hold_settle;
            child = child->child;
        }
        obj->state = 0;
    }
}

/* Settles a child actor after its hold: steps its motion, and while the motion is inside its
 * window (step and phase against speedLo / speedHi) sets its pose to action 2. When the motion is
 * done, it lets go of the pose and the data body, returns the partner to its pose, and moves on
 * to state_partner_action8. */
void child_hold_settle(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = obj->owner;
    s32 inWindow;
    register s32 window asm("r2");
    s32 speedLo;
    s32 speedHi;
    s32 phase;

    step_motion(obj);
    speedLo = obj->dhStep;
    speedHi = obj->ground;
    window = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speedHi << 14, speedLo);
    if ((s16)obj->timer <= window) {
        phase = (s16)(u16)obj->progress;
        inWindow = 1;
        if (phase >= window)
            goto window_done;
    }
    inWindow = 0;
window_done:
    if (inWindow) {
        if ((obj->mode & 6) == 2 || (obj->mode & 6) == 4) {
            sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
            obj->sprite->flags.bits.mode = 1;
        }
    }
    if (obj->flags & 0x20) {
        struct Actor *dataBody;

        set_slot_value(0x9F, -1);
        obj_detach_active(obj->sprite);
        dataBody = (struct Actor *)((u8 *)obj->part + 8);
        if ((dataBody->mode & 6) == 2 || (dataBody->mode & 6) == 4) {
            sprite_set_action((struct SpriteObj *)dataBody, -1, -1, 0);
            dataBody->sprite->flags.bits.mode = 0;
        }
        if ((partner->part->unk11E & 0x300) == 0 && (partner->mode & 6) == 2) {
            u32 action = 0x2051;

            if (partner == heroA) {
                action -= 0x2F;
            }
            sprite_set_action((struct SpriteObj *)partner, 8, action, 0);
            partner->sprite->flags.bits.mode = 1;
        }
        obj->state = (void (*)(struct Actor *))state_partner_action8;
    }
}

/* Starts the marker child of an actor: a body in the (flags76 & 6) == 2 mode first takes its hero
   animation, ANIM_SET_HERO_B (ANIM_SET_HERO_A for hero A, 0x2F lower), in pose mode 1. Then the
   marker child is spawned, plays 0x208D and gets flags78 mode 1; the actor moves on to
   pair_partner_swap. */
void spawn_marker_child(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *marker;

    if ((obj->mode & 6) == 2) {
        u32 action = ANIM_SET_HERO_B;

        if (obj == heroA) {
            action -= 0x2F;
        }
        sprite_set_action((struct SpriteObj *)obj, 1, action, 0);
        obj->sprite->flags.bits.mode = 1;
    }
    marker = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0, (struct PoolObj *)0);
    sprite_set_action((struct SpriteObj *)marker, 1, 0x208D, 0);
    marker->flags78 = (marker->flags78 & 0x1F) | 0x20;
    obj->state = (void (*)(struct Actor *))pair_partner_swap;
}

/* Each frame advances the actor's motion. Once its height z has reached targetZ, it
   plays action 6 (the landing pose), sets the pose mode to 1 and moves on to
   motion_done_start_wait. */
void land_at_target_height(struct Actor *obj)
{
    step_motion(obj);
    if (obj->baseZ >= obj->posZ) {
        sprite_set_action((struct SpriteObj *)obj, 6, -1, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = motion_done_start_wait;
    }
}

/* Move-end state (set by pose_switch): steps the motion each frame. Once step_motion reports it has
 * stopped, clears the sprite action (-1, -1) and drops the state. */
void wait_motion_end(struct Actor *obj)
{
    u8 moving = step_motion(obj);
    if (moving == 0) {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->state = 0;
    }
}

// Counts obj->step down one frame at a time. When it runs out, spawns the child object 0x208C
// under obj, gives the child one count less, starts its action 0, and hands obj over to
// child_visible_check.
void pair_countdown_spawn(struct Actor *obj)
{
    u16 frames = (s16)obj->timer;

    if ((s16)(s16)obj->timer > 0) {
        obj->timer = frames - 1;
    } else {
        obj_spawn_linked((struct PoolObj *)obj, 0x208C, (struct PoolObj *)0);
        obj->child->drawDepth = obj->drawDepth - 1;
        sprite_set_action((struct SpriteObj *)obj->child, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))child_visible_check;
    }
}

/* Once the partner is on screen, stops its animation if it is in motion mode 2 or 4 and clears
   its pose mode, then releases this actor. */
void release_partner_when_visible(struct Actor *obj)
{
    struct Actor *partner = obj->owner;

    if (partner->sprite->flags.bits.animDone) {
        u32 motionMode = partner->mode & 6;

        if (motionMode == 2 || motionMode == 4) {
            sprite_set_action((struct SpriteObj *)partner, -1, -1, 0);
            partner->sprite->flags.bits.mode = 0;
        }
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the actor's motion has finished, starts its wait: sprite action 0 with animation 0x2050
 * (0x2003 for hero A, whose body is gWorld->heroA), clears the pose mode, sets a 60-step countdown
 * (0x3C) and hands over to wait_countdown_heroes_anim. */
void motion_done_start_wait(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;

    if (step_motion(obj) == 0) {
        u32 action = 0x2050;

        if (obj == heroA) {
            action -= 0x4D;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, action, 0);
        obj->sprite->flags.bits.mode = 0;
        obj->timer = 0x3C;
        obj->state = wait_countdown_heroes_anim;
    }
}

/* Counts the object's step down to 0; then both heroes switch to sprite action 7 (0x2039 and 0x2068),
   the object's pose mode becomes 1, and it moves on to hero_a_anim_when_visible. */
void wait_countdown_heroes_anim(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    u16 step = (s16)obj->timer;

    if ((s16)(s16)obj->timer > 0) {
        obj->timer = step - 1;
    } else {
        sprite_set_action((struct SpriteObj *)heroA, 7, 0x2039, 0);
        sprite_set_action((struct SpriteObj *)heroB, 7, 0x2068, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = hero_a_anim_when_visible;
    }
}

/* Once obj's pose is visible: clears slot 6, puts hero A on action 8 (image 0x2039) in
   mode 1, and moves obj on to hero_b_anim_and_mode. */
void hero_a_anim_when_visible(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;

    if (obj->sprite->flags.bits.animDone) {
        set_slot_value(6, -1);
        sprite_set_action((struct SpriteObj *)heroA, 8, 0x2039, 0);
        heroA->sprite->flags.bits.mode = 1;
        obj->state = hero_b_anim_and_mode;
    }
}

/* Clears slot 0x18, puts hero B on sprite action 8 (image 0x2068) in mode 1, and moves obj on to
 * heroes_release_anim_when_visible. */
void hero_b_anim_and_mode(struct Actor *obj)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    set_slot_value(0x18, -1);
    sprite_set_action((struct SpriteObj *)heroB, 8, 0x2068, 0);
    heroB->sprite->flags.bits.mode = 1;
    obj->state = heroes_release_anim_when_visible;
}

/* State: waits until obj's pose is visible. Then both heroes' sprite actions are released
   (action -1) and obj drops its state, so the hero animation is no longer driven from here. */
void heroes_release_anim_when_visible(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    if (obj->sprite->flags.bits.animDone) {
        sprite_set_action((struct SpriteObj *)heroA, -1, -1, 0);
        sprite_set_action((struct SpriteObj *)heroB, -1, -1, 0);
        obj->state = 0;
    }
}

s32 __divsi3(s32 a, s32 b);
/* Fills in the pair motion tuning from obj's rate, timer and data: the motion kind, the short/long
   move switches, the rate ratio, the particle delays, the frame counts and the particle count. */
static inline void pair_setup_tuning(struct Actor *obj)
{
    s32 speed;
    s32 over;
    s32 quarter;

    if (obj->part->speed >= obj->subTimer)
        PAIR_TUNING->unk5470 = 3;
    else
        PAIR_TUNING->unk5470 = 2;
    speed = __divsi3(obj->part->speed << 8, obj->subTimer) * PAIR_TUNING->unk5470 / 256;
    PAIR_TUNING->unk5498 = 0;
    PAIR_TUNING->unk549C = 1;
    if (speed > 8) {
        PAIR_TUNING->unk5498 = 7;
        PAIR_TUNING->unk549C = 0;
    }
    if (speed <= 0) {
        PAIR_TUNING->unk5498 = 1;
        PAIR_TUNING->unk549C = 0;
    }
    {
        s32 *ratio = &PAIR_TUNING->unk5474;

        *ratio = (__divsi3(obj->part->speed << 8, obj->subTimer) + 0x100) / 256;
    }
    if (PAIR_TUNING->unk5474 > 4)
        PAIR_TUNING->unk5474 = 4;
    if (PAIR_TUNING->unk5474 <= 0)
        PAIR_TUNING->unk5474 = 1;
    quarter = obj->part->unkF5 / 4;
    PAIR_TUNING->unk5478 = 16 - quarter;
    if (PAIR_TUNING->unk5478 < 4)
        PAIR_TUNING->unk5478 = 4;
    PAIR_TUNING->unk547C = 10 - (obj->rate - obj->part->unkF5);
    if (PAIR_TUNING->unk547C < 4)
        PAIR_TUNING->unk547C = 4;
    if (PAIR_TUNING->unk547C > 14)
        PAIR_TUNING->unk547C = 14;
    {
        s32 *const base = &PAIR_FRAMES_BASE;

        *base = __divsi3(obj->part->unk108 << 8, (s16)obj->unk1E + obj->rate * 51 / 256) * 70 / 256 + 50;
    }
    PAIR_TUNING->framesStep = obj->part->unk108 - (s16)obj->unk1E;
    if (PAIR_TUNING->framesStep < 4)
        PAIR_TUNING->framesStep = 4;
    if (PAIR_TUNING->framesStep > 8)
        PAIR_TUNING->framesStep = 8;
    over = obj->rate - obj->part->unkF5;
    if (over < 0)
        over = 0;
    PAIR_TUNING->particleCount = obj->part->unkF5 / 2 + over * (obj->part->unkF5 * 25 + 0xC0) / 256;
    if (obj->part->unkF5 < PAIR_TUNING->particleCount)
        PAIR_TUNING->particleCount = obj->part->unkF5;
}


static inline void *walk_focus(void)
{
    return gWorld->focus24C;
}

// Plays animation `anim` on the hero's sprite (sprite_set_action mode 1).
static inline void hero_play_anim(struct Actor *obj, u32 anim)
{
    sprite_set_action((struct SpriteObj *)obj, 1, anim, 0);
}

// Plays sound `id` at the current volume.
static inline void play_sound(u32 id)
{
    set_slot_value(id, -1);
}

s32 rand_below(s32 range, u32 seed);
u32 mt19937_next(void);
extern u8 *gWorkBuf;
