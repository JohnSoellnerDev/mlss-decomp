/* The Ice Snifit and the Glurp on the map. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/ice_snifit_glurp.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "script/script_vars.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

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

/* What it does while it aims (ai.timer): the numbers are those of the animations. */
enum IceSnifitAim
{
    ICE_SNIFIT_TURNS = 4,
    ICE_SNIFIT_LOADS = 8,
    ICE_SNIFIT_THROWS = 12,
};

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

/* FieldObjAi flags of an Ice Snifit: its walk has run into a wall */
#define ICE_SNIFIT_HIT_WALL_X(ai) ((ai)->bit2)
#define ICE_SNIFIT_HIT_WALL_Y(ai) ((ai)->bit3)

/* FieldObjAi flags of a Glurp: it has its full width and height */
#define GLURP_WIDTH_GROWN(ai)  ((ai)->bit2)
#define GLURP_HEIGHT_GROWN(ai) ((ai)->bit3)

static void ice_snifit_stroll(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_start_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_chase(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_face_bro(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_aim(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_throw_ahead(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_shot_slide(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_throw_up(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_shot_rise(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_shot_aim(Room *room, Enemy *enemy, EnemySteps *steps);
static void ice_snifit_shot_drop(Room *room, Enemy *enemy, EnemySteps *steps);

static void glurp_lurk(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_grow(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_start_crawl(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_crawl(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_start_bite(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_bite(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_load_params(FieldObj *enemy);

static void glurp_face_movement(Room *room, Enemy *enemy);
static void glurp_play_crawl(FieldObj *enemy, u8 mode);
static void glurp_go_home(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_bite_end(Room *room, Enemy *enemy, EnemySteps *steps);
static bool glurp_is_in_home(FieldObj *enemy);
static void glurp_start_wander(Room *room, Enemy *enemy, EnemySteps *steps);
static void glurp_wander(Room *room, Enemy *enemy, EnemySteps *steps);

static void ice_snifit_shot_init(Enemy *enemy)
{
    FieldObj *shot = enemy->body;

    shot->place(enemy->posX, enemy->posY, enemy->posZ, 0, 0);
    shot->activeOffscreen = 0;
    shot->stoppedByTiles = 1;
    shot->allowsActions = 0;
    shot->airborne = 0;
    shot->followsFloor = 0;
    shot->shadowKind = SHADOW_SMALL;
    shot->hasShadow = 1;
}

/* ==========================================================================
 * Ice Snifit: strolling, chasing and throwing ice balls
 * ========================================================================== */

/* The Ice Snifit: it strolls around, walks toward a bro in its home and throws an ice ball at one it sees,
 * either ahead or high up, so that it comes down on them. Its body is the ball. */
static void ice_snifit_start_stroll(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjWander *wander = &enemy->ai.params.wander;
    s16 distance = *(wander->length + rand_below(2, mt19937_next()));
    s16 speed = *(wander->speed + rand_below(4, mt19937_next()));

    enemy_wander_straight(enemy, distance, speed);

    /* The picture for the direction of the walk */
    u8 side;
    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    side = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
    enemy->set_dir_anim(side, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    steps->now = ice_snifit_stroll;
}

/* Strolls around. A bro it sees makes it turn to face him; otherwise it chases a bro in its home, or
 * strolls on. */
static void ice_snifit_stroll(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    const s8 *edge;
    u8 broIndex;
    void **paramsPtr = &enemy->ai.tables[AI_PARAMS];

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);
        const IceSnifitParams *params = *paramsPtr;

        /* the sight box, from the parameters, in pixels */
        edge = &params->sight.left;
        box[BOX_LEFT] = *edge * 16;
        edge++;
        box[BOX_AHEAD] = *edge * 16;
        edge++;
        box[BOX_ABOVE] = *edge * 16;

        edge++;
        box[BOX_RIGHT] = *edge * 16;
        edge++;
        box[BOX_BEHIND] = *edge * 16;
        edge++;
        box[BOX_BELOW] = *edge * 16;

        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            steps->now = ice_snifit_face_bro;
            return;
        }
    }

    /* still walking: nothing else to decide */
    if (enemy_move_step_4(enemy))
        return;

    /* a bro in its home: it chases, else it strolls */
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->now = ice_snifit_start_chase;
    else
        steps->now = ice_snifit_start_stroll;
}

/* Along one axis only: the one on which the bro is farther away, or after a wall either. */
static void ice_snifit_start_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjWander *wander = &ai->params.wander;
    u8 broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    FieldObj *bro = *(room->entries + broIndex);
    s32 aimX, aimY;

    /* after a wall: one of the two axes, by chance */
    if (ICE_SNIFIT_HIT_WALL_X(ai) || ICE_SNIFIT_HIT_WALL_Y(ai))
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
        /* the axis on which the bro is farther away */
        if (abs(bro->posX - enemy->posX) >= abs(bro->posY - enemy->posY))
        {
            aimX = bro->posX;
            aimY = enemy->posY;
        }
        else
        {
            aimX = enemy->posX;
            aimY = bro->posY;
        }

        /* half of the way to the aim point */
        aimX = DIV(aimX - enemy->posX, 2);
        aimY = DIV(aimY - enemy->posY, 2);
    }

    /* the wall flags are cleared for the new walk */
    ICE_SNIFIT_HIT_WALL_X(ai) = 0;
    ICE_SNIFIT_HIT_WALL_Y(ai) = 0;
    enemy_start_move(
        enemy, aimX, aimY,
        *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->walkSpeed + rand_below(2, mt19937_next())),
        MOVE_RELATIVE);

    /* The picture for the direction of the walk */
    u8 side;
    enemy->sprite->animSpeed = *(wander->animSpeed + rand_below(4, mt19937_next()));
    side = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
    enemy->set_dir_anim(side, 0);
    enemy->state = OBJ_STATE_TURN_WALK;
    enemy->heading = (enemy->speedX | enemy->speedY) != 0
                         ? (vector_angle(enemy->speedX, enemy->speedY) + 16) >> 8
                         : NO_HEADING;
    steps->now = ice_snifit_chase;
}

/* Walks on with the chase. A bro it sees makes it face him; a wall or the end of the walk ends the chase. */
static void ice_snifit_chase(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 box[BOX_SIZE];
    const s8 *edge;
    u8 broIndex;
    FieldObjAi *ai = &enemy->ai;

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);
        const IceSnifitParams *params = ai->tables[AI_PARAMS];

        edge = &params->sight.left;
        box[BOX_LEFT] = *edge * 16;
        edge++;
        box[BOX_AHEAD] = *edge * 16;
        edge++;
        box[BOX_ABOVE] = *edge * 16;

        edge++;
        box[BOX_RIGHT] = *edge * 16;
        edge++;
        box[BOX_BEHIND] = *edge * 16;
        edge++;
        box[BOX_BELOW] = *edge * 16;

        /* seen: it stops and faces him */
        if (obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            enemy->allowsActions = 0;
            steps->now = ice_snifit_face_bro;
            return;
        }
    }

    /* a wall on the x axis or the y axis: the walk is given up */
    if (enemy->prev.tileSides & OBJ_SIDES_X)
        ICE_SNIFIT_HIT_WALL_X(ai) = 1;
    if (enemy->prev.tileSides & OBJ_SIDES_Y)
        ICE_SNIFIT_HIT_WALL_Y(ai) = 1;

    /* a wall was hit: back to strolling */
    if (ICE_SNIFIT_HIT_WALL_X(ai) || ICE_SNIFIT_HIT_WALL_Y(ai))
    {
        steps->now = ice_snifit_start_stroll;
        return;
    }

    /* the walk goes on for this frame */
    if (enemy_move_step_5(enemy))
        return;

    /* the walk ends: chase again if a bro is in its home */
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->now = ice_snifit_start_chase;
    else
        steps->now = ice_snifit_start_stroll;
}

/* ==========================================================================
 * Ice Snifit: facing and aiming at a bro
 * ========================================================================== */

/* Turns the Ice Snifit to the side the bro is on, and makes it wait a few frames before it aims. */
static void ice_snifit_face_bro(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    FieldObj *bro = *(room->entries + broIndex);
    s32 dx, dy;
    s32 dir;
    u32 side;

    /* the turn is shown fast */
    enemy->set_anim_speed(40);

    /* the bro is to the side if the gap on x is larger, else above or below */
    dx = bro->posX - enemy->posX;
    dy = bro->posY - enemy->posY;
    if (abs(dx) > abs(dy))
    {
        dir = DIR8_RIGHT;
        if (dx < 0)
            dir = DIR8_LEFT;
        enemy->dir = dir;
    }
    else
    {
        dir = DIR8_UP;
        if (dy >= 0)
            dir = DIR8_DOWN;
        enemy->dir = dir;
    }

    /* the turning picture for that side */
    side = DIV(enemy->dir, 2);
    enemy->set_dir_anim(side + ICE_SNIFIT_ANIM_TURN, 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;

    /* the turn lasts 6 frames, then it aims */
    ai->waitTimer = 6;
    ai->timer = ICE_SNIFIT_TURNS;
    steps->now = ice_snifit_aim;
}

/* ai.index is how long it waits before it throws; the longer wait means that the shot goes up. */
static void ice_snifit_aim(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    u8 broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    FieldObj *bro = *(room->entries + broIndex);
    s32 absDx, absDy;
    s32 dir;

    /* until it throws, it keeps facing the bro */
    if (ai->timer != ICE_SNIFIT_THROWS)
    {
        s32 dx = bro->posX - enemy->posX;
        s32 dy = bro->posY - enemy->posY;

        absDx = abs(dx);
        absDy = abs(dy);
        if (absDx > absDy)
        {
            dir = 2;
            if (dx < 0)
                dir = 6;
            enemy->dir = dir;
        }
        else
        {
            dir = dy >= 0 ? 4 : 0;
            enemy->dir = dir;
        }

        enemy->prev.dir = enemy->dir;
    }

    /* the turn is over: it picks a long or a short throw */
    if (ai->timer == ICE_SNIFIT_TURNS && enemy->sprite->frame == 1 &&
        enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        u32 roll = rand_below(100, mt19937_next());
        const IceSnifitParams *params = ai->tables[AI_PARAMS];

        /* a long throw (the ball goes up), with the chance from the parameters */
        if (roll < params->longThrowChance)
        {
            ai->index = ai->waitTimer = params->longThrowWait;
        }
        else
        {
            ai->index = ai->waitTimer = params->throwWait;
        }

        /* the picture of loading the ball */
        enemy->set_dir_anim(DIV(enemy->dir, 2) + ICE_SNIFIT_ANIM_LOAD, 0);
        enemy->sprite->animSpeed = *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->throwAnimSpeed +
                                     rand_below(2, mt19937_next()));
        ai->timer = ICE_SNIFIT_LOADS;
    }
    else if (enemy->sprite->animDone && ai->timer == ICE_SNIFIT_LOADS)
    {
        /* the wait for the throw counts down */
        if (--ai->waitTimer == 0)
        {
            /* the long throw: the picture of the ball going up */
            if (ai->index == ((const IceSnifitParams *)ai->tables[AI_PARAMS])->longThrowWait)
            {
                enemy->sprite->anim = ICE_SNIFIT_ANIM_THROW_UP;
                sprite_set_anim(enemy->sprite, enemy->sprite->anim, -1, NULL, 0);
                ai->timer = ICE_SNIFIT_THROWS;
            }
            else
            {
                /* the short throw: the ball is thrown ahead */
                enemy->set_dir_anim(DIV(enemy->dir, 2) + ICE_SNIFIT_ANIM_THROW, 0);
                ai->timer = ICE_SNIFIT_THROWS;
            }
        }
    }
    else if (enemy->sprite->anim != ICE_SNIFIT_ANIM_THROW_UP && ai->timer == ICE_SNIFIT_THROWS &&
             enemy->sprite->frame == 1 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        enemy->sprite->endMode = ANIM_HOLD_LAST;
        steps->now = ice_snifit_throw_ahead;
    }
    else if (enemy->sprite->anim == ICE_SNIFIT_ANIM_THROW_UP && ai->timer == ICE_SNIFIT_THROWS &&
             enemy->sprite->frame == 2 && enemy->sprite->frameTime <= enemy->sprite->animSpeed)
    {
        steps->now = ice_snifit_throw_up;
    }
}

/* ==========================================================================
 * The ice ball: how it starts and flies
 * ========================================================================== */

/* The ball starts 21 pixels beside it, or before it. */
static void ice_snifit_throw_ahead(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *shot;
    u8 side;
    u16 speed;
    s32 x, y, z;
    s16 unusedBox[BOX_SIZE];

    shot = enemy->body;
    side = gFrameAttrTable[enemy->dirMode * 16 + enemy->dir + 8];
    speed =
        *(((const IceSnifitParams *)enemy->ai.tables[AI_PARAMS])->throwSpeed + rand_below(2, mt19937_next()));
    enemy->allowsActions = 0;

    /* the ball flies the way it faces, at one of two speeds */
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

    /* the ball is active and shown */
    shot->set_active(1);
    shot->set_visible(1);
    x = enemy->posX;
    y = enemy->posY;

    /* up: 1 pixel above; right and left: 21 pixels beside; down: 8 below */
    switch (side)
    {
    case DIR4_UP:
        y -= ONE_PIXEL;
        break;
    case DIR4_RIGHT:
        x += 21 * ONE_PIXEL;
        break;
    case DIR4_DOWN:
        y += 8 * ONE_PIXEL;
        break;
    case DIR4_LEFT:
        x -= 21 * ONE_PIXEL;
        break;
    }

    /* the ball is 6 pixels above the feet */
    z = enemy->posZ + 6 * ONE_PIXEL;
    z += enemy->zOffset;
    shot->place(x, y, z, 1, 0);

    /* the ball's box is 8 pixels in each direction */
    shot->tileBoxWidth = 8 * ONE_PIXEL;
    shot->boxWidth = 8 * ONE_PIXEL;
    shot->tileBoxHeight = 8 * ONE_PIXEL;
    shot->boxHeight = 8 * ONE_PIXEL;
    shot->tileBoxDepth = 8 * ONE_PIXEL;
    shot->boxDepth = 8 * ONE_PIXEL;

    /* the picture of the ball flying ahead */
    sprite_set_anim(shot->sprite, ICE_SNIFIT_ANIM_SHOT_AHEAD, -1, NULL, 0);

    /* the Ice Snifit holds its throwing pose, the ball goes on */
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    steps->now = ice_snifit_shot_slide;
}

/* Straight ahead until the ball hits something */
static void ice_snifit_shot_slide(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *shot = enemy->body;

    DIV(enemy->spriteWidth, 2); /* result unused */
    if (enemy->sprite->animDone)
        enemy->state = OBJ_STATE_STILL;

    shot->posX += shot->speedX;
    shot->posY += shot->speedY;

    if (!shot->disabled)
    {
        if (!shot->stop_at_tiles() && shot->tileContact == 0 && shot->active && shot->visible)
            return;
    }

    enemy->allowsActions = 1;
    shot->set_active(0);
    shot->set_visible(0);
    steps->now = steps->next;
}

/* The ball starts 25 pixels above the ground. */
static void ice_snifit_throw_up(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *shot = enemy->body;
    s32 offsetX;
    s32 x, y, z;

    enemy->allowsActions = 0;
    shot->set_active(1);
    shot->set_visible(1);

    /* the ball starts 3 pixels to the side the Snifit faces */
    if (enemy->sprite->flipX)
    {
        offsetX = -3 * ONE_PIXEL;
        x = enemy->posX + offsetX;
    }
    else
    {
        offsetX = 3 * ONE_PIXEL;
        x = enemy->posX + offsetX;
    }

    y = enemy->posY;
    z = enemy->posZ + 25 * ONE_PIXEL;
    z += enemy->zOffset;
    shot->place(x, y, z, 1, 0);

    /* the ball's boxes: 16 pixels wide, 10 high and 8 deep */
    shot->tileBoxWidth = 16 * ONE_PIXEL;
    shot->boxWidth = 16 * ONE_PIXEL;
    shot->tileBoxHeight = 10 * ONE_PIXEL;
    shot->boxHeight = 10 * ONE_PIXEL;
    shot->tileBoxDepth = 8 * ONE_PIXEL;
    shot->boxDepth = 8 * ONE_PIXEL;

    /* the ball's rising speed is one of two, picked at random */
    shot->moveStepZ =
        *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->riseSpeed + rand_below(2, mt19937_next()));

    enemy->sprite->endMode = ANIM_HOLD_LAST;
    sprite_set_anim(shot->sprite, ICE_SNIFIT_ANIM_SHOT_UP, -1, NULL, 0);
    enemy->activeOffscreen = 1;
    steps->now = ice_snifit_shot_rise;
}

/* Until the ball hits something, is 240 pixels above the higher bro or leaves the screen */
static void ice_snifit_shot_rise(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *shot = enemy->body;
    FieldObj *front = room->front;
    s32 frontZ = front->posZ + front->zOffset;
    FieldObj *back = room->back;
    s32 backZ = back->posZ + back->zOffset;
    FieldObj *higher = back;
    Sprite *sprite;

    if (frontZ >= backZ)
        higher = front;

    shot->zOffset += shot->moveStepZ;

    sprite = enemy->sprite;

    /* near the end of its throw the Snifit stops on its still picture */
    if (sprite->frame > 4)
    {
        if (sprite->frameTime - sprite->animSpeed <= 0)
        {
            sprite->frame = 6;
            enemy->state = OBJ_STATE_STILL;
        }
    }

    /* the ball ends when it hits a side, is gone, is above the higher bro or leaves the screen */
    if (shot->disabled || ((shot->tileSides & OBJ_SIDES_X) || (shot->tileSides & OBJ_SIDES_Y)) ||
        !shot->active || !shot->visible ||
        shot->posZ + shot->zOffset >= higher->posZ + higher->zOffset + 240 * ONE_PIXEL ||
        shot->prevSpriteY < 0 || shot->prevSpriteY >= SCREEN_HEIGHT)
    {
        shot->set_visible(0);

        /* the Snifit waits a random time before it aims the next ball */
        ai->waitTimer =
            *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->riseWait + rand_below(2, mt19937_next()));

        enemy->state = OBJ_STATE_STILL;
        steps->now = enemy_wait;
        steps->afterWait = ice_snifit_shot_aim;
    }
}

/* It comes down where the bro will be in 24 frames, or behind them when there is no floor. */
static void ice_snifit_shot_aim(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObj *shot = enemy->body;
    u8 broIndex;
    s32 floor;
    s32 underside;
    s32 top;

    /* the ball aims at an active bro, if there is one */
    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);
        s32 tileX = (bro->posX + bro->speedX * 24) / ONE_CELL;

        enemy->tile_heights(tileX, (bro->posY + bro->speedY * 24) / ONE_CELL, &floor, &underside, &top);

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
        shot->zOffset = 240 * ONE_PIXEL;
    }
    else
    {
        /* without a bro, the ball starts two cells to the side of the Snifit, 240 pixels up */
        shot->posX = enemy->posX + 2 * ONE_CELL;
        shot->posY = enemy->posY;
        shot->posZ = enemy->posZ;
        shot->zOffset = enemy->zOffset + 240 * ONE_PIXEL;
    }

    shot->set_visible(1);

    /* the fall: gravity and the starting speed are picked at random from two */
    shot->gravity =
        *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->fallGravity + rand_below(2, mt19937_next()));
    shot->moveStepZ =
        *(((const IceSnifitParams *)ai->tables[AI_PARAMS])->fallSpeed + rand_below(2, mt19937_next()));
    steps->now = ice_snifit_shot_drop;
}

/* It falls faster and faster; on the ground it blinks and is gone. */
static void ice_snifit_shot_drop(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObj *shot = enemy->body;

    if (shot->active)
    {
        /* each frame the ball falls by its gravity, and the gravity grows */
        shot->zOffset -= shot->gravity;
        shot->gravity += shot->moveStepZ;
        if (shot->zOffset > 0)
            return;

        /* on the ground the ball blinks; when the blinking is over it is gone */
        shot->zOffset = 0;
        shot->set_active(0);
        shot->start_blink(BLINK_FASTER);
    }
    else
    {
        if (shot->blinkMode)
            return;

        /* the Snifit may act again */
        enemy->allowsActions = 1;
        shot->posX = enemy->posX;
        shot->posY = enemy->posY;
        shot->posZ = enemy->posZ;
        shot->zOffset = enemy->zOffset;
        shot->blinkMode = 0;

        enemy->moveStepZ = 0;
        enemy->activeOffscreen = 0;
        shot->set_visible(0);
        steps->now = steps->extra;
    }
}

void ice_snifit_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->hidesBodyForBattle = 1;
    ice_snifit_shot_init(enemy);

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = ice_snifit_start_stroll;
    enemy->ai.steps.next = ice_snifit_start_stroll;
    enemy->ai.steps.extra = ice_snifit_start_stroll;
}

void ice_snifit_start_standing(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander_raw(enemy);
    enemy->hidesBodyForBattle = 1;
    ice_snifit_shot_init(enemy);

    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = ice_snifit_face_bro;
    enemy->ai.steps.next = ice_snifit_face_bro;
    enemy->ai.steps.extra = ice_snifit_face_bro;
}

/* ==========================================================================
 * Glurp: growing out of the ground and biting
 * ========================================================================== */

/* The Glurp: unseen until a bro comes near, then it grows out of the ground, crawls after them and bites. */
void glurp_start(Room *room, Enemy *enemy)
{
    enemy->startsWithBody = 0;
    glurp_load_params(enemy);
    sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
    enemy->tween_scale_x(TWEEN_TIMED, 0, 16, 1);
    enemy->tween_scale_y(TWEEN_TIMED, 0, 16, 1);
    enemy->step_tweens();
    enemy->stop_scale_x_tween();
    enemy->stop_scale_y_tween();
    enemy->set_visible(0);

    enemy->touchable = 0;
    enemy->stoppedByBros = 0;
    enemy->solidToBros = 0;
    enemy->allowsActions = 0;
    enemy->ai.state = enemy_run;
    enemy->ai.steps.now = glurp_lurk;
}

static void glurp_lurk(Room *room, Enemy *enemy, EnemySteps *steps)
{
    const GlurpSensor *sensor = enemy->ai.tables[AI_SENSOR];
    s16 box[BOX_SIZE];
    u8 broIndex;

    if (room->find_able_bro(&broIndex))
    {
        FieldObj *bro = *(room->entries + broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, GLURP_ZONE);

        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            s8 speed;

            enemy->set_visible(1);
            speed = *(((const GlurpParams *)enemy->ai.tables[AI_PARAMS])->growSpeed +
                      rand_below(4, mt19937_next()));
            enemy->tween_scale_x(TWEEN_TIMED, 0, Q8(1.0), speed);
            enemy->tween_scale_y(TWEEN_TIMED, 0, Q8(1.0), speed);
            enemy->step_tweens();
            steps->now = glurp_grow;
        }
    }
}

/* bit2, bit3: it has its full width and height. */
static void glurp_grow(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;

    if (!enemy->scale_x_tween_running())
    {
        enemy->stop_scale_x_tween();
        GLURP_WIDTH_GROWN(ai) = 1;
    }

    if (!enemy->scale_y_tween_running())
    {
        enemy->stop_scale_y_tween();
        GLURP_HEIGHT_GROWN(ai) = 1;
    }

    if (GLURP_WIDTH_GROWN(ai) & GLURP_HEIGHT_GROWN(ai))
    {
        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->allowsActions = 1;
        GLURP_HEIGHT_GROWN(ai) = 0;
        GLURP_WIDTH_GROWN(ai) = 0;

        enemy->boxWidth = 14 * ONE_PIXEL;
        enemy->boxHeight = ONE_PIXEL;
        enemy->boxDepth = 8 * ONE_PIXEL;
        steps->now = glurp_start_crawl;
    }
}

/* Straight at the bro or, by chance, along one axis only. */
static void glurp_start_crawl(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjSeek *seek = &enemy->ai.params.seek;
    FieldObj *bro;
    s16 box[BOX_SIZE];
    u8 chance;
    u32 seed;

    /* a bro is missing: it goes back to wandering */
    if (!room->entries[0]->active || !room->entries[1]->active)
    {
        enemy->set_box_size(0, 14, 2, 8);
        steps->now = glurp_start_wander;
        return;
    }

    /* no bro in its home: the front bro, if he is in reach */
    switch (enemy_bros_in_home(room, enemy, 0))
    {
    case ZONE_HIT_NONE:
        bro = room->front;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, GLURP_REACH);
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];

        /* too far away: it does not start */
        if (obj_reaches(box, enemy, bro, BOX_ANY_HEIGHT, 0) == 0)
            return;

        break;

    case ZONE_HIT_MARIO:
    case ZONE_HIT_BOTH:
        bro = room->entries[0];
        break;

    case ZONE_HIT_LUIGI:
        bro = room->entries[1];
        break;
    }

    /* straight at him with the chance from the parameters, in percent */
    chance =
        *(((const GlurpParams *)enemy->ai.tables[AI_PARAMS])->straightChance + rand_below(2, mt19937_next()));
    seed = mt19937_next();
    if (rand_below(1001, seed) <= chance * 10)
    {
        enemy_start_move(enemy, bro->posX, bro->posY, *(seek->speed + rand_below(4, mt19937_next())),
                         MOVE_ABSOLUTE);
    }
    else
    {
        /* along the axis on which he is farther off */
        if (abs(enemy->posX - bro->posX) >= abs(enemy->posY - bro->posY))
            enemy_start_move(enemy, bro->posX, enemy->posY, *(seek->speed + rand_below(4, mt19937_next())),
                             MOVE_ABSOLUTE);
        else
            enemy_start_move(enemy, enemy->posX, bro->posY, *(seek->speed + rand_below(4, mt19937_next())),
                             MOVE_ABSOLUTE);
    }

    /* the place where the crawl starts is the home */
    ai->homeX = enemy->posX;
    ai->homeY = enemy->posY;
    glurp_play_crawl(enemy, GLURP_CRAWL_MOVES);
    steps->now = glurp_crawl;
}

/* It bites when a bro touches a smaller box than its own, and goes home when the move ends outside it. */
static void glurp_crawl(Room *room, Enemy *enemy, EnemySteps *steps)
{
    s16 unusedBox[BOX_SIZE];
    FieldObjAi *ai = &enemy->ai;
    FieldObjSeek *seek = &ai->params.seek;
    u16 boxWidth = enemy->boxWidth;
    u16 boxHeight = enemy->boxHeight;
    u16 boxDepth = enemy->boxDepth;

    /* for the bite check the Glurp uses a smaller box: 8, 4 and 6 pixels */
    enemy->boxWidth = 8 * ONE_PIXEL;
    enemy->boxHeight = 4 * ONE_PIXEL;
    enemy->boxDepth = 6 * ONE_PIXEL;

    if ((objs_overlap_x_1(enemy, room->front) && objs_overlap_y_1(enemy, room->front)) ||
        (objs_overlap_x_1(enemy, room->back) && objs_overlap_y_1(enemy, room->back)))
    {
        enemy->boxWidth = boxWidth;
        enemy->boxHeight = boxHeight;
        enemy->boxDepth = boxDepth;
        steps->now = glurp_start_bite;
    }
    else
    {
        enemy->boxWidth = boxWidth;
        enemy->boxHeight = boxHeight;
        enemy->boxDepth = boxDepth;

        /* the crawl move has ended: back home, or wait and crawl again */
        if (!enemy_move_step_5(enemy))
        {
            if (glurp_is_in_home(enemy) == 0)
            {
                /* the walk home is one of four random speeds */
                enemy_start_move(enemy, ai->homeX, ai->homeY,
                                 *(seek->homeSpeed + rand_below(4, mt19937_next())), MOVE_ABSOLUTE);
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

static void glurp_start_bite(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjSeek *seek;
    u8 broIndex;
    FieldObj *bro;

    glurp_face_movement(room, enemy);
    seek = &enemy->ai.params.seek;
    broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    bro = *(room->entries + broIndex);
    enemy->dir = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                     ? ((vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 0x1000) >> 13) & 7
                     : -1;

    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = *(seek->strikeAnimSpeed + rand_below(4, mt19937_next()));
    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;

    steps->now = glurp_bite;
}

/* The box grows with the picture. */
static void glurp_bite(Room *room, Enemy *enemy, EnemySteps *steps)
{
    u32 frame = enemy->sprite->frame;

    if (frame > 1)
    {
        enemy->boxWidth = 12 * ONE_PIXEL;
        enemy->boxHeight = 12 * ONE_PIXEL;
        enemy->boxDepth = 8 * ONE_PIXEL;
    }
    else if (frame != 0)
    {
        enemy->boxWidth = 12 * ONE_PIXEL;
        enemy->boxHeight = 8 * ONE_PIXEL;
        enemy->boxDepth = 8 * ONE_PIXEL;
    }

    if (enemy->sprite->animDone)
    {
        enemy->state = OBJ_STATE_STILL;
        steps->now = glurp_bite_end;
    }
}

/* The same pictures backwards (glurp_play_bite_backwards) */
static void glurp_bite_back_down(Room *room, Enemy *enemy, EnemySteps *steps)
{
    FieldObjAi *ai = &enemy->ai;
    FieldObjSeek *seek = &ai->params.seek;

    /* the box depends on the picture: frame 0 and frame 1 have their own boxes */
    if (enemy->sprite->frame == 0)
    {
        enemy->boxWidth = 12 * ONE_PIXEL;
        enemy->boxHeight = 6 * ONE_PIXEL;
        enemy->boxDepth = 8 * ONE_PIXEL;
    }
    else
    {
        if (enemy->sprite->frame > 1)
            return;

        enemy->boxWidth = 12 * ONE_PIXEL;
        enemy->boxHeight = 8 * ONE_PIXEL;
        enemy->boxDepth = 8 * ONE_PIXEL;
    }

    if (enemy->sprite->frame > 1)
        return;
    if (enemy->sprite->frameTime > abs(enemy->sprite->animSpeed))
        return;

    /* back to the crawl picture; the box is now a flat strip */
    enemy->state = OBJ_STATE_STILL;
    sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
    enemy->boxWidth = 14 * ONE_PIXEL;
    enemy->boxHeight = ONE_PIXEL;
    enemy->boxDepth = 8 * ONE_PIXEL;

    /* not at home: it goes home, else it starts to crawl */
    if (glurp_is_in_home(enemy) == 0)
    {
        enemy_start_move(enemy, ai->homeX, ai->homeY, *(seek->homeSpeed + rand_below(4, mt19937_next())),
                         MOVE_ABSOLUTE);
        steps->now = glurp_go_home;
    }
    else
    {
        steps->now = glurp_start_crawl;
    }
}

/* Loads the Glurp's speeds, and its animation speeds for waiting, moving, going home and striking. */
static void glurp_load_params(FieldObj *enemy)
{
    FieldObjSeek *seek = &enemy->ai.params.seek;
    u16 *params = enemy->ai.tables[AI_PARAMS];
    s8 *bytes;

    /* four speeds, four home speeds, then the animation speeds as bytes */
    CpuCopy16(params, seek->speed, 8);
    params += 4;
    CpuCopy16(params, seek->homeSpeed, 8);
    params += 4;
    bytes = (s8 *)params;

    /* the animation speeds, one byte each, in four groups */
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

static void glurp_face_movement(Room *room, Enemy *enemy)
{
    FieldObjSeek *seek = &enemy->ai.params.seek;
    u8 broIndex = !room->find_able_bro(&broIndex) ? room->playerSteers : broIndex;
    FieldObj *bro = *(room->entries + broIndex);

    enemy->state = OBJ_STATE_PLAY;
    enemy->dir = (enemy->speedX | enemy->speedY) != 0
                     ? ((vector_angle(enemy->speedX, enemy->speedY) + 0x1000) >> 13) & 7
                     : -1;
    enemy->set_dir_anim(DIV(enemy->dir, 2), 0);

    enemy->sprite->animSpeed = *(seek->strikeAnimSpeed + rand_below(4, mt19937_next()));
    enemy->heading = ((bro->posX - enemy->posX) | (bro->posY - enemy->posY)) != 0
                         ? (vector_angle(bro->posX - enemy->posX, bro->posY - enemy->posY) + 16) >> 8
                         : NO_HEADING;
}

static void glurp_play_bite_backwards(Room *room, Enemy *enemy)
{
    const GlurpSensor *sensor = enemy->ai.tables[AI_SENSOR];
    const void *params = enemy->ai.tables[AI_PARAMS];
    Sprite *sprite = enemy->sprite;
    u32 noArg = 0;

    sprite_set_anim(enemy->sprite, enemy->sprite->anim, 5, NULL, noArg);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->endMode = ANIM_HOLD_LAST;
    enemy->sprite->animSpeed = -enemy->sprite->animSpeed;
}

static void glurp_play_crawl(FieldObj *enemy, u8 mode)
{
    FieldObjSeek *seek = &enemy->ai.params.seek;

    sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
    sprite_step_anim(enemy->sprite);
    enemy->state = OBJ_STATE_TURN_PLAY;
    enemy->sprite->endMode = ANIM_LOOP;

    switch (mode)
    {
    case GLURP_CRAWL_WAITS:
        enemy->sprite->animSpeed = *(seek->waitAnimSpeed + rand_below(4, mt19937_next()));
        break;

    case GLURP_CRAWL_MOVES:
        enemy->sprite->animSpeed = *(seek->moveAnimSpeed + rand_below(2, mt19937_next()));
        break;

    case GLURP_CRAWL_GOES_HOME:
        sprite_set_anim(enemy->sprite, GLURP_ANIM_CRAWL, -1, NULL, 0);
        sprite_step_anim(enemy->sprite);
        enemy->sprite->animSpeed = *(seek->homeAnimSpeed + rand_below(2, mt19937_next()));
        break;
    }
}

/* Entity mode 42 (the mode table's entry for it) does nothing. */
void enemy_mode_42_noop(Room *room, Enemy *enemy) {}

static void glurp_go_home(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        steps->now = glurp_start_crawl;
}

static void glurp_bite_end(Room *room, Enemy *enemy, EnemySteps *steps)
{
    glurp_play_bite_backwards(room, enemy);
    steps->now = glurp_bite_back_down;
}

static bool glurp_is_in_home(FieldObj *enemy)
{
    s16 box[BOX_SIZE];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    return obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0) != 0;
}

static void glurp_start_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if ((rand_below(100, mt19937_next()) & 1) != 0)
        enemy_wander_straight(enemy, 16, Q8(1.0));
    else
        enemy_wander_diagonal(enemy, 16, Q8(1.0));

    enemy->state = OBJ_STATE_PLAY;
    steps->now = glurp_wander;
}

static void glurp_wander(Room *room, Enemy *enemy, EnemySteps *steps)
{
    if (room->entries[0]->active && room->entries[1]->active)
        steps->now = glurp_start_crawl;
    else if (enemy_move_step_4(enemy) == 0)
        steps->now = glurp_start_wander;
}
