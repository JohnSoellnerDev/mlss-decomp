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
void shot_place_sprite(struct WaterShot *shot, s16 camX, s16 camY)
{
    shot->sprite->x = TO_PIXELS(shot->posX) - camX;
    shot->sprite->y = TO_PIXELS(shot->posY - shot->posZ - shot->zOffset) - camY;
    shot->sprite->depth = (shot->depthLayer << 12) | (0x800 - TO_PIXELS(shot->posY));
}

/* Ends the shot and takes its sprite off the list. */
void shot_end(struct WaterShot *shot)
{
    sprite_delist(shot->sprite);
    shot->active = 0;
}

/* Keeps this frame's position for the next one. */
void shot_store_previous(struct WaterShot *shot)
{
    shot->prevX = shot->posX;
    shot->prevY = shot->posY;
    shot->prevZ = shot->posZ;
    shot->prevZOffset = shot->zOffset;
}

/* Constructor of shot number `slot`. */
struct WaterShot *shot_init(struct WaterShot *shot, u32 lo3)
{
    shot->slot = lo3;
    return shot;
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
void bro_settle_on_floor(struct FieldObj *bro, struct FieldObj **entries, u32 a, u32 b)
{
    struct FieldObj *link;
    s32 pos;

    bro_settle_on_tiles(bro, a, b);
    link = NULL;
    if (bro->linkIndex != -1)
    {
        link = entries[bro->linkIndex];
        if (bro->posZ >= link->posZ + link->zOffset + link->boxHeight)
        {
            bro->prev.standingOn = 0xFF;
            bro->standingOn = -1;
            bro->linkIndex = -1;
            link = NULL;
        }
    }
    pos = bro->posZ;
    if (link != NULL)
    {
        pos += link->zOffset + link->boxHeight;
    }
    bro->depth = pos;
}

/* obj_stop_at_tiles for a bro, who can stand on the corners of tiles during a technique. */
u8 bro_stop_at_tiles(struct FieldObj *bro)
{
    u8 moved = 0;

    if ((bro->active && bro->stoppedByTiles) && (FIELD_OBJ_BYTE(bro, 0x35A) & 2) == 0)
    {
        bro->u.bro.slideX = bro->posX;
        bro->u.bro.slideY = bro->posY;
        moved = obj_stop_at_tiles(bro);
    }
    return moved;
}

/* How much the stairs slow the bro down, by his direction. */
void bro_update_slowdown(struct FieldObj *bro)
{
    if (bro->jumpFrame == -1 && bro->moveMode == 0)
    {
        u32 facing = gFacingTable[((bro->heading >> 5) << 2) + bro->slopeDir];
        bro->u.bro.slowdown = facing;
    }
}

/* Ends talking or looking: the bro's button gets back the actions and the choice it had before. */
void bro_restore_action_set(struct FieldObj *bro)
{
    if (bro->u.bro.button->savedPos[1] != -1)
    {
        bro->u.bro.button->actionSet = bro->u.bro.button->nextActionSet;
        bro->u.bro.button->listPos[!bro->u.bro.leads] = bro->u.bro.button->savedPos[1];
        bro->u.bro.button->savedPos[1] = -1;
    }
}

/* Puts the hammer away. */
void bro_end_hammer(struct FieldObj *bro)
{
    u32 spriteId;

    bro->state = OBJ_STATE_TURN_WALK;
    if (bro->index == 0)
    {
        if (bro->u.bro.mini)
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
    bro_set_sprite(bro, spriteId);
    bro->action = ACTION_STAND;
    bro->shadowOnGround = 0;
}

/* The bro bends over (bro_end_exhausted). */
void bro_start_exhausted(struct FieldObj *bro)
{
    u32 spriteId;

    bro->state = OBJ_STATE_TURN_PLAY;
    if (bro->index != 0)
    {
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;
    }
    else
    {
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;
        spriteId -= 0x15;
    }
    bro_set_sprite(bro, spriteId);
    bro->u.bro.exhausted = 1;
}

/* obj_set_table_sprite for a bro, who puts away the tool he is using. */
void bro_set_table_sprite(struct FieldObj *bro, u8 table_id)
{
    u32 stage = bro->state;
    u32 facing = bro->dir;

    if (bro->action >= BRO_HAMMER_SWING && bro->action <= BRO_HAMMER_HIT_LOW)
    {
        bro_end_hammer(bro);
    }
    else if (bro->action >= BRO_HAND_CHARGE && bro->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(bro);
    }
    bro->state = stage;
    bro->dir = facing;
    obj_set_table_sprite(bro, table_id);
}

/* The same for obj_override_table_sprite. */
void bro_override_table_sprite(struct FieldObj *bro, u8 value)
{
    u32 state = bro->state;
    u32 dir = bro->dir;

    if (bro->action >= BRO_HAMMER_SWING && bro->action <= BRO_HAMMER_HIT_LOW)
    {
        bro_end_hammer(bro);
    }
    else if (bro->action >= BRO_HAND_CHARGE && bro->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(bro);
    }
    bro->state = state;
    bro->dir = dir;
    obj_override_table_sprite(bro, value);
}

/* Moves the bro by his speed, and up or down if he jumps. */
void bro_step_motion(struct FieldObj *bro, struct FieldObj **entries)
{
    if (bro->active != 0)
    {
        if (bro->moveMode == 0)
        {
            bro->posX += bro->speedX;
            bro->posY += bro->speedY;
        }
        if (!bro->moveHeld)
        {
            obj_step_jump(bro);
        }
    }
}

/* Constructor of an enemy, with its body if its definition has one. It stays away once it has been defeated. */
struct FieldObj *enemy_init(struct FieldObj *enemy, u32 defId, u32 childArg)
{
    u8 defIndex;

    obj_init(enemy, defId, childArg);
    enemy->klass = &gEnemyClass;
    enemy->climbsInAir = 0;
    if (enemy_find_body_def(defId, &defIndex, enemy) != 0)
    {
        struct FieldObj **childSlot = &enemy->u.enemy.body;

        *childSlot = enemy_body_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemyBody, 1),
                                     -1, childArg, defIndex, enemy);
    }
    enemy->u.enemy.behaves = 1;
    enemy->u.enemy.afterBattle = 0;
    if (test_flag(gGameVars->roomFlags, NULL, enemy->defWord1.bits.flagId + 0x960) == 1)
    {
        enemy->active = 0;
        enemy->visible = 0;
        if (enemy->u.enemy.body != NULL)
        {
            enemy->u.enemy.body->active = 0;
            enemy->u.enemy.body->visible = 0;
        }
    }
    return enemy;
}

/* A bro comes out of the ground below the enemy: it is thrown up. */
void enemy_start_toss(struct FieldObj *enemy)
{
    enemy->u.enemy.spinStep = 1;
    enemy->u.enemy.savedAirborne = enemy->airborne & 1;
    enemy->airborne = 0;
    enemy->u.enemy.behaves = 0;
    enemy->u.enemy.savedHeading = enemy->heading;
    if (enemy->u.enemy.stateSaved == 0)
    {
        enemy->u.enemy.stateSaved = 1;
        enemy->u.enemy.savedState = enemy->state;
    }
    enemy->state = OBJ_STATE_TURN_STILL;
    obj_jump_to_height(enemy, 0x40, 0x20, -1);
}

/* One frame of it: spinning up and down again, a pause, then shaking its head for a second before it goes
 * on. */
void enemy_step_toss(struct FieldObj *enemy)
{
    if (enemy->active && enemy->visible)
    {
        u32 mode = enemy->u.enemy.spinStep;

        switch (mode)
        {
        case 1:
            if (enemy->zOffset <= 0)
            {
                enemy->heading = 0x80;
                enemy->zOffset = 0;
                enemy->u.enemy.spinTimer = 3;
                enemy->u.enemy.spinStep = 2;
            }
            else
            {
                enemy->heading += 0x10;
            }
            break;
        case 2:
        {
            u32 timer = enemy->u.enemy.spinTimer - 1;

            enemy->u.enemy.spinTimer = timer;
            if ((timer << 24) == 0)
            {
                enemy->u.enemy.spinTimer = 60;
                enemy->u.enemy.spinStep = 3;
            }
            break;
        }
        case 3:
        {
            u32 timer = enemy->u.enemy.spinTimer - 1;
            s8 left;

            enemy->u.enemy.spinTimer = timer;
            left = timer;
            if (left == 0)
            {
                enemy->airborne = enemy->u.enemy.savedAirborne;
                enemy->heading = enemy->u.enemy.savedHeading;
                enemy->spriteOfsX = 0;
                enemy->u.enemy.behaves = 1;
                if (enemy->u.enemy.statePending)
                {
                    enemy->u.enemy.pendingState = enemy->u.enemy.savedState;
                }
                else
                {
                    enemy->state = enemy->u.enemy.savedState;
                }
                enemy->u.enemy.stateSaved = 0;
                enemy->u.enemy.spinStep = 0;
            }
            else
            {
                s32 wobble = timer & mode; /* mode is 3 here */

                switch (wobble)
                {
                case 0:
                case 2:
                    enemy->spriteOfsX = 0;
                    break;
                case 1:
                    enemy->spriteOfsX = 0xFF;
                    break;
                case 3:
                    enemy->spriteOfsX = 1;
                    break;
                }
            }
            break;
        }
        }
    }
}

/* The bros have won: the enemy blinks away, and its game flag keeps it away. */
void enemy_start_defeat(struct FieldObj *enemy)
{
    enemy->active = 0;
    enemy->u.enemy.afterBattle = ENEMY_DEFEATED;
    enemy->sprite->flags.bits.hold = 1;
    OBJ_CALL(enemy, startBlink, 2);
    if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->visible)
    {
        enemy->u.enemy.body->active = 0;
        enemy->u.enemy.body->sprite->flags.bits.hold = 1;
        OBJ_CALL(enemy->u.enemy.body, startBlink, 2);
    }
    set_flag(gGameVars->roomFlags, NULL, enemy->defWord1.bits.flagId + 0x960, 1);
}

/* The bros have fled: the enemy blinks and does nothing until enemy_end_blink. */
void enemy_start_recovery(struct FieldObj *enemy)
{
    enemy->active = 0;
    enemy->u.enemy.afterBattle = ENEMY_ESCAPED_FROM;
    if (enemy->u.enemy.spinStep != 0)
    {
        enemy->u.enemy.spinStep = 0;
        enemy->zOffset = 0;
        enemy->airborne = enemy->u.enemy.savedAirborne;
        enemy->heading = enemy->u.enemy.savedHeading;
        enemy->spriteOfsX = 0;
        enemy->u.enemy.pendingState = enemy->u.enemy.savedState;
        enemy->u.enemy.stateSaved = 0;
    }
    OBJ_CALL(enemy, startBlink, 1);
    if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->visible)
    {
        enemy->u.enemy.body->active = 0;
        OBJ_CALL(enemy->u.enemy.body, startBlink, 1);
    }
}

/* Lets the enemy go on once it has stopped blinking. */
void enemy_end_blink(struct FieldObj *enemy)
{
    if (enemy->u.enemy.afterBattle != 0 && enemy->blinkMode == 0)
    {
        if (enemy->u.enemy.afterBattle == ENEMY_ESCAPED_FROM)
        {
            enemy->active = 1;
            if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->visible)
            {
                enemy->u.enemy.body->active = 1;
                if (enemy->u.enemy.body->u.body.statePending)
                {
                    enemy->u.enemy.body->state = enemy->u.enemy.body->u.body.pendingState;
                    enemy->u.enemy.body->u.body.statePending = 0;
                }
            }
            if (enemy->u.enemy.statePending)
            {
                enemy->state = enemy->u.enemy.pendingState;
                enemy->u.enemy.statePending = 0;
            }
            enemy->u.enemy.behaves = 1;
        }
        enemy->u.enemy.afterBattle = 0;
    }
}

/* Constructor of an enemy's body. It is hidden until the enemy leaves it to it. */
struct FieldObj *enemy_body_init(struct FieldObj *enemy, u32 def, u32 index, u32 defIndex,
                                 struct FieldObj *linked)
{
    u8 d8 = defIndex;

    obj_init(enemy, def, index);
    enemy->klass = &gEnemyBodyClass;
    enemy_body_load_def(d8, linked, enemy);
    enemy->active = 0;
    enemy->visible = 0;
    enemy->u.body.enemy = linked;
    return enemy;
}

void enemy_update_depth(struct FieldObj *enemy, struct FieldObj **entries, u32 cellStep)
{
    u8 step = cellStep;

    obj_update_depth(enemy, entries, step);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, updateDepth, entries, step);
}

u32 enemy_stop_at_tiles(struct FieldObj *enemy)
{
    u32 result = obj_stop_at_tiles(enemy);

    if (enemy->u.enemy.body != NULL)
    {
        result = OBJ_CALL(enemy->u.enemy.body, stopAtTiles);
    }
    return result;
}

void enemy_resolve_contacts(struct FieldObj *enemy, struct FieldObj **entries, s32 count, u32 flag)
{
    u8 flag8 = flag;

    obj_resolve_contacts(enemy, entries, count, flag8);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, resolveContacts, entries, count, flag8);
}

void enemy_clear_contacts(struct FieldObj *enemy)
{
    obj_clear_contacts(enemy);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, clearContacts);
}

struct OamNode *enemy_emit_shadow(struct FieldObj *enemy, struct OamNode *oam, struct FieldObj **entries)
{
    struct OamNode *next = obj_emit_shadow(enemy, oam, entries);

    if (enemy->u.enemy.body != NULL)
    {
        next = OBJ_CALL(enemy->u.enemy.body, emitShadow, oam, entries);
    }
    return next;
}

void enemy_step_blink(struct FieldObj *enemy)
{
    obj_step_blink(enemy);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, stepBlink);
}

void enemy_update_priority(struct FieldObj *enemy)
{
    obj_update_priority(enemy);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, updatePriority);
}

void enemy_place_sprite(struct FieldObj *enemy, u32 camX, u32 camY, struct FieldObj **entries)
{
    s32 x = (s16)camX;
    s32 y = (s16)camY;

    obj_place_sprite(enemy, x, y, entries);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, placeSprite, x, y, entries);
}

void enemy_show_sprite(struct FieldObj *enemy)
{
    obj_show_sprite(enemy);
    if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->active)
    {
        OBJ_CALL(enemy->u.enemy.body, showSprite);
    }
}

void enemy_store_previous(struct FieldObj *enemy)
{
    obj_store_previous(enemy);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, storePrevious);
}

void enemy_refresh_motion(struct FieldObj *enemy, u32 force)
{
    obj_refresh_motion(enemy, force);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, refreshMotion, force);
}

void enemy_save_sprite(struct FieldObj *enemy)
{
    obj_save_sprite(enemy);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, saveSprite);
}

void enemy_create_sprites(struct FieldObj *enemy, const u16 *ids, const u16 *extras, void *table)
{
    obj_build_sprite(enemy, ids, extras, table);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, createSprite, ids, extras, table);
}

/* Brings a defeated enemy back: clears its game flag. */
void enemy_revive(struct FieldObj *enemy)
{
    set_flag(gGameVars->roomFlags, NULL, enemy->defWord1.bits.flagId + 0x960, 0);
    if (enemy->u.enemy.startsWithBody)
    {
        enemy->u.enemy.body->active = 1;
        OBJ_CALL(enemy, showSprite);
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
void enemy_destroy(struct FieldObj *enemy, u32 flags)
{
    enemy->klass = &gEnemyClass;
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, destroy, 3);
    obj_destroy_inl(enemy, flags);
}
