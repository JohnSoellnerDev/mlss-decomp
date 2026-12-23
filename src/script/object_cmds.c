/* Commands of the field scripts, second part: animations of the objects, their scripts and threads. After
 * them come the steps the scripts take each frame, and the emotes of the battle. */

#include "global.h"
#include "struct/script.h"
#include "field/hit_block.h"
#include "field/obj_state.h"
#include "scene/scene_obj_state.h"
#include "text/text_window.h"
#include "hero/hero_follow.h"
#include "system/ram_routines.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "struct/slot_entry.h"
#include "script/object_cmds.h"
#include "script/field_commands.h"
#include "script/var_cmds.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

struct EntryChangeSpriteCmd
{
    u32 entry;
    u8 sprite; /* number in the object's table */
    u8 filler5[3];
    u32 anim;
    u8 flip;
    u8 fillerD[3];
    u32 times; /* how often it plays while the script waits; 0: the script goes on at once */
};

extern const u8 gHeapTagBattleEmoteList[];

/* The object plays an animation of its own sprite `times` times (0: from now on) */
#define OBJ_PLAY_OWN_ANIM(obj, anim, times) \
    obj_set_state(obj, 1);                  \
    obj_save_anim(obj, times);              \
    obj_set_dir_anim(obj, anim, 0);         \
    if ((times) != 0)                       \
        (obj)->prevIdOverridden = 0;        \
    else                                    \
        (obj)->idOverridden = 0;

/* The object an argument names, which can be the one whose script runs */
#define TAKE_OBJECT(obj, script, args)      \
    if (*args == ENTRY_OWN)                 \
    {                                       \
        args++;                             \
    }                                       \
    else                                    \
    {                                       \
        obj = script_object(script, *args); \
        args++;                             \
    }

/* What happens to the graphics of object block[0]: 0 frees them, 1 lets others take them, 2 loads them
 * again. */
s8 cmd_entry_control_sprite(struct ScriptTask *script, void *unused, u32 *block)
{
    struct FieldObj *obj = script_object(script, *block++);
    s32 action = *block;

    switch (action)
    {
    case 0:
        obj_free_entry(obj, 1);
        break;
    case 1:
        obj_entry_release(obj);
        break;
    case 2:
        obj_entry_activate(obj);
        break;
    }
    return 1;
}

s8 cmd_entry_load_sprite(struct ScriptTask *script, void *unused, u32 *block)
{
    obj_request_entry(script_object(script, *block++), (u16)*block);
    return 1;
}

/* The same for the own object. */
s8 cmd_control_sprite(void *unused0, struct FieldObj *obj, void *unused2, s32 *args)
{
    s32 mode = *args;
    switch (mode)
    {
    case 0:
        obj_free_entry(obj, 1);
        break;
    case 1:
        obj_entry_release(obj);
        break;
    case 2:
        obj_entry_activate(obj);
        break;
    }
    return 1;
}

s8 cmd_load_sprite(void *unused0, struct FieldObj *obj, void *unused2, u16 *args)
{
    obj_request_entry(obj, *args);
    return 1;
}

/* Object args[0] plays animation args[1] args[3] times, mirrored by args[2], and then stands again. */
u32 cmd_entry_play_anim_then_idle(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);

    OBJ_PLAY_OWN_ANIM(obj, args[1], args[3])
    (&obj->ai.thread)->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, args[3], args[2]);
}

/* The own object plays animation block[0] block[2] times, mirrored by block[1], and then stands again. */
u32 cmd_play_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            s32 *block)
{
    OBJ_PLAY_OWN_ANIM(obj, block[0], block[2])
    thread->flags |= FIELD_SCRIPT_THEN_IDLE;
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, block[2], block[1]);
}

/* Object args[0] holds frame args[2] of animation args[1]; args[3] mirrors it. */
s8 cmd_entry_show_anim(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *obj = script_object(script, args[0]);
    obj_set_state(obj, 0);
    obj_save_anim(obj, 0);
    obj_set_dir_anim(obj, args[1], args[2]);
    obj->idOverridden = 0;
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->sprite->oam.flip.x ^= args[3];
    return 1;
}

/* Object block[0] plays animation block[1] block[3] times, mirrored by block[2]. */
u32 cmd_entry_play_anim(struct ScriptTask *script, void *unused, u32 *block)
{
    struct FieldObj *obj = script_object(script, block[0]);

    OBJ_PLAY_OWN_ANIM(obj, block[1], block[3])
    return thread_wait_for_anim(script->ctx, &obj->ai.thread, obj->sprite, block[3], block[2]);
}

/* Object args[0] holds frame args[3] of animation args[2] of sprite args[1] of its table; args[4] mirrors
 * it. */
s8 cmd_entry_show_sprite_anim(struct ScriptTask *script, void *unused, s32 *args)
{
    struct FieldObj *entity = script_object(script, args[0]);
    obj_set_state(entity, 0);
    obj_save_anim(entity, 0);
    OBJ_CALL(entity, overrideTableSprite, (u8)args[1]);
    obj_set_dir_anim(entity, args[2], args[3]);
    entity->sprite->flags.bits.mode = ANIM_LOOP;
    entity->sprite->oam.flip.x ^= args[4];
    return 1;
}

u32 cmd_entry_play_sprite_anim(struct ScriptTask *script, void *unused, struct EntryChangeSpriteCmd *args)
{
    struct FieldObj *entity = script_object(script, args->entry);
    obj_set_state(entity, 1);
    obj_save_anim(entity, 0);
    if (args->times != 0)
    {
        OBJ_CALL(entity, setTableSprite, args->sprite);
    }
    else
    {
        OBJ_CALL(entity, overrideTableSprite, args->sprite);
    }
    obj_set_dir_anim(entity, args->anim, 0);
    return thread_wait_for_anim(script->ctx, &entity->ai.thread, entity->sprite, args->times, args->flip);
}

s8 cmd_entry_set_state(struct ScriptTask *script, void *unused, u32 *block)
{
    obj_set_state(script_object(script, *block++), *block);
    return 1;
}

/* The object goes back to its usual sprite. */
s8 cmd_entry_restore_sprite(struct ScriptTask *script, void *unused, u32 *cmd)
{
    obj_undo_override_0(script_object(script, cmd[0]));
    return 1;
}

/* Bro block[0] leads from now on and the player steers (0xFF: nobody does). block[1] says how they change
 * places. */
s8 cmd_set_leader(struct ScriptTask *script, void *unused, u32 *block)
{
    u32 want = block[0];
    u32 stored;

    if (want != 0xFF)
    {
        if (SCRIPT_ROOM(script)->leader != want)
        {
            if (SCRIPT_ROOM(script)->together)
            {
                bros_change_places(SCRIPT_ROOM(script), block[1]);
            }
            else
            {
                room_switch_bro(SCRIPT_ROOM(script), block[1]);
            }
        }
        stored = block[0];
        room_give_control(SCRIPT_ROOM(script));
    }
    else
    {
        stored = 0xFF;
        room_take_control(SCRIPT_ROOM(script));
    }
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = stored;
    return 0;
}

/* The own object holds frame block[1] of animation block[0] (0xFF: the one it has); block[2] mirrors it. */
s8 cmd_show_anim(void *unused0, struct FieldObj *obj, void *unused2, u32 *block)
{
    obj_set_state(obj, 0);
    if (block[0] == 0xFF)
        block[0] = obj->sprite->anim;
    obj_save_anim(obj, 0);
    obj_set_dir_anim(obj, block[0], block[1]);
    obj->idOverridden = 0;
    obj->sprite->oam.flip.x ^= block[2];
    return 1;
}

/* The own object plays animation args[0] args[2] times, mirrored by args[1]. */
u32 cmd_play_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    OBJ_PLAY_OWN_ANIM(obj, args[0], args[2])
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args[2], args[1]);
}

/* The own object holds frame args[2] of animation args[1] of sprite args[0] of its table; args[3] mirrors
 * it. */
s8 cmd_show_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args)
{
    obj_set_state(obj, 0);
    obj_save_anim(obj, 0);
    OBJ_CALL(obj, overrideTableSprite, (u8)*args);
    obj_set_dir_anim(obj, args[1], args[2]);
    obj->sprite->oam.flip.x ^= args[3];
    return 1;
}

/* The own object plays animation args[1] of sprite args[0] of its table args[3] times, mirrored by
 * args[2]. */
u32 cmd_play_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *args)
{
    obj_set_state(obj, 1);
    obj_save_anim(obj, args[3]);
    if (args[3] != 0)
    {
        OBJ_CALL(obj, setTableSprite, (u8)*args);
    }
    else
    {
        OBJ_CALL(obj, overrideTableSprite, (u8)*args);
    }
    obj_set_dir_anim(obj, args[1], 0);
    return thread_wait_for_anim(script->ctx, thread, obj->sprite, args[3], args[2]);
}

/* The block has been hit (0) or can be hit again (1). */
s8 cmd_use_up_block(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind)
{
    switch (*kind)
    {
    case 0:
        block_use_up(obj);
        break;
    case 1:
        block_refill(obj);
        break;
    }
    return 1;
}

s8 cmd_flip_object(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    TAKE_OBJECT(obj, script, args)
    obj->sprite->oam.flip.x ^= *args;
    return 1;
}

s8 cmd_set_palette_slot(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args)
{
    TAKE_OBJECT(obj, script, args)
    obj_set_palette_slot(obj, *args);
    return 1;
}

/* Whether walls (block[0] != 0) or objects stop the moves of the own object. */
s8 cmd_set_move_stops(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                      u32 *block)
{
    if (*block++ != 0)
        FIELD_OBJ_SET(obj, moveStopsAtTiles, *block)
    else
        FIELD_OBJ_SET(obj, moveStopsAtObjs, *block)
    return 1;
}

s8 cmd_branch(void *unused, struct ScriptThread *thread, u32 *src)
{
    thread->pc = *src;
    return 1;
}

/* Jumps to args[1] if the last script an object started is args[0]. */
s8 cmd_branch_if_last_script(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    u32 cur = gFieldScript->scriptId;
    u32 expect = *args++;
    if (cur == expect)
        thread->pc = *args;
    return 1;
}

s8 cmd_set_var_thread_runs(void *unused0, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    struct ScriptThread *asked = thread_by_number(args[1]);

    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], asked->flags & SCRIPT_RUNNING);
    return 1;
}

s8 cmd_branch_if_thread_runs(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *asked = thread_by_number(*args++);

    if (asked->flags & SCRIPT_RUNNING)
        thread->pc = *args;
    return 1;
}

/* Whether a second event script can start while one runs. */
s8 cmd_allow_second_event(void *unused0, void *unused1, u32 *args)
{
    gFieldScript->eventsOverlap = *args;
    return 1;
}

/* Ends the script of object cmd[0] and its move. */
s8 cmd_stop_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *cmd)
{
    struct FieldObj **entry = &SCRIPT_ROOM(script)->entries[cmd[0]];
    struct FieldObj *obj = *entry;
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
    {
        obj_end_move(obj);
    }
    if (thread->flags & SCRIPT_WAIT_MOTION)
    {
        obj_end_jump(*entry);
    }
    thread->flags = 0;
    thread->pc = thread->end;
    thread->returnPc = 0;
    return 1;
}

/* Waits while a script this thread started runs on object rec[1] (rec[0] = 0) or on any of the `count`
 * objects of the room. objRef is the object whose thread it is, otherwise `caller` is its number. */
s8 cmd_wait_object_script(struct ScriptTask *script, struct FieldObj *objRef, struct ScriptThread *thread,
                          u32 *rec, u32 callerArg, u32 countArg)
{
    u8 caller;
    u16 count;
    struct FieldObj **entry;
    s16 n;

    caller = callerArg;
    count = countArg;
    entry = SCRIPT_ROOM(script)->entries;
    if (objRef != NULL)
    {
        caller = objRef->index + FIELD_THREAD_OBJECT;
    }
    if (rec[0] == 0)
    {
        entry += rec[1];
        count = 1;
    }
    for (n = count; n > 0; n--, entry++)
    {
        struct FieldObj *obj = *entry;

        if ((obj->ai.thread.flags & SCRIPT_RUNNING) && obj->ai.thread.caller == caller)
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
    }
    return 1;
}

/* Pauses the script of object cmd[1] (cmd[0] = 0) or lets it go on (1). */
s8 cmd_pause_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *cmd)
{
    struct FieldObj *obj = script_object(script, cmd[1]);

    switch (cmd[0])
    {
    case 0:
        obj->ai.thread.flags |= SCRIPT_PAUSED;
        break;
    case 1:
        obj->ai.thread.flags &= ~SCRIPT_PAUSED;
        break;
    }
    return 1;
}

/* Whether the object is on its way and nothing that would stop it is in the way. */
u32 obj_move_is_free(void *unused, struct FieldObj *obj)
{
    if (obj->moveMode == 0)
    {
        return 0;
    }
    if (obj->moveStopsAtObjs && obj->objSides)
    {
        return 0;
    }
    if (!obj->moveStopsAtTiles)
    {
        return 1;
    }
    if (!HIT_TILE(obj))
    {
        return 1;
    }
    return 0;
}

/* Starts the script queued behind the one the thread has finished. */
void thread_start_queued(struct ScriptTask *script, struct ScriptThread *thread)
{
    if (thread->nextPc != 0 && SCRIPT_THREAD_IDLE(thread))
    {
        thread_start_script(script->ctx, thread, thread->nextPc, thread->nextEnd, thread->nextFlags,
                            thread->nextCaller);
    }
}

void field_script_check_jump(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj_jump_running(obj) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_MOTION;
    }
}

void field_script_check_move(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    if (obj_move_running(obj) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_MOVE;
    }
}

void field_script_check_scroll(struct ScriptTask *script, void *unused, struct ScriptThread *thread)
{
    if ((u8)room_is_scrolling(SCRIPT_ROOM(script)) == 0)
    {
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    }
}

/* Runs the commands of a thread until its script ends or waits. Returns 0 when it has no script. */
u32 field_script_run_thread(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread)
{
    u32 args[13];

    if (SCRIPT_THREAD_IDLE(thread))
        return 0;
    while (field_script_next_command(script, obj, thread) == 0)
    {
        script_fetch_command(thread, args, gGameVars, gFieldScript->vars, gGameVars->roomFlags, NULL);
        if (field_script_run_command(script, obj, thread, args) == 0)
            return 1;
    }
    return 1;
}

void script_task_destroy(struct Task *task, u32 flags)
{
    task->vtable = &gDefaultTaskDesc;
    task_remove(task, flags);
}

struct Task *script_task_init(struct Task *obj, u8 kind, const u8 *tag)
{
    task_insert(obj, kind, tag);
    obj->vtable = &gDefaultTaskDesc;
    return obj;
}

/* Makes the sprites for four emotes and loads their graphics. */
struct Emotes *battle_emotes_init(struct Emotes *table)
{
    struct Emote *entry;
    u16 slotMask;
    s16 i;

    entry = table->entries = heap_alloc_block(1, 0x40, gHeapTagBattleEmoteList);
    MEM_FILL(0, table->entries, 0x40);
    obj_palettes_load(7, 0x8001, 1, 0, 0, &slotMask, 0xF);
    load_sprite_tiles(0x8004);
    load_sprite_tile_map(0x8004);
    for (i = EMOTE_COUNT; i > 0; i--, entry++)
    {
        entry->entity = 0xFF;
        entry->sprite = sprite_new(0, 0xFFFFFFFF, 1, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);
    }
    return table;
}

/* Shows an emote at (baseX, baseY), or with `follow` at an object, for `lifetime` frames. Returns its
 * number, 0xFF: no room. */
u8 battle_emote_show(struct Emotes *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY,
                     u8 lifetime)
{
    struct Emote *entry;
    struct Sprite *sprite;
    s16 slot;

    for (slot = 0, entry = table->entries; slot < EMOTE_COUNT; slot++, entry++)
    {
        if (entry->inUse == 0)
        {
            sprite = entry->sprite;
            if (SPRITE_ID(sprite) != 0x8004)
            {
                hidden_sprite_set_id(sprite, 0x8004);
            }
            sprite_set_anim(sprite, record, -1, NULL, 0);
            entry->entity = objIndex;
            entry->follow = follow;
            entry->baseX = baseX;
            entry->baseY = baseY;
            entry->offsetX = 0;
            entry->offsetY = 0;
            entry->lifetime = lifetime;
            entry->inUse = 1;
            sprite_set_priorities(sprite, 1);
            sprite->depth = 0;
            sprite_show(sprite);
            return slot;
        }
    }
    return 0xFF;
}
