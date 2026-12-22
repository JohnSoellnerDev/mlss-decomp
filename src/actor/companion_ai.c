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

/* How high the drifters rise while they wander, and how fast they go up and sideways */
#define DRIFTER_HEIGHT PIXELS(108)
#define DRIFTER_WANDER_SPEED 0x200

#define DRIFTER_START_MOVE(obj)             \
    do                                      \
    {                                       \
        (obj)->state = OBJ_STATE_TURN_PLAY; \
        (obj)->ai.ready = 0;                \
        (obj)->ai.busy = 1;                 \
    } while (0)

/* What the sprite sets of the enemies in this file have */
enum HiddenBlooperAnim
{
    HIDDEN_BLOOPER_ANIM_SWIM,
    HIDDEN_BLOOPER_ANIM_APPEAR,
    HIDDEN_BLOOPER_ANIM_LEAVE,
};

enum IceSnifitAnim /* 4 to 11: one for each side */
{
    ICE_SNIFIT_ANIM_WALK = 0,
    ICE_SNIFIT_ANIM_TURN = 4,
    ICE_SNIFIT_ANIM_LOAD = 8,
    ICE_SNIFIT_ANIM_THROW = 12,
    ICE_SNIFIT_ANIM_THROW_UP = 12,
    ICE_SNIFIT_ANIM_SHOT_AHEAD = 13,
    ICE_SNIFIT_ANIM_SHOT_UP = 14,
};

/* It dives 160 pixels far towards the bro, to a place above them; without one it wanders. */

void drifter_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 speed = DRIFTER_WANDER_SPEED;
    s32 height = DRIFTER_HEIGHT;
    u8 relative = MOVE_RELATIVE;
    u8 broIndex;

    if (!find_active_entry(room, &broIndex))
    {
        enemy_wander_straight(enemy, 64, speed);
        enemy_start_timed_move_z(enemy, height, 0, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        steps->now = drifter_wander;
    }
    else
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;
        s32 distance = SQRT(dx * dx + dy * dy + DRIFTER_HEIGHT * DRIFTER_HEIGHT) / 0x100;
        s32 targetZ;

        dx = dx / distance * 160;
        dy = dy / distance * 160;
        targetZ = bro->posZ + bro->zOffset + CELLS(2);
        enemy_start_timed_move(enemy, dx, dy, 40, relative);
        enemy_start_timed_move_z(enemy, targetZ, 40, MOVE_RELATIVE);
        DRIFTER_START_MOVE(enemy);
        enemy->ai.movesInZ = 1;
        steps->now = drifter_chase;
    }
}

/* Whether the bro is in the box around the drifter in which it goes for them */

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
    box[BOX_LEFT] = x - CELL_PIXELS(sensor->reach.left);
    box[BOX_TOP] = y - CELL_PIXELS(sensor->reach.top);
    box[BOX_RIGHT] = x + CELL_PIXELS(sensor->reach.right);
    box[BOX_BOTTOM] = y + CELL_PIXELS(sensor->reach.bottom);
    return point_in_box(box, member, BOX_ANY_HEIGHT, 0) == 1;
}

/* The hidden Blooper: it lurks unseen at its home, appears when a bro comes near and dives at them, sinks down on
 * them and starts again; away from its home it returns, sinking now and then, and hides. ai.bit4: it still appears. */

void hidden_blooper_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.index = RANDOM(4);
    obj_set_visible(enemy, 1);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_APPEAR, -1);
    enemy->sprite->animSpeed = params->appearAnimSpeed[enemy->ai.index];
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    enemy->ai.bit4 = 1;
    steps->now = hidden_blooper_first_dive;
    steps->next = hidden_blooper_first_chase;
}

/* The dive starts from the home, once it has appeared. */

void hidden_blooper_first_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    s32 dx;
    s32 dy;
    s32 distance;
    s32 dz;
    u8 length;

    if (enemy->ai.bit4)
    {
        if (enemy->sprite->flags.bits.animDone)
        {
            struct FieldObj *bro = enemy_target_bro(room);

            obj_place(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, 1, 0);
            dx = bro->posX - enemy->posX;
            dy = bro->posY - enemy->posY;
            distance = DIV(SQRT(dx * dx + dy * dy), 0x100);
            dz = bro->posZ + PIXELS(sensor->flyHeight) - (enemy->posZ + enemy->zOffset);
            length = OF_MOOD(params->diveLength, ai);
            dx = length * DIV(dx, distance);
            dy = length * DIV(dy, distance);
            enemy_start_move_xyz(enemy, dx, dy, dz, OF_MOOD(params->diveSpeed, ai), MOVE_RELATIVE);
            ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_SWIM, 2);
            enemy->sprite->animSpeed = OF_MOOD(params->diveAnimSpeed, ai);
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
#define HIDDEN_BLOOPER_AIM_DROP(room, enemy, speed)             \
    {                                                           \
        struct FieldObjAi *ai = &(enemy)->ai;                   \
        const struct DiveParams *params = (enemy)->ai.rec;      \
        const struct DiveSensor *sensor = (enemy)->ai.sensor;   \
        struct FieldObj *bro = enemy_target_bro(room);          \
        u16 height;                                             \
                                                                \
        (enemy)->moveStartZ = (enemy)->posZ + (enemy)->zOffset; \
        height = sensor->dropHeight;                            \
        (enemy)->moveDestZ = bro->posZ + PIXELS(height);        \
        (enemy)->moveStepZ = OF_MOOD(params->speed, ai);        \
        (enemy)->state = OBJ_STATE_TURN_PLAY;                   \
    }

void hidden_blooper_first_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    HIDDEN_BLOOPER_AIM_DROP(room, enemy, dropSpeed);
    steps->now = hidden_blooper_drop;
}

/* Below a roof it swims straight to the bro, else a fixed length in their direction. */

void hidden_blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    const struct DiveSensor *sensor = enemy->ai.sensor;
    struct FieldObj *bro = enemy_target_bro(room);
    s32 dx = bro->posX - enemy->posX;
    s32 dy = bro->posY - enemy->posY;
    s32 distance = DIV(SQRT(dx * dx + dy * dy), 0x100);
    s32 dz;
    u8 length;
    u16 speed;
    s32 floor;
    s32 underside;
    s32 top;
    s32 height = PIXELS(sensor->flyHeight);

    dz = bro->posZ + height - (enemy->posZ + enemy->zOffset);
    length = OF_MOOD(params->chaseLength, ai);
    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;
    speed = OF_MOOD(params->chaseSpeed, ai);
    if (TILE_QUERY_CONST(room->map, enemy->posX, enemy->posY, &floor, &underside, &top, (u8)0, (u8)1)
            ->openTop)
    {
        enemy_start_move_xyz(enemy, bro->posX, bro->posY, bro->posZ + height, speed, MOVE_ABSOLUTE);
    }
    else
    {
        enemy_start_move_xyz(enemy, dx, dy, dz, speed, MOVE_RELATIVE);
    }
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->chaseAnimSpeed, ai);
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

/* A fixed length towards the home, ending two cells above it; higher up it goes up two more cells. */

void hidden_blooper_start_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 above = -CELLS(2);
    u8 relative = MOVE_RELATIVE;
    struct FieldObjAi *ai = &enemy->ai;
    const struct DiveParams *params = enemy->ai.rec;
    s32 dx = enemy->ai.homeX - enemy->posX;
    s32 dy = enemy->ai.homeY - enemy->posY;
    s32 distance = DIV(SQRT(dx * dx + dy * dy), 0x100);
    u8 length = OF_MOOD(params->homeLength, &enemy->ai);
    s32 z;
    s32 homeZ;
    s32 rise;
    u16 speed;

    dx = DIV(dx, distance) * length;
    dy = DIV(dy, distance) * length;
    z = enemy->posZ + enemy->zOffset;
    homeZ = enemy->ai.homeZ + enemy->ai.homeZOffset;
    if (z > homeZ)
    {
        rise = CELLS(2);
    }
    else
    {
        rise = homeZ - (z + above);
    }
    speed = OF_MOOD(params->homeSpeed, ai);
    enemy_start_move_xyz(enemy, dx, dy, rise, speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = OF_MOOD(params->homeAnimSpeed, ai);
    steps->now = hidden_blooper_go_home;
    steps->next = hidden_blooper_drop_on_way_home;
}

/* Over the home (25 pixels to the sides, 19 up and down) it hides when this move is done. */

void hidden_blooper_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 homeBox[BOX_SIZE];
    s16 homeX;
    s16 homeY;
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
    homeBox[BOX_LEFT] = homeX - 25;
    homeBox[BOX_TOP] = homeY - 19;
    homeBox[BOX_RIGHT] = homeX + 25;
    homeBox[BOX_BOTTOM] = homeY + 19;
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

/* ai.timer: it still sinks to its home; then it goes out of sight. */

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
            ENEMY_SHOW_ANIM(enemy, HIDDEN_BLOOPER_ANIM_LEAVE, -1);
            enemy->sprite->animSpeed = OF_MOOD(params->leaveAnimSpeed, &enemy->ai);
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

/* The fish can be touched only while it is out of the sand. */
#define BURIED_FISH_SET_SOLID(enemy, on) \
    {                                    \
        (enemy)->solidToBros = (on);     \
        (enemy)->touchable = (on);       \
        (enemy)->stoppedByBros = (on);   \
    }

void buried_fish_chase_unused(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex;
    struct FieldObj *bro;
    u16 speed;
    const struct SandCheepSensor *sensor;

    if (find_active_entry(room, &broIndex) == 0 || enemy_bros_in_home(room, enemy, 0) == -1)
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
    bro = room_entry(room, broIndex);
    speed = OF_MOOD(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed, ai);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

/* First it shakes the sand (ai.timer), then it jumps up out of it. */

void buried_fish_emerge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (sprite->frame > 8)
        {
            BURIED_FISH_SET_SOLID(enemy, FALSE);
        }

        if (sprite->frame > 13 && FRAME_TIME_LEFT(sprite) <= 0)
        {
            BURIED_FISH_SET_SOLID(enemy, TRUE);
            buried_fish_play_state(room, enemy, BURIED_FISH_JUMP_UP);
            enemy->ai.timer = 0;
        }
    }
    else if (sprite->frame > 1 && FRAME_TIME_LEFT(sprite) <= 0)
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
    s32 dirZ = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (dirZ != 0)
    {
        s32 length = SQRT(dirZ * dirZ);
        s32 rise = DIV(dirZ * enemy->moveStepZ, length);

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
    enemy->posX += enemy->speedX + room->front->speedX / 4;
    enemy->posY += enemy->speedY + room->front->speedY / 4;
}

/* First it slips into the sand (ai.timer); under it, it wanders again or swims home. */

void buried_fish_dig_in(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer != 0)
    {
        if (sprite->frame > 2)
        {
            BURIED_FISH_SET_SOLID(enemy, FALSE);
        }

        if (sprite->frame > 3 && FRAME_TIME_LEFT(sprite) <= 0)
        {
            buried_fish_play_state(room, enemy, BURIED_FISH_UNDER);
            enemy->ai.timer = 0;
        }
    }
    else
    {
        if (sprite->frame != 0)
        {
            BURIED_FISH_SET_SOLID(enemy, TRUE);
        }
        if (sprite->frame > 2 && FRAME_TIME_LEFT(sprite) <= 0)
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

/* Every 40 frames it looks for a bro. */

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
        enemy->ai.waitTimer = 40;
    }
    else
    {
        enemy->ai.waitTimer--;
    }
    if (!enemy_move_step_4(enemy))
    {
        enemy_wander_straight(enemy, RANDOM_OF(wander->length, 2), (s16)RANDOM_OF(wander->speed, 4));
    }
}

/* Straight at the bro, jumping at them when they are in reach; it gives up outside its home and stops before
 * buried Luigi. */

void buried_fish_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;
    u16 speed;

    if (find_active_entry(room, &broIndex) == 0)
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
    if (room->pairMove != PAIR_MOVE_UNDERGROUND && ENEMY_SENSOR(&enemy->ai, SandCheepSensor)->strikes != 0 &&
        (u8)buried_fish_bro_in_reach(room, enemy) != 0)
    {
        buried_fish_set_state(room, enemy, BURIED_FISH_EMERGE);
        return;
    }
    bro = room_entry(room, broIndex);
    speed = OF_MOOD(ENEMY_PARAMS(ai, SandCheepParams)->chaseSpeed, ai);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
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
            enemy->posX += PIXELS(4);
        }
        else
        {
            enemy->posX -= PIXELS(4);
        }
        enemy->speedX = enemy->posX - enemy->prev.posX;
        enemy->moveTime = 0;
        if (ai->timer < 0xFFFF)
        {
            ai->timer++;
        }
        ai->bit2 = !ai->bit2;
    }
    if (ai->timer >= 30 &&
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

/* A hop of ten pixels off Luigi (ai.timer: it has started) */

void buried_fish_hop_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 rise;

    if (enemy->ai.timer == 0)
    {
        enemy->moveDestZ = enemy->posZ + PIXELS(10);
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
    rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);
    if (rise != 0)
    {
        s32 length = SQRT(rise * rise);
        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
    }
    enemy->moveStepZ -= enemy->gravity;
    if (enemy->moveStepZ < 0 && enemy->zOffset <= 0x400)
    {
        buried_fish_land(room, enemy);
    }
}

/* The step function for the state and what the move needs that it starts */

void buried_fish_set_handler(struct Room *room, struct FieldObj *enemy, u8 state)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed;

    u32 roll;

    struct FieldObj *bro;

    if (state == BURIED_FISH_WANDER)
    {
        enemy->stopsBuried = 1;
        enemy->ai.waitTimer = 80;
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
        /* where the bro will be in six frames, 40 pixels high */
        speed = 0x580;
        enemy_start_move(enemy, room->front->posX, room->front->posY, speed, MOVE_ABSOLUTE);
        bro = room->front;
        enemy->speedX = bro->posX + bro->speedX * 6 - enemy->posX;
        enemy->speedY = bro->posY + bro->speedY * 6 - enemy->posY;
        enemy_distance_xy(enemy, bro);
        enemy->speedX = DIV(enemy->speedX, 32);
        enemy->speedY = DIV(enemy->speedY, 32);
        enemy->moveDestZ = enemy->posZ + enemy->zOffset + PIXELS(40);
        enemy->moveStartZ = enemy->posZ + enemy->zOffset;
        enemy->ai.zSpan = DIV(enemy->moveDestZ - enemy->moveStartZ, 1);
        enemy->moveStepZ = speed;
        enemy->moveSpeed = speed;
        enemy->gravity = -hop_step_len(enemy->ai.zSpan, speed, 0x1E4000);
        if (enemy->gravity == 0)
        {
            enemy->gravity = 1;
        }
        enemy->hasShadow = 1;
        buried_fish_play_state(room, enemy, BURIED_FISH_LEAP);
        roll = RANDOM(100);
        if (roll >= 20)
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

/* The picture for the state */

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
        struct FieldObj *bro;

        enemy->sprite->animSpeed = 0x30;
        enemy->sprite->flags.bits.mode = ANIM_LOOP;
        enemy->state = OBJ_STATE_TURN_PLAY;
        bro = room->front;
        obj_set_dir_anim(enemy, vector_dir4(bro->posX - enemy->posX, bro->posY - enemy->posY), 0);
    }
    else if (state == BURIED_FISH_EMERGE)
    {
        enemy->sprite->animSpeed = 0x31;
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, 3, 0);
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
        ENEMY_SHOW_ANIM(enemy, 4, 0);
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
    { /* no picture of its own */
    }
    else if (state == BURIED_FISH_FALL)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_STILL;
        ENEMY_SHOW_ANIM(enemy, 7, 0);
    }
    else if (state == BURIED_FISH_DIG_IN)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, 8, 0);
    }
    else if (state == BURIED_FISH_UNDER)
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        enemy->state = OBJ_STATE_PLAY;
        ENEMY_SHOW_ANIM(enemy, 9, 0);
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
        ENEMY_SHOW_ANIM(enemy, speed_dir8(&enemy->speedX, &enemy->speedY), -1);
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
        ENEMY_SHOW_ANIM(enemy, 5, 0);
    }
}

void buried_fish_set_timers(struct Room *room, struct FieldObj *enemy, u8 state)
{
    if (state == BURIED_FISH_WANDER)
    {
        enemy->ai.waitTimer = 80;
    }
    else if (state == BURIED_FISH_CHASE)
    {
        enemy->ai.waitTimer = 65;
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

/* Whether the bro in front is close enough to jump at */

u32 buried_fish_bro_in_reach(struct Room *room, struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u32 hit;

    enemy_load_box_mirrored(box, enemy, BOX_IN_SENSOR | BOX_S8,
                            OFFSET_OF(struct SandCheepSensor, strikeReach));
    hit = boxes_overlap(box, enemy, room->front, 0x30, 0x30);
    if ((u8)hit)
    {
        hit = 1;
    }
    return hit;
}

/* One jump in five goes straight up; it lands shaking. */

void buried_fish_leap_upright(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s32 rise = DIV(enemy->moveDestZ - enemy->moveStartZ, 4);

    if (rise != 0)
    {
        s32 length = SQRT(rise * rise);

        enemy->zOffset += DIV(rise * enemy->moveStepZ, length);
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
    ENEMY_SET_HOME(enemy, &enemy->ai);
    buried_fish_set_state(room, enemy, BURIED_FISH_WANDER);
    enemy->ai.state = enemy_run;
    enemy->ai.index = RANDOM(4);
}

void hidden_blooper_hide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->ai.waitTimer = OF_MOOD(params->leaveWait, &enemy->ai);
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
    enemy->moveStepZ = OF_MOOD(params->leaveSpeed, &enemy->ai);
    enemy->ai.timer = 1;
    steps->now = hidden_blooper_leave;
}

void hidden_blooper_drop_on_way_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    const struct DiveParams *params = enemy->ai.rec;

    enemy->moveStartZ = enemy->posZ + enemy->zOffset;
    enemy->moveDestZ = enemy->posZ + enemy->zOffset - CELLS(3);
    enemy->moveStepZ = OF_MOOD(params->leaveSpeed, &enemy->ai);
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
    if (!HIT_TILE_Z(enemy) && enemy->posZ + enemy->zOffset > enemy->moveDestZ)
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

void hidden_blooper_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    ENEMY_SET_HOME(enemy, &enemy->ai);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = hidden_blooper_reset;
    enemy->ai.steps.next = NULL;
}

void drifter_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_6(enemy);
    if (!(u8)enemy_move_step_z_2(enemy))
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop;
    }
}

void drifter_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];

    if (enemy->sprite->flags.bits.animDone)
        enemy->state = OBJ_STATE_STILL;
    enemy->zOffset -= enemy->moveStepZ;
    if (HIT_TILE_Z(enemy))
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
    if (enemy->sprite->frame == 2 && FRAME_ENDS(enemy->sprite))
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_4(enemy);
    if (!(u8)enemy_move_step_z_2(enemy))
    {
        steps->now = drifter_start_sink;
    }
}

void drifter_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander;
}

void drifter_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->sprite->frame = 0;
    enemy->sprite->animSpeed = 0x20;
    enemy->ai.state = drifter_run;
    enemy->ai.steps.now = drifter_start_wander;
}

void drifter_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->frame == 2)
    {
        enemy->state = OBJ_STATE_TURN_STILL;
    }
    enemy_move_step_6(enemy);
    if (!(u8)enemy_move_step_z_2(enemy))
    {
        enemy->ai.movesInZ = 0;
        steps->now = drifter_start_drop_unused;
    }
}

void drifter_drop_low_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
    }
    enemy->zOffset -= enemy->moveStepZ;
    if (HIT_TILE_Z(enemy))
    {
        if (enemy->ai.broInReach && (enemy->ai.chasesBro && find_active_entry(room, &broIndex)))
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
    if (!(u8)enemy_move_step_z_2(enemy))
    {
        steps->now = drifter_start_sink_unused;
    }
}

void drifter_start_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    enemy_wander_straight(enemy, 64, DRIFTER_WANDER_SPEED);
    enemy_start_timed_move_z(enemy, DRIFTER_HEIGHT, 0, MOVE_RELATIVE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->ai.ready = 0;
    enemy->ai.busy = 1;
    steps->now = drifter_wander_unused;
}

void blooper_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = blooper_start_rise;
}

static inline u8 bro_comes_near(s16 *box, struct FieldObj *bro, s16 zAbove, s16 zBelow)
{
    return point_in_box(box, bro, zAbove, zBelow);
}

/* Hidden at its home until a bro comes near, at most 32 pixels higher or lower */

void hidden_blooper_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    s16 z;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        z = DIV(enemy->posZ + enemy->zOffset, 0x100);
        if (bro_comes_near(box, bro, z + 32, z - 32))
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
#define DRIFTER_DROP(enemy, steps, chase, wander)                                        \
    {                                                                                    \
        if ((enemy)->sprite->flags.bits.animDone)                                        \
            (enemy)->state = OBJ_STATE_STILL;                                            \
        (enemy)->zOffset -= (enemy)->moveStepZ;                                          \
        if (!HIT_TILE_Z(enemy) && (enemy)->posZ + (enemy)->zOffset > (enemy)->moveDestZ) \
            return;                                                                      \
        if ((enemy)->ai.broInReach)                                                      \
        {                                                                                \
            if ((enemy)->ai.chasesBro)                                                   \
                (steps)->now = chase;                                                    \
            else                                                                         \
                (steps)->now = wander;                                                   \
        }                                                                                \
        else                                                                             \
            (steps)->now = wander;                                                       \
    }

void drifter_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    DRIFTER_DROP(enemy, steps, drifter_start_chase, drifter_start_wander);
}

/* On to 45 pixels above the bro */

void drifter_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 broIndex;
    struct FieldObj *bro;

    enemy->zOffset -= enemy->moveStepZ;
    if (HIT_TILE_Z(enemy))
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
    if (!find_active_entry(room, &broIndex))
    {
        enemy->ai.broInReach = 0;
        return;
    }
    bro = room_entry(room, broIndex);
    if (enemy->posZ + enemy->zOffset > bro->posZ + bro->zOffset + PIXELS(45))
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

void ice_snifit_shot_init(struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;

    obj_place(shot, enemy->posX, enemy->posY, enemy->posZ, 0, 0);
    shot->activeOffscreen = 0;
    shot->stoppedByTiles = 1;
    shot->allowsActions = 0;
    shot->airborne = 0;
    shot->followsFloor = 0;
    shot->shadowKind = 1;
    shot->hasShadow = 1;
}

/* The picture for the direction of the walk */
#define ICE_SNIFIT_SHOW_WALK(enemy, wander)                                   \
    {                                                                         \
        u8 side;                                                              \
                                                                              \
        (enemy)->sprite->animSpeed = RANDOM_OF((wander)->animSpeed, 4);       \
        side = OBJ_ANIM_DIR(enemy);                                           \
        obj_set_dir_anim(enemy, side, 0);                                     \
        (enemy)->state = OBJ_STATE_TURN_WALK;                                 \
        (enemy)->heading = speed_heading(&(enemy)->speedX, &(enemy)->speedY); \
    }

/* The Ice Snifit: it strolls around, walks towards a bro in its home and throws an ice ball at one it sees, either
 * ahead or high up, so that it comes down on them. Its body is the ball. */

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
    u8 broIndex;
    void **paramsPtr = &enemy->ai.rec;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct IceSnifitParams *params = *paramsPtr;
        edge = &params->sight.left;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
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

/* ai.bit2 and ai.bit3: it was stopped by a wall in x or y. */

/* Along one axis only: the one on which the bro is farther away, or after a wall either. */
void ice_snifit_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);
    s32 aimX;
    s32 aimY;

    if (ai->bit2 || ai->bit3)
    {
        u32 seed = mt19937_next();

        if (rand_below(10000, seed) & 1)
        {
            aimX = enemy->posX;
            aimY = bro->posY;
        }
        else
        {
            aimX = bro->posX;
            aimY = enemy->posY;
        }
        aimX -= enemy->posX;
        aimY -= enemy->posY;
    }
    else
    {
        if (axis_length(bro->posX - enemy->posX) >= axis_length(bro->posY - enemy->posY))
        {
            aimX = bro->posX;
            aimY = enemy->posY;
        }
        else
        {
            aimX = enemy->posX;
            aimY = bro->posY;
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
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        const struct IceSnifitParams *params = enemy->ai.rec;

        edge = &params->sight.left;
        ENEMY_EDGES_TO_PIXELS(box, edge);
        if (TOUCHES_BOX(box, enemy, bro))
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

/* What it does while it aims (ai.timer): the numbers are those of the animations. */
enum IceSnifitAim
{
    ICE_SNIFIT_TURNS = 4,
    ICE_SNIFIT_LOADS = 8,
    ICE_SNIFIT_THROWS = 12,
};

void ice_snifit_face_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);
    s32 dx;
    s32 dy;

    s32 dir;
    u32 side;

    obj_set_anim_speed(enemy, 40);
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    if (axis_length(dx) > axis_length(dy))
    {
        dir = 2;
        if (dx < 0)
            dir = 6;
        enemy->dir = dir;
    }
    else
    {
        dir = 0;
        if (dy >= 0)
            dir = 4;
        enemy->dir = dir;
    }
    side = DIV(enemy->dir, 2);
    obj_set_dir_anim(enemy, side + ICE_SNIFIT_ANIM_TURN, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    ai->waitTimer = 6;
    ai->timer = ICE_SNIFIT_TURNS;
    steps->now = ice_snifit_aim;
}

/* ai.index is how long it waits before it throws; the longer wait means that the shot goes up. */
void ice_snifit_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u8 broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);
    s32 absDx;
    s32 absDy;
    s32 dir;
    s8 wait;

    if (ai->timer != ICE_SNIFIT_THROWS)
    {
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;

        TURN_TO_SIDE(enemy, absDx, absDy, dir);
        enemy->prev.dir = enemy->dir;
    }
    if (ai->timer == ICE_SNIFIT_TURNS && enemy->sprite->frame == 1 && FRAME_ENDS(enemy->sprite))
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
        obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + ICE_SNIFIT_ANIM_LOAD, 0);
        enemy->sprite->animSpeed = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->throwAnimSpeed, 2);
        ai->timer = ICE_SNIFIT_LOADS;
    }
    else if (enemy->sprite->flags.bits.animDone && ai->timer == ICE_SNIFIT_LOADS)
    {
        if (--ai->waitTimer == 0)
        {
            if (ai->index == ENEMY_PARAMS(ai, IceSnifitParams)->longThrowWait)
            {
                enemy->sprite->anim = ICE_SNIFIT_ANIM_THROW_UP;
                sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
                ai->timer = ICE_SNIFIT_THROWS;
            }
            else
            {
                obj_set_dir_anim(enemy, DIV(enemy->dir, 2) + ICE_SNIFIT_ANIM_THROW, 0);
                ai->timer = ICE_SNIFIT_THROWS;
            }
        }
    }
    else if (enemy->sprite->anim != ICE_SNIFIT_ANIM_THROW_UP && ai->timer == ICE_SNIFIT_THROWS &&
             enemy->sprite->frame == 1 && FRAME_ENDS(enemy->sprite))
    {
        enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        steps->now = ice_snifit_throw_ahead;
    }
    else if (enemy->sprite->anim == ICE_SNIFIT_ANIM_THROW_UP && ai->timer == ICE_SNIFIT_THROWS &&
             enemy->sprite->frame == 2 && FRAME_ENDS(enemy->sprite))
    {
        steps->now = ice_snifit_throw_up;
    }
}

/* The ball starts 21 pixels beside it, or before it. */

void ice_snifit_throw_ahead(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *shot;
    u8 side;
    u16 speed;
    s32 x;
    s32 y;
    s32 z;
    s16 unusedBox[BOX_SIZE];

    shot = enemy->u.enemy.body;
    side = OBJ_ANIM_DIR(enemy);
    speed = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, IceSnifitParams)->throwSpeed, 2);
    enemy->allowsActions = 0;
    switch (side)
    {
    case DIR4_UP:
        shot->speedX = 0;
        shot->speedY = -speed;
        break;
    case DIR4_RIGHT:
        shot->speedX = speed;
        shot->speedY = 0;
        break;
    case DIR4_DOWN:
        shot->speedX = 0;
        shot->speedY = speed;
        break;
    case DIR4_LEFT:
        shot->speedX = -speed;
        shot->speedY = 0;
        break;
    default:
        return;
    }
    obj_set_active(shot, 1);
    obj_set_visible(shot, 1);
    x = enemy->posX;
    y = enemy->posY;
    switch (side)
    {
    case DIR4_UP:
        y -= ONE_PIXEL;
        break;
    case DIR4_RIGHT:
        x += PIXELS(21);
        break;
    case DIR4_DOWN:
        y += PIXELS(8);
        break;
    case DIR4_LEFT:
        x -= PIXELS(21);
        break;
    }
    z = enemy->posZ + PIXELS(6);
    z += enemy->zOffset;
    obj_place(shot, x, y, z, 1, 0);
    SET_BODY_BOX(shot, PIXELS(8), PIXELS(8), PIXELS(8));
    sprite_set_anim(shot->sprite, ICE_SNIFIT_ANIM_SHOT_AHEAD, -1, NULL, 0);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    steps->now = ice_snifit_shot_slide;
}

/* Straight ahead until the ball hits something */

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
        if (!(u8)OBJ_CALL(shot, stopAtTiles) && !HIT_TILE_Z(shot) && shot->active && shot->visible)
        {
            return;
        }
    }
    enemy->allowsActions = 1;
    obj_set_active(shot, 0);
    obj_set_visible(shot, 0);
    steps->now = steps->next;
}

/* The ball starts 25 pixels above the ground. */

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
        offsetX = -PIXELS(3);
        x = enemy->posX + offsetX;
    }
    else
    {
        offsetX = PIXELS(3);
        x = enemy->posX + offsetX;
    }
    y = enemy->posY;
    z = enemy->posZ + PIXELS(25);
    z += enemy->zOffset;
    obj_place(shot, x, y, z, 1, 0);
    SET_BODY_BOX(shot, PIXELS(16), PIXELS(10), PIXELS(8));
    shot->moveStepZ = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->riseSpeed, 2);
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sprite_set_anim(shot->sprite, ICE_SNIFIT_ANIM_SHOT_UP, -1, NULL, 0);
    enemy->activeOffscreen = 1;
    steps->now = ice_snifit_shot_rise;
}

/* Until the ball hits something, is 240 pixels above the higher bro or leaves the screen */

void ice_snifit_shot_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *shot = enemy->u.enemy.body;
    struct FieldObj *front = room->front;
    s32 frontZ = front->posZ + front->zOffset;
    struct FieldObj *back = room->back;
    s32 backZ = back->posZ + back->zOffset;
    struct FieldObj *higher = back;
    struct Sprite *sprite;

    if (frontZ >= backZ)
    {
        higher = front;
    }
    shot->zOffset += shot->moveStepZ;
    sprite = enemy->sprite;
    if (sprite->frame > 4)
    {
        if (FRAME_TIME_LEFT(sprite) <= 0)
        {
            sprite->frame = 6;
            enemy->state = OBJ_STATE_STILL;
        }
    }
    if (shot->disabled || HIT_TILE(shot) || !shot->active || !shot->visible ||
        shot->posZ + shot->zOffset >= higher->posZ + higher->zOffset + PIXELS(240) ||
        (s16)shot->prevSpriteY < 0 || (s16)shot->prevSpriteY >= SCREEN_HEIGHT)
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
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;

    if (find_active_entry(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);
        s32 tileX = TO_CELL(bro->posX + bro->speedX * 24);
        obj_tile_heights(enemy, tileX, TO_CELL(bro->posY + bro->speedY * 24), &floor, &underside, &top);
        if (floor == ENDLESS_HEIGHT || (underside != ENDLESS_HEIGHT && top == ENDLESS_HEIGHT))
        {
            shot->posX = bro->posX - bro->speedX * 24;
            shot->posY = bro->posY - bro->speedY * 24;
        }
        else
        {
            shot->posX = bro->posX + bro->speedX * 24;
            shot->posY = bro->posY + bro->speedY * 24;
        }
        shot->posZ = bro->posZ;
        shot->zOffset = PIXELS(240);
    }
    else
    {
        shot->posX = enemy->posX + CELLS(2);
        shot->posY = enemy->posY;
        shot->posZ = enemy->posZ;
        shot->zOffset = enemy->zOffset + PIXELS(240);
    }

    obj_set_visible(shot, 1);
    shot->gravity = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->fallGravity, 2);
    shot->moveStepZ = RANDOM_OF(ENEMY_PARAMS(ai, IceSnifitParams)->fallSpeed, 2);
    steps->now = ice_snifit_shot_drop;
}

/* It falls faster and faster; on the ground it blinks and is gone. */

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

enum GlurpAnim /* 0 to 3: it bites, one for each side */
{
    GLURP_ANIM_CRAWL = 9,
};

/* How glurp_play_crawl shows it: the animation speeds differ. */
enum GlurpCrawl
{
    GLURP_CRAWL_WAITS,
    GLURP_CRAWL_MOVES,
    GLURP_CRAWL_GOES_HOME,
};

#define SET_BOX(obj, width, height, depth) \
    {                                      \
        (obj)->boxWidth = (width);         \
        (obj)->boxHeight = (height);       \
        (obj)->boxDepth = (depth);         \
    }

/* The Glurp: unseen until a bro comes near, then it grows out of the ground, crawls after them and bites. */
void glurp_start(struct Room *room, struct FieldObj *enemy)
{
    enemy->u.enemy.startsWithBody = 0;
    glurp_load_params(enemy);
    sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
    obj_tween_scale_x(enemy, TWEEN_TIMED, 0, 16, 1);
    obj_tween_scale_y(enemy, TWEEN_TIMED, 0, 16, 1);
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
    u8 broIndex;

    if (find_active_entry(room, &broIndex) != 0)
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GlurpSensor, zone));
        if (point_in_box(box, bro, BOX_ANY_HEIGHT, 0) != 0)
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

/* ai.bit2 and ai.bit3: it has its full width and height. */

void glurp_grow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (!(u8)obj_scale_x_tween_running(enemy))
    {
        obj_stop_scale_x_tween(enemy);
        ai->bit2 = 1;
    }
    if (!(u8)obj_scale_y_tween_running(enemy))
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
        SET_BOX(enemy, PIXELS(14), PIXELS(1), PIXELS(8));
        steps->now = glurp_start_crawl;
    }
}

/* Straight at the bro or, by chance, along one axis only. */
void glurp_start_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    struct FieldObj *bro;
    s16 box[BOX_SIZE];
    u8 chance;
    u32 seed;

    if (!room->entries[0]->active || !room->entries[1]->active)
    {
        obj_set_box_size(enemy, 0, 14, 2, 8);
        steps->now = glurp_start_wander;
        return;
    }
    switch (enemy_bros_in_home(room, enemy, 0))
    {
    case -1:
        bro = room->front;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct GlurpSensor, reach));
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];
        if ((u8)boxes_overlap(box, enemy, bro, BOX_ANY_HEIGHT, 0) == 0)
            return;
        break;
    case 0:
    case 2:
        bro = room->entries[0];
        break;
    case 1:
        bro = room->entries[1];
        break;
    }
    chance = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, GlurpParams)->straightChance, 2);
    seed = mt19937_next();
    if ((u32)rand_below(1001, seed) <= chance * 10)
    {
        enemy_start_move(enemy, bro->posX, bro->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
    }
    else
    {
        if (axis_length(enemy->posX - bro->posX) >= axis_length(enemy->posY - bro->posY))
            enemy_start_move(enemy, bro->posX, enemy->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
        else
            enemy_start_move(enemy, enemy->posX, bro->posY, RANDOM_OF(seek->speed, 4), MOVE_ABSOLUTE);
    }
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    glurp_play_crawl(enemy, GLURP_CRAWL_MOVES);
    steps->now = glurp_crawl;
}

/* It bites when a bro touches a smaller box than its own, and goes home when the move ends outside it. */

void glurp_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    u16 boxWidth = enemy->boxWidth;
    u16 boxHeight = enemy->boxHeight;
    u16 boxDepth = enemy->boxDepth;
    SET_BOX(enemy, PIXELS(8), PIXELS(4), PIXELS(6));
    if ((objs_overlap_x_1(enemy, room->front) != 0 && objs_overlap_y_1(enemy, room->front) != 0) ||
        (objs_overlap_x_1(enemy, room->back) != 0 && objs_overlap_y_1(enemy, room->back) != 0))
    {
        SET_BOX(enemy, boxWidth, boxHeight, boxDepth);
        steps->now = glurp_start_bite;
    }
    else
    {
        SET_BOX(enemy, boxWidth, boxHeight, boxDepth);
        if (enemy_move_step_5(enemy) == 0)
        {
            if ((u8)glurp_is_in_home(enemy) == 0)
            {
                enemy_start_move(enemy, ai->homeX, ai->homeY, RANDOM_OF(seek->homeSpeed, 4), MOVE_ABSOLUTE);
                glurp_play_crawl(enemy, GLURP_CRAWL_GOES_HOME);
                steps->now = glurp_go_home;
            }
            else
            {
                glurp_play_crawl(enemy, GLURP_CRAWL_WAITS);
                steps->now = glurp_start_crawl;
            }
        }
    }
}

void glurp_start_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjSeek *seek;
    u8 broIndex;
    struct FieldObj *bro;

    glurp_face_movement(room, enemy);
    seek = &enemy->ai.params.seek;
    broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    bro = room_entry(room, broIndex);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);
    obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = RANDOM_OF(seek->strikeAnimSpeed, 4);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
    steps->now = glurp_bite;
}

/* The box grows with the picture. */

void glurp_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u32 frame = enemy->sprite->frame;

    if (frame > 1)
    {
        SET_BOX(enemy, PIXELS(12), PIXELS(12), PIXELS(8));
    }
    else if (frame != 0)
    {
        SET_BOX(enemy, PIXELS(12), PIXELS(8), PIXELS(8));
    }
    if (enemy->sprite->flags.bits.animDone)
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = glurp_bite_end;
    }
}

/* The same pictures backwards (glurp_play_bite_backwards) */

void glurp_bite_back_down(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjSeek *seek = &enemy->ai.params.seek;

    if (enemy->sprite->frame == 0)
    {
        SET_BOX(enemy, PIXELS(12), PIXELS(6), PIXELS(8));
    }
    else
    {
        if (enemy->sprite->frame > 1)
            return;
        SET_BOX(enemy, PIXELS(12), PIXELS(8), PIXELS(8));
    }
    if (enemy->sprite->frame > 1)
        return;
    if (enemy->sprite->frameTime > axis_length(enemy->sprite->animSpeed))
        return;
    enemy->state = OBJ_STATE_STILL;
    sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
    SET_BOX(enemy, PIXELS(14), PIXELS(1), PIXELS(8));
    if ((u8)glurp_is_in_home(enemy) == 0)
    {
        enemy_start_move(enemy, ai->homeX, ai->homeY, RANDOM_OF(seek->homeSpeed, 4), MOVE_ABSOLUTE);
        steps->now = glurp_go_home;
    }
    else
        steps->now = glurp_start_crawl;
}

void glurp_load_params(struct FieldObj *enemy)
{
    struct FieldObjSeek *seek = &enemy->ai.params.seek;
    u16 *params = enemy->ai.rec;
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
    u8 broIndex = find_active_entry(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);

    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = speed_dir8(&enemy->speedX, &enemy->speedY);
    obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
    enemy->sprite->animSpeed = RANDOM_OF(seek->strikeAnimSpeed, 4);
    enemy->heading = vector_heading(bro->posX - enemy->posX, bro->posY - enemy->posY);
}

void glurp_play_bite_backwards(struct Room *room, struct FieldObj *enemy)
{
    struct Sprite **sprite = &enemy->sprite;
    u32 noArg = 0;

    sprite_set_anim(*sprite, (*sprite)->anim, 5, NULL, noArg);
    enemy->state = OBJ_STATE_PLAY;
    (*sprite)->flags.bits.mode = ANIM_HOLD_LAST;
    (*sprite)->animSpeed = -(*sprite)->animSpeed;
}

void glurp_play_crawl(struct FieldObj *enemy, u8 mode)
{
    struct FieldObjSeek *seek = &enemy->ai.params.seek;

    ENEMY_SHOW_ANIM(enemy, GLURP_ANIM_CRAWL, -1);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    switch (mode)
    {
    case GLURP_CRAWL_WAITS:
        enemy->sprite->animSpeed = RANDOM_OF(seek->waitAnimSpeed, 4);
        break;
    case GLURP_CRAWL_MOVES:
        enemy->sprite->animSpeed = RANDOM_OF(seek->moveAnimSpeed, 2);
        break;
    case GLURP_CRAWL_GOES_HOME:
        ENEMY_SHOW_ANIM(enemy, GLURP_ANIM_CRAWL, -1);
        enemy->sprite->animSpeed = RANDOM_OF(seek->homeAnimSpeed, 2);
        break;
    }
}

void glurp_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if ((RANDOM(100) & 1) != 0)
        enemy_wander_straight(enemy, 16, 0x100);
    else
        enemy_wander_diagonal(enemy, 16, 0x100);
    enemy->state = OBJ_STATE_PLAY;
    steps->now = glurp_wander;
}

u32 glurp_is_in_home(struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];
    u32 inside;

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    /* the whole return register */
    inside = ((u32 (*)(s16 *, struct FieldObj *, s32, s32))point_in_box)(box, enemy, BOX_ANY_HEIGHT, 0);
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

/* `start` is also what it goes on with after a shot. */
#define ICE_SNIFIT_INIT(enemy, start)            \
    {                                            \
        (enemy)->u.enemy.startsWithBody = 1;     \
        enemy_load_wander_raw(enemy);            \
        (enemy)->u.enemy.hidesBodyForBattle = 1; \
        ice_snifit_shot_init(enemy);             \
        (enemy)->ai.state = enemy_run;           \
        (enemy)->ai.steps.now = start;           \
        (enemy)->ai.steps.next = start;          \
        (enemy)->ai.steps.extra = start;         \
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

/* The Gunner Guy, a cannon that shoots to its side or towards the viewer. Its body is the shot, which has steps of its
 * own. */
enum GunDirection
{
    GUN_SIDEWAYS,
    GUN_DOWN,
};

enum GunnerGuyAnim /* GUN_SIDEWAYS and GUN_DOWN: it waits */
{
    GUNNER_GUY_ANIM_SHOOT_SIDEWAYS = 4,
    GUNNER_GUY_ANIM_SHOOT_DOWN,
    GUNNER_GUY_ANIM_SHOT = 8,
};

/* Where the cannon points: the value has the place of the hop height, which it does not need. */
#define GUN_DIRECTION(ai) ((ai)->hopHeight)

/* The room in which it does not shoot at once */
#define ROOM_GUNNER_GUY_WAITS 0x197

static inline void gunner_shot_stop(struct FieldObj *shot)
{
    shot->ai.steps.now = NULL;
}

void gunner_guy_start(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;
    s32 flipX;
    struct Sprite *sprite;
    const struct GunnerGuySensor *sensor;

    enemy->u.enemy.startsWithBody = 1;
    if (enemy->sprite->anim == GUN_DOWN)
    {
        SET_BOX(enemy, PIXELS(10), PIXELS(16), PIXELS(10));
    }
    gunner_guy_load_params(enemy);
    enemy->state = OBJ_STATE_PLAY;
    enemy->u.enemy.hidesBodyForBattle = 1;
    gunner_shot_init(shot);
    sprite = enemy->sprite;
    sensor = enemy->ai.sensor;
    flipX = sensor->flipX;
    sprite->oam.bits.flipX = flipX;
    GUN_DIRECTION(&enemy->ai) = enemy->sprite->anim;
    enemy->ai.homeX = enemy->posX;
    enemy->ai.homeY = enemy->posY;
    enemy->ai.index = RANDOM(4);
    gunner_shot_stop(shot);
    enemy->ai.state = gunner_guy_run;
    enemy->ai.steps.now = gunner_guy_watch;
    if (room->room == ROOM_GUNNER_GUY_WAITS)
    {
        enemy->ai.waitTimer = 15;
        enemy->ai.steps.now = enemy_wait;
        enemy->ai.steps.afterWait = gunner_guy_watch;
    }
}

/* The Gunner Guy and its shot run at the same time. */
void gunner_guy_run(struct Room *room, struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjAi *shotAi = &shot->ai;

    ai->steps.now(room, enemy, &ai->steps);
    if (shotAi->steps.now == NULL)
        return;
    shotAi->steps.now(room, shot, &shotAi->steps);
    if (!(u8)OBJ_CALL(shot, stopAtTiles) && !shot->disabled && shot->active &&
        enemy_body_blocked(room, shot, shot->posX, shot->posY, shot->posZ + shot->zOffset, 1, 0) == 0)
        return;
    shotAi->steps.now = NULL;
    shot->stoppedByTiles = 1;
    gunner_shot_hide(shot);
    gunner_guy_rest(enemy, &ai->steps);
}

/* Beside the cannon it would miss the bro, so it moves after them; else it shoots. */

void gunner_guy_watch(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;

    if (find_active_entry(room, &broIndex) != 0)
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        if (gunner_guy_bro_beside(enemy, bro) != 0)
        {
            steps->now = gunner_guy_start_follow;
            return;
        }
        broIndex = !broIndex;
        bro = room_entry(room, broIndex);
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
    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_SIDEWAYS, -1, NULL, 0);
        break;
    case GUN_DOWN:
        sprite_set_anim(enemy->sprite, GUNNER_GUY_ANIM_SHOOT_DOWN, -1, NULL, 0);
        break;
    }
    sprite_step_anim(enemy->sprite);
    ai->index = RANDOM(4);
    steps->now = gunner_guy_shoot;
}

/* Follows the other bro when the active one is not beside the Gunner Guy, and gives up when neither is. */
#define GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps) \
    {                                                            \
        if (gunner_guy_bro_beside(enemy, bro) == 0)              \
        {                                                        \
            broIndex = !broIndex;                                \
            bro = room_entry(room, broIndex);                    \
            if (!((bro)->active & (bro)->u.bro.meetsEnemies))    \
            {                                                    \
                (steps)->now = gunner_guy_watch;                 \
                return;                                          \
            }                                                    \
            if (gunner_guy_bro_beside(enemy, bro) == 0)          \
            {                                                    \
                (steps)->now = gunner_guy_watch;                 \
                return;                                          \
            }                                                    \
        }                                                        \
    }

/* Along the axis on which it does not shoot */

void gunner_guy_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    u8 broIndex;
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *bro;
    if (find_active_entry(room, &broIndex) == 0)
    {
        steps->now = gunner_guy_watch;
        return;
    }
    bro = room_entry(room, broIndex);
    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps);
        break;
    case GUN_DOWN:
        GUNNER_GUY_CHOOSE_BRO(room, enemy, bro, broIndex, steps);
        break;
    }
    switch (GUN_DIRECTION(ai))
    {
    case GUN_SIDEWAYS:
        if (enemy->posY <= bro->posY)
            enemy->speedY = wander->speed[ai->index];
        else
            enemy->speedY = -wander->speed[ai->index];
        enemy->posY += enemy->speedY;
        break;
    case GUN_DOWN:
        if (bro->posY > enemy->posY)
        {
            if (enemy->posX <= bro->posX)
                enemy->speedX = wander->speed[ai->index];
            else
                enemy->speedX = -wander->speed[ai->index];
            enemy->posX += enemy->speedX;
        }
        break;
    }
}

void gunner_guy_load_params(struct FieldObj *enemy)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &ai->params.wander;
    struct FieldObjAi *shotAi = &enemy->u.enemy.body->ai;
    struct FieldObjShot *shotParams = &shotAi->params.shot;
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
    CpuCopy16(params, shotParams->speed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallSpeed, 8);
    params += 4;
    CpuCopy16(params, shotParams->fallingSpeed, 8);
    params += 4;
    bytes = (s8 *)params;
    wander->wait[0] = *bytes++;
    wander->wait[1] = *bytes++;
    wander->wait[2] = *bytes++;
    wander->wait[3] = *bytes++;
}

void gunner_guy_rest(struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->allowsActions = 1;
    enemy->sprite->flags.bits.mode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;
    ENEMY_SHOW_ANIM(enemy, GUN_DIRECTION(&enemy->ai), -1);
    ENEMY_WAIT(&enemy->ai, steps, RANDOM_OF(wander->wait, 4), gunner_guy_watch);
}

void gunner_shot_init(struct FieldObj *shot)
{
    shot->state = OBJ_STATE_TURN_PLAY;
    shot->sprite->animSpeed = 16;
    ENEMY_SHOW_ANIM(shot, GUNNER_GUY_ANIM_SHOT, -1);
    SET_BODY_BOX(shot, PIXELS(8), PIXELS(6), PIXELS(6));
    shot->stoppedByTiles = 1;
    shot->airborne = 0;
    shot->allowsActions = 0;
    shot->activeOffscreen = 0;
    shot->hasShadow = 1;
}

/* `kind`: 0 comes down after a while, 1 flies straight on. `direction` is also used where the number is just 0 or 1. */

void gunner_shot_launch(struct FieldObj *shot, u8 kind)
{
    struct FieldObjAi *gunnerAi = &shot->u.enemy.body->ai;
    struct FieldObjShot *params = &shot->ai.params.shot;
    struct FieldObj *gunner;
    s32 direction;
    u32 speed;
    s32 height;

    if (kind == 0)
    {
        shot->moveStartOffset = shot->gravity = RANDOM_OF(params->fallSpeed, 4);
        speed = RANDOM_OF(params->fallingSpeed, 4);
    }
    else if (kind == 1)
    {
        speed = RANDOM_OF(params->speed, 4);
    }
    direction = gunnerAi->hopHeight;
    switch (direction)
    {
    case GUN_SIDEWAYS:
        gunner = shot->u.enemy.body;
        if (gunner->sprite->oam.bits.flipX)
        {
            obj_place(shot, gunner->posX - PIXELS(20), gunner->posY,
                      gunner->posZ + gunner->zOffset + PIXELS(11), 1, direction);
            shot->speedX = -speed;
            shot->speedY = direction;
        }
        else
        {
            height = PIXELS(11);
            obj_place(shot, gunner->posX + PIXELS(20), gunner->posY, gunner->posZ + height + gunner->zOffset,
                      1, direction);
            shot->speedX = speed;
            shot->speedY = direction;
        }
        break;
    case GUN_DOWN:
        height = PIXELS(11);
        obj_place(shot, shot->u.enemy.body->posX, shot->u.enemy.body->posY + PIXELS(8),
                  shot->u.enemy.body->posZ + height + shot->u.enemy.body->zOffset, direction, 0);
        shot->speedX = 0;
        shot->speedY = speed;
        break;
    }
    shot->sprite->animSpeed = 16;
    shot->state = OBJ_STATE_PLAY;
    obj_set_active(shot, 1);
    obj_set_visible(shot, 1);
}

#define SET_REACH(toLeft, toRight, toTop, toBottom) \
    {                                               \
        left = PIXELS(toLeft);                      \
        right = PIXELS(toRight);                    \
        up = PIXELS(toTop);                         \
        down = PIXELS(toBottom);                    \
        above = PIXELS(4);                          \
        below = 0;                                  \
    }

/* Whether the bro is within 100 pixels before the barrel. */
u32 gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *bro)
{
    /* how far the box reaches to each side */
    s32 left;
    s32 right;
    s32 up;
    s32 down;
    s32 above;
    s32 below;

    DIV(enemy->posX, 0x100);
    DIV(enemy->posY, 0x100);
    DIV(enemy->posZ + enemy->zOffset, 0x100);
    DIV(bro->posX, 0x100);
    DIV(bro->posY, 0x100);
    DIV(bro->posZ + bro->zOffset, 0x100);
    switch (GUN_DIRECTION(&enemy->ai))
    {
    case GUN_SIDEWAYS:
        if (enemy->sprite->oam.bits.flipX)
        {
            SET_REACH(100, 0, 4, 4);
        }
        else
        {
            SET_REACH(0, 100, 4, 4);
        }
        break;
    case GUN_DOWN:
        SET_REACH(4, 4, 0, 100);
        break;
    }
    if (enemy->posX + right >= bro->posX && enemy->posX - left <= bro->posX &&
        enemy->posY + down >= bro->posY && enemy->posY - up <= bro->posY &&
        enemy->posZ + enemy->zOffset + above >= bro->posZ + bro->zOffset &&
        enemy->posZ + enemy->zOffset - below <= bro->posZ + bro->zOffset)
        return 1;
    return 0;
}

/* Whether the bro is beside the cannon, so that it cannot hit them. */
u8 gunner_guy_bro_beside(struct FieldObj *enemy, struct FieldObj *bro)
{
    const struct GunnerGuySensor *sensor = enemy->ai.sensor;

    if (GUN_DIRECTION(&enemy->ai) == GUN_SIDEWAYS)
    {
        if (sensor->kind == 1)
        {
            u16 half = DIV(enemy->tileBoxWidth, 2);

            if (enemy->posX - half <= bro->posX && enemy->posX + half >= bro->posX)
                return 1;
        }
    }
    else if (GUN_DIRECTION(&enemy->ai) == GUN_DOWN && sensor->kind == 1)
    {
        if (enemy->posY >= bro->posY && enemy->posY - enemy->tileBoxDepth <= bro->posY)
            return 1;
    }
    return 0;
}
