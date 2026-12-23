/* How the bros get out of the way of the enemies' attacks (World.dodge): dodge_* by a jump or with the hammer,
 * which strikes back at what it hits; heavy_* and light_* are the same with STATUS_HEAVY and STATUS_LIGHT,
 * where gravity and the weight of the hammer are different. The forms for a bro that carries the other one are
 * in bros_charge.c, those against the shell of a Troopea in bros_jump_arc.c and bros_random_pause.c. All have
 * the same steps: a jump has start, wind_up, take_off, rise, fall and land, the hammer start, raise, hold,
 * swing and swing_end, or lower and finish when the button was let go too early. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "struct/actor_touch_flags.h"
#include "struct/actor_part.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/bros_charge.h"
#include "hero/bros_jump_arc.h"
#include "hero/bros_orbit.h"
#include "hero/bros_random_pause.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "struct/bros_attack.h"
#include "hero/dodge_moves.h"
#include "hero/hero_moves.h"

static inline void bro_reset_picture(struct Actor *self)
{
    self->sprite->oam.bits.flipX = 0;
    self->sprite->flags.bits.hold = 0;
    self->sprite->animSpeed = 0x10;
    sprite_set_action(self, HERO_STAND, -1, 0);
}

/* The hammer is gone and the bro stands again. */
static inline void hammer_put_away(struct Actor *self)
{
    if (self->mode.bits.side == SIDE_HERO)
    {
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 0;
        if (self->child != NULL)
        {
            actor_release(self->child);
            self->child = NULL;
        }
        bro_reset_picture(self);
        self->state = NULL;
    }
}

/* The bro gets out of the way of an attack with a jump, by its button: how high and how quick depends on its
 * state. Returns 1. */
s32 hero_dodge_by_jump(struct Actor *self)
{
    if (gWorld->brosFlags.bits.carrying)
    {
        if (gWorld->brosFlags.bits.showButtons)
        {
            if ((self->part->status & STATUS_HEAVY) != 0)
                return carry_shell_heavy_start(self);
            if ((self->part->status & STATUS_LIGHT) != 0)
                return carry_shell_light_start(self);
            return carry_shell_jump_start(self);
        }
        if ((self->part->status & STATUS_HEAVY) != 0)
            return carry_heavy_jump_start(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return carry_light_jump_start(self);
        return carry_jump_start(self);
    }
    if (gWorld->brosFlags.bits.showButtons)
    {
        if ((self->part->status & STATUS_HEAVY) != 0)
            return shell_heavy_start(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return shell_light_start(self);
        return shell_jump_start(self);
    }
    if ((self->part->status & STATUS_HEAVY) != 0)
        return heavy_jump_start(self);
    if ((self->part->status & STATUS_LIGHT) != 0)
        return light_jump_start(self);
    DODGE_JUMP_BY(self, dodge_jump_mario_start, dodge_jump_luigi_start);
    return 1;
}

/* With the gear for it the bro floats at the top of its jump as long as its button is held, 12 frames at most. */
u8 dodge_jump_try_float(struct Actor *self)
{
    if (self->part->gearEffect[2] != GEAR_EFFECT_FLOAT_JUMP)
        return 0;
    if (self->part->id == PART_ID_MARIO)
    {
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
            return 0;
        sprite_set_action(self, 0xF, -1, 0);
    }
    else
    {
        if ((gSys.keys[1].held & B_BUTTON) == 0)
            return 0;
        sprite_set_action(self, 0xF, -1, 0);
    }
    self->timer = 12;
    gWorld->savedState[~self->part->id] = self->state;
    self->state = dodge_jump_float;
    return 1;
}

void dodge_jump_float(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
        if (self->part->id == PART_ID_MARIO ? gSys.keys[1].held & A_BUTTON : gSys.keys[1].held & B_BUTTON)
            return;
    }
    ACTOR_PLAY_ONCE(self, HERO_FALL, -1);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = gWorld->savedState[~self->part->id];
    gWorld->savedState[~self->part->id] = NULL;
}

/* The bro raises its hammer against an attack. Returns 1. */
s32 hero_dodge_by_hammer(struct Actor *self)
{
    if (gWorld->brosFlags.bits.carrying)
    {
        if ((self->part->status & STATUS_HEAVY) != 0)
            return carry_heavy_hammer_start(self);
        if ((self->part->status & STATUS_LIGHT) != 0)
            return carry_light_hammer_start(self);
        return carry_hammer_start(self);
    }
    if ((self->part->status & STATUS_HEAVY) != 0)
        return heavy_hammer_start(self);
    if ((self->part->status & STATUS_LIGHT) != 0)
        return light_hammer_start(self);
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = dodge_hammer_take;
    self->onEnd = dodge_hammer_end;
    return 1;
}

/* Ends the action when the bro was hit meanwhile. */
s32 dodge_hammer_interrupted(struct Actor *self)
{
    if (self->mode.bits.hold == 0)
        return 0;
    hammer_put_away(self);
    return 1;
}

void dodge_hammer_finish(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) == 0 && self->sprite->flags.bits.animDone)
        hammer_put_away(self);
}

/* The child is the head of the hammer: it only hits something during the swing. */
void dodge_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, dodge_hammer_mario_raise);
}

void dodge_hammer_mario_raise(struct Actor *self)
{
    self->state = dodge_hammer_mario_raise;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 2);
    if (self->timer == 2 * 4 - 1)
        battle_raise_events(BATTLE_EVENT_CUE);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY_LOOP, 2, 2, dodge_hammer_mario_lower, dodge_hammer_mario_hold);
}

/* The button was let go too early: the hammer goes down again without a swing. */
void dodge_hammer_mario_lower(struct Actor *self)
{
    self->state = dodge_hammer_mario_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_LOWER(self, ACTOR_PLAY_ONCE, SPRITE_MARIO_DODGE_HAMMER, 2, 2, 8, dodge_hammer_finish);
}

/* HAMMER_TIRE of the plain dodge, which also tells the battle script when the hammer falls out of the bro's hands */
#define DODGE_HAMMER_TIRE(bro, dropTime, sagTime, speed)             \
    {                                                                \
        if (bro->timer > (dropTime) - 1)                             \
        {                                                            \
            if (bro->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP) \
            {                                                        \
                if (gWorld->busyKinds == 1)                          \
                {                                                    \
                    ACTOR_PLAY_ONCE(bro, HAMMER_POSE_DOWN, 0);       \
                    bro->sprite->animSpeed = DIV(0xC0, speed);       \
                    bro->sprite->flags.bits.hold = 0;                \
                    bro->state = dodge_hammer_finish;                \
                }                                                    \
                else                                                 \
                {                                                    \
                    bro->timer = dropTime;                           \
                }                                                    \
            }                                                        \
            else                                                     \
            {                                                        \
                ACTOR_PLAY_ONCE(bro, HAMMER_POSE_DROP, 0);           \
                bro->sprite->flags.bits.hold = 0;                    \
                bro->state = dodge_hammer_finish;                    \
                battle_raise_events(BATTLE_EVENT_CUE);               \
            }                                                        \
            return;                                                  \
        }                                                            \
        if (bro->timer > (sagTime) - 1)                              \
            bro->sprite->flags.bits.hold = 0;                        \
        bro->timer++;                                                \
    }

/* Swings as soon as the button is let go. After 50 frames the hammer gets too heavy and drops, unless the bro
 * wears the gear for a firm grip. */
void dodge_hammer_mario_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, MARIO_SWING_SPEED, dodge_hammer_mario_swing);
        self->timer = 0;
        return;
    }
    DODGE_HAMMER_TIRE(self, 50, 25, 8);
}

/* The head of the hammer runs on a circle around the bro, ever faster. */
void dodge_hammer_mario_swing(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_SWING_MARIO(self, HAMMER_REST_LOOP, dodge_hammer_mario_swing_end);
}

void dodge_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 23)
        hammer_put_away(self);
}

void dodge_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -12, 4, dodge_hammer_luigi_raise);
}

void dodge_hammer_luigi_raise(struct Actor *self)
{
    self->state = dodge_hammer_luigi_raise;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 3);
    if (self->timer == 3 * 4 - 1)
        battle_raise_events(BATTLE_EVENT_CUE);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY_LOOP, 3, 3, dodge_hammer_luigi_lower, dodge_hammer_luigi_hold);
}

void dodge_hammer_luigi_lower(struct Actor *self)
{
    self->state = dodge_hammer_luigi_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_LOWER(self, ACTOR_PLAY_ONCE, SPRITE_LUIGI_DODGE_HAMMER, 3, 3, 12, dodge_hammer_finish);
}

void dodge_hammer_luigi_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, LUIGI_SWING_SPEED, dodge_hammer_luigi_swing);
        self->timer = 0;
        return;
    }
    DODGE_HAMMER_TIRE(self, 45, 30, 12);
}

void dodge_hammer_luigi_swing(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    HAMMER_SWING_LUIGI(self, HAMMER_REST_LOOP, dodge_hammer_luigi_swing_end);
}

void dodge_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 27)
        hammer_put_away(self);
}

/* Not used: a jump that falls slower while the button is held */
void float_jump_mario_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, 0x7A);
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = float_jump_mario_fall;
}

void float_jump_mario_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, A_BUTTON, 0x7A);
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_MARIO);
    self->state = float_jump_mario_land;
}

void float_jump_luigi_rise(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, 0x7A);
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = float_jump_luigi_fall;
}

void float_jump_luigi_fall(struct Actor *self)
{
    FLOAT_JUMP_MOVE(self, B_BUTTON, 0x7A);
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
    self->state = float_jump_luigi_land;
}

void float_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void float_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

void dodge_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        dodge_hammer_mario_start(self);
    else
        dodge_hammer_luigi_start(self);
}

void dodge_hammer_end(struct Actor *self)
{
    if (self->mode.bits.side == SIDE_HERO)
    {
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 0;
        if (self->child != NULL)
        {
            actor_release(self->child);
            self->child = NULL;
        }
        self->sprite->oam.bits.flipX = 0;
        self->sprite->flags.bits.hold = 0;
        self->sprite->animSpeed = 0x10;
        sprite_set_action(self, HERO_STAND, -1, 0);
        self->state = NULL;
    }
}

s32 dodge_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    self->state = dodge_jump_luigi_take_off;
    return 1;
}

s32 dodge_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    self->state = dodge_jump_mario_take_off;
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

void dodge_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 0x48, SPRITE_LUIGI, dodge_jump_luigi_rise);
}

void dodge_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF(self, 0x58, SPRITE_MARIO, dodge_jump_mario_rise);
}

void dodge_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, dodge_jump_luigi_fall);
}

void dodge_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, dodge_jump_mario_fall);
}

void dodge_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_LUIGI, dodge_jump_luigi_land);
}

void dodge_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY_ONCE, SPRITE_MARIO, dodge_jump_mario_land);
}

void dodge_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void dodge_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

void heavy_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -3, 3, heavy_hammer_mario_raise);
}

void heavy_hammer_mario_raise(struct Actor *self)
{
    self->state = heavy_hammer_mario_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 5);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY, 5, 4, heavy_hammer_mario_lower, heavy_hammer_mario_hold);
}

void heavy_hammer_mario_lower(struct Actor *self)
{
    self->state = heavy_hammer_mario_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, ACTOR_PLAY, SPRITE_MARIO_DODGE_HAMMER, 5, 4, 8, heavy_hammer_finish);
}

void heavy_hammer_mario_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, MARIO_SWING_SPEED, heavy_hammer_mario_swing);
        self->timer = 0;
        return;
    }
    HAMMER_TIRE(self, ACTOR_PLAY, 24, 12, 8, heavy_hammer_finish);
}

void heavy_hammer_mario_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_MARIO(self, HAMMER_REST, heavy_hammer_mario_swing_end);
}

void heavy_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -3, 3, heavy_hammer_luigi_raise);
}

void heavy_hammer_luigi_raise(struct Actor *self)
{
    self->state = heavy_hammer_luigi_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 8);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY, 8, 6, heavy_hammer_luigi_lower, heavy_hammer_luigi_hold);
}

void heavy_hammer_luigi_lower(struct Actor *self)
{
    self->state = heavy_hammer_luigi_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, ACTOR_PLAY, SPRITE_LUIGI_DODGE_HAMMER, 8, 6, 12, heavy_hammer_finish);
}

void heavy_hammer_luigi_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, LUIGI_SWING_SPEED, heavy_hammer_luigi_swing);
        self->timer = 0;
        return;
    }
    HAMMER_TIRE(self, ACTOR_PLAY, 22, 15, 12, heavy_hammer_finish);
}

void heavy_hammer_luigi_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_LUIGI(self, HAMMER_REST, heavy_hammer_luigi_swing_end);
}

void heavy_hammer_luigi_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 24);
}

void heavy_hammer_mario_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 20);
}

void heavy_hammer_finish(struct Actor *self)
{
    if (self->mode.bits.hold)
        dodge_hammer_end(self);
    else if (self->sprite->flags.bits.animDone)
        dodge_hammer_end(self);
}

s32 heavy_hammer_start(struct Actor *self)
{
    DODGE_HAMMER_SETUP(self, heavy_hammer_take);
    return 1;
}

s32 heavy_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, heavy_jump_mario_start, heavy_jump_luigi_start);
    return 1;
}

void heavy_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        heavy_hammer_mario_start(self);
    else
        heavy_hammer_luigi_start(self);
}

s32 heavy_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_WIND_UP_FOR(self, SPRITE_LUIGI, 0x30, 2, heavy_jump_luigi_wind_up);
    return 1;
}

s32 heavy_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_WIND_UP_FOR(self, SPRITE_MARIO, 0x30, 2, heavy_jump_mario_wind_up);
    return 1;
}

void heavy_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, heavy_jump_luigi_take_off);
}

void heavy_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, heavy_jump_mario_take_off);
}

void heavy_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 0x90, SPRITE_LUIGI, heavy_jump_luigi_rise);
}

void heavy_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 0xB0, SPRITE_MARIO, heavy_jump_mario_rise);
}

void heavy_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, heavy_jump_luigi_fall);
}

void heavy_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, heavy_jump_mario_fall);
}

void heavy_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_LUIGI, heavy_jump_luigi_land);
}

void heavy_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_MARIO, heavy_jump_mario_land);
}

void heavy_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void heavy_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}

void light_hammer_mario_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -3, 3, light_hammer_mario_raise);
}

void light_hammer_mario_raise(struct Actor *self)
{
    self->state = light_hammer_mario_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_MARIO_DODGE_HAMMER, 1);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY, 1, 1, light_hammer_mario_lower, light_hammer_mario_hold);
}

void light_hammer_mario_lower(struct Actor *self)
{
    self->state = light_hammer_mario_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, ACTOR_PLAY, SPRITE_MARIO_DODGE_HAMMER, 1, 1, 4, light_hammer_finish);
}

void light_hammer_mario_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, MARIO_SWING_SPEED, light_hammer_mario_swing);
        self->timer = 0;
        return;
    }
    HAMMER_TIRE(self, ACTOR_PLAY, 100, 50, 4, light_hammer_finish);
}

void light_hammer_mario_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_MARIO(self, HAMMER_REST, light_hammer_mario_swing_end);
}

void light_hammer_luigi_start(struct Actor *self)
{
    HAMMER_TAKE(self, &gMarioSoloAttacks[1], -3, 3, light_hammer_luigi_raise);
}

void light_hammer_luigi_raise(struct Actor *self)
{
    self->state = light_hammer_luigi_raise;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_RAISE_PICTURES(self, SPRITE_LUIGI_DODGE_HAMMER, 2);
    HAMMER_RAISE_STEP(self, ACTOR_PLAY, 2, 1, light_hammer_luigi_lower, light_hammer_luigi_hold);
}

void light_hammer_luigi_lower(struct Actor *self)
{
    self->state = light_hammer_luigi_lower;
    HAMMER_STOP_IF_HIT(self);
    HAMMER_LOWER(self, ACTOR_PLAY, SPRITE_LUIGI_DODGE_HAMMER, 2, 1, 6, light_hammer_finish);
}

void light_hammer_luigi_hold(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        HAMMER_START_SWING(self, LUIGI_SWING_SPEED, light_hammer_luigi_swing);
        self->timer = 0;
        return;
    }
    HAMMER_TIRE(self, ACTOR_PLAY, 90, 60, 6, light_hammer_finish);
}

void light_hammer_luigi_swing(struct Actor *self)
{
    HAMMER_STOP_IF_HIT(self);
    HAMMER_SWING_LUIGI(self, HAMMER_REST, light_hammer_luigi_swing_end);
}

void light_hammer_luigi_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 24);
}

void light_hammer_mario_swing_end(struct Actor *self)
{
    HAMMER_AFTER_SWING(self, 20);
}

void light_hammer_finish(struct Actor *self)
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

s32 light_hammer_start(struct Actor *self)
{
    DODGE_HAMMER_SETUP(self, light_hammer_take);
    return 1;
}

s32 light_jump_start(struct Actor *self)
{
    DODGE_JUMP_BY(self, light_jump_mario_start, light_jump_luigi_start);
    return 1;
}

void light_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        light_hammer_mario_start(self);
    }
    else
    {
        light_hammer_luigi_start(self);
    }
}

s32 light_jump_luigi_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gLuigiSoloAttacks, PARTY_LUIGI);
    DODGE_WIND_UP_FOR(self, SPRITE_LUIGI, 0x10, 6, light_jump_luigi_wind_up);
    return 1;
}

s32 light_jump_mario_start(struct Actor *self)
{
    DODGE_JUMP_SETUP(self, gMarioSoloAttacks, PARTY_MARIO);
    DODGE_WIND_UP_FOR(self, SPRITE_MARIO, 0x30, 2, light_jump_mario_wind_up);
    return 1;
}

void light_jump_luigi_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, light_jump_luigi_take_off);
}

void light_jump_mario_wind_up(struct Actor *self)
{
    DODGE_WIND_UP(self, light_jump_mario_take_off);
}

void light_jump_luigi_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 40, 0x25, SPRITE_LUIGI, light_jump_luigi_rise);
}

void light_jump_mario_take_off(struct Actor *self)
{
    DODGE_TAKE_OFF_TO(self, 36, 0x2C, SPRITE_MARIO, light_jump_mario_rise);
}

void light_jump_luigi_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_LUIGI, light_jump_luigi_fall);
}

void light_jump_mario_rise(struct Actor *self)
{
    DODGE_RISE(self, SPRITE_MARIO, light_jump_mario_fall);
}

void light_jump_luigi_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_LUIGI, light_jump_luigi_land);
}

void light_jump_mario_fall(struct Actor *self)
{
    DODGE_FALL(self, ACTOR_PLAY, SPRITE_MARIO, light_jump_mario_land);
}

void light_jump_luigi_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_LUIGI);
}

void light_jump_mario_land(struct Actor *self)
{
    DODGE_LAND(self, SPRITE_MARIO);
}
