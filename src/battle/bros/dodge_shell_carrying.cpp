/* The jumps on the shell of a Troopea for a bro that carries the other one, who has no HP left: 40 pixels
 * high, not 28 as without him, after a random wait of 4 to 9 frames (Mario) or 5 to 15 (Luigi). The copies
 * for a heavy and a light bro differ only in Mario's wait. */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell_carrying.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"

static void carry_shell_jump_mario_wind_up(Actor *self);
static void carry_shell_jump_mario_take_off(Actor *self);
static void carry_shell_jump_mario_rise(Actor *self);
static void carry_shell_jump_mario_fall(Actor *self);
static void carry_shell_jump_mario_land(Actor *self);
static void carry_shell_jump_luigi_wind_up(Actor *self);
static void carry_shell_jump_luigi_take_off(Actor *self);
static void carry_shell_jump_luigi_rise(Actor *self);
static void carry_shell_jump_luigi_fall(Actor *self);
static void carry_shell_jump_luigi_land(Actor *self);

static u32 carry_shell_jump_mario_start(Actor *self)
{
    self->attack = gMarioSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    s32 wait = rand_below(6, mt19937_next()) + 4;
    if (wait != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->work[WORK_SWING_WAIT] = wait;
        self->state = carry_shell_jump_mario_wind_up;
    }
    else
    {
        self->state = carry_shell_jump_mario_take_off;
    }

    self->start_jump(40 * ONE_PIXEL, 88);
    return 1;
}

static u32 carry_shell_jump_luigi_start(Actor *self)
{
    self->attack = gLuigiSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    s32 wait = rand_below(11, mt19937_next()) + 5;
    if (wait != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->work[WORK_SWING_WAIT] = wait;
        self->state = carry_shell_jump_luigi_wind_up;
    }
    else
    {
        self->state = carry_shell_jump_luigi_take_off;
    }

    self->start_jump(40 * ONE_PIXEL, 72);
    return 1;
}

u32 carry_shell_jump_start(Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        carry_shell_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        carry_shell_jump_luigi_start(self);

    self->onEnd = actor_end_attack;
    return 1;
}

static void carry_shell_jump_mario_wind_up(Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        carry_shell_jump_mario_take_off(self);
    }
}

static void carry_shell_jump_mario_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -88;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = carry_shell_jump_mario_rise;
}

static void carry_shell_jump_mario_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = carry_shell_jump_mario_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void carry_shell_jump_mario_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        self->state = carry_shell_jump_mario_land;
    }
}

static void carry_shell_jump_mario_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static void carry_shell_jump_luigi_wind_up(Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        carry_shell_jump_luigi_take_off(self);
    }
}

static void carry_shell_jump_luigi_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -72;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = carry_shell_jump_luigi_rise;
}

static void carry_shell_jump_luigi_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = carry_shell_jump_luigi_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void carry_shell_jump_luigi_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;
        self->state = carry_shell_jump_luigi_land;
    }
}

static void carry_shell_jump_luigi_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
