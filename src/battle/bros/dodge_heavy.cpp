/* The dodges for a bro with STATUS_HEAVY, where gravity and the weight of the hammer differ. */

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

static void heavy_hammer_mario_raise(struct Actor *self);
static void heavy_hammer_mario_lower(struct Actor *self);
static void heavy_hammer_mario_hold(struct Actor *self);
static void heavy_hammer_mario_swing(struct Actor *self);
static void heavy_hammer_luigi_raise(struct Actor *self);
static void heavy_hammer_luigi_lower(struct Actor *self);
static void heavy_hammer_luigi_hold(struct Actor *self);
static void heavy_hammer_luigi_swing(struct Actor *self);
static s32 heavy_jump_mario_start(struct Actor *self);
static void heavy_jump_mario_wind_up(struct Actor *self);
static void heavy_jump_mario_take_off(struct Actor *self);
static void heavy_jump_mario_rise(struct Actor *self);
static void heavy_jump_mario_fall(struct Actor *self);
static void heavy_jump_mario_land(struct Actor *self);
static s32 heavy_jump_luigi_start(struct Actor *self);
static void heavy_jump_luigi_wind_up(struct Actor *self);
static void heavy_jump_luigi_take_off(struct Actor *self);
static void heavy_jump_luigi_rise(struct Actor *self);
static void heavy_jump_luigi_fall(struct Actor *self);
static void heavy_jump_luigi_land(struct Actor *self);
static void heavy_hammer_take(struct Actor *self);
static void heavy_hammer_finish(struct Actor *self);
static void heavy_hammer_mario_swing_end(struct Actor *self);
static void heavy_hammer_luigi_swing_end(struct Actor *self);

static void heavy_hammer_mario_start(struct Actor *self)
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
    heavy_hammer_mario_raise(self);
}

static void heavy_hammer_mario_raise(struct Actor *self)
{
    self->state = heavy_hammer_mario_raise;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    if (self->timer == 5)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    if (self->timer == 10)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    if (self->timer == 15)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 3);

    if (self->timer != 20)
    {
        if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 4;
            self->state = heavy_hammer_mario_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->timer = 0;
        self->state = heavy_hammer_mario_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

static void heavy_hammer_mario_lower(struct Actor *self)
{
    self->state = heavy_hammer_mario_lower;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if (self->timer < 0)
    {
        sprite_set_action(self, HAMMER_POSE_DOWN, 0, 0);
        self->sprite->animSpeed = DIV(192, 8);
        self->sprite->hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }

    if (self->timer < 20)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 0);
    }
    else if (self->timer < 40)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 1);
    }
    else if (self->timer < 60)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_MARIO_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 5;
}

static void heavy_hammer_mario_hold(struct Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;

        struct Actor *hammer;

        hammer = self->child;
        hammer->work[WORK_SWING_ANGLE] = 180 << 8;
        hammer->work[WORK_SWING_SPIN] = MARIO_SWING_SPEED;
        sprite_set_action(self, HAMMER_POSE_SWING, SAME_SPRITE, 0);
        self->sprite->hold = 1;

        self->state = heavy_hammer_mario_swing;

        self->timer = 0;
        return;
    }

    if (self->timer >= 24)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                sprite_set_action(self, HAMMER_POSE_DOWN, SAME_SPRITE, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;

                self->sprite->animSpeed = DIV(192, 8);
            }
            else
            {
                self->timer = 24;
                return;
            }
        }
        else
        {
            sprite_set_action(self, HAMMER_POSE_DROP, 0, 0);
        }

        self->sprite->hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }

    if (self->timer >= 12)
        self->sprite->hold = 0;
    self->timer++;
}

static void heavy_hammer_mario_swing(struct Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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
        self->sprite->hold = 0;

        self->timer = 0;
        self->state = heavy_hammer_mario_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

static void heavy_hammer_luigi_start(struct Actor *self)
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
    heavy_hammer_luigi_raise(self);
}

static void heavy_hammer_luigi_raise(struct Actor *self)
{
    self->state = heavy_hammer_luigi_raise;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if (self->timer == 0)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    if (self->timer == 8)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    if (self->timer == 16)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    if (self->timer == 24)
        sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 3);

    if (self->timer != 32)
    {
        if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
        {
            self->timer *= 6;
            self->state = heavy_hammer_luigi_lower;
            return;
        }
    }
    else
    {
        sprite_set_action(self, HAMMER_POSE_UP, 0, 0);
        self->timer = 0;
        self->state = heavy_hammer_luigi_hold;
    }

    self->sprite->hold = 1;
    self->timer++;
}

static void heavy_hammer_luigi_lower(struct Actor *self)
{
    self->state = heavy_hammer_luigi_lower;

    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if (self->timer < 0)
    {
        sprite_set_action(self, HAMMER_POSE_DOWN, 0, 0);
        self->sprite->animSpeed = DIV(192, 12);
        self->sprite->hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }

    if (self->timer < 48)
    {
        if (self->sprite->frame != 0)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 0);
    }
    else if (self->timer < 96)
    {
        if (self->sprite->frame > 1)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 1);
    }
    else if (self->timer < 144)
    {
        if (self->sprite->frame > 2)
            sprite_set_action(self, HAMMER_POSE_RAISE, SPRITE_LUIGI_DODGE_HAMMER, 2);
    }

    self->sprite->hold = 1;
    self->timer -= 8;
}

static void heavy_hammer_luigi_hold(struct Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

    if ((gSys.keys[1].held & self->work[WORK_SWING_BUTTON]) == 0)
    {
        self->work[WORK_SWING_WAIT] = 1;

        struct Actor *hammer;

        hammer = self->child;
        hammer->work[WORK_SWING_ANGLE] = 180 << 8;
        hammer->work[WORK_SWING_SPIN] = LUIGI_SWING_SPEED;
        sprite_set_action(self, HAMMER_POSE_SWING, SAME_SPRITE, 0);
        self->sprite->hold = 1;

        self->state = heavy_hammer_luigi_swing;

        self->timer = 0;
        return;
    }

    if (self->timer >= 22)
    {
        if (self->part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_HAMMER_GRIP)
        {
            if (gWorld->busyKinds == 1 << SIDE_NONE)
            {
                sprite_set_action(self, HAMMER_POSE_DOWN, SAME_SPRITE, 0);
                self->sprite->endMode = ANIM_HOLD_LAST;

                self->sprite->animSpeed = DIV(192, 12);
            }
            else
            {
                self->timer = 22;
                return;
            }
        }
        else
        {
            sprite_set_action(self, HAMMER_POSE_DROP, 0, 0);
        }

        self->sprite->hold = 0;
        self->state = heavy_hammer_finish;
        return;
    }

    if (self->timer >= 15)
        self->sprite->hold = 0;
    self->timer++;
}

static void heavy_hammer_luigi_swing(struct Actor *self)
{
    if (self->hold)
    {
        dodge_hammer_end(self);
        return;
    }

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
        self->sprite->hold = 0;

        self->timer = 0;
        self->state = heavy_hammer_luigi_swing_end;

        if (self->part != NULL)
            self->part->locked = 1;
    }
    else
    {
        self->sprite->hold = 1;
        self->timer++;
    }
}

s32 heavy_jump_start(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        heavy_jump_mario_start(self);
    else if (self->part->id == PART_ID_LUIGI)
        heavy_jump_luigi_start(self);
    self->onEnd = actor_end_attack;

    return 1;
}

static s32 heavy_jump_mario_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gMarioSoloAttacks;
    stats = &gParty->bros[PARTY_MARIO];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_MARIO, 0);
    self->sprite->animSpeed = 48;
    self->work[WORK_SWING_WAIT] = 2;
    self->state = heavy_jump_mario_wind_up;

    return 1;
}

static void heavy_jump_mario_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        heavy_jump_mario_take_off(self);
    }
}

static void heavy_jump_mario_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(40 * ONE_PIXEL, 176);
    self->dhStep = -176;
    sprite_set_action(self, HERO_JUMP, SPRITE_MARIO, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = heavy_jump_mario_rise;
}

static void heavy_jump_mario_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = heavy_jump_mario_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_MARIO, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void heavy_jump_mario_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;
    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_MARIO, 0);
        self->state = heavy_jump_mario_land;
    }
}

static void heavy_jump_mario_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_MARIO, 0);
        self->state = NULL;
    }
}

static s32 heavy_jump_luigi_start(struct Actor *self)
{
    struct BroStats *stats;

    self->attack = gLuigiSoloAttacks;
    stats = &gParty->bros[PARTY_LUIGI];
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = stats->jumpScale;

    sprite_set_action(self, HERO_WIND_UP, SPRITE_LUIGI, 0);
    self->sprite->animSpeed = 48;
    self->work[WORK_SWING_WAIT] = 2;
    self->state = heavy_jump_luigi_wind_up;

    return 1;
}

static void heavy_jump_luigi_wind_up(struct Actor *self)
{
    if (--self->work[WORK_SWING_WAIT] <= 0)
    {
        self->sprite->animSpeed = 16;
        heavy_jump_luigi_take_off(self);
    }
}

static void heavy_jump_luigi_take_off(struct Actor *self)
{
    play_sound(SE_BRO_JUMP, -1);
    self->dh = jump_speed(40 * ONE_PIXEL, 144);
    self->dhStep = -144;
    sprite_set_action(self, HERO_JUMP, SPRITE_LUIGI, 0);
    self->sprite->endMode = ANIM_HOLD_LAST;

    self->state = heavy_jump_luigi_rise;
}

static void heavy_jump_luigi_rise(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;

    if (self->dh <= 0)
    {
        self->state = heavy_jump_luigi_fall;
        if (!dodge_jump_try_float(self))
        {
            sprite_set_action(self, HERO_FALL, SPRITE_LUIGI, 0);
            self->sprite->endMode = ANIM_HOLD_LAST;

            self->contact = CONTACT_JUMP;
        }
    }
}

static void heavy_jump_luigi_fall(struct Actor *self)
{
    self->dh += self->dhStep;
    self->pos.z = self->baseZ + self->dh;
    if (self->pos.z <= self->part->homeZ)
    {
        self->contact = CONTACT_BODY;
        self->pos.z = self->part->homeZ;
        sprite_set_action(self, HERO_LAND, SPRITE_LUIGI, 0);
        self->state = heavy_jump_luigi_land;
    }
}

static void heavy_jump_luigi_land(struct Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, HERO_STAND, SPRITE_LUIGI, 0);
        self->state = NULL;
    }
}

s32 heavy_hammer_start(struct Actor *self)
{
    self->hitOnce = 0;
    self->skipHurt = 0;
    self->part->damageScale = gParty->bros[~self->part->id].hammerScale;
    self->state = heavy_hammer_take;
    self->onEnd = dodge_hammer_end;

    return 1;
}

static void heavy_hammer_take(struct Actor *self)
{
    if (self->part->id == PART_ID_MARIO)
        heavy_hammer_mario_start(self);
    else
        heavy_hammer_luigi_start(self);
}

static void heavy_hammer_finish(struct Actor *self)
{
    if (self->hold)
        dodge_hammer_end(self);
    else if (self->sprite->animDone)
        dodge_hammer_end(self);
}

static void heavy_hammer_mario_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (self->hold)
        dodge_hammer_end(self);
    else if (self->timer++ >= 20)
        dodge_hammer_end(self);
}

static void heavy_hammer_luigi_swing_end(struct Actor *self)
{
    if (self->part != NULL)
        self->part->locked = 0;

    if (self->hold)
        dodge_hammer_end(self);
    else if (self->timer++ >= 24)
        dodge_hammer_end(self);
}
