#ifndef GUARD_SCRIPT_BATTLE_SLOTS_H
#define GUARD_SCRIPT_BATTLE_SLOTS_H

#include "global.h"
#include "globals.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "gfx/sprite_objects.h"

/* The slots of the battle scripts: 0-5 are the enemies, 6 and 7 the bros, 8-15 extra objects. */

/* The slot whose thread runs: a part's (threads 1-6) or a slot's (7-22) */
#define OWN_SLOT(script)          \
    ((script)->state->curThread - \
     ((script)->state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS))

/* The thread of a part, enemies and bros */
#define PART_THREAD(script, idx) (&(script)->state->parts[idx].thread)

/* The thread of a slot */
#define SLOT_THREAD(script, idx) (&(&(script)->state->main + (idx))[BATTLE_THREAD_SLOTS].thread)

/* A speed in the arguments of a command: whole pixels per frame, or ARG_FRACTION | n for n/16 */
#define ARG_FRACTION 0x40
#define ARG_FRACTION_MASK 0xF

/* The values of a slot that the scripts read (slot_get_value) and write (cmd_slot_set_stat) */
enum SlotField
{
    /* read only: a bro's saved values, an enemy's template (it has only HP, speed, level, experience and coins) */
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

static inline struct Actor *slot_actor(s32 slot)
{
    if (slot <= 7)
        return WORLD_SLOT_ACTOR(slot);
    return WORK_SLOT_ACTOR(slot);
}

/* The same for OWN_SLOT, which is a byte */
static inline struct Actor *own_slot_actor(u8 slot)
{
    if (slot <= 7)
        return WORLD_SLOT_ACTOR(slot);
    return WORK_SLOT_ACTOR(slot);
}

/* The sprite of a slot. For the commands on sprites 16 is the cursor, 17 and 18 are the bros' dodge signs and 19 is the
 * sign with a name. */
static inline struct Sprite *slot_sprite(s32 slot)
{
    if (slot <= 15)
        return slot_actor(slot)->sprite;
    if (slot == 16)
        return gWorld->cursor->sprite;
    if (slot <= 18)
        return gWorld->dodgeSigns[slot - 17]->obj;
    if (slot == 19)
        return gWorld->nameSign;
    return NULL;
}

static inline struct Sprite *own_slot_sprite(u8 slot)
{
    if (slot <= 15)
        return own_slot_actor(slot)->sprite;
    if (slot == 16)
        return gWorld->cursor->sprite;
    if (slot <= 18)
        return gWorld->dodgeSigns[slot - 17]->obj;
    if (slot == 19)
        return gWorld->nameSign;
    return NULL;
}

/* The same as battle_emote_countdown, battle_emote_place and battle_emote_hide (part_cmds.c) */
static inline u8 emote_countdown_inline(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    u8 left;

    if (entry->inUse == 0)
        return 0;
    if (entry->lifetime != 0)
    {
        left = --entry->lifetime;
        if (left == 0)
        {
            struct Emote *emote = &table->entries[idx];

            sprite_hide(emote->sprite);
            emote->inUse = left;
            return 0;
        }
    }
    return 1;
}

static inline void emote_place_inline(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    struct Sprite *sprite = entry->sprite;

    sprite->x = entry->baseX + entry->offsetX;
    sprite->y = entry->baseY + entry->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

static inline void emote_hide_inline(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];

    sprite_hide(entry->sprite);
    entry->inUse = 0;
}

#endif // GUARD_SCRIPT_BATTLE_SLOTS_H
