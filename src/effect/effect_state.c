/* The field's scripts: the task that runs their threads, watches, motions and the shake of the screen, the task
 * of the side thread, and most of the commands only the field's scripts have (field_script_run_command). */

#include "global.h"
#include "struct/screen_timer.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/script.h"
#include "struct/task.h"
#include "struct/sys.h"
#include "text/text_window.h"
#include "scene/scene_modes.h"
#include "effect/effect_state.h"
#include "field/map_loader.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/entity_update.h"
#include "script/entity_cmds.h"
#include "system/agb_main.h"
#include "field/obj_entry_update.h"
#include "field/pair_setup.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "scene/pair_frame.h"
#include "scene/scene_obj_state.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "text/speech_box.h"
#include "field/obj_tweens.h"
#include "text/text_box.h"
#include "struct/room.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "struct/field_obj.h"

/* Tests one kind of condition for a watch */
typedef u32 (*ScriptCondition)(struct Room *room, struct ScriptWatch *watch);

/* A speed in a script command: pixels a frame, or sixteenths with bit 6 set */
#define SCRIPT_SPEED(value) (((value) & 0x40) ? (((value) & 0xF) << 4) : ((value) << 8))

/* Arguments of cmd_set_var_entity_property */
struct EntityPropCmd
{
    s16 var; /* variable to set */
    u8 filler2[2];
    u32 property; /* enum EntityProperty */
    u32 entity; /* index into the room's entries */
};

enum EntityProperty
{
    ENTITY_PROP_X, /* world x, pixels */
    ENTITY_PROP_Y, /* world y, pixels */
    ENTITY_PROP_HEIGHT, /* height plus its offset, pixels */
    ENTITY_PROP_FACING, /* one of 8 */
    ENTITY_PROP_TOUCHED_BY, /* the bro who touches it, else 0xFF */
    ENTITY_PROP_TOUCHED_INDEX,
    ENTITY_PROP_MOVE_SPEED, /* in pixels, below 1 in quarters: (n << 2) | 0x40 */
    ENTITY_PROP_SCREEN_X,
    ENTITY_PROP_SCREEN_Y,
    ENTITY_PROP_ANIM_FRAME,
    ENTITY_PROP_TABLE_VALUE, /* bro_button_value */
    ENTITY_PROP_COLLISION_MASK, /* obj_collision_mask */
};

/* Arguments of cmd_reinit_object and cmd_reinit_object_tiles. flags: bit 0 is obj_reinit's flag, bit 1 its
 * keep argument */
struct ReinitBlock
{
    u16 id;
    u16 unk2;
    u32 flags;
    u8 b8; /* obj_reinit's dir */
    u8 filler9[3];
    s32 x;
    s32 y;
    s32 z;
    s8 v;
    u8 filler19[3];
    s32 w;
};

/* Arguments of cmd_place_at_point */
struct PlaceArgs
{
    s32 inTiles; /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unk10;
    s32 warp; /* obj_place's copy flag: the position becomes the object's base too */
    s32 relative; /* add to the object's position instead of setting it */
};

/* Arguments of cmd_set_var_direction; from and to are entries of the room */
struct VarDirCmd
{
    s16 var;
    u16 unk2;
    u32 flag;
    u32 from;
    u32 to;
};

extern const u8 gHeapTagFieldTextSprites[];
extern const struct TaskDesc gFieldScriptClass;
extern const ScriptCondition gScriptConditions[];
extern const u8 gHeapTagFieldText[];
extern const u8 gHeapTagFieldTextMap[];
extern const u8 gHeapTagFieldScript[];
extern const struct TaskDesc gSideScriptClass;
extern struct FieldScript *gSideScript;

/* Script command: shows a speech box above (or beside) entity args[1]. The tail points at the entity, and
 * the box stays on the screen and clear of the leading bro. */
s8 cmd_show_speech_box(struct ScriptTask *owner, void *unused, u32 *args)
{
    struct FieldObj *speaker;
    s32 boxX;
    s32 boxY;
    s32 leadX;
    s32 leadY;
    s16 tailX;
    u8 boxH;
    u32 flags;

    speaker = SCRIPT_ROOM(owner)->entries[args[1]];
    entity_camera_offset(SCRIPT_ROOM(owner), args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextWidthTable[(u8)args[2]];
    flags = SPEECH_BOX_FLAGS(args[3]);
    SPEECH_BOX_FIT_ROWS(boxH, flags);
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        struct Room *room = SCRIPT_ROOM(owner);
        u32 leadIdx = room->leader;
        struct FieldObj *leader = *(room->entries + leadIdx);

        entity_camera_offset(room, leadIdx, &leadX, &leadY);
        SPEECH_BOX_AVOID_LEADER(boxX, boxY, boxH, speaker->spriteHeight, leadX, leadY, leader->spriteHeight,
                                tailX, flags);
    }
    else if (flags & SPEECH_BOX_TAIL_SLANTED)
    {
        SPEECH_BOX_SLANT_TAIL(tailX, flags);
    }
    SPEECH_BOX_SHOW(gFieldText, args, boxX, boxY, tailX, boxH, speaker->spriteHeight, flags, 0xC8);
    return 1;
}

/* Script command: shows sprite record args[1] at (args[3], args[4]) for args[5] frames (0xFF: the
 * record's usual time). With args[2] set it stays above the head of entity args[0]. */
s8 cmd_show_slot_sprite(struct ScriptTask *owner, void *unused, u32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u32 index = args[0];
    struct Room *room = SCRIPT_ROOM(owner);
    struct FieldObj *obj = *(room->entries + index);
    u32 slot;

    offsetY = 0;
    offsetX = 0;
    if (args[2] != 0)
    {
        entity_camera_offset(room, index, &offsetX, &offsetY);
        offsetY = offsetY - obj->spriteHeight;
    }
    if (args[5] == 0xFF)
    {
        args[5] = gClaimKindTable[args[1]];
    }
    slot = claim_table_slot(gFieldTextSprites, args[0], args[1], args[2], args[3], args[4], args[5]);
    /* 0x3F: no free slot */
    if (slot != 0x3F)
    {
        struct SlotEntry *entry = &gFieldTextSprites->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        update_slot_bounds(gFieldTextSprites, slot);
    }
    return 1;
}

/* Script command: how the bros go on together. It waits while one of them is on his way to the other. 0-3
 * let them part (bit 0 with a switch of the leader), 4 lines them up at once and 7 with a walk. */
s8 cmd_bros_formation(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 cmd;

    if ((u8)(room->phase - ROOM_BROS_JOIN) <= ROOM_FILL_WATER - ROOM_BROS_JOIN)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    cmd = cmds[0];
    if (cmd > 7)
    {
        return 1;
    }
    switch (cmd)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        bros_part(SCRIPT_ROOM(owner), cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case 4:
        bros_join(SCRIPT_ROOM(owner), 0);
        break;
    case 5:
        SCRIPT_ROOM(owner)->together = 0;
        /* fall through */
    case 6:
    {
        struct Room *target = SCRIPT_ROOM(owner);
        u32 bit = cmds[0] - 5;
        target->joinsOnTouch = bit;
        break;
    }
    case 7:
        bros_join(SCRIPT_ROOM(owner), 1);
        break;
    }
    return 1;
}

/* Script command: jumps to cmds[1] if condition cmds[0] about the bros holds. 0-4 ask which shots are in
 * the air, 6 whether the game was just loaded (which it then forgets), 9 whether they are in mid jump. */
s8 cmd_branch_if_bros(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds)
{
    u32 cond = *cmds++;

    if (cond > 0xB)
    {
        return 1;
    }
    switch (cond)
    {
    case 0:
        if (bros_shot_state(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 1:
        if (bros_shot_state(SCRIPT_ROOM(owner)) > 1)
        {
            thread->pc = *cmds;
        }
        break;
    case 2:
        if (bros_shot_state(SCRIPT_ROOM(owner)) == 2)
        {
            thread->pc = *cmds;
        }
        break;
    case 3:
        if (bros_shot_state(SCRIPT_ROOM(owner)) == 4)
        {
            thread->pc = *cmds;
        }
        break;
    case 4:
        if (bros_shot_state(SCRIPT_ROOM(owner)) == 3)
        {
            thread->pc = *cmds;
        }
        break;
    case 5:
        if (SCRIPT_ROOM(owner)->front->u.bro.button->actionSet == ACTIONS_BARREL ||
            SCRIPT_ROOM(owner)->back->u.bro.button->actionSet == ACTIONS_BARREL)
        {
            thread->pc = *cmds;
        }
        break;
    case 6:
        if (SCRIPT_ROOM(owner)->fromSave)
        {
            thread->pc = *cmds;
        }
        SCRIPT_ROOM(owner)->fromSave = 0;
        break;
    case 7:
        if (SCRIPT_ROOM(owner)->cameSurfing)
        {
            thread->pc = *cmds;
        }
        break;
    case 8:
        if (bros_dashing(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 9:
        if (bros_pair_jumping(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 10:
        if (SCRIPT_ROOM(owner)->unkF8_2)
        {
            thread->pc = *cmds;
        }
        break;
    case 11:
        if (!SCRIPT_ROOM(owner)->unkF8_2)
        {
            thread->pc = *cmds;
        }
        break;
    }
    return 1;
}

/* Script command: marks object record cmds[1] of area cmds[0] as done or not (cmds[2]). Only records of
 * kind 3 have such a flag. Area 0x3FF means the records of all areas. */
s8 cmd_set_record_done(void *unused0, void *unused1, u32 *cmds)
{
    if (cmds[0] != 0x3FF)
    {
        const struct AreaEntry *areaEntry = &gAreaEntryTable[cmds[0]];
        u8 *recordSet;
        u8 *records;
        u8 *record;

        cmds++;
        recordSet = *(gRecordPtrTable + areaEntry->recordSet);
        /* the set's bytes 6-7 hold how far back its 20-byte records start */
        records = recordSet - ((recordSet[7] << 8) | recordSet[6]);
        record = records + *cmds++ * 20;

        if (((record[0x12] >> 3) & 7) == 3)
        {
            u32 id =
                (((u32)record[0xF] << 24) | (record[0xE] << 16) | (record[0xD] << 8) | record[0xC]) >> 10;

            set_flag(NULL, NULL, id + 0x960, *cmds);
        }
    }
    else
    {
        register struct GameVars *vars asm("r4") = gSaveData;
        u32 *flagWord;
        u32 fill;

        flagWord = &vars->flags[0x960 / 32];
        if (cmds[2] != 0)
            fill = -1;
        else
            fill = 0;
        cmds[0] = fill;
        *flagWord = fill;
        flagWord = &vars->flags[0x960 / 32 + 1];
        MEM_FILL(cmds[0], flagWord, 0xFC);
        flagWord = &vars->flags[0x960 / 32 + 63];
        *flagWord = cmds[0];
    }
    return 1;
}

/* Script command: sets one flag of entity cmds[0] or, for kinds 1 to 3, one of the room. */
s8 cmd_set_entity_or_room_flag(struct ScriptTask *owner, void *unused, u32 *cmds)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 index;
    struct FieldObj *obj;
    s32 kind;

    index = *cmds++;
    obj = room->entries[index];
    kind = *cmds++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *cmds;
        obj->u.bro.onlyMeetsBoards = value;
        break;
    }
    case 1:
    {
        u32 value = *cmds;
        room->noCombos = value;
        break;
    }
    case 2:
    {
        u32 value = *cmds;
        room->unk20B_5 = value;
        break;
    }
    case 3:
        room->unk26A_6 = *cmds;
        break;
    }
    return 1;
}

/* Script command: stores one value of the room in script variable cmd[0]. */
s8 cmd_set_var_room_value(struct ScriptTask *owner, struct ScriptThread *thread, s32 *cmd, u32 *vars)
{
    switch (cmd[1])
    {
    case 0:
        set_var(gFieldScript->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->room);
        break;
    case 1:
        set_var(gFieldScript->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->camX);
        break;
    case 2:
        set_var(gFieldScript->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->camY);
        break;
    case 3:
        set_var(gFieldScript->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->waterShots);
        break;
    case 4:
        set_var(gFieldScript->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->timer);
        break;
    }
    return 1;
}

/* Script command: stores one property of a field entity in a script variable. */
s8 cmd_set_var_entity_property(struct ScriptTask *owner, struct ScriptThread *thread,
                               struct EntityPropCmd *cmd, u32 *vars)
{
    struct FieldObj *entity = SCRIPT_ROOM(owner)->entries[cmd->entity];
    s32 value;
    s32 other;

    switch (cmd->property)
    {
    case ENTITY_PROP_X:
        value = entity->posX / 0x100;
        break;
    case ENTITY_PROP_Y:
        value = entity->posY / 0x100;
        break;
    case ENTITY_PROP_HEIGHT:
        value = (entity->posZ + entity->zOffset) / 0x100;
        break;
    case ENTITY_PROP_FACING:
        value = entity->dir;
        break;
    case ENTITY_PROP_TOUCHED_BY:
    {
        struct FieldObj *front = SCRIPT_ROOM(owner)->front;
        struct FieldObj *back = SCRIPT_ROOM(owner)->back;
        if (front->u.bro.contactIndex == cmd->entity)
        {
            value = front->index;
        }
        else if (back->u.bro.contactIndex == cmd->entity)
        {
            value = back->index;
        }
        else
        {
            value = 0xFF;
        }
        break;
    }
    case ENTITY_PROP_TOUCHED_INDEX:
        value = (u8)entity->touchedIndex;
        break;
    case ENTITY_PROP_MOVE_SPEED:
    {
        s16 speed = entity->moveSpeed;

        value = speed >> 8;
        if (value == 0)
        {
            value = ((speed >> 4) & 0xC) | 0x40;
        }
        break;
    }
    case ENTITY_PROP_SCREEN_X:
        entity_camera_offset(SCRIPT_ROOM(owner), cmd->entity, &value, &other);
        break;
    case ENTITY_PROP_SCREEN_Y:
        entity_camera_offset(SCRIPT_ROOM(owner), cmd->entity, &other, &value);
        break;
    case ENTITY_PROP_ANIM_FRAME:
        value = entity->sprite->frame;
        break;
    case ENTITY_PROP_TABLE_VALUE:
        value = bro_button_value(SCRIPT_ROOM(owner), cmd->entity);
        break;
    case ENTITY_PROP_COLLISION_MASK:
        value = obj_collision_mask(SCRIPT_ROOM(owner), cmd->entity);
        break;
    }
    set_var(vars, thread->vars, gSaveData->roomFlags, NULL, cmd->var, value);
    return 1;
}

/* Script command: sets the four edges of one of a watch's boxes. args: the watch, flags (bit 0 picks the
 * box, bit 1 means tiles), left, back, right and front. */
s8 cmd_set_watch_rect(void *unused0, void *unused1, u32 *args)
{
    s32 i;
    struct FieldScriptState **state = &gFieldScript;
    u32 slot = *args++;
    struct ScriptWatch *watch = &(*state)->watches[slot];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (i = 0; i < 4; i++)
            args[i] <<= 4;
    }
    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args;
    return 1;
}

/* Script command: like cmd_set_watch_rect with the height too: left, back, above, right, front and below. */
s8 cmd_set_watch_box(void *unused0, void *unused1, u32 *args)
{
    s32 i;
    struct FieldScriptState **state = &gFieldScript;
    u32 slot = *args++;
    struct ScriptWatch *watch = &(*state)->watches[slot];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        for (i = 0; i < 6; i++)
            args[i] <<= 4;
    }
    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[4] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args++;
    box->box[5] = *args;
    return 1;
}

/* Script command: sets up a watch (kind, mode, expected answer, delay, script) and turns it on. obj is
 * the object it is for, or NULL. */
s8 cmd_start_watch(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *cmds)
{
    struct ScriptWatch *watch;

    gFieldScript->watchMask |= 1 << *cmds;
    watch = &gFieldScript->watches[*cmds++];
    watch->kind = *cmds++;
    watch->mode = *cmds++;
    watch->expect = *cmds++;
    watch->delay = *cmds++;
    watch->script = *cmds;
    if (obj != NULL)
    {
        watch->obj = obj;
    }
    return 1;
}

/* Runs commands of a thread until one of them yields, or the script is over (cmd and done are scratch variables) */
#define RUN_SCRIPT_THREAD(owner, thread, cmd, done)                                                       \
    done = field_script_next_command(owner, NULL, thread);                                                \
    while (done == 0)                                                                                     \
    {                                                                                                     \
        decode_stream_run(thread, cmd, gSaveData, gFieldScript->vars, gSaveData->roomFlags, (u32 *)done); \
        if ((u8)field_script_run_command(owner, NULL, thread, cmd) == 0)                                  \
        {                                                                                                 \
            break;                                                                                        \
        }                                                                                                 \
        done = field_script_next_command(owner, NULL, thread);                                            \
    }

/* Runs the side thread for one frame. While it waits for the camera, it keeps scrolling the camera
 * instead. */
void side_script_update(struct FieldScript *script)
{
    u8 *curThread = &gFieldScript->curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;
    side_script_update_waits(script);
    *curThread = FIELD_THREAD_SIDE;
    thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
    if ((thread->flags & SCRIPT_WAIT_SCROLL) != 0)
    {
        sprites_obj_step_move(SCRIPT_ROOM(script->base));
        return;
    }
    if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) != 0)
    {
        return;
    }
    owner = script->base;
    idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
    if (idle)
    {
        return;
    }
    RUN_SCRIPT_THREAD(owner, thread, cmd, done);
}

/* Constructor of the field's script task. With inCharge set it builds its virtual base (the task) too;
 * otherwise a derived constructor owns the base, and the class gets a stack copy whose offset fits this
 * object. */
struct FieldScript *field_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag)
{
    struct TaskDesc vtblCopy;
    struct Task *baseTask;
    u8 *copy;
    u8 *taskStart;
    u8 prio;

    prio = kind;
    if (inCharge != 0)
    {
        baseTask = &script->task.task;
        script->base = (struct ScriptTask *)baseTask;
        task_insert(baseTask, prio, tag);
        baseTask->vtable = &gDefaultTaskDesc;
    }
    script->base->task.vtable = &gFieldScriptClass;
    if (inCharge == 0)
    {
        vtblCopy = gFieldScriptClass;
        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u32)script - (u32)taskStart + gFieldScriptClass.thisOffset;
    }

    gFieldScript = heap_alloc_raw(1, sizeof(struct FieldScriptState), gHeapTagFieldScript);
    MEM_FILL(0, gFieldScript, sizeof(struct FieldScriptState));
    gSaveData->cmdHasExtraArg = gTextExtraFlagPtrs[SCRIPT_COMMANDS_FIELD];
    gSaveData->cmdArgCount = gTextCountPtrs[SCRIPT_COMMANDS_FIELD];
    gSaveData->cmdArgWidth = gTextKindPtrs[SCRIPT_COMMANDS_FIELD];
    gSaveData->cmdArgSigned = gTextModePtrs[SCRIPT_COMMANDS_FIELD];
    gSaveData->cmdFirstArg = gTextHalfPtrs[SCRIPT_COMMANDS_FIELD];

    gFieldText = NULL;
    gFieldTextSprites = NULL;
    gCurObj->x = gCurObj->y = 0;
    return script;
}

/* Runs the field's scripts for one frame: the waits and watches, the room's and the event threads, the
 * objects' own threads, then the shake, the motions and the text. */
void field_script_update(struct FieldScript *script)
{
    u8 *curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;

    curThread = &gFieldScript->curThread;
    field_script_update_waits(script);
    *curThread = 0;
    thread = gFieldScript->threads;
    do
    {
        if (thread->flags & SCRIPT_WAIT_SCROLL)
        {
            sprites_obj_step_move(SCRIPT_ROOM(script->base));
        }
        else if ((thread->flags & (SCRIPT_WAIT_TIMER | SCRIPT_PAUSED)) == 0)
        {
            owner = script->base;
            idle = (thread->flags ^ SCRIPT_RUNNING) & SCRIPT_RUNNING;
            if (!idle)
            {
                RUN_SCRIPT_THREAD(owner, thread, cmd, done);
            }
        }
        (*curThread)++;
        thread++;
    } while (*curThread <= FIELD_THREAD_EVENT_2);
    update_owner_objects(script->base);
    field_script_step_shake(script);
    field_script_step_motions(script);
    if (gFieldText->obj->visibleSlots != 0)
    {
        gFieldText->obj->visibleSlots = text_layer_step(gFieldText);
        update_box_and_scroll(gFieldText);
    }
}

/* Shows text in a window that is centred on the screen at height y and as wide as the text, or as `width`
 * tiles. */
void field_script_show_window(u32 unused, u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = gTextWidthTable[0];
    s32 x;
    const u8 *pal;

    if (width == 0)
    {
        width = (((text_run_layout(gFieldText, text, 0) >> 16) & 0xFF) + 7) >> 3;
    }
    x = 0x70 - (width + 2) * 4;
    if (x < 0)
    {
        x = 10;
    }
    else if (x > 0xE8 - width * 8)
    {
        x = 0xE8 - width * 8;
    }
    if (top < 0)
    {
        top = 10;
    }
    else if (top > 0x94 - lines * 8)
    {
        top = 0x94 - lines * 8;
    }
    pal = gRomPaletteStatus;
    if (gSys.gbPlayer != 0)
    {
        pal += 0x20;
    }
    CpuFastCopy(pal, BG_PALETTE(15), 0x20);
    gSys.bgPalDirty |= 0x8000;
    draw_text_box(gFieldText, 4, x, top, width, lines, 0, 0x803, 0, text - 2);
}

/* Counts down the sprites shown over the text box and keeps those that follow an entity above its head. */
void field_script_update_sprites(struct FieldScript *script)
{
    struct SlotEntry *slot;
    s16 i;
    s32 x;
    s32 y;
    u8 idx;

    i = 0;
    slot = gFieldTextSprites->entries;
    for (; i < SLOT_TABLE_COUNT; i++, slot++)
    {
        if (slot_countdown(gFieldTextSprites, (idx = i)) != 0)
        {
            if (slot->follow != 0)
            {
                struct Room *room = SCRIPT_ROOM(script->base);
                struct FieldObj *obj = room->entries[slot->objIndex];

                entity_camera_offset(room, slot->objIndex, &x, &y);
                y = y - obj->spriteHeight;
                slot->offsetX = x;
                slot->offsetY = y;
            }
            update_slot_bounds(gFieldTextSprites, idx);
        }
    }
}

/* Starts the scripts of a new room: each object's own one, and script `pc` in the room's thread. The
 * watches are held back for 16 frames. */
void field_script_start_room(struct FieldScript *script, u32 pc)
{
    struct Room *room;
    struct FieldObj **entry;
    s16 left;
    const struct TaskDesc *vtbl;

    gFieldScript->keysSet = 0;
    gFieldScript->keysThread = 0;
    gFieldScript->keys[2] = 0;
    gFieldScript->keys[1] = 0;
    gFieldScript->keys[0] = 0;
    gFieldScript->watchDelay = 16;
    ((void (*)(struct Room *))apply_key_filter)(SCRIPT_ROOM(script->base)); /* called without its key mask */
    room = SCRIPT_ROOM(script->base);
    left = room->entryCount;
    entry = room->entries;
    while (left > 0)
    {
        struct FieldObj *obj = *entry;

        reset_obj_params_b(script->base->ctx, &(*entry)->ai.thread, (*entry)->defWord0, 0, SCRIPT_RUNNING,
                           0xFF);
        entry++;
        left--;
    }
    vtbl = script->base->task.vtable;
    vtbl->run((u8 *)script->base + vtbl->thisOffset);
    reset_obj_params_b(script->base->ctx, &gFieldScript->threads[FIELD_THREAD_ROOM], pc, 0, SCRIPT_RUNNING,
                       0xFF);
}

/* cmd_start_thread kind: event thread 1, else 2 */
#define START_THREAD_1_OR_2 2

/* Starts script `pc` for entry `index` of the room on a free event thread. The object waits meanwhile,
 * and FIELD_VAR_STAGE tells the script how it was touched (stage, or varArg + 7). */
void field_script_start_object_event(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg,
                                     u8 stageMask, u16 scriptId)
{
    struct FieldObj *obj;
    u32 startArgs[2];
    struct FieldScriptState *state;
    s32 held;
    u16 flags;

    obj = *(SCRIPT_ROOM(script->base)->entries + index);
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    state = gFieldScript;
    held = 0;
    if (state->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (state->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
        {
            return;
        }
        if (!state->eventsOverlap)
        {
            return;
        }
        held = 1;
    }
    state->heldMask |= 1 << held;
    state->heldObj[held] = index;
    gFieldScript->heldHeading[held] = obj->heading;
    flags = SCRIPT_SUSPENDED | obj->ai.thread.flags;
    obj->ai.thread.flags = flags;
    obj->speedY = 0;
    obj->speedX = 0;
    if (varArg != 0)
    {
        set_var(gFieldScript->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_STAGE, varArg + 7);
    }
    else
    {
        if (obj->unk20C_4 & stageMask)
        {
            obj_set_dir(obj, stage);
        }
        set_var(gFieldScript->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_STAGE, stage);
    }
    set_var(gFieldScript->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_START_ARG, index);
    cmd_start_thread(script->base, &gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Sets BG0 up as the text layer, with its tile map and tiles at the given offsets in VRAM. */
void field_script_init_text(struct FieldScript *script, u16 screenOfs, u16 charOfs)
{
    struct FieldScriptState *state = gFieldScript;
    u16 *mapBuf;
    u32 zero;

    REG_BUF_BG0HOFS = zero = 0;
    REG_BUF_BG0VOFS = zero;
    REG_BUF_BG0CNT = (((screenOfs >> 11) & 0x1F) << 8) | (((charOfs >> 14) & 3) << 2);
    gFieldText = init_text_obj(heap_alloc2(sizeof(struct TextHolder), 0, gHeapTagFieldText, zero),
                               0x06000020 + charOfs, 0x4AE0, 6);
    MEM_FILL(0x01800180, (void *)(0x06000000 + screenOfs), 0x800);
    MEM_FILL(0, (void *)(0x06000000 + charOfs), 0x20);
    mapBuf = heap_alloc_raw(1, 0x800, gHeapTagFieldTextMap);
    gFieldScript->mapBuf = mapBuf;
    MEM_FILL(0x01800180, mapBuf, 0x800);
    flags_vars_setup_bg_layer(gFieldText, 0, 0xF, gFieldScript->mapBuf, 2, 0x180,
                              &state->vars[SCRIPT_VAR(52)], (u16 *)&state->vars[SCRIPT_VAR(50)],
                              &state->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)]);
}

/* Clears the state of the scripts for a new room, except for the side thread. */
void field_script_reset(struct FieldScript *script)
{
    struct ScriptThread *thread = gFieldScript->threads;
    s16 i;
    vu16 zero;

    for (i = 0; i <= 3; i++)
    {
        if (i != FIELD_THREAD_SIDE)
        {
            MEM_FILL(0, thread, sizeof(struct ScriptThread));
        }
        thread++;
    }
    zero = 0;
    cpu_set((void *)&zero, gFieldScript->heldObj, CPU_SET_SRC_FIXED | 2 / 2);
    MEM_FILL(0, gSaveData->roomFlags, 8);
    zero = 0;
    cpu_set((void *)&zero, gSaveData->roomVars8, CPU_SET_SRC_FIXED | 0x20 / 2);
    gFieldScript->eventsOverlap = 0;
    gFieldScript->brosMarked = 0;
    gFieldScript->heldMask = 0;
    gFieldScript->watchMask = 0;
    gFieldScript->watchDelay = 0;
    gFieldScript->unk55B_5 = 0;
    gFieldScript->shakeMode = SHAKE_OFF;
}

/* Lets the threads and objects go on whose waits are over, and starts the script of each watch whose
 * condition holds. */
void field_script_update_waits(struct FieldScript *script)
{
    s16 i = 3;
    struct ScriptThread *thread = gFieldScript->threads;
    u16 *flags = &thread->flags;
    struct ScriptThread *objThread;
    struct Room *room;
    struct FieldObj **entry;
    struct ScriptWatch *watch;
    struct ScriptWatch *next;
    u32 mask;
    struct FieldObj *obj;

    for (; i > 0; i--, flags += sizeof(struct ScriptThread) / 2, thread++)
    {
        if ((*flags & SCRIPT_WAIT_SCROLL) && (u8)obj_has_pending_bits(SCRIPT_ROOM(script->base)) == 0)
            *flags ^= SCRIPT_WAIT_SCROLL;
        if (*flags & SCRIPT_WAIT_TIMER)
            tick_obj_timer(script->base->ctx, thread);
    }

    room = SCRIPT_ROOM(script->base);
    i = room->entryCount;
    entry = room->entries;
    for (; i > 0; i--, entry++)
    {
        objThread = &(*entry)->ai.thread;
        if ((objThread->flags & (SCRIPT_SUSPENDED | SCRIPT_PAUSED)) == 0)
        {
            if ((objThread->flags & SCRIPT_WAIT_MOVE) && obj_move_running(*entry) == 0)
                objThread->flags ^= SCRIPT_WAIT_MOVE;
            if ((objThread->flags & SCRIPT_WAIT_MOTION) && obj_jump_running(*entry) == 0)
                objThread->flags ^= SCRIPT_WAIT_MOTION;
            if (objThread->flags & SCRIPT_WAIT_ANIM)
                update_obj_sub_state(script->base, *entry, objThread);
            if ((objThread->flags & SCRIPT_WAIT_SCROLL) &&
                (u8)obj_has_pending_bits(SCRIPT_ROOM(script->base)) == 0)
                objThread->flags ^= SCRIPT_WAIT_SCROLL;
            if (objThread->flags & SCRIPT_WAIT_TIMER)
                tick_obj_timer(script->base->ctx, objThread);
        }
    }

    if (gFieldScript->watchDelay != 0)
    {
        gFieldScript->watchDelay--;
        return;
    }
    next = gFieldScript->watches;
    mask = gFieldScript->watchMask;
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            watch = next;
            obj = watch->obj;
            if (obj == NULL || obj->type != FIELD_OBJ_ENEMY ||
                (obj->u.enemy.behaves && obj->u.enemy.afterBattle == 0))
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if ((u8)gScriptConditions[watch->kind](SCRIPT_ROOM(script->base), next) ==
                             watch->expect &&
                         (obj == NULL || (!obj->ai.busy && obj->active)))
                {
                    set_obj_mode(script->base, obj, watch->mode, watch->script);
                    gFieldScript->watchMask &= ~(1 << i);
                    obj->ai.thread.flags &= 0xF3FF;
                }
            }
        }
        mask >>= 1;
        next++;
    }
}

/* Shakes the screen for one frame: the room's x or y offset swings between -shakeAmp and shakeAmp. */
void field_script_step_shake(struct FieldScript *script)
{
    u16 edge;
    s16 magnitude;
    s16 *offset;
    s16 value;

    if (gFieldScript->shakeCount == 0 && gFieldScript->shakeMode == SHAKE_OFF)
        return;
    if (gFieldScript->shakeVertical)
        offset = &SCRIPT_ROOM(script->base)->shakeY;
    else
        offset = &SCRIPT_ROOM(script->base)->shakeX;
    *offset += gFieldScript->shakeStep;
    if (*offset >= 0)
    {
        magnitude = *offset;
        edge = gFieldScript->shakeAmp;
    }
    else
    {
        magnitude = -*offset;
        edge = -gFieldScript->shakeAmp;
    }
    if (magnitude >= gFieldScript->shakeAmp)
    {
        if (gFieldScript->shakeCount != 0)
        {
            if (--gFieldScript->shakeCount == 0)
            {
                gFieldScript->shakeMode = SHAKE_SETTLE;
            }
        }
        do
        {
            *offset = edge;
        } while (0);
        gFieldScript->shakeStep *= -1;
    }
    /* the same variable holds the offset of the mode's byte */
    edge = 0x55F;
    if ((((u8 *)gFieldScript)[edge] & (3 << 5)) == SHAKE_SETTLE << 5)
    {
        edge = gFieldScript->shakeStep;
        magnitude = *offset;
        value = *offset;
        if (value < 0)
            magnitude = value * -1;
        if ((s16)edge < 0)
            edge = (s16)edge * -1;
        if (magnitude - (s16)edge <= 0)
        {
            SCRIPT_ROOM(script->base)->shakeY = 0;
            SCRIPT_ROOM(script->base)->shakeX = 0;
            (*(struct FieldScriptState *volatile *)&gFieldScript)->shakeMode = SHAKE_OFF;
        }
    }
}

/* Moves each running motion one step toward its target; it ends when both axes have arrived. Motions 1
 * and 2 are the offsets of the map's layers. */
void field_script_step_motions(struct FieldScript *script)
{
    struct MotionSlot *slot;
    s32 i;
    s16 arrived;
    s32 pixelMask;

    slot = gFieldScript->motions;
    i = 0;
    pixelMask = ~0xFF;
    for (; i <= 3; slot++, i++)
    {
        if (((gFieldScript->motionMask >> i) & 1) != 0)
        {
            /* bit 0: x has arrived, bit 1: y has */
            arrived = 0;
            if (slot->vx >= 0)
            {
                if (slot->x - slot->xBase > 0xFF)
                {
                    slot->xBase = slot->x & pixelMask;
                }
                slot->x = slot->x + slot->vx;
                if ((slot->xLim << 8) <= slot->x)
                {
                    slot->x = slot->xLim << 8;
                    arrived = 1;
                }
            }
            else
            {
                if (slot->xBase - slot->x > 0xFF)
                {
                    slot->xBase = slot->x & pixelMask;
                }
                slot->x = slot->x + slot->vx;
                if ((slot->xLim << 8) >= slot->x)
                {
                    slot->x = slot->xLim << 8;
                    arrived = 1;
                }
            }
            if (slot->vy >= 0)
            {
                if (slot->y - slot->yBase > 0xFF)
                {
                    slot->yBase = slot->y & pixelMask;
                }
                slot->y = slot->y + slot->vy;
                if ((slot->yLim << 8) <= slot->y)
                {
                    slot->y = slot->yLim << 8;
                    arrived = arrived | 2;
                }
            }
            else
            {
                if (slot->yBase - slot->y > 0xFF)
                {
                    slot->yBase = slot->y & pixelMask;
                }
                slot->y = slot->y + slot->vy;
                if ((slot->yLim << 8) >= slot->y)
                {
                    slot->y = slot->yLim << 8;
                    arrived = arrived | 2;
                }
            }
            switch (i)
            {
            case 1:
            case 2:
            {
                struct Room *room = SCRIPT_ROOM(script->base);
                void *map = room->map;
                u8 kind = i - 1;
                s32 dx = slot->x - slot->xBase;
                s32 dy;
                s32 dxPixels;
                s32 dyPixels;
                if (dx < 0)
                {
                    dx += 0xFF;
                }
                dxPixels = (dx << 8) >> 16; /* (s16)(dx / 0x100) */
                dy = slot->y - slot->yBase;
                if (dy < 0)
                {
                    dy += 0xFF;
                }
                dyPixels = (dy << 8) >> 16;
                field_map_move_layer(map, kind, dxPixels, dyPixels);
            }
            }
            if (arrived == 3)
            {
                gFieldScript->motionMask &= ~(1 << i);
            }
        }
    }
}

/* Frees the text layer and the sprites shown over the text box. */
void field_script_free_text(struct FieldScript *script)
{
    heap_free(gFieldScript->mapBuf);
    gFieldScript->mapBuf = NULL;
    if (gFieldText != NULL)
    {
        release_obj_parts(gFieldText, 3);
        gFieldText = NULL;
    }
    if (gFieldTextSprites != NULL)
    {
        free_ptr_pair((void **)gFieldTextSprites, 3);
        gFieldTextSprites = NULL;
    }
}

/* Makes the table of the sprites shown over the text box, and says which tiles the script timer is drawn
 * with. */
void field_script_init_sprites(struct FieldScript *script, u16 timerTile, u8 timerPalette)
{
    gCurObj->tile = timerTile;
    gCurObj->palette = timerPalette;
    gFieldTextSprites =
        init_slot_table(heap_alloc2(sizeof(struct SlotTable), 0, gHeapTagFieldTextSprites, 0));
}

/* Ends what entry idx of the room is doing for its script and starts script `pc` in its thread. */
void field_script_restart_object(struct FieldScript *script, u8 idx, u32 pc)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(script->base)->entries + idx);
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
    {
        obj_end_move(obj);
    }
    if (thread->flags & SCRIPT_WAIT_MOTION)
    {
        obj_end_jump(obj);
    }
    if (thread->flags & SCRIPT_WAIT_ANIM)
    {
        obj_undo_override_0(obj);
    }
    reset_obj_params_b(script->base->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

/* Starts script `pc` on a free event thread, with `arg` in FIELD_VAR_START_ARG. */
void field_script_start_event(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId)
{
    u32 startArgs[2];

    if (gFieldScript->threads[FIELD_THREAD_EVENT_1].flags & SCRIPT_RUNNING)
    {
        if (gFieldScript->threads[FIELD_THREAD_EVENT_2].flags & SCRIPT_RUNNING)
        {
            return;
        }
        if (!gFieldScript->eventsOverlap)
        {
            return;
        }
    }
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    set_var(gFieldScript->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_START_ARG, arg);
    cmd_start_thread(script->base, &gFieldScript->threads[FIELD_THREAD_EVENT_1], startArgs);
    gFieldScript->scriptId = scriptId;
}

/* Removes the field's message (text box 4) from the screen. */
void field_script_clear_text_box(struct FieldScript *script)
{
    clear_slot_rect(gFieldText, 4);
    copy_map_rects(gFieldText, 0x10);
}

/* Destructor of the field's script task. flags bit 1: destroy its virtual base too, bit 0: free it. See
 * field_script_init for flags == 0. */
void field_script_destroy(struct FieldScript *script, u32 flags)
{
    struct TaskDesc vtblCopy;
    u8 *taskStart;
    u8 *copy;

    script->base->task.vtable = &gFieldScriptClass;
    if (flags == 0)
    {
        vtblCopy = gFieldScriptClass;
        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gFieldScriptClass.thisOffset;
    }

    text_window_close();
    heap_free(gFieldScript);
    if (flags & 2)
    {
        script->base->task.vtable = &gDefaultTaskDesc;
        task_remove(&script->base->task, 0);
    }
    if (flags & 1)
    {
        heap_free_b(script);
    }
}

/* Updates the waits of the side thread. */
void side_script_update_waits(struct FieldScript *script)
{
    struct ScriptThread *thread = &gFieldScript->threads[FIELD_THREAD_SIDE];

    if ((thread->flags & SCRIPT_WAIT_SCROLL) && (u8)obj_has_pending_bits(SCRIPT_ROOM(script->base)) == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    if (thread->flags & SCRIPT_WAIT_TIMER)
        tick_obj_timer(script->base->ctx, thread);
}

/* Destructor of the task that runs the side thread; flags as for field_script_destroy. */
void side_script_destroy(struct FieldScript *script, u32 flags)
{
    script->base->task.vtable = &gSideScriptClass;
    if (flags == 0)
    {
        struct TaskDesc vtblCopy = gSideScriptClass;
        u8 *copy;
        u8 *taskStart;

        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gSideScriptClass.thisOffset;
    }
    if (flags & 2)
    {
        script->base->task.vtable = &gDefaultTaskDesc;
        task_remove(&script->base->task, 0);
    }
    if (flags & 1)
        heap_free_b(script);
}

/* Constructor of the task that runs the side thread; inCharge as for field_script_init. */
struct FieldScript *side_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag)
{
    u8 prio = kind;

    if (inCharge != 0)
    {
        struct Task *baseTask = &script->task.task;

        script->base = (struct ScriptTask *)baseTask;
        task_insert(baseTask, prio, tag);
        baseTask->vtable = &gDefaultTaskDesc;
    }
    script->base->task.vtable = &gSideScriptClass;
    if (inCharge == 0)
    {
        struct TaskDesc vtblCopy = gSideScriptClass;
        u8 *copy;
        u8 *taskStart;

        script->base->task.vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)&script->base->task - 4;
        *(u16 *)(copy + 8) = (u8 *)script - taskStart + gSideScriptClass.thisOffset;
    }
    gSideScript = script;
    return script;
}

/* The thread waits until its object's move ends. */
void script_wait_for_move(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                          u32 unused)
{
    thread->flags |= SCRIPT_WAIT_MOVE;
}

/* Script command: jumps to block[2] if watch condition block[0] answers block[1]. */
s8 cmd_branch_if_condition(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                           u32 *block)
{
    struct ScriptWatch *watch = &gFieldScript->query;
    ScriptCondition *table;
    u8 result;
    if (obj != NULL)
        watch->obj = obj;
    table = (ScriptCondition *)gScriptConditions;
    result = table[block[0]](SCRIPT_ROOM(owner), watch);
    if (result == block[1])
        thread->pc = block[2];
    return 1;
}

/* Script command: turns off watch args[1]. A nonzero args[0] does nothing. */
s8 cmd_stop_watch(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 *args)
{
    u32 flag = *args++;
    if (flag == 0)
    {
        gFieldScript->watchMask &= ~(1 << *args);
    }
    return 1;
}

/* Script command: says what a watch is about. args: the watch, flags, an entry index. With flag bit 1 the
 * entry is what has to be in box (flag bit 0), and an index past the last entry stands for the active
 * bro, or the leading one when it is odd. Without it the entry is the object the watch is for. */
s8 cmd_set_watch_object(struct ScriptTask *owner, void *unused, s32 *args)
{
    struct FieldScriptState **state = &gFieldScript;
    s32 index = *args++;
    struct ScriptWatch *watch = &(*state)->watches[index];
    u32 flags = *args++;
    u32 one = 1;
    struct WatchBox *box = &watch->boxes[flags & one];

    if (flags & 2)
    {
        u8 *count = &SCRIPT_ROOM(owner)->entryCount;
        s32 entryId = *args;

        if (entryId >= *count)
        {
            watch->useLeader = entryId & one;
            entryId = 0xFF;
        }
        box->entry = entryId;
    }
    else
    {
        s32 entryId = *args;

        watch->obj = *(SCRIPT_ROOM(owner)->entries + entryId);
    }
    return 1;
}

/* Script command: stores the keys pressed at the touched object in script variable args[0]. */
s8 cmd_set_var_contact_keys(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    set_var(vars, thread->vars, gSaveData->roomFlags, NULL, args[0], SCRIPT_ROOM(owner)->contactKeys);
    return 1;
}

/* Script command: stores the address of the map cell at (args[2], args[3]) in script variable args[0].
 * The point is in pixels when args[1] is set, else in cells. */
s8 cmd_set_var_map_cell(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    void *tile;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = field_map_tile_at(SCRIPT_ROOM(owner)->map, args[2], args[3]);
    set_var(vars, thread->vars, gSaveData->roomFlags, NULL, args[0], (u32)tile);
    return 1;
}

/* Script command: stores the direction (one of 8) from one entry to another in a script variable. With
 * flag set the variable gets garbage. */
s8 cmd_set_var_direction(struct ScriptTask *owner, struct ScriptThread *thread, struct VarDirCmd *cmd,
                         u32 *vars)
{
    struct FieldObj *from = SCRIPT_ROOM(owner)->entries[cmd->from];
    struct FieldObj *to = SCRIPT_ROOM(owner)->entries[cmd->to];
    u32 direction;
    if (cmd->flag == 0)
    {
        direction = direction_octant(owner->ctx, from->posX, from->posY, to->posX, to->posY);
    }
    set_var(vars, thread->vars, gSaveData->roomFlags, NULL, cmd->var, direction);
    return 1;
}

/* Script command: updates the enemies' children at once when *mode is 0. */
s8 cmd_update_enemies(struct ScriptTask *owner, void *unused, u32 *flag_ref)
{
    if (*flag_ref == 0)
        process_obj_item_list(SCRIPT_ROOM(owner));
    return 1;
}

/* Script command: waits until neither bro is in the middle of an action. */
s8 cmd_wait_bros_action(struct ScriptTask *owner, struct ScriptThread *thread)
{
    u32 result;
    if (bros_in_technique(SCRIPT_ROOM(owner)) == 0)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: waits until the room's transition is over. */
s8 cmd_wait_room_transition(struct ScriptTask *owner, struct ScriptThread *thread)
{
    u32 result;
    if (room_in_transition(SCRIPT_ROOM(owner)) == 0)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: 0 starts the end of a room transition, 1 starts the map's line scroll, 2 stops it. */
s8 cmd_room_display(struct ScriptTask *owner, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        room_start_battle_transition(SCRIPT_ROOM(owner), *args, 0);
        break;
    case 1:
        reset_obj_fc(SCRIPT_ROOM(owner), 0);
        break;
    case 2:
        finish_obj_fc(SCRIPT_ROOM(owner));
        break;
    }
    return 1;
}

/* Script command: sets what the bros are doing together (enum PairMove); 5 does nothing. */
s8 cmd_set_pair_move(struct ScriptTask *owner, void *unused, u32 *cmd)
{
    u32 mode = *cmd;
    if (mode != 5)
        bros_set_pair_move_unstuck(SCRIPT_ROOM(owner), mode);
    return 1;
}

/* Script command: starts one of the bros' special poses and moves; numbers below 5 are pair moves as in
 * cmd_set_pair_move. */
s8 cmd_control_pair(struct ScriptTask *owner, void *unused, u32 *args)
{
    u32 mode = *args;
    switch (mode)
    {
    case 5:
        bros_ready_surf(SCRIPT_ROOM(owner));
        break;
    case 6:
        bros_start_surf(SCRIPT_ROOM(owner));
        break;
    case 7:
        bros_end_surf(SCRIPT_ROOM(owner));
        break;
    case 8:
        bros_surf_into_whirlpool(SCRIPT_ROOM(owner), 1);
        break;
    case 9:
        room_set_hammer_color(SCRIPT_ROOM(owner));
        break;
    case 10:
        front_bro_end_tool(SCRIPT_ROOM(owner));
        break;
    case 11:
        bros_stop_surf(SCRIPT_ROOM(owner));
        break;
    default:
        bros_set_pair_move(SCRIPT_ROOM(owner), mode, 0);
        break;
    }
    return 1;
}

/* Script command: lets the spinning bros land on the object below them (0), or rise from it (2). 1 and 3
 * wait until that is over. */
s8 cmd_pair_land_on_entry(struct ScriptTask *owner, struct ScriptThread *thread, s32 *cmd)
{
    s32 cmd_word = *cmd;
    s32 mode = (cmd_word >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (cmd_word & 1)
        {
        case 0:
            bros_spin_onto_peg(SCRIPT_ROOM(owner));
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if (bros_on_peg(SCRIPT_ROOM(owner)) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;
    case 1:
        switch (mode & cmd_word)
        {
        case 0:
            bros_spin_into_whirl(SCRIPT_ROOM(owner));
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if (bros_in_whirl(SCRIPT_ROOM(owner)) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;
    }
    return 1;
}

/* Script command: waits until the bros are together. */
s8 cmd_wait_bros_together(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    u32 result;
    if (SCRIPT_ROOM(owner)->together)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: whether the player may switch the leader. */
s8 cmd_allow_switch(struct ScriptTask *owner, void *unused, u32 *flag)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 value = *flag;
    room->maySwitch = value;
    return 1;
}

/* Script command: jumps to args[1] if the bros have no items and no gear (args[0] = 1), or some (0). */
s8 cmd_branch_if_inventory_empty(void *unused0, struct ScriptThread *thread, u32 *args)
{
    u32 found = build_menu_list(NULL, 3, 0);
    u32 match;
    u32 expect;
    if (found == 0)
    {
        found = char_menu_list(0, NULL, 1);
        if (found == 0)
            found = char_menu_list(1, NULL, 1);
    }
    match = 0;
    if (found == 0)
        match = 1;
    expect = *args++;
    if (match == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: 0 asks for the Game Over screen, 1 for the ending. */
s8 cmd_end_game(struct ScriptTask *owner, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        set_scene_loaded(SCRIPT_ROOM(owner));
        break;
    case 1:
        set_scene_flag_20(SCRIPT_ROOM(owner));
        break;
    }
    return 1;
}

/* Script command: opens menu args[0], the save menu for -0x20. */
s8 cmd_open_menu(struct ScriptTask *owner, void *unused, s32 *args)
{
    s32 value = *args;
    if (value != -0x20)
        set_obj_12c_field(SCRIPT_ROOM(owner), value);
    else
        set_obj_flags_12c_bit0(SCRIPT_ROOM(owner));
    return 0;
}

/* Script command: 0 goes on with a fade that is on hold, 1 does so in the other direction, 2 puts the
 * running one on hold. */
s8 cmd_control_fade(struct ScriptTask *owner, void *unused, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case 0:
    case 1:
        set_obj_fc_state(SCRIPT_ROOM(owner), mode);
        break;
    case 2:
        call_7380_for_state(SCRIPT_ROOM(owner));
        break;
    }
    return 1;
}

/* Script command: waits until the running fade or wipe is over. */
s8 cmd_wait_display(struct ScriptTask *owner, struct ScriptThread *thread)
{
    u32 result;
    if ((u8)object_mode_check(SCRIPT_ROOM(owner)) != 1)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: fades the palettes of two masks (block[5], block[6]) to or from a colour of red, green
 * and blue parts in block[1] frames. */
s8 cmd_fade_palettes_to_colour(struct ScriptTask *owner, void *unused, u32 *block)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 flags = block[0];
    u32 mode = 1;
    u32 drawArgA;
    u32 drawArgB;
    if (flags != 0)
        mode = 2;
    drawArgA = block[1];
    drawArgB = block[2];
    drawArgB |= block[3] << 5;
    drawArgB |= block[4] << 10;
    drawArgB <<= 16;
    drawArgB >>= 16;
    set_object_mode(room, mode, drawArgA, drawArgB, (u16)block[5], (u16)block[6]);
    return 1;
}

/* Script command: like cmd_fade_palettes_to_colour with black, or white with bit 1 of the flags. */
s8 cmd_fade_palettes(struct ScriptTask *owner, void *unused, u32 *block)
{
    u32 flags = block[0];
    u32 limitFlag = flags & 2;
    u32 modeFlag;
    u32 limit = 0;
    u32 mode;
    struct Room *room;
    if (limitFlag)
        limit = 0x7FFF;
    room = SCRIPT_ROOM(owner);
    modeFlag = flags & 1;
    mode = 1;
    if (modeFlag)
        mode = 2;
    set_object_mode(room, mode, block[1], limit, (u16)block[2], (u16)block[3]);
    return 1;
}

/* Script command: fades the whole screen in or out from black (0, 1) or white (2, 3), or starts a circle
 * wipe around the first bro (4, 5). */
s8 cmd_fade_screen(struct ScriptTask *owner, void *unused, u32 *args)
{
    u16 mode = 0;
    u32 limit;
    s32 x;
    s32 y;
    switch (*args++)
    {
    case 0:
        mode = 1;
        limit = 0;
        break;
    case 1:
        mode = 2;
        limit = 0;
        break;
    case 2:
        mode = 1;
        limit = 0xFFFF;
        break;
    case 3:
        mode = 2;
        limit = 0xFFFF;
        break;
    case 5:
        mode = 1;
    case 4:
        entity_camera_offset(SCRIPT_ROOM(owner), SCRIPT_ROOM(owner)->front->index, &x, &y);
        object_setup_wipe(SCRIPT_ROOM(owner), mode + 6, *args, x, y - 16);
        return 1;
    default:
        mode = *args;
        break;
    }
    set_object_mode(SCRIPT_ROOM(owner), mode, *args, limit, 0xFFFF, 0xFFFF);
    return 1;
}

/* Script command: bit 0 of the argument says whether the camera is centred; with bit 1 nothing changes. */
s8 cmd_set_camera_centered(struct ScriptTask *owner, void *unused, u32 *args)
{
    if ((((s32)*args >> 1) & 1) == 0)
    {
        SCRIPT_ROOM(owner)->cameraCentered = *args;
    }
    return 1;
}

/* Script command: marks change args[0] of the current map as made or not (args[1]), for the next time the
 * map is loaded. */
s8 cmd_set_map_change_flag(void *unused0, void *unused1, s32 *args)
{
    set_flag(NULL, NULL, MAP_CHANGE_FLAG_BASE + gMapChanges[gAreaLayerCfg.changeSet].list[args[0]].flag,
             args[1]);
    return 1;
}

/* Script command: waits until the shake is over. */
s8 cmd_wait_shake(void *unused, struct ScriptThread *thread, u32 *args)
{
    if (gFieldScript->shakeCount != 0 || gFieldScript->shakeMode != SHAKE_OFF)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: lets the shake end once the offset is back near 0. */
s8 cmd_stop_shake(void *unused0, void *unused1, u32 *args)
{
    gFieldScript->shakeMode = SHAKE_SETTLE;
    return 1;
}

/* Script command: gives map sprite args[0] the value args[4]. */
s8 cmd_stop_map_palette_anim(struct ScriptTask *owner, void *unused, u8 *args)
{
    field_map_stop_palette_anim(SCRIPT_ROOM(owner)->map, args[0], args[4]);
    return 1;
}

/* Script command: makes map sprite args[0]. */
s8 cmd_start_map_palette_anim(struct ScriptTask *owner, void *unused, u8 *args)
{
    field_map_start_palette_anim(SCRIPT_ROOM(owner)->map, args[0]);
    return 1;
}

/* Script command: starts animation args[0] of the map. */
s8 cmd_start_map_animation(struct ScriptTask *owner, void *unused, u16 *args)
{
    field_map_start_tile_anim(SCRIPT_ROOM(owner)->map, args[0]);
    return 0;
}

/* Script command: makes change args[0] of the map. */
s8 cmd_change_map(struct ScriptTask *owner, void *unused, u16 *args)
{
    field_map_make_change(SCRIPT_ROOM(owner)->map, args[0]);
    return 0;
}

/* Script command: waits while a motion that this thread started runs. */
s8 cmd_wait_motion(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    struct MotionSlot *slot = gFieldScript->motions;
    s32 i;
    for (i = 0; i < 4; i++)
    {
        if ((gFieldScript->motionMask >> i) & 1)
        {
            if (obj != NULL)
            {
                if (obj->index + FIELD_THREAD_OBJECT == slot->owner)
                {
                    thread->pc = thread->cmdStart;
                    return 0;
                }
            }
            else if (gFieldScript->curThread == slot->owner)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
        }
        slot++;
    }
    return 1;
}

/* Script command: scrolls the camera to the leading bro, at speed args[1], or in args[1] frames when
 * args[0] is set. */
s8 cmd_scroll_to_leader(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    s32 x;
    s32 y;
    u32 bit;
    if (args[0] == 0)
        args[1] = SCRIPT_SPEED(args[1]);
    bit = SCRIPT_ROOM(owner)->leader;
    entity_camera_offset(SCRIPT_ROOM(owner), bit, &x, &y);
    sprites_obj_set_move_target(SCRIPT_ROOM(owner), args[0] + 1, 1, x - 0x78, y - 0x64, (s16)args[1]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

static inline u16 bg2_speed_bits(s32 speed)
{
    return (speed << 6) | AREA_BG1_MODE | AREA_BG2_MOVABLE;
}

static inline u16 bg1_speed_bits(s32 speed)
{
    return speed << 8;
}

/* Script command: how fast BG1 (args[1]) and BG2 (args[2]) follow the camera. With args[0] = 1 only the
 * sideways speeds change. It writes into gAreaEntryTable, which is in the ROM, so nothing happens; the
 * map code uses the copy gAreaLayerCfg. */
s8 cmd_set_layer_speeds(struct ScriptTask *owner, void *unused, s32 *args)
{
    s32 bg1Speed;
    s32 bg2Speed;
    struct AreaEntry *area;

    bg1Speed = args[1];
    if (bg1Speed & 0x40)
    {
        bg1Speed &= 0x3F;
        bg1Speed = (u32)bg1Speed >> 2;
    }
    else
    {
        bg1Speed = (bg1Speed > 1) ? 3 : 0;
    }
    bg2Speed = args[2];
    if (bg2Speed & 0x40)
    {
        bg2Speed &= 0x3F;
        bg2Speed = (u32)bg2Speed >> 2;
    }
    else
    {
        bg2Speed = (bg2Speed > 1) ? 3 : 0;
    }
    area = (struct AreaEntry *)SCRIPT_ROOM(owner)->area;
    area->layerMode = (bg1_speed_bits(bg1Speed) | bg2_speed_bits(bg2Speed)) | (args[0] << 3) | args[0];
    return 0;
}

/* Script command: scrolls the camera to (args[2], args[3]), in tiles when args[0] is set. args[1] bit 0:
 * relative, bits 1-2: how args[4] is meant (1: a speed). */
s8 cmd_scroll_camera(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    s32 flags;
    s32 bits;
    u32 mode;
    if (args[0] != 0)
    {
        args[2] <<= 4;
        args[3] <<= 4;
    }
    bits = args[1];
    mode = (bits >> 1) & 3;
    flags = bits;
    if (mode == 1)
    {
        args[4] = SCRIPT_SPEED(args[4]);
    }
    sprites_obj_set_move_target(SCRIPT_ROOM(owner), (flags >> 1) & 3, flags & 1, args[2], args[3],
                                (s16)args[4]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* Script command: puts an object at a new place with a new look (see obj_reinit). */
s8 cmd_reinit_object(struct ScriptTask *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;

    block->x = block->x << 8;
    block->y = block->y << 8;
    block->z = block->z << 8;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(SCRIPT_ROOM(owner), block->id, (flags = block->flags) & (one = 1), block->b8, block->x,
               block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command: like cmd_reinit_object with the position in tiles. */
s8 cmd_reinit_object_tiles(struct ScriptTask *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;
    block->x = block->x << 12;
    block->y = block->y << 12;
    block->z = (block->z << 11) / 5;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(SCRIPT_ROOM(owner), block->id, (flags = block->flags) & (one = 1), block->b8, block->x,
               block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command: sets the start (kinds 0, 1) or the destination (2, 3) of the enemy's walk, in tiles for
 * the odd kinds. With block[0] set it is that of its body. */
s8 cmd_set_move_points(void *unused0, struct FieldObj *ent, void *unused2, u32 *block)
{
    if (*block++ != 0)
        ent = ent->u.enemy.body;
    if ((*block & 1) != 0)
    {
        block[1] <<= 4;
        block[2] <<= 4;
        block[3] <<= 4;
    }
    switch ((s32)*block++)
    {
    case 0:
    case 1:
        ent->moveStartX = *block++;
        ent->moveStartY = *block++;
        ent->moveStartOffset = *block;
        break;
    case 2:
    case 3:
        ent->moveDestX = *block++;
        ent->moveDestY = *block;
        break;
    }
    return 1;
}

/* Script command: sets the two distances an enemy picks from when it wanders. Flags: bit 0 means tiles,
 * bit 1 its body. */
s8 cmd_set_wander_lengths(void *unused0, struct FieldObj *ent, void *unused2, u32 *block)
{
    u32 flags = block[0];
    s16 scale;
    struct FieldObjWander *wander;

    if ((flags & 2) != 0)
        ent = ent->u.enemy.body;
    scale = 1;
    flags &= 1;
    block++;
    if (flags != 0)
        scale = 0x10;
    wander = &ent->ai.params.wander;
    wander->length[0] = *block++ * scale;
    wander->length[1] = *block * scale;
    return 1;
}

/* Script command: ends the object's scale tweens (2: x, 4: y, 6: both) or its rotation (16), or waits for
 * them (3, 5, 7, 17). */
s8 cmd_control_tweens(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, s32 *args)
{
    switch (args[0])
    {
    case 6:
        obj_stop_scale_y_tween(ent);
    case 2:
        obj_stop_scale_x_tween(ent);
        break;
    case 4:
        obj_stop_scale_y_tween(ent);
        break;
    case 16:
        obj_stop_rotation_tween(ent);
        break;
    case 7:
        if (!obj_scale_y_tween_running(ent))
            break;
    case 3:
        if (obj_scale_x_tween_running(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 5:
        if (obj_scale_y_tween_running(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 17:
        if (obj_rotation_tween_running(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: turns the object's sprite by angle block[1]; flags bit 0: the other way round, bit 1:
 * whether block[2] is a time or a step. */
s8 cmd_tween_rotation(void *unused0, struct FieldObj *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    u32 mode = ((flags >> 1) & 1) + 1;
    u32 angle = (u16)block[1];
    s32 dir = (flags & 1) ? -1 : 1;
    obj_tween_rotation(obj, mode, angle, dir, (u16)block[2]);
    return 1;
}

/* Script command: scales the object's width (flag bit 2) and height (bit 3) to block[1]; bit 0: relative,
 * bit 1: whether block[2] is a time or a step. */
s8 cmd_tween_scale(void *unused0, struct FieldObj *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    if (flags & 4)
        obj_tween_scale_x(obj, ((flags >> 1) & 1) + 1, flags & 1, block[1], block[2]);
    flags = block[0];
    if (flags & 8)
        obj_tween_scale_y(obj, ((flags >> 1) & 1) + 1, flags & 1, block[1], block[2]);
    return 1;
}

/* Script command: jumps to args[2] if entry args[0] of the room is in a jump (args[1] = 1) or not (0). */
s8 cmd_branch_if_entry_jumping(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    u32 index = *args++;
    struct FieldObj *obj = *(SCRIPT_ROOM(owner)->entries + index);
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *args++;
    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: the same for the thread's own object. */
s8 cmd_branch_if_jumping(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *block)
{
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *block++;
    if (jumping == expect)
        thread->pc = *block;
    return 1;
}

/* Script command: starts a jump with launch speed args[0] (0) or that many pixels high (1) and waits for
 * it, sets the gravity of the object's jumps (2), or ends its jump (3). */
s8 cmd_jump(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 mode = *args++;
    if ((mode & 2) == 0)
    {
        obj_start_jump(obj, mode, args[0]);
        thread->flags |= SCRIPT_WAIT_MOTION | SCRIPT_WAIT_MOVE;
    }
    else if (mode == 2)
    {
        obj_set_jump_gravity(obj, (s16)*args);
    }
    else
    {
        obj_end_jump(obj);
    }
    return 1;
}

/* Script command: moves the object beside entry block[0] of the room (block[1] to block[3] pixels away)
 * in one frame. */
s8 cmd_move_beside_entry(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                         s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    u32 result;
    u32 started = obj_start_straight_move(ent, MOVE_BY_FRAMES, 0, (entry->posX >> 8) + block[1],
                                          (entry->posY >> 8) + block[2], (entry->posZ >> 8) + block[3], 1);
    if (started == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(owner, ent, thread, 0);
        result = 0;
    }
    return result;
}

/* Script command: puts the object where entry block[0] of the room is. The camera goes along if it
 * follows the object. */
s8 cmd_place_at_entry(struct ScriptTask *owner, struct FieldObj *entity, void *unused2, s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    struct Room *room;
    obj_place(entity, entry->posX, entry->posY, entry->posZ + entry->zOffset, 1, 0);
    room = SCRIPT_ROOM(owner);
    if (room->cameraFollows)
    {
        u32 field = room->cameraTarget;
        if (field == entity->index)
            camera_track_entity(room, field, 0);
    }
    return 0;
}

/* Script command: puts the object at a point (struct PlaceArgs). The camera goes along if it follows the
 * object. */
s8 cmd_place_at_point(struct ScriptTask *owner, struct FieldObj *obj, void *unused2, s32 *block)
{
    struct PlaceArgs *args = (struct PlaceArgs *)block;
    s32 flags = args->inTiles;
    s32 listFocus;
    if (flags != 0)
    {
        s32 x = args->x << 4;
        args->x = x;
        args->y <<= 4;
        args->z <<= 4;
        if ((flags & 0xF) == 0)
        {
            args->x = x + 8;
            args->y = (args->y >> 4 << 4) + 8;
        }
    }
    obj_place(obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (SCRIPT_ROOM(owner)->cameraFollows)
    {
        if (SCRIPT_ROOM(owner)->cameraTarget == obj->index)
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_track_entity(SCRIPT_ROOM(owner), obj->index, 0);
    return 0;
}

/* Script command: moves the object to where entry block[0] of the room is, and waits for it. */
s8 cmd_move_to_entry(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    u32 result;
    u32 started = obj_start_straight_move(ent, MOVE_BY_SPEED, 0, entry->posX >> 8, entry->posY >> 8,
                                          entry->posZ >> 8, 0);
    if (started == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(owner, ent, thread, 0);
        result = 0;
    }
    return result;
}

/* Script command: moves the object block[1] pixels in direction block[0] (0-7 clockwise from the back, 8
 * up, 9 down), or that many tiles when block[2] is set, and waits for it. */
s8 cmd_move_in_direction(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *block)
{
    s32 x;
    s32 y;
    s32 z;
    s32 flags;
    unpack_stream_values(owner->ctx, block, &x, &y, &z);
    block += 3;
    flags = *block++;
    if ((flags & 3) == 1)
    {
        s32 speed = *block;
        *block = SCRIPT_SPEED(speed);
        if (*block != 0)
            obj_set_move_speed(obj, *block);
    }
    obj_start_straight_move(obj, flags & 3, 1, x, y, z, block[0]);
    script_wait_for_move(owner, obj, thread, 0);
    return 0;
}

/* Script command: moves the object to (block[2] to block[4]), in tiles when block[0] is set, and waits
 * for it. block[1] bit 0: relative, bits 1-2: how block[5] is meant (1: a speed). */
s8 cmd_move_object(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, s32 *block)
{
    u32 hit;
    u32 result;
    if (block[0] != 0)
    {
        block[2] <<= 4;
        block[3] <<= 4;
        block[4] <<= 4;
    }
    if (((block[1] >> 1) & 3) == 1)
    {
        s32 value = block[5];
        block[5] = SCRIPT_SPEED(value);
        if (block[5] != 0)
            obj_set_move_speed(obj, block[5]);
    }
    hit = obj_start_straight_move(obj, (block[1] >> 1) & 3, block[1] & 1, block[2], block[3], block[4],
                                  block[5]);
    if (hit == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(owner, obj, thread, 0);
        result = 0;
    }
    return result;
}
