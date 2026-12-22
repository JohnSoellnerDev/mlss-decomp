/* The bros run from the battle, each with the own button (mash A for Mario, B for Luigi), and lose coins on the
 * way. The file has two ways of it: flee_* when both run, where the level, speed and stache of the enemies decide
 * how fast it goes (struct FleeTuning), and flee_carrying_* with fixed values when one bro carries the other. */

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
#include "hero/timed_press.h"
#include "globals.h"
#include "struct/sprite_node.h"
#include "hero/hero_moves.h"

// Animations heroA and heroB play when they go back to flee_run (sprite_set_action mode 1).
#define HERO_A_WALK_ANIM 0x2027
#define HERO_B_WALK_ANIM 0x2056

// Sound played (play_sound queues it) when a hero goes back to flee_run.
#define SOUND_PAIR_END 0x3F

#define FLEE (gWorkBuf->flee)

// Actor.handle for a motion of `frames` frames: the progress added per frame, 0x4000 being the
// whole motion (see path_advance_flagged). Evaluates `frames` twice.
#define MOTION_RATE(frames) ((frames) != 0 ? DIV(PATH_END, (frames)) : 0x4000)

u32 flee_start(struct Actor *self)
{
    START_HERO_ATTACK(self, flee_init);
    return 1;
}

static inline void flee_set_tuning(struct Actor *self)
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

/* The averages of the enemies go to vx (level), vy (stache) and vz (speed) of both bros. */
void flee_init(struct Actor *self)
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

    flee_set_tuning(self);
    if (self == mario && luigi->mode.bits.side == SIDE_HERO)
    {
        luigi->state = flee_other_wait_start;
    }
    if (self == luigi && mario->mode.bits.side == SIDE_HERO)
    {
        mario->state = flee_other_wait_start;
    }
    self->state = flee_hop_back;
}

void flee_hop_back(struct Actor *self)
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
            path_set_end(self, self->baseX / 0x100 + hero7C->body.ofsX + 10,
                         self->baseY / 0x100 + hero7C->body.ofsY, 0, -1);
            hero7C->body.arcHeight = self->baseZ / 0x100 + 0xe;
            path_set_jump_speed(self, 0x200);
        }
    }
    else if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(self) + 0xe, AIM_Y(self), 0, -1);
        SET_JUMP_ARC(self, self->baseZ / 0x100 + 0xe, 0x200);
    }
    play_sound(0x2b, -1);
    self->state = flee_hop_land;
}

/* The child holds the coins that fall. */
void flee_first_run(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    if (self->sprite->flags.bits.animDone)
    {
        child = actor_spawn(luigi->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action(child, 0, 0, 0);
        child->showFlags.bits.shadow = 0;
        self->child = child;
        draw_node_take_for_actor(child);
        if (ACTOR_ACTIVE(child))
        {
            child->state = flee_coins_fall;
        }
        flee_run_again(self);
    }
}

static inline void *walk_focus(void)
{
    return gWorld->battleMap;
}

void flee_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 particleDelay;
    u32 rnd;
    s32 stopX;

    gWorld->brosFlags.bits.showButtons = 1;
    if (self == mario)
        hero_show_button(self, 1, 0, -0x24, 1);
    else
        hero_show_button(self, 2, 0, -0x24, 1);

    particleDelay = FLEE.coinDelay + rand_below(FLEE.coinDelayRange, mt19937_next());
    if (particleDelay < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        flee_drop_coin(self);
    }
    self->work.flee.frames++;

    if ((self == mario && (gSys.keys[1].pressed & A_BUTTON) != 0) ||
        (self == luigi && (gSys.keys[1].pressed & B_BUTTON) != 0))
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

    stopX = battle_map_camera_x(walk_focus()) * 0x100 + 0xC00;
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        hero_hide_button(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            path_set_end(self, battle_map_camera_x(walk_focus()) - 0xC,
                         battle_map_camera_y(walk_focus()) + offsetY, 0, -1);
            path_set_speed(self, 0x200);
        }
        self->state = flee_leave;
    }
}

void flee_stumble(struct Actor *self)
{
    hero_hide_button(self);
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
    self->state = flee_stumble_wait;
}

static inline void flee_play(struct Actor *obj, u32 anim)
{
    sprite_set_action(obj, 1, anim, 0);
}

// Plays sound `id` at the current volume.
static inline void play_sound_default(u32 id)
{
    play_sound(id, -1);
}

void flee_stumble_wait(struct Actor *self)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *curA;
    struct Actor *curB;

    path_advance_flagged(self);
    if (self->work.flee.stumbles != 0)
    {
        if (--self->work.flee.frames <= 0)
        {
            self->work.flee.frames = rand_below(4, mt19937_next()) + 2;
            self->work.flee.stumbles--;
            flee_drop_coin(self);
        }
    }
    if (self->flags.motion.done)
    {
        if (self == heroA && heroB->state == flee_run)
        {
            heroB->state = flee_stumble;
        }
        if (self == heroB && heroA->state == flee_run)
        {
            heroA->state = flee_stumble;
        }
        curA = &gWorld->slots[SLOT_MARIO]->body;
        curB = &gWorld->slots[SLOT_LUIGI]->body;

        if (self == curA)
        {
            flee_play(self, HERO_A_WALK_ANIM);
        }
        if (self == curB)
        {
            flee_play(self, HERO_B_WALK_ANIM);
        }
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.flee.x = self->baseX;
        self->work.flee.frames = 0;
        self->motionStart = 0;
        self->state = flee_run;
        play_sound_default(SOUND_PAIR_END);
    }
}

/* The bro whose turn it isn't stumbles for a moment first. */
void flee_other_wait_start(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        self->motionStart =
            MOTION_RATE(FLEE.stumbleFrames + rand_below(3, mt19937_next()) * FLEE.stumbleStep);
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->state = flee_other_wait;
}

void flee_coins_fall(struct Actor *self)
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

void flee_drop_coin(struct Actor *self)
{
    s32 speedBase = 0x180;

    if (gParty->coins != 0)
    {
        struct SpriteNode *coin;
        struct SpriteNode *head;

        gParty->coins--;
        coin = sprite_node_alloc_empty();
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

void flee_other_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == flee_run)
        {
            luigi->state = flee_stumble;
        }
        if (self == luigi && mario->state == flee_run)
        {
            mario->state = flee_stumble;
        }
        self->state = flee_hop_back;
    }
}

void flee_run_again(struct Actor *self)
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
    self->state = flee_run;
    play_sound(0x3F, -1);
}

void flee_leave(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);
    if (self->flags.motion.done)
    {
        sprite_hide(self->sprite);
        if (self == mario && !luigi->sprite->flags.bits.refresh)
        {
            if (luigi->child != NULL)
            {
                flee_run_again(luigi);
            }
            else
            {
                flee_hop_back(luigi);
            }
        }
        if (self == luigi && !mario->sprite->flags.bits.refresh)
        {
            if (mario->child != NULL)
            {
                flee_run_again(mario);
            }
            else
            {
                flee_hop_back(mario);
            }
        }
        self->state = flee_leave_wait;
    }
}

void flee_hop_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);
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
        self->state = flee_first_run;
    }
}

void flee_leave_wait(struct Actor *self)
{
    if (self->child->node->chain->next == NULL)
    {
        actor_release(self->child);
        self->child = NULL;
        self->state = NULL;
    }
}

u32 flee_carrying_start(struct Actor *self)
{
    START_HERO_ATTACK(self, flee_carrying_init);
    return 1;
}

void flee_carrying_init(struct Actor *self)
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
        luigi->state = flee_carrying_other_wait_start;
    }
    if (self == luigi && mario->mode.bits.side == SIDE_HERO)
    {
        mario->state = flee_carrying_other_wait_start;
    }
    self->state = flee_carrying_hop_back;
}

void flee_carrying_hop_back(struct Actor *self)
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
            path_set_end(self, self->baseX / 0x100 + hero7C->ofsX + 10, self->baseY / 0x100 + hero7C->ofsY, 0,
                         -1);
            hero7C->arcHeight = self->baseZ / 0x100 + 14;
            path_set_jump_speed(self, 0x200);
        }
    }
    else if (ACTOR_ACTIVE(self))
    {
        path_set_end(self, AIM_X(self) + 14, AIM_Y(self), 0, -1);
        SET_JUMP_ARC(self, self->baseZ / 0x100 + 14, 0x200);
    }
    self->state = flee_carrying_hop_land;
}

static inline void *focus_obj(void)
{
    return gWorld->battleMap;
}

void flee_carrying_first_run(struct Actor *self)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *child;

    if (self->sprite->flags.bits.animDone)
    {
        child = actor_spawn(luigi->part, 0x2089, 0, -0x40, -1, 0, 1);
        sprite_set_action(child, 0, 0, 0);
        child->showFlags.bits.shadow = 0;
        self->child = child;
        draw_node_take_for_actor(child);
        if (ACTOR_ACTIVE(child))
        {
            child->state = flee_coins_fall;
        }
        flee_carrying_run_again(self);
    }
}

void flee_carrying_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 speed;
    s32 stopX;

    gWorld->brosFlags.bits.showButtons = 1;
    if (self == mario)
        hero_show_button(self, 1, 0, -0x24, 1);
    else
        hero_show_button(self, 2, 0, -0x24, 1);
    /* a falling particle every 16-19 frames */
    if ((rand_below(4, mt19937_next()) + 0x10) < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        flee_drop_coin(self);
    }
    self->work.flee.frames++;
    /* the hero's button pushes the limit 4 pixels further and plays the push action */
    if ((self == mario && (gSys.keys[1].pressed & A_BUTTON) != 0) ||
        (self == luigi && (gSys.keys[1].pressed & B_BUTTON) != 0))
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

    stopX = battle_map_camera_x(focus_obj()) * 0x100 + 0xC00;
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        hero_hide_button(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            path_set_end(self, battle_map_camera_x(focus_obj()) - 0x30,
                         battle_map_camera_y(focus_obj()) + offsetY, 0, -1);
            path_set_speed(self, 0x200);
        }
        self->state = flee_carrying_leave;
    }
}

void flee_carrying_stumble(struct Actor *self)
{
    hero_hide_button(self);
    if (self == &gWorld->slots[SLOT_MARIO]->body)
    {
        sprite_set_action(self, 3, 0, 0);
    }
    else
    {
        sprite_set_action(self, 3, 0, 0);
    }
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (ACTOR_ACTIVE(self))
    {
        s32 frames = self->part->stache + 100;

        self->motionStart = (frames != self->vy) ? DIV(PATH_END, frames - self->vy) : 0x4000;
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->work.flee.frames = 0;
    self->work.flee.stumbles = rand_below(3, mt19937_next()) + 2;
    self->state = flee_carrying_stumble_wait;
}

static inline void flee_carrying_play(struct Actor *body, u32 anim)
{
    sprite_set_action(body, 1, anim, 0);
}

void flee_carrying_stumble_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 delay;

    path_advance_flagged(self);
    if (self->work.flee.stumbles != 0)
    {
        delay = self->work.flee.frames - 1;
        self->work.flee.frames = delay;
        if (delay <= 0)
        {
            self->work.flee.frames = rand_below(4, mt19937_next()) + 4;
            self->work.flee.stumbles--;
            flee_drop_coin(self);
        }
    }
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == flee_carrying_run)
        {
            luigi->state = flee_carrying_stumble;
        }
        if (self == luigi && mario->state == flee_carrying_run)
        {
            mario->state = flee_carrying_stumble;
        }
        {
            struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
            struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

            if (self == mario)
            {
                flee_carrying_play(self, 0x2027);
            }
            if (self == luigi)
            {
                flee_carrying_play(self, 0x2056);
            }
        }
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->work.flee.x = self->baseX;
        self->work.flee.frames = 0;
        self->motionStart = 0;
        self->state = flee_carrying_run;
    }
}

void flee_carrying_other_wait_start(struct Actor *self)
{
    if (ACTOR_ACTIVE(self))
    {
        s32 target = self->part->stache + 0x64;

        self->motionStart = (target != self->vy) ? DIV(PATH_END, target - self->vy) : 0x4000;
        self->progress = 0;
        self->flags.bits.absTarget = 0;
    }
    self->state = flee_carrying_other_wait;
}

void flee_carrying_other_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state == flee_carrying_run)
        {
            luigi->state = flee_carrying_stumble;
        }
        if (self == luigi && mario->state == flee_carrying_run)
        {
            mario->state = flee_carrying_stumble;
        }
        self->state = flee_carrying_hop_back;
    }
}

void flee_carrying_run_again(struct Actor *self)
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
    self->state = flee_carrying_run;
}

void flee_carrying_leave(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);
    if (self->flags.motion.done)
    {
        if (self == mario && luigi->state != NULL)
        {
            if (luigi->child != NULL)
            {
                flee_carrying_run_again(luigi);
            }
            else
            {
                flee_carrying_hop_back(luigi);
            }
        }
        if (self == luigi && mario->state != NULL)
        {
            if (mario->child != NULL)
            {
                flee_carrying_run_again(mario);
            }
            else
            {
                flee_carrying_hop_back(mario);
            }
        }
        self->state = flee_carrying_leave_wait;
    }
}

void flee_carrying_hop_land(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);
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
        self->state = flee_carrying_first_run;
    }
}

void flee_carrying_leave_wait(struct Actor *self)
{
    struct Actor *child = self->child;

    if (child->node->chain->next == NULL)
    {
        actor_release(child);
        self->child = NULL;
        self->state = NULL;
    }
}
