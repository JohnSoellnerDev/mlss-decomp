/* The Sworm on the map, and an enemy that hovers. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/sworm.h"
#include "field/obj_floor.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

enum SwormAnim /* one for each side, but the sand */
{
    SWORM_ANIM_RISE = 0,
    SWORM_ANIM_STAND = 4,
    SWORM_ANIM_SINK = 8,
    SWORM_ANIM_SAND = 12 /* moves where it is going to come out */
};

static void hoverer_enter_wander(struct Room *room, struct Enemy *enemy);
static void hoverer_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void hoverer_leave(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void sworm_try_appear(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void sworm_rise(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void sworm_stand(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void sworm_sink(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void sworm_enter_hidden(struct Room *room, struct Enemy *enemy);

/* Unused enemy that hovers, looks for a bro around it and drifts away upwards. The box is built in 24.8
 * fixed point but compared in pixels, so it can not work. */
void hoverer_look(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        struct FieldObj *bro = *(room->entries + broIndex);

        CpuFill16(0, box, sizeof(box));
        box[BOX_LEFT] = enemy->posX - 2 * ONE_CELL;

        box[BOX_TOP] = enemy->posY - 2 * ONE_CELL;
        box[BOX_RIGHT] = enemy->posX + 2 * ONE_CELL;
        box[BOX_BOTTOM] = enemy->posY + 2 * ONE_CELL;
        if (!obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_wander_move;
        }
        else
        {
            steps->now = hoverer_wait;

            enemy->animSpeed = 127;
            enemy->ai.timer = 120;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

void hoverer_start(struct Room *room, struct Enemy *enemy)
{
    enemy->moveStopsAtObjs = 1;
    hoverer_enter_wander(room, enemy);
}

static void hoverer_enter_wander(struct Room *room, struct Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    enemy_load_bob(enemy, 11);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_bobbing;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy_run_bobbing(room, enemy);
}

/* Waits, then drifts away. */
static void hoverer_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    if (--enemy->ai.timer == 0)
    {
        enemy->animSpeed = 127;
        steps->now = hoverer_leave;
    }
}

static void hoverer_leave(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->posY -= 0x40;
}

/* Waits in the ground until the active bro is in its zone. */
static void sworm_wait_hidden(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    s16 *edge = enemy->ai.tables[AI_SENSOR];
    u8 broIndex;

    if (room->find_able_bro(&broIndex))
    {
        struct FieldObj *bro = *(room->entries + broIndex);
        s16 box[BOX_SIZE];

        box[BOX_LEFT] = *edge * 16 + 8;
        edge++;
        box[BOX_TOP] = *edge * 16 + 8;
        edge++;
        box[BOX_RIGHT] = *edge * 16 + 8;
        box[BOX_BOTTOM] = edge[1] * 16 + 8;

        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            steps->now = sworm_try_appear;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Picks a spot near the bro. If nothing is in the way there the Sworm turns to the bro and starts to rise,
 * else it tries again. */
static void sworm_try_appear(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    u16 hitFlags;
    s32 floor;
    s32 underside;
    s32 top;
    s32 quarterX;
    s32 quarterY;
    s32 x;
    s32 y;

    sworm_pick_spot(enemy, room->entry_or_bro(ROOM_ACTIVE_BRO));
    hitFlags = 0;

    quarterX = (enemy->ai.vecX * ONE_PIXEL - enemy->posX) / 4;
    quarterY = (enemy->ai.vecY * ONE_PIXEL - enemy->posY) / 4;
    enemy->ai.moveFrames = gSqrt(quarterX * quarterX + quarterY * quarterY) << 2;
    enemy->ai.waitTimer = enemy->ai.params.wander.wait[enemy->ai.index];

    enemy->posX = x = enemy->ai.vecX * ONE_PIXEL;
    enemy->posY = y = enemy->ai.vecY * ONE_PIXEL;
    enemy->posZ = -1;
    enemy->zOffset = 0;

    room->map->map_tile_heights(x, y, &floor, &underside, &top, false, true);
    enemy->posZ = floor;

    if (!enemy_body_blocked(room, enemy, enemy->posX, enemy->posY, floor + enemy->zOffset, 1, &hitFlags))
    {
        if (enemy->stop_at_tiles() == 0 && !(hitFlags & 1) &&
            !enemy_on_buried_luigi(room, enemy, enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset))
        {
            enemy->set_dir_anim(SWORM_ANIM_SAND, 0);

            enemy->state = OBJ_STATE_PLAY;
            enemy->sprite->endMode = ANIM_HOLD_LAST;
            enemy->set_visible(1);
            enemy->FieldObj::settle_on_tiles(1);
            enemy->updateLevels = 1;
            enemy->activeOffscreen = 1;
            steps->now = sworm_rise;
            return;
        }
    }

    if (ai->waitTimer != 0)
    {
        steps->now = enemy_wait;
    }
    else
    {
        steps->now = steps->next;
        ai->ready = 1;
        ai->busy = 0;
    }
}

/* Rises from the ground facing the bro. */
static void sworm_rise(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (sprite->animDone)
    {
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = room->entry_or_bro(ROOM_ACTIVE_BRO);

        enemy->dir =
            ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1;
        enemy->set_dir_anim(enemy->dir / 2, 0);

        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->savedSolidToBros = 1;

        sprite->endMode = ANIM_HOLD_LAST;
        sprite->animDone = 0;
        ai->timer = 0;
        steps->now = sworm_stand;
        sworm_stand(room, enemy, steps);
    }
}

/* Stands for one of the four hold times with its hitbox at full height, then sinks. */
static void sworm_stand(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct Sprite *sprite = enemy->sprite;

    if (enemy->ai.timer == 0)
    {
        if (sprite->animDone)
        {
            enemy->set_dir_anim((enemy->dir >> 1) + SWORM_ANIM_STAND, 0);
            enemy->ai.timer = enemy->ai.params.orbit.holdTimes[rand_below(4, mt19937_next())];
            sprite->animDone = 0;

            if (enemy->ai.timer != 0)
            {
                sprite->endMode = ANIM_LOOP;
                return;
            }
        }
        else
        {
            if (sprite->animTime >= 128)
                enemy->boxHeight = 20;
            else if (sprite->animTime >= 64)
                enemy->boxHeight = 12;

            return;
        }
    }
    else if (--enemy->ai.timer != 0)
    {
        return;
    }

    enemy->set_dir_anim((enemy->dir >> 1) + SWORM_ANIM_SINK, 0);
    sprite->endMode = ANIM_HOLD_LAST;
    sprite->animDone = 0;
    steps->now = sworm_sink;
    sworm_sink(room, enemy, steps);
}

/* Sinks into the ground; its hitbox shrinks along. */
static void sworm_sink(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    if (enemy->sprite->animDone)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        enemy->activeOffscreen = 0;

        enemy->set_visible(0);
        if (enemy->ai.waitTimer != 0)
        {
            steps->now = enemy_wait;
        }
        else
        {
            steps->now = steps->next;
            enemy->ai.thread.flags &= ~FIELD_SCRIPT_BEHAVE;
            enemy->ai.ready = 1;
            enemy->ai.busy = 0;
        }
    }
    else if (enemy->sprite->animTime >= 128)
    {
        enemy->solidToBros = 0;
        enemy->stoppedByBros = 0;
        enemy->touchable = 0;
        enemy->savedSolidToBros = 0;
        enemy->boxHeight = 4;
    }
    else if (enemy->sprite->animTime >= 64)
    {
        enemy->boxHeight = 12;
    }
}

/* Behaviour 16: a Sworm. */
void sworm_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 0;
    enemy->allowsActions = 0;
    enemy->stopsBuried = 1;
    enemy->solidToBros = 0;
    enemy->stoppedByBros = 0;
    enemy->touchable = 0;
    enemy->boxHeight = 4;
    enemy->set_visible(0);
    sworm_enter_hidden(room, enemy);
}

static void sworm_enter_hidden(struct Room *room, struct Enemy *enemy)
{
    enemy_load_packed_wander(enemy, 0);
    sworm_load_orbit(enemy, 9);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sworm_wait_hidden;
    enemy->ai.steps.next = sworm_wait_hidden;
    enemy->ai.steps.afterWait = sworm_wait_hidden;
    enemy_run(room, enemy);
}
