#ifndef GUARD_SCRIPT_BATTLE_SLOTS_H
#define GUARD_SCRIPT_BATTLE_SLOTS_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/emote.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "battle/battle_engine.h"

/* The slots of the battle scripts: 0-5 are the enemies, 6 and 7 the bros, 8-15 extra objects. */

/* The values of a slot that the scripts read (BattleScript::slot_get_value) and write
 * (BattleScript::cmd_slot_set_stat) */
enum SlotField
{
    /* read only: a bro's saved values, an enemy's template (it has only HP, speed, level, experience and
     * coins) */
    SLOT_FIELD_MAX_HP_BASE,
    SLOT_FIELD_POW_BASE,
    SLOT_FIELD_SPEED_BASE,
    SLOT_FIELD_MAX_BP_BASE,
    SLOT_FIELD_MAX_HP,
    SLOT_FIELD_FULL_POW,
    SLOT_FIELD_FULL_SPEED,
    SLOT_FIELD_MAX_BP,

    /* what the actor has now */
    SLOT_FIELD_HP,
    SLOT_FIELD_POW, /* bros only */
    SLOT_FIELD_SPEED,
    SLOT_FIELD_BP, /* bros only */

    SLOT_FIELD_NONE = 14,
    SLOT_FIELD_DEFENSE,
    SLOT_FIELD_STACHE,
    SLOT_FIELD_STATUS, /* written: gets a status effect */
    SLOT_FIELD_WORK_0, /* the first three words of the attack's own values */
    SLOT_FIELD_WORK_1,
    SLOT_FIELD_WORK_2,

    SLOT_FIELD_LEVEL,
    SLOT_FIELD_EXP,
    SLOT_FIELD_COINS,
    SLOT_FIELD_TURNS,
    SLOT_FIELD_SIDE,
    SLOT_FIELD_ACTIVE,
    SLOT_FIELD_LEVEL_EXP, /* bros only: the experience their level takes */
    SLOT_FIELD_STAYS_UP,
    SLOT_FIELD_HAD_TURN,
    SLOT_FIELD_BATTLE_COINS = 31 /* written: the coins the battle gives, whatever the slot */
};

#endif /* GUARD_SCRIPT_BATTLE_SLOTS_H */
