/* The jumps on the shell of a Troopea (bros_jump_arc.c) for a bro that carries the other one, who has no HP
 * left */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"

u32 carry_shell_jump_mario_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(6, mt19937_next()) + 4;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_shell_jump_mario_wind_up;
    }
    else
    {
        self->state = carry_shell_jump_mario_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_jump_luigi_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_shell_jump_luigi_wind_up;
    }
    else
    {
        self->state = carry_shell_jump_luigi_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_shell_jump_luigi_rise;
}

void carry_shell_jump_luigi_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_jump_luigi_take_off(self);
    }
}

void carry_shell_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_shell_jump_mario_rise;
}

void carry_shell_jump_mario_wind_up(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_jump_mario_take_off(self);
    }
}

u32 carry_shell_jump_start(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        carry_shell_jump_mario_start(self);
    }
    else if (slot == -2)
    {
        carry_shell_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_shell_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_jump_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_jump_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_jump_luigi_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
        self->state = carry_shell_jump_luigi_land;
    }
}

void carry_shell_jump_mario_fall(struct Actor *self)
{
    s32 newH;

    self->dh += self->dhStep;
    newH = self->baseZ + self->dh;
    self->posZ = newH;
    if (newH <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_MARIO);
        self->state = carry_shell_jump_mario_land;
    }
}

void carry_shell_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_shell_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

u32 carry_shell_heavy_mario_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(5, mt19937_next()) + 7;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_shell_heavy_mario_wind_up;
    }
    else
    {
        self->state = carry_shell_heavy_mario_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_heavy_luigi_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        ACTOR_PLAY_LOOP(self, HERO_WIND_UP, SPRITE_LUIGI);
        self->work.swing.wait = delay;
        self->state = carry_shell_heavy_luigi_wind_up;
    }
    else
    {
        self->state = carry_shell_heavy_luigi_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_heavy_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_shell_heavy_luigi_rise;
}

void carry_shell_heavy_luigi_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_heavy_luigi_take_off(self);
    }
}

void carry_shell_heavy_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_shell_heavy_mario_rise;
}

void carry_shell_heavy_mario_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_heavy_mario_take_off(self);
    }
}

u32 carry_shell_heavy_start(struct Actor *self)
{
    s16 slot = self->part->id;

    /* Starts the random jump for the hero in the object's slot (-1 Mario, -2 Luigi), then sets the arrival
     * handler. */
    if (slot == -1)
    {
        carry_shell_heavy_mario_start(self);
    }
    else if (slot == -2)
    {
        carry_shell_heavy_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_shell_heavy_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_heavy_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_heavy_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_heavy_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_heavy_luigi_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
        self->state = carry_shell_heavy_luigi_land;
    }
}

void carry_shell_heavy_mario_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_MARIO);
        self->state = carry_shell_heavy_mario_land;
    }
}

void carry_shell_heavy_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_shell_heavy_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

u32 carry_shell_light_mario_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(4, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_shell_light_mario_wind_up;
    }
    else
    {
        self->state = carry_shell_light_mario_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

u32 carry_shell_light_luigi_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(11, mt19937_next()) + 5;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_shell_light_luigi_wind_up;
    }
    else
    {
        self->state = carry_shell_light_luigi_take_off;
    }
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_shell_light_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_shell_light_luigi_rise;
}

void carry_shell_light_luigi_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_light_luigi_take_off(self);
    }
}

void carry_shell_light_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_shell_light_mario_rise;
}

void carry_shell_light_mario_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_shell_light_mario_take_off(self);
    }
}

u32 carry_shell_light_start(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        carry_shell_light_mario_start(self);
    }
    else if (slot == -2)
    {
        carry_shell_light_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_shell_light_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_light_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_light_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_shell_light_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_shell_light_luigi_fall(struct Actor *self)
{
    s32 newH;

    self->dh += self->dhStep;
    newH = self->baseZ + self->dh;
    self->posZ = newH;
    if (newH <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
        self->state = carry_shell_light_luigi_land;
    }
}

void carry_shell_light_mario_fall(struct Actor *self)
{
    s32 height;

    self->dh += self->dhStep;
    height = self->baseZ + self->dh;
    self->posZ = height;
    if (height <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_MARIO);
        self->state = carry_shell_light_mario_land;
    }
}

void carry_shell_light_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_shell_light_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
