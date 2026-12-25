/* The shell of a Troopea after a bro has jumped on it: it bounces between the enemies and the two bros until
 * somebody misses it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/bros/hero_moves.h"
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
 * frames to the next puff of dust and work.vars[3] the jumps so far. */
enum ShellTarget
{
    SHELL_TO_MARIO,
    SHELL_TO_LUIGI
};

#define SHELL_SPEED_STEP  FIXED(0.3)
#define SHELL_SPEED_MAX   FIXED(3.5)
#define SHELL_DUST_FRAMES 10

/* Off with the speed so far, the next time a bit faster */
#define SHELL_SET_OFF(self)         \
    path_set_speed(self, self->vx); \
    self->vx += SHELL_SPEED_STEP;   \
    if (self->vx > SHELL_SPEED_MAX) \
        self->vx = SHELL_SPEED_MAX;

#define SHELL_MAKE_DUST(self, effect)                \
    if (--self->vz < 0)                              \
    {                                                \
        effect_spawn_at(effect, POS_PX(self), self); \
        self->vz = SHELL_DUST_FRAMES;                \
    }

/* Somebody has missed the shell: it is over. */
#define SHELL_LEFT_SCREEN(self, screenX) \
    (screenX + self->boxMaxX <= 0 || screenX + self->boxMinX >= SCREEN_WIDTH)

/* A bro has jumped on the shell (obj->target). */
u32 shell_start_bouncing(struct Actor *self)
{
    struct Actor *target;
    const struct Attack *attack;

    gWorld->brosFlags.showButtons = 1;
    self->work.vars[3] = 0;
    target = self->target;
    attack = self->attack;

    if (self->onEnd != NULL)
        self->onEnd(self);

    self->target = target;
    self->attack = attack;
    contact_list_add_enemy(self);
    self->touchFlags.skipHurt = 0;
    self->touchFlags.hitOnce = 0;

    self->handlers[CONTACT_BODY] = shell_contact_hurt;
    self->handlers[CONTACT_JUMP] = shell_contact_jump;
    self->handlers[CONTACT_HAMMER] = shell_contact_jump;
    self->handlers[3] = shell_contact_jump;

    self->hitEffect = EFFECT_SHELL_HURT;
    self->vx = FIXED(2);
    self->vy = SHELL_TO_MARIO;

    if (target->part->id == PART_ID_MARIO)
        target->dh = PIXELS(3);
    else
        target->dh = PIXELS(3);

    self->savedState = NULL;
    self->state = shell_wait;
    self->motionSpeed = FIXED(1);

    return 1;
}

/* Off to any enemy the shell can hit, faster with every bounce */
void shell_kick_at_enemy(struct Actor *self)
{
    struct Actor *partner = NULL;
    struct Actor *candidate;
    s32 count = 0;
    s32 slot;

    for (slot = 0; slot < 6; slot++)
    {
        candidate = &gWorld->slots[slot]->body;
        if (candidate->mode.side == SIDE_ENEMY && candidate != self &&
            candidate->posZ < PIXELS(self->boxMaxZ))
        {
            count++;
            if (rand_below(count, mt19937_next()) == 0)
                partner = candidate;
        }
    }

    self->target = partner;

    if (partner != NULL)
        path_set_end(self, TO_PIXELS(partner->baseX), TO_PIXELS(partner->baseY), 0, -1);
    else
        path_set_end(self, TO_PIXELS(self->baseX) + 100, TO_PIXELS(self->baseY), 0, -1);

    SHELL_SET_OFF(self)
    PLAY(self, TROOPEA_SHELL_SPINS);
    self->sprite->oam.flipX = 0;
    self->vz = SHELL_DUST_FRAMES;

    self->state = shell_fly_to_enemy;
}

/* From an enemy the shell comes back to the other bro, if that one still stands. */
void shell_fly_to_enemy(struct Actor *self)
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
    SHELL_MAKE_DUST(self, EFFECT_SHELL_DUST_RIGHT);
    screenX = self->sprite->x;
    if (SHELL_LEFT_SCREEN(self, screenX))
    {
        self->state = NULL;
        gWorld->brosFlags.showButtons = 0;
        return;
    }

    if (actors_touch(self, target) == 0)
        return;

    hitStatus = self->hitStatus;
    enemy_take_damage(self, target, (self->work.vars[3] << 1) + 6);
    self->hitStatus = hitStatus;

    effect_spawn_at(EFFECT_SHELL_HITS_ENEMY, POS_PX(self), self);
    if (self->vy == SHELL_TO_MARIO)
    {
        if (luigi->mode.side == SIDE_HERO)
            self->vy = SHELL_TO_LUIGI;
    }
    else if (mario->mode.side == SIDE_HERO)
    {
        self->vy = SHELL_TO_MARIO;
    }

    target = (self->vy == SHELL_TO_MARIO) ? mario : luigi;
    self->target = target;
    if (target != NULL)
        path_set_end(self, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY), 0, -1);
    else
        path_set_end(self, TO_PIXELS(self->baseX) - 100, TO_PIXELS(self->baseY), 0, -1);

    SHELL_SET_OFF(self)
    self->sprite->oam.flipX = 1;
    self->vz = SHELL_DUST_FRAMES;
    self->state = shell_fly_to_bro;
}

void shell_fly_to_bro(struct Actor *self)
{
    s32 screenX;

    path_coarse_step(self);
    SHELL_MAKE_DUST(self, EFFECT_SHELL_DUST_LEFT);
    screenX = self->sprite->x;
    if (SHELL_LEFT_SCREEN(self, screenX))
    {
        self->state = NULL;
        gWorld->brosFlags.showButtons = 0;
    }
}

void shell_wait(struct Actor *self)
{
    self->state = shell_withdraw;
}

/* A bro has jumped on the shell again. It counts the bounces for the damage. */
s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 face)
{
    s32 result;
    s32 speed;

    result = jump_contact_check(body, other, face);
    if (result != CONTACT_PARRIED)
        return result;

    if (other->part->id == PART_ID_MARIO)
        body->vy = SHELL_TO_MARIO;
    else
        body->vy = SHELL_TO_LUIGI;

    if (other->baseX < body->baseX)
    {
        body->state = shell_kick_at_enemy;
    }
    else
    {
        /* the limit has no effect here */
        speed = body->vx + SHELL_SPEED_STEP;
        if (speed > SHELL_SPEED_MAX)
            speed = SHELL_SPEED_MAX;
        path_set_speed(body, body->vx + SHELL_SPEED_STEP);
    }

    body->work.vars[3]++;
    body->mode.hold = 0;
    return -2;
}

s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 face)
{
    enemy_attack_hit(body, partner, face);
    effect_spawn_at(EFFECT_SHELL_HITS_BRO, POS_PX(body), body);
    return 0;
}

void shell_withdraw(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, TROOPEA_HIDES);
        self->state = shell_lie;
    }
}

void shell_lie(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY_LOOP(self, TROOPEA_SHELL_LIES);
        self->state = shell_lie_wait;
    }
}

void shell_lie_wait(struct Actor *self)
{
}
