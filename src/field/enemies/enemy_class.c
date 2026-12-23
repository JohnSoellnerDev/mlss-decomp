/* Where an enemy and the bodies of an enemy differ from the base class of the map objects. */

#include "global.h"
#include "field/enemies/enemy_class.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_floor.h"
#include "field/obj_state.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/field_obj_class.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/heap.h"

extern const u8 gHeapTagEnemyBody[];

/* Constructor of an enemy, with its body if its definition has one. It stays away once it has been
 * defeated. */
struct FieldObj *enemy_init(struct FieldObj *enemy, u32 defId, u32 index)
{
    u8 bodyDef;

    obj_init(enemy, defId, index);
    enemy->klass = &gEnemyClass;
    enemy->climbsInAir = 0;
    if (enemy_find_body_def(defId, &bodyDef, enemy) != 0)
    {
        struct FieldObj **body = &enemy->u.enemy.body;

        *body = enemy_body_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemyBody, 1), -1,
                                index, bodyDef, enemy);
    }
    enemy->u.enemy.behaves = 1;
    enemy->u.enemy.afterBattle = 0;
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ENEMY_DEFEATED(enemy->defWord1.bits.flagId)) == 1)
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
    enemy->u.enemy.spinStep = TOSS_SPIN;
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
    obj_jump_to_height(enemy, 64, 32, -1);
}

/* One frame of it: spinning up and down again, a pause, then shaking its head for a second before it goes
 * on. */
void enemy_step_toss(struct FieldObj *enemy)
{
    if (enemy->active && enemy->visible)
    {
        u32 step = enemy->u.enemy.spinStep;

        switch (step)
        {
        case TOSS_SPIN:
            if (enemy->zOffset <= 0)
            {
                enemy->heading = DIR8_HEADING(DIR8_DOWN);
                enemy->zOffset = 0;
                enemy->u.enemy.spinTimer = 3;
                enemy->u.enemy.spinStep = TOSS_PAUSE;
            }
            else
            {
                enemy->heading += DIR8_HEADING(1) / 2;
            }
            break;
        case TOSS_PAUSE:
            if (--enemy->u.enemy.spinTimer == 0)
            {
                enemy->u.enemy.spinTimer = 60;
                enemy->u.enemy.spinStep = TOSS_SHAKE;
            }
            break;
        case TOSS_SHAKE:
        {
            u32 timer = enemy->u.enemy.spinTimer - 1;

            enemy->u.enemy.spinTimer = timer;
            if ((s8)timer == 0)
            {
                enemy->airborne = enemy->u.enemy.savedAirborne;
                enemy->heading = enemy->u.enemy.savedHeading;
                enemy->spriteOfsX = 0;
                enemy->u.enemy.behaves = 1;
                if (enemy->u.enemy.statePending)
                    enemy->u.enemy.pendingState = enemy->u.enemy.savedState;
                else
                    enemy->state = enemy->u.enemy.savedState;
                enemy->u.enemy.stateSaved = 0;
                enemy->u.enemy.spinStep = TOSS_NONE;
            }
            else
            {
                s32 phase = timer & step; /* step is 3 here */

                switch (phase)
                {
                case 0:
                case 2:
                    enemy->spriteOfsX = 0;
                    break;
                case 1:
                    enemy->spriteOfsX = -1;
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
    OBJ_CALL(enemy, startBlink, BLINK_FASTER);
    if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->visible)
    {
        enemy->u.enemy.body->active = 0;
        enemy->u.enemy.body->sprite->flags.bits.hold = 1;
        OBJ_CALL(enemy->u.enemy.body, startBlink, BLINK_FASTER);
    }
    set_flag(gGameVars->roomFlags, NULL, FLAG_ENEMY_DEFEATED(enemy->defWord1.bits.flagId), 1);
}

/* The bros have fled: the enemy blinks and does nothing until enemy_end_blink. */
void enemy_start_recovery(struct FieldObj *enemy)
{
    enemy->active = 0;
    enemy->u.enemy.afterBattle = ENEMY_ESCAPED_FROM;
    if (enemy->u.enemy.spinStep != TOSS_NONE)
    {
        enemy->u.enemy.spinStep = TOSS_NONE;
        enemy->zOffset = 0;
        enemy->airborne = enemy->u.enemy.savedAirborne;
        enemy->heading = enemy->u.enemy.savedHeading;
        enemy->spriteOfsX = 0;
        enemy->u.enemy.pendingState = enemy->u.enemy.savedState;
        enemy->u.enemy.stateSaved = 0;
    }
    OBJ_CALL(enemy, startBlink, BLINK_SLOWER);
    if (enemy->u.enemy.body != NULL && enemy->u.enemy.body->visible)
    {
        enemy->u.enemy.body->active = 0;
        OBJ_CALL(enemy->u.enemy.body, startBlink, BLINK_SLOWER);
    }
}

/* Lets the enemy go on once it has stopped blinking. */
void enemy_end_blink(struct FieldObj *enemy)
{
    if (enemy->u.enemy.afterBattle != 0 && enemy->blinkMode == BLINK_OFF)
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
struct FieldObj *enemy_body_init(struct FieldObj *body, u32 def, u32 index, u32 bodyDefArg,
                                 struct FieldObj *enemy)
{
    u8 bodyDef = bodyDefArg;

    obj_init(body, def, index);
    body->klass = &gEnemyBodyClass;
    enemy_body_load_def(bodyDef, enemy, body);
    body->active = 0;
    body->visible = 0;
    body->u.body.enemy = enemy;
    return body;
}

void enemy_update_depth(struct FieldObj *enemy, struct FieldObj **entries, u32 cellStepArg)
{
    u8 cellStep = cellStepArg;

    obj_update_depth(enemy, entries, cellStep);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, updateDepth, entries, cellStep);
}

u32 enemy_stop_at_tiles(struct FieldObj *enemy)
{
    u32 stoppedSides = obj_stop_at_tiles(enemy);

    if (enemy->u.enemy.body != NULL)
        stoppedSides = OBJ_CALL(enemy->u.enemy.body, stopAtTiles);
    return stoppedSides;
}

void enemy_resolve_contacts(struct FieldObj *enemy, struct FieldObj **entries, s32 count, u32 buriedArg)
{
    u8 buried = buriedArg;

    obj_resolve_contacts(enemy, entries, count, buried);
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, resolveContacts, entries, count, buried);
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
        next = OBJ_CALL(enemy->u.enemy.body, emitShadow, oam, entries);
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
    set_flag(gGameVars->roomFlags, NULL, FLAG_ENEMY_DEFEATED(enemy->defWord1.bits.flagId), 0);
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
        heap_delete(obj);
}

/* Destructor, also of its body. */
void enemy_destroy(struct FieldObj *enemy, u32 flags)
{
    enemy->klass = &gEnemyClass;
    if (enemy->u.enemy.body != NULL)
        OBJ_CALL(enemy->u.enemy.body, destroy, 3);
    obj_destroy_inl(enemy, flags);
}
