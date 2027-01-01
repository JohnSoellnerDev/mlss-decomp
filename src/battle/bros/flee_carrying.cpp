/* Fleeing from the battle when one bro carries the other, who has no HP left. */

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

static void flee_carrying_init(Actor *self);
static void flee_carrying_hop_back(Actor *self);
static void flee_carrying_hop_land(Actor *self);
static void flee_carrying_first_run(Actor *self);
static void flee_carrying_leave(Actor *self);
static void flee_carrying_leave_wait(Actor *self);
static void flee_carrying_run_again(Actor *self);
static void flee_carrying_stumble_wait(Actor *self);
static void flee_carrying_other_wait_start(Actor *self);
static void flee_carrying_other_wait(Actor *self);

u32 flee_carrying_start(Actor *self)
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
    self->state = flee_carrying_init;

    luigi->pos.count = 0;
    mario->pos.count = 0;
    heroes_draw_in_front(target);
    return 1;
}

/* Starts the flight with coins: both bros take the enemies' average numbers, and the other bro waits. */
static void flee_carrying_init(Actor *self)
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

    *(gWorkBuf->scratch + 0) = 0;

    /* fixed run numbers; the last one is the bro's level minus the enemies' average level */
    gWorkBuf->scratch[1] = -20;
    gWorkBuf->scratch[2] = 179;
    gWorkBuf->scratch[3] = self->part->level - self->pos.vx;

    /* while Mario flees, Luigi waits for his turn */
    if (self == mario && luigi->side == SIDE_HERO)
        luigi->state = flee_carrying_other_wait_start;

    if (self == luigi && mario->side == SIDE_HERO)
    {
        mario->state = flee_carrying_other_wait_start;
    }

    self->state = flee_carrying_hop_back;
}

/* The bro hops back from the enemies, as the first step of a flight with coins. */
static void flee_carrying_hop_back(Actor *self)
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

    self->state = flee_carrying_hop_land;
}

static void flee_carrying_hop_land(Actor *self)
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

        self->state = flee_carrying_first_run;
    }
}

static void flee_carrying_first_run(Actor *self)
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

        flee_carrying_run_again(self);
    }
}

/* The bro runs off the screen with its coins; its button makes it sprint. */
static void flee_carrying_run(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    /* the button shows: mash it to sprint */
    gWorld->showButtons = 1;

    if (self == mario)
        hero_show_button(self, A_BUTTON, 0, -36, BUTTON_MASH);
    else
        hero_show_button(self, B_BUTTON, 0, -36, BUTTON_MASH);

    /* a coin every 17-20 frames */
    if (rand_below(4, mt19937_next()) + 16 < self->work[FLEE_FRAMES])
    {
        self->work[FLEE_FRAMES] = 0;
        flee_drop_coin(self);
    }

    self->work[FLEE_FRAMES]++;

    /* a press of the button: a bigger step to the left, and the sprint picture */
    if ((self == mario && (gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON) != 0) ||
        (self == luigi && (gSys.keys[KEY_SLOT_GAME].pressed & B_BUTTON) != 0))
    {
        self->work[FLEE_X] -= 0x400;
        if (self->sprite->anim != FLEE_SPRINT)
            sprite_set_action(self, FLEE_SPRINT, SAME_SPRITE, 0);
    }

    if (self->sprite->animDone)
        sprite_set_action(self, FLEE_RUN, SAME_SPRITE, 0);

    self->work[FLEE_X] -= 25;

    /* slide left, but not past the limit */
    s32 speed = ((self->part->speed / ((self->pos.vz * 0x99) / 256)) + 1.2) * 256.0;
    self->pos.x -= speed;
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

            self->set_end_on_screen(-48, offsetY, 0);
            path_set_speed(self, 0x200);
        }

        self->state = flee_carrying_leave;
    }
}

/* The bro with coins has left the screen, and the other bro gets its turn. */
static void flee_carrying_leave(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(self);

    if (self->arrived)
    {
        /* Mario is gone: Luigi, if he is still in the battle, hops back or runs again */
        if (self == mario && luigi->state != NULL)
        {
            if (luigi->child != NULL)
                flee_carrying_run_again(luigi);
            else
                flee_carrying_hop_back(luigi);
        }

        if (self == luigi && mario->state != NULL)
        {
            if (mario->child != NULL)
                flee_carrying_run_again(mario);
            else
                flee_carrying_hop_back(mario);
        }

        self->state = flee_carrying_leave_wait;
    }
}

static void flee_carrying_leave_wait(Actor *self)
{
    Actor *child = self->child;

    if (child->node->chain->next == NULL)
    {
        actor_release(child);
        self->child = NULL;
        self->state = NULL;
    }
}

static void flee_carrying_run_again(Actor *self)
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
    self->state = flee_carrying_run;
}

static void flee_carrying_stumble(Actor *self)
{
    hero_hide_button(self);

    if (self == &gWorld->slots[SLOT_MARIO]->body)
        sprite_set_action(self, FLEE_STUMBLE, SAME_SPRITE, 0);
    else
        sprite_set_action(self, FLEE_STUMBLE, SAME_SPRITE, 0);

    self->sprite->endMode = ANIM_HOLD_LAST;

    if (IN_PLAY(self))
    {
        s32 frames = self->part->stache + 100;

        self->motionStart = (frames != self->pos.vy) ? DIV(PATH_END, frames - self->pos.vy) : PATH_END;
        self->progress = 0;
        self->arrived = 0;
    }

    self->work[FLEE_FRAMES] = 0;
    self->work[FLEE_STUMBLES] = rand_below(3, mt19937_next()) + 2;
    self->state = flee_carrying_stumble_wait;
}

/* The bro with coins staggers on its path and drops coins. On arrival it runs again. */
static void flee_carrying_stumble_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);

    if (self->work[FLEE_STUMBLES] != 0)
    {
        if (--self->work[FLEE_FRAMES] <= 0)
        {
            /* the next coin falls after 4 to 7 frames */
            self->work[FLEE_FRAMES] = rand_below(4, mt19937_next()) + 4;
            self->work[FLEE_STUMBLES]--;
            flee_drop_coin(self);
        }
    }

    /* the stagger is over: a bro still running stumbles too */
    if (self->arrived)
    {
        if (self == mario && luigi->state == flee_carrying_run)
            luigi->state = flee_carrying_stumble;

        if (self == luigi && mario->state == flee_carrying_run)
        {
            mario->state = flee_carrying_stumble;
        }

        flee_carrying_run_again(self);
    }
}

static void flee_carrying_other_wait_start(Actor *self)
{
    if (IN_PLAY(self))
    {
        s32 target = self->part->stache + 100;

        self->motionStart = (target != self->pos.vy) ? DIV(PATH_END, target - self->pos.vy) : PATH_END;
        self->progress = 0;
        self->arrived = 0;
    }

    self->state = flee_carrying_other_wait;
}

static void flee_carrying_other_wait(Actor *self)
{
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_advance_flagged(self);

    if (self->arrived)
    {
        if (self == mario && luigi->state == flee_carrying_run)
            luigi->state = flee_carrying_stumble;

        if (self == luigi && mario->state == flee_carrying_run)
        {
            mario->state = flee_carrying_stumble;
        }

        self->state = flee_carrying_hop_back;
    }
}
