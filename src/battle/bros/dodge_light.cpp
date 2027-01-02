/* The dodges for a bro with STATUS_LIGHT. He falls with half the gravity and stays in the air a third longer
 * or more, but crouches before it, Mario for 2 frames and Luigi for 6. The hammer goes up in half the time
 * (Luigi: two thirds) and can be held twice as long. The numbers of all the copies are in dodge.cpp. */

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

static void light_hammer_mario_raise(Actor *self);
static void light_hammer_mario_lower(Actor *self);
static void light_hammer_mario_hold(Actor *self);
static void light_hammer_mario_swing(Actor *self);
static void light_hammer_luigi_raise(Actor *self);
static void light_hammer_luigi_hold(Actor *self);
static void light_hammer_luigi_swing(Actor *self);

static s32 light_jump_mario_start(Actor *self);
static void light_jump_mario_wind_up(Actor *self);
static void light_jump_mario_take_off(Actor *self);
static void light_jump_mario_rise(Actor *self);
static void light_jump_mario_fall(Actor *self);
static void light_jump_mario_land(Actor *self);
static s32 light_jump_luigi_start(Actor *self);
static void light_jump_luigi_wind_up(Actor *self);

static void light_jump_luigi_take_off(Actor *self);
static void light_jump_luigi_rise(Actor *self);
static void light_jump_luigi_fall(Actor *self);
static void light_jump_luigi_land(Actor *self);
static void light_hammer_take(Actor *self);
static void light_hammer_finish(Actor *self);
static void light_hammer_mario_swing_end(Actor *self);
static void light_hammer_luigi_swing_end(Actor *self);

/* ==========================================================================
 * The light hammer dodge: Mario first
 * ========================================================================== */

static void light_hammer_mario_start(Actor *self)
{
    Actor *hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                                self->baseZ / ONE_PIXEL, 0, 1);

    self->child = hammer;
    hammer->side = SIDE_OUT;
    hammer->boxMinX = -10;
    hammer->boxMaxX = 8;
    hammer->boxMinZ = -10;
    hammer->boxMaxZ = 10;
    hammer->boxMinY = -3;
    hammer->boxMaxY = 3;

    hammer->contact = CONTACT_HAMMER;
    hammer->targetX = self->baseX;
    hammer->targetZ = hammer->baseZ;
    hammer->attack = &gMarioSoloAttacks[1];
    hammer->noContact = 1;
    hammer->onEnd = actor_end_attack;
    hammer->noShadow = 1;

    self->timer = 0;
    play_sound(SE_SOFT_LANDING, -1);
    light_hammer_mario_raise(self);
}

/* Mario raises the light hammer while the swing button is held; letting go early lowers it again. */
static void light_hammer_mario_raise(Actor *self)
{
    self->state = light_hammer_mario_raise;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    /* the raise pose changes step by step */
    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    if (self->timer == 1)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    if (self->timer == 2)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    if (self->timer == 3)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 3);

    /* the top of the raise is after 4 frames */
    if (self->timer != 4)
    {
        /* button let go before the top: the hammer comes down at once */
        if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 1;
            self->state = light_hammer_mario_lower;
            return;
        }
    }
    else
    {
        /* at the top the hammer is held up */
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->timer = 0;
        self->state = light_hammer_mario_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

/* Mario lowers the light hammer again, and at the bottom the action ends. */
static void light_hammer_mario_lower(Actor *self)
{
    self->state = light_hammer_mario_lower;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    /* at the bottom the action ends */
    if (self->timer < 0)
    {
        sprite_set_action(self, HAMMER_POSE_DOWN, 0, 0);
        self->sprite->animSpeed = DIV(192, 4);
        self->sprite->hold = 0;
        self->state = light_hammer_finish;
        return;
    }

    /* the lowering pose changes in steps */
    if (self->timer < 1)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    }
    else if (self->timer < 2)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    }
    else if (self->timer < 3)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 1;
}

/* Mario holds the light hammer up; when the swing button is let go, it swings at once. */
static void light_hammer_mario_hold(Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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
        self->state = light_hammer_mario_swing;
        self->timer = 0;
        return;
    }

    /* after 100 frames the hammer gets too heavy unless the grip gear is worn */
    if (self->timer >= 100)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            /* with the gear the hammer stays up while someone else is busy */
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                sprite_set_action(self, HAMMER_POSE_DOWN, SAME_SPRITE, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(192, 4);
            }
            else
            {
                self->timer = 100;
                return;
            }
        }
        else
        {
            /* without the gear the hammer drops */
            sprite_set_action(self, HAMMER_POSE_DROP, 0, 0);
        }

        self->sprite->hold = 0;
        self->state = light_hammer_finish;
        return;
    }

    if (self->timer >= 50)
        self->sprite->hold = 0;

    self->timer++;
}

/* The head of the light hammer runs on a circle around Mario, ever faster, until the swing ends. */
static void light_hammer_mario_swing(Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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

    /* the turn goes the way the bro faces */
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
        self->sprite->hold = 0;
        self->timer = 0;
        self->state = light_hammer_mario_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

/* ==========================================================================
 * The light hammer dodge: Luigi
 * ========================================================================== */

static void light_hammer_luigi_start(Actor *self)
{
    Actor *hammer = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                                self->baseZ / ONE_PIXEL, 0, 1);

    self->child = hammer;
    hammer->side = SIDE_OUT;
    hammer->boxMinX = -10;
    hammer->boxMaxX = 8;
    hammer->boxMinZ = -10;
    hammer->boxMaxZ = 10;
    hammer->boxMinY = -3;
    hammer->boxMaxY = 3;

    hammer->contact = CONTACT_HAMMER;
    hammer->targetX = self->baseX;
    hammer->targetZ = hammer->baseZ;
    hammer->attack = &gMarioSoloAttacks[1];
    hammer->noContact = 1;
    hammer->onEnd = actor_end_attack;
    hammer->noShadow = 1;

    self->timer = 0;
    play_sound(SE_SOFT_LANDING, -1);
    light_hammer_luigi_raise(self);
}

/* Luigi raises the light hammer while the swing button is held; letting go early lowers it again. */
static void light_hammer_luigi_raise(Actor *self)
{
    self->state = light_hammer_luigi_raise;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    if (self->timer == 2)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    if (self->timer == 4)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    if (self->timer == 6)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 3);

    /* the top of the raise is after 8 frames */
    if (self->timer != 8)
    {
        /* button let go before the top: the hammer comes down at once */
        if ((gSys.keys[KEY_SLOT_GAME].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 1;
            self->state = light_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        /* at the top the hammer is held up */
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->timer = 0;
        self->state = light_hammer_luigi_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

/* Luigi lowers the light hammer again, and at the bottom the action ends. */
void light_hammer_luigi_lower(Actor *self)
{
    self->state = light_hammer_luigi_lower;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    /* at the bottom the action ends */
    if (self->timer < 0)
    {
        sprite_set_action(self, HAMMER_POSE_DOWN, 0, 0);
        self->sprite->animSpeed = DIV(192, 6);
        self->sprite->hold = 0;
        self->state = light_hammer_finish;
        return;
    }

    /* the lowering pose changes in steps */
    if (self->timer < 2)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    }
    else if (self->timer < 4)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    }
    else if (self->timer < 6)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 2;
}

/* Luigi holds the light hammer up; when the swing button is let go, it swings. */
static void light_hammer_luigi_hold(Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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
        self->state = light_hammer_luigi_swing;
        self->timer = 0;
        return;
    }

    /* after 90 frames the hammer gets too heavy unless the grip gear is worn */
    if (self->timer >= 90)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            /* with the gear the hammer stays up while someone else is busy */
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                sprite_set_action(self, HAMMER_POSE_DOWN, SAME_SPRITE, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;
                self->sprite->animSpeed = DIV(192, 6);
            }
            else
            {
                self->timer = 90;
                return;
            }
        }
        else
        {
            /* without the gear the hammer drops */
            sprite_set_action(self, HAMMER_POSE_DROP, 0, 0);
        }

        self->sprite->hold = 0;
        self->state = light_hammer_finish;
        return;
    }

    if (self->timer >= 60)
        self->sprite->hold = 0;

    self->timer++;
}

/* The head of the light hammer runs on a circle around Luigi, ever faster, until the swing ends. */
static void light_hammer_luigi_swing(Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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

    /* the turn goes the way the bro faces */
    if (self->sprite->flipX)
        hammer->work[WORK_SWING_SPIN] += 0x998;
    else
        hammer->work[WORK_SWING_SPIN] -= 0x998;

    /* the swing pose changes step by step */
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
        self->sprite->hold = 0;
        self->timer = 0;
        self->state = light_hammer_luigi_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

/* ==========================================================================
 * Jumps in the light dodge
 * ========================================================================== */

s32 light_jump_start(Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        light_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        light_jump_luigi_start(self);

    self->onEnd = actor_end_attack;
    return 1;
}

static s32 light_jump_mario_start(Actor *self)
{
    self->attack = gMarioSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 48;
    self->work[WORK_SWING_WAIT] = 2;
    self->state = light_jump_mario_wind_up;
    return 1;
}

static void light_jump_mario_wind_up(Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        light_jump_mario_take_off(self);
    }
}

static void light_jump_mario_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->start_jump(36 * ONE_PIXEL, 44);
    self->dhStep = -44;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = light_jump_mario_rise;
}

static void light_jump_mario_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = light_jump_mario_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void light_jump_mario_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = light_jump_mario_land;
    }
}

static void light_jump_mario_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static s32 light_jump_luigi_start(Actor *self)
{
    self->attack = gLuigiSoloAttacks;
    BroStats *stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 16;
    self->work[WORK_SWING_WAIT] = 6;
    self->state = light_jump_luigi_wind_up;
    return 1;
}

static void light_jump_luigi_wind_up(Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        light_jump_luigi_take_off(self);
    }
}

static void light_jump_luigi_take_off(Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->start_jump(40 * ONE_PIXEL, 37);
    self->dhStep = -37;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;
    self->state = light_jump_luigi_rise;
}

static void light_jump_luigi_rise(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = light_jump_luigi_fall;

        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;
            self->contact = CONTACT_JUMP;
        }
    }
}

static void light_jump_luigi_fall(Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = light_jump_luigi_land;
    }
}

static void light_jump_luigi_land(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

/* ==========================================================================
 * Start, take and end of the hammer action
 * ========================================================================== */

s32 light_hammer_start(Actor *self)
{
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = light_hammer_take;
    self->onEnd = dodge_hammer_end;
    return 1;
}

static void light_hammer_take(Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        light_hammer_mario_start(self);
    else
        light_hammer_luigi_start(self);
}

static void light_hammer_finish(Actor *self)
{
    if (self->hold)
        dodge_hammer_end(self);
    else if (self->sprite->animDone)
        dodge_hammer_end(self);
}

static void light_hammer_mario_swing_end(Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (self->hold)
        dodge_hammer_end(self);
    else if (self->timer++ >= 20)
        dodge_hammer_end(self);
}

static void light_hammer_luigi_swing_end(Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (self->hold)
        dodge_hammer_end(self);
    else if (self->timer++ >= 24)
        dodge_hammer_end(self);
}
