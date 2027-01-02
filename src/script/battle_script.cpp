/* The scripts of a battle: their task and threads, and their commands for the actors, attacks, scrolls,
 * menus, turns, speech boxes and emotes. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_vram.h"
#include "battle/mushroom_gear.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/damage.h"
#include "battle/game_over.h"
#include "battle/status.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_slots.h"
#include "script/battle_values.h"
#include "script/script_commands.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/dir.h"
#include "struct/emote.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/world.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "text/speech_box.h"
#include "text/text_box_tiles.h"
#include "text/text_layer.h"

#define ACTION_KEEP 0xFF

#define SLOT_POS_RELATIVE 1
#define SLOT_POS_WHOLE    2 /* in pixels, else in 1/16 pixels */

/* What BattleScript::cmd_set_var_battle_value reads */
enum BattleSource
{
    SOURCE_ROUND,
    SOURCE_ACTIVE_ID,     /* an enemy's id, or a bro's index + 6 */
    SOURCE_ACTIVE_ATTACK, /* of a bro, -1 for an enemy */
    SOURCE_TARGET_SLOT,   /* of the active actor's script, or -1 */
    SOURCE_ACTIVE_SLOT,

    SOURCE_BATTLE,
    SOURCE_CHOSEN_ENTRY, /* BattleScript::chosen_entry */
    SOURCE_CHOSEN_LEVEL, /* BattleScript::chosen_bros_level */

    SOURCE_ENEMY_STATE,
    SOURCE_LANDED_ON
};

enum SlotFlag
{
    SLOT_SHOWN,
    SLOT_HAS_SHADOW,
    SLOT_HAD_TURN
};

enum SlotValue
{
    SLOT_WALK_SPEED,
    SLOT_ANIM_SPEED,
    SLOT_PRIORITY,  /* of its sprite */
    SLOT_HEIGHT,    /* at which its emotes and texts are shown */
    SLOT_DRAW_GROUP /* whether it is drawn before or behind the others */
};

enum HoldSprite
{
    SPRITE_STOPS,
    SPRITE_GOES_ON,
    SPRITE_COPY_POSE /* to the other parts of the actor */
};

enum SlotHpChange
{
    SLOT_LOSES_HP,
    SLOT_GAINS_HP
};

/* BattleScript::cmd_slot_set_hit_flags */
enum SlotHitFlag
{
    SLOT_TAKES_NO_DAMAGE, /* and shows none */
    SLOT_KEEPS_POSE
};

/* Whose thread the commands for the threads of a battle mean */
enum BattleThreadOwner
{
    THREAD_OF_BATTLE, /* the main one */
    THREAD_OF_PART
};

enum SlotPlaceVar
{
    SLOT_VAR_X, /* where it is */
    SLOT_VAR_Y,
    SLOT_VAR_Z,
    SLOT_VAR_ID,
    SLOT_VAR_LAYOUT_X, /* where the battle's layout puts it */
    SLOT_VAR_LAYOUT_Y,
    SLOT_VAR_LAYOUT_Z,
    SLOT_VAR_HOME_X, /* the same with the offset of the enemy */
    SLOT_VAR_HOME_Y,
    SLOT_VAR_HOME_Z
};

enum SlotExtra
{
    SLOT_SHOW_EFFECT,   /* args[2] at its feet */
    SLOT_JOIN_RINGS,    /* with slot args[2], see part_rings_join */
    SLOT_SCALE_NEXT_HIT /* by the damage factor args[2] */
};

enum ScaleStat
{
    SCALE_POW,
    SCALE_DEF,
    SCALE_SPEED
};

/* An argument this low leaves the actor's variable as it is */
#define KEEP_VAR -0x10000

enum SlotRemove
{
    SLOT_STARTS_AGAIN, /* at its place */
    SLOT_DEFEATED,
    SLOT_LEAVES_GROUP,  /* it is taken away */
    SLOT_REMOVED,       /* part_remove */
    SLOT_RELEASED,      /* part_release */
    SLOT_GROUP_DEFEATED /* it and its group */
};

enum MenuOrFade
{
    BRO_MENU_OPENS,
    FADES_TO_BLACK = 1, /* or the game is over, if no bro is left */
    FADES_TO_WHITE = 3,
    FADES_TO_BLACK_ANYWAY = 5
};

enum HomeCmd
{
    HOME_TO, /* to a place */
    HOME_BY  /* by a distance */
};

enum CountOrWait
{
    COUNT_BEATEN,
    WAIT_FOR_LEVEL
};

enum WaitAttack
{
    WAIT_ATTACK_OVER,
    WAIT_NO_ATTACK
};

/* BattleScript::cmd_own_attack, cmd_slot_attack */
#define TARGET_RANDOM_BRO 15

#define START_ATTACK_AND_WAIT   1 /* for its end */
#define START_ATTACK_ALONE      2
#define START_ATTACK_WHILE_BUSY 4 /* even if the slot is */

enum PlacePart
{
    PART_LOAD_GRAPHICS, /* of part args[2] (enum EnemyId) into one of three places (args[1]) */
    PART_DO_NOTHING,
    PART_PUT_IN_SLOT /* part args[1] (enum EnemyId) into slot args[2] */
};

enum LoadOrSwap
{
    LOAD_SPRITE, /* the graphics of sprite args[1] */
    LOAD_EFFECT, /* those of effect args[1] */
    SWAP_SLOTS,  /* args[1] and args[2] change places */
    CHANGE_SETUP /* slot args[1] gets the setup of part args[2] (enum EnemyId) */
};

enum TurnCmd
{
    TURN_FORGET_TARGETS, /* whom the bros attacked last */
    TURN_START_ACTION,   /* the choice of a command ends */
    TURN_FREE_KEYS
};

enum BattleFadeControl
{
    BATTLE_FADE_IN_GOES_ON,
    BATTLE_FADE_OUT_GOES_ON,
    BATTLE_FADE_ON_HOLD
};

enum BattleDisplay
{
    SHOW_HP_PANELS,
    SHOW_DODGE_SIGNS, /* with whether the bros can dodge */
    SHOW_ONLY_SIGNS,
    SHOW_HINT_WINDOW,
    CHOICE_IS_FORCED /* it cannot be canceled */
};

enum SlotByHp
{
    SLOT_WITH_MOST_HP,
    SLOT_WITH_LEAST_HP,
    SLOT_MOST_HURT
};

enum BattleEventCmd
{
    EVENT_ASK_PAUSE, /* of the battle at events args[1] */
    EVENT_WAIT,      /* for one of events args[1] */
    EVENT_HINT       /* shows hint args[1] */
};

enum WaitBattle
{
    WAIT_TASKS, /* that hold the battle up */
    WAIT_DAMAGE_NUMBERS,
    WAIT_PERFECT_SIGN
};

/* Makes the sprites for four emotes and loads their graphics. */
BattleEmotes::BattleEmotes()
{
    Emote *entry;
    u16 slotMask;

    entry = entries = heap_alloc_block(HEAP_EWRAM, EMOTE_COUNT * sizeof(Emote), "ABPW");
    gMemFill(0, entries, EMOTE_COUNT * sizeof(Emote));
    obj_palettes_load(7, PALETTES_BUBBLES, 1, 0, 0, &slotMask, 15);
    load_sprite_tiles(SPRITE_EMOTES);
    load_sprite_tile_map(SPRITE_EMOTES);

    for (s16 i = EMOTE_COUNT; i > 0; i--, entry++)
    {
        entry->object = NO_EMOTE_OBJECT;
        entry->sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);
    }
}

/* ==========================================================================
 * Emotes and the setup of the battle script
 * ========================================================================== */

BattleEmotes::~BattleEmotes()
{
    heap_free(entries);
}

/* Shows an emote at (baseX, baseY), or with `follow` at an object, for `lifetime` frames. Returns its
 * number, NO_EMOTE: no room. */
u8 BattleEmotes::show(u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY, u8 lifetime)
{
    Emote *entry;
    s16 slot;

    for (slot = 0, entry = entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        /* the first free entry takes the emote */
        if (entry->inUse == 0)
        {
            Sprite *sprite = entry->sprite;

            /* the sprite is switched to the emote sprite, unless it is one already */
            if ((sprite->spriteId | ((sprite->bank + 1) << 12)) != SPRITE_EMOTES)
                hidden_sprite_set_id(sprite, SPRITE_EMOTES);

            sprite_set_anim(sprite, record, -1, NULL, 0);
            entry->object = objIndex;
            entry->follow = follow;
            entry->baseX = baseX;
            entry->baseY = baseY;
            entry->offsetX = 0;
            entry->offsetY = 0;
            entry->lifetime = lifetime;
            entry->inUse = 1;

            /* the emote is drawn on top of the other sprites */
            sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = 1;
            sprite->depth = 0;
            sprite_show(sprite);
            return slot;
        }
    }

    return NO_EMOTE;
}

void BattleEmotes::hide(u8 idx)
{
    Emote *entry = &entries[idx];

    sprite_hide(entry->sprite);
    entry->inUse = 0;
}

/* Counts the time of an emote down and hides it at the end. Returns false when it isn't shown any more. */
bool BattleEmotes::countdown(u8 idx)
{
    Emote *entry = &entries[idx];

    if (entry->inUse == 0)
        return false;

    if (entry->lifetime != 0 && --entry->lifetime == 0)
    {
        hide(idx);
        return false;
    }

    return true;
}

void BattleEmotes::place(u8 idx)
{
    Emote *entry = &entries[idx];
    Sprite *sprite = entry->sprite;

    sprite->x = entry->baseX + entry->offsetX;
    sprite->y = entry->baseY + entry->offsetY;
    sprite->depth = 0x7FFF - sprite->y;
}

/* Sets up the task and makes the scripts read their commands with the battle's tables. */
BattleScript::BattleScript(u8 prio, const char *tag) : Task(prio, tag)
{
    TextLayer **text;
    s16 i;
    u32 size = sizeof *state;

    state = heap_alloc_block(HEAP_EWRAM, size, "MAII");
    gMemFill(0, state, size);

    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_BATTLE];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_BATTLE];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_BATTLE];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_BATTLE];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_BATTLE];

    for (i = 2, text = texts; i > 0; i--)
        *text++ = NULL;

    bgText = NULL;
    emotes = NULL;
}

/* Frees the texts, the emotes and the state and goes back to the command tables of the field. */
BattleScript::~BattleScript()
{
    TextLayer **text;
    s16 i;

    for (i = 2, text = texts; i > 0; i--, text++)
    {
        delete *text;
        *text = NULL;
    }

    if (emotes != NULL)
    {
        delete emotes;
        emotes = NULL;
    }

    if (state != NULL)
    {
        heap_free(state);
        state = NULL;
    }

    bgText = NULL;
    gGameVars->cmdHasExtraArg = gScriptHasExtraArg[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgCount = gScriptArgCounts[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgWidth = gScriptArgWidths[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdArgSigned = gScriptArgSigned[SCRIPT_COMMANDS_FIELD];
    gGameVars->cmdFirstArg = gScriptFirstArgs[SCRIPT_COMMANDS_FIELD];
}

/* ==========================================================================
 * The frame: threads, waits, shake and emotes
 * ========================================================================== */

/* One frame: checks what the threads wait for, runs those that wait for nothing, then steps the screen shake,
 * the text boxes and the emotes. */
void BattleScript::run()
{
    Emote *entry;
    s16 i;
    BattleThread *thread = &state->main;
    u8 *curThread = &state->curThread;

    update_waits();
    *curThread = 0;

    /* the main thread runs unless it is paused, timed, held or waiting for a slot */
    if ((thread->thread.flags &
         (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT)) == 0)
    {
        run_thread(thread);
    }

    (*curThread)++;

    thread++;
    BattleThread *end = state->slots;

    /* the parts run next, unless they wait for an attack, a level, an animation or a slot */
    for (; thread != end; thread++, (*curThread)++)
    {
        if ((thread->thread.flags &
             (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM | BATTLE_SCRIPT_WAIT_ATTACK |
              BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT | BATTLE_SCRIPT_WAIT_LEVEL)) == 0)
        {
            state->vars[BATTLE_VAR_SLOT - 16] = thread->slot;
            run_thread(thread);
        }
    }

    /* the slots run last, unless they wait for a move or an animation */
    end = (BattleThread *)state->vars;
    for (; thread != end; thread++, (*curThread)++)
    {
        if ((thread->thread.flags & (SCRIPT_WAIT_MOVE | SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM |
                                     BATTLE_SCRIPT_HOLD)) == 0)
        {
            state->vars[BATTLE_VAR_OWN_SLOT - 16] = thread->slot;
            run_thread(thread);
        }
    }

    /* the screen shakes, the text boxes go on, then the emotes move */
    step_shake();
    if (bgText->state->openBoxes != 0)
        bgText->state->openBoxes = bgText->update();

    for (i = 0, entry = emotes->entries; i < EMOTE_COUNT; i++, entry++)
    {
        if (emotes->countdown(i))
        {
            /* an emote that follows its object is moved to the object */
            if (entry->follow != 0)
            {
                s32 y;
                s32 x;
                Actor *followed;

                slot_screen_pos(entry->object, &x, &y, NULL);

                if (entry->object <= 7)
                    followed = &gWorld->slots[entry->object]->body;
                else
                    followed = gWorkBuf->fixedObjs + entry->object - 8;

                y -= followed->ofsZ;
                entry->offsetX = x;
                entry->offsetY = y;
            }

            BattleEmotes *table = emotes;
            table->place(i);
        }
    }

    /* the events raised for one frame are cleared */
    state->vars[BATTLE_VAR_FLAGS - 16] &= ~state->flagsToClear;
    state->flagsToClear = 0;
}

/* Runs script pc in the thread of part `slot`. What the thread was doing is kept and goes on afterward
 * (BattleScript::next_command). */
void BattleScript::interrupt_part(u8 slot, ScriptAddr pc)
{
    s32 args[2];
    BattleThread *part = &state->main + slot + BATTLE_THREAD_PARTS;
    u32 savedEnd = 1;

    /* the script goes to the part, which is made idle first */
    args[0] = savedEnd;
    args[1] = pc;

    /* a part that runs something keeps it for afterward */
    u16 savedFlags = part->thread.flags;
    if (savedFlags != 0)
    {
        u8 savedCaller;
        u32 savedPc;

        /* the running script's place, end, caller, returns and loops are saved */
        if (part->thread.nextPc == 0)
        {
            savedPc = part->thread.pc;
            savedEnd = part->thread.end;
            savedCaller = part->thread.caller;

            part->savedReturnPc = part->thread.returnPc;
            part->savedCmdStart = part->thread.cmdStart;
            part->savedSwitchValue = part->thread.switchValue;
            part->savedWaitTimer = part->thread.waitTimer;
            part->savedLoopDepth = part->thread.loopDepth;
            CpuCopy16(part->thread.loopCounters, part->savedLoopCounters, sizeof(part->savedLoopCounters));
        }
        else
        {
            /* a script already queued behind it is kept instead */
            savedPc = part->thread.nextPc;
            savedEnd = part->thread.nextEnd;
            savedCaller = part->thread.nextCaller;
            savedFlags = part->thread.nextFlags;
        }

        /* idle, so BattleScript::cmd_battle_start_thread restarts it */
        part->thread.flags = 0;
        cmd_battle_start_thread(&state->main, args, slot);
        part->thread.nextPc = savedPc;
        part->thread.nextEnd = savedEnd;
        part->thread.nextFlags = savedFlags;
        part->thread.nextCaller = savedCaller;
    }
    else
    {
        cmd_battle_start_thread(&state->main, args, slot);
    }
}

/* Checks what the battle's script threads wait for: the main thread, the parts' and the slots'. */
void BattleScript::update_waits()
{
    BattleThread *thread;
    s16 index;

    /* the main thread first: its waits for a slot, an attack, a scroll or a timer */
    for (index = 1, thread = &state->main; index > 0; index--, thread++)
    {
        if (thread->thread.flags & BATTLE_SCRIPT_WAIT_SLOT)
            check_slot(thread);
        if (thread->thread.flags & BATTLE_SCRIPT_WAIT_ATTACK)
            check_attack(thread);
        if (thread->thread.flags & SCRIPT_WAIT_SCROLL)
            step_scroll(thread);
        if (thread->thread.flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(&thread->thread);
    }

    /* the six parts also wait for a level and an animation */
    for (index = 0; index < 6; index++, thread++)
    {
        if (thread->thread.flags & BATTLE_SCRIPT_WAIT_ATTACK)
            check_attack(thread);
        if (thread->thread.flags & BATTLE_SCRIPT_WAIT_LEVEL)
            check_level(thread, index);
        if (thread->thread.flags & SCRIPT_WAIT_ANIM)
            count_anim(thread, index);

        if (thread->thread.flags & BATTLE_SCRIPT_WAIT_SLOT)
            check_slot(thread);
        if (thread->thread.flags & SCRIPT_WAIT_SCROLL)
            step_scroll(thread);
        if (thread->thread.flags & SCRIPT_WAIT_TIMER)
            thread_count_wait(&thread->thread);
    }

    /* the slots wait for moves, animations, scrolls and timers, unless paused or suspended */
    for (index = 0; index < 16; index++, thread++)
    {
        if ((thread->thread.flags & (SCRIPT_PAUSED | SCRIPT_SUSPENDED)) == 0)
        {
            if (thread->thread.flags & SCRIPT_WAIT_MOVE)
                check_move(thread, index);
            if (thread->thread.flags & SCRIPT_WAIT_ANIM)
                count_anim(thread, index);
            if (thread->thread.flags & SCRIPT_WAIT_SCROLL)
                step_scroll(thread);
            if (thread->thread.flags & SCRIPT_WAIT_TIMER)
                thread_count_wait(&thread->thread);
        }
    }
}

/* SCRIPT_WAIT_ANIM: once the animation of the slot has played waitTimer times, the slot goes back to its own
 * animation. */
void BattleScript::count_anim(BattleThread *thread, u8 slot)
{
    Sprite *sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;

    if (sprite == NULL)
        return;
    if (sprite->endMode != ANIM_HOLD_LAST)
        sprite->endMode = ANIM_HOLD_LAST;

    if (sprite->animDone)
    {
        if (--thread->thread.waitTimer == 0)
        {
            slot_restore_anim(slot);
            thread->thread.flags ^= SCRIPT_WAIT_ANIM;
        }

        sprite->endMode = ANIM_LOOP;
    }
}

/* SCRIPT_WAIT_SCROLL: moves the camera on along the straight line of BattleScript::cmd_scroll. */
void BattleScript::step_scroll(BattleThread *thread)
{
    s32 dx = gWorld->scrollDX;
    s32 dy = gWorld->scrollDY;

    gWorld->scrollProgress += gWorld->scrollSpeed;

    s32 dist = (gWorld->scrollProgress) / 16;
    s32 length = gSqrt(dx * dx + dy * dy);
    if (dist < length)
    {
        BattleMap *map = gWorld->battleMap;
        s32 x = gWorld->scrollStartX + DIV(dx * dist, length);
        s32 y = gWorld->scrollStartY - DIV(dy * dist, length);

        map->set_camera(x, y);
    }
    else
    {
        gWorld->battleMap->set_camera(gWorld->scrollStartX + dx, gWorld->scrollStartY - dy);
        gWorld->scrollProgress = 0;
        gWorld->scrollSpeed = 0;
        thread->thread.flags &= ~(SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD);
    }
}

/* Shakes the screen: the camera moves by the amplitude, which changes its sign every `period` frames. */
void BattleScript::step_shake()
{
    s16 dx, dy;

    /* stop == 0 && swings == 0: no shake running */
    if (this->state->shakeStop == 0 && this->state->shakeSwings == 0)
        return;

    if (this->state->shakeVertical)
    {
        dx = 0;
        dy = this->state->shakeAmp;
    }
    else
    {
        dy = 0;
        dx = this->state->shakeAmp;
    }

    gWorld->battleMap->move_camera(dx, dy);

    if (--this->state->shakeTimer == 0)
    {
        if (this->state->shakeSwings != 0)
        {
            if (--this->state->shakeSwings == 0)
                this->state->shakeStop = 1;
        }

        this->state->shakeTimer = this->state->shakePeriod;
        this->state->shakeAmp = -this->state->shakeAmp;
    }

    /* stopping, and a swing has just ended */
    if (this->state->shakeStop == 1 && this->state->shakeTimer == this->state->shakePeriod)
    {
        gWorld->battleMap->set_camera(0, 0);
        this->state->shakeStop = 0;
    }
}

/* Returns 0 when the thread has a command to run. At the end of its script it lets the caller go on and takes
 * up the script that is queued or was interrupted. */
bool BattleScript::next_command(BattleThread *thread)
{
    if (thread->thread.pc != thread->thread.end)
        return false;

    /* a script that its caller waits for lets the caller go on */
    if (thread->thread.flags & SCRIPT_RESUME_CALLER)
    {
        BattleThread *caller = &this->state->main + thread->thread.caller;

        caller->thread.flags &= ~SCRIPT_PAUSED;
        thread->thread.flags &= ~SCRIPT_RESUME_CALLER;
    }

    /* when nothing else is in this thread, a queued or interrupted script takes over */
    if ((thread->thread.flags & ~SCRIPT_RUNNING) == 0)
    {
        if (thread->thread.nextPc != 0)
        {
            thread->thread.pc = thread->thread.nextPc;
            thread->thread.end = thread->thread.nextEnd;
            thread->thread.flags = thread->thread.nextFlags;
            thread->thread.caller = thread->thread.nextCaller;
            thread->thread.returnPc = thread->savedReturnPc;

            thread->thread.cmdStart = thread->savedCmdStart;
            thread->thread.switchValue = thread->savedSwitchValue;
            thread->thread.waitTimer = thread->savedWaitTimer;
            thread->thread.loopDepth = thread->savedLoopDepth;
            CpuCopy16(thread->savedLoopCounters, thread->thread.loopCounters,
                      sizeof(thread->savedLoopCounters));

            /* a wait for an attack ends when the enemy of this slot is gone */
            if (this->state->curThread >= 1 && this->state->curThread <= 12)
            {
                Actor *entry;

                if (this->state->curThread - 1 <= 7)
                    entry = &gWorld->slots[this->state->curThread - 1]->body;
                else
                    entry = gWorkBuf->fixedObjs + (this->state->curThread - 1) - 8;

                u32 flags = thread->thread.flags;
                if (entry->state == NULL || entry->side != SIDE_ENEMY)
                    flags &= ~BATTLE_SCRIPT_WAIT_ATTACK;
                thread->thread.flags = flags;
            }

            /* the saved state of the interrupted script is used up */
            thread->savedCmdStart = 0;
            thread->savedReturnPc = 0;
            thread->thread.nextEnd = 0;
            thread->thread.nextPc = 0;
            thread->savedWaitTimer = 0;
            thread->savedSwitchValue = 0;
            thread->thread.nextFlags = 0;
            thread->savedLoopDepth = 0;
            thread->thread.nextCaller = 0;

            /* still waiting for something: the thread returns with no command yet */
            if (thread->thread.flags &
                (SCRIPT_PAUSED | SCRIPT_WAIT_TIMER | SCRIPT_WAIT_ANIM | BATTLE_SCRIPT_WAIT_ATTACK |
                 BATTLE_SCRIPT_HOLD | BATTLE_SCRIPT_WAIT_SLOT))
            {
                return true;
            }

            return false;
        }

        /* the script is over: the thread is idle */
        thread->thread.flags = 0;
    }

    /* the battle's script is busy while one of the parts runs */
    BattleScriptState *state = this->state;
    if (state->curThread >= 1 && state->curThread <= 6)
    {
        thread = state->parts;

        for (s16 i = 6; i > 0; i--)
        {
            if (thread->thread.flags & SCRIPT_RUNNING)
                return true;

            thread++;
        }

        gWorld->scriptBusy = 0;
    }

    return true;
}

/* ==========================================================================
 * Running the commands: the table of commands
 * ========================================================================== */

/* Runs the command the thread has read. Returns 0 when the thread waits. */
s8 BattleScript::run_command(BattleThread *thread, s32 *args)
{
    switch (thread->thread.command)
    {
    /* the script's own commands: end, return, branch and wait */
    case CMD_END:
        return cmd_end(&thread->thread);
    case CMD_RETURN:
        return cmd_return(&thread->thread);
    case CMD_BRANCH_OR_CALL:
        return cmd_branch_or_call(&thread->thread, args);
    case CMD_WAIT:
        return cmd_wait(&thread->thread, args);
    case CMD_START_SCRIPT:
        return cmd_start_slot_script(&thread->thread, args, state->curThread);
    case CMD_PAUSE_SCRIPT:
        return cmd_pause_slot_script(&thread->thread, args);
    case CMD_WAIT_SCRIPT:
        return cmd_wait_slot_script(&thread->thread, args, state->curThread);
    case CMD_STOP_SCRIPT:
        return cmd_stop_slot_script(&thread->thread, args);

    /* threads: start or stop another thread, branch on whether one runs */
    case CMD_START_THREAD:
        return cmd_battle_start_thread(thread, args, NO_CALLER);
    case CMD_STOP_THREAD:
        return cmd_battle_stop_thread(thread, args);
    case CMD_BRANCH_IF_THREAD_RUNS:
        return cmd_battle_branch_if_thread_runs(thread, args);
    case CMD_SET_VAR_THREAD_RUNS:
        return cmd_battle_set_var_thread_runs(thread, args, state->vars);

    /* the own actor: walks, moves to a slot, is placed, and its animations play */
    case CMD_MOVE_IN_DIRECTION:
        return cmd_own_move_in_direction(thread, args);
    case CMD_MOVE_TO:
        return cmd_own_move_to_slot(&thread->thread, args);
    case CMD_PLACE_AT:
        return cmd_own_place_at_slot(&thread->thread, args);
    case CMD_PLAY_ANIM:
        return cmd_own_play_anim(&thread->thread, args);
    case CMD_SHOW_ANIM:
        return cmd_own_show_anim(&thread->thread, args);
    case CMD_OTHER_PLAY_ANIM:
        return cmd_slot_play_anim(thread, args);
    case CMD_OTHER_SHOW_ANIM:
        return cmd_slot_show_anim(&thread->thread, args);
    case CMD_OTHER_SHOW_FRAME:
        return cmd_slot_show_frame(&thread->thread, args);

    /* text boxes and speech boxes, and waiting for the text */
    case CMD_TEXT_BOX_AT:
        return cmd_text_box_at(bgText, &thread->thread, args);
    case CMD_SPEECH_BOX:
        return cmd_slot_speech_box(bgText, &thread->thread, args);
    case CMD_TEXT_BOX:
        return cmd_text_box(bgText, &thread->thread, args);
    case CMD_WAIT_TEXT:
        return cmd_wait_text(bgText, &thread->thread, args);
    case CMD_CLOSE_TEXT:
        return cmd_close_text(bgText, &thread->thread, args);
    case CMD_TEXT_PAUSE:
        return cmd_text_pause(bgText, &thread->thread, args);
    case CMD_SET_CANCEL_CHOICE:
        return cmd_set_cancel_choice(bgText, args);

    /* music and sound */
    case CMD_MUSIC:
        return cmd_music(&thread->thread, args);
    case CMD_MUSIC_WITH_VOLUME:
        return cmd_music_with_volume(&thread->thread, args);
    case CMD_SOUND:
        return cmd_sound(&thread->thread, args);
    case CMD_SET_SOUND_VOLUME:
        return cmd_set_sound_volume(&thread->thread, args);
    case CMD_BRANCH_IF_TEXT_OPEN:
        return cmd_branch_if_text_open(bgText, &thread->thread, args);
    case CMD_BRANCH_IF_CHOICE:
        return cmd_branch_if_choice(&thread->thread, args);
    case CMD_SET_VAR_CHOICE:
        return cmd_set_var_choice(&thread->thread, args, state->vars);

    /* emotes, and the timer of the screen */
    case CMD_HIDE_EMOTE:
        return cmd_battle_hide_emote(&thread->thread, args);
    case CMD_SHOW_EMOTE:
        return cmd_battle_show_emote(&thread->thread, args);
    case CMD_WAIT_EMOTE:
        return cmd_battle_wait_emote(&thread->thread, args);
    case CMD_SET_TIMER_TIME:
        return cmd_set_timer_time(&thread->thread, args);
    case CMD_SET_TIMER_DIRECTION:
        return cmd_set_timer_direction(&thread->thread, args);
    case CMD_SET_TIMER_POS:
        return cmd_set_timer_pos(&thread->thread, args);
    case CMD_SCREEN_TIMER:
        return cmd_screen_timer(&thread->thread, args);
    case CMD_SET_VAR_TIMER:
        return cmd_set_var_timer(&thread->thread, args, state->vars);

    /* fades of the screen, and the stats of the bros */
    case CMD_FADE:
        return cmd_fade_background(&thread->thread, args);
    case CMD_FADE_PALETTES:
        return cmd_battle_fade_palettes(&thread->thread, args);
    case CMD_WAIT_FADE:
        return cmd_battle_wait_fade(&thread->thread);
    case CMD_CONTROL_FADE:
        return cmd_battle_control_fade(&thread->thread, args);
    case CMD_CHANGE_BRO_STATS:
        return cmd_change_bro_stats(&thread->thread, args);
    case CMD_SET_BROS_ATTACK:
        return cmd_set_bros_attack(&thread->thread, args);
    case CMD_SET_VAR_BRO_STAT:
        return cmd_set_var_bro_stat(&thread->thread, args, state->vars);

    /* goods, variables and keys */
    case CMD_CHANGE_GOODS:
        return cmd_battle_change_goods(&thread->thread, args, state->vars);
    case CMD_SET_VAR_GOODS:
        return cmd_set_var_goods(&thread->thread, args, state->vars);
    case CMD_SET_VAR:
        return cmd_set_var(&thread->thread, args, state->vars, &state->localFlags, &thread->localFlags);
    case CMD_PRESS_KEYS:
        return cmd_press_keys(&thread->thread, args);
    case CMD_TURN_DPAD:
        return cmd_turn_dpad(&thread->thread, args);
    case CMD_SET_VAR_KEYS:
        return cmd_set_var_keys(&thread->thread, args, state->vars);
    case CMD_SET_VAR_KEYS_FIRED:
        return cmd_set_var_keys_fired(&thread->thread, args, state->vars);

    /* branches on keys and on variables, loops, random numbers and switch */
    case CMD_BRANCH_IF_KEYS:
        return cmd_branch_if_keys(&thread->thread, args);
    case CMD_BRANCH_IF_KEYS_FIRED:
        return cmd_branch_if_keys_fired(&thread->thread, args);
    case BATTLE_CMD_BLOCK_KEYS:
        return cmd_block_battle_keys(&thread->thread, args);
    case CMD_BRANCH_IF:
        return cmd_branch_if(&thread->thread, args);
    case CMD_SET_VAR_RANDOM:
        return cmd_set_var_random(&thread->thread, args, state->vars);
    case CMD_BRANCH_RANDOM:
        return cmd_branch_random(&thread->thread, args);
    case CMD_LOOP_START:
        return cmd_loop_start(&thread->thread, args);
    case CMD_SWITCH:
        return cmd_switch(&thread->thread, args);

    /* loops that leave or go on, case of a switch, system and rumble */
    case CMD_LOOP_LEAVE:
        return cmd_loop_leave(&thread->thread);
    case CMD_LOOP_NEXT:
        return cmd_loop_next(&thread->thread, args);
    case CMD_CASE:
        return cmd_case(&thread->thread, args);
    case CMD_SYSTEM:
        return cmd_system(&thread->thread, args);
    case CMD_RUMBLE:
        return cmd_rumble(&thread->thread, args);
    case CMD_SET_VAR_LANGUAGE:
        return cmd_set_var_language(&thread->thread, args, state->vars);

    /* the battle's own commands: hits, waits, and the flags and values of slots */
    case BATTLE_CMD_RETURN:
        return cmd_battle_return(&thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_HIT:
        return cmd_branch_if_hit(&thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_THREAD_BUSY:
        return cmd_branch_if_thread_busy(thread, args);
    case BATTLE_CMD_WAIT_BATTLE:
        return cmd_wait_battle(thread, args);
    case BATTLE_CMD_OWN_SET_FLAG:
        return cmd_own_set_flag(&thread->thread, args);
    case BATTLE_CMD_OWN_SET_VALUE:
        return cmd_own_set_value(&thread->thread, args);
    case BATTLE_CMD_SLOT_SET_FLAG:
        return cmd_slot_set_flag(&thread->thread, args);
    case BATTLE_CMD_SLOT_SET_VALUE:
        return cmd_slot_set_value(&thread->thread, args);

    /* the own slot moves: to a place, sliding, and its sprite animations */
    case BATTLE_CMD_OWN_MOVE:
        return cmd_own_move(&thread->thread, args);
    case BATTLE_CMD_OWN_SET_POSITION:
        return cmd_own_set_position(&thread->thread, args);
    case BATTLE_CMD_OWN_SLIDE_TO_STOP:
        return cmd_own_slide_to_stop(&thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_OWN_STILL:
        return cmd_branch_if_own_still(&thread->thread, args);
    case BATTLE_CMD_BRANCH_IF_SLOT_STILL:
        return cmd_branch_if_slot_still(thread, args);
    case BATTLE_CMD_OWN_PLACE_NEAR_SLOT:
        return cmd_own_place_near_slot(&thread->thread, args);
    case BATTLE_CMD_OWN_PLAY_SPRITE_ANIM:
        return cmd_own_play_sprite_anim(&thread->thread, args);
    case BATTLE_CMD_OWN_SHOW_SPRITE_ANIM:
        return cmd_own_show_sprite_anim(&thread->thread, args);

    /* the sprites of the slots: animations, holds and palettes */
    case BATTLE_CMD_SLOT_PLAY_SPRITE_ANIM:
        return cmd_slot_play_sprite_anim(thread, args);
    case BATTLE_CMD_SLOT_SHOW_SPRITE_ANIM:
        return cmd_slot_show_sprite_anim(&thread->thread, args);
    case BATTLE_CMD_OWN_HOLD_SPRITE:
        return cmd_own_hold_sprite(&thread->thread, args);
    case BATTLE_CMD_SLOT_HOLD_SPRITE:
        return cmd_slot_hold_sprite(&thread->thread, args);
    case BATTLE_CMD_SLOT_LOAD_PALETTE:
        return cmd_slot_load_palette(thread, args);
    case BATTLE_CMD_PAUSE_BATTLE:
        return cmd_pause_battle(&thread->thread, args);
    case BATTLE_CMD_EVENT:
        return cmd_event(&thread->thread, args);

    /* variables that read from the slots and the battle */
    case BATTLE_CMD_SET_VAR_SLOT_VALUE:
        return cmd_set_var_slot_value(thread, args, state->vars);
    case BATTLE_CMD_SET_VAR_DISTANCE:
        return cmd_set_var_distance(thread, args, state->vars);
    case BATTLE_CMD_SET_VAR_BATTLE_VALUE:
        return cmd_set_var_battle_value(thread, args, state->vars);
    case BATTLE_CMD_SET_VAR_SLOT_BY_HP:
        return cmd_set_var_slot_by_hp(thread, args, state->vars);
    case BATTLE_CMD_SET_VAR_SLOT_PLACE:
        return cmd_set_var_slot_place(thread, args, state->vars);
    case BATTLE_CMD_SLOT_SET_STAT:
        return cmd_slot_set_stat(&thread->thread, args);
    case BATTLE_CMD_SLOT_EFFECT_OR_JOIN:
        return cmd_slot_effect_or_join(&thread->thread, args);
    case BATTLE_CMD_SLOT_SCALE_STAT:
        return cmd_slot_scale_stat(&thread->thread, args);

    /* the end of the battle, swapping slots, attacks and the waits for them */
    case BATTLE_CMD_END_BATTLE:
        return cmd_end_battle(&thread->thread, args);
    case BATTLE_CMD_DISPLAY:
        return cmd_display(&thread->thread, args);
    case BATTLE_CMD_SWAP_SLOTS:
        return cmd_swap_slots(&thread->thread, args);
    case BATTLE_CMD_BLOCK_ALL_KEYS:
        return cmd_block_all_battle_keys(&thread->thread, args);
    case BATTLE_CMD_OWN_ATTACK:
        return cmd_own_attack(thread, args);
    case BATTLE_CMD_SLOT_ATTACK:
        return cmd_slot_attack(&thread->thread, args);
    case BATTLE_CMD_OWN_WAIT_ATTACK:
        return cmd_own_wait_attack(thread, args);

    /* what hits do to a slot: going home, status, removal, HP and targets */
    case BATTLE_CMD_SLOT_GO_HOME:
        return cmd_slot_go_home(&thread->thread, args);
    case BATTLE_CMD_OWN_SET_HIT_STATUS:
        return cmd_own_set_hit_status(thread, args);
    case BATTLE_CMD_SLOT_SET_HIT_STATUS:
        return cmd_slot_set_hit_status(&thread->thread, args);
    case BATTLE_CMD_SLOT_REMOVE:
        return cmd_slot_remove(&thread->thread, args);
    case BATTLE_CMD_SLOT_CHANGE_HP:
        return cmd_slot_change_hp(&thread->thread, args);
    case BATTLE_CMD_SLOT_SET_TARGETABLE:
        return cmd_slot_set_targetable(&thread->thread, args);

    /* extra slots, the home places of the slots, the bros' level */
    case BATTLE_CMD_PAUSE_ACTIVE:
        return cmd_pause_active(&thread->thread, args);
    case BATTLE_CMD_INIT_EXTRA_SLOT:
        return cmd_init_extra_slot(&thread->thread, args);
    case BATTLE_CMD_FREE_EXTRA_SLOT:
        return cmd_free_extra_slot(&thread->thread, args);
    case BATTLE_CMD_SLOT_SET_HOME:
        return cmd_slot_set_home(&thread->thread, args);
    case BATTLE_CMD_SLOT_COPY_HOME:
        return cmd_slot_copy_home(&thread->thread, args);
    case BATTLE_CMD_SLOT_MOVE_TILES:
        return cmd_slot_move_tiles(&thread->thread, args);
    case BATTLE_CMD_SLOT_SET_HIT_FLAGS:
        return cmd_slot_set_hit_flags(thread, args);
    case BATTLE_CMD_SET_BROS_LEVEL:
        return cmd_set_bros_level(&thread->thread, args);

    /* beaten enemies, the next battle, the parts and unpacking */
    case BATTLE_CMD_COUNT_BEATEN_OR_WAIT:
        return cmd_count_beaten_or_wait(thread, args);
    case BATTLE_CMD_SET_NEXT_BATTLE:
        return cmd_set_next_battle(&thread->thread, args);
    case BATTLE_CMD_SET_LAST_TARGET:
        return cmd_set_last_target(&thread->thread, args);
    case BATTLE_CMD_PLACE_PART:
        return cmd_place_part(&thread->thread, args);
    case BATTLE_CMD_LOAD_OR_SWAP_PARTS:
        return cmd_load_or_swap_parts(&thread->thread, args);
    case BATTLE_CMD_WAIT_UNPACKING:
        return cmd_wait_unpacking(&thread->thread);
    case BATTLE_CMD_NOOP:
        return cmd_noop(&thread->thread, args);
    case BATTLE_CMD_SLOT_REPLACE_BEATEN:
        return cmd_slot_replace_beaten(&thread->thread, args);

    /* effects, and the damage passed on */
    case BATTLE_CMD_SPAWN_EFFECT:
    {
        enum
        {
            ARG_EFFECT,
            ARG_X,
            ARG_Y,
            ARG_Z
        };

        effect_spawn_at(args[ARG_EFFECT], args[ARG_X], args[ARG_Y], args[ARG_Z], NULL);
        return 1;
    }
    case BATTLE_CMD_SLOT_SPAWN_EFFECT:
        return cmd_slot_spawn_effect(&thread->thread, args);
    case BATTLE_CMD_OWN_PASS_DAMAGE:
        return cmd_own_pass_damage(thread, args);

    /* the menu, the screen shake and the scroll */
    case BATTLE_CMD_SET_MENU_AFTER:
        gWorld->params->menu = *args;
        return 1;
    case BATTLE_CMD_START_SHAKE:
        return cmd_battle_start_shake(&thread->thread, args);
    case BATTLE_CMD_STOP_SHAKE:
        return cmd_battle_stop_shake(&thread->thread);
    case BATTLE_CMD_WAIT_SHAKE:
        return cmd_battle_wait_shake(&thread->thread);
    case BATTLE_CMD_SCROLL_IN_DIRECTION:
        return cmd_scroll_in_direction(&thread->thread, args);
    case BATTLE_CMD_SCROLL:
        return cmd_scroll(&thread->thread, args);
    case BATTLE_CMD_OPEN_MENU_OR_FADE:
        return cmd_open_menu_or_fade(&thread->thread, args);
    case BATTLE_CMD_TURN:
        return cmd_turn(&thread->thread, args);
    }

    return 1;
}

/* ==========================================================================
 * Slots: starting scripts and setting flags
 * ========================================================================== */

/* Starts a script in the thread of a slot. */
u32 BattleScript::cmd_start_slot_script(ScriptThread *thread, s32 *args, u8 caller)
{
    enum
    {
        ARG_START, /* enum ScriptStart */
        ARG_SLOT,
        ARG_PC_OR_END /* the script's address, or the end of the one that follows here */
    };

    BattleThread *slot = &state->main + args[ARG_SLOT] + BATTLE_THREAD_SLOTS;
    u16 flags = SCRIPT_RUNNING;

    state->slots[args[ARG_SLOT]].slot = args[ARG_SLOT];

    /* with START_AND_WAIT the caller stops until the new script is over */
    if ((args[ARG_START] & START_AND_WAIT) != 0)
    {
        thread->flags |= SCRIPT_PAUSED;
        flags = SCRIPT_RUNNING | SCRIPT_RESUME_CALLER;
    }

    /* here or at an address; a queued script waits until the slot is idle */
    switch (args[ARG_START])
    {
    case START_HERE:
    case START_HERE | START_AND_WAIT:
        thread_start_script(&slot->thread, thread->pc, args[ARG_PC_OR_END], flags, caller);
        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_AT_ADDRESS:
    case START_AT_ADDRESS | START_AND_WAIT:
        thread_start_script(&slot->thread, args[ARG_PC_OR_END], 0, flags, caller);
        break;

    case START_QUEUED:
    case START_QUEUED | START_AND_WAIT:
        if (!(slot->thread.flags & SCRIPT_RUNNING))
            thread_start_script(&slot->thread, thread->pc, args[ARG_PC_OR_END], flags, caller);
        else
            thread_queue_script(&slot->thread, thread->pc, args[ARG_PC_OR_END], flags, caller);

        thread->pc = args[ARG_PC_OR_END];
        break;

    case START_QUEUED | START_AT_ADDRESS:
    case START_QUEUED | START_AT_ADDRESS | START_AND_WAIT:
        if (!(slot->thread.flags & SCRIPT_RUNNING))
            thread_start_script(&slot->thread, args[ARG_PC_OR_END], 0, flags, caller);
        else
            thread_queue_script(&slot->thread, args[ARG_PC_OR_END], 0, flags, caller);

        break;
    }

    return !(thread->flags & SCRIPT_PAUSED);
}

/* args[0] = 0: jumps to args[2] if whether the own actor was just hit is args[1]. */
u32 BattleScript::cmd_branch_if_hit(ScriptThread *thread, s32 *args)
{
    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    s8 hit;

    if (*args++ == 0)
    {
        Actor *part = &gWorld->slots[slot]->body;
        u32 isHit = 0;

        if ((part->popupY != 0 || (part->noDamage & part->noPopup)) && part->sprite->anim != 0)
        {
            isHit = 1;
        }

        hit = isHit;
    }

    /* the arguments that are left */
    enum
    {
        ARG_EXPECT,
        ARG_PC
    };

    if (hit == args[ARG_EXPECT])
        thread->pc = args[ARG_PC];

    return 1;
}

/* ARG_FLAG >> 1 picks a flag of the own slot (enum SlotFlag) and bit 0 is its value. */
u32 BattleScript::cmd_own_set_flag(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAG
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);

    switch (args[ARG_FLAG] >> 1)
    {
    case SLOT_SHOWN:
        /* bit 0 set: the sprite is shown again with its pose kept; clear: it is hidden */
        if (args[ARG_FLAG] & 1)
        {
            Actor *actor = slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8;
            u32 hold = actor->sprite->hold;

            sprite_set_action(actor, actor->sprite->anim, SAME_SPRITE, 0);
            actor->sprite->hold = hold;
        }
        else
        {
            sprite_hide((slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite);
        }

        break;

    /* bit 0 set: the slot has a shadow */
    case SLOT_HAS_SHADOW:
        (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->noShadow =
            (args[ARG_FLAG] & 1) ^ 1;
        break;

    /* bit 0 set: the slot has had its turn */
    case SLOT_HAD_TURN:
        gWorld->slots[slot]->hadTurn = args[ARG_FLAG] & 1;
        break;
    }

    return 1;
}

/* Sets a value (args[0]: enum SlotValue) of the own slot to args[1]. */
u32 BattleScript::cmd_own_set_value(ScriptThread *thread, s32 *args)
{
    /* the slot of the thread: the parts come first, then the slots */
    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    s32 what = *args++;
    Actor *actor;
    Sprite *sprite;

    /* the value to set: animation speed, walk speed, priority, height or draw group */
    switch (what)
    {
    case SLOT_ANIM_SPEED:
        actor = slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8;
        if (actor->sprite != NULL)
        {
            u32 speed = *args;

            /* a speed with the fraction flag is used as it is, else it is multiplied by 16 */
            if (speed & ARG_FRACTION)
                speed &= ARG_FRACTION_MASK;
            else
                speed <<= 4;

            actor->sprite->animSpeed = speed;
        }

        break;

    case SLOT_WALK_SPEED:
        /* the walk speed: a fraction with its flag, else whole pixels */
        if (*args & ARG_FRACTION)
            (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->baseSpeed =
                (*args & ARG_FRACTION_MASK) << 4;
        else
            (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->baseSpeed =
                *args * ONE_PIXEL;

        break;

    case SLOT_PRIORITY:
        sprite = slot < 16 ? (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite
                           : (slot == 16 ? gWorld->cursor->sprite
                                         : (slot <= 18 ? gWorld->dodgeSigns[slot - 17]->obj
                                                       : (slot == 19 ? gWorld->nameSign : NULL)));

        /* the cursor, the dodge signs and the name sign are slots 16 to 19 */
        if (sprite != NULL)
        {
            sprite->prio0 = sprite->prio1 = sprite->prio2 = *args;
        }

        break;

    case SLOT_HEIGHT:
        slot_set_ofs_z(slot, *args);
        break;

    case SLOT_DRAW_GROUP:
        (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->drawGroup =
            *args > 1 ? 1 : (*args == 1 ? 0 : -1);
        break;
    }

    return 1;
}

static Actor *slot_actor(s32 slot)
{
    if (slot <= 7)
        return &gWorld->slots[slot]->body;

    return gWorkBuf->fixedObjs + slot - 8;
}

/* ==========================================================================
 * Slots: values, moves and sprite animations
 * ========================================================================== */

/* BattleScript::cmd_own_set_flag for slot ARG_SLOT. */
u32 BattleScript::cmd_slot_set_flag(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAG,
        ARG_SLOT
    };

    switch (args[ARG_FLAG] >> 1)
    {
    case SLOT_SHOWN:
        if (args[ARG_FLAG] & 1)
        {
            Actor *actor = slot_actor(args[ARG_SLOT]);
            u32 hold = actor->sprite->hold;

            sprite_set_action(actor, actor->sprite->anim, SAME_SPRITE, 0);
            actor->sprite->hold = hold;
        }
        else
        {
            sprite_hide(slot_actor(args[ARG_SLOT])->sprite);
        }

        break;

    case SLOT_HAS_SHADOW:
        slot_actor(args[ARG_SLOT])->noShadow = (args[ARG_FLAG] & 1) ^ 1;
        break;

    case SLOT_HAD_TURN:
        gWorld->slots[args[ARG_SLOT]]->hadTurn = args[ARG_FLAG] & 1;
        break;
    }

    return 1;
}

/* args[0] is the slot, args[1] what to set to args[2] (enum SlotValue but SLOT_DRAW_GROUP). */
u32 BattleScript::cmd_slot_set_value(ScriptThread *thread, s32 *args)
{
    u8 slot = *args++;
    s32 what = *args++;
    Actor *actor;
    Sprite *sprite;

    /* what to set: the animation speed, the walk speed, the priority or the height */
    switch (what)
    {
    case SLOT_ANIM_SPEED:
        actor = slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8;
        if (actor->sprite != NULL)
        {
            u32 speed = *args;

            if (speed & ARG_FRACTION)
                speed &= ARG_FRACTION_MASK;
            else
                speed <<= 4;

            actor->sprite->animSpeed = speed;
        }

        break;

    case SLOT_WALK_SPEED:
        if (*args & ARG_FRACTION)
            (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->baseSpeed =
                (*args & ARG_FRACTION_MASK) << 4;
        else
            (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->baseSpeed =
                *args * ONE_PIXEL;

        break;

    case SLOT_PRIORITY:
        sprite = slot < 16 ? (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite
                           : (slot == 16 ? gWorld->cursor->sprite
                                         : (slot <= 18 ? gWorld->dodgeSigns[slot - 17]->obj
                                                       : (slot == 19 ? gWorld->nameSign : NULL)));

        if (sprite != NULL)
        {
            sprite->prio0 = sprite->prio1 = sprite->prio2 = *args;
        }

        break;

    case SLOT_HEIGHT:
        slot_set_ofs_z(slot, *args);
        break;
    }

    return 1;
}

/* Moves the slot to a place (or by a distance); the thread waits for it. */
u32 BattleScript::cmd_own_move(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_WHOLE_PIXELS, /* the place is in pixels, else in 1/16 pixels */
        ARG_FLAGS,        /* FROM_HERE, enum MoveKind << 1 */
        ARG_X,
        ARG_Y,
        ARG_Z,
        ARG_SPEED_OR_TIME
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);

    if (args[ARG_WHOLE_PIXELS] != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        args[ARG_Z] <<= 4;
    }

    slot_set_speed_or_time(slot, args[ARG_SPEED_OR_TIME], ((args[ARG_FLAGS] >> 1) & 3) == MOVE_BY_SPEED);
    slot_set_target(slot, args[ARG_X], args[ARG_Y], args[ARG_Z], !(args[ARG_FLAGS] & FROM_HERE));
    slot_start_motion(slot, 1);
    thread->flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Puts the slot at a place, or that far from where it is. A place in pixels means the middle of the pixel. */
u32 BattleScript::cmd_own_set_position(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FLAGS, /* SLOT_POS_* */
        ARG_X,
        ARG_Y,
        ARG_Z
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);

    if ((args[ARG_FLAGS] & SLOT_POS_WHOLE) != 0)
    {
        args[ARG_X] <<= 4;
        args[ARG_Y] <<= 4;
        args[ARG_Z] <<= 4;

        if (!(args[ARG_FLAGS] & 1))
        {
            args[ARG_X] += 8;
            args[ARG_Y] += 8;
        }
    }

    if ((args[ARG_FLAGS] & SLOT_POS_RELATIVE) != 0)
        slot_set_pos_rel(slot, args[ARG_X], args[ARG_Y], args[ARG_Z]);
    else
        slot_set_pos_abs(slot, args[ARG_X], args[ARG_Y], args[ARG_Z]);

    return 0;
}

/* The slot sets off at ARG_SPEED / 16 pixels per frame and slows down so that it stops after ARG_DISTANCE
 * pixels. */
u32 BattleScript::cmd_own_slide_to_stop(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPEED,
        ARG_DISTANCE
    };

    Actor *actor;

    actor =
        state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS) <= 7
            ? &gWorld
                   ->slots[state->curThread -
                           (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS)]
                   ->body
            : gWorkBuf->fixedObjs +
                  (state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS)) -
                  8;

    args[ARG_SPEED] <<= 4; /* to 1/0x100 pixels */
    actor->arcHeight = args[ARG_SPEED];

    s32 distance = args[ARG_DISTANCE] * ONE_PIXEL;
    s32 speed = args[ARG_SPEED];
    s32 divisor = speed + 2 * distance;
    actor->dhStep = DIV(-speed * speed + divisor / 2, divisor);
    actor_start_motion_task(actor);
    return 1;
}

/* Branches to args[1] unless whether the slot has stopped sliding is what args[0] says. */
u32 BattleScript::cmd_branch_if_own_still(ScriptThread *thread, s32 *args)
{
    u32 still = 0;
    Actor *actor;

    if (state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS) <= 7)
        actor = &gWorld
                     ->slots[state->curThread -
                             (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS)]
                     ->body;
    else
        actor = gWorkBuf->fixedObjs +
                (state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS)) - 8;

    if (actor->dhStep == 0)
        still = 1;
    if (still != *args++)
        thread->pc = *args;

    return 1;
}

/* The slot walks to where slot ARG_TARGET is; the thread waits for it. */
u32 BattleScript::cmd_own_move_to_slot(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_TARGET
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    Actor *actor = slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8;
    s16 x, y, z;

    actor->motionSpeed = actor->baseSpeed;
    actor->motionStart = 0;
    slot_read_pos(args[ARG_TARGET], &x, &y, &z);
    slot_set_target(slot, x, y, z, 1);
    slot_start_motion(slot, 1);

    thread->flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Another sprite and its action; its speed stays. */
u32 BattleScript::cmd_own_play_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE,
        ARG_ACTION,
        ARG_FLIP,
        ARG_TIMES
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);

    slot_save_anim(slot);
    Sprite *sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;
    u16 speed = sprite != NULL ? sprite->animSpeed : 16;
    sprite_set_action(slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8,
                      args[ARG_ACTION], args[ARG_SPRITE], 0);

    slot_set_flip(slot, args[ARG_FLIP]);
    sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;
    sprite->animSpeed = speed;
    sprite->hold = 0;
    return thread_wait_for_anim(thread, sprite, args[ARG_TIMES], 0);
}

/* Another sprite, held at a frame of an action; its speed stays. */
u32 BattleScript::cmd_own_show_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SPRITE,
        ARG_ACTION,
        ARG_FRAME,
        ARG_FLIP
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    u16 speed;

    slot_save_anim(slot);

    Sprite *sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;
    if (sprite != NULL)
        speed = sprite->animSpeed;
    else
        speed = 16;

    sprite_set_action(slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8,
                      args[ARG_ACTION], args[ARG_SPRITE], 0);
    slot_set_frame(slot, args[ARG_FRAME]);
    slot_set_flip(slot, args[ARG_FLIP]);

    sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;
    sprite->animSpeed = speed;
    sprite->hold = 1;
    return 1;
}

u32 BattleScript::cmd_own_play_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ACTION,
        ARG_FLIP,
        ARG_TIMES
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);

    slot_save_anim(slot);
    sprite_set_action(slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8,
                      args[ARG_ACTION], SAME_SPRITE, 0);
    slot_set_flip(slot, args[ARG_FLIP]);
    Sprite *sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;
    sprite->hold = 0;
    return thread_wait_for_anim(thread, sprite, args[ARG_TIMES], 0);
}

u32 BattleScript::cmd_own_show_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ACTION, /* ACTION_KEEP: the one it has */
        ARG_FRAME,
        ARG_FLIP
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    Sprite *sprite = (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite;

    slot_save_anim(slot);
    if (args[ARG_ACTION] == ACTION_KEEP)
        args[ARG_ACTION] = sprite != NULL ? sprite->anim : 0;

    sprite_set_action(slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8,
                      args[ARG_ACTION], SAME_SPRITE, 0);
    slot_set_frame(slot, args[ARG_FRAME]);
    slot_set_flip(slot, args[ARG_FLIP]);

    if (sprite != NULL)
        sprite->hold = 1;

    return 1;
}

/* With ARG_TIMES set the thread waits for the slot (linkedSlot). */
u32 BattleScript::cmd_slot_play_sprite_anim(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_SPRITE,
        ARG_ACTION,
        ARG_FLIP,
        ARG_TIMES
    };

    if (args[ARG_TIMES] != 0)
    {
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_SLOT;
        thread->linkedSlot = args[ARG_SLOT];
    }

    thread = &state->slots[args[ARG_SLOT]];
    slot_save_anim(args[ARG_SLOT]);
    Sprite *sprite = slot_actor(args[ARG_SLOT])->sprite;
    u16 speed = sprite != NULL ? sprite->animSpeed : 16;
    sprite_set_action(slot_actor(args[ARG_SLOT]), args[ARG_ACTION], args[ARG_SPRITE], 0);

    slot_set_flip(args[ARG_SLOT], args[ARG_FLIP]);
    sprite = slot_actor(args[ARG_SLOT])->sprite;
    sprite->animSpeed = speed;
    sprite->hold = 0;
    return thread_wait_for_anim(&thread->thread, sprite, args[ARG_TIMES], 0);
}

u32 BattleScript::cmd_slot_show_sprite_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_SPRITE,
        ARG_ACTION,
        ARG_FRAME,
        ARG_FLIP
    };

    u16 speed;

    slot_save_anim(args[ARG_SLOT]);

    Sprite *sprite = slot_actor(args[ARG_SLOT])->sprite;
    if (sprite != NULL)
        speed = sprite->animSpeed;
    else
        speed = 16;

    sprite_set_action(slot_actor(args[ARG_SLOT]), args[ARG_ACTION], args[ARG_SPRITE], 0);
    slot_set_frame(args[ARG_SLOT], args[ARG_FRAME]);
    slot_set_flip(args[ARG_SLOT], args[ARG_FLIP]);
    sprite = slot_actor(args[ARG_SLOT])->sprite;
    sprite->animSpeed = speed;
    sprite->hold = 1;
    return 1;
}

u32 BattleScript::cmd_slot_play_anim(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_ACTION,
        ARG_FLIP,
        ARG_TIMES
    };

    if (args[ARG_TIMES] != 0)
    {
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_SLOT;
        thread->linkedSlot = args[ARG_SLOT];
    }

    thread = &state->slots[args[ARG_SLOT]];
    slot_save_anim(args[ARG_SLOT]);
    sprite_set_action(slot_actor(args[ARG_SLOT]), args[ARG_ACTION], SAME_SPRITE, 0);
    slot_set_flip(args[ARG_SLOT], args[ARG_FLIP]);
    Sprite *sprite = slot_actor(args[ARG_SLOT])->sprite;
    sprite->hold = 0;
    return thread_wait_for_anim(&thread->thread, sprite, args[ARG_TIMES], 0);
}

u32 BattleScript::cmd_slot_show_anim(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_ACTION,
        ARG_FRAME,
        ARG_FLIP
    };

    slot_save_anim(args[ARG_SLOT]);
    sprite_set_action(slot_actor(args[ARG_SLOT]), args[ARG_ACTION], SAME_SPRITE, 0);
    slot_set_frame(args[ARG_SLOT], args[ARG_FRAME]);
    slot_set_flip(args[ARG_SLOT], args[ARG_FLIP]);
    slot_actor(args[ARG_SLOT])->sprite->hold = 1;
    return 1;
}

/* What the slot's sprite does (enum HoldSprite) */
u32 BattleScript::cmd_own_hold_sprite(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_HOLD
    };

    u8 slot = state->curThread - BATTLE_THREAD_SLOTS;
    Sprite *sprite;

    switch (args[ARG_HOLD])
    {
    /* stops: the sprite is held on its frame */
    case SPRITE_STOPS:
        sprite = slot < 16 ? (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite
                           : (slot == 16 ? gWorld->cursor->sprite
                                         : (slot <= 18 ? gWorld->dodgeSigns[slot - 17]->obj
                                                       : (slot == 19 ? gWorld->nameSign : NULL)));
        if (sprite != NULL)
            sprite->hold = 1;

        break;

    /* goes on: the hold is released */
    case SPRITE_GOES_ON:
        sprite = slot < 16 ? (slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8)->sprite
                           : (slot == 16 ? gWorld->cursor->sprite
                                         : (slot <= 18 ? gWorld->dodgeSigns[slot - 17]->obj
                                                       : (slot == 19 ? gWorld->nameSign : NULL)));
        if (sprite != NULL)
            sprite->hold = 0;

        break;

    /* the pose of the body is copied to the ring */
    case SPRITE_COPY_POSE:
        sprite_copy_pose_to_ring(slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8);
        break;
    }

    return 1;
}

/* The same as BattleScript::cmd_own_hold_sprite for slot args[1]. */
u32 BattleScript::cmd_slot_hold_sprite(ScriptThread *thread, s32 *args)
{
    Sprite *sprite;

    switch (*args++)
    {
    /* stops: the sprite is held on its frame */
    case SPRITE_STOPS:
        sprite = *args < 16 ? slot_actor(*args)->sprite
                            : (*args == 16 ? gWorld->cursor->sprite
                                           : (*args <= 18 ? gWorld->dodgeSigns[*args - 17]->obj
                                                          : (*args == 19 ? gWorld->nameSign : NULL)));
        if (sprite != NULL)
            sprite->hold = 1;

        break;

    case SPRITE_GOES_ON:
        sprite = *args < 16 ? slot_actor(*args)->sprite
                            : (*args == 16 ? gWorld->cursor->sprite
                                           : (*args <= 18 ? gWorld->dodgeSigns[*args - 17]->obj
                                                          : (*args == 19 ? gWorld->nameSign : NULL)));
        if (sprite != NULL)
            sprite->hold = 0;

        break;

    /* the pose is copied to the ring */
    case SPRITE_COPY_POSE:
        sprite_copy_pose_to_ring(slot_actor(*args));
        break;
    }

    return 1;
}

/* Loads a palette (args[1]) for the sprite of slot ARG_SLOT (SCRIPT_OWN_OBJECT: that of the thread). On
 * the Game Boy Player it is the next one, with other colors. */
u32 BattleScript::cmd_slot_load_palette(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    if (args[ARG_SLOT] == SCRIPT_OWN_OBJECT)
        args[ARG_SLOT] = thread->slot;

    Actor *entry = slot_actor(args[ARG_SLOT]);
    s32 paletteMask = entry->sprite->palMask;
    s32 palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;

    palette += args[ARG_SLOT];
    args++;
    MEM_COPY(ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[*args + (gSys.gbPlayer != 0)]),
             OBJ_PALETTE(palette), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << palette;
    return 1;
}

/* ==========================================================================
 * Variables that read the battle and the slots
 * ========================================================================== */

/* The distance in pixels between two slots. The positions are brought down to 1/16 pixel first so that the
 * squares fit. */
u32 BattleScript::cmd_set_var_distance(BattleThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_KIND, /* 0: with any other one the variable gets garbage */
        ARG_FROM,
        ARG_TO
    };

    s32 distance;

    if (args[ARG_KIND] == 0)
    {
        SpriteNode from = gWorld->slots[args[ARG_FROM]]->body.pos;
        SpriteNode to = gWorld->slots[args[ARG_TO]]->body.pos;

        from.x /= 16;
        from.y /= 16;
        from.z /= 16;
        to.x /= 16;
        to.y /= 16;
        to.z /= 16;

        distance = gSqrt((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y) +
                         (to.z - from.z) * (to.z - from.z)) /
                   16;
    }

    set_var(vars, thread->thread.vars, &state->localFlags, &thread->localFlags, args[ARG_VAR], distance);
    return 1;
}

u32 BattleScript::cmd_set_var_battle_value(BattleThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_SOURCE /* enum BattleSource */
    };

    s32 value;

    /* the value comes from the battle: the round, the one who acts, the target or the choice */
    switch (args[ARG_SOURCE])
    {
    case SOURCE_ROUND:
        value = gWorld->round;
        break;

    case SOURCE_ACTIVE_ID:
        /* an enemy gives its id; a bro gives 5 minus his negative id */
        if (gWorld->active->id >= 0)
            value = gWorld->active->id;
        else
            value = 5 - gWorld->active->id;

        break;

    case SOURCE_ACTIVE_ATTACK:
        /* the attack of a bro, -1 for an enemy */
        if (gWorld->active->id < 0)
            value = gWorld->active->attackIndex;
        else
            value = -1;

        break;

    case SOURCE_TARGET_SLOT:
        /* the slot of the target, or -1 when there is none */
        if (gWorld->active->body.target != NULL)
            value = gWorld->active->body.target->part->slot;
        else
            value = -1;

        break;

    case SOURCE_ACTIVE_SLOT:
        value = gWorld->active->slot;
        break;

    case SOURCE_BATTLE:
        value = gWorld->battle;
        break;

    /* what the player has chosen in the command ring */
    case SOURCE_CHOSEN_ENTRY:
        value = chosen_entry();
        break;

    case SOURCE_CHOSEN_LEVEL:
        value = chosen_bros_level();
        break;

    case SOURCE_ENEMY_STATE:
        value = gWorld->active->enemyState;
        break;

    case SOURCE_LANDED_ON:
        value = gWorld->landedOn;
        break;
    }

    set_var(vars, thread->thread.vars, &state->localFlags, &thread->localFlags, args[ARG_VAR], value);
    return 1;
}

/* The variable gets something about slot ARG_SLOT (enum SlotPlaceVar). */
u32 BattleScript::cmd_set_var_slot_place(BattleThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_WHAT,
        ARG_SLOT
    };

    s16 value;
    Actor *actor;

    /* where the slot is now, its id, its place in the layout, or its home */
    switch (args[ARG_WHAT])
    {
    case SLOT_VAR_X:
        actor = slot_actor(args[ARG_SLOT]);
        value = actor->pos.x / ONE_PIXEL;
        break;

    case SLOT_VAR_Y:
        actor = slot_actor(args[ARG_SLOT]);
        value = actor->pos.y / ONE_PIXEL;
        break;

    case SLOT_VAR_Z:
        actor = slot_actor(args[ARG_SLOT]);
        value = actor->pos.z / ONE_PIXEL;
        break;

    case SLOT_VAR_ID:
        value = gWorld->slots[args[ARG_SLOT]]->id;
        break;

    case SLOT_VAR_LAYOUT_X:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].x;
        break;

    case SLOT_VAR_LAYOUT_Y:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].y;
        break;

    case SLOT_VAR_LAYOUT_Z:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].z;
        break;

    /* the home place: the layout place plus the offset of the slot's setup */
    case SLOT_VAR_HOME_X:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].x +
                gWorld->slots[args[ARG_SLOT]]->setup->ofsX;
        break;

    case SLOT_VAR_HOME_Y:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].y +
                gWorld->slots[args[ARG_SLOT]]->setup->ofsY;
        break;

    case SLOT_VAR_HOME_Z:
        value = gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]].z +
                gWorld->slots[args[ARG_SLOT]]->setup->ofsZ;
        break;
    }

    set_var(vars, thread->thread.vars, &state->localFlags, &thread->localFlags, args[ARG_VAR], value);
    return 1;
}

/* Sets a value (enum SlotField) of slot ARG_SLOT; does nothing when the slot is out. */
u32 BattleScript::cmd_slot_set_stat(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_VALUE,
        ARG_FIELD
    };

    s32 field = args[ARG_FIELD];

    /* the coins of the battle are kept apart from the slots */
    if (field == SLOT_FIELD_BATTLE_COINS)
    {
        gWorld->coinGain = args[ARG_VALUE];
        return 1;
    }

    /* a slot that is out is left alone */
    ActorPart *slot = gWorld->slots[args[ARG_SLOT]];
    if (slot->body.side == SIDE_OUT)
        return 1;

    /* power and BP are only set for the bros */
    switch (field)
    {
    case SLOT_FIELD_HP:
        slot->hp = args[ARG_VALUE];
        break;

    case SLOT_FIELD_POW:
        if (slot->id < 0)
            slot->pow = args[ARG_VALUE];

        break;

    case SLOT_FIELD_SPEED:
        slot->speed = args[ARG_VALUE];
        break;

    case SLOT_FIELD_BP:
        if (slot->id < 0)
            slot->bp = args[ARG_VALUE];

        break;

    case SLOT_FIELD_DEFENSE:
        slot->def = args[ARG_VALUE];
        break;

    case SLOT_FIELD_WORK_0:
        slot->body.work[0] = args[ARG_VALUE];
        break;

    case SLOT_FIELD_WORK_1:
        slot->body.work[1] = args[ARG_VALUE];
        break;

    case SLOT_FIELD_WORK_2:
        slot->body.work[2] = args[ARG_VALUE];
        break;

    case SLOT_FIELD_TURNS:
        slot->turnCount = args[ARG_VALUE];
        break;

    case SLOT_FIELD_SIDE:
        slot->body.side = args[ARG_VALUE];
        break;

    case SLOT_FIELD_STATUS:
        status_inflict(slot, args[ARG_VALUE], 200, 0);
        break;
    }

    return 1;
}

/* Does something (args[1]: enum SlotExtra) with slot args[0]. */
u32 BattleScript::cmd_slot_effect_or_join(ScriptThread *thread, s32 *args)
{
    ActorPart *entry = gWorld->slots[*args++];
    Actor *obj = &entry->body;
    s32 mode = *args++;

    switch (mode)
    {
    case SLOT_SHOW_EFFECT:
        obj->noPoseNext = obj->noPose;
        obj->noPose = 1;
        effect_spawn_at(*args, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        break;

    case SLOT_JOIN_RINGS:
        part_rings_join(entry, gWorld->slots[*args]);
        break;

    case SLOT_SCALE_NEXT_HIT:
        entry->onceScale = *args;
        break;
    }

    return 1;
}

/* Ends what changed a stat (args[1]: enum ScaleStat) of slot args[0] and multiplies it by args[2] / 0x100
 * instead. */
u32 BattleScript::cmd_slot_scale_stat(ScriptThread *thread, s32 *args)
{
    ActorPart *battler = gWorld->slots[*args++];

    switch (*args++)
    {
    case SCALE_POW:
        battler->status &= ~STATUS_POW;
        status_change_pow(battler, *args, S32_MAX);
        break;

    case SCALE_DEF:
        battler->status &= ~STATUS_DEF;
        status_change_def(battler, *args, S32_MAX);
        break;

    case SCALE_SPEED:
        battler->status &= ~STATUS_SPEED;
        status_change_speed(battler, *args, S32_MAX);
        break;
    }

    return 1;
}

/* ==========================================================================
 * Starting and clearing threads, picking a slot
 * ========================================================================== */

/* Starts script pc in the main thread. */
void BattleScript::start_main(ScriptAddr pc)
{
    thread_start_script(&state->main.thread, pc, 0, SCRIPT_RUNNING, NO_CALLER);
}

/* Starts script pc in a part's thread, whatever it was doing. */
void BattleScript::start_part(u8 idx, ScriptAddr pc)
{
    s32 args[2];

    args[0] = THREAD_OF_PART;
    args[1] = pc;
    (&state->parts[idx].thread)->flags = 0;
    cmd_battle_start_thread(&state->main, args, idx);
}

/* Clears the threads of part idx and slot idx. */
void BattleScript::clear_slot(u8 idx)
{
    BattleThread *node = &state->parts[idx];

    gMemFill(0, node, sizeof *node);
    node = &state->slots[idx];
    gMemFill(0, node, sizeof *node);
}

/* Sets events until they are cleared. */
void BattleScript::set_events(u32 mask)
{
    state->vars[BATTLE_VAR_FLAGS - 16] |= mask;
}

/* A number over 8 stands for a random battler of a side: 15 for the bros, else the enemies */
static void pick_slot(s32 *slot)
{
    s32 target = *slot;

    if (target > 8)
    {
        s32 side = SIDE_ENEMY;

        if (target == 15)
            side = SIDE_HERO;

        s16 i = 0;
        s16 matches = 0;

        for (; i < 8; i++)
        {
            ActorPart *other = gWorld->slots[i];

            if (other != NULL && other->body.side == side)
            {
                matches++;
                if (rand_below(matches, mt19937_next()) == 0)
                    *slot = i;
            }
        }
    }
}

/* ==========================================================================
 * Attacks, defeats and placing the parts
 * ========================================================================== */

/* The slot of the thread attacks slot ARG_TARGET; above 8 it is a random one, with TARGET_RANDOM_BRO of the
 * bros, else of the enemies. Waits while the slot is busy (unless ARG_FLAGS has START_ATTACK_WHILE_BUSY) and,
 * with ARG_PICK_UP_FIRST, until a bro who is down has been picked up. */
u32 BattleScript::cmd_own_attack(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_TARGET,
        ARG_ATTACK,
        ARG_FLAGS,  /* START_ATTACK_* */
        ARG_WORK_0, /* for this and the next two: KEEP_VAR leaves the actor's own */
        ARG_WORK_1,
        ARG_WORK_2,
        ARG_PICK_UP_FIRST
    };

    /* the slot of this thread is the one that acts */
    gWorld->active = gWorld->slots[thread->slot];

    ActorPart *slot = gWorld->active;

    /* the slot is busy: this command runs again later, unless it does not matter */
    if ((args[ARG_FLAGS] & START_ATTACK_WHILE_BUSY) == 0 && slot->body.state != NULL)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    /* with ARG_PICK_UP_FIRST, a bro who is down is picked up first */
    if (args[ARG_PICK_UP_FIRST] != 0 && !gWorld->acted && gWorld->koState != KO_NONE && !gWorld->carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (gWorld->koState != KO_PICKING_UP)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->koState = KO_PICKING_UP;
        }

        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    /* a random battler is picked when the target number is above 8 */
    pick_slot(args);
    gWorld->acted = 1;

    /* bit 1 picks the attack that starts alone */
    if (args[ARG_FLAGS] & 2)
        enemy_start_attack_alone(&slot->body, &gWorld->slots[args[ARG_TARGET]]->body, args[ARG_ATTACK]);
    else
        enemy_start_attack(&slot->body, &gWorld->slots[args[ARG_TARGET]]->body, args[ARG_ATTACK]);

    /* bit 0: the thread waits until the attack is over */
    if (args[ARG_FLAGS] & 1)
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_ATTACK;
    if (args[ARG_WORK_0] > KEEP_VAR)
        slot->body.work[0] = args[ARG_WORK_0];
    if (args[ARG_WORK_1] > KEEP_VAR)
        slot->body.work[1] = args[ARG_WORK_1];
    if (args[ARG_WORK_2] > KEEP_VAR)
        slot->body.work[2] = args[ARG_WORK_2];

    /* the turn goes on with the attack after a short wait */
    if (gWorld->stateTask.fn != turn_run_action)
    {
        set_events(BATTLE_EVENT_ENEMY_ATTACK);
        gWorld->stateTask.timer = 10;
        gWorld->stateTask.fn = turn_resume_action;
    }

    return 0;
}

/* The same for slot args[0]; the other arguments follow. */
u32 BattleScript::cmd_slot_attack(ScriptThread *thread, s32 *args)
{
    ActorPart *slot = gWorld->active = gWorld->slots[*args++];

    /* the arguments after the slot */
    enum
    {
        ARG_TARGET,
        ARG_ATTACK,
        ARG_FLAGS,
        ARG_WORK_0, /* for this and the next two: KEEP_VAR leaves the actor's own */
        ARG_WORK_1,
        ARG_WORK_2,
        ARG_PICK_UP_FIRST
    };

    /* the slot is busy: this command runs again later */
    if ((args[ARG_FLAGS] & START_ATTACK_WHILE_BUSY) == 0 && slot->body.state != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    if (args[ARG_PICK_UP_FIRST] != 0 && !gWorld->acted && gWorld->koState != KO_NONE && !gWorld->carrying &&
        ((gWorld->heroes[0]->status | gWorld->heroes[1]->status) & STATUS_NO_TURN) == 0)
    {
        if (gWorld->koState != KO_PICKING_UP)
        {
            late_task_add(ko_pick_up_start, NULL);
            gWorld->koState = KO_PICKING_UP;
        }

        thread->pc = thread->cmdStart;
        return 0;
    }

    pick_slot(args);

    /* The actor attacks slot ARG_TARGET with attack ARG_ATTACK. ARG_FLAGS: bit 0 lets the thread wait for its
     * end, with bit 1 it is enemy_start_attack_alone. ARG_WORK_0 to ARG_WORK_2 are the first three words of
     * the attack's own values unless they are KEEP_VAR or less. */
    gWorld->acted = 1;

    if (args[ARG_FLAGS] & 2)
        enemy_start_attack_alone(&slot->body, &gWorld->slots[args[ARG_TARGET]]->body, args[ARG_ATTACK]);
    else
        enemy_start_attack(&slot->body, &gWorld->slots[args[ARG_TARGET]]->body, args[ARG_ATTACK]);

    if (args[ARG_FLAGS] & 1)
        thread->flags |= BATTLE_SCRIPT_WAIT_ATTACK;
    if (args[ARG_WORK_0] > KEEP_VAR)
        slot->body.work[0] = args[ARG_WORK_0];
    if (args[ARG_WORK_1] > KEEP_VAR)
        slot->body.work[1] = args[ARG_WORK_1];
    if (args[ARG_WORK_2] > KEEP_VAR)
        slot->body.work[2] = args[ARG_WORK_2];

    if (gWorld->stateTask.fn != turn_run_action)
    {
        set_events(BATTLE_EVENT_ENEMY_ATTACK);
        gWorld->stateTask.timer = 10;
        gWorld->stateTask.fn = turn_resume_action;
    }

    return 0;
}

/* args[0] picks what happens to slot args[1] (enum SlotRemove). Waits while it must not fall. */
u32 BattleScript::cmd_slot_remove(ScriptThread *thread, s32 *args)
{
    ActorPart *slot;
    ActorPart *home;

    /* the argument after the kind */
    enum
    {
        ARG_SLOT
    };

    /* the slot starts again, is defeated, is removed or leaves its group */
    switch (*args++)
    {
    case SLOT_STARTS_AGAIN:
        home = gWorld->slots[args[ARG_SLOT]];
        place_part_in_slot(args[ARG_SLOT], home->id, home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL,
                           home->homeZ / ONE_PIXEL, home->flip, 0);
        load_slot_effects(args[ARG_SLOT]);
        sprite_show(home->body.sprite);
        break;

    case SLOT_DEFEATED:
        slot = gWorld->slots[args[ARG_SLOT]];

        /* a slot that stays up is not defeated: the command runs again later */
        if (slot->staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        enemy_defeat(&slot->body);
        slot->status = 0;
        break;

    case SLOT_REMOVED:
        part_remove(gWorld->slots[args[ARG_SLOT]]);
        break;

    case SLOT_LEAVES_GROUP:
        slot = gWorld->slots[args[ARG_SLOT]];
        part_release(slot);
        part_leave_ring(slot);
        break;

    case SLOT_RELEASED:
        part_release(gWorld->slots[args[ARG_SLOT]]);
        break;

    case SLOT_GROUP_DEFEATED:
        slot = gWorld->slots[args[ARG_SLOT]];
        if (slot->staysUp)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        enemy_defeat_all_parts(&slot->body);
        slot->status = 0;
        break;
    }

    return 1;
}

/* Takes args[2] HP from slot args[0] or gives them back (args[1]: enum SlotHpChange) and shows the number. A slot
 * without HP is defeated; waits while it must not fall. */
u32 BattleScript::cmd_slot_change_hp(ScriptThread *thread, s32 *args)
{
    s32 amount;
    s32 kind;
    ActorPart *slot = gWorld->slots[*args++];
    s32 op = *args++;

    switch (op)
    {
    case SLOT_LOSES_HP:
        amount = *args;
        kind = POPUP_NORMAL;

        /* the HP runs out: the slot is defeated, unless it must stay up */
        if (slot->hp <= amount)
        {
            /* a slot that must stay up: the command is repeated later, so the thread waits */
            if (slot->staysUp)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }

            enemy_defeat(&slot->body);
            slot->hp = 0;
            slot->status = 0;
        }
        else
        {
            slot->hp -= amount;
        }

        break;

    case SLOT_GAINS_HP:
        amount = *args;
        kind = POPUP_HEALS;

        /* the HP given back stops at the maximum */
        if (slot->hp + amount > slot->maxHp)
            amount = slot->maxHp - slot->hp;

        slot->hp += amount;
        break;
    }

    /* the number is shown over the slot */
    actor_show_number(&slot->body, amount, kind, 0, 0, 0);
    return 1;
}

/* ARG_RESUME even: stops the actor whose turn it is and the object it uses, odd: they go on. */
u32 BattleScript::cmd_pause_active(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_RESUME
    };

    ActorPart *actor = gWorld->active;
    Actor *child = actor->body.child;

    switch (args[ARG_RESUME])
    {
    case 0:
    case 2:
        actor->body.paused = 1;

        /* the actor's sprite is held too */
        if (actor->body.sprite != NULL)
            actor->body.sprite->hold = 1;

        /* the object the actor uses (its child) is paused too */
        if (child != NULL)
        {
            child->paused = 1;
            if (child->sprite != NULL)
                child->sprite->hold = 1;
        }

        break;

    case 1:
    case 3:
        actor->body.paused = 0;
        if (actor->body.sprite != NULL)
            actor->body.sprite->hold = 0;

        if (child != NULL)
        {
            child->paused = 0;
            if (child->sprite != NULL)
                child->sprite->hold = 0;
        }

        break;
    }

    return 1;
}

/* args[1] >> 1 is the flag of slot ARG_SLOT (enum SlotHitFlag; SCRIPT_OWN_OBJECT: the slot of the thread), and bit 0 is
 * its value. */
u32 BattleScript::cmd_slot_set_hit_flags(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    s32 on;

    if (args[ARG_SLOT] == SCRIPT_OWN_OBJECT)
        args[ARG_SLOT] = thread->slot;

    ActorPart *slot = gWorld->slots[*args++];

    s32 arg = *args;
    s32 mode = arg >> 1;
    switch (mode)
    {
    case SLOT_TAKES_NO_DAMAGE:
        on = arg & 1;
        slot->body.noDamage = on;
        slot->body.noPopup = on;
        slot->body.noPopupNext = on;
        break;

    case SLOT_KEEPS_POSE:
        /* mode is 1 here, so this is the same bit */
        slot->body.noPose = arg & mode;
        slot->body.noPoseNext = arg & mode;
        break;
    }

    return 1;
}

/* args[0]: enum PlacePart */
u32 BattleScript::cmd_place_part(ScriptThread *thread, s32 *args)
{
    s32 value;
    ActorPart *home;

    /* the arguments after the kind, as PART_PUT_IN_SLOT and PART_LOAD_GRAPHICS have them */
    enum
    {
        ARG_PART,
        ARG_SLOT,
        ARG_PLACED_ANEW,
        ARG_GFX_PLACE = 0, /* one of three */
        ARG_GFX_PART
    };

    switch (*args++)
    {
    case PART_LOAD_GRAPHICS:
        if (args[ARG_GFX_PLACE] == 0)
            value = gWorld->gfxSizes.size0;
        else if (args[ARG_GFX_PLACE] == 1)
            value = gWorld->gfxSizes.size1;
        else
            value = gWorld->gfxSizes.size2;

        if (gWorld->partGfx[args[ARG_GFX_PLACE]] != NULL)
            sprite_block_free(gWorld->partGfx[args[ARG_GFX_PLACE]]);

        gWorld->partGfx[args[ARG_GFX_PLACE]] =
            sprite_load_tiles(gPartTemplates[args[ARG_GFX_PART]].setup->spriteId, value, -1, 1);
        break;

    case PART_DO_NOTHING:
        if (args[ARG_PART] >= 0)
            world_slot_cmd_nop();

        break;

    case PART_PUT_IN_SLOT:
        home = gWorld->slots[args[ARG_SLOT]];

        /* value: the place flag */
        place_part_in_slot(args[ARG_SLOT], args[ARG_PART], home->homeX / ONE_PIXEL, home->homeY / ONE_PIXEL,
                           home->homeZ / ONE_PIXEL, 1, value = args[ARG_PLACED_ANEW] == 0);
        load_slot_effects(args[ARG_SLOT]);
        break;
    }

    return 1;
}

/* ==========================================================================
 * Loading and swapping the parts
 * ========================================================================== */

/* args[0]: enum LoadOrSwap */
u32 BattleScript::cmd_load_or_swap_parts(ScriptThread *thread, s32 *args)
{
    ActorPart *a;
    ActorPart *b;
    ActorPart *obj;
    Sprite *spriteA;
    Sprite *spriteB;
    u32 activeA, activeB;
    s32 old;
    s32 pos;
    PartSetup *setup;
    PartTemplate *tmpl;

    /* the arguments after the kind */
    enum
    {
        ARG_FIRST, /* a slot, or the sprite or effect to load */
        ARG_SECOND /* a slot or a part */
    };

    /* loads the sprites or the effects, swaps two slots, or changes a slot's setup */
    switch (*args++)
    {
    case LOAD_SPRITE:
        load_sprite_tiles(args[ARG_FIRST]);
        load_sprite_tile_map(args[ARG_FIRST]);
        break;

    case LOAD_EFFECT:
        load_effect_sprites(args[ARG_FIRST]);
        load_effect_tile_maps(args[ARG_FIRST]);
        break;

    case SWAP_SLOTS:
        /* the two slots swap their setup, id, offsets, templates and sprites */
        a = gWorld->slots[args[ARG_FIRST]];
        b = gWorld->slots[args[ARG_SECOND]];
        setup = a->setup;
        a->setup = b->setup;

        b->setup = setup;
        old = a->id;
        a->id = b->id;
        b->id = old;

        old = a->body.ofsX;
        a->body.ofsX = b->body.ofsX;
        b->body.ofsX = old;

        old = a->body.ofsY;
        a->body.ofsY = b->body.ofsY;
        b->body.ofsY = old;

        old = a->body.ofsZ;
        a->body.ofsZ = b->body.ofsZ;
        b->body.ofsZ = old;

        tmpl = a->tmpl;
        a->tmpl = b->tmpl;
        b->tmpl = tmpl;

        spriteA = a->body.sprite;
        spriteB = b->body.sprite;
        a->body.sprite = spriteB;

        b->body.sprite = spriteA;
        activeA = spriteA->hidden;
        activeB = spriteB->hidden;

        if (activeA)
        {
            if (!activeB)
                sprite_set_action(&b->body, REST_ACTION, OWN_SPRITE, 0);
        }
        else if (activeB)
        {
            sprite_hide(spriteA);
        }

        if (activeB)
        {
            if (!activeA)
                sprite_set_action(&a->body, REST_ACTION, OWN_SPRITE, 0);
        }
        else if (activeA)
        {
            sprite_hide(spriteB);
        }

        /* the positions are swapped as well */
        pos = a->body.pos.x;
        a->body.pos.x = b->body.pos.x;
        b->body.pos.x = pos;

        pos = a->body.pos.y;
        a->body.pos.y = b->body.pos.y;
        b->body.pos.y = pos;

        pos = a->body.pos.z;
        a->body.pos.z = b->body.pos.z;
        b->body.pos.z = pos;
        break;

    case CHANGE_SETUP:
        /* the slot gets the setup of a part template, with its offsets */
        obj = gWorld->slots[args[ARG_FIRST]];
        obj->setup = gPartTemplates[args[ARG_SECOND]].setup;
        obj->body.ofsX = obj->setup->ofsX;
        obj->body.ofsY = obj->setup->ofsY;
        obj->body.ofsZ = obj->setup->ofsZ;
        break;
    }

    return 1;
}

/* Slot args[0] gets the damage the thread's slot has got, shown as far from it as here. */
u32 BattleScript::cmd_own_pass_damage(BattleThread *thread, s32 *args)
{
    u8 srcIdx;

    if (state->curThread <= 6)
        srcIdx = thread->slot;
    else
        srcIdx = state->curThread - 7;

    Actor *dst = &gWorld->slots[*args]->body;
    Actor *src = &gWorld->slots[srcIdx]->body;

    dst->attacker = src->attacker;
    dst->hitEffect = src->hitEffect;
    dst->damage = src->damage;
    dst->popupX = src->popupX + (dst->baseX - src->baseX) / ONE_PIXEL;
    dst->popupY = src->popupY + (dst->baseY - src->baseY) / ONE_PIXEL;
    dst->popupZ = src->popupZ + (dst->baseZ - src->baseZ) / ONE_PIXEL;
    dst->attacker = NULL;
    return 1;
}

/* ==========================================================================
 * The screen: shake, scroll and menu
 * ========================================================================== */

/* Arguments: 1 for up and down, the frames of the shake (its sign is dropped), how far it goes, the number
 * of swings. */
u32 BattleScript::cmd_battle_start_shake(ScriptThread *thread, s32 *args)
{
    state->shakeVertical = *args++;

    /* the arguments that are left at first */
    enum
    {
        ARG_TIME,
        ARG_AMPLITUDE
    };

    if (args[ARG_TIME] < 0)
        args[ARG_TIME] = -args[ARG_TIME];

    state->shakeTimer = state->shakePeriod = args[ARG_TIME] / args[ARG_AMPLITUDE];
    args++;
    state->shakeAmp = *args++;
    state->shakeSwings = *args;
    state->shakeStop = 2;
    return 1;
}

/* Scrolls the camera ARG_DISTANCE pixels in a direction (enum Dir8). With ARG_HOLD nothing else happens in
 * the thread meanwhile. */
u32 BattleScript::cmd_scroll_in_direction(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_DIR,
        ARG_DISTANCE,
        ARG_SPEED,
        ARG_HOLD
    };

    s32 scaled = gSqrt(2 * 16 * 16) * args[ARG_DISTANCE];
    s32 diagonal = scaled / 32;

    gWorld->scrollDY = 0;
    gWorld->scrollDX = 0;

    /* the direction: a diagonal moves the camera both ways */
    switch (args[ARG_DIR])
    {
    case DIR8_UP:
        gWorld->scrollDY = -args[ARG_DISTANCE];
        break;

    case DIR8_UP_RIGHT:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = -diagonal;
        break;

    case DIR8_RIGHT:
        gWorld->scrollDX = args[ARG_DISTANCE];
        break;

    case DIR8_DOWN_RIGHT:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = diagonal;
        break;

    case DIR8_DOWN:
        gWorld->scrollDY = args[ARG_DISTANCE];
        break;

    case DIR8_DOWN_LEFT:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = diagonal;
        break;

    case DIR8_LEFT:
        gWorld->scrollDX = -args[ARG_DISTANCE];
        break;

    case DIR8_UP_LEFT:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    }

    /* the camera starts from here; the speed is the low bits with bit 6, else the number times 16 */
    gWorld->scrollStartX = gWorld->battleMap->camera_x();
    gWorld->scrollStartY = gWorld->battleMap->camera_y();
    gWorld->scrollSpeed =
        (args[ARG_SPEED] & ARG_FRACTION) ? (args[ARG_SPEED] & ARG_FRACTION_MASK) : args[ARG_SPEED] << 4;
    gWorld->scrollProgress = 0;

    thread->flags =
        thread->flags | (args[ARG_HOLD] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL);
    return 0;
}

/* Scrolls the camera by (args[0], -args[1]) pixels at speed args[2]. With args[3] nothing else happens in the
 * thread meanwhile. */
u32 BattleScript::cmd_scroll(ScriptThread *thread, s32 *args)
{
    gWorld->scrollStartX = gWorld->battleMap->camera_x();
    gWorld->scrollStartY = gWorld->battleMap->camera_y();
    gWorld->scrollDX = *args++;
    gWorld->scrollDY = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_SPEED,
        ARG_HOLD
    };

    gWorld->scrollSpeed =
        (args[ARG_SPEED] & ARG_FRACTION) ? (args[ARG_SPEED] & ARG_FRACTION_MASK) : args[ARG_SPEED] << 4;
    gWorld->scrollProgress = 0;

    thread->flags =
        thread->flags | (args[ARG_HOLD] ? (SCRIPT_WAIT_SCROLL | BATTLE_SCRIPT_HOLD) : SCRIPT_WAIT_SCROLL);
    return 0;
}

/* args[0]: enum MenuOrFade. Bit 0 clear: the menu opens. Set: the screen fades to black (bit 1: white) and
 * its palettes are kept, or, when no bro is left and bit 2 is clear, the game is over. */
u32 BattleScript::cmd_open_menu_or_fade(ScriptThread *thread, s32 *args)
{
    u32 flags = *args;

    if ((flags & 1) != 0)
    {
        /* a bro is left, or bit 2 is set: the screen fades, otherwise the game is over */
        if ((flags & 4) != 0 || gWorld->heroesLeft != 0)
        {
            s32 color;

            MEM_COPY(BG_PALETTE(0), gWorkBuf->savedPalettes, PLTT_SIZE);
            gWorld->fadedOut = 1;
            PaletteFader *fader = gWorld->fader;

            /* bit 1: the fade goes to white, otherwise to black */
            if ((*args & 2) != 0)
                color = RGB_WHITE;
            else
                color = 0;

            fader->fade_start(PALETTE_FADE_OUT, color, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
        }
        else
        {
            game_over_start();
        }
    }
    else
    {
        gWorld->menuOpen = 1;
    }

    return 1;
}

/* args[0]: enum TurnCmd */
u32 BattleScript::cmd_turn(ScriptThread *thread, s32 *args)
{
    switch (*args)
    {
    case TURN_FORGET_TARGETS:
        gWorld->lastTarget[0] = gWorld->lastTarget[1] = NO_LAST_TARGET;
        break;

    case TURN_START_ACTION:
        /* the turn starts: the command ring closes and the hints slide out */
        command_ring_close(gWorld->commandRing);
        cursor_release();
        info_line_start_slide_out();
        hint_window_start_slide_out();
        sprite_set_action(&gWorld->active->body, HERO_STAND, SAME_SPRITE, 0);
        gWorld->command = NOT_PICKED;

        /* the bros who are alive walk back home */
        for (s32 i = 0; i < 2; i++)
        {
            ActorPart *fig = gWorld->heroes[i];

            if (fig != NULL && fig->hp != 0)
                actor_walk_home(&fig->body);
        }

        /* then the action of the turn runs */
        gWorld->stateTask.fn = turn_run_action;
        break;

    case TURN_FREE_KEYS:
        gWorld->blockedKeys = 0;
        gWorld->blocksKeys = 0;
        break;
    }

    return 1;
}

/* ==========================================================================
 * Speech boxes and emotes beside the slots
 * ========================================================================== */

/* Shows a text in a speech box beside slot ARG_SLOT. */
u32 BattleScript::cmd_slot_speech_box(TextLayer *unused, ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_BOX,
        ARG_SLOT,
        /* low byte: the height's index in gTextBoxHeights, high byte: the width, 0: that of the text */
        ARG_SIZE,
        ARG_STYLE, /* the frame, the tail and the side */
        ARG_SOUND,
        ARG_TEXTS
    };

    s32 left;
    s32 top;

    /* the box goes beside the slot, starting from the slot's place on the screen */
    slot_screen_pos(args[ARG_SLOT], &left, &top, NULL);
    s16 height = slot_actor(args[ARG_SLOT])->ofsZ;
    s16 tailX = left;
    u8 rows = gTextBoxHeights[args[ARG_SIZE] & 0xFF];

    /* the flags come from ARG_STYLE: the side, the tail and its slant */
    u16 flags =
        (args[ARG_STYLE] & 0x1F) | ((args[ARG_STYLE] << 1) & 0x3C0) | ((args[ARG_STYLE] << 2) & 0x800);

    /* with low bits 2 the box has at least four rows, and an even number of them */
    if ((flags & 3) == 2)
    {
        if (rows <= 3)
            rows = 4;
        else
            rows = (rows + 1) & ~1;
    }

    /* no side given: above the slot, or below it when there is no room above */
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        s32 side = 2;

        if (top - height - (s16)(rows + 3) * 8 < 0)
            side = 1;
        flags |= (side << 8) & SPEECH_BOX_SIDE;
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        /* Moves the tail's root for a slanted tail. */
        s16 dx = (flags & SPEECH_BOX_TAIL_LEFT) ? -24 : 24;

        tailX += dx;
    }

    u16 cols;
    u8 width;
    s32 boxLeft;
    s32 tailOfs;

    /* above the slot: the box moves up by its height, the slot's height and a gap */
    if ((flags & SPEECH_BOX_SIDE) == SPEECH_BOX_ABOVE)
        top -= (rows + 2) * 8 + height + 13;
    else
        top -= 2;

    /* off the top edge: the box sits at the top, or at 16 when it goes below */
    if (top < 0)
    {
        top = 0;

        if (flags & SPEECH_BOX_BELOW)
        {
            top = 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }
    else if (top + rows * 8 + 20 >= SCREEN_HEIGHT)
    {
        top = 144 - rows * 8;

        if (flags & SPEECH_BOX_ABOVE)
        {
            top -= 16;
            flags |= SPEECH_BOX_TAIL_SLANTED;
        }
    }

    /* the width is in ARG_SIZE, else it comes from the length of the text */
    cols = (args[ARG_SIZE] >> 8) & 0xFF;
    if (cols == 0)
        cols = (bgText->lang_text_size(args[ARG_TEXTS]) >> 16) & 0xFF;

    if ((flags & 3) == 2)
    {
        cols = ((cols + 2) / 3) * 3;
        if (cols & 1)
            left += 4;
    }

    width = cols;
    if (width == 0)
    {
        cols = 2;
        width = 2;
    }

    /* off the left or right edge: the tail is moved to that edge */
    if (left < 0)
    {
        tailX = 32;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
    }
    else if (left >= SCREEN_WIDTH)
    {
        tailX = 208;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
    }

    /* the box is moved next to the tail, on its side */
    left -= cols * 4 + 16;
    if (left + 24 > tailX)
        left = tailX - 24;
    else if (left + cols * 8 + 8 < tailX)
        left = tailX - (cols * 8 + 8);

    /* the tail is at the left edge: the box is kept on the screen */
    if (tailX < 24)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && (flags & SPEECH_BOX_TAIL_LEFT))
            tailX += 48;
        else
            tailX = 24;

        left = 0;
        flags = (flags & ~SPEECH_BOX_TAIL_LEFT) | SPEECH_BOX_TAIL_SLANTED;
        if (left < tailX - cols * 2 - 24)
            left = tailX - cols * 2 - 24;
    }
    else if (tailX >= 216)
    {
        if ((flags & SPEECH_BOX_TAIL_SLANTED) && !(flags & SPEECH_BOX_TAIL_LEFT))
            tailX -= 48;
        else
            tailX = 216;

        left = 208 - cols * 8;
        flags |= SPEECH_BOX_TAIL_SLANTED | SPEECH_BOX_TAIL_LEFT;
        if (left > tailX - 24)
            left = tailX - 24;
    }

    if (left < 0)
    {
        if ((flags & 3) == 2)
            left = tailX % 8;
        else
            left = 0;
    }
    else
    {
        s32 right = cols << 3;

        /* the box would run off the right edge: it is moved left */
        if (left + right + 32 > 240)
        {
            s32 maxX;

            right = 208 - right;

            if ((flags & 3) == 2)
                maxX = right + ((tailX % 8) - 8);
            else
                maxX = right;

            left = maxX;
        }
    }

    /* the box opens with its tail at this offset from its left edge */
    boxLeft = left;
    tailOfs = tailX - boxLeft;
    flags -= SPEECH_BOX_BELOW;
    text_box_open(bgText, args[ARG_BOX], boxLeft, top, width, rows, tailOfs, flags, args[ARG_SOUND],
                  args[ARG_TEXTS]);
    return 1;
}

/* Shows emote ARG_EMOTE at (ARG_X, ARG_Y) for ARG_TIME frames (EMOTE_USUAL_TIME: as long as usual), with
 * ARG_FOLLOW above slot ARG_SLOT. */
u32 BattleScript::cmd_battle_show_emote(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_EMOTE,
        ARG_FOLLOW,
        ARG_X,
        ARG_Y,
        ARG_TIME
    };

    s32 offsetY = 0;
    s32 offsetX = 0;

    if (args[ARG_FOLLOW] != 0)
    {
        slot_screen_pos(args[ARG_SLOT], &offsetX, &offsetY, NULL);
        offsetY -= slot_actor(args[ARG_SLOT])->ofsZ;
    }

    if (args[ARG_TIME] == EMOTE_USUAL_TIME)
        args[ARG_TIME] = gEmoteDurations[args[ARG_EMOTE]];

    u8 slot = emotes->show(args[ARG_SLOT], args[ARG_EMOTE], args[ARG_FOLLOW], args[ARG_X], args[ARG_Y],
                           args[ARG_TIME]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        Emote *entry = &emotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        emotes->place(slot);
    }

    return 1;
}

/* Keeps the sprite, the action and the flip of a slot for BattleScript::slot_restore_anim. */
void BattleScript::slot_save_anim(s16 idx)
{
    Actor *obj = slot_actor(idx);

    if (obj->sprite != NULL)
    {
        obj->returnSprite = obj->sprite->spriteId | ((obj->sprite->bank + 1) << 12);
        obj->returnAction = obj->sprite->anim;
        if (idx <= 7)
            obj->savedFlip = gWorld->slots[idx]->flip;
    }
}

void BattleScript::slot_restore_anim(s16 idx)
{
    Actor *obj = slot_actor(idx);

    if (idx <= 7)
        gWorld->slots[idx]->flip = obj->savedFlip;

    if (obj->sprite != NULL)
    {
        obj->sprite->flipX = obj->savedFlip;
        sprite_set_action(obj, obj->returnAction, obj->returnSprite, 0);
        obj->returnAction = 0;
        obj->returnSprite = 0;
    }
}

/* Goes to a frame of the slot's animation without losing its flip, depth and callback. */
void BattleScript::slot_set_frame(s16 idx, s16 frame)
{
    Actor *obj = slot_actor(idx);
    Sprite *sprite = obj->sprite;

    if (sprite != NULL)
    {
        u8 flip = sprite->flipX;
        u16 depth = sprite->depth;
        SpriteCallback callback = sprite->callback;
        s32 callbackArg = sprite->callbackArg;
        u8 callAlways = sprite->callAlways;

        sprite_set_anim(sprite, sprite->anim, frame, NULL, 0);
        sprite->flipX = flip;
        sprite->depth = depth;
        sprite->callback = callback;
        sprite->callbackArg = callbackArg;
        sprite->callAlways = callAlways;
    }
}

/* Sets how the slot moves next: `value` is its speed (see ARG_FRACTION; 0: its walking speed) or the
 * number of frames. */
void BattleScript::slot_set_speed_or_time(s16 idx, s32 value, u8 isSpeed)
{
    Actor *obj = slot_actor(idx);

    if (isSpeed != 0)
    {
        if ((value & ARG_FRACTION) != 0)
            obj->motionSpeed = (value & ARG_FRACTION_MASK) << 4;
        else if (value != 0)
            obj->motionSpeed = value * ONE_PIXEL;
        else
            obj->motionSpeed = obj->baseSpeed;

        obj->motionStart = 0;
    }
    else
    {
        slot_set_move_time(idx, value);
    }
}

/* ==========================================================================
 * Reading the values of a slot
 * ========================================================================== */

/* A value of a slot (enum SlotField), or -1 if it has none of that kind. */
s32 BattleScript::slot_get_value(s16 slotIdx, s32 field)
{
    s32 id = gWorld->slots[slotIdx]->id; /* below 0: a bro */
    ActorPart *slot = gWorld->slots[slotIdx];

    /* the fields every slot has; power and BP are only there for the bros */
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
        return slot->body.work[0];

    case SLOT_FIELD_WORK_1:
        return slot->body.work[1];

    case SLOT_FIELD_WORK_2:
        return slot->body.work[2];

    case SLOT_FIELD_TURNS:
        return slot->turnCount;

    case SLOT_FIELD_SIDE:
        return slot->body.side;

    case SLOT_FIELD_ACTIVE:
        if (IN_PLAY(&slot->body))
            return 1;

        return 0;

    case SLOT_FIELD_STAYS_UP:
        return slot->staysUp;

    case SLOT_FIELD_HAD_TURN:
        return slot->hadTurn;

    default:
        /* the bros' stats come from the party, the enemies' from their template */
        if (id < 0)
        {
            BroStats *bro = gParty->bros - id - 1;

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
            /* an enemy's numbers are in its template */
            PartTemplate *enemy = &gWorkBuf->templates[slotIdx];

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
u32 BattleScript::chosen_entry()
{
    if (gWorld->commandRing == NULL)
        return -1;

    Actor *entry = gWorld->commandBlocks[gWorld->commandRing->index];
    if (entry == NULL)
        return -1;

    if (gWorld->active->body.target != NULL)
    {
        if (gWorld->stateTask.fn != turn_choose_target)
            return -1;

        return gWorld->active->body.target->part->slot + 17;
    }

    if (entry->work[ICON_KIND] == COMMAND_BACK)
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
u32 BattleScript::chosen_bros_level()
{
    if (gWorld->commandRing == NULL)
        return -1;

    Actor *entry = gWorld->commandBlocks[gWorld->commandRing->index];
    if (entry == NULL)
        return -1;

    if (gWorld->active->body.target != NULL)
    {
        if (gWorld->stateTask.fn != turn_choose_target)
            return -1;

        return gWorld->active->body.target->part->slot + 17;
    }

    if (entry->work[ICON_KIND] == COMMAND_BACK)
        return 16;
    if ((gWorld->brosCursor & CURSOR_AWAY) == 0)
        return gWorld->brosLevel;

    return -1;
}

/* Changes how many of thing `id` (enum Goods << 7 | its number) the party has. Returns whether that
 * worked. */
u32 battle_change_goods(u16 id, u16 amount)
{
    u8 *addr;
    s8 changed = false;

    switch (id >> 7)
    {
    case GOODS_BADGE:
        addr = &gParty->badgeCount[id & GOODS_ROW_MASK];
        break;
    case GOODS_PANTS:
        addr = &gParty->pantsCount[id & GOODS_ROW_MASK];
        break;
    case GOODS_BEAN:
        addr = &gParty->beans[id & GOODS_ROW_MASK];
        break;
    case GOODS_ACCESSORY:
        addr = &gParty->accessoryCount[id & GOODS_ROW_MASK];
        break;
    case GOODS_ITEM:
        return battle_change_item_count(id, amount);
    case GOODS_KEY_ITEM:
        return changed; /* the battle leaves them alone */
    }

    s16 count = (*addr == ITEM_NEVER_HAD) ? 0 : *addr;

    s16 delta = amount;
    if (delta > 0)
    {
        count += delta;
        party_give(id >> 7, id & GOODS_ROW_MASK, amount);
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

/* ==========================================================================
 * Items, beaten enemies and the battle's events
 * ========================================================================== */

/* Changes how many of item `index` the party has, at most 99, and keeps the list of items in the battle menu
 * sorted. Returns 0 if there is none to take away. */
u32 battle_change_item_count(u8 index, s16 amount)
{
    /* the battle menu keeps its items as a sorted list */
    u8 *entry = gWorld->items;
    u8 *counters = gParty->items;
    s16 left = gWorld->itemCount;

    for (; left != 0; left--, entry++)
    {
        if (*entry == index)
        {
            break;
        }
    }

    /* more of the item: a new entry goes into the sorted list if it is not there */
    if (amount > 0)
    {
        u8 *counter = counters + index;

        /* not in the list yet: it goes in after the items with smaller numbers */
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

        /* the party keeps at most 99 of one item */
        if (*counter + amount > MAX_ITEMS)
        {
            amount = MAX_ITEMS - *counter;
        }

        party_give(GOODS_ITEM, index, amount);

        /* an item with no icon gives both heroes mushroom luck */
        if (gItemTable[index].icon == 0)
        {
            hero_add_mushroom_luck(gWorld->heroes[0]);
            hero_add_mushroom_luck(gWorld->heroes[1]);
        }

        return 1;
    }

    /* taking away: the count goes down, and at zero the item leaves the list */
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
            hero_add_mushroom_luck(gWorld->heroes[0]);
            hero_add_mushroom_luck(gWorld->heroes[1]);
        }

        return 1;
    }

    return 0;
}

/* Adds the experience and coins of a beaten enemy to what the battle gives and counts its kind. */
static void battle_count_beaten(ActorPart *slot)
{
    s32 i;

    if (slot->tmpl == NULL)
        return;

    gWorld->expGain += slot->tmpl->exp;
    gWorld->coinGain += slot->tmpl->coins;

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

void BattleScript::clear_events(u32 mask)
{
    state->vars[BATTLE_VAR_FLAGS - 16] &= ~mask;
}

/* Sets events (bits of BATTLE_VAR_FLAGS) for one frame. */
void BattleScript::raise_events(u32 mask)
{
    set_events(mask);
    state->flagsToClear |= mask;
}

void BattleScript::set_enemies_left(u8 value)
{
    state->vars[BATTLE_VAR_ENEMIES_LEFT - 16] = value;
}

void BattleScript::set_slot_var(u8 value)
{
    state->vars[BATTLE_VAR_SLOT - 16] = value;
}

/* Not used. */
void BattleScript::set_var_49(u8 value)
{
    state->vars[BATTLE_VAR_49 - 16] = value;
}

/* The flags of a part's thread: 0 when it runs no script. */
u16 BattleScript::part_flags(u8 idx)
{
    BattleThread *part = &state->main + idx;

    return part[BATTLE_THREAD_PARTS].thread.flags;
}

/* Makes text idx with its own VRAM region for tiles and returns the heap of that region. */
TileHeap *BattleScript::create_text(u8 idx, u32 regionBase, u32 regionSize, u32 recordCount)
{
    texts[idx] = new (HEAP_IWRAM, "ABMW", false) TextLayer(regionBase, regionSize, recordCount);
    return texts[idx]->get_heap();
}

/* Shows text idx on a BG layer, where the scripts' text boxes then are, sets up the on-screen timer and
 * makes the emotes. */
void BattleScript::init_text_layer(u8 idx, u8 layer, u8 pal, u16 *gfx, u16 bgArg, u16 timerTile,
                                   u8 timerPalette)
{
    BattleScriptState *state = this->state;

    gScreenTimer->tile = timerTile;
    gScreenTimer->palette = timerPalette;
    bgText = texts[idx];
    bgText->set_bg(layer, pal, gfx, 2, bgArg, &state->vars[VAR_TEXT_NUMBER - 16], NULL, NULL);
    emotes = new (HEAP_IWRAM, "ABBW", false) BattleEmotes();
}

/* ==========================================================================
 * Waits and the running of the threads
 * ========================================================================== */

/* BATTLE_SCRIPT_WAIT_SLOT: the wait is over when the linked slot's animation is. */
void BattleScript::check_slot(BattleThread *node)
{
    if (((&state->slots[node->linkedSlot].thread)->flags & SCRIPT_WAIT_ANIM) == 0)
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_SLOT;
}

/* BATTLE_SCRIPT_WAIT_ATTACK: the wait is over when the battle says that the attack is. */
void BattleScript::check_attack(BattleThread *node)
{
    if (state->vars[BATTLE_VAR_FLAGS - 16] & BATTLE_EVENT_ENEMY_ATTACK_OVER)
        node->thread.flags &= ~BATTLE_SCRIPT_WAIT_ATTACK;
}

/* BATTLE_SCRIPT_WAIT_LEVEL: the wait is over when no other part is busy and none waits at a lower level. Of
 * those at the same level the first goes on first. */
void BattleScript::check_level(BattleThread *node, u8 idx)
{
    BattleThread *part = state->parts;
    u32 canClear = 1;

    for (s32 i = 0; i <= 5; i++, part++)
    {
        if (part != node)
        {
            if (part->thread.flags & BATTLE_SCRIPT_WAIT_LEVEL)
            {
                s32 nodeLevel = node->level;
                s32 partLevel = part->level;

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

/* SCRIPT_WAIT_MOVE: the wait is over when the actor of the slot has arrived. */
void BattleScript::check_move(BattleThread *thread, u8 slot)
{
    Actor *actor = slot <= 7 ? &gWorld->slots[slot]->body : gWorkBuf->fixedObjs + slot - 8;

    if (actor->motionLeft == 0)
        thread->thread.flags &= ~SCRIPT_WAIT_MOVE;
}

/* Runs the commands of a thread until its script ends or waits. Returns false when it has no script. */
bool BattleScript::run_thread(BattleThread *node)
{
    if (!(node->thread.flags & SCRIPT_RUNNING))
        return false;

    while (!next_command(node))
    {
        s32 args[13];

        script_fetch_command(&node->thread, args, gGameVars, state->vars, &state->localFlags,
                             &node->localFlags);
        if (run_command(node, args) == 0)
            return true;
    }

    return true;
}

/* Pauses the script of slot ARG_SLOT or lets it go on. */
u32 BattleScript::cmd_pause_slot_script(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_PAUSE, /* enum PauseCmd */
        ARG_SLOT
    };

    ScriptThread *slotThread = &(&state->main + args[ARG_SLOT])[BATTLE_THREAD_SLOTS].thread;

    switch (args[ARG_PAUSE])
    {
    case PAUSE_START:
        slotThread->flags |= SCRIPT_PAUSED;
        break;
    case PAUSE_END:
        slotThread->flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}

/* Waits while a script that thread `caller` started runs in slot ARG_SLOT (ARG_ANY = 0) or in any slot
 * (1). */
u32 BattleScript::cmd_wait_slot_script(ScriptThread *thread, s32 *args, u8 caller)
{
    enum
    {
        ARG_ANY,
        ARG_SLOT
    };

    BattleThread *node = state->slots;
    u32 count = 16;

    if (args[ARG_ANY] == 0)
    {
        node += args[ARG_SLOT];
        count = 1;
    }

    for (s16 remaining = count; remaining > 0; remaining--, node++)
    {
        if ((node->thread.flags & SCRIPT_RUNNING) != 0 && node->thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* Ends the script of slot ARG_SLOT. */
u32 BattleScript::cmd_stop_slot_script(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    ScriptThread *slotThread = &(&state->main + args[ARG_SLOT])[BATTLE_THREAD_SLOTS].thread;

    slotThread->flags = 0;
    slotThread->pc = slotThread->end;
    return 1;
}

/* Starts script args[1] in the main thread or in that of part `slot` if it is idle (args[0]: enum
 * BattleThreadOwner). */
u32 BattleScript::cmd_battle_start_thread(BattleThread *unused, s32 *args, u8 slot)
{
    BattleThread *part;

    switch (*args++)
    {
    case THREAD_OF_BATTLE:
        part = &state->main;
        thread_start_script(&part->thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case THREAD_OF_PART:
        if (slot <= 5)
        {
            part = &state->parts[slot];
            if (!(part->thread.flags & SCRIPT_RUNNING))
            {
                thread_start_script(&part->thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
                part->slot = slot;
            }
        }

        break;
    }

    return 1;
}

/* Ends the script of the main thread or of part args[1] (args[0]: enum BattleThreadOwner), or its own (any other
 * number). */
u32 BattleScript::cmd_battle_stop_thread(BattleThread *node, s32 *args)
{
    BattleThread *part;
    u8 id;

    switch (*args++)
    {
    case THREAD_OF_BATTLE:
        part = &state->main;
        break;

    case THREAD_OF_PART:
        id = *args + 1;
        part = &state->main + id;
        break;

    default:
        part = node;
        break;
    }

    part->thread.end = part->thread.pc;
    part->thread.flags = SCRIPT_RUNNING;

    for (s16 count = 23; count > 0; count--)
    {
    }

    return 1;
}

/* Jumps to args[1] if the main thread or that of part args[2] runs (args[0]: enum BattleThreadOwner). */
u32 BattleScript::cmd_battle_branch_if_thread_runs(BattleThread *thread, s32 *args)
{
    u32 sel = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_PC,
        ARG_PART
    };

    BattleThread *part;

    switch (sel)
    {
    case THREAD_OF_BATTLE:
        part = &state->main;
        break;
    case THREAD_OF_PART:
        part = &state->parts[args[ARG_PART]];
        break;
    }

    if (part->thread.flags & SCRIPT_RUNNING)
        thread->thread.pc = args[ARG_PC];

    return 1;
}

/* Sets variable ARG_VAR to whether the main thread or that of part ARG_PART runs. */
u32 BattleScript::cmd_battle_set_var_thread_runs(BattleThread *node, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_THREAD, /* enum BattleThreadOwner */
        ARG_PART
    };

    BattleThread *part;

    switch (args[ARG_THREAD])
    {
    case THREAD_OF_BATTLE:
        part = &state->main;
        break;
    case THREAD_OF_PART:
        part = &state->parts[args[ARG_PART]];
        break;
    }

    set_var(vars, node->thread.vars, &state->localFlags, &node->localFlags, args[ARG_VAR],
            part->thread.flags & SCRIPT_RUNNING);
    return 1;
}

/* ScriptCommands::cmd_return; ARG_SCRIPT_OVER != 0 also tells the turn that the script is over. */
u8 BattleScript::cmd_battle_return(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SCRIPT_OVER
    };

    if (args[ARG_SCRIPT_OVER] != 0)
        gWorld->scriptOver = 1;

    return cmd_return(thread);
}

/* Jumps to args[3] if whether thread args[0] + 1 is busy is args[2]. args[1] is always 0. */
u32 BattleScript::cmd_branch_if_thread_busy(BattleThread *thread, s32 *args)
{
    u8 id = *args++ + 1;
    u32 mode = *args++;

    /* the arguments that are left */
    enum
    {
        ARG_EXPECT,
        ARG_PC
    };

    u32 busy;

    if (mode == 0)
    {
        BattleThread *threads = &state->main;

        threads += id;
        busy = (threads->thread.flags & BATTLE_SCRIPT_BUSY) != 0;
    }

    if (busy != args[ARG_EXPECT])
        return 1;

    thread->thread.pc = args[ARG_PC];
    return 1;
}

/* Waits while something goes on (enum WaitBattle). */
u32 BattleScript::cmd_wait_battle(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_WAIT
    };

    u32 busy;

    switch (args[ARG_WAIT])
    {
    case WAIT_TASKS:
        busy = (u32)gWorld->blockingTasks;
        break;

    case WAIT_DAMAGE_NUMBERS:
        busy = gWorld->popupBusy;
        gWorld->popupBusy = 0;
        break;

    case WAIT_PERFECT_SIGN:
        busy = gWorld->perfect;
        break;
    }

    if (busy != 0)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    return 1;
}

/* The own actor walks off in a direction (ScriptCommands::direction_offset) and the thread waits until it
 * is there. ARG_SPEED_OR_TIME is its speed if ARG_MODE is 1, else the time it takes. */
u32 BattleScript::cmd_own_move_in_direction(BattleThread *node, s32 *args)
{
    enum
    {
        ARG_DIR,
        ARG_DISTANCE,
        ARG_IN_CELLS,
        ARG_MODE,
        ARG_SPEED_OR_TIME
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    s32 posX, posY, posZ;

    direction_offset(args, &posX, &posY, &posZ);
    slot_set_speed_or_time(slot, args[ARG_SPEED_OR_TIME], (args[ARG_MODE] & 3) == 1);
    slot_set_target(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    node->thread.flags |= SCRIPT_WAIT_MOVE;
    return 0;
}

/* Jumps to ARG_PC unless whether the actor of slot ARG_SLOT stands still is ARG_EXPECT. */
u32 BattleScript::cmd_branch_if_slot_still(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_EXPECT,
        ARG_PC
    };

    u32 still = 0;

    if (slot_actor(args[ARG_SLOT])->dhStep == 0)
        still = 1;
    if (still != args[ARG_EXPECT])
        thread->thread.pc = args[ARG_PC];

    return 1;
}

/* Puts the own actor at slot ARG_TARGET. */
u32 BattleScript::cmd_own_place_at_slot(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_TARGET
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    s16 x, y, z;

    slot_read_pos(args[ARG_TARGET], &x, &y, &z);
    slot_set_pos_abs(slot, x, y, z);
    return 0;
}

/* Puts the own actor at slot ARG_TARGET plus an offset. */
u32 BattleScript::cmd_own_place_near_slot(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_TARGET,
        ARG_OFS_X,
        ARG_OFS_Y,
        ARG_OFS_Z
    };

    u8 slot = state->curThread - (state->curThread <= 6 ? BATTLE_THREAD_PARTS : BATTLE_THREAD_SLOTS);
    s16 curX, curY, curZ;

    slot_read_pos(args[ARG_TARGET], &curX, &curY, &curZ);
    slot_set_pos_abs(slot, args[ARG_OFS_X] + curX, args[ARG_OFS_Y] + curY, args[ARG_OFS_Z] + curZ);
    return 0;
}

/* The slot's sprite shows one frame of its animation until its next one. */
u32 BattleScript::cmd_slot_show_frame(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_FRAME,
        ARG_FLIP
    };

    slot_save_anim(args[ARG_SLOT]);
    slot_set_frame(args[ARG_SLOT], args[ARG_FRAME]);
    slot_set_flip(args[ARG_SLOT], args[ARG_FLIP]);
    slot_actor(args[ARG_SLOT])->sprite->hold = 1;
    return 1;
}

/* ==========================================================================
 * Pausing the battle and ending it
 * ========================================================================== */

/* Pauses the battle or lets it go on. */
u32 BattleScript::cmd_pause_battle(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_PAUSE /* enum PauseCmd */
    };

    switch (args[ARG_PAUSE])
    {
    case PAUSE_START:
        gWorld->paused = 1;
        break;
    case PAUSE_END:
        gWorld->paused = 0;
        break;
    default:
        return 1;
    }

    return 1;
}

/* args[0]: enum BattleEventCmd */
u32 BattleScript::cmd_event(ScriptThread *thread, s32 *args)
{
    /* the argument after the kind: events, or the number of a hint */
    enum
    {
        ARG_VALUE
    };

    switch (*args++)
    {
    case EVENT_ASK_PAUSE:
        /* the pause is noted for later, unless the battle is paused already */
        if (gWorld->paused == 0)
            gWorld->pendingFlags |= args[ARG_VALUE];

        break;

    case EVENT_WAIT:
        /* waits until the flag is set, then goes on */
        if ((state->vars[BATTLE_VAR_FLAGS - 16] & args[ARG_VALUE]) == 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }

        break;

    case EVENT_HINT:
        hint_texts_set(args[ARG_VALUE]);

        /* the hint window shows the new text, or opens */
        if (gWorld->hintWindow != NULL)
            hint_window_change_text(gWorld->hintWindow);
        else
            hint_window_open();

        break;
    }

    return 1;
}

u32 BattleScript::cmd_set_var_slot_value(BattleThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_SLOT,
        ARG_FIELD /* enum SlotField */
    };

    set_var(vars, thread->thread.vars, &state->localFlags, &thread->localFlags, args[ARG_VAR],
            slot_get_value(args[ARG_SLOT], args[ARG_FIELD]));
    return 1;
}

u32 BattleScript::cmd_set_var_slot_by_hp(BattleThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_KIND, /* enum SlotByHp */
        ARG_LIMIT /* only those above it, with SLOT_WITH_LEAST_HP below it */
    };

    s32 value;

    switch (args[ARG_KIND])
    {
    case SLOT_WITH_MOST_HP:
        value = slot_find_highest_hp(args[ARG_LIMIT]);
        break;
    case SLOT_WITH_LEAST_HP:
        value = slot_find_lowest_hp(args[ARG_LIMIT]);
        break;
    case SLOT_MOST_HURT:
        value = slot_find_most_hurt(args[ARG_LIMIT]);
        break;
    }

    set_var(vars, thread->thread.vars, &state->localFlags, &thread->localFlags, args[ARG_VAR], value);
    return 1;
}

/* ScriptCommands::cmd_change_goods, but items go through the battle's own list. */
u8 BattleScript::cmd_battle_change_goods(ScriptThread *thread, s32 *args, s32 *vars)
{
    enum
    {
        ARG_VAR,
        ARG_KIND, /* enum GoodsChange */
        ARG_THING,
        ARG_TAKE,
        ARG_AMOUNT
    };

    if (args[ARG_KIND] == 0 && args[ARG_THING] >> 7 == GOODS_ITEM)
    {
        args[ARG_THING] &= GOODS_ROW_MASK;
        if (args[ARG_TAKE] != 0)
            args[ARG_AMOUNT] = -args[ARG_AMOUNT];

        battle_change_item_count(args[ARG_THING], args[ARG_AMOUNT]);
        return 1;
    }

    return cmd_change_goods(thread, args, vars);
}

/* Ends the battle: bit 0 won, else bit 1 fled, else lost. */
u32 BattleScript::cmd_end_battle(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_RESULT
    };

    BattleParams *params = gWorld->params;
    u32 result;

    if (!(args[ARG_RESULT] & 1))
    {
        if (args[ARG_RESULT] & 2)
            result = BATTLE_FLED;
        else
            result = BATTLE_LOST;
    }
    else
    {
        result = BATTLE_WON;
    }

    params->result = result;
    gWorld->stateTask.fn = battle_end_load_bros;
    return 1;
}

/* Shows or hides (args[1]) something (args[0]: enum BattleDisplay). */
u32 BattleScript::cmd_display(ScriptThread *thread, s32 *args)
{
    /* the argument after the kind */
    enum
    {
        ARG_SHOWN
    };

    switch (*args++)
    {
    case SHOW_HP_PANELS:
        /* ARG_SHOWN set: the HP panels open; 0: they close */
        if (args[ARG_SHOWN] != 0)
            hp_panels_create();
        else
            hp_panels_close();

        break;

    case SHOW_DODGE_SIGNS:
        battle_allow_dodge(args[ARG_SHOWN]);
        break;

    case SHOW_ONLY_SIGNS:
        /* the dodge signs are updated when shown, and released when hidden */
        gWorld->hideSigns = args[ARG_SHOWN] == 0;

        if (args[ARG_SHOWN] != 0)
            dodge_signs_update();
        else
            dodge_signs_release();

        break;

    case SHOW_HINT_WINDOW:
        if (args[ARG_SHOWN] != 0)
            hint_window_open();
        else
            hint_window_close();

        break;

    case CHOICE_IS_FORCED:
        /* when set, the choice can no longer be canceled */
        gWorld->noCancel = args[ARG_SHOWN];
    }

    return 1;
}

u32 BattleScript::cmd_swap_slots(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_FIRST,
        ARG_SECOND
    };

    ActorPart *part = gWorld->slots[args[ARG_FIRST]];

    gWorld->slots[args[ARG_FIRST]] = gWorld->slots[args[ARG_SECOND]];
    gWorld->slots[args[ARG_SECOND]] = part;
    gWorld->slots[args[ARG_FIRST]]->slot = args[ARG_FIRST];
    gWorld->slots[args[ARG_SECOND]]->slot = args[ARG_SECOND];
    return 1;
}

/* ==========================================================================
 * Keys, hit status and targets
 * ========================================================================== */

/* The keys in *args do nothing at all. */
u32 BattleScript::cmd_block_all_battle_keys(ScriptThread *thread, s32 *args)
{
    gSys.keyMask = ~*args & KEYS_ALL;
    return 1;
}

/* The keys in ARG_KEYS do nothing for the bros. */
u32 BattleScript::cmd_block_battle_keys(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_KEYS
    };

    gWorld->blockedKeys = args[ARG_KEYS];
    gWorld->blocksKeys = 1;
    return 1;
}

/* WAIT_ATTACK_OVER: if an object of the own actor is attacking, waits for the end of the attack;
 * WAIT_NO_ATTACK: waits until the own actor does no attack. */
u32 BattleScript::cmd_own_wait_attack(BattleThread *thread, s32 *args)
{
    enum
    {
        ARG_KIND /* enum WaitAttack */
    };

    switch (args[ARG_KIND])
    {
    case WAIT_ATTACK_OVER:
    {
        Actor *obj;

        /* an object with a state is still busy with its attack */
        for (obj = &gWorld->slots[thread->slot]->body; obj != NULL; obj = obj->next)
        {
            if (obj->state != NULL)
                break;
        }

        if (obj == NULL)
            return 1;

        /* the thread waits until the attack is over */
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_ATTACK;
        break;
    }

    case WAIT_NO_ATTACK:
        if (gWorld->slots[thread->slot]->body.state != NULL)
        {
            /* the command runs again, so the thread keeps waiting */
            thread->thread.pc = thread->thread.cmdStart;
            break;
        }

        return 1;
    }

    return 0;
}

/* The enemy of slot ARG_SLOT (below 0: the one whose turn it is) goes home if it is doing an attack. */
u32 BattleScript::cmd_slot_go_home(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    if (gWorld->active != NULL)
    {
        s32 slot = args[ARG_SLOT];
        ActorPart *part;

        if (slot < 0)
            part = gWorld->active;
        else
            part = gWorld->slots[slot];

        if (part->body.state != NULL)
            enemy_go_home(&part->body);
    }

    return 1;
}

/* The same for the own slot. */
u32 BattleScript::cmd_own_set_hit_status(BattleThread *thread, s32 *args)
{
    ActorPart *part = gWorld->slots[thread->slot];

    part->body.hitStatus = *args++;
    part->body.statusArg = *args++;
    part->body.statusExtra = *args;
    part->body.keepStatus = 1;
    return 1;
}

/* What the hits of slot args[0] do besides damage: status args[1] with argument args[2] and extra value
 * args[3]. */
u32 BattleScript::cmd_slot_set_hit_status(ScriptThread *thread, s32 *args)
{
    ActorPart *part = gWorld->slots[*args++];

    part->body.hitStatus = *args++;
    part->body.statusArg = *args++;
    part->body.statusExtra = *args;
    part->body.keepStatus = 1;
    return 1;
}

/* ARG_ON = 0: slot ARG_SLOT can't be a target; 1: it can. */
u32 BattleScript::cmd_slot_set_targetable(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ON,
        ARG_SLOT
    };

    gWorld->slots[args[ARG_SLOT]]->untargetable = args[ARG_ON] == 0;
    return 1;
}

/* ==========================================================================
 * Extra slots, homes and the bros' level
 * ========================================================================== */

/* Makes the object of extra slot ARG_SLOT with sprite height ARG_HEIGHT. */
u32 BattleScript::cmd_init_extra_slot(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_HEIGHT
    };

    fixed_actor_init(args[ARG_SLOT], args[ARG_HEIGHT]);
    return 1;
}

/* Frees an extra slot (8-15) whose object is out. */
u32 BattleScript::cmd_free_extra_slot(ScriptThread *thread, s32 *args)
{
    s32 slot = *args;

    if (slot > 7)
    {
        Actor *obj = gWorkBuf->fixedObjs + slot - 8;

        if (obj->side == SIDE_OUT)
            actor_release(obj);
    }

    return 1;
}

/* Sets the home place of slot args[1] to args[2..4] or moves it by that (args[0]: enum HomeCmd; for
 * HOME_BY the last two are the other way round: z, then y). */
u32 BattleScript::cmd_slot_set_home(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_MODE,
        ARG_SLOT
    };

    ActorPart *slot = gWorld->slots[args[ARG_SLOT]];
    u32 mode = *args++;

    /* counted from the slot: args has moved on */
    enum
    {
        ARG_X = 1,
        ARG_Y,
        ARG_Z,
        ARG_BY_X = 1,
        ARG_BY_Z,
        ARG_BY_Y
    };

    switch (mode)
    {
    case HOME_TO:
        slot->homeX = args[ARG_X] * ONE_PIXEL;
        slot->homeY = args[ARG_Y] * ONE_PIXEL;
        slot->homeZ = args[ARG_Z] * ONE_PIXEL;
        break;

    case HOME_BY:
        slot->homeX += args[ARG_BY_X] * ONE_PIXEL;
        slot->homeY += args[ARG_BY_Y] * ONE_PIXEL;
        slot->homeZ += args[ARG_BY_Z] * ONE_PIXEL;
        break;
    }

    return 1;
}

/* Slot args[0] gets the home place of slot args[1]. */
u8 BattleScript::cmd_slot_copy_home(ScriptThread *thread, s32 *args)
{
    ActorPart *dst = gWorld->slots[*args++];
    ActorPart *src = gWorld->slots[*args++];

    dst->homeX = src->homeX;
    dst->homeY = src->homeY;
    dst->homeZ = src->homeZ;
    return *args;
}

u32 BattleScript::cmd_slot_move_tiles(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_ROW
    };

    sprite_move_tiles(gWorld->slots[args[ARG_SLOT]]->body.sprite, args[ARG_ROW]);
    return 1;
}

/* args[0] = 0: chooses level args[2] (1-3) of Bros. Attack args[1] - 7. */
u32 BattleScript::cmd_set_bros_level(ScriptThread *thread, s32 *args)
{
    if (*args++ == 0)
    {
        u32 shift = (*args++ - 7) << 1;

        gWorld->brosLevels = (gWorld->brosLevels & ~(3 << shift)) | ((*args - 1) << shift);
        gWorld->brosLevel = *args - 1;
    }

    return 1;
}

/* COUNT_BEATEN: counts the enemy of slot args[1] as beaten; WAIT_FOR_LEVEL: waits until no other part runs at
 * level args[1] or below. */
u32 BattleScript::cmd_count_beaten_or_wait(BattleThread *thread, s32 *args)
{
    u32 subcmd = *args++;

    switch (subcmd)
    {
    case COUNT_BEATEN:
        battle_count_beaten(*(gWorld->slots + *args));
        break;

    case WAIT_FOR_LEVEL:
        thread->level = *args;
        thread->thread.flags |= BATTLE_SCRIPT_WAIT_LEVEL;
        return 0;
    }

    return 1;
}

/* args[0] = 0: battle args[1] follows this one, after a fade to black. */
u32 BattleScript::cmd_set_next_battle(ScriptThread *thread, s32 *args)
{
    if (*args++ == 0)
    {
        gWorld->params->nextBattle = *args;
        gWorld->params->fadeColor = 0;
    }

    return 1;
}

/* args[1] = 0: sets whom bro args[0] - 6 attacked last. */
u32 BattleScript::cmd_set_last_target(ScriptThread *thread, s32 *args)
{
    u16 idx = *args++ - 6;

    if (*args++ == 0)
        gWorld->lastTarget[idx] = *args;

    return 1;
}

/* Waits until the graphics are unpacked. */
u32 BattleScript::cmd_wait_unpacking(ScriptThread *thread)
{
    if (is_unpacking())
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

u32 BattleScript::cmd_noop(ScriptThread *thread, s32 *args)
{
    return 1;
}

/* ==========================================================================
 * Effects, fades and emotes in the battle
 * ========================================================================== */

/* Counts the enemy of slot ARG_SLOT as beaten and puts the battle's first enemy of that slot there again. */
u32 BattleScript::cmd_slot_replace_beaten(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT
    };

    ActorPart *slot = gWorld->slots[args[ARG_SLOT]];

    battle_count_beaten(slot);
    const BattlePlace *place = &gBattleLayouts[gWorld->pickedBattle->layout][args[ARG_SLOT]];
    place_part_in_slot(args[ARG_SLOT], gWorld->pickedBattle->enemies[args[ARG_SLOT]].id, place->x, place->y,
                       place->z, place->flipX, 0);
    load_slot_effects(args[ARG_SLOT]);

    sprite_show(slot->body.sprite);
    return 1;
}

/* Shows effect ARG_EFFECT at slot ARG_SLOT plus an offset. */
u32 BattleScript::cmd_slot_spawn_effect(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_SLOT,
        ARG_EFFECT,
        ARG_OFS_X,
        ARG_OFS_Y,
        ARG_OFS_Z
    };

    Actor *obj = slot_actor(args[ARG_SLOT]);
    u32 effectId = args[ARG_EFFECT];
    s32 x = obj->baseX / ONE_PIXEL + args[ARG_OFS_X];
    s32 y = obj->baseY / ONE_PIXEL + args[ARG_OFS_Y];
    s32 z = obj->baseZ / ONE_PIXEL + args[ARG_OFS_Z];
    effect_spawn_at(effectId, x, y, z, obj);
    return 1;
}

/* The screen stops shaking after this swing. */
u32 BattleScript::cmd_battle_stop_shake(ScriptThread *thread)
{
    state->shakeStop = 1;
    return 1;
}

/* Waits until the screen has stopped shaking. */
u32 BattleScript::cmd_battle_wait_shake(ScriptThread *thread)
{
    if (state->shakeStop || state->shakeSwings)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

u32 BattleScript::cmd_fade_background(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_MODE, /* 0, 1: from and to black, 2, 3: from and to white */
        ARG_TIME
    };

    battle_fade_start_background((args[ARG_MODE] & 1) != 0 ? PALETTE_FADE_OUT : 0,
                                 args[ARG_MODE] > 1 ? RGB_WHITE : RGB_BLACK, args[ARG_TIME]);
    return 1;
}

u32 BattleScript::cmd_battle_fade_palettes(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_MODE, /* 0, 1: from and to black, 2, 3: from and to white */
        ARG_TIME,
        ARG_BG_MASK,
        ARG_OBJ_MASK
    };

    battle_fade_start((args[ARG_MODE] & 1) != 0 ? PALETTE_FADE_OUT : 0,
                      args[ARG_MODE] > 1 ? RGB_WHITE : RGB_BLACK, args[ARG_TIME], args[ARG_BG_MASK],
                      args[ARG_OBJ_MASK]);
    return 1;
}

/* Waits for the fades, the battle menu and the window hook. */
u32 BattleScript::cmd_battle_wait_fade(ScriptThread *thread)
{
    if (gWorld->fader->fade_state() != PALETTE_FADE_NONE || battle_fade_running() || gWorld->menuOpen ||
        gWorld->cellGrid != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* A fade goes on or is held (enum BattleFadeControl). */
u32 BattleScript::cmd_battle_control_fade(ScriptThread *thread, s32 *args)
{
    enum
    {
        ARG_ACTION
    };

    switch (args[ARG_ACTION])
    {
    case BATTLE_FADE_IN_GOES_ON:
        battle_fade_resume(0, -1);
        break;
    case BATTLE_FADE_OUT_GOES_ON:
        battle_fade_resume(1, -1);
        break;
    case BATTLE_FADE_ON_HOLD:
        battle_fade_hold();
        break;
    }

    return 1;
}

/* Hides the emote at slot *key. */
u32 BattleScript::cmd_battle_hide_emote(ScriptThread *thread, s32 *key)
{
    s16 i = 0;
    Emote *entry = emotes->entries;

    for (; i < EMOTE_COUNT; i++, entry++)
    {
        if (entry->inUse != 0 && entry->object == *key)
        {
            emotes->hide(i);
            break;
        }
    }

    return 1;
}

/* Waits while an emote is shown at slot *key (SCRIPT_ANY_OBJECT: any). */
u32 BattleScript::cmd_battle_wait_emote(ScriptThread *thread, s32 *key)
{
    s16 i = 0;
    Emote *entry = emotes->entries;

    for (; i < EMOTE_COUNT; i++, entry++)
    {
        if (entry->inUse != 0 && (entry->object == *key || *key == SCRIPT_ANY_OBJECT))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* ==========================================================================
 * Where the slots are on the screen
 * ========================================================================== */

/* Where the base of the slot is on the screen. Outputs can be NULL. */
void BattleScript::slot_screen_pos(s16 idx, s32 *outX, s32 *outY, s32 *outZ)
{
    s32 x, y, z;
    Actor *slot = slot_actor(idx);

    if (outX == NULL)
        outX = &x;
    if (outY == NULL)
        outY = &y;
    if (outZ == NULL)
        outZ = &z;

    *outX = slot->baseX / ONE_PIXEL;
    *outY = slot->baseY / ONE_PIXEL;
    *outZ = slot->baseZ / ONE_PIXEL;
    gWorld->battleMap->world_to_screen(outX, outY, outZ, 0);
}

/* Sets how high above the slot its emotes and damage numbers are. */
void BattleScript::slot_set_ofs_z(s16 idx, s8 bias)
{
    Actor *obj = slot_actor(idx);

    obj->ofsZ = bias;
}

void BattleScript::slot_set_flip(s16 idx, s8 flag)
{
    Actor *obj = slot_actor(idx);
    Sprite *sprite = obj->sprite;

    if (idx <= 7)
        gWorld->slots[idx]->flip = flag;

    if (sprite != NULL)
    {
        u32 flip = flag;

        sprite->flipX = flip;
    }
}

/* Puts a slot at a place, in pixels. */
void BattleScript::slot_set_pos_abs(s16 idx, s32 x, s32 y, s32 z)
{
    Actor *actor = slot_actor(idx);
    ActorPart *part = actor->part;

    part->homeX = actor->pos.x = x * ONE_PIXEL;
    part->homeY = actor->pos.y = y * ONE_PIXEL;
    part->homeZ = actor->pos.z = z * ONE_PIXEL;
}

/* Puts a slot at an offset from its base, in pixels. */
void BattleScript::slot_set_pos_rel(s16 idx, s32 x, s32 y, s32 z)
{
    Actor *actor = slot_actor(idx);
    ActorPart *part = actor->part;

    part->homeX = actor->pos.x = x * ONE_PIXEL + actor->baseX;
    part->homeY = actor->pos.y = y * ONE_PIXEL + actor->baseY;
    part->homeZ = actor->pos.z = z * ONE_PIXEL + actor->baseZ;
}

/* Where the slot is, in pixels. */
void BattleScript::slot_read_pos(s16 idx, s16 *outX, s16 *outY, s16 *outZ)
{
    Actor *obj = slot_actor(idx);

    *outX = obj->pos.x / ONE_PIXEL;
    *outY = obj->pos.y / ONE_PIXEL;
    *outZ = obj->pos.z / ONE_PIXEL;
}

/* ==========================================================================
 * Finding enemies by their HP
 * ========================================================================== */

/* The enemy with the most HP, more than `threshold`, or -1. */
u32 BattleScript::slot_find_highest_hp(s32 threshold)
{
    s32 bestHp = threshold;
    u32 bestSlot = -1;

    for (s16 i = 0; i <= 5; i++)
    {
        ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.side == SIDE_ENEMY)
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

/* The enemy with the least HP, less than `threshold`, or -1. */
u32 BattleScript::slot_find_lowest_hp(s32 threshold)
{
    s32 bestHp = threshold;
    u32 bestSlot = -1;

    for (s16 i = 0; i <= 5; i++)
    {
        ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.side == SIDE_ENEMY)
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

/* The enemy that has lost the most HP, more than `threshold`, or -1. */
u32 BattleScript::slot_find_most_hurt(s32 threshold)
{
    s32 widest = threshold;
    u32 widestIdx = -1;

    for (s16 i = 0; i <= 5; i++)
    {
        ActorPart *slot = gWorld->slots[i];

        if (slot != NULL && slot->body.side == SIDE_ENEMY)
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

/* ==========================================================================
 * Starting scripts and the motion of slots
 * ========================================================================== */

/* Runs the part's turn script, whatever its thread was doing. */
void part_start_script(ActorPart *obj)
{
    gWorld->cur->start_part(obj->slot, obj->turnScript);
    gWorld->scriptBusy = 1;
}

/* Runs the part's turn script; what its thread was doing goes on afterward. */
void part_interrupt_script(ActorPart *obj)
{
    gWorld->cur->interrupt_part(obj->slot, obj->turnScript);
    gWorld->scriptBusy = 1;
}

/* Where the next motion of the slot goes, in pixels; absolute: not relative to its base. */
void slot_set_target(s16 idx, s32 x, s32 y, s32 z, u8 absolute)
{
    Actor *obj = slot_actor(idx);

    obj->targetX = x * ONE_PIXEL;
    obj->targetY = y * ONE_PIXEL;
    obj->targetZ = z * ONE_PIXEL;
    obj->arrived = absolute;
}

/* The next motion of the slot takes `time` frames. */
void slot_set_move_time(s16 index, u32 time)
{
    Actor *obj = slot_actor(index);

    obj->motionStart = time;
    obj->motionSpeed = 0;
}

/* The actor of the slot sets off for its target. With moveHome its home place becomes the target too. */
void slot_start_motion(s16 index, u8 moveHome)
{
    Actor *obj = slot_actor(index);

    start_motion(obj);
    actor_start_motion_task(obj);

    if (obj->part != NULL && moveHome != 0)
    {
        ActorPart *part = obj->part;

        part->homeX = obj->targetX;
        part->homeY = obj->targetY;
        part->homeZ = obj->targetZ;
    }
}

/* ==========================================================================
 * Dodging and raising events
 * ========================================================================== */

/* Whether the bros can dodge; shows or hides the signs with their buttons. */
void battle_allow_dodge(u8 active)
{
    if (active != 0)
        dodge_signs_update();
    else
        dodge_signs_release();

    gWorld->canDodge = active;
}

/* Raises events for one frame. */
void battle_raise_events(u32 bits)
{
    BattleScriptState *state = gWorld->cur->state;

    state->vars[BATTLE_VAR_FLAGS - 16] |= bits;
    state->flagsToClear |= bits;
}

/* Sets events until they are cleared. */
void battle_set_events(u32 bits)
{
    gWorld->cur->state->vars[BATTLE_VAR_FLAGS - 16] |= bits;
}

void battle_clear_events(u32 bits)
{
    gWorld->cur->state->vars[BATTLE_VAR_FLAGS - 16] &= ~bits;
}

/* Raises events for one frame. If a script has asked for one of them (BattleScript::cmd_event) the battle
 * pauses for it. */
void battle_raise_events_and_pause(u32 bits)
{
    battle_raise_events(bits);

    if ((gWorld->pendingFlags & bits) != 0)
    {
        gWorld->pendingFlags ^= bits;
        gWorld->paused = 1;
    }
}
