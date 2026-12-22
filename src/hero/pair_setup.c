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
#include "hero/hero_inline.h"
#include "hero/timed_press.h"
#include "globals.h"
#include "struct/sprite_node.h"
#include "hero/hero_moves.h"

enum FleeSprite
{
    SPRITE_FLEE_MARIO = 0x2027,
    SPRITE_FLEE_LUIGI = 0x2056,
    SPRITE_FLEE_COIN = 0x2089
};

/* The actions of both: the hop backwards is the first step of ACTION_RUN. */
enum FleeAction
{
    ACTION_STAND = 0,
    ACTION_RUN = 1,
    ACTION_SPRINT = 2, /* after a press of the button */
    ACTION_STUMBLE = 3
};

#define FLEE (gWorkBuf->flee)

/* Actor.motionStart for a pause of `frames` frames, which path_advance_flagged counts */
#define MOTION_RATE(frames) ((frames) != 0 ? DIV(PATH_END, (frames)) : 0x4000)

/* self runs, with the picture of the bro it is. */
#define FLEE_PLAY_RUN(self, mario, luigi)                          \
    if (self == mario)                                             \
        sprite_set_action(self, ACTION_RUN, SPRITE_FLEE_MARIO, 0); \
    if (self == luigi)                                             \
    {                                                              \
        sprite_set_action(self, ACTION_RUN, SPRITE_FLEE_LUIGI, 0); \
    }

/* The averages of the enemies go to vx (level), vy (stache) and vz (speed) of both bros. */
#define FLEE_AVERAGE_ENEMIES(mario, luigi)                \
    {                                                     \
        s32 count = 0;                                    \
        s32 levels = 0;                                   \
        s32 staches = 0;                                  \
        s32 speeds = 0;                                   \
        s32 average;                                      \
        s32 i;                                            \
                                                          \
        for (i = 0; i < 6; i++)                           \
        {                                                 \
            struct ActorPart *enemy = gWorld->slots[i];   \
                                                          \
            if (enemy->body.mode.bits.side == SIDE_ENEMY) \
            {                                             \
                levels += enemy->level;                   \
                staches += enemy->stache;                 \
                speeds += enemy->speed;                   \
                count++;                                  \
            }                                             \
        }                                                 \
        average = DIV(levels, count);                     \
        luigi->vx = average;                              \
        mario->vx = average;                              \
        average = DIV(staches, count);                    \
        luigi->vy = average;                              \
        mario->vy = average;                              \
        average = DIV(speeds, count);                     \
        luigi->vz = average;                              \
        mario->vz = average;                              \
    }

/* The other bro, if there is one who can run, goes to the state `wait`. */
#define FLEE_OTHER_WAITS(self, mario, luigi, wait)           \
    if (self == mario && luigi->mode.bits.side == SIDE_HERO) \
        luigi->state = wait;                                 \
    if (self == luigi && mario->mode.bits.side == SIDE_HERO) \
    {                                                        \
        mario->state = wait;                                 \
    }

/* When self runs on, the other bro stumbles. */
#define FLEE_OTHER_STUMBLES(self, mario, luigi, run, stumble) \
    if (self == mario && luigi->state == run)                 \
        luigi->state = stumble;                               \
    if (self == luigi && mario->state == run)                 \
    {                                                         \
        mario->state = stumble;                               \
    }

/* A bro who is still there when the other one is out of the picture stops stumbling. */
#define FLEE_GO_ON(bro, run_again, hop_back) \
    if (bro->child != NULL)                  \
        run_again(bro);                      \
    else                                     \
        hop_back(bro)

#define FLEE_SHOW_BUTTON(self, mario)           \
    if (self == mario)                          \
        hero_show_button(self, 1, 0, -0x24, 1); \
    else                                        \
        hero_show_button(self, 2, 0, -0x24, 1)

#define FLEE_PRESSED(self, mario, luigi)                          \
    ((self == mario && (gSys.keys[1].pressed & A_BUTTON) != 0) || \
     (self == luigi && (gSys.keys[1].pressed & B_BUTTON) != 0))

/* The hop away from the enemies; the bro whose turn it is starts from its usual place. */
#define FLEE_HOP_BACK(self)                                                   \
    {                                                                         \
        struct Actor *active = &gWorld->active->body;                         \
                                                                              \
        if (self == active)                                                   \
        {                                                                     \
            if (ACTOR_ACTIVE(active))                                         \
            {                                                                 \
                path_set_end(self, AIM_X(active) + 10, AIM_Y(active), 0, -1); \
                SET_JUMP_ARC(active, self->baseZ / 0x100 + 14, 0x200);        \
            }                                                                 \
        }                                                                     \
        else if (ACTOR_ACTIVE(self))                                          \
        {                                                                     \
            path_set_end(self, AIM_X(self) + 14, AIM_Y(self), 0, -1);         \
            SET_JUMP_ARC(self, self->baseZ / 0x100 + 14, 0x200);              \
        }                                                                     \
    }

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

void flee_init(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_AVERAGE_ENEMIES(mario, luigi);
    flee_set_tuning(self);
    FLEE_OTHER_WAITS(self, mario, luigi, flee_other_wait_start);
    self->state = flee_hop_back;
}

void flee_hop_back(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    FLEE_HOP_BACK(self);
    play_sound(0x2B, -1);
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

void flee_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 particleDelay;
    u32 rnd;
    s32 stopX;

    gWorld->brosFlags.bits.showButtons = 1;
    FLEE_SHOW_BUTTON(self, mario);

    particleDelay = FLEE.coinDelay + rand_below(FLEE.coinDelayRange, mt19937_next());
    if (particleDelay < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        flee_drop_coin(self);
    }
    self->work.flee.frames++;

    if (FLEE_PRESSED(self, mario, luigi))
    {
        rnd = rand_below(FLEE.speedFactor, mt19937_next());
        self->work.flee.x -=
            (s32)((FLEE.runBase * 1.4 +
                   FLEE.runRandom *
                       (rnd * 0.5 + 0.3 + ((self->part->speed << 8) / self->vz) * FLEE.speedFactor / 0x100)) *
                  256.0);
        if (self->sprite->anim != ACTION_SPRINT)
            sprite_set_action(self, ACTION_SPRINT, 0, 0);
    }
    if (self->sprite->flags.bits.animDone)
        sprite_set_action(self, ACTION_RUN, 0, 0);
    self->work.flee.x -= 0x19;

    self->posX -= 0x200;
    if (self->posX < self->work.flee.x)
        self->posX = self->work.flee.x;

    stopX = battle_map_camera_x(battle_map()) * 0x100 + (12 << 8);
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        hero_hide_button(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            path_set_end(self, battle_map_camera_x(battle_map()) - 12,
                         battle_map_camera_y(battle_map()) + offsetY, 0, -1);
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

/* The bro starts to run from where it is. */
static inline void flee_begin_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
    self->sprite->flags.bits.mode = ANIM_LOOP;
    self->work.flee.x = self->baseX;
    self->work.flee.frames = 0;
    self->motionStart = 0;
    self->state = flee_run;
    play_sound(0x3F, -1);
}

void flee_stumble_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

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
        FLEE_OTHER_STUMBLES(self, mario, luigi, flee_run, flee_stumble);
        flee_begin_run(self);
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
        FLEE_OTHER_STUMBLES(self, mario, luigi, flee_run, flee_stumble);
        self->state = flee_hop_back;
    }
}

void flee_run_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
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
        if (self == mario && !luigi->sprite->flags.bits.hidden)
        {
            FLEE_GO_ON(luigi, flee_run_again, flee_hop_back);
        }
        if (self == luigi && !mario->sprite->flags.bits.hidden)
        {
            FLEE_GO_ON(mario, flee_run_again, flee_hop_back);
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

    FLEE_AVERAGE_ENEMIES(mario, luigi);
    *&FLEE.speedFactor = 0;
    FLEE.speedRatio = -0x14;
    FLEE.coinDelay = 0xB3;
    FLEE.coinDelayRange = self->part->level - self->vx;
    FLEE_OTHER_WAITS(self, mario, luigi, flee_carrying_other_wait_start);
    self->state = flee_carrying_hop_back;
}

void flee_carrying_hop_back(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
    self->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    FLEE_HOP_BACK(self);
    self->state = flee_carrying_hop_land;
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
    FLEE_SHOW_BUTTON(self, mario);
    /* a coin every 16-19 frames */
    if ((rand_below(4, mt19937_next()) + 0x10) < (u32)self->work.flee.frames)
    {
        self->work.flee.frames = 0;
        flee_drop_coin(self);
    }
    self->work.flee.frames++;
    if (FLEE_PRESSED(self, mario, luigi))
    {
        self->work.flee.x -= 0x400;
        if (self->sprite->anim != ACTION_SPRINT)
            sprite_set_action(self, ACTION_SPRINT, 0, 0);
    }
    if (self->sprite->flags.bits.animDone)
        sprite_set_action(self, ACTION_RUN, 0, 0);
    self->work.flee.x -= 0x19;
    /* slide left, but not past the limit */
    speed = ((self->part->speed / ((self->vz * 0x99) / 0x100)) + 1.2) * 256.0;
    self->posX -= speed;
    if (self->posX < self->work.flee.x)
        self->posX = self->work.flee.x;

    stopX = battle_map_camera_x(battle_map()) * 0x100 + (12 << 8);
    if (stopX >= self->posX)
    {
        self->posX = stopX;
        hero_hide_button(self);
        if (ACTOR_ACTIVE(self))
        {
            s32 offsetY = self->sprite->y;

            path_set_end(self, battle_map_camera_x(battle_map()) - 48,
                         battle_map_camera_y(battle_map()) + offsetY, 0, -1);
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

/* The bro starts to run from where it is. */
static inline void flee_carrying_begin_run(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
    self->sprite->flags.bits.mode = ANIM_LOOP;
    self->work.flee.x = self->baseX;
    self->work.flee.frames = 0;
    self->motionStart = 0;
    self->state = flee_carrying_run;
}

void flee_carrying_stumble_wait(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);
    if (self->work.flee.stumbles != 0)
    {
        if (--self->work.flee.frames <= 0)
        {
            self->work.flee.frames = rand_below(4, mt19937_next()) + 4;
            self->work.flee.stumbles--;
            flee_drop_coin(self);
        }
    }
    if (self->flags.motion.done)
    {
        FLEE_OTHER_STUMBLES(self, mario, luigi, flee_carrying_run, flee_carrying_stumble);
        flee_carrying_begin_run(self);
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
        FLEE_OTHER_STUMBLES(self, mario, luigi, flee_carrying_run, flee_carrying_stumble);
        self->state = flee_carrying_hop_back;
    }
}

void flee_carrying_run_again(struct Actor *self)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    FLEE_PLAY_RUN(self, mario, luigi);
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
            FLEE_GO_ON(luigi, flee_carrying_run_again, flee_carrying_hop_back);
        }
        if (self == luigi && mario->state != NULL)
        {
            FLEE_GO_ON(mario, flee_carrying_run_again, flee_carrying_hop_back);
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
