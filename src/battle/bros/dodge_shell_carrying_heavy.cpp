/* The jumps on the shell of a Troopea for a bro that carries the other one and has STATUS_HEAVY. */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell_carrying.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"

static void carry_shell_heavy_mario_wind_up(struct Actor *self);
static void carry_shell_heavy_mario_take_off(struct Actor *self);
static void carry_shell_heavy_mario_rise(struct Actor *self);
static void carry_shell_heavy_mario_fall(struct Actor *self);
static void carry_shell_heavy_mario_land(struct Actor *self);
static void carry_shell_heavy_luigi_wind_up(struct Actor *self);
static void carry_shell_heavy_luigi_take_off(struct Actor *self);
static void carry_shell_heavy_luigi_rise(struct Actor *self);
static void carry_shell_heavy_luigi_fall(struct Actor *self);
static void carry_shell_heavy_luigi_land(struct Actor *self);

static u32 carry_shell_heavy_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    s32 wait = rand_below(5, mt19937_next()) + 7;

    if (wait != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->work[WORK_SWING_WAIT] = wait;
        self->state = carry_shell_heavy_mario_wind_up;
    }
    else
    {
        self->state = carry_shell_heavy_mario_take_off;
    }

    self->dh = jump_speed(PIXELS(40), 88);

    return 1;
}

static u32 carry_shell_heavy_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    s32 wait = rand_below(11, mt19937_next()) + 5;

    if (wait != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->work[WORK_SWING_WAIT] = wait;
        self->state = carry_shell_heavy_luigi_wind_up;
    }
    else
    {
        self->state = carry_shell_heavy_luigi_take_off;
    }

    self->dh = jump_speed(PIXELS(40), 72);

    return 1;
}

u32 carry_shell_heavy_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        carry_shell_heavy_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        carry_shell_heavy_luigi_start(self);
    self->onEnd = actor_end_attack;

    return 1;
}

static void carry_shell_heavy_mario_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = ANIM_SPEED(1);
        carry_shell_heavy_mario_take_off(self);
    }
}

static void carry_shell_heavy_mario_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -88;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = carry_shell_heavy_mario_rise;
}

static void carry_shell_heavy_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = carry_shell_heavy_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void carry_shell_heavy_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        self->state = carry_shell_heavy_mario_land;
    }
}

static void carry_shell_heavy_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static void carry_shell_heavy_luigi_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = ANIM_SPEED(1);
        carry_shell_heavy_luigi_take_off(self);
    }
}

static void carry_shell_heavy_luigi_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -72;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = carry_shell_heavy_luigi_rise;
}

static void carry_shell_heavy_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = carry_shell_heavy_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void carry_shell_heavy_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        self->state = carry_shell_heavy_luigi_land;
    }
}

static void carry_shell_heavy_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
