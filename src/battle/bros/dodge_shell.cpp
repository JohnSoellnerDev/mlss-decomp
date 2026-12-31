/* The jumps of the dodges as they are while the shell of a Troopea bounces between the bros and the enemies. */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sprite.h"

static void shell_float_mario_fall(struct Actor *self);
static void shell_float_luigi_fall(struct Actor *self);
static s32 shell_jump_mario_start(struct Actor *self);
static void shell_jump_mario_take_off(struct Actor *self);
static void shell_jump_mario_rise(struct Actor *self);
static void shell_jump_mario_fall(struct Actor *self);
static void shell_jump_mario_land(struct Actor *self);
static s32 shell_jump_luigi_start(struct Actor *self);
static void shell_jump_luigi_take_off(struct Actor *self);
static void shell_jump_luigi_rise(struct Actor *self);
static void shell_jump_luigi_fall(struct Actor *self);
static void shell_jump_luigi_land(struct Actor *self);
static void shell_float_mario_land(struct Actor *self);
static void shell_float_luigi_land(struct Actor *self);

/* Not used, like float_jump_mario_rise */
void shell_float_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (gSys.keys[1].held & A_BUTTON)
        self->dhStep = self->dhStep + ((-FIXED(0.48) - self->dhStep) * 10) / 256;
    else
        self->dhStep = -FIXED(0.48);

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->contact = CONTACT_JUMP;
    self->state = shell_float_mario_fall;
}

static void shell_float_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (gSys.keys[1].held & A_BUTTON)
        self->dhStep = self->dhStep + ((-FIXED(0.48) - self->dhStep) * 10) / 256;
    else
        self->dhStep = -FIXED(0.48);

    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_float_mario_land;
    }
}

void shell_float_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (gSys.keys[1].held & B_BUTTON)
        self->dhStep = self->dhStep + ((-FIXED(0.48) - self->dhStep) * 10) / 256;
    else
        self->dhStep = -FIXED(0.48);

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->contact = CONTACT_JUMP;
    self->state = shell_float_luigi_fall;
}

static void shell_float_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (gSys.keys[1].held & B_BUTTON)
        self->dhStep = self->dhStep + ((-FIXED(0.48) - self->dhStep) * 10) / 256;
    else
        self->dhStep = -FIXED(0.48);

    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_float_luigi_land;
    }
}

s32 shell_jump_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        shell_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        shell_jump_luigi_start(self);
    self->onEnd = actor_end_attack;

    return 1;
}

static s32 shell_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = shell_jump_mario_take_off;
    return 1;
}

static void shell_jump_mario_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(PIXELS(28), 88);
    self->dhStep = -88;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = shell_jump_mario_rise;
}

static void shell_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_jump_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_jump_mario_land;
    }
}

static void shell_jump_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static s32 shell_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = shell_jump_luigi_take_off;
    return 1;
}

static void shell_jump_luigi_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(PIXELS(28), 72);
    self->dhStep = -72;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = shell_jump_luigi_rise;
}

static void shell_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_jump_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_jump_luigi_land;
    }
}

static void shell_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

static void shell_float_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static void shell_float_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
