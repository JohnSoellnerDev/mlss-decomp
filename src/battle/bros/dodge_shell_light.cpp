/* The jumps on the shell of a Troopea for a bro with STATUS_LIGHT. */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sprite.h"

static u32 shell_light_mario_start(struct Actor *self);
static void shell_light_mario_wind_up(struct Actor *self);
static void shell_light_mario_take_off(struct Actor *self);
static void shell_light_mario_rise(struct Actor *self);
static void shell_light_mario_fall(struct Actor *self);
static void shell_light_mario_land(struct Actor *self);
static u32 shell_light_luigi_start(struct Actor *self);
static void shell_light_luigi_wind_up(struct Actor *self);
static void shell_light_luigi_take_off(struct Actor *self);
static void shell_light_luigi_rise(struct Actor *self);
static void shell_light_luigi_fall(struct Actor *self);
static void shell_light_luigi_land(struct Actor *self);

u32 shell_light_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        shell_light_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        shell_light_luigi_start(self);
    self->onEnd = actor_end_attack;

    return 1;
}

static u32 shell_light_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 96;
    self->work[WORK_SWING_WAIT] = 1;
    self->state = shell_light_mario_wind_up;

    return 1;
}

static void shell_light_mario_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = ANIM_SPEED(1);
        shell_light_mario_take_off(self);
    }
}

static void shell_light_mario_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(PIXELS(28), 47);
    self->dhStep = -47;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = shell_light_mario_rise;
}

static void shell_light_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_light_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_light_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_light_mario_land;
    }
}

static void shell_light_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static u32 shell_light_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 96;
    self->work[WORK_SWING_WAIT] = 1;
    self->state = shell_light_luigi_wind_up;

    return 1;
}

static void shell_light_luigi_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = ANIM_SPEED(1);
        shell_light_luigi_take_off(self);
    }
}

static void shell_light_luigi_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(PIXELS(28), 43);
    self->dhStep = -43;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = shell_light_luigi_rise;
}

static void shell_light_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_light_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_light_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_light_luigi_land;
    }
}

static void shell_light_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
