/* The jumps on the shell of a Troopea for a bro with STATUS_HEAVY: as high as in dodge_shell.cpp, with more
 * than twice the gravity. Unlike the other heavy jump (dodge_heavy.cpp) they start at once. */

#include "global.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"

static u32 shell_heavy_mario_start(Actor *self);
static void shell_heavy_mario_take_off(Actor *self);
static void shell_heavy_mario_rise(Actor *self);
static void shell_heavy_mario_fall(Actor *self);
static void shell_heavy_mario_land(Actor *self);
static u32 shell_heavy_luigi_start(Actor *self);
static void shell_heavy_luigi_take_off(Actor *self);
static void shell_heavy_luigi_rise(Actor *self);
static void shell_heavy_luigi_fall(Actor *self);
static void shell_heavy_luigi_land(Actor *self);

s32 shell_heavy_start(Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        shell_heavy_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        shell_heavy_luigi_start(self);

    self->onEnd = actor_end_attack;
    return 1;
}

static u32 shell_heavy_mario_start(Actor *self)
{
    self->attack = gMarioSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = shell_heavy_mario_take_off;
    return 1;
}

static void shell_heavy_mario_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->start_jump(28 * ONE_PIXEL, 188);
    self->dhStep = -188;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = shell_heavy_mario_rise;
}

static void shell_heavy_mario_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_heavy_mario_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_heavy_mario_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_heavy_mario_land;
    }
}

static void shell_heavy_mario_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static u32 shell_heavy_luigi_start(Actor *self)
{
    self->attack = gLuigiSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = shell_heavy_luigi_take_off;
    return 1;
}

static void shell_heavy_luigi_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->start_jump(28 * ONE_PIXEL, 172);
    self->dhStep = -172;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = shell_heavy_luigi_rise;
}

static void shell_heavy_luigi_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = shell_heavy_luigi_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void shell_heavy_luigi_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_heavy_luigi_land;
    }
}

static void shell_heavy_luigi_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
