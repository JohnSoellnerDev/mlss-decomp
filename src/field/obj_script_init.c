/* Flags-class constructor and sprite sync helpers, the wander state and the no-op callback stubs. */

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/mode3.h"
#include "struct/child_obj.h"
#include "structs.h"
#include "enemy/enemy_motion.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "text/text_window.h"
#include "struct/sprite.h"
#include "struct/obj_vtable.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/field_obj.h"

/* Constructs an object of class gObjFlagsClass: the base object (obj_init, loading definition def
 * unless it is -1), then clears most of the object flags at 0x20C-0x20F (0x20E bit 2 set) and the
 * 4-bit field unk214_13 (which goes to bits 12-15 of the sprite's unkE). Returns obj. */
u32 obj_init_flags(struct FieldObj *obj, u32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gObjFlagsClass;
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
    return (u32)obj;
}

/* Copies the object's position into its sprite (whole pixels from the 8.8 x and y, and the
   sprite's unkE from unk214_13) when visible is set. */
void script_init_obj_sync_sprite_pos(struct FieldObj *obj)
{
    if (obj->visible)
    {
        obj->sprite->x = obj->posX / 0x100;
        obj->sprite->y = obj->posY / 0x100;
        obj->sprite->depth = obj->depthLayer << 12;
    }
}

/* Creates the object's sprite from the sprite ids, anim ids and codes (obj_create_sub), then clears the
 * sprite's two priority fields. */
void script_init_obj_setup_sprite(struct FieldObj *obj, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    struct Sprite *sprite;

    obj_create_sub(obj, spriteIds, animIds, codes);
    sprite = obj->sprite;
    sprite->priority.bits.prio1 = 0;
    sprite->priority.bits.prio0 = 0;
}

/* Empty callback: does nothing. Fills a function slot that needs a no-op. */
void stub_nop_080514BE(void)
{
}

/* Empty no-op: a callback slot that does nothing (same as stub_nop_080514BE). */
void obj_script_slot_nop_1(void)
{
}

/* Empty stub: nothing to do in this step. */
void obj_script_slot_nop_2(void)
{
}

/* Empty stub: nothing to do here. */
void obj_script_slot_nop_3(void)
{
}

/* Empty no-op: does nothing. */
void obj_script_slot_nop_4(void)
{
}

/* Does nothing: an empty placeholder, purpose not yet known. */
void obj_script_slot_nop_5(void)
{
}

/* Wander state: starts a move in a random free direction, for a random one of the two ways and at a random
 * one of the four speeds, and turns the object that way. */
void obj_random_pick(struct Room *room, struct FieldObj *obj, EnemyFn *state)
{
    u32 dist;
    s16 speed;
    struct FieldObjWander *w;
    u16 heading;

    w = &obj->ai.params.wander;
    dist = (u16)w->length[rand_below(2, mt19937_next())];
    speed = w->speed[rand_below(4, mt19937_next())];
    wander_to_edge(obj, dist, speed);
    if (obj->speedX | obj->speedY)
        heading = (angle_of_vector16(obj->speedX, obj->speedY) + 0x10) >> 8;
    else
        heading = 0xFF;
    obj->heading = heading;
    obj->state = 3;
    *state = obj_random_enter;
}

/* Walks one frame. At the end of the way it waits a random time and then picks the next one. */
void obj_random_enter(struct Room *room, struct FieldObj *obj, EnemyFn *state)
{
    u8 moving;

    moving = step_pos_xy_c(obj);
    if (zone_overlap_code(room, obj, 0) != 0)
    {
        obj->state = 4;
    }
    else if (moving == 0)
    {
        obj->ai.waitTimer = obj->ai.params.wander.wait[rand_below(4, mt19937_next())];
        obj->speedY = moving;
        obj->speedX = moving;
        *state = tick_store;
        state[3] = obj_random_pick;
    }
}

/* Makes the object wander about. */
void obj_bind_callbacks(struct Room *room, struct FieldObj *obj)
{
    reset_record_fields(obj);
    obj->ai.state = obj_call_hook_1a0;
    obj->ai.handler[0] = obj_random_pick;
}

void obj_bind_callbacks_entry(struct Room *room, struct FieldObj *obj)
{
    obj_bind_callbacks(room, obj);
}

/* Runs the object's handler. */
void obj_call_hook_1a0(struct Room *room, struct FieldObj *obj)
{
    obj->ai.handler[0](room, obj, &obj->ai.handler[0]);
}
