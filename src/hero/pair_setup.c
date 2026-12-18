/* Hero pair setup: pair motion tuning, random walk before a detach, coin particles and follow
 * children. */

#include "global.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/partner.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_setup.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "system/ram_routines.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

extern struct World *gWorld;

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



/* Starts a pair on obj's partner: stores the party record's 0x2A stat in obj->data->slotValue, gives both heroes
   the partner and the anim, clears their resume and pair, sets the partner and both hero bodies to scale 0x100,
   switches obj to state_pair_setup_motion and queues the partner's pose task. */
u32 pair_begin_setup(struct Actor *obj)
{
    u8 *record = gParty - (obj->part->slot * 0x3C + 0x3C);
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    const u8 *anim;

    obj->part->damageScale = *(u16 *)(record + 0x2A);
    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    partner = obj->owner;
    bodyB->owner = partner;
    bodyA->owner = partner;
    anim = obj->anim;
    bodyB->anim = anim;
    bodyA->anim = anim;
    partner->savedState = 0;
    bodyB->savedState = 0;
    bodyA->savedState = 0;
    partner->motionSpeed = 0x100;
    heroB->body.motionSpeed = 0x100;
    heroA->body.motionSpeed = 0x100;
    obj->state = state_pair_setup_motion;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task(partner);
    return 1;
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

/* Pair state after the setup: averages rate, speed and timer of the party members in mode 4 into
   both heroes, fills in the motion tuning, sends the other hero (if it is in mode 2) to
   start_random_handle and continues with pair_end_heroes. */
void state_pair_setup_motion(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    s32 count = 0;
    s32 sumX = 0;
    s32 sumW = 0;
    s32 sumR = 0;
    s32 i;
    s32 rate;
    s32 timer;
    s32 timer2;

    for (i = 0; i < 6; i++) {
        struct Partner *p = (struct Partner *)gWorld->slots[i];

        if ((p->flags7E & 6) == 4) {
            sumX += p->unkF5;
            sumW += p->unk108;
            sumR += p->unk106;
            count++;
        }
    }
    rate = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumX, count);
    heroB->rate = rate;
    heroA->rate = rate;
    timer = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumW, count);
    heroB->unk1E = timer;
    heroA->unk1E = timer;
    timer2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumR, count);
    heroB->subTimer = timer2;
    heroA->subTimer = timer2;

    pair_setup_tuning(obj);
    if (obj == heroA && (heroB->mode & 6) == 2) {
        heroB->state = start_random_handle;
    }
    if (obj == heroB && (heroA->mode & 6) == 2) {
        heroA->state = start_random_handle;
    }
    obj->state = pair_end_heroes;
}

/* Ends a hero's pair move: sets hero A's (0x2027) or hero B's (0x2056) action, sets its pose mode to
   1 and, when the hero is in mode 2 or 4, sends it to its target position (whole pixels, plus its
   offsets, 10 to the right for the World.unk7C hero and 14 for the other), 14 pixels up, at speed
   0x200. Then sets slot 0x2B and waits in hero_motion_done. */
void pair_end_heroes(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct ActorPart *hero7C;
    u8 mode;

    if (obj == heroA) {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2027, 0);
    }
    if (obj == heroB) {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2056, 0);
    }
    obj->sprite->flags.bits.mode = 1;
    hero7C = (struct ActorPart *)gWorld->active;
    if (obj == &hero7C->body) {
        mode = hero7C->body.mode & 6;
        if (mode == 2 || mode == 4) {
            place_targets(obj, obj->baseX / 0x100 + (s8)(u8)hero7C->body.ofsX + 10,
                          obj->baseY / 0x100 + (s8)(u8)hero7C->body.ofsY, 0, -1);
            hero7C->body.arcHeight = obj->baseZ / 0x100 + 0xe;
            set_motion_offsets(obj, 0x200);
        }
    } else {
        mode = obj->mode & 6;
        if (mode == 2 || mode == 4) {
            place_targets(obj, obj->baseX / 0x100 + (s8)(u8)obj->ofsX + 0xe,
                          obj->baseY / 0x100 + (s8)(u8)obj->ofsY, 0, -1);
            obj->arcHeight = obj->baseZ / 0x100 + 0xe;
            set_motion_offsets(obj, 0x200);
        }
    }
    set_slot_value(0x2b, -1);
    obj->state = hero_motion_done;
}

/* While the actor is visible, spawns its child from hero B's data, links it to
 * the actor, and makes it fall if its mode is 2 or 4. Then resets the actor's
 * random walk. */
void spawn_child_on_visible(struct Actor *obj)
{
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *child;
    u32 mode;

    if (obj->sprite->flags.bits.animDone) {
        child = (struct Actor *)obj_spawn((struct PoolObj *)heroB->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
        child->flags78 = child->flags78 & 0x1F;
        obj->child = child;
        sprite_node_take_link((struct NodeDesc *)child);
        mode = child->mode & 6;
        if (mode == 2 || mode == 4) {
            child->state = sprite_nodes_fall;
        }
        hero_random_walk_reset(obj);
    }
}


static inline void *walk_focus(void)
{
    return gWorld->focus24C;
}

/* One frame of a hero walking on its own (the random walk before it detaches): drops dust particles at
   random intervals, speeds up the walk when its key is held, scrolls it left and stops it at the focus
   object's position, then sets it to wait for detach. */
void hero_random_walk(struct Actor *hero)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    struct Actor *heroA = &world->heroA->body;
    struct Actor *heroB = &world->heroB->body;
    s32 particleDelay;
    u32 rnd;
    s32 stopX;

    {
        s32 worldFlags = world->flags;

        world->flags = worldFlags | 0x10;
    }
    if (hero == heroA)
        set_body_part((struct SpriteObj *)hero, 1, 0, -0x24, 1);
    else
        set_body_part((struct SpriteObj *)hero, 2, 0, -0x24, 1);

    particleDelay = *(s32 *)(gWorkBuf + 0x5478) + rand_below(*(s32 *)(gWorkBuf + 0x547C), mt19937_next());
    if ((u32)particleDelay < (u32)hero->paramA0)
    {
        hero->paramA0 = 0;
        spawn_fall_particle(hero);
    }
    hero->paramA0++;

    if ((hero == heroA && (gSys.keys[1].pressed & 1) != 0)
        || (hero == heroB && (gSys.keys[1].pressed & 2) != 0))
    {
        rnd = rand_below(*(s32 *)(gWorkBuf + 0x5470), mt19937_next());
        hero->param9C -= (s32)((*(s32 *)(gWorkBuf + 0x5498) * 1.4
                            + *(s32 *)(gWorkBuf + 0x549C)
                                  * (rnd * 0.5 + 0.3
                                     + ((hero->part->speed << 8) / hero->subTimer) * *(s32 *)(gWorkBuf + 0x5470) / 0x100))
                           * 256.0);
        if (hero->sprite->anim != 2)
            sprite_set_action((struct SpriteObj *)hero, 2, 0, 0);
    }
    if (hero->sprite->flags.bits.animDone)
        sprite_set_action((struct SpriteObj *)hero, 1, 0, 0);
    hero->param9C -= 0x19;

    hero->posX -= 0x200;
    if (hero->posX < hero->param9C)
        hero->posX = hero->param9C;

    stopX = (s16)obj_last_x(walk_focus()) * 0x100 + 0xC00;
    if (stopX >= hero->posX)
    {
        u8 mode;

        hero->posX = stopX;
        obj_free_parts((struct SpriteObj *)hero);
        mode = hero->mode & 6;
        if (mode == 2 || mode == 4)
        {
            s32 offsetY = hero->sprite->y;
            s32 x = (s16)obj_last_x(walk_focus()) - 0xC;
            s32 y = (s16)obj_last_y(walk_focus()) + offsetY;

            place_targets(hero, x, y, 0, -1);
            set_motion_start(hero, 0x200);
        }
        hero->state = hero_detach_wait;
    }
}

// Ends a hero's pair move: frees its parts, plays action 3 and, for flags76 modes 2 and 4,
// restarts its motion with a random duration (MOTION_RATE draws the random duration twice:
// once for the zero check, once for the division). Then counts down the falling particles.
void pair_finish_handle(struct Actor *obj)
{
    u8 mode;

    obj_free_parts((struct SpriteObj *)obj);
    if (obj == &gWorld->slots[HERO_SLOT_A]->body)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    }
    obj->sprite->flags.bits.mode = 1;
    set_slot_value(0x2e, -1);
    mode = obj->mode & 6;
    if (mode == 2 || mode == 4)
    {
        obj->motionStart = MOTION_RATE(PAIR_FRAMES_BASE + rand_below(3, mt19937_next()) * PAIR_FRAMES_STEP);
        obj->progress = 0;
        *(s8 *)&obj->flags &= ~ACTOR_MOTION_DONE;
    }
    obj->paramA0 = 0;
    obj->paramA4 = PAIR_PARTICLE_COUNT;
    obj->state = pair_repeat_countdown;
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

// State after pair_finish_handle: runs the motion, dropping a coin (spawn_fall_particle) every
// 2-5 frames until `repeats` runs out. When the motion is done, hands the partner (if it is
// walking) to pair_finish_handle, and sends this hero back to hero_random_walk.
void pair_repeat_countdown(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress(obj);
    if (obj->paramA4 != 0) {
        if (--obj->paramA0 <= 0) {
            obj->paramA0 = rand_below(4, mt19937_next()) + 2;
            obj->paramA4--;
            spawn_fall_particle(obj);
        }
    }
    if (obj->flags & ACTOR_MOTION_DONE) {
        if (obj == heroA && heroB->state == hero_random_walk) {
            heroB->state = pair_finish_handle;
        }
        if (obj == heroB && heroA->state == hero_random_walk) {
            heroA->state = pair_finish_handle;
        }
        {
            struct Actor *curA = &gWorld->slots[HERO_SLOT_A]->body;
            struct Actor *curB = &gWorld->slots[HERO_SLOT_B]->body;

            if (obj == curA) {
                hero_play_anim(obj, HERO_A_WALK_ANIM);
            }
            if (obj == curB) {
                hero_play_anim(obj, HERO_B_WALK_ANIM);
            }
        }
        obj->sprite->flags.bits.mode = 0;
        obj->param9C = obj->baseX;
        obj->paramA0 = 0;
        obj->motionStart = 0;
        obj->state = hero_random_walk;
        play_sound(SOUND_PAIR_END);
    }
}

// When the actor is in pair mode 2 or 4 (flags76 & 6), starts a new motion lasting
// PAIR_FRAMES_BASE plus 0-2 times PAIR_FRAMES_STEP frames; then waits in pair_switch_wait.
void start_random_handle(struct Actor *obj)
{
    u8 mode = obj->mode & 6;

    if (mode == 2 || mode == 4) {
        obj->motionStart = MOTION_RATE(PAIR_FRAMES_BASE + rand_below(3, mt19937_next()) * PAIR_FRAMES_STEP);
        obj->progress = 0;
        *(s8 *)&obj->flags &= ~ACTOR_MOTION_DONE;
    }
    obj->state = pair_switch_wait;
}

/* Steps every falling particle in the actor's slot list: moves it by its velocity and applies
 * gravity (0x66 a frame). On landing (z reaches 0) it bounces at half speed and half height, and
 * a particle whose bounce is too small (vz <= 0xFF) is taken off the list and released. */
void sprite_nodes_fall(struct Actor *actor)
{
  s32 height;
  struct SpriteNode *prev = ((struct SlotList *)actor->node)->head;
  struct SpriteNode *particle;
  next:
  particle = prev->next;

  if (particle == 0)
  {
    return;
  }
  particle->x += particle->vx;
  particle->y += particle->vy;
  height = (particle->z += (s16) particle->vz);
  particle->vz -= 0x66;
  if (((height - 1) + 1) > 0)
  {
    prev = particle;
    goto next;
  }
  particle->z = 0;
  particle->vx /= 2;
  particle->vy /= 2;
  particle->vz = (-((s16) particle->vz)) / 2;
  if (((s16) particle->vz) <= 0xFF)
  {
    particle->z = 0;
    prev->next = (struct SpriteNode *)sprite_node_release(particle);
  }
  goto next;
}


/*
 * Drops one coin: if the party has any coins left (the u16 at gParty + 0x88), takes one and throws
 * a coin sprite out from 6 px right of obj's target point, at its height offset minus 0x16: x speed
 * 0x180-0x2FF, y speed -0x4C..0x4C, rising at 0x280-0x3FF (sprite_nodes_fall makes it fall and
 * bounce). The coin joins the list of obj's child, and the coin sound (0x2C) plays.
 */
void spawn_fall_particle(struct Actor *obj)
{
    s32 speedBase = 0x180;
    u16 *coins = (u16 *)(gParty + 0x88);

    if (*coins != 0) {
        struct SpriteNode *coin;
        struct SpriteNode *head;

        (*coins)--;
        coin = sprite_node_alloc_default();
        coin->x = obj->baseX + 0x600;
        coin->y = obj->baseY;
        coin->z = obj->baseZ + ((s8)(u8)obj->ofsZ - 0x16) * 0x100;
        coin->vx = rand_below(speedBase, mt19937_next());
        coin->vx += speedBase;
        coin->vy = 0x4C - rand_below(0x99, mt19937_next());
        coin->vz = rand_below(speedBase, mt19937_next());
        coin->vz += 0x280;
        head = ((struct SlotList *)obj->child->node)->head;
        coin->next = head->next;
        head->next = coin;
        set_slot_value(0x2C, -1);
    }
}

/* Waits for the pair's switch to finish: once this object's flag 0x20 is set, the other hero (if it is
   still walking randomly) is sent to pair_finish_handle, and this object moves on to pair_end_heroes. */
void pair_switch_wait(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress(obj);
    if (obj->flags & 0x20) {
        if (obj == heroA && heroB->state == hero_random_walk) {
            heroB->state = pair_finish_handle;
        }
        if (obj == heroB && heroA->state == hero_random_walk) {
            heroA->state = pair_finish_handle;
        }
        obj->state = pair_end_heroes;
    }
}

/* Restarts an actor's random walk: sets the walk sprite action for hero A
 * (0x2027) or hero B (0x2056), clears the pose mode and the clock, loads the
 * walk time from targetX, and moves to hero_random_walk. */
void hero_random_walk_reset(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    if (obj == heroA)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2027, 0);
    }
    if (obj == heroB)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2056, 0);
    }
    obj->sprite->flags.bits.mode = 0;
    obj->param9C = obj->baseX;
    obj->paramA0 = 0;
    obj->motionStart = 0;
    obj->state = hero_random_walk;
    set_slot_value(0x3F, -1);
}

/* Waits for the actor to leave its hold (flag 0x20 in flags79). Then releases its pose and, when it was
 * one of the two heroes and the other hero is not held, gets that hero moving again: a random walk if it
 * has a child, otherwise the pair ends. Afterwards the actor waits for its child to be released. */
void hero_detach_wait(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(obj);
    if (obj->flags & 0x20) {
        obj_detach_active(obj->sprite);
        if (obj == heroA && !heroB->sprite->flags.bits.bit5) {
            if (heroB->child != 0) {
                hero_random_walk_reset(heroB);
            } else {
                pair_end_heroes(heroB);
            }
        }
        if (obj == heroB && !heroA->sprite->flags.bits.bit5) {
            if (heroA->child != 0) {
                hero_random_walk_reset(heroA);
            } else {
                pair_end_heroes(heroA);
            }
        }
        obj->state = child_release_when_empty;
    }
}

/* Steps the hero body's motion. When the motion-done bit (0x20 in flags79) is set, stops the
 * action of hero A or hero B if this body is one of them, and moves the body on to
 * spawn_child_on_visible. */
void hero_motion_done(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(body);
    if (body->flags & 0x20) {
        if (body == heroA) {
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
        if (body == heroB) {
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
        body->state = spawn_child_on_visible;
    }
}

/* Once the child's slot list has no sprite nodes left (head->next is NULL), releases the child,
 * clears obj->child and ends this state (state 0). Otherwise waits. */
void child_release_when_empty(struct Actor *obj)
{
    if (((struct SlotList *)obj->child->node)->head->next == 0) {
        obj_release((struct PoolObj *)obj->child);
        obj->child = 0;
        obj->state = 0;
    }
}

/* Begins the hero pair's second setup step: copies the party member's slot value (gParty, 0x3C bytes per member) into
   the object, gives both heroes the same partner and animation, resets their resume and scale, and hands over to
   pair_sum_offsets with the partner's pose task scheduled. */
u32 pair_begin_setup_b(struct Actor *obj)
{
    u8 *member = gParty - (obj->part->slot * 0x3C + 0x3C);
    struct ActorPart *heroA;
    struct ActorPart *heroB;
    struct Actor *bodyA;
    struct Actor *bodyB;
    struct Actor *partner;
    const u8 *anim;

    obj->part->damageScale = *(u16 *)(member + 0x2A);
    heroA = gWorld->slots[HERO_SLOT_A];
    bodyA = &heroA->body;
    heroB = gWorld->slots[HERO_SLOT_B];
    bodyB = &heroB->body;
    partner = obj->owner;
    bodyB->owner = partner;
    bodyA->owner = partner;
    anim = obj->anim;
    bodyB->anim = anim;
    bodyA->anim = anim;
    partner->savedState = 0;
    bodyB->savedState = 0;
    bodyA->savedState = 0;
    partner->motionSpeed = 0x100;
    heroB->body.motionSpeed = 0x100;
    heroA->body.motionSpeed = 0x100;
    obj->state = pair_sum_offsets;
    bodyB->count = 0;
    bodyA->count = 0;
    schedule_pose_task(partner);
    return 1;
}


// Averages the active partners' values into both heroes' rate, unk1E and timer, writes the pair
// tuning to the work buffer, and starts the follow: a hero still in mode 2 when the other one
// starts it gets set_follow_handle.
void pair_sum_offsets(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    s32 partnerCount = 0;
    s32 sumRate = 0;
    s32 sumUnk1E = 0;
    s32 sumTimer = 0;
    s32 i;
    s32 avgRate;
    s32 avgUnk1E;
    s32 avgTimer;
    u8 *ctx;

    for (i = 0; i < 6; i++) {
        struct Partner *partner = (struct Partner *)gWorld->slots[i];

        if ((partner->flags7E & 6) == 4) {
            sumRate += partner->unkF5;
            sumUnk1E += partner->unk108;
            sumTimer += partner->unk106;
            partnerCount++;
        }
    }
    avgRate = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumRate, partnerCount);
    heroB->rate = avgRate;
    heroA->rate = avgRate;
    avgUnk1E = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumUnk1E, partnerCount);
    heroB->unk1E = avgUnk1E;
    heroA->unk1E = avgUnk1E;
    avgTimer = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumTimer, partnerCount);
    heroB->subTimer = avgTimer;
    heroA->subTimer = avgTimer;
    *(s32 *)(gWorkBuf + 0x5470) = 0;
    ctx = gWorkBuf;
    *(s32 *)(ctx + 0x5474) = -0x14;
    *(s32 *)(ctx + 0x5478) = 0xB3;
    *(s32 *)(ctx + 0x547C) = obj->part->unkF5 - obj->rate;
    if (obj == heroA && (heroB->mode & 6) == 2) {
        heroB->state = (void (*)(struct Actor *))set_follow_handle;
    }
    if (obj == heroB && (heroA->mode & 6) == 2) {
        heroA->state = (void (*)(struct Actor *))set_follow_handle;
    }
    obj->state = follow_focus_settle;
}

/* Ends a hero's follow move: sets hero A's (0x2027) or hero B's (0x2056) action and pose mode 1; when
   the hero is in mode 2 or 4, it jumps to its target (whole pixels plus its offsets, 10 to the right
   for the World.unk7C hero and 14 for the other) with an arc 14 pixels high, at speed 0x200. Then
   waits in end_hero_follow. */
void follow_focus_settle(struct Actor *obj)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *hero7C;
    s32 mode;

    if (obj == heroA) {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2027, 0);
    }
    if (obj == heroB) {
        sprite_set_action((struct SpriteObj *)obj, 1, 0x2056, 0);
    }
    obj->sprite->flags.bits.mode = 1;
    hero7C = &((struct ActorPart *)gWorld->active)->body;
    if (obj == hero7C) {
        mode = hero7C->mode & 6;
        if (mode == 2 || mode == 4) {
            s32 x = obj->baseX / 0x100 + (s8)(u8)hero7C->ofsX + 10;
            s32 y = obj->baseY / 0x100 + (s8)(u8)hero7C->ofsY;
            s16 height;

            place_targets(obj, x, y, 0, -1);
            height = obj->baseZ / 0x100 + 14;
            hero7C->arcHeight = height;
            set_motion_offsets(obj, 0x200);
        }
    } else {
        mode = obj->mode & 6;
        if (mode == 2 || mode == 4) {
            s32 x = obj->baseX / 0x100 + (s8)(u8)obj->ofsX + 14;
            s32 y = obj->baseY / 0x100 + (s8)(u8)obj->ofsY;
            s16 height;

            place_targets(obj, x, y, 0, -1);
            height = obj->baseZ / 0x100 + 14;
            obj->arcHeight = height;
            set_motion_offsets(obj, 0x200);
        }
    }
    obj->state = (void (*)(struct Actor *))end_hero_follow;
}

struct HeroData
{
    struct ActorPart *first;
    u8 filler4[0xD8 - 0x04];
    s32 unkD8; /* drop_to_focus: the x it flies back in to and stops at */
    s32 unkDC; /* drop_to_focus: the y it flies back in at */
    u8 filler0E0[0x106 - 0xE0];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x110 - 0x10A];
    u8 unk110 : 5;
    u8 unk110_5 : 3;
};

struct ChildNode
{
    struct ChildNode *next;
};

struct ChildList
{
    u8 filler0[0x04];
    struct Sprite *sprite;
    struct ChildNode *head;
};

static inline void *focus_obj(void)
{
    return gWorld->focus24C;
}

/* If the body's sprite is visible (flag 8), spawns its follow child (object 0x2089) from
 * hero B's data, links it as body->child, and falls to the ground if its mode says it is
 * airborne. Then resets the body's follow state. */
void follow_spawn_child(struct Actor *body)
{
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *child;
    s32 childMode;

    if (body->sprite->flags.byte & 8)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)(struct HeroData *)hero_b->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action((struct SpriteObj *)child, 0, 0, 0);
        child->flags78 &= 0x1F;
        body->child = child;
        sprite_node_take_link((struct NodeDesc *)child);
        childMode = child->mode & 6;
        if (childMode == 2 || childMode == 4)
        {
            child->state = (void (*)(struct Actor *))(void (*)(struct Actor *))sprite_nodes_fall;
        }
        reset_follow_state(body);
    }
}

/*
 * Hero state, a button-mash push: shows the hero's button part above it (part 1 for hero A, 2 for
 * hero B) and drops a particle every 16-19 frames. The hero slides left towards body->phase, a limit
 * that creeps left by 0x19 a frame and jumps 4 pixels left each time its button (A for hero A, B for
 * hero B) is pressed. Once it reaches 12 pixels right of the focus object, it walks to 0x30 pixels
 * left of it and goes on to release_other_hero.
 */
void follow_focus_x(struct Actor *body)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    struct Actor *hero_a = &world->heroA->body;
    struct Actor *hero_b = &world->heroB->body;
    s32 particleDelay;
    s32 speed;
    s32 stopX;

    {
        s32 worldFlags = world->flags;

        world->flags = worldFlags | 0x10;
    }
    if (body == hero_a)
        set_body_part((struct SpriteObj *)body, 1, 0, -0x24, 1);
    else
        set_body_part((struct SpriteObj *)body, 2, 0, -0x24, 1);

    /* a falling particle every 16-19 frames */
    particleDelay = rand_below(4, mt19937_next()) + 0x10;
    if ((u32)particleDelay < (u32)body->paramA0)
    {
        body->paramA0 = 0;
        spawn_fall_particle(body);
    }
    body->paramA0++;

    /* the hero's button pushes the limit 4 pixels further and plays the push action */
    if ((body == hero_a && (gSys.keys[1].pressed & 1) != 0)
        || (body == hero_b && (gSys.keys[1].pressed & 2) != 0))
    {
        body->param9C -= 0x400;
        if (body->sprite->anim != 2)
            sprite_set_action((struct SpriteObj *)body, 2, 0, 0);
    }
    if (body->sprite->flags.byte & 8)
        sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
    body->param9C -= 0x19;

    /* slide left, but not past the limit */
    speed = (s32)(((double)(((struct HeroData *)body->part)->unk106 / ((body->subTimer * 0x99) / 0x100)) + 1.2) * 256.0);
    body->posX -= speed;
    if (body->posX < body->param9C)
        body->posX = body->param9C;

    stopX = (s16)obj_last_x(focus_obj()) * 0x100 + 0xC00;
    if (stopX >= body->posX)
    {
        body->posX = stopX;
        obj_free_parts((struct SpriteObj *)body);
        if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
        {
            s32 offsetY = body->sprite->y;
            s32 x = (s16)obj_last_x(focus_obj()) - 0x30;
            s32 y = (s16)obj_last_y(focus_obj()) + offsetY;

            place_targets(body, x, y, 0, -1);
            set_motion_start(body, 0x200);
        }
        body->state = (void (*)(struct Actor *))release_other_hero;
    }
}

// Hero state when a push is knocked back: frees the hero's parts, plays the knock-back action 3 and
// starts the hop's progress window (0 to 0x4000 in data->unk108 + 100 - level frames, or at once when
// that is 0). Picks 2-4 falling particles for follow_focus_wait, which runs the hop.
void prepare_follow_focus(struct Actor *body)
{
    struct FollowFlagBits
    {
        u8 unk0 : 5;
        u8 progressDone : 1;
        u8 unk6 : 2;
    };

    obj_free_parts((struct SpriteObj *)body);
    if (body == &gWorld->slots[HERO_SLOT_A]->body)
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
    }
    body->sprite->flags.bits.mode = 1;
    /* on the field (mode bits 1-2 are 1 or 2) */
    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        s32 frames = ((struct HeroData *)body->part)->unk108 + 100;

        body->motionStart = (frames != (s16)body->unk1E)
            ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, frames - (s16)body->unk1E)
            : 0x4000;
        body->progress = 0;
        ((struct FollowFlagBits *)&body->flags)->progressDone = 0;
    }
    body->paramA0 = 0;
    body->paramA4 = rand_below(3, mt19937_next()) + 2;
    body->state = (void (*)(struct Actor *))follow_focus_wait;
}

static inline void set_hero_anim(struct Actor *body, u32 anim)
{
    sprite_set_action((struct SpriteObj *)body, 1, anim, 0);
}

// Hero state after a push is knocked back (prepare_follow_focus): runs the knock-back hop and drops
// its 2-4 falling particles, one every 4-7 frames. When the hop ends (flags bit 5), the other hero
// is knocked back too if it is still pushing, this hero plays its push animation (0x2027 hero A,
// 0x2056 hero B), its limit restarts at targetX, and it goes back to pushing (follow_focus_x).
void follow_focus_wait(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;
    s32 delay;

    state_stack_advance_progress(body);
    if (body->paramA4 != 0)
    {
        delay = body->paramA0 - 1;
        body->paramA0 = delay;
        if (delay <= 0)
        {
            body->paramA0 = rand_below(4, mt19937_next()) + 4;
            body->paramA4--;
            spawn_fall_particle(body);
        }
    }
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if ((void (*)(struct Actor *))hero_b->state == follow_focus_x)
            {
                hero_b->state = (void (*)(struct Actor *))prepare_follow_focus;
            }
        }
        if (body == hero_b)
        {
            if ((void (*)(struct Actor *))hero_a->state == follow_focus_x)
            {
                hero_a->state = (void (*)(struct Actor *))prepare_follow_focus;
            }
        }
        {
            struct WorldView *world = (struct WorldView *)gWorld;
            struct Actor *hero_a = &world->heroA->body;
            struct Actor *hero_b = &world->heroB->body;

            if (body == hero_a)
            {
                set_hero_anim(body, 0x2027);
            }
            if (body == hero_b)
            {
                set_hero_anim(body, 0x2056);
            }
        }
        body->sprite->flags.bits.mode = 0;
        body->param9C = body->baseX;
        body->paramA0 = 0;
        body->motionStart = 0;
        body->state = (void (*)(struct Actor *))follow_focus_x;
    }
}

/* For a body in follow mode (mode & 6 is 2 or 4), sets its handle to 0x4000 / (target - level), where target
 * is data->unk108 + 100 (0x4000 when they are equal), clears unk7E and flags bit 5, then moves the body on
 * to follow_focus_end. */
void set_follow_handle(struct Actor *body)
{
    struct FollowFlagBits
    {
        u8 unk0 : 5;
        u8 bit5 : 1;
        u8 unk6 : 2;
    };

    if ((body->mode & 6) == 2 || (body->mode & 6) == 4)
    {
        s32 target = ((struct HeroData *)body->part)->unk108 + 0x64;

        body->motionStart = (target != (s16)body->unk1E)
            ? MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, target - (s16)body->unk1E)
            : 0x4000;
        body->progress = 0;
        ((struct FollowFlagBits *)&body->flags)->bit5 = 0;
    }
    body->state = (void (*)(struct Actor *))follow_focus_end;
}

/* Ends the approach to the focus: state_stack_advance_progress runs the motion, and once it finishes (flags bit 5)
 * the other hero, if it is still sliding in (follow_focus_x), is set to prepare_follow_focus. This hero then
 * moves on to follow_focus_settle. */
void follow_focus_end(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if ((void (*)(struct Actor *))hero_b->state == follow_focus_x)
            {
                hero_b->state = (void (*)(struct Actor *))prepare_follow_focus;
            }
        }
        if (body == hero_b)
        {
            if ((void (*)(struct Actor *))hero_a->state == follow_focus_x)
            {
                hero_a->state = (void (*)(struct Actor *))prepare_follow_focus;
            }
        }
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))follow_focus_settle;
    }
}

/* Ends a follow: hero A or B goes back to its idle action (0x2027 / 0x2056), its sprite's mode is
 * cleared to 0, and the body starts follow_focus_x from its targetX. */
void reset_follow_state(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    if (body == hero_a)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x2027, 0);
    }
    if (body == hero_b)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x2056, 0);
    }
    body->sprite->flags.bits.mode = 0;
    body->param9C = body->baseX;
    body->paramA0 = 0;
    body->motionStart = 0;
    body->state = (void (*)(struct Actor *))follow_focus_x;
}

/*
 * Steps the hero's motion. When the body is flagged (0x20), the other hero is set back to following
 * (reset_follow_state if it is carrying a child, otherwise follow_focus_settle), and this body goes on
 * to drop_child_when_empty.
 */
void release_other_hero(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            if ((void (*)(struct Actor *))hero_b->state != 0)
            {
                if (hero_b->child != 0)
                {
                    reset_follow_state(hero_b);
                }
                else
                {
                    follow_focus_settle(hero_b);
                }
            }
        }
        if (body == hero_b)
        {
            if ((void (*)(struct Actor *))hero_a->state != 0)
            {
                if (hero_a->child != 0)
                {
                    reset_follow_state(hero_a);
                }
                else
                {
                    follow_focus_settle(hero_a);
                }
            }
        }
        body->state = (void (*)(struct Actor *))drop_child_when_empty;
    }
}

/* Hero state at the end of a follow move (see follow_focus_settle): steps the motion, and once the
 * body has arrived (flags 0x20) it resets the hero's action to 0 and goes on to follow_spawn_child. */
void end_hero_follow(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body == hero_a)
        {
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
        if (body == hero_b)
        {
            sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
        }
        body->state = (void (*)(struct Actor *))follow_spawn_child;
    }
}

/* Once a hero's child has no sprite nodes left in its list, releases the child, clears the
   hero's child pointer and stops its state handler. */
void drop_child_when_empty(struct Actor *body)
{
    struct Actor *child = body->child;
    struct ChildNode *head = ((struct ChildList *)child->node)->head;
    struct ChildNode *afterHead = head->next;

    if (afterHead == 0)
    {
        obj_release((struct PoolObj *)child);
        body->child = (struct Actor *)afterHead;
        body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))afterHead;
    }
}
