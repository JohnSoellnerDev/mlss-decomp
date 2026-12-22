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
    obj->shadowKind = 0;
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
        obj->sprite->x = obj->posX / 0x100;
        obj->sprite->y = obj->posY / 0x100;
        obj->sprite->depth = obj->depthLayer << 12;
    }
}

/* Creates the object's sprite in front of everything. */
void overlay_obj_build_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    struct Sprite *sprite;

    obj_build_sprite(obj, spriteIds, animIds, codes);
    sprite = obj->sprite;
    sprite->priority.bits.prio1 = 0;
    sprite->priority.bits.prio0 = 0;
}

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
void wanderer_pick_way(struct Room *room, struct FieldObj *obj, EnemyFn *state)
{
    u32 dist;
    s16 speed;
    struct FieldObjWander *w;

    w = &obj->ai.params.wander;
    dist = (u16)w->length[RANDOM(2)];
    speed = w->speed[RANDOM(4)];
    enemy_wander_straight(obj, dist, speed);
    obj->heading = speed_heading(&obj->speedX, &obj->speedY);
    obj->state = 3;
    *state = wanderer_walk;
}

/* Walks. At the end of the way it waits for one of four times and picks the next one; near the bros it only
 * walks on the spot. */
void wanderer_walk(struct Room *room, struct FieldObj *obj, EnemyFn *state)
{
    u8 moving;

    moving = enemy_move_step_4(obj);
    if (enemy_bros_in_reach(room, obj, 0) != 0)
    {
        obj->state = 4;
    }
    else if (moving == 0)
    {
        obj->ai.waitTimer = obj->ai.params.wander.wait[RANDOM(4)];
        obj->speedY = moving;
        obj->speedX = moving;
        *state = enemy_wait;
        state[3] = wanderer_pick_way;
    }
}

/* A character that wanders about. */
void wanderer_start(struct Room *room, struct FieldObj *obj)
{
    enemy_load_wander_raw(obj);
    obj->ai.state = wanderer_run;
    obj->ai.handler[0] = wanderer_pick_way;
}

void wanderer_start_2(struct Room *room, struct FieldObj *obj)
{
    wanderer_start(room, obj);
}

/* Runs the character's state. */
void wanderer_run(struct Room *room, struct FieldObj *obj)
{
    obj->ai.handler[0](room, obj, &obj->ai.handler[0]);
}
