/* Field commands: speech boxes, emotes, the bros' formation, flags of the room, and watching for a
 * contact. */

#include "global.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/obj_defs.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "script/field_event_cmds.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/bro_action.h"
#include "struct/emote.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "system/ram_routines.h"
#include "text/speech_box.h"
#include "text/text_system.h"

#define ALL_AREAS 0x3FF /* cmd_set_enemy_defeated */

/* Arguments of cmd_set_var_object_property */
struct ObjectPropCmd
{
    s16 var; /* variable to set */
    u8 filler2[2];
    u32 property; /* enum ObjectProperty */
    u32 object;   /* index into the room's entries */
};

#define NO_BRO_TOUCHES 0xFF

enum ObjectProperty
{
    OBJECT_PROP_X,      /* world x, pixels */
    OBJECT_PROP_Y,      /* world y, pixels */
    OBJECT_PROP_HEIGHT, /* height plus its offset, pixels */
    OBJECT_PROP_FACING, /* one of 8 */

    OBJECT_PROP_TOUCHED_BY, /* the bro who touches it, else NO_BRO_TOUCHES */
    OBJECT_PROP_TOUCHED_INDEX,
    OBJECT_PROP_MOVE_SPEED, /* in pixels, below 1 in quarters: (n << 2) | 0x40 */

    OBJECT_PROP_SCREEN_X,
    OBJECT_PROP_SCREEN_Y,
    OBJECT_PROP_ANIM_FRAME,
    OBJECT_PROP_TABLE_VALUE,    /* bro_button_value */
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

    SPEECH_BOX_SHOW(gFieldText, args, boxX, boxY, tailX, boxH, speaker->spriteHeight, flags, 200);
    return 1;
}

/* Script command: shows emote args[1] at (args[3], args[4]) for args[5] frames (EMOTE_USUAL_TIME: its usual
 * time). With args[2] set it stays above the head of object args[0]. */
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

    if (args[5] == EMOTE_USUAL_TIME)
        args[5] = gEmoteDurations[args[1]];
    slot = emote_show(gFieldEmotes, args[0], args[1], args[2], args[3], args[4], args[5]);

    /* always: without a free slot it is NO_EMOTE */
    if (slot != 0x3F)
    {
        struct Emote *entry = &gFieldEmotes->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        emote_place(gFieldEmotes, slot);
    }

    return 1;
}

enum Formation
{
    BROS_JOIN_AT_ONCE = 4,
    BROS_PART_HERE, /* they are apart where they stand */
    BROS_JOIN_ON_TOUCH,
    BROS_JOIN_WALKING
};

/* Script command: how the bros go on together. It waits while one of them is on his way to the other. Below
 * BROS_JOIN_AT_ONCE they part, bit 0 with a switch of the leader. */
s8 cmd_bros_formation(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    struct Room *room = SCRIPT_ROOM(script);
    u32 cmd;

    if (room->phase >= ROOM_BROS_JOIN && room->phase <= ROOM_FILL_WATER)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }

    cmd = args[0];
    if (cmd > BROS_JOIN_WALKING)
        return 1;

    switch (cmd)
    {
    case 0:
    case 1:
    case 2:
    case 3:
        bros_part(SCRIPT_ROOM(script), cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case BROS_JOIN_AT_ONCE:
        bros_join(SCRIPT_ROOM(script), 0);
        break;
    case BROS_PART_HERE:
        SCRIPT_ROOM(script)->together = 0;
        /* fall through */
    case BROS_JOIN_ON_TOUCH:
        SCRIPT_ROOM(script)->joinsOnTouch = args[0] - BROS_PART_HERE;
        break;
    case BROS_JOIN_WALKING:
        bros_join(SCRIPT_ROOM(script), 1);
        break;
    }

    return 1;
}

enum BrosQuestion
{
    BROS_USE_SHOT,   /* the action or a shot of it goes on */
    BROS_SHOT_FLIES, /* any */
    BROS_SPRAY_FLIES,
    BROS_SPIT_ALL_FLIES,
    BROS_SPIT_FLIES,

    BROS_IN_BARREL,
    BROS_FROM_SAVE, /* the game was just loaded; it is forgotten then */

    BROS_CAME_SURFING,
    BROS_DASHING,
    BROS_PAIR_JUMPING, /* in mid jump */
    BROS_AFTER_GAME_OVER,
    BROS_NOT_AFTER_GAME_OVER
};

/* Script command: jumps to args[1] if condition args[0] (enum BrosQuestion) about the bros holds. */
s8 cmd_branch_if_bros(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    u32 cond = *args++;

    if (cond > 11)
        return 1;

    switch (cond)
    {
    case BROS_USE_SHOT:
        if (bros_shot_state(SCRIPT_ROOM(script)) != SHOT_NONE)
            thread->pc = *args;
        break;

    case BROS_SHOT_FLIES:
        if (bros_shot_state(SCRIPT_ROOM(script)) > SHOT_ONLY_ACTION)
            thread->pc = *args;
        break;

    case BROS_SPRAY_FLIES:
        if (bros_shot_state(SCRIPT_ROOM(script)) == TOOL_SPRAY)
            thread->pc = *args;
        break;

    case BROS_SPIT_ALL_FLIES:
        if (bros_shot_state(SCRIPT_ROOM(script)) == TOOL_SPIT_ALL)
            thread->pc = *args;
        break;

    case BROS_SPIT_FLIES:
        if (bros_shot_state(SCRIPT_ROOM(script)) == TOOL_SPIT)
            thread->pc = *args;
        break;

    case BROS_IN_BARREL:
        if (SCRIPT_ROOM(script)->front->u.bro.button->actionSet == ACTIONS_BARREL ||
            SCRIPT_ROOM(script)->back->u.bro.button->actionSet == ACTIONS_BARREL)
        {
            thread->pc = *args;
        }
        break;

    case BROS_FROM_SAVE:
        if (SCRIPT_ROOM(script)->fromSave)
            thread->pc = *args;
        SCRIPT_ROOM(script)->fromSave = 0;
        break;

    case BROS_CAME_SURFING:
        if (SCRIPT_ROOM(script)->cameSurfing)
            thread->pc = *args;
        break;

    case BROS_DASHING:
        if (bros_dashing(SCRIPT_ROOM(script)))
            thread->pc = *args;
        break;

    case BROS_PAIR_JUMPING:
        if (bros_pair_jumping(SCRIPT_ROOM(script)))
            thread->pc = *args;
        break;

    case BROS_AFTER_GAME_OVER:
        if (SCRIPT_ROOM(script)->afterGameOver)
            thread->pc = *args;
        break;

    case BROS_NOT_AFTER_GAME_OVER:
        if (!SCRIPT_ROOM(script)->afterGameOver)
            thread->pc = *args;
        break;
    }

    return 1;
}

/* Script command: marks the enemy in entry args[1] of area args[0] as defeated or not (args[2]). ALL_AREAS:
 * the enemies of all areas. */
s8 cmd_set_enemy_defeated(void *unused0, void *unused1, u32 *args)
{
    if (args[0] != ALL_AREAS)
    {
        const struct AreaEntry *area = &gAreaEntryTable[*args++];
        u8 *header = *(gRoomObjLists + area->objList);
        const struct ObjDef *def = ROOM_OBJS_DEFS(header) + *args++;

        if (OBJ_DEF_TYPE(def) == FIELD_OBJ_ENEMY)
        {
            set_flag(NULL, NULL, FLAG_ENEMY_DEFEATED((u32)DEF_WORD(def->word1) >> 10), *args);
        }
    }
    else
    {
        struct GameVars *vars = gGameVars;
        u32 *flagWord = &vars->flags[FLAG_ENEMY_DEFEATED(0) / 32];

        *flagWord = args[0] = args[2] != 0 ? -1 : 0;
        flagWord++;
        MEM_FILL(args[0], flagWord, 63 * sizeof(u32));
        flagWord = &vars->flags[FLAG_ENEMY_DEFEATED(0) / 32 + 63];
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

        obj->u.bro.onlyMeetsBoards = *args;
        break;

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

enum RoomValue
{
    ROOM_VALUE_NUMBER,
    ROOM_VALUE_CAMERA_X,
    ROOM_VALUE_CAMERA_Y,
    ROOM_VALUE_WATER_SHOTS,
    ROOM_VALUE_TIMER
};

/* Script command: stores one value (args[1]: enum RoomValue) of the room in script variable args[0]. */
s8 cmd_set_var_room_value(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    switch (args[1])
    {
    case ROOM_VALUE_NUMBER:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->room);
        break;
    case ROOM_VALUE_CAMERA_X:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->camX);
        break;
    case ROOM_VALUE_CAMERA_Y:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->camY);
        break;
    case ROOM_VALUE_WATER_SHOTS:
        set_var(gFieldScript->vars, thread->vars, gGameVars->roomFlags, NULL, args[0],
                SCRIPT_ROOM(script)->waterShots);
        break;
    case ROOM_VALUE_TIMER:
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
        value = TO_PIXELS(obj->posX);
        break;

    case OBJECT_PROP_Y:
        value = TO_PIXELS(obj->posY);
        break;

    case OBJECT_PROP_HEIGHT:
        value = TO_PIXELS(obj->posZ + obj->zOffset);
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
            value = NO_BRO_TOUCHES;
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
    struct ScriptWatch *watch = &gFieldScript->watches[*args++];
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
    struct ScriptWatch *watch = &gFieldScript->watches[*args++];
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
