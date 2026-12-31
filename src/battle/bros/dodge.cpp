/* How the bros get out of the way of the enemies' attacks (World.dodge): by a jump or with the hammer, which
 * strikes back at what it hits. */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/bros/dodge.h"
#include "battle/bros/dodge_carrying.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "battle/bros/dodge_shell_carrying.h"
#include "battle/turn.h"
#include "math/motion.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"

static s32 dodge_jump_mario_start(struct Actor *self);
static void dodge_jump_mario_take_off(struct Actor *self);
static void dodge_jump_mario_rise(struct Actor *self);
static void dodge_jump_mario_fall(struct Actor *self);
static void dodge_jump_mario_land(struct Actor *self);
static void dodge_jump_float(struct Actor *self);
static s32 dodge_jump_luigi_start(struct Actor *self);
static void dodge_jump_luigi_take_off(struct Actor *self);
static void dodge_jump_luigi_rise(struct Actor *self);
static void dodge_jump_luigi_fall(struct Actor *self);
static void dodge_jump_luigi_land(struct Actor *self);
static void dodge_hammer_mario_start(struct Actor *self);
static void dodge_hammer_mario_raise(struct Actor *self);
static void dodge_hammer_mario_lower(struct Actor *self);
static void dodge_hammer_mario_hold(struct Actor *self);
static void dodge_hammer_mario_swing(struct Actor *self);
static void dodge_hammer_mario_swing_end(struct Actor *self);
static void dodge_hammer_luigi_start(struct Actor *self);
static void dodge_hammer_luigi_raise(struct Actor *self);
static void dodge_hammer_luigi_lower(struct Actor *self);
static void dodge_hammer_luigi_hold(struct Actor *self);
static void dodge_hammer_luigi_swing(struct Actor *self);
static void dodge_hammer_luigi_swing_end(struct Actor *self);
static void float_jump_mario_fall(struct Actor *self);
static void float_jump_mario_land(struct Actor *self);
static void float_jump_luigi_fall(struct Actor *self);
static void float_jump_luigi_land(struct Actor *self);

/* The bro gets out of the way of an attack with a jump, by its button: how high and how quick depends on its
 * state. Returns 1. */
s32 hero_dodge_by_jump(struct Actor *self)
{
    if (gWorld->carrying)
    {
        if (gWorld->showButtons)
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

    if (gWorld->showButtons)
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
    self->onEnd = actor_end_attack;

    return 1;
}

static s32 dodge_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = dodge_jump_mario_take_off;
    self->dh = jump_speed(40 * ONE_PIXEL, 88);

    return 1;
}

static void dodge_jump_mario_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -88;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = dodge_jump_mario_rise;
}

static void dodge_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = dodge_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void dodge_jump_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;
    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        self->state = dodge_jump_mario_land;
    }
}

static void dodge_jump_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* With the gear for it the bro floats at the top of its jump as long as its button is held, 12 frames at
 * most. */
bool dodge_jump_try_float(struct Actor *self)
{
    if (self->part->gearEffect[WORN_ACCESSORY] != GEAR_EFFECT_FLOAT_JUMP)
        return false;

    if (self->part->id == PART_ID_MARIO)
    {
        if (((gSys.keys[1].held ^ A_BUTTON) & A_BUTTON) != 0)
            return false;
        sprite_set_action(self, HERO_FLUTTER, OWN_SPRITE, 0);
    }
    else
    {
        if ((gSys.keys[1].held & B_BUTTON) == 0)
            return false;
        sprite_set_action(self, HERO_FLUTTER, OWN_SPRITE, 0);
    }

    self->timer = 12;
    gWorld->savedState[~self->part->id] = self->state;
    self->state = dodge_jump_float;

    return true;
}

static void dodge_jump_float(struct Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
        if (self->part->id == PART_ID_MARIO ? gSys.keys[1].held & A_BUTTON : gSys.keys[1].held & B_BUTTON)
            return;
    }

    sprite_set_action(self, HERO_FALL, OWN_SPRITE, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->contact = CONTACT_JUMP;
    self->state = gWorld->savedState[~self->part->id];
    gWorld->savedState[~self->part->id] = NULL;
}

static s32 dodge_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = dodge_jump_luigi_take_off;
    return 1;
}

static void dodge_jump_luigi_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(40 * ONE_PIXEL, 72);
    self->dhStep = -72;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = dodge_jump_luigi_rise;
}

static void dodge_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = dodge_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void dodge_jump_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;
    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->sprite->endMode = ANIM_HOLD_LAST;

        self->state = dodge_jump_luigi_land;
    }
}

static void dodge_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

void dodge_hammer_end(struct Actor *self)
{
    if (self->side == SIDE_HERO)
    {
        if (self->part != NULL)
            self->part->locked = 0;

        if (self->child != NULL)
        {
            actor_release(self->child);
            self->child = NULL;
        }

        self->sprite->flipX = 0;
        self->sprite->hold = 0;
        self->sprite->animSpeed = 16;
        sprite_set_action(self, HERO_STAND, OWN_SPRITE, 0);

        self->state = NULL;
    }
}

static void dodge_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        dodge_hammer_mario_start(self);
    else
        dodge_hammer_luigi_start(self);
}

/* The bro raises its hammer against an attack. Returns 1. */
s32 hero_dodge_by_hammer(struct Actor *self)
{
    if (gWorld->carrying)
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

    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = dodge_hammer_take;
    self->onEnd = dodge_hammer_end;

    return 1;
}

/* The hammer is gone and the hero can act again. */
/* Ends the action when the bro was hit meanwhile. */
static u32 dodge_hammer_interrupted(struct Actor *self)
{
    if (self->hold == 0)
        return false;

    dodge_hammer_end(self);

    return true;
}

static void dodge_hammer_finish(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) == 0 && self->sprite->animDone)
    {
        dodge_hammer_end(self);
    }
}

/* The child is the head of the hammer: it only hits something during the swing. */
static void dodge_hammer_mario_start(struct Actor *self)
{
    struct Actor *hammer;

    hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                         self->baseZ / ONE_PIXEL, 0, 1);
    self->child = hammer;
    hammer->side = SIDE_OUT;
    hammer->boxMinX = -10;
    hammer->boxMaxX = 8;
    hammer->boxMinZ = -10;
    hammer->boxMaxZ = 10;
    hammer->boxMinY = -12;
    hammer->boxMaxY = 4;
    hammer->contact = CONTACT_HAMMER;
    hammer->targetX = self->baseX;
    hammer->targetZ = hammer->baseZ;
    hammer->attack = &gMarioSoloAttacks[1];
    hammer->noContact = 1;
    hammer->onEnd = actor_end_attack;
    hammer->noShadow = 1;
    self->timer = 0;
    play_sound(SE_SOFT_LANDING, -1);
    dodge_hammer_mario_raise(self);
}

static void dodge_hammer_mario_raise(struct Actor *self)
{
    self->state = dodge_hammer_mario_raise;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    if (self->timer == 2)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    if (self->timer == 4)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    if (self->timer == 6)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 3);

    if (self->timer == 7)
        battle_raise_events(BATTLE_EVENT_CUE);

    if (self->timer != 8)
    {
        if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 2;
            self->state = dodge_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->timer = 0;
        self->state = dodge_hammer_mario_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

/* He takes the hammer down. */
static void dodge_hammer_lower(struct Actor *self, s32 sprite, s32 speed)
{
    sprite_set_action(self, HAMMER_POSE_DOWN, sprite, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->sprite->animSpeed = DIV(192, speed);
    self->sprite->hold = 0;
    self->state = dodge_hammer_finish;
}

/* The button was let go too early: the hammer goes down again without a swing. */
static void dodge_hammer_mario_lower(struct Actor *self)
{
    self->state = dodge_hammer_mario_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    if (self->timer < 0)
    {
        dodge_hammer_lower(self, 0, 8);
        return;
    }

    if (self->timer < 4)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    }
    else if (self->timer < 8)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    }
    else if (self->timer < 12)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 2;
}

/* Swings as soon as the button is let go. After 50 frames the hammer gets too heavy and drops, unless the bro
 * wears the gear for a firm grip. */
static void dodge_hammer_mario_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;

        struct Actor *hammer;

        hammer = self->child;
        hammer->work[WORK_SWING_ANGLE] = 180 << 8;
        hammer->work[WORK_SWING_SPIN] = MARIO_SWING_SPEED;
        sprite_set_action(self, HAMMER_POSE_SWING, SAME_SPRITE, 0);
        self->sprite->hold = 1;

        self->state = dodge_hammer_mario_swing;

        self->timer = 0;
        return;
    }

    if (self->timer >= 50)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                dodge_hammer_lower(self, SAME_SPRITE, 8);
            }
            else
            {
                self->timer = 50;
            }
        }
        else
        {
            sprite_set_action(self, HAMMER_POSE_DROP, SAME_SPRITE, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->sprite->hold = 0;
            self->state = dodge_hammer_finish;
            battle_raise_events(BATTLE_EVENT_CUE);
        }

        return;
    }

    if (self->timer >= 25)
        self->sprite->hold = 0;
    self->timer++;
}

/* The head of the hammer runs on a circle around the bro, ever faster. */
static void dodge_hammer_mario_swing(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    struct Actor *hammer;
    u32 turn;
    s32 centerZ;

    hammer = self->child;
    hammer->side = SIDE_HERO;
    hammer->work[WORK_SWING_ANGLE] += hammer->work[WORK_SWING_SPIN];
    turn = DIV(hammer->work[WORK_SWING_ANGLE], 360);
    hammer->pos.x = self->baseX + gCosineTable[turn & 0xFF] / 64 * 22;
    centerZ = self->baseZ + 22 * ONE_PIXEL;
    hammer->pos.z = centerZ + gSineTable[turn & 0xFF] / 64 * 22;

    if (self->sprite->flipX)
        hammer->work[WORK_SWING_SPIN] += 12 * ONE_PIXEL;
    else
        hammer->work[WORK_SWING_SPIN] -= 12 * ONE_PIXEL;

    if (self->timer == 2)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 1);
    if (self->timer == 3)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 2);

    if (self->timer == 4)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 3);
    if (self->timer == 5)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 4);
    if (self->timer == 6)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_MARIO_DODGE_HAMMER, 5);
    if (self->timer == 7)
    {
        hammer->side = SIDE_OUT;
        sprite_set_action(self, HAMMER_POSE_REST, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->sprite->hold = 0;

        self->timer = 0;
        self->state = dodge_hammer_mario_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

static void dodge_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;
    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 23)
    {
        dodge_hammer_end(self);
    }
}

static void dodge_hammer_luigi_start(struct Actor *self)
{
    struct Actor *hammer;

    hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                         self->baseZ / ONE_PIXEL, 0, 1);
    self->child = hammer;
    hammer->side = SIDE_OUT;
    hammer->boxMinX = -10;
    hammer->boxMaxX = 8;
    hammer->boxMinZ = -10;
    hammer->boxMaxZ = 10;
    hammer->boxMinY = -12;
    hammer->boxMaxY = 4;
    hammer->contact = CONTACT_HAMMER;
    hammer->targetX = self->baseX;
    hammer->targetZ = hammer->baseZ;
    hammer->attack = &gMarioSoloAttacks[1];
    hammer->noContact = 1;
    hammer->onEnd = actor_end_attack;
    hammer->noShadow = 1;
    self->timer = 0;
    play_sound(SE_SOFT_LANDING, -1);
    dodge_hammer_luigi_raise(self);
}

static void dodge_hammer_luigi_raise(struct Actor *self)
{
    self->state = dodge_hammer_luigi_raise;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    if (self->timer == 3)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    if (self->timer == 6)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    if (self->timer == 9)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 3);

    if (self->timer == 11)
        battle_raise_events(BATTLE_EVENT_CUE);

    if (self->timer != 12)
    {
        if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 3;
            self->state = dodge_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->timer = 0;
        self->state = dodge_hammer_luigi_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

static void dodge_hammer_luigi_lower(struct Actor *self)
{
    self->state = dodge_hammer_luigi_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    if (self->timer < 0)
    {
        dodge_hammer_lower(self, 0, 12);
        return;
    }

    if (self->timer < 9)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    }
    else if (self->timer < 18)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    }
    else if (self->timer < 27)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 3;
}

static void dodge_hammer_luigi_hold(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;
    if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;

        struct Actor *hammer;

        hammer = self->child;
        hammer->work[WORK_SWING_ANGLE] = 180 << 8;
        hammer->work[WORK_SWING_SPIN] = LUIGI_SWING_SPEED;
        sprite_set_action(self, HAMMER_POSE_SWING, SAME_SPRITE, 0);
        self->sprite->hold = 1;

        self->state = dodge_hammer_luigi_swing;

        self->timer = 0;
        return;
    }

    if (self->timer >= 45)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                dodge_hammer_lower(self, SAME_SPRITE, 12);
            }
            else
            {
                self->timer = 45;
            }
        }
        else
        {
            sprite_set_action(self, HAMMER_POSE_DROP, SAME_SPRITE, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->sprite->hold = 0;
            self->state = dodge_hammer_finish;
            battle_raise_events(BATTLE_EVENT_CUE);
        }

        return;
    }

    if (self->timer >= 30)
        self->sprite->hold = 0;
    self->timer++;
}

static void dodge_hammer_luigi_swing(struct Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    struct Actor *hammer;
    u32 turn;
    s32 centerZ;

    hammer = self->child;
    hammer->side = SIDE_HERO;
    hammer->work[WORK_SWING_ANGLE] += hammer->work[WORK_SWING_SPIN];
    turn = DIV(hammer->work[WORK_SWING_ANGLE], 360);
    hammer->pos.x = self->baseX + gCosineTable[turn & 0xFF] / 64 * 24;
    centerZ = self->baseZ + 26 * ONE_PIXEL;
    hammer->pos.z = centerZ + gSineTable[turn & 0xFF] / 64 * 24;

    if (self->sprite->flipX)
        hammer->work[WORK_SWING_SPIN] += 0x998;
    else
        hammer->work[WORK_SWING_SPIN] -= 0x998;

    if (self->timer == 3)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 1);
    if (self->timer == 5)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 2);

    if (self->timer == 6)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 3);
    if (self->timer == 7)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 4);
    if (self->timer == 8)
        sprite_set_action(self, HAMMER_POSE_SWING, SPRITE_LUIGI_DODGE_HAMMER, 5);
    if (self->timer == 9)
    {
        hammer->side = SIDE_OUT;
        sprite_set_action(self, HAMMER_POSE_REST, SAME_SPRITE, 0);
        self->sprite->endMode = ANIM_LOOP;

        self->sprite->hold = 0;

        self->timer = 0;
        self->state = dodge_hammer_luigi_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

static void dodge_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;
    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 27)
    {
        dodge_hammer_end(self);
    }
}

/* Not used: a jump that falls slower while the button is held */
void float_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[1].held & A_BUTTON)
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->contact = CONTACT_JUMP;
    self->state = float_jump_mario_fall;
}

static void float_jump_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[1].held & A_BUTTON)
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->pos.z > self->part->homeZ)
        return;

    self->contact = CONTACT_BODY;
    self->pos.z = self->part->homeZ;
    sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = float_jump_mario_land;
}

static void float_jump_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

void float_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[1].held & B_BUTTON)
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->contact = CONTACT_JUMP;
    self->state = float_jump_luigi_fall;
}

static void float_jump_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[1].held & B_BUTTON)
        self->dhStep = self->dhStep + ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->pos.z > self->part->homeZ)
        return;

    self->contact = CONTACT_BODY;
    self->pos.z = self->part->homeZ;
    sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = float_jump_luigi_land;
}

static void float_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
