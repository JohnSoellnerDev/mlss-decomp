/* The bros run from the battle, each with the own button (mash A for Mario, B for Luigi), and lose coins on
 * the way. The level, speed and stache of the enemies decide how fast it goes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/bros/flee.h"
#include "battle/bros/hero_moves.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* ==========================================================================
 * Fleeing: tuning from the enemies' levels and speed
 * ========================================================================== */

/* Sets the run and coin numbers of a bro, from its own speed and level and the enemies' averages. */
static inline void flee_set_tuning(Actor *self)
{
    /* a bro at least as fast as the enemies gets the bigger run factor */
    if (self->part->speed >= self->pos.vz)
        gWorkBuf->scratch[FLEE_SPEED_FACTOR] = 3;
    else
        gWorkBuf->scratch[FLEE_SPEED_FACTOR] = 2;

    /* the run speed: the bro's speed against the enemies' average speed */
    s32 speed = (self->part->speed << 8) / self->pos.vz * gWorkBuf->scratch[FLEE_SPEED_FACTOR] / 256;
    gWorkBuf->scratch[FLEE_RUN_BASE] = 0;
    gWorkBuf->scratch[FLEE_RUN_RANDOM] = 1;

    /* a fast run: a long base step, no random part */
    if (speed > 8)
    {
        gWorkBuf->scratch[FLEE_RUN_BASE] = 7;
        gWorkBuf->scratch[FLEE_RUN_RANDOM] = 0;
    }

    if (speed <= 0)
    {
        gWorkBuf->scratch[FLEE_RUN_BASE] = 1;
        gWorkBuf->scratch[FLEE_RUN_RANDOM] = 0;
    }

    /* the speed ratio, kept between 1 and 4 */
    gWorkBuf->scratch[FLEE_SPEED_RATIO] = ((self->part->speed << 8) / self->pos.vz + 0x100) / 256;
    if (gWorkBuf->scratch[FLEE_SPEED_RATIO] > 4)
        gWorkBuf->scratch[FLEE_SPEED_RATIO] = 4;
    if (gWorkBuf->scratch[FLEE_SPEED_RATIO] <= 0)
        gWorkBuf->scratch[FLEE_SPEED_RATIO] = 1;

    /* a higher level makes the coins fall sooner, with a delay of at least 4 */
    s32 quarter = self->part->level / 4;
    gWorkBuf->scratch[FLEE_COIN_DELAY] = 16 - quarter;
    if (gWorkBuf->scratch[FLEE_COIN_DELAY] < 4)
        gWorkBuf->scratch[FLEE_COIN_DELAY] = 4;

    /* a random spread of the coin delay, between 4 and 14 */
    gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE] = 10 - (self->pos.vx - self->part->level);
    if (gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE] < 4)
        gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE] = 4;
    if (gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE] > 14)
        gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE] = 14;

    /* the frames of a stumble, from the bro's stache and the enemies' averages */
    gWorkBuf->scratch[FLEE_STUMBLE_FRAMES] =
        (self->part->stache << 8) / (self->pos.vy + self->pos.vx * 51 / 256) * 70 / 256 + 50;
    gWorkBuf->scratch[FLEE_STUMBLE_STEP] = self->part->stache - self->pos.vy;

    if (gWorkBuf->scratch[FLEE_STUMBLE_STEP] < 4)
        gWorkBuf->scratch[FLEE_STUMBLE_STEP] = 4;
    if (gWorkBuf->scratch[FLEE_STUMBLE_STEP] > 8)
        gWorkBuf->scratch[FLEE_STUMBLE_STEP] = 8;

    s32 over = self->pos.vx - self->part->level;
    if (over < 0)
        over = 0;

    /* the number of coins in a stumble: it grows with the level, at most the level */
    gWorkBuf->scratch[FLEE_STUMBLE_COINS] =
        self->part->level / 2 + over * (self->part->level * 25 + 192) / 256;
    if (self->part->level < gWorkBuf->scratch[FLEE_STUMBLE_COINS])
        gWorkBuf->scratch[FLEE_STUMBLE_COINS] = self->part->level;
}

static void flee_init(Actor *self);
static void flee_hop_back(Actor *self);
static void flee_hop_land(Actor *self);
static void flee_first_run(Actor *self);
static void flee_leave(Actor *self);
static void flee_leave_wait(Actor *self);
static void flee_run_again(Actor *self);
static void flee_stumble_wait(Actor *self);
static void flee_other_wait_start(Actor *self);
static void flee_other_wait(Actor *self);

u32 flee_start(Actor *self)
{
    BroStats *stats = gParty->bros - (self->part->id + 1);

    self->part->damageScale = stats->jumpScale;
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    Actor *target = self->target;
    luigi->target = target;

    mario->target = target;
    mario->attack = luigi->attack = self->attack;
    target->savedState = NULL;
    luigi->savedState = NULL;
    mario->savedState = NULL;

    target->motionSpeed = 0x100;
    luigi->motionSpeed = 0x100;
    mario->motionSpeed = 0x100;
    self->state = flee_init;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return 1;
}

/* ==========================================================================
 * Fleeing: the bros hop back and start to run
 * ========================================================================== */

/* Starts the flight: both bros take the enemies' average numbers, and the other bro waits for its turn. */
static void flee_init(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* The averages of the enemies go to vx (level), vy (stache) and vz (speed) of both bros. */
    s32 count = 0;
    s32 levels = 0;
    s32 staches = 0;
    s32 speeds = 0;

    for (s32 i = 0; i < 6; i++)
    {
        ActorPart *enemy = gWorld->slots[i];

        if (enemy->body.side == SIDE_ENEMY)
        {
            levels += enemy->level;
            staches += enemy->stache;
            speeds += enemy->speed;
            count++;
        }
    }

    mario->pos.vx = luigi->pos.vx = DIV(levels, count);
    mario->pos.vy = luigi->pos.vy = DIV(staches, count);
    mario->pos.vz = luigi->pos.vz = DIV(speeds, count);

    /* the run numbers are set from the averages */
    flee_set_tuning(self);

    /* while Mario flees, Luigi waits for his turn */
    if (self == mario && luigi->side == SIDE_HERO)
        luigi->state = flee_other_wait_start;

    /* while Luigi flees, Mario waits for his turn */
    if (self == luigi && mario->side == SIDE_HERO)
    {
        mario->state = flee_other_wait_start;
    }

    self->state = flee_hop_back;
}

/* The bro hops back away from the enemies and runs with the flight picture. */
static void flee_hop_back(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* each bro shows its own fleeing picture */
    if (self == mario)
        sprite_set_action(self, FLEE_RUN, SPRITE_MARIO_FLEE, 0);

    if (self == luigi)
    {
        sprite_set_action(self, FLEE_RUN, SPRITE_LUIGI_FLEE, 0);
    }

    self->sprite->endMode = ANIM_HOLD_LAST;

    /* The hop away from the enemies; the bro whose turn it is starts from its usual place. */
    Actor *active = &gWorld->active->body;
    if (self == active)
    {
        if (IN_PLAY(active))
        {
            path_set_end(self, active->aim_x() + 10, active->aim_y(), 0, -1);
            active->set_peak(self->baseZ / ONE_PIXEL + 14);
            path_set_jump_speed(active, 0x200);
        }
    }
    else
        HERO_JUMP_TO(self, self->aim_x() + 14, self->aim_y(), 0, self->baseZ / ONE_PIXEL + 14, 0x200);

    play_sound(SE_BRO_JUMP, -1);
    self->state = flee_hop_land;
}

static void flee_hop_land(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);

    if (self->arrived)
    {
        if (self == mario)
            sprite_set_action(self, FLEE_LOOK_BACK, SAME_SPRITE, 0);
        if (self == luigi)
            sprite_set_action(self, FLEE_LOOK_BACK, SAME_SPRITE, 0);

        self->state = flee_first_run;
    }
}

/* The child holds the coins that fall. */
static void flee_first_run(Actor *self)
{
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self->sprite->animDone)
    {
        Actor *child = actor_spawn(luigi->part, SPRITE_COIN, 0, -64, -1, 0, 1);

        sprite_set_action(child, ONLY_ACTION, SAME_SPRITE, 0);
        child->shadow = 0;
        self->child = child;
        draw_node_take_for_actor(child);

        if (IN_PLAY(child))
            child->state = flee_coins_fall;

        flee_run_again(self);
    }
}

/* The bro runs off the screen; its button makes it sprint, and coins fall from it on the way. */
static void flee_run(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* the button shows: mash it to sprint */
    gWorld->showButtons = 1;

    if (self == mario)
        hero_show_button(self, A_BUTTON, 0, -36, BUTTON_MASH);
    else
        hero_show_button(self, B_BUTTON, 0, -36, BUTTON_MASH);

    /* a coin falls when the counter has passed the random delay */
    u32 particleDelay = gWorkBuf->scratch[FLEE_COIN_DELAY] +
                        rand_below(gWorkBuf->scratch[FLEE_COIN_DELAY_RANGE], mt19937_next());
    if (particleDelay < self->work[FLEE_FRAMES])
    {
        self->work[FLEE_FRAMES] = 0;
        flee_drop_coin(self);
    }

    self->work[FLEE_FRAMES]++;

    /* a press of the button: a bigger step to the left, and the sprint picture */
    if ((self == mario && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) != 0) ||
        (self == luigi && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) != 0))
    {
        u32 rnd = rand_below(gWorkBuf->scratch[FLEE_SPEED_FACTOR], mt19937_next());

        /* the step to the left: a base part and a random part */
        self->work[FLEE_X] -=
            (s32)((gWorkBuf->scratch[FLEE_RUN_BASE] * 1.4 +
                   gWorkBuf->scratch[FLEE_RUN_RANDOM] * (rnd * 0.5 + 0.3 +
                                                         ((self->part->speed << 8) / self->pos.vz) *
                                                             gWorkBuf->scratch[FLEE_SPEED_FACTOR] / 256)) *
                  256.0);

        if (self->sprite->anim != FLEE_SPRINT)
            sprite_set_action(self, FLEE_SPRINT, SAME_SPRITE, 0);
    }

    if (self->sprite->animDone)
        sprite_set_action(self, FLEE_RUN, SAME_SPRITE, 0);

    self->work[FLEE_X] -= 25;
    self->pos.x -= 2 * ONE_PIXEL;
    if (self->pos.x < self->work[FLEE_X])
        self->pos.x = self->work[FLEE_X];

    /* the bro stops 12 pixels inside the left edge of the screen */
    s32 stopX = gWorld->battleMap->camera_x() * ONE_PIXEL + 12 * ONE_PIXEL;
    if (stopX >= self->pos.x)
    {
        self->pos.x = stopX;
        hero_hide_button(self);

        /* a bro still in play walks off the screen on its path */
        if (IN_PLAY(self))
        {
            s32 offsetY = self->sprite->y;

            self->set_end_on_screen(-12, offsetY, 0);
            path_set_speed(self, 0x200);
        }

        self->state = flee_leave;
    }
}

/* ==========================================================================
 * Fleeing: one bro leaves, then the other
 * ========================================================================== */

/* The bro has left the screen: the other bro, if it is still here, hops back or runs again. */
static void flee_leave(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);

    if (self->arrived)
    {
        sprite_hide(self->sprite);

        /* Mario is gone: Luigi, if he is still on the screen, hops back or runs again */
        if (self == mario && !luigi->sprite->hidden)
        {
            if (luigi->child != NULL)
                flee_run_again(luigi);
            else
                flee_hop_back(luigi);
        }

        /* the same for Mario, when Luigi has left */
        if (self == luigi && !mario->sprite->hidden)
        {
            if (mario->child != NULL)
                flee_run_again(mario);
            else
                flee_hop_back(mario);
        }

        self->state = flee_leave_wait;
    }
}

static void flee_leave_wait(Actor *self)
{
    if (self->child->node->chain->next == NULL)
    {
        actor_release(self->child);
        self->child = NULL;
        self->state = NULL;
    }
}

static void flee_run_again(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (self == mario)
        sprite_set_action(self, FLEE_RUN, SPRITE_MARIO_FLEE, 0);

    if (self == luigi)
    {
        sprite_set_action(self, FLEE_RUN, SPRITE_LUIGI_FLEE, 0);
    }

    self->sprite->endMode = ANIM_LOOP;
    self->work[FLEE_X] = self->baseX;
    self->work[FLEE_FRAMES] = 0;
    self->motionStart = 0;
    self->state = flee_run;
    play_sound(SE_BRO_RUN, -1);
}

/* ==========================================================================
 * Fleeing: stumbles and the coins that fall
 * ========================================================================== */

/* The bro trips and falls flat, then staggers on while coins fall from it. */
static void flee_stumble(Actor *self)
{
    hero_hide_button(self);

    /* both bros have the same stumble picture */
    if (self == &gWorld->slots[SLOT_MARIO]->body)
        sprite_set_action(self, FLEE_STUMBLE, SAME_SPRITE, 0);
    else
        sprite_set_action(self, FLEE_STUMBLE, SAME_SPRITE, 0);

    self->sprite->endMode = ANIM_HOLD_LAST;
    play_sound(SE_FALL_FLAT, -1);

    /* the stagger takes a random time, from the frames and the steps */
    if (IN_PLAY(self))
    {
        self->motionStart =
            gWorkBuf->scratch[FLEE_STUMBLE_FRAMES] +
                        rand_below(3, mt19937_next()) * gWorkBuf->scratch[FLEE_STUMBLE_STEP] !=
                    0
                ? DIV(PATH_END, gWorkBuf->scratch[FLEE_STUMBLE_FRAMES] +
                                    rand_below(3, mt19937_next()) * gWorkBuf->scratch[FLEE_STUMBLE_STEP])
                : PATH_END;
        self->progress = 0;
        self->arrived = 0;
    }

    /* the coins that fall during the stagger are counted */
    self->work[FLEE_FRAMES] = 0;
    self->work[FLEE_STUMBLES] = gWorkBuf->scratch[FLEE_STUMBLE_COINS];
    self->state = flee_stumble_wait;
}

/* The bro staggers on and drops coins. Then a bro still running stumbles too, and it runs again. */
static void flee_stumble_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);

    /* coins are dropped while some are left, at random times */
    if (self->work[FLEE_STUMBLES] != 0)
    {
        if (--self->work[FLEE_FRAMES] <= 0)
        {
            /* the next coin falls after 2 to 5 frames */
            self->work[FLEE_FRAMES] = rand_below(4, mt19937_next()) + 2;
            self->work[FLEE_STUMBLES]--;
            flee_drop_coin(self);
        }
    }

    /* the stagger is over: the other bro, if still running, stumbles too */
    if (self->arrived)
    {
        if (self == mario && luigi->state == flee_run)
            luigi->state = flee_stumble;

        if (self == luigi && mario->state == flee_run)
        {
            mario->state = flee_stumble;
        }

        flee_run_again(self);
    }
}

/* The bro whose turn it isn't stumbles for a moment first. */
static void flee_other_wait_start(Actor *self)
{
    if (IN_PLAY(self))
    {
        self->motionStart =
            gWorkBuf->scratch[FLEE_STUMBLE_FRAMES] +
                        rand_below(3, mt19937_next()) * gWorkBuf->scratch[FLEE_STUMBLE_STEP] !=
                    0
                ? DIV(PATH_END, gWorkBuf->scratch[FLEE_STUMBLE_FRAMES] +
                                    rand_below(3, mt19937_next()) * gWorkBuf->scratch[FLEE_STUMBLE_STEP])
                : PATH_END;
        self->progress = 0;
        self->arrived = 0;
    }

    self->state = flee_other_wait;
}

static void flee_other_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);

    if (self->arrived)
    {
        if (self == mario && luigi->state == flee_run)
            luigi->state = flee_stumble;

        if (self == luigi && mario->state == flee_run)
        {
            mario->state = flee_stumble;
        }

        self->state = flee_hop_back;
    }
}

/* The coins that fall from a bro: each one bounces, loses speed and is removed when it lies still. */
void flee_coins_fall(Actor *self)
{
    SpriteNode *prev = self->node->chain;

    while (1)
    {
        SpriteNode *particle = prev->next;

        if (particle == NULL)
            return;

        /* gravity pulls the coin down as it moves on */
        particle->x += particle->vx;
        particle->y += particle->vy;
        particle->z += particle->vz;
        particle->vz -= 0x66;

        /* a coin still in the air stays in the list and is looked at again */
        if (particle->z > 0)
        {
            prev = particle;
            continue;
        }

        /* the coin lands: it bounces with half its speed */
        particle->z = 0;
        particle->vx /= 2;
        particle->vy /= 2;
        particle->vz = -particle->vz / 2;

        /* a coin that hardly bounces any more is removed */
        if (particle->vz < ONE_PIXEL)
        {
            particle->z = 0;
            prev->next = sprite_node_release(particle);
        }
    }
}

void flee_drop_coin(Actor *self)
{
    s32 speedBase = 0x180;

    if (gParty->coins != 0)
    {
        gParty->coins--;
        SpriteNode *coin = sprite_node_alloc_empty();
        coin->x = self->baseX + 6 * ONE_PIXEL;
        coin->y = self->baseY;
        coin->z = self->baseZ + (self->ofsZ - 22) * ONE_PIXEL;
        coin->vx = rand_below(speedBase, mt19937_next());
        coin->vx += speedBase;
        coin->vy = 0x4C - rand_below(153, mt19937_next());
        coin->vz = rand_below(speedBase, mt19937_next());
        coin->vz += 0x280;

        SpriteNode *head = self->child->node->chain;
        coin->next = head->next;
        head->next = coin;
        play_sound(SE_COIN, -1);
    }
}
