/* Field commands: speech boxes, emotes, the bros' formation, flags of the room, and watching for a
 * contact. */

#include "global.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "script/field_event_cmds.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/bro_action.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "system/ram_routines.h"
#include "text/speech_box.h"
#include "text/text_system.h"

/* Arguments of cmd_set_var_object_property */
struct ObjectPropCmd
{
    s16 var; /* variable to set */
    u8 filler2[2];
    u32 property; /* enum ObjectProperty */
    u32 object; /* index into the room's entries */
};

enum ObjectProperty
{
    OBJECT_PROP_X, /* world x, pixels */
    OBJECT_PROP_Y, /* world y, pixels */
    OBJECT_PROP_HEIGHT, /* height plus its offset, pixels */
    OBJECT_PROP_FACING, /* one of 8 */
    OBJECT_PROP_TOUCHED_BY, /* the bro who touches it, else 0xFF */
    OBJECT_PROP_TOUCHED_INDEX,
    OBJECT_PROP_MOVE_SPEED, /* in pixels, below 1 in quarters: (n << 2) | 0x40 */
    OBJECT_PROP_SCREEN_X,
    OBJECT_PROP_SCREEN_Y,
    OBJECT_PROP_ANIM_FRAME,
    OBJECT_PROP_TABLE_VALUE, /* bro_button_value */
    OBJECT_PROP_COLLISION_MASK, /* room_bros_touching */
};

/* Script command: shows a speech box above (or beside) object args[1]. The tail points at the object, and
 * the box stays on the screen and clear of the leading bro. */
s8 cmd_show_speech_box(struct ScriptTask *script, void *unused, u32 *args)
{
    struct FieldObj *speaker;
    s32 boxX;
    s32 boxY;
    s32 leadX;
    s32 leadY;
    s16 tailX;
    u8 boxH;
    u32 flags;

    speaker = SCRIPT_ROOM(script)->entries[args[1]];
    room_entry_screen_pos(SCRIPT_ROOM(script), args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextBoxHeights[(u8)args[2]];
    flags = SPEECH_BOX_FLAGS(args[3]);
    SPEECH_BOX_FIT_ROWS(boxH, flags);
    if ((flags & SPEECH_BOX_SIDE) == 0)
    {
        struct Room *room = SCRIPT_ROOM(script);
        u32 leadIdx = room->leader;
        struct FieldObj *leader = *(room->entries + leadIdx);

        room_entry_screen_pos(room, leadIdx, &leadX, &leadY);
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
 * record's usual time). With args[2] set it stays above the head of object args[0]. */
s8 cmd_show_emote(struct ScriptTask *script, void *unused, u32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u32 index = args[0];
    struct Room *room = SCRIPT_ROOM(script);
    struct FieldObj *obj = *(room->entries + index);
    u32 slot;

    offsetY = 0;
    offsetX = 0;
    if (args[2] != 0)
    {
        room_entry_screen_pos(room, index, &offsetX, &offsetY);
        offsetY = offsetY - obj->spriteHeight;
    }
    if (args[5] == 0xFF)
        args[5] = gEmoteDurations[args[1]];
    slot = emote_show(gFieldEmotes, args[0], args[1], args[2], args[3], args[4], args[5]);
    /* 0x3F: no free slot */
    if (slot != 0x3F)
    {
        struct Emote *entry = &gFieldEmotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        emote_place(gFieldEmotes, slot);
    }
    return 1;
}

/* Script command: how the bros go on together. It waits while one of them is on his way to the other. 0-3
 * let them part (bit 0 with a switch of the leader), 4 lines them up at once and 7 with a walk. */
s8 cmd_bros_formation(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    struct Room *room = SCRIPT_ROOM(script);
    u32 cmd;

    if ((u8)(room->phase - ROOM_BROS_JOIN) <= ROOM_FILL_WATER - ROOM_BROS_JOIN)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    cmd = args[0];
    if (cmd > 7)
        return 1;
    switch (cmd)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        bros_part(SCRIPT_ROOM(script), cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case 4:
        bros_join(SCRIPT_ROOM(script), 0);
        break;
    case 5:
        SCRIPT_ROOM(script)->together = 0;
        /* fall through */
    case 6:
    {
        struct Room *target = SCRIPT_ROOM(script);
        u32 bit = args[0] - 5;

        target->joinsOnTouch = bit;
        break;
    }
    case 7:
        bros_join(SCRIPT_ROOM(script), 1);
        break;
    }
    return 1;
}

/* Script command: jumps to args[1] if condition args[0] about the bros holds. 0-4 ask which shots are in
 * the air, 6 whether the game was just loaded (which it then forgets), 9 whether they are in mid jump. */
s8 cmd_branch_if_bros(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    u32 cond = *args++;

    if (cond > 0xB)
        return 1;
    switch (cond)
    {
    case 0:
        if (bros_shot_state(SCRIPT_ROOM(script)) != 0)
            thread->pc = *args;
        break;
    case 1:
        if (bros_shot_state(SCRIPT_ROOM(script)) > 1)
            thread->pc = *args;
        break;
    case 2:
        if (bros_shot_state(SCRIPT_ROOM(script)) == 2)
            thread->pc = *args;
        break;
    case 3:
        if (bros_shot_state(SCRIPT_ROOM(script)) == 4)
            thread->pc = *args;
        break;
    case 4:
        if (bros_shot_state(SCRIPT_ROOM(script)) == 3)
            thread->pc = *args;
        break;
    case 5:
        if (SCRIPT_ROOM(script)->front->u.bro.button->actionSet == ACTIONS_BARREL ||
            SCRIPT_ROOM(script)->back->u.bro.button->actionSet == ACTIONS_BARREL)
            thread->pc = *args;
        break;
    case 6:
        if (SCRIPT_ROOM(script)->fromSave)
            thread->pc = *args;
        SCRIPT_ROOM(script)->fromSave = 0;
        break;
    case 7:
        if (SCRIPT_ROOM(script)->cameSurfing)
            thread->pc = *args;
        break;
    case 8:
        if (bros_dashing(SCRIPT_ROOM(script)) != 0)
            thread->pc = *args;
        break;
    case 9:
        if (bros_pair_jumping(SCRIPT_ROOM(script)) != 0)
            thread->pc = *args;
        break;
    case 10:
        if (SCRIPT_ROOM(script)->afterGameOver)
            thread->pc = *args;
        break;
    case 11:
        if (!SCRIPT_ROOM(script)->afterGameOver)
            thread->pc = *args;
        break;
    }
    return 1;
}

/* Script command: marks object record args[1] of area args[0] as done or not (args[2]). Only records of
 * kind 3 have such a flag. Area 0x3FF means the records of all areas. */
s8 cmd_set_record_done(void *unused0, void *unused1, u32 *args)
{
    if (args[0] != 0x3FF)
    {
        const struct AreaEntry *areaEntry = &gAreaEntryTable[args[0]];
        u8 *recordSet;
        u8 *records;
        u8 *record;

        args++;
        recordSet = *(gRoomObjLists + areaEntry->objList);
        /* the set's bytes 6-7 hold how far back its 20-byte records start */
        records = recordSet - ((recordSet[7] << 8) | recordSet[6]);
        record = records + *args++ * 20;

        if (((record[0x12] >> 3) & 7) == 3)
        {
            u32 id =
                (((u32)record[0xF] << 24) | (record[0xE] << 16) | (record[0xD] << 8) | record[0xC]) >> 10;

            set_flag(NULL, NULL, id + 0x960, *args);
        }
    }
    else
    {
        register struct GameVars *vars asm("r4") = gGameVars;
        u32 *flagWord;
        u32 fill;

        flagWord = &vars->flags[0x960 / 32];
        if (args[2] != 0)
            fill = -1;
        else
            fill = 0;
        args[0] = fill;
        *flagWord = fill;
        flagWord = &vars->flags[0x960 / 32 + 1];
        MEM_FILL(args[0], flagWord, 0xFC);
        flagWord = &vars->flags[0x960 / 32 + 63];
        *flagWord = args[0];
    }
    return 1;
}

/* Script command: sets one flag of object args[0] or, for kinds 1 to 3, one of the room. */
s8 cmd_set_object_or_room_flag(struct ScriptTask *script, void *unused, u32 *args)
{
    struct Room *room = SCRIPT_ROOM(script);
    u32 index;
    struct FieldObj *obj;
    s32 kind;

    index = *args++;
    obj = room->entries[index];
    kind = *args++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *args;

        obj->u.bro.onlyMeetsBoards = value;
        break;
    }
    case 1:
    {
        u32 value = *args;

        room->noCombos = value;
        break;
    }
    case 2:
    {
        u32 value = *args;

        room->unusedSetting = value;
        break;
    }
    case 3:
        room->syncStays = *args;
        break;
    }
    return 1;
}

/* Script command: stores one value of the room in script variable cmd[0]. */
s8 cmd_set_var_room_value(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    switch (args[1])
    {
    case 0:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->room);
        break;
    case 1:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->camX);
        break;
    case 2:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->camY);
        break;
    case 3:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->waterShots);
        break;
    case 4:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->timer);
        break;
    }
    return 1;
}

/* Script command: stores one property of an object in a script variable. */
s8 cmd_set_var_object_property(struct ScriptTask *script, struct ScriptThread *thread,
                               struct ObjectPropCmd *cmd, u32 *vars)
{
    struct FieldObj *obj = SCRIPT_ROOM(script)->entries[cmd->object];
    s32 value;
    s32 other;

    switch (cmd->property)
    {
    case OBJECT_PROP_X:
        value = obj->posX / 0x100;
        break;
    case OBJECT_PROP_Y:
        value = obj->posY / 0x100;
        break;
    case OBJECT_PROP_HEIGHT:
        value = (obj->posZ + obj->zOffset) / 0x100;
        break;
    case OBJECT_PROP_FACING:
        value = obj->dir;
        break;
    case OBJECT_PROP_TOUCHED_BY:
    {
        struct FieldObj *front = SCRIPT_ROOM(script)->front;
        struct FieldObj *back = SCRIPT_ROOM(script)->back;

        if (front->u.bro.contactIndex == cmd->object)
            value = front->index;
        else if (back->u.bro.contactIndex == cmd->object)
            value = back->index;
        else
            value = 0xFF;
        break;
    }
    case OBJECT_PROP_TOUCHED_INDEX:
        value = (u8)obj->touchedIndex;
        break;
    case OBJECT_PROP_MOVE_SPEED:
    {
        s16 speed = obj->moveSpeed;

        value = speed >> 8;
        if (value == 0)
            value = ((speed >> 4) & 0xC) | 0x40;
        break;
    }
    case OBJECT_PROP_SCREEN_X:
        room_entry_screen_pos(SCRIPT_ROOM(script), cmd->object, &value, &other);
        break;
    case OBJECT_PROP_SCREEN_Y:
        room_entry_screen_pos(SCRIPT_ROOM(script), cmd->object, &other, &value);
        break;
    case OBJECT_PROP_ANIM_FRAME:
        value = obj->sprite->frame;
        break;
    case OBJECT_PROP_TABLE_VALUE:
        value = bro_button_value(SCRIPT_ROOM(script), cmd->object);
        break;
    case OBJECT_PROP_COLLISION_MASK:
        value = room_bros_touching(SCRIPT_ROOM(script), cmd->object);
        break;
    }
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, cmd->var, value);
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
s8 cmd_start_watch(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    struct ScriptWatch *watch;

    gFieldScript->watchMask |= 1 << *args;
    watch = &gFieldScript->watches[*args++];
    watch->kind = *args++;
    watch->mode = *args++;
    watch->expect = *args++;
    watch->delay = *args++;
    watch->script = *args;
    if (obj != NULL)
        watch->obj = obj;
    return 1;
}
