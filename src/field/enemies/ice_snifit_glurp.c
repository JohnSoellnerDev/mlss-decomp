/* The Ice Snifit and the Glurp on the map. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/ice_snifit_glurp.h"
#include "field/enemies/troopea_and_others.h"
#include "field/obj.h"
#include "field/obj_floor.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "gfx/sprite.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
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

/* ==========================================================================
 * The Ice Snifit
 * ========================================================================== */

void ice_snifit_shot_init(struct FieldObj *enemy)
{
    struct FieldObj *shot = enemy->u.enemy.body;

    obj_place(shot, enemy->posX, enemy->posY, enemy->posZ, 0, 0);
    shot->activeOffscreen = 0;
    shot->stoppedByTiles = 1;
    shot->allowsActions = 0;
    shot->airborne = 0;
    shot->followsFloor = 0;
    shot->shadowKind = SHADOW_SMALL;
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

/* The Ice Snifit: it strolls around, walks towards a bro in its home and throws an ice ball at one it sees,
 * either ahead or high up, so that it comes down on them. Its body is the ball. */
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

    if (room_find_able_bro(room, &broIndex))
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
        return;
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->now = ice_snifit_start_chase;
    else
        steps->now = ice_snifit_start_stroll;
}

/* Along one axis only: the one on which the bro is farther away, or after a wall either. */
void ice_snifit_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u8 broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
    struct FieldObj *bro = room_entry(room, broIndex);
    s32 aimX;
    s32 aimY;

    if (AI_STOPPED_X(ai) || AI_STOPPED_Y(ai))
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

    AI_STOPPED_X(ai) = 0;
    AI_STOPPED_Y(ai) = 0;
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

    if (room_find_able_bro(room, &broIndex))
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
        AI_STOPPED_X(ai) = 1;
    if (enemy->prev.tileSides & OBJ_SIDES_Y)
        AI_STOPPED_Y(ai) = 1;
    if (AI_STOPPED_X(ai) || AI_STOPPED_Y(ai))
    {
        steps->now = ice_snifit_start_stroll;
        return;
    }

    if (enemy_move_step_5(enemy))
        return;
    if (enemy_bros_in_home(room, enemy, 0) != ZONE_HIT_NONE)
        steps->now = ice_snifit_start_chase;
    else
        steps->now = ice_snifit_start_stroll;
}

/* Turns the enemy to the side on which the target, (dx, dy) away, is farther off */
#define TURN_TO_SIDE(obj, absX, absY, side) \
    absX = dx;                              \
    if (absX < 0)                           \
        absX = -absX;                       \
                                            \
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
    u8 broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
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
    u8 broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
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
    else if (enemy->sprite->flags.animDone && ai->timer == ICE_SNIFIT_LOADS)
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
        enemy->sprite->flags.mode = ANIM_HOLD_LAST;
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
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
    steps->now = ice_snifit_shot_slide;
}

/* Straight ahead until the ball hits something */
void ice_snifit_shot_slide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObj *shot = enemy->u.enemy.body;

    DIV(enemy->spriteWidth, 2); /* result unused */
    if (enemy->sprite->flags.animDone)
        enemy->state = OBJ_STATE_STILL;

    shot->posX += shot->speedX;
    shot->posY += shot->speedY;

    if (!shot->disabled)
    {
        if (!OBJ_CALL(shot, stopAtTiles) && !HIT_TILE_Z(shot) && shot->active && shot->visible)
            return;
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

    if (enemy->sprite->oam.flipX)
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

    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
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
    s32 frontZ = OBJ_Z(front);
    struct FieldObj *back = room->back;
    s32 backZ = OBJ_Z(back);
    struct FieldObj *higher = back;
    struct Sprite *sprite;

    if (frontZ >= backZ)
        higher = front;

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
        OBJ_Z(shot) >= OBJ_Z(higher) + PIXELS(240) || shot->prevSpriteY < 0 ||
        shot->prevSpriteY >= SCREEN_HEIGHT)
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

    if (room_find_able_bro(room, &broIndex))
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
            return;

        shot->zOffset = 0;
        obj_set_active(shot, 0);
        OBJ_CALL(shot, startBlink, BLINK_FASTER);
    }
    else
    {
        if (shot->blinkMode)
            return;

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

/* ==========================================================================
 * The Glurp
 * ========================================================================== */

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

    if (room_find_able_bro(room, &broIndex))
    {
        struct FieldObj *bro = room_entry(room, broIndex);

        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, OFFSET_OF(struct GlurpSensor, zone));
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            s8 speed;

            obj_set_visible(enemy, 1);
            speed = RANDOM_OF(ENEMY_PARAMS(&enemy->ai, GlurpParams)->growSpeed, 4);
            obj_tween_scale_x(enemy, TWEEN_TIMED, 0, FIXED(1), speed);
            obj_tween_scale_y(enemy, TWEEN_TIMED, 0, FIXED(1), speed);
            obj_step_tweens(enemy);
            steps->now = glurp_grow;
        }
    }
}

/* AI_STOPPED_X, AI_STOPPED_Y: it has its full width and height. */
void glurp_grow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjAi *ai = &enemy->ai;

    if (!obj_scale_x_tween_running(enemy))
    {
        obj_stop_scale_x_tween(enemy);
        AI_STOPPED_X(ai) = 1;
    }

    if (!obj_scale_y_tween_running(enemy))
    {
        obj_stop_scale_y_tween(enemy);
        AI_STOPPED_Y(ai) = 1;
    }

    if (AI_STOPPED_X(ai) & AI_STOPPED_Y(ai))
    {
        enemy->solidToBros = 1;
        enemy->stoppedByBros = 1;
        enemy->touchable = 1;
        enemy->allowsActions = 1;
        AI_STOPPED_Y(ai) = 0;
        AI_STOPPED_X(ai) = 0;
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
    case ZONE_HIT_NONE:
        bro = room->front;
        enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_S16, OFFSET_OF(struct GlurpSensor, reach));
        box[BOX_LEFT] = -box[BOX_LEFT];
        box[BOX_TOP] = -box[BOX_TOP];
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
    if ((objs_overlap_x_1(enemy, room->front) && objs_overlap_y_1(enemy, room->front)) ||
        (objs_overlap_x_1(enemy, room->back) && objs_overlap_y_1(enemy, room->back)))
    {
        SET_BOX(enemy, boxWidth, boxHeight, boxDepth);
        steps->now = glurp_start_bite;
    }
    else
    {
        SET_BOX(enemy, boxWidth, boxHeight, boxDepth);

        if (!enemy_move_step_5(enemy))
        {
            if (glurp_is_in_home(enemy) == 0)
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
    broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
    bro = room_entry(room, broIndex);
    enemy->dir = vector_dir8(bro->posX - enemy->posX, bro->posY - enemy->posY);

    obj_set_dir_anim(enemy, UDIV(enemy->dir, 2), 0);
    enemy->state = OBJ_STATE_PLAY;
    enemy->sprite->flags.mode = ANIM_HOLD_LAST;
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

    if (enemy->sprite->flags.animDone)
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
    if (glurp_is_in_home(enemy) == 0)
    {
        enemy_start_move(enemy, ai->homeX, ai->homeY, RANDOM_OF(seek->homeSpeed, 4), MOVE_ABSOLUTE);
        steps->now = glurp_go_home;
    }
    else
    {
        steps->now = glurp_start_crawl;
    }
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
    u8 broIndex = room_find_able_bro(room, &broIndex) ? broIndex : room->playerSteers;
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
    (*sprite)->flags.mode = ANIM_HOLD_LAST;
    (*sprite)->animSpeed = -(*sprite)->animSpeed;
}

void glurp_play_crawl(struct FieldObj *enemy, u8 mode)
{
    struct FieldObjSeek *seek = &enemy->ai.params.seek;

    ENEMY_SHOW_ANIM(enemy, GLURP_ANIM_CRAWL, -1);
    enemy->state = OBJ_STATE_TURN_PLAY;

    enemy->sprite->flags.mode = ANIM_LOOP;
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
        enemy_wander_straight(enemy, 16, FIXED(1));
    else
        enemy_wander_diagonal(enemy, 16, FIXED(1));

    enemy->state = OBJ_STATE_PLAY;
    steps->now = glurp_wander;
}

bool glurp_is_in_home(struct FieldObj *enemy)
{
    s16 box[BOX_SIZE];

    enemy_load_box(box, enemy, BOX_IN_SENSOR | BOX_U16, SENSOR_HOME);
    return obj_is_in_area(box, enemy, BOX_ANY_HEIGHT, 0) != 0;
}

void glurp_bite_end(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    glurp_play_bite_backwards(room, enemy);
    steps->now = glurp_bite_back_down;
}

void glurp_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    if (!enemy_move_step_5(enemy))
        steps->now = glurp_start_crawl;
}

/* ==========================================================================
 * Short steps of both
 * ========================================================================== */

/* Entity mode 42 (the mode table's entry for it) does nothing. */
void enemy_mode_42_noop(void)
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
