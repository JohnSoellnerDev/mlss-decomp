/* The Boo and the Magikoopa on the map (gEntityModeDataTable 44 and 45) and the second half of the Gunner Guy,
 * which begins in companion_ai.c. */

#include "global.h"
#include "math/motion.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/script.h"
#include "struct/stack_arg.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "actor/companion_zone.h"
#include "enemy/enemy_motion.h"
#include "field/obj_flags.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "gfx/sprite_parts.h"
#include "scene/zone_hits.h"
#include "actor/companion_ai.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/room.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"

struct FieldObj;
struct Room;

/* OBJ_ANIM_DIR of an object with pictures for four directions: the way it faces */
enum Facing
{
    FACING_UP,
    FACING_RIGHT,
    FACING_DOWN,
    FACING_LEFT
};

/* It stops as soon as the bro looks at it; the longer it has chased, the longer it will hide its face. */
void boo_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct BooSensor *sensor = enemy->ai.sensor;
    struct FieldObj *target;
    s16 box[BOX_SIZE];
    s32 dx;
    s32 dy;
    s32 adx;
    s32 ady;
    s32 z;
    u32 dir;
    u16 speed;
    u8 relative = MOVE_ABSOLUTE;

    switch (enemy_bros_in_home(room, enemy, 0))
    {
    case -1:
        boo_change_visibility(enemy, 1);
        return;
    case 2:
        target = room->front;
        break;
    case 0:
        target = room->entries[0];
        break;
    case 1:
        target = room->entries[1];
        break;
    }
    if (PIXELS(sensor->minHeight) > target->posZ + target->zOffset ||
        PIXELS(sensor->maxHeight) < target->posZ + target->zOffset)
    {
        boo_change_visibility(enemy, 1);
        return;
    }
    dx = target->posX - enemy->posX;
    dy = target->posY - enemy->posY;
    adx = dx;
    if (dx < 0)
        adx = -dx;
    ady = dy;
    if (dy < 0)
        ady = -dy;
    if (adx > ady)
    {
        enemy->sprite->anim = 1;
        enemy->sprite->oam.bits.flipX = dx < 0;
        dir = 2;
        if (dx < 0)
            dir = 6;
        enemy->dir = dir;
    }
    else
    {
        enemy->sprite->anim = dy >= 0 ? 2 : 0;
        dir = dy >= 0 ? 4 : 0;
        enemy->dir = dir;
    }
    if ((u8)boo_is_seen(enemy, target))
    {
        if (ai->timer >= ENEMY_PARAMS(ai, BooParams)->chaseTime)
        {
            ai->index += ENEMY_PARAMS(ai, BooParams)->moodStep;
            if (ai->index > ENEMY_PARAMS(ai, BooParams)->maxMood)
                ai->index = ENEMY_PARAMS(ai, BooParams)->maxMood;
        }
        ai->timer = 0;
        boo_play_pose(enemy, 4);
        steps->now = boo_hide_face;
        return;
    }
    enemy->heading = vector_heading(target->posX - enemy->posX, target->posY - enemy->posY);
    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
    box[BOX_LEFT] = -box[BOX_LEFT];
    box[BOX_TOP] = -box[BOX_TOP];
    if ((u8)boxes_overlap(box, enemy, target, 0x7FFF, 0x7FFF))
        speed = enemy->arcStep;
    else
        speed = enemy->moveSpeed;
    if ((s32)enemy_distance_xy(target, enemy) <= 0x2000)
        z = target->posZ + target->zOffset + 0x800;
    else
        z = target->posZ + target->zOffset + 0x2900;
    enemy_start_move_xyz(enemy, target->posX, target->posY, z, speed, relative);
    enemy_move_step_xyz(enemy);
    ai->timer++;
}

/* Shows the bros the side on which the target, (dx, dy) away, is farther off */
#define SHOW_SIDE(obj, absX, absY, down)          \
    absX = dx;                                    \
    if (dx < 0)                                   \
        absX = -dx;                               \
    absY = dy;                                    \
    if (dy < 0)                                   \
        absY = -dy;                               \
    if (absX > absY)                              \
    {                                             \
        (obj)->sprite->anim = 1;                  \
        (obj)->sprite->oam.bits.flipX = dx >> 31; \
        (obj)->dir = dx < 0 ? 6 : 2;              \
    }                                             \
    else                                          \
    {                                             \
        (obj)->sprite->anim = dy >= 0 ? 2 : 0;    \
        down = dy >= 0 ? 4 : 0;                   \
        (obj)->dir = down;                        \
    }

void boo_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BooSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 absX;
    s32 absY;
    s32 down;
    u8 pick;

    if (enemy_bros_in_home(room, enemy, 0) == -1)
        return;
    bro = enemy_target_bro(room);
    if (PIXELS(sensor->minHeight) > bro->posZ + bro->zOffset ||
        PIXELS(sensor->maxHeight) < bro->posZ + bro->zOffset)
        return;
    pick = RANDOM(4);
    enemy->moveStartX = (enemy->moveSpeed = *(wander->speed + pick));
    enemy->arcStep = *(wander->jumpSpeed + pick);
    enemy->gravity = (s16) * (wander->jumpGravity + pick);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    SHOW_SIDE(enemy, absX, absY, down);
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
    obj_set_dir_anim(enemy, enemy->dir >> 1, 0);
    boo_change_visibility(enemy, 0);
}

/* It grows from a line to its full width. */
void boo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;

    if (!enemy->ai.bit2)
    {
        obj_set_visible(enemy, 1);
        obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x100, RANDOM_OF(wander->wait, 4));
        obj_step_tweens(enemy);
        enemy->ai.bit2 = 1;
    }
    if (obj_scale_x_tween_running(enemy) == 0)
    {
        obj_stop_scale_x_tween(enemy);
        enemy->touchable = 1;
        enemy->stoppedByBros = 1;
        enemy->solidToBros = 1;
        enemy->ai.bit2 = 0;
        steps->now = boo_chase;
    }
}

void boo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    const struct BooParams *params;

    if (!enemy->ai.bit2)
    {
        obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x10, RANDOM_OF(wander->wait, 4));
        obj_step_tweens(enemy);
        enemy->ai.bit2 = 1;
    }
    if (obj_scale_x_tween_running(enemy) == 0)
    {
        obj_stop_scale_x_tween(enemy);
        obj_set_visible(enemy, 0);
        enemy->posX = enemy->ai.homeX;
        enemy->posY = enemy->ai.homeY;
        enemy->posZ = enemy->ai.homeZ;
        enemy->zOffset = enemy->ai.homeZOffset;
        params = enemy->ai.rec;
        enemy->ai.index = params->startMood;
        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        enemy->ai.bit2 = 0;
        steps->now = boo_lurk;
    }
}

void boo_load_params(struct FieldObj *obj)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    u16 *params = obj->ai.rec;
    s8 *bytes;

    CpuCopy16(params, wander->speed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    params = (u16 *)bytes;
    CpuCopy16(params, wander->jumpSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

/* A bro close to the Boo sees it when facing it while the Boo looks elsewhere, or diagonally towards it. */
#define BOO_SEEN_CLOSE(boo, bro, side, isBefore, before, behind) \
    {                                                            \
        if ((boo)->dir != side && (bro)->dir == side)            \
            return 1;                                            \
        if (isBefore)                                            \
        {                                                        \
            if ((bro)->dir == before)                            \
                return 1;                                        \
        }                                                        \
        else if ((bro)->dir == behind)                           \
            return 1;                                            \
    }

/* Whether the bro is near and looks at the Boo. Beyond 48 pixels what counts is whether it lies in the bro's
 * quadrant. */
u32 boo_is_seen(struct FieldObj *obj, struct FieldObj *target)
{
    s16 hitbox[BOX_SIZE];
    s32 targetX;
    s32 targetY;
    s32 objX;
    s32 objY;
    s32 deltaX;
    s32 deltaY;
    s32 absDeltaX;
    s32 dist;
    s32 edgeX;
    s32 edgeY;

    targetX = target->posX;
    targetY = target->posY;
    objX = obj->posX;
    objY = obj->posY;
    enemy_load_box(hitbox, obj, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    hitbox[BOX_LEFT] = -hitbox[BOX_LEFT];
    hitbox[BOX_TOP] = -hitbox[BOX_TOP];
    if ((u8)boxes_overlap(hitbox, obj, target, 0x7FFF, 0x7FFF) == 0)
        return 0;

    deltaX = targetX - objX;
    absDeltaX = deltaX < 0 ? -deltaX : deltaX;
    deltaY = targetY - objY;
    if (absDeltaX >= (deltaY < 0 ? -deltaY : deltaY))
    {
        dist = deltaX;
        if ((dist < 0 ? -dist : dist) <= 0x3000)
        {
            if (dist < 0)
            {
                BOO_SEEN_CLOSE(obj, target, 2, targetY >= objY, 1, 3);
            }
            else
            {
                BOO_SEEN_CLOSE(obj, target, 6, targetY >= objY, 7, 5);
            }
        }
        else
        {
            dist = target->posX - obj->posX;
            if (dist < 0)
                dist = -dist;
            edgeX = targetY - target->boxDepth - dist;
            edgeX = objY - edgeX;
            edgeY = target->posY + dist;
            edgeY -= objY;
            if (deltaX < 0)
                return boo_bro_faces_quadrant(target, edgeX, edgeY, 2, 1, 3);
            return boo_bro_faces_quadrant(target, edgeX, edgeY, 6, 7, 5);
        }
    }
    else
    {
        dist = deltaY;
        if ((dist < 0 ? -dist : dist) <= 0x3000)
        {
            if (deltaY < 0)
            {
                BOO_SEEN_CLOSE(obj, target, 4, targetX >= objX, 5, 3);
            }
            else
            {
                BOO_SEEN_CLOSE(obj, target, 0, targetX >= objX, 7, 1);
            }
        }
        else
        {
            if (deltaY < 0)
                dist = -deltaY;
            edgeX = targetX - DIV(target->boxWidth, 2) - dist;
            edgeX = objX - edgeX;
            edgeY = DIV(target->boxWidth, 2) + targetX + dist;
            edgeY -= objX;
            if (deltaY < 0)
                return boo_bro_faces_quadrant(target, edgeX, edgeY, 4, 5, 3);
            return boo_bro_faces_quadrant(target, edgeX, edgeY, 0, 7, 1);
        }
    }
    return 0;
}

void magikoopa_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 idx;
    s32 aimX;
    s32 aimY;
    s32 z;
    u8 blocked;

    if (find_active_entry(room, &idx) != 0)
    {
        struct FieldObj *target = *(room->entries + idx);

        if ((u8)magikoopa_sees(enemy, target) != 0)
        {
            if ((RANDOM(100) & 1) != 0)
            {
                switch (DIV(vector_dir8(target->posX - enemy->posX, target->posY - enemy->posY), 2))
                {
                case 0:
                    aimX = enemy->posX - 0x600;
                    aimY = enemy->posY - 0x1500;
                    break;
                case 1:
                    aimX = enemy->posX + 0x1200;
                    aimY = enemy->posY - 0x600;
                    break;
                case 2:
                    aimX = enemy->posX + 0x500;
                    aimY = enemy->posY;
                    break;
                case 3:
                    aimX = enemy->posX - 0x1200;
                    aimY = enemy->posY;
                    break;
                }
            }
            else
            {
                s32 dir = vector_dir8(target->posX - enemy->posX, target->posY - enemy->posY);

                switch (dir)
                {
                case 0:
                    aimX = enemy->posX - 0x600;
                    aimY = enemy->posY - 0x1500;
                    break;
                case 1:
                    aimX = enemy->posX + 0x1200;
                    aimY = enemy->posY;
                    break;
                case 2:
                    aimX = enemy->posX + 0x500;
                    aimY = enemy->posY + 0xA00;
                    break;
                case 3:
                    aimX = enemy->posX - 0x1200;
                    aimY = enemy->posY;
                    break;
                }
            }
            z = enemy->posZ + enemy->zOffset + 0x300;
            blocked = enemy_body_blocked(room, enemy->u.enemy.body, aimX, aimY, z, 1, NULL);
            if (blocked == 0)
            {
                magikoopa_play_cast(room, enemy, 0, 1);
                ai->timer = 0;
                steps->now = magikoopa_wave_wand;
                return;
            }
        }
    }
    if (enemy_move_step_4(enemy) == 0)
    {
        u16 wanderA = RANDOM_OF(wander->length, 2);
        s16 wanderB = wander->speed[RANDOM(4)];

        enemy_wander_straight(enemy, wanderA, wanderB);
    }
}

void magikoopa_wave_wand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *cell;

    switch (enemy->ai.timer)
    {
    case 0:
        cell = enemy->sprite;
        if (cell->flags.bits.animDone)
        {
            magikoopa_play_cast(room, enemy, 1, 1);
            enemy->ai.timer += 1;
        }
        break;
    case 1:
        cell = enemy->sprite;
        if (cell->flags.bits.animDone)
        {
            magikoopa_play_cast(room, enemy, 2, 1);
            enemy->ai.timer += 1;
        }
        break;
    case 2:
        cell = enemy->sprite;
        if (cell->animTime > 95)
        {
            enemy->allowsActions = 0;
            enemy->u.enemy.body->allowsActions = 0;
            enemy->state = OBJ_STATE_STILL;
            steps->now = magikoopa_run_spell;
        }
        break;
    }
}

/* The spell is over: the Magikoopa waits, then strolls on */
#define SPELL_END(obj, ai, steps)                                                       \
    ai->bit3 = 0;                                                                       \
    ai->bit2 = 0;                                                                       \
    obj_place(obj->u.enemy.body, obj->posX, obj->posY, obj->posZ + obj->zOffset, 1, 0); \
    obj_set_active(obj->u.enemy.body, 0);                                               \
    obj_set_visible(obj->u.enemy.body, 0);                                              \
    ai->waitTimer = RANDOM_OF(wander->wait, 4);                                         \
    steps->now = enemy_wait;                                                            \
    steps->afterWait = enemy_start_stroll;                                              \
    ai->steps.next = magikoopa_wander

/* Six in ten spells fail. The others grow, fly at the bro and, when they come near again, turn once more; they
 * end when they have shrunk. */
void magikoopa_run_spell(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    struct FieldObj *target;
    s16 box[BOX_SIZE];
    s32 dx;
    s32 dy;
    s32 dist;
    s32 z;
    s16 scale;
    struct FieldObj *body;
    u8 relative = MOVE_ABSOLUTE;

    ai = &enemy->ai;
    wander = &enemy->u.enemy.body->ai.params.wander;
    target = room->front;
    switch (enemy->ai.timer)
    {
    case 2:
        if ((u32)RANDOM(100) < 60)
        {
            struct FieldObj *linked;

            magikoopa_place_spell(enemy, 0);
            obj_tween_scale_x(enemy->u.enemy.body, TWEEN_TIMED, 0, 0x100, 1);
            obj_tween_scale_y(enemy->u.enemy.body, TWEEN_TIMED, 0, 0x100, 1);
            obj_step_tweens(enemy->u.enemy.body);
            obj_stop_scale_x_tween(enemy->u.enemy.body);
            obj_stop_scale_y_tween(enemy->u.enemy.body);
            enemy->u.enemy.body->state = OBJ_STATE_TURN_PLAY;
            enemy->u.enemy.body->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
            linked = enemy->u.enemy.body;
            linked->solidToBros = 0;
            linked->touchable = 0;
            linked->stoppedByBros = 0;
            enemy->u.enemy.body->hasShadow = 0;
            enemy->ai.timer = 0x400;
        }
        else
        {
            struct FieldObj *linked = enemy->u.enemy.body;

            linked->solidToBros = 1;
            linked->touchable = 1;
            linked->stoppedByBros = 1;
            magikoopa_place_spell(enemy, 1);
            enemy->u.enemy.body->hasShadow = 1;
            scale = spell_scale(3);
            obj_tween_scale_x(enemy->u.enemy.body, TWEEN_TIMED, 0, scale, 1);
            obj_tween_scale_y(enemy->u.enemy.body, TWEEN_TIMED, 0, scale, 1);
            obj_step_tweens(enemy->u.enemy.body);
            obj_stop_scale_x_tween(enemy->u.enemy.body);
            obj_stop_scale_y_tween(enemy->u.enemy.body);
            enemy->u.enemy.body->moveStepZ = RANDOM_OF(wander->jumpSpeed, 4);
            enemy->u.enemy.body->gravity = (s16)RANDOM_OF(wander->jumpGravity, 4);
            enemy->u.enemy.body->state = OBJ_STATE_STILL;
            dx = target->posX - enemy->posX;
            dy = target->posY - enemy->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            enemy->u.enemy.body->speedX = DIV(dx, dist);
            enemy->u.enemy.body->speedY = DIV(dy, dist);
            enemy->ai.timer++;
        }
        break;
    case 3:
        body = enemy->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        body->zOffset += body->moveStepZ;
        body->moveStepZ -= body->gravity;
        if (enemy->u.enemy.body->moveStepZ <= 0)
        {
            obj_tween_scale_x(enemy->u.enemy.body, TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            obj_tween_scale_y(enemy->u.enemy.body, TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            enemy->ai.index = 30;
            enemy->u.enemy.body->state = OBJ_STATE_TURN_PLAY;
            enemy->u.enemy.body->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
            enemy->ai.waitTimer = RANDOM_OF(wander->wait, 4);
            steps->now = enemy_wait;
            steps->afterWait = magikoopa_run_spell;
            enemy->u.enemy.body->moveDestX = room->front->posX;
            enemy->u.enemy.body->moveDestY = room->front->posY;
            enemy->ai.timer++;
        }
        break;
    case 4:
        dx = enemy->u.enemy.body->moveDestX + (target->posX - enemy->u.enemy.body->moveDestX) / 20;
        dy = enemy->u.enemy.body->moveDestY + (target->posY - enemy->u.enemy.body->moveDestY) / 20;
        z = target->posZ + target->zOffset + 0xF00;
        enemy_start_move_xyz(enemy->u.enemy.body, dx, dy, z, RANDOM_OF(wander->speed, 4), relative);
        if (enemy->u.enemy.body->speedX == 0 || enemy->u.enemy.body->speedY == 0)
        {
            dx = target->posX - enemy->u.enemy.body->posX;
            dy = target->posY - enemy->u.enemy.body->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            if (enemy->u.enemy.body->speedX == 0)
                enemy->u.enemy.body->speedX = DIV(dx, dist);
            if (enemy->u.enemy.body->speedY == 0)
                enemy->u.enemy.body->speedY = DIV(dy, dist);
        }
        else
        {
            enemy->u.enemy.body->speedX -= DIV(enemy->u.enemy.body->speedY, 2);
            enemy->u.enemy.body->speedY -= DIV(enemy->u.enemy.body->speedY, 2);
        }
        ai->timer++;
    case 5:
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];
        if (ai->bit4 == 0)
        {
            if ((u8)boxes_overlap(box, enemy, target, 0x7FFF, 0x7FFF) == 0)
                ai->bit4 = 1;
        }
        else if ((u8)boxes_overlap(box, enemy, target, 0x7FFF, 0x7FFF) != 0 && ai->index == 0)
        {
            dx = target->posX - enemy->u.enemy.body->posX;
            dy = target->posY - enemy->u.enemy.body->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            enemy->u.enemy.body->speedX = DIV(dx, dist);
            enemy->u.enemy.body->speedY = DIV(dy, dist);
            ai->bit4 = 0;
            ai->timer++;
            return;
        }
        enemy->u.enemy.body->posX += enemy->u.enemy.body->speedX;
        enemy->u.enemy.body->posY += enemy->u.enemy.body->speedY;
        enemy->u.enemy.body->zOffset += enemy->u.enemy.body->moveStepZ;
        obj_step_tweens(enemy->u.enemy.body);
        if (enemy->u.enemy.body->sprite->scaleX <= 0xA0)
        {
            obj_stop_scale_x_tween(enemy->u.enemy.body);
            ai->bit2 = 1;
        }
        if (enemy->u.enemy.body->sprite->scaleY <= 0xA0)
        {
            obj_stop_scale_y_tween(enemy->u.enemy.body);
            ai->bit3 = 1;
        }
        if (!enemy->u.enemy.body->active || enemy->u.enemy.body->disabled || (ai->bit2 && ai->bit3))
        {
            SPELL_END(enemy, ai, steps);
            return;
        }
        if (ai->index != 0)
            ai->index--;
        ai->timer--;
        break;
    case 6:
        body = enemy->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        obj_step_tweens(body);
        if (enemy->u.enemy.body->sprite->scaleX <= 0xA0)
        {
            obj_stop_scale_x_tween(enemy->u.enemy.body);
            enemy->ai.bit2 = 1;
        }
        if (enemy->u.enemy.body->sprite->scaleY <= 0xA0)
        {
            obj_stop_scale_y_tween(enemy->u.enemy.body);
            enemy->ai.bit3 = 1;
        }
        if (!enemy->u.enemy.body->active || enemy->u.enemy.body->disabled ||
            (enemy->ai.bit2 && enemy->ai.bit3))
        {
            enemy->allowsActions = 1;
            SPELL_END(enemy, ai, steps);
            return;
        }
        break;
    case 0x400:
        if (enemy->u.enemy.body->sprite->flags.bits.animDone)
        {
            obj_set_visible(enemy->u.enemy.body, 0);
            obj_set_active(enemy->u.enemy.body, 0);
            enemy->ai.waitTimer = 15;
            steps->afterWait = steps->now;
            steps->now = enemy_wait;
            enemy->ai.timer++;
        }
        break;
    case 0x401:
        magikoopa_play_cast(room, enemy, 2, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->ai.waitTimer = 60;
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        enemy->ai.steps.next = magikoopa_wander;
        break;
    }
    enemy->u.enemy.body->boxWidth = spell_box_width(enemy->sprite->scaleY);
    enemy->u.enemy.body->boxHeight = spell_box_height(enemy->sprite->scaleY);
    enemy->u.enemy.body->boxDepth = spell_box_depth(enemy->sprite->scaleY);
}

void magikoopa_spell_init(struct FieldObj *obj)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    struct MagikoopaParams *params;

    obj_place(obj, obj->u.enemy.body->posX, obj->u.enemy.body->posY,
              obj->u.enemy.body->posZ + obj->u.enemy.body->zOffset, 1, 0);
    obj->state = OBJ_STATE_TURN_PLAY;
    sprite_set_anim(obj->sprite, 0xC, -1, NULL, 0);
    obj->stoppedByTiles = 1;
    obj->airborne = 0;
    obj->followsFloor = 0;
    obj->activeOffscreen = 0;
    obj->shadowKind = 1;
    obj->hasShadow = 1;

    params = obj->ai.rec;
    CpuCopy16(params->bodyJumpSpeed, obj->ai.params.wander.jumpSpeed, 8);
    wander->jumpGravity[0] = params->bodyJumpGravity[0];
    wander->jumpGravity[1] = params->bodyJumpGravity[1];
    wander->jumpGravity[2] = params->bodyJumpGravity[2];
    wander->jumpGravity[3] = params->bodyJumpGravity[3];
    wander->animSpeed[0] = params->bodyAnimSpeed[0];
    wander->animSpeed[1] = params->bodyAnimSpeed[1];
    wander->animSpeed[2] = params->bodyAnimSpeed[2];
    wander->animSpeed[3] = params->bodyAnimSpeed[3];
    wander->wait[0] = params->bodyWait[0];
    wander->wait[1] = params->bodyWait[1];
    wander->wait[2] = params->bodyWait[2];
    wander->wait[3] = params->bodyWait[3];
    CpuCopy16(params->bodySpeed, wander->speed, 8);
}

void magikoopa_play_cast(struct Room *room, struct FieldObj *enemy, u16 mode, u8 face_target)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s32 absDx;
    s32 absDy;
    u32 frame;
    s32 down;

    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    enemy->state = OBJ_STATE_PLAY;
    if (face_target != 0)
    {
        struct FieldObj *target = enemy_target_bro(room);
        s32 dx = target->posX - enemy->posX;
        s32 dy = target->posY - enemy->posY;

        SHOW_SIDE(enemy, absDx, absDy, down);
    }
    switch (mode)
    {
    case 0:
        frame = OBJ_ANIM_DIR(enemy);
        frame += 4;
        break;
    case 1:
        frame = OBJ_ANIM_DIR(enemy);
        frame += 8;
        break;
    case 2:
        frame = OBJ_ANIM_DIR(enemy);
        frame += 0xC;
        break;
    default:
        return;
    }
    obj_set_dir_anim(enemy, frame, 0);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
}

/* In front of the wand; whole: the spell succeeds. */
void magikoopa_place_spell(struct FieldObj *obj, u8 alt)
{
    struct FieldObj *linked = obj->u.enemy.body;
    s32 x;
    s32 y;
    s32 facing;

    if (alt != 0)
    {
        facing = OBJ_ANIM_DIR(obj);
        switch (facing)
        {
        case FACING_RIGHT:
            x = obj->posX + 0x1200;
            y = obj->posY - 0x600;
            break;
        case FACING_UP:
            x = obj->posX - 0x600;
            y = obj->posY - 0x1500;
            break;
        case FACING_DOWN:
            x = obj->posX + 0x500;
            y = obj->posY;
            break;
        case FACING_LEFT:
            x = obj->posX - 0x1200;
            y = obj->posY;
            break;
        }
    }
    else
    {
        facing = OBJ_ANIM_DIR(obj);
        switch (facing)
        {
        case FACING_UP:
            x = obj->posX - 0x600;
            y = obj->posY - 0x1500;
            break;
        case FACING_RIGHT:
            x = obj->posX + 0x1200;
            y = obj->posY;
            break;
        case FACING_DOWN:
            x = obj->posX + 0x500;
            y = obj->posY + 0xA00;
            break;
        case FACING_LEFT:
            x = obj->posX - 0x1200;
            y = obj->posY;
            break;
        }
    }
    obj_place(linked, x, y, obj->posZ + obj->zOffset + 0x600, 1, 0);
    if (alt != 0)
    {
        sprite_set_anim(linked->sprite, 0xC, -1, NULL, 0);
    }
    else
    {
        sprite_set_anim(linked->sprite, 0xD, -1, NULL, 0);
    }
    sprite_step_anim(linked->sprite);
    obj_set_active(linked, 1);
    obj_set_visible(linked, 1);
}

/* The further down in the room, the larger the box */
#define RETURN_BY_DEPTH(depth, a, b, c, d, e, f, g) \
    {                                               \
        if (depth <= 208)                           \
            return a;                               \
        if (depth <= 256)                           \
            return b;                               \
        if (depth <= 304)                           \
            return c;                               \
        if (depth <= 352)                           \
            return d;                               \
        if (depth <= 400)                           \
            return e;                               \
        if (depth <= 448)                           \
            return f;                               \
        if (depth <= 512)                           \
            return g;                               \
        return 0;                                   \
    }

/* The box of a spell from its scale. */
u32 spell_box_depth(s16 depth)
{
    RETURN_BY_DEPTH(depth, 0x400, 0x600, 0x600, 0x700, 0x800, 0x800, 0xA00);
}

u32 spell_box_height(s16 depth)
{
    RETURN_BY_DEPTH(depth, 0x500, 0x700, 0x900, 0xB00, 0xC00, 0xD00, 0xF00);
}

u32 spell_box_width(s16 depth)
{
    RETURN_BY_DEPTH(depth, 0x800, 0xA00, 0xA00, 0xC00, 0xC00, 0x1200, 0x1400);
}

s16 spell_scale(s8 kind)
{
    if (kind == 0)
        return 0x100;
    if (kind == 1)
        return 0x180;
    if (kind > 1)
        return 0x160;
    return 0x10;
}

u32 magikoopa_sees(struct FieldObj *self, struct FieldObj *other)
{
    s16 box[BOX_SIZE];
    u32 hit;

    enemy_load_box_mirrored(box, self, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    hit = boxes_overlap(box, self, other, 0x30, 0x30);
    if ((hit << 24) != 0)
        hit = 1;
    return hit;
}

void magikoopa_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    magikoopa_spell_init(enemy->u.enemy.body);
    enemy->u.enemy.hidesBodyForBattle = 1;
    enemy->ai.index = 0;
    enemy->ai.ready = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = enemy_start_stroll;
    enemy->ai.steps.next = magikoopa_wander;
}

/* The facing direction (0-7). */
static inline u8 obj_facing(struct FieldObj *obj)
{
    return obj->dir;
}
struct Room;

void boo_change_visibility(struct FieldObj *obj, u8 entry)
{
    obj->blinkMode = 0;
    obj->blinkTimer = 0;
    if (entry == 0)
    {
        obj->ai.steps.now = boo_appear;
    }
    else
    {
        obj->ai.steps.now = boo_vanish;
    }
}

u32 boo_bro_faces_quadrant(struct FieldObj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX)
{
    s32 edge = PIXELS(obj->spriteHeight);

    if (x <= edge)
    {
        if (y <= edge)
        {
            if (obj_facing(obj) == dirDiag || obj_facing(obj) == dirY || obj_facing(obj) == dirX)
                return 1;
        }
        else if (obj_facing(obj) == dirY)
            return 1;
    }
    else if (y <= edge)
    {
        if (obj_facing(obj) == dirX)
            return 1;
    }
    else if (obj_facing(obj) == dirDiag)
        return 1;
    return 0;
}

void boo_play_pose(struct FieldObj *obj, s32 baseKind)
{
    u8 kind = baseKind;
    struct FieldObjWander *wander = &obj->ai.params.wander;

    obj->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    obj->state = OBJ_STATE_PLAY;
    obj_set_dir_anim(obj, kind + OBJ_ANIM_DIR(obj), 0);
}

void boo_hide_face(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == -1)
    {
        boo_change_visibility(enemy, 1);
    }
    else if ((u8)boo_is_seen(enemy, room->front) == 0)
    {
        enemy->ai.waitTimer = enemy->ai.index;
        steps->now = boo_hide_face_wait;
        steps->afterWait = boo_start_chase;
    }
}

void boo_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    boo_load_params(enemy);
    obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x10, 1);
    obj_step_tweens(enemy);
    obj_stop_scale_x_tween(enemy);
    obj_set_visible(enemy, 0);
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;
    enemy->ai.index = ENEMY_PARAMS(&enemy->ai, BooParams)->startMood;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = boo_lurk;
}

void gunner_shot_hide(struct FieldObj *obj)
{
    obj_set_active(obj, 0);
    obj_set_visible(obj, 0);
}

void gunner_guy_start_follow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 kind = enemy->ai.hopHeight;

    switch (kind)
    {
    case 0:
        sprite_set_anim(enemy->sprite, 6, -1, NULL, kind);
        break;
    case 1:
        sprite_set_anim(enemy->sprite, 7, -1, NULL, 0);
        break;
    }
    enemy->state = OBJ_STATE_PLAY;
    steps->now = gunner_guy_follow_bro;
}

/* A quarter of the shots drop out of the barrel and roll. */
void gunner_guy_shoot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *linked = enemy->u.enemy.body;
    u32 rnd;

    if (enemy->sprite->animTime > 0xDF)
    {
        enemy->state = OBJ_STATE_STILL;
        enemy->allowsActions = 0;
        linked->disabled = 0;
        rnd = mt19937_next();
        if ((u32)rand_below(1000, rnd) > 249)
        {
            gunner_shot_launch(linked, 1);
            linked->ai.steps.now = gunner_shot_start_straight;
        }
        else
        {
            gunner_shot_launch(linked, 0);
            linked->ai.steps.now = gunner_shot_start_drop;
        }
        steps->now = gunner_guy_after_shot;
    }
}

void boo_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    EnemyStep handler;

    boo_play_pose(enemy, 0);
    handler = boo_chase;
    steps->afterWait = handler;
    handler(room, enemy, steps);
}

void boo_hide_face_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) == -1)
    {
        boo_change_visibility(enemy, 1);
    }
    else
    {
        enemy->ai.waitTimer--;
        if (enemy->ai.waitTimer == 0)
        {
            steps->now = steps->afterWait;
        }
    }
}

void gunner_shot_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    steps->now = gunner_shot_drop;
}

void gunner_shot_start_straight(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    steps->now = gunner_shot_fly;
}

void gunner_guy_after_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 entry;
    EnemyStep handler;

    if (enemy->u.enemy.body == NULL)
    {
        handler = gunner_guy_watch;
    }
    else
    {
        find_active_entry(room, &entry);
        if (!gunner_guy_bro_beside(enemy, room_entry(room, entry)))
        {
            entry = entry == 0;
            if (!gunner_guy_bro_beside(enemy, room_entry(room, entry)))
                return;
        }
        handler = gunner_guy_start_follow;
    }
    steps->now = handler;
}

void gunner_shot_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->zOffset -= enemy->gravity;
    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        enemy->stoppedByTiles = 0;
        steps->now = gunner_shot_roll;
    }
    else
        enemy->gravity += 0x20;
}

void gunner_shot_fly(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;
}

void gunner_shot_roll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->zOffset > 255)
    {
        enemy->gravity = enemy->moveStartOffset;
        steps->now = gunner_shot_drop;
    }
    else
    {
        enemy->posX += enemy->speedX;
        enemy->posY += enemy->speedY;
    }
}
