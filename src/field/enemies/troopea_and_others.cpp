/* The Troopea, Paratroopea, Sharpea, Lakipea, Parabeanie, Tanoomba and Bob-omb on the map. */

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_sprites.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

/* The animations; the first ones are walking or flying, one for each side. */
enum TroopeaAnim
{
    TROOPEA_ANIM_HIDE = 3, /* in its shell */
    TROOPEA_ANIM_SPIN = 4,
    TROOPEA_ANIM_COME_OUT = 5
};

#define PARATROOPEA_ANIM_FALL 4 /* one for each side */
#define SHARPEA_ANIM_BALL     3
#define LAKIPEA_ANIM_THROW    4 /* one for each side */
#define PARABEANIE_ANIM_AIM   4 /* one for each side */
#define TANOOMBA_ANIM_WHIRL   3
#define BOB_OMB_ANIM_WALK     0
#define BOB_OMB_ANIM_LIT      4

/* FieldObjAi flags of a Sharpea: it rushes; it has landed in a hole, and its Lakipea gets it back */
#define SHARPEA_RUSHING(ai) ((ai)->bit4)
#define SHARPEA_IN_HOLE(ai) ((ai)->bit5)

/* FieldObjAi flag of a Parabeanie: it dives at a bro */
#define PARABEANIE_DIVING(ai) ((ai)->bit4)

/* FieldObjAi flag of a Tanoomba: this burst of its chase is a dash, not a walk */
#define TANOOMBA_DASHES(ai) ((ai)->bit4)

/* FieldObjAi flag of a Bob-omb: its fuse burns */
#define BOB_OMB_LIT(ai) ((ai)->bit4)

/* The rooms where paratroopea_strike treats the walls in a way of its own: in the northeast and southeast of
 * the fields, the others in Joke's End */
#define ROOM_NE_BEANBEAN 129

#define ROOM_SE_BEANBEAN 131

/* The way of stepX and stepY in the direction the enemy looks in; returns that direction. */
static u8 facing_offset(FieldObj *enemy, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        *dx = 0;
        *dy = -stepY;
        return 0;

    case DIR8_UP_RIGHT:
        *dx = stepX;
        *dy = -stepY;
        return 1;

    case DIR8_RIGHT:
        *dx = stepX;
        *dy = 0;
        return 2;

    case DIR8_DOWN_RIGHT:
        *dx = stepX;
        *dy = stepY;
        return 3;

    case DIR8_DOWN:
        *dx = 0;
        *dy = stepY;
        return 4;

    case DIR8_DOWN_LEFT:
        *dx = -stepX;
        *dy = stepY;
        return 5;

    case DIR8_LEFT:
        *dx = -stepX;
        *dy = 0;
        return 6;

    case DIR8_UP_LEFT:
        *dx = -stepX;
        *dy = -stepY;
        return 7;
    }

    return 0xFF;
}

static void troopea_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_notice(Room *room, Enemy *enemy, EnemySteps *steps);

static void paratroopea_run(Room *room, Enemy *enemy);
static void paratroopea_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_start_rise(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_start_strike(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_strike(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_start_fall(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_start_climb(Room *room, Enemy *enemy, EnemySteps *steps);

static bool enemy_bro_in_sight(Room *room, Enemy *enemy);
static bool paratroopea_can_land(Room *room, FieldObj *enemy, s32 floor, s32 underside, s32 top);
static void sharpea_fly(Room *room, Enemy *enemy, EnemySteps *steps);
static void sharpea_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void sharpea_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void sharpea_start_rush(Room *room, Enemy *enemy, EnemySteps *steps);
static void sharpea_rush(Room *room, Enemy *enemy, EnemySteps *steps);

static void lakipea_run(Room *room, Enemy *enemy);
static void lakipea_wait_throw(Room *room, Enemy *enemy, EnemySteps *steps);
static void lakipea_throw_sharpea(Room *room, Enemy *enemy, EnemySteps *steps);
static void lakipea_follow_bro(Room *room, Enemy *enemy, EnemySteps *steps);

static void parabeanie_start_aim(Room *room, Enemy *enemy, EnemySteps *steps);
static void parabeanie_dive(Room *room, Enemy *enemy, EnemySteps *steps);
static void tanoomba_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void tanoomba_notice(Room *room, Enemy *enemy, EnemySteps *steps);
static void tanoomba_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void tanoomba_start_return(Room *room, Enemy *enemy, EnemySteps *steps);

static void bob_omb_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_notice(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_charge(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_lost_bro(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_start_return(Room *room, Enemy *enemy, EnemySteps *steps);

static void troopea_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_start_dash(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_dash(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_leave_shell(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_leave_shell_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void troopea_return(Room *room, Enemy *enemy, EnemySteps *steps);
static bool troopea_sees_bro(Room *room, FieldObj *enemy, FieldObj **out);

static void paratroopea_rise(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_fall(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_climb(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_return(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_sit(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_sit_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void paratroopea_take_off_rise(Room *room, Enemy *enemy, EnemySteps *steps);

static void sharpea_thrown_start(Room *room, Enemy *enemy);
static void sharpea_held(Room *room, Enemy *enemy);
static bool sharpea_behind_barrier(FieldObj *enemy, FieldObj *bro);
static void lakipea_pick_mood(FieldObj *enemy);
static void parabeanie_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void parabeanie_start_return(Room *room, Enemy *enemy, EnemySteps *steps);
static void parabeanie_return(Room *room, Enemy *enemy, EnemySteps *steps);

static void tanoomba_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps);
static void tanoomba_return(Room *room, Enemy *enemy, EnemySteps *steps);
static bool tanoomba_sees_bro(Room *room, FieldObj *enemy, FieldObj **out);
static void bob_omb_start_swell(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_swell(Room *room, Enemy *enemy, EnemySteps *steps);
static void bob_omb_return(Room *room, Enemy *enemy, EnemySteps *steps);

/* ==========================================================================
 * The Troopea: wandering and noticing the bros
 * ========================================================================== */

/* Starts a wandering move near the bro. */
static void troopea_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;

    u16 speed = *(wander->speed + rand_below(4, mt19937_next()));
    u16 dist = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, room->target_bro(), dist, speed, wander->stepChance[0],
                    wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = troopea_wander;
}

/* Wanders and looks for the active bro every lookInterval frames, in its sight and, if it has one, in its
 * zone. */
static void troopea_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const TroopeaParams *params = ai->tables[AI_PARAMS];

    if (ai->timer == 0)
    {
        FieldObj *bro;

        if (troopea_sees_bro(room, enemy, &bro))
        {
            s16 box[BOX_SIZE];
            const GuardSensor *sensor = ai->tables[AI_SENSOR];

            /* without a zone the Troopea notices the bro at once */
            if (sensor->hasZone == 0)
            {
                steps->now = troopea_notice;
                return;
            }

            enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, GUARD_ZONE);

            /* a bro inside the zone is noticed */
            if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            {
                steps->now = troopea_notice;
                return;
            }
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    /* no move left: a random wait, then a new wander */
    if (!enemy_move_step_2(enemy))
    {
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = troopea_start_wander;
    }
}

/* Has seen a bro: picks one of the four moods and starts to go into its shell. */
static void troopea_notice(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const TroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(params->noticeAnimSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    sprite_set_anim(enemy->sprite, TROOPEA_ANIM_HIDE, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->sprite->endMode = ANIM_HOLD_LAST;

    steps->now = troopea_notice_wait;
}

/* In its shell: waits noticeTime frames, then dashes. */
static void troopea_ready_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const TroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->sprite->animSpeed = *(params->noticeAnimSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;
    sprite_set_anim(enemy->sprite, TROOPEA_ANIM_SPIN, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);

    s16 time = *(params->noticeTime + enemy->ai.index);
    enemy->ai.waitTimer = time;
    steps->now = enemy_wait;
    steps->afterWait = troopea_start_dash;
}

/* Walks back to its home. */
static void troopea_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const TroopeaParams *params = ai->tables[AI_PARAMS];

    enemy->heading = ((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                         ? (vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;

    enemy->set_dir_anim(
        DIV(((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                ? ((vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2),
        0);

    u32 speed = *(params->homeSpeed + ai->index);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = troopea_return;
}

/* ==========================================================================
 * The Paratroopea: hovering and wandering
 * ========================================================================== */

/* Behavior 24: a Paratroopea or Scaratroopea. One with onGround starts sitting on the ground. */
void paratroopea_start(Room *room, Enemy *enemy)
{
    const ParatroopeaParams *params = enemy->ai.tables[AI_PARAMS];
    const ParatroopeaSensor *sensor = enemy->ai.tables[AI_SENSOR];

    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);

    /* hover base: ground z plus the current height above it */
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->ai.timer = 0;

    if (sensor->onGround == 1)
    {
        enemy->ai.state = enemy_run;
        enemy->ai.steps.now = paratroopea_sit;
    }
    else
    {
        enemy->ai.state = paratroopea_run;
        enemy->ai.steps.now = paratroopea_start_wander;
    }
}

/* Runs the current step and lets the Paratroopea hover and bob, except while it strikes, falls or climbs. */
static void paratroopea_run(Room *room, Enemy *enemy)
{
    const ParatroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    EnemyStep current = enemy->ai.steps.now;
    if (current != paratroopea_start_fall && current != paratroopea_fall &&
        current != paratroopea_start_rise && current != paratroopea_rise &&
        current != paratroopea_start_strike && current != paratroopea_strike &&
        current != paratroopea_start_climb && current != paratroopea_climb)
    {
        u8 amplitude = params->hover.bobAmp;

        /* the body bobs up and down: a sine wave with the amplitude from the params */
        enemy->zOffset = (enemy->pivotZ - enemy->posZ) + amplitude * (gSineTable[enemy->arcPos & 0xFF] / 64);
        enemy->arcPos = ((enemy->arcStep * enemy->sprite->animSpeed + 8) / 16 + enemy->arcPos) & 0xFF;
        u16 height = params->hover.height;
        u16 speed = params->hover.speed;

        /* the hover height: the pivot moves toward it by speed, from above or below */
        s32 targetHeight = height * ONE_CELL;
        if (enemy->pivotZ - enemy->posZ > targetHeight)
        {
            enemy->pivotZ -= speed;
            if (enemy->pivotZ - enemy->posZ <= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
        else if (enemy->pivotZ - enemy->posZ < targetHeight)
        {
            enemy->pivotZ += speed;
            if (enemy->pivotZ - enemy->posZ >= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
    }
}

static void paratroopea_pick_way(Room *room, FieldObjWander *wander, Enemy *enemy)
{
    FieldObj *bro = room->target_bro();
    u16 speed = *(wander->speed + rand_below(4, mt19937_next()));
    u16 dist = *(wander->length + rand_below(2, mt19937_next()));

    enemy_wander_to(room, enemy, bro, dist, speed, wander->stepChance[0], wander->stepChance[1],
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
}

/* Starts a wandering move near the bro. */
static void paratroopea_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;

    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);

    paratroopea_pick_way(room, wander, enemy);
    steps->now = paratroopea_wander;
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is attacked. */
static void paratroopea_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const ParatroopeaParams *params = ai->tables[AI_PARAMS];

    if (ai->timer == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = paratroopea_start_rise;
            return;
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    if (enemy_move_step_4(enemy))
        return;

    ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
    steps->now = enemy_wait;
    steps->afterWait = paratroopea_start_wander;
}

static void enemy_set_home(FieldObjAi *ai, Enemy *enemy)
{
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;
}

/* ==========================================================================
 * The Paratroopea's attack: rising and striking
 * ========================================================================== */

/* Rises for its attack, to one of four heights above the bro and turned to them. Where it began is kept for
 * the way back. */
static void paratroopea_start_rise(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 relative = true;
    FieldObjAi *ai = &enemy->ai;
    const ParatroopeaParams *params = ai->tables[AI_PARAMS];
    s32 rise;
    FieldObj *bro = room->target_bro();

    /* one of the four heights is drawn at random */
    ai->index = rand_below(4, mt19937_next());
    s32 cells = *(((const ParatroopeaParams *)ai->tables[AI_PARAMS])->riseHeight + ai->index);

    /* the rise counts from the bro's height, or from its own height when it is above */
    s32 broZ = bro->posZ + bro->zOffset;
    s32 enemyZ = enemy->posZ + enemy->zOffset;
    if (enemyZ > broZ)
        rise = cells * ONE_CELL;
    else
        rise = broZ + cells * ONE_CELL - enemyZ;

    /* it rises at the speed of that height */
    enemy_start_move_xyz(enemy, 0, 0, rise,
                         *(((const ParatroopeaParams *)ai->tables[AI_PARAMS])->riseSpeed + ai->index),
                         relative);
    s32 dx = bro->posX - enemy->posX;
    s32 lengthX = abs(dx);

    s32 dy = bro->posY - enemy->posY;
    s32 lengthY = abs(dy);

    /* it turns to the bro along the bigger difference */
    if (lengthX > lengthY)
    {
        if (dx >= 0)
            enemy->dir = DIR8_RIGHT;
        else
            enemy->dir = DIR8_LEFT;
    }
    else if (dy >= 0)
    {
        enemy->dir = DIR8_DOWN;
    }
    else
    {
        enemy->dir = DIR8_UP;
    }

    /* it plays its rising animation */
    enemy->state = OBJ_STATE_PLAY;
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);
    enemy->sprite->animSpeed = *(params->riseAnimSpeed + ai->index);
    enemy_set_home(ai, enemy);
    steps->now = paratroopea_rise;
}

/* Aims at where the bro will be in 16 frames and drops on them. If it is not above the bro it rises again. */
static void paratroopea_start_strike(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ParatroopeaParams *params = ai->tables[AI_PARAMS];
    FieldObj *bro = room->target_bro();

    /* the height it came from is kept for the climb back */
    ai->homeZ = enemy->posZ;
    ai->homeZOffset = enemy->zOffset;

    /* below the bro's height it climbs instead of striking */
    if (enemy->posZ + enemy->zOffset <= bro->posZ + bro->zOffset)
    {
        steps->now = paratroopea_start_climb;
        return;
    }

    /* if it has not yet reached the bro in the direction it faces, it climbs instead */
    switch (DIV(enemy->dir, 2))
    {
    case DIR4_UP:
        if (enemy->posY <= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }

        break;

    case DIR4_RIGHT:
        if (enemy->posX >= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }

        break;

    case DIR4_DOWN:
        if (enemy->posY >= bro->posY)
        {
            steps->now = paratroopea_start_climb;
            return;
        }

        break;

    case DIR4_LEFT:
        if (enemy->posX <= bro->posX)
        {
            steps->now = paratroopea_start_climb;
            return;
        }

        break;
    }

    /* the strike speed of this height */
    u16 speed = *(((const ParatroopeaParams *)ai->tables[AI_PARAMS])->strikeSpeed + ai->index);
    s32 targetX = bro->posX + bro->speedX * 16;
    s32 targetY = bro->posY + bro->speedY * 16;
    s32 dx, dy;
    s32 lengthX;

    /* the dive is aimed at where the bro will be in 16 frames; the ground speed is halved */
    enemy_start_move(enemy, targetX, targetY, speed, MOVE_ABSOLUTE);
    enemy->speedX /= 2;
    enemy->speedY /= 2;
    enemy_start_leap_z(enemy, bro->posZ + bro->zOffset, speed, 0, ai->homeZ + ai->homeZOffset);
    dx = targetX - enemy->posX;

    lengthX = abs(dx);
    dy = targetY - enemy->posY;
    if (lengthX > abs(dy))
    {
        if (dx >= 0)
            enemy->dir = DIR8_RIGHT;
        else
            enemy->dir = DIR8_LEFT;
    }
    else if (dy >= 0)
    {
        enemy->dir = DIR8_DOWN;
    }
    else
    {
        enemy->dir = DIR8_UP;
    }

    /* the animation of the direction it dives in */
    enemy->set_dir_anim(enemy->dir >> 1, 0);
    enemy->sprite->animSpeed = *(params->strikeAnimSpeed + ai->index);
    steps->now = paratroopea_strike;
}

/* Flies down at the bro; at the height of their feet it climbs again. If it bumps into something on the way
 * it may fall to the ground: in the cases below and in the rules above `break` lets it fall and `return` lets
 * it fly on. Which tiles stop it depends on the room. */
static void paratroopea_strike(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 floor;
    s32 underside;
    s32 top;
    MapTile *tile;

    /* the dive is over: it climbs again from this height */
    if (!enemy_leap_z_step(enemy))
    {
        enemy->arcPos = 0;
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        steps->now = paratroopea_start_climb;
        return;
    }

    /* one step of the dive */
    enemy->posX += enemy->speedX;
    enemy->posY += enemy->speedY;

    /* a tile it bumps into: it falls to the ground, or flies on */
    switch (enemy->dir)
    {
    case DIR8_UP:
        /* moving up: only a tile above matters */
        if ((enemy->stop_at_tiles() & OBJ_SIDE_UP) == 0)
            return;

        /* the tile above it */
        tile = enemy->tile_heights(DIV(enemy->posX, ONE_CELL), DIV(enemy->posY, ONE_CELL) - 1, &floor,
                                   &underside, &top);

        /* north-east Beanbean: an open tile makes it fall; empty space at the edges lets it fly on */
        if (room->room == ROOM_NE_BEANBEAN)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->posY >= 629 * ONE_PIXEL)
                    return;
                if (enemy->posX <= 10 * ONE_PIXEL)
                    return;
            }

            if (tile->openTop)
                break;
        }

        /* south-east Beanbean: it falls only where it may land */
        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;

            /* a ledge of this height: it falls near the left edge */
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->posX <= 8 * ONE_CELL)
                break;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->posZ + enemy->zOffset <= 2 * ONE_CELL)
                break;

            /* low, and far down in the room: it falls */
            if (enemy->posY >= 620 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 2 * ONE_CELL)
                break;
            if (enemy->posX >= 412 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 3 * ONE_CELL)
                break;
        }

        else if (room->room == 343 || room->room == 365)
        {
            /* empty space: it flies on */
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->zOffset <= 8 * ONE_PIXEL)
                break;

            /* in room 365: it falls when it is low, else it flies on */
            if (room->room == 365 && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= 12 * ONE_PIXEL)
                    break;

                return;
            }
        }
        else if (room->room == 357 || room->room == 368 || room->room == 369)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;

            /* a ledge of this height: it falls when it is low */
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= 3 * ONE_CELL)
                    break;
            }
            else if (floor == 4 * ONE_CELL && underside == 4 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }
        else if (room->room == 363)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }

        /* any other tile: it falls, unless it is empty space */
        if (((floor == 0 || underside == 0) && (floor != 0 || underside != 0)) || top != ENDLESS_HEIGHT)
            break;

        return;

    /* flying right: the same rules, for the tile on the right */
    case DIR8_RIGHT:
        if ((enemy->stop_at_tiles() & OBJ_SIDE_RIGHT) == 0)
            return;

        /* the tile on the right */
        tile = enemy->tile_heights(DIV(enemy->posX, ONE_CELL) + 1, DIV(enemy->posY, ONE_CELL), &floor,
                                   &underside, &top);

        /* in room 122, far to the right: it flies on */
        if (room->room == 122 && enemy->posX >= 708 * ONE_PIXEL)
            return;

        /* north-east Beanbean, as above */
        if (room->room == ROOM_NE_BEANBEAN)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->posY >= 629 * ONE_PIXEL)
                    return;
                if (enemy->posX <= 10 * ONE_PIXEL)
                    return;
            }

            if (tile->openTop)
                break;
        }

        /* south-east Beanbean: it falls only far right and low */
        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (enemy->posX >= 412 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 3 * ONE_CELL)
                break;
        }

        else if (room->room == 343 || room->room == 365)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->zOffset <= 8 * ONE_PIXEL)
                break;

            if (room->room == 365 && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= 12 * ONE_PIXEL)
                    break;

                return;
            }
        }
        else if (room->room == 357 || room->room == 368 || room->room == 369)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;

            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= 3 * ONE_CELL)
                    break;
            }
            else if (floor == 4 * ONE_CELL && underside == 4 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }
        else if (room->room == 363)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }

        if (((floor == 0 || underside == 0) && (floor != 0 || underside != 0)) || top != ENDLESS_HEIGHT)
            break;

        return;

    /* flying down: the same rules, for the tile below */
    case DIR8_DOWN:
        if ((enemy->stop_at_tiles() & OBJ_SIDE_DOWN) == 0)
            return;

        /* the tile below */
        tile = enemy->tile_heights(DIV(enemy->posX, ONE_CELL), DIV(enemy->posY, ONE_CELL) + 1, &floor,
                                   &underside, &top);

        /* north-east Beanbean, as above */
        if (room->room == ROOM_NE_BEANBEAN)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->posY >= 629 * ONE_PIXEL)
                    return;
                if (enemy->posX <= 10 * ONE_PIXEL)
                    return;
            }

            if (tile->openTop)
                break;
        }

        /* south-east Beanbean, as above */
        if (room->room == ROOM_SE_BEANBEAN)
        {
            /* where it cannot land, it flies on */
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;

            if (enemy->posY >= 620 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 2 * ONE_CELL)
                break;
            if (enemy->posX >= 412 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 3 * ONE_CELL)
                break;
        }

        else if (room->room == 343 || room->room == 365)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->zOffset <= 8 * ONE_PIXEL)
                break;

            if (room->room == 365 && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= 12 * ONE_PIXEL)
                    break;

                return;
            }
        }
        else if (room->room == 357 || room->room == 368 || room->room == 369)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;

            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= 3 * ONE_CELL)
                    break;
            }
            else if (floor == 4 * ONE_CELL && underside == 4 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }
        else if (room->room == 363)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }

        /* a solid tile below, with no ceiling above: it flies on */
        if (((floor != 0 && underside != 0) || (floor == 0 && underside == 0)) && top == ENDLESS_HEIGHT)
            return;

        /* the tiles diagonally below, left and right: a ledge there makes it fly on */
        enemy->tile_heights(DIV(enemy->posX, ONE_CELL) - 1, DIV(enemy->posY, ONE_CELL) + 1, &floor,
                            &underside, &top);
        if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            return;

        enemy->tile_heights(DIV(enemy->posX, ONE_CELL) + 1, DIV(enemy->posY, ONE_CELL) + 1, &floor,
                            &underside, &top);
        if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            return;

        break;

    /* flying left: the same rules, for the tile on the left */
    case DIR8_LEFT:
        if ((enemy->stop_at_tiles() & OBJ_SIDE_LEFT) == 0)
            return;

        /* the tile on the left */
        tile = enemy->tile_heights(DIV(enemy->posX, ONE_CELL) - 1, DIV(enemy->posY, ONE_CELL), &floor,
                                   &underside, &top);

        /* north-east Beanbean, as above */
        if (room->room == ROOM_NE_BEANBEAN)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->posY >= 629 * ONE_PIXEL)
                    return;
                if (enemy->posX <= 10 * ONE_PIXEL)
                    return;
            }

            if (tile->openTop)
                break;
        }

        /* south-east Beanbean, as above */
        if (room->room == ROOM_SE_BEANBEAN)
        {
            if (!paratroopea_can_land(room, enemy, floor, underside, top))
                return;

            /* a ledge of this height: it falls near the left edge, or low down */
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            {
                if (enemy->posX <= 5 * ONE_CELL)
                    break;
                if (enemy->posY >= 620 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 2 * ONE_CELL)
                    break;
                if (enemy->posX >= 412 * ONE_PIXEL && enemy->posZ + enemy->zOffset <= 3 * ONE_CELL)
                    break;
            }
        }

        else if (room->room == 343 || room->room == 365)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT &&
                enemy->zOffset <= 8 * ONE_PIXEL)
                break;

            if (room->room == 365 && floor >= 0 && underside == NO_HEIGHT && top == NO_HEIGHT)
            {
                if (enemy->zOffset <= 12 * ONE_PIXEL)
                    break;

                return;
            }
        }
        else if (room->room == 357 || room->room == 368 || room->room == 369)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;

            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
            {
                /* never reached, the test is the same as the one before */
                if (enemy->zOffset <= 3 * ONE_CELL)
                    break;
            }
            else if (floor == 4 * ONE_CELL && underside == 4 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }
        else if (room->room == 363)
        {
            if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
                return;
            if (floor == 14 * ONE_CELL && underside == 14 * ONE_CELL && top == ENDLESS_HEIGHT)
                break;
        }

        /* other tiles: it falls, unless it is empty space */
        if (((floor == 0 || underside == 0) && (floor != 0 || underside != 0)) || top != ENDLESS_HEIGHT)
            break;

        return;

    default:
        return;
    }

    /* it falls to the ground, then climbs */
    steps->now = paratroopea_start_fall;
    steps->next = paratroopea_start_climb;
}

/* ==========================================================================
 * The Paratroopea: falling, climbing and going home
 * ========================================================================== */

/* Drops onto the bro; it stays on the ground for one of the four waits. */
static void paratroopea_start_fall(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const ParatroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->state = OBJ_STATE_PLAY;
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8] + PARATROOPEA_ANIM_FALL, 0);
    enemy->dropped = 1;
    enemy->sprite->animSpeed = *(params->fallAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer =
        *(((const ParatroopeaParams *)enemy->ai.tables[AI_PARAMS])->fallWait + rand_below(4, mt19937_next()));
    enemy->moveStepZ = ((const ParatroopeaParams *)enemy->ai.tables[AI_PARAMS])->fallSpeed[0];
    enemy->gravity = ((const ParatroopeaParams *)enemy->ai.tables[AI_PARAMS])->fallGravity[0];

    steps->now = paratroopea_fall;
}

/* Climbs to three cells above the floor. */
static void paratroopea_start_climb(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 relative = false;
    s32 floor;
    s32 underside;
    s32 top;

    enemy->tile_heights(enemy->posX / ONE_CELL, enemy->posY / ONE_CELL, &floor, &underside, &top);
    if (top != NO_HEIGHT)
        floor = top;

    u16 speed = *(((const ParatroopeaParams *)enemy->ai.tables[AI_PARAMS])->climbSpeed +
                  rand_below(4, mt19937_next()));
    enemy_start_move_xyz(enemy, enemy->posX, enemy->posY, floor + 3 * ONE_CELL, speed, relative);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);
    steps->now = paratroopea_climb;
}

/* Flies back to its home. */
static void paratroopea_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ParatroopeaParams *params = ai->tables[AI_PARAMS];

    enemy->heading = ((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                         ? (vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_start_move(
        enemy, ai->homeX, ai->homeY,
        *(((const ParatroopeaParams *)ai->tables[AI_PARAMS])->homeSpeed + rand_below(4, mt19937_next())),
        MOVE_ABSOLUTE);

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->set_dir_anim(gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8], 0);
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    steps->now = paratroopea_return;
}

/* Whether the active bro is in the enemy's sight. If it has a zone, a bro in there is not seen. */
static bool enemy_bro_in_sight(Room *room, Enemy *enemy)
{
    u8 broIndex;
    s16 box[BOX_SIZE];

    if (!room->find_able_bro(&broIndex))
        return false;

    FieldObj *bro = *(room->entries + broIndex);

    const ParatroopeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    if (sensor->hasZone)
    {
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return false;
    }

    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);
    if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        return true;

    return false;
}

/* Whether it may come down on the floor that was found: not at a ledge and not left of the room's edge. */
static bool paratroopea_can_land(Room *room, FieldObj *enemy, s32 floor, s32 underside, s32 top)
{
    switch (enemy->dir)
    {
    case DIR8_UP:
        /* a tile with an open top at the floor's level is no place to land */
        if (floor == 0 && underside == 0 && top == ENDLESS_HEIGHT)
            return false;

        /* a two-cell step with nothing above it, near the left edge, is no place to land */
        if (floor == 2 * ONE_CELL && underside == NO_HEIGHT && top == NO_HEIGHT &&
            enemy->posX <= 5 * ONE_CELL)
            return false;

        break;

    case DIR8_RIGHT:
        if (floor == 0 && underside == 0 && top == ENDLESS_HEIGHT)
            return false;

        break;

    case DIR8_DOWN:
        if (floor == 0 && underside == 0 && top == ENDLESS_HEIGHT)
            return false;
        if (floor == 2 * ONE_CELL && underside == NO_HEIGHT && top == NO_HEIGHT &&
            enemy->posX <= 5 * ONE_CELL)
            return false;

        break;

    case DIR8_LEFT:
        /* heading left, a drop with no floor at all is no place to land */
        if (floor == ENDLESS_HEIGHT && underside == NO_HEIGHT && top == NO_HEIGHT)
            return false;
        if (floor == 0 && underside == 0 && top == ENDLESS_HEIGHT)
            return false;
        if (floor == 2 * ONE_CELL && underside == NO_HEIGHT && top == NO_HEIGHT &&
            enemy->posX <= 5 * ONE_CELL)
            return false;

        break;
    }

    return true;
}

/* Turns to the bro and takes off from the ground, up to the height at which it hovers. */
static void paratroopea_take_off(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const ParatroopeaParams *params = enemy->ai.tables[AI_PARAMS];
    FieldObj *bro = room->target_bro();
    u8 anim = DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                      ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                      : -1,
                  2);

    enemy->set_dir_anim(anim, 0);
    enemy->moveDestZ = enemy->posZ + enemy->zOffset + params->hover.height * ONE_CELL;
    enemy->sprite->animSpeed = 16;
    enemy->state = OBJ_STATE_PLAY;
    steps->now = paratroopea_take_off_rise;
}

/* ==========================================================================
 * The Sharpea: held and thrown by the Lakipea
 * ========================================================================== */

/* Behavior 20: a Sharpea that its Lakipea holds until it throws it. Without a Lakipea it is switched off. */
void sharpea_held_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 0;

    const SharpeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    s8 siblingOffset = sensor->sibling;
    if (!(&room->entries[enemy->index])[siblingOffset]->active)
    {
        enemy->set_visible(0);
        enemy->set_active(0);
    }
    else
    {
        enemy->hasShadow = 1;
        enemy->set_visible(0);
        enemy->allowsActions = 0;
        enemy->ai.state = sharpea_held;
        enemy->ai.steps.next = sharpea_fly;
    }
}

/* Flies where the Lakipea threw it, but not behind a barrier or into a wall, and falls to the ground; then
 * it walks on by itself. */
static void sharpea_fly(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s32 floor;
    s32 underside;
    s32 top;

    const SharpeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    s32 nextX = enemy->posX + enemy->speedX;
    s32 nextY = enemy->posY + enemy->speedY;

    if (enemy->moveTime != 0)
    {
        /* it does not cross into a barrier */
        for (u8 i = 0; i < sensor->barrierCount; i++)
        {
            s16 box[BOX_SIZE];

            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SHARPEA_BARRIERS + i * sizeof(TileBox));

            if (!(enemy->posX >= box[BOX_LEFT] * ONE_PIXEL && enemy->posX <= box[BOX_RIGHT] * ONE_PIXEL &&
                  enemy->posY >= box[BOX_TOP] * ONE_PIXEL && enemy->posY <= box[BOX_BOTTOM] * ONE_PIXEL) &&
                (nextX >= box[BOX_LEFT] * ONE_PIXEL && nextX <= box[BOX_RIGHT] * ONE_PIXEL &&
                 nextY >= box[BOX_TOP] * ONE_PIXEL && nextY <= box[BOX_BOTTOM] * ONE_PIXEL))
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->moveTime = 0;
            }
        }
    }

    /* the corner of its box that goes ahead */
    s32 halfWidth = DIV(enemy->boxWidth, 2);
    s32 cornerDx = enemy->speedX > 0 ? halfWidth : enemy->speedX < 0 ? -halfWidth : 0;
    s32 cornerDy = enemy->speedY > 0 ? 0 : -enemy->boxDepth;

    s32 cornerX = enemy->posX + enemy->speedX + cornerDx;
    s32 cornerY = enemy->posY + enemy->speedY + cornerDy;

    /* a wall at the front corner stops the flight */
    if ((enemy->speedX | enemy->speedY) != 0 &&
        enemy->map->map_tile_heights(cornerX, cornerY, &floor, &underside, &top, false, true)->openTop)
    {
        enemy->speedX = 0;
        enemy->speedY = 0;
    }

    /* one step of the flight */
    enemy_move_step_5(enemy);

    /* it has landed: it walks on by itself */
    if (!enemy_leap_z_step(enemy))
    {
        enemy->followsFloor = 1;
        enemy->activeOffscreen = 0;
        enemy->set_dir_anim(0, 0);
        sharpea_start_wander(room, enemy, steps);
    }
}

/* Starts a wandering move near the bro once it is on the ground. */
static void sharpea_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s32 floor;
    s32 underside;
    s32 top;

    if (enemy->tile_heights(enemy->posX / ONE_CELL, enemy->posY / ONE_CELL, &floor, &underside, &top)
            ->openTop != 0)
    {
        SHARPEA_IN_HOLE(&enemy->ai) = 1;
        return;
    }

    enemy->state = OBJ_STATE_TURN_PLAY;
    paratroopea_pick_way(room, wander, enemy);
    steps->now = sharpea_wander;
}

/* Wanders, turns round at a barrier and rushes at a bro in sight. */
static void sharpea_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const SharpeaParams *params = ai->tables[AI_PARAMS];
    const SharpeaSensor *sensor = ai->tables[AI_SENSOR];
    s16 box[BOX_SIZE];

    /* a barrier ahead: it turns round and wanders on */
    if (sensor->hasBarriers != 0)
    {
        s32 nextX = enemy->posX + enemy->speedX;
        s32 nextY = enemy->posY + enemy->speedY;
        s32 halfWidth = DIV(enemy->boxWidth, 2);

        for (u8 i = 0; i < sensor->barrierCount; i++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SHARPEA_BARRIERS + i * sizeof(TileBox));

            /* the next step would enter a barrier */
            if (nextX >= box[BOX_LEFT] * ONE_PIXEL && nextX <= box[BOX_RIGHT] * ONE_PIXEL &&
                nextY >= box[BOX_TOP] * ONE_PIXEL && nextY <= box[BOX_BOTTOM] * ONE_PIXEL)
            {
                enemy->posX -= enemy->speedX;
                enemy->posY -= enemy->speedY;
                enemy->speedX = -enemy->speedX;
                enemy->speedY = -enemy->speedY;
                steps->now = sharpea_start_wander;
                return;
            }
        }
    }

    FieldObj *bro = room->target_bro();

    /* every lookInterval frames it looks for a bro in its sight */
    if (ai->timer == 0)
    {
        /* it looks through its sight box for the bro */
        enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            /* a bro in sight, behind a barrier: it waits, then wanders on */
            if (sensor->hasBarriers != 0 && sharpea_behind_barrier(enemy, bro))
            {
                ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }

            /* otherwise it rushes at the bro */
            steps->now = sharpea_start_rush;
            return;
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    /* the wander step is over: it waits, then wanders again */
    if (!enemy_move_step_2(enemy))
    {
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* Picks the height and the speed of its rush and turns to the bro. */
static void sharpea_start_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    SHARPEA_RUSHING(&enemy->ai) = 0;
    enemy->followsFloor = 0;
    enemy->hasShadow = 1;
    enemy->ai.index = rand_below(4, mt19937_next());

    u16 mood = enemy->ai.index;
    const SharpeaParams *params = enemy->ai.tables[AI_PARAMS];
    u16 speed = *(params->riseSpeed + mood);
    enemy_start_leap_z(enemy, enemy->posZ + enemy->zOffset + *(params->riseHeight + mood), speed, 0, 0);

    FieldObj *bro = room->target_bro();
    enemy->set_dir_anim(
        (((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
             ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
             : -1) /
            2,
        7);

    enemy->state = OBJ_STATE_STILL;
    steps->now = sharpea_rush;
}

/* Rushes at the active bro until it has arrived or a barrier is between them. */
static void sharpea_rush(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const SharpeaParams *params = ai->tables[AI_PARAMS];
    const SharpeaSensor *sensor = ai->tables[AI_SENSOR];

    /* the first frame: it turns to the bro and sets off */
    if (!SHARPEA_RUSHING(ai))
    {
        if (enemy_leap_z_step(enemy))
            return;

        FieldObj *bro = room->target_bro();
        enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                             ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                             : NO_HEADING;
        enemy->state = OBJ_STATE_TURN_WALK;

        /* with barriers on this level, a bro may be behind one */
        u16 behindBarrier = sensor->hasBarriers;
        if (behindBarrier != 0)
        {
            enemy->followsFloor = 1;

            behindBarrier = sharpea_behind_barrier(enemy, bro);
            if (behindBarrier != 0)
            {
                ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
                steps->now = enemy_wait;
                steps->afterWait = sharpea_start_wander;
                return;
            }

            /* the speed and animation of the rush */
            enemy->sprite->animSpeed = *(params->rushAnimSpeed + ai->index);
            u16 speed = *(params->rushSpeed + ai->index);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, behindBarrier);
        }
        else
        {
            enemy->sprite->animSpeed = *(params->rushAnimSpeed + ai->index);
            u16 speed = *(params->rushSpeed + ai->index);
            enemy_start_move(enemy, bro->posX, bro->posY, speed, behindBarrier);
        }

        SHARPEA_RUSHING(ai) = 1;
    }
    else if (!enemy_move_step_5(enemy))
    {
        /* the rush is over: it waits, then wanders on */
        ai->waitTimer = *(params->wait + ai->index);
        steps->now = enemy_wait;
        steps->afterWait = sharpea_start_wander;
    }
}

/* ==========================================================================
 * The Lakipea: hovering and throwing
 * ========================================================================== */

/* Behavior 18: a Lakipea. It holds the first of its Sharpeas, the others are switched off. */
void lakipea_start(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    const LakipeaParams *params = ai->tables[AI_PARAMS];
    const LakipeaSensor *sensor = ai->tables[AI_SENSOR];

    enemy->startsWithBody = 1;

    for (u8 i = 1; i < sensor->others + 1; i++)
    {
        Enemy *sharpea = (&room->enemies[enemy->index])[i];

        sharpea->startsWithBody = 0;
        sharpea->set_visible(0);
        sharpea->set_active(0);
    }

    ai->index = rand_below(4, mt19937_next());
    ai->waitTimer = *(params->wait + ai->index);

    enemy->moveStepX = enemy->moveSpeed = *(params->followSpeed + ai->index);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->activeOffscreen = 1;
    enemy->airborne = 1;

    ai->state = lakipea_run;
    ai->steps.now = lakipea_wait_throw;
    ai->steps.extra = lakipea_follow_bro;
}

/* Runs the current step and lets the Lakipea hover and bob; the Sharpea it holds moves along. */
static void lakipea_run(Room *room, Enemy *enemy)
{
    FieldObjAi *ai = &enemy->ai;
    const LakipeaParams *params = enemy->ai.tables[AI_PARAMS];
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;

    /* the extra step runs first, then the hover */
    room->find_able_bro(&broIndex);
    EnemyStep *beside = &ai->steps.extra;
    (*beside)(room, enemy, &ai->steps);

    /* the Lakipea bobs up and down while it hovers */
    u8 amplitude = params->hover.bobAmp;
    enemy->zOffset = (enemy->pivotZ - enemy->posZ) + amplitude * (gSineTable[enemy->arcPos & 0xFF] / 64);
    enemy->arcPos = ((enemy->arcStep * enemy->sprite->animSpeed + 8) / 16 + enemy->arcPos) & 0xFF;

    /* over a tile that is not open at the top it moves to the hover height */
    if (!enemy->map->map_tile_heights(enemy->posX, enemy->posY, &floor, &underside, &top, false, true)
             ->openTop)
    {
        u16 height = params->hover.height;
        u16 speed = params->hover.speed;
        s32 targetHeight = height * ONE_CELL;

        if (enemy->pivotZ - enemy->posZ > targetHeight)
        {
            enemy->pivotZ -= speed;
            if (enemy->pivotZ - enemy->posZ <= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
        else if (enemy->pivotZ - enemy->posZ < targetHeight)
        {
            enemy->pivotZ += speed;
            if (enemy->pivotZ - enemy->posZ >= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
    }

    /* each Sharpea it holds is looked at */
    for (u8 i = 1; i < ((const LakipeaSensor *)enemy->ai.tables[AI_SENSOR])->others + 1; i++)
    {
        Enemy *sharpea = (&room->enemies[enemy->index])[i];

        if (SHARPEA_IN_HOLE(&sharpea->ai))
        {
            /* it has landed in a hole: the Lakipea has it again */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            sharpea->set_visible(0);
            sharpea->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->behaves = 0;
            SHARPEA_IN_HOLE(&sharpea->ai) = 0;
        }
        else if (sharpea->active && sharpea->visible &&
                 (sharpea->disabled || sharpea->blinkMode == BLINK_FASTER))
        {
            /* it has been beaten */
            sharpea->ai.state = sharpea_held;
            sharpea->blinkMode = 0;
            sharpea->set_visible(0);
            sharpea->set_active(0);
            sharpea->place(enemy->posX, enemy->posY, enemy->posZ + enemy->zOffset, 1, 0);
            sharpea->solidToBros = 0;
            sharpea->touchable = 0;
            sharpea->stoppedByBros = 0;
            sharpea->behaves = 0;
        }
    }

    /* then the main step runs */
    ai->steps.now(room, enemy, &ai->steps);
}

/* Waits, then plays the throw. */
static void lakipea_wait_throw(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const LakipeaParams *params = enemy->ai.tables[AI_PARAMS];

    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->endMode = ANIM_HOLD_LAST; /* play the animation once */
        enemy->sprite->animSpeed = *(params->sendAnimSpeed + enemy->ai.index);
        enemy->set_dir_anim(DIV(enemy->dir, 2) + LAKIPEA_ANIM_THROW, 0);
        steps->now = lakipea_throw_sharpea;
    }
}

/* The Lakipea throws a Sharpea it holds at a free spot in front of a bro in reach. Neither the bro nor the
 * Lakipea may stand behind a barrier, and the spot must be clear. */
static void lakipea_throw_sharpea(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const LakipeaParams *params = enemy->ai.tables[AI_PARAMS];
    const LakipeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    s16 box[BOX_SIZE];
    u8 i;
    s32 rise = 3 * ONE_PIXEL / 2;

    /* the throw comes at the end of the animation */
    if (enemy->sprite->animTime < 96)
        return;

    /* the bro must stand in the reach of the Lakipea */
    FieldObj *bro = room->target_bro();
    enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U8, LAKIPEA_SEND_BOX + ai->index);
    if (obj_reaches(box, enemy, bro, BOX_ANY_HEIGHT, BOX_ANY_HEIGHT) == 0)
        return;

    /* neither the bro nor the Lakipea stands behind a barrier */
    for (i = 0; i < sensor->barrierCount; i++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, LAKIPEA_BARRIERS + i * sizeof(TileBox));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return;
        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
            return;
    }

    /* no throw yet: the timer stays 0 until a Sharpea is sent */
    ai->timer = 0;

    u8 limit = ((const LakipeaSensor *)enemy->ai.tables[AI_SENSOR])->others + 1;

    /* the Sharpeas of this Lakipea are tried in turn */
    for (i = 1; i < limit; i++)
    {
        s32 top;
        s32 underside;
        s32 floor;
        s8 cellsY;
        s8 cellsX;
        s32 dy;
        s32 dx;
        Enemy *sharpea = (&room->enemies[enemy->index])[i];

        /* a Sharpea that is still out, or blinking, is skipped */
        if (sharpea->active || sharpea->visible)
            continue;
        if (sharpea->blinkMode == BLINK_SLOWER)
            continue;
        if (sharpea->blinkMode == BLINK_FASTER)
            continue;

        /* the side the bro faces decides where the Sharpea lands */
        switch (facing_offset(bro, &dx, &dy, 2 * ONE_CELL, 2 * ONE_CELL))
        {
        case DIR8_UP:
            cellsX = 0;
            cellsY = -1;
            break;

        case DIR8_UP_RIGHT:
            cellsX = 1;
            cellsY = -1;
            break;

        case DIR8_RIGHT:
            cellsX = 1;
            cellsY = 0;
            break;

        case DIR8_DOWN_RIGHT:
            cellsX = 1;
            cellsY = 1;
            break;

        case DIR8_DOWN:
            cellsX = 0;
            cellsY = 1;
            break;

        case DIR8_DOWN_LEFT:
            cellsX = -1;
            cellsY = 1;
            break;

        case DIR8_LEFT:
            cellsX = -1;
            cellsY = 0;
            break;

        case DIR8_UP_LEFT:
            cellsX = -1;
            cellsY = -1;
            break;

        default:
            cellsX = 0;
            cellsY = 0;
            break;
        }

        /* a moving bro: the spot is four times as far ahead */
        if (bro->speedX != 0)
            dx *= 4;
        if (bro->speedY != 0)
            dy *= 4;

        /* the ground at the spot in front of the bro */
        MapTile *tile = enemy->map->map_tile_heights(bro->posX + dx, bro->posY + dy, &floor, &underside, &top,
                                                     false, true);

        /* the spot must be free of bodies and of open tiles */
        if (enemy_body_blocked(room, sharpea, bro->posX + dx, bro->posY + dy, 0, 1, NULL))
            return;
        if (tile->openTop)
            return;

        /* the tile toward the bro must not be open at the top */
        tile = enemy->tile_heights(bro->posX / ONE_CELL + cellsX, enemy->posY / ONE_CELL + cellsY, &floor,
                                   &underside, &top);
        if (tile->openTop)
            return;

        /* neither the spot nor the middle of the way to it lies behind a barrier */
        s32 x = bro->posX + dx;
        s32 y = bro->posY + dy;

        for (u8 barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, LAKIPEA_BARRIERS + barrier * sizeof(TileBox));
            if (x >= box[BOX_LEFT] * ONE_PIXEL && x <= box[BOX_RIGHT] * ONE_PIXEL &&
                y >= box[BOX_TOP] * ONE_PIXEL && y <= box[BOX_BOTTOM] * ONE_PIXEL)
                return;
        }

        x = bro->posX + DIV(dx, 2);
        y = bro->posY + DIV(dy, 2);

        for (u8 barrier = 0; barrier < sensor->barrierCount; barrier++)
        {
            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, LAKIPEA_BARRIERS + barrier * sizeof(TileBox));
            if (x >= box[BOX_LEFT] * ONE_PIXEL && x <= box[BOX_RIGHT] * ONE_PIXEL &&
                y >= box[BOX_TOP] * ONE_PIXEL && y <= box[BOX_BOTTOM] * ONE_PIXEL)
                return;
        }

        /* the Sharpea appears at the Lakipea and is thrown at the spot */
        sharpea->ai.state = sharpea_thrown_start;
        sharpea->set_active(1);
        sharpea->set_visible(1);
        sharpea->ai.state = sharpea_thrown_start;
        sharpea->followsFloor = 0;
        sharpea->activeOffscreen = 1;
        sharpea->airborne = 0;

        sharpea->place(enemy->posX, enemy->posY + 2 * ONE_PIXEL, enemy->posZ + enemy->zOffset + ONE_CELL, 1,
                       0);
        enemy_start_leap_z(sharpea, sharpea->posZ + sharpea->zOffset + rise, 160, 0, 0);
        ai->timer = i;

        /* the flight to the spot goes at a slow speed */
        s32 speed = 3 * ONE_PIXEL / 2;
        enemy_start_move(sharpea, bro->posX + dx, bro->posY + dy, speed, MOVE_ABSOLUTE);
        sharpea->solidToBros = 1;
        sharpea->touchable = 1;
        sharpea->stoppedByBros = 1;
        sharpea->behaves = 1;
        sharpea->afterBattle = 0;
        sharpea->sprite->hold = 0;

        /* the Sharpea becomes a ball and shows the ball animation */
        sharpea->state = OBJ_STATE_TURN_WALK;
        sprite_set_anim(sharpea->sprite, SHARPEA_ANIM_BALL, 0, NULL, 0);
        sprite_step_anim(sharpea->sprite);
        break;
    }

    /* nothing was thrown: it tries again in the next frame */
    if (ai->timer == 0)
        return;

    /* after a throw it waits, and its animation loops */
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
    ai->waitTimer = *(params->wait + ai->index);
    steps->now = lakipea_wait_throw;
}

/* Unused, an older form of sharpea_fly: moves the Sharpea it has thrown, but not behind a barrier. */
void lakipea_move_thrown(Room *room, Enemy *enemy)
{
    FieldObj *sharpea = (&room->entries[enemy->index])[enemy->ai.timer];
    const LakipeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    s32 nextX = sharpea->posX + sharpea->speedX;
    s32 nextY = sharpea->posY + sharpea->speedY;

    /* the barrier check runs while the Sharpea is on its way */
    if (sharpea->moveTime != 0)
    {
        u8 i;

        for (i = 0; i < sensor->barrierCount; i++)
        {
            s16 box[BOX_SIZE];

            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, LAKIPEA_BARRIERS + i * sizeof(TileBox));

            /* a step into a barrier is undone and the move is stopped */
            if (!(sharpea->posX >= box[BOX_LEFT] * ONE_PIXEL && sharpea->posX <= box[BOX_RIGHT] * ONE_PIXEL &&
                  sharpea->posY >= box[BOX_TOP] * ONE_PIXEL &&
                  sharpea->posY <= box[BOX_BOTTOM] * ONE_PIXEL) &&
                (nextX >= box[BOX_LEFT] * ONE_PIXEL && nextX <= box[BOX_RIGHT] * ONE_PIXEL &&
                 nextY >= box[BOX_TOP] * ONE_PIXEL && nextY <= box[BOX_BOTTOM] * ONE_PIXEL))
            {
                sharpea->posX -= sharpea->speedX;
                sharpea->posY -= sharpea->speedY;
                sharpea->moveTime = 0;
            }
        }
    }

    enemy_move_step_5(sharpea);

    /* when its leap is over the Sharpea lands: it follows the floor and the Lakipea picks a new mood */
    if (!enemy_leap_z_step(sharpea))
    {
        sharpea->followsFloor = 1;
        sharpea->activeOffscreen = 0;
        sharpea->set_dir_anim(0, 0);
        lakipea_pick_mood(enemy);
    }
}

/* Flies one step after the active bro, unless they stand behind a barrier. */
static void lakipea_follow_bro(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const LakipeaParams *params = ai->tables[AI_PARAMS];
    const LakipeaSensor *sensor = ai->tables[AI_SENSOR];
    u8 index;
    FieldObj *bro;
    s16 box[BOX_SIZE];

    /* the bro to follow: an active one, else the one the player steers */
    if (room->find_able_bro(&index))
        bro = *(room->entries + index);
    else
        bro = *(room->entries + room->playerSteers);

    /* a bro in a barrier's box is not followed */
    for (index = 0; index < sensor->barrierCount; index++)
    {
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, LAKIPEA_BARRIERS + index * sizeof(TileBox));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return;
    }

    /* the speed is the send speed while the Lakipea throws, else the follow speed */
    if (steps->now == lakipea_throw_sharpea)
        enemy->moveStepX = *(params->sendSpeed + ai->index);
    else
        enemy->moveStepX = *(params->followSpeed + ai->index);

    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
    enemy_start_move(enemy, bro->posX, bro->posY, enemy->moveStepX, MOVE_ABSOLUTE);
    enemy_move_step_5(enemy);
}

/* ==========================================================================
 * The Parabeanie: wandering and diving
 * ========================================================================== */

/* Runs the current step and lets the Parabeanie hover and bob, except while it aims, dives or flies home. */
static void parabeanie_run(Room *room, Enemy *enemy)
{
    const ParabeanieParams *params = enemy->ai.tables[AI_PARAMS];
    EnemyStep current;

    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);

    current = enemy->ai.steps.now;
    if (current != parabeanie_start_aim && current != parabeanie_dive && current != parabeanie_start_return &&
        current != parabeanie_return)
    {
        u8 amplitude = params->hover.bobAmp;

        /* the body bobs up and down: a sine wave with the amplitude from the params */
        enemy->zOffset = (enemy->pivotZ - enemy->posZ) + amplitude * (gSineTable[enemy->arcPos & 0xFF] / 64);
        enemy->arcPos = ((enemy->arcStep * enemy->sprite->animSpeed + 8) / 16 + enemy->arcPos) & 0xFF;
        u16 height = params->hover.height;
        u16 speed = params->hover.speed;

        /* the hover height: the pivot moves toward it by speed, from above or below */
        s32 targetHeight = height * ONE_CELL;
        if (enemy->pivotZ - enemy->posZ > targetHeight)
        {
            enemy->pivotZ -= speed;
            if (enemy->pivotZ - enemy->posZ <= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
        else if (enemy->pivotZ - enemy->posZ < targetHeight)
        {
            enemy->pivotZ += speed;
            if (enemy->pivotZ - enemy->posZ >= targetHeight)
                enemy->pivotZ = enemy->posZ + targetHeight;
        }
    }
}

/* Wanders and looks for a bro every lookInterval frames; one in sight is dived at. */
static void parabeanie_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const ParabeanieParams *params = ai->tables[AI_PARAMS];

    if (ai->timer == 0)
    {
        if (enemy_bro_in_sight(room, enemy))
        {
            steps->now = parabeanie_start_aim;
            return;
        }

        ai->timer = params->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    if (enemy_move_step_4(enemy))
        return;

    ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
    steps->now = enemy_wait;
    steps->afterWait = parabeanie_start_wander;
}

/* Has seen a bro: turns to them and aims for aimTime frames. */
static void parabeanie_start_aim(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ParabeanieParams *params = ai->tables[AI_PARAMS];

    /* the hero in front, or the leading one (playerSteers) */
    FieldObj *bro = room->target_bro();

    ai->index = rand_below(4, mt19937_next());
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = *(params->aimAnimSpeed + ai->index);

    u8 facing =
        DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2);
    enemy->set_dir_anim(facing + PARABEANIE_ANIM_AIM, 0);

    PARABEANIE_DIVING(ai) = 0;
    ai->waitTimer = *(params->aimTime + ai->index);
    steps->now = parabeanie_dive;
}

/* Keeps facing the bro while it aims, then dives to where they will be in 16 frames. */
static void parabeanie_dive(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const ParabeanieParams *params = ai->tables[AI_PARAMS];

    if (ai->waitTimer != 0)
    {
        u8 facing;

        /* the hero in front, or the leading one (playerSteers) */
        FieldObj *bro = room->target_bro();

        facing =
            DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                    ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                    : -1,
                2);
        if (DIV(enemy->dir, 2) != facing)
            enemy->set_dir_anim(facing + PARABEANIE_ANIM_AIM, 0);

        if (--ai->waitTimer == 0)
        {
            enemy_start_move_xyz(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16,
                                 bro->posZ + bro->zOffset, *(params->leapSpeed + ai->index), MOVE_ABSOLUTE);
            enemy_set_home(ai, enemy);
            PARABEANIE_DIVING(ai) = 1;
        }
    }
    else if (PARABEANIE_DIVING(ai))
    {
        if (!enemy_move_step_xyz(enemy))
            steps->now = parabeanie_start_return;
    }
}

/* ==========================================================================
 * The Tanoomba: wandering and chasing
 * ========================================================================== */

/* Starts a wandering move near the bro. */
static void tanoomba_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s8 mood = rand_below(4, mt19937_next());

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(wander->animSpeed + mood);
    u16 speed = wander->speed[mood];
    u16 distance = *(wander->length + rand_below(2, mt19937_next()));
    enemy_wander_to(room, enemy, room->target_bro(), distance, speed, wander->stepChance[0],
                    wander->stepChance[1], BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    steps->now = tanoomba_wander;
}

/* Wanders and looks for the bros every lookInterval frames. It only goes for one that stands on its own
 * floor. */
static void tanoomba_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;

    if (ai->timer == 0)
    {
        FieldObj *bro;

        if (tanoomba_sees_bro(room, enemy, &bro))
        {
            s16 box[BOX_SIZE];

            enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

            if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
            {
                /* a bro on the same floor is noticed */
                if (bro->posZ == enemy->posZ)
                {
                    steps->now = tanoomba_notice;
                    return;
                }

                /* the bro in front is noticed too when the back bro stands on the same floor */
                if (bro != room->back && room->back->posZ == enemy->posZ)
                {
                    steps->now = tanoomba_notice;
                    return;
                }
            }
        }

        ai->timer = ((const TanoombaParams *)ai->tables[AI_PARAMS])->lookInterval;
    }
    else
    {
        ai->timer--;
    }

    if (enemy_move_step_2(enemy))
        return;

    /* no move left: a random wait, then a new wander */
    ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
    steps->now = enemy_wait;
    steps->afterWait = tanoomba_start_wander;
}

/* Has seen a bro: turns to them and shows it for noticeTime frames. */
static void tanoomba_notice(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const TanoombaParams *params = ai->tables[AI_PARAMS];
    FieldObj *bro = room->target_bro();
    u8 facing =
        DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2);

    if (DIV(enemy->dir, 2) != facing)
        enemy->set_dir_anim(facing, 0);

    ai->index = rand_below(4, mt19937_next());
    ai->waitTimer = *(params->noticeTime + ai->index);

    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->animSpeed = *(params->noticeAnimSpeed + ai->index);
    sprite_set_anim(enemy->sprite, TANOOMBA_ANIM_WHIRL, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    steps->now = tanoomba_notice_wait;
}

/* Starts walking to the bro; where it stands is the home to come back to. */
static void tanoomba_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const TanoombaParams *params = ai->tables[AI_PARAMS];

    ai->waitTimer = *(params->walkTime + ai->index);
    sprite_set_anim(enemy->sprite, TANOOMBA_ANIM_WHIRL, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->sprite->animSpeed = *(params->walkAnimSpeed + ai->index);
    enemy->sprite->endMode = ANIM_LOOP;
    enemy->state = OBJ_STATE_PLAY;

    FieldObj *bro = room->target_bro();
    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, TANOOMBA_ANIM_WHIRL, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);

    u16 speed = *(params->walkSpeed + ai->index);
    enemy_start_move(enemy, bro->posX, bro->posY, speed, MOVE_ABSOLUTE);
    enemy_set_home(ai, enemy);
    ai->ready = 0;
    TANOOMBA_DASHES(ai) = 0;
    steps->now = tanoomba_chase;
}

/* Walks after the active bro in short bursts, each aimed anew, and goes home when it has left its area or
 * there is no active bro. */
static void tanoomba_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const TanoombaParams *params = ai->tables[AI_PARAMS];
    FieldObj *bro;

    /* ready: it waits for its animation, then turns to the bro and walks */
    if (ai->ready)
    {
        if (enemy->sprite->animDone && --ai->waitTimer == 0)
        {
            ai->waitTimer = (s8)(*(params->walkTime + ai->index));

            enemy->state = OBJ_STATE_TURN_WALK;
            enemy->set_dir_anim(
                DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                        ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) &
                              7
                        : -1,
                    2),
                0);
            ai->ready = 0;
        }

        return;
    }

    /* when the wait is over, a new burst of walking is started */
    if (--ai->waitTimer == 0)
    {
        u32 speed;
        u8 broIndex;
        s16 box[BOX_SIZE];

        /* the home area: it goes back when it has left it */
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

        if (!obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = tanoomba_start_return;
            return;
        }

        /* no active bro: it goes home */
        if (!room->find_able_bro(&broIndex))
        {
            steps->now = tanoomba_start_return;
            return;
        }

        /* a bro on another floor counts only when the one at the back is on its floor */
        bro = *(room->entries + broIndex);
        if (bro->posZ != enemy->posZ)
        {
            if (bro != room->back && room->back->posZ != enemy->posZ)
            {
                steps->now = tanoomba_start_return;
                return;
            }

            bro = room->back;
        }

        /* every other burst is a dash; the rest are walks */
        if (TANOOMBA_DASHES(ai))
        {
            /* a dash: it turns to the bro and runs faster */
            enemy->state = OBJ_STATE_TURN_WALK;
            enemy->set_dir_anim(
                DIV(((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                        ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) &
                              7
                        : -1,
                    2),
                0);
            speed = *(params->dashSpeed + ai->index);
        }
        else
        {
            /* a walk: the whirl animation plays */
            enemy->state = OBJ_STATE_PLAY;
            sprite_set_anim(enemy->sprite, TANOOMBA_ANIM_WHIRL, -1, NULL, 0);
            sprite_step_anim(enemy->sprite);
            speed = *(params->walkSpeed + ai->index);
        }

        /* the burst is aimed at where the bro will be in 16 frames */
        enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                             ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                             : NO_HEADING;
        enemy_start_move(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16, speed,
                         MOVE_ABSOLUTE);

        /* the next burst is the other kind */
        TANOOMBA_DASHES(ai) = !TANOOMBA_DASHES(ai);
        ai->waitTimer = *(params->walkTime + ai->index);
    }

    /* one step of the burst */
    enemy_move_step_5(enemy);
}

/* Starts the way home. */
static void tanoomba_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const TanoombaParams *params = ai->tables[AI_PARAMS];

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    enemy->heading = ((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                         ? (vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 16) >> 8
                         : NO_HEADING;

    /* one of eight directions toward the goal, -1 when it is already there */
    enemy->set_dir_anim(
        DIV(((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                ? ((vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2),
        0);
    u16 speed = *(params->homeSpeed + ai->index);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = tanoomba_return;
}

/* ==========================================================================
 * The Bob-omb: wandering with a fuse
 * ========================================================================== */

/* Starts a wandering move near the bro; with its fuse lit it runs fast. */
static void bob_omb_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    const BobOmbParams *params = enemy->ai.tables[AI_PARAMS];
    u16 speed;
    u16 distance;
    s8 stepXChance;
    s8 stepYChance;
    s8 firstAnim;

    /* the index picks one of four speeds and animation speeds */
    enemy->ai.index = rand_below(4, mt19937_next());

    if (BOB_OMB_LIT(&enemy->ai))
    {
        enemy->state = OBJ_STATE_WALK;
        enemy->sprite->animSpeed = *(params->litAnimSpeed + enemy->ai.index);
        speed = *(params->litSpeed + enemy->ai.index);
        distance = *(params->litLength + rand_below(2, mt19937_next()));
        stepXChance = params->litStepXChance;
        stepYChance = params->litStepYChance;
        firstAnim = BOB_OMB_ANIM_LIT;
    }
    else
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
        enemy->sprite->animSpeed = *(wander->animSpeed + enemy->ai.index);
        speed = *(wander->speed + enemy->ai.index);
        distance = *(wander->length + rand_below(2, mt19937_next()));
        stepXChance = wander->stepChance[0];
        stepYChance = wander->stepChance[1];
        firstAnim = BOB_OMB_ANIM_WALK;
    }

    /* the wander goes on toward the bro, with the distance, speed and step chances picked above */
    enemy_wander_to(room, enemy, room->target_bro(), distance, speed, stepXChance, stepYChance,
                    BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

    /* the picture for its direction: the walk, or the lit walk */
    enemy->set_dir_anim(DIV(enemy->dir, 2) + firstAnim, 0);
    steps->now = bob_omb_wander;
}

/* Unused: wanders and rushes at a bro in reach. */
void enemy_mode_wander_rush(Room *room, Enemy *enemy)
{
    enemy->ai.waitTimer = 30;
    enemy->ai.steps.now = enemy_wait;
    enemy->ai.steps.extra = enemy_start_stroll;
    enemy->moveSpeed = Q8(2.0);
    enemy->ai.steps.afterWait = enemy_start_wander_rush;
}

/* Behavior 46: does nothing. One script starts it. */
void enemy_mode_none(Room *room, Enemy *enemy) {}

/* ==========================================================================
 * The Troopea: dashing out of its shell
 * ========================================================================== */

/* Behavior 23: a Troopea or an Elite Troopea. */
void troopea_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = troopea_start_wander;
}

/* Waits until it is in its shell; the shell is only 6 pixels high. */
static void troopea_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone)
    {
        enemy->boxHeight = 6 * ONE_PIXEL;
        enemy->state = OBJ_STATE_STILL;
        steps->now = troopea_ready_dash;
    }
}

/* Dashes at where the bro will be in 16 frames; where it stands is the home to come back to. */
static void troopea_start_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *bro = room->front;

    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    u16 speed = *(((const TroopeaParams *)ai->tables[AI_PARAMS])->dashSpeed + ai->index);
    enemy_start_move(enemy, bro->posX + bro->speedX * 16, bro->posY + bro->speedY * 16, speed, MOVE_ABSOLUTE);
    steps->now = troopea_dash;
}

/* Dashes, then comes out of its shell. After that it wanders on if it is still in its home, else it goes
 * back. */
static void troopea_dash(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
    {
        s16 box[BOX_SIZE];

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
        const TroopeaParams *params = enemy->ai.tables[AI_PARAMS];
        enemy->ai.waitTimer = params->homeWait[0];

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_wait;
            steps->afterWait = troopea_leave_shell;
            steps->extra = enemy_start_stroll;
            steps->next = troopea_start_wander;
        }
        else
        {
            steps->now = enemy_wait;
            steps->afterWait = troopea_leave_shell;
            steps->extra = troopea_start_return;
        }
    }
}

/* Starts to come out of its shell. */
static void troopea_leave_shell(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const TroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->sprite->animSpeed = *(params->shrinkAnimSpeed + enemy->ai.index);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    sprite_set_anim(enemy->sprite, TROOPEA_ANIM_COME_OUT, 0, NULL, 0);
    sprite_step_anim(enemy->sprite);
    steps->now = troopea_leave_shell_wait;
}

/* Waits until it stands again; it is 18 pixels high then. */
static void troopea_leave_shell_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animTime >= 400)
    {
        enemy->boxHeight = 18 * ONE_PIXEL;
        sprite_set_anim(enemy->sprite, TROOPEA_ANIM_COME_OUT, 7, NULL, 0);
        sprite_step_anim(enemy->sprite);
        enemy->state = OBJ_STATE_STILL;
        steps->now = steps->extra;
    }
}

/* Walks back until it is in its home or can get no further. */
static void troopea_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    if (!obj_is_in_area(box, enemy, box[BOX_ABOVE], box[BOX_BELOW]) && enemy_move_step_5(enemy))
        return;

    steps->now = troopea_start_wander;
}

/* Whether the active bro is in the enemy's sight. */
static bool troopea_sees_bro(Room *room, FieldObj *enemy, FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    FieldObj *bro;

    if (!room->find_able_bro(&broIndex))
        return false;

    bro = *(room->entries + broIndex);
    if (out)
        *out = bro;

    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);
    if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        return true;

    return false;
}

/* ==========================================================================
 * The Paratroopea: rising, sitting and taking off
 * ========================================================================== */

/* Rises above the bro. */
static void paratroopea_rise(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_move_step_xyz(enemy))
        steps->now = paratroopea_start_strike;
}

/* Falls after the strike until fallWait is over, then goes on with steps->next. */
static void paratroopea_fall(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    if (enemy->zOffset > 0)
    {
        enemy->zOffset -= enemy->moveStepZ;

        if (enemy->zOffset <= 0)
            enemy->zOffset = 0;
        else
            enemy->moveStepZ += enemy->gravity;
    }

    if (--ai->waitTimer == 0)
    {
        enemy->dropped = 0;
        steps->now = steps->next;
    }
}

/* Climbs back to its hovering height. After that it wanders on if it is still in its home, else it goes
 * back. */
static void paratroopea_climb(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_stroll;
            steps->next = paratroopea_start_wander;
        }
        else
        {
            steps->now = paratroopea_start_return;
        }
    }
}

/* Flies home, then waits and goes on wandering. */
static void paratroopea_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const ParatroopeaParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        steps->next = paratroopea_start_wander;
    }
}

/* Sits down on the ground. */
static void paratroopea_sit(Room *room, Enemy *enemy, EnemySteps *steps)
{
    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 2, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->zOffset = 0;
    steps->now = paratroopea_sit_wait;
}

/* Sits until the active bro is in its zone. */
static void paratroopea_sit_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u8 broIndex;
    s16 box[BOX_SIZE];

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SHARPEA_BARRIERS);
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            steps->now = paratroopea_take_off;
    }
}

/* Rises to its hovering height, faster and faster. */
static void paratroopea_take_off_rise(Room *room, Enemy *enemy, EnemySteps *steps)
{
    enemy->zOffset += ONE_PIXEL;

    if (enemy->posZ + enemy->zOffset >= enemy->moveDestZ)
    {
        enemy->ai.state = paratroopea_run;
        steps->now = paratroopea_start_wander;
    }
}

/* ==========================================================================
 * The Sharpea on its own
 * ========================================================================== */

/* Behavior 19: a Sharpea on its own. */
void sharpea_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sharpea_start_wander;
}

/* The Lakipea has thrown it: it becomes visible and flies (sharpea_fly). */
static void sharpea_thrown_start(Room *room, Enemy *enemy)
{
    enemy_load_wander_raw(enemy);
    enemy->allowsActions = 0;
    enemy->savedSolidToBros = 1;
    enemy->ai.timer = 0;
    enemy->set_visible(1);

    enemy->state = OBJ_STATE_PLAY;
    sprite_set_anim(enemy->sprite, SHARPEA_ANIM_BALL, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = sharpea_fly;
}

/* Does nothing while the Lakipea holds it. */
static void sharpea_held(Room *room, Enemy *enemy) {}

/* Whether `target` is behind one of the enemy's barriers, seen from the enemy. */
static bool sharpea_behind_barrier(FieldObj *enemy, FieldObj *bro)
{
    const SharpeaSensor *sensor = enemy->ai.tables[AI_SENSOR];
    u8 count = sensor->barrierCount;
    u8 i;

    for (i = 0; i < count; i++)
    {
        s16 box[BOX_SIZE];

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SHARPEA_BARRIERS + i * sizeof(TileBox));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
            return true;
    }

    return false;
}

/* Lets it wait for the next throw, in one of its four moods. */
static void lakipea_pick_mood(FieldObj *enemy)
{
    void **tables = enemy->ai.tables;
    const LakipeaParams *params = tables[AI_PARAMS];

    enemy->ai.index = rand_below(4, mt19937_next());
    enemy->sprite->animSpeed = *(params->followAnimSpeed + enemy->ai.index);
    enemy->ai.waitTimer = *(((const LakipeaParams *)tables[AI_PARAMS])->wait + enemy->ai.index);
    enemy->ai.steps.now = lakipea_wait_throw;
}

/* ==========================================================================
 * The Parabeanie: starting and going home
 * ========================================================================== */

/* Behavior 17: a Parabeanie. */
void parabeanie_start(Room *room, Enemy *enemy)
{
    const ParabeanieParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->pivotZ = enemy->posZ + enemy->zOffset;
    enemy->arcPos = 0;
    enemy->arcStep = params->hover.bobSpeed;
    enemy->ai.timer = 0;
    enemy->ai.state = parabeanie_run;
    enemy->ai.steps.now = parabeanie_start_wander;
}

/* Starts a wandering move near the bro. */
static void parabeanie_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    u16 speed = *(wander->speed + rand_below(4, mt19937_next()));

    enemy_wander_straight(enemy, *(wander->length + rand_below(2, mt19937_next())), speed);
    steps->now = parabeanie_wander;
}

/* Starts the way back up to where the dive began. */
static void parabeanie_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const ParabeanieParams *params = enemy->ai.tables[AI_PARAMS];
    u16 speed;

    enemy->sprite->animSpeed = *(params->homeAnimSpeed + enemy->ai.index);
    speed = *(params->homeSpeed + enemy->ai.index);
    enemy_start_move_xyz(enemy, enemy->ai.homeX, enemy->ai.homeY, enemy->ai.homeZ + enemy->ai.homeZOffset,
                         speed, MOVE_ABSOLUTE);
    steps->now = parabeanie_return;
}

/* Flies home, then waits and goes on wandering. */
static void parabeanie_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const ParabeanieParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_xyz(enemy))
    {
        enemy->pivotZ = enemy->posZ + enemy->zOffset;
        enemy->arcPos = 0;
        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);

        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        steps->next = parabeanie_start_wander;
    }
}

/* ==========================================================================
 * The Tanoomba: starting and going home
 * ========================================================================== */

/* Behavior 21: a Tanoomba. */
void tanoomba_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = tanoomba_start_wander;
}

/* Waits for the end of the animation and the noticeTime, then chases. */
static void tanoomba_notice_wait(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (enemy->sprite->animDone && --enemy->ai.waitTimer == 0)
        steps->now = tanoomba_start_chase;
}

/* Walks home, then waits and goes on wandering. */
static void tanoomba_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const TanoombaParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        steps->next = tanoomba_start_wander;
    }
}

/* Whether the active bro is in the enemy's sight. */
static bool tanoomba_sees_bro(Room *room, FieldObj *enemy, FieldObj **out)
{
    u8 broIndex;
    s16 box[BOX_SIZE];
    FieldObj *bro;

    if (!room->find_able_bro(&broIndex))
        return false;

    bro = *(room->entries + broIndex);
    enemy_load_box_oriented(box, enemy, BOX_IN_PARAMS | BOX_U8, SIGHT_BOX);
    if (!obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        return false;

    if (out)
        *out = bro;

    return true;
}

/* ==========================================================================
 * The Bob-omb: wandering and charging
 * ========================================================================== */

/* Wanders and charges at a bro on its own floor. With litChance percent after a move its fuse is lit: then
 * it only runs around for litTime frames and swells at the end. litPause (counted in homeZOffset) lies
 * between two of these runs. */
static void bob_omb_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    const BobOmbParams *params = ai->tables[AI_PARAMS];
    FieldObj *bro;

    if (!BOB_OMB_LIT(ai))
    {
        if (ai->timer == 0)
        {
            /* a bro in sight on the same floor is noticed */
            if (tanoomba_sees_bro(room, enemy, &bro))
            {
                if (bro->posZ == enemy->posZ)
                {
                    steps->now = bob_omb_notice;
                    return;
                }

                /* the one at the back counts too, when it stands on the same floor */
                if (bro != room->back && room->back->posZ == enemy->posZ)
                {
                    steps->now = bob_omb_notice;
                    return;
                }
            }

            /* the next look comes after lookInterval frames */
            ai->timer = ((const BobOmbParams *)ai->tables[AI_PARAMS])->lookInterval;
        }
        else
        {
            ai->timer--;
        }
    }

    /* lit: the fuse burns down; at the end it swells */
    if (BOB_OMB_LIT(ai))
    {
        if (--ai->waitTimer == 0)
        {
            enemy->state = OBJ_STATE_WALK;
            enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
            ai->homeZOffset = params->litPause;
            BOB_OMB_LIT(ai) = 0;
            steps->now = bob_omb_start_swell;
            return;
        }
    }
    else if (ai->homeZOffset != 0)
    {
        ai->homeZOffset--;
    }

    /* it walks until the step is over */
    if (enemy_move_step_4(enemy))
        return;

    /* after a move, the fuse is lit with litChance percent */
    if (!BOB_OMB_LIT(ai) && ai->homeZOffset == 0 && (u8)rand_below(100, mt19937_next()) < params->litChance)
    {
        enemy->state = OBJ_STATE_WALK;
        enemy->set_dir_anim(DIV(enemy->dir, 2) + BOB_OMB_ANIM_LIT, 0);
        BOB_OMB_LIT(ai) = 1;
        steps->now = bob_omb_start_swell;
    }
    else if (BOB_OMB_LIT(ai))
    {
        steps->now = bob_omb_start_wander;
    }
    else
    {
        /* it waits a while, then wanders on */
        ai->waitTimer = *(wander->wait + rand_below(4, mt19937_next()));
        steps->now = enemy_wait;
        steps->afterWait = bob_omb_start_wander;
    }
}

/* Has seen a bro: turns to them and waits noticeTime frames; where it stands is the home to come back to. */
static void bob_omb_notice(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const BobOmbParams *params = ai->tables[AI_PARAMS];
    FieldObj *bro = room->target_bro();

    enemy->state = OBJ_STATE_PLAY;
    enemy->animSpeed = *(params->noticeAnimSpeed + ai->index);
    enemy->dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                     ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                     : -1;
    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);

    ai->waitTimer = *(params->noticeTime + ai->index);
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    steps->now = bob_omb_charge;
}

/* Charges at where the bro will be in 20 frames once the wait is over. After that it wanders on if it is
 * still in its home, else it goes back. */
static void bob_omb_charge(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const BobOmbParams *params = ai->tables[AI_PARAMS];
    s16 box[BOX_SIZE];

    /* the wait before the charge counts down */
    if (ai->waitTimer != 0)
    {
        u8 broIndex;
        s32 left = ai->waitTimer - 1;

        ai->waitTimer = left;
        if ((left << 16) != 0)
            return;

        /* no active bro: the bob-omb loses its target */
        if (!room->find_able_bro(&broIndex))
        {
            steps->now = bob_omb_lost_bro;
            return;
        }

        FieldObj *bro = *(room->entries + broIndex);
        enemy->state = OBJ_STATE_PLAY;
        enemy->dir =
            ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                : -1;
        enemy->set_dir_anim(DIV(enemy->dir, 2), 0);

        /* the charge is aimed at where the bro will be in 20 frames */
        u16 speed = *(params->chargeSpeed + ai->index);
        enemy_start_move(enemy, bro->posX + bro->speedX * 20, bro->posY + bro->speedY * 20, speed,
                         MOVE_ABSOLUTE);
        return;
    }

    /* the charge is over: at home it waits and wanders on, else it goes back */
    if (!enemy_move_step_5(enemy))
    {
        /* the home area: it is in it, or it goes back */
        enemy_load_box(box, enemy, BOX_IN_PARAMS | BOX_U16, 0);

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            ai->waitTimer = *(params->homeWait + ai->index);
            steps->now = enemy_wait;
            steps->afterWait = enemy_start_stroll;
            steps->next = bob_omb_start_wander;
        }
        else
        {
            steps->now = bob_omb_start_return;
        }
    }
}

/* No active bro to charge at: its animation slows down or speeds up until the time is over. */
static void bob_omb_lost_bro(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];

    enemy->sprite->animSpeed = DIV(enemy->scaleXStart, 256);
    enemy->scaleXStart += enemy->scaleXStep;

    if (--enemy->ai.waitTimer == 0)
    {
        enemy->state = OBJ_STATE_PLAY;

        /* facing / 2 */
        enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);

        if (obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0))
        {
            steps->now = enemy_start_stroll;
            steps->next = bob_omb_start_wander;
        }
        else
        {
            steps->now = bob_omb_start_return;
        }
    }
}

/* Starts the way home. */
static void bob_omb_start_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    const BobOmbParams *params = ai->tables[AI_PARAMS];
    u16 speed;

    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->animSpeed = *(params->homeAnimSpeed + ai->index);
    enemy->heading = ((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                         ? (vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 16) >> 8
                         : NO_HEADING;

    /* one of eight directions toward the goal, -1 when it is already there */
    enemy->set_dir_anim(
        DIV(((ai->homeX - enemy->posX) | (ai->homeY - enemy->posY)) != 0
                ? ((vector_angle(ai->homeX - enemy->posX, ai->homeY - enemy->posY) + 0x1000) >> 13) & 7
                : -1,
            2),
        0);
    speed = *(params->homeSpeed + ai->index);
    enemy_start_move(enemy, ai->homeX, ai->homeY, speed, MOVE_ABSOLUTE);
    steps->now = bob_omb_return;
}

/* ==========================================================================
 * The Bob-omb: fuse, swelling and going home
 * ========================================================================== */

/* Behavior 22: a Bob-omb. */
void bob_omb_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->ai.timer = 0;
    BOB_OMB_LIT(&enemy->ai) = 0;
    enemy->ai.homeZOffset = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = bob_omb_start_wander;
}

/* The fuse has burnt down: swells to swellScale. */
static void bob_omb_start_swell(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const BobOmbParams *params = enemy->ai.tables[AI_PARAMS];

    enemy->tween_scale_x(TWEEN_TIMED, 0, params->swellScale, params->swellTime);
    enemy->step_tweens();
    enemy->ai.ready = 0;
    steps->now = bob_omb_swell;
}

/* Shrinks again once it is as big as it gets, then goes on wandering. */
static void bob_omb_swell(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const BobOmbParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy->ai.ready)
    {
        if (!enemy->scale_x_tween_running())
        {
            enemy->tween_scale_x(TWEEN_TIMED, 0, Q8(1.0), params->shrinkTime);
            enemy->step_tweens();
            enemy->ai.ready = 1;
        }
    }
    else if (!enemy->scale_x_tween_running())
    {
        enemy->ai.waitTimer = params->litTime;
        steps->now = bob_omb_start_wander;
    }
}

/* Walks home, then waits and goes on wandering. */
static void bob_omb_return(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const BobOmbParams *params = enemy->ai.tables[AI_PARAMS];

    if (!enemy_move_step_5(enemy))
    {
        enemy->ai.waitTimer = *(params->homeWait + enemy->ai.index);
        steps->now = enemy_wait;
        steps->afterWait = enemy_start_stroll;
        steps->next = bob_omb_start_wander;
    }
}
