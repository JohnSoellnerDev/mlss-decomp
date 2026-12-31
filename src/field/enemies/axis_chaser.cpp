/* The enemies on the map that move along one axis at a time, and the modes that do nothing. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/enemies/enemy_base.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "field/room_sprites.h"
#include "math/motion.h"
#include "math/mt19937.h"
#include "script/conditions.h"
#include "struct/box.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/vec.h"
#include "system/ram_routines.h"

static void axis_chaser_start_step(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps);
static void axis_chaser_pick_step(struct FieldObj *enemy, struct FieldObj *target, u8 snap, s32 *step);
static void enemy_run_2(struct Room *room, struct Enemy *enemy);
static void enemy_run_1(struct Room *room, struct Enemy *enemy);
static void enemy_idle(struct Room *room, struct Enemy *enemy);

/* Unused enemy that walks to a bro in sight, one axis at a time: goes on with axis_chaser_start_step if the
 * active bro is in its sight, else it wanders. */
static void axis_chaser_look(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        s16 box[BOX_SIZE];
        struct FieldObj *bro = *(room->entries + broIndex);
        const struct SpinyParams *params = enemy->ai.rec;

        box[BOX_LEFT] = CELL_PIXELS(params->sight.left);
        box[BOX_AHEAD] = CELL_PIXELS(params->sight.ahead);
        box[BOX_ABOVE] = CELL_PIXELS(params->sight.above);
        box[BOX_RIGHT] = CELL_PIXELS(params->sight.right);
        box[BOX_BEHIND] = CELL_PIXELS(params->sight.behind);
        box[BOX_BELOW] = CELL_PIXELS(params->sight.below);

        if (!obj_sees(box, enemy, bro, box[BOX_ABOVE], box[BOX_BELOW]))
        {
            steps->now = enemy_start_wander_move;
        }
        else
        {
            steps->now = axis_chaser_start_step;
            enemy->ai.ready = 0;
            enemy->ai.busy = 1;
        }
    }
}

/* Starts a step along the longer axis to the bro. A bro who is right behind the step is only run into on a
 * rare roll; mostly the enemy steps aside. */
static void axis_chaser_start_step(struct Room *room, struct Enemy *enemy, struct EnemySteps *steps)
{
    u8 broIndex;

    if (!room->find_able_bro(&broIndex))
    {
        steps->now = enemy_start_wander_move;
    }
    else
    {
        s16 box[BOX_SIZE];
        s32 step[2];
        struct FieldObjAi *ai = &enemy->ai;
        struct FieldObj *bro = *(room->entries + broIndex);
        s32 pixelX;
        s32 pixelY;
        s32 aside;

        axis_chaser_pick_step(enemy, bro, 0, step);
        vec2_from_fx8(step, step);
        pixelX = DIV(enemy->posX, ONE_PIXEL);
        pixelY = DIV(enemy->posY, ONE_PIXEL);
        box[BOX_LEFT] = (step[0] > 0 ? 0 : step[0]) + pixelX - 16;

        box[BOX_TOP] = (step[1] > 0 ? 0 : step[1]) + pixelY - 16;
        box[BOX_RIGHT] = (step[0] < 0 ? 0 : step[0]) + pixelX + 16;
        box[BOX_BOTTOM] = (step[1] < 0 ? 0 : step[1]) + pixelY + 16;
        if (obj_is_in_area(box, bro, BOX_ANY_HEIGHT, 0))
        {
            u8 roll = rand_below(100, mt19937_next());

            if (roll > 90 && (roll & 1))
            {
                vec2_to_fx8(step, step);
            }
            else if (step[0] != 0)
            {
                aside = PIXELS(step[0]);
                if (!(rand_below(2, mt19937_next()) & 1))
                    aside = -aside;
                step[1] = aside;
                step[0] = 0;
            }
            else
            {
                aside = step[1];
                aside <<= 8;
                if (!(rand_below(2, mt19937_next()) & 1))
                    aside = -aside;
                step[0] = aside;
                step[1] = 0;
            }
        }
        else
        {
            vec2_to_fx8(step, step);
        }

        enemy_start_walk(enemy, MOVE_RELATIVE, step[0], step[1]);
        steps->now = enemy_wander_move;
        ai->steps.next = axis_chaser_look;
    }
}

/* The step towards target along the axis with the larger gap (a random one if both are equal). */
static void axis_chaser_pick_step(struct FieldObj *enemy, struct FieldObj *target, u8 snap, s32 *step)
{
    s32 dx = target->posX - enemy->posX;
    s32 dy = target->posY - enemy->posY;
    s32 ay;
    s32 sign;

    if (dx != 0)
    {
        if (dy != 0)
        {
            s32 ax = abs(dx);

            ay = abs(dy);
            if (ax > ay)
            {
                dx = dx > 0 ? 1 : -1;
                step[0] = (dx << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
                step[1] = 0;
            }
            else if (ax < ay)
            {
                dy = dy > 0 ? 1 : -1;
                step[0] = 0;
                step[1] = (dy << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
            }
            else
            {
                u8 roll = rand_below(2, mt19937_next());

                if (roll & 1)
                {
                    sign = dx > 0 ? 1 : -1;
                    step[0] = (sign << 8) * enemy->ai.params.wander.length[roll];
                    step[1] = 0;
                }
                else
                {
                    sign = dy > 0 ? 1 : -1;
                    step[0] = 0;
                    step[1] = (sign << 8) * enemy->ai.params.wander.length[roll];
                }
            }

            if (snap)
            {
                step[0] = step[0] == 0 ? enemy->posX : target->posX;
                step[1] = step[1] == 0 ? enemy->posY : target->posY;
            }

            return;
        }

        dx = dx > 0 ? 1 : -1;
        step[0] = (dx << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
        step[1] = 0;
    }
    else if (dy != 0)
    {
        dy = dy > 0 ? 1 : -1;
        step[0] = 0;
        step[1] = (dy << 8) * enemy->ai.params.wander.length[rand_below(2, mt19937_next())];
    }

    if (snap)
    {
        step[0] += target->posX;
        step[1] += target->posY;
    }
}

/* Behaviour 47, unused: wanders. */
void enemy_mode_plain_wander(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_2;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = enemy_start_wander_move;

    enemy->state = OBJ_STATE_TURN_WALK;
}

static void enemy_run_2(struct Room *room, struct Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

/* Behaviour 48, unused: see axis_chaser_look. */
void enemy_mode_axis_chaser(struct Room *room, struct Enemy *enemy)
{
    enemy_load_wander(enemy, 0);
    enemy_load_area_tiles(enemy, 0);
    enemy->ai.state = enemy_run_1;
    enemy->ai.steps.now = enemy_start_wander_move;
    enemy->ai.steps.next = axis_chaser_look;

    enemy->state = OBJ_STATE_TURN_WALK;
}

static void enemy_run_1(struct Room *room, struct Enemy *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}

/* Behaviour 49, unused: does nothing. */
void enemy_mode_idle(struct Room *room, struct Enemy *enemy)
{
    enemy->startsWithBody = 1;
    enemy->ai.state = enemy_idle;
    enemy->state = OBJ_STATE_TURN_PLAY;
}

static void enemy_idle(struct Room *room, struct Enemy *enemy) {}

void enemy_noop_4(void) {}

/* Behaviour 50, unused: shows the sprite mirrored. */
void enemy_mode_50(struct Room *room, struct Enemy *enemy)
{
    enemy->sprite->flipX = 1;
    enemy->state = OBJ_STATE_TURN_PLAY;
}
