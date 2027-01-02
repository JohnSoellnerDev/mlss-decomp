/* How the bros get out of the way of the enemies' attacks (World.dodge): by a jump or with the hammer, which
 * strikes back at what it hits.
 *
 * Each state that a bro can be in has its own copy of these moves. The steps are the same, the numbers are
 * not. hero_dodge_by_jump and hero_dodge_by_hammer choose the copy:
 *   dodge, dodge_heavy, dodge_light     the plain moves, and those with STATUS_HEAVY and STATUS_LIGHT
 *   dodge_carrying, _heavy, _light      he carries the other one, who has no HP left (World.carrying)
 *   dodge_shell, _heavy, _light         on the shell of a Troopea (World.showButtons): jumps only
 *   dodge_shell_carrying, _heavy, _light   both at once: jumps only
 *
 * The jumps, each as Mario / Luigi. The height is in pixels, the gravity in 256ths of a pixel per frame for
 * each frame (Actor.start_jump), the rest in frames. A range is a random wait.
 *                           height    gravity     in the air   wait before it
 *   dodge                   40 / 40    88 /  72   29 / 32      none
 *   dodge_heavy             40 / 40   176 / 144   20 / 22      2 / 2
 *   dodge_light             36 / 40    44 /  37   39 / 46      2 / 6
 *   dodge_carrying          38 / 38    88 /  72   28 / 31      4-9 / 10-31
 *   dodge_carrying_heavy    40 / 40    88 /  72   29 / 32      8-15 / 10-31
 *   dodge_carrying_light    40 / 40    88 /  72   29 / 32      2-7 / 10-14
 *   dodge_shell             28 / 28    88 /  72   24 / 27      none
 *   dodge_shell_heavy       28 / 28   188 / 172   16 / 17      none
 *   dodge_shell_light       28 / 28    47 /  43   33 / 35      1 / 1
 *   dodge_shell_carrying    40 / 40    88 /  72   29 / 32      4-9 / 5-15
 *     with _heavy           40 / 40    88 /  72   29 / 32      7-11 / 5-15
 *     with _light           40 / 40    88 /  72   29 / 32      2-5 / 5-15
 * So with a brother on his back the weight of a bro only changes how long he waits, not how he falls.
 *
 * The hammer, in frames: how long it takes to go up, how long it can be held there before it gets too heavy
 * (GEAR_EFFECT_HAMMER_GRIP helps against that), and the wait between letting go and the swing. The swing is
 * the same everywhere: 7 frames for Mario, 9 for Luigi.
 *                           up         held        wait before the swing
 *   dodge                    8 / 12     50 / 45    1 / 1
 *   dodge_heavy             20 / 32     24 / 22    1 / 1
 *   dodge_light              4 /  8    100 / 90    1 / 1
 *   dodge_carrying          12 /  8     50 / 39    10-31 / 8-13
 *   dodge_carrying_heavy     8 / 12     50 / 45    10-14 / 10-14
 *   dodge_carrying_light     8 / 12     50 / 45    10-14 / 10-14 */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/bros/dodge.h"
#include "battle/bros/dodge_carrying.h"
#include "battle/bros/dodge_moves.h"
#include "battle/bros/dodge_shell.h"
#include "battle/bros/dodge_shell_carrying.h"
#include "battle/turn.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bros_attack.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"

static s32 dodge_jump_mario_start(Actor *self);
static void dodge_jump_mario_take_off(Actor *self);
static void dodge_jump_mario_rise(Actor *self);
static void dodge_jump_mario_fall(Actor *self);
static void dodge_jump_mario_land(Actor *self);
static void dodge_jump_float(Actor *self);
static s32 dodge_jump_luigi_start(Actor *self);

static void dodge_jump_luigi_take_off(Actor *self);
static void dodge_jump_luigi_rise(Actor *self);
static void dodge_jump_luigi_fall(Actor *self);
static void dodge_jump_luigi_land(Actor *self);
static void dodge_hammer_mario_start(Actor *self);
static void dodge_hammer_mario_raise(Actor *self);
static void dodge_hammer_mario_lower(Actor *self);
static void dodge_hammer_mario_hold(Actor *self);

static void dodge_hammer_mario_swing(Actor *self);
static void dodge_hammer_mario_swing_end(Actor *self);
static void dodge_hammer_luigi_start(Actor *self);
static void dodge_hammer_luigi_raise(Actor *self);
static void dodge_hammer_luigi_lower(Actor *self);
static void dodge_hammer_luigi_hold(Actor *self);
static void dodge_hammer_luigi_swing(Actor *self);
static void dodge_hammer_luigi_swing_end(Actor *self);

static void float_jump_mario_fall(Actor *self);
static void float_jump_mario_land(Actor *self);
static void float_jump_luigi_fall(Actor *self);
static void float_jump_luigi_land(Actor *self);

/* ==========================================================================
 * Dodging by a jump
 * ========================================================================== */

/* The bro gets out of the way of an attack with a jump, by its button: how high and how quick depends on its
 * state. Returns 1. */
s32 hero_dodge_by_jump(Actor *self)
{
    if (gWorld->carrying)
    {
        /* with the button on screen, the shell variants of the jump are used */
        if (gWorld->showButtons)
        {
            if ((self->part->status & STATUS_HEAVY) != 0)
                return carry_shell_heavy_start(self);
            if ((self->part->status & STATUS_LIGHT) != 0)
                return carry_shell_light_start(self);

            return carry_shell_jump_start(self);
        }

        /* without the button: the carry jump, heavy or light as the status says */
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

    /* a heavy or light bro has his own jump */
    if ((self->part->status & STATUS_HEAVY) != 0)
        return heavy_jump_start(self);
    if ((self->part->status & STATUS_LIGHT) != 0)
        return light_jump_start(self);

    /* Mario and Luigi each have their own dodge jump */
    if (self->part->id == PART_ID_MARIO)
        dodge_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        dodge_jump_luigi_start(self);

    self->onEnd = actor_end_attack;
    return 1;
}

static s32 dodge_jump_mario_start(Actor *self)
{
    self->attack = gMarioSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = dodge_jump_mario_take_off;
    self->start_jump(40 * ONE_PIXEL, 88);
    return 1;
}

static void dodge_jump_mario_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dhStep = -88;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = dodge_jump_mario_rise;
}

static void dodge_jump_mario_rise(Actor *self)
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

static void dodge_jump_mario_fall(Actor *self)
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

static void dodge_jump_mario_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

/* With the gear for it the bro floats at the top of its jump as long as its button is held, 12 frames at
 * most. */
bool dodge_jump_try_float(Actor *self)
{
    if (self->part->gearEffect[WORN_ACCESSORY] != GEAR_EFFECT_FLOAT_JUMP)
        return false;

    if (self->part->id == PART_ID_MARIO)
    {
        if (!(gSys.keys[KEY_SLOT_GAME].held & A_BUTTON))
            return false;

        sprite_set_action(self, HERO_FLUTTER, OWN_SPRITE, 0);
    }
    else
    {
        if ((gSys.keys[KEY_SLOT_GAME].held & B_BUTTON) == 0)
            return false;

        sprite_set_action(self, HERO_FLUTTER, OWN_SPRITE, 0);
    }

    self->timer = 12;
    gWorld->savedState[~self->part->id] = self->state;
    self->state = dodge_jump_float;
    return true;
}

static void dodge_jump_float(Actor *self)
{
    if (self->timer > 0)
    {
        self->timer--;
        if (self->part->id == PART_ID_MARIO ? gSys.keys[KEY_SLOT_GAME].held & A_BUTTON
                                            : gSys.keys[KEY_SLOT_GAME].held & B_BUTTON)
            return;
    }

    sprite_set_action(self, HERO_FALL, OWN_SPRITE, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->contact = CONTACT_JUMP;
    self->state = gWorld->savedState[~self->part->id];
    gWorld->savedState[~self->part->id] = NULL;
}

static s32 dodge_jump_luigi_start(Actor *self)
{
    self->attack = gLuigiSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    self->state = dodge_jump_luigi_take_off;
    return 1;
}

static void dodge_jump_luigi_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->start_jump(40 * ONE_PIXEL, 72);
    self->dhStep = -72;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = dodge_jump_luigi_rise;
}

static void dodge_jump_luigi_rise(Actor *self)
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

static void dodge_jump_luigi_fall(Actor *self)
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

static void dodge_jump_luigi_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* The hammer is gone and the hero can act again. */
void dodge_hammer_end(Actor *self)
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

static void dodge_hammer_take(Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        dodge_hammer_mario_start(self);
    else
        dodge_hammer_luigi_start(self);
}

/* ==========================================================================
 * Dodging with the hammer against an attack
 * ========================================================================== */

/* The bro raises its hammer against an attack. Returns 1. */
s32 hero_dodge_by_hammer(Actor *self)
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

/* Ends the action when the bro was hit meanwhile. */
static u32 dodge_hammer_interrupted(Actor *self)
{
    if (self->hold == 0)
        return false;

    dodge_hammer_end(self);
    return true;
}

static void dodge_hammer_finish(Actor *self)
{
    if (dodge_hammer_interrupted(self) == 0 && self->sprite->animDone)
    {
        dodge_hammer_end(self);
    }
}

/* The child is the head of the hammer: it only hits something during the swing. */
static void dodge_hammer_mario_start(Actor *self)
{
    Actor *hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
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

/* Mario raises his hammer while the swing button is held; letting go early lowers it again. */
static void dodge_hammer_mario_raise(Actor *self)
{
    self->state = dodge_hammer_mario_raise;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    /* the raise pose changes step by step */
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
        /* button let go before the top: the hammer comes down, as fast as it went up */
        if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 2;
            self->state = dodge_hammer_mario_lower;
            return;
        }
    }
    else
    {
        /* at the top the hammer is held up */
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->timer = 0;
        self->state = dodge_hammer_mario_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

/* He takes the hammer down. */
static void dodge_hammer_lower(Actor *self, s32 sprite, s32 speed)
{
    sprite_set_action(self, HAMMER_POSE_DOWN, sprite, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->sprite->animSpeed = DIV(192, speed);
    self->sprite->hold = 0;
    self->state = dodge_hammer_finish;
}

/* The button was let go too early: the hammer goes down again without a swing. */
static void dodge_hammer_mario_lower(Actor *self)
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
static void dodge_hammer_mario_hold(Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    /* the swing button is let go: the swing starts */
    if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;
        Actor *hammer;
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
            /* with the grip gear the hammer stays up while someone else is busy */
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
            /* without the gear the hammer drops */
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
static void dodge_hammer_mario_swing(Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    Actor *hammer;
    u32 turn;
    s32 centerZ;

    /* the hammer head is the child actor: it only hits during the swing */
    hammer = self->child;
    hammer->side = SIDE_HERO;
    hammer->work[WORK_SWING_ANGLE] += hammer->work[WORK_SWING_SPIN];

    turn = DIV(hammer->work[WORK_SWING_ANGLE], 360);
    hammer->pos.x = self->baseX + gCosineTable[turn & 0xFF] / 64 * 22;
    centerZ = self->baseZ + 22 * ONE_PIXEL;
    hammer->pos.z = centerZ + gSineTable[turn & 0xFF] / 64 * 22;

    /* the direction of the turn depends on which way the bro faces */
    if (self->sprite->flipX)
        hammer->work[WORK_SWING_SPIN] += 12 * ONE_PIXEL;
    else
        hammer->work[WORK_SWING_SPIN] -= 12 * ONE_PIXEL;

    /* the swing pose changes step by step */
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

    /* the swing is over: the hammer head goes out of play */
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

static void dodge_hammer_mario_swing_end(Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 23)
    {
        dodge_hammer_end(self);
    }
}

/* ==========================================================================
 * Luigi's hammer: raise, hold and swing
 * ========================================================================== */

static void dodge_hammer_luigi_start(Actor *self)
{
    Actor *hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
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

/* Luigi raises his hammer while the swing button is held; letting go early lowers it again. */
static void dodge_hammer_luigi_raise(Actor *self)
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
        /* button let go before the top: the hammer comes down, as fast as it went up */
        if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 3;
            self->state = dodge_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        /* at the top the hammer is held up */
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->sprite->endMode = ANIM_LOOP;
        self->timer = 0;
        self->state = dodge_hammer_luigi_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

/* Luigi lowers the hammer again, with its pose changing as it comes down. */
static void dodge_hammer_luigi_lower(Actor *self)
{
    self->state = dodge_hammer_luigi_lower;
    if (dodge_hammer_interrupted(self) != 0)
        return;

    if (self->timer < 0)
    {
        dodge_hammer_lower(self, 0, 12);
        return;
    }

    /* the pose of the hammer comes down in steps */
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

/* Luigi holds the hammer up; when the swing button is let go, it swings. */
static void dodge_hammer_luigi_hold(Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    /* the swing button is let go: the swing starts */
    if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;
        Actor *hammer;
        hammer = self->child;
        hammer->work[WORK_SWING_ANGLE] = 180 << 8;
        hammer->work[WORK_SWING_SPIN] = LUIGI_SWING_SPEED;

        sprite_set_action(self, HAMMER_POSE_SWING, SAME_SPRITE, 0);
        self->sprite->hold = 1;
        self->state = dodge_hammer_luigi_swing;
        self->timer = 0;
        return;
    }

    /* after 45 frames the hammer gets too heavy unless the grip gear is worn */
    if (self->timer >= 45)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            /* with the gear the hammer stays up while someone else is busy */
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
            /* without the gear the hammer drops */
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

/* Luigi's hammer head runs on a circle around him, ever faster, until the swing ends. */
static void dodge_hammer_luigi_swing(Actor *self)
{
    if (dodge_hammer_interrupted(self) != 0)
        return;

    Actor *hammer;
    u32 turn;
    s32 centerZ;

    /* the hammer head is the child actor: it only hits during the swing */
    hammer = self->child;
    hammer->side = SIDE_HERO;
    hammer->work[WORK_SWING_ANGLE] += hammer->work[WORK_SWING_SPIN];

    turn = DIV(hammer->work[WORK_SWING_ANGLE], 360);
    hammer->pos.x = self->baseX + gCosineTable[turn & 0xFF] / 64 * 24;
    centerZ = self->baseZ + 26 * ONE_PIXEL;
    hammer->pos.z = centerZ + gSineTable[turn & 0xFF] / 64 * 24;

    /* the way the head turns depends on the way Luigi faces */
    if (self->sprite->flipX)
        hammer->work[WORK_SWING_SPIN] += 0x998;
    else
        hammer->work[WORK_SWING_SPIN] -= 0x998;

    /* the swing pose changes in steps */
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

    /* the swing is over: the hammer head goes out of play */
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

static void dodge_hammer_luigi_swing_end(Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (dodge_hammer_interrupted(self) == 0 && self->timer++ > 27)
    {
        dodge_hammer_end(self);
    }
}

/* ==========================================================================
 * Float jumps (not used)
 * ========================================================================== */

/* Not used: a jump that falls slower while the button is held */
void float_jump_mario_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[KEY_SLOT_GAME].held & A_BUTTON)
        self->dhStep += ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->contact = CONTACT_JUMP;
    self->state = float_jump_mario_fall;
}

static void float_jump_mario_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[KEY_SLOT_GAME].held & A_BUTTON)
        self->dhStep += ((-0x7A - self->dhStep) * 10) / 256;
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

static void float_jump_mario_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

void float_jump_luigi_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[KEY_SLOT_GAME].held & B_BUTTON)
        self->dhStep += ((-0x7A - self->dhStep) * 10) / 256;
    else
        self->dhStep = -0x7A;

    if (self->dh > 0)
        return;

    sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->contact = CONTACT_JUMP;
    self->state = float_jump_luigi_fall;
}

static void float_jump_luigi_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (gSys.keys[KEY_SLOT_GAME].held & B_BUTTON)
        self->dhStep += ((-0x7A - self->dhStep) * 10) / 256;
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

static void float_jump_luigi_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}
