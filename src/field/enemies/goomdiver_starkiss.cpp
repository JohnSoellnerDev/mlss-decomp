/* The Goomdiver, the Cheep Cheep and the Starkiss on the map. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/enemies/goomdiver_starkiss.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "gfx/sprite.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/bro_action.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

struct Room;
struct FieldObj;

#define GOOMDIVER_ANIM_BUBBLES 1 /* rise where it is going to come down */

enum StarkissAnim /* one for each side, but the heart */
{
    STARKISS_ANIM_WALK = 0,
    STARKISS_ANIM_LEAN = 4,
    STARKISS_ANIM_HOLD_KISS = 8,
    STARKISS_ANIM_KISS = 12,
    STARKISS_ANIM_BOB = 16,  /* it rests, or watches its heart */
    STARKISS_ANIM_HEART = 15 /* the number in the sprite */
};

struct GoomdiverTables
{
    const struct GoomdiverParams *params;
    const struct SharpeaSensor *sensor;
};

/* Moves the hovering height towards `target` above the ground, 0x60 a frame. */
static void cheep_cheep_hover(s32 *hoverZ, struct FieldObj *enemy, s32 target)
{
    s32 z;

    if (*hoverZ - enemy->posZ > target)
    {
        *hoverZ -= 96;
        z = enemy->posZ;
        if (*hoverZ - z > target)
            return;
        *hoverZ = z + target;
    }
    else
    {
        if (*hoverZ - enemy->posZ >= target)
            return;

        *hoverZ += 96;
        z = enemy->posZ;
        if (*hoverZ - z < target)
            return;
        *hoverZ = z + 32 * ONE_PIXEL;
    }
}

static void goomdiver_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_mark(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_mark_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_start_dive(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_dive(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_start_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void goomdiver_reset_body(struct FieldObj *body);
static void cheep_cheep_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void cheep_cheep_start_chase(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void cheep_cheep_chase(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void cheep_cheep_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void cheep_cheep_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void cheep_cheep_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static bool cheep_cheep_sees_bro(struct Room *room, struct Enemy *enemy);
static void starkiss_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_notice(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_pose(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_release_heart(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_swing_heart(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_star_rise(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void starkiss_place_heart(struct Enemy *heart);
static void starkiss_reset_heart(struct FieldObj *body);
static bool starkiss_sees_bro(struct Room *room, struct Enemy *enemy);

/* Behaviour 32: a Goomdiver; its body is the shadow that falls ahead of a bro. It is invisible until it
 * dives. */
void goomdiver_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 0;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    goomdiver_reset_body(enemy->body);

    enemy->state = OBJ_STATE_STILL;
    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    enemy->set_visible(0);
    enemy->hasShadow = 0;
    enemy->activeOffscreen = 1;

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = goomdiver_wait;
}

/* Waits until a bro is in its zone. */
static void goomdiver_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
    {
        u8 mood = rand_below(4, mt19937_next());
        const struct GoomdiverParams *params = enemy->ai.tables[AI_PARAMS];

        enemy->ai.waitTimer = *(params->noticeTime + mood);
        enemy->ai.index = mood;
        enemy->state = OBJ_STATE_STILL;
        steps->now = goomdiver_mark;
    }
}

/* Puts the shadow on the ground ahead of the running bro (further ahead when both bros are in the air), if
 * there is room. */
static void goomdiver_mark(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->body->ai;
    struct FieldObj *body = enemy->body;
    s32 floor;
    s32 underside;
    s32 top;
    u8 broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    struct FieldObj *bro = *(room->entries + broIndex);

    if (room->front->action == BRO_SWIM && room->back->action == BRO_SWIM)
    {
        if (enemy->map
                ->map_tile_heights(bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, &floor,
                                   &underside, &top, false, true)
                ->openTop)
        {
            return;
        }

        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor,
                               1, NULL))
        {
            return;
        }

        body->place(bro->posX + bro->speedX * 57, bro->posY + bro->speedY * 57, floor, 1, 0);
    }
    else
    {
        if (enemy->map
                ->map_tile_heights(bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, &floor,
                                   &underside, &top, false, true)
                ->openTop)
        {
            return;
        }

        if (enemy_body_blocked(room, enemy, bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor,
                               1, NULL))
        {
            return;
        }

        body->place(bro->posX + bro->speedX * 32, bro->posY + bro->speedY * 32, floor, 1, 0);
    }

    body->sprite->flipY = 1;
    ai->homeY = bro->posY;

    enemy->body->stoppedByTiles = 0;
    enemy->body->set_active(1);
    enemy->body->set_visible(1);
    enemy->body->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->body->sprite, GOOMDIVER_ANIM_BUBBLES, -1, NULL, 0);
    sprite_step_anim(enemy->body->sprite);

    enemy->body->ai.vecY = enemy->body->prevSpriteY;
    ai->timer = 0;
    steps->now = goomdiver_mark_wait;
}

/* Shows the shadow for 60 frames. */
static void goomdiver_mark_wait(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->body;

    body->spriteOfsY = -16;

    if (++body->ai.timer >= 60)
    {
        enemy->body->set_active(0);
        enemy->body->set_visible(0);
        steps->now = goomdiver_start_dive;
    }
}

/* Appears high above the shadow and dives. */
static void goomdiver_start_dive(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct GoomdiverTables tables;
    struct FieldObj *bro;
    u8 broIndex;
    s32 dy;
    u8 blocked;

    broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    bro = *(room->entries + broIndex);
    enemy->posX = enemy->body->posX;
    enemy->posY = enemy->body->posY;
    enemy->posZ = enemy->body->posZ;

    dy = enemy->body->ai.homeY - bro->posY;
    if (dy >= 0)
    {
        dy += 10 * ONE_CELL;
        enemy->zOffset = bro->zOffset + dy;
    }
    else
    {
        enemy->zOffset = bro->zOffset + 10 * ONE_CELL;
    }

    tables.params = ai->tables[AI_PARAMS];
    tables.sensor = ai->tables[AI_SENSOR];
    enemy->moveStepZ = *(tables.params->dive + DIVE_SPEED_DOWN);
    ai->waitTimer = *(tables.params->dive + DIVE_SPEED_UP);

    blocked = enemy_cell_blocks(room, enemy->posX, enemy->posY, enemy->posZ, enemy->tileBoxHeight, 1, NULL);
    if (blocked != 0)
    {
        steps->now = goomdiver_start_return;
        return;
    }

    enemy->touchable = 1;
    enemy->stoppedByBros = 1;
    enemy->solidToBros = 1;
    enemy->set_visible(1);
    enemy->hasShadow = 1;
    ai->timer = *(tables.params->dive + DIVE_TIME);
    enemy->moveSpeed = *(tables.params->dive + DIVE_SPEED);
    steps->now = goomdiver_dive;
}

/* Falls faster and faster until it is on the ground. */
static void goomdiver_dive(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->zOffset -= enemy->moveStepZ;
    enemy->body->ai.vecY = enemy->body->prevSpriteY;
    enemy->moveStepZ += enemy->ai.waitTimer;

    if (enemy->zOffset <= 0)
    {
        enemy->zOffset = 0;
        steps->now = goomdiver_start_return;
    }
}

static void goomdiver_start_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->moveStepZ = ((const struct GoomdiverParams *)enemy->ai.tables[AI_PARAMS])->returnSpeed;
    steps->now = goomdiver_return;
}

/* Goes up until it is off the screen. */
static void goomdiver_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    s16 offY;

    enemy->zOffset += enemy->moveStepZ;
    offY = enemy->prevSpriteY;
    if (offY < -enemy->spriteHeight)
    {
        enemy->touchable = 0;
        enemy->stoppedByBros = 0;
        enemy->solidToBros = 0;
        enemy->set_visible(0);
        enemy->hasShadow = 0;
        steps->now = goomdiver_wait;
    }
}

/* Lets the shadow lie anywhere and touch nothing. */
static void goomdiver_reset_body(struct FieldObj *body)
{
    body->stoppedByTiles = 0;
    body->stoppedByBros = 0;
    body->touchable = 0;
    body->solidToBros = 0;
    body->hasShadow = 0;
}

/* Runs the current step and lets the Cheep Cheep bob 32 pixels above the ground, except while it hops. */
static void cheep_cheep_run(struct Room *room, struct Enemy *enemy)
{
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
    current = enemy->ai.steps.now;
    if (current != cheep_cheep_start_hop && current != cheep_cheep_hop)
    {
        enemy->zOffset = (enemy->pivotZ - enemy->posZ) + gSineTable[enemy->arcPos & 0xFF] / 64 * 2;

        s32 bobSpeed = enemy->arcStep;

        enemy->arcPos = (((enemy->sprite->animSpeed * bobSpeed + 8) / 16) + enemy->arcPos) & 0xFF;

        cheep_cheep_hover(&enemy->pivotZ, enemy, 2 * ONE_CELL);
    }
}

/* Starts a wandering move near the bro. */
static void cheep_cheep_start_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 mood = rand_below(4, mt19937_next());
    struct FieldObj *bro = enemy_target_bro(room);
    u16 distance = *(wander->length + rand_below(2, mt19937_next()));

    enemy_wander_to(room, enemy, bro, distance, *(wander->speed + mood), wander->stepChance[0],
                    wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    steps->now = cheep_cheep_wander;
}

/* Wanders and looks for the active bro every lookInterval frames; one in its sight and near enough
 * (chaseReach) is chased. */
static void cheep_cheep_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (enemy->ai.timer == 0)
    {
        if (room->find_able_bro(&broIndex))
        {
            struct FieldObj *bro = *(room->entries + broIndex);

            enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8, CHEEP_CHEEP_CHASE_REACH);
            if (obj_reaches(box, enemy, bro, 2047, S16_MAX) != 0 && cheep_cheep_sees_bro(room, enemy))
            {
                steps->now = cheep_cheep_start_chase;
                return;
            }
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (!enemy_move_step_4(enemy))
    {
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = cheep_cheep_start_wander;
    }
}

/* Heads for where the bro is now, for chaseTime frames. */
static void cheep_cheep_start_chase(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed;

    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy->sprite->animSpeed = *(params->chaseAnimSpeed + ai->index);
    speed = *(params->chaseSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    ai->waitTimer = *(params->chaseTime + ai->index);
    steps->now = cheep_cheep_chase;
}

/* Chases until the bro gets out of hopReach, then hops at them. */
static void cheep_cheep_chase(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObj *bro;

    s16 box[BOX_SIZE];

    bro = enemy_target_bro(room);
    enemy_load_box_mirrored(box, enemy, BOX_IN_PARAMS | BOX_S8, CHEEP_CHEEP_HOP_REACH);
    if (!obj_reaches(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT))
        steps->now = cheep_cheep_start_hop;
    else if (--ai->waitTimer == 0)
        steps->now = cheep_cheep_start_chase;
    else if (!enemy_move_step_5(enemy))
        steps->now = cheep_cheep_start_chase;
}

/* Hops at the bro; the starting point is kept as the home to come back to. */
static void cheep_cheep_start_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.tables[AI_PARAMS];
    u8 height;
    struct FieldObj *bro = enemy_target_bro(room);
    u16 speed = *(params->hopSpeed + ai->index);

    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    height = *(params->hopHeight + ai->index);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + height * ONE_PIXEL, speed, 0, 0);
    height = DIV((enemy->speedX | enemy->speedY) != 0
                     ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                     : -1,
                 2);
    if (DIV(enemy->dir, 2) != height)
        enemy->set_dir_anim(height, 0);

    enemy->state = OBJ_STATE_STILL;

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;

    steps->now = cheep_cheep_hop;
}

static void cheep_cheep_start_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct CheepCheepParams *params = enemy->ai.tables[AI_PARAMS];

    u16 speed;

    enemy->heading =
        ((enemy->ai.homeX - enemy->posX) | (enemy->ai.homeY - enemy->posY)) != 0
            ? (vector_angle(enemy->ai.homeX - enemy->posX, enemy->ai.homeY - enemy->posY) + 16) >> 8
            : NO_HEADING;
    speed = *(params->homeSpeed + ai->index);
    enemy_start_move_xyz(enemy, ai->homeX, ai->homeY, ai->homeZ + ai->homeZOffset, speed, MOVE_ABSOLUTE);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = params->homeAnimSpeed[0];
    steps->now = cheep_cheep_return;
}

/* Behaviour 33: a Cheep Cheep. */
void cheep_cheep_start(struct Room *room, struct Enemy *enemy)
{
    u16 timer;

    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    timer = 16;
    enemy->arcStep = timer;
    enemy->ai.timer = 0;
    enemy->ai.state = cheep_cheep_run;
    enemy->ai.steps.now = cheep_cheep_start_wander;
}

/* Hops until it is back at the height it started from. */
static void cheep_cheep_hop(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;

    if (!enemy_leap_z_step(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        steps->now = cheep_cheep_start_return;
    }
}

/* Flies home, then waits and goes on wandering. */
static void cheep_cheep_return(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct CheepCheepParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;

        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = cheep_cheep_start_wander;
    }
}

/* Whether the active bro is in the enemy's sight. */
static bool cheep_cheep_sees_bro(struct Room *room, struct Enemy *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;

    if (!room->find_able_bro(&broIndex))
        return false;

    bro = *(room->entries + broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);
    if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        return true;
    return false;
}

/* Starts a wandering move near the bro. */
static void starkiss_start_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 mood = rand_below(4, mt19937_next());

    enemy_wander_to(room, enemy, enemy_target_bro(room), *(wander->length + mood), wander->speed[mood],
                    wander->stepChance[0], wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8], 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    enemy->sprite->endMode = ANIM_LOOP;
    steps->now = starkiss_wander;
}

/* Wanders and looks for the active bro every lookInterval frames. After a move it stands still, in 40 of 100
 * cases for a longer time with an animation of its own. */
static void starkiss_wander(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObjWander *wander = &enemy->ai.params.wander;

    u32 roll;

    if (enemy->ai.timer == 0)
    {
        if (starkiss_sees_bro(room, enemy))
        {
            steps->now = starkiss_notice;
            return;
        }

        enemy->ai.timer = params->lookInterval;
    }
    else
    {
        enemy->ai.timer--;
    }

    if (enemy_move_step_4(enemy))
        return;

    roll = rand_below(100, mt19937_next());
    if (roll > 59)
    {
        ai->waitTimer =
            *(((const struct StarkissParams *)ai->tables[AI_PARAMS])->wait + rand_below(4, mt19937_next()));
        enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + STARKISS_ANIM_BOB, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->endMode = ANIM_LOOP;
    }
    else
    {
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        enemy->reload_anim();
        enemy->state = OBJ_STATE_STILL;
    }

    /* enemy_wait counts ai.waitTimer down, then switches to out[3] */
    steps->now = enemy_wait;
    steps->afterWait = starkiss_start_wander;
}

/* Has seen a bro: picks a mood and strikes a pose. */
static void starkiss_notice(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct StarkissParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + STARKISS_ANIM_LEAN, 0);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(params->poseAnimSpeed + enemy->ai.index);
    enemy->ai.ready = 1;
    enemy->allowsActions = 0;
    steps->now = starkiss_pose;
}

/* Holds the pose for poseTime frames, then turns to the bro and starts to blow a kiss. */
static void starkiss_pose(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    const struct StarkissParams *params = enemy->ai.tables[AI_PARAMS];

    s32 down;

    if (enemy->ai.ready != 0)
    {
        if (enemy->sprite->animDone)
        {
            enemy->ai.waitTimer = *(params->poseTime + enemy->ai.index);
            enemy->set_dir_anim(
                gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + STARKISS_ANIM_HOLD_KISS, 0);
            enemy->sprite->endMode = ANIM_LOOP;
            enemy->ai.ready = 0;
        }
    }
    else if (--enemy->ai.waitTimer == 0)
    {
        struct FieldObj *bro = enemy_target_bro(room);
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;

        if (abs(dx) > abs(dy))
        {
            enemy->sprite->anim = DIR4_RIGHT;
            enemy->sprite->flipX = dx >> 31;
            enemy->dir = dx < 0 ? 6 : 2;
        }
        else
        {
            /* dy >= 0: down (direction 4, sprite row 2), else up (0) */
            enemy->sprite->anim = dy >= 0 ? DIR4_DOWN : DIR4_UP;
            down = dy >= 0 ? 4 : 0;
            enemy->dir = down;
        }

        enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + STARKISS_ANIM_KISS, 0);
        enemy->state = OBJ_STATE_PLAY;
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        steps->now = starkiss_release_heart;
    }
}

/* At the end of the animation the heart (its body) appears in front of it and starts to circle. */
static void starkiss_release_heart(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct Enemy *body = (struct Enemy *)enemy->body;

    if (!enemy->sprite->animDone)
        return;

    starkiss_place_heart(body);

    switch (DIV(enemy->dir, 2))
    {
    case DIR4_UP:
        body->place(enemy->posX, enemy->posY - enemy->boxDepth, enemy->posZ + enemy->zOffset + 8 * ONE_PIXEL,
                    1, 0);
        break;
    case DIR4_RIGHT:
        body->place(enemy->posX + 10 * ONE_PIXEL, enemy->posY, enemy->posZ + enemy->zOffset + 8 * ONE_PIXEL,
                    1, 0);
        break;
    case DIR4_DOWN:
        body->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset + 8 * ONE_PIXEL, 1, 0);
        break;
    case DIR4_LEFT:
        body->place(enemy->posX - 10 * ONE_PIXEL, enemy->posY, enemy->posZ + enemy->zOffset + 8 * ONE_PIXEL,
                    1, 0);
        break;
    }

    body->set_active(1);
    body->set_visible(1);
    body->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));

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
    body->stretchXStep = 192;
    body->stretchYStep = 0x140;

    ai->waitTimer = *(params->swingTime + ai->index);
    enemy->set_dir_anim(gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8] + STARKISS_ANIM_BOB, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;
    steps->now = starkiss_swing_heart;
}

/* The heart circles on an ellipse that grows and shrinks, and the middle of the ellipse follows the bro. When
 * it has hit one, or after swingTime, it goes back up; without an active bro the enemy just waits. */
static void starkiss_swing_heart(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    bool relative = false;
    struct FieldObjAi *ai = &enemy->ai;
    const struct StarkissParams *params = enemy->ai.tables[AI_PARAMS];
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    struct FieldObj *body = enemy->body;
    struct FieldObj *bro;
    u8 broIndex;
    u16 speed;
    s32 targetZ;
    s32 rateX;
    s32 rateY;

    /* no active brother: wait, then settle */
    if (!room->find_able_bro(&broIndex))
    {
        enemy->ai.waitTimer = *(wander->wait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = starkiss_start_wander;

        return;
    }

    bro = *(room->entries + broIndex);

    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (objs_overlap_x_1(body, bro) && objs_overlap_y_1(body, bro) && bro->action == BRO_HAMMER_SWING)
    {
        body->stretchXStep = 0x500;
        body->stretchYStep = 0x500;
        body->stoppedByTiles = 0;
        steps->now = starkiss_star_rise;
    }
    else
    {
        /* target height and speed depend on whether a brother is in state 4 */
        if (room->front->action != BRO_SWIM && room->back->action != BRO_SWIM)
        {
            targetZ = room->front->posZ + room->front->zOffset + 41 * ONE_PIXEL;
            speed = *(params->returnSpeed + ai->index);
        }
        else
        {
            targetZ = room->front->posZ + room->front->zOffset;
            speed = *(params->swingSpeed + ai->index);
        }

        /* the radius rates follow the speed and keep their sign */
        rateX = speed;
        if (body->scaleXStep < 0)
            rateX = -rateX;
        body->scaleXStep = rateX;
        rateY = speed + 128;

        if (body->scaleYStep < 0)
            rateY = -rateY;
        body->scaleYStep = rateY;

        /* the angle along the longer axis to the brother turns faster */
        if (abs(bro->posX - body->posX) >= abs(bro->posY - body->posY))
        {
            body->stretchXStep = 0x140;
            body->stretchYStep = 192;
        }
        else
        {
            body->stretchXStep = 192;
            body->stretchYStep = 0x140;
        }

        enemy_start_move_xyz(body, bro->posX, bro->posY, targetZ, speed, relative);

        /* move the centre along, then place the body on the ellipse around it */
        body->moveStepX = body->speedX;
        body->moveStepY = body->speedY;
        body->gravity = body->moveStepZ << 1;
        body->pivotX += body->moveStepX;
        body->pivotY += body->moveStepY;
        body->pivotZ += body->gravity;

        s32 cosX = gCosineTable[(body->rotationOffset / 256) & 0xFF] / 64;
        s32 sinY = gSineTable[(body->rotationTarget / 256) & 0xFF] / 64;

        body->posX = body->pivotX + cosX * DIV(body->arcPos, 256);
        body->posY = body->pivotY + sinY * DIV(body->arcAngle, 256);

        body->zOffset += body->gravity;
        body->rotationOffset = (((body->rotationOffset + body->stretchXStep) / 256) & 0xFF) << 8;
        body->rotationTarget = (((body->rotationTarget + body->stretchYStep) / 256) & 0xFF) << 8;

        /* the radii bounce between 0 and 22 * speed */
        body->arcPos += body->scaleXStep;
        if (body->arcPos < 0 || body->arcPos > speed * 22)
            body->scaleXMode = 1;

        body->arcAngle += body->scaleYStep;
        if (body->arcAngle < 0 || body->arcAngle > speed * 22)
            body->scaleYMode = 1;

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
            body->set_visible(0);
            enemy->allowsActions = 1;
            steps->now = starkiss_start_wander;
        }

        body->speedX = body->posX - body->prev.posX;
        body->speedY = body->posY - body->prev.posY;

        /* when the swing timer runs out: recentre the swing, reset radii, angles and rates */
        if (--ai->waitTimer != 0)
            return;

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
        steps->now = starkiss_star_rise;
    }
}

/* The heart circles upwards around a fixed centre with a growing radius and disappears at a height of 320
 * pixels. */
static void starkiss_star_rise(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    struct FieldObj *body = enemy->body;
    s32 cos = gCosineTable[(body->rotationOffset / 256) & 0xFF] / 64;
    s32 sin = gSineTable[(body->rotationTarget / 256) & 0xFF] / 64;
    u16 step;

    body->posX = body->pivotX + cos * DIV(body->arcPos, 256);
    body->posY = body->pivotY + sin * DIV(body->arcAngle, 256);
    step = *(((const struct StarkissParams *)body->ai.tables[AI_PARAMS])->shrinkStep + body->ai.index);
    body->zOffset += step;
    body->scaleXStep = step;
    body->scaleYStep = step + 128;
    body->arcPos += body->scaleXStep;
    if (body->arcPos < 0 || body->arcPos > step + 12 * ONE_PIXEL)
        body->arcPos = step + 12 * ONE_PIXEL;

    body->arcAngle += body->scaleYStep;
    if (body->arcAngle < 0 || body->arcAngle > step + 12 * ONE_PIXEL)
        body->arcAngle = step + 12 * ONE_PIXEL;

    body->rotationOffset += body->stretchXStep;
    if (body->rotationOffset > 255 * ONE_PIXEL)
        body->rotationOffset = 0;

    body->rotationTarget += body->stretchYStep;
    if (body->rotationTarget > 255 * ONE_PIXEL)
        body->rotationTarget = 0;

    body->speedX = body->posX - body->prev.posX;
    body->speedY = body->posY - body->prev.posY;

    if (body->zOffset >= 20 * ONE_CELL)
    {
        body->set_active(0);
        body->set_visible(0);
        enemy->allowsActions = 1;
        steps->now = starkiss_start_wander;
    }
}

/* Puts the heart next to the Starkiss, on the side it faces. */
static void starkiss_place_heart(struct Enemy *heart)
{
    struct FieldObj *enemy = heart->body;

    switch (gFrameAttrTable[(enemy->dirMode << 4) + enemy->dir + 8])
    {
    case DIR4_UP:
        heart->place(enemy->posX, enemy->posY - heart->boxDepth, enemy->posZ + enemy->zOffset + 9 * ONE_PIXEL,
                     1, 0);
        break;
    case DIR4_RIGHT:
        heart->place(enemy->posX + 10 * ONE_PIXEL, enemy->posY + 5 * ONE_PIXEL,
                     enemy->posZ + enemy->zOffset + 15 * ONE_PIXEL, 1, 0);
        break;
    case DIR4_DOWN:
        heart->place(enemy->posX, enemy->posY + 3 * ONE_PIXEL, enemy->posZ + enemy->zOffset + 9 * ONE_PIXEL,
                     1, 0);
        break;
    case DIR4_LEFT:
        heart->place(enemy->posX - 10 * ONE_PIXEL, enemy->posY + 5 * ONE_PIXEL,
                     enemy->posZ + enemy->zOffset + 15 * ONE_PIXEL, 1, 0);
        break;
    }
}

/* Behaviour 37: a Starkiss; its body is the heart it blows. */
void starkiss_start(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;

    enemy->body->allowsActions = 0;
    enemy_load_wander_raw(enemy);
    starkiss_reset_heart(enemy->body);
    enemy->ai.timer = 0;
    enemy->hidesBodyForBattle = 1;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = starkiss_start_wander;
}

/* Puts the heart away and sets how it meets the map. */
static void starkiss_reset_heart(struct FieldObj *body)
{
    body->set_active(0);
    body->set_visible(0);
    body->airborne = 0;
    body->followsFloor = 0;
    body->stoppedByTiles = 1;
    body->activeOffscreen = 1;
    body->shadowKind = SHADOW_SMALL;
    body->hasShadow = 1;
    sprite_set_anim(body->sprite, STARKISS_ANIM_HEART, -1, NULL, 0);
}

/* Whether the active bro is in the enemy's sight. */
static bool starkiss_sees_bro(struct Room *room, struct Enemy *enemy)
{
    s16 box[BOX_SIZE];
    u8 broIndex;
    struct FieldObj *bro;

    if (!room->find_able_bro(&broIndex))
        return false;

    bro = *(room->entries + broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);
    return obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]) != 0;
}
