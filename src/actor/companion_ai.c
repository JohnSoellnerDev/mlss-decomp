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

#define DRIFTER_START_MOVE(obj) \
    do                          \
    {                           \
        (obj)->state = 4;       \
        (obj)->ai.ready = 0;    \
        (obj)->ai.busy = 1;     \
    } while (0)

void drifter_start_chase(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut)
{
    s32 wanderDist = 0x200;
    s32 height = 0x6C00;
    u8 relative = MOVE_RELATIVE;
    u8 idx;

    if (find_active_entry(owner, &idx) == 0)
    {
        enemy_wander_straight(ent, 0x40, wanderDist);
        enemy_start_timed_move_z(ent, height, 0, MOVE_RELATIVE);
        DRIFTER_START_MOVE(ent);
        *stateOut = drifter_wander;
    }
    else
    {
        struct FieldObj *partner;
        s32 dx;
        s32 dy;
        s32 scale;
        s32 zTarget;

        partner = room_entry(owner, idx);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        scale = SQRT(dx * dx + dy * dy + 0x2D900000) / 0x100;
        dx = ((dx / scale) * 5) << 5;
        dy = ((dy / scale) * 5) << 5;
        zTarget = partner->posZ + partner->zOffset + 0x2000;
        enemy_start_timed_move(ent, dx, dy, 0x28, relative);
        enemy_start_timed_move_z(ent, zTarget, 0x28, MOVE_RELATIVE);
        DRIFTER_START_MOVE(ent);
        ent->ai.movesInZ = 1;
        *stateOut = drifter_chase;
    }
}

u8 drifter_bro_in_reach(struct Room *owner, struct FieldObj *ent)
{
    const struct DiveSensor *sensor;
    s16 box[8];
    u8 slot;
    struct FieldObj *member;
    s16 x;
    s16 y;

    sensor = ent->ai.sensor;
    if (!ent->ai.broInReach)
    {
        return 0;
    }
    if (find_active_entry(owner, &slot) == 0)
    {
        return 0;
    }
    if (!ent->ai.chasesBro)
    {
        return 0;
    }
    member = room_entry(owner, slot);
    x = ent->posX / 0x100;
    y = ent->posY / 0x100;
    box[0] = x - sensor->reach.left * 0x10;
    box[3] = y - sensor->reach.top * 0x10;
    box[1] = x + sensor->reach.right * 0x10;
    box[2] = y + sensor->reach.bottom * 0x10;
    return point_in_box(box, member, 0x7FFF, 0) == 1;
}

void hidden_blooper_appear(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut)
{
    const struct DiveParams *rec;

    rec = ent->ai.rec;
    ent->ai.index = RANDOM(4);
    obj_set_visible(ent, 1);
    ent->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    ent->state = 1;
    sprite_set_anim(ent->sprite, 1, -1, NULL, 0);
    sprite_step_anim(ent->sprite);
    ent->sprite->animSpeed = rec->appearAnimSpeed[ent->ai.index];
    ent->touchable = 0;
    ent->stoppedByBros = 0;
    ent->solidToBros = 0;
    ent->ai.bit4 = 1;
    stateOut[0] = hidden_blooper_first_dive;
    stateOut[1] = hidden_blooper_first_chase;
}

void hidden_blooper_first_dive(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut)
{
    struct FieldObjAi *ai;
    const struct DiveParams *rec;
    const struct DiveSensor *sensor;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    u8 speed;

    ai = &ent->ai;
    rec = ent->ai.rec;
    sensor = ent->ai.sensor;
    if (ent->ai.bit4)
    {
        if (ent->sprite->flags.bits.animDone)
        {
            partner = enemy_target_bro(owner);
            obj_place(ent, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, 1, 0);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
            dz = partner->posZ + (sensor->flyHeight << 8) - (ent->posZ + ent->zOffset);
            speed = *(rec->diveLength + ai->index);
            dx = speed * DIV(dx, dist);
            dy = speed * DIV(dy, dist);
            enemy_start_move_xyz(ent, dx, dy, dz, *(rec->diveSpeed + ai->index), (u8)1);
            sprite_set_anim(ent->sprite, 0, 2, NULL, 0);
            sprite_step_anim(ent->sprite);
            ent->sprite->animSpeed = *(rec->diveAnimSpeed + ai->index);
            ent->touchable = 1;
            ent->stoppedByBros = 1;
            ent->solidToBros = 1;
            ai->bit4 = 0;
        }
    }
    else
    {
        if (ent->sprite->animTime > 0xFF)
        {
            ent->state = 5;
        }
        if (enemy_move_step_xyz(ent) == 0)
        {
            *stateOut = hidden_blooper_first_drop;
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
        (obj)->moveDestZ = bro->posZ + (height << 8);     \
        (obj)->moveStepZ = *(rec->speed + ai->index);     \
        (obj)->state = 4;                                 \
    }

void hidden_blooper_first_drop(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut)
{
    HIDDEN_BLOOPER_AIM_DROP(owner, ent, dropSpeed);
    *stateOut = hidden_blooper_drop;
}

void hidden_blooper_start_chase(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut)
{
    struct FieldObjAi *ai;
    const struct DiveParams *rec;
    const struct DiveSensor *sensor;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 dz;
    s32 rise;
    u8 speed;
    u16 frames;
    s32 outA;
    s32 outB;
    s32 outC;

    ai = &ent->ai;
    rec = ent->ai.rec;
    sensor = ent->ai.sensor;
    partner = enemy_target_bro(owner);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
    rise = sensor->flyHeight << 8;
    dz = partner->posZ + rise - (ent->posZ + ent->zOffset);
    speed = *(rec->chaseLength + ai->index);
    dx = DIV(dx, dist) * speed;
    dy = DIV(dy, dist) * speed;
    frames = *(rec->chaseSpeed + ai->index);
    if (TILE_QUERY_CONST(owner->map, ent->posX, ent->posY, &outA, &outB, &outC, (u8)0, (u8)1)->openTop)
    {
        enemy_start_move_xyz(ent, partner->posX, partner->posY, partner->posZ + rise, frames, (u8)0);
    }
    else
    {
        enemy_start_move_xyz(ent, dx, dy, dz, frames, (u8)1);
    }
    ent->state = 4;
    ent->sprite->animSpeed = *(rec->chaseAnimSpeed + ai->index);
    *stateOut = hidden_blooper_chase;
}

void hidden_blooper_start_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    s16 box[8];

    HIDDEN_BLOOPER_AIM_DROP(parent, obj, sinkSpeed);
    slot[0] = hidden_blooper_drop;
    enemy_load_box(box, obj, BOX_IN_PARAMS | BOX_U16, 0);
    if (point_in_box(box, obj, 0x7FFF, 0) != 0)
    {
        slot[1] = hidden_blooper_start_chase;
    }
    else
    {
        slot[1] = hidden_blooper_start_home;
    }
}

void hidden_blooper_start_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai;
    const struct DiveParams *rec;
    s32 dy;
    s32 dx;
    s32 dist;
    s32 curZ;
    s32 homeZ;
    s32 zTarget;
    u8 stepLen;
    u16 speed;
    s32 hoverOffset;
    u8 relative;

    hoverOffset = -0x2000;
    relative = MOVE_RELATIVE;
    ai = &obj->ai;
    rec = obj->ai.rec;
    dx = obj->ai.homeX - obj->posX;
    dy = obj->ai.homeY - obj->posY;
    dist = DIV(SQRT(dx * dx + dy * dy), 0x100);
    stepLen = *(rec->homeLength + obj->ai.index);
    dx = DIV(dx, dist) * stepLen;
    dy = DIV(dy, dist) * stepLen;
    curZ = obj->posZ + obj->zOffset;
    homeZ = obj->ai.homeZ + obj->ai.homeZOffset;
    if (curZ > homeZ)
    {
        zTarget = 0x2000;
    }
    else
    {
        zTarget = homeZ - (curZ + hoverOffset);
    }
    speed = *(rec->homeSpeed + ai->index);
    enemy_start_move_xyz(obj, dx, dy, zTarget, speed, relative);
    obj->state = 4;
    obj->sprite->animSpeed = *(rec->homeAnimSpeed + ai->index);
    slot[0] = hidden_blooper_go_home;
    slot[1] = hidden_blooper_drop_on_way_home;
}

void hidden_blooper_go_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    s16 homeBox[8];
    s16 homeY;
    s16 homeX;
    u8 moving;
    s16 x;
    s16 y;
    u16 halfWidth;

    homeX = obj->ai.homeX / 0x100;
    homeY = obj->ai.homeY / 0x100;
    x = DIV(obj->posX, 0x100);
    y = DIV(obj->posY, 0x100);
    halfWidth = DIV(obj->tileBoxWidth, 0x200);
    if (obj->sprite->frame == 2)
    {
        obj->state = 5;
    }
    moving = enemy_move_step_xyz(obj);
    homeBox[0] = homeX - 0x19;
    homeBox[3] = homeY - 0x13;
    homeBox[1] = homeX + 0x19;
    homeBox[2] = homeY + 0x13;
    if (slot[1] != hidden_blooper_start_leave && x + halfWidth >= homeBox[0] && x - halfWidth <= homeBox[1] &&
        y >= homeBox[3] && y - DIV(obj->tileBoxDepth, 0x100) <= homeBox[2])
    {
        slot[1] = hidden_blooper_start_leave;
    }
    if (moving == 0)
    {
        slot[0] = slot[1];
    }
}

void hidden_blooper_leave(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    const struct DiveParams *rec;

    rec = obj->ai.rec;
    if (obj->ai.timer != 0)
    {
        obj->zOffset -= obj->moveStepZ;
        if (obj->posZ + obj->zOffset <= obj->moveDestZ)
        {
            obj->state = 1;
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            sprite_set_anim(obj->sprite, 2, -1, NULL, 0);
            sprite_step_anim(obj->sprite);
            obj->sprite->animSpeed = *(rec->leaveAnimSpeed + obj->ai.index);
            obj->touchable = 0;
            obj->stoppedByBros = 0;
            obj->solidToBros = 0;
            obj->ai.timer = 0;
        }
    }
    else if (obj->sprite->animTime > 0x84F)
    {
        obj->state = 0;
        slot[0] = hidden_blooper_hide;
        slot[1] = hidden_blooper_reset;
        hidden_blooper_hide(parent, obj, slot);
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

void buried_fish_chase_unused(struct Room *parent, struct FieldObj *obj)
{
    u8 activeIdx;
    struct FieldObj *bro;
    u16 speed;
    struct FieldObjAi *ai;
    const struct SandCheepSensor *sensor;

    ai = &obj->ai;
    if (find_active_entry(parent, &activeIdx) == 0 || enemy_bros_in_home(parent, obj, 0) == -1)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
        return;
    }
    sensor = obj->ai.sensor;
    if (sensor->strikes != 0 && (u8)buried_fish_bro_in_reach(parent, obj) != 0 &&
        (parent->front->action == ACTION_RISE || parent->back->action == ACTION_RISE))
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_EMERGE);
        return;
    }
    bro = room_entry(parent, activeIdx);
    speed = *(((const struct SandCheepParams *)ai->rec)->chaseSpeed + ai->index);
    obj->heading = vector_heading(bro->posX - obj->posX, bro->posY - obj->posY);
    enemy_start_move(obj, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_move_step_5(obj);
}

void buried_fish_emerge(struct Room *parent, struct FieldObj *obj)
{
    struct Sprite *cell = obj->sprite;

    if (obj->ai.timer != 0)
    {
        if (cell->frame > 8)
        {
            obj->solidToBros = 0;
            obj->touchable = 0;
            obj->stoppedByBros = 0;
        }
        /* on the last tick of the frame */
        if (cell->frame > 13 && cell->frameTime - cell->animSpeed <= 0)
        {
            obj->solidToBros = 1;
            obj->touchable = 1;
            obj->stoppedByBros = 1;
            buried_fish_play_state(parent, obj, BURIED_FISH_JUMP_UP);
            obj->ai.timer = 0;
        }
    }
    else if (cell->frame > 1 && cell->frameTime - cell->animSpeed <= 0)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_LEAP);
    }
}

/* On the ground it digs itself in; on a hidden Luigi it shakes. */
static inline void buried_fish_land(struct Room *parent, struct FieldObj *obj)
{
    obj->zOffset = 0;
    obj->hasShadow = 0;
    if (enemy_on_buried_luigi(parent, obj, obj->posX, obj->posY, obj->posZ + obj->zOffset) != 0)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_SHAKE);
    }
    else
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_DIG_IN);
    }
}

/* It flies along with a quarter of the bro's own speed. */
void buried_fish_leap(struct Room *parent, struct FieldObj *obj)
{
    s32 dir;
    s32 absDir;
    s32 rise;
    struct FieldObj *target;
    s32 vx;

    dir = DIV(obj->moveDestZ - obj->moveStartZ, 4);
    if (dir != 0)
    {
        absDir = SQRT(dir * dir);
        rise = DIV(dir * obj->moveStepZ, absDir);
        obj->zOffset += rise;
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0)
    {
        if (obj->ai.bit4)
        {
            buried_fish_play_state(parent, obj, BURIED_FISH_FALL);
            obj->ai.bit4 = 0;
        }
        if (obj->zOffset <= 0x400)
        {
            buried_fish_land(parent, obj);
            return;
        }
    }
    vx = obj->speedX;
    target = parent->front;
    obj->posX += vx + target->speedX / 4;
    obj->posY += obj->speedY + target->speedY / 4;
}

void buried_fish_dig_in(struct Room *parent, struct FieldObj *obj)
{
    s16 box[8];
    struct Sprite *cell = obj->sprite;

    if (obj->ai.timer != 0)
    {
        if (cell->frame > 2)
        {
            obj->solidToBros = 0;
            obj->touchable = 0;
            obj->stoppedByBros = 0;
        }
        /* on the last tick of the frame */
        if (cell->frame > 3 && cell->frameTime - cell->animSpeed <= 0)
        {
            buried_fish_play_state(parent, obj, BURIED_FISH_UNDER);
            obj->ai.timer = 0;
        }
    }
    else
    {
        if (cell->frame != 0)
        {
            obj->solidToBros = 1;
            obj->touchable = 1;
            obj->stoppedByBros = 1;
        }
        if (cell->frame > 2 && cell->frameTime - cell->animSpeed <= 0)
        {
            obj->state = 0;
            enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
            if (point_in_box(box, obj, 0x7FFF, 0))
            {
                buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
            }
            else
            {
                buried_fish_set_state(parent, obj, BURIED_FISH_GO_HOME);
            }
        }
    }
}

void buried_fish_wander(struct Room *parent, struct FieldObj *obj)
{
    struct FieldObjWander *wander = &obj->ai.params.wander;
    u16 speed;

    if (obj->ai.waitTimer == 0)
    {
        if ((u8)buried_fish_bro_in_reach(parent, obj))
        {
            buried_fish_set_state(parent, obj, BURIED_FISH_CHASE);
            return;
        }
        obj->ai.waitTimer = 0x28;
    }
    else
    {
        (obj->ai.waitTimer)--;
    }
    if (!enemy_move_step_4(obj))
    {
        speed = RANDOM_OF(wander->length, 2);
        enemy_wander_straight(obj, speed, (s16)RANDOM_OF(wander->speed, 4));
    }
}

void buried_fish_chase(struct Room *parent, struct FieldObj *obj)
{
    s16 box[8];
    u8 heroSlot;
    struct FieldObjAi *ai;
    struct FieldObj *hero;
    u16 speed;

    ai = &obj->ai;
    if (find_active_entry(parent, &heroSlot) == 0)
    {
        enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, obj, 0x7FFF, 0) != 0)
        {
            buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
            return;
        }
        buried_fish_set_state(parent, obj, BURIED_FISH_GO_HOME);
        return;
    }
    else
    {
        enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        if (point_in_box(box, obj, 0x7FFF, 0) == 0)
        {
            buried_fish_set_state(parent, obj, BURIED_FISH_GO_HOME);
            return;
        }
    }
    if (parent->pairMove != PAIR_MOVE_UNDERGROUND &&
        ((const struct SandCheepSensor *)obj->ai.sensor)->strikes != 0 &&
        (u8)buried_fish_bro_in_reach(parent, obj) != 0)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_EMERGE);
        return;
    }
    hero = room_entry(parent, heroSlot);
    speed = *(((const struct SandCheepParams *)ai->rec)->chaseSpeed + ai->index);
    obj->heading = vector_heading(hero->posX - obj->posX, hero->posY - obj->posY);
    enemy_start_move(obj, hero->posX, hero->posY, speed, MOVE_ABSOLUTE);
    if (enemy_on_buried_luigi(parent, obj, obj->posX + obj->speedX, obj->posY + obj->speedY,
                              obj->posZ + obj->zOffset) != 0)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
    }
    else
    {
        enemy_move_step_5(obj);
    }
}

/* On top of buried Luigi it shakes for two seconds at least and until he is gone. */
void buried_fish_shake(struct Room *parent, struct FieldObj *obj)
{
    struct FieldObjAi *behavior;

    behavior = &obj->ai;
    if (++obj->moveTime > 3)
    {
        if (obj->ai.bit2)
        {
            obj->posX += 0x400;
        }
        else
        {
            obj->posX -= 0x400;
        }
        obj->speedX = obj->posX - obj->prev.posX;
        obj->moveTime = 0;
        if (behavior->timer <= 0xFFFE)
        {
            behavior->timer++;
        }
        behavior->bit2 = !behavior->bit2;
    }
    if (behavior->timer > 0x1D &&
        enemy_on_buried_luigi(parent, obj, obj->posX, obj->posY, obj->posZ + obj->zOffset) == 0)
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_HOP_OFF);
    }
}

/* Step length of a hop: the per-frame speed decrease that brings a jump started at `speed` back
   down after rising `height`, for the given gravity term. */
static inline s32 hop_step_len(s32 height, s32 speed, s32 gravity)
{
    s32 sum = height * 2 + speed;

    return DIV((sum >> 1) - gravity, sum);
}

void buried_fish_hop_off(struct Room *parent, struct FieldObj *obj)
{
    s32 q;
    s32 scale;
    s32 dzPart;

    if (obj->ai.timer == 0)
    {
        obj->moveDestZ = obj->posZ + 0xA00;
        obj->moveStartZ = obj->posZ + obj->zOffset;
        obj->ai.zSpan = obj->moveDestZ - obj->moveStartZ;
        obj->moveStepZ = 0x200;
        obj->moveSpeed = 0x200;
        q = hop_step_len(obj->ai.zSpan, 0x200, 0x40000);
        obj->gravity = -q;
        if (obj->gravity == 0)
        {
            obj->gravity = 1;
        }
        obj->ai.timer = 1;
        return;
    }
    if (obj->ai.timer != 1)
    {
        return;
    }
    scale = DIV(obj->moveDestZ - obj->moveStartZ, 4);
    if (scale != 0)
    {
        dzPart = SQRT(scale * scale);
        obj->zOffset += DIV(scale * obj->moveStepZ, dzPart);
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0 && obj->zOffset <= 0x400)
    {
        buried_fish_land(parent, obj);
    }
}

void buried_fish_set_handler(struct Room *parent, struct FieldObj *obj, u8 state)
{
    struct FieldObjWander *wander;
    u16 speed;
    s32 z_sum;
    s32 step;
    u32 roll;
    u32 *target_ptr;
    struct FieldObj *target;

    wander = &obj->ai.params.wander;
    if (state == BURIED_FISH_WANDER)
    {
        obj->stopsBuried = 1;
        obj->ai.waitTimer = 0x50;
        speed = RANDOM_OF(wander->speed, 4);
        enemy_wander_straight(obj, RANDOM_OF(wander->length, 2), speed);
        obj->ai.handler[0] = buried_fish_wander;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        obj->stopsBuried = 1;
        obj->ai.handler[0] = buried_fish_chase;
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        obj->ai.handler[0] = buried_fish_emerge;
    }
    else if (state == BURIED_FISH_LEAP)
    {
        speed = 0x580;
        enemy_start_move(obj, parent->front->posX, parent->front->posY, speed, (u8)0);
        target = parent->front;
        obj->speedX = target->posX + target->speedX * 6 - obj->posX;
        obj->speedY = target->posY + target->speedY * 6 - obj->posY;
        enemy_distance_xy(obj, target);
        obj->speedX = DIV(obj->speedX, 0x20);
        obj->speedY = DIV(obj->speedY, 0x20);
        obj->moveDestZ = obj->posZ + obj->zOffset + 0x2800;
        obj->moveStartZ = obj->posZ + obj->zOffset;
        obj->ai.zSpan = DIV(obj->moveDestZ - obj->moveStartZ, 1);
        obj->moveStepZ = speed;
        obj->moveSpeed = speed;
        z_sum = obj->ai.zSpan * 2 + speed;
        step = DIV((z_sum >> 1) - 0x1E4000, z_sum);
        obj->gravity = -step;
        if (obj->gravity == 0)
        {
            obj->gravity = 1;
        }
        obj->hasShadow = 1;
        buried_fish_play_state(parent, obj, BURIED_FISH_LEAP);
        roll = RANDOM(0x64);
        if (roll > 0x13)
        {
            obj->ai.handler[0] = buried_fish_leap;
        }
        else
        {
            obj->ai.handler[0] = buried_fish_leap_upright;
        }
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        obj->stopsBuried = 1;
        obj->ai.handler[0] = buried_fish_dig_in;
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        roll = RANDOM(4);
        speed = *(wander->speed + roll);
        enemy_start_move(obj, obj->ai.homeX, obj->ai.homeY, speed, (u8)0);
        obj->ai.handler[0] = buried_fish_go_home;
    }
    else if (state == BURIED_FISH_WAIT)
    {
        roll = RANDOM(4);
        obj->ai.waitTimer = *(wander->wait + roll);
        obj->ai.handler[0] = enemy_wait;
        obj->ai.nextHandler = buried_fish_wander;
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
        obj->ai.handler[0] = buried_fish_leap_upright;
    }
    else if (state == BURIED_FISH_SHAKE)
    {
        obj->stopsBuried = 0;
        obj->ai.handler[0] = buried_fish_shake;
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        obj->stopsBuried = 0;
        obj->ai.handler[0] = buried_fish_hop_off;
    }
}

void buried_fish_play_state(struct Room *parent, struct FieldObj *obj, u8 state)
{
    struct FieldObjAi *base58 = &obj->ai;

    if (state == BURIED_FISH_WANDER)
    {
        struct FieldObjWander *wander = &obj->ai.params.wander;
        s32 pick = RANDOM(4);

        obj->sprite->animSpeed = *(wander->animSpeed + pick);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = 4;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        struct FieldObj *target;

        obj->sprite->animSpeed = 0x30;
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = 4;
        target = parent->front;
        obj_set_dir_anim(obj, vector_dir4(target->posX - obj->posX, target->posY - obj->posY), 0);
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        obj->sprite->animSpeed = 0x31;
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 1;
        sprite_set_anim(obj->sprite, 3, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 1;
        if (obj->moveDestX >= obj->posX)
        {
            obj->sprite->oam.bits.flipX = 0;
        }
        else
        {
            obj->sprite->oam.bits.flipX = 1;
        }
        sprite_set_anim(obj->sprite, 4, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_LEAP)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 0;
        sprite_set_anim(obj->sprite, 5, 0, NULL, 0);
        if (obj->moveDestX >= obj->posX)
        {
            obj->sprite->oam.bits.flipX = 0;
        }
        else
        {
            obj->sprite->oam.bits.flipX = 1;
        }
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_5)
    {
    }
    else if (state == BURIED_FISH_FALL)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 0;
        sprite_set_anim(obj->sprite, 7, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 1;
        sprite_set_anim(obj->sprite, 8, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_UNDER)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 1;
        sprite_set_anim(obj->sprite, 9, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_GO_HOME)
    {
        obj->heading = vector_heading(obj->ai.homeX - obj->posX, obj->ai.homeY - obj->posY);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = 4;
        obj_set_dir_anim(obj, vector_dir4(base58->homeX - obj->posX, base58->homeY - obj->posY), 0);
    }
    else if (state == BURIED_FISH_WAIT)
    {
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = 1;
        sprite_set_anim(obj->sprite, speed_dir8(&obj->speedX, &obj->speedY), -1, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
    else if (state == BURIED_FISH_LEAP_UPRIGHT)
    {
    }
    else if (state == BURIED_FISH_SHAKE)
    {
    }
    else if (state == BURIED_FISH_HOP_OFF)
    {
        obj->sprite->animSpeed = 0x11;
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = 1;
        sprite_set_anim(obj->sprite, 5, 0, NULL, 0);
        sprite_step_anim(obj->sprite);
    }
}

void buried_fish_set_timers(struct Room *parent, struct FieldObj *obj, u8 state)
{
    if (state == BURIED_FISH_WANDER)
    {
        obj->ai.waitTimer = 0x50;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        obj->ai.waitTimer = 0x41;
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        obj->ai.timer = 1;
    }
    else if (state == BURIED_FISH_JUMP_UP)
    {
    }
    else if (state == BURIED_FISH_LEAP)
    {
        obj->ai.bit4 = 1;
    }
    else if (state == BURIED_FISH_5)
    {
    }
    else if (state == BURIED_FISH_FALL)
    {
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        obj->ai.timer = 1;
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
        obj->ai.timer = 0;
    }
}

void buried_fish_set_state(struct Room *parent, struct FieldObj *obj, u8 state)
{
    buried_fish_set_timers(parent, obj, state);
    buried_fish_set_handler(parent, obj, state);
    buried_fish_play_state(parent, obj, state);
}

u32 buried_fish_bro_in_reach(struct Room *owner, struct FieldObj *other)
{
    s16 box[8];
    u32 hit;

    enemy_load_box_mirrored(box, other, BOX_IN_SENSOR | BOX_S8,
                            OFFSET_OF(struct SandCheepSensor, strikeReach));
    hit = boxes_overlap(box, other, owner->front, 0x30, 0x30);
    if ((hit << 24) != 0)
    {
        hit = 1;
    }
    return hit;
}

void buried_fish_leap_upright(struct Room *parent, struct FieldObj *obj)
{
    s32 dir;
    s32 absDir;

    dir = DIV(obj->moveDestZ - obj->moveStartZ, 4);
    if (dir != 0)
    {
        absDir = SQRT(dir * dir);
        obj->zOffset += DIV(dir * obj->moveStepZ, absDir);
    }
    obj->moveStepZ -= obj->gravity;
    if (obj->moveStepZ < 0 && obj->zOffset <= 0)
    {
        obj->zOffset = 0;
        buried_fish_set_state(parent, obj, BURIED_FISH_SHAKE);
    }
}

void buried_fish_go_home(struct Room *parent, struct FieldObj *obj)
{
    if (!enemy_move_step_5(obj))
    {
        buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
    }
}

void buried_fish_start(struct Room *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(obj);
    obj->allowsActions = 0;
    obj->ai.homeX = obj->posX;
    obj->ai.homeY = obj->posY;
    obj->ai.homeZ = obj->posZ;
    obj->ai.homeZOffset = obj->zOffset;
    buried_fish_set_state(parent, obj, BURIED_FISH_WANDER);
    obj->ai.state = enemy_run;
    obj->ai.index = RANDOM(4);
}

void hidden_blooper_hide(struct Room *parent, struct FieldObj *obj, EnemyFn *handlers)
{
    const struct DiveParams *rec = obj->ai.rec;

    obj->ai.waitTimer = *(rec->leaveWait + obj->ai.index);
    obj_set_visible(obj, 0);
    obj->activeOffscreen = 0;
    handlers[0] = enemy_wait;
    handlers[3] = handlers[1];
}

void hidden_blooper_start_leave(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    const struct DiveParams *rec;

    rec = obj->ai.rec;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = obj->ai.homeZ + obj->ai.homeZOffset;
    obj->moveStepZ = *(rec->leaveSpeed + obj->ai.index);
    obj->ai.timer = 1;
    slot[0] = hidden_blooper_leave;
}

void hidden_blooper_drop_on_way_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    const struct DiveParams *rec;

    rec = obj->ai.rec;
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = obj->posZ + obj->zOffset - 0x3000;
    obj->moveStepZ = *(rec->leaveSpeed + obj->ai.index);
    obj->state = 4;
    slot[0] = hidden_blooper_drop;
    slot[1] = hidden_blooper_start_home;
}

void hidden_blooper_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = 0;
    }
    obj->zOffset -= obj->moveStepZ;
    if (!(obj->tileContact & 1) && !(obj->tileContact & 2) && obj->posZ + obj->zOffset > obj->moveDestZ)
    {
        return;
    }
    slot[0] = slot[1];
}

void hidden_blooper_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    if (obj->sprite->frame == 2)
    {
        obj->state = 5;
    }
    if (!enemy_move_step_xyz(obj))
    {
        slot[0] = hidden_blooper_start_drop;
    }
}

void hidden_blooper_first_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut)
{
    obj->activeOffscreen = 1;
    stateOut[0] = hidden_blooper_start_chase;
    hidden_blooper_start_chase(parent, obj, stateOut);
}

void hidden_blooper_reset(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    obj->state = 0;
    obj_set_visible(obj, 0);
    obj_place(obj, obj->ai.homeX, obj->ai.homeY, obj->ai.homeZ + obj->ai.homeZOffset, 0, 0);
    slot[0] = hidden_blooper_wait;
}

void hidden_blooper_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 0;
    obj->ai.homeX = obj->posX;
    obj->ai.homeY = obj->posY;
    obj->ai.homeZ = obj->posZ;
    obj->ai.homeZOffset = obj->zOffset;
    obj->ai.state = enemy_run;
    obj->ai.handler[0] = hidden_blooper_reset;
    obj->ai.handler[1] = NULL;
}

void drifter_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->state = 5;
    }
    enemy_move_step_6(obj);
    if ((enemy_move_step_z_2(obj) << 24) == 0)
    {
        obj->ai.movesInZ = 0;
        *handlerSlot = drifter_start_drop;
    }
}

void drifter_sink(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    s32 unused[4];

    if (obj->sprite->flags.bits.animDone)
        obj->state = 0;
    obj->zOffset -= obj->moveStepZ;
    if ((obj->tileContact & 1) || (obj->tileContact & 2))
    {
        if (drifter_bro_in_reach(parent, obj))
            *handlerSlot = drifter_start_chase;
        else
            *handlerSlot = drifter_start_wander;
    }
    else if (obj->posZ + obj->zOffset <= obj->moveDestZ)
        *handlerSlot = drifter_start_sink_on;
}

void drifter_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    if (obj->sprite->frame == 2 && obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        obj->state = 5;
    }
    enemy_move_step_4(obj);
    if ((enemy_move_step_z_2(obj) << 24) == 0)
    {
        *handlerSlot = drifter_start_sink;
    }
}

void drifter_start_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    enemy_wander_straight(obj, 0x40, 0x200);
    enemy_start_timed_move_z(obj, 0x6C00, 0, 1);
    obj->state = 4;
    obj->ai.ready = 0;
    obj->ai.busy = 1;
    *handlerSlot = drifter_wander;
}

void drifter_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    enemy_load_wander(obj, 0);
    enemy_load_area_tiles(obj, 0);
    obj->sprite->frame = 0;
    obj->sprite->animSpeed = 0x20;
    obj->ai.state = drifter_run;
    obj->ai.handler[0] = drifter_start_wander;
}

void drifter_chase_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->state = 5;
    }
    enemy_move_step_6(obj);
    if ((enemy_move_step_z_2(obj) << 24) == 0)
    {
        obj->ai.movesInZ = 0;
        *handlerSlot = drifter_start_drop_unused;
    }
}

void drifter_drop_low_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    struct
    {
        s16 box[8];
        u8 idx;
    } local;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = 0;
    }
    obj->zOffset -= obj->moveStepZ;
    if ((obj->tileContact & 1) || (obj->tileContact & 2))
    {
        if (obj->ai.broInReach && (obj->ai.chasesBro && find_active_entry(parent, &local.idx)))
        {
            *handlerSlot = drifter_start_chase_unused;
        }
        else
        {
            *handlerSlot = drifter_start_wander_unused;
        }
    }
    else if (obj->posZ + obj->zOffset <= obj->moveDestZ)
    {
        *handlerSlot = drifter_start_sink_on_unused;
    }
}

void drifter_wander_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    if (obj->sprite->frame == 2)
    {
        obj->state = 5;
    }
    enemy_move_step_4(obj);
    if ((enemy_move_step_z_2(obj) << 24) == 0)
    {
        *handlerSlot = drifter_start_sink_unused;
    }
}

void drifter_start_wander_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot)
{
    enemy_wander_straight(obj, 0x40, 0x200);
    enemy_start_timed_move_z(obj, 0x6C00, 0, 1);
    obj->state = 4;
    obj->ai.ready = 0;
    obj->ai.busy = 1;
    *handlerSlot = drifter_wander_unused;
}

void blooper_start(struct FieldObj *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(obj);
    obj->ai.timer = 0;
    obj->ai.state = enemy_run;
    obj->ai.handler[0] = blooper_start_rise;
}

void hidden_blooper_wait(struct Room *owner, struct FieldObj *ent, EnemyFn *out)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *partner;
    s32 z;

    if (find_active_entry(owner, &idx))
    {
        partner = room_entry(owner, idx);
        enemy_load_box(box, ent, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        z = DIV(ent->posZ + ent->zOffset, 0x100);
        if (point_in_box(box, partner, (z * 0x10000 + 0x200000) >> 16, (z * 0x10000 - 0x200000) >> 16))
        {
            *out = hidden_blooper_appear;
        }
    }
}

void drifter_start_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut)
{
    obj->moveStartZ = obj->posZ + obj->zOffset;
    obj->moveDestZ = parent->front->posZ + parent->front->zOffset;
    obj->moveStepZ = 0x300;
    DRIFTER_START_MOVE(obj);
    *stateOut = drifter_drop;
}

void drifter_start_sink_on(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState)
{
    obj->ai.ready = 0;
    obj->ai.busy = 1;
    *nextState = drifter_sink_on;
}

void drifter_start_drop_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState)
{
    ent->moveStartZ = ent->posZ + ent->zOffset;
    ent->moveDestZ = parent->front->posZ + parent->front->zOffset;
    ent->moveStepZ = 0x300;
    DRIFTER_START_MOVE(ent);
    *nextState = drifter_drop_unused;
}

void drifter_start_sink_on_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState)
{
    ent->ai.ready = 0;
    ent->ai.busy = 1;
    *nextState = drifter_sink_unused;
}

/* Drops until it reaches its height or a tile; then it goes for a bro in reach, if its kind does so, or on its way. */
#define DRIFTER_DROP(obj, slot, chase, wander)                         \
    {                                                                  \
        if ((obj)->sprite->flags.bits.animDone)                        \
        {                                                              \
            (obj)->state = 0;                                          \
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
                *slot = chase;                                         \
            }                                                          \
            else                                                       \
            {                                                          \
                *slot = wander;                                        \
            }                                                          \
        }                                                              \
        else                                                           \
        {                                                              \
            *slot = wander;                                            \
        }                                                              \
    }

void drifter_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    DRIFTER_DROP(obj, slot, drifter_start_chase, drifter_start_wander);
}

void drifter_sink_on(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler)
{
    u8 heroIdx;
    struct FieldObj *hero;

    obj->zOffset = obj->zOffset - obj->moveStepZ;
    if ((obj->tileContact & 1) || (obj->tileContact & 2))
    {
        if (drifter_bro_in_reach(owner, obj))
        {
            *nextHandler = drifter_start_chase;
        }
        else
        {
            *nextHandler = drifter_start_wander;
        }
        return;
    }
    if (!find_active_entry(owner, &heroIdx))
    {
        obj->ai.broInReach = 0;
        return;
    }
    hero = room_entry(owner, heroIdx);
    if (obj->posZ + obj->zOffset > hero->posZ + hero->zOffset + 0x2D00)
    {
        return;
    }
    if (drifter_bro_in_reach(owner, obj))
    {
        *nextHandler = drifter_start_chase;
    }
    else
    {
        *nextHandler = drifter_start_wander;
    }
}

void drifter_drop_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *stateOut)
{
    DRIFTER_DROP(ent, stateOut, drifter_start_chase_unused, drifter_start_wander_unused);
}

void ice_snifit_shot_init(struct FieldObj *ent)
{
    struct FieldObj *linked;

    linked = ent->u.enemy.body;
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
#define ICE_SNIFIT_SHOW_WALK(obj, wander)                                \
    {                                                                    \
        u8 frame;                                                        \
                                                                         \
        (obj)->sprite->animSpeed = RANDOM_OF((wander)->animSpeed, 4);    \
        frame = gFrameAttrTable[((obj)->dirMode << 4) + (obj)->dir + 8]; \
        obj_set_dir_anim(obj, frame, 0);                                 \
        (obj)->state = 3;                                                \
        (obj)->heading = speed_heading(&(obj)->speedX, &(obj)->speedY);  \
    }

void ice_snifit_start_stroll(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjWander *wander;
    s16 distance;
    s16 speed;

    wander = &obj->ai.params.wander;
    distance = RANDOM_OF(wander->length, 2);
    speed = RANDOM_OF(wander->speed, 4);
    enemy_wander_straight(obj, distance, speed);
    ICE_SNIFIT_SHOW_WALK(obj, wander);
    *slot = ice_snifit_stroll;
}

void ice_snifit_stroll(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *target;
    void **recPtr = &obj->ai.rec;
    const struct IceSnifitParams *rec;

    if (find_active_entry(owner, &idx))
    {
        target = room_entry(owner, idx);
        rec = *recPtr;
        enemy_edges_to_pixels(box, &rec->sight.x0);
        if ((u8)boxes_overlap_oriented(box, obj, target, box[4], box[5]))
        {
            *slot = ice_snifit_face_bro;
            return;
        }
    }
    if (enemy_move_step_4(obj))
    {
        return;
    }
    if (enemy_bros_in_home(owner, obj, 0) != -1)
    {
        *slot = ice_snifit_start_chase;
    }
    else
    {
        *slot = ice_snifit_start_stroll;
    }
}

/* Along one axis only: the one on which the bro is farther away, or after a wall either. */
void ice_snifit_start_chase(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *motion;
    struct FieldObjWander *wander;
    u8 entryIdx;
    struct FieldObj *target;
    s32 aimX;
    s32 aimY;
    s32 absDx;
    s32 absDy;
    u32 seed;

    motion = &obj->ai;
    wander = &obj->ai.params.wander;
    entryIdx = find_active_entry(owner, &entryIdx) ? entryIdx : owner->playerSteers;
    target = room_entry(owner, entryIdx);
    if (motion->bit2 || motion->bit3)
    {
        seed = mt19937_next();
        if (rand_below(10000, seed) & 1)
        {
            aimX = obj->posX;
            aimY = target->posY;
        }
        else
        {
            aimX = target->posX;
            aimY = obj->posY;
        }
        aimX -= obj->posX;
        aimY -= obj->posY;
    }
    else
    {
        absDx = target->posX - obj->posX;
        if (absDx < 0)
        {
            absDx = -absDx;
        }
        absDy = target->posY - obj->posY;
        if (absDy < 0)
        {
            absDy = -absDy;
        }
        if (absDx >= absDy)
        {
            aimX = target->posX;
            aimY = obj->posY;
        }
        else
        {
            aimX = obj->posX;
            aimY = target->posY;
        }
        aimX = DIV(aimX - obj->posX, 2);
        aimY = DIV(aimY - obj->posY, 2);
    }
    motion->bit2 = 0;
    motion->bit3 = 0;
    enemy_start_move(obj, aimX, aimY, RANDOM_OF(((const struct IceSnifitParams *)motion->rec)->walkSpeed, 2),
                     MOVE_RELATIVE);
    ICE_SNIFIT_SHOW_WALK(obj, wander);
    *slot = ice_snifit_chase;
}

void ice_snifit_chase(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    s16 box[8];
    u8 idx;
    struct FieldObj *target;
    struct FieldObjAi *base;
    const struct IceSnifitParams *rec;

    base = &obj->ai;
    if (find_active_entry(owner, &idx))
    {
        target = room_entry(owner, idx);
        rec = obj->ai.rec;
        enemy_edges_to_pixels(box, &rec->sight.x0);
        if ((u8)boxes_overlap_oriented(box, obj, target, box[4], box[5]))
        {
            obj->allowsActions = 0;
            *slot = ice_snifit_face_bro;
            return;
        }
    }
    if (obj->prev.tileSides & OBJ_SIDES_X)
    {
        base->bit2 = 1;
    }
    if (obj->prev.tileSides & OBJ_SIDES_Y)
    {
        base->bit3 = 1;
    }
    if (base->bit2 || base->bit3)
    {
        *slot = ice_snifit_start_stroll;
        return;
    }
    if (enemy_move_step_5(obj))
    {
        return;
    }
    if (enemy_bros_in_home(owner, obj, 0) != -1)
    {
        *slot = ice_snifit_start_chase;
    }
    else
    {
        *slot = ice_snifit_start_stroll;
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

void ice_snifit_face_bro(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler)
{
    struct FieldObj *target;
    struct FieldObjAi *beh;
    u8 targetIdx;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    s32 dir;
    u32 cell;

    beh = &obj->ai;
    targetIdx = find_active_entry(owner, &targetIdx) ? targetIdx : owner->playerSteers;
    target = room_entry(owner, targetIdx);
    obj_set_anim_speed(obj, 0x28);
    dx = target->posX - obj->posX;
    dy = target->posY - obj->posY;
    TURN_TO_SIDE(obj, absDx, absDy, dir);
    cell = DIV(obj->dir, 2);
    obj_set_dir_anim(obj, cell + 4, 0);
    obj->state = 1;
    obj->heading = vector_heading(target->posX - obj->posX, target->posY - obj->posY);
    beh->waitTimer = 6;
    beh->timer = 4;
    *nextHandler = ice_snifit_aim;
}

/* ai.timer is the step: 4 turns to the bro, 8 waits, 12 throws. The longer wait means that the shot goes up. */
void ice_snifit_aim(struct Room *leader, struct FieldObj *obj, EnemyFn *nextAi)
{
    struct FieldObj *target;
    struct FieldObjAi *ai;
    u8 targetIdx;
    s32 dx;
    s32 dy;
    s32 adx;
    s32 ady;
    s32 facing;
    const struct IceSnifitParams *rec;
    u32 roll;
    s8 wait;

    ai = &obj->ai;
    targetIdx = find_active_entry(leader, &targetIdx) ? targetIdx : leader->playerSteers;
    target = room_entry(leader, targetIdx);
    if (ai->timer != 0xC)
    {
        dx = target->posX - obj->posX;
        dy = target->posY - obj->posY;
        TURN_TO_SIDE(obj, adx, ady, facing);
        obj->prev.dir = obj->dir;
    }
    if (ai->timer == 4 && obj->sprite->frame == 1 && obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        roll = RANDOM(100);
        rec = ai->rec;
        if (roll < rec->longThrowChance)
        {
            wait = rec->longThrowWait;
            ai->waitTimer = wait;
            ai->index = wait;
        }
        else
        {
            wait = rec->throwWait;
            ai->waitTimer = wait;
            ai->index = wait;
        }
        obj_set_dir_anim(obj, DIV(obj->dir, 2) + 8, 0);
        obj->sprite->animSpeed = RANDOM_OF(((const struct IceSnifitParams *)ai->rec)->throwAnimSpeed, 2);
        ai->timer = 8;
    }
    else if (obj->sprite->flags.bits.animDone && ai->timer == 8)
    {
        if (--ai->waitTimer == 0)
        {
            if (ai->index == ((const struct IceSnifitParams *)ai->rec)->longThrowWait)
            {
                obj->sprite->anim = 0xC;
                sprite_set_anim(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                ai->timer = 0xC;
            }
            else
            {
                obj_set_dir_anim(obj, DIV(obj->dir, 2) + 0xC, 0);
                ai->timer = 0xC;
            }
        }
    }
    else if (obj->sprite->anim != 0xC && ai->timer == 0xC && obj->sprite->frame == 1 &&
             obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        *nextAi = ice_snifit_throw_ahead;
    }
    else if (obj->sprite->anim == 0xC && ai->timer == 0xC && obj->sprite->frame == 2 &&
             obj->sprite->frameTime <= obj->sprite->animSpeed)
    {
        *nextAi = ice_snifit_throw_up;
    }
}

void ice_snifit_throw_ahead(struct Room *unused, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *child;
    u8 dir;
    u16 speed;
    s32 pick;
    s32 x;
    s32 y;
    s32 z;
    s32 pad[4];
    const struct IceSnifitParams *params;

    child = obj->u.enemy.body;
    dir = gFrameAttrTable[(obj->dirMode << 4) + obj->dir + 8];
    pick = RANDOM(2);
    params = obj->ai.rec;
    speed = *(params->throwSpeed + pick);
    obj->allowsActions = 0;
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
    x = obj->posX;
    y = obj->posY;
    switch (dir)
    {
    case 0:
        y = y - 0x100;
        break;
    case 1:
        x = x + 0x1500;
        break;
    case 2:
        y = y + 0x800;
        break;
    case 3:
        x = x - 0x1500;
        break;
    }
    z = obj->posZ + 0x600;
    z += obj->zOffset;
    obj_place(child, x, y, z, 1, 0);
    child->tileBoxWidth = 0x800;
    child->boxWidth = 0x800;
    child->tileBoxHeight = 0x800;
    child->boxHeight = 0x800;
    child->tileBoxDepth = 0x800;
    child->boxDepth = 0x800;
    sprite_set_anim(child->sprite, 0xD, -1, NULL, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    *slot = ice_snifit_shot_slide;
}

void ice_snifit_shot_slide(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *shot;
    u8 hit;

    shot = obj->u.enemy.body;
    DIV(obj->spriteWidth, 2); /* result unused */
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = 0;
    }
    shot->posX += shot->speedX;
    shot->posY += shot->speedY;
    if (!shot->disabled)
    {
        hit = OBJ_CALL(shot, stopAtTiles);
        if (!hit && !(shot->tileContact & 1) && !(shot->tileContact & 2) && shot->active && shot->visible)
        {
            return;
        }
    }
    obj->allowsActions = 1;
    obj_set_active(shot, 0);
    obj_set_visible(shot, 0);
    *slot = slot[1];
}

void ice_snifit_throw_up(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *shot;
    struct FieldObjAi *body;
    s32 roll;
    s32 offsetX;
    s32 x;
    s32 y;
    s32 z;
    const struct IceSnifitParams *params;

    body = &obj->ai;
    shot = obj->u.enemy.body;
    obj->allowsActions = 0;
    obj_set_active(shot, 1);
    obj_set_visible(shot, 1);
    if (obj->sprite->oam.bits.flipX)
    {
        offsetX = -0x300;
        x = obj->posX + offsetX;
    }
    else
    {
        offsetX = 0x300;
        x = obj->posX + offsetX;
    }
    y = obj->posY;
    z = obj->posZ + 0x1900;
    z += obj->zOffset;
    obj_place(shot, x, y, z, 1, 0);
    shot->tileBoxWidth = 0x1000;
    shot->boxWidth = 0x1000;
    shot->tileBoxHeight = 0xA00;
    shot->boxHeight = 0xA00;
    shot->tileBoxDepth = 0x800;
    shot->boxDepth = 0x800;
    roll = RANDOM(2);
    params = body->rec;
    shot->moveStepZ = *(params->riseSpeed + roll);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_set_anim(shot->sprite, 0xE, -1, NULL, 0);
    obj->activeOffscreen = 1;
    *slot = ice_snifit_shot_rise;
}

void ice_snifit_shot_rise(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *shot;
    struct FieldObj *heroA;
    struct FieldObj *heroB;
    struct FieldObj *higher;
    struct Sprite *cell;
    struct FieldObjAi *body;
    const struct IceSnifitParams *params;
    s32 heroAZ;
    s32 heroBZ;
    s32 timer;
    s32 roll;

    body = &obj->ai;
    shot = obj->u.enemy.body;
    heroA = parent->front;
    heroAZ = heroA->posZ + heroA->zOffset;
    heroB = parent->back;
    heroBZ = heroB->posZ + heroB->zOffset;
    higher = heroB;
    if (heroAZ >= heroBZ)
    {
        higher = heroA;
    }
    shot->zOffset = shot->zOffset + shot->moveStepZ;
    cell = obj->sprite;
    if (cell->frame > 4)
    {
        timer = cell->frameTime - cell->animSpeed;
        if (timer <= 0)
        {
            cell->frame = 6;
            obj->state = 0;
        }
    }
    if (shot->disabled || HIT_TILE(shot) || !shot->active || !shot->visible ||
        shot->posZ + shot->zOffset >= higher->posZ + higher->zOffset + 0xF000 || (s16)shot->prevSpriteY < 0 ||
        (s16)shot->prevSpriteY > 0x9F)
    {
        obj_set_visible(shot, 0);
        roll = RANDOM(2);
        params = body->rec;
        timer = *(params->riseWait + roll);
        body->waitTimer = timer;
        obj->state = 0;
        *slot = enemy_wait;
        slot[3] = ice_snifit_shot_aim;
    }
}

/* It comes down where the bro will be in 24 frames, or behind them when there is no floor. */
void ice_snifit_shot_aim(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *shot;
    struct FieldObj *target;
    u8 idx;
    s32 floorZ;
    s32 lowZ;
    s32 highZ;
    struct FieldObjAi *body;
    const struct IceSnifitParams *params;
    s32 tileX;
    s32 tileY;
    s32 dz;
    s32 roll;
    s32 roll2;

    body = &obj->ai;
    shot = obj->u.enemy.body;
    if (find_active_entry(parent, &idx))
    {
        target = room_entry(parent, idx);
        tileX = (target->posX + target->speedX * 24) / 0x1000;
        tileY = (target->posY + target->speedY * 24) / 0x1000;
        obj_tile_heights(obj, tileX, tileY, &floorZ, &lowZ, &highZ);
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
        shot->posX = obj->posX + 0x2000;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        dz = obj->zOffset + 0xF000;
    }
    shot->zOffset = dz;
    obj_set_visible(shot, 1);
    roll = RANDOM(2);
    shot->gravity = *(((const struct IceSnifitParams *)body->rec)->fallGravity + roll);
    roll2 = RANDOM(2);
    params = body->rec;
    shot->moveStepZ = *(params->fallSpeed + roll2);
    *slot = ice_snifit_shot_drop;
}

void ice_snifit_shot_drop(struct Room *unused, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObj *shot;

    shot = obj->u.enemy.body;
    if (shot->active)
    {
        shot->zOffset = shot->zOffset - shot->gravity;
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
        obj->allowsActions = 1;
        shot->posX = obj->posX;
        shot->posY = obj->posY;
        shot->posZ = obj->posZ;
        shot->zOffset = obj->zOffset;
        shot->blinkMode = 0;
        obj->moveStepZ = 0;
        obj->activeOffscreen = 0;
        obj_set_visible(shot, 0);
        *slot = slot[2];
    }
}

struct Room;
struct FieldObj;

void glurp_start(void *parent, struct FieldObj *obj)
{
    obj->u.enemy.startsWithBody = 0;
    glurp_load_params(obj);
    sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
    obj_tween_scale_x(obj, TWEEN_TIMED, 0, 0x10, 1);
    obj_tween_scale_y(obj, TWEEN_TIMED, 0, 0x10, 1);
    obj_step_tweens(obj);
    obj_stop_scale_x_tween(obj);
    obj_stop_scale_y_tween(obj);
    obj_set_visible(obj, 0);
    obj->touchable = 0;
    obj->stoppedByBros = 0;
    obj->solidToBros = 0;
    obj->allowsActions = 0;
    obj->ai.state = enemy_run;
    obj->ai.handler[0] = glurp_lurk;
}

void glurp_lurk(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    s16 box[8];
    u8 activeIdx;
    struct FieldObj *partner;

    if (find_active_entry(owner, &activeIdx) != 0)
    {
        partner = room_entry(owner, activeIdx);
        enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GlurpSensor, zone));
        if (point_in_box(box, partner, 0x7FFF, 0) != 0)
        {
            s8 speed;

            obj_set_visible(obj, 1);
            speed = RANDOM_OF(((const struct GlurpParams *)obj->ai.rec)->growSpeed, 4);
            obj_tween_scale_x(obj, TWEEN_TIMED, 0, 0x100, speed);
            obj_tween_scale_y(obj, TWEEN_TIMED, 0, 0x100, speed);
            obj_step_tweens(obj);
            *slot = glurp_grow;
        }
    }
}

void glurp_grow(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai;
    u8 moving;

    moving = obj_scale_x_tween_running(obj);
    if (moving == 0)
    {
        obj_stop_scale_x_tween(obj);
        obj->ai.bit2 = 1;
    }
    moving = obj_scale_y_tween_running(obj);
    ai = &obj->ai;
    if (moving == 0)
    {
        obj_stop_scale_y_tween(obj);
        ai->bit3 = 1;
    }
    if (ai->bit2 & ai->bit3)
    {
        obj->solidToBros = 1;
        obj->stoppedByBros = 1;
        obj->touchable = 1;
        obj->allowsActions = 1;
        ai->bit3 = 0;
        ai->bit2 = 0;
        obj->boxWidth = 0xE00;
        obj->boxHeight = 0x100;
        obj->boxDepth = 0x800;
        *slot = glurp_start_crawl;
    }
}

/* Straight at the bro or, by chance, along one axis only. */
void glurp_start_crawl(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai = &obj->ai;
    struct FieldObjSeek *seek = &obj->ai.params.seek;
    struct FieldObj *target;
    s16 box[8];
    u8 chance;
    u32 seed;
    s32 dx;
    s32 dy;

    if (!owner->entries[0]->active || !owner->entries[1]->active)
    {
        obj_set_box_size(obj, 0, 0xE, 2, 8);
        *slot = glurp_start_wander;
        return;
    }
    switch (enemy_bros_in_home(owner, obj, 0))
    {
    case -1:
        target = owner->front;
        enemy_load_box(box, obj, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct GlurpSensor, reach));
        box[0] = -box[0];
        box[3] = -box[3];
        if ((u8)boxes_overlap(box, obj, target, 0x7FFF, 0) == 0)
            return;
        break;
    case 0:
    case 2:
        target = owner->entries[0];
        break;
    case 1:
        target = owner->entries[1];
        break;
    }
    chance = RANDOM_OF(((const struct GlurpParams *)obj->ai.rec)->straightChance, 2);
    seed = mt19937_next();
    if ((u32)rand_below(1001, seed) <= chance * 10)
    {
        enemy_start_move(obj, target->posX, target->posY, RANDOM_OF(seek->speed, 4), (u8)0);
    }
    else
    {
        dx = obj->posX - target->posX;
        if (dx < 0)
            dx = -dx;
        dy = obj->posY - target->posY;
        if (dy < 0)
            dy = -dy;
        if (dx >= dy)
            enemy_start_move(obj, target->posX, obj->posY, RANDOM_OF(seek->speed, 4), (u8)0);
        else
            enemy_start_move(obj, obj->posX, target->posY, RANDOM_OF(seek->speed, 4), (u8)0);
    }
    ai->homeX = obj->posX;
    ai->homeY = obj->posY;
    glurp_play_crawl(obj, 1);
    *slot = glurp_crawl;
}

void glurp_crawl(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    s32 unused[4];
    struct FieldObjAi *ai;
    struct FieldObjSeek *seek;
    u16 savedSizeX;
    u16 savedSizeY;
    u16 savedSizeZ;
    s32 speed;
    u32 roll;

    ai = &obj->ai;
    seek = &obj->ai.params.seek;
    savedSizeX = obj->boxWidth;
    savedSizeY = obj->boxHeight;
    savedSizeZ = obj->boxDepth;
    obj->boxWidth = 0x800;
    obj->boxHeight = 0x400;
    obj->boxDepth = 0x600;
    if ((objs_overlap_x_1(obj, owner->front) != 0 && objs_overlap_y_1(obj, owner->front) != 0) ||
        (objs_overlap_x_1(obj, owner->back) != 0 && objs_overlap_y_1(obj, owner->back) != 0))
    {
        obj->boxWidth = savedSizeX;
        obj->boxHeight = savedSizeY;
        obj->boxDepth = savedSizeZ;
        *slot = glurp_start_bite;
    }
    else
    {
        obj->boxWidth = savedSizeX;
        obj->boxHeight = savedSizeY;
        obj->boxDepth = savedSizeZ;
        if (enemy_move_step_5(obj) == 0)
        {
            if ((u8)glurp_is_in_home(obj) == 0)
            {
                roll = RANDOM(4);
                speed = *(seek->homeSpeed + roll);
                enemy_start_move(obj, ai->homeX, ai->homeY, speed, (u8)0);
                glurp_play_crawl(obj, 2);
                *slot = glurp_go_home;
            }
            else
            {
                glurp_play_crawl(obj, 0);
                *slot = glurp_start_crawl;
            }
        }
    }
}

void glurp_start_bite(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler)
{
    struct FieldObjSeek *seek;
    u8 targetIdx;
    struct FieldObj *target;
    u32 cell;
    u32 roll;

    glurp_face_movement(owner, obj);
    seek = &obj->ai.params.seek;
    targetIdx = find_active_entry(owner, &targetIdx) ? targetIdx : owner->playerSteers;
    target = room_entry(owner, targetIdx);
    obj->dir = vector_dir8(target->posX - obj->posX, target->posY - obj->posY);
    cell = UDIV(obj->dir, 2);
    obj_set_dir_anim(obj, cell, 0);
    obj->state = 1;
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    roll = RANDOM(4);
    obj->sprite->animSpeed = *(seek->strikeAnimSpeed + roll);
    obj->heading = vector_heading(target->posX - obj->posX, target->posY - obj->posY);
    *nextHandler = glurp_bite;
}

void glurp_bite(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler)
{
    u8 spriteState;

    spriteState = obj->sprite->frame;
    if (spriteState > 1)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0xC00;
        obj->boxDepth = 0x800;
    }
    else if (spriteState != 0)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x800;
        obj->boxDepth = 0x800;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = 0;
        *nextHandler = glurp_bite_end;
    }
}

void glurp_bite_back_down(struct Room *parent, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjSeek *seek;
    struct FieldObjAi *ai;
    s32 timer;
    s32 step;
    s32 speed;
    u32 roll;

    ai = &obj->ai;
    seek = &obj->ai.params.seek;
    if (obj->sprite->frame == 0)
    {
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x600;
        obj->boxDepth = 0x800;
    }
    else
    {
        if (obj->sprite->frame > 1)
            return;
        obj->boxWidth = 0xC00;
        obj->boxHeight = 0x800;
        obj->boxDepth = 0x800;
    }
    if (obj->sprite->frame > 1)
        return;
    timer = obj->sprite->frameTime;
    step = obj->sprite->animSpeed;
    if (step < 0)
        step = -step;
    if (timer > step)
        return;
    obj->state = 0;
    sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
    obj->boxWidth = 0xE00;
    obj->boxHeight = 0x100;
    obj->boxDepth = 0x800;
    if ((u8)glurp_is_in_home(obj) == 0)
    {
        roll = RANDOM(4);
        speed = *(seek->homeSpeed + roll);
        enemy_start_move(obj, ai->homeX, ai->homeY, speed, (u8)0);
        *slot = glurp_go_home;
    }
    else
        *slot = glurp_start_crawl;
}

void glurp_load_params(struct FieldObj *obj)
{
    struct FieldObjSeek *seek = &obj->ai.params.seek;
    u16 *rec = obj->ai.rec;
    s8 *bytes;

    CpuCopy16(rec, seek->speed, 8);
    rec += 4;
    CpuCopy16(rec, seek->homeSpeed, 8);
    rec += 4;
    bytes = (s8 *)rec;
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

void glurp_face_movement(struct Room *owner, struct FieldObj *obj)
{
    struct FieldObjSeek *seek;
    u8 targetIdx;
    struct FieldObj *target;
    u32 cell;
    u32 roll;

    seek = &obj->ai.params.seek;
    targetIdx = find_active_entry(owner, &targetIdx) ? targetIdx : owner->playerSteers;
    target = room_entry(owner, targetIdx);
    obj->state = 1;
    obj->dir = speed_dir8(&obj->speedX, &obj->speedY);
    cell = UDIV(obj->dir, 2);
    obj_set_dir_anim(obj, cell, 0);
    roll = RANDOM(4);
    obj->sprite->animSpeed = *(seek->strikeAnimSpeed + roll);
    obj->heading = vector_heading(target->posX - obj->posX, target->posY - obj->posY);
}

void glurp_play_bite_backwards(struct Room *parent, struct FieldObj *obj)
{
    struct Sprite **sprp;
    u32 zero;

    sprp = &obj->sprite;
    zero = 0;
    sprite_set_anim(*sprp, (*sprp)->anim, 5, NULL, zero);
    obj->state = 1;
    (*sprp)->flags.bits.mode = ANIM_HOLD_LAST;
    (*sprp)->animSpeed = -(*sprp)->animSpeed;
}

void glurp_play_crawl(struct FieldObj *obj, u8 mode)
{
    struct FieldObjSeek *seek;
    u32 roll;

    seek = &obj->ai.params.seek;
    sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
    sprite_step_anim(obj->sprite);
    obj->state = 4;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    switch (mode)
    {
    case 0:
        roll = RANDOM(4);
        obj->sprite->animSpeed = *(seek->waitAnimSpeed + roll);
        break;
    case 1:
        roll = RANDOM(2);
        obj->sprite->animSpeed = *(seek->moveAnimSpeed + roll);
        break;
    case 2:
        sprite_set_anim(obj->sprite, 9, -1, NULL, 0);
        sprite_step_anim(obj->sprite);
        roll = RANDOM(2);
        obj->sprite->animSpeed = *(seek->homeAnimSpeed + roll);
        break;
    }
}

void glurp_start_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState)
{
    if ((RANDOM(100) & 1) != 0)
        enemy_wander_straight(obj, 0x10, 0x100);
    else
        enemy_wander_diagonal(obj, 0x10, 0x100);
    obj->state = 1;
    *nextState = glurp_wander;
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

void glurp_bite_end(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler)
{
    glurp_play_bite_backwards(parent, obj);
    *nextHandler = glurp_bite_back_down;
}

void glurp_go_home(struct Room *parent, struct FieldObj *obj, EnemyFn *next_handler)
{
    if (enemy_move_step_5(obj) == 0)
        *next_handler = glurp_start_crawl;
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
        (obj)->ai.handler[0] = start;          \
        (obj)->ai.handler[1] = start;          \
        (obj)->ai.prep = start;                \
    }

void ice_snifit_start_standing(void *parent, struct FieldObj *obj)
{
    ICE_SNIFIT_INIT(obj, ice_snifit_face_bro);
}

void ice_snifit_start(void *parent, struct FieldObj *obj)
{
    ICE_SNIFIT_INIT(obj, ice_snifit_start_stroll);
}

void glurp_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler)
{
    if (parent->entries[0]->active && parent->entries[1]->active)
        *nextHandler = glurp_start_crawl;
    else if (enemy_move_step_4(obj) == 0)
        *nextHandler = glurp_start_wander;
}

static inline void clear_child_handler(struct FieldObj *c)
{
    c->ai.handler[0] = 0;
}

void gunner_guy_start(struct Room *parent, struct FieldObj *obj)
{
    struct FieldObj *child;
    s32 facing;
    struct Sprite *spr;
    const struct GunnerGuySensor *sensor;

    child = obj->u.enemy.body;
    obj->u.enemy.startsWithBody = 1;
    if (obj->sprite->anim == 1)
    {
        obj->boxWidth = 0xA00;
        obj->boxHeight = 0x1000;
        obj->boxDepth = 0xA00;
    }
    gunner_guy_load_params(obj);
    obj->state = 1;
    obj->u.enemy.hidesBodyForBattle = 1;
    gunner_shot_init(child);
    spr = obj->sprite;
    sensor = obj->ai.sensor;
    facing = sensor->flipX;
    spr->oam.bits.flipX = facing;
    obj->ai.hopHeight = obj->sprite->anim;
    obj->ai.homeX = obj->posX;
    obj->ai.homeY = obj->posY;
    obj->ai.index = RANDOM(4);
    clear_child_handler(child);
    obj->ai.state = gunner_guy_run;
    obj->ai.handler[0] = gunner_guy_watch;
    if (parent->room == 0x197)
    {
        obj->ai.waitTimer = 0xF;
        obj->ai.handler[0] = enemy_wait;
        obj->ai.nextHandler = gunner_guy_watch;
    }
}

/* The Gunner Guy and its shot run at the same time. */
void gunner_guy_run(struct Room *owner, struct FieldObj *companion)
{
    struct FieldObj *body;
    struct FieldObjAi *bodyAi;
    struct FieldObjAi *companionAi;
    u8 moveResult;

    body = companion->u.enemy.body;
    companionAi = &companion->ai;
    bodyAi = &body->ai;
    companionAi->handler[0](owner, companion, companionAi->handler);
    if (bodyAi->handler[0] == NULL)
        return;
    bodyAi->handler[0](owner, body, bodyAi->handler);
    moveResult = OBJ_CALL(body, stopAtTiles);
    if (moveResult == 0 && !body->disabled && body->active &&
        enemy_body_blocked(owner, body, body->posX, body->posY, body->posZ + body->zOffset, 1, 0) == 0)
        return;
    bodyAi->handler[0] = NULL;
    body->stoppedByTiles = 1;
    gunner_shot_hide(body);
    gunner_guy_rest(companion, companionAi->handler);
}

void gunner_guy_watch(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    u8 unused[0x10];
    u8 broIdx;
    struct FieldObj *bro;

    if (find_active_entry(owner, &broIdx) != 0)
    {
        bro = room_entry(owner, broIdx);
        if (gunner_guy_bro_beside(obj, bro) != 0)
        {
            *slot = gunner_guy_start_follow;
            return;
        }
        broIdx = !broIdx;
        bro = room_entry(owner, broIdx);
        if (bro->active & bro->u.bro.meetsEnemies && gunner_guy_bro_beside(obj, bro) != 0)
        {
            *slot = gunner_guy_start_follow;
            return;
        }
        if (obj->u.enemy.body->ai.handler[0] == 0)
            *slot = gunner_guy_start_shot;
    }
}

void gunner_guy_start_shot(struct Room *owner, struct FieldObj *obj, EnemyFn *slot)
{
    struct FieldObjAi *ai;
    struct FieldObjWander *wander;

    ai = &obj->ai;
    wander = &obj->ai.params.wander;
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->sprite->animSpeed = RANDOM_OF(wander->animSpeed, 4);
    switch (obj->ai.hopHeight)
    {
    case 0:
        sprite_set_anim(obj->sprite, 4, -1, NULL, 0);
        break;
    case 1:
        sprite_set_anim(obj->sprite, 5, -1, NULL, 0);
        break;
    }
    sprite_step_anim(obj->sprite);
    ai->index = RANDOM(4);
    *slot = gunner_guy_shoot;
}

/* Follows the other bro when the active one is not beside the Gunner Guy, and gives up when neither is. */
#define GUNNER_GUY_CHOOSE_BRO(owner, obj, partner, partnerIdx, handler) \
    {                                                                   \
        if (gunner_guy_bro_beside(obj, partner) == 0)                   \
        {                                                               \
            partnerIdx = !partnerIdx;                                   \
            partner = *((owner)->entries + partnerIdx);                 \
            if (!((partner)->active & (partner)->u.bro.meetsEnemies))   \
            {                                                           \
                *handler = gunner_guy_watch;                            \
                return;                                                 \
            }                                                           \
            if (gunner_guy_bro_beside(obj, partner) == 0)               \
            {                                                           \
                *handler = gunner_guy_watch;                            \
                return;                                                 \
            }                                                           \
        }                                                               \
    }

void gunner_guy_follow_bro(struct Room *owner, struct FieldObj *obj, EnemyFn *handler)
{
    u8 unused[0x10];
    u8 partnerIdx;
    struct FieldObjAi *behavior;
    struct FieldObjWander *wander;
    struct FieldObj *partner;

    behavior = &obj->ai;
    wander = &obj->ai.params.wander;
    if (find_active_entry(owner, &partnerIdx) == 0)
    {
        *handler = gunner_guy_watch;
        return;
    }
    partner = room_entry(owner, partnerIdx);
    switch (obj->ai.hopHeight)
    {
    case 0:
        GUNNER_GUY_CHOOSE_BRO(owner, obj, partner, partnerIdx, handler);
        break;
    case 1:
        GUNNER_GUY_CHOOSE_BRO(owner, obj, partner, partnerIdx, handler);
        break;
    }
    switch (behavior->hopHeight)
    {
    case 0:
        if (obj->posY <= partner->posY)
            obj->speedY = wander->speed[behavior->index];
        else
            obj->speedY = -wander->speed[behavior->index];
        obj->posY += obj->speedY;
        break;
    case 1:
        if (partner->posY > obj->posY)
        {
            if (obj->posX <= partner->posX)
                obj->speedX = wander->speed[behavior->index];
            else
                obj->speedX = -wander->speed[behavior->index];
            obj->posX += obj->speedX;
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
    u16 *rec = ai->rec;
    s8 *bytes;

    CpuCopy16(rec, wander->speed, 8);
    rec += 4;
    bytes = (s8 *)rec;
    wander->animSpeed[0] = *bytes++;
    wander->animSpeed[1] = *bytes++;
    wander->animSpeed[2] = *bytes++;
    wander->animSpeed[3] = *bytes++;
    rec = (u16 *)bytes;
    CpuCopy16(rec, shot->speed, 8);
    rec += 4;
    CpuCopy16(rec, shot->fallSpeed, 8);
    rec += 4;
    CpuCopy16(rec, shot->fallingSpeed, 8);
    rec += 4;
    bytes = (s8 *)rec;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

void gunner_guy_rest(struct FieldObj *obj, EnemyFn *handlers)
{
    struct FieldObjWander *wander;

    wander = &obj->ai.params.wander;
    obj->allowsActions = 1;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->state = 1;
    sprite_set_anim(obj->sprite, obj->ai.hopHeight, -1, NULL, 0);
    sprite_step_anim(obj->sprite);
    obj->ai.waitTimer = RANDOM_OF(wander->wait, 4);
    *handlers = enemy_wait;
    handlers[3] = gunner_guy_watch;
}

void gunner_shot_init(struct FieldObj *obj)
{
    obj->state = 4;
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
    struct FieldObjShot *shot;
    struct FieldObjAi *parentBody;
    struct FieldObj *parent;
    s32 variant;
    u32 speed;
    u32 length;
    u32 pick;
    u32 *lengthCopy;
    u32 *lengthLeft;
    s32 zOff;

    parentBody = &obj->u.enemy.body->ai;
    shot = &obj->ai.params.shot;
    if (kind == 0)
    {
        pick = RANDOM(4);
        lengthLeft = &obj->moveStartOffset;
        lengthCopy = &obj->gravity;
        length = *(shot->fallSpeed + pick);
        *lengthCopy = length;
        *lengthLeft = length;
        speed = RANDOM_OF(shot->fallingSpeed, 4);
    }
    else if (kind == 1)
    {
        speed = RANDOM_OF(shot->speed, 4);
    }
    variant = parentBody->hopHeight;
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
    obj->state = 1;
    obj_set_active(obj, 1);
    obj_set_visible(obj, 1);
}

/* Whether the bro is within 100 pixels before the barrel. */
u32 gunner_guy_bro_ahead_unused(void *self, struct FieldObj *obj, struct FieldObj *other)
{
    s32 xMinus;
    s32 xPlus;
    s32 yMinus;
    s32 yPlus;
    s32 zUp;
    s32 zDown;

    DIV(obj->posX, 0x100);
    DIV(obj->posY, 0x100);
    DIV(obj->posZ + obj->zOffset, 0x100);
    DIV(other->posX, 0x100);
    DIV(other->posY, 0x100);
    DIV(other->posZ + other->zOffset, 0x100);
    switch (obj->ai.hopHeight)
    {
    case 0:
        if (obj->sprite->oam.bits.flipX)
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
    if (obj->posX + xPlus >= other->posX && obj->posX - xMinus <= other->posX &&
        obj->posY + yPlus >= other->posY && obj->posY - yMinus <= other->posY &&
        obj->posZ + obj->zOffset + zUp >= other->posZ + other->zOffset &&
        obj->posZ + obj->zOffset - zDown <= other->posZ + other->zOffset)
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
