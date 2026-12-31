/* The shell of a Troopea after a bro has jumped on it: it bounces between the enemies and the two bros until
 * somebody misses it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/shell.h"
#include "battle/damage.h"
#include "battle/enemies/troopea.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/interwork_glue.h"

/* While the shell bounces: vx is its speed, vy tells which bro is next (enum ShellTarget), vz counts the
 * frames to the next puff of dust and work[3] the jumps so far. */
enum ShellTarget
{
    SHELL_TO_MARIO,
    SHELL_TO_LUIGI
};

#define SHELL_SPEED_STEP  0x4C
#define SHELL_SPEED_MAX   0x380
#define SHELL_DUST_FRAMES 10

static s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 face);
static s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 face);
static void shell_kick_at_enemy(struct Actor *self);
static void shell_fly_to_enemy(struct Actor *self);
static void shell_fly_to_bro(struct Actor *self);
static void shell_wait(struct Actor *self);
static void shell_withdraw(struct Actor *self);
static void shell_lie(struct Actor *self);
static void shell_lie_wait(struct Actor *self);

/* A bro has jumped on the shell (obj->target). */
u32 shell_start_bouncing(struct Actor *self)
{
    struct Actor *target;
    const struct Attack *attack;

    gWorld->showButtons = 1;
    self->work[3] = 0;
    target = self->target;
    attack = self->attack;

    if (self->onEnd != NULL)
        self->onEnd(self);

    self->target = target;
    self->attack = attack;
    contact_list_add_enemy(self);
    self->skipHurt = 0;
    self->hitOnce = 0;

    self->handlers[CONTACT_BODY] = shell_contact_hurt;
    self->handlers[CONTACT_JUMP] = shell_contact_jump;
    self->handlers[CONTACT_HAMMER] = shell_contact_jump;
    self->handlers[3] = shell_contact_jump;

    self->hitEffect = EFFECT_SHELL_HURT;
    self->pos.vx = 0x200;
    self->pos.vy = SHELL_TO_MARIO;

    if (target->part->id == PART_ID_MARIO)
        target->dh = 3 * ONE_PIXEL;
    else
        target->dh = 3 * ONE_PIXEL;

    self->savedState = NULL;
    self->state = shell_wait;
    self->motionSpeed = 0x100;

    return 1;
}

static s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 face)
{
    enemy_attack_hit(body, partner, face);
    effect_spawn_at(EFFECT_SHELL_HITS_BRO, body->pos.x / ONE_PIXEL, body->pos.y / ONE_PIXEL,
                    body->pos.z / ONE_PIXEL, body);
    return 0;
}

/* A bro has jumped on the shell again. It counts the bounces for the damage. */
static s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 face)
{
    s32 result;
    s32 speed;

    result = jump_contact_check(body, other, face);
    if (result != CONTACT_PARRIED)
        return result;

    if (other->part->id == PART_ID_MARIO)
        body->pos.vy = SHELL_TO_MARIO;
    else
        body->pos.vy = SHELL_TO_LUIGI;

    if (other->baseX < body->baseX)
    {
        body->state = shell_kick_at_enemy;
    }
    else
    {
        /* the limit has no effect here */
        speed = body->pos.vx + SHELL_SPEED_STEP;
        if (speed > SHELL_SPEED_MAX)
            speed = SHELL_SPEED_MAX;
        path_set_speed(body, body->pos.vx + SHELL_SPEED_STEP);
    }

    body->work[3]++;
    body->hold = 0;
    return -2;
}

/* Off to any enemy the shell can hit, faster with every bounce */
static void shell_kick_at_enemy(struct Actor *self)
{
    struct Actor *partner = NULL;
    struct Actor *candidate;
    s32 count = 0;
    s32 slot;

    for (slot = 0; slot < 6; slot++)
    {
        candidate = &gWorld->slots[slot]->body;
        if (candidate->side == SIDE_ENEMY && candidate != self &&
            candidate->pos.z < self->boxMaxZ * ONE_PIXEL)
        {
            count++;
            if (rand_below(count, mt19937_next()) == 0)
                partner = candidate;
        }
    }

    self->target = partner;

    if (partner != NULL)
        path_set_end(self, partner->baseX / ONE_PIXEL, partner->baseY / ONE_PIXEL, 0, -1);
    else
        path_set_end(self, self->baseX / ONE_PIXEL + 100, self->baseY / ONE_PIXEL, 0, -1);

    /* Off with the speed so far, the next time a bit faster */
    path_set_speed(self, self->pos.vx);
    self->pos.vx += SHELL_SPEED_STEP;
    if (self->pos.vx > SHELL_SPEED_MAX)
        self->pos.vx = SHELL_SPEED_MAX;

    sprite_set_action(self, TROOPEA_SHELL_SPINS, SAME_SPRITE, 0);
    self->sprite->flipX = 0;
    self->pos.vz = SHELL_DUST_FRAMES;

    self->state = shell_fly_to_enemy;
}

/* From an enemy the shell comes back to the other bro, if that one still stands. */
static void shell_fly_to_enemy(struct Actor *self)
{
    struct Actor *mario;
    struct Actor *luigi;
    struct Actor *target;
    s32 screenX;
    u16 hitStatus;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigi = &gWorld->slots[SLOT_LUIGI]->body;
    target = self->target;

    path_coarse_step(self);

    if (--self->pos.vz < 0)
    {
        effect_spawn_at(EFFECT_SHELL_DUST_RIGHT, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        self->pos.vz = SHELL_DUST_FRAMES;
    }

    screenX = self->sprite->x;
    if (screenX + self->boxMaxX <= 0 || screenX + self->boxMinX >= SCREEN_WIDTH)
    {
        self->state = NULL;
        gWorld->showButtons = 0;
        return;
    }

    if (actors_touch(self, target) == 0)
        return;

    hitStatus = self->hitStatus;
    enemy_take_damage(self, target, (self->work[3] << 1) + 6);
    self->hitStatus = hitStatus;

    effect_spawn_at(EFFECT_SHELL_HITS_ENEMY, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                    self->pos.z / ONE_PIXEL, self);
    if (self->pos.vy == SHELL_TO_MARIO)
    {
        if (luigi->side == SIDE_HERO)
            self->pos.vy = SHELL_TO_LUIGI;
    }
    else if (mario->side == SIDE_HERO)
    {
        self->pos.vy = SHELL_TO_MARIO;
    }

    target = (self->pos.vy == SHELL_TO_MARIO) ? mario : luigi;
    self->target = target;
    if (target != NULL)
        path_set_end(self, target->baseX / ONE_PIXEL, target->baseY / ONE_PIXEL, 0, -1);
    else
        path_set_end(self, self->baseX / ONE_PIXEL - 100, self->baseY / ONE_PIXEL, 0, -1);

    /* Off with the speed so far, the next time a bit faster */
    path_set_speed(self, self->pos.vx);
    self->pos.vx += SHELL_SPEED_STEP;
    if (self->pos.vx > SHELL_SPEED_MAX)
        self->pos.vx = SHELL_SPEED_MAX;

    self->sprite->flipX = 1;
    self->pos.vz = SHELL_DUST_FRAMES;
    self->state = shell_fly_to_bro;
}

static void shell_fly_to_bro(struct Actor *self)
{
    s32 screenX;

    path_coarse_step(self);

    if (--self->pos.vz < 0)
    {
        effect_spawn_at(EFFECT_SHELL_DUST_LEFT, self->pos.x / ONE_PIXEL, self->pos.y / ONE_PIXEL,
                        self->pos.z / ONE_PIXEL, self);
        self->pos.vz = SHELL_DUST_FRAMES;
    }

    screenX = self->sprite->x;
    if (screenX + self->boxMaxX <= 0 || screenX + self->boxMinX >= SCREEN_WIDTH)
    {
        self->state = NULL;
        gWorld->showButtons = 0;
    }
}

static void shell_wait(struct Actor *self)
{
    self->state = shell_withdraw;
}

static void shell_withdraw(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, TROOPEA_HIDES, SAME_SPRITE, 0);
        self->state = shell_lie;
    }
}

static void shell_lie(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, TROOPEA_SHELL_LIES, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->state = shell_lie_wait;
    }
}

static void shell_lie_wait(struct Actor *self) {}
