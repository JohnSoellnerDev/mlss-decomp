/* Behaviours of enemies on the map, one group of functions per species (gEntityModeDataTable 34 to 43): the
 * drifters, an unused sibling of the Blooper; the hidden Blooper that dives at the bros; the fish in the sand
 * of Teehee Valley; the Ice Snifit; the Glurp; the Gunner Guy, whose other half is in companion_zone.c. */

#include "global.h"
#include "math/motion.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sensor.h"
#include "system/ram_routines.h"
#include "actor/companion_ai.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "scene/zone_hits.h"
#include "enemy/enemy_motion.h"
#include "struct/stack_arg.h"
#include "field/obj_state.h"
#include "text/text_window.h"
#include "enemy/enemy_fall_landing.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_motion.h"
#include "field/obj_tweens.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "actor/companion_zone.h"
#include "struct/room.h"
#include "struct/map_tile.h"

#define DRIFTER_START_MOVE(obj)             \
    do                                      \
    {                                       \
        (obj)->state = OBJ_STATE_TURN_PLAY; \
        (obj)->ai.ready = 0;                \
        (obj)->ai.busy = 1;                 \
    } while (0)

void drifter_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 relative = MOVE_RELATIVE;
    u8 idx;

    if (find_active_entry(room, &idx) == 0)
    {
        enemy_wander_straight(enemy, 0x40, wanderDist);
        enemy_start_timed_move_z(enemy, height, 0, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        steps->now = drifter_wander;
    }
    else
    {
        struct FieldObj *partner = room_entry(room, idx);
        s32 dx = partner->posX - enemy->posX;
        s32 dy = partner->posY - enemy->posY;
        s32 scale = SQRT(dx * dx + dy * dy + 0x6C00 * 0x6C00) / 0x100;
        s32 zTarget;

        dx = dx / scale * 0xA0;
        dy = dy / scale * 0xA0;
        zTarget = partner->posZ + partner->zOffset + 0x2000;
        enemy_start_timed_move(enemy, dx, dy, 0x28, relative);
        enemy_start_timed_move_z(enemy, zTarget, 0x28, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase;
    }
}

u8 drifter_bro_in_reach(struct Room *room, struct FieldObj *enemy)
{
    const struct DiveSensor *sensor;
    s16 box[BOX_SIZE];
    u8 slot;
    struct FieldObj *member;
    s16 x;
    s16 y;

    sensor = enemy->ai.sensor;
    if (!enemy->ai.broInReach)
    {
        return 0;
    }
    if (find_active_entry(room, &slot) == 0)
    {
        return 0;
    }
    if (!enemy->ai.chasesBro)
    {
        return 0;
    }
    member = room_entry(room, slot);
    x = TO_PIXELS(enemy->posX);
    y = TO_PIXELS(enemy->posY);
    box[BOX_LEFT] = x - sensor->reach.left * 0x10;
    box[BOX_TOP] = y - sensor->reach.top * 0x10;
    box[BOX_RIGHT] = x + sensor->reach.right * 0x10;
    box[BOX_BOTTOM] = y + sensor->reach.bottom * 0x10;
    return point_in_box(box, member, BOX_ANY_HEIGHT, 0) == 1;
}

void hidden_blooper_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    obj_set_visible(enemy, 1);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, 1, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->sprite->animSpeed = params->appearAnimSpeed[enemy->ai.index];
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    enemy->ai.bit4 = 1;
    steps->now = hidden_blooper_first_dive;
    steps->next = hidden_blooper_first_chase;
}

void hidden_blooper_first_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    u8 speed;

    if (enemy->ai.bit4)
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            struct FieldObj *partner = enemy_target_bro(room);

            obj_place(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, 1, 0);
            dx = partner->posX - enemy->posX;
            dy = partner->posY - enemy->posY;
            dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
            dz = partner->posZ + PIXELS(sensor->flyHeight) - (enemy->posZ + enemy->zOffset);
            speed = *(params->diveLength + ai->index);
            dx = speed * DIV(dx, dist);
            dy = speed * DIV(dy, dist);
            enemy_start_move_xyz(enemy, dx, dy, dz, *(params->diveSpeed + ai->index), MOVE_RELATIVE);
            sprite_set_anim(enemy->sprite, 0, 2, NULL, 0);
            sprite_step_anim(enemy->sprite);
            enemy->sprite->animSpeed = *(params->diveAnimSpeed + ai->index);
            enemy->touchable = 1;
            enemy->stoppedByBros = 1;
            enemy->solidToBros = 1;
            ai->bit4 = 0;
        }
    }
    else
    {
        if (enemy->sprite->animTime > 0xFF)
        {
            enemy->state = OBJ_STATE_TURN_STILL;
        }
        if (enemy_move_step_xyz(enemy) == 0)
        {
            steps->now = hidden_blooper_first_drop;
        }
    }
}

/* Drops from where it floats to a bit above the bro. */
#define HIDDEN_BLOOPER_AIM_DROP(parent, obj, speed)       \
    {                                                     \
        struct FieldObjAi *ai;                            \
        const struct DiveParams *rec;                     \
        const struct DiveSensor *sensor;                  \
        u16 height;                                       \
        struct FieldObj *bro;                             \
                                                          \
        ai = &(obj)->ai;                                  \
        rec = (obj)->ai.rec;                              \
        sensor = (obj)->ai.sensor;                        \
        bro = enemy_target_bro(parent);                   \
        (obj)->moveStartZ = (obj)->posZ + (obj)->zOffset; \
        height = sensor->dropHeight;                      \
        (obj)->moveDestZ = bro->posZ + PIXELS(height);    \
        (obj)->moveStepZ = *(rec->speed + ai->index);     \
        (obj)->state = OBJ_STATE_TURN_PLAY;               \
    }

void hidden_blooper_first_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    HIDDEN_BLOOPER_AIM_DROP(room, enemy, dropSpeed);
    steps->now = hidden_blooper_drop;
}

void hidden_blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    struct FieldObj *partner = enemy_target_bro(room);
    s32 dx = partner->posX - enemy->posX;
    s32 dy = partner->posY - enemy->posY;
    s32 dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
    s32 dz;
    u8 speed;
    u16 frames;
    s32 outA;
    s32 outB;
    s32 outC;
    s32 rise = PIXELS(sensor->flyHeight);

    dz = partner->posZ + rise - (enemy->posZ + enemy->zOffset);
    speed = *(params->chaseLength + ai->index);
    dx = DIV(dx, dist) * speed;
    dy = DIV(dy, dist) * speed;
    frames = *(params->chaseSpeed + ai->index);
    if (TILE_QUERY_CONST(room->map, enemy->posX, enemy->posY, &outA, &outB, &outC, (u8)0, (u8)1)->openTop)
    {
        enemy_start_move_xyz(enemy, partner->posX, partner->posY, partner->posZ + rise, frames,
                             MOVE_ABSOLUTE);
    }
    else
    {
        enemy_start_move_xyz(enemy, dx, dy, dz, frames, MOVE_RELATIVE);
    }
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->chaseAnimSpeed + ai->index);
    steps->now = hidden_blooper_chase;
}

void hidden_blooper_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    HIDDEN_BLOOPER_AIM_DROP(room, enemy, sinkSpeed);
    steps->now = hidden_blooper_drop;
    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
    if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0) != 0)
    {
        steps->next = hidden_blooper_start_chase;
    }
    else
    {
        steps->next = hidden_blooper_start_home;
    }
}

void hidden_blooper_start_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 hoverOffset = -0x2000;
    u8 relative = MOVE_RELATIVE;
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    s32 dx = enemy->ai.homeX - enemy->posX;
    s32 dy = enemy->ai.homeY - enemy->posY;
    s32 dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
    u8 stepLen = *(params->homeLength + enemy->ai.index);
    s32 curZ;
    s32 homeZ;
    s32 zTarget;
    u16 speed;

    dx = DIV(dx, dist) * stepLen;
    dy = DIV(dy, dist) * stepLen;
    curZ = enemy->posZ + enemy->zOffset;
    homeZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    if (curZ > homeZ)
    {
        zTarget = 0x2000;
    }
    else
    {
        zTarget = homeZ - (curZ + hoverOffset);
    }
    speed = *(params->homeSpeed + ai->index);
    enemy_start_move_xyz(enemy, dx, dy, zTarget, speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    steps->now = hidden_blooper_go_home;
    steps->next = hidden_blooper_drop_on_way_home;
}

void hidden_blooper_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 homeBox[BOX_SIZE];
    s16 homeY;
    s16 homeX;
    u8 moving;
    s16 x;
    s16 y;
    u16 halfWidth;

    homeX = TO_PIXELS(enemy->ai.homeX);
    homeY = TO_PIXELS(enemy->ai.homeY);
    x = DIV(enemy->posX, 0x100);
    y = DIV(enemy->posY, 0x100);
    halfWidth = DIV(enemy->tileBoxWidth, 0x200);
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    moving = enemy_move_step_xyz(enemy);
    homeBox[BOX_LEFT] = homeX - 0x19;
    homeBox[BOX_TOP] = homeY - 0x13;
    homeBox[BOX_RIGHT] = homeX + 0x19;
    homeBox[BOX_BOTTOM] = homeY + 0x13;
    if (steps->next != hidden_blooper_start_leave && x + halfWidth >= homeBox[BOX_LEFT] &&
        x - halfWidth <= homeBox[BOX_RIGHT] && y >= homeBox[BOX_TOP] &&
        y - DIV(enemy->tileBoxDepth, 0x100) <= homeBox[BOX_BOTTOM])
    {
        steps->next = hidden_blooper_start_leave;
    }
    if (moving == 0)
    {
        steps->now = steps->next;
    }
}

void hidden_blooper_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    if (enemy->ai.timer != 0)
    {
        enemy->zOffset -= enemy->moveStepZ;
        if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
        {
            enemy->state = OBJ_STATE_PLAY;
            enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            sprite_set_anim(enemy->sprite, 2, -1, NULL, 0);
            sprite_step_anim(enemy->sprite);
            enemy->sprite->animSpeed = *(params->leaveAnimSpeed + enemy->ai.index);
            enemy->touchable = 0;
            enemy->stoppedByBros = 0;
            enemy->solidToBros = 0;
            enemy->ai.timer = 0;
        }
    }
    else if (enemy->sprite->animTime > 0x84F)
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = hidden_blooper_hide;
        steps->next = hidden_blooper_reset;
        hidden_blooper_hide(room, enemy, steps);
    }
}

/* States of the fish in the sand. The jump out of the sand, the fall and what is under it are only pictures. */
enum BuriedFishState
{
    BURIED_FISH_WANDER,
    BURIED_FISH_CHASE,
    BURIED_FISH_EMERGE,
    BURIED_FISH_JUMP_UP,
    BURIED_FISH_LEAP,
    BURIED_FISH_5, /* does nothing */
    BURIED_FISH_FALL,
    BURIED_FISH_DIG_IN,
    BURIED_FISH_UNDER,
    BURIED_FISH_GO_HOME,
    BURIED_FISH_WAIT,
    BURIED_FISH_LEAP_UPRIGHT,
    BURIED_FISH_SHAKE,
    BURIED_FISH_HOP_OFF,
};

void buried_fish_chase_unused(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 activeIdx;
    struct FieldObj *bro;
    u16 speed;
    const struct SandCheepSensor *sensor;

    if (find_active_entry(room, &activeIdx) == 0 || enemy_bros_in_home(room, enemy, 0) == -1)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
        return;
    }
    sensor = enemy->ai.sensor;
    if (sensor->strikes != 0 && (u8)buried_fish_bro_in_reach(room, enemy) != 0 &&
        (room->front->action == ACTION_RISE || room->back->action == ACTION_RISE))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_EMERGE);
        return;
    }
    bro = room_entry(room, activeIdx);
    speed = *(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed + ai->index);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

void buried_fish_emerge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *cell = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (cell->frame > 8)
        {
            enemy->solidToBros = 0;
            enemy->touchable = 0;
            enemy->stoppedByBros = 0;
        }
        /* on the last tick of the frame */
        if (cell->frame > 13 && cell->frameTime - cell->animSpeed <= 0)
        {
            enemy->solidToBros = 1;
            enemy->touchable = 1;
            enemy->stoppedByBros = 1;
            buried_fish_play_state(room, enemy, BURIED_FISH_JUMP_UP);
            enemy->ai.timer = 0;
        }
    }
    else if (cell->frame > 1 && cell->frameTime - cell->animSpeed <= 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_LEAP);
    }
}

/* On the ground it digs itself in; on a hidden Luigi it shakes. */
static inline void buried_fish_land(struct Room *room, struct FieldObj *enemy)
{
    enemy->zOffset = 0;
    enemy->hasShadow = 0;
    if (enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset) != 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
    }
    else
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_DIG_IN);
    }
}

/* It flies along with a quarter of the bro's own speed. */
void buried_fish_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 dir = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    struct FieldObj *target;
    s32 vx;

    if (dir != 0)
    {
        s32 absDir = SQRT(dir * dir);
        s32 rise = DIV(dir * enemy->moveStepZ, absDir);

        enemy->zOffset += rise;
    }
    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0)
    {
        if (enemy->ai.bit4)
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_FALL);
            enemy->ai.bit4 = 0;
        }
        if (enemy->zOffset <= 0x400)
        {
            buried_fish_land(room, enemy);
            return;
        }
    }
    vx = enemy->speedX;
    target = room->front;
    enemy->posX += vx + target->speedX / 4;
    enemy->posY += enemy->speedY + target->speedY / 4;
}

void buried_fish_dig_in(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    struct Sprite *cell = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (cell->frame > 2)
        {
            enemy->solidToBros = 0;
            enemy->touchable = 0;
            enemy->stoppedByBros = 0;
        }
        /* on the last tick of the frame */
        if (cell->frame > 3 && cell->frameTime - cell->animSpeed <= 0)
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_UNDER);
            enemy->ai.timer = 0;
        }
    }
    else
    {
        if (cell->frame != 0)
        {
            enemy->solidToBros = 1;
            enemy->touchable = 1;
            enemy->stoppedByBros = 1;
        }
        if (cell->frame > 2 && cell->frameTime - cell->animSpeed <= 0)
        {
            enemy->state = OBJ_STATE_STILL;
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0))
            {
                buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
            }
            else
            {
                buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
            }
        }
    }
}

void buried_fish_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    if (enemy->ai.waitTimer == 0)
    {
        if ((u8)buried_fish_bro_in_reach(room, enemy))
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_CHASE);
            return;
        }
        enemy->ai.waitTimer = 0x28;
    }
    else
    {
        (enemy->ai.waitTimer)--;
    }
    if (!enemy_move_step_4(enemy))
    {
        enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), (s16)RANDOM_OF(wander->speed, 4));
    }
}

void buried_fish_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 heroSlot;
    struct FieldObjAi *ai;
    struct FieldObj *hero;
    u16 speed;

    ai = &enemy->ai;
    if (find_active_entry(room, &heroSlot) == 0)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0) != 0)
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
            return;
        }
        buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
        return;
    }
    else
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, enemy, BOX_ANY_HEIGHT, 0) == 0)
        {
            buried_fish_set_state(room, enemy, BURIED_FISH_GO_HOME);
            return;
        }
    }
    if (room->pairMove != PAIR_MOVE_UNDERGROUND &&
        ((const struct SandCheepSensor *)enemy->ai.sensor)->strikes != 0 &&
        (u8)buried_fish_bro_in_reach(room, enemy) != 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_EMERGE);
        return;
    }
    hero = room_entry(room, heroSlot);
    speed = *(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed + ai->index);
    enemy->heading = vector_heading(hero->posX - enemy->posX, hero->posY - enemy->posY);
    enemy_start_move(enemy, hero->posX, hero->posY, speed, MOVE_ABSOLUTE);
    if (enemy_on_buried_luigi(room, enemy, enemy->posX + enemy->speedX, enemy->posY + enemy->speedY,
                              enemy->posZ + enemy->zOffset) != 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    }
    else
    {
        enemy_move_step_5(enemy);
    }
}

/* On top of buried Luigi it shakes for two seconds at least and until he is gone. */
void buried_fish_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (++enemy->moveTime > 3)
    {
        if (enemy->ai.bit2)
        {
            enemy->posX += 0x400;
        }
        else
        {
            enemy->posX -= 0x400;
        }
        enemy->speedX = enemy->posX - enemy->prev.posX;
        enemy->moveTime = 0;
        if (ai->timer <= 0xFFFE)
        {
            ai->timer++;
        }
        ai->bit2 = !ai->bit2;
    }
    if (ai->timer > 0x1D &&
        enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset) == 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_HOP_OFF);
    }
}

/* Step length of a hop: the per-frame speed decrease that brings a jump started at `speed` back
   down after rising `height`, for the given gravity term. */
static inline s32 hop_step_len(s32 height, s32 speed, s32 gravity)
{
    s32 sum = height * 2 + speed;

    return DIV((sum >> 1) - gravity, sum);
}

void buried_fish_hop_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 scale;

    if (enemy->ai.timer == 0)
    {
        enemy->moveDestZ = enemy->posZ + 0xA00;
        enemy->moveStartZ = enemy->posZ + enemy->zOffset;
        enemy->ai.zSpan = enemy->moveDestZ - enemy->moveStartZ;
        enemy->moveStepZ = 0x200;
        enemy->moveSpeed = 0x200;
        enemy->gravity = -hop_step_len(enemy->ai.zSpan, 0x200, 0x40000);
        if (enemy->gravity == 0)
        {
            enemy->gravity = 1;
        }
        enemy->ai.timer = 1;
        return;
    }
    if (enemy->ai.timer != 1)
    {
        return;
    }
    scale = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    if (scale != 0)
    {
        s32 dzPart = SQRT(scale * scale);

        enemy->zOffset += DIV(scale * enemy->moveStepZ, dzPart);
    }
    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0 && enemy->zOffset <= 0x400)
    {
        buried_fish_land(room, enemy);
    }
}

void buried_fish_set_handler(struct Room *room, struct FieldObj *enemy, u8 state)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;
    s32 z_sum;
    s32 step;
    u32 roll;
    u32 *target_ptr;
    struct FieldObj *target;

    if (state == BURIED_FISH_WANDER)
    {
        enemy->stopsBuried = 1;
        enemy->ai.waitTimer = 0x50;
        speed = RANDOM_OF(wander->speed, 4);
        enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), speed);
        enemy->ai.steps.now = buried_fish_wander;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        enemy->stopsBuried = 1;
        enemy->ai.steps.now = buried_fish_chase;
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        enemy->ai.steps.now = buried_fish_emerge;
    }
    else if (state == BURIED_FISH_LEAP)
    {
        speed = 0x580;
        enemy_start_move(enemy, room->front->posX, room->front->posY, speed, MOVE_ABSOLUTE);
        target = room->front;
        enemy->speedX = target->posX + target->speedX * 6 - enemy->posX;
        enemy->speedY = target->posY + target->speedY * 6 - enemy->posY;
        enemy_distance_xy(enemy, target);
        enemy->speedX = DIV(enemy->speedX, 0x20);
        enemy->speedY = DIV(enemy->speedY, 0x20);
        enemy->moveDestZ = enemy->posZ + enemy->zOffset + 0x2800;
        enemy->moveStartZ = enemy->posZ + enemy->zOffset;
        enemy->ai.zSpan = DIV(enemy->moveDestZ - enemy->moveStartZ, 1);
        enemy->moveStepZ = speed;
        enemy->moveSpeed = speed;
        z_sum = enemy->ai.zSpan * 2 + speed;
        step = DIV((z_sum >> 1) - 0x1E4000, z_sum);
        enemy->gravity = -step;
        if (enemy->gravity == 0)
        {
            enemy->gravity = 1;
        }
        enemy->hasShadow = 1;
        buried_fish_play_state(room, enemy, BURIED_FISH_LEAP);
        roll = RANDOM(0x64);
        if (roll > 0x13)
        {
            enemy->ai.steps.now = buried_fish_leap;
        }
        else
        {
            enemy->ai.steps.now = buried_fish_leap_upright;
        }
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->stopsBuried = 1;
        enemy->ai.steps.now = buried_fish_dig_in;
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        speed = RANDOM_OF(wander->speed, 4);
        enemy_start_move(enemy, enemy->ai.homeX, enemy->ai.homeY, speed, MOVE_ABSOLUTE);
        enemy->ai.steps.now = buried_fish_go_home;
    }
    else if (state == BURIED_FISH_WAIT)
    {
        enemy->ai.waitTimer = RANDOM_OF(wander->wait, 4);
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = buried_fish_wander;
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
        enemy->ai.steps.now = buried_fish_leap_upright;
    }
    else if (state == BURIED_FISH_SHAKE)
    {
        enemy->stopsBuried = 0;
        enemy->ai.steps.now = buried_fish_shake;
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->stopsBuried = 0;
        enemy->ai.steps.now = buried_fish_hop_off;
    }
}

void buried_fish_play_state(struct Room *room, struct FieldObj *enemy, u8 state)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (state == BURIED_FISH_WANDER)
    {
        struct FieldObjWander *wander = &enemy->ai.params.wander;

        enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        struct FieldObj *target;

        enemy->sprite->animSpeed = 0x30;
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
        target = room->front;
        obj_set_dir_anim(enemy, vector_dir4(target->posX - enemy->posX, target->posY - enemy->posY), 0);
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        enemy->sprite->animSpeed = 0x31;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, 3, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        if (enemy->moveDestX >= enemy->posX)
        {
            enemy->sprite->oam.bits.flipX = 0;
        }
        else
        {
            enemy->sprite->oam.bits.flipX = 1;
        }
        sprite_set_anim(enemy->sprite, 4, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_LEAP)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        sprite_set_anim(enemy->sprite, 5, 0, NULL, 0);
        if (enemy->moveDestX >= enemy->posX)
        {
            enemy->sprite->oam.bits.flipX = 0;
        }
        else
        {
            enemy->sprite->oam.bits.flipX = 1;
        }
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_5)
    {
    }
    else if (state == BURIED_FISH_FALL)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        sprite_set_anim(enemy->sprite, 7, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, 8, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_UNDER)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, 9, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        enemy->heading = vector_heading(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY);
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
        obj_set_dir_anim(enemy, vector_dir4(ai->homeX - enemy->posX, ai->homeY - enemy->posY), 0);
    }
    else if (state == BURIED_FISH_WAIT)
    {
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, speed_dir8(&enemy->speedX, &enemy->speedY), -1, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->sprite->animSpeed = 0x11;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        sprite_set_anim(enemy->sprite, 5, 0, NULL, 0);
        sprite_step_anim(enemy->sprite);
    }
}

void buried_fish_set_timers(struct Room *room, struct FieldObj *enemy, u8 state)
{
    if (state == BURIED_FISH_WANDER)
    {
        enemy->ai.waitTimer = 0x50;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        enemy->ai.waitTimer = 0x41;
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        enemy->ai.timer = 1;
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
    }
    else if (state == BURIED_FISH_LEAP)
    {
        enemy->ai.bit4 = 1;
    }
    else if (state == BURIED_FISH_5)
    {
    }
    else if (state == BURIED_FISH_FALL)
    {
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->ai.timer = 1;
    }
    else if (state == BURIED_FISH_UNDER)
    {
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
    }
    else if (state == BURIED_FISH_WAIT)
    {
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        enemy->ai.timer = 0;
    }
}

void buried_fish_set_state(struct Room *room, struct FieldObj *enemy, u8 state)
{
    buried_fish_set_timers(room, enemy, state);
    buried_fish_set_handler(room, enemy, state);
    buried_fish_play_state(room, enemy, state);
}

u32 buried_fish_bro_in_reach(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u32 hit;

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S8,
                            OFFSET_OF(struct SandCheepSensor, strikeReach));
    hit = boxes_overlap(box, enemy, room->front, 0x30, 0x30);
    if ((hit << 24) != 0)
    {
        hit = 1;
    }
    return hit;
}

void buried_fish_leap_upright(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 dir = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (dir != 0)
    {
        s32 absDir = SQRT(dir * dir);

        enemy->zOffset += DIV(dir * enemy->moveStepZ, absDir);
    }
    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0 && enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        buried_fish_set_state(room, enemy, BURIED_FISH_SHAKE);
    }
}

void buried_fish_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    }
}

void buried_fish_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.homeZ = enemy->posZ;
    enemy->ai.homeZOffset = enemy->zOffset;
    buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    enemy->ai.state = enemy_run;
    enemy->ai.index = RANDOM(4);
}

void hidden_blooper_hide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.waitTimer = *(params->leaveWait + enemy->ai.index);
    obj_set_visible(enemy, 0);
    enemy->activeOffscreen = 0;
    steps->now = enemy_wait;
    steps->afterWait = steps->next;
}

void hidden_blooper_start_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    enemy->moveStepZ = *(params->leaveSpeed + enemy->ai.index);
    enemy->ai.timer = 1;
    steps->now = hidden_blooper_leave;
}

void hidden_blooper_drop_on_way_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = enemy->posZ + enemy->zOffset - 0x3000;
    enemy->moveStepZ = *(params->leaveSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    steps->now = hidden_blooper_drop;
    steps->next = hidden_blooper_start_home;
}

void hidden_blooper_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
    }
    enemy->zOffset -= enemy->moveStepZ;
    if (!(enemy->tileContact & 1) && !(enemy->tileContact & 2) &&
        enemy->posZ + enemy->zOffset > enemy->moveDestZ)
    {
        return;
    }
    steps->now = steps->next;
}

void hidden_blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    if (!enemy_move_step_xyz(enemy))
    {
        steps->now = hidden_blooper_start_drop;
    }
}

void hidden_blooper_first_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->activeOffscreen = 1;
    steps->now = hidden_blooper_start_chase;
    hidden_blooper_start_chase(room, enemy, steps);
}

void hidden_blooper_reset(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_STILL;
    obj_set_visible(enemy, 0);
    obj_place(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset, 0, 0);
    steps->now = hidden_blooper_wait;
}

void hidden_blooper_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 0;
    obj->ai.homeX = obj->posX;
    obj->ai.homeY = obj->posY;
    obj->ai.homeZ = obj->posZ;
    obj->ai.homeZOffset = obj->zOffset;
    obj->ai.state = enemy_run;
    obj->ai.steps.now = hidden_blooper_reset;
    obj->ai.steps.next = NULL;
}

void drifter_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_6(enemy);
    if ((enemy_move_step_z_2(enemy) << 24) == 0)
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop;
    }
}

void drifter_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 unused[4];

    if (enemy->sprite->flags.bits.animDone)
        enemy->state = OBJ_STATE_STILL;
    enemy->zOffset -= enemy->moveStepZ;
    if ((enemy->tileContact & 1) || (enemy->tileContact & 2))
    {
        if (drifter_bro_in_reach(room, enemy))
            steps->now = drifter_start_chase;
        else
            steps->now = drifter_start_wander;
    }
    else if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
        steps->now = drifter_start_sink_on;
}

void drifter_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_4(enemy);
    if ((enemy_move_step_z_2(enemy) << 24) == 0)
    {
        steps->now = drifter_start_sink;
    }
}

void drifter_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 0x40, 0x200);
    enemy_start_timed_move_z(enemy, 0x6C00, 0, 1);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander;
}

void drifter_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    enemy_load_wander(obj, 0);
    enemy_load_area_tiles(obj, 0);
    obj->sprite->frame = 0;
    obj->sprite->animSpeed = 0x20;
    obj->ai.state = drifter_run;
    obj->ai.steps.now = drifter_start_wander;
}

void drifter_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_6(enemy);
    if ((enemy_move_step_z_2(enemy) << 24) == 0)
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop_unused;
    }
}

void drifter_drop_low_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct
    {
        s16 box[BOX_SIZE];
        u8 idx;
    } local;

    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
    }
    enemy->zOffset -= enemy->moveStepZ;
    if ((enemy->tileContact & 1) || (enemy->tileContact & 2))
    {
        if (enemy->ai.broInReach && (enemy->ai.chasesBro && find_active_entry(room, &local.idx)))
        {
            steps->now = drifter_start_chase_unused;
        }
        else
        {
            steps->now = drifter_start_wander_unused;
        }
    }
    else if (enemy->posZ + enemy->zOffset <= enemy->moveDestZ)
    {
        steps->now = drifter_start_sink_on_unused;
    }
}

void drifter_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_4(enemy);
    if ((enemy_move_step_z_2(enemy) << 24) == 0)
    {
        steps->now = drifter_start_sink_unused;
    }
}

void drifter_start_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 0x40, 0x200);
    enemy_start_timed_move_z(enemy, 0x6C00, 0, 1);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander_unused;
}

void blooper_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(obj);
    obj->ai.timer = 0;
    obj->ai.state = enemy_run;
    obj->ai.steps.now = blooper_start_rise;
}

void hidden_blooper_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 idx;
    s32 z;

    if (find_active_entry(room, &idx))
    {
        struct FieldObj *partner = room_entry(room, idx);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        z = DIV(enemy->posZ + enemy->zOffset, 0x100);
        if (point_in_box(box, partner, (z * 0x10000 + 0x200000) >> 16, (z * 0x10000 - 0x200000) >> 16))
        {
            steps->now = hidden_blooper_appear;
        }
    }
}

void drifter_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = room->front->posZ + room->front->zOffset;
    enemy->moveStepZ = 0x300;
    DRIFTER_START_MOVE(enemy);
    steps->now = drifter_drop;
}

void drifter_start_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_on;
}

void drifter_start_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = room->front->posZ + room->front->zOffset;
    enemy->moveStepZ = 0x300;
    DRIFTER_START_MOVE(enemy);
    steps->now = drifter_drop_unused;
}

void drifter_start_sink_on_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_sink_unused;
}

/* Drops until it reaches its height or a tile; then it goes for a bro in reach, if its kind does so, or on its way. */
#define DRIFTER_DROP(obj, steps, chase, wander)                        \
    {                                                                  \
        if ((obj)->sprite->flags.bits.animDone)                        \
        {                                                              \
            (obj)->state = OBJ_STATE_STILL;                            \
        }                                                              \
        (obj)->zOffset -= (obj)->moveStepZ;                            \
        if (!(((obj)->tileContact & 1) || ((obj)->tileContact & 2)) && \
            (obj)->posZ + (obj)->zOffset > (obj)->moveDestZ)           \
        {                                                              \
            return;                                                    \
        }                                                              \
        if ((obj)->ai.broInReach)                                      \
        {                                                              \
            if ((obj)->ai.chasesBro)                                   \
            {                                                          \
                steps->now = chase;                                    \
            }                                                          \
            else                                                       \
            {                                                          \
                steps->now = wander;                                   \
            }                                                          \
        }                                                              \
        else                                                           \
        {                                                              \
            steps->now = wander;                                       \
        }                                                              \
    }

void drifter_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    DRIFTER_DROP(enemy, steps, drifter_start_chase, drifter_start_wander);
}

void drifter_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 heroIdx;
    struct FieldObj *hero;

    enemy->zOffset -= enemy->moveStepZ;
    if ((enemy->tileContact & 1) || (enemy->tileContact & 2))
    {
        if (drifter_bro_in_reach(room, enemy))
        {
            steps->now = drifter_start_chase;
        }
        else
        {
            steps->now = drifter_start_wander;
        }
        return;
    }
    if (!find_active_entry(room, &heroIdx))
    {
        enemy->ai.broInReach = 0;
        return;
    }
    hero = room_entry(room, heroIdx);
    if (enemy->posZ + enemy->zOffset > hero->posZ + hero->zOffset + 0x2D00)
    {
        return;
    }
    if (drifter_bro_in_reach(room, enemy))
    {
        steps->now = drifter_start_chase;
    }
    else
    {
        steps->now = drifter_start_wander;
    }
}

void drifter_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    DRIFTER_DROP(enemy, steps, drifter_start_chase_unused, drifter_start_wander_unused);
}

void ice_snifit_shot_init(struct FieldObj *ent)
{
    struct FieldObj *linked = ent->u.enemy.body;

    obj_place(linked, ent->posX, ent->posY, ent->posZ, 0, 0);
    linked->activeOffscreen = 0;
    linked->stoppedByTiles = 1;
    linked->allowsActions = 0;
    linked->airborne = 0;
    linked->followsFloor = 0;
    linked->shadowKind = 1;
    linked->hasShadow = 1;
}

/* The picture for the direction of the walk */
#define ICE_SNIFIT_SHOW_WALK(obj, wander)                               \
    {                                                                   \
        u8 frame;                                                       \
                                                                        \
        (obj)->sprite->animSpeed = RANDOM_OF((wander)->animSpeed, 4);   \
        frame = OBJ_ANIM_DIR(obj);                                      \
        obj_set_dir_anim(obj, frame, 0);                                \
        (obj)->state = OBJ_STATE_TURN_WALK;                             \
        (obj)->heading = speed_heading(&(obj)->speedX, &(obj)->speedY); \
    }

void ice_snifit_start_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 distance = RANDOM_OF(wander->length, 2);
    s16 speed = RANDOM_OF(wander->speed, 4);

    enemy_wander_straight(enemy, distance, speed);
    ICE_SNIFIT_SHOW_WALK(enemy, wander);
    steps->now = ice_snifit_stroll;
}

void ice_snifit_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    const s8 *edge;
    u8 idx;
    void **recPtr = &enemy->ai.rec;

    if (find_active_entry(room, &idx))
    {
        struct FieldObj *target = room_entry(room, idx);
        const struct IceSnifitParams *rec = *recPtr;

        edge = &rec->sight.left;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, target))
        {
            steps->now = ice_snifit_face_bro;
            return;
        }
    }
    if (enemy_move_step_4(enemy))
    {
        return;
    }
    if (enemy_bros_in_home(room, enemy, 0) != -1)
    {
        steps->now = ice_snifit_start_chase;
    }
    else
    {
        steps->now = ice_snifit_start_stroll;
    }
}

/* Along one axis only: the one on which the bro is farther away, or after a wall either. */
void ice_snifit_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 entryIdx = find_active_entry(room, &entryIdx) ? entryIdx : room->playerSteers;
    struct FieldObj *target = room_entry(room, entryIdx);
    s32 aimX;
    s32 aimY;
    s32 absDy;

    if (ai->bit2 || ai->bit3)
    {
        u32 seed = mt19937_next();

        if (rand_below(10000, seed) & 1)
        {
            aimX = enemy->posX;
            aimY = target->posY;
        }
        else
        {
            aimX = target->posX;
            aimY = enemy->posY;
        }
        aimX -= enemy->posX;
        aimY -= enemy->posY;
    }
    else
    {
        s32 absDx = target->posX - enemy->posX;

        if (absDx < 0)
        {
            absDx = -absDx;
        }
        absDy = target->posY - enemy->posY;
        if (absDy < 0)
        {
            absDy = -absDy;
        }
        if (absDx >= absDy)
        {
            aimX = target->posX;
            aimY = enemy->posY;
        }
        else
        {
            aimX = enemy->posX;
            aimY = target->posY;
        }
        aimX = DIV(aimX - enemy->posX, 2);
        aimY = DIV(aimY - enemy->posY, 2);
    }
    ai->bit2 = 0;
    ai->bit3 = 0;
    enemy_start_move(enemy, aimX, aimY, RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->walkSpeed, 2),
                     MOVE_RELATIVE);
    ICE_SNIFIT_SHOW_WALK(enemy, wander);
    steps->now = ice_snifit_chase;
}

void ice_snifit_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    const s8 *edge;
    u8 idx;
    struct FieldObjAi *ai;

    ai = &enemy->ai;
    if (find_active_entry(room, &idx))
    {
        struct FieldObj *target = room_entry(room, idx);
        const struct IceSnifitParams *params = enemy->ai.rec;

        edge = &params->sight.left;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, target))
        {
            enemy->allowsActions = 0;
            steps->now = ice_snifit_face_bro;
            return;
        }
    }
    if (enemy->prev.tileSides & OBJ_SIDES_X)
    {
        ai->bit2 = 1;
    }
    if (enemy->prev.tileSides & OBJ_SIDES_Y)
    {
        ai->bit3 = 1;
    }
    if (ai->bit2 || ai->bit3)
    {
        steps->now = ice_snifit_start_stroll;
        return;
    }
    if (enemy_move_step_5(enemy))
    {
        return;
    }
    if (enemy_bros_in_home(room, enemy, 0) != -1)
    {
        steps->now = ice_snifit_start_chase;
    }
    else
    {
        steps->now = ice_snifit_start_stroll;
    }
}

/* Turns the enemy to the side on which the target, (dx, dy) away, is farther off */
#define TURN_TO_SIDE(obj, absX, absY, side) \
    absX = dx;                              \
    if (absX < 0)                           \
        absX = -absX;                       \
    absY = dy;                              \
    if (absY < 0)                           \
        absY = -absY;                       \
    if (absX > absY)                        \
    {                                       \
        side = 2;                           \
        if (dx < 0)                         \
            side = 6;                       \
        (obj)->dir = side;                  \
    }                                       \
    else                                    \
    {                                       \
        side = (~dy >> 31) & 4;             \
        (obj)->dir = side;                  \
    }

void ice_snifit_face_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 targetIdx = find_active_entry(room, &targetIdx) ? targetIdx : room->playerSteers;
    struct FieldObj *target = room_entry(room, targetIdx);
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    s32 dir;
    u32 cell;

    obj_set_anim_speed(enemy, 0x28);
    dx = target->posX - enemy->posX;
    dy = target->posY - enemy->posY;
    TURN_TO_SIDE(enemy, absDx, absDy, dir);
    cell = DIV(enemy->dir, 2);
    obj_set_dir_anim(enemy, cell + 4, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->heading = vector_heading(target->posX - enemy->posX, target->posY - enemy->posY);
    ai->waitTimer = 6;
    ai->timer = 4;
    steps->now = ice_snifit_aim;
}

/* ai.timer is the step: 4 turns to the bro, 8 waits, 12 throws. The longer wait means that the shot goes up. */
void ice_snifit_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 targetIdx = find_active_entry(room, &targetIdx) ? targetIdx : room->playerSteers;
    struct FieldObj *target = room_entry(room, targetIdx);
    s32 adx;
    s32 ady;
    s32 facing;
    s8 wait;

    if (ai->timer != 0xC)
    {
        s32 dx = target->posX - enemy->posX;
        s32 dy = target->posY - enemy->posY;

        TURN_TO_SIDE(enemy, adx, ady, facing);
        enemy->prev.dir = enemy->dir;
    }
    if (ai->timer == 4 && enemy->sprite->frame == 1 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        u32 roll = RANDOM(100);
        const struct IceSnifitParams *params = ai->rec;

        if (roll < params->longThrowChance)
        {
            wait = params->longThrowWait;
            ai->waitTimer = wait;
            ai->index = wait;
        }
        else
        {
            wait = params->throwWait;
            ai->waitTimer = wait;
            ai->index = wait;
        }
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + 8, 0);
        enemy->sprite->animSpeed = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->throwAnimSpeed, 2);
        ai->timer = 8;
    }
    else if (enemy->sprite->flags.bits.animDone && ai->timer == 8)
    {
        if (--ai->waitTimer == 0)
        {
            if (ai->index == ENEMY_PARAMS(ai, IceSnifitParams)->longThrowWait)
            {
                enemy->sprite->anim = 0xC;
                sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
                ai->timer = 0xC;
            }
            else
            {
                obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + 0xC, 0);
                ai->timer = 0xC;
            }
        }
    }
    else if (enemy->sprite->anim != 0xC && ai->timer == 0xC && enemy->sprite->frame == 1 &&
             enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        steps->now = ice_snifit_throw_ahead;
    }
    else if (enemy->sprite->anim == 0xC && ai->timer == 0xC && enemy->sprite->frame == 2 &&
             enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        steps->now = ice_snifit_throw_up;
    }
}

void ice_snifit_throw_ahead(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *child;
    u8 dir;
    u16 speed;
    s32 x;
    s32 y;
    s32 z;
    s32 pad[4];

    child = enemy->u.enemy.body;
    dir = OBJ_ANIM_DIR(enemy);
    speed = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, IceSnifitParams)->throwSpeed, 2);
    enemy->allowsActions = 0;
    switch (dir)
    {
    case 0:
        child->speedX = dir;
        child->speedY = -speed;
        break;
    case 1:
        child->speedX = speed;
        child->speedY = 0;
        break;
    case 2:
        child->speedX = 0;
        child->speedY = speed;
        break;
    case 3:
        child->speedX = -speed;
        child->speedY = 0;
        break;
    default:
        return;
    }
    obj_set_active(child, 1);
    obj_set_visible(child, 1);
    x = enemy->posX;
    y = enemy->posY;
    switch (dir)
    {
    case 0:
        y -= 0x100;
        break;
    case 1:
        x += 0x1500;
        break;
    case 2:
        y += 0x800;
        break;
    case 3:
        x -= 0x1500;
        break;
    }
    z = enemy->posZ + 0x600;
    z += enemy->zOffset;
    obj_place(child, x, y, z, 1, 0);
    child->tileBoxWidth = 0x800;
    child->boxWidth = 0x800;
    child->tileBoxHeight = 0x800;
    child->boxHeight = 0x800;
    child->tileBoxDepth = 0x800;
    child->boxDepth = 0x800;
    sprite_set_anim(child->sprite, 0xD, -1, NULL, 0);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    steps->now = ice_snifit_shot_slide;
}

void ice_snifit_shot_slide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *shot = enemy->u.enemy.body;

    DIV(enemy->spriteWidth, 2); /* result unused */
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
    }
    shot->posX += shot->speedX;
    shot->posY += shot->speedY;
    if (!shot->disabled)
    {
        u8 hit = OBJ_CALL(shot, stopAtTiles);

        if (!hit && !(shot->tileContact & 1) && !(shot->tileContact & 2) && shot->active && shot->visible)
        {
            return;
        }
    }
    enemy->allowsActions = 1;
    obj_set_active(shot, 0);
    obj_set_visible(shot, 0);
    steps->now = steps->next;
}

void ice_snifit_throw_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *shot = enemy->u.enemy.body;
    s32 offsetX;
    s32 x;
    s32 y;
    s32 z;

    enemy->allowsActions = 0;
    obj_set_active(shot, 1);
    obj_set_visible(shot, 1);
    if (enemy->sprite->oam.bits.flipX)
    {
        offsetX = -0x300;
        x = enemy->posX + offsetX;
    }
    else
    {
        offsetX = 0x300;
        x = enemy->posX + offsetX;
    }
    y = enemy->posY;
    z = enemy->posZ + 0x1900;
    z += enemy->zOffset;
    obj_place(shot, x, y, z, 1, 0);
    shot->tileBoxWidth = 0x1000;
    shot->boxWidth = 0x1000;
    shot->tileBoxHeight = 0xA00;
    shot->boxHeight = 0xA00;
    shot->tileBoxDepth = 0x800;
    shot->boxDepth = 0x800;
    shot->moveStepZ = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->riseSpeed, 2);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_set_anim(shot->sprite, 0xE, -1, NULL, 0);
    enemy->activeOffscreen = 1;
    steps->now = ice_snifit_shot_rise;
}

void ice_snifit_shot_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *shot = enemy->u.enemy.body;
    struct FieldObj *heroA = room->front;
    s32 heroAZ = heroA->posZ + heroA->zOffset;
    struct FieldObj *heroB = room->back;
    s32 heroBZ = heroB->posZ + heroB->zOffset;
    struct FieldObj *higher = heroB;
    struct Sprite *cell;

    if (heroAZ >= heroBZ)
    {
        higher = heroA;
    }
    shot->zOffset += shot->moveStepZ;
    cell = enemy->sprite;
    if (cell->frame > 4)
    {
        s32 timer = cell->frameTime - cell->animSpeed;

        if (timer <= 0)
        {
            cell->frame = 6;
            enemy->state = OBJ_STATE_STILL;
        }
    }
    if (shot->disabled || HIT_TILE(shot) || !shot->active || !shot->visible ||
        shot->posZ + shot->zOffset >= higher->posZ + higher->zOffset + 0xF000 || (s16)shot->prevSpriteY < 0 ||
        (s16)shot->prevSpriteY > 0x9F)
    {
        obj_set_visible(shot, 0);
        ai->waitTimer = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->riseWait, 2);
        enemy->state = OBJ_STATE_STILL;
        steps->now = enemy_wait;
        steps->afterWait = ice_snifit_shot_aim;
    }
}

/* It comes down where the bro will be in 24 frames, or behind them when there is no floor. */
void ice_snifit_shot_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *shot = enemy->u.enemy.body;
    u8 idx;
    s32 floorZ;
    s32 lowZ;
    s32 highZ;
    s32 dz;

    if (find_active_entry(room, &idx))
    {
        struct FieldObj *target = room_entry(room, idx);
        s32 tileX = TO_CELL(target->posX + target->speedX * 24);
        obj_tile_heights(enemy, tileX, TO_CELL(target->posY + target->speedY * 24), &floorZ, &lowZ, &highZ);
        if (floorZ == 0x7FFFFFFF || (lowZ != 0x7FFFFFFF && highZ == 0x7FFFFFFF))
        {
            shot->posX = target->posX - target->speedX * 24;
            shot->posY = target->posY - target->speedY * 24;
        }
        else
        {
            shot->posX = target->posX + target->speedX * 24;
            shot->posY = target->posY + target->speedY * 24;
        }
        shot->posZ = target->posZ;
        dz = 0xF000;
    }
    else
    {
        shot->posX = enemy->posX + 0x2000;
        shot->posY = enemy->posY;
        shot->posZ = enemy->posZ;
        dz = enemy->zOffset + 0xF000;
    }
    shot->zOffset = dz;
    obj_set_visible(shot, 1);
    shot->gravity = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->fallGravity, 2);
    shot->moveStepZ = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->fallSpeed, 2);
    steps->now = ice_snifit_shot_drop;
}

void ice_snifit_shot_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *shot = enemy->u.enemy.body;

    if (shot->active)
    {
        shot->zOffset -= shot->gravity;
        shot->gravity += shot->moveStepZ;
        if (shot->zOffset > 0)
        {
            return;
        }
        shot->zOffset = 0;
        obj_set_active(shot, 0);
        OBJ_CALL(shot, startBlink, 2);
    }
    else
    {
        if (shot->blinkMode)
        {
            return;
        }
        enemy->allowsActions = 1;
        shot->posX = enemy->posX;
        shot->posY = enemy->posY;
        shot->posZ = enemy->posZ;
        shot->zOffset = enemy->zOffset;
        shot->blinkMode = 0;
        enemy->moveStepZ = 0;
        enemy->activeOffscreen = 0;
        obj_set_visible(shot, 0);
        steps->now = steps->extra;
    }
}

struct Room;
struct FieldObj;

void glurp_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    glurp_load_params(enemy);
    sprite_set_anim(enemy->sprite, 9, -1, NULL, 0);
    obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x10, 1);
    obj_tween_scale_y(enemy, TWEEN_TIMED, 0, 0x10, 1);
    obj_step_tweens(enemy);
    obj_stop_scale_x_tween(enemy);
    obj_stop_scale_y_tween(enemy);
    obj_set_visible(enemy, 0);
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    enemy->allowsActions = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = glurp_lurk;
}

void glurp_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 activeIdx;

    if (find_active_entry(room, &activeIdx) != 0)
    {
        struct FieldObj *partner = room_entry(room, activeIdx);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GlurpSensor, zone));
        if (point_in_box(box, partner, BOX_ANY_HEIGHT, 0) != 0)
        {
            s8 speed;

            obj_set_visible(enemy, 1);
            speed = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, GlurpParams)->growSpeed, 4);
            obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 0x100, speed);
            obj_tween_scale_y(enemy, TWEEN_TIMED, 0, 0x100, speed);
            obj_step_tweens(enemy);
            steps->now = glurp_grow;
        }
    }
}

void glurp_grow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 moving = obj_scale_x_tween_running(enemy);
    struct FieldObjAi *ai;

    if (moving == 0)
    {
        obj_stop_scale_x_tween(enemy);
        enemy->ai.bit2 = 1;
    }
    moving = obj_scale_y_tween_running(enemy);
    ai = &enemy->ai;
    if (moving == 0)
    {
        obj_stop_scale_y_tween(enemy);
        ai->bit3 = 1;
    }
    if (ai->bit2 & ai->bit3)
    {
        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->allowsActions = 1;
        ai->bit3 = 0;
        ai->bit2 = 0;
        enemy->boxWidth = 0xE00;
        enemy->boxHeight = 0x100;
        enemy->boxDepth = 0x800;
        steps->now = glurp_start_crawl;
    }
}

/* Straight at the bro or, by chance, along one axis only. */
void glurp_start_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    struct FieldObj *target;
    s16 box[BOX_SIZE];
    u8 chance;
    u32 seed;
    s32 dy;

    if (!room->entries[0]->active || !room->entries[1]->active)
    {
        obj_set_box_size(enemy, 0, 0xE, 2, 8);
        steps->now = glurp_start_wander;
        return;
    }
    switch (enemy_bros_in_home(room, enemy, 0))
    {
    case -1:
        target = room->front;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct GlurpSensor, reach));
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];
        if ((u8)boxes_overlap(box, enemy, target, 0x7FFF, 0) == 0)
            return;
        break;
    case 0:
    case 2:
        target = room->entries[0];
        break;
    case 1:
        target = room->entries[1];
        break;
    }
    chance = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, GlurpParams)->straightChance, 2);
    seed = mt19937_next();
    if ((u32)rand_below(1001, seed) <= chance * 10)
    {
        enemy_start_move(enemy, target->posX, target->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
    }
    else
    {
        s32 dx = enemy->posX - target->posX;

        if (dx < 0)
            dx = -dx;
        dy = enemy->posY - target->posY;
        if (dy < 0)
            dy = -dy;
        if (dx >= dy)
            enemy_start_move(enemy, target->posX, enemy->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
        else
            enemy_start_move(enemy, enemy->posX, target->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
    }
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    glurp_play_crawl(enemy, 1);
    steps->now = glurp_crawl;
}

void glurp_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 unused[4];
    struct FieldObjAi *ai;
    struct FieldObjSeek *seek;
    u16 savedSizeX;
    u16 savedSizeY;
    u16 savedSizeZ;

    ai = &enemy->ai;
    seek = &enemy->ai.params.seek;
    savedSizeX = enemy->boxWidth;
    savedSizeY = enemy->boxHeight;
    savedSizeZ = enemy->boxDepth;
    enemy->boxWidth = 0x800;
    enemy->boxHeight = 0x400;
    enemy->boxDepth = 0x600;
    if ((objs_overlap_x_1(enemy, room->front) != 0 && objs_overlap_y_1(enemy, room->front) != 0) ||
        (objs_overlap_x_1(enemy, room->back) != 0 && objs_overlap_y_1(enemy, room->back) != 0))
    {
        enemy->boxWidth = savedSizeX;
        enemy->boxHeight = savedSizeY;
        enemy->boxDepth = savedSizeZ;
        steps->now = glurp_start_bite;
    }
    else
    {
        enemy->boxWidth = savedSizeX;
        enemy->boxHeight = savedSizeY;
        enemy->boxDepth = savedSizeZ;
        if (enemy_move_step_5(enemy) == 0)
        {
            if ((u8)glurp_is_in_home(enemy) == 0)
            {
                enemy_start_move(enemy, ai->homeX, ai->homeY, RANDOM_OF(seek->homeSpeed, 4), MOVE_ABSOLUTE);
                glurp_play_crawl(enemy, 2);
                steps->now = glurp_go_home;
            }
            else
            {
                glurp_play_crawl(enemy, 0);
                steps->now = glurp_start_crawl;
            }
        }
    }
}

void glurp_start_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjSeek *seek;
    u8 targetIdx;
    struct FieldObj *target;
    u32 cell;

    glurp_face_movement(room, enemy);
    seek = &enemy->ai.params.seek;
    targetIdx = find_active_entry(room, &targetIdx) ? targetIdx : room->playerSteers;
    target = room_entry(room, targetIdx);
    enemy->dir = vector_dir8(target->posX - enemy->posX, target->posY - enemy->posY);
    cell = UDIV(enemy->dir, 2);
    obj_set_dir_anim(enemy, cell, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = RANDOM_OF(seek->strikeAnimSpeed, 4);
    enemy->heading = vector_heading(target->posX - enemy->posX, target->posY - enemy->posY);
    steps->now = glurp_bite;
}

void glurp_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 spriteState = enemy->sprite->frame;

    if (spriteState > 1)
    {
        enemy->boxWidth = 0xC00;
        enemy->boxHeight = 0xC00;
        enemy->boxDepth = 0x800;
    }
    else if (spriteState != 0)
    {
        enemy->boxWidth = 0xC00;
        enemy->boxHeight = 0x800;
        enemy->boxDepth = 0x800;
    }
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = glurp_bite_end;
    }
}

void glurp_bite_back_down(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    s32 timer;
    s32 step;

    if (enemy->sprite->frame == 0)
    {
        enemy->boxWidth = 0xC00;
        enemy->boxHeight = 0x600;
        enemy->boxDepth = 0x800;
    }
    else
    {
        if (enemy->sprite->frame > 1)
            return;
        enemy->boxWidth = 0xC00;
        enemy->boxHeight = 0x800;
        enemy->boxDepth = 0x800;
    }
    if (enemy->sprite->frame > 1)
        return;
    timer = enemy->sprite->frameTime;
    step = enemy->sprite->animSpeed;
    if (step < 0)
        step = -step;
    if (timer > step)
        return;
    enemy->state = OBJ_STATE_STILL;
    sprite_set_anim(enemy->sprite, 9, -1, NULL, 0);
    enemy->boxWidth = 0xE00;
    enemy->boxHeight = 0x100;
    enemy->boxDepth = 0x800;
    if ((u8)glurp_is_in_home(enemy) == 0)
    {
        enemy_start_move(enemy, ai->homeX, ai->homeY, RANDOM_OF(seek->homeSpeed, 4), MOVE_ABSOLUTE);
        steps->now = glurp_go_home;
    }
    else
        steps->now = glurp_start_crawl;
}

void glurp_load_params(struct FieldObj *obj)
{
    struct FieldObjSeek *seek = &obj->ai.params.seek;
    u16 *params = obj->ai.rec;
    s8 *bytes;

    CpuCopy16(params, seek->speed, 8);
    params += 4;
    CpuCopy16(params, seek->homeSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    seek->waitAnimSpeed[0] = *bytes++;
    seek->waitAnimSpeed[1] = *bytes++;
    seek->waitAnimSpeed[2] = *bytes++;
    seek->waitAnimSpeed[3] = *bytes++;
    seek->moveAnimSpeed[0] = *bytes++;
    seek->moveAnimSpeed[1] = *bytes++;
    seek->moveAnimSpeed[2] = *bytes++;
    seek->moveAnimSpeed[3] = *bytes++;
    seek->unused20[0] = *bytes++;
    seek->unused20[1] = *bytes++;
    seek->homeAnimSpeed[0] = *bytes++;
    seek->homeAnimSpeed[1] = *bytes++;
    seek->strikeAnimSpeed[0] = *bytes++;
    seek->strikeAnimSpeed[1] = *bytes++;
    seek->strikeAnimSpeed[2] = *bytes++;
    seek->strikeAnimSpeed[3] = *bytes++;
}

void glurp_face_movement(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    u8 targetIdx = find_active_entry(room, &targetIdx) ? targetIdx : room->playerSteers;
    struct FieldObj *target = room_entry(room, targetIdx);
    u32 cell;

    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    cell = UDIV(enemy->dir, 2);
    obj_set_dir_anim(enemy, cell, 0);
    enemy->sprite->animSpeed = RANDOM_OF(seek->strikeAnimSpeed, 4);
    enemy->heading = vector_heading(target->posX - enemy->posX, target->posY - enemy->posY);
}

void glurp_play_bite_backwards(struct Room *room, struct FieldObj *enemy)
{
    struct Sprite **sprp = &enemy->sprite;
    u32 zero = 0;

    sprite_set_anim(*sprp, (*sprp)->anim, 5, NULL, zero);
    enemy->state = OBJ_STATE_PLAY;
    (*sprp)->flags.bits.mode = ANIM_HOLD_LAST;
    (*sprp)->animSpeed = -(*sprp)->animSpeed;
}

void glurp_play_crawl(struct FieldObj *obj, u8 mode)
{
    struct FieldObjSeek *seek = &obj->ai.params.seek;

    sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
    sprite_step_anim(obj->sprite);
    obj->state = OBJ_STATE_TURN_PLAY;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    switch (mode)
    {
    case 0:
        obj->sprite->animSpeed = RANDOM_OF(seek->waitAnimSpeed, 4);
        break;
    case 1:
        obj->sprite->animSpeed = RANDOM_OF(seek->moveAnimSpeed, 2);
        break;
    case 2:
        sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
        sprite_step_anim(obj->sprite);
        obj->sprite->animSpeed = RANDOM_OF(seek->homeAnimSpeed, 2);
        break;
    }
}

void glurp_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if ((RANDOM(100) & 1) != 0)
        enemy_wander_straight(enemy, 0x10, 0x100);
    else
        enemy_wander_diagonal(enemy, 0x10, 0x100);
    enemy->state = OBJ_STATE_PLAY;
    steps->now = glurp_wander;
}

u32 glurp_is_in_home(struct FieldObj *obj)
{
    u8 box[0x10];
    u32 inside;

    enemy_load_box((s16 *)box, obj, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    /* the whole return register */
    inside = ((u32 (*)(s16 *, struct FieldObj *, s32, s32))point_in_box)((s16 *)box, obj, 0x7FFF, 0);
    if ((u8)inside != 0)
        inside = 1;
    return inside;
}

void glurp_bite_end(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    glurp_play_bite_backwards(room, enemy);
    steps->now = glurp_bite_back_down;
}

void glurp_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy_move_step_5(enemy) == 0)
        steps->now = glurp_start_crawl;
}

/* Entity mode 42 (the mode table's entry for it) does nothing. */
void entity_mode_42_noop(void)
{
}

#define ICE_SNIFIT_INIT(obj, start)            \
    {                                          \
        (obj)->u.enemy.startsWithBody = 1;     \
        enemy_load_wander_raw(obj);            \
        (obj)->u.enemy.hidesBodyForBattle = 1; \
        ice_snifit_shot_init(obj);             \
        (obj)->ai.state = enemy_run;           \
        (obj)->ai.steps.now = start;           \
        (obj)->ai.steps.next = start;          \
        (obj)->ai.steps.extra = start;         \
    }

void ice_snifit_start_standing(struct Room *room, struct FieldObj *enemy)
{
    ICE_SNIFIT_INIT(enemy, ice_snifit_face_bro);
}

void ice_snifit_start(struct Room *room, struct FieldObj *enemy)
{
    ICE_SNIFIT_INIT(enemy, ice_snifit_start_stroll);
}

void glurp_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (room->entries[0]->active && room->entries[1]->active)
        steps->now = glurp_start_crawl;
    else if (enemy_move_step_4(enemy) == 0)
        steps->now = glurp_start_wander;
}

static inline void clear_child_handler(struct FieldObj *c)
{
    c->ai.steps.now = 0;
}

void gunner_guy_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *child = enemy->u.enemy.body;
    s32 facing;
    struct Sprite *spr;
    const struct GunnerGuySensor *sensor;

    enemy->u.enemy.startsWithBody = 1;
    if (enemy->sprite->anim == 1)
    {
        enemy->boxWidth = 0xA00;
        enemy->boxHeight = 0x1000;
        enemy->boxDepth = 0xA00;
    }
    gunner_guy_load_params(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->u.enemy.hidesBodyForBattle = 1;
    gunner_shot_init(child);
    spr = enemy->sprite;
    sensor = enemy->ai.sensor;
    facing = sensor->flipX;
    spr->oam.bits.flipX = facing;
    enemy->ai.hopHeight = enemy->sprite->anim;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.index = RANDOM(4);
    clear_child_handler(child);
    enemy->ai.state = gunner_guy_run;
    enemy->ai.steps.now = gunner_guy_watch;
    if (room->room == 0x197)
    {
        enemy->ai.waitTimer = 0xF;
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = gunner_guy_watch;
    }
}

/* The Gunner Guy and its shot run at the same time. */
void gunner_guy_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *body = enemy->u.enemy.body;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *bodyAi = &body->ai;
    u8 moveResult;

    ai->steps.now(room, enemy, &ai->steps);
    if (bodyAi->steps.now == NULL)
        return;
    bodyAi->steps.now(room, body, &bodyAi->steps);
    moveResult = OBJ_CALL(body, stopAtTiles);
    if (moveResult == 0 && !body->disabled && body->active &&
        enemy_body_blocked(room, body, body->posX, body->posY, body->posZ + body->zOffset, 1, 0) == 0)
        return;
    bodyAi->steps.now = NULL;
    body->stoppedByTiles = 1;
    gunner_shot_hide(body);
    gunner_guy_rest(enemy, &ai->steps);
}

void gunner_guy_watch(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 unused[0x10];
    u8 broIdx;

    if (find_active_entry(room, &broIdx) != 0)
    {
        struct FieldObj *bro = room_entry(room, broIdx);

        if (gunner_guy_bro_beside(enemy, bro) != 0)
        {
            steps->now = gunner_guy_start_follow;
            return;
        }
        broIdx = !broIdx;
        bro = room_entry(room, broIdx);
        if (bro->active & bro->u.bro.meetsEnemies && gunner_guy_bro_beside(enemy, bro) != 0)
        {
            steps->now = gunner_guy_start_follow;
            return;
        }
        if (enemy->u.enemy.body->ai.steps.now == 0)
            steps->now = gunner_guy_start_shot;
    }
}

void gunner_guy_start_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    switch (enemy->ai.hopHeight)
    {
    case 0:
        sprite_set_anim(enemy->sprite, 4, -1, NULL, 0);
        break;
    case 1:
        sprite_set_anim(enemy->sprite, 5, -1, NULL, 0);
        break;
    }
    sprite_step_anim(enemy->sprite);
    ai->index = RANDOM(4);
    steps->now = gunner_guy_shoot;
}

/* Follows the other bro when the active one is not beside the Gunner Guy, and gives up when neither is. */
#define GUNNER_GUY_CHOOSE_BRO(owner, obj, partner, partnerIdx, steps) \
    {                                                                 \
        if (gunner_guy_bro_beside(obj, partner) == 0)                 \
        {                                                             \
            partnerIdx = !partnerIdx;                                 \
            partner = *((owner)->entries + partnerIdx);               \
            if (!((partner)->active & (partner)->u.bro.meetsEnemies)) \
            {                                                         \
                steps->now = gunner_guy_watch;                        \
                return;                                               \
            }                                                         \
            if (gunner_guy_bro_beside(obj, partner) == 0)             \
            {                                                         \
                steps->now = gunner_guy_watch;                        \
                return;                                               \
            }                                                         \
        }                                                             \
    }

void gunner_guy_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 unused[0x10];
    u8 partnerIdx;
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;
    struct FieldObj *partner;

    ai = &enemy->ai;
    wander = &enemy->ai.params.wander;
    if (find_active_entry(room, &partnerIdx) == 0)
    {
        steps->now = gunner_guy_watch;
        return;
    }
    partner = room_entry(room, partnerIdx);
    switch (enemy->ai.hopHeight)
    {
    case 0:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, partner, partnerIdx, steps);
        break;
    case 1:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, partner, partnerIdx, steps);
        break;
    }
    switch (ai->hopHeight)
    {
    case 0:
        if (enemy->posY <= partner->posY)
            enemy->speedY = wander->speed[ai->index];
        else
            enemy->speedY = -wander->speed[ai->index];
        enemy->posY += enemy->speedY;
        break;
    case 1:
        if (partner->posY > enemy->posY)
        {
            if (enemy->posX <= partner->posX)
                enemy->speedX = wander->speed[ai->index];
            else
                enemy->speedX = -wander->speed[ai->index];
            enemy->posX += enemy->speedX;
        }
        break;
    }
}

void gunner_guy_load_params(struct FieldObj *obj)
{
    struct FieldObjAi *ai = &obj->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    struct FieldObjAi *bodyAi = &obj->u.enemy.body->ai;
    struct FieldObjShot *shot = &bodyAi->params.shot;
    u16 *params = ai->rec;
    s8 *bytes;

    CpuCopy16(params, wander->speed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    params = (u16 *)bytes;
    CpuCopy16(params, shot->speed, 8);
    params += 4;
    CpuCopy16(params, shot->fallSpeed, 8);
    params += 4;
    CpuCopy16(params, shot->fallingSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

void gunner_guy_rest(struct FieldObj *obj, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;

    obj->allowsActions = 1;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->state = OBJ_STATE_PLAY;
    sprite_set_anim(obj->sprite, obj->ai.hopHeight, -1, NULL, 0);
    sprite_step_anim(obj->sprite);
    obj->ai.waitTimer = RANDOM_OF(wander->wait, 4);
    steps->now = enemy_wait;
    steps->afterWait = gunner_guy_watch;
}

void gunner_shot_init(struct FieldObj *obj)
{
    obj->state = OBJ_STATE_TURN_PLAY;
    obj->sprite->animSpeed = 0x10;
    sprite_set_anim(obj->sprite, 8, -1, NULL, 0);
    sprite_step_anim(obj->sprite);
    obj->tileBoxWidth = 0x800;
    obj->boxWidth = 0x800;
    obj->tileBoxHeight = 0x600;
    obj->boxHeight = 0x600;
    obj->tileBoxDepth = 0x600;
    obj->boxDepth = 0x600;
    obj->stoppedByTiles = 1;
    obj->airborne = 0;
    obj->allowsActions = 0;
    obj->activeOffscreen = 0;
    obj->hasShadow = 1;
}

void gunner_shot_launch(struct FieldObj *obj, u8 kind)
{
    struct FieldObjAi *gunnerAi = &obj->u.enemy.body->ai;
    struct FieldObjShot *shot = &obj->ai.params.shot;
    struct FieldObj *parent;
    s32 variant;
    u32 speed;
    s32 zOff;

    if (kind == 0)
    {
        u32 pick = RANDOM(4);
        u32 *lengthLeft = &obj->moveStartOffset;
        u32 *lengthCopy = &obj->gravity;
        u32 length = *(shot->fallSpeed + pick);

        *lengthCopy = length;
        *lengthLeft = length;
        speed = RANDOM_OF(shot->fallingSpeed, 4);
    }
    else if (kind == 1)
    {
        speed = RANDOM_OF(shot->speed, 4);
    }
    variant = gunnerAi->hopHeight;
    switch (variant)
    {
    case 0:
        parent = obj->u.enemy.body;
        if (parent->sprite->oam.bits.flipX)
        {
            obj_place(obj, parent->posX - 0x1400, parent->posY, parent->posZ + parent->zOffset + 0xB00, 1,
                      variant);
            obj->speedX = -speed;
            obj->speedY = variant;
        }
        else
        {
            zOff = 0xB00;
            obj_place(obj, parent->posX + 0x1400, parent->posY, parent->posZ + zOff + parent->zOffset, 1,
                      variant);
            obj->speedX = speed;
            obj->speedY = variant;
        }
        break;
    case 1:
        zOff = 0xB00;
        obj_place(obj, obj->u.enemy.body->posX, obj->u.enemy.body->posY + 0x800,
                  obj->u.enemy.body->posZ + zOff + obj->u.enemy.body->zOffset, variant, 0);
        obj->speedX = 0;
        obj->speedY = speed;
        break;
    }
    obj->sprite->animSpeed = 0x10;
    obj->state = OBJ_STATE_PLAY;
    obj_set_active(obj, 1);
    obj_set_visible(obj, 1);
}

/* Whether the bro is within 100 pixels before the barrel. */
u32 gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *other)
{
    s32 xMinus;
    s32 xPlus;
    s32 yMinus;
    s32 yPlus;
    s32 zUp;
    s32 zDown;

    DIV(enemy->posX, 0x100);
    DIV(enemy->posY, 0x100);
    DIV(enemy->posZ + enemy->zOffset, 0x100);
    DIV(other->posX, 0x100);
    DIV(other->posY, 0x100);
    DIV(other->posZ + other->zOffset, 0x100);
    switch (enemy->ai.hopHeight)
    {
    case 0:
        if (enemy->sprite->oam.bits.flipX)
        {
            xMinus = 0x6400;
            xPlus = 0;
            yMinus = 0x400;
            yPlus = yMinus;
            zUp = 0x400;
            zDown = 0;
        }
        else
        {
            xMinus = 0;
            xPlus = 0x6400;
            yMinus = 0x400;
            yPlus = yMinus;
            zUp = 0x400;
            zDown = 0;
        }
        break;
    case 1:
        xMinus = 0x400;
        xPlus = xMinus;
        yMinus = 0;
        yPlus = 0x6400;
        zUp = 0x400;
        zDown = 0;
        break;
    }
    if (enemy->posX + xPlus >= other->posX && enemy->posX - xMinus <= other->posX &&
        enemy->posY + yPlus >= other->posY && enemy->posY - yMinus <= other->posY &&
        enemy->posZ + enemy->zOffset + zUp >= other->posZ + other->zOffset &&
        enemy->posZ + enemy->zOffset - zDown <= other->posZ + other->zOffset)
        return 1;
    return 0;
}

/* Whether the bro is beside the cannon, so that it cannot hit them. */
u8 gunner_guy_bro_beside(struct FieldObj *obj, struct FieldObj *other)
{
    const struct GunnerGuySensor *sensor = obj->ai.sensor;

    if (obj->ai.hopHeight == 0)
    {
        if (sensor->kind == 1)
        {
            u16 half = DIV(obj->tileBoxWidth, 2);

            if (obj->posX - half <= other->posX && obj->posX + half >= other->posX)
                return 1;
        }
    }
    else if (obj->ai.hopHeight == 1 && sensor->kind == 1)
    {
        if (obj->posY >= other->posY && obj->posY - obj->tileBoxDepth <= other->posY)
            return 1;
    }
    return 0;
}
