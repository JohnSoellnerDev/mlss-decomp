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

/* Runs the current step and lets the Parabeanie hover and bob, except while it aims, dives or flies home. */
void parabeanie_run(struct Room *room, struct FieldObj *enemy)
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
    if (next == parabeanie_start_aim || next == parabeanie_dive || next == parabeanie_start_return ||
        next == parabeanie_return)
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

/* Wanders and looks for a bro every lookInterval frames; one in sight is dived at. */
void parabeanie_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[0] = parabeanie_start_aim;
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
    handler[3] = parabeanie_start_wander;
}

/* Has seen a bro: turns to them and aims for aimTime frames. */
void parabeanie_start_aim(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 variant;
    u8 facing;

    /* the hero in front, or the leading one (playerSteers) */
    bro = enemy_target_bro(room);
    variant = rand_below(4, mt19937_next());
    ai->index = variant;
    enemy->state = 1;
    enemy->sprite->animSpeed = *(rec->aimAnimSpeed + ai->index);
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    obj_set_cell_coord(enemy, facing + 4, 0);
    ai->bit4 = 0; /* not ENEMY_AI_MOVING */
    ai->waitTimer = *(rec->aimTime + ai->index);
    handler[0] = parabeanie_dive;
}

/* Keeps facing the bro while it aims, then dives to where they will be in 16 frames. */
void parabeanie_dive(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct ParabeanieParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;

    if (enemy->ai.waitTimer != 0)
    {
        /* the hero in front, or the leading one (playerSteers) */
        bro = enemy_target_bro(room);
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
            *handler = parabeanie_start_return;
        }
    }
}

/* Starts a wandering move near the bro. */
void tanoomba_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    bro = enemy_target_bro(room);
    enemy_wander_to(room, enemy, bro, kick, speed, wander->stepXChance, wander->stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    *handler = tanoomba_wander;
}

/* Wanders and looks for the bros every lookInterval frames. It only goes for one that stands on its own
 * floor. */
void tanoomba_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        if (tanoomba_sees_bro(room, enemy, &bro))
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (point_in_box(box, enemy, 0x7FFF, 0))
            {
                if (bro->posZ == enemy->posZ)
                {
                    handler[0] = tanoomba_notice;
                    return;
                }
                if (bro != room->subB && room->subB->posZ == enemy->posZ)
                {
                    handler[0] = tanoomba_notice;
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
    handler[3] = tanoomba_start_wander;
}

/* Has seen a bro: turns to them and shows it for noticeTime frames. */
void tanoomba_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct TanoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 facing;
    s32 pick;
    u32 zero;
    u16 wait;
    u16 *variant;

    bro = enemy_target_bro(room);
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
    *handler = tanoomba_notice_wait;
}

/* Starts walking to the bro; where it stands is the home to come back to. */
void tanoomba_start_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    bro = enemy_target_bro(room);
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
    *handler = tanoomba_chase;
}

/* Walks after the active bro in short bursts, each aimed anew, and goes home when it has left its area or
 * there is no active bro. */
void tanoomba_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            *handler = tanoomba_start_return;
            return;
        }
        if (find_active_entry(room, &activeIdx) == 0)
        {
            *handler = tanoomba_start_return;
            return;
        }
        bro = *(room->entries + activeIdx);
        if (bro->posZ != enemy->posZ)
        {
            if (bro != room->subB && room->subB->posZ != enemy->posZ)
            {
                *handler = tanoomba_start_return;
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

/* Starts the way home. */
void tanoomba_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    *handler = tanoomba_return;
}

/* tanoomba_sees_bro without the test for NULL. */
static inline u8 bob_omb_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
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

/* Starts a wandering move near the bro; with its fuse lit (ai.bit4) it runs fast. */
void bob_omb_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        enemy->sprite->animSpeed = *(rec->litAnimSpeed + enemy->ai.index);
        speed = *(rec->litSpeed + enemy->ai.index);
        kick = *(rec->litLength + rand_below(2, mt19937_next()));
        offX = rec->litStepXChance;
        offY = rec->litStepYChance;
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
    bro = enemy_target_bro(room);
    enemy_wander_to(room, enemy, bro, kick, speed, offX, offY, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    // facing / 2
    cell = DIV(enemy->dir, 2);
    obj_set_cell_coord(enemy, cell + cellOffset, 0);
    *handler = bob_omb_wander;
}

/* Wanders and charges at a bro on its own floor. With litChance percent after a move its fuse is lit: then
 * it only runs around for litTime frames and swells at the end. litPause (counted in homeZOffset) lies
 * between two of these runs. */
void bob_omb_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            if (bob_omb_sees_bro(room, enemy, &bro))
            {
                if (bro->posZ == enemy->posZ)
                {
                    *handler = bob_omb_notice;
                    return;
                }
                if (bro != room->subB && room->subB->posZ == enemy->posZ)
                {
                    *handler = bob_omb_notice;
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
            home->homeZOffset = rec->litPause;
            home->bit4 = 0;
            *handler = bob_omb_start_swell;
            return;
        }
    }
    else if (home->homeZOffset != 0)
    {
        home->homeZOffset--;
    }
    if (enemy_move_step_4(enemy))
        return;
    if (!home->bit4 && home->homeZOffset == 0 && (u8)rand_below(100, mt19937_next()) < rec->litChance)
    {
        enemy->state = 2;
        cell = DIV(enemy->dir, 2);
        obj_set_cell_coord(enemy, cell + 4, 0);
        home->bit4 = 1;
        *handler = bob_omb_start_swell;
    }
    else if (home->bit4)
    {
        *handler = bob_omb_start_wander;
    }
    else
    {
        home->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        handler[0] = enemy_wait;
        handler[3] = bob_omb_start_wander;
    }
}

/* Has seen a bro: turns to them and waits noticeTime frames; where it stands is the home to come back to. */
void bob_omb_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *home = &enemy->ai;
    const struct BobOmbParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u8 wait;

    bro = enemy_target_bro(room);
    enemy->state = 1;
    enemy->animSpeed = *(rec->noticeAnimSpeed + home->index);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    obj_set_cell_coord(enemy, DIV(enemy->dir, 2), 0);
    wait = *(rec->noticeTime + home->index);

    home->waitTimer = wait;
    home->homeX = enemy->posX;
    home->homeY = enemy->posY;
    *handler = bob_omb_charge;
}

/* Charges at where the bro will be in 20 frames once the wait is over. After that it wanders on if it is
 * still in its home, else it goes back. */
void bob_omb_charge(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[0] = bob_omb_lost_bro;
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
            handler[1] = bob_omb_start_wander;
        }
        else
        {
            handler[0] = bob_omb_start_return;
        }
    }
}

/* No active bro to charge at: its animation slows down or speeds up until the time is over. */
void bob_omb_lost_bro(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[1] = bob_omb_start_wander;
        }
        else
        {
            handler[0] = bob_omb_start_return;
        }
    }
}

/* Starts the way home. */
void bob_omb_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    *handler = bob_omb_return;
}

/* Walks home, then waits and goes on wandering. */
void bob_omb_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = bob_omb_start_wander;
    }
}

/* The fuse has burnt down: swells to swellScale. */
void bob_omb_start_swell(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    obj_tween_scale_x(enemy, 2, 0, rec->swellScale, rec->swellTime);
    obj_step_tweens(enemy);
    enemy->ai.ready = 0;
    handler[0] = bob_omb_swell;
}

/* Behaviour 22: a Bob-omb. */
void bob_omb_start(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.bit4 = 0;
    enemy->ai.homeZOffset = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = bob_omb_start_wander;
}

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
u8 tanoomba_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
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

/* Walks home, then waits and goes on wandering. */
void tanoomba_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TanoombaParams *rec = enemy->ai.rec;

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(rec->homeWait + enemy->ai.index);
        handler[0] = enemy_wait;
        handler[3] = enemy_start_stroll;
        handler[1] = tanoomba_start_wander;
    }
}

/* Waits for the end of the animation and the noticeTime, then chases. */
void tanoomba_notice_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        if (--enemy->ai.waitTimer == 0)
        {
            handler[0] = tanoomba_start_chase;
        }
    }
}

/* Behaviour 21: a Tanoomba. */
void tanoomba_start(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = tanoomba_start_wander;
}

/* Flies home, then waits and goes on wandering. */
void parabeanie_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[1] = parabeanie_start_wander;
    }
}

/* Starts the way back up to where the dive began. */
void parabeanie_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[0] = parabeanie_return;
}

/* Starts a wandering move near the bro. */
void parabeanie_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    /* Starts a wander to a random edge of the box: picks a speed and a step count from the enemy's
       table at random, walks to the edge with them, then moves on to parabeanie_wander. */
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = *(wander->speed + distIdx);
    s32 stepsIdx = rand_below(2, mt19937_next());

    enemy_wander_straight(enemy, *(wander->length + stepsIdx), speed);
    handler[0] = parabeanie_wander;
}

/* Behaviour 17: a Parabeanie. */
void parabeanie_start(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct ParabeanieParams *rec = enemy->ai.rec;

    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = rec->hover.bobSpeed;
    enemy->ai.timer = 0;
    enemy->ai.state = parabeanie_run;
    enemy->ai.handler[0] = parabeanie_start_wander;
}

/* Unused: picks one of the four moods. */
void lakipea_pick_mood(struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct LakipeaParams *rec = ai->rec;

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(rec->followAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = *(((const struct LakipeaParams *)ai->rec)->wait + enemy->ai.index);
    enemy->ai.handler[0] = lakipea_wait_throw;
}

/* Whether `target` is behind one of the enemy's barriers, seen from the enemy. */
u8 sharpea_behind_barrier(struct FieldObj *enemy, struct FieldObj *target)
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

/* Does nothing while the Lakipea holds it. */
void sharpea_held(void)
{
}

/* The Lakipea has thrown it: it becomes visible and flies (sharpea_fly). */
void sharpea_thrown_start(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Behaviour 19: a Sharpea on its own. */
void sharpea_start(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = sharpea_start_wander;
}

/* Rises to its hovering height, faster and faster. */
void paratroopea_take_off_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->zOffset += 0x100;
    if (enemy->posZ + enemy->zOffset >= enemy->moveDestZ)
    {
        enemy->ai.state = paratroopea_run;
        handler[0] = paratroopea_start_wander;
    }
}

/* Sits down on the ground. */
void paratroopea_sit(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    obj_load_record(enemy->sprite, enemy->sprite->anim, 2, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    enemy->zOffset = 0;
    handler[0] = paratroopea_sit_wait;
}

/* Flies home, then waits and goes on wandering. */
void paratroopea_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Climbs back to its hovering height. After that it wanders on if it is still in its home, else it goes
 * back. */
void paratroopea_climb(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Falls after the strike until fallWait is over, then goes on with handler[1]. */
void paratroopea_fall(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Rises above the bro. */
void paratroopea_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (!enemy_move_step_xyz(enemy))
    {
        *handler = paratroopea_start_strike;
    }
}

/* Whether the active bro is in the enemy's sight; they go to *out, which may be NULL. */
u8 troopea_sees_bro(struct Room *room, struct FieldObj *enemy, struct FieldObj **out)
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

/* Walks back until it is in its home or can get no further. */
void troopea_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (!point_in_box(box, enemy, box[4], box[5]) && enemy_move_step_5(enemy))
    {
        return;
    }
    handler[0] = troopea_start_wander;
}

/* Dashes at where the bro will be in 16 frames; where it stands is the home to come back to. */
void troopea_start_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro = room->subA;
    u16 speed;

    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    speed = *(((const struct TroopeaParams *)ai->rec)->dashSpeed + ai->index);
    enemy_start_move(enemy, bro->posX + (bro->speedX << 4), bro->posY + (bro->speedY << 4), speed, (u8)0);
    *handler = troopea_dash;
}

/* Waits until it is in its shell; the shell is only 6 pixels high. */
void troopea_notice_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->boxHeight = 0x600;
        enemy->state = 0;
        handler[0] = troopea_ready_dash;
    }
}

/* Behaviour 23: a Troopea or an Elite Troopea. */
void troopea_start(void *room, struct FieldObj *enemy, EnemyFn *handler)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = troopea_start_wander;
}

/* Behaviour 46, unused: does nothing. */
void enemy_mode_none(void)
{
}

/* Unused: wanders and rushes at a bro in reach. */
void enemy_mode_wander_rush(void *room, struct FieldObj *enemy)
{
    enemy->ai.waitTimer = 0x1E;
    enemy->ai.handler[0] = enemy_wait;
    enemy->ai.prep = enemy_start_stroll;
    enemy->moveSpeed = 0x200;
    enemy->ai.nextHandler = enemy_start_wander_rush;
}

/* Shrinks again once it is as big as it gets, then goes on wandering. */
void bob_omb_swell(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct BobOmbParams *rec = enemy->ai.rec;

    if (!enemy->ai.ready)
    {
        if (!obj_scale_x_tween_running(enemy))
        {
            obj_tween_scale_x(enemy, 2, 0, 0x100, rec->shrinkTime);
            obj_step_tweens(enemy);
            enemy->ai.ready = 1;
        }
    }
    else if (!obj_scale_x_tween_running(enemy))
    {
        enemy->ai.waitTimer = rec->litTime;
        handler[0] = bob_omb_start_wander;
    }
}

/* Sits until the active bro is in its zone. */
void paratroopea_sit_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Dashes, then comes out of its shell. After that it wanders on if it is still in its home, else it goes
 * back. */
void troopea_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s16 box[8];

    if (!enemy_move_step_5(enemy))
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        enemy->ai.waitTimer = ((const struct TroopeaParams *)enemy->ai.rec)->homeWait[0];
        if (point_in_box(box, enemy, 0x7FFF, 0))
        {
            handler[0] = enemy_wait;
            handler[3] = troopea_leave_shell;
            handler[2] = enemy_start_stroll;
            handler[1] = troopea_start_wander;
        }
        else
        {
            handler[0] = enemy_wait;
            handler[3] = troopea_leave_shell;
            handler[2] = troopea_start_return;
        }
    }
}

/* Starts to come out of its shell. */
void troopea_leave_shell(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct TroopeaParams *rec = enemy->ai.rec;

    enemy->sprite->animSpeed = *(rec->shrinkAnimSpeed + enemy->ai.index);
    enemy->state = 1;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj_load_record(enemy->sprite, 5, 0, NULL, 0);
    sprite_step_e6a0(enemy->sprite);
    handler[0] = troopea_leave_shell_wait;
}

/* Waits until it stands again; it is 18 pixels high then. */
void troopea_leave_shell_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Wanders until the active bro is in its sight. */
void spiny_wander(struct Room *room, struct FieldObj *enemy)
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
            enemy->ai.state = spiny_enter_chase;
            enemy->ai.nextState = spiny_chase;
        }
    }
}

/* Turns to the bro. Once ready it dashes if they are close enough (attack), else it goes back to wandering. */
void spiny_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *out)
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
            enemy->ai.state = spiny_dash;
            enemy->ai.nextState = spiny_enter_wander;
            *handler = enemy_start_dash;
            enemy->ai.handler[1] = enemy_start_dash;
            return;
        }
    }
    ai->state = spiny_enter_wander;
}

/* Dashes until the move is over or something stops it. */
void spiny_dash(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.handler[0](room, enemy, &enemy->ai.handler[0]);
    if (enemy->ai.ready || (enemy->ai.bit2 & enemy->ai.bit3))
    {
        enemy->ai.state = enemy->ai.nextState;
    }
}

/* Loads the parameters of the chase and changes to ai.nextState. */
void spiny_enter_chase(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, PARAM_INDEX(struct SpinyParams, chaseGroups));
    enemy->ai.state = enemy->ai.nextState;
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    obj_set_cell_coord(enemy, 4, 0);
    enemy->ai.state(room, enemy);
}

void spiny_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->state = 3;
    enemy->ai.state = spiny_wander;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    spiny_wander(room, enemy);
}

/* Behaviour 25: a Spiny that dashes at the bros. */
void spiny_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->moveStopsAtObjs = 1;
    spiny_enter_wander(room, enemy);
}

/* Hangs in its tree until the active bro is in its zone, then lets go. */
void pestnut_wait_hidden(struct Room *room, struct FieldObj *enemy)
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
    enemy->ai.nextState = pestnut_enter_wander;
    enemy->ai.handler[0] = pestnut_fall;
    enemy->ai.handler[1] = pestnut_fall;
    state(room, enemy);
}

/* Once it has opened: walks to the point `next` of its sensor, away from the tree. */
void pestnut_start_leave(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = pestnut_leave;
    }
}

/* Wanders and looks for the active bro every lookInterval frames; it goes for one that is in its zone and in
 * its sight. */
void pestnut_wander(struct Room *room, struct FieldObj *enemy)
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
                    enemy->ai.state = pestnut_enter_chase;
                    enemy->ai.nextState = pestnut_chase;
                }
            }
        }
    }
    else
    {
        enemy->ai.timer--;
    }
}

// Chase step, set by pestnut_wander once the enemy has spotted a bro: turns the
// enemy toward the active bro (one of 8 directions), runs its movement handler (0x1A0),
// and when bit 0 of 0x1D6 is set checks the bro again. Inside the sensor area and the
// record's attack box (HuntParams.attack) it engages (pestnut_start_dash); otherwise it gives up and
// goes back to waiting (pestnut_enter_wander).
void pestnut_chase(struct Room *room, struct FieldObj *enemy)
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
                ai->nextState = pestnut_enter_wander;
                *handler = pestnut_start_dash;
                return;
            }
        }
        ai->state = pestnut_enter_wander;
    }
}

/* Behaviour 27: a Chuck Guy. The body it throws is put away. */
void chuck_guy_start(struct Room *room, struct FieldObj *enemy)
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

/* Starts a wandering move near the bro. */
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
    bro = enemy_target_bro(room);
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
    *handler = chuck_guy_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. */
void chuck_guy_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
                *handler = chuck_guy_notice_wait;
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

/* Has seen a bro: keeps facing them for noticeTime frames, then throws. */
void chuck_guy_notice_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = chuck_guy_start_throw;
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

/* Picks a mood and starts to throw at the bro, if the body has room in front of it. */
void chuck_guy_start_throw(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    bro = enemy_target_bro(room);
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
    *handler = chuck_guy_wind_up;
}

/* Throws the body: it flies over the bro to the point as far behind them as the Chuck Guy is in front. */
void chuck_guy_throw(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

    target = enemy_target_bro(room);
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
    *handler = chuck_guy_fly_body;
}

/* Flies the thrown body until it hits a tile, a rock or a bro, then waits and goes on wandering. */
void chuck_guy_fly_body(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Waits for the first frame of the throw to end. */
void chuck_guy_wind_up(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->sprite->frame == 0 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        *handler = chuck_guy_throw;
    }
}

/* Starts a dash at the active bro, or at the leader if none is active. */
void pestnut_start_dash(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Loads the parameters of the chase and changes to ai.nextState. */
void pestnut_enter_chase(struct Room *room, struct FieldObj *enemy)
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

void pestnut_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    void (*wait)(struct Room *, struct FieldObj *);

    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = pestnut_wander;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    wait = pestnut_wander;
    wait(room, enemy);
}

/* Walks away from the tree. From then on tiles stop it. */
void pestnut_leave(struct Room *room, struct FieldObj *enemy)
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

/* Falls from the tree and starts to open. */
void pestnut_fall(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        enemy->activeOffscreen = 0;
        obj_set_cell_coord(enemy, 6, 0);
        flags_obj_set_mode(enemy, 0x10);
        enemy->state = 1;
        *handler = pestnut_start_leave;
    }
}

/* Behaviour 26: a Pestnut. */
void pestnut_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    obj_set_cell_coord(enemy, 5, 0);
    enemy->state = 0;
    enemy->blockedByOpenTop = 0;
    enemy->usesUpperFloor = 0;
    enemy->moveStopsAtObjs = 1;
    pestnut_wait_hidden(room, enemy);
}

/* Wanders and looks for the active bro every lookInterval frames. */
void laser_snifit_wander(struct Room *room, struct FieldObj *enemy)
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
                enemy->ai.state = laser_snifit_enter_face_bro;
                enemy->ai.nextState = laser_snifit_face_bro;
            }
        }
    }
    else
    {
        enemy->ai.timer = timer - 1;
    }
}

/* Has seen a bro: keeps facing them. Once ready it lines up with them if they are close enough (attack),
 * else it wanders on. */
void laser_snifit_face_bro(struct Room *room, struct FieldObj *enemy)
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
            ai->state = laser_snifit_line_up;
            *handler = laser_snifit_start_align;
            ai->handler[1] = laser_snifit_start_align;
        }
        else
        {
            enemy->state = 3;
            ai->state = laser_snifit_enter_wander;
        }
    }
}

/* Walks until it is level with the bro. If it is, it shoots; if it was stopped it goes back to facing the
 * bro or wanders on. */
void laser_snifit_line_up(struct Room *room, struct FieldObj *enemy)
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
            ai->state = laser_snifit_charge;
            ai->nextState = laser_snifit_shoot;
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
                ai->nextState = laser_snifit_enter_wander;
            }
            else
            {
                ai->state = laser_snifit_enter_wander;
            }
        }
        else
        {
            ai->state = laser_snifit_enter_face_bro;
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
            ai->state = laser_snifit_enter_face_bro;
        }
    }
}

/* Charges up: the animation runs six times, then the laser appears at its mouth. */
void laser_snifit_charge(struct Room *room, struct FieldObj *enemy)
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
    body->ai.handler[0] = laser_snifit_fire;
}

/* Fires the laser straight ahead, as far as it gets; if it would start inside a wall it is put away. */
void laser_snifit_fire(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        enemy->ai.state = laser_snifit_enter_wander;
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
    *handler = laser_snifit_fly_laser;
}

/* Starts a wandering move near the bro: along one axis, diagonally, or either (VirusParams.mode). */
void virus_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    bro = enemy_target_bro(room);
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
    *handler = virus_wander;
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

/* Wanders and looks for a bro every lookInterval frames. */
void virus_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct VirusParams *rec = enemy->ai.rec;
    s32 unused[4];

    if (enemy_move_step_3(enemy) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        enemy->ai.waitTimer = *(ai->params.wander.wait + pick);
        handler[0] = enemy_wait;
        handler[3] = virus_start_wander;
    }
    if (enemy->ai.timer == 0)
    {
        if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, OFFSET_OF(struct VirusParams, sight),
                                BOX_HIT_EITHER) != 0)
        {
            if (virus_sees_bro(room, enemy) == 0)
            {
                return;
            }
            handler[0] = virus_notice;
        }
        enemy->ai.timer = rec->lookInterval; // sense interval
    }
    else
    {
        enemy->ai.timer--;
    }
}

/* Has seen a bro: picks a mood and drifts after them for noticeTime frames. */
void virus_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct VirusParams *rec = enemy->ai.rec;

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->ai.waitTimer = *(rec->noticeTime + enemy->ai.index);
    enemy->state = 4;
    enemy->sprite->anim = 4;
    obj_refresh_sub_attr(enemy);
    enemy->sprite->animSpeed = 0x10;
    handler[0] = virus_follow;
}

/* Drifts after the active bro until noticeTime is over, then gets ready to leap. */
void virus_follow(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

    if (virus_sees_bro(room, enemy) == 0)
    {
        handler[0] = virus_start_wander;
        return;
    }
    if (enemy->ai.waitTimer != 0)
    {
        enemy->ai.waitTimer--;
        if (find_active_entry(room, &memberIdx) == 0)
        {
            handler[0] = virus_start_wander;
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
        handler[0] = virus_start_ready;
    }
}

/* Stops and starts to crouch. */
void virus_start_ready(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[0] = virus_ready;
}

/* Turns to the bro for the leap and waits for both animations. */
void virus_ready(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 memberIndex;
    struct FieldObj *bro;
    s32 facing;
    s32 quadrant;

    if (virus_sees_bro(room, enemy) == 0)
    {
        handler[0] = virus_start_wander;
        return;
    }
    if (find_active_entry(room, &memberIndex) == 0)
    {
        handler[0] = virus_start_wander;
        return;
    }
    if (!enemy->sprite->flags.bits.animDone)
    {
        return;
    }
    if (enemy->sprite->anim == 5 || enemy->sprite->anim == 8 || enemy->sprite->anim == 0xB)
    {
        handler[0] = virus_start_leap;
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

/* Leaps at where the bro will be in 6 frames; the starting point is kept as the home to come back to. */
void virus_start_leap(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

    bro = enemy_target_bro(room);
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
    handler[0] = virus_leap;
}

/* Has landed: waits 20 frames. */
void virus_land(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[0] = virus_landed_wait;
}

/* Goes back to where the leap started if that has taken it out of its home, else waits and wanders on. */
void virus_landed_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[3] = virus_start_wander;
        }
        else
        {
            speed = *(rec->homeSpeed + enemy_mood(enemy));
            enemy->sprite->animSpeed = *(rec->homeAnimSpeed + enemy_mood(enemy));
            enemy->state = 3;
            virus_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->posZ, speed, (u8)0, handler,
                             enemy_wait);
            handler[3] = virus_start_wander;
        }
    }
}

/* Whether the bro is on a side that the enemy looks to. One that is not oneSided looks everywhere. */
u8 virus_sees_bro(struct Room *room, struct FieldObj *enemy)
{
    const struct VirusSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    u8 sides;

    if (sensor->oneSided == 0)
    {
        return 1;
    }
    bro = enemy_target_bro(room);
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

/* Starts a move through the air; `next` follows on it. */
void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 arg4, ByteArg arg5, EnemyFn *handler,
                      EnemyFn handler_next)
{
    struct FieldObjAi *ai;

    ai = &enemy->ai;
    enemy_start_move_xyz(enemy, x, y, z, arg4, arg5);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    handler[0] = virus_move;
    ai->handler[1] = handler_next;
}

/* Leaps until it is on the ground again. */
void virus_leap(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    s32 unused[4];

    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
    if (enemy_leap_z_step(enemy) == 0)
    {
        enemy->hasShadow = 0;
        handler[0] = virus_land;
    }
}

/* Behaviour 29: a virus. */
void virus_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = virus_start_wander;
}

/* Flies the laser until it hits something or is off the screen. */
void laser_snifit_fly_laser(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Runs the laser until the animation of the shot is over; then it wanders on. */
void laser_snifit_shoot(struct Room *room, struct FieldObj *enemy)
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
        enemy->ai.state = laser_snifit_enter_wander;
    }
}

void laser_snifit_enter_face_bro(struct Room *room, struct FieldObj *enemy)
{
    void (*state)(struct Room *, struct FieldObj *);

    enemy_load_wander(enemy, PARAM_INDEX(struct HuntParams, chase));
    enemy->ai.state = laser_snifit_face_bro;
    enemy->ai.handler[0] = enemy_start_notice;
    enemy->ai.handler[1] = enemy_start_notice;
    enemy->state = 1;
    state = enemy->ai.state;
    state(room, enemy);
}

void laser_snifit_enter_wander(struct Room *room, struct FieldObj *enemy)
{
    void (*wait)(struct Room *, struct FieldObj *);

    enemy_load_packed_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy_load_timer(enemy, PARAM_INDEX(struct HuntParams, lookInterval));
    enemy->ai.state = laser_snifit_wander;
    enemy->ai.handler[0] = enemy_start_wander_move;
    enemy->ai.handler[1] = enemy_start_wander_move;
    wait = laser_snifit_wander;
    wait(room, enemy);
}

/* Behaviour 28: a Laser Snifit; its body is the laser. */
void laser_snifit_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy->moveStopsAtObjs = 1;
    enemy->u.enemy.body->ai.handler[0] = NULL;
    enemy->u.enemy.hidesBodyForBattle = 1;
    laser_snifit_enter_wander(room, enemy);
}

/* Runs the move of virus_start_move. */
void virus_move(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_move_step_xyz(enemy) == 0)
    {
        handler[0] = enemy->ai.handler[1];
    }
}

/* Wanders until a bro is in its zone, or in its sight if it has no zone. */
void gritty_goomba_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    s16 box[8];
    struct FieldObj *bro;

    if (((const struct GuardSensor *)enemy->ai.sensor)->hasZone != 0)
    {
        bro = enemy_target_bro(room);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GuardSensor, zone));
        if (point_in_box(box, bro, 0x7FFF, 0))
        {
            handler[0] = gritty_goomba_start_hop;
            return;
        }
    }
    else if (enemy_box_hits_bros(room, enemy, BOX_IN_PARAMS | BOX_U8, 0x18, BOX_HIT_EITHER))
    {
        handler[0] = gritty_goomba_start_hop;
        return;
    }
    if (enemy_move_step_4(enemy) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ai->waitTimer = *(wander->wait + pick);
        handler[0] = enemy_wait;
        handler[3] = gritty_goomba_start_wander;
    }
}

/* Hops on the spot `hops` times, facing the bro, then leaps. */
void gritty_goomba_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[0] = gritty_goomba_start_leap;
        }
    }
    else if (enemy_leap_z_step(enemy) == 0)
        enemy->ai.bit4 = 1;
}

/* Behaviour 31: an Anuboo. */
void anuboo_start(struct Room *room, struct FieldObj *enemy)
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
    enemy->ai.handler[0] = anuboo_look;
}

/* Stands and turns to a random side every 30 frames. A bro in its sight makes it vanish and come up next to
 * them. */
void anuboo_look(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 heroSlot;
    u8 facing;
    u32 randomFacing;
    struct FieldObj *bro;

    if (enemy->ai.bit2)
    {
        enemy->ai.bit2 = 0;
        handler[0] = anuboo_start_vanish;
        handler[2] = anuboo_appear;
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

/* Starts to vanish; from now on the bros can walk through it. */
void anuboo_start_vanish(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[0] = anuboo_vanish;
}

/* Shakes from side to side, two steps each way, flickering; after moveTime frames goes on with handler[2]. */
void anuboo_vanish(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

/* Comes up on one of four random spots around the bro, two of them in front of and behind them. Without a
 * free one in four tries it stays where it was. */
void anuboo_appear(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
            handler[0] = anuboo_appear_shake;
            return;
        }
    }
    obj_set_or_add_pos(enemy, enemy->prev.posX, enemy->prev.posY, enemy->prev.posZ, 0, 0);
    handler[0] = anuboo_appear_shake;
}

/* Shakes as in anuboo_vanish, then is solid again and aims. */
void anuboo_appear_shake(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[0] = anuboo_aim;
    }
}

/* Turns to the bro and aims for aimTime frames. */
void anuboo_aim(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct AnubooParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u32 facing;

    bro = enemy_target_bro(room);
    enemy->state = 1;
    enemy->sprite->animSpeed = *(rec->aimAnimSpeed + ai->index);
    /* posX, posY: ent's x and y */
    facing = UDIV(vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY), 2);
    obj_set_cell_coord(enemy, facing + 4, 0);
    /* frames to wait: enemy_wait counts ai.waitTimer down, then switches to state_out[3] */
    ai->waitTimer = *(rec->aimTime + ai->index);
    handler[0] = enemy_wait;
    handler[3] = anuboo_throw;
}

void anuboo_throw(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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

    bro = enemy_target_bro(room);
    cell = UDIV(enemy->dir, 2);

    anuboo_reset_body(body);
    obj_set_active(body, 1);
    obj_set_sprite_link(body, 1);

    switch (cell)
    {
    case 0:
        if (!(bro->posY - enemy->posY < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = anuboo_start_vanish;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400, 1, cell);
        break;
    case 1:
        if (!(bro->posX - enemy->posX > 0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = anuboo_start_vanish;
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
            handler[0] = anuboo_start_vanish;
            return;
        }
        obj_set_or_add_pos(body, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 0x1400, 1, 0);
        break;
    case 3:
        if (!(bro->posX - enemy->posX < -0x1000))
        {
            obj_set_active(body, 0);
            obj_set_sprite_link(body, 0);
            handler[0] = anuboo_start_vanish;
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
    handler[0] = anuboo_fly_body;
}

/* Flies what it has thrown until it hits something. Then the Anuboo vanishes, and comes up next to a bro if
 * one is in its zone, else at home. */
void anuboo_fly_body(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[3] = anuboo_start_vanish;
    if (enemy_bros_in_home(room, enemy, 0) != -1)
    {
        handler[2] = anuboo_appear;
    }
    else
    {
        handler[2] = anuboo_return;
    }
}

/* Shakes as in anuboo_vanish, then is solid again and looks around. */
void anuboo_return_shake(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[0] = anuboo_look;
    }
}

/* Sets how the thrown body meets the bros and the map. */
void anuboo_reset_body(struct FieldObj *enemy)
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

/* Comes up at home. */
void anuboo_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    obj_set_or_add_pos(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0,
                       0);
    enemy->moveStepZ = 0x200;
    enemy->moveTime = 0x3C;
    handler[0] = anuboo_return_shake;
}

/* Leaps to where the bro is; the starting point is the home to come back to. */
void gritty_goomba_start_leap(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    s32 pick;
    u16 speed;
    u8 zero = 0;

    bro = enemy_target_bro(room);
    pick = rand_below(4, mt19937_next());
    speed = *(rec->leapSpeed + pick);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, zero);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    *handler = gritty_goomba_leap;
}

/* Has seen a bro: picks how often it hops. */
void gritty_goomba_start_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    s32 pick = rand_below(4, mt19937_next());

    enemy->ai.timer = *(rec->hops + pick);
    enemy->ai.bit4 = 1;
    enemy->shadowKind = 1;
    enemy->hasShadow = 1;
    enemy->state = 1;
    handler[0] = gritty_goomba_hop;
}

void gritty_goomba_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = *(wander->speed + distIdx);
    s32 stepsIdx = rand_below(2, mt19937_next());
    u16 steps = *(wander->length + stepsIdx);

    enemy_wander_straight(enemy, steps, speed);
    enemy->state = 3;
    handler[0] = gritty_goomba_wander;
}

/* Behaviour 30: a Gritty Goomba. */
void gritty_goomba_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = gritty_goomba_start_wander;
}

/* Leaps until the move is over. */
void gritty_goomba_leap(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    if (enemy_move_step_5(enemy) == 0)
    {
        handler[0] = gritty_goomba_start_return;
    }
}

void gritty_goomba_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;
    s32 pick = rand_below(4, mt19937_next());
    u16 speed = *(rec->homeSpeed + pick);
    enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, (u8)0);
    *handler = gritty_goomba_return;
}

/* Goes back to where the leap started, waits and wanders on. */
void gritty_goomba_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GrittyGoombaParams *rec = enemy->ai.rec;

    if (enemy_move_step_5(enemy) == 0)
    {
        enemy->ai.waitTimer = rec->homeWait;
        handler[0] = enemy_wait;
        handler[3] = gritty_goomba_start_wander;
    }
}

/* Behaviour 32: a Goomdiver; its body is the shadow that falls ahead of a bro. It is invisible until it
 * dives. */
void goomdiver_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    goomdiver_reset_body(enemy->u.enemy.body);
    enemy->state = 0;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    obj_set_sprite_link(enemy, 0);
    enemy->hasShadow = 0;
    enemy->activeOffscreen = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = goomdiver_wait;
}

/* Puts the shadow on the ground ahead of the running bro (further ahead when both bros are in the air), if
 * there is room. */
void goomdiver_mark(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    *handler = goomdiver_mark_wait;
}

/* Appears high above the shadow and dives. */
void goomdiver_start_dive(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[0] = goomdiver_start_return;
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
    handler[0] = goomdiver_dive;
}

/* Moves the hovering height towards `target` above the ground, 0x60 a frame. */
static inline void cheep_cheep_hover(s32 *hoverZ, struct FieldObj *enemy, s32 target)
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

/* Runs the current step and lets the Cheep Cheep bob 32 pixels above the ground, except while it hops. */
void cheep_cheep_run(struct Room *room, struct FieldObj *enemy)
{
    EnemyFn next;
    s32 hoverHeight;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;

    enemy->ai.handler[0](room, enemy, &enemy->ai.handler[0]);
    next = enemy->ai.handler[0];
    if (next == cheep_cheep_start_hop || next == cheep_cheep_hop)
        return;
    hoverHeight = enemy->pivotZ - enemy->posZ;
    bob = gSineTable[enemy->arcPos & 0xFF] / 0x40;
    enemy->zOffset = hoverHeight + bob * 2;
    bobSpeed = enemy->arcStep;
    phaseStep = enemy->sprite->animSpeed * bobSpeed + 8;
    enemy->arcPos = ((phaseStep / 0x10) + enemy->arcPos) & 0xFF;
    cheep_cheep_hover(&enemy->pivotZ, enemy, 0x2000);
}

/* Starts a wandering move near the bro. */
void cheep_cheep_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *wander;
    struct FieldObj *bro;
    u8 pick;
    u16 offset;

    wander = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    bro = enemy_target_bro(room);
    offset = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, bro, offset, *(wander->speed + pick), wander->stepXChance,
                    wander->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->state = 3;
    enemy->sprite->animSpeed = *(wander->animSpeed + pick);
    *handler = cheep_cheep_wander;
}

/* Wanders and looks for the active bro every lookInterval frames; one in its sight and near enough
 * (chaseReach) is chased. */
void cheep_cheep_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
                cheep_cheep_sees_bro(room, enemy) != 0)
            {
                handler[0] = cheep_cheep_start_chase;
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
        handler[3] = cheep_cheep_start_wander;
    }
}

/* Heads for where the bro is now, for chaseTime frames. */
void cheep_cheep_start_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai;
    const struct CheepCheepParams *rec;
    struct FieldObj *bro;
    u8 zero;
    u16 chaseTime;
    u16 speed;

    ai = &enemy->ai;
    rec = enemy->ai.rec;
    bro = enemy_target_bro(room);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy->sprite->animSpeed = *(rec->chaseAnimSpeed + ai->index);
    speed = *(rec->chaseSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, zero = 0);
    chaseTime = *(rec->chaseTime + ai->index);
    ai->waitTimer = chaseTime;
    *handler = cheep_cheep_chase;
}

/* Chases until the bro gets out of hopReach, then hops at them. */
void cheep_cheep_chase(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;

    s16 box[8];

    bro = enemy_target_bro(room);
    enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8, OFFSET_OF(struct CheepCheepParams, hopReach));
    if ((u8)boxes_overlap(box, enemy, bro, 0x7FFF, 0x7FFF) == 0)
        *handler = cheep_cheep_start_hop;
    else
    {
        u16 *counter = &ai->waitTimer;
        int value = *counter - 1;
        *counter = value;
        if ((u16)value != 0 && enemy_move_step_5(enemy) != 0)
            return;
        *handler = cheep_cheep_start_chase;
    }
}

/* Hops at the bro; the starting point is kept as the home to come back to. */
void cheep_cheep_start_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *rec = enemy->ai.rec;
    struct FieldObj *bro;
    u16 speed;
    u8 kind;
    u8 zero = 0;

    bro = enemy_target_bro(room);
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
    *handler = cheep_cheep_hop;
}

void cheep_cheep_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    *handler = cheep_cheep_return;
}

/* Starts a wandering move near the bro. */
void starkiss_start_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjWander *table;
    struct FieldObj *bro;
    u8 pick;

    table = &enemy->ai.params.wander;
    pick = rand_below(4, mt19937_next());
    bro = enemy_target_bro(room);
    enemy_wander_to(room, enemy, bro, (u16) * (table->length + pick), *(table->speed + pick),
                    table->stepXChance, table->stepYChance, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    obj_set_cell_coord(enemy, gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8], 0);
    enemy->state = 3;
    enemy->sprite->animSpeed = *(table->animSpeed + pick);
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    *handler = starkiss_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. After a move it stands still, in 40 of 100
 * cases for a longer time with an animation of its own. */
void starkiss_wander(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *rec = enemy->ai.rec;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 *checkTimer = &enemy->ai.timer;
    u32 roll;

    if (*checkTimer == 0)
    {
        if ((u8)starkiss_sees_bro(room, enemy) != 0)
        {
            handler[0] = starkiss_notice;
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
    handler[3] = starkiss_start_wander;
}

/* Has seen a bro: picks a mood and strikes a pose. */
void starkiss_notice(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    handler[0] = starkiss_pose;
}

/* Holds the pose for poseTime frames, then turns to the bro and starts to let its star go. */
void starkiss_pose(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        bro = enemy_target_bro(room);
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
        handler[0] = starkiss_release_star;
    }
}

/* At the end of the animation the star (its body) appears in front of it and starts to circle. */
void starkiss_release_star(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
    starkiss_place_star(body);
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
    *handler = starkiss_swing_star;
}

/* The enemy's released body homes in on the active brother on a swinging path: its swing centre
   moves towards him (higher up unless a brother is in state 4) while the body circles the
   centre on an ellipse whose radii grow and shrink. Touching a brother in state 5, or the swing
   timer running out, hands over to starkiss_star_rise; with no active brother the
   enemy waits and settles. */
void starkiss_swing_star(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[3] = starkiss_start_wander;
        return;
    }
    bro = *(room->entries + targetIdx);
    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (objs_overlap_x_1(body, bro) != 0 && objs_overlap_y_1(body, bro) != 0 && ((s16)bro->action) == 5)
    {
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        handler[0] = starkiss_star_rise;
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
            handler[0] = starkiss_start_wander;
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
        handler[0] = starkiss_star_rise;
    }
}

/* The star circles upwards around a fixed centre with a growing radius and disappears at a height of 320
 * pixels. */
void starkiss_star_rise(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = starkiss_start_wander;
    }
}

/* Puts the star next to the Starkiss, on the side it faces. */
void starkiss_place_star(struct FieldObj *part)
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

/* Whether the active bro is in the enemy's sight. */
u32 starkiss_sees_bro(struct Room *room, struct FieldObj *enemy)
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

/* Behaviour 37: a Starkiss; its body is the star. */
void starkiss_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;

    enemy->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    starkiss_reset_star(enemy->u.enemy.body);
    enemy->ai.timer = 0;
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.handler[0] = starkiss_start_wander;
}

/* Whether the active bro is in the enemy's sight. */
u8 cheep_cheep_sees_bro(struct Room *room, struct FieldObj *enemy)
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

/* Flies home, then waits and goes on wandering. */
void cheep_cheep_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        handler[3] = cheep_cheep_start_wander;
    }
}

/* Hops until it is back at the height it started from. */
void cheep_cheep_hop(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    u8 done;

    enemy->posX = enemy->posX + enemy->speedX;
    enemy->posY = enemy->posY + enemy->speedY;
    done = enemy_leap_z_step(enemy);
    if (done == 0)
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        handler[0] = cheep_cheep_start_return;
    }
}

/* Behaviour 33: a Cheep Cheep. */
void cheep_cheep_start(struct Room *room, struct FieldObj *enemy)
{
    u16 timer;
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    timer = 0x10;
    enemy->arcStep = timer;
    enemy->ai.timer = 0;
    enemy->ai.state = cheep_cheep_run;
    enemy->ai.handler[0] = cheep_cheep_start_wander;
}

/* Lets the shadow lie anywhere and touch nothing. */
void goomdiver_reset_body(struct FieldObj *body)
{
    body->stoppedByTiles = 0;
    body->stoppedByBros = 0;
    body->touchable = 0;
    body->solidToBros = 0;
    body->hasShadow = 0;
}

void goomdiver_start_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    const struct GoomdiverParams *rec;

    enemy->state = 4;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    rec = enemy->ai.rec;
    enemy->moveStepZ = rec->returnSpeed;
    *handler = goomdiver_return;
}

/* Falls faster and faster until it is on the ground. */
void goomdiver_dive(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body;

    enemy->zOffset = enemy->zOffset - enemy->moveStepZ;
    body = enemy->u.enemy.body;
    body->ai.vecY = body->prevSpriteY;
    enemy->moveStepZ += enemy->ai.waitTimer;
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        *handler = goomdiver_start_return;
    }
}

/* Shows the shadow for 60 frames. */
void goomdiver_mark_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
{
    struct FieldObj *body;

    body = enemy->u.enemy.body;
    body->spriteOfsY = 0xF0;
    if (++body->ai.timer > 0x3B)
    {
        obj_set_active(enemy->u.enemy.body, 0);
        obj_set_sprite_link(enemy->u.enemy.body, 0);
        *handler = goomdiver_start_dive;
    }
}

/* Waits until a bro is in its zone. */
void goomdiver_wait(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = goomdiver_mark;
    }
}

/* Puts the star away and sets how it meets the map. */
void starkiss_reset_star(struct FieldObj *body)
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

/* Goes up until it is off the screen. */
void goomdiver_return(struct Room *room, struct FieldObj *enemy, EnemyFn *handler)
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
        *handler = goomdiver_wait;
    }
}
