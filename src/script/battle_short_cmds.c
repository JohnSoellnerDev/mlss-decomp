/* The battle commands of a few lines. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_rewards.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "effect/battle_effects.h"
#include "gfx/palette_fader.h"
#include "script/battle_event_cmds.h"
#include "script/battle_short_cmds.h"
#include "script/battle_slots.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/palette_fader.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/world.h"

/* Arguments of the commands that fade the palettes of the battle */
struct BattleFadeCmd
{
    u32 mode; /* 0, 1: from and to black, 2, 3: from and to white */
    u32 frames;
    u16 bgMask;
    u8 fillerA[2];
    u16 objMask;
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
    s32 kind;  /* 0: the most HP, 1: the least, 2: the most HP lost */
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

#define FADE_KIND(cmd)   (((cmd)->mode & 1) != 0 ? PALETTE_FADE_OUT : 0)
#define FADE_COLOUR(cmd) ((s32)(cmd)->mode > 1 ? RGB_WHITE : RGB_BLACK)

/* Waits while an emote is shown at slot *key (SCRIPT_ANY_OBJECT: any). */
u32 cmd_battle_wait_emote(struct BattleScript *script, struct ScriptThread *thread, u32 *key)
{
    s16 i = 0;
    struct Emote *entry = script->emotes->entries;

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

/* Hides the emote at slot *key. */
u32 cmd_battle_hide_emote(struct BattleScript *script, void *unused1, u32 *key)
{
    s16 i = 0;
    struct Emote *entry = script->emotes->entries;

    for (; i < EMOTE_COUNT; i++, entry++)
    {
        if (entry->inUse != 0 && entry->object == *key)
        {
            emote_hide_inline(script->emotes, i);
            break;
        }
    }

    return 1;
}

enum BattleFadeControl
{
    BATTLE_FADE_IN_GOES_ON,
    BATTLE_FADE_OUT_GOES_ON,
    BATTLE_FADE_ON_HOLD
};

/* A fade goes on or is held (enum BattleFadeControl). */
u32 cmd_battle_control_fade(void *unused0, void *unused1, u32 *args)
{
    switch ((s32)args[0])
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

/* Waits for the fades, the battle menu and the window hook. */
u32 cmd_battle_wait_fade(void *unused0, struct ScriptThread *thread)
{
    if (palette_fade_state(gWorld->fader) != PALETTE_FADE_NONE || battle_fade_running() ||
        gWorld->turnFlags.menuOpen || gWorld->cellGrid != NULL)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

u32 cmd_battle_fade_palettes(void *unused0, void *unused1, struct BattleFadeCmd *cmd)
{
    battle_fade_start(FADE_KIND(cmd), FADE_COLOUR(cmd), cmd->frames, cmd->bgMask, cmd->objMask);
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
    if (script->state->shakeCtrl.stop || script->state->shakeCtrl.swings)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    return 1;
}

/* The screen stops shaking after this swing. */
u32 cmd_battle_stop_shake(struct BattleScript *script, void *unused)
{
    script->state->shakeCtrl.stop = 1;
    return 1;
}

/* Shows effect args[1] at slot args[0] plus the offset args[2..4]. */
u32 cmd_slot_spawn_effect(void *unused0, void *unused1, s32 *args)
{
    struct Actor *obj = slot_actor(args[0]);
    u32 effectId = args[1];
    s32 x = TO_PIXELS(obj->baseX) + args[2];
    s32 y = TO_PIXELS(obj->baseY) + args[3];
    s32 z = TO_PIXELS(obj->baseZ) + args[4];

    effect_spawn_at(effectId, x, y, z, obj);
    return 1;
}

/* Counts the enemy of slot args[0] as beaten and puts the battle's first enemy of that slot there again. */
u32 cmd_slot_replace_beaten(void *script, void *rec, s32 *args)
{
    struct ActorPart *slot = gWorld->slots[args[0]];
    const struct BattlePlace *place;

    battle_count_beaten(slot);
    place = &gBattleLayouts[gWorld->pickedBattle->layout][args[0]];
    place_part_in_slot(args[0], gWorld->pickedBattle->enemies[args[0]].id, place->x, place->y, place->z,
                       place->flipX, 0);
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
u32 cmd_set_last_target(void *unused0, void *unused1, u32 *args)
{
    u16 idx = *args++ - 6;

    if (*args++ == 0)
        gWorld->lastTarget[idx] = *args;
    return 1;
}

/* args[0] = 0: battle args[1] follows this one, after a fade to black. */
u32 cmd_set_next_battle(void *unused0, void *unused1, u32 *args)
{
    if (*args++ == 0)
    {
        gWorld->params->nextBattle = *args;
        gWorld->params->fadeColour = 0;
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
        gWorld->turnFlags.brosLevel = *args - 1;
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

/* Sets the home place of slot args[1] to args[2..4] (args[0] = 0) or moves it by that (1; there the last
 * two are the other way round: z, then y). */
u32 cmd_slot_set_home(void *unused0, void *unused1, u32 *args)
{
    struct ActorPart *slot = gWorld->slots[args[1]];
    u32 mode = *args++;

    switch (mode)
    {
    case 0:
        slot->homeX = PIXELS(args[1]);
        slot->homeY = PIXELS(args[2]);
        slot->homeZ = PIXELS(args[3]);
        break;

    case 1:
        slot->homeX += PIXELS(args[1]);
        slot->homeY += PIXELS(args[3]);
        slot->homeZ += PIXELS(args[2]);
        break;
    }

    return 1;
}

/* Frees an extra slot (8-15) whose object is out. */
u32 cmd_free_extra_slot(void *unused0, void *unused1, s32 *args)
{
    s32 slot = *args;

    if (slot > 7)
    {
        struct Actor *obj = WORK_SLOT_ACTOR(slot);

        if (obj->mode.side == SIDE_OUT)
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
    gWorld->slots[args[1]]->attackFlags.untargetable = args[0] == 0;
    return 1;
}

/* What the hits of slot args[0] do besides damage: status args[1] with argument args[2] and extra value
 * args[3]. */
u32 cmd_slot_set_hit_status(struct BattleScript *obj, void *unused, u32 *args)
{
    struct ActorPart *part = gWorld->slots[*args++];

    part->body.hitStatus = *args++;
    part->body.statusArg.value = *args++;
    part->body.statusExtra = *args;
    part->body.statusArg.keep = 1;

    return 1;
}

/* The same for the own slot. */
u32 cmd_own_set_hit_status(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    struct ActorPart *part = gWorld->slots[thread->slot];

    part->body.hitStatus = *args++;
    part->body.statusArg.value = *args++;
    part->body.statusExtra = *args;
    part->body.statusArg.keep = 1;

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
 * the own actor does no attack. */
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
    gWorld->hitFlags.blocksKeys = 1;
    return 1;
}

/* The keys in *args do nothing at all. */
u32 cmd_block_all_battle_keys(void *obj, void *unused, u32 *args)
{
    gSys.keyMask = ~*args & KEYS_ALL;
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

enum BattleDisplay
{
    SHOW_HP_PANELS,
    SHOW_DODGE_SIGNS, /* with whether the bros can dodge */
    SHOW_ONLY_SIGNS,
    SHOW_HINT_WINDOW,
    CHOICE_IS_FORCED /* it cannot be cancelled */
};

/* Shows or hides (args[1]) something (args[0]: enum BattleDisplay). */
u32 cmd_battle_display(void *obj, void *unused, u32 *args)
{
    switch (*args++)
    {
    case SHOW_HP_PANELS:
        if (args[0] != 0)
            hp_panels_create();
        else
            hp_panels_close();
        break;

    case SHOW_DODGE_SIGNS:
        battle_allow_dodge(args[0]);
        break;

    case SHOW_ONLY_SIGNS:
        gWorld->displayFlags.hideSigns = args[0] == 0;
        if (args[0] != 0)
            dodge_signs_update();
        else
            dodge_signs_release();
        break;

    case SHOW_HINT_WINDOW:
        if (args[0] != 0)
            hint_window_open();
        else
            hint_window_close();
        break;

    case CHOICE_IS_FORCED:
        gWorld->turnFlags.noCancel = args[0];
        break;
    }

    return 1;
}

/* Ends the battle: bit 0 won, else bit 1 fled, else lost. */
u32 cmd_end_battle(void *obj, void *unused, u32 *args)
{
    struct BattleParams *params = gWorld->params;
    u32 result;

    if (BIT_IS_CLEAR(args[0], 0))
    {
        if (args[0] & 2)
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

/* cmd_change_goods, but items go through the battle's own list. args[2] is the thing, args[3] takes away,
 * args[4] how many. */
u8 cmd_battle_change_goods(struct BattleScript *obj, struct ScriptThread *thread, u32 *args, u32 *vars)
{
    if (args[1] == 0 && (s32)args[2] >> 7 == GOODS_ITEM)
    {
        args[2] &= 0x7F;
        if (args[3] != 0)
            args[4] = -args[4];
        battle_change_item_count(args[2], args[4]);
        return 1;
    }

    return cmd_change_goods(obj->ctx, thread, args, vars);
}

enum SlotByHp
{
    SLOT_WITH_MOST_HP,
    SLOT_WITH_LEAST_HP,
    SLOT_MOST_HURT
};

u32 cmd_set_var_slot_by_hp(struct BattleScript *obj, struct BattleThread *thread, struct SlotByHpCmd *cmd,
                           u32 *vars)
{
    u32 value;

    switch (cmd->kind)
    {
    case SLOT_WITH_MOST_HP:
        value = slot_find_highest_hp(obj, cmd->limit);
        break;
    case SLOT_WITH_LEAST_HP:
        value = slot_find_lowest_hp(obj, cmd->limit);
        break;
    case SLOT_MOST_HURT:
        value = slot_find_most_hurt(obj, cmd->limit);
        break;
    }

    set_var(vars, thread->thread.vars, &obj->state->localFlags, &thread->localFlags, cmd->var, value);
    return 1;
}

u32 cmd_set_var_slot_value(struct BattleScript *obj, struct BattleThread *thread, struct SlotValueCmd *cmd,
                           u32 *vars)
{
    set_var(vars, thread->thread.vars, &obj->state->localFlags, &thread->localFlags, cmd->var,
            slot_get_value(obj, cmd->slot, cmd->field));
    return 1;
}

enum BattleEventCmd
{
    EVENT_ASK_PAUSE, /* of the battle at events args[1] */
    EVENT_WAIT,      /* for one of events args[1] */
    EVENT_HINT       /* shows hint args[1] */
};

/* args[0]: enum BattleEventCmd */
u32 cmd_battle_event(struct BattleScript *obj, struct ScriptThread *thread, u32 *args)
{
    switch ((s32)*args++)
    {
    case EVENT_ASK_PAUSE:
        if (gWorld->paused == 0)
            gWorld->pendingFlags |= args[0];
        break;

    case EVENT_WAIT:
        if ((obj->state->vars[SCRIPT_VAR(BATTLE_VAR_FLAGS)] & args[0]) == 0)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;

    case EVENT_HINT:
        hint_texts_set(args[0]);
        if (gWorld->hintWindow != NULL)
            hint_window_change_text(gWorld->hintWindow);
        else
            hint_window_open();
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
    slot_actor(cmd->slot)->sprite->flags.hold = 1;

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

/* Jumps to args[2] if whether the actor of slot args[0] stands still is args[1]. */
u32 cmd_branch_if_slot_still(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 still = 0;

    if (slot_actor(args[0])->dhStep == 0)
        still = 1;
    if (still != args[1])
        thread->thread.pc = args[2];
    return 1;
}

/* The own actor walks off in a direction (args[0..2], script_direction_offset) and the thread waits until it
 * is there. args[4] is its speed if args[3] is 1, else the time it takes. */
u32 cmd_own_move_in_direction(struct BattleScript *owner, struct BattleThread *node, u32 *args)
{
    u8 slot = OWN_SLOT(owner);
    u32 posX;
    u32 posY;
    u32 posZ;

    script_direction_offset(owner->ctx, args, &posX, &posY, &posZ);
    slot_set_speed_or_time(owner, slot, args[4], (args[3] & 3) == 1);
    slot_set_target(slot, posX, posY, posZ, 0);
    slot_start_motion(slot, 1);
    node->thread.flags |= SCRIPT_WAIT_MOVE;

    return 0;
}

enum WaitBattle
{
    WAIT_TASKS, /* that hold the battle up */
    WAIT_DAMAGE_NUMBERS,
    WAIT_PERFECT_SIGN
};

/* Waits while something goes on (args[0]: enum WaitBattle). */
u32 cmd_wait_battle(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 busy;

    switch ((s32)args[0])
    {
    case WAIT_TASKS:
        busy = (u32)gWorld->blockingTasks;
        break;

    case WAIT_DAMAGE_NUMBERS:
        busy = gWorld->displayFlags.popupBusy;
        gWorld->displayFlags.popupBusy = 0;
        break;

    case WAIT_PERFECT_SIGN:
        busy = gWorld->displayFlags.perfect;
        break;
    }

    if (busy != 0)
    {
        thread->thread.pc = thread->thread.cmdStart;
        return 0;
    }

    return 1;
}

/* Jumps to args[3] if whether thread args[0] + 1 is busy is args[2]. args[1] is always 0. */
u32 cmd_branch_if_thread_busy(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u8 id = *args++ + 1;
    u32 mode = *args++;
    u32 busy;

    if (mode == 0)
    {
        struct BattleThread *threads = &script->state->main;

        threads += id;
        busy = (threads->thread.flags & BATTLE_SCRIPT_BUSY) ? 1 : 0;
    }

    if (busy != *args)
        return 1;

    thread->thread.pc = args[1];
    return 1;
}

/* cmd_return; args[0] != 0 also tells the turn that the script is over. */
u8 cmd_battle_return(struct BattleScript *script, struct ScriptThread *thread, u32 *args)
{
    if (args[0] != 0)
        gWorld->turnFlags.scriptOver = 1;
    return cmd_return(script->ctx, thread);
}

/* Sets variable args[0] to whether the main thread (args[1] = 0) or that of part args[2] (1) runs. */
u32 cmd_battle_set_var_thread_runs(struct BattleScript *script, struct BattleThread *node, u32 *args,
                                   u32 *vars)
{
    struct BattleThread *part;

    switch (args[1])
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = &script->state->parts[args[2]];
        break;
    }

    set_var(vars, node->thread.vars, &script->state->localFlags, &node->localFlags, *args,
            part->thread.flags & SCRIPT_RUNNING);
    return 1;
}

/* Jumps to args[1] if the main thread (args[0] = 0) or that of part args[2] (1) runs. */
u32 cmd_battle_branch_if_thread_runs(struct BattleScript *script, struct BattleThread *thread, u32 *args)
{
    u32 sel = *args++;
    struct BattleThread *part;

    switch (sel)
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = &script->state->parts[args[1]];
        break;
    }

    if (part->thread.flags & SCRIPT_RUNNING)
        thread->thread.pc = *args;
    return 1;
}

/* Ends the script of the main thread (args[0] = 0), of part args[1] (1) or its own. */
u32 cmd_battle_stop_thread(struct BattleScript *script, struct BattleThread *node, u32 *args)
{
    struct BattleThread *part;
    s16 count;

    switch (*args++)
    {
    case 0:
        part = &script->state->main;
        break;
    case 1:
        part = &(&script->state->main)[(u8)(*args + 1)];
        break;
    default:
        part = node;
        break;
    }

    part->thread.end = part->thread.pc;
    part->thread.flags = SCRIPT_RUNNING;

    for (count = 23; count > 0; count--)
    {
    }

    return 1;
}

/* Starts script args[1] in the main thread (args[0] = 0) or in that of part `slot` if it is idle (1). */
u32 cmd_battle_start_thread(struct BattleScript *script, struct BattleThread *unused, u32 *args, u8 slot)
{
    struct BattleThread *part;

    switch (*args++)
    {
    case 0:
        part = &script->state->main;
        thread_start_script(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
        break;

    case 1:
        if (slot <= 5)
        {
            part = &script->state->parts[slot];
            if (SCRIPT_THREAD_IDLE(&part->thread))
            {
                thread_start_script(script->ctx, &part->thread, *args, 0, SCRIPT_RUNNING, NO_CALLER);
                part->slot = slot;
            }
        }
        break;
    }

    return 1;
}

/* Ends the script of slot args[0]. */
u32 cmd_stop_slot_script(struct BattleScript *script, void *unused, u32 *args)
{
    struct ScriptThread *thread = SLOT_THREAD(script, args[0]);

    thread->flags = 0;
    thread->pc = thread->end;
    return 1;
}

/* Waits while a script that thread `caller` started runs in slot args[1] (args[0] = 0) or in any slot (1). */
u32 cmd_wait_slot_script(struct BattleScript *script, struct ScriptThread *thread, u32 *args, u8 caller)
{
    struct BattleThread *node = script->state->slots;
    u32 count = 16;
    s16 remaining;

    if (args[0] == 0)
    {
        node += args[1];
        count = 1;
    }

    for (remaining = count; remaining > 0; remaining--, node++)
    {
        if ((node->thread.flags & SCRIPT_RUNNING) != 0 && node->thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }

    return 1;
}

/* Pauses the script of slot args[1] (args[0] = 0) or lets it go on (1). */
u32 cmd_pause_slot_script(struct BattleScript *script, void *unused, u32 *args)
{
    struct ScriptThread *thread = SLOT_THREAD(script, args[1]);

    switch (args[0])
    {
    case 0:
        thread->flags |= SCRIPT_PAUSED;
        break;
    case 1:
        thread->flags &= ~SCRIPT_PAUSED;
        break;
    }

    return 1;
}
