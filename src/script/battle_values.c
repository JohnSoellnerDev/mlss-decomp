/* What the commands of the battle scripts work with: values and places of the slots, goods, events, starting
 * a part's script. */

#include "global.h"
#include "battle/actor_motion.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/turn.h"
#include "script/battle_script.h"
#include "script/battle_short_cmds.h"
#include "script/battle_slots.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/party.h"

/* ==========================================================================
 * Values of a slot and the chosen move
 * ========================================================================== */

/* Sets how the slot moves next: `value` is its speed (see ARG_FRACTION; 0: its walking speed) or the
 * number of frames. */
void slot_set_speed_or_time(void *unused0, s16 idx, u32 value, u8 isSpeed)
{
    struct Actor *obj = slot_actor(idx);

    if (isSpeed != 0)
    {
        if ((value & ARG_FRACTION) != 0)
            obj->motionSpeed = (value & ARG_FRACTION_MASK) << 4;
        else if (value != 0)
            obj->motionSpeed = PIXELS(value);
        else
            obj->motionSpeed = obj->baseSpeed;

        obj->motionStart = 0;
    }
    else
    {
        slot_set_move_time(idx, value);
    }
}

/* A value of a slot (enum SlotField), or -1 if it has none of that kind. */
s32 slot_get_value(void *unused0, s16 slotIdx, s32 field)
{
    s32 id = gWorld->slots[slotIdx]->id; /* below 0: a bro */
    struct ActorPart *slot = gWorld->slots[slotIdx];

    switch (field)
    {
    case SLOT_FIELD_HP:
        return slot->hp;

    case SLOT_FIELD_POW:
        return id < 0 ? slot->pow : -1;

    case SLOT_FIELD_SPEED:
        return slot->speed;

    case SLOT_FIELD_BP:
        return id < 0 ? slot->bp : -1;

    case SLOT_FIELD_NONE:
        return -1;

    case SLOT_FIELD_DEFENSE:
        return slot->def;

    case SLOT_FIELD_STACHE:
        return slot->stache;

    case SLOT_FIELD_STATUS:
        return slot->status;

    case SLOT_FIELD_WORK_0:
        return slot->body.work.vars[0];

    case SLOT_FIELD_WORK_1:
        return slot->body.work.vars[1];

    case SLOT_FIELD_WORK_2:
        return slot->body.work.vars[2];

    case SLOT_FIELD_TURNS:
        return slot->turnCount;

    case SLOT_FIELD_SIDE:
        return slot->body.mode.side;

    case SLOT_FIELD_ACTIVE:
        if (ACTOR_ACTIVE(&slot->body))
            return 1;
        return 0;

    case SLOT_FIELD_STAYS_UP:
        return slot->battleFlags.staysUp;

    case SLOT_FIELD_HAD_TURN:
        return slot->attackFlags.hadTurn;

    default:
        if (id < 0)
        {
            struct BroStats *bro = gParty->bros - id - 1;

            switch (field)
            {
            case SLOT_FIELD_MAX_HP_BASE:
                return bro->maxHpBase;
            case SLOT_FIELD_POW_BASE:
                return bro->powBase;
            case SLOT_FIELD_SPEED_BASE:
                return bro->speedBase;
            case SLOT_FIELD_MAX_BP_BASE:
                return bro->maxBpBase;

            case SLOT_FIELD_MAX_HP:
                return bro->maxHp;
            case SLOT_FIELD_FULL_POW:
                return bro->pow;
            case SLOT_FIELD_FULL_SPEED:
                return bro->speed;
            case SLOT_FIELD_MAX_BP:
                return bro->maxBp;

            case SLOT_FIELD_LEVEL:
                return bro->level;
            case SLOT_FIELD_EXP:
                return bro->exp;
            case SLOT_FIELD_COINS:
                return gParty->coins;
            case SLOT_FIELD_LEVEL_EXP:
                return gLevelExpTable[~id][bro->level - 1].exp;
            }
        }
        else
        {
            struct PartTemplate *enemy = &gWorkBuf->templates[slotIdx];

            switch (field)
            {
            case SLOT_FIELD_MAX_HP_BASE:
            case SLOT_FIELD_MAX_HP:
                return enemy->hp;
            case SLOT_FIELD_SPEED_BASE:
            case SLOT_FIELD_FULL_SPEED:
                return enemy->speed;

            case SLOT_FIELD_LEVEL:
                return enemy->level;
            case SLOT_FIELD_EXP:
                return enemy->exp;
            case SLOT_FIELD_COINS:
                return enemy->coins;
            }
        }
        break;
    }

    return -1;
}

/* What the player has chosen in the ring of command blocks, as one number: 0 on a command, 4 on a solo move,
 * 7 on a Bros. Attack, 0x19 on an item (each plus its place in the list), 0x10 "back", 0x11 plus the slot of
 * the target. -1: nothing. */
u32 battle_chosen_entry(struct BattleScript *script)
{
    struct Actor *entry;

    if (gWorld->commandRing == NULL)
        return -1;

    entry = gWorld->commandBlocks[gWorld->commandRing->index];
    if (entry == NULL)
        return -1;

    if (gWorld->active->body.target != NULL)
    {
        if (gWorld->stateTask.fn != turn_choose_target)
            return -1;
        return gWorld->active->body.target->part->slot + 17;
    }

    if (entry->work.icon.kind == COMMAND_BACK)
        return 16;
    if ((gWorld->soloCursor & CURSOR_AWAY) == 0)
        return gWorld->soloCursor + 4;
    if ((gWorld->brosCursor & CURSOR_AWAY) == 0)
        return gWorld->brosCursor + 7;
    if ((gWorld->itemCursor & CURSOR_AWAY) == 0)
        return gWorld->itemCursor + 25;
    if ((gWorld->commandCursor & CURSOR_AWAY) == 0)
        return gWorld->commandCursor;
    return -1;
}

/* The same for how the chosen Bros. Attack is done: its level instead of its number. */
u32 battle_chosen_bros_level(struct BattleScript *script)
{
    struct Actor *entry;

    if (gWorld->commandRing == NULL)
        return -1;

    entry = gWorld->commandBlocks[gWorld->commandRing->index];
    if (entry == NULL)
        return -1;

    if (gWorld->active->body.target != NULL)
    {
        if (gWorld->stateTask.fn != turn_choose_target)
            return -1;
        return gWorld->active->body.target->part->slot + 17;
    }

    if (entry->work.icon.kind == COMMAND_BACK)
        return 16;
    if ((gWorld->brosCursor & CURSOR_AWAY) == 0)
        return gWorld->turnFlags.brosLevel;
    return -1;
}

/* ==========================================================================
 * Goods and beaten enemies
 * ========================================================================== */

/* Changes how many of thing `id` (enum Goods << 7 | its number) the party has. Returns whether that
 * worked. */
u32 battle_change_goods(u16 id, u16 amount)
{
    u8 *addr;
    s16 count;
    s16 delta;
    s8 changed = false;

    switch (GOODS_KIND(id))
    {
    case GOODS_BADGE:
        addr = &gParty->badgeCount[GOODS_NUMBER(id)];
        break;
    case GOODS_PANTS:
        addr = &gParty->pantsCount[GOODS_NUMBER(id)];
        break;
    case GOODS_BEAN:
        addr = &gParty->beans[GOODS_NUMBER(id)];
        break;
    case GOODS_ACCESSORY:
        addr = &gParty->accessoryCount[GOODS_NUMBER(id)];
        break;
    case GOODS_ITEM:
        return battle_change_item_count(id, amount);
    case GOODS_KEY_ITEM:
        return changed; /* the battle leaves them alone */
    }

    count = (*addr == ITEM_NEVER_HAD) ? 0 : *addr;
    delta = amount;
    if (delta > 0)
    {
        count += delta;
        party_give(GOODS_KIND(id), GOODS_NUMBER(id), amount);
        return *addr == count;
    }

    count += delta;
    if (count >= 0)
    {
        *addr = count;
        return true;
    }

    *addr = 0;
    return false;
}

/* GEAR_EFFECT_MUSHROOM_LUCK: the stache of a bro who wears it is his own value
   plus 0.2, 0.2, 0.3 and 0.4 for each of the four kinds of Mushrooms carried, at most 999. */
static inline void bro_recalc(struct ActorPart *bro)
{
    if (bro != 0 && bro->gearEffect[WORN_PANTS] == GEAR_EFFECT_MUSHROOM_LUCK)
    {
        s32 first =
            (gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD) ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2) : 0;
        s32 sum = first;
        struct BroStats *member;
        u32 stat;

        if (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD)
            sum += (u16)(gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2));
        if (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD)
            sum += (u16)(gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.3));

        member = gParty->bros + ~bro->id;
        stat = member->stache + ((gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD)
                                     ? sum + gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.4)
                                     : sum) /
                                    256;
        bro->stache = stat;

        if ((s16)stat > STAT_MAX)
            bro->stache = STAT_MAX;
    }
}

static inline void bro_recalc_both(void)
{
    bro_recalc(gWorld->heroes[0]);
    bro_recalc(gWorld->heroes[1]);
}

/* Changes how many of item `index` the party has, at most 99, and keeps the list of items in the battle menu
 * sorted. Returns 0 if there is none to take away. */
u32 battle_change_item_count(u8 index, s16 amount)
{
    u8 *entry = gWorld->items;
    u8 *counters = gParty->items;
    s16 left = gWorld->itemCount;
    u8 *counter;

    for (; left != 0; left--, entry++)
    {
        if (*entry == index)
        {
            break;
        }
    }

    if (amount > 0)
    {
        counter = counters + index;

        if (left == 0)
        {
            left = gWorld->itemCount;
            entry = gWorld->items + left;
            for (; left != 0; left--, entry--)
            {
                if (*entry < index)
                {
                    break;
                }

                entry[1] = *entry;
            }

            if (left != 0)
            {
                entry[1] = index;
            }
            else
            {
                *entry = index;
            }

            *counter = 0;
            gWorld->itemCount++;
        }

        if (*counter + amount > MAX_ITEMS)
        {
            amount = MAX_ITEMS - *counter;
        }

        party_give(GOODS_ITEM, index, amount);
        if (gItemTable[index].icon == 0)
        {
            bro_recalc_both();
        }

        return 1;
    }

    if (left != 0)
    {
        if (counters[index] + amount > 0)
        {
            counters[index] += amount;
        }
        else
        {
            do
            {
                *entry = entry[1];
                left--;
                entry++;
            } while (left != 0);

            counters[index] = 0;
            gWorld->itemCount--;
        }

        if (gItemTable[index].icon == 0)
        {
            bro_recalc_both();
        }

        return 1;
    }

    return 0;
}

/* Adds the experience and coins of a beaten enemy to what the battle gives and counts its kind. */
void battle_count_beaten(struct ActorPart *slot)
{
    s32 i;

    if (slot->template == NULL)
        return;

    gWorld->expGain += slot->template->exp;
    gWorld->coinGain += slot->template->coins;

    for (i = 0; i < gWorld->beatenKinds; i++)
    {
        if (slot->id == gWorkBuf->beatenIds[i])
        {
            if (gWorkBuf->beatenCounts[i] < 255)
                gWorkBuf->beatenCounts[i]++;
            return;
        }
    }

    /* not listed yet: i is the first free entry */
    if (gWorld->beatenKinds < 4)
    {
        gWorkBuf->beatenIds[i] = slot->id;
        gWorkBuf->beatenCounts[i] = 1;
        gWorld->beatenKinds++;
    }
}

/* ==========================================================================
 * Events and dodging
 * ========================================================================== */

/* Raises events for one frame. If a script has asked for one of them (cmd_battle_event) the battle pauses
 * for it. */
void battle_raise_events_and_pause(u32 bits)
{
    struct BattleScriptState *state = gWorld->cur->state;

    state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= bits;
    state->flagsToClear |= bits;

    if ((gWorld->pendingFlags & bits) != 0)
    {
        gWorld->pendingFlags ^= bits;
        gWorld->paused = 1;
    }
}

void battle_clear_events(u32 bits)
{
    gWorld->cur->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~bits;
}

/* Sets events until they are cleared. */
void battle_set_events(u32 bits)
{
    gWorld->cur->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= bits;
}

/* Raises events for one frame. */
void battle_raise_events(u32 bits)
{
    struct BattleScriptState *state = gWorld->cur->state;

    state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= bits;
    state->flagsToClear |= bits;
}

/* Whether the bros can dodge; shows or hides the signs with their buttons. */
void battle_allow_dodge(u8 active)
{
    if (active != 0)
        dodge_signs_update();
    else
        dodge_signs_release();

    gWorld->turnFlags.canDodge = active;
}

/* ==========================================================================
 * Motions
 * ========================================================================== */

/* The actor of the slot sets off for its target. With moveHome its home place becomes the target too. */
void slot_start_motion(s16 index, u8 moveHome)
{
    struct Actor *obj = slot_actor(index);

    start_motion(obj);
    actor_start_motion_task(obj);
    if (obj->part != NULL && moveHome != 0)
    {
        struct ActorPart *part = obj->part;

        part->homeX = obj->targetX;
        part->homeY = obj->targetY;
        part->homeZ = obj->targetZ;
    }
}

/* The next motion of the slot takes `time` frames. */
void slot_set_move_time(s16 index, u32 time)
{
    struct Actor *obj = slot_actor(index);

    obj->motionStart = time;
    obj->motionSpeed = 0;
}

/* Where the next motion of the slot goes, in pixels; absolute: not relative to its base. */
void slot_set_target(s16 idx, s32 x, s32 y, s32 z, u8 absolute)
{
    struct Actor *obj = slot_actor(idx);

    obj->targetX = PIXELS(x);
    obj->targetY = PIXELS(y);
    obj->targetZ = PIXELS(z);
    obj->flags.absTarget = absolute;
}

/* ==========================================================================
 * Scripts of a part
 * ========================================================================== */

/* Runs the part's turn script; what its thread was doing goes on afterwards. */
void part_interrupt_script(struct ActorPart *obj)
{
    battle_script_interrupt_part(gWorld->cur, obj->slot, obj->turnScript);
    gWorld->turnFlags.scriptBusy = 1;
}

/* The same as battle_script_start_part */
static inline void script_start_part(struct BattleScript *script, u8 slot, u32 pc)
{
    u32 args[2];

    args[0] = 1;
    args[1] = pc;
    PART_THREAD(script, slot)->flags = 0;
    cmd_battle_start_thread(script, &script->state->main, args, slot);
}

/* Runs the part's turn script, whatever its thread was doing. */
void part_start_script(struct ActorPart *obj)
{
    script_start_part(gWorld->cur, obj->slot, obj->turnScript);
    gWorld->turnFlags.scriptBusy = 1;
}

/* ==========================================================================
 * Finding a slot by its HP
 * ========================================================================== */

/* The enemy that has lost the most HP, more than `threshold`, or -1. */
u32 slot_find_most_hurt(void *unused0, s32 threshold)
{
    s32 widest = threshold;
    u32 widestIdx = -1;
    s16 i;

    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.mode.side == SIDE_ENEMY)
        {
            s32 span = slot->maxHp - slot->hp;

            if (span > widest)
            {
                widest = span;
                widestIdx = i;
            }
        }
    }

    return widestIdx;
}

/* The enemy with the least HP, less than `threshold`, or -1. */
u32 slot_find_lowest_hp(void *unused0, s32 threshold)
{
    s32 bestHp = threshold;
    u32 bestSlot = -1;
    s16 i;

    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.mode.side == SIDE_ENEMY)
        {
            if (slot->hp < bestHp)
            {
                bestHp = slot->hp;
                bestSlot = i;
            }
        }
    }

    return bestSlot;
}

/* The enemy with the most HP, more than `threshold`, or -1. */
u32 slot_find_highest_hp(void *unused0, s32 threshold)
{
    s32 bestHp = threshold;
    u32 bestSlot = -1;
    s16 i;

    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.mode.side == SIDE_ENEMY)
        {
            if (slot->hp > bestHp)
            {
                bestHp = slot->hp;
                bestSlot = i;
            }
        }
    }

    return bestSlot;
}

/* ==========================================================================
 * Positions
 * ========================================================================== */

/* Where the slot is, in pixels. */
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ)
{
    struct Actor *obj = slot_actor(idx);

    *outX = TO_PIXELS(obj->posX);
    *outY = TO_PIXELS(obj->posY);
    *outZ = TO_PIXELS(obj->posZ);
}

/* Puts a slot at an offset from its base, in pixels. */
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    struct Actor *actor = slot_actor(idx);
    struct ActorPart *part = actor->part;

    part->homeX = actor->posX = PIXELS(x) + actor->baseX;
    part->homeY = actor->posY = PIXELS(y) + actor->baseY;
    part->homeZ = actor->posZ = PIXELS(z) + actor->baseZ;
}

/* Puts a slot at a place, in pixels. */
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    struct Actor *actor = slot_actor(idx);
    struct ActorPart *part = actor->part;

    part->homeX = actor->posX = PIXELS(x);
    part->homeY = actor->posY = PIXELS(y);
    part->homeZ = actor->posZ = PIXELS(z);
}

void slot_set_flip(void *unused0, s16 idx, s8 flag)
{
    struct Actor *obj = slot_actor(idx);
    struct Sprite *sprite;

    sprite = obj->sprite;
    if (idx <= 7)
        gWorld->slots[idx]->attackFlags.flip = flag;
    if (sprite != NULL)
        sprite_set_flip_x(sprite, flag);
}

/* Sets how high above the slot its emotes and damage numbers are. */
void slot_set_ofs_z(void *unused0, s16 idx, s8 bias)
{
    struct Actor *obj = slot_actor(idx);

    obj->ofsZ = bias;
}

/* Where the base of the slot is on the screen. Outputs can be NULL. */
void slot_screen_pos(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 x;
    s32 y;
    s32 z;
    struct Actor *slot = slot_actor(idx);

    if (outX == NULL)
        outX = &x;
    if (outY == NULL)
        outY = &y;
    if (outZ == NULL)
        outZ = &z;

    *outX = TO_PIXELS(slot->baseX);
    *outY = TO_PIXELS(slot->baseY);
    *outZ = TO_PIXELS(slot->baseZ);
    battle_map_world_to_screen(gWorld->battleMap, outX, outY, outZ, 0);
}
