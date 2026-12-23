/* What the battle scripts read and change: the values, places and motion of the slots, the party's things,
 * the events of * the battle and its display. The first half is called by the battle too, the second half
 * are script commands. */

#include "global.h"
#include "struct/battle_work.h"
#include "struct/sprite.h"
#include "struct/palette_fader.h"
#include "struct/slot_entry.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/task.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/world.h"
#include "struct/sys.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "battle/turn_states.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "script/part_cmds.h"
#include "script/party_rewards.h"
#include "script/scene_task.h"
#include "script/slot_values.h"
#include "script/battle_slots.h"
#include "effect/particle_points.h"
#include "actor/actor_candidates.h"
#include "menu/result_screen.h"
#include "text/text_window.h"
#include "struct/items.h"
#include "globals.h"
#include "script/slot_cmds.h"
#include "gfx/sprite_objects.h"
#include "menu/menu_objects.h"

/* Arguments of the commands that fade the palettes of the battle */
struct BattleFadeCmd
{
    u32 mode; /* 0, 1: from and to black, 2, 3: from and to white */
    u32 frames;
    u16 bgRows;
    u8 fillerA[2];
    u16 objRows;
};

struct SlotShowFrameCmd
{
    s32 slot;
    s16 frame;
    u8 filler6[2];
    s8 flip;
};

/* cmd_set_var_slot_by_hp and cmd_set_var_slot_value store what they find in variable `var` */
struct SlotByHpCmd
{
    s16 var;
    u8 filler2[2];
    s32 kind; /* 0: the most HP, 1: the least, 2: the most HP lost */
    s32 limit; /* only those above it, with kind 1 below it */
};

struct SlotValueCmd
{
    s16 var;
    u8 filler2[2];
    s16 slot;
    u8 filler6[2];
    s32 field; /* enum SlotField */
};

#define FADE_KIND(cmd) (((cmd)->mode & 1) != 0 ? PALETTE_FADE_OUT : 0)
#define FADE_COLOUR(cmd) ((s32)(cmd)->mode > 1 ? 0x7FFF : 0)

/* Sets how the slot moves next: by mode 0 it takes `value` frames, otherwise value is its speed (see
 * ARG_FRACTION; 0: its * walking speed). */
void slot_set_speed_or_time(void *unused0, s16 idx, u32 value, u8 mode)
{
    struct Actor *obj = slot_actor(idx);
    if (mode != 0)
    {
        if ((value & 0x40) != 0)
            obj->motionSpeed = (value & 0xF) << 4;
        else if (value != 0)
            obj->motionSpeed = value << 8;
        else
            obj->motionSpeed = obj->baseSpeed;
        obj->motionStart = 0;
    }
    else
        slot_set_move_time(idx, value);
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
        return slot->body.mode.bits.side;
    case SLOT_FIELD_ACTIVE:
        if (ACTOR_ACTIVE(&slot->body))
            return 1;
        return 0;
    case SLOT_FIELD_STAYS_UP:
        return slot->battleFlags.bits.staysUp;
    case SLOT_FIELD_HAD_TURN:
        return slot->attackFlags.bits.hadTurn;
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
                return (u16)enemy->speed;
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
 * 7 on a Bros. * Attack, 0x19 on an item (each plus its place in the list), 0x10 "back", 0x11 plus the slot
 * of the target. -1: nothing. */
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
        return gWorld->active->body.target->part->slot + 0x11;
    }
    if (entry->work.icon.kind == COMMAND_BACK)
        return 0x10;
    if ((gWorld->soloCursor & CURSOR_AWAY) == 0)
        return gWorld->soloCursor + 4;
    if ((gWorld->brosCursor & CURSOR_AWAY) == 0)
        return gWorld->brosCursor + 7;
    if ((gWorld->itemCursor & CURSOR_AWAY) == 0)
        return gWorld->itemCursor + 0x19;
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
        return gWorld->active->body.target->part->slot + 0x11;
    }
    if (entry->work.icon.kind == COMMAND_BACK)
        return 0x10;
    if ((gWorld->brosCursor & CURSOR_AWAY) == 0)
        return gWorld->turnFlags.bits.brosLevel;
    return -1;
}

/* Changes how many of thing `id` (enum Goods << 7 | its number) the party has. Returns whether that
 * worked. */
u32 battle_change_goods(u16 id, u16 amount)
{
    u8 *addr;
    s16 count;
    s16 delta;
    u32 result;
    s32 diff;

    switch (id >> 7)
    {
    case GOODS_BADGE:
        addr = &gParty->badgeCount[id & 0x7F];
        break;
    case GOODS_PANTS:
        addr = &gParty->pantsCount[id & 0x7F];
        break;
    case GOODS_BEAN:
        addr = &gParty->beans[id & 0x7F];
        break;
    case GOODS_ACCESSORY:
        addr = &gParty->accessoryCount[id & 0x7F];
        break;
    case GOODS_ITEM:
        result = battle_change_item_count(id, amount);
        goto done;
    case GOODS_KEY_ITEM:
        return 0;
    }
    count = (*addr == 0xFF) ? 0 : *addr;
    delta = amount;
    if (delta > 0)
    {
        count += delta;
        party_give(id >> 7, id & 0x7F, amount);
        return *addr == count;
    }
    diff = (count + delta) << 16;
    count = diff >> 16;
    if (diff < 0)
    {
        *addr = 0;
        result = 0;
    done:
        return result;
    }
    *addr = count;
    return 1;
}

/* GEAR_EFFECT_MUSHROOM_LUCK: the stache of a bro who wears it is his own value
   plus 0x33, 0x33, 0x4C or 0x66 / 0x100 for each of the first four items carried (0xFF: never had one),
   at most 999. */
static inline void bro_recalc(struct ActorPart *bro)
{
    if (bro != 0 && bro->gearEffect[1] == GEAR_EFFECT_MUSHROOM_LUCK)
    {
        s32 first = (gParty->items[0] != 0xFF) ? gParty->items[0] * 0x33 : 0;
        s32 sum = first;
        struct BroStats *member;
        u32 stat;

        if (gParty->items[1] != 0xFF)
            sum += (u16)(gParty->items[1] * 0x33);
        if (gParty->items[2] != 0xFF)
            sum += (u16)(gParty->items[2] * 0x4C);
        member = gParty->bros + ~bro->id;
        stat = member->stache + ((gParty->items[3] != 0xFF) ? sum + gParty->items[3] * 0x66 : sum) / 0x100;
        bro->stache = stat;
        if ((s16)stat > 999)
            bro->stache = 999;
    }
}

static inline void bro_recalc_both(void)
{
    bro_recalc(gWorld->heroes[0]);
    bro_recalc(gWorld->heroes[1]);
}

/* Changes how many of item `index` the party has, at most 99, and keeps the list of items in the battle menu
 * sorted. * Returns 0 if there is none to take away. */
u32 battle_change_item_count(u8 index, s16 amount)
{
    u8 *entry = gWorld->items;
    u8 *counters = gParty->items;
    s16 left = gWorld->itemCount;
    u8 *counter;
    for (; left != 0; left--, entry++)
    {
        if ((*entry) == index)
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
                if ((*entry) < index)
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
        if (((*counter) + amount) > 99)
        {
            amount = 99 - *counter;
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
        if ((counters[index] + amount) > 0)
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
            if (gWorkBuf->beatenCounts[i] < 0xFF)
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
    gWorld->turnFlags.bits.canDodge = active;
}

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
void slot_set_target(s32 idxArg, s32 x, s32 y, s32 z, u8 absolute)
{
    s16 idx = idxArg;
    struct Actor *obj = slot_actor(idx);
    obj->targetX = x << 8;
    obj->targetY = y << 8;
    obj->targetZ = z << 8;
    obj->flags.bits.absTarget = absolute;
}

/* Runs the part's turn script; what its thread was doing goes on afterwards. */
void part_interrupt_script(struct ActorPart *obj)
{
    battle_script_interrupt_part(gWorld->cur, obj->slot, obj->turnScript);
    gWorld->turnFlags.bits.scriptBusy = 1;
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
    gWorld->turnFlags.bits.scriptBusy = 1;
}

/* The enemy that has lost the most HP, more than `threshold`, or -1. */
u32 slot_find_most_hurt(void *unused0, s32 threshold)
{
    s32 widest = threshold;
    u32 widestIdx = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != NULL && slot->body.mode.bits.side == SIDE_ENEMY)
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
    s32 bestKey = threshold;
    u32 bestIdx = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != NULL && slot->body.mode.bits.side == SIDE_ENEMY)
        {
            s32 key = slot->hp;
            if (key < bestKey)
            {
                bestKey = key;
                bestIdx = i;
            }
        }
    }
    return bestIdx;
}

/* The enemy with the most HP, more than `threshold`, or -1. */
u32 slot_find_highest_hp(void *unused0, s32 threshold)
{
    s32 bestKey = threshold;
    u32 bestIndex = 0xFFFFFFFF;
    s16 i;
    for (i = 0; i <= 5; i++)
    {
        struct ActorPart *slot = gWorld->slots[i];
        if (slot != NULL && slot->body.mode.bits.side == SIDE_ENEMY)
        {
            s32 key = slot->hp;
            if (key > bestKey)
            {
                bestKey = key;
                bestIndex = i;
            }
        }
    }
    return bestIndex;
}

/* Where the slot is, in pixels. */
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ)
{
    struct Actor *obj = slot_actor(idx);
    *outX = obj->posX / 0x100;
    *outY = obj->posY / 0x100;
    *outZ = obj->posZ / 0x100;
}

/* Puts a slot at an offset from its base, in pixels. */
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    struct Actor *actor = slot_actor(idx);
    struct ActorPart *part = actor->part;

    part->homeX = actor->posX = (x << 8) + actor->baseX;
    part->homeY = actor->posY = (y << 8) + actor->baseY;
    part->homeZ = actor->posZ = (z << 8) + actor->baseZ;
}

/* Puts a slot at a place, in pixels. */
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z)
{
    struct Actor *actor = slot_actor(idx);
    struct ActorPart *part = actor->part;

    part->homeX = actor->posX = x << 8;
    part->homeY = actor->posY = y << 8;
    part->homeZ = actor->posZ = z << 8;
}

void slot_set_flip(void *unused0, s16 idx, s8 flag)
{
    struct Actor *obj = slot_actor(idx);
    struct Sprite *sprite;
    sprite = obj->sprite;
    if (idx <= 7)
        gWorld->slots[idx]->attackFlags.bits.flip = flag;
    if (sprite != NULL)
        sprite->oam.flip.x = flag;
}

/* Sets how high above the slot its emotes and damage numbers are. */
void slot_set_ofs_z(void *unused0, s16 idx, s32 biasArg)
{
    u8 bias = biasArg;
    struct Actor *obj = slot_actor(idx);
    obj->ofsZ = bias;
}

/* Where the base of the slot is on the screen. Outputs can be NULL. */
void slot_screen_pos(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 tmp[3];
    struct Actor *slot;
    slot = slot_actor(idx);
    if (outX == NULL)
        outX = &tmp[0];
    if (outY == NULL)
        outY = &tmp[1];
    if (outZ == NULL)
        outZ = &tmp[2];
    *outX = slot->baseX / 0x100;
    *outY = slot->baseY / 0x100;
    *outZ = slot->baseZ / 0x100;
    battle_map_world_to_screen(gWorld->battleMap, outX, outY, outZ, 0);
}

/* Waits while an emote is shown at slot *key (0x3F: any). */
u32 cmd_battle_wait_emote(struct BattleScript *script, struct ScriptThread *thread, u32 *key)
{
    s16 i = 0;
    struct Emote *entry = script->emotes->entries;

    for (; i < EMOTE_COUNT; i++, entry++)
    {
        if (entry->inUse != 0 && (entry->entity == *key || *key == 0x3F))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }
    return 1;
}

/* Hides the emote at slot *key. */
u32 cmd_battle_hide_emote(struct BattleScript *script, void *unused1, u32 *key)
{
    s16 i = 0;
    struct Emote *entry = script->emotes->entries;

    for (; i < EMOTE_COUNT; i++, entry++)
    {
        if (entry->inUse != 0 && entry->entity == *key)
        {
            emote_hide_inline(script->emotes, i);
            break;
        }
    }
    return 1;
}

/* A fade goes on in (0) or out (1), or is held (2). */
u32 cmd_battle_control_fade(void *unused0, void *unused1, u32 *cmd)
{
    switch ((s32)cmd[0])
    {
    case 0:
        battle_fade_resume(0, -1);
        break;
    case 1:
        battle_fade_resume(1, -1);
        break;
    case 2:
        battle_fade_hold();
        break;
    }
    return 1;
}

/* Waits for the fades, the battle menu and the window hook. */
u32 cmd_battle_wait_fade(void *unused0, struct ScriptThread *thread)
{
    if ((u8)palette_fade_state(gWorld->fader) != 0 || battle_fade_running() != 0 ||
        gWorld->turnFlags.bits.menuOpen || gWorld->objHook != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

u32 cmd_battle_fade_palettes(void *unused0, void *unused1, struct BattleFadeCmd *cmd)
{
    battle_fade_start(FADE_KIND(cmd), FADE_COLOUR(cmd), cmd->frames, cmd->bgRows, cmd->objRows);
    return 1;
}

u32 cmd_battle_fade_background(void *unused0, void *unused1, struct BattleFadeCmd *cmd)
{
    battle_fade_start_background(FADE_KIND(cmd), FADE_COLOUR(cmd), cmd->frames);
    return 1;
}

/* Waits until the screen has stopped shaking. */
u32 cmd_battle_wait_shake(struct BattleScript *script, struct ScriptThread *thread)
{
    if (script->state->shakeCtrl.bits.stop || script->state->shakeCtrl.bits.swings)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* The screen stops shaking after this swing. */
u32 cmd_battle_stop_shake(struct BattleScript *script, void *unused)
{
    script->state->shakeCtrl.bits.stop = 1;
    return 1;
}

/* Shows effect args[1] at slot args[0] plus the offset args[2..4]. */
u32 cmd_slot_spawn_effect(void *unused0, void *unused1, s32 *args)
{
    s32 index = args[0];
    struct Actor *obj;
    u32 effectId;
    s32 x;
    s32 y;
    s32 z;
    obj = slot_actor(index);
    effectId = args[1];
    x = obj->baseX / 0x100 + args[2];
    y = obj->baseY / 0x100 + args[3];
    z = obj->baseZ / 0x100 + args[4];
    effect_spawn_at(effectId, x, y, z, obj);
    return 1;
}

/* Counts the enemy of slot args[0] as beaten and puts the battle's first enemy of that slot there again. */
u32 cmd_slot_replace_beaten(void *script, void *rec, s32 *args)
{
    struct ActorPart *slot = gWorld->slots[args[0]];
    const struct MotionEntry *place;

    battle_count_beaten(slot);
    place = &gBattleLayouts[gWorld->pickedBattle->layout][args[0]];
    place_part_in_slot(args[0], gWorld->pickedBattle->enemies[args[0]].id, place->x, place->y, place->z,
                       place->flag, 0);
    load_slot_effects(args[0]);
    sprite_show(slot->body.sprite);
    return 1;
}

u32 cmd_noop(void *unused0, void *unused1, u32 *args)
{
    return 1;
}

/* Waits until the graphics are unpacked. */
u32 cmd_wait_unpacking(void *unused0, struct ScriptThread *thread)
{
    if ((u8)is_unpacking())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* args[1] = 0: sets whom bro args[0] - 6 attacked last. */
u32 cmd_set_last_target(void *unused0, void *unused1, u32 *block)
{
    u16 idx = *block++ - 6;
    if (*block++ == 0)
        gWorld->lastTarget[idx] = *block;
    return 1;
}

/* args[0] = 0: battle args[1] follows this one, after a fade to black. */
u32 cmd_set_next_battle(void *unused0, void *unused1, u32 *block)
{
    u32 flag = *block++;
    if (flag == 0)
    {
        gWorld->params->nextBattle = *block;
        gWorld->params->fadeColour = flag;
    }
    return 1;
}

/* args[0] = 0: counts the enemy of slot args[1] as beaten; 1: waits until no other part runs at level
 * args[1] or below. */
u32 cmd_count_beaten_or_wait(void *unused0, struct BattleThread *thread, u32 *args)
{
    u32 subcmd = *args++;
    switch (subcmd)
    {
    case 0:
        battle_count_beaten(*(gWorld->slots + *args));
        break;
    case 1:
        thread->level = *args;
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_LEVEL;
        return 0;
    }
    return 1;
}

/* args[0] = 0: chooses level args[2] (1-3) of Bros. Attack args[1] - 7. */
u32 cmd_set_bros_level(void *unused0, void *unused1, u32 *args)
{
    if (*args++ == 0)
    {
        u32 shift = (*args++ - 7) << 1;

        gWorld->brosLevels = (gWorld->brosLevels & ~(3 << shift)) | ((*args - 1) << shift);
        gWorld->turnFlags.bits.brosLevel = *args - 1;
    }
    return 1;
}

u32 cmd_slot_move_tiles(void *unused0, void *unused1, u32 *args)
{
    sprite_move_tiles(gWorld->slots[args[0]]->body.sprite, args[1]);
    return 1;
}

/* Slot args[0] gets the home place of slot args[1]. */
u8 cmd_slot_copy_home(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *dst = gWorld->slots[*args++];
    struct ActorPart *src = gWorld->slots[*args++];
    dst->homeX = src->homeX;
    dst->homeY = src->homeY;
    dst->homeZ = src->homeZ;
    return *args;
}

/* Sets the home place of slot block[1] to block[2..4] (block[0] = 0) or moves it by that (1). */
u32 cmd_slot_set_home(void *unused0, void *unused1, u32 *block)
{
    struct ActorPart *slot = gWorld->slots[block[1]];
    u32 mode = *block++;
    switch (mode)
    {
    case 0:
        slot->homeX = block[1] << 8;
        slot->homeY = block[2] << 8;
        slot->homeZ = block[3] << 8;
        break;
    case 1:
        slot->homeX += block[1] << 8;
        slot->homeY += block[3] << 8;
        slot->homeZ += block[2] << 8;
        break;
    }
    return 1;
}

/* Frees an extra slot (8-15) whose object is out. */
u32 cmd_free_extra_slot(void *unused0, void *unused1, s32 *p)
{
    s32 slot = *p;
    if (slot > 7)
    {
        struct Actor *obj = WORK_SLOT_ACTOR(slot);

        if (obj->mode.bits.side == SIDE_OUT)
            actor_release(obj);
    }
    return 1;
}

/* Makes the object of extra slot args[0] with sprite height args[1]. */
u32 cmd_init_extra_slot(void *unused0, void *unused1, u32 *args)
{
    fixed_actor_init(args[0], args[1]);
    return 1;
}

/* args[0] = 0: slot args[1] can't be a target; 1: it can. */
u32 cmd_slot_set_targetable(void *obj, void *unused, u32 *args)
{
    gWorld->slots[args[1]]->attackFlags.bits.untargetable = args[0] == 0;
    return 1;
}

/* What the hits of slot p[0] do besides damage: status p[1] with argument p[2] and extra value p[3]. */
u32 cmd_slot_set_hit_status(struct BattleScript *obj, void *unused, u32 *p)
{
    struct ActorPart *part = gWorld->slots[*p++];

    part->body.hitStatus = *p++;
    part->body.statusArg.bits.value = *p++;
    part->body.statusExtra = *p;
    part->body.statusArg.bits.keep = 1;
    return 1;
}

/* The same for the own slot. */
u32 cmd_own_set_hit_status(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    struct ActorPart *part = gWorld->slots[thread->slot];

    part->body.hitStatus = *args++;
    part->body.statusArg.bits.value = *args++;
    part->body.statusExtra = *args;
    part->body.statusArg.bits.keep = 1;
    return 1;
}

/* The enemy of slot args[0] (below 0: the one whose turn it is) goes home if it is doing an attack. */
u32 cmd_slot_go_home(void *obj, void *unused, s32 *args)
{
    if (gWorld->active != NULL)
    {
        s32 slot = args[0];
        struct ActorPart *part;

        if (slot < 0)
            part = gWorld->active;
        else
            part = gWorld->slots[slot];
        if (part->body.state != NULL)
            enemy_go_home(&part->body);
    }
    return 1;
}

/* args[0] = 0: if an object of the own actor is attacking, waits for the end of the attack; 1: waits until
 * the own actor * does no attack. */
u32 cmd_own_wait_attack(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    switch (args[0])
    {
    case 0:
    {
        struct Actor *obj;

        for (obj = &gWorld->slots[thread->slot]->body; obj != NULL; obj = obj->next)
        {
            if (obj->state != NULL)
                break;
        }
        if (obj == NULL)
            return 1;
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_ATTACK;
        break;
    }
    case 1:
        if (gWorld->slots[thread->slot]->body.state != NULL)
        {
            thread->thread.pc = thread->thread.cmdStart;
            break;
        }
        return 1;
    }
    return 0;
}

/* The keys in args[0] do nothing for the bros. */
u32 cmd_block_battle_keys(void *obj, void *unused, u32 *args)
{
    gWorld->blockedKeys = args[0];
    gWorld->hitFlags.bits.blocksKeys = 1;
    return 1;
}

/* The keys in *args do nothing at all. */
u32 cmd_allow_battle_keys(void *obj, void *unused, u32 *args)
{
    gSys.keyMask = ~*args & 0x3FF;
    return 1;
}

u32 cmd_swap_slots(void *obj, void *unused, u32 *args)
{
    struct ActorPart *part = gWorld->slots[args[0]];

    gWorld->slots[args[0]] = gWorld->slots[args[1]];
    gWorld->slots[args[1]] = part;
    gWorld->slots[args[0]]->slot = args[0];
    gWorld->slots[args[1]]->slot = args[1];
    return 1;
}

/* Shows or hides (args[1]): 0 the HP panels, 1 the dodge signs, with whether the bros can dodge, 2 only the
 * signs, * 3 the hint window; 4: whether a choice can't be cancelled. */
u32 cmd_battle_display(void *obj, void *unused, u32 *args)
{
    switch (*args++)
    {
    case 0:
        if (args[0] != 0)
        {
            hp_panels_create();
        }
        else
        {
            hp_panels_close();
        }
        break;
    case 1:
        battle_allow_dodge(args[0]);
        break;
    case 2:
        gWorld->displayFlags.bits.hideSigns = args[0] == 0;
        if (args[0] != 0)
        {
            dodge_signs_update();
        }
        else
        {
            dodge_signs_release();
        }
        break;
    case 3:
        if (args[0] != 0)
        {
            hint_window_open();
        }
        else
        {
            hint_window_close();
        }
        break;
    case 4:
        gWorld->turnFlags.bits.noCancel = args[0];
        break;
    }
    return 1;
}

/* Ends the battle: bit 0 won, else bit 1 fled, else lost. */
u32 cmd_end_battle(void *obj, void *unused, u32 *args)
{
    struct BattleParams *params = gWorld->params;
    u32 op = *args;
    u32 result;

    if ((((u8)op ^ 1) & 1) != 0)
    {
        u32 bit = op & 2;

        result = BATTLE_LOST;
        if (bit != 0)
        {
            result = BATTLE_FLED;
        }
    }
    else
    {
        result = BATTLE_WON;
    }
    params->result = result;
    gWorld->stateTask.fn = battle_end_load_bros;
    return 1;
}

/* cmd_change_goods, but items go through the battle's own list. cmd[2] is the thing, cmd[3] takes away,
 * cmd[4] how many. */
u8 cmd_battle_change_goods(struct BattleScript *obj, struct ScriptThread *thread, u32 *cmd, u32 *vars)
{
    if (cmd[1] == 0 && (s32)cmd[2] >> 7 == GOODS_ITEM)
    {
        cmd[2] &= 0x7F;
        if (cmd[3] != 0)
        {
            cmd[4] = -cmd[4];
        }
        battle_change_item_count(cmd[2], cmd[4]);
        return 1;
    }
    return cmd_change_goods(obj->ctx, thread, cmd, vars);
}

u32 cmd_set_var_slot_by_hp(struct BattleScript *obj, struct BattleThread *thread, struct SlotByHpCmd *cmd,
                           u32 *vars)
{
    u32 value;

    switch (cmd->kind)
    {
    case 0:
        value = slot_find_highest_hp(obj, cmd->limit);
        break;
    case 1:
        value = slot_find_lowest_hp(obj, cmd->limit);
        break;
    case 2:
        value = slot_find_most_hurt(obj, cmd->limit);
        break;
    }
    set_var(vars, thread->thread.vars, &obj->state->localFlags, &thread->localFlags, cmd->var, value);
    return 1;
}

u32 cmd_set_var_slot_value(struct BattleScript *obj, struct BattleThread *thread, struct SlotValueCmd *cmd,
                           u32 *vars)
{
    u32 value = slot_get_value(obj, cmd->slot, cmd->field);

    set_var(vars, thread->thread.vars, &obj->state->localFlags, &thread->localFlags, cmd->var, value);
    return 1;
}

/* p[0]: 0 asks for a pause of the battle at events p[1], 1 waits for one of events p[1], 2 shows hint
 * p[1]. */
u32 cmd_battle_event(struct BattleScript *obj, struct ScriptThread *thread, u32 *p)
{
    switch ((s32)*p++)
    {
    case 0:
        if (gWorld->paused == 0)
            gWorld->pendingFlags |= p[0];
        break;
    case 1:
        if ((obj->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & p[0]) == 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 2:
        hint_texts_set(p[0]);
        if (gWorld->hintWindow != NULL)
        {
            hint_window_change_text(gWorld->hintWindow);
        }
        else
        {
            hint_window_open();
        }
        break;
    }
    return 1;
}

/* Pauses the battle (args[0] = 0) or lets it go on (1). */
u32 cmd_pause_battle(void *obj, void *unused, u32 *args)
{
    switch (args[0])
    {
    case 0:
        gWorld->paused = 1;
        break;
    case 1:
        gWorld->paused = 0;
        break;
    default:
        return 1;
    }
    return 1;
}

/* The slot's sprite shows one frame of its animation until its next one. */
u32 cmd_slot_show_frame(struct BattleScript *obj, void *unused, struct SlotShowFrameCmd *cmd)
{
    slot_save_anim(obj, cmd->slot);
    slot_set_frame(obj, cmd->slot, cmd->frame);
    slot_set_flip(obj, cmd->slot, cmd->flip);
    slot_actor(cmd->slot)->sprite->flags.bits.hold = 1;
    return 1;
}

/* Puts the own actor at slot args[0] plus the offset args[1..3]. */
u32 cmd_own_place_near_slot(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot;
    s16 curX, curY, curZ;

    slot = OWN_SLOT(script);
    slot_read_pos(script, args[0], &curX, &curY, &curZ);
    slot_set_pos_abs(script, slot, args[1] + curX, args[2] + curY, args[3] + curZ);
    return 0;
}

/* Puts the own actor at slot args[0]. */
u32 cmd_own_place_at_slot(struct BattleScript *script, void *unused, s32 *args)
{
    u8 slot;
    s16 x, y, z;

    slot = OWN_SLOT(script);
    slot_read_pos(script, args[0], &x, &y, &z);
    slot_set_pos_abs(script, slot, x, y, z);
    return 0;
}
