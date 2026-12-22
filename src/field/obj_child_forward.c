/* The parts of the objects that differ from the base class: the shots of the bros, the bros, the enemies
 * and the bodies of the enemies. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/water_shot.h"
#include "struct/vtable.h"
#include "struct/bro_sprite.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_motion.h"
#include "field/obj_settle_on_tiles.h"
#include "globals.h"

extern const u8 gHeapTagEnemyBody[];
extern const u8 gFacingTable[];

/* Places the shot's sprite on the screen. */
void shot_place_sprite(struct WaterShot *obj, s16 camX, s16 camY)
{
    obj->sprite->x = TO_PIXELS(obj->posX) - camX;
    obj->sprite->y = TO_PIXELS(obj->posY - obj->posZ - obj->zOffset) - camY;
    obj->sprite->depth = (obj->depthLayer << 12) | (0x800 - TO_PIXELS(obj->posY));
}

/* Ends the shot and takes its sprite off the list. */
void shot_end(struct WaterShot *obj)
{
    sprite_delist(obj->sprite);
    obj->active = 0;
}

/* Keeps this frame's position for the next one. */
void shot_store_previous(struct WaterShot *obj)
{
    obj->prevX = obj->posX;
    obj->prevY = obj->posY;
    obj->prevZ = obj->posZ;
    obj->prevZOffset = obj->zOffset;
}

/* Constructor of shot number `slot`. */
struct WaterShot *shot_init(struct WaterShot *obj, u32 lo3)
{
    obj->slot = lo3;
    return obj;
}

/* The number of the link the object stands on (its tile has shape 3), -1 if none. */
s32 obj_link_on_floor(struct FieldObj *obj)
{
    if (obj->tile->floorSlope == 3 || obj->tile->blockShape == 3)
        return obj->tile->layers;
    return -1;
}

/* Puts the bro on the floor, then works out his height in the draw order: on top of what he stands on, until
 * he is above it. */
void bro_settle_on_floor(struct FieldObj *obj, struct FieldObj **entries, u32 a, u32 b)
{
    struct FieldObj *link;
    s32 pos;

    bro_settle_on_tiles(obj, a, b);
    link = NULL;
    if (obj->linkIndex != -1)
    {
        link = entries[obj->linkIndex];
        if (obj->posZ >= link->posZ + link->zOffset + link->boxHeight)
        {
            obj->prev.standingOn = 0xFF;
            obj->standingOn = -1;
            obj->linkIndex = -1;
            link = NULL;
        }
    }
    pos = obj->posZ;
    if (link != NULL)
    {
        pos += link->zOffset + link->boxHeight;
    }
    obj->depth = pos;
}

/* obj_stop_at_tiles for a bro, who can stand on the corners of tiles during a technique. */
u8 bro_stop_at_tiles(struct FieldObj *obj)
{
    u8 moved = 0;

    if ((obj->active && obj->stoppedByTiles) && (FIELD_OBJ_BYTE(obj, 0x35A) & 2) == 0)
    {
        obj->u.bro.slideX = obj->posX;
        obj->u.bro.slideY = obj->posY;
        moved = obj_stop_at_tiles(obj);
    }
    return moved;
}

/* How much the stairs slow the bro down, by his direction. */
void bro_update_slowdown(struct FieldObj *obj)
{
    if (obj->jumpFrame == -1 && obj->moveMode == 0)
    {
        u32 facing = gFacingTable[((obj->heading >> 5) << 2) + obj->slopeDir];
        obj->u.bro.slowdown = facing;
    }
}

/* Ends talking or looking: the bro's button gets back the actions and the choice it had before. */
void bro_restore_action_set(struct FieldObj *obj)
{
    if (obj->u.bro.button->savedPos[1] != -1)
    {
        obj->u.bro.button->actionSet = obj->u.bro.button->nextActionSet;
        obj->u.bro.button->listPos[!obj->u.bro.leads] = obj->u.bro.button->savedPos[1];
        obj->u.bro.button->savedPos[1] = -1;
    }
}

/* Puts the hammer away. */
void bro_end_hammer(struct FieldObj *obj)
{
    u32 spriteId;

    obj->state = OBJ_STATE_TURN_WALK;
    if (obj->index == 0)
    {
        if (obj->u.bro.mini)
        {
            spriteId = BRO_SPRITE_MINI_MARIO;
        }
        else
        {
            spriteId = BRO_SPRITE_MARIO;
        }
    }
    else
    {
        spriteId = BRO_SPRITE_LUIGI;
    }
    bro_set_sprite(obj, spriteId);
    obj->action = ACTION_STAND;
    obj->shadowOnGround = 0;
}

/* The bro bends over (bro_end_exhausted). */
void bro_start_exhausted(struct FieldObj *obj)
{
    u32 spriteId;

    obj->state = OBJ_STATE_TURN_PLAY;
    if (obj->index != 0)
    {
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;
    }
    else
    {
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;
        spriteId -= 0x15;
    }
    bro_set_sprite(obj, spriteId);
    obj->u.bro.exhausted = 1;
}

/* obj_set_table_sprite for a bro, who puts away the tool he is using. */
void bro_set_table_sprite(struct FieldObj *obj, u8 table_id)
{
    u32 stage = obj->state;
    u32 facing = obj->dir;

    if (obj->action >= BRO_HAMMER_SWING && obj->action <= BRO_HAMMER_HIT_LOW)
    {
        bro_end_hammer(obj);
    }
    else if (obj->action >= BRO_HAND_CHARGE && obj->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(obj);
    }
    obj->state = stage;
    obj->dir = facing;
    obj_set_table_sprite(obj, table_id);
}

/* The same for obj_override_table_sprite. */
void bro_override_table_sprite(struct FieldObj *obj, u8 value)
{
    u32 state = obj->state;
    u32 dir = obj->dir;

    if (obj->action >= BRO_HAMMER_SWING && obj->action <= BRO_HAMMER_HIT_LOW)
    {
        bro_end_hammer(obj);
    }
    else if (obj->action >= BRO_HAND_CHARGE && obj->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(obj);
    }
    obj->state = state;
    obj->dir = dir;
    obj_override_table_sprite(obj, value);
}

/* Moves the bro by his speed, and up or down if he jumps. */
void bro_step_motion(struct FieldObj *obj, struct FieldObj **entries)
{
    if (obj->active != 0)
    {
        if (obj->moveMode == 0)
        {
            obj->posX += obj->speedX;
            obj->posY += obj->speedY;
        }
        if (!obj->moveHeld)
        {
            obj_step_jump(obj);
        }
    }
}

/* Constructor of an enemy, with its body if its definition has one. It stays away once it has been defeated. */
struct FieldObj *enemy_init(struct FieldObj *obj, u32 defId, u32 childArg)
{
    u8 defIndex;

    obj_init(obj, defId, childArg);
    obj->klass = &gEnemyClass;
    obj->climbsInAir = 0;
    if (enemy_find_body_def(defId, &defIndex, obj) != 0)
    {
        struct FieldObj **childSlot = &obj->u.enemy.body;

        *childSlot = enemy_body_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemyBody, 1),
                                     -1, childArg, defIndex, obj);
    }
    obj->u.enemy.behaves = 1;
    obj->u.enemy.afterBattle = 0;
    if (test_flag(gSaveData->roomFlags, NULL, obj->defWord1.bits.flagId + 0x960) == 1)
    {
        obj->active = 0;
        obj->visible = 0;
        if (obj->u.enemy.body != NULL)
        {
            obj->u.enemy.body->active = 0;
            obj->u.enemy.body->visible = 0;
        }
    }
    return obj;
}

/* A bro comes out of the ground below the enemy: it is thrown up. */
void enemy_start_toss(struct FieldObj *obj)
{
    obj->u.enemy.spinStep = 1;
    obj->u.enemy.savedAirborne = obj->airborne & 1;
    obj->airborne = 0;
    obj->u.enemy.behaves = 0;
    obj->u.enemy.savedHeading = obj->heading;
    if (obj->u.enemy.stateSaved == 0)
    {
        obj->u.enemy.stateSaved = 1;
        obj->u.enemy.savedState = obj->state;
    }
    obj->state = OBJ_STATE_TURN_STILL;
    obj_jump_to_height(obj, 0x40, 0x20, -1);
}

/* One frame of it: spinning up and down again, a pause, then shaking its head for a second before it goes
 * on. */
void enemy_step_toss(struct FieldObj *obj)
{
    if (obj->active && obj->visible)
    {
        u32 mode = obj->u.enemy.spinStep;

        switch (mode)
        {
        case 1:
            if (obj->zOffset <= 0)
            {
                obj->heading = 0x80;
                obj->zOffset = 0;
                obj->u.enemy.spinTimer = 3;
                obj->u.enemy.spinStep = 2;
            }
            else
            {
                obj->heading += 0x10;
            }
            break;
        case 2:
        {
            u32 timer = obj->u.enemy.spinTimer - 1;

            obj->u.enemy.spinTimer = timer;
            if ((timer << 24) == 0)
            {
                obj->u.enemy.spinTimer = 60;
                obj->u.enemy.spinStep = 3;
            }
            break;
        }
        case 3:
        {
            u32 timer = obj->u.enemy.spinTimer - 1;
            s8 left;

            obj->u.enemy.spinTimer = timer;
            left = timer;
            if (left == 0)
            {
                obj->airborne = obj->u.enemy.savedAirborne;
                obj->heading = obj->u.enemy.savedHeading;
                obj->spriteOfsX = 0;
                obj->u.enemy.behaves = 1;
                if (obj->u.enemy.statePending)
                {
                    obj->u.enemy.pendingState = obj->u.enemy.savedState;
                }
                else
                {
                    obj->state = obj->u.enemy.savedState;
                }
                obj->u.enemy.stateSaved = 0;
                obj->u.enemy.spinStep = 0;
            }
            else
            {
                s32 wobble = timer & mode; /* mode is 3 here */

                switch (wobble)
                {
                case 0:
                case 2:
                    obj->spriteOfsX = 0;
                    break;
                case 1:
                    obj->spriteOfsX = 0xFF;
                    break;
                case 3:
                    obj->spriteOfsX = 1;
                    break;
                }
            }
            break;
        }
        }
    }
}

/* The bros have won: the enemy blinks away, and its game flag keeps it away. */
void enemy_start_defeat(struct FieldObj *obj)
{
    obj->active = 0;
    obj->u.enemy.afterBattle = ENEMY_DEFEATED;
    obj->sprite->flags.bits.hold = 1;
    OBJ_CALL(obj, startBlink, 2);
    if (obj->u.enemy.body != NULL && obj->u.enemy.body->visible)
    {
        obj->u.enemy.body->active = 0;
        obj->u.enemy.body->sprite->flags.bits.hold = 1;
        OBJ_CALL(obj->u.enemy.body, startBlink, 2);
    }
    set_flag(gSaveData->roomFlags, NULL, obj->defWord1.bits.flagId + 0x960, 1);
}

/* The bros have fled: the enemy blinks and does nothing until enemy_end_blink. */
void enemy_start_recovery(struct FieldObj *obj)
{
    obj->active = 0;
    obj->u.enemy.afterBattle = ENEMY_ESCAPED_FROM;
    if (obj->u.enemy.spinStep != 0)
    {
        obj->u.enemy.spinStep = 0;
        obj->zOffset = 0;
        obj->airborne = obj->u.enemy.savedAirborne;
        obj->heading = obj->u.enemy.savedHeading;
        obj->spriteOfsX = 0;
        obj->u.enemy.pendingState = obj->u.enemy.savedState;
        obj->u.enemy.stateSaved = 0;
    }
    OBJ_CALL(obj, startBlink, 1);
    if (obj->u.enemy.body != NULL && obj->u.enemy.body->visible)
    {
        obj->u.enemy.body->active = 0;
        OBJ_CALL(obj->u.enemy.body, startBlink, 1);
    }
}

/* Lets the enemy go on once it has stopped blinking. */
void enemy_end_blink(struct FieldObj *obj)
{
    if (obj->u.enemy.afterBattle != 0 && obj->blinkMode == 0)
    {
        if (obj->u.enemy.afterBattle == ENEMY_ESCAPED_FROM)
        {
            obj->active = 1;
            if (obj->u.enemy.body != NULL && obj->u.enemy.body->visible)
            {
                obj->u.enemy.body->active = 1;
                if (obj->u.enemy.body->u.body.statePending)
                {
                    obj->u.enemy.body->state = obj->u.enemy.body->u.body.pendingState;
                    obj->u.enemy.body->u.body.statePending = 0;
                }
            }
            if (obj->u.enemy.statePending)
            {
                obj->state = obj->u.enemy.pendingState;
                obj->u.enemy.statePending = 0;
            }
            obj->u.enemy.behaves = 1;
        }
        obj->u.enemy.afterBattle = 0;
    }
}

/* Constructor of an enemy's body. It is hidden until the enemy leaves it to it. */
struct FieldObj *enemy_body_init(struct FieldObj *obj, u32 def, u32 index, u32 defIndex,
                                 struct FieldObj *linked)
{
    u8 d8 = defIndex;

    obj_init(obj, def, index);
    obj->klass = &gEnemyBodyClass;
    enemy_body_load_def(d8, linked, obj);
    obj->active = 0;
    obj->visible = 0;
    obj->u.body.enemy = linked;
    return obj;
}

void enemy_update_depth(struct FieldObj *obj, struct FieldObj **entries, u32 cellStep)
{
    u8 step = cellStep;

    obj_update_depth(obj, entries, step);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, updateDepth, entries, step);
}

u32 enemy_stop_at_tiles(struct FieldObj *obj)
{
    u32 result = obj_stop_at_tiles(obj);

    if (obj->u.enemy.body != NULL)
    {
        result = OBJ_CALL(obj->u.enemy.body, stopAtTiles);
    }
    return result;
}

void enemy_resolve_contacts(struct FieldObj *obj, struct FieldObj **entries, s32 count, u32 flag)
{
    u8 flag8 = flag;

    obj_resolve_contacts(obj, entries, count, flag8);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, resolveContacts, entries, count, flag8);
}

void enemy_clear_contacts(struct FieldObj *obj)
{
    obj_clear_contacts(obj);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, clearContacts);
}

struct OamNode *enemy_emit_shadow(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **entries)
{
    struct OamNode *next = obj_emit_shadow(obj, oam, entries);

    if (obj->u.enemy.body != NULL)
    {
        next = OBJ_CALL(obj->u.enemy.body, emitShadow, oam, entries);
    }
    return next;
}

void enemy_step_blink(struct FieldObj *obj)
{
    obj_step_blink(obj);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, stepBlink);
}

void enemy_update_priority(struct FieldObj *obj)
{
    obj_update_priority(obj);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, updatePriority);
}

void enemy_place_sprite(struct FieldObj *obj, u32 camX, u32 camY, struct FieldObj **entries)
{
    s32 x = (s16)camX;
    s32 y = (s16)camY;

    obj_place_sprite(obj, x, y, entries);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, placeSprite, x, y, entries);
}

void enemy_show_sprite(struct FieldObj *obj)
{
    obj_show_sprite(obj);
    if (obj->u.enemy.body != NULL && obj->u.enemy.body->active)
    {
        OBJ_CALL(obj->u.enemy.body, showSprite);
    }
}

void enemy_store_previous(struct FieldObj *obj)
{
    obj_store_previous(obj);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, storePrevious);
}

void enemy_refresh_motion(struct FieldObj *obj, u32 force)
{
    obj_refresh_motion(obj, force);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, refreshMotion, force);
}

void enemy_save_sprite(struct FieldObj *obj)
{
    obj_save_sprite(obj);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, saveSprite);
}

void enemy_create_sprites(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    obj_build_sprite(obj, ids, extras, table);
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, createSprite, ids, extras, table);
}

/* Brings a defeated enemy back: clears its game flag. */
void enemy_revive(struct FieldObj *obj)
{
    set_flag(gSaveData->roomFlags, NULL, obj->defWord1.bits.flagId + 0x960, 0);
    if (obj->u.enemy.startsWithBody)
    {
        obj->u.enemy.body->active = 1;
        OBJ_CALL(obj, showSprite);
    }
}

static inline void obj_destroy_inl(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
    {
        heap_delete(obj);
    }
}

/* Destructor, also of its body. */
void enemy_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gEnemyClass;
    if (obj->u.enemy.body != NULL)
        OBJ_CALL(obj->u.enemy.body, destroy, 3);
    obj_destroy_inl(obj, flags);
}
