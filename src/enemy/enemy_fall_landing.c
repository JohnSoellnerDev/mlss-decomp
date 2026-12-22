/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-
 * frame draw flags. */

#include "global.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "actor/companion_ai.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_state.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

u8 enemy_move_step_xyz(struct FieldObj *enemy);
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, u16 speed, SlotFlagArg flag);
s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed);
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, ByteArg flag);
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 a, s32 b, s32 c);
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, s32 distArg,
                   s32 speedArg, s8 chanceX, s8 chanceY, s32 boxFlagsArg, s32 boxIndexArg);

/*
 * Enemy state: lunges at a bro. Picks a mood at random, moves by one of the two wander.length towards or
 * away from the active bro (enemy_wander_to) and rises by flyHeight. Goes on to enemy_fall_landing_step.
 */
void enemy_move_axis(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    const struct DiveSensor *sensor;
    u32 speed;
    u16 kick;
    u16 rise;
    struct FieldObj *bro;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    sensor = enemy->ai.sensor;
    enemy->ai.index = rand_below(4, mt19937_next());
    speed = *(wander->speed + enemy->ai.index);
    kick = *(wander->length + rand_below(2, mt19937_next()));
    rise = sensor->flyHeight;
    bro = enemy_target_partner(room);
    enemy_wander_to(room, enemy, bro, kick, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy_start_timed_move_z(enemy, enemy->posZ + (rise << 8), enemy->moveTime, 0);
    obj_set_cell_coord(enemy, 0, 2);
    enemy->state = 1;
    enemy->dir = 0;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    ai->ready = 0;
    *handler = enemy_fall_landing_step;
}

/*
 * Enemy state after enemy_move_axis: until ai.ready is set, steps the lunge (enemy_move_step_xyz); when it ends,
 * sets the height to drop to (dropHeight) and the fall speed and sets the flag. Then the enemy drops
 * until it is down and either lunges again or hops to its partner, at random.
 */
void enemy_fall_landing_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander;
    const struct DiveSensor *sensor;
    u8 moving;

    wander = &enemy->ai.params.wander;
    sensor = enemy->ai.sensor;
    if (enemy->ai.ready == 0)
    {
        if (enemy->sprite->frame > 1)
        {
            enemy->state = 0;
        }
        moving = enemy_move_step_xyz(enemy);
        if (moving == 0)
        {
            /* moveDestZ: floor height, 24.8 fixed point */
            enemy->moveDestZ = sensor->dropHeight << 8;
            enemy->moveStepZ = *(wander->wait + enemy->ai.index);
            enemy->state = 1;
            enemy->dir = 0;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->state = 0;
        }
        enemy->zOffset = enemy->zOffset - enemy->moveStepZ;
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            if (rand_below(0x64, mt19937_next()) & 1)
            {
                *handler = enemy_move_axis;
            }
            else
            {
                *handler = enemy_hop_to_partner;
            }
        }
    }
}

void enemy_hop_to_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    const struct BlooperParams *rec;
    const struct DiveSensor *sensor;
    u32 speed;
    u32 scale;
    u16 rise;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 len;
    s32 z;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    rec = enemy->ai.rec;
    sensor = enemy->ai.sensor;
    enemy->ai.index = rand_below(4, mt19937_next());
    speed = *(rec->hopSpeed + enemy->ai.index);
    scale = *(rec->hopLength + enemy->ai.index);
    rise = sensor->flyHeight;
    /* owner->party[...] */
    bro = enemy_target_partner(room);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    dx = DIV(dx, 0x10);
    dy = DIV(dy, 0x10);
    len = SQRT(dx * dx + dy * dy) << 4;
    dx = DIV(dx, len) * scale;
    dy = DIV(dy, len) * scale;
    z = bro->posZ + (rise << 8) - (enemy->posZ + enemy->zOffset);
    bro = enemy_target_partner(room);
    enemy_start_move_xyz(enemy, dx, dy, z, speed, (u8)1);
    obj_set_cell_coord(enemy, 0, 2);
    enemy->state = 1;
    enemy->dir = 0;
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    ai->ready = 0;
    *handler = enemy_move_axis;
}

/*
 * Enemy state: like enemy_fall_landing_step, but the fall speed is BlooperParams.fallSpeed and it always goes
 * back to enemy_move_axis.
 */
void enemy_state_step_xyz(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BlooperParams *rec;
    const struct DiveSensor *sensor;
    u8 moving;

    rec = enemy->ai.rec;
    sensor = enemy->ai.sensor;
    if (enemy->ai.ready == 0)
    {
        if (enemy->sprite->frame > 1)
        {
            enemy->state = 0;
        }
        moving = enemy_move_step_xyz(enemy);
        if (moving == 0)
        {
            /* moveDestZ: floor height, 24.8 fixed point */
            enemy->moveDestZ = sensor->dropHeight << 8;
            enemy->moveStepZ = *(rec->fallSpeed + enemy->ai.index);
            enemy->state = 1;
            enemy->dir = 0;
            enemy->ai.ready = 1;
        }
    }
    else
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->state = 0;
        }
        enemy->zOffset = enemy->zOffset - enemy->moveStepZ;
        if (enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->zOffset = enemy->moveDestZ;
            *handler = enemy_move_axis;
        }
    }
}

/* Per-frame enemy update: draws the sprite with 0x40 while ai.chasesBro is set (0x20 otherwise),
 * refreshes the "bro inside the enemy's box" bit 0 (set_box_flag_1d8), sets bit 1 when a bro has
 * state 4 (bro 0 only while bits 1 and 2 are clear) and a bro is active, clears it again once both
 * bros are at height 0, then runs the current state handler (ai.handler[0], the Ai's slot 0x148). */
void enemy_update_draw_flags(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai;
    struct Sprite *sprite;
    u8 broIdx;
    EnemyFn *stateSlot;

    ai = &enemy->ai;
    sprite = enemy->sprite;
    sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    set_box_flag_1d8(room, enemy, enemy->ai.handler);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && ((s16)room->entries[0]->action) == 4) ||
         ((s16)room->entries[1]->action) == 4) &&
        find_active_entry(room, &broIdx) != 0)
    {
        ai->chasesBro = 1;
    }
    if (room->subA->zOffset == 0 && room->subB->zOffset == 0)
    {
        ai->chasesBro = 0;
    }
    stateSlot = ai->handler;
    (*stateSlot)(room, enemy, stateSlot);
}

/* Sets ai.broInReach while the active bro stands in the enemy's home, grown by 32 pixels on each side. */
void set_box_flag_1d8(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 *sensor;
    s16 box[8];
    u8 activeSlot;
    struct FieldObj *bro;

    sensor = enemy->ai.sensor;
    if (find_active_entry(room, &activeSlot) == 0)
    {
        enemy->ai.broInReach = 0;
    }
    else
    {
        bro = *(room->entries + activeSlot);
        box[0] = *sensor * 0x10 - 0x20;
        sensor++;
        box[3] = *sensor * 0x10 - 0x20;
        sensor++;
        box[1] = *sensor * 0x10 + 0x20;
        box[2] = sensor[1] * 0x10 + 0x20;
        if (point_in_box(box, bro, 0x7FFF, 0) == 0)
        {
            enemy->ai.broInReach = 0;
        }
        else
        {
            enemy->ai.broInReach = 1;
        }
    }
}

/* Enemy state: starts a slow fall (1 px a frame, sprite mode 4). It remembers its current height
   (posZ + zOffset) in moveStartZ and picks where the fall ends (moveDestZ, compared with posZ + zOffset): with
   a 3% chance at height 0x1800, otherwise 0x2400 (36 px) below where it is now. Clears the landing
   flag (+0x1D6 bit 0), sets bit 1 and goes on in fall_landing_active. */
void enemy_start_fall(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 chance[2];
    volatile u8 *roll;
    s32 percent;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = rand_below(100, mt19937_next());
    percent = (s8) * (volatile u8 *)chance;
    if ((s8)*roll - percent < 0)
        enemy->moveDestZ = 0x1800;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 0x2400;
    enemy->moveStepZ = 0x100;
    enemy->state = 4;
    ai->ready = 0;
    ai->busy = 1;
    *handler = fall_landing_active;
}

/* Enemy state: drop the height by zspeed each frame. When the enemy touches something
 * (tileContact), or comes within 0x2D00 of the active bro's height, pick the next state:
 * chase that bro (enemy_seek_partner_axis) if ai.broInReach (the bro is inside the enemy's box,
 * see set_box_flag_1d8) and bit 1 are both set, otherwise wander (start_axis_wander_alt).
 * With no active bro the in-box flag is cleared and the fall goes on. */
void fall_landing_pick_1d8(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 broIdx;
    struct FieldObj *bro;

    enemy->zOffset = enemy->zOffset - enemy->moveStepZ;
    if ((enemy->tileContact & 1) || (enemy->tileContact & 2))
    {
        if (enemy->ai.broInReach)
        {
            if (enemy->ai.chasesBro && find_active_entry(room, &broIdx))
            {
                *handler = enemy_seek_partner_axis;
            }
            else
            {
                *handler = start_axis_wander_alt;
            }
        }
        else
        {
            *handler = start_axis_wander_alt;
        }
        return;
    }
    if (find_active_entry(room, &broIdx) == 0)
    {
        enemy->ai.broInReach = 0;
        return;
    }
    /* owner->party[broIdx] */
    bro = *(room->entries + broIdx);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + 0x2D00)
    {
        return;
    }
    if (enemy->ai.broInReach)
    {
        if (enemy->ai.chasesBro)
        {
            *handler = enemy_seek_partner_axis;
        }
        else
        {
            *handler = start_axis_wander_alt;
        }
    }
    else
    {
        *handler = start_axis_wander_alt;
    }
}

void enemy_seek_partner_axis(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 one = 1;
    u8 idx;

    if (find_active_entry(room, &idx) == 0)
    {
        enemy_wander_straight(enemy, 0x40, wanderDist);
        enemy_start_timed_move_z(enemy, height, 0, 1);
        enemy->state = 4;
        enemy->ai.ready = 0;
        enemy->ai.busy = 1;
        *handler = walk_step_z_plain;
    }
    else
    {
        struct FieldObj *bro;
        s32 dx;
        s32 dy;
        s32 scale;
        s32 zTarget;

        bro = *(room->entries + idx);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        scale = SQRT(dx * dx + dy * dy + 0x2D900000) / 0x100;
        dx = ((dx / scale) * 5) << 5;
        dy = ((dy / scale) * 5) << 5;
        zTarget = bro->posZ + bro->zOffset + 0x2000;
        enemy_start_timed_move(enemy, dx, dy, 0x28, one);
        enemy_start_timed_move_z(enemy, zTarget, 0x28, 1);
        do
        {
            enemy->state = 4;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
            enemy->ai.movesInZ = 1;
        } while (0);
        *handler = advance_and_step_z_alt;
    }
}

/* Sensor check for one enemy: its facing size is set from the flags, and while the owner has an
   active party member in its sensor box, ai.busy is set. The bit is
   cleared once both of the owner's unk200 partners are idle. Then the enemy's state handler
   runs with the owner, the enemy and its slot. */
void enemy_check_owner_box(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai;
    s16 *sensor;
    struct Sprite *sprite;
    s16 box[8];
    u8 slot;
    struct FieldObj *bro;
    s16 pixX;
    s16 pixY;
    EnemyFn *handler;

    ai = &enemy->ai;
    sensor = enemy->ai.sensor + 8;
    sprite = enemy->sprite;
    sprite->animSpeed = enemy_chases_bro(enemy) ? 0x40 : 0x20;
    set_box_flag_1d8(room, enemy, enemy->ai.handler);
    if (((!enemy_moves_in_z(enemy) && !enemy_chases_bro(enemy) && ((s16)room->entries[0]->action) == 4) ||
         ((s16)room->entries[1]->action) == 4) &&
        find_active_entry(room, &slot) != 0)
    {
        bro = *(room->entries + slot);
        pixX = enemy->posX / 0x100;
        pixY = enemy->posY / 0x100;
        box[0] = pixX - sensor[0] * 0x10;
        sensor++;
        box[3] = pixY - sensor[0] * 0x10;
        sensor++;
        box[1] = pixX + sensor[0] * 0x10;
        box[2] = pixY + sensor[1] * 0x10;
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            ai->chasesBro = 1;
        }
    }
    if (room->subA->zOffset == 0 && room->subB->zOffset == 0)
    {
        ai->chasesBro = 0;
    }
    handler = ai->handler;
    (*handler)(room, enemy, handler);
}

/* Enemy state: enemy_start_fall, but the fall goes on in fall_landing. Starts a slow fall (1 px a
   frame, sprite mode 4), remembers its current height (posZ + zOffset) in moveStartZ and picks where the
   fall ends (moveDestZ): with a 3% chance at height 0x1800, otherwise 0x2400 (36 px) below where it is
   now. Clears the landing flag (ai.ready) and sets bit 1. */
void enemy_start_fall_alt(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 chance[2];
    volatile u8 *roll;
    s32 percent;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    chance[0] = 3; /* percent */
    roll = &chance[1];
    *roll = rand_below(100, mt19937_next());
    percent = (s8) * (volatile u8 *)chance;
    if ((s8)*roll - percent < 0)
        enemy->moveDestZ = 0x1800;
    else
        enemy->moveDestZ = enemy->posZ + enemy->zOffset - 0x2400;
    enemy->moveStepZ = 0x100;
    enemy->state = 4;
    ai->ready = 0;
    ai->busy = 1;
    *handler = fall_landing;
}
