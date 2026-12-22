/* The dodges of bros_orbit.c for a bro that carries the other one, who has no HP left: everything is slower and
 * starts with a random pause. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_touch_flags.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_orbit.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"

#define ANIM_ORBIT_CHARGE 0x2025 /* sprite_set_action arg: the orbit's charge animation (frames 0-3) */
#define ANIM_ORBIT_WINDUP \
    0x2054 /* sprite_set_action arg: the second orbit's wind-up animation (frames 0-3) */

/* Under the weight of the other bro the jump only starts some frames after the press. */
u32 carry_jump_mario_start(struct Actor *self)
{
    s32 waitFrames;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    waitFrames = rand_below(6, mt19937_next()) + 4;
    if (waitFrames != 0)
    {
        ACTOR_PLAY_LOOP(self, HERO_WIND_UP, SPRITE_MARIO);
        self->work.swing.wait = waitFrames;
        self->state = carry_jump_mario_wind_up;
    }
    else
    {
        self->state = carry_jump_mario_take_off;
    }
    self->dh = jump_speed(38 << 8, 0x58);
    return 1;
}

u32 carry_jump_luigi_start(struct Actor *self)
{
    s32 waitFrames;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    waitFrames = rand_below(22, mt19937_next()) + 10;
    if (waitFrames != 0)
    {
        ACTOR_PLAY_LOOP(self, HERO_WIND_UP, SPRITE_LUIGI);
        self->work.swing.wait = waitFrames;
        self->state = carry_jump_luigi_wind_up;
    }
    else
    {
        self->state = carry_jump_luigi_take_off;
    }
    self->dh = jump_speed(38 << 8, 0x48);
    return 1;
}

void carry_hammer_mario_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_hammer_mario_raise(self);
}

void carry_hammer_mario_raise(struct Actor *self)
{
    u32 action;

    self->state = carry_hammer_mario_raise;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 0);
    if (self->timer == 3)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 1);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 2);
    if (self->timer == 9)
        sprite_set_action(self, 0, ANIM_ORBIT_CHARGE, 3);
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = carry_hammer_mario_lower;
            return;
        }
    }
    else
    {
        ACTOR_PLAY_LOOP(self, 1, 0);
        self->timer = action; /* 0 */
        self->state = carry_hammer_mario_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_hammer_mario_lower(struct Actor *self)
{
    u8 *poseFlags;

    self->state = carry_hammer_mario_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 0xA);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_hammer_finish;
    }
    else
    {
        if (self->timer <= 5)
        {
            if (self->sprite->frame != 0)
            {
                sprite_set_action(self, 0, 0x2025, 0);
            }
        }
        else if (self->timer <= 11)
        {
            if (self->sprite->frame > 1)
            {
                sprite_set_action(self, 0, 0x2025, 1);
            }
        }
        else if (self->timer <= 17)
        {
            if (self->sprite->frame > 2)
            {
                sprite_set_action(self, 0, 0x2025, 2);
            }
        }
        poseFlags = (u8 *)self->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        self->timer -= 3;
    }
}

void carry_hammer_mario_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(0x16, mt19937_next()) + 10;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 49)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 10);
            }
            else
            {
                self->timer = 50;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_hammer_finish;
        return;
    }
    if (self->timer > 24)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

void carry_hammer_mario_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = carry_hammer_mario_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_hammer_luigi_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_hammer_luigi_raise(self);
}

void carry_hammer_luigi_raise(struct Actor *self)
{
    u32 action;

    self->state = carry_hammer_luigi_raise;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            /* let go early: wind back down */
            self->timer *= 3;
            self->state = carry_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        /* fully wound up */
        ACTOR_PLAY_LOOP(self, 1, 0);
        self->timer = action;
        self->state = carry_hammer_luigi_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_hammer_luigi_lower(struct Actor *self)
{
    u8 *poseFlags;

    self->state = carry_hammer_luigi_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 12);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_hammer_finish;
    }
    else
    {
        if (self->timer <= 5)
        {
            if (self->sprite->frame != 0)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 0);
        }
        else if (self->timer <= 11)
        {
            if (self->sprite->frame > 1)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 1);
        }
        else if (self->timer <= 17)
        {
            if (self->sprite->frame > 2)
                sprite_set_action(self, 0, ANIM_ORBIT_WINDUP, 2);
        }
        poseFlags = (u8 *)self->sprite + 0x12;
        *poseFlags = *poseFlags | 0x10;
        self->timer -= 2;
    }
}

void carry_hammer_luigi_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(6, mt19937_next()) + 8;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x26)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x27;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_hammer_finish;
        return;
    }
    if (self->timer > 0x17)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

void carry_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, ANIM_ORBIT_WINDUP, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        ACTOR_PLAY_LOOP(self, 3, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = carry_hammer_luigi_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_hammer_luigi_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer++ > 0x17)
    {
        dodge_hammer_end(self);
    }
}

void carry_hammer_luigi_swing_start(struct Actor *self)
{
    struct Actor *child;
    u8 *poseByte;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }
    child = self->child;
    child->work.swing.angle = 0xB400;
    child->work.swing.spin = 0xA00;
    sprite_set_action(self, 2, 0, 0);
    poseByte = (u8 *)self->sprite + 0x12;
    *poseByte = *poseByte | 0x10;
    self->state = carry_hammer_luigi_swing;
}

void carry_hammer_mario_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer++ > 0x13)
    {
        dodge_hammer_end(self);
    }
}

void carry_hammer_mario_swing_start(struct Actor *self)
{
    struct Actor *child;
    u8 *poseFlags;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
        return;
    }
    child = self->child;
    child->work.swing.angle = 0xB400;
    child->work.swing.spin = -0x1CC;
    sprite_set_action(self, 2, 0, 0);
    poseFlags = (u8 *)self->sprite + 0x12;
    *poseFlags = *poseFlags | 0x10;
    self->state = carry_hammer_mario_swing;
}

void carry_hammer_finish(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        dodge_hammer_end(self);
    }
}

u32 carry_hammer_start(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = carry_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

void carry_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_jump_luigi_rise;
}

void carry_jump_luigi_wind_up(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_jump_luigi_take_off(self);
    }
}

void carry_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_jump_mario_rise;
}

void carry_jump_mario_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_jump_mario_take_off(self);
    }
}

u32 carry_jump_start(struct Actor *self)
{
    s16 slot;

    slot = self->part->id;
    if (slot == PART_ID_MARIO)
    {
        carry_jump_mario_start(self);
    }
    else if (slot == PART_ID_LUIGI)
    {
        carry_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        carry_hammer_mario_start(self);
    }
    else
    {
        carry_hammer_luigi_start(self);
    }
}

void carry_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_jump_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_jump_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_jump_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->posZ <= self->part->homeZ)
    {
        self->touchFlags.bits.contact = CONTACT_BODY;
        self->posZ = self->part->homeZ;
        ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
        self->state = carry_jump_luigi_land;
    }
}

/* obj->mode bits that interrupt a move in progress (it then calls dodge_hammer_end) */
/* sprite_set_action animation of the charge wind-up (frames 0-3) */
#define ANIM_CHARGE_WINDUP 0x2025

void carry_jump_mario_fall(struct Actor *self)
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
        self->state = carry_jump_mario_land;
    }
}

void carry_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

s32 carry_heavy_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;
    u32 delay;
    void (*next)(struct Actor *);

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(8, mt19937_next()) + 8;
    if (delay != 0)
    {
        ACTOR_PLAY_LOOP(self, HERO_WIND_UP, SPRITE_MARIO);
        self->work.swing.wait = delay;
        next = carry_heavy_jump_mario_wind_up;
    }
    else
    {
        next = carry_heavy_jump_mario_take_off;
    }
    self->state = next;
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

s32 carry_heavy_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;
    u32 delay;
    void (*next)(struct Actor *);

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(0x16, mt19937_next()) + 0xA;
    if (delay != 0)
    {
        ACTOR_PLAY_LOOP(self, HERO_WIND_UP, SPRITE_LUIGI);
        self->work.swing.wait = delay;
        next = carry_heavy_jump_luigi_wind_up;
    }
    else
    {
        next = carry_heavy_jump_luigi_take_off;
    }
    self->state = next;
    self->dh = jump_speed(40 << 8, 0x48);
    return 1;
}

void carry_heavy_hammer_mario_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -12;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_heavy_hammer_mario_raise(self);
}

void carry_heavy_hammer_mario_raise(struct Actor *self)
{
    u32 interrupt;

    self->state = carry_heavy_hammer_mario_raise;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, 0x2025, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = carry_heavy_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop */
        self->timer = interrupt; /* 0: counts the frames held from now on */
        self->state = carry_heavy_hammer_mario_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_heavy_hammer_mario_lower(struct Actor *self)
{
    self->state = carry_heavy_hammer_mario_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_heavy_hammer_finish;
        return;
    }
    if (self->timer <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

void carry_heavy_hammer_mario_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 0xA;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_heavy_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x31)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 8);
            }
            else
            {
                self->timer = 0x32;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_heavy_hammer_finish;
    }
    else
    {
        if (self->timer > 0x18)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

void carry_heavy_hammer_mario_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = carry_heavy_hammer_mario_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_heavy_hammer_luigi_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_heavy_hammer_luigi_raise(self);
}

void carry_heavy_hammer_luigi_raise(struct Actor *self)
{
    u32 interrupt;

    self->state = carry_heavy_hammer_luigi_raise;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 3)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 6)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 9)
        sprite_set_action(self, 0, 0x2054, 3);
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 3;
            self->state = carry_heavy_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        ACTOR_PLAY_LOOP(self, 1, 0);
        self->timer = interrupt; /* 0 */
        self->state = carry_heavy_hammer_luigi_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_heavy_hammer_luigi_lower(struct Actor *self)
{
    self->state = carry_heavy_hammer_luigi_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 12);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_heavy_hammer_finish;
        return;
    }
    if (self->timer <= 8)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (self->timer <= 17)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (self->timer <= 26)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

void carry_heavy_hammer_luigi_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 0xA;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_heavy_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x2C)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x2D;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_heavy_hammer_finish;
    }
    else
    {
        if (self->timer > 0x1D)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

void carry_heavy_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2054, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2054, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2054, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, 0x2054, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, 0x2054, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        ACTOR_PLAY_LOOP(self, 3, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = carry_heavy_hammer_luigi_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_heavy_hammer_luigi_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->timer++ > 0x17)
    {
        dodge_hammer_end(self);
    }
}

void carry_heavy_hammer_luigi_swing_start(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        struct Actor *child;

        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = carry_heavy_hammer_luigi_swing;
    }
}

void carry_heavy_hammer_mario_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->timer++ > 0x13)
    {
        dodge_hammer_end(self);
    }
}

void carry_heavy_hammer_mario_swing_start(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        struct Actor *child;

        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = carry_heavy_hammer_mario_swing;
    }
}

void carry_heavy_hammer_finish(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        dodge_hammer_end(self);
    }
}

s32 carry_heavy_hammer_start(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = carry_heavy_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

void carry_heavy_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_heavy_jump_luigi_rise;
}

void carry_heavy_jump_luigi_wind_up(struct Actor *self)
{
    s32 timer;

    timer = self->work.swing.wait - 1;
    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_heavy_jump_luigi_take_off(self);
    }
}

void carry_heavy_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_heavy_jump_mario_rise;
}

void carry_heavy_jump_mario_wind_up(struct Actor *self)
{
    s32 remaining;

    remaining = self->work.swing.wait - 1;
    self->work.swing.wait = remaining;
    if (remaining <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_heavy_jump_mario_take_off(self);
    }
}

s32 carry_heavy_jump_start(struct Actor *self)
{
    s32 slot;

    slot = self->part->id;
    if (slot == -1)
    {
        carry_heavy_jump_mario_start(self);
    }
    else if (slot == -2)
    {
        carry_heavy_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_heavy_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        carry_heavy_hammer_mario_start(self);
    }
    else
    {
        carry_heavy_hammer_luigi_start(self);
    }
}

void carry_heavy_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_heavy_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_heavy_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_heavy_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_heavy_jump_luigi_fall(struct Actor *self)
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
        self->state = carry_heavy_jump_luigi_land;
    }
}

void carry_heavy_jump_mario_fall(struct Actor *self)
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
        self->state = carry_heavy_jump_mario_land;
    }
}

void carry_heavy_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_heavy_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

void carry_light_hammer_mario_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -12;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_light_hammer_mario_raise(self);
}

void carry_light_hammer_mario_raise(struct Actor *self)
{
    u32 interrupt;

    self->state = carry_light_hammer_mario_raise;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 2);
    if (self->timer == 6)
        sprite_set_action(self, 0, ANIM_CHARGE_WINDUP, 3);
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 2;
            self->state = carry_light_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop */
        self->timer = interrupt; /* 0: counts the frames held from now on */
        self->state = carry_light_hammer_mario_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_light_hammer_mario_lower(struct Actor *self)
{
    self->state = carry_light_hammer_mario_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_light_hammer_finish;
        return;
    }
    if (self->timer <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

void carry_light_hammer_mario_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_light_hammer_mario_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 49)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 8);
            }
            else
            {
                self->timer = 50;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_light_hammer_finish;
    }
    else
    {
        if (self->timer > 24)
            self->sprite->flags.bits.hold = 0;
        self->timer++;
    }
}

void carry_light_hammer_mario_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin -= 0xC00;
    if (self->timer == 2)
        sprite_set_action(self, 2, 0x2025, 1);
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2025, 2);
    if (self->timer == 4)
        sprite_set_action(self, 2, 0x2025, 3);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2025, 4);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2025, 5);
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->sprite->flags.bits.mode = ANIM_LOOP;
        self->timer = 0;
        self->state = carry_light_hammer_mario_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_light_hammer_luigi_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, self->baseX / 256, self->baseY / 256, self->baseZ / 256, 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xF4;
    child->boxMaxY = 4;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    carry_light_hammer_luigi_raise(self);
}

void carry_light_hammer_luigi_raise(struct Actor *self)
{
    u32 action;

    self->state = carry_light_hammer_luigi_raise;
    action = self->mode.byte & MODE_HOLD;
    if (action != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
    {
        sprite_set_action(self, 0, 0x2054, 0);
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 0, 0x2054, 1);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 0, 0x2054, 2);
    }
    if (self->timer == 9)
    {
        sprite_set_action(self, 0, 0x2054, 3);
    }
    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            /* let go early: rewind the charge */
            self->timer *= 3;
            self->state = carry_light_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        /* fully charged */
        ACTOR_PLAY_LOOP(self, 1, 0);
        self->timer = action;
        self->state = carry_light_hammer_luigi_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void carry_light_hammer_luigi_lower(struct Actor *self)
{
    self->state = carry_light_hammer_luigi_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = carry_light_hammer_finish;
        return;
    }
    if (self->timer <= 8)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2054, 0);
        }
    }
    else if (self->timer <= 17)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2054, 1);
        }
    }
    else if (self->timer <= 26)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2054, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

void carry_light_hammer_luigi_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = rand_below(5, mt19937_next()) + 10;
        ACTOR_PLAY_LOOP(self, 6, 0);
        self->state = carry_light_hammer_luigi_swing_start;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x2C)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 0xC);
            }
            else
            {
                self->timer = 0x2D;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_ONCE(self, 5, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = carry_light_hammer_finish;
    }
    else
    {
        if (self->timer > 0x1D)
        {
            self->sprite->flags.bits.hold = 0;
        }
        self->timer++;
    }
}

void carry_light_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    u32 tableIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    tableIdx = DIV(child->work.swing.angle, 360);
    child->posX = self->baseX + (gCosineTable[tableIdx & 0xFF] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx & 0xFF] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin -= 0x998;
    if (self->timer == 3)
        sprite_set_action(self, 2, 0x2054, 1);
    if (self->timer == 5)
        sprite_set_action(self, 2, 0x2054, 2);
    if (self->timer == 6)
        sprite_set_action(self, 2, 0x2054, 3);
    if (self->timer == 7)
        sprite_set_action(self, 2, 0x2054, 4);
    if (self->timer == 8)
        sprite_set_action(self, 2, 0x2054, 5);
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        ACTOR_PLAY_LOOP(self, 3, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = carry_light_hammer_luigi_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void carry_light_hammer_luigi_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->timer++ > 0x17)
    {
        dodge_hammer_end(self);
    }
}

void carry_light_hammer_luigi_swing_start(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = carry_light_hammer_luigi_swing;
    }
}

void carry_light_hammer_mario_swing_end(struct Actor *self)
{
    struct ActorPart *data;

    data = self->part;
    if (data != NULL)
    {
        data->battleFlags.bits.locked = 0;
    }
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->timer++ > 0x13)
    {
        dodge_hammer_end(self);
    }
}

void carry_light_hammer_mario_swing_start(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->work.swing.wait > 0)
    {
        self->work.swing.wait--;
    }
    else
    {
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = carry_light_hammer_mario_swing;
    }
}

void carry_light_hammer_finish(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
    }
    else if (self->sprite->flags.bits.animDone)
    {
        dodge_hammer_end(self);
    }
}

u32 carry_light_hammer_start(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = carry_light_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

u32 carry_light_jump_start(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
    {
        carry_light_jump_mario_start(self);
    }
    else if (slot == -2)
    {
        carry_light_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
    return 1;
}

void carry_light_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        carry_light_hammer_mario_start(self);
    }
    else
    {
        carry_light_hammer_luigi_start(self);
    }
}

u32 carry_light_jump_luigi_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(5, mt19937_next()) + 10;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_light_jump_luigi_wind_up;
    }
    else
    {
        self->state = carry_light_jump_luigi_take_off;
    }
    return 1;
}

u32 carry_light_jump_mario_start(struct Actor *self)
{
    s32 delay;
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    delay = rand_below(6, mt19937_next()) + 2;
    if (delay != 0)
    {
        sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
        self->sprite->flags.bits.mode = ANIM_LOOP; /* loop the wait animation */
        self->work.swing.wait = delay;
        self->state = carry_light_jump_mario_wind_up;
    }
    else
    {
        self->state = carry_light_jump_mario_take_off;
    }
    return 1;
}

void carry_light_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x48);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = carry_light_jump_luigi_rise;
}

void carry_light_jump_luigi_wind_up(struct Actor *self)
{
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_light_jump_luigi_take_off(self);
    }
}

void carry_light_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x58);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = carry_light_jump_mario_rise;
}

void carry_light_jump_mario_wind_up(struct Actor *self)
{
    /* Counts down the crouch timer; when it runs out, sets the pose speed to 0x10 and starts the jump. */
    if (--self->work.swing.wait <= 0)
    {
        self->sprite->animSpeed = 0x10;
        carry_light_jump_mario_take_off(self);
    }
}

void carry_light_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_light_jump_luigi_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_light_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = carry_light_jump_mario_fall;
        if (dodge_jump_try_float(self) == 0)
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void carry_light_jump_luigi_fall(struct Actor *self)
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
        self->state = carry_light_jump_luigi_land;
    }
}

void carry_light_jump_mario_fall(struct Actor *self)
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
        self->state = carry_light_jump_mario_land;
    }
}

void carry_light_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void carry_light_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
