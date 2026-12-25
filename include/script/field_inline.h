#ifndef GUARD_SCRIPT_FIELD_INLINE_H
#define GUARD_SCRIPT_FIELD_INLINE_H

#include "global.h"
#include "field/room_state.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/script.h"

/* What the files with the commands of the field scripts share. */

/* Instead of the number of an object: the one whose script runs, the leading bro */
#define ENTRY_OWN    0x3F
#define ENTRY_LEADER 0x40

/* Object `index` of the room the script runs in */
static inline struct FieldObj *script_object(struct ScriptTask *script, u32 index)
{
    return *(SCRIPT_ROOM(script)->entries + index);
}

/* The numbers the commands give the threads */
static inline struct ScriptThread *thread_by_number(s32 number)
{
    struct ScriptThread *thread;

    switch (number)
    {
    case 0:
        thread = &gFieldScript->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        thread = &gFieldScript->threads[FIELD_THREAD_SIDE];
        break;
    case 2:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        thread = &gFieldScript->threads[FIELD_THREAD_EVENT_2];
        break;
    }

    return thread;
}

/* A script has just started on the first event thread: the bros stop colliding with objects unless a script
 * wants it, and the keys are off unless a script chose some. `room` is a variable for the macro. */
#define FIELD_EVENT_STARTED(script, room)    \
    room = SCRIPT_ROOM(script);              \
    if (room->entries[0]->stoppedByObjs)     \
    {                                        \
        gFieldScript->brosMarked &= ~1;      \
        room->entries[0]->stoppedByObjs = 0; \
    }                                        \
                                             \
    if (room->entries[1]->stoppedByObjs)     \
    {                                        \
        gFieldScript->brosMarked &= ~2;      \
        room->entries[1]->stoppedByObjs = 0; \
    }                                        \
                                             \
    if (!gFieldScript->keysSet)              \
        room_block_keys(SCRIPT_ROOM(script), KEYS_ALL);

#endif /* GUARD_SCRIPT_FIELD_INLINE_H */
