/* The jumps of bros_orbit.c as they are while the shell of a Troopea bounces between the bros and the enemies
 * (shell_* in partner_chase.c) */

#include "global.h"
#include "struct/party.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_jump_arc.h"
#include "system/agb_main.h"
#include "hero/bros_orbit.h"
#include "struct/sys.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "globals.h"
#include "hero/hero_moves.h"

/* Not used, like float_jump_mario_rise */
void shell_float_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->dh <= 0)
    {
        ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
        self->touchFlags.bits.contact = CONTACT_JUMP;
        self->state = shell_float_mario_fall;
    }
}

void shell_float_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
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
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->dh <= 0)
    {
        ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
        self->touchFlags.bits.contact = CONTACT_JUMP;
        self->state = shell_float_luigi_fall;
    }
}

void shell_float_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    }
    else
    {
        self->dhStep = -0x7A;
    }
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_float_luigi_land;
    }
}

void shell_float_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void shell_float_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

s32 shell_jump_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        shell_jump_mario_start(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        shell_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

s32 shell_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = shell_jump_luigi_take_off;
    return 1;
}

s32 shell_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = shell_jump_mario_take_off;
    return 1;
}

void shell_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x48);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = shell_jump_luigi_rise;
}

void shell_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x58);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = shell_jump_mario_rise;
}

void shell_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_jump_luigi_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_jump_luigi_land;
    }
}

void shell_jump_mario_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_jump_mario_land;
    }
}

void shell_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void shell_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

s32 shell_heavy_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        shell_heavy_mario_start(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        shell_heavy_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

u32 shell_heavy_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = shell_heavy_luigi_take_off;
    return 1;
}

u32 shell_heavy_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    self->state = shell_heavy_mario_take_off;
    return 1;
}

void shell_heavy_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0xAC);
    self->dhStep = -0xAC;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = shell_heavy_luigi_rise;
}

void shell_heavy_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0xBC);
    self->dhStep = -0xBC;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = shell_heavy_mario_rise;
}

void shell_heavy_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_heavy_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_heavy_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_heavy_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_heavy_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_heavy_luigi_land;
    }
}

void shell_heavy_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_heavy_mario_land;
    }
}

void shell_heavy_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void shell_heavy_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

u32 shell_light_start(struct Actor *self)
{
    s16 slot;

    slot = self->part->id;
    if (slot == PART_ID_MARIO)
    {
        shell_light_mario_start(self);
    }
    else if (slot == PART_ID_LUIGI)
    {
        shell_light_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

u32 shell_light_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x60;
    self->work.swing.wait = 1;
    self->state = shell_light_luigi_wind_up;
    return 1;
}

u32 shell_light_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x60;
    self->work.swing.wait = 1;
    self->state = shell_light_mario_wind_up;
    return 1;
}

void shell_light_luigi_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        shell_light_luigi_take_off(self);
    }
}

void shell_light_mario_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        shell_light_mario_take_off(self);
    }
}

void shell_light_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x2B);
    self->dhStep = -0x2B;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = shell_light_luigi_rise;
}

void shell_light_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(28 << 8, 0x2F);
    self->dhStep = -0x2F;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = shell_light_mario_rise;
}

void shell_light_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_light_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_light_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = shell_light_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void shell_light_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = shell_light_luigi_land;
    }
}

void shell_light_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = shell_light_mario_land;
    }
}

void shell_light_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void shell_light_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
