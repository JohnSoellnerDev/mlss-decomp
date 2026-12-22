/* How the bros get out of the way of the enemies' attacks (World.dodge): dodge_* by a jump or with the hammer,
 * which strikes back at what it hits; heavy_* and light_* are the same with STATUS_HEAVY and STATUS_LIGHT,
 * where gravity and the weight of the hammer are different. The forms for a bro that carries the other one are
 * in bros_charge.c, those against the shell of a Troopea in bros_jump_arc.c and bros_random_pause.c. All have
 * the same steps: a jump has start, wind_up, take_off, rise, fall and land, the hammer start, raise, hold,
 * swing and swing_end, or lower and finish when the button was let go too early. */

#include "global.h"
#include "struct/party.h"
#include "struct/actor.h"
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
#include "globals.h"
#include "hero/hero_moves.h"

typedef s32 (*MathFunc)(s32, s32);

/* Data.slot of the two heroes: the bitwise NOT of their gParty index */

// Shared epilogue of an action: unlock the data slot, drop the child, reset the pose and
// return to action 0. Inlined into its callers (the argument order of the call differs from
// a plain call).
static inline void actor_end_action(struct Actor *self)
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
        sprite_set_action(self, 0, -1, 0);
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
    if (self->part->id == PART_ID_MARIO)
        dodge_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        dodge_jump_luigi_start(self);
    self->handler68 = actor_end_attack;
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
    self->timer = 0xC;
    gWorld->savedState[~self->part->id] = self->state;
    self->state = dodge_jump_float;
    return 1;
}

void dodge_jump_float(struct Actor *self)
{
    s32 button;
    u16 held;

    if (self->timer > 0)
    {
        self->timer--;
        if (self->part->id == PART_ID_MARIO)
        {
            held = gSys.keys[1].held;
            button = A_BUTTON;
        }
        else
        {
            held = gSys.keys[1].held;
            button = B_BUTTON;
        }
        if ((button & held) != 0)
            return;
    }
    ACTOR_PLAY_ONCE(self, 6, -1);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = gWorld->savedState[~self->part->id];
    gWorld->savedState[~self->part->id] = NULL;
}

/* The bro raises its hammer against an attack. Returns 1. */
s32 hero_dodge_by_hammer(struct Actor *self)
{
    u32 *dest;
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
    dest = &self->part->damageScale;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = dodge_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

/* Ends the action when the bro was hit meanwhile. */
s32 dodge_hammer_interrupted(struct Actor *self)
{
    if (self->mode.bits.hold == 0)
        return 0;
    actor_end_action(self);
    return 1;
}

void dodge_hammer_finish(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) == 0 && self->sprite->flags.bits.animDone)
        actor_end_action(self);
}

/* The child is the head of the hammer: it only hits something during the swing. */
void dodge_hammer_mario_start(struct Actor *self)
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
    dodge_hammer_mario_raise(self);
}

void dodge_hammer_mario_raise(struct Actor *self)
{
    self->state = dodge_hammer_mario_raise;
    if (dodge_hammer_interrupted(self) == 0)
    {
        if (self->timer == 0)
            sprite_set_action(self, 0, 0x2025, 0);
        if (self->timer == 2)
            sprite_set_action(self, 0, 0x2025, 1);
        if (self->timer == 4)
            sprite_set_action(self, 0, 0x2025, 2);
        if (self->timer == 6)
            sprite_set_action(self, 0, 0x2025, 3);
        if (self->timer == 7)
            set_cur_flags_both(0x40000000);
        if (self->timer != 8)
        {
            if ((gSys.keys[1].held & self->work.swing.button) == 0)
            {
                /* let go too early */
                self->timer *= 2;
                self->state = dodge_hammer_mario_lower;
                return;
            }
        }
        else
        {
            ACTOR_PLAY_LOOP(self, 1, 0);
            self->timer = 0;
            self->state = dodge_hammer_mario_hold;
        }
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

/* The button was let go too early: the hammer goes down again without a swing. */
void dodge_hammer_mario_lower(struct Actor *self)
{
    s32 charge;

    self->state = dodge_hammer_mario_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    charge = self->timer;
    if (charge < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = dodge_hammer_finish;
        return;
    }
    /* pose->count: the frame the wind-up got to */
    if (charge <= 3)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (charge <= 7)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (charge <= 11)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

/* Swings as soon as the button is let go. After 50 frames the hammer gets too heavy and drops, unless the bro
 * wears the gear for a firm grip. */
void dodge_hammer_mario_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = dodge_hammer_mario_swing;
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
                self->sprite->flags.bits.hold = 0;
                self->state = dodge_hammer_finish;
                return;
            }
            self->timer = 50;
            return;
        }
        ACTOR_PLAY_ONCE(self, 5, 0);
        self->sprite->flags.bits.hold = 0;
        self->state = dodge_hammer_finish;
        set_cur_flags_both(0x40000000);
        return;
    }
    if (self->timer > 24)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

/* The head of the hammer runs on a circle around the bro, ever faster. */
void dodge_hammer_mario_swing(struct Actor *self)
{
    struct Actor *child;
    s32 *angle;
    s32 *speed;
    const s16 *cosTable;
    s32 wrapped;
    s32 tableIdx;
    s32 centerH;

    if (dodge_hammer_interrupted(self) != 0)
        return;
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    angle = &child->work.swing.angle;
    speed = &child->work.swing.spin;
    *angle += *speed;
    wrapped = DIV(*angle, 360);
    cosTable = gCosineTable;
    tableIdx = wrapped & 0xFF;
    child->posX = self->baseX + (*(cosTable + tableIdx) / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (*(&gSineTable[tableIdx]) / 64) * 22;
    *speed = self->sprite->oam.bits.flipX ? *speed + 0xC00 : *speed - 0xC00;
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
        child->mode.bits.side = SIDE_OUT; // release the child
        ACTOR_PLAY_LOOP(self, 3, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = dodge_hammer_mario_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void dodge_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 23)
        actor_end_action(self);
}

void dodge_hammer_luigi_start(struct Actor *self)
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
    dodge_hammer_luigi_raise(self);
}

void dodge_hammer_luigi_raise(struct Actor *self)
{
    self->state = dodge_hammer_luigi_raise;
    if (dodge_hammer_interrupted(self) == 0)
    {
        if (self->timer == 0)
            sprite_set_action(self, 0, 0x2054, 0);
        if (self->timer == 3)
            sprite_set_action(self, 0, 0x2054, 1);
        if (self->timer == 6)
            sprite_set_action(self, 0, 0x2054, 2);
        if (self->timer == 9)
            sprite_set_action(self, 0, 0x2054, 3);
        if (self->timer == 11)
            set_cur_flags_both(0x40000000);
        if (self->timer != 12)
        {
            if ((gSys.keys[1].held & self->work.swing.button) == 0)
            {
                /* let go early: wind back down */
                self->timer *= 3;
                self->state = dodge_hammer_luigi_lower;
                return;
            }
        }
        else
        {
            /* fully wound up */
            ACTOR_PLAY_LOOP(self, 1, 0);
            self->timer = 0;
            self->state = dodge_hammer_luigi_hold;
        }
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void dodge_hammer_luigi_lower(struct Actor *self)
{
    s32 windup;

    self->state = dodge_hammer_luigi_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;
    windup = self->timer;
    if (windup < 0)
    {
        ACTOR_PLAY_ONCE(self, 4, 0);
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = dodge_hammer_finish;
        return;
    }
    if (windup <= 8)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (windup <= 17)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (windup <= 26)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 3;
}

static inline void clear_switches(struct Actor *self)
{
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
}

void dodge_hammer_luigi_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = dodge_hammer_luigi_swing;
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
                self->sprite->flags.bits.hold = 0;
                self->state = dodge_hammer_finish;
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
            self->sprite->flags.bits.hold = 0;
            self->state = dodge_hammer_finish;
            set_cur_flags_both(0x40000000);
        }
        return;
    }
    if (self->timer > 0x1D)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

void dodge_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (dodge_hammer_interrupted(self) != 0)
        return;
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angle = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin += -0x998;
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
        self->state = dodge_hammer_luigi_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
    self->timer++;
}

static inline void finish_pose_and_action(struct Actor *self)
{
    self->sprite->oam.bits.flipX = 0;
    self->sprite->flags.bits.hold = 0;
    self->sprite->animSpeed = 0x10;
    sprite_set_action(self, 0, -1, 0);
}

void dodge_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (dodge_hammer_interrupted(self) == 0)
    {
        if (self->timer++ > 0x1B)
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
                finish_pose_and_action(self);
                self->state = NULL;
            }
        }
    }
}

/* Not used: a jump that falls slower while the button is held */
void float_jump_mario_rise(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = float_jump_mario_fall;
}

void float_jump_mario_fall(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & A_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_MARIO);
    self->state = float_jump_mario_land;
}

void float_jump_luigi_rise(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->dh > 0)
        return;
    ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
    self->touchFlags.bits.contact = CONTACT_JUMP;
    self->state = float_jump_luigi_fall;
}

void float_jump_luigi_fall(struct Actor *self)
{
    u16 *rise;
    s32 *vspeed;
    s32 next;

    rise = &self->dh;
    vspeed = &self->dhStep;
    self->dh = *rise + *vspeed;
    self->posZ = self->baseZ + self->dh;
    if (gSys.keys[1].held & B_BUTTON)
    {
        next = *vspeed + ((-0x7A - *vspeed) * 10) / 0x100;
    }
    else
        next = -0x7A;
    *vspeed = next;
    if (self->posZ > self->part->homeZ)
        return;
    self->touchFlags.bits.contact = CONTACT_BODY;
    self->posZ = self->part->homeZ;
    ACTOR_PLAY_ONCE(self, HERO_LAND, SPRITE_LUIGI);
    self->state = float_jump_luigi_land;
}

void float_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void float_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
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
        sprite_set_action(self, 0, -1, 0);
        self->state = NULL;
    }
}

s32 dodge_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    self->state = dodge_jump_luigi_take_off;
    return 1;
}

s32 dodge_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    self->state = dodge_jump_mario_take_off;
    self->dh = jump_speed(40 << 8, 0x58);
    return 1;
}

void dodge_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x48);
    self->dhStep = -0x48;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = dodge_jump_luigi_rise;
}

void dodge_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dhStep = -0x58;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = dodge_jump_mario_rise;
}

void dodge_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh > 0)
        return;
    self->state = dodge_jump_luigi_fall;
    if (dodge_jump_try_float(self) == 0)
    {
        ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
        self->touchFlags.bits.contact = CONTACT_JUMP;
    }
}

void dodge_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh > 0)
        return;
    self->state = dodge_jump_mario_fall;
    if (dodge_jump_try_float(self) == 0)
    {
        ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
        self->touchFlags.bits.contact = CONTACT_JUMP;
    }
}

void dodge_jump_luigi_fall(struct Actor *self)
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
        self->state = dodge_jump_luigi_land;
    }
}

void dodge_jump_mario_fall(struct Actor *self)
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
        self->state = dodge_jump_mario_land;
    }
}

void dodge_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void dodge_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

void heavy_hammer_mario_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = 0xF6;
    child->boxMaxX = 8;
    child->boxMinZ = 0xF6;
    child->boxMaxZ = 0xA;
    child->boxMinY = 0xFD;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    heavy_hammer_mario_raise(self);
}

void heavy_hammer_mario_raise(struct Actor *self)
{
    s32 kind;

    self->state = heavy_hammer_mario_raise;
    kind = self->mode.byte & MODE_HOLD;
    if (kind != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 5)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 10)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 15)
        sprite_set_action(self, 0, 0x2025, 3);
    if (self->timer != 20)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 4;
            self->state = heavy_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = kind; /* 0: heavy_hammer_mario_hold counts hold frames from here */
        self->state = heavy_hammer_mario_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void heavy_hammer_mario_lower(struct Actor *self)
{
    self->state = heavy_hammer_mario_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 8);
        self->sprite->flags.bits.hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }
    if (self->timer <= 0x13)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2025, 0);
    }
    else if (self->timer <= 0x27)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2025, 1);
    }
    else if (self->timer <= 0x3B)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2025, 2);
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold */
    self->timer -= 5;
}

void heavy_hammer_mario_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = heavy_hammer_mario_swing;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x17)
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
                self->timer = 0x18;
                return;
            }
        }
        else
            sprite_set_action(self, 5, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }
    if (self->timer > 0x0B)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

void heavy_hammer_mario_swing(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angle;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angle = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angle & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 22;
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 22;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0xC00;
    else
        child->work.swing.spin += -0xC00;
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
        child->mode.bits.side = SIDE_OUT; // release the child
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = heavy_hammer_mario_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
    self->timer++;
}

void heavy_hammer_luigi_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    heavy_hammer_luigi_raise(self);
}

void heavy_hammer_luigi_raise(struct Actor *self)
{
    s32 kind;

    self->state = heavy_hammer_luigi_raise;
    kind = self->mode.byte & MODE_HOLD;
    if (kind != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 8)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 16)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 24)
        sprite_set_action(self, 0, 0x2054, 3);
    if (self->timer != 32)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->timer *= 6;
            self->state = heavy_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = kind; /* 0: heavy_hammer_luigi_hold counts hold frames from here */
        self->state = heavy_hammer_luigi_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void heavy_hammer_luigi_lower(struct Actor *self)
{
    self->state = heavy_hammer_luigi_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 0xC);
        self->sprite->flags.bits.hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }
    if (self->timer <= 0x2F)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, 0, 0x2054, 0);
    }
    else if (self->timer <= 0x5F)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, 0, 0x2054, 1);
    }
    else if (self->timer <= 0x8F)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, 0, 0x2054, 2);
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold */
    self->timer -= 8;
}

void heavy_hammer_luigi_hold(struct Actor *self)
{
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        struct Actor *child;

        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1; // PoseFlagBits.hold
        self->state = heavy_hammer_luigi_swing;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x15)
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
                self->timer = 0x16;
                return;
            }
        }
        else
            sprite_set_action(self, 5, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }
    if (self->timer > 0x0E)
        self->sprite->flags.bits.hold = 0;
    self->timer++;
}

void heavy_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    const s16 *cosTable;
    u32 tableIdx;
    s32 angleIdx;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    angleIdx = DIV(child->work.swing.angle, 360);
    cosTable = gCosineTable;
    tableIdx = angleIdx & 0xFF;
    child->posX = self->baseX + (cosTable[tableIdx] / 64) * 24;
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + (gSineTable[tableIdx] / 64) * 24;
    if (self->sprite->oam.bits.flipX)
        child->work.swing.spin += 0x998;
    else
        child->work.swing.spin += -0x998;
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
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = heavy_hammer_luigi_swing_end;
        if (self->part != NULL)
            self->part->battleFlags.bits.locked = 1;
        return;
    }
    self->sprite->flags.bits.hold = 1; /* PoseFlagBits.hold = 1 */
    self->timer++;
}

void heavy_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (self->mode.bits.hold)
        dodge_hammer_end(self);
    else if (self->timer++ > 0x17)
        dodge_hammer_end(self);
}

void heavy_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->battleFlags.bits.locked = 0;
    if (self->mode.bits.hold)
        dodge_hammer_end(self);
    else if (self->timer++ > 0x13)
        dodge_hammer_end(self);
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
    clear_switches(self);
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = heavy_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

s32 heavy_jump_start(struct Actor *self)
{
    s16 slot = self->part->id;

    if (slot == -1)
        heavy_jump_mario_start(self);
    else if (slot == -2)
        heavy_jump_luigi_start(self);
    self->handler68 = actor_end_attack;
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
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = heavy_jump_luigi_wind_up;
    return 1;
}

s32 heavy_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    clear_switches(self);
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = heavy_jump_mario_wind_up;
    return 1;
}

void heavy_jump_luigi_wind_up(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        heavy_jump_luigi_take_off(self);
    }
}

void heavy_jump_mario_wind_up(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        heavy_jump_mario_take_off(self);
    }
}

void heavy_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x90);
    self->dhStep = -0x90;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = heavy_jump_luigi_rise;
}

void heavy_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0xB0);
    self->dhStep = -0xB0;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = heavy_jump_mario_rise;
}

void heavy_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = heavy_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void heavy_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = heavy_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void heavy_jump_luigi_fall(struct Actor *self)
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
        self->state = heavy_jump_luigi_land;
    }
}

void heavy_jump_mario_fall(struct Actor *self)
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
        self->state = heavy_jump_mario_land;
    }
}

void heavy_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void heavy_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

void light_hammer_mario_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    light_hammer_mario_raise(self);
}

void light_hammer_mario_raise(struct Actor *self)
{
    s32 interrupted;

    self->state = light_hammer_mario_raise;
    interrupted = self->mode.byte & MODE_HOLD;
    if (interrupted != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2025, 0);
    if (self->timer == 1)
        sprite_set_action(self, 0, 0x2025, 1);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2025, 2);
    if (self->timer == 3)
    {
        /* unused |step|, left over in the original */
        s32 magnitude = self->timer;
        if (magnitude < 0)
            magnitude = -magnitude;
        sprite_set_action(self, 0, 0x2025, 3);
    }
    if (self->timer != 4)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->state = light_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = interrupted; /* 0; the increment below makes it 1 */
        self->state = light_hammer_mario_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void light_hammer_mario_lower(struct Actor *self)
{
    self->state = light_hammer_mario_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 4);
        self->sprite->flags.bits.hold = 0;
        self->state = light_hammer_finish;
        return;
    }
    else if (self->timer <= 0)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2025, 0);
        }
    }
    else if (self->timer <= 1)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2025, 1);
        }
    }
    else if (self->timer <= 2)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2025, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer--;
}

void light_hammer_mario_hold(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = -0x1CC;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = light_hammer_mario_swing;
        self->timer = 0;
        return;
    }
    if (self->timer > 0x63)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 4);
            }
            else
            {
                self->timer = 0x64;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = light_hammer_finish;
        return;
    }
    if (self->timer > 0x31)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

void light_hammer_mario_swing(struct Actor *self)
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
    child->posX = self->baseX + 22 * (gCosineTable[tableIdx = DIV(child->work.swing.angle, 360) & 0xFF] / 64);
    centerH = self->baseZ + 0x1600;
    child->posZ = centerH + 22 * (gSineTable[tableIdx] / 64);
    if (self->sprite->oam.bits.flipX)
    {
        child->work.swing.spin += 0xC00;
    }
    else
    {
        child->work.swing.spin += -0xC00;
    }
    if (self->timer == 2)
    {
        sprite_set_action(self, 2, 0x2025, 1);
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 2, 0x2025, 2);
    }
    if (self->timer == 4)
    {
        sprite_set_action(self, 2, 0x2025, 3);
    }
    if (self->timer == 5)
    {
        sprite_set_action(self, 2, 0x2025, 4);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 2, 0x2025, 5);
    }
    if (self->timer == 7)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = light_hammer_mario_swing_end;
        if (self->part != NULL)
        {
            self->part->battleFlags.bits.locked = 1;
        }
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void light_hammer_luigi_start(struct Actor *self)
{
    struct Actor *child;

    child = actor_spawn(self->part, 0, BASE_PX(self), 0, 1);
    self->child = child;
    child->mode.bits.side = SIDE_OUT;
    child->boxMinX = -10;
    child->boxMaxX = 8;
    child->boxMinZ = -10;
    child->boxMaxZ = 10;
    child->boxMinY = -3;
    child->boxMaxY = 3;
    child->touchFlags.bits.contact = CONTACT_HAMMER;
    child->targetX = self->baseX;
    child->targetZ = child->baseZ;
    child->attack = gMarioSoloAttacksHammer;
    child->mode.bits.noContact = 1;
    child->handler68 = actor_end_attack;
    child->flags.bits.noShadow = 1;
    self->timer = 0;
    play_sound(0x7C, -1);
    light_hammer_luigi_raise(self);
}

void light_hammer_luigi_raise(struct Actor *self)
{
    u32 interrupt;

    self->state = light_hammer_luigi_raise;
    interrupt = self->mode.byte & MODE_HOLD;
    if (interrupt != 0)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer == 0)
        sprite_set_action(self, 0, 0x2054, 0);
    if (self->timer == 2)
        sprite_set_action(self, 0, 0x2054, 1);
    if (self->timer == 4)
        sprite_set_action(self, 0, 0x2054, 2);
    if (self->timer == 6)
    {
        s32 absStep = self->timer; /* computed but unused */

        if (absStep < 0)
            absStep = -absStep;
        sprite_set_action(self, 0, 0x2054, 3);
    }
    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work.swing.button) == 0)
        {
            self->state = light_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, 1, 0, 0);
        self->timer = interrupt;
        self->state = light_hammer_luigi_hold;
    }
    self->sprite->flags.bits.hold = 1;
    self->timer++;
}

void light_hammer_luigi_lower(struct Actor *self)
{
    self->state = light_hammer_luigi_lower;
    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if (self->timer < 0)
    {
        sprite_set_action(self, 4, 0, 0);
        self->sprite->animSpeed = DIV(0xC0, 6);
        self->sprite->flags.bits.hold = 0;
        self->state = light_hammer_finish;
        return;
    }
    else if (self->timer <= 1)
    {
        if (self->sprite->frame != 0)
        {
            sprite_set_action(self, 0, 0x2054, 0);
        }
    }
    else if (self->timer <= 3)
    {
        if (self->sprite->frame > 1)
        {
            sprite_set_action(self, 0, 0x2054, 1);
        }
    }
    else if (self->timer <= 5)
    {
        if (self->sprite->frame > 2)
        {
            sprite_set_action(self, 0, 0x2054, 2);
        }
    }
    self->sprite->flags.bits.hold = 1;
    self->timer -= 2;
}

void light_hammer_luigi_hold(struct Actor *self)
{
    struct Actor *child;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    if ((gSys.keys[1].held & self->work.swing.button) == 0)
    {
        self->work.swing.wait = 1;
        child = self->child;
        child->work.swing.angle = 0xB400;
        child->work.swing.spin = 0xA00;
        sprite_set_action(self, 2, 0, 0);
        self->sprite->flags.bits.hold = 1;
        self->state = light_hammer_luigi_swing;
        self->timer = 0;
        return;
    }
    if (self->timer > 89)
    {
        if (self->part->gearEffect[2] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1)
            {
                ACTOR_PLAY_ONCE(self, 4, 0);
                self->sprite->animSpeed = DIV(0xC0, 6);
            }
            else
            {
                self->timer = 90;
                return;
            }
        }
        else
        {
            sprite_set_action(self, 5, 0, 0);
        }
        self->sprite->flags.bits.hold = 0;
        self->state = light_hammer_finish;
        return;
    }
    if (self->timer > 59)
    {
        self->sprite->flags.bits.hold = 0;
    }
    self->timer++;
}

void light_hammer_luigi_swing(struct Actor *self)
{
    struct Actor *child;
    u32 angle;
    s32 centerH;

    if (self->mode.bits.hold)
    {
        dodge_hammer_end(self);
        return;
    }
    child = self->child;
    child->mode.bits.side = SIDE_HERO;
    child->work.swing.angle += child->work.swing.spin;
    // swing.angle / 360 is the angle in 256ths of a turn.
    child->posX = self->baseX + 24 * (gCosineTable[angle = DIV(child->work.swing.angle, 0x168) & 0xFF] / 64);
    centerH = self->baseZ + 0x1A00;
    child->posZ = centerH + 24 * (gSineTable[angle] / 64);
    if (self->sprite->oam.bits.flipX)
    {
        child->work.swing.spin += 0x998;
    }
    else
    {
        child->work.swing.spin += -0x998;
    }
    if (self->timer == 3)
    {
        sprite_set_action(self, 2, 0x2054, 1);
    }
    if (self->timer == 5)
    {
        sprite_set_action(self, 2, 0x2054, 2);
    }
    if (self->timer == 6)
    {
        sprite_set_action(self, 2, 0x2054, 3);
    }
    if (self->timer == 7)
    {
        sprite_set_action(self, 2, 0x2054, 4);
    }
    if (self->timer == 8)
    {
        sprite_set_action(self, 2, 0x2054, 5);
    }
    if (self->timer == 9)
    {
        child->mode.bits.side = SIDE_OUT;
        sprite_set_action(self, 3, 0, 0);
        self->sprite->flags.bits.hold = 0;
        self->timer = 0;
        self->state = light_hammer_luigi_swing_end;
        if (self->part != NULL)
        {
            self->part->battleFlags.bits.locked = 1;
        }
    }
    else
    {
        self->sprite->flags.bits.hold = 1;
        self->timer++;
    }
}

void light_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
    {
        self->part->battleFlags.bits.locked = 0;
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

void light_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
    {
        self->part->battleFlags.bits.locked = 0;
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
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = light_hammer_take;
    self->handler68 = dodge_hammer_end;
    return 1;
}

s32 light_jump_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
    {
        light_jump_mario_start(self);
    }
    else if (self->part->id == PART_ID_LUIGI)
    {
        light_jump_luigi_start(self);
    }
    self->handler68 = actor_end_attack;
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
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 0x10;
    self->work.swing.wait = 6;
    self->state = light_jump_luigi_wind_up;
    return 1;
}

s32 light_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->touchFlags.bits.hitOnce = 0;
    self->touchFlags.bits.skipHurt = 0;
    self->part->damageScale = stats->jumpScale;
    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 0x30;
    self->work.swing.wait = 2;
    self->state = light_jump_mario_wind_up;
    return 1;
}

void light_jump_luigi_wind_up(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        light_jump_luigi_take_off(self);
    }
}

void light_jump_mario_wind_up(struct Actor *self)
{
    s32 timer = self->work.swing.wait - 1;

    self->work.swing.wait = timer;
    if (timer <= 0)
    {
        self->sprite->animSpeed = 0x10;
        light_jump_mario_take_off(self);
    }
}

void light_jump_luigi_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(40 << 8, 0x25);
    self->dhStep = -0x25;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_LUIGI);
    self->state = light_jump_luigi_rise;
}

void light_jump_mario_take_off(struct Actor *self)
{
    play_sound(0x2B, -1);
    self->dh = jump_speed(36 << 8, 0x2C);
    self->dhStep = -0x2C;
    ACTOR_PLAY_ONCE(self, HERO_JUMP, SPRITE_MARIO);
    self->state = light_jump_mario_rise;
}

void light_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = light_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_LUIGI);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void light_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->posZ = self->baseZ + self->dh;
    if (self->dh <= 0)
    {
        self->state = light_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            ACTOR_PLAY_ONCE(self, HERO_FALL, SPRITE_MARIO);
            self->touchFlags.bits.contact = CONTACT_JUMP;
        }
    }
}

void light_jump_luigi_fall(struct Actor *self)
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
        self->state = light_jump_luigi_land;
    }
}

void light_jump_mario_fall(struct Actor *self)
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
        self->state = light_jump_mario_land;
    }
}

void light_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void light_jump_mario_land(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}
