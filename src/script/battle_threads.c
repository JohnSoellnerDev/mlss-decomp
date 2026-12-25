/* What the battle uses of its scripts: running a thread, starting parts and setting events and variables; and
 * the emotes of the battle. */

#include "global.h"
#include "battle/battle_engine.h"
#include "script/battle_script.h"
#include "script/battle_short_cmds.h"
#include "script/battle_slots.h"
#include "script/battle_threads.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/actor.h"
#include "struct/emote.h"
#include "struct/game_vars.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/text_obj.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"

extern const u8 gHeapTagBattleText[];
extern const u8 gHeapTagBattleEmotes[];

/* Runs the commands of a thread until its script ends or waits. Returns false when it has no script. */
bool battle_script_run_thread(struct BattleScript *script, struct BattleThread *node)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(&node->thread))
        return false;

    while (!battle_script_next_command(script, node))
    {
        script_fetch_command(&node->thread, args, gGameVars, script->state->vars, &script->state->localFlags,
                             &node->localFlags);
        if (battle_script_run_command(script, node, args) == 0)
            return true;
    }

    return true;
}

/* SCRIPT_WAIT_MOVE: the wait is over when the actor of the slot has arrived. */
void battle_script_check_move(struct BattleScript *script, struct BattleThread *thread, u8 slot)
{
    struct Actor *actor;

    actor = own_slot_actor(slot);
    if (actor->motionLeft == 0)
        thread->thread.flags &= ~SCRIPT_WAIT_MOVE;
}

/* BATTLE_SCRIPT_WAIT_LEVEL: the wait is over when no other part is busy and none waits at a lower level. Of
 * those at the same level the first goes on first. */
void battle_script_check_level(struct BattleScript *script, struct BattleThread *node, u8 idx)
{
    s32 i;
    u32 canClear;
    s32 nodeLevel;
    s32 partLevel;
    struct BattleThread *part = script->state->parts;

    canClear = 1;
    for (i = 0; i <= 5; i++, part++)
    {
        if (part != node)
        {
            if (part->thread.flags & BATTLE_SCRIPT_WAIT_LEVEL)
            {
                nodeLevel = node->level;
                partLevel = part->level;
                if (idx > i ? partLevel < nodeLevel + 1 : partLevel < nodeLevel)
                {
                    canClear = 0;
                    break;
                }
            }
            else if (part->thread.flags & BATTLE_SCRIPT_BUSY)
            {
                canClear = 0;
                break;
            }
        }
    }

    if (canClear)
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_LEVEL;
}

/* BATTLE_SCRIPT_WAIT_ATTACK: the wait is over when the battle says that the attack is. */
void battle_script_check_attack(struct BattleScript *script, struct BattleThread *node)
{
    if (script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & BATTLE_EVENT_ENEMY_ATTACK_OVER)
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_ATTACK;
}

/* BATTLE_SCRIPT_WAIT_SLOT: the wait is over when the linked slot's animation is. */
void battle_script_check_slot(struct BattleScript *script, struct BattleThread *node)
{
    if (((&script->state->slots[node->linkedSlot].thread)->flags & SCRIPT_WAIT_ANIM) == 0)
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_SLOT;
}

/* Shows text idx on a BG layer, where the scripts' text boxes then are, sets up the on-screen timer and
 * makes the emotes. */
void battle_script_init_text_layer(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx,
                                   u16 bgArg, u16 timerTile, u8 timerPalette)
{
    struct BattleScriptState *state = script->state;
    struct TextLayer *text;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    text = script->texts[idx];
    script->bgText = text;
    text_layer_set_bg(text, layer, pal, gfx, 2, bgArg, &state->vars[SCRIPT_VAR(VAR_TEXT_NUMBER)], NULL, NULL);
    script->emotes = NEW(battle_emotes_init(heap_new(sizeof(struct Emotes), 0, gHeapTagBattleEmotes, 0)));
}

/* Makes text idx with its own VRAM region for tiles and returns the heap of that region. */
struct TileHeap *battle_script_create_text(struct BattleScript *script, u8 idx, u32 regionBase,
                                           u32 regionSize, u32 recordCount)
{
    script->texts[idx] = NEW(text_layer_init(heap_new(sizeof(struct TextLayer), 0, gHeapTagBattleText, 0),
                                             regionBase, regionSize, recordCount));
    return text_layer_heap(script->texts[idx]);
}

/* The flags of a part's thread: 0 when it runs no script. */
u16 battle_script_part_flags(struct BattleScript *script, u8 idx)
{
    struct BattleThread *part = &script->state->main + idx;

    return part[BATTLE_THREAD_PARTS].thread.flags;
}

/* Not used. */
void battle_script_set_var_49(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_49)] = value;
}

void battle_script_set_slot_var(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_SLOT)] = value;
}

void battle_script_set_enemies_left(struct BattleScript *script, u8 value)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_ENEMIES_LEFT)] = value;
}

/* Sets events (bits of BATTLE_VAR_FLAGS) for one frame. */
void battle_script_raise_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
    script->state->flagsToClear |= mask;
}

void battle_script_clear_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] &= ~mask;
}

/* Sets events until they are cleared. */
void battle_script_set_events(struct BattleScript *script, u32 mask)
{
    script->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] |= mask;
}

/* Clears the threads of part idx and slot idx. */
void battle_script_clear_slot(struct BattleScript *script, u8 idx)
{
    struct BattleThread *node;

    node = &script->state->parts[idx];
    MEM_FILL(0, node, sizeof *node);
    node = &script->state->slots[idx];
    MEM_FILL(0, node, sizeof *node);
}

/* Starts script pc in a part's thread, whatever it was doing. */
void battle_script_start_part(struct BattleScript *script, u8 idx, u32 pc)
{
    u32 args[2];

    args[0] = 1;
    args[1] = pc;
    PART_THREAD(script, idx)->flags = 0;
    cmd_battle_start_thread(script, &script->state->main, args, idx);
}

/* Starts script pc in the main thread. */
void battle_script_start_main(struct BattleScript *script, u32 pc)
{
    thread_start_script(script->ctx, &script->state->main.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

void battle_emote_place(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    struct Sprite *sprite = entry->sprite;

    sprite->x = entry->baseX + entry->offsetX;
    sprite->y = entry->baseY + entry->offsetY;
    sprite->depth = DEPTH_BY_Y(sprite->y);
}

/* Counts the time of an emote down and hides it at the end. Returns false when it isn't shown any more. */
bool battle_emote_countdown(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];
    u8 left;

    if (entry->inUse == 0)
        return false;
    if (entry->lifetime == 0)
        return true;

    left = --entry->lifetime;
    if (left != 0)
        return true;

    {
        struct Emote *entry = &table->entries[idx];

        sprite_hide(entry->sprite);
        entry->inUse = left;
    }

    return false;
}

void battle_emote_hide(struct Emotes *table, u8 idx)
{
    struct Emote *entry = &table->entries[idx];

    sprite_hide(entry->sprite);
    entry->inUse = 0;
}

/* Frees the emotes, with bit 0 of flags also the table itself. */
void battle_emotes_destroy(struct Emotes *table, u32 flags)
{
    heap_free(table->entries);
    if (flags & 1)
        heap_delete(table);
}
