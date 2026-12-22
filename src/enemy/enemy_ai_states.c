/* Enemy AI states that track, charge at, wait for, chase and bump into the heroes, and send an
 * enemy home. */

#include "global.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/sensor.h"
#include "math/motion.h"
#include "system/ram_routines.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "text/text_window.h"
#include "enemy/enemy_motion.h"
#include "struct/stack_arg.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_entry_update.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "field/obj_tweens.h"
#include "struct/room.h"
#include "struct/map_tile.h"

struct Room;

/* Enemy state for a hovering enemy: runs its current AI handler, then (unless it is aiming at,
 * moving to or returning from a hero) bobs it up and down on a sine wave above landZ and moves
 * landZ towards the record's hover height above the ground (posZ) at the record's hover speed. */
void enemy_state_wander_run(struct Room *room, struct FieldObj *enemy)
{
    const struct ParabeanieParams *rec = enemy->ai.rec;
    EnemyFn *handler = enemy->ai.handler;
    void *next;
    u8 bobAmp;
    s32 height;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    u16 hoverHeight;
    u16 hoverSpeed;
    s32 targetHeight;

    (*handler)(room, enemy, handler);
    next = *handler;
    if (next == enemy_aim_at_partner || next == enemy_move_to_partner_3d || next == enemy_move_home_3d ||
        next == enemy_z_step_done_wait)
        return;
    bobAmp = rec->hover.bobAmp;
    height = enemy->pivotZ - enemy->posZ;
    bob = gSineTable[enemy->arcPos & 0xFF] / 0x40;
    enemy->zOffset = height + bobAmp * bob;
    /* the bob's phase advances with the sprite's frame */
    bobSpeed = enemy->arcStep;
    phaseStep = enemy->sprite->animSpeed * bobSpeed + 8;
    enemy->arcPos = ((phaseStep / 0x10) + enemy->arcPos) & 0xFF;
    hoverHeight = rec->hover.height;
    hoverSpeed = rec->hover.speed;
    targetHeight = hoverHeight << 12;
    if (enemy->pivotZ - enemy->posZ > targetHeight)
    {
        enemy->pivotZ -= hoverSpeed;
        if (enemy->pivotZ - enemy->posZ <= targetHeight)
            enemy->pivotZ = enemy->posZ + targetHeight;
    }
    else if (enemy->pivotZ - enemy->posZ < targetHeight)
    {
        enemy->pivotZ += hoverSpeed;
        if (enemy->pivotZ - enemy->posZ >= targetHeight)
            enemy->pivotZ = enemy->posZ + targetHeight;
    }
}

/* Enemy idle wait: counts the wait timer down. When it runs out, aims at the partner if one is in the
 * sensor, else restarts the wait from the record and picks a random wander time (table entries 0x14-0x17)
 * before moving on to wander at a random edge. */
void enemy_wait_then_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct ParabeanieParams *rec = enemy->ai.rec;
    u16 *timer = &enemy->ai.timer;
    s32 ticks = *timer;
    s32 next;
    u32 rnd;
    s32 pick;

    if (ticks == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            handler[0] = enemy_aim_at_partner;
            return;
        }
        next = rec->lookInterval;
    }
    else
    {
        next = ticks - 1;
    }
    *timer = next;
    if (enemy_move_step_4(enemy))
    {
        return;
    }
    rnd = mt19937_next();
    pick = rand_below(4, rnd);
    ai->waitTimer = *(wander->wait + pick);
    handler[0] = enemy_wait;
    handler[3] = enemy_wander_random_edge;
}

/* Enemy AI step: the hero has come into view. Picks a random variant (0-3), shows its aiming
 * frame, turns to face the hero in front (or the leading one) and aims
 * for the variant's aim time before enemy_move_to_partner_3d leaps. */
void enemy_aim_at_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 variant;
    u8 facing;

    /* the hero in front, or the leading one (playerSteers) */
    bro = enemy_target_partner(room);
    variant = rand_below(4, mt19937_next());
    ai->index = variant;
    enemy->state = 1;
    enemy->sprite->animSpeed = *(rec->aimAnimSpeed + ai->index);
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    obj_set_cell_coord(enemy, facing + 4, 0);
    ai->bit4 = 0; /* not ENEMY_AI_MOVING */
    ai->waitTimer = *(rec->aimTime + ai->index);
    handler[0] = enemy_move_to_partner_3d;
}

/* Enemy AI step: while aiming (timerB counts down), face the active hero; when it runs out, leap
 * in 3D at where the hero will be in 16 frames, at the variant's leap speed,
 * remembering the start spot. Once the leap is over, head back there (enemy_move_home_3d). */
void enemy_move_to_partner_3d(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;

    if (enemy->ai.waitTimer != 0)
    {
        /* the hero in front, or the leading one (playerSteers) */
        bro = enemy_target_partner(room);
        facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
        if (DIV(enemy->dir, 2) != facing)
        {
            obj_set_cell_coord(enemy, facing + 4, 0);
        }
        if (--ai->waitTimer == 0)
        {
            enemy_start_move_xyz(enemy, bro->posX + (bro->speedX << 4), bro->posY + (bro->speedY << 4),
                                 bro->posZ + bro->zOffset, *(rec->leapSpeed + ai->index), (u8)0);
            ai->homeX = enemy->posX;
            ai->homeY = enemy->posY;
            ai->homeZ = enemy->posZ;
            ai->homeZOffset = enemy->zOffset;
            ai->bit4 = 1;
        }
    }
    else if (enemy->ai.bit4)
    {
        if (enemy_move_step_xyz(enemy) == 0)
        {
            *handler = enemy_move_home_3d;
        }
    }
}

/* Enemy AI step after its wait: picks a random variant (table[variant] is the speed,
 * table[variant + 4] the sprite frame), then a random kick (table[0x18 + side]) and collides with
 * the owner's active partner in the 0x22 box via enemy_wander_to. Hands over to
 * enemy_touch_partner_or_step. */
void enemy_collide_random_kick(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s8 variant;
    s32 side;
    u16 speed;
    u16 kick;
    struct FieldObj *bro;
    struct Sprite *sprite;

    variant = rand_below(4, mt19937_next());
    enemy->state = 4;
    sprite = enemy->sprite;
    sprite->animSpeed = *(wander->animSpeed + variant);
    speed = *(wander->speed + variant);
    side = rand_below(2, mt19937_next());
    kick = *(wander->length + side);
    bro = enemy_target_partner(room);
    enemy_wander_to(room, enemy, bro, kick, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    *handler = enemy_touch_partner_or_step;
}

/* Enemy AI step: when its timer has run out and a hero touches it inside its 0x22 box on its own
 * height (or the other hero is on its height), turn to that hero (enemy_turn_to_partner); else the
 * timer restarts at the record's wait time. Meanwhile it keeps walking; once the walk ends it waits
 * a random variant's time (table[0x14..0x17]) and then kicks (enemy_collide_random_kick). */
void enemy_touch_partner_or_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *timer = &enemy->ai.timer;
    s32 left = *timer;
    struct FieldObj *bro;
    s16 box[8];
    s32 pick;
    const struct TanoombaParams *rec;

    if (left == 0)
    {
        if (find_touching_partner(room, enemy, &bro))
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (point_in_box(box, enemy, 0x7FFF, 0))
            {
                if (bro->posZ == enemy->posZ)
                {
                    handler[0] = enemy_turn_to_partner;
                    return;
                }
                if (bro != room->subB && room->subB->posZ == enemy->posZ)
                {
                    handler[0] = enemy_turn_to_partner;
                    return;
                }
            }
        }
        rec = ai->rec;
        ai->timer = rec->lookInterval;
    }
    else
    {
        *timer = left - 1;
    }
    if (enemy_move_step_2(enemy))
    {
        return;
    }
    pick = rand_below(4, mt19937_next());
    ai->waitTimer = *(wander->wait + pick);
    handler[0] = enemy_wait;
    handler[3] = enemy_collide_random_kick;
}

/* Enemy AI step: turn to face the active hero (the 8-way direction to it, halved to the
 * sprite's 4-way facing), pick a random variant, show its frame and set its wait time, then
 * play the sprite and hand over to enemy_wait_sprite_timer. */
void enemy_turn_to_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;
    s32 pick;
    u32 zero;
    u16 wait;
    u16 *variant;

    bro = enemy_target_partner(room);
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    if (DIV(enemy->dir, 2) != facing)
    {
        obj_set_cell_coord(enemy, facing, 0);
    }
    pick = rand_below(4, mt19937_next());
    variant = &ai->index;
    zero = 0;
    *variant = pick;
    wait = *(rec->noticeTime + *variant);
    ai->waitTimer = wait;
    enemy->state = 1;
    enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + *variant);
    obj_load_record(enemy->sprite, 3, -1, NULL, zero);
    sprite_step_e6a0(enemy->sprite);
    *handler = enemy_wait_sprite_timer;
}

/* Starts an enemy's walk that follows a partner: loads the walk animation, picks the partner from
 * the owner's active entry, starts the move toward it, and saves the start position in the AI
 * block for the leap. Then the AI goes on with enemy_partner_walk_step. */
void enemy_start_partner_walk(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u16 wait;
    u16 speed;

    wait = *(rec->walkTime + enemy->ai.index);
    enemy->ai.waitTimer = wait;
    obj_load_record(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->sprite->animSpeed = *(rec->walkAnimSpeed + enemy->ai.index);
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->state = 1;
    bro = enemy_target_partner(room);
    enemy->state = 1;
    obj_load_record(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    speed = *(rec->walkSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, (u8)0);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    ai->ready = 0;
    ai->bit4 = 0;
    *handler = enemy_partner_walk_step;
}

/* Enemy AI step for a walk that follows a partner: while a walk is under way it waits for the
 * sprite's animation and then re-aims; otherwise, when its timer runs out, it picks a hero (or
 * the group's target) on its level, aims at it and walks to it. It goes home when it has left
 * its area or has no partner to walk to. Between walks it steps its position. */
void enemy_partner_walk_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 activeIdx;
    s16 box[8];
    u16 facing;
    u32 speed;
    u8 relative;
    s32 inBox;

    if (enemy->ai.ready)
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            if (--enemy->ai.waitTimer == 0)
            {
                enemy->ai.waitTimer = (s8) * (rec->walkTime + enemy->ai.index);
                enemy->state = 3;
                obj_set_cell_coord(enemy,
                                   UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2), 0);
                ai->ready = 0;
            }
        }
        return;
    }
    if (--enemy->ai.waitTimer == 0)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        inBox = point_in_box(box, enemy, 0x7FFF, 0);
        if (!inBox)
        {
            *handler = enemy_start_return_home;
            return;
        }
        if (find_active_entry(room, &activeIdx) == 0)
        {
            *handler = enemy_start_return_home;
            return;
        }
        bro = *(room->entries + activeIdx);
        if (bro->posZ != enemy->posZ)
        {
            if (bro != room->subB && room->subB->posZ != enemy->posZ)
            {
                *handler = enemy_start_return_home;
                return;
            }
            bro = room->subB;
        }
        if (ai->bit4)
        {
            enemy->state = 3;
            obj_set_cell_coord(enemy, UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2),
                               0);
            speed = *(rec->dashSpeed + ai->index);
        }
        else
        {
            enemy->state = 1;
            obj_load_record(enemy->sprite, 3, -1, NULL, 0);
            sprite_step_e6a0(enemy->sprite);
            speed = *(rec->walkSpeed + ai->index);
        }
        facing = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        relative = 0;
        enemy->heading = facing;
        enemy_start_move(enemy, bro->posX + (bro->speedX << 4), bro->posY + (bro->speedY << 4), speed,
                         relative);
        ai->bit4 = !ai->bit4;
        ai->waitTimer = *(rec->walkTime + ai->index);
    }
    enemy_move_step_5(enemy);
}

struct FieldObj;

struct Room;

/* Sends the enemy back to its home point (where enemy_engage_setup saved it): mode 4, sprite
 * frame homeAnimSpeed, angle02 and its cell turned towards home, and a move there at speed
 * homeSpeed; enemy_wait_after_step_b takes over when it arrives. */
void enemy_start_return_home(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *home = &enemy->ai;
    const struct TanoombaParams *rec = enemy->ai.rec;
    u32 cell;
    u16 speed;
    u8 zero = 0;

    enemy->state = 4;
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + enemy->ai.index);
    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    /* eight-way facing towards home, -1 when already there */
    cell = DIV(vector_dir8(home->homeX - enemy->posX, home->homeY - enemy->posY), 2);
    obj_set_cell_coord(enemy, cell, 0);
    speed = *(rec->homeSpeed + home->index);
    enemy_start_move(enemy, home->homeX, home->homeY, speed, zero);
    *handler = enemy_wait_after_step_b;
}

/* find_touching_partner as enemy_idle_handler has it inlined: the active partner, if it is inside
 * the enemy's 0x11 x 0x1C box. */
static inline u8 touching_partner(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 idx;
    s16 box[8];
    struct FieldObj *bro;

    if (!find_active_entry(room, &idx))
    {
        return 0;
    }
    bro = *(room->entries + idx);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!(u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
    {
        return 0;
    }
    if (out)
    {
        *out = bro;
    }
    return 1;
}

/* Picks one of four random collide reactions (frame, speed, one of two kicks, push offsets),
 * from the ROM record when ai.bit4 is set (mode 2, cells +4) or from the actor's own
 * table otherwise (mode 4), knocks the actor back off the active partner (or the default one
 * playerSteers picks), turns its cell to its facing and goes on to enemy_idle_handler. */
void enemy_collide_then_idle(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BobOmbParams *rec = enemy->ai.rec;
    u32 speed;
    u16 kick;
    s8 offX;
    s8 offY;
    s8 cellOffset;
    struct FieldObj *bro;
    s32 cell;

    enemy->ai.index = rand_below(4, mt19937_next());
    if (enemy->ai.bit4)
    {
        enemy->state = 2;
        enemy->sprite->animSpeed = *(rec->hoverAnimSpeed + enemy->ai.index);
        speed = *(rec->hoverMoveSpeed + enemy->ai.index);
        kick = *(rec->hoverLength + rand_below(2, mt19937_next()));
        offX = rec->hoverStepXChance;
        offY = rec->hoverStepYChance;
        cellOffset = 4;
    }
    else
    {
        enemy->state = 4;
        enemy->sprite->animSpeed = *(wander->animSpeed + enemy->ai.index);
        speed = *(wander->speed + enemy->ai.index);
        kick = *(wander->length + rand_below(2, mt19937_next()));
        offX = enemy->ai.params.wander.stepXChance;
        offY = enemy->ai.params.wander.stepYChance;
        cellOffset = 0;
    }
    bro = enemy_target_partner(room);
    enemy_wander_to(room, enemy, bro, kick, speed, offX, offY, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    // facing / 2
    cell = DIV(enemy->dir, 2);
    obj_set_cell_coord(enemy, cell + cellOffset, 0);
    *handler = enemy_idle_handler;
}

/* Enemy idle: counts its idle timer down; a partner standing at its height starts an engage. Otherwise, when
 * the countdown ends and the random roll passes, it starts walking (or the other way round when the walk
 * timer is up), and between those it stays idle with a new wait picked from the enemy's table. */
void enemy_idle_handler(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *home = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BobOmbParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u32 cell;

    if (!home->bit4)
    {
        if (home->timer == 0)
        {
            if (touching_partner(room, enemy, &bro))
            {
                if (bro->posZ == enemy->posZ)
                {
                    *handler = enemy_engage_setup;
                    return;
                }
                if (bro != room->subB && room->subB->posZ == enemy->posZ)
                {
                    *handler = enemy_engage_setup;
                    return;
                }
            }
            home->timer = ((const struct BobOmbParams *)home->rec)->lookInterval;
        }
        else
        {
            home->timer--;
        }
    }
    if (home->bit4)
    {
        if (--home->waitTimer == 0)
        {
            enemy->state = 2;
            cell = DIV(enemy->dir, 2);
            obj_set_cell_coord(enemy, cell, 0);
            home->homeZOffset = rec->hoverTime;
            home->bit4 = 0;
            *handler = enemy_begin_motion;
            return;
        }
    }
    else if (home->homeZOffset != 0)
    {
        home->homeZOffset--;
    }
    if (enemy_move_step_4(enemy))
        return;
    if (!home->bit4 && home->homeZOffset == 0 && (u8)rand_below(100, mt19937_next()) < rec->hoverChance)
    {
        enemy->state = 2;
        cell = DIV(enemy->dir, 2);
        obj_set_cell_coord(enemy, cell + 4, 0);
        home->bit4 = 1;
        *handler = enemy_begin_motion;
    }
    else if (home->bit4)
    {
        *handler = enemy_collide_then_idle;
    }
    else
    {
        home->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        handler[0] = enemy_wait;
        handler[3] = enemy_collide_then_idle;
    }
}

/*
 * Starts an enemy's charge: picks the active partner (or the default one playerSteers picks),
 * sets mode 1 and animSpeed to noticeAnimSpeed, turns towards the partner, waits noticeTime
 * frames (timerB) and saves where it stands as its home point. enemy_charge_handler takes over.
 */
void enemy_engage_setup(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *home = &enemy->ai;
    const struct BobOmbParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 wait;

    bro = enemy_target_partner(room);
    enemy->state = 1;
    enemy->animSpeed = *(rec->noticeAnimSpeed + home->index);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
    wait = *(rec->noticeTime + home->index);

    home->waitTimer = wait;
    home->homeX = enemy->posX;
    home->homeY = enemy->posY;
    *handler = enemy_charge_handler;
}

/* Enemy charge state. While timerB counts down the enemy waits; when it runs out it faces the
 * active partner and charges at where the partner will be in 20 frames (or sways, with no
 * partner). Once the move ends, an enemy still inside its own 0x12 box waits homeWait
 * frames and collides, otherwise it returns home. */
void enemy_charge_handler(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 zero = 0;
    struct FieldObjAi *home = &enemy->ai;
    const struct BobOmbParams *rec = enemy->ai.rec;
    s16 box[8];
    u8 partnerIdx;
    struct FieldObj *bro;
    u16 speed;

    if (enemy->ai.waitTimer != 0)
    {
        s32 left = enemy->ai.waitTimer - 1;

        enemy->ai.waitTimer = left;
        if ((left << 16) != 0)
        {
            return;
        }
        if (!find_active_entry(room, &partnerIdx))
        {
            handler[0] = enemy_sway_then_check;
            return;
        }
        bro = *(room->entries + partnerIdx);
        enemy->state = 1;
        enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
        obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
        speed = *(rec->chargeSpeed + home->index);
        enemy_start_move(enemy, bro->posX + bro->speedX * 20, bro->posY + bro->speedY * 20, speed, zero);
        return;
    }
    if (!enemy_move_step_5(enemy))
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            enemy->ai.waitTimer = *(rec->homeWait + home->index);
            handler[0] = enemy_wait;
            handler[3] = enemy_start_stroll;
            handler[1] = enemy_collide_then_idle;
        }
        else
        {
            handler[0] = contact_states_enemy_return_home;
        }
    }
}

/* Enemy sway state (a charge with no partner): the sprite frame follows swayPhase, which advances
 * by swayStep each frame. When timerB runs out it sets mode 1 and turns its cell to its facing;
 * an enemy still inside its own 0x22 box then wanders and collides, otherwise it returns home. */
void enemy_sway_then_check(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];

    enemy->sprite->animSpeed = DIV((s16)enemy->scaleXStart, 0x100);
    enemy->scaleXStart += enemy->scaleXStep;
    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = 1;
        /* facing / 2 */
        obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            handler[0] = enemy_start_stroll;
            handler[1] = enemy_collide_then_idle;
        }
        else
        {
            handler[0] = contact_states_enemy_return_home;
        }
    }
}

/* Sends the enemy back to its home point after a charge or sway that left its box: like
 * enemy_start_return_home, but with sprite speed homeAnimSpeed and move speed homeSpeed
 * and enemy_wait_after_step taking over when it arrives. */
void contact_states_enemy_return_home(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *home = &enemy->ai;
    const struct BobOmbParams *rec = enemy->ai.rec;
    u32 cell;
    u16 speed;
    u8 zero = 0;

    enemy->state = 4;
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + enemy->ai.index);
    enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
    /* eight-way facing towards home, -1 when already there */
    cell = DIV(vector_dir8(home->homeX - enemy->posX, home->homeY - enemy->posY), 2);
    obj_set_cell_coord(enemy, cell, 0);
    speed = *(rec->homeSpeed + home->index);
    enemy_start_move(enemy, home->homeX, home->homeY, speed, zero);
    *handler = enemy_wait_after_step;
}

/* Runs when the enemy's walk home is done: loads homeWait into
 * timerB and sets the next states to enemy_wait, enemy_collide_then_idle and enemy_start_stroll. */
void enemy_wait_after_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = enemy_collide_then_idle;
    }
}

/* First step of an enemy's motion: starts motion mode 2 with hoverHeight and riseSpeed,
   advances its axes, clears flags1D6 bit0, and makes enemy_start_motion_if_free the next handler. */
void enemy_begin_motion(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    obj_set_motion_a_08046AA4(enemy, 2, 0, rec->hoverHeight, rec->riseSpeed);
    obj_advance_axes(enemy);
    enemy->ai.ready = 0;
    handler[0] = enemy_start_motion_if_free;
}

/* Contact-state handler that sends an enemy back to idle: sets bit 4 of its flags33E, resets its record
 * fields, clears its timer, ai.bit4 and homeDz, then runs enemy_run with enemy_collide_then_idle as
 * the handler. */
void contact_states_enemy_reset_idle(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.bit4 = 0;
    enemy->ai.homeZOffset = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_collide_then_idle;
}

/* Looks up the owner's active entry and tests its oriented box against ent's box (format 0x11,
   offset 0x1C). Returns 1 and stores the entry in *out when they touch (out may be NULL), else 0. */
u8 find_touching_partner(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 activeIdx;
    s16 box[8];
    struct FieldObj *bro;

    if (!find_active_entry(room, &activeIdx))
    {
        return 0;
    }
    bro = *(room->entries + activeIdx);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if (!(u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
    {
        return 0;
    }
    if (out)
    {
        *out = bro;
    }
    return 1;
}

/* Runs once the enemy's step has ended (enemy_move_step_5 returns 0): starts its wait timer from
 * homeWait, and sets the next handlers (out[0], out[1], out[3]) for the wait. */
void enemy_wait_after_step_b(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TanoombaParams *rec = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = enemy_collide_random_kick;
    }
}

/* Wait state for an enemy: once its animation has ended, counts down ai.waitTimer (the frames left to wait).
 * When the count reaches zero, the enemy's next handler becomes enemy_start_partner_walk. */
void enemy_wait_sprite_timer(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        if (--enemy->ai.waitTimer == 0)
        {
            handler[0] = enemy_start_partner_walk;
        }
    }
}

/* Contact-state handler that sends an enemy to the random kick: sets bit 4 of its flags33E, resets its
 * record fields, then runs enemy_run with enemy_collide_random_kick as the handler. Unlike
 * contact_states_enemy_reset_idle it leaves the timer and homeDz alone. */
void enemy_reset_state_b(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_collide_random_kick;
}

void enemy_z_step_done_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParabeanieParams *rec = enemy->ai.rec;
    u8 done = enemy_move_step_xyz(enemy);

    /* A fall or hop step that has run out of steps: land at the current height,
       start the wait timer from the record, and queue the timer, wander-start
       and random-edge states. */
    if (!done)
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = done;
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = enemy_wander_random_edge;
    }
}

void enemy_move_home_3d(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParabeanieParams *rec = enemy->ai.rec;
    u16 speed;
    u8 relative;

    /* Walks an enemy back to its home spot in 3D: sets its sprite frame from the
       record, starts the move at the record's speed, then waits for it to finish. */
    enemy->sprite->animSpeed = *(rec->homeAnimSpeed + enemy->ai.index);
    speed = *(rec->homeSpeed + enemy->ai.index);
    relative = 0;
    enemy_start_move_xyz(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset,
                         speed, relative);
    handler[0] = enemy_z_step_done_wait;
}

void enemy_wander_random_edge(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    /* Starts a wander to a random edge of the box: picks a speed and a step count from the enemy's
       table at random, walks to the edge with them, then moves on to enemy_wait_then_wander. */
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = *(wander->speed + distIdx);
    s32 stepsIdx = rand_below(2, mt19937_next());

    enemy_wander_straight(enemy, *(wander->length + stepsIdx), speed);
    handler[0] = enemy_wait_then_wander;
}

/* Starts an enemy wandering: marks it (startsWithBody), reloads its record fields, lands it at
   its current Z plus dz, takes the record's hop step and sends it to the wander-run state. */
void enemy_start_wander_setup(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParabeanieParams *rec = enemy->ai.rec;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = rec->hover.bobSpeed;
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_state_wander_run;
    enemy->ai.handler[0] = enemy_wander_random_edge;
}

/* Picks one of the record's four variants at random and loads its sprite frame and wait timer. */
void enemy_rand_setup(struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *rec = ai->rec;

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(rec->followAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = *(((const struct LakipeaParams *)ai->rec)->wait + enemy->ai.index);
    enemy->ai.handler[0] = lakipea_wait_throw;
}

/* Returns 1 if target is behind one of ent's barriers, else 0. */
u8 enemy_sensor_hit(struct FieldObj *enemy, struct FieldObj *target)
{
    const struct SharpeaSensor *sensor = enemy->ai.sensor;
    u8 boxCount = sensor->barrierCount;
    u8 i;
    s16 box[8];

    for (i = 0; i < boxCount; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[i]));
        if (point_in_box(box, target, 0x7FFF, 0))
        {
            return 1;
        }
    }
    return 0;
}

/* Idle state for an enemy sibling: does nothing, and waits until the sibling's jump is run from
 * sharpea_fly. */
void enemy_sibling_noop_state(void)
{
}

/* Activates an enemy: resets its record fields, clears allowsActions and sets savedSolidToBros, zeroes
 * its timer, links its sprite, sets its mode to 1 and loads sprite record 3, then starts it in the run
 * state with sharpea_fly as its handler. */
void enemy_activate(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    enemy->savedSolidToBros = 1;
    enemy->ai.timer = 0;
    obj_set_sprite_link(enemy, 1);
    enemy->state = 1;
    obj_load_record(enemy->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = sharpea_fly;
}

/* Puts the enemy back to its reset state: sets startsWithBody, clears its record fields and timer, then
 * runs enemy_run as its state and sharpea_start_wander as its handler. */
void enemy_reset_timer(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = sharpea_start_wander;
}

/* One frame of a fall: gravity adds 0x100 to the vertical speed dz. Once the enemy's height reaches
 * its target height (tgtZ), it switches to paratroopea_run and sets the first handler slot to
 * paratroopea_start_wander. */
void enemy_fall_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->zOffset += 0x100;
    if (enemy->posZ + enemy->zOffset >= enemy->moveDestZ)
    {
        enemy->ai.state = paratroopea_run;
        handler[0] = paratroopea_start_wander;
    }
}

/* Landing: reloads the enemy's sprite record at its current animation (cell 2), steps the sprite once,
   clears the vertical speed, and makes enemy_partner_in_box_check the next handler. */
void enemy_land_reload_sprite(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    obj_load_record(enemy->sprite, enemy->sprite->anim, 2, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->zOffset = 0;
    handler[0] = enemy_partner_in_box_check;
}

/* Once the enemy has finished stepping, it waits: when enemy_move_step_5 reports no move left, it sets
 * the wait timer from homeWait and installs enemy_wait (the countdown), with
 * paratroopea_start_wander and enemy_start_stroll as the next states. */
void enemy_wait_after_step_c(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParatroopeaParams *rec = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = paratroopea_start_wander;
    }
}

/* Runs once the fall is over (enemy_move_step_xyz returns 0): ent lands at posZ + dz. If ent is inside its own
 * 0x22 box it starts wandering, followed by the kick. Otherwise it heads home. */
void enemy_after_fall_check_box(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];
    u8 moving = enemy_move_step_xyz(enemy);

    if (!moving)
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            handler[0] = enemy_start_stroll;
            handler[1] = paratroopea_start_wander;
        }
        else
        {
            handler[0] = paratroopea_start_return;
        }
    }
}

/* One frame of a hop's fall: the height drops by the fall speed (dz) and the speed grows by the acceleration
   while the actor is still in the air. When the fall timer (behavior timerB) runs out, the motion bit
   (unk33E_3) is cleared and the next state, out[1], becomes the current one, out[0]. */
void enemy_hop_fall_then_next(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *behavior = &enemy->ai;

    if (enemy->zOffset > 0)
    {
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->zOffset <= 0)
        {
            enemy->zOffset = 0;
        }
        else
        {
            enemy->moveStepZ += enemy->gravity;
        }
    }
    if (--behavior->waitTimer == 0)
    {
        enemy->u.enemy.unk33E_3 = 0;
        handler[0] = handler[1];
    }
}

/* Runs each frame of an xyz move. When enemy_move_step_xyz reports the move is over, the next state
 * becomes paratroopea_start_strike. */
void enemy_xyz_step_done(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (!enemy_move_step_xyz(enemy))
    {
        *handler = paratroopea_start_strike;
    }
}

/* Finds the active bro and stores them in *out (if it is not NULL). Returns 1 if they are in the enemy's
 * sight. */
u8 find_partner_in_box(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
{
    u8 slot;
    s16 box[8];
    struct FieldObj *bro;

    if (!find_active_entry(room, &slot))
    {
        return 0;
    }
    bro = *(room->entries + slot);
    if (out)
    {
        *out = bro;
    }
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* If the actor is outside its home
 * and it can't step there, returns without changing *out; otherwise sets out[0] to troopea_start_wander. */
void enemy_box_point_then_collide(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (!point_in_box(box, enemy, box[4], box[5]) && enemy_move_step_5(enemy))
    {
        return;
    }
    handler[0] = troopea_start_wander;
}

/* Dash towards the owner's target: remember the current position as home, then start a move
   that leads the target by its velocity (vx/vy, scaled by 16). Next state: the box check after the step. */
void enemy_dash_to_owner_target(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro = room->subA;
    u16 speed;

    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    speed = *(((const struct TroopeaParams *)ai->rec)->dashSpeed + ai->index);
    enemy_start_move(enemy, bro->posX + (bro->speedX << 4), bro->posY + (bro->speedY << 4), speed, (u8)0);
    *handler = enemy_after_step_box_check;
}

/* Once the sprite's flag 0x8 (bit 3 of flags12) is set, sets the actor's scale to 0x600, clears
 * its mode bit 0 and moves on to troopea_ready_dash. */
void enemy_wait_sprite_flag_then_load(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->boxHeight = 0x600;
        enemy->state = 0;
        handler[0] = troopea_ready_dash;
    }
}

/* Collide callback that sends an enemy back to its run state: sets startsWithBody, reloads its record
 * fields, clears its timer, then makes enemy_run the state and troopea_start_wander the handler. */
void enemy_reset_collide(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = troopea_start_wander;
}

/* Empty handler for entity mode 46: does nothing. */
void entity_mode_46_noop(void)
{
}

/* Gives an enemy its default behaviour: a 30-frame wait (timerB), enemy_wait as its per-frame handler,
   enemy_start_stroll as its prep step, speed2 0x200, and enemy_start_wander_rush as its callback. */
void enemy_set_default_handlers(void *room, struct FieldObj *enemy)
{
    enemy->ai.waitTimer = 0x1E;
    enemy->ai.handler[0] = enemy_wait;
    enemy->ai.prep = enemy_start_stroll;
    enemy->moveSpeed = 0x200;
    enemy->ai.nextHandler = enemy_start_wander_rush;
}

/* When the enemy is not busy: the first call starts its motion (mode 2, speed fallSpeed) and sets
 * ai.ready. Once it is set, the next call sets the wait timer (landWait) and hands
 * the enemy over to enemy_collide_then_idle through nextState. */
void enemy_start_motion_if_free(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    if (!enemy->ai.ready)
    {
        if (!obj_flags_2b5_30_set(enemy))
        {
            obj_set_motion_a_08046AA4(enemy, 2, 0, 0x100, rec->fallSpeed);
            obj_advance_axes(enemy);
            enemy->ai.ready = 1;
        }
    }
    else if (!obj_flags_2b5_30_set(enemy))
    {
        enemy->ai.waitTimer = rec->landWait;
        handler[0] = enemy_collide_then_idle;
    }
}

/* If the owner's active partner stands inside the enemy's sensor box, sets *out to
 * paratroopea_take_off so the enemy turns to face it. */
void enemy_partner_in_box_check(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 activeIdx;
    s16 box[8];
    struct FieldObj *bro;

    if (find_active_entry(room, &activeIdx))
    {
        bro = *(room->entries + activeIdx);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct SharpeaSensor, barriers[0]));
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            handler[0] = paratroopea_take_off;
        }
    }
}

/*
 * Picks the enemy's next handlers once its step has finished. handlers[0] ticks it and handlers[3]
 * waits for its frame. The box of the enemy's own record is checked against the enemy: inside, it
 * wanders or collides at random, outside, it aims and starts a move.
 */
void enemy_after_step_box_check(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];

    if (!enemy_move_step_5(enemy))
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = ((const struct TroopeaParams *)enemy->ai.rec)->homeWait[0];
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            handler[0] = enemy_wait;
            handler[3] = enemy_load_frame_wait;
            handler[2] = enemy_start_stroll;
            handler[1] = troopea_start_wander;
        }
        else
        {
            handler[0] = enemy_wait;
            handler[3] = enemy_load_frame_wait;
            handler[2] = troopea_start_return;
        }
    }
}

/* Sets the enemy's frame from its record (byte at index + 0x32), sets its mode field0 and the sprite's
   flags12 field1 to 1, loads animation 5 on the sprite, and makes enemy_sprite_scale_check the next
   handler. */
void enemy_load_frame_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->sprite->animSpeed = *(rec->shrinkAnimSpeed + enemy->ai.index);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj_load_record(enemy->sprite, 5, 0, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    handler[0] = enemy_sprite_scale_check;
}

/* Handler that waits for the enemy's sprite to grow past scale point 0x18F (sprite unk2C). Then the
 * enemy takes scale 0x1200, loads animation 7, goes back to mode 0, and hands over to the handler
 * queued in slot 2 (handlers[0] = handlers[2]). */
void enemy_sprite_scale_check(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->animTime > 0x18F)
    {
        enemy->boxHeight = 0x1200;
        obj_load_record(enemy->sprite, 5, 7, NULL, 0);
        sprite_step_e6a0(enemy->sprite);
        enemy->state = 0;
        handler[0] = handler[2];
    }
}

/* AI state: runs the current handler, then checks whether the owner's active hero is inside the
 * enemy's detection box (rec->detectBox). If so, the enemy goes through enemy_enter_next_state on to
 * enemy_contact_state_handler. */
void enemy_contact_check_state(struct Room *room, struct FieldObj *enemy)
{
    u8 heroIdx;
    struct FieldObj *bro;
    const struct SpinyParams *rec;

    enemy->ai.handler[0](room, enemy, &enemy->ai.handler[0]);
    if (!find_active_entry(room, &heroIdx))
    {
        return;
    }
    bro = *(room->entries + heroIdx);
    rec = enemy->ai.rec;
    {
        s16 box[8];

        rec = enemy->ai.rec;
        ENEMY_BOX_TO_PIXELS(box, rec->sight);
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
        {
            enemy->ai.state = enemy_enter_next_state;
            enemy->ai.nextState = enemy_contact_state_handler;
        }
    }
}

/* AI state: runs the current handler, and once it reports done (ai.ready) checks whether the
 * owner's active hero touches the contact box in the enemy's record (bytes 0x36..0x3B, in 16ths).
 * Touching: runs enemy_run_handler_advance with enemy_start_dash as handler, then goes on to
 * enemy_enter_contact_state; otherwise enters enemy_enter_contact_state on the next frame. */
void enemy_contact_state_handler(struct Room *room, struct FieldObj *enemy, EnemyFn *out)
{
    struct FieldObjAi *ai = &enemy->ai;
    EnemyFn *handler = &enemy->ai.handler[0];
    u8 heroIdx;
    struct FieldObj *bro;

    (*handler)(room, enemy, handler);
    if (!enemy->ai.ready)
    {
        return;
    }
    if (find_active_entry(room, &heroIdx))
    {
        s16 box[8];

        bro = *(room->entries + heroIdx);
        enemy_edges_to_pixels(box, &((const struct SpinyParams *)enemy->ai.rec)->attack.x0);
        if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
        {
            enemy->ai.state = enemy_run_handler_advance;
            enemy->ai.nextState = enemy_enter_contact_state;
            *handler = enemy_start_dash;
            enemy->ai.handler[1] = enemy_start_dash;
            return;
        }
    }
    ai->state = enemy_enter_contact_state;
}

/* AI state: runs the enemy's current handler, then moves to its next state (stateNext) once the handler
 * is done: ai.ready set, or bits 2 and 3 both set. Otherwise the enemy stays in this state. */
void enemy_run_handler_advance(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.handler[0](room, enemy, &enemy->ai.handler[0]);
    if (enemy->ai.ready || (enemy->ai.bit2 & enemy->ai.bit3))
    {
        enemy->ai.state = enemy->ai.nextState;
    }
}

/* AI state the enemy enters after the contact check: loads the parameters of the chase, makes nextState the
 * current state, has the enemy pick random targets, puts it on cell 4 and runs the new state at once. */
void enemy_enter_next_state(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct SpinyParams, chaseGroups));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    obj_set_cell_coord(enemy, 4, 0);
    enemy->ai.state(room, enemy);
}

/* AI state entered when a contact check starts again (see enemy_contact_state_handler). Loads record
 * fields 0 and the hit-box words, sets mode field0 to 3, makes enemy_contact_check_state the current
 * state with enemy_start_wander_move as its handler, then runs that state at once. */
void enemy_enter_contact_state(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->state = 3;
    enemy->ai.state = enemy_contact_check_state;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    enemy_contact_check_state(room, enemy);
}

/* Sets startsWithBody and moveStopsAtObjs on the enemy, then enters its contact state. */
void enemy_mark_and_enter_contact(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    enemy_enter_contact_state(room, enemy);
}

/* AI state: if the active bro stands in the enemy's zone, the enemy engages: it loads its parameters, gets a
 * shadow and starts enemy_run_until_ready with enemy_end_countdown as handler, going on to
 * enemy_setup_wait. */
void enemy_contact_engage(struct Room *room, struct FieldObj *enemy)
{
    u8 heroIdx;
    struct FieldObj *bro;
    EnemyFn state;

    if (!find_active_entry(room, &heroIdx))
    {
        return;
    }
    bro = *(room->entries + heroIdx);
    {
        s16 box[8];
        const struct HuntSensor *sensor = enemy->ai.sensor;
        s32 edge;

        box[0] = ((edge = sensor->zone.left) << 4) + 8;
        box[3] = ((edge = sensor->zone.top) << 4) + 8;
        box[1] = ((edge = sensor->zone.right) << 4) + 8;
        box[2] = ((edge = sensor->zone.bottom) << 4) + 8;
        if (!point_in_box(box, bro, 0x7FFF, 0))
        {
            return;
        }
    }
    enemy_load_packed_wander(enemy, 0);
    enemy->shadowKind = 1;
    enemy->followsFloor = 1;
    enemy->zOffset += 1;
    enemy->activeOffscreen = 1;
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    enemy->ai.state = state = enemy_run_until_ready;
    enemy->ai.nextState = enemy_setup_wait;
    enemy->ai.handler[0] = enemy_end_countdown;
    enemy->ai.handler[1] = enemy_end_countdown;
    state(room, enemy);
}

/* Once the sprite's animation is over: picks one of the four moods at random for the speeds and starts
 * moving to the point next of its sensor. enemy_check_flags then runs the move. */
void pestnut_start_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 tileX;
    s32 tileY;
    s32 tileZ;
    if (enemy->sprite->flags.bits.animDone)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;
        const struct HuntSensor *sensor = enemy->ai.sensor;
        struct Sprite *sprite;
        u32 move;
        u16 offset;

        enemy->state = 3;
        move = rand_below(4, mt19937_next());
        sprite = enemy->sprite;
        offset = move;
        sprite->animSpeed = enemy->animSpeed = enemy->ai.params.wander.animSpeed[offset];
        enemy->moveSpeed = wander->speed[offset];
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        tileX = sensor->nextX;
        enemy->ai.vecX = tileX << 4;
        tileY = sensor->nextY;
        enemy->ai.vecY = tileY << 4;
        tileZ = sensor->nextFloor;
        enemy->ai.floorHeight = tileZ << 4;
        enemy_start_straight_move(enemy, 1, enemy->ai.vecX << 8, enemy->ai.vecY << 8);
        enemy_straight_move_step(enemy);
        *handler = enemy_check_flags;
    }
}

/*
 * Wait state (enemy_setup_wait): runs the movement handler and counts ai.timer down. Once it is 0,
 * if the active party member stands inside the enemy's zone (sensor) and overlaps its hit box
 * (HuntParams.sight), the enemy spots it: enemy_enter_queued_state, then enemy_chase_owner_step.
 */
void enemy_wait_spot_owner(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *handler = enemy->ai.handler;
    const struct HuntParams *rec;
    u8 activeIdx;

    (*handler)(room, enemy, handler);
    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &activeIdx) != 0)
        {
            const struct HuntSensor *zone = enemy->ai.sensor;
            struct FieldObj *bro = *(room->entries + activeIdx);
            s16 box[8];
            s32 tile;

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            box[0] = ((tile = zone->nextZone.left) << 4) + 8;
            box[3] = ((tile = zone->nextZone.top) << 4) + 8;
            box[1] = ((tile = zone->nextZone.right) << 4) + 8;
            box[2] = ((tile = zone->nextZone.bottom) << 4) + 8;
            if (point_in_box(box, bro, 0x7FFF, 0) != 0)
            {
                rec = enemy->ai.rec;
                ENEMY_BOX_TO_PIXELS(box, rec->sight);
                if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
                {
                    enemy->ai.state = enemy_enter_queued_state;
                    enemy->ai.nextState = enemy_chase_owner_step;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

// Chase step, set by enemy_wait_spot_owner once the enemy has spotted a bro: turns the
// enemy toward the active bro (one of 8 directions), runs its movement handler (0x1A0),
// and when bit 0 of 0x1D6 is set checks the bro again. Inside the sensor area and the
// record's attack box (HuntParams.attack) it engages (enemy_engage); otherwise it gives up and
// goes back to waiting (enemy_setup_wait).
void enemy_chase_owner_step(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 leadIdx;
    struct FieldObj *bro;
    s32 dir;
    EnemyFn *handler;

    if (find_active_entry(room, &leadIdx) == 0)
    {
        leadIdx = room->leader;
    }
    bro = *(room->entries + leadIdx);
    dir = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (dir != enemy->dir)
    {
        obj_set_stage(enemy, dir);
    }
    handler = ai->handler;
    (*handler)(room, enemy, handler);
    if (ai->ready)
    {
        const struct HuntSensor *sensor = ai->sensor;
        s16 box[8];
        s32 sv;

        bro = *(room->entries + leadIdx);
        box[0] = ((sv = sensor->nextZone.left) << 4) + 8;
        box[3] = ((sv = sensor->nextZone.top) << 4) + 8;
        box[1] = ((sv = sensor->nextZone.right) << 4) + 8;
        box[2] = ((sv = sensor->nextZone.bottom) << 4) + 8;
        if (point_in_box(box, bro, 0x7FFF, 0) != 0)
        {
            const s8 *attackBox = &((const struct HuntParams *)ai->rec)->attack.x0;

            enemy->state = 3;
            box[0] = *attackBox << 4;
            attackBox++;
            box[2] = *attackBox << 4;
            attackBox++;
            box[4] = *attackBox << 4;
            attackBox++;
            box[1] = *attackBox << 4;
            attackBox++;
            box[3] = *attackBox << 4;
            attackBox++;
            box[5] = *attackBox << 4;
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                ai->state = enemy_run_until_ready;
                ai->nextState = enemy_setup_wait;
                *handler = enemy_engage;
                return;
            }
        }
        ai->state = enemy_setup_wait;
    }
}

/* Puts the enemy to rest: marks it (startsWithBody, hidesBodyForBattle), clears its record fields and its
 * timer, resets its body's state bits (allowsActions off, bit 3 on, bits 5-6 off; mode unk214 = 0;
 * blockedByOpenTop off; the 3-bit field at bits 15-17 of the word at +0x20C = 1; hasShadow on),
 * unlinks the body's sprite and deactivates it. The AI then runs enemy_run with
 * chuck_guy_start_wander as its movement handler. */
void enemy_go_dormant(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;

    enemy->u.enemy.startsWithBody = 1;

    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;
    body->allowsActions = 0;
    body->state = 0;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 1;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = 1;
    body->hasShadow = 1;
    obj_set_sprite_link(body, 0);
    obj_set_active(body, 0);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = chuck_guy_start_wander;
}

/* Picks a random direction for an idle enemy: checks for a collision with the partner,
   turns the enemy to face where it goes, puts it on the matching grid cell and switches
   it to enemy_walk. */
void chuck_guy_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 side;
    struct FieldObj *bro;
    u16 speed;
    s32 facing;
    u32 cell;

    side = rand_below(4, mt19937_next());
    bro = enemy_target_partner(room);
    speed = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, bro, speed, *(wander->speed + side), wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    facing = speed_dir8(&enemy->speedX, &enemy->speedY);
    enemy->dir = facing;
    enemy->state = 3;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->sprite->animSpeed = *(wander->animSpeed + side);
    cell = DIV(enemy->dir, 2);
    obj_set_cell_coord(enemy, cell, 0);
    ai->index = side;
    *handler = enemy_walk;
}

/* Walk state (set by chuck_guy_start_wander). Every ai.timer frames (lookInterval) it looks for the
 * active bro in its sight box: a bro in sight ends the walk, and the enemy waits
 * noticeTime frames with noticeAnimSpeed (enemy_wait_timer).
 * When the walk's steps run out it pauses for one of its 4 wait times and walks again. */
void enemy_walk(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *rec = enemy->ai.rec;

    if (enemy->ai.timer == 0)
    {
        s16 sightBox[8];
        u8 broIdx;
        u16 interval;

        if (find_active_entry(room, &broIdx) != 0)
        {
            struct FieldObj *bro = *(room->entries + broIdx);

            enemy_load_box_oriented(sightBox, enemy, BOX_IN_PARAMS | BOX_U8,
                                    OFFSET_OF(struct ChuckGuyParams, sight));
            if ((u8)boxes_overlap_oriented(sightBox, enemy, bro, sightBox[4], sightBox[5]) != 0)
            {
                enemy->ai.waitTimer = *(rec->noticeTime + enemy->ai.index);
                enemy->sprite->animSpeed = *(rec->noticeAnimSpeed + enemy->ai.index);
                enemy->state = 1;
                *handler = enemy_wait_timer;
                return;
            }
        }
        interval = rec->lookInterval;
        ai->timer = interval; /* ai.timer */
    }
    else
    {
        enemy->ai.timer--;
    }
    if (enemy_move_step_2(enemy) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ai->waitTimer = ai->params.wander.wait[pick];
        *handler = enemy_wait;
        handler[3] = chuck_guy_start_wander;
    }
}

/*
 * Enemy state after enemy_walk found a bro in front of it: counts the wait timer ai.waitTimer down while
 * turning to face the active bro (4 facings, cell = direction / 2). When it runs out the enemy picks
 * a random attack (ai.index, 0-3) and goes to enemy_approach_bro. With no active bro left it waits a
 * random one of its 4 wait times in enemy_wait, then walks on (chuck_guy_start_wander).
 */
void enemy_wait_timer(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIdx;
    u8 found;
    register struct Room *own asm("r6");

    found = find_active_entry(room, &broIdx);
    own = room;
    if (found == 0)
    {
        enemy->ai.waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        *handler = enemy_wait;
        handler[3] = chuck_guy_start_wander;
    }
    else if (--enemy->ai.waitTimer == 0)
    {
        enemy->ai.index = rand_below(4, mt19937_next());
        *handler = enemy_approach_bro;
    }
    else
    {
        struct FieldObj *bro = *(own->entries + broIdx);
        u8 *facing = &broIdx;
        s32 (*div)(s32, s32) = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 dir;

        dir = vector_dir8(dx, dy);
        /* broIdx's slot is reused for the new facing */
        *facing = div(dir, 2);
        if (DIV(enemy->dir, 2) != broIdx)
        {
            obj_set_cell_coord(enemy, broIdx, enemy->sprite->frame);
        }
    }
}

void enemy_approach_bro(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *rec = ai->rec;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 ax;
    s32 ay;
    enemy->allowsActions = 0;
    obj_set_or_add_pos(body, enemy->posX, enemy->posY, (enemy->posZ + enemy->zOffset) + 0x1800, 1, 0);
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL) != 0)
    {
        chuck_guy_start_wander(room, enemy, handler);
        return;
    }
    bro = enemy_target_partner(room);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    enemy->gravity = *(rec->jumpGravity + ai->index);
    ax = dx;
    if (ax < 0)
    {
        ax = -ax;
    }
    ay = dy;
    if (ay < 0)
    {
        ay = -ay;
    }
    if (ax > ay)
    {
        enemy->sprite->anim = 4;
        enemy->sprite->oam.bits.flipX = dx >> 31;
    }
    else
    {
        enemy->sprite->anim = (dy >= 0) ? 5 : 3;
        enemy->sprite->oam.bits.flipX = 0;
    }
    obj_refresh_sub_attr(enemy);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(rec->jumpAnimSpeed + ai->index);
    *handler = enemy_ready_check;
}

/* One step of a chasing enemy: it aims for the point mirrored through the active partner (so it
   closes in on the partner from the far side), picks the sprite animation from the larger axis
   of the distance (side or up/down), copies the facing to its body and hands over to
   enemy_move_body. */
void enemy_chase_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 zero = 0;
    struct FieldObjAi *aiState = &enemy->ai;
    const struct ChuckGuyParams *rec = enemy->ai.rec;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *target;
    struct FieldObj *lead;
    s32 mirrorX;
    s32 mirrorY;
    s32 zTarget;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    u16 speed;

    target = enemy_target_partner(room);
    mirrorX = target->posX + (target->posX - enemy->posX);
    mirrorY = target->posY + (target->posY - enemy->posY);
    lead = room->subA;
    if ((s16)lead->action == 0x55)
    {
        zTarget = room->subB->posZ + room->subB->zOffset + 0x3600;
    }
    else
    {
        zTarget = lead->posZ + 0x1800;
    }
    speed = *(rec->chaseSpeed + aiState->index);
    dx = mirrorX - enemy->posX;
    dy = mirrorY - enemy->posY;
    enemy_start_move_xyz(body, mirrorX, mirrorY, zTarget, speed, zero);
    absDx = dx;
    if (absDx < 0)
    {
        absDx = -absDx;
    }
    absDy = dy;
    if (absDy < 0)
    {
        absDy = -absDy;
    }
    if (absDx > absDy)
    {
        enemy->sprite->anim = 4;
        enemy->sprite->oam.bits.flipX = dx >> 31;
    }
    else
    {
        struct Sprite *s = enemy->sprite;
        s32 anim = 3;

        if (dy >= 0)
        {
            anim = 5;
        }
        s->anim = anim;
        enemy->sprite->oam.bits.flipX = 0;
    }
    obj_load_record(enemy->sprite, enemy->sprite->anim, 1, NULL, 0);
    enemy->state = 0;
    body->sprite->anim = enemy->sprite->anim + 3;
    body->sprite->oam.bits.flipX = enemy->sprite->oam.bits.flipX;
    obj_refresh_sub_attr(body);
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);
    *handler = enemy_move_body;
}

void enemy_move_body(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ChuckGuyParams *rec = enemy->ai.rec;
    struct FieldObj *body = enemy->u.enemy.body;
    u8 hit;
    u8 i;

    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = 0;
    }
    body->posX += body->speedX;
    body->posY += body->speedY;
    body->zOffset += body->moveStepZ;
    body->moveStepZ -= enemy->gravity;
    hit = 0;
    if (room->rockCount != 0)
    {
        for (i = room->rockStart; i < room->rockStart + room->rockCount; i++)
        {
            struct FieldObj *other = *(room->entries + i);

            if (other->active && body->posX + (body->boxWidth >> 1) >= other->posX - (other->boxWidth >> 1) &&
                body->posX - (body->boxWidth >> 1) <= other->posX + (other->boxWidth >> 1) &&
                body->posY >= other->posY - other->boxDepth && body->posY - body->boxDepth <= other->posY)
            {
                s32 bz = body->posZ + body->zOffset;

                if (bz + body->boxHeight >= other->posZ + other->zOffset &&
                    bz <= other->posZ + other->zOffset + other->boxHeight)
                {
                    hit = 1;
                    break;
                }
            }
        }
    }
    if ((!body->active && !body->visible) || (body->tileSides || body->tileContact) || body->disabled ||
        body->touchedBro || body->prev.objSides != 0 || hit != 0)
    {
        u8 wait;

        enemy->allowsActions = 1;
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        wait = *(rec->wait + ai->index);
        ai->waitTimer = wait;
        *handler = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = chuck_guy_start_wander;
    }
}

/* Idle enemies in sprite mode 0 start chasing once the sprite's counter (unk2A) has reached its
 * limit (unk20). Otherwise the state stays as it is. */
void enemy_ready_check(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->frame == 0 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        *handler = enemy_chase_step;
    }
}

/* Engages the enemy with the party member that is in play (the active one, else the leader from
   leader): starts a quarter-length move to that member's position, then hands over to
   enemy_dash. */
void enemy_engage(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 partyIdx;
    struct FieldObj *bro;

    if (find_active_entry(room, &partyIdx) == 0)
    {
        partyIdx = room->leader;
    }
    bro = *(room->entries + partyIdx);
    enemy_start_straight_move(enemy, 0, bro->posX, bro->posY);
    enemy_straight_move_step(enemy);
    enemy->ai.busy = 1;
    enemy->ai.ready = 0;
    *handler = enemy_dash;
}

/* Spotted the owner: loads the parameters of the chase, switches to the queued state (ai.nextState), lets
 * both movement slots pick random targets and runs the new state on this frame. */
void enemy_enter_queued_state(struct Room *room, struct FieldObj *enemy)
{
    void (*nextState)(struct Room *, struct FieldObj *);

    enemy_load_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    nextState = enemy->ai.state;
    nextState(room, enemy);
}

/* Setup for an enemy that waits next to its owner: loads its parameters, its home and the time to the next
 * look for a bro and runs enemy_wait_spot_owner once to start the wait. */
void enemy_setup_wait(struct Room *room, struct FieldObj *enemy)
{
    void (*wait)(struct Room *, struct FieldObj *);

    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = enemy_wait_spot_owner;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    wait = enemy_wait_spot_owner;
    wait(room, enemy);
}

/* Runs once a move step is taken: while the enemy is still moving it keeps interpolating its position.
 * When the move is over it sets the "lined up" flag (ai.ready), clears "moving" (bit 1), and sets the
 * stopped bits in unk20D and unk210. */
void enemy_check_flags(struct Room *room, struct FieldObj *enemy)
{
    if (enemy_check_move(room, enemy) == 1)
    {
        enemy_straight_move_step(enemy);
    }
    else
    {
        enemy->ai.ready = 1;
        enemy->ai.busy = 0;
        enemy->stoppedByTiles = 1;
        enemy->blockedByOpenTop = 1;
        enemy->usesUpperFloor = 1;
    }
}

/* Ends an enemy's countdown (zOffset) once it runs out: the enemy's flag bit2 at unk20E is cleared,
 * its cell coordinate is set to 6, its mode becomes 0x10, its unk214 mode is set to 1, and the state
 * becomes pestnut_start_move. */
void enemy_end_countdown(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        enemy->activeOffscreen = 0;
        obj_set_cell_coord(enemy, 6, 0);
        flags_obj_set_mode(enemy, 0x10);
        enemy->state = 1;
        *handler = pestnut_start_move;
    }
}

/* Gives up tracking the hero: flags the enemy (startsWithBody), sets its cell frame to 5,
 * clears its mode and the two bits that keep it tracking, then runs the hero contact check again. */
void enemy_stop_tracking(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    obj_set_cell_coord(enemy, 5, 0);
    enemy->state = 0;
    enemy->blockedByOpenTop = 0;
    enemy->usesUpperFloor = 0;
    enemy->moveStopsAtObjs = 1;
    enemy_contact_engage(room, enemy);
}

/* Wait state set by enemy_setup_wait_b: runs the enemy's movement handler
 * and its body's, if it has one, and counts ai.timer down. Once it is 0, an active bro that overlaps
 * the enemy's hit box (rec bytes 0x18..0x1D) sends it to enemy_setup_idle, which goes on to
 * enemy_idle_runner. */
void enemy_wait_b_runner(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    EnemyFn *handler;
    s32 timer;

    handler = enemy->ai.handler;
    (*handler)(room, enemy, handler);
    handler = bodyAi->handler;
    if (*handler != NULL)
    {
        (*handler)(room, enemy, handler);
    }
    timer = enemy->ai.timer;
    if (timer == 0)
    {
        u8 activeIdx[4];
        s16 box[8];

        if (find_active_entry(room, activeIdx) != 0)
        {
            const struct HuntParams *rec = enemy->ai.rec;
            struct FieldObj *bro = *(room->entries + activeIdx[0]);

            /* hit box bytes: x0, y0, z above, x1, y1, z below */
            ENEMY_BOX_TO_PIXELS(box, rec->sight);
            if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]) != 0)
            {
                enemy->ai.state = enemy_setup_idle;
                enemy->ai.nextState = enemy_idle_runner;
            }
        }
    }
    else
    {
        enemy->ai.timer = timer - 1;
    }
}

/* AI state of an idle enemy: turns it to face the active bro (one of 8 directions), runs its own
 * per-frame handler and its body's. Once ai.ready is set, it goes on
 * to enemy_idle_update if the bro is inside its sight box (HuntParams.attack, in 16ths
 * of a pixel), otherwise it waits (mode 3, enemy_setup_wait_b). */
void enemy_idle_runner(struct Room *room, struct FieldObj *enemy)
{
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    struct FieldObj *bro;
    s32 dir;
    const struct HuntParams *rec;
    EnemyFn *handler;
    EnemyFn *bodyHandler;

    if (find_active_entry(room, &broIndex) == 0)
    {
        broIndex = room->leader;
    }
    bro = *(room->entries + broIndex);
    dir = vector_dir8_u16(bro->posX - enemy->posX, bro->posY - enemy->posY);
    if (dir != enemy->dir)
    {
        obj_set_stage(enemy, dir);
    }
    handler = ai->handler;
    (*handler)(room, enemy, handler);
    bodyHandler = bodyAi->handler;
    if (*bodyHandler != NULL)
    {
        (*bodyHandler)(room, enemy, bodyHandler);
    }
    if (ai->ready)
    {
        s16 sightBox[8];

        rec = ai->rec;
        enemy_edges_to_pixels(sightBox, &rec->attack.x0);
        if ((u8)boxes_overlap_oriented(sightBox, enemy, bro, sightBox[4], sightBox[5]) != 0)
        {
            ai->state = enemy_idle_update;
            *handler = laser_snifit_start_align;
            ai->handler[1] = laser_snifit_start_align;
        }
        else
        {
            enemy->state = 3;
            ai->state = enemy_setup_wait_b;
        }
    }
}

/* AI state while a bro is in sight (entered from enemy_idle_runner). Runs the enemy's per-frame
   handler while it is inside its area box (else flags it as out of range), and the body's.
   Out of range (flag bit 0): back at its home spot it settles (cell from gFrameAttrTable, mode
   0x10, then enemy_timer_step / enemy_run_body_handler); otherwise it waits the record's time
   (mode 3, enemy_setup_wait_b) or goes back to enemy_setup_idle, and runs that state at once.
   In range: it falls back to enemy_setup_idle once the active bro leaves its sight box (the
   attack box, in 16ths of a pixel).
   AI block (ent + 0x58): +0x140 state, +0x144 next state, +0x148 per-frame handler,
   +0x158 record, +0x17A wait timer, +0x17E flags. */
void enemy_idle_update(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &enemy->u.enemy.body->ai;
    EnemyFn *bodyHandler;
    s16 areaBox[8];

    enemy_load_box(areaBox, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (point_in_box(areaBox, enemy, 0x7FFF, 0) != 0)
    {
        EnemyFn *handler = enemy->ai.handler;

        (*handler)(room, enemy, handler);
    }
    else
    {
        enemy->ai.ready = 1;
    }
    bodyHandler = bodyAi->handler;
    if (*bodyHandler != NULL)
    {
        (*bodyHandler)(room, enemy, bodyHandler);
    }
    if (ai->ready)
    {
        /* out of range: settle at home, or wait / go idle */
        if (enemy->moveDestX == enemy->posX && enemy->moveDestY == enemy->posY &&
            !enemy->u.enemy.body->active)
        {
            obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 4, 0);
            flags_obj_set_mode(enemy, 0x10);
            ai->state = enemy_timer_step;
            ai->nextState = enemy_run_body_handler;
        }
        else if ((enemy->changed & 3) == 0)
        {
            const struct HuntParams *rec;

            enemy->state = 3;
            rec = ai->rec;
            ai->waitTimer = rec->lookInterval;
            if (rec->lookInterval != 0)
            {
                ai->state = enemy_run_until_ready;
                ai->handler[0] = enemy_wait;
                ai->nextState = enemy_setup_wait_b;
            }
            else
            {
                ai->state = enemy_setup_wait_b;
            }
        }
        else
        {
            ai->state = enemy_setup_idle;
        }
        {
            void (*state)(struct Room *, struct FieldObj *) = ai->state;

            state(room, enemy);
        }
    }
    else
    {
        /* in range: lose interest once the active bro leaves the sight box */
        s16 sightBox[8];
        u8 broIndex;
        struct FieldObj *bro;
        const s8 *boxBytes = &((const struct HuntParams *)ai->rec)->attack.x0;

        if (find_active_entry(room, &broIndex) == 0)
        {
            broIndex = room->leader;
        }
        bro = *(room->entries + broIndex);
        sightBox[0] = *boxBytes << 4;
        boxBytes++;
        sightBox[2] = *boxBytes << 4;
        boxBytes++;
        sightBox[4] = *boxBytes << 4;
        boxBytes++;
        sightBox[1] = *boxBytes << 4;
        boxBytes++;
        sightBox[3] = *boxBytes << 4;
        boxBytes++;
        sightBox[5] = *boxBytes << 4;
        if ((u8)boxes_overlap_oriented(sightBox, enemy, bro, sightBox[4], sightBox[5]) == 0)
        {
            ai->state = enemy_setup_idle;
        }
    }
}

void enemy_timer_step(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObjAi *ai = &enemy->ai;
    u16 idx;
    u16 offset;
    s32 dir;
    s32 x;
    s32 y;
    s32 z;
    u8 cell;

    if (enemy->ai.timer == 7 && enemy->sprite->animTime > 0xE0)
        enemy->ai.timer++;
    if (ai->timer <= 5 && enemy->sprite->flags.bits.animDone)
    {
        if (++ai->timer == 6)
        {
            obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 8, 0);
            ai->timer++;
            enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }
    if (ai->timer < 8)
        return;

    ai->timer = 0;
    idx = rand_below(4, mt19937_next());
    offset = *(((const struct HuntParams *)ai->rec)->throwSpeed + idx);
    enemy->allowsActions = 0;
    dir = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    cell = dir;

    obj_set_cell_coord(body, (cell & 1) + 0xC, 0);
    flags_obj_set_mode(body, 0xC);
    set_half_23e(body, offset);
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);
    body->state = 1;
    body->blockedByOpenTop = 0;
    body->stoppedByTiles = 0;
    body->airborne = 0;
    body->followsFloor = 0;
    body->shadowKind = 0;
    body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    body->sprite->flags.bits.hold = 1;
    x = enemy->posX;
    y = enemy->posY;
    z = enemy->posZ + enemy->zOffset + 0x400;
    switch (dir)
    {
    case 0:
        y -= 0x100;
        break;
    case 1:
        x += 0x800;
        y += 0x100;
        break;
    case 2:
        y += 0x300;
        break;
    default:
        x -= 0x800;
        y += 0x100;
        break;
    }
    obj_set_or_add_pos(body, x, y, z, 1, 0);
    ai->state = ai->nextState;
    body->ai.handler[0] = enemy_body_contact;
}

/* AI state: if the enemy's body is not moving (body flag 0x20C bit 0 clear) there is no next
   state. If the body hits something it is unlinked and stopped and the enemy waits
   (mode 3, enemy_setup_wait_b). Otherwise the body starts moving as far as it can in the
   direction gFrameAttrTable gives for the enemy's row and facing (0 up, 1 right, 2 down,
   3 left), and the next state is enemy_after_contact. */
void enemy_body_contact(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body = enemy->u.enemy.body;
    s32 dir;
    u32 moveX;
    u32 moveY;

    room_entry_or_bro(room, 0xFF);
    if (!body->active)
    {
        *handler = 0;
        return;
    }
    if (enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, NULL) != 0)
    {
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        enemy->state = 3;
        enemy->ai.state = enemy_setup_wait_b;
        *handler = 0;
        return;
    }
    dir = gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8];
    /* a move relative to the body, out to the edge of the coordinate range */
    switch (dir)
    {
    case 0:
        moveX = 0;
        moveY = 0x80000000;
        break;
    case 1:
        moveX = 0x03FFFFFF;
        moveY = 0;
        break;
    case 2:
        moveX = 0;
        moveY = 0x03FFFFFF;
        break;
    case 3:
        moveX = 0x80000000;
        moveY = 0;
        break;
    }
    body->stoppedByTiles = 1;
    enemy_start_accel_move(body, 1, moveX, moveY);
    enemy_accel_move_step(body);
    *handler = enemy_after_contact;
}

/* Push the enemy at the party: its rec mode picks the attack (0: collide, 1: collide or wander, half speed on
 * a miss; anything else: wander). Speed and kind are random picks from the enemy's params table at ent +
 * 0x100. */
void enemy_push_by_mode(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct VirusParams *rec;
    u16 speed;
    u16 kind;
    struct FieldObj *bro;
    s32 mode;

    speed = *(wander->length + rand_below(2, mt19937_next()));
    kind = *(wander->speed + rand_below(4, mt19937_next()));
    bro = enemy_target_partner(room);
    rec = ai->rec;
    mode = rec->mode;
    switch (mode)
    {
    case 0:
        enemy_wander_to(room, enemy, bro, speed, kind, wander->stepXChance, wander->stepYChance,
                        BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        break;
    case 1:
    {
        u8 coin = rand_below(100, mt19937_next()) & mode;

        if (coin != 0)
        {
            if (enemy_wander_to(room, enemy, bro, speed, kind, wander->stepXChance, wander->stepYChance,
                                BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
                enemy_wander_to(room, enemy, bro, (u16)DIV(speed, 2), kind, wander->stepXChance,
                                wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        }
        else if (enemy_wander_to_diagonal(room, enemy, bro, speed, kind, wander->stepXChance,
                                          wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME) == -1)
            enemy_wander_to_diagonal(room, enemy, bro, DIV(speed, 2), kind, wander->stepXChance,
                                     wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    }
    break;
    default:
        enemy_wander_to_diagonal(room, enemy, bro, speed, kind, wander->stepXChance, wander->stepYChance,
                                 0x22, 0);
        break;
    }
    enemy->state = 4;
    obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
    enemy->sprite->animSpeed = *(wander->animSpeed + ai->index);
    *handler = enemy_wait_sense;
}

/* Which of the owner's two targets enemy_box_hits_bros tests the hit box against (see enemy/enemy_motion.c). */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,
    BOX_HIT_B = 2,
    BOX_HIT_EITHER = 3, /* one of the two */
    BOX_HIT_BOTH = 4
};

/* Enemy state while it moves: once the move is done it waits one of its 4 wait times (wander.wait,
   picked at random; enemy_wait counts ai.waitTimer down), then goes on with enemy_push_by_mode. Every
   lookInterval frames (counted in ai.timer) it checks the 0x11/0x1E box for either target: with one in
   it and in sight (companion_in_sight) it goes to enemy_pick_random_index to start the chase. */
void enemy_wait_sense(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *rec = enemy->ai.rec;
    s32 unused[4];

    if (enemy_move_step_3(enemy) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        enemy->ai.waitTimer = *(ai->params.wander.wait + pick);
        handler[0] = enemy_wait;
        handler[3] = enemy_push_by_mode;
    }
    if (enemy->ai.timer == 0)
    {
        if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct VirusParams, sight),
                                BOX_HIT_EITHER) != 0)
        {
            if (companion_in_sight(room, enemy) == 0)
            {
                return;
            }
            handler[0] = enemy_pick_random_index;
        }
        enemy->ai.timer = rec->lookInterval; // sense interval
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Picks one of the record's four variants at random (ai.index), takes that variant's step count
 * from the record's per-variant bytes, puts the enemy in mode 4 on animation 4 and hands it to
 * enemy_chase_companion. */
void enemy_pick_random_index(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct VirusParams *rec = enemy->ai.rec;

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->ai.waitTimer = *(rec->noticeTime + enemy->ai.index);
    enemy->state = 4;
    enemy->sprite->anim = 4;
    obj_refresh_sub_attr(enemy);
    enemy->sprite->animSpeed = 0x10;
    handler[0] = enemy_chase_companion;
}

/* While the enemy is in sight of its companion and its chase timer (ai.waitTimer) runs, it steps toward the
   active party member, turns its facing and walk animation to the way it moves, and refreshes its
   sub-attributes if the animation changed. Out of sight it pushes by mode; with the timer done it idles. */
void enemy_chase_companion(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 memberIdx;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 facing;
    s32 quadrant;
    u8 prevAnim;
    s32 fx;
    s32 fy;

    if (companion_in_sight(room, enemy) == 0)
    {
        handler[0] = enemy_push_by_mode;
        return;
    }
    if (enemy->ai.waitTimer != 0)
    {
        enemy->ai.waitTimer--;
        if (find_active_entry(room, &memberIdx) == 0)
        {
            handler[0] = enemy_push_by_mode;
            return;
        }
        bro = *(room->entries + memberIdx);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        dx = DIV(dx, 0x10);
        dy = DIV(dy, 0x10);
        dist = DIV(SQRT(dx * dx + dy * dy), 0x10);
        enemy->speedX = DIV(dx << 4, dist) / 2;
        enemy->speedY = DIV(dy << 4, dist) / 2;
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
        fx = bro->posX - enemy->posX;
        fy = bro->posY - enemy->posY;

        facing = vector_dir8(fx, fy);
        enemy->dir = facing;
        enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
        prevAnim = enemy->sprite->anim;
        enemy->sprite->oam.bits.flipX = 0;
        quadrant = UDIV(enemy->dir, 2);
        switch (quadrant)
        {
        case 0:
            enemy->sprite->anim = 4;
            break;
        case 3:
            enemy->sprite->oam.bits.flipX = 1;
            /* fall through: the side animation, flipped */
        case 1:
            enemy->sprite->anim = 7;
            break;
        case 2:
            enemy->sprite->anim = 0xA;
            break;
        }
        if (prevAnim != enemy->sprite->anim)
        {
            obj_refresh_sub_attr(enemy);
        }
    }
    else
    {
        handler[0] = enemy_face_idle;
    }
}

/* Enemy state: sets body mode 4, plays the idle animation for the way the enemy faces (4 down,
   7 side, 0xA up; the other side is the side one flipped) in play mode 1, then goes on with
   enemy_face_companion. */
void enemy_face_idle(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 quadrant;

    enemy->state = 4;
    quadrant = UDIV(enemy->dir, 2);
    switch (quadrant)
    {
    case 0:
        enemy->sprite->anim = 4;
        break;
    case 3:
        enemy->sprite->oam.bits.flipX = 1;
        // fall through: the side animation, flipped
    case 1:
        enemy->sprite->anim = 7;
        break;
    case 2:
        enemy->sprite->anim = 0xA;
        break;
    }
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj_refresh_sub_attr(enemy);
    handler[0] = enemy_face_companion;
}

/* Enemy state: turns to face the active party member. Goes back to enemy_push_by_mode when that
   member is out of sight or gone; otherwise waits for the current animation to end. When the
   enemy is already in a facing animation (5, 8 or 0xB) it starts the chase, else it sets its
   facing to the direction of the member (8 directions) and plays the matching facing animation
   (down, side, up; the other side is the side one flipped). */
void enemy_face_companion(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 memberIndex;
    struct FieldObj *bro;
    s32 facing;
    s32 quadrant;

    if (companion_in_sight(room, enemy) == 0)
    {
        handler[0] = enemy_push_by_mode;
        return;
    }
    if (find_active_entry(room, &memberIndex) == 0)
    {
        handler[0] = enemy_push_by_mode;
        return;
    }
    if (!enemy->sprite->flags.bits.animDone)
    {
        return;
    }
    if (enemy->sprite->anim == 5 || enemy->sprite->anim == 8 || enemy->sprite->anim == 0xB)
    {
        handler[0] = enemy_start_chase;
        enemy->state = 0;
        return;
    }
    bro = *(room->entries + memberIndex);
    facing = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->dir = facing;
    enemy->sprite->oam.bits.flipX = 0;
    quadrant = UDIV(enemy->dir, 2);
    switch (quadrant)
    {
    case 0:
        enemy->sprite->anim = 5;
        break;
    case 3:
        enemy->sprite->oam.bits.flipX = 1;
        // fall through: the side animation, flipped
    case 1:
        enemy->sprite->anim = 8;
        break;
    case 2:
        enemy->sprite->anim = 0xB;
        break;
    }
    obj_refresh_sub_attr(enemy);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
}

/* Enemy state after enemy_face_companion: leaps at the targeted party member (the active one,
   else the one bit 1 of the owner's unk208 picks), aiming where it will be in 6 frames, and up to
   the record's height for ai.index (leapHeight) above its own z, at
   the record's speed for that index (leapSpeed). It faces the way it moves,
   remembers where it started (ai.homeX, ai.homeY) and goes on with enemy_approach_z. */
void enemy_start_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 zero = 0;
    u16 speed;
    u8 height;
    s32 targetZ;
    s32 targetX;
    s32 targetY;

    bro = enemy_target_partner(room);
    speed = *(rec->leapSpeed + ai->index);
    /* the member's position 6 frames ahead */
    targetX = bro->posX + bro->speedX * 6;
    targetY = bro->posY + bro->speedY * 6;
    enemy_start_move(enemy, targetX, targetY, speed, zero);
    height = *(rec->leapHeight + ai->index);
    targetZ = enemy->posZ + enemy->zOffset + (height << 8);
    enemy_start_leap_z(enemy, targetZ, speed, 0, 0);
    enemy->state = 0;
    /* heading 0-255, rounded; 0xFF when it doesn't move */
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    enemy->hasShadow = 1;
    handler[0] = enemy_approach_z;
}

/* Enemy state: plays the standing animation for the way the enemy faces (its 8-way facing in the low
   3 bits of unk24, halved to 4 quadrants: 0 -> anim 3, 1 -> 6, 2 -> 9, 3 -> 6 mirrored), sets the
   wait timer (ai.waitTimer) to 20 frames and goes on with enemy_wait_count. */
void enemy_start_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai;
    s32 quadrant;

    ai = &enemy->ai;
    enemy->sprite->oam.bits.flipX = 0; /* not mirrored */
    quadrant = UDIV(enemy->dir, 2);
    switch (quadrant)
    {
    case 0:
        enemy->sprite->anim = 3;
        break;
    case 3:
        enemy->sprite->oam.bits.flipX = 1;
        // fall through: the side animation, mirrored
    case 1:
        enemy->sprite->anim = 6;
        break;
    case 2:
        enemy->sprite->anim = 9;
        break;
    }
    obj_load_record(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    ai->waitTimer = 20; /* wait timer */
    handler[0] = enemy_wait_count;
}

/* Enemy state after enemy_start_wait: counts the wait timer ai.waitTimer down. When it runs out the
   enemy turns to its facing's cell, reloads the timer from its record (the byte at 0x40 + index
   ai.index) and checks the 0x22 box in front of it: with something in it, it goes to enemy_wait;
   otherwise it moves back to (ai.homeX, ai.homeY) at the record's speed for that index (homeSpeed
   0x38 + index * 2), with sprite byte 0x20 from the byte at 0x34 + index. */
void enemy_wait_count(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct VirusParams *rec = enemy->ai.rec;
    s16 box[8];
    u16 speed;

    enemy->ai.waitTimer--;
    if (enemy->ai.waitTimer == 0)
    {
        enemy->state = 4;
        obj_set_cell_coord(enemy, UDIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = *(rec->homeWait + enemy_mood(enemy));
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            handler[0] = enemy_wait;
            handler[3] = enemy_push_by_mode;
        }
        else
        {
            speed = *(rec->homeSpeed + enemy_mood(enemy));
            enemy->sprite->animSpeed = *(rec->homeAnimSpeed + enemy_mood(enemy));
            enemy->state = 3;
            enemy_start_move_3d(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->posZ, speed, (u8)0, handler,
                                enemy_wait);
            handler[3] = enemy_push_by_mode;
        }
    }
}

/* Whether enemy ent sees the active bro. One that is not oneSided always does, else the bro must be on one of
 * the sides it looks to (VirusSensor.sides). */
u8 companion_in_sight(struct Room *room, struct FieldObj *enemy)
{
    const struct VirusSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u8 sides;

    if (sensor->oneSided == 0)
    {
        return 1;
    }
    bro = enemy_target_partner(room);
    sides = sensor->sides;
    if (((sides ^ 1) & 1) != 0 && bro->posY - enemy->posY <= 0)
    {
        return 0;
    }
    if ((sides & 2) == 0 && bro->posX - enemy->posX >= 0)
    {
        return 0;
    }
    if ((sides & 4) == 0 && bro->posY - enemy->posY >= 0)
    {
        return 0;
    }
    if (sides & 8)
    {
        return 1;
    }
    if (bro->posX - enemy->posX > 0)
    {
        return 1;
    }
    return 0;
}

/* Starts a 3D move of the enemy to (x, y, z) and sets its facing from the move's speed vector
 * (speedX, speedY), or 0xFF when it has no speed. The move ends in body_contact_enemy_move_3d_step,
 * and handler_next is kept in the AI for when it does. */
void enemy_start_move_3d(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 arg4, ByteArg arg5,
                         EnemyFn *handler, EnemyFn handler_next)
{
    struct FieldObjAi *ai;

    ai = &enemy->ai;
    enemy_start_move_xyz(enemy, x, y, z, arg4, arg5);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    handler[0] = body_contact_enemy_move_3d_step;
    ai->handler[1] = handler_next;
}

/* Moves the enemy one frame: adds its two per-frame steps (speedX to posX, speedY to posY), then
 * enemy_leap_z_step checks whether the approach has arrived. When it has, the enemy's flag bit 2 is
 * cleared and it goes to enemy_start_wait. */
void enemy_approach_z(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 unused[4];

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    if (enemy_leap_z_step(enemy) == 0)
    {
        enemy->hasShadow = 0;
        handler[0] = enemy_start_wait;
    }
}

/* Sends a body-contact enemy back to idle: sets flag bit 4 of unk33E, resets its record fields
 * and frame counter (ai.timer), and makes enemy_run its state, with enemy_push_by_mode in
 * the first sub-state slot. */
void body_contact_enemy_reset_idle(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_push_by_mode;
}

/* After a contact: if the body's active is clear, reports state 0 and stops. Otherwise it clears the mode
   in unk214 when the body's sprite has unk12 bit 4 set. If disabled or tileSides are set, it marks the
   enemy's allowsActions, unlinks and deactivates the body and reports state 0; if not, it drifts the body one
   step. */
void enemy_after_contact(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body = enemy->u.enemy.body;

    if (!body->active)
    {
        handler[0] = NULL;
        return;
    }
    if (body->sprite->flags.bits.hold)
    {
        body->state = 0;
    }
    if ((body->disabled | body->tileSides) != 0)
    {
        enemy->allowsActions = 1;
        obj_set_sprite_link(body, 0);
        obj_set_active(body, 0);
        handler[0] = NULL;
        return;
    }
    enemy_accel_move_step(body);
}

/* Runs the enemy body's current handler (slot 0 of its handler pair; the handler gets the pair
 * so it can queue the next one). When the sprite's animation has finished (unk12 bit 3), the
 * enemy goes to mode 3 and enemy_setup_wait_b. */
void enemy_run_body_handler(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn *handlers = enemy->u.enemy.body->ai.handler;
    EnemyFn handler = handlers[0];

    if (handler != NULL)
    {
        handler(room, enemy, handlers);
    }
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = 3;
        enemy->ai.state = enemy_setup_wait_b;
    }
}

/* Enter the idle state: load the record's fields (mask 0xF), set enemy_idle_runner as the
   per-frame state, point both sub-state slots at enemy_start_notice, set mode 1, and run
   the new state once right away. */
void enemy_setup_idle(struct Room *room, struct FieldObj *enemy)
{
    void (*state)(struct Room *, struct FieldObj *);

    enemy_load_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = enemy_idle_runner;
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    state = enemy->ai.state;
    state(room, enemy);
}

/* Starts the enemy's second wait state: loads its record (scaled), sets its hit box and wait timer,
 * points its state slots at enemy_wait_b_runner / enemy_start_wander_move, and runs the wait once. */
void enemy_setup_wait_b(struct Room *room, struct FieldObj *enemy)
{
    void (*wait)(struct Room *, struct FieldObj *);

    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = enemy_wait_b_runner;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    wait = enemy_wait_b_runner;
    wait(room, enemy);
}

/* Stops an enemy that was tracking its target (variant b): sets the rest flags (startsWithBody, unk33D
   bit 3), clears bit 2 of the body's 0x20D flags and its first AI state, sets moveStopsAtObjs, then
   enters the wait state with enemy_setup_wait_b. */
void enemy_stop_tracking_b(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    enemy->u.enemy.body->ai.handler[0] = NULL;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy_setup_wait_b(room, enemy);
}

/* State handler for a 3D move started by enemy_start_move_3d: steps the enemy's position each frame, and
 * when the move ends (enemy_move_step_xyz returns 0) the state becomes the handler kept in ai.handler[1]. */
void body_contact_enemy_move_3d_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_move_step_xyz(enemy) == 0)
    {
        handler[0] = enemy->ai.handler[1];
    }
}

/* Enemy AI state: if the enemy is close to its partner (the active entry, or the companion when there is
   none), it starts to guard. Otherwise, when it has stopped moving, it picks a random wait from its
   wander table and goes to the edge. */
void enemy_seek_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    s16 box[8];
    struct FieldObj *bro;

    if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone != 0)
    {
        bro = enemy_target_partner(room);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            handler[0] = enemy_start_guard;
            return;
        }
    }
    else if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, 0x18, BOX_HIT_EITHER))
    {
        handler[0] = enemy_start_guard;
        return;
    }
    if (enemy_move_step_4(enemy) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ai->waitTimer = *(wander->wait + pick);
        handler[0] = enemy_wait;
        handler[3] = enemy_wander_to_edge;
    }
}

/* AI state: hop in place facing the hero. Each time a hop has landed (ai.bit4, set
 * here once enemy_leap_z_step ends) and hops are left (ai.timer), turn towards
 * the active hero (or the one owner->playerSteers picks) and start another hop to a random height at
 * a random speed from the record. With no hops left, go on with enemy_move_to_partner. */
void enemy_guard_aim(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    u8 facing;
    struct FieldObj *bro;
    u8 height;
    u16 speed;

    if (enemy->ai.bit4)
    {
        if (enemy->ai.timer != 0)
        {
            u32 heroIndex = find_active_entry(room, &facing) ? facing : room->playerSteers;
            bro = *(room->entries + heroIndex);
            /* posX, posY: ent's x and y */
            facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
            if (UDIV(enemy->dir, 2) != facing)
                obj_set_cell_coord(enemy, facing, 0);
            height = *(rec->hopHeight + rand_below(4, mt19937_next()));
            speed = *(rec->hopSpeed + rand_below(4, mt19937_next()));
            enemy_start_leap_z(enemy, height << 8, speed, 0, 0);
            ai->timer--;
            ai->bit4 = 0;
        }
        else
        {
            enemy->hasShadow = 0;
            handler[0] = enemy_move_to_partner;
        }
    }
    else if (enemy_leap_z_step(enemy) == 0)
        enemy->ai.bit4 = 1;
}

/* Starts the enemy's waiting behaviour: remembers where it stands now as its home position,
 * picks a random variant 0-3 (its sprite takes waitAnimSpeed), clears the turn
 * timer and runs enemy_wait_scan through enemy_run. */
void enemy_begin_wait(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->state = 1;
    enemy->sprite->animSpeed =
        *(((const struct AnubooParams *)enemy->ai.rec)->waitAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_wait_scan;
}

/* AI state: stand and look around. Every 30 frames turn to a random one of the 8 directions (low
 * bits of unk24; the sprite shows dir / 2). When the hero is inside the sight box (box kind 0x11),
 * face the active hero (or the one owner->playerSteers picks) and set the "spotted" flag ai.bit2;
 * the next frame sees it and starts the run, then the chase. */
void enemy_wait_scan(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 heroSlot;
    u8 facing;
    u32 randomFacing;
    struct FieldObj *bro;

    if (enemy->ai.bit2)
    {
        enemy->ai.bit2 = 0;
        handler[0] = enemy_start_run;
        handler[2] = enemy_chase_partner;
        return;
    }
    if (enemy->ai.waitTimer != 0)
        enemy->ai.waitTimer = enemy->ai.waitTimer - 1;
    else
    {
        enemy->dir = rand_below(8, mt19937_next());
        randomFacing = UDIV(enemy->dir, 2);
        obj_set_cell_coord(enemy, randomFacing, 0);
        enemy->ai.waitTimer = 30;
    }
    if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct AnubooParams, sight),
                            BOX_HIT_EITHER) != 0)
    {
        u32 heroIndex = find_active_entry(room, &heroSlot) ? heroSlot : room->playerSteers;
        bro = *(room->entries + heroIndex);
        /* posX, posY: ent's x and y */
        facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
        if (UDIV(enemy->dir, 2) != facing)
            obj_set_cell_coord(enemy, facing, 0);
        ai->bit2 = 1;
    }
}

/* Starts a run for an enemy: picks one of the four random variants, takes its speed byte from the enemy's
 * record, clears the enemy's flag bits 5-7 and savedSolidToBros and allowsActions, and hands the state
 * over to enemy_run_step. */
void enemy_start_run(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct AnubooParams *rec = enemy->ai.rec;

    enemy->moveStepZ = 0x200;
    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->moveTime = *(rec->runTime + enemy->ai.index);
    enemy->solidToBros = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->savedSolidToBros = 0;
    enemy->allowsActions = 0;
    handler[0] = enemy_run_step;
}

/*
 * State set by enemy_start_run: shakes the enemy on the spot like enemy_run_wait. Every second
 * frame it steps moveStepZ (its x speed here) right while ai.bit2 is set (sprite link 0) or left
 * otherwise (link 1), and flips that bit after every two steps. When the moveTime frames picked by
 * enemy_start_run are over, it faces right again (link 0) and goes back to state_out->unk8.
 */
void enemy_run_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 step;

    if (++enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer++;
        if (enemy->ai.bit2)
        {
            obj_set_sprite_link(enemy, 0);
            enemy->speedX = enemy->moveStepZ;
            step = enemy->speedX;
        }
        else
        {
            obj_set_sprite_link(enemy, 1);
            enemy->speedX = -enemy->moveStepZ;
            step = enemy->speedX;
        }
        enemy->posX += step;
        /* after two steps one way, turn round */
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
                ai->bit2 = 0;
            else
                ai->bit2 = 1;
            ai->waitTimer = 0;
        }
        ai->timer = 0;
    }
    if (--enemy->moveTime == 0)
    {
        obj_set_sprite_link(enemy, 0);
        handler[0] = handler[2];
    }
}

/* Chase the owner's active party member: try up to four spots beside it (the spot set depends on the
 * partner's facing quadrant) and take the first one that is open and not blocked by a body. If none is, go
 * back to the spawn point. */
void enemy_chase_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct AnubooParams *rec = enemy->ai.rec;
    u8 active_slot;
    s32 surf;
    s32 lo;
    s32 hi;
    u32 party_idx;
    struct FieldObj *partner;
    struct FieldObj *anchor = NULL;
    s32 attempt;

    enemy->activeOffscreen = 1;
    enemy->state = 0;
    obj_set_sprite_link(enemy, 1);
    enemy->moveTime = *(rec->shakeTime + enemy->ai.index);
    enemy->moveStepZ = 0x200;
    party_idx = find_active_entry(room, &active_slot) ? active_slot : room->playerSteers;
    partner = *(room->entries + party_idx);
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 quadrant = DIV(partner->dir, 2);

        anchor = partner;
        switch (quadrant)
        {
        case 0:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(enemy, anchor->posX, anchor->posY - 0x6000, anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(enemy, anchor->posX + 0x2000, anchor->posY - 0x2000, anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(enemy, anchor->posX, anchor->posY + 0x3000, anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(enemy, anchor->posX - 0x2000, anchor->posY - 0x2000, anchor->posZ, 0, 0);
                break;
            }
            break;
        case 1:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(enemy, anchor->posX + 0x2000, anchor->posY - 0x2000, anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(enemy, anchor->posX + 0x6000, anchor->posY, anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(enemy, anchor->posX + 0x2000, anchor->posY + 0x2000, anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(enemy, anchor->posX - 0x3000, anchor->posY, anchor->posZ, 0, 0);
                break;
            }
            break;
        case 2:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(enemy, anchor->posX, anchor->posY - 0x3000, anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(enemy, anchor->posX + 0x2000, anchor->posY + 0x2000, anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(enemy, anchor->posX, anchor->posY + 0x6000, anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(enemy, anchor->posX - 0x2000, anchor->posY + 0x2000, anchor->posZ, 0, 0);
                break;
            }
            break;
        case 3:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos(enemy, anchor->posX - 0x2000, anchor->posY - 0x2000, anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos(enemy, anchor->posX + 0x3000, anchor->posY, anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos(enemy, anchor->posX - 0x2000, anchor->posY + 0x2000, anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos(enemy, anchor->posX - 0x6000, anchor->posY, anchor->posZ, 0, 0);
                break;
            }
            break;
        }
        if (!TILE_QUERY_CONST(enemy->map, enemy->posX, enemy->posY, &surf, &lo, &hi, (u8)0, (u8)1)->openTop &&
            enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1,
                               NULL) == 0)
        {
            handler[0] = enemy_run_wait;
            return;
        }
    }
    obj_set_or_add_pos(enemy, enemy->prev.posX, enemy->prev.posY, enemy->prev.posZ, 0, 0);
    handler[0] = enemy_run_wait;
}

/*
 * Shakes the enemy on the spot: every second frame it steps unk2DC (x speed) right while bit 2 of
 * unk1D6 is set (sprite link 0) or left otherwise (link 1), and flips that bit after every two steps.
 * When the moveTime frames are over it faces left (link 1), sets again the flag bits enemy_start_run
 * cleared and goes on to enemy_face_partner.
 */
void enemy_run_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 step;

    if (++enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer++;
        if (enemy->ai.bit2)
        {
            obj_set_sprite_link(enemy, 0);
            enemy->speedX = enemy->moveStepZ;
            step = enemy->speedX;
        }
        else
        {
            obj_set_sprite_link(enemy, 1);
            enemy->speedX = -enemy->moveStepZ;
            step = enemy->speedX;
        }
        enemy->posX += step;
        /* after two steps one way, turn round */
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
                ai->bit2 = 0;
            else
                ai->bit2 = 1;
            ai->waitTimer = 0;
        }
        ai->timer = 0;
    }
    if (--enemy->moveTime == 0)
    {
        obj_set_sprite_link(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        handler[0] = enemy_face_partner;
    }
}

/*
 * After the shake (enemy_run_wait): turn to face the active hero (or the one owner->playerSteers picks),
 * showing the facing's second cell set (facing + 4), take the sprite value and the wait time for the
 * current variant (ai.index) from the record, and wait that long before enemy_align_body_to_partner.
 */
void enemy_face_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct AnubooParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u32 facing;

    bro = enemy_target_partner(room);
    enemy->state = 1;
    enemy->sprite->animSpeed = *(rec->aimAnimSpeed + ai->index);
    /* posX, posY: ent's x and y */
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    obj_set_cell_coord(enemy, facing + 4, 0);
    /* frames to wait: enemy_wait counts ai.waitTimer down, then switches to state_out[3] */
    ai->waitTimer = *(rec->aimTime + ai->index);
    handler[0] = enemy_wait;
    handler[3] = enemy_align_body_to_partner;
}

void enemy_align_body_to_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    const struct AnubooParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 zero = 0;
    u8 cell;
    u16 spd;
    s32 ax;
    s32 ay;

    bro = enemy_target_partner(room);
    cell = UDIV(enemy->dir, 2);

    enemy_clear_body_flags(body);
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);

    switch (cell)
    {
    case 0:
        if (!(bro->posY - enemy->posY < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400, 1, cell);
        break;
    case 1:
        if (!(bro->posX - enemy->posX > 0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX + 0xA00, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400,
                           cell, 0);
        break;
    case 2:
        if (!(bro->posY - enemy->posY > 0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400, 1, 0);
        break;
    case 3:
        if (!(bro->posX - enemy->posX < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = enemy_start_run;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX - 0xA00, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400, 1,
                           0);
        break;
    default:
        break;
    }

    obj_set_cell_coord(enemy, cell + 8, 0);
    body->state = 1;
    spd = *(rec->throwSpeed + ai->index);
    enemy_start_move(body, bro->posX, bro->posY, spd, zero);

    if (cell == 0)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)body->speedX >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, NULL, 0);
            body->tileBoxWidth = 0x10;
            body->boxWidth = 0x10;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (cell == 1)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax <= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)~body->speedY >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 0xA, -1, NULL, 0);
            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (cell == 2)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)~body->speedX >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, NULL, 0);
            body->tileBoxWidth = 0x10;
            body->boxWidth = 0x10;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax <= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->oam.bits.flipX = (u32)body->speedY >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 0xA, -1, NULL, 0);
            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }

    sprite_step_e6a0(body->sprite);
    ai->waitTimer = 0xF;
    ai->bit4 = 0;
    enemy->allowsActions = 0;
    handler[0] = enemy_body_step;
}

/* Enemy state while its body flies off: counts the timer ai.waitTimer down once (then shows the cell of
 * its quarter direction and sets ai.bit4) and moves the body by its velocity. While the body
 * is shown and has not reached its goal (stepTowardGoal), it keeps flying. Otherwise the body is put
 * away and the enemy runs: after enemy_wait, enemy_start_run, then enemy_chase_partner when the owner's
 * zone has a point for it, else seek_run_enemy_return_home. */
void enemy_body_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *body = enemy->u.enemy.body;

    if (!enemy->ai.bit4)
    {
        if (--enemy->ai.waitTimer == 0)
        {
            /* direction (dir) / 2 */
            obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
            enemy->ai.bit4 = 1;
        }
    }
    body->posX = body->posX + body->speedX;
    body->posY = body->posY + body->speedY;
    if (body->visible && !body->disabled && body->active)
    {
        /* method entry: s16 offset to add to the object, then the function */
        if ((u8)OBJ_CALL(body, stepTowardGoal) == 0)
        {
            return;
        }
    }
    obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
    obj_set_active(body, 0);
    obj_set_sprite_link(body, 0);
    ai->waitTimer = 1;
    enemy->allowsActions = 1;
    handler[0] = enemy_wait;
    handler[3] = enemy_start_run;
    if (enemy_bros_in_home(room, enemy, 0) != -1)
    {
        handler[2] = enemy_chase_partner;
    }
    else
    {
        handler[2] = seek_run_enemy_return_home;
    }
}

/* Enemy state after seek_run_enemy_return_home put it back home: for runLeft frames it shivers,
   stepping `speed` sideways every other frame and turning round (ai.bit2) every second step.
   Then it faces left, gets its flags and palette (rec byte 6 + index) back and goes on with
   enemy_wait_scan. */
void enemy_run_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    s32 step;

    enemy->ai.timer = enemy->ai.timer + 1;
    if (enemy->ai.timer > 1)
    {
        enemy->ai.waitTimer = enemy->ai.waitTimer + 1;
        if (enemy->ai.bit2)
        {
            obj_set_sprite_link(enemy, 0);
            enemy->speedX = enemy->moveStepZ;
            step = enemy->speedX;
        }
        else
        {
            obj_set_sprite_link(enemy, 1);
            enemy->speedX = -enemy->moveStepZ;
            step = enemy->speedX;
        }
        enemy->posX = enemy->posX + step;
        if (ai->waitTimer > 1)
        {
            if (ai->bit2)
            {
                ai->bit2 = 0;
            }
            else
            {
                ai->bit2 = 1;
            }
            ai->waitTimer = 0;
        }
        ai->timer = 0;
    }
    if (--enemy->moveTime == 0)
    {
        obj_set_sprite_link(enemy, 1);
        enemy->solidToBros = 1;
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->savedSolidToBros = 1;
        enemy->allowsActions = 1;
        enemy->state = 1;
        enemy->sprite->animSpeed = *(((const struct AnubooParams *)ai->rec)->waitAnimSpeed + ai->index);
        handler[0] = enemy_wait_scan;
    }
}

/* Resets the enemy's body flags for a newly placed body (the bits are not all named yet): in 0x20D sets bit 3
 * and clears bits 2, 5 and 6; clears bit 2 of 0x20E and 0x20F; clears bits 15-17 of the word at 0x20C and sets
 * bits 5-7 of the byte there. */
void enemy_clear_body_flags(struct FieldObj *enemy)
{
    enemy->activeOffscreen = 0;
    enemy->stoppedByTiles = 1;
    enemy->airborne = 0;
    enemy->followsFloor = 0;
    enemy->shadowKind = 0;
    enemy->hasShadow = 0;
    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    enemy->activeOffscreen = 0;
    enemy->allowsActions = 0;
}

/* Starts an enemy running back to its home point (homeZ plus homeDZ for height) at speed 0x200
   for 0x3C frames. Its next step, enemy_run_return, is written to nextFn[0]. */
void seek_run_enemy_return_home(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    obj_set_or_add_pos(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0,
                       0);
    enemy->moveStepZ = 0x200;
    enemy->moveTime = 0x3C;
    handler[0] = enemy_run_return;
}

void enemy_move_to_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 pick;
    u16 speed;
    u8 zero = 0;

    bro = enemy_target_partner(room);
    pick = rand_below(4, mt19937_next());
    speed = *(rec->leapSpeed + pick);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, zero);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    *handler = enemy_step_wait;
}

/* Starts a guard: a random entry of the enemy's record sets ai.timer from its byte 0x1E, the enemy
 * is marked in ai.bit4, guard mode 1 is set in unk214, and the next handler is
 * enemy_guard_aim. */
void enemy_start_guard(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    s32 pick = rand_below(4, mt19937_next());

    enemy->ai.timer = *(rec->hops + pick);
    enemy->ai.bit4 = 1;
    enemy->shadowKind = 1;
    enemy->hasShadow = 1;
    enemy->state = 1;
    handler[0] = enemy_guard_aim;
}

/* Picks a random distance from the wander table and a random step count, walks the enemy to the edge of
 * its box with enemy_wander_straight, then hands over to enemy_seek_partner. The step counts sit at +0x30 of the
 * table. */
void enemy_wander_to_edge(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = *(wander->speed + distIdx);
    s32 stepsIdx = rand_below(2, mt19937_next());
    u16 steps = *(wander->length + stepsIdx);

    enemy_wander_straight(enemy, steps, speed);
    enemy->state = 3;
    handler[0] = enemy_seek_partner;
}

/* Puts the enemy into its idle state: sets the idle flag (startsWithBody, which enemy_release_body clears),
 * reloads its record fields, and makes enemy_run its update, with enemy_wander_to_edge as the step. */
void enemy_go_idle(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_wander_to_edge;
}

/* Waits for the enemy's step to end (enemy_move_step_5 returns 0), then sets the next state to
 * enemy_move_home in out[0]. */
void enemy_step_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_move_step_5(enemy) == 0)
    {
        handler[0] = enemy_move_home;
    }
}

/* Picks one of the record's four speeds at random, then starts the enemy moving back to its home
   point at that speed. Once there it switches to enemy_home_step. */
void enemy_move_home(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    s32 pick = rand_below(4, mt19937_next());
    u16 speed = *(rec->homeSpeed + pick);
    enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, (u8)0);
    *handler = enemy_home_step;
}

/* Move handler for the way back home: once the enemy has stepped to its home point (enemy_move_step_5
 * returns 0), it takes its wait time from the record, goes to enemy_wait, and sets enemy_wander_to_edge as
 * the state after that. */
void enemy_home_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;

    if (enemy_move_step_5(enemy) == 0)
    {
        enemy->ai.waitTimer = rec->homeWait;
        handler[0] = enemy_wait;
        handler[3] = enemy_wander_to_edge;
    }
}

/* Undoes enemy_go_idle: clears startsWithBody, reloads the enemy's record fields and hit box for
   mode 0, clears its body's flags (clear_obj_flags) and its own (movement mode 0, solidToBros, stoppedByBros,
   touchable, hasShadow; activeOffscreen set), detaches its sprite link and runs enemy_zone_pick under
   enemy_run. */
void enemy_release_body(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    clear_obj_flags(enemy->u.enemy.body);
    enemy->state = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    obj_set_sprite_link(enemy, 0);
    enemy->hasShadow = 0;
    enemy->activeOffscreen = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_zone_pick;
}

/* Makes the enemy's body jump onto the active partner's position: a long leap (0x39 units ahead of the
   partner when both partners are in state 4), otherwise a short one (0x20 ahead). The jump is skipped if
   the landing tile is solid or the body would hit something. On success the body is activated, linked to
   the sprite, and the jump's end callback (enemy_timer_expire) is returned in out. */
void enemy_jump_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->u.enemy.body->ai;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *bro;
    u8 idx;
    s32 landZ;
    s32 tileB;
    s32 tileC;
    u8 blocked;

    idx = find_active_entry(room, &idx) ? idx : room->playerSteers;
    bro = *(room->entries + idx);
    if (((s16)room->subA->action) == 4 && ((s16)room->subB->action) == 4)
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 0x39, bro->posY + bro->speedY * 0x39,
                             &landZ, &tileB, &tileC, (u8)0, (u8)1)
                ->openTop)
            return;
        blocked = enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 0x39,
                                     bro->posY + bro->speedY * 0x39, landZ, 1, NULL);
        if (blocked)
            return;
        obj_set_or_add_pos(body, bro->posX + bro->speedX * 0x39, bro->posY + bro->speedY * 0x39, landZ, 1, 0);
    }
    else
    {
        if (TILE_QUERY_CONST(enemy->map, bro->posX + bro->speedX * 0x20, bro->posY + bro->speedY * 0x20,
                             &landZ, &tileB, &tileC, (u8)0, (u8)1)
                ->openTop)
            return;
        blocked = enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 0x20,
                                     bro->posY + bro->speedY * 0x20, landZ, 1, NULL);
        if (blocked)
            return;
        obj_set_or_add_pos(body, bro->posX + bro->speedX * 0x20, bro->posY + bro->speedY * 0x20, landZ, 1, 0);
    }
    body->sprite->oam.bits.flipY = 1;
    ai->homeY = bro->posY;
    enemy->u.enemy.body->stoppedByTiles = 0;
    obj_set_active(enemy->u.enemy.body, 1);
    obj_set_sprite_link(enemy->u.enemy.body, 1);
    enemy->u.enemy.body->state = 1;
    obj_load_record(enemy->u.enemy.body->sprite, 1, -1, NULL, 0);
    sprite_step_e6a0(enemy->u.enemy.body->sprite);
    enemy->u.enemy.body->ai.vecY = enemy->u.enemy.body->prevSpriteY;
    ai->timer = 0;
    *handler = enemy_timer_expire;
}

void enemy_move_checked(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;

    struct
    {
        const struct GoomdiverParams *rec;
        const struct SharpeaSensor *sensor;
    } tables;
    struct FieldObj *bro;
    u8 idx;
    s32 dy;
    u16 wait;
    u16 time;
    u8 blocked;

    idx = find_active_entry(room, &idx) ? idx : room->playerSteers;
    bro = *(room->entries + idx);
    enemy->posX = enemy->u.enemy.body->posX;
    enemy->posY = enemy->u.enemy.body->posY;
    enemy->posZ = enemy->u.enemy.body->posZ;
    dy = enemy->u.enemy.body->ai.homeY - bro->posY;
    if (dy >= 0)
    {
        dy += 0xA000;
        enemy->zOffset = bro->zOffset + dy;
    }
    else
    {
        enemy->zOffset = bro->zOffset + 0xA000;
    }
    tables.rec = ai->rec;
    tables.sensor = ai->sensor;
    enemy->moveStepZ = *&tables.rec->riseSpeed;
    wait = *&tables.rec->fallDelay;
    ai->waitTimer = wait;
    blocked = enemy_cell_blocks(room, enemy->posX, enemy->posY, enemy->posZ, enemy->tileBoxHeight, 1, NULL);
    if (blocked != 0)
    {
        handler[0] = enemy_fall_end_state;
        return;
    }
    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    obj_set_sprite_link(enemy, 1);
    enemy->hasShadow = 1;
    time = *&tables.rec->jumpTime;
    ai->timer = time;
    enemy->moveSpeed = *&tables.rec->jumpSpeed;
    handler[0] = enemy_fall_decay;
}

/* Runs the enemy's state handler, then (unless it moved on to enemy_hop_start or enemy_fall_pos)
   makes it hover: its drawn height is its hover z above posZ plus a sine bob, the bob phase advances
   by its bob speed times the sprite's animation speed, and the hover z eases by 0x60 a frame towards
   32 pixels (0x2000) above posZ. */
static inline void clamp_hover(s32 *hoverZ, struct FieldObj *enemy, s32 target)
{
    s32 z;

    if (*hoverZ - enemy->posZ > target)
    {
        *hoverZ -= 0x60;
        z = enemy->posZ;
        if (*hoverZ - z > target)
            return;
        *hoverZ = z + target;
    }
    else
    {
        if (*hoverZ - enemy->posZ >= target)
            return;
        *hoverZ += 0x60;
        z = enemy->posZ;
        if (*hoverZ - z < target)
            return;
        *hoverZ = z + 0x2000;
    }
}

void enemy_update_landing(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn next;
    s32 hoverHeight;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;

    enemy->ai.handler[0](room, enemy, &enemy->ai.handler[0]);
    next = enemy->ai.handler[0];
    if (next == enemy_hop_start || next == enemy_fall_pos)
        return;
    hoverHeight = enemy->pivotZ - enemy->posZ;
    bob = gSineTable[enemy->arcPos & 0xFF] / 0x40;
    enemy->zOffset = hoverHeight + bob * 2;
    bobSpeed = enemy->arcStep;
    phaseStep = enemy->sprite->animSpeed * bobSpeed + 8;
    enemy->arcPos = ((phaseStep / 0x10) + enemy->arcPos) & 0xFF;
    clamp_hover(&enemy->pivotZ, enemy, 0x2000);
}

/* Enemy AI state: bumps into the partner (the active entry, or the companion when there is none) with a
   random push from the enemy's wander table, then switches to waiting before the next bump. */
void enemy_start_bump(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander;
    struct FieldObj *bro;
    u8 pick;
    u16 offset;

    wander = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    bro = enemy_target_partner(room);
    offset = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, bro, offset, *(wander->speed + pick), wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->state = 3;
    enemy->sprite->animSpeed = *(wander->animSpeed + pick);
    *handler = enemy_bump_wait;
}

/* Enemy state after enemy_start_bump: every lookInterval frames (counted down in ai.timer) it checks whether
   the active bro is within its chaseReach and in its sight (enemy_companion_hit) and then goes on to
   enemy_aim_and_move. Otherwise it keeps moving until its steps run out, waits and bumps again. */
void enemy_bump_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *rec = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro;
    s16 box[8];
    u8 activeIdx;

    if (enemy->ai.timer == 0)
    {
        if (find_active_entry(room, &activeIdx) != 0)
        {
            bro = *(room->entries + activeIdx);
            enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8,
                                    OFFSET_OF(struct CheepCheepParams, chaseReach));
            if ((u8)boxes_overlap(box, enemy, bro, 0x7ff, 0x7fff) != 0 &&
                enemy_companion_hit(room, enemy) != 0)
            {
                handler[0] = enemy_aim_and_move;
                return;
            }
        }
        ai->timer = rec->lookInterval;
    }
    else
    {
        enemy->ai.timer = enemy->ai.timer - 1;
    }
    if (enemy_move_step_4(enemy) == 0)
    {
        s32 pick = rand_below(4, mt19937_next());
        u16 wait = *(wander->wait + pick);

        ai->waitTimer = wait;
        handler[0] = enemy_wait;
        handler[3] = enemy_start_bump;
    }
}

/* Chase state, entered from enemy_bump_wait: turns to face the active brother (or the default one),
 * sets the sprite's animation speed (rec byte 0x2A + index), heads for the brother at the speed
 * chaseSpeed and gives the chase chaseTime frames (ai.waitTimer) in enemy_move_to_target.
 * ai.index is the variant 0-3 picked for the current move. */
void enemy_aim_and_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai;
    const struct CheepCheepParams *rec;
    struct FieldObj *bro;
    u8 zero;
    u16 chaseTime;
    u16 speed;

    ai = &enemy->ai;
    rec = enemy->ai.rec;
    bro = enemy_target_partner(room);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->sprite->animSpeed = *(rec->chaseAnimSpeed + ai->index);
    speed = *(rec->chaseSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, zero = 0);
    chaseTime = *(rec->chaseTime + ai->index);
    ai->waitTimer = chaseTime;
    *handler = enemy_move_to_target;
}

/* Chooses the enemy's next state while it moves toward its target. Its probe box is checked against the active
 * partner's box: clear of it, the enemy starts a hop; still touching it, the enemy keeps stepping until its
 * counter (ai.waitTimer) runs out, then it aims and moves. Writes the new state through stateOut. */
void enemy_move_to_target(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;

    s16 box[8];

    bro = enemy_target_partner(room);
    enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8, OFFSET_OF(struct CheepCheepParams, hopReach));
    if ((u8)boxes_overlap(box, enemy, bro, 0x7FFF, 0x7FFF) == 0)
        *handler = enemy_hop_start;
    else
    {
        u16 *counter = &ai->waitTimer;
        int value = *counter - 1;
        *counter = value;
        if ((u16)value != 0 && enemy_move_step_5(enemy) != 0)
            return;
        *handler = enemy_aim_and_move;
    }
}

/* Starts a hop toward the partner the enemy is after (the active entry's, else the one the owner's
 * flag picks): walks to it at the record's speed for this index, rises by the record's hop height,
 * turns to face its velocity, saves its home position, and hands off to enemy_fall_pos. */
void enemy_hop_start(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u16 speed;
    u8 kind;
    u8 zero = 0;

    bro = enemy_target_partner(room);
    speed = *(rec->hopSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, zero);
    kind = *(rec->hopHeight + ai->index);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + (kind << 8), speed, 0, 0);
    kind = DIV(speed_dir8(&enemy->speedX, &enemy->speedY), 2);
    if (DIV(enemy->dir, 2) != kind)
    {
        obj_set_cell_coord(enemy, kind, 0);
    }
    enemy->state = 0;
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
    *handler = enemy_fall_pos;
}

/* Hop back home: turns to face its home spot (homeX/homeY, saved by enemy_hop_start where the hop
 * began), moves back to it in 3D (homeZ + homeZOffset, at homeSpeed), takes sprite
 * mode 4 with homeAnimSpeed and goes on to enemy_z_fall_step. */
void enemy_hop_3d(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *rec = enemy->ai.rec;
    s32 dx = enemy->ai.homeX - enemy->posX;
    s32 dy = enemy->ai.homeY - enemy->posY;
    u16 speed;
    u8 zero;

    enemy->heading = vector_heading(dx, dy);
    speed = *(rec->homeSpeed + ai->index);
    enemy_start_move_xyz(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, speed, zero = 0);
    enemy->state = 4;
    enemy->sprite->animSpeed = rec->homeAnimSpeed[0];
    *handler = enemy_z_fall_step;
}

/* Enemy state after a collision: picks a random kick from its table (at +0x100) and collides
 * with a partner from the party, then sets its cell coordinate and its sprite action from the
 * kick's entries, switches to mode 3 and moves on to enemy_idle_walk. */
void enemy_collide_settle(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *table;
    struct FieldObj *bro;
    u8 pick;

    table = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    bro = enemy_target_partner(room);
    enemy_wander_to(room, enemy, bro, (u16) * (table->length + pick), *(table->speed + pick),
                    table->stepXChance, table->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8], 0);
    enemy->state = 3;
    enemy->sprite->animSpeed = *(table->animSpeed + pick);
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    *handler = enemy_idle_walk;
}

/*
 * Enemy state while it wanders (set up by enemy_collide_settle): every lookInterval frames
 * (counted down in ai.timer) it checks whether it touches the active brother, and if so goes
 * on to enemy_pose_a. Otherwise it keeps walking until its steps run out, then waits:
 * 40% of the time standing still (cell +0x10) for one of the 4 wait times
 * frames, else for wanderDist[0x14 + rand(4)] frames; then enemy_collide_settle again.
 */
void enemy_idle_walk(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *rec = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *checkTimer = &enemy->ai.timer;
    u32 roll;

    if (*checkTimer == 0)
    {
        if ((u8)enemy_touches_companion_oriented(room, enemy) != 0)
        {
            handler[0] = enemy_pose_a;
            return;
        }
        *checkTimer = rec->lookInterval;
    }
    else
    {
        (*checkTimer)--;
    }
    if (enemy_move_step_4(enemy) != 0)
    {
        return;
    }
    roll = rand_below(100, mt19937_next());
    if (roll > 59)
    {
        s32 pick = rand_below(4, mt19937_next());
        const struct StarkissParams *params = ai->rec;
        u16 wait = *(params->wait + pick);

        ai->waitTimer = wait;
        /* the standing cell for (dirMode, direction) */
        obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 0x10, 0);
        enemy->state = 1;
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
    }
    else
    {
        s32 pick = rand_below(4, mt19937_next());
        u16 wait = *(wander->wait + pick);

        ai->waitTimer = wait;
        obj_refresh_sub_attr(enemy);
        enemy->state = 0;
    }
    /* enemy_wait counts ai.waitTimer down, then switches to out[3] */
    handler[0] = enemy_wait;
    handler[3] = enemy_collide_settle;
}

/* Enemy state entered when it touches the active brother (from enemy_idle_walk): picks one of
 * four pose variants (index), plays the pose cell (+4) once at the record's speed for that
 * variant, flags the pose as running (ai.ready) and hands over to enemy_face_owner. */
void enemy_pose_a(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct StarkissParams *rec = enemy->ai.rec;
    s32 variant = rand_below(4, mt19937_next());
    u16 *variantIndex = &enemy->ai.index;

    *variantIndex = variant;
    /* the pose cell for (dirMode, direction) */
    obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 4, 0);
    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(rec->poseAnimSpeed + *variantIndex);
    enemy->ai.ready = 1;
    enemy->allowsActions = 0;
    handler[0] = enemy_face_owner;
}

/*
 * Enemy state after enemy_pose_a, in two phases. While ai.ready is set it waits for the pose animation to
 * end, then loads a wait time (poseTime) and plays the next animation. Once the wait has run out it turns
 * towards the targeted brother (the active one, else the one bit 1 of the owner's flags208 picks): sideways
 * when he is farther away in x than in y (direction 2 right / 6 left, mirrored for left), else up (0) or down
 * (4); then plays that direction's animation and moves on to enemy_place_on_owner.
 */
void enemy_face_owner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct StarkissParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    s32 down;

    if (enemy->ai.ready != 0)
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            enemy->ai.waitTimer = *(rec->poseTime + enemy->ai.index);
            /* the animation cell for (dirMode, direction) */
            obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 8, 0);
            enemy->sprite->flags.bits.mode = ANIM_LOOP;
            enemy->ai.ready = 0;
        }
    }
    else if (--enemy->ai.waitTimer == 0)
    {
        bro = enemy_target_partner(room);
        dx = bro->posX - enemy->posX;
        dy = bro->posY - enemy->posY;
        absDx = dx;
        if (dx < 0)
            absDx = -dx;
        absDy = dy;
        if (dy < 0)
            absDy = -dy;
        if (absDx > absDy)
        {
            enemy->sprite->anim = 1;
            enemy->sprite->oam.bits.flipX = dx >> 31;
            enemy->dir = dx < 0 ? 6 : 2;
        }
        else
        {
            /* dy >= 0: down (direction 4, sprite row 2), else up (0) */
            enemy->sprite->anim = dy >= 0 ? 2 : 0;
            down = dy >= 0 ? 4 : 0;
            enemy->dir = down;
        }
        obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 0xC, 0);
        enemy->state = 1;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        handler[0] = enemy_place_on_owner;
    }
}

/*
 * Once the enemy's animation has reached its end, releases its body in front of it (above, right, at, or left
 * of it, by its facing direction), gives the body a random one of four looks and starts its swing (centre at
 * its position, zero radii and angles), loads the swing timer from the record and hands over to
 * enemy_after_step_906c.
 */
void enemy_place_on_owner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *rec = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->u.enemy.body;
    s32 facing;
    s32 pick;
    u16 timer;

    if (!enemy->sprite->flags.bits.animDone)
    {
        return;
    }
    enemy_place_body_quadrant(body);
    /* direction 0-7 (unk24 & 7) to a quarter: 0 up, 1 right, 2 down, 3 left */
    facing = DIV(enemy->dir, 2);
    switch (facing)
    {
    case 0:
        obj_set_or_add_pos(body, enemy->posX, enemy->posY - enemy->boxDepth,
                           enemy->posZ + enemy->zOffset + 0x800, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos(body, enemy->posX + 0xA00, enemy->posY, enemy->posZ + enemy->zOffset + 0x800, 1,
                           0);
        break;
    case 2:
        obj_set_or_add_pos(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 0x800, 1, 0);
        break;
    case 3:
        obj_set_or_add_pos(body, enemy->posX - 0xA00, enemy->posY, enemy->posZ + enemy->zOffset + 0x800, 1,
                           0);
        break;
    }
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);
    pick = rand_below(4, mt19937_next());
    body->sprite->animSpeed = *(wander->animSpeed + pick);

    /* swing: centre where the body is, radii and angles from zero */
    body->pivotX = body->posX;
    body->pivotY = body->posY;
    body->pivotZ = body->posZ;
    body->arcPos = 0;
    body->arcAngle = 0;
    body->scaleXStep = 0x100;
    body->scaleYStep = 0x180;
    body->rotationOffset = 0;
    body->rotationTarget = 0;
    body->stretchXStep = 0xC0;
    body->stretchYStep = 0x140;

    timer = *(rec->swingTime + ai->index);
    ai->waitTimer = timer;
    obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + 0x10, 0);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    *handler = enemy_after_step_906c;
}

/* The enemy's released body homes in on the active brother on a swinging path: its swing centre
   moves towards him (higher up unless a brother is in state 4) while the body circles the
   centre on an ellipse whose radii grow and shrink. Touching a brother in state 5, or the swing
   timer running out, hands over to bump_attack_enemy_move_3d_step; with no active brother the
   enemy waits and settles. */
void enemy_after_step_906c(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 zero = 0;
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *rec = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObj *bro;
    u8 targetIdx;
    u16 speed;
    s32 targetZ;
    s32 rateX;
    s32 rateY;
    s32 distX;
    s32 distY;

    /* no active brother: wait, then settle */
    if (find_active_entry(room, &targetIdx) == 0)
    {
        enemy->ai.waitTimer = *(wander->wait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_collide_settle;
        return;
    }
    bro = *(room->entries + targetIdx);
    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (objs_overlap_x_1(body, bro) != 0 && objs_overlap_y_1(body, bro) != 0 && ((s16)bro->action) == 5)
    {
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        handler[0] = bump_attack_enemy_move_3d_step;
    }
    else
    {
        /* target height and speed depend on whether a brother is in state 4 */
        if (((s16)room->subA->action) != 4 && ((s16)room->subB->action) != 4)
        {
            targetZ = room->subA->posZ + room->subA->zOffset + 0x2900;
            speed = *(rec->returnSpeed + ai->index);
        }
        else
        {
            targetZ = room->subA->posZ + room->subA->zOffset;
            speed = *(rec->swingSpeed + ai->index);
        }
        /* the radius rates follow the speed and keep their sign */
        rateX = speed;
        if ((s16)body->scaleXStep < 0)
        {
            rateX = -rateX;
        }
        body->scaleXStep = rateX;
        rateY = speed + 0x80;
        if ((s16)body->scaleYStep < 0)
        {
            rateY = -rateY;
        }
        body->scaleYStep = rateY;

        /* the angle along the longer axis to the brother turns faster */
        distX = bro->posX - body->posX;
        if (distX < 0)
        {
            distX = -distX;
        }
        distY = bro->posY - body->posY;
        if (distY < 0)
        {
            distY = -distY;
        }
        if (distX >= distY)
        {
            body->stretchXStep = 0x140;
            body->stretchYStep = 0xC0;
        }
        else
        {
            body->stretchXStep = 0xC0;
            body->stretchYStep = 0x140;
        }
        enemy_start_move_xyz(body, bro->posX, bro->posY, targetZ, speed, zero);

        /* move the centre along, then place the body on the ellipse around it */
        body->moveStepX = body->speedX;
        body->moveStepY = body->speedY;
        body->gravity = body->moveStepZ << 1;
        body->pivotX += body->moveStepX;
        body->pivotY += body->moveStepY;
        body->pivotZ += body->gravity;
        {
            s32 cosX;
            s32 sinY;

            cosX = gCosineTable[(body->rotationOffset / 0x100) & 0xFF] / 0x40;
            sinY = gSineTable[(body->rotationTarget / 0x100) & 0xFF] / 0x40;
            body->posX = body->pivotX + cosX * DIV(body->arcPos, 0x100);
            body->posY = body->pivotY + sinY * DIV(body->arcAngle, 0x100);
        }
        body->zOffset += body->gravity;
        body->rotationOffset = (((body->rotationOffset + (s16)body->stretchXStep) / 0x100) & 0xFF) << 8;
        body->rotationTarget = (((body->rotationTarget + (s16)body->stretchYStep) / 0x100) & 0xFF) << 8;
        /* the radii bounce between 0 and 22 * speed */
        body->arcPos += (s16)body->scaleXStep;
        if (body->arcPos < 0 || body->arcPos > speed * 0x16)
        {
            body->scaleXMode = 1;
        }
        body->arcAngle += (s16)body->scaleYStep;
        if (body->arcAngle < 0 || body->arcAngle > speed * 0x16)
        {
            body->scaleYMode = 1;
        }
        if (body->scaleXMode != 0)
        {
            body->scaleXStep = -body->scaleXStep;
            body->scaleXMode = 0;
        }
        if (body->scaleYMode != 0)
        {
            body->scaleYStep = -body->scaleYStep;
            body->scaleYMode = 0;
        }
        if (!body->active)
        {
            obj_set_sprite_link(body, 0);
            enemy->allowsActions = 1;
            handler[0] = enemy_collide_settle;
        }

        body->speedX = body->posX - body->prev.posX;
        body->speedY = body->posY - body->prev.posY;
        /* when the swing timer runs out: recentre the swing, reset radii, angles and rates */
        if (--ai->waitTimer != 0)
        {
            return;
        }
        body->pivotX = body->posX;
        body->pivotY = body->posY;
        body->arcPos = 0;
        body->arcAngle = 0;
        body->scaleXStep = 0x100;
        body->scaleYStep = 0x100;
        body->rotationOffset = 0;
        body->rotationTarget = 0;
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        handler[0] = bump_attack_enemy_move_3d_step;
    }
}

/* One frame of a bump-attack enemy's 3D move: the position orbits its base point on the two
   angle-driven ellipses (amplitude arcAngle/arcPos, angles rotationTarget/rotationOffset), the amplitude and
   angle speeds grow by the record's rise step, and when the height progress passes 0x13FFF the enemy is
   deactivated and settles. */
void bump_attack_enemy_move_3d_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body;
    s32 cosScaled;
    s32 sinScaled;
    u16 riseStep;

    body = enemy->u.enemy.body;
    cosScaled = gCosineTable[(body->rotationOffset / 0x100) & 0xFF] / 0x40;
    sinScaled = gSineTable[(body->rotationTarget / 0x100) & 0xFF] / 0x40;
    body->posX = body->pivotX + cosScaled * DIV(body->arcPos, 0x100);
    body->posY = body->pivotY + sinScaled * DIV(body->arcAngle, 0x100);
    riseStep = *(((const struct StarkissParams *)body->ai.rec)->shrinkStep + body->ai.index);
    body->zOffset += riseStep;
    body->scaleXStep = riseStep;
    body->scaleYStep = riseStep + 0x80;
    body->arcPos += (s16)body->scaleXStep;
    if (body->arcPos < 0 || body->arcPos > riseStep + 0xC00)
    {
        body->arcPos = riseStep + 0xC00;
    }
    body->arcAngle += (s16)body->scaleYStep;
    if (body->arcAngle < 0 || body->arcAngle > riseStep + 0xC00)
    {
        body->arcAngle = riseStep + 0xC00;
    }
    body->rotationOffset += (s16)body->stretchXStep;
    if (body->rotationOffset > 0xFF00)
    {
        body->rotationOffset = 0;
    }
    body->rotationTarget += (s16)body->stretchYStep;
    if (body->rotationTarget > 0xFF00)
    {
        body->rotationTarget = 0;
    }
    body->speedX = body->posX - body->prev.posX;
    body->speedY = body->posY - body->prev.posY;
    if (body->zOffset > 0x13FFF)
    {
        obj_set_active(body, 0);
        obj_set_sprite_link(body, 0);
        enemy->allowsActions = 1;
        *handler = enemy_collide_settle;
    }
}

/* Puts the object `part` next to the enemy it is linked to (part->body), on the side that enemy
 * faces: gFrameAttrTable turns its facing (dir) into a quarter, 0 up, 1 right,
 * 2 down, 3 left. Up is part->unk276 above it; the heights are above the enemy's own (posZ +
 * zOffset), 0x900 up/down, 0xF00 at the sides. */
void enemy_place_body_quadrant(struct FieldObj *part)
{
    struct FieldObj *carrier;
    u8 quarter;

    carrier = part->u.enemy.body;
    quarter = gFrameAttrTable[(carrier->dirMode << 4) + carrier->dir + 8];
    switch (quarter)
    {
    case 0:
        obj_set_or_add_pos(part, carrier->posX, carrier->posY - part->boxDepth,
                           carrier->posZ + carrier->zOffset + 0x900, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos(part, carrier->posX + 0xA00, carrier->posY + 0x500,
                           carrier->posZ + carrier->zOffset + 0xF00, 1, 0);
        break;
    case 2:
        obj_set_or_add_pos(part, carrier->posX, carrier->posY + 0x300,
                           carrier->posZ + carrier->zOffset + 0x900, 1, 0);
        break;
    case 3:
        obj_set_or_add_pos(part, carrier->posX - 0xA00, carrier->posY + 0x500,
                           carrier->posZ + carrier->zOffset + 0xF00, 1, 0);
        break;
    }
}

/* Returns 1 when the enemy's oriented hit box overlaps the owner's active companion (the entry
   find_active_entry picks), 0 when there is no active companion or they don't overlap. */
u32 enemy_touches_companion_oriented(struct Room *room, struct FieldObj *enemy)
{
    s16 box[8];
    u8 activeIdx;
    struct FieldObj *bro;
    u32 touching;

    if (find_active_entry(room, &activeIdx) == 0)
    {
        return 0;
    }
    bro = *(room->entries + activeIdx);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    touching = boxes_overlap_oriented(box, enemy, bro, box[4], box[5]);
    if ((u8)touching)
    {
        touching = 1;
    }
    return touching;
}

/* Puts the enemy to sleep: marks it dormant, clears the body's active bit, resets its record,
 * deactivates the body, and installs the idle state (enemy_run, enemy_collide_settle). */
void enemy_go_dormant_b(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    enemy_deactivate_body(enemy->u.enemy.body);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = enemy_collide_settle;
}

/* Returns 1 when the enemy's hit box overlaps the active companion's box, 0 otherwise (or when no
   companion is active). */
u8 enemy_companion_hit(struct Room *room, struct FieldObj *enemy)
{
    s16 box[8];
    u8 activeIdx;
    struct FieldObj *bro;

    if (find_active_entry(room, &activeIdx) == 0)
    {
        return 0;
    }
    bro = *(room->entries + activeIdx);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct SightParams, sight));
    if ((u8)boxes_overlap_oriented(box, enemy, bro, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* Falls the enemy home in 3D, one step per frame. When its last step is done it sets the landing
 * height (posZ + zOffset), clears arcPos, loads the wait timer (ai.waitTimer) from homeWait, then hands over to enemy_wait, which runs the timer out before
 * enemy_start_bump. */
void enemy_z_fall_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct CheepCheepParams *rec;
    u8 moving;

    rec = enemy->ai.rec;
    moving = enemy_move_step_xyz(enemy);
    if (moving == 0)
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_bump;
    }
}

/* Falling state: moves the enemy by its velocity (vx, vy) each frame while enemy_leap_z_step brings it down
 * to its height. Then the hover centre (pivotZ) becomes posZ + zOffset, the bob phase (arcPos) is
 * cleared, and the enemy goes on to enemy_hop_3d. */
void enemy_fall_pos(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 done;

    enemy->posX = enemy->posX + enemy->speedX;
    enemy->posY = enemy->posY + enemy->speedY;
    done = enemy_leap_z_step(enemy);
    if (done == 0)
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        handler[0] = enemy_hop_3d;
    }
}

/* Ends a bump attack: sets bit 4 of unk33E, resets the enemy's record, sets its landing height to just
 * above its current z (posZ + zOffset), clears arcPos and ai.timer, sets arcStep to 0x10, and switches it
 * to enemy_update_landing with enemy_start_bump as the sub-state. */
void bump_attack_enemy_reset_idle(struct Room *room, struct FieldObj *enemy)
{
    u16 timer;
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    timer = 0x10;
    enemy->arcStep = timer;
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_update_landing;
    enemy->ai.handler[0] = enemy_start_bump;
}

/* Clears the body's motion flags: stoppedByTiles, bits 5-7 of unk20C and hasShadow. */
void clear_obj_flags(struct FieldObj *body)
{
    body->stoppedByTiles = 0;
    body->stoppedByBros = 0;
    body->touchable = 0;
    body->solidToBros = 0;
    body->hasShadow = 0;
}

/* Ends a fall: the enemy goes to mode 4, the sprite's mode bits are cleared,
 * its vertical speed is set from returnSpeed, and the next state is enemy_check_axis. */
void enemy_fall_end_state(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GoomdiverParams *rec;

    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    rec = enemy->ai.rec;
    enemy->moveStepZ = rec->returnSpeed;
    *handler = enemy_check_axis;
}

/* Enemy state while it falls: drops the height (zOffset) by zspeed each frame, copies the body's prevSpriteY
   into the body's ai.vecY, and adds the gravity (ai.waitTimer) to zspeed. When the height reaches the floor
   it is set to 0 and the state moves on to enemy_fall_end_state. */
void enemy_fall_decay(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body;

    enemy->zOffset = enemy->zOffset - enemy->moveStepZ;
    body = enemy->u.enemy.body;
    body->ai.vecY = body->prevSpriteY;
    enemy->moveStepZ += enemy->ai.waitTimer;
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        *handler = enemy_fall_end_state;
    }
}

/* Counts an enemy body's wait timer (ai.timer) up one frame and sets its spriteOfsY to 0xF0. Once the count
 * passes 0x3B, the body is deactivated, loses its sprite link, and the enemy's state becomes
 * enemy_move_checked. */
void enemy_timer_expire(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body;

    body = enemy->u.enemy.body;
    body->spriteOfsY = 0xF0;
    if (++body->ai.timer > 0x3B)
    {
        obj_set_active(enemy->u.enemy.body, 0);
        obj_set_sprite_link(enemy->u.enemy.body, 0);
        *handler = enemy_move_checked;
    }
}

/* When the enemy is in its zone (enemy_bros_in_home finds it, code not -1), picks one of the record's four
 * entries at random, takes its value as ai.waitTimer, and sets the enemy to jump to its partner (mode 0). */
void enemy_zone_pick(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s8 zoneHit;
    u8 pick;

    zoneHit = enemy_bros_in_home(room, enemy, 0);
    if (zoneHit != -1)
    {
        const struct GoomdiverParams *rec;

        pick = rand_below(4, mt19937_next());
        rec = enemy->ai.rec;
        enemy->ai.waitTimer = *(rec->noticeTime + pick);
        enemy->ai.index = pick;
        enemy->state = 0;
        *handler = enemy_jump_partner;
    }
}

// Puts an enemy body to sleep: it goes inactive and unlinks from its sprite, its
// movement flags are cleared, and its sprite is reloaded with record 0xF.
void enemy_deactivate_body(struct FieldObj *body)
{
    obj_set_active(body, 0);
    obj_set_sprite_link(body, 0);
    body->airborne = 0;
    body->followsFloor = 0;
    body->stoppedByTiles = 1;
    body->activeOffscreen = 1;
    body->shadowKind = 1;
    body->hasShadow = 1;
    obj_load_record(body->sprite, 0xF, -1, NULL, 0);
}

// Raises the enemy by its vertical speed. When its offset (prevSpriteY) falls below its height
// (spriteHeight), it lands: flags are cleared, the sprite link is dropped and the state moves to
// enemy_zone_pick. owner is unused here.
void enemy_check_axis(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 offY;

    enemy->zOffset = enemy->zOffset + enemy->moveStepZ;
    offY = enemy->prevSpriteY;
    if (offY < -enemy->spriteHeight)
    {
        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        obj_set_sprite_link(enemy, 0);
        enemy->hasShadow = 0;
        *handler = enemy_zone_pick;
    }
}
