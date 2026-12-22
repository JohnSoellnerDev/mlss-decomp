/* Hero pair setup: pair motion tuning, random walk before a detach, coin particles and follow
 * children. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sys.h"
#include "struct/sprite.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_setup.h"
#include "hero/pair_start.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "system/ram_routines.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/sprite_node.h"

// Animations heroA and heroB play when they go back to hero_random_walk (sprite_set_action mode 1).
#define HERO_A_WALK_ANIM 0x2027
#define HERO_B_WALK_ANIM 0x2056

// Sound played (play_sound queues it) when a hero goes back to hero_random_walk.
#define SOUND_PAIR_END 0x3F

#define FLEE (gWorkBuf->flee)

// Actor.handle for a motion of `frames` frames: the progress added per frame, 0x4000 being the
// whole motion (see state_stack_advance_progress). Evaluates `frames` twice.
#define MOTION_RATE(frames) ((frames) != 0 ? DIV(PATH_END, (frames)) : 0x4000)

/* Starts a bros move with state_pair_setup_motion. */
u32 pair_begin_setup(struct Actor *self)
{
    START_HERO_ATTACK(self, state_pair_setup_motion);
    return 1;
}

/* Fills in the pair motion tuning from obj's rate, timer and data: the motion kind, the short/long
   move switches, the rate ratio, the particle delays, the frame counts and the particle count. */
static inline void pair_setup_tuning(struct Actor *self)
{
    s32 speed;
    s32 over;
    s32 quarter;

    if (self->part->speed >= self->vz)
        FLEE.speedFactor = 3;
    else
        FLEE.speedFactor = 2;
    speed = (self->part->speed << 8) / self->vz * FLEE.speedFactor / 256;
    FLEE.runBase = 0;
    FLEE.runRandom = 1;
    if (speed > 8)
    {
        FLEE.runBase = 7;
        FLEE.runRandom = 0;
    }
    if (speed <= 0)
    {
        FLEE.runBase = 1;
        FLEE.runRandom = 0;
    }
    {
        s32 *ratio = &FLEE.speedRatio;

        *ratio = ((self->part->speed << 8) / self->vz + 0x100) / 256;
    }
    if (FLEE.speedRatio > 4)
        FLEE.speedRatio = 4;
    if (FLEE.speedRatio <= 0)
        FLEE.speedRatio = 1;
    quarter = self->part->level / 4;
    FLEE.coinDelay = 16 - quarter;
    if (FLEE.coinDelay < 4)
        FLEE.coinDelay = 4;
    FLEE.coinDelayRange = 10 - (self->vx - self->part->level);
    if (FLEE.coinDelayRange < 4)
        FLEE.coinDelayRange = 4;
    if (FLEE.coinDelayRange > 14)
        FLEE.coinDelayRange = 14;
    {
        s32 *const base = &FLEE.stumbleFrames;

        *base = (self->part->stache << 8) / ((s16)self->vy + self->vx * 51 / 256) * 70 / 256 + 50;
    }
    FLEE.stumbleStep = self->part->stache - (s16)self->vy;
    if (FLEE.stumbleStep < 4)
        FLEE.stumbleStep = 4;
    if (FLEE.stumbleStep > 8)
        FLEE.stumbleStep = 8;
    over = self->vx - self->part->level;
    if (over < 0)
        over = 0;
    FLEE.stumbleCoins = self->part->level / 2 + over * (self->part->level * 25 + 0xC0) / 256;
    if (self->part->level < FLEE.stumbleCoins)
        FLEE.stumbleCoins = self->part->level;
}

/* Pair state after the setup: averages rate, speed and timer of the party members in mode 4 into
   both heroes, fills in the motion tuning, sends the other hero (if it is in mode 2) to
   start_random_handle and continues with pair_end_heroes. */
void state_pair_setup_motion(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 count = 0;
    s32 sumX = 0;
    s32 sumW = 0;
    s32 sumR = 0;
    s32 i;
    s32 rate;
    s32 timer;
    s32 timer2;

    for (i = 0; i < 6; i++)
    {
        struct ActorPart *p = gWorld->slots[i];

        if (p->body.mode.bits.side == SIDE_ENEMY)
        {
            sumX += p->level;
            sumW += p->stache;
            sumR += p->speed;
            count++;
        }
    }
    rate = DIV(sumX, count);
    luigi->vx = rate;
    mario->vx = rate;
    timer = DIV(sumW, count);
    luigi->vy = timer;
    mario->vy = timer;
    timer2 = DIV(sumR, count);
    luigi->vz = timer2;
    mario->vz = timer2;

    pair_setup_tuning(self);
    if (self == mario && luigi->mode.bits.side == SIDE_HERO)
    {
        luigi->state = start_random_handle;
    }
    if (self == luigi && mario->mode.bits.side == SIDE_HERO)
    {
        mario->state = start_random_handle;
    }
    self->state = pair_end_heroes;
}

/* Ends a hero's pair move: sets hero A's (0x2027) or hero B's (0x2056) action, sets its pose mode to
   1 and, when the hero is in mode 2 or 4, sends it to its target position (whole pixels, plus its
   offsets, 10 to the right for the World.motionSpeed hero and 14 for the other), 14 pixels up, at speed
   0x200. Then sets slot 0x2B and waits in hero_motion_done. */
void pair_end_heroes(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct ActorPart *hero7C;

    if (self == mario)
    {
        sprite_set_action(self, 1, 0x2027, 0);
    }
    if (self == luigi)
    {
        sprite_set_action(self, 1, 0x2056, 0);
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    hero7C = gWorld->active;
    if (self == &hero7C->body)
    {
        if (ACTOR_ACTIVE(&hero7C->body))
        {
            place_targets(self, self->baseX / 0x100 + hero7C->body.ofsX + 10,
                          self->baseY / 0x100 + hero7C->body.ofsY, 0, -1);
            hero7C->body.arcHeight = self->baseZ / 0x100 + 0xe;
            set_motion_offsets(self, 0x200);
        }
    }
    else if (ACTOR_ACTIVE(self))
    {
        place_targets(self, self->baseX / 0x100 + self->ofsX + 0xe, self->baseY / 0x100 + self->ofsY, 0, -1);
        self->arcHeight = self->baseZ / 0x100 + 0xe;
        set_motion_offsets(self, 0x200);
    }
    play_sound(0x2b, -1);
    self->state = hero_motion_done;
}

/* While the actor is visible, spawns its child from hero B's data, links it to
 * the actor, and makes it fall if its mode is 2 or 4. Then resets the actor's
 * random walk. */
void spawn_child_on_visible(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    if (self->sprite->flags.bits.animDone)
    {
        child = obj_spawn(luigi->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action(child, 0, 0, 0);
        child->showFlags.bits.shadow = 0;
        self->child = child;
        sprite_node_take_link(child);
        if (ACTOR_ACTIVE(child))
        {
            child->state = sprite_nodes_fall;
        }
        hero_random_walk_reset(self);
    }
}

static inline void *walk_focus(void)
{
    return gWorld->battleMap;
}

/* One frame of a hero walking on its own (the random walk before it detaches): drops dust particles at
   random intervals, speeds up the walk when its key is held, scrolls it left and stops it at the focus
   object's position, then sets it to wait for detach. */
void hero_random_walk(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 particleDelay;
    u32 rnd;
    s32 stopX;

    gWorld->brosFlags.bits.showButtons = 1;
    if (self == mario)
        set_body_part(self, 1, 0, -0x24, 1);
    else
        set_body_part(self, 2, 0, -0x24, 1);

    particleDelay = FLEE.coinDelay + rand_below(FLEE.coinDelayRange, mt19937_next());
    if (particleDelay < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        spawn_fall_particle(self);
    }
    self->work.flee.frames++;

    if ((self == mario && (gSys.keys[1].pressed & 1) != 0) ||
        (self == luigi && (gSys.keys[1].pressed & 2) != 0))
    {
        rnd = rand_below(FLEE.speedFactor, mt19937_next());
        self->work.flee.x -=
            (s32)((FLEE.runBase * 1.4 +
                   FLEE.runRandom *
                       (rnd * 0.5 + 0.3 + ((self->part->speed << 8) / self->vz) * FLEE.speedFactor / 0x100)) *
                  256.0);
        if (self->sprite->anim != 2)
            sprite_set_action(self, 2, 0, 0);
    }
    if (self->sprite->flags.bits.animDone)
        sprite_set_action(self, 1, 0, 0);
    self->work.flee.x -= 0x19;

    self->posX -= 0x200;
    if (self->posX < self->work.flee.x)
        self->posX = self->work.flee.x;

    stopX = obj_last_x(walk_focus()) * 0x100 + 0xC00;
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        obj_free_parts(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            place_targets(self, obj_last_x(walk_focus()) - 0xC, obj_last_y(walk_focus()) + offsetY, 0, -1);
            set_motion_start(self, 0x200);
        }
        self->state = hero_detach_wait;
    }
}

// Ends a hero's pair move: frees its parts, plays action 3 and, in modes 2 and 4, restarts its motion with a
// random duration (MOTION_RATE draws the random duration twice: once for the zero check, once for the
// division). Then counts down the falling particles.
void pair_finish_handle(struct Actor *self)
{
    obj_free_parts(self);
    if (self == &gWorld->slots[SLOT_MARIO]->body)
    {
        sprite_set_action(self, 3, 0, 0);
    }
    else
    {
        sprite_set_action(self, 3, 0, 0);
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(0x2e, -1);
    if (ACTOR_ACTIVE(self))
    {
        self->motionStart =
            MOTION_RATE(FLEE.stumbleFrames + rand_below(3, mt19937_next()) * FLEE.stumbleStep);
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->work.flee.frames = 0;
    self->work.flee.stumbles = FLEE.stumbleCoins;
    self->state = pair_repeat_countdown;
}

// Plays animation `anim` on the hero's sprite (sprite_set_action mode 1).
static inline void hero_play_anim(struct Actor *obj, u32 anim)
{
    sprite_set_action(obj, 1, anim, 0);
}

// Plays sound `id` at the current volume.
static inline void play_sound_default(u32 id)
{
    play_sound(id, -1);
}

// State after pair_finish_handle: runs the motion, dropping a coin (spawn_fall_particle) every
// 2-5 frames until `repeats` runs out. When the motion is done, hands the partner (if it is
// walking) to pair_finish_handle, and sends this hero back to hero_random_walk.
void pair_repeat_countdown(struct Actor *self)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *curA;
    struct Actor *curB;

    state_stack_advance_progress(self);
    if (self->work.flee.stumbles != 0)
    {
        if (--self->work.flee.frames <= 0)
        {
            self->work.flee.frames = rand_below(4, mt19937_next()) + 2;
            self->work.flee.stumbles--;
            spawn_fall_particle(self);
        }
    }
    if (self->flags.motion.done)
    {
        if (self == heroA && heroB->state == hero_random_walk)
        {
            heroB->state = pair_finish_handle;
        }
        if (self == heroB && heroA->state == hero_random_walk)
        {
            heroA->state = pair_finish_handle;
        }
        curA = &gWorld->slots[SLOT_MARIO]->body;
        curB = &gWorld->slots[SLOT_LUIGI]->body;

        if (self == curA)
        {
            hero_play_anim(self, HERO_A_WALK_ANIM);
        }
        if (self == curB)
        {
            hero_play_anim(self, HERO_B_WALK_ANIM);
        }
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.flee.x = self->baseX;
        self->work.flee.frames = 0;
        self->motionStart = 0;
        self->state = hero_random_walk;
        play_sound_default(SOUND_PAIR_END);
    }
}

// When the actor is in pair mode 2 or 4, starts a new motion lasting FLEE.stumbleFrames plus 0-2 times
// FLEE.stumbleStep frames; then waits in pair_switch_wait.
void start_random_handle(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        self->motionStart =
            MOTION_RATE(FLEE.stumbleFrames + rand_below(3, mt19937_next()) * FLEE.stumbleStep);
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->state = pair_switch_wait;
}

/* Steps every falling particle in the actor's slot list: moves it by its velocity and applies
 * gravity (0x66 a frame). On landing (z reaches 0) it bounces at half speed and half height, and
 * a particle whose bounce is too small (vz <= 0xFF) is taken off the list and released. */
void sprite_nodes_fall(struct Actor *self)
{
    struct SpriteNode *prev = self->node->chain;
    struct SpriteNode *particle;
    while (1)
    {
        particle = prev->next;
        if (particle == NULL)
            return;
        particle->x += particle->vx;
        particle->y += particle->vy;
        particle->z += particle->vz;
        particle->vz -= 0x66;
        if (particle->z > 0)
        {
            prev = particle;
            continue;
        }
        particle->z = 0;
        particle->vx /= 2;
        particle->vy /= 2;
        particle->vz = -particle->vz / 2;
        if (particle->vz <= 0xFF)
        {
            particle->z = 0;
            prev->next = sprite_node_release(particle);
        }
    }
}

/*
 * Drops one coin: if the party has any coins left (the u16 at gParty + 0x88), takes one and throws
 * a coin sprite out from 6 px right of obj's target point, at its height offset minus 0x16: x speed
 * 0x180-0x2FF, y speed -0x4C..0x4C, rising at 0x280-0x3FF (sprite_nodes_fall makes it fall and
 * bounce). The coin joins the list of obj's child, and the coin sound (0x2C) plays.
 */
void spawn_fall_particle(struct Actor *self)
{
    s32 speedBase = 0x180;

    if (gParty->coins != 0)
    {
        struct SpriteNode *coin;
        struct SpriteNode *head;

        gParty->coins--;
        coin = sprite_node_alloc_default();
        coin->x = self->baseX + 0x600;
        coin->y = self->baseY;
        coin->z = self->baseZ + (self->ofsZ - 0x16) * 0x100;
        coin->vx = rand_below(speedBase, mt19937_next());
        coin->vx += speedBase;
        coin->vy = 0x4C - rand_below(0x99, mt19937_next());
        coin->vz = rand_below(speedBase, mt19937_next());
        coin->vz += 0x280;
        head = self->child->node->chain;
        coin->next = head->next;
        head->next = coin;
        play_sound(0x2C, -1);
    }
}

/* Waits for the pair's switch to finish: once this object's flag 0x20 is set, the other hero (if it is
   still walking randomly) is sent to pair_finish_handle, and this object moves on to pair_end_heroes. */
void pair_switch_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == hero_random_walk)
        {
            luigi->state = pair_finish_handle;
        }
        if (self == luigi && mario->state == hero_random_walk)
        {
            mario->state = pair_finish_handle;
        }
        self->state = pair_end_heroes;
    }
}

/* Restarts an actor's random walk: sets the walk sprite action for hero A
 * (0x2027) or hero B (0x2056), clears the pose mode and the clock, loads the
 * walk time from targetX, and moves to hero_random_walk. */
void hero_random_walk_reset(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self == mario)
    {
        sprite_set_action(self, 1, 0x2027, 0);
    }
    if (self == luigi)
    {
        sprite_set_action(self, 1, 0x2056, 0);
    }
    self->sprite->flags.bits.mode = ANIM_LOOP;
    self->work.flee.x = self->baseX;
    self->work.flee.frames = 0;
    self->motionStart = 0;
    self->state = hero_random_walk;
    play_sound(0x3F, -1);
}

/* Waits for the actor to leave its hold (flag 0x20 in flags79). Then releases its pose and, when it was
 * one of the two heroes and the other hero is not held, gets that hero moving again: a random walk if it
 * has a child, otherwise the pair ends. Afterwards the actor waits for its child to be released. */
void hero_detach_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(self);
    if (self->flags.motion.done)
    {
        obj_detach_active(self->sprite);
        if (self == mario && !luigi->sprite->flags.bits.refresh)
        {
            if (luigi->child != NULL)
            {
                hero_random_walk_reset(luigi);
            }
            else
            {
                pair_end_heroes(luigi);
            }
        }
        if (self == luigi && !mario->sprite->flags.bits.refresh)
        {
            if (mario->child != NULL)
            {
                hero_random_walk_reset(mario);
            }
            else
            {
                pair_end_heroes(mario);
            }
        }
        self->state = child_release_when_empty;
    }
}

/* Steps the hero body's motion. When the motion-done bit (0x20 in flags79) is set, stops the
 * action of hero A or hero B if this body is one of them, and moves the body on to
 * spawn_child_on_visible. */
void hero_motion_done(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(self);
    if (self->flags.motion.done)
    {
        if (self == mario)
        {
            sprite_set_action(self, 0, 0, 0);
        }
        if (self == luigi)
        {
            sprite_set_action(self, 0, 0, 0);
        }
        self->state = spawn_child_on_visible;
    }
}

/* Once the child's slot list has no sprite nodes left (head->next is NULL), releases the child,
 * clears obj->child and ends this state (state 0). Otherwise waits. */
void child_release_when_empty(struct Actor *self)
{
    if (self->child->node->chain->next == NULL)
    {
        obj_release(self->child);
        self->child = NULL;
        self->state = NULL;
    }
}

/* Starts a bros move with pair_sum_offsets. */
u32 pair_begin_setup_b(struct Actor *self)
{
    START_HERO_ATTACK(self, pair_sum_offsets);
    return 1;
}

// Averages the active partners' values into both heroes' rate, vy and timer, writes the pair
// tuning to the work buffer, and starts the follow: a hero still in mode 2 when the other one
// starts it gets set_follow_handle.
void pair_sum_offsets(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 partnerCount = 0;
    s32 sumRate = 0;
    s32 sumUnk1E = 0;
    s32 sumTimer = 0;
    s32 i;
    s32 avgRate;
    s32 avgUnk1E;
    s32 avgTimer;

    for (i = 0; i < 6; i++)
    {
        struct ActorPart *partner = gWorld->slots[i];

        if (partner->body.mode.bits.side == SIDE_ENEMY)
        {
            sumRate += partner->level;
            sumUnk1E += partner->stache;
            sumTimer += partner->speed;
            partnerCount++;
        }
    }
    avgRate = DIV(sumRate, partnerCount);
    luigi->vx = avgRate;
    mario->vx = avgRate;
    avgUnk1E = DIV(sumUnk1E, partnerCount);
    luigi->vy = avgUnk1E;
    mario->vy = avgUnk1E;
    avgTimer = DIV(sumTimer, partnerCount);
    luigi->vz = avgTimer;
    mario->vz = avgTimer;
    *&FLEE.speedFactor = 0;
    FLEE.speedRatio = -0x14;
    FLEE.coinDelay = 0xB3;
    FLEE.coinDelayRange = self->part->level - self->vx;
    if (self == mario && luigi->mode.bits.side == SIDE_HERO)
    {
        luigi->state = set_follow_handle;
    }
    if (self == luigi && mario->mode.bits.side == SIDE_HERO)
    {
        mario->state = set_follow_handle;
    }
    self->state = follow_focus_settle;
}

/* Ends a hero's follow move: sets hero A's (0x2027) or hero B's (0x2056) action and pose mode 1; when
   the hero is in mode 2 or 4, it jumps to its target (whole pixels plus its offsets, 10 to the right
   for the World.motionSpeed hero and 14 for the other) with an arc 14 pixels high, at speed 0x200. Then
   waits in end_hero_follow. */
void follow_focus_settle(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hero7C;

    if (self == mario)
    {
        sprite_set_action(self, 1, 0x2027, 0);
    }
    if (self == luigi)
    {
        sprite_set_action(self, 1, 0x2056, 0);
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    hero7C = &gWorld->active->body;
    if (self == hero7C)
    {
        if (ACTOR_ACTIVE(hero7C))
        {
            place_targets(self, self->baseX / 0x100 + hero7C->ofsX + 10, self->baseY / 0x100 + hero7C->ofsY,
                          0, -1);
            hero7C->arcHeight = self->baseZ / 0x100 + 14;
            set_motion_offsets(self, 0x200);
        }
    }
    else if (ACTOR_ACTIVE(self))
    {
        place_targets(self, self->baseX / 0x100 + self->ofsX + 14, self->baseY / 0x100 + self->ofsY, 0, -1);
        self->arcHeight = self->baseZ / 0x100 + 14;
        set_motion_offsets(self, 0x200);
    }
    self->state = end_hero_follow;
}

static inline void *focus_obj(void)
{
    return gWorld->battleMap;
}

/* If the body's animation has ended, spawns its follow child (object 0x2089) from hero B's data, links it as
 * body->child, and falls to the ground if its mode says it is airborne. Then resets the body's follow state. */
void follow_spawn_child(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    if (self->sprite->flags.bits.animDone)
    {
        child = obj_spawn(luigi->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action(child, 0, 0, 0);
        child->showFlags.bits.shadow = 0;
        self->child = child;
        sprite_node_take_link(child);
        if (ACTOR_ACTIVE(child))
        {
            child->state = sprite_nodes_fall;
        }
        reset_follow_state(self);
    }
}

/*
 * Hero state, a button-mash push: shows the hero's button part above it (part 1 for hero A, 2 for
 * hero B) and drops a particle every 16-19 frames. The hero slides left towards body->phase, a limit
 * that creeps left by 0x19 a frame and jumps 4 pixels left each time its button (A for hero A, B for
 * hero B) is pressed. Once it reaches 12 pixels right of the focus object, it walks to 0x30 pixels
 * left of it and goes on to release_other_hero.
 */
void follow_focus_x(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 speed;
    s32 stopX;

    gWorld->brosFlags.bits.showButtons = 1;
    if (self == mario)
        set_body_part(self, 1, 0, -0x24, 1);
    else
        set_body_part(self, 2, 0, -0x24, 1);
    /* a falling particle every 16-19 frames */
    if ((rand_below(4, mt19937_next()) + 0x10) < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        spawn_fall_particle(self);
    }
    self->work.flee.frames++;
    /* the hero's button pushes the limit 4 pixels further and plays the push action */
    if ((self == mario && (gSys.keys[1].pressed & 1) != 0) ||
        (self == luigi && (gSys.keys[1].pressed & 2) != 0))
    {
        self->work.flee.x -= 0x400;
        if (self->sprite->anim != 2)
            sprite_set_action(self, 2, 0, 0);
    }
    if (self->sprite->flags.bits.animDone)
        sprite_set_action(self, 1, 0, 0);
    self->work.flee.x -= 0x19;
    /* slide left, but not past the limit */
    speed = ((self->part->speed / ((self->vz * 0x99) / 0x100)) + 1.2) * 256.0;
    self->posX -= speed;
    if (self->posX < self->work.flee.x)
        self->posX = self->work.flee.x;

    stopX = obj_last_x(focus_obj()) * 0x100 + 0xC00;
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        obj_free_parts(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            place_targets(self, obj_last_x(focus_obj()) - 0x30, obj_last_y(focus_obj()) + offsetY, 0, -1);
            set_motion_start(self, 0x200);
        }
        self->state = release_other_hero;
    }
}

// Hero state when a push is knocked back: frees the hero's parts, plays the knock-back action 3 and
// starts the hop's progress window (0 to 0x4000 in data->stache + 100 - level frames, or at once when
// that is 0). Picks 2-4 falling particles for follow_focus_wait, which runs the hop.
void prepare_follow_focus(struct Actor *self)
{
    obj_free_parts(self);
    if (self == &gWorld->slots[SLOT_MARIO]->body)
    {
        sprite_set_action(self, 3, 0, 0);
    }
    else
    {
        sprite_set_action(self, 3, 0, 0);
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    /* on the field (mode bits 1-2 are 1 or 2) */
    if (ACTOR_ACTIVE(self))
    {
        s32 frames = self->part->stache + 100;

        self->motionStart = (frames != self->vy) ? DIV(PATH_END, frames - self->vy) : 0x4000;
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->work.flee.frames = 0;
    self->work.flee.stumbles = rand_below(3, mt19937_next()) + 2;
    self->state = follow_focus_wait;
}

static inline void set_hero_anim(struct Actor *body, u32 anim)
{
    sprite_set_action(body, 1, anim, 0);
}

// Hero state after a push is knocked back (prepare_follow_focus): runs the knock-back hop and drops its 2-4
// falling particles, one every 4-7 frames. When the hop ends, the other hero is knocked back too if it is
// still pushing, this hero plays its push animation (0x2027 hero A, 0x2056 hero B), its limit restarts at
// targetX, and it goes back to pushing (follow_focus_x).
void follow_focus_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 delay;

    state_stack_advance_progress(self);
    if (self->work.flee.stumbles != 0)
    {
        delay = self->work.flee.frames - 1;
        self->work.flee.frames = delay;
        if (delay <= 0)
        {
            self->work.flee.frames = rand_below(4, mt19937_next()) + 4;
            self->work.flee.stumbles--;
            spawn_fall_particle(self);
        }
    }
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == follow_focus_x)
        {
            luigi->state = prepare_follow_focus;
        }
        if (self == luigi && mario->state == follow_focus_x)
        {
            mario->state = prepare_follow_focus;
        }
        {
            struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
            struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

            if (self == mario)
            {
                set_hero_anim(self, 0x2027);
            }
            if (self == luigi)
            {
                set_hero_anim(self, 0x2056);
            }
        }
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.flee.x = self->baseX;
        self->work.flee.frames = 0;
        self->motionStart = 0;
        self->state = follow_focus_x;
    }
}

/* For a body in follow mode (mode & 6 is 2 or 4), sets its handle to 0x4000 / (target - level), where target
 * is data->stache + 100 (0x4000 when they are equal), clears progress and flags bit 5, then moves the body on
 * to follow_focus_end. */
void set_follow_handle(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        s32 target = self->part->stache + 0x64;

        self->motionStart = (target != self->vy) ? DIV(PATH_END, target - self->vy) : 0x4000;
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->state = follow_focus_end;
}

/* Ends the approach to the focus: state_stack_advance_progress runs the motion, and once it finishes the
 * other hero, if it is still sliding in (follow_focus_x), is set to prepare_follow_focus. This hero then
 * moves on to follow_focus_settle. */
void follow_focus_end(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    state_stack_advance_progress(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == follow_focus_x)
        {
            luigi->state = prepare_follow_focus;
        }
        if (self == luigi && mario->state == follow_focus_x)
        {
            mario->state = prepare_follow_focus;
        }
        self->state = follow_focus_settle;
    }
}

/* Ends a follow: hero A or B goes back to its idle action (0x2027 / 0x2056), its sprite's mode is
 * cleared to 0, and the body starts follow_focus_x from its targetX. */
void reset_follow_state(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self == mario)
    {
        sprite_set_action(self, 1, 0x2027, 0);
    }
    if (self == luigi)
    {
        sprite_set_action(self, 1, 0x2056, 0);
    }
    self->sprite->flags.bits.mode = ANIM_LOOP;
    self->work.flee.x = self->baseX;
    self->work.flee.frames = 0;
    self->motionStart = 0;
    self->state = follow_focus_x;
}

/*
 * Steps the hero's motion. When the body is flagged (0x20), the other hero is set back to following
 * (reset_follow_state if it is carrying a child, otherwise follow_focus_settle), and this body goes on
 * to drop_child_when_empty.
 */
void release_other_hero(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state != NULL)
        {
            if (luigi->child != NULL)
            {
                reset_follow_state(luigi);
            }
            else
            {
                follow_focus_settle(luigi);
            }
        }
        if (self == luigi && mario->state != NULL)
        {
            if (mario->child != NULL)
            {
                reset_follow_state(mario);
            }
            else
            {
                follow_focus_settle(mario);
            }
        }
        self->state = drop_child_when_empty;
    }
}

/* Hero state at the end of a follow move (see follow_focus_settle): steps the motion, and once the body has
 * arrived it resets the hero's action to 0 and goes on to follow_spawn_child. */
void end_hero_follow(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    step_motion(self);
    if (self->flags.motion.done)
    {
        if (self == mario)
        {
            sprite_set_action(self, 0, 0, 0);
        }
        if (self == luigi)
        {
            sprite_set_action(self, 0, 0, 0);
        }
        self->state = follow_spawn_child;
    }
}

/* Once a hero's child has no sprite nodes left in its list, releases the child, clears the
   hero's child pointer and stops its state handler. */
void drop_child_when_empty(struct Actor *self)
{
    struct Actor *child = self->child;

    if (child->node->chain->next == NULL)
    {
        obj_release(child);
        self->child = NULL;
        self->state = NULL;
    }
}
