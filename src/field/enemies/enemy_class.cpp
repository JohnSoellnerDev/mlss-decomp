/* Where an enemy and the bodies of an enemy differ from the base class of the map objects. */

#include "global.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "system/heap.h"

/* Constructor of an enemy, with its body if its definition has one. It stays away once it has been
 * defeated. */
Enemy::Enemy(u32 defId, u32 index) : FieldObj(defId, index)
{
    u8 bodyDef;

    climbsInAir = 0;

    if (enemy_find_body_def(defId, &bodyDef, this))
    {
        body = new (HEAP_EWRAM, "FMCH", true) EnemyBody(-1, index, bodyDef, this);
    }

    behaves = 1;
    afterBattle = 0;

    if (test_flag(gGameVars->roomFlags, NULL, defWord1.bits.flagId + FLAG_ENEMY_DEFEATED_BASE) == 1)
    {
        active = 0;
        visible = 0;

        if (body != NULL)
        {
            body->active = 0;
            body->visible = 0;
        }
    }
}

/* A bro comes out of the ground below the enemy: it is thrown up. */
void Enemy::start_toss()
{
    spinStep = TOSS_SPIN;
    savedAirborne = airborne;
    airborne = 0;
    behaves = 0;
    savedHeading = heading;

    if (stateSaved == 0)
    {
        stateSaved = 1;
        savedState = state;
    }

    state = OBJ_STATE_TURN_STILL;
    jump_to_height(64, 32, -1);
}

/* One frame of it: spinning up and down again, a pause, then shaking its head for a second before it goes
 * on. */
void Enemy::step_toss()
{
    if (active && visible)
    {
        u32 step = spinStep;

        switch (step)
        {
        case TOSS_SPIN:
            /* in the air it turns on; on the ground it faces down and pauses */
            if (zOffset <= 0)
            {
                heading = DIR8_DOWN << 5;
                zOffset = 0;
                spinTimer = 3;
                spinStep = TOSS_PAUSE;
            }
            else
            {
                heading += (1 << 5) / 2;
            }

            break;

        case TOSS_PAUSE:
            /* the pause is over: the head shakes for 60 frames */
            if (--spinTimer == 0)
            {
                spinTimer = 60;
                spinStep = TOSS_SHAKE;
            }

            break;

        case TOSS_SHAKE:
            /* the shake is over: the enemy gets its old state and heading back */
            if (--spinTimer == 0)
            {
                airborne = savedAirborne;
                heading = savedHeading;
                spriteOfsX = 0;
                behaves = 1;

                if (statePending)
                    pendingState = savedState;
                else
                    state = savedState;

                stateSaved = 0;
                spinStep = TOSS_NONE;
            }
            else
            {
                /* the head shakes: left, centre, right, centre */
                switch (spinTimer & 3)
                {
                case 0:
                case 2:
                    spriteOfsX = 0;
                    break;

                case 1:
                    spriteOfsX = -1;
                    break;

                case 3:
                    spriteOfsX = 1;
                    break;
                }
            }

            break;
        }
    }
}

/* The bros have won: the enemy blinks away, and its game flag keeps it away. */
void Enemy::start_defeat()
{
    active = 0;
    afterBattle = ENEMY_DEFEATED;
    sprite->hold = 1;
    start_blink(BLINK_FASTER);

    if (body != NULL && body->visible)
    {
        body->active = 0;
        body->sprite->hold = 1;
        body->start_blink(BLINK_FASTER);
    }

    set_flag(gGameVars->roomFlags, NULL, defWord1.bits.flagId + FLAG_ENEMY_DEFEATED_BASE, true);
}

/* The bros have fled: the enemy blinks and does nothing until Enemy::end_blink. */
void Enemy::start_recovery()
{
    active = 0;
    afterBattle = ENEMY_ESCAPED_FROM;

    if (spinStep != TOSS_NONE)
    {
        spinStep = TOSS_NONE;
        zOffset = 0;
        airborne = savedAirborne;
        heading = savedHeading;
        spriteOfsX = 0;
        pendingState = savedState;
        stateSaved = 0;
    }

    start_blink(BLINK_SLOWER);

    if (body != NULL && body->visible)
    {
        body->active = 0;
        body->start_blink(BLINK_SLOWER);
    }
}

/* Lets the enemy go on once it has stopped blinking. */
void Enemy::end_blink()
{
    if (afterBattle != 0 && blinkMode == BLINK_OFF)
    {
        if (afterBattle == ENEMY_ESCAPED_FROM)
        {
            active = 1;

            if (body != NULL && body->visible)
            {
                body->active = 1;

                if (body->statePending)
                {
                    body->state = body->pendingState;
                    body->statePending = 0;
                }
            }

            if (statePending)
            {
                state = pendingState;
                statePending = 0;
            }

            behaves = 1;
        }

        afterBattle = 0;
    }
}

/* Destructor, also of its body. */
Enemy::~Enemy()
{
    delete body;
}

/* Brings a defeated enemy back: clears its game flag. */
void Enemy::revive()
{
    set_flag(gGameVars->roomFlags, NULL, defWord1.bits.flagId + FLAG_ENEMY_DEFEATED_BASE, false);

    if (startsWithBody)
    {
        body->active = 1;
        show_sprite();
    }
}

void Enemy::create_sprite(const u16 *ids, const u16 *extras, PaletteFader *table)
{
    FieldObj::create_sprite(ids, extras, table);
    if (body != NULL)
        body->create_sprite(ids, extras, table);
}

void Enemy::save_sprite()
{
    FieldObj::save_sprite();
    if (body != NULL)
        body->save_sprite();
}

void Enemy::refresh_motion(u32 force)
{
    FieldObj::refresh_motion(force);
    if (body != NULL)
        body->refresh_motion(force);
}

void Enemy::store_previous()
{
    FieldObj::store_previous();
    if (body != NULL)
        body->store_previous();
}

void Enemy::show_sprite()
{
    FieldObj::show_sprite();

    if (body != NULL && body->active)
    {
        body->show_sprite();
    }
}

void Enemy::place_sprite(s16 camX, s16 camY, FieldObj **entries)
{
    FieldObj::place_sprite(camX, camY, entries);
    if (body != NULL)
        body->place_sprite(camX, camY, entries);
}

void Enemy::update_priority()
{
    FieldObj::update_priority();
    if (body != NULL)
        body->update_priority();
}

void Enemy::step_blink()
{
    FieldObj::step_blink();
    if (body != NULL)
        body->step_blink();
}

OamNode *Enemy::emit_shadow(OamNode *oam, FieldObj **entries)
{
    OamNode *next = FieldObj::emit_shadow(oam, entries);

    if (body != NULL)
        next = body->emit_shadow(oam, entries);
    return next;
}

void Enemy::clear_contacts()
{
    FieldObj::clear_contacts();
    if (body != NULL)
        body->clear_contacts();
}

void Enemy::resolve_contacts(FieldObj **entries, s32 count, u8 buried)
{
    FieldObj::resolve_contacts(entries, count, buried);
    if (body != NULL)
        body->resolve_contacts(entries, count, buried);
}

/* The result is that of the last call: the return statement is missing. */
u8 Enemy::stop_at_tiles()
{
    FieldObj::stop_at_tiles();
    if (body != NULL)
        body->stop_at_tiles();
}

void Enemy::update_depth(FieldObj **entries, u8 cellStep)
{
    FieldObj::update_depth(entries, cellStep);
    if (body != NULL)
        body->update_depth(entries, cellStep);
}

/* Constructor of an enemy's body. It is hidden until the enemy leaves it to it. */
EnemyBody::EnemyBody(u32 def, u32 index, u8 bodyDef, Enemy *enemy) : FieldObj(def, index)
{
    enemy_body_load_def(bodyDef, enemy, this);
    active = 0;
    visible = 0;
    this->enemy = enemy;
}
