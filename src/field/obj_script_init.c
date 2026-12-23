/* The objects drawn over the map without a place on it (overlay_obj_*), the methods that do nothing, and an
 * object that wanders about. */

#include "global.h"
#include "math/motion.h"
#include "struct/vtable.h"
#include "enemy/enemy_motion.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "text/text_window.h"
#include "struct/sprite.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/field_obj.h"

/* Constructor of an object that a script places on the screen instead of the map. */
struct FieldObj *overlay_obj_init(struct FieldObj *obj, u32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gOverlayObjClass;
    obj->solidToBros = 0;
    obj->stoppedByBros = 0;
    obj->touchable = 0;
    obj->stoppedByObjs = 0;
    obj->solidToObjs = 0;
    obj->stoppedByTiles = 0;
    obj->autoPriority = 0;
    obj->followsFloor = 0;
    obj->shadowKind = SHADOW_NONE;
    obj->activeOffscreen = 1;
    obj->interacts = 0;
    obj->depthLayer = 0;
    return obj;
}

/* The object's position is one on the screen. */
void overlay_obj_place_sprite(struct FieldObj *obj)
{
    if (obj->visible)
    {
        obj->sprite->x = TO_PIXELS(obj->posX);
        obj->sprite->y = TO_PIXELS(obj->posY);
        obj->sprite->depth = obj->depthLayer << 12;
    }
}

/* Creates the object's sprite in front of everything. */
void overlay_obj_build_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    obj_build_sprite(obj, spriteIds, animIds, codes);
    obj->sprite->priority.bits.prio0 = obj->sprite->priority.bits.prio1 = 0;
}

/* Methods that do nothing for them */
void nop_method_1(void)
{
}

void nop_method_2(void)
{
}

void nop_method_3(void)
{
}

void nop_method_4(void)
{
}

void nop_method_5(void)
{
}

void nop_method_6(void)
{
}

/* Goes off into a random free direction, for one of two times and at one of four speeds. */
void wanderer_pick_way(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    struct FieldObjWander *wander = &enemy->ai.params.wander;
    u32 distance = (u16)wander->length[RANDOM(2)];
    s16 speed = wander->speed[RANDOM(4)];

    enemy_wander_straight(enemy, distance, speed);
    enemy->heading = speed_heading(&enemy->speedX, &enemy->speedY);
    enemy->state = OBJ_STATE_TURN_WALK;
    steps->now = wanderer_walk;
}

/* Walks. At the end of the way it waits for one of four times and picks the next one; near the bros it only
 * walks on the spot. */
void wanderer_walk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps)
{
    u8 moving = enemy_move_step_4(enemy);

    if (enemy_bros_in_reach(room, enemy, 0) != 0)
    {
        enemy->state = OBJ_STATE_TURN_PLAY;
    }
    else if (moving == 0)
    {
        enemy->ai.waitTimer = enemy->ai.params.wander.wait[RANDOM(4)];
        enemy->speedY = moving;
        enemy->speedX = moving;
        steps->now = enemy_wait;
        steps->afterWait = wanderer_pick_way;
    }
}

/* A character that wanders about. */
void wanderer_start(struct Room *room, struct FieldObj *enemy)
{
    enemy_load_wander_raw(enemy);
    enemy->ai.state = wanderer_run;
    enemy->ai.steps.now = wanderer_pick_way;
}

void wanderer_start_2(struct Room *room, struct FieldObj *enemy)
{
    wanderer_start(room, enemy);
}

/* Runs the character's state. */
void wanderer_run(struct Room *room, struct FieldObj *enemy)
{
    enemy->ai.steps.now(room, enemy, &enemy->ai.steps);
}
