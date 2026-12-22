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

/* gFrameAttrTable[kind * 16 + direction + 8]: the way an object of that kind faces */
enum Facing
{
    FACING_UP,
    FACING_RIGHT,
    FACING_DOWN,
    FACING_LEFT
};

/* It stops as soon as the bro looks at it; the longer it has chased, the longer it will hide its face. */
void boo_chase(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai = &obj->ai;
    const struct BooSensor *sensor = obj->ai.sensor;
    struct FieldObj *target;
    s16 box[8];
    s32 dx;
    s32 dy;
    s32 adx;
    s32 ady;
    s32 z;
    u32 dir;
    u16 speed;
    ByteArg zero = { 0 };

    switch (enemy_bros_in_home(owner, obj, 0))
    {
    case -1:
        boo_change_visibility(obj, 1);
        return;
    case 2:
        target = owner->front;
        break;
    case 0:
        target = owner->entries[0];
        break;
    case 1:
        target = owner->entries[1];
        break;
    }
    if ((sensor->minHeight << 8) > target->posZ + target->zOffset ||
        (sensor->maxHeight << 8) < target->posZ + target->zOffset)
    {
        boo_change_visibility(obj, 1);
        return;
    }
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    adx = dx;
    if (dx < 0)
        adx = -dx;
    ady = dy;
    if (dy < 0)
        ady = -dy;
    if (adx > ady)
    {
        obj->sprite->anim = 1;
        obj->sprite->oam.bits.flipX = dx < 0;
        dir = 2;
        if (dx < 0)
            dir = 6;
        obj->dir = dir;
    }
    else
    {
        obj->sprite->anim = dy >= 0 ? 2 : 0;
        dir = dy >= 0 ? 4 : 0;
        obj->dir = dir;
    }
    if ((u8)boo_is_seen(obj, target))
    {
        if (ai->timer >= ((const struct BooParams *)ai->rec)->chaseTime)
        {
            ai->index += ((const struct BooParams *)ai->rec)->moodStep;
            if (ai->index > ((const struct BooParams *)ai->rec)->maxMood)
                ai->index = ((const struct BooParams *)ai->rec)->maxMood;
        }
        ai->timer = 0;
        boo_play_pose(obj, 4);
        *slot = boo_hide_face;
        return;
    }
    obj->heading = vector_heading(target->posX - obj->posX, target->posY - obj->posY);
    enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, obj, target, 0x7FFF, 0x7FFF))
        speed = obj->arcStep;
    else
        speed = obj->moveSpeed;
    if ((s32)enemy_distance_xy(target, obj) <= 0x2000)
        z = target->posZ + target->zOffset + 0x800;
    else
        z = target->posZ + target->zOffset + 0x2900;
    enemy_start_move_xyz(obj, target->posX, target->posY, z, speed, zero);
    enemy_move_step_xyz(obj);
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

void boo_lurk(struct Room *parent, struct FieldObj *obj)
{
    u16 *table;
    const struct BooSensor *sensor;
    struct FieldObj *entry;
    u16 *ea;
    s32 *tbl2;
    s32 dx;
    s32 dy;
    s32 ax;
    s32 ay;
    u8 pick2;
    s32 down;

    table = obj->ai.params.wander.speed;
    sensor = obj->ai.sensor;
    if (enemy_bros_in_home(parent, obj, 0) != -1)
    {
        entry = enemy_target_bro(parent);
        {
            if ((sensor->minHeight << 8) <= entry->posZ + entry->zOffset &&
                (sensor->maxHeight << 8) >= entry->posZ + entry->zOffset)
            {
                pick2 = RANDOM(4);
                tbl2 = &obj->moveStartX;
                ea = &table[pick2];
                obj->moveSpeed = ea[0];
                *tbl2 = (s16)ea[0];
                obj->arcStep = ea[8];
                obj->gravity = (s16)ea[12];
                dx = entry->posX - obj->posX;
                dy = entry->posY - obj->posY;
                SHOW_SIDE(obj, ax, ay, down);
                sprite_set_anim(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                obj_set_dir_anim(obj, obj->dir >> 1, 0);
                boo_change_visibility(obj, 0);
            }
        }
    }
}

/* It grows from a line to its full width. */
void boo_appear(struct Room *unused, struct FieldObj *obj, EnemyFn *handler_slot)
{
    struct FieldObjAi *ai = &obj->ai;
    struct FieldObjWander *wander = &ai->params.wander;

    if (!obj->ai.bit2)
    {
        obj_set_visible(obj, 1);
        obj_tween_scale_x(obj, TWEEN_TIMED, 0, 0x100, *(wander->wait + RANDOM(4)));
        obj_step_tweens(obj);
        obj->ai.bit2 = 1;
    }
    if (obj_scale_x_tween_running(obj) == 0)
    {
        obj_stop_scale_x_tween(obj);
        obj->touchable = 1;
        obj->stoppedByBros = 1;
        obj->solidToBros = 1;
        obj->ai.bit2 = 0;
        *handler_slot = boo_chase;
    }
}

void boo_vanish(struct Room *unused, struct FieldObj *obj, EnemyFn *handler_slot)
{
    struct FieldObjWander *wander;

    wander = &obj->ai.params.wander;
    if (!obj->ai.bit2)
    {
        obj_tween_scale_x(obj, TWEEN_TIMED, 0, 0x10, *(wander->wait + RANDOM(4)));
        obj_step_tweens(obj);
        obj->ai.bit2 = 1;
    }
    if (obj_scale_x_tween_running(obj) == 0)
    {
        obj_stop_scale_x_tween(obj);
        obj_set_visible(obj, 0);
        obj->posX = obj->ai.homeX;
        obj->posY = obj->ai.homeY;
        obj->posZ = obj->ai.homeZ;
        obj->zOffset = obj->ai.homeZOffset;
        obj->ai.index = ((const struct BooParams *)obj->ai.rec)->startMood;
        obj->touchable = 0;
        obj->stoppedByBros = 0;
        obj->solidToBros = 0;
        obj->ai.bit2 = 0;
        *handler_slot = boo_lurk;
    }
}

void boo_load_params(struct FieldObj *obj)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    u16 *rec = obj->ai.rec;
    s8 *bytes;

    CpuCopy16(rec, wander->speed, 8);
    rec += 4;
    bytes = (s8 *)rec;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    rec = (u16 *)bytes;
    CpuCopy16(rec, wander->jumpSpeed, 8);
    rec += 4;
    bytes = (s8 *)rec;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

/* Whether the bro is near and looks at the Boo. Beyond 48 pixels what counts is whether it lies in the bro's
 * quadrant. */
u32 boo_is_seen(struct FieldObj *obj, struct FieldObj *target)
{
    s16 hitbox[8];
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
    hitbox[0] = -hitbox[0];
    hitbox[3] = -hitbox[3];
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
                if (obj->dir != 2 && target->dir == 2)
                    return 1;
                if (targetY >= objY)
                {
                    if (target->dir == 1)
                        return 1;
                }
                else if (target->dir == 3)
                    return 1;
            }
            else
            {
                if (obj->dir != 6 && target->dir == 6)
                    return 1;
                if (targetY >= objY)
                {
                    if (target->dir == 7)
                        return 1;
                }
                else if (target->dir == 5)
                    return 1;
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
                if (obj->dir != 4 && target->dir == 4)
                    return 1;
                if (targetX >= objX)
                {
                    if (target->dir == 5)
                        return 1;
                }
                else if (target->dir == 3)
                    return 1;
            }
            else
            {
                if (obj->dir != 0 && target->dir == 0)
                    return 1;
                if (targetX >= objX)
                {
                    if (target->dir == 7)
                        return 1;
                }
                else if (target->dir == 1)
                    return 1;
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

void magikoopa_wander(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *target;
    struct FieldObjAi *base58;
    struct FieldObjWander *wander;
    u8 idx;
    s32 dir;
    s32 aimX;
    s32 aimY;
    s32 z;
    u8 blocked;
    u16 wanderA;
    s16 wanderB;

    base58 = &obj->ai;
    wander = &obj->ai.params.wander;
    if (find_active_entry(owner, &idx) != 0)
    {
        target = *(owner->entries + idx);
        if ((u8)magikoopa_sees(obj, target) != 0)
        {
            if ((RANDOM(100) & 1) != 0)
            {
                switch (DIV(vector_dir8(target->posX - obj->posX, target->posY - obj->posY), 2))
                {
                case 0:
                    aimX = obj->posX - 0x600;
                    aimY = obj->posY - 0x1500;
                    break;
                case 1:
                    aimX = obj->posX + 0x1200;
                    aimY = obj->posY - 0x600;
                    break;
                case 2:
                    aimX = obj->posX + 0x500;
                    aimY = obj->posY;
                    break;
                case 3:
                    aimX = obj->posX - 0x1200;
                    aimY = obj->posY;
                    break;
                }
            }
            else
            {
                dir = vector_dir8(target->posX - obj->posX, target->posY - obj->posY);
                switch (dir)
                {
                case 0:
                    aimX = obj->posX - 0x600;
                    aimY = obj->posY - 0x1500;
                    break;
                case 1:
                    aimX = obj->posX + 0x1200;
                    aimY = obj->posY;
                    break;
                case 2:
                    aimX = obj->posX + 0x500;
                    aimY = obj->posY + 0xA00;
                    break;
                case 3:
                    aimX = obj->posX - 0x1200;
                    aimY = obj->posY;
                    break;
                }
            }
            z = obj->posZ + obj->zOffset + 0x300;
            blocked = enemy_body_blocked(owner, obj->u.enemy.body, aimX, aimY, z, 1, NULL);
            if (blocked == 0)
            {
                magikoopa_play_cast(owner, obj, 0, 1);
                base58->timer = 0;
                *slot = magikoopa_wave_wand;
                return;
            }
        }
    }
    if (enemy_move_step_4(obj) == 0)
    {
        wanderA = *(wander->length + RANDOM(2));
        wanderB = *(wander->speed + RANDOM(4));
        enemy_wander_straight(obj, wanderA, wanderB);
    }
}

void magikoopa_wave_wand(struct Room *owner, struct FieldObj *obj, EnemyFn *handler_slot)
{
    u16 *stage;
    struct Sprite *cell;

    stage = &obj->ai.timer;
    switch (*stage)
    {
    case 0:
        cell = obj->sprite;
        if (cell->flags.bits.animDone)
        {
            magikoopa_play_cast(owner, obj, 1, 1);
            *stage = *stage + 1;
        }
        break;
    case 1:
        cell = obj->sprite;
        if (cell->flags.bits.animDone)
        {
            magikoopa_play_cast(owner, obj, 2, 1);
            *stage = *stage + 1;
        }
        break;
    case 2:
        cell = obj->sprite;
        if (cell->animTime > 95)
        {
            obj->allowsActions = 0;
            obj->u.enemy.body->allowsActions = 0;
            obj->state = 0;
            *handler_slot = magikoopa_run_spell;
        }
        break;
    }
}

/* The spell is over: the Magikoopa waits, then strolls on */
#define SPELL_END(obj, ai, slot)                                                        \
    ai->bit3 = 0;                                                                       \
    ai->bit2 = 0;                                                                       \
    obj_place(obj->u.enemy.body, obj->posX, obj->posY, obj->posZ + obj->zOffset, 1, 0); \
    obj_set_active(obj->u.enemy.body, 0);                                               \
    obj_set_visible(obj->u.enemy.body, 0);                                              \
    ai->waitTimer = *(wander->wait + RANDOM(4));                                        \
    slot[0] = enemy_wait;                                                               \
    slot[3] = enemy_start_stroll;                                                       \
    ai->handler[1] = magikoopa_wander

/* Six in ten spells fail. The others grow, fly at the bro and, when they come near again, turn once more; they
 * end when they have shrunk. */
void magikoopa_run_spell(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    struct FieldObj *target;
    s16 box[8];
    s32 dx;
    s32 dy;
    s32 dist;
    s32 z;
    s16 scale;
    struct FieldObj *body;
    ByteArg zero = { 0 };

    ai = &obj->ai;
    wander = &obj->u.enemy.body->ai.params.wander;
    target = owner->front;
    switch (obj->ai.timer)
    {
    case 2:
        if ((u32)RANDOM(100) < 60)
        {
            struct FieldObj *linked;

            magikoopa_place_spell(obj, 0);
            obj_tween_scale_x(obj->u.enemy.body, TWEEN_TIMED, 0, 0x100, 1);
            obj_tween_scale_y(obj->u.enemy.body, TWEEN_TIMED, 0, 0x100, 1);
            obj_step_tweens(obj->u.enemy.body);
            obj_stop_scale_x_tween(obj->u.enemy.body);
            obj_stop_scale_y_tween(obj->u.enemy.body);
            obj->u.enemy.body->state = 4;
            obj->u.enemy.body->sprite->animSpeed = *(wander->animSpeed + RANDOM(4));
            linked = obj->u.enemy.body;
            linked->solidToBros = 0;
            linked->touchable = 0;
            linked->stoppedByBros = 0;
            obj->u.enemy.body->hasShadow = 0;
            obj->ai.timer = 0x400;
        }
        else
        {
            struct FieldObj *linked = obj->u.enemy.body;

            linked->solidToBros = 1;
            linked->touchable = 1;
            linked->stoppedByBros = 1;
            magikoopa_place_spell(obj, 1);
            obj->u.enemy.body->hasShadow = 1;
            scale = spell_scale(3);
            obj_tween_scale_x(obj->u.enemy.body, TWEEN_TIMED, 0, scale, 1);
            obj_tween_scale_y(obj->u.enemy.body, TWEEN_TIMED, 0, scale, 1);
            obj_step_tweens(obj->u.enemy.body);
            obj_stop_scale_x_tween(obj->u.enemy.body);
            obj_stop_scale_y_tween(obj->u.enemy.body);
            obj->u.enemy.body->moveStepZ = *(wander->jumpSpeed + RANDOM(4));
            obj->u.enemy.body->gravity = (s16) * (wander->jumpGravity + RANDOM(4));
            obj->u.enemy.body->state = 0;
            dx = target->posX - obj->posX;
            dy = target->posY - obj->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            obj->u.enemy.body->speedX = DIV(dx, dist);
            obj->u.enemy.body->speedY = DIV(dy, dist);
            obj->ai.timer++;
        }
        break;
    case 3:
        body = obj->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        body->zOffset += body->moveStepZ;
        body->moveStepZ -= body->gravity;
        if (obj->u.enemy.body->moveStepZ <= 0)
        {
            obj_tween_scale_x(obj->u.enemy.body, TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            obj_tween_scale_y(obj->u.enemy.body, TWEEN_TIMED, 0, 5, spell_scale(3) / 2);
            obj->ai.index = 30;
            obj->u.enemy.body->state = 4;
            obj->u.enemy.body->sprite->animSpeed = *(wander->animSpeed + RANDOM(4));
            obj->ai.waitTimer = *(wander->wait + RANDOM(4));
            slot[0] = enemy_wait;
            slot[3] = magikoopa_run_spell;
            obj->u.enemy.body->moveDestX = owner->front->posX;
            obj->u.enemy.body->moveDestY = owner->front->posY;
            obj->ai.timer++;
        }
        break;
    case 4:
        dx = obj->u.enemy.body->moveDestX + (target->posX - obj->u.enemy.body->moveDestX) / 20;
        dy = obj->u.enemy.body->moveDestY + (target->posY - obj->u.enemy.body->moveDestY) / 20;
        z = target->posZ + target->zOffset + 0xF00;
        enemy_start_move_xyz(obj->u.enemy.body, dx, dy, z, *(wander->speed + RANDOM(4)), zero);
        if (obj->u.enemy.body->speedX == 0 || obj->u.enemy.body->speedY == 0)
        {
            dx = target->posX - obj->u.enemy.body->posX;
            dy = target->posY - obj->u.enemy.body->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            if (obj->u.enemy.body->speedX == 0)
                obj->u.enemy.body->speedX = DIV(dx, dist);
            if (obj->u.enemy.body->speedY == 0)
                obj->u.enemy.body->speedY = DIV(dy, dist);
        }
        else
        {
            obj->u.enemy.body->speedX -= DIV(obj->u.enemy.body->speedY, 2);
            obj->u.enemy.body->speedY -= DIV(obj->u.enemy.body->speedY, 2);
        }
        ai->timer++;
    case 5:
        enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, nearReach));
        box[0] = -box[0];
        box[3] = -box[3];
        if (ai->bit4 == 0)
        {
            if ((u8)boxes_overlap(box, obj, target, 0x7FFF, 0x7FFF) == 0)
                ai->bit4 = 1;
        }
        else if ((u8)boxes_overlap(box, obj, target, 0x7FFF, 0x7FFF) != 0 && ai->index == 0)
        {
            dx = target->posX - obj->u.enemy.body->posX;
            dy = target->posY - obj->u.enemy.body->posY;
            dist = SQRT(dx * dx + dy * dy) / 256;
            obj->u.enemy.body->speedX = DIV(dx, dist);
            obj->u.enemy.body->speedY = DIV(dy, dist);
            ai->bit4 = 0;
            ai->timer++;
            return;
        }
        obj->u.enemy.body->posX += obj->u.enemy.body->speedX;
        obj->u.enemy.body->posY += obj->u.enemy.body->speedY;
        obj->u.enemy.body->zOffset += obj->u.enemy.body->moveStepZ;
        obj_step_tweens(obj->u.enemy.body);
        if (obj->u.enemy.body->sprite->scaleX <= 0xA0)
        {
            obj_stop_scale_x_tween(obj->u.enemy.body);
            ai->bit2 = 1;
        }
        if (obj->u.enemy.body->sprite->scaleY <= 0xA0)
        {
            obj_stop_scale_y_tween(obj->u.enemy.body);
            ai->bit3 = 1;
        }
        if (!obj->u.enemy.body->active || obj->u.enemy.body->disabled || (ai->bit2 && ai->bit3))
        {
            SPELL_END(obj, ai, slot);
            return;
        }
        if (ai->index != 0)
            ai->index--;
        ai->timer--;
        break;
    case 6:
        body = obj->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        obj_step_tweens(body);
        if (obj->u.enemy.body->sprite->scaleX <= 0xA0)
        {
            obj_stop_scale_x_tween(obj->u.enemy.body);
            obj->ai.bit2 = 1;
        }
        if (obj->u.enemy.body->sprite->scaleY <= 0xA0)
        {
            obj_stop_scale_y_tween(obj->u.enemy.body);
            obj->ai.bit3 = 1;
        }
        if (!obj->u.enemy.body->active || obj->u.enemy.body->disabled || (obj->ai.bit2 && obj->ai.bit3))
        {
            obj->allowsActions = 1;
            SPELL_END(obj, ai, slot);
            return;
        }
        break;
    case 0x400:
        if (obj->u.enemy.body->sprite->flags.bits.animDone)
        {
            obj_set_visible(obj->u.enemy.body, 0);
            obj_set_active(obj->u.enemy.body, 0);
            obj->ai.waitTimer = 15;
            slot[3] = slot[0];
            slot[0] = enemy_wait;
            obj->ai.timer++;
        }
        break;
    case 0x401:
        magikoopa_play_cast(owner, obj, 2, 0);
        obj->state = 1;
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->ai.waitTimer = 60;
        slot[0] = enemy_wait;
        slot[3] = enemy_start_stroll;
        obj->ai.handler[1] = magikoopa_wander;
        break;
    }
    obj->u.enemy.body->boxWidth = spell_box_width(obj->sprite->scaleY);
    obj->u.enemy.body->boxHeight = spell_box_height(obj->sprite->scaleY);
    obj->u.enemy.body->boxDepth = spell_box_depth(obj->sprite->scaleY);
}

void magikoopa_spell_init(struct FieldObj *obj)
{
    struct FieldObjWander *wander;
    struct MagikoopaParams *rec;

    wander = &obj->ai.params.wander;
    obj_place(obj, obj->u.enemy.body->posX, obj->u.enemy.body->posY,
              obj->u.enemy.body->posZ + obj->u.enemy.body->zOffset, 1, 0);
    obj->state = 4;
    sprite_set_anim(obj->sprite, 0xC, -1, NULL, 0);
    obj->stoppedByTiles = 1;
    obj->airborne = 0;
    obj->followsFloor = 0;
    obj->activeOffscreen = 0;
    obj->shadowKind = 1;
    obj->hasShadow = 1;

    rec = obj->ai.rec;
    CpuCopy16(rec->bodyJumpSpeed, obj->ai.params.wander.jumpSpeed, 8);
    wander->jumpGravity[0] = rec->bodyJumpGravity[0];
    wander->jumpGravity[1] = rec->bodyJumpGravity[1];
    wander->jumpGravity[2] = rec->bodyJumpGravity[2];
    wander->jumpGravity[3] = rec->bodyJumpGravity[3];
    wander->animSpeed[0] = rec->bodyAnimSpeed[0];
    wander->animSpeed[1] = rec->bodyAnimSpeed[1];
    wander->animSpeed[2] = rec->bodyAnimSpeed[2];
    wander->animSpeed[3] = rec->bodyAnimSpeed[3];
    wander->wait[0] = rec->bodyWait[0];
    wander->wait[1] = rec->bodyWait[1];
    wander->wait[2] = rec->bodyWait[2];
    wander->wait[3] = rec->bodyWait[3];
    CpuCopy16(rec->bodySpeed, wander->speed, 8);
}

void magikoopa_play_cast(struct Room *owner, struct FieldObj *obj, u16 mode, u8 face_target)
{
    struct FieldObj *target;
    struct FieldObjWander *wander;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    u32 frame;
    s32 down;

    wander = &obj->ai.params.wander;
    obj->sprite->animSpeed = *(wander->animSpeed + RANDOM(4));
    obj->state = 1;
    if (face_target != 0)
    {
        target = enemy_target_bro(owner);
        dx = target->posX - obj->posX;
        dy = target->posY - obj->posY;
        SHOW_SIDE(obj, absDx, absDy, down);
    }
    switch (mode)
    {
    case 0:
        frame = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
        frame += 4;
        break;
    case 1:
        frame = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
        frame += 8;
        break;
    case 2:
        frame = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
        frame += 0xC;
        break;
    default:
        return;
    }
    obj_set_dir_anim(obj, frame, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
}

/* In front of the wand; whole: the spell succeeds. */
void magikoopa_place_spell(struct FieldObj *obj, u8 alt)
{
    struct FieldObj *linked;
    s32 x;
    s32 y;
    s32 facing;

    linked = obj->u.enemy.body;
    if (alt != 0)
    {
        facing = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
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
        facing = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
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
    s16 box[8];
    u32 hit;

    enemy_load_box_mirrored(box, self, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct BooSensor, reach));
    hit = boxes_overlap(box, self, other, 0x30, 0x30);
    if ((hit << 24) != 0)
        hit = 1;
    return hit;
}

void magikoopa_start(s32 unused, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    obj->u.enemy.body->allowsActions = 0;
    enemy_load_wander_raw(obj);
    magikoopa_spell_init(obj->u.enemy.body);
    obj->u.enemy.hidesBodyForBattle = 1;
    obj->ai.index = 0;
    obj->ai.ready = 0;
    obj->ai.state = enemy_run;
    obj->ai.handler[0] = enemy_start_stroll;
    obj->ai.handler[1] = magikoopa_wander;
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
        obj->ai.handler[0] = boo_appear;
    }
    else
    {
        obj->ai.handler[0] = boo_vanish;
    }
}

u32 boo_bro_faces_quadrant(struct FieldObj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX)
{
    s32 edge;

    edge = obj->spriteHeight << 8;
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
    else
    {
        if (obj_facing(obj) == dirDiag)
            return 1;
    }
    return 0;
}

void boo_play_pose(struct FieldObj *obj, s32 baseKind)
{
    u8 kind;
    struct FieldObjWander *wander;
    u8 *cell;
    u16 value;
    s32 idx;

    kind = baseKind;
    wander = &obj->ai.params.wander;
    idx = RANDOM(4);
    cell = (u8 *)obj->sprite;
    value = *(wander->animSpeed + idx);
    cell[0x20] = value;
    obj->state = 1;
    obj_set_dir_anim(obj, kind + gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8], 0);
}

void boo_hide_face(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    if (enemy_bros_in_home(parent, obj, 0) == -1)
    {
        boo_change_visibility(obj, 1);
    }
    else if ((u8)boo_is_seen(obj, parent->front) == 0)
    {
        obj->ai.waitTimer = obj->ai.index;
        slot[0] = boo_hide_face_wait;
        slot[3] = boo_start_chase;
    }
}

void boo_start(void *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 0;
    boo_load_params(obj);
    obj_tween_scale_x(obj, TWEEN_TIMED, 0, 0x10, 1);
    obj_step_tweens(obj);
    obj_stop_scale_x_tween(obj);
    obj_set_visible(obj, 0);
    obj->ai.homeX = obj->posX;
    obj->ai.homeY = obj->posY;
    obj->ai.homeZ = obj->posZ;
    obj->ai.homeZOffset = obj->zOffset;
    obj->ai.index = ((const struct BooParams *)obj->ai.rec)->startMood;
    obj->ai.state = enemy_run;
    obj->ai.handler[0] = boo_lurk;
}

void gunner_shot_hide(struct FieldObj *obj)
{
    obj_set_active(obj, 0);
    obj_set_visible(obj, 0);
}

void gunner_guy_start_follow(struct Room *unused, struct FieldObj *obj, EnemyFn *handler)
{
    s32 kind;

    kind = obj->ai.hopHeight;
    switch (kind)
    {
    case 0:
        sprite_set_anim(obj->sprite, 6, -1, NULL, kind);
        break;
    case 1:
        sprite_set_anim(obj->sprite, 7, -1, NULL, 0);
        break;
    }
    obj->state = 1;
    handler[0] = gunner_guy_follow_bro;
}

/* A quarter of the shots drop out of the barrel and roll. */
void gunner_guy_shoot(struct Room *unused, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *linked = obj->u.enemy.body;
    u32 rnd;

    if (obj->sprite->animTime > 0xDF)
    {
        obj->state = 0;
        obj->allowsActions = 0;
        linked->disabled = 0;
        rnd = mt19937_next();
        if ((u32)rand_below(1000, rnd) > 249)
        {
            gunner_shot_launch(linked, 1);
            linked->ai.handler[0] = gunner_shot_start_straight;
        }
        else
        {
            gunner_shot_launch(linked, 0);
            linked->ai.handler[0] = gunner_shot_start_drop;
        }
        *slot = gunner_guy_after_shot;
    }
}

void boo_start_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    void (*handler)();

    boo_play_pose(obj, 0);
    handler = boo_chase;
    slot[3] = handler;
    handler(parent, obj, slot);
}

void boo_hide_face_wait(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    if (enemy_bros_in_home(parent, obj, 0) == -1)
    {
        boo_change_visibility(obj, 1);
    }
    else
    {
        obj->ai.waitTimer--;
        if (obj->ai.waitTimer == 0)
        {
            slot[0] = slot[3];
        }
    }
}

void gunner_shot_start_drop(s32 unused0, s32 unused1, EnemyFn *next)
{
    next[0] = gunner_shot_drop;
}

void gunner_shot_start_straight(s32 unused0, s32 unused1, EnemyFn *slot)
{
    *slot = gunner_shot_fly;
}

void gunner_guy_after_shot(struct Room *owner, struct FieldObj *obj, EnemyFn *out)
{
    u8 entry;
    void *handler;

    if (obj->u.enemy.body == NULL)
    {
        handler = gunner_guy_watch;
    }
    else
    {
        find_active_entry(owner, &entry);
        if (!gunner_guy_bro_beside(obj, *(owner->entries + entry)))
        {
            entry = entry == 0;
            if (!gunner_guy_bro_beside(obj, *(owner->entries + entry)))
                return;
        }
        handler = gunner_guy_start_follow;
    }
    *out = handler;
}

void gunner_shot_drop(struct Room *unused, struct FieldObj *obj, EnemyFn *next)
{
    obj->zOffset -= obj->gravity;
    if (obj->zOffset <= 0)
    {
        obj->zOffset = 0;
        obj->stoppedByTiles = 0;
        next[0] = gunner_shot_roll;
    }
    else
        obj->gravity += 0x20;
}

void gunner_shot_fly(struct Room *unused, struct FieldObj *obj)
{
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
}

void gunner_shot_roll(struct Room *unused, struct FieldObj *obj, EnemyFn *next)
{
    if (obj->zOffset > 255)
    {
        obj->gravity = obj->moveStartOffset;
        next[0] = gunner_shot_drop;
    }
    else
    {
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
    }
}
