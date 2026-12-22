/* Script commands that set entity boxes, modes, fields, camera tracks and motion slots. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/party_sprite_rec.h"
#include "struct/script.h"
#include "struct/flags8.h"
#include "struct/record.h"
#include "struct/bits1.h"
#include "struct/flags20_c.h"
#include "struct/method_entry.h"
#include "field/obj_state.h"
#include "text/text_window.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "effect/effect_state.h"
#include "field/obj_entry_update.h"
#include "gfx/sprite_parts.h"
#include "field/obj_move.h"
#include "scene/scene_modes.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/flags20_d.h"
#include "script/entity_cmds.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

struct FieldObj;
void flags_obj_set_mode(struct FieldObj *obj, s32 mode);
void set_half_23e(void *obj, s32 speed);

void obj_set_active(struct FieldObj *obj, u32 on);
void obj_set_sprite_link(struct FieldObj *obj, u32 linked);

/* Script command "start": runs script args[1]. args[0] is the thread: 0 the room's, 1 thread 3, 2 the first
   event thread, or, when that is busy, 3 the second (only if eventsOverlap is set). A script on the first event
   thread stops the bros from noticing objects meanwhile. */
u32 register_effect_slot(struct ScriptTask *owner, struct ScriptThread *unused, u32 *args)
{
    s32 kind = *args++;
    struct ScriptThread *thread;
    struct ScriptThread *event2;

    switch (kind)
    {
    case 0:
        thread = &gEffectState->threads[FIELD_THREAD_ROOM];
        reset_obj_params_b(owner->ctx, thread, *args, 0, SCRIPT_RUNNING, 0xFF);
        break;
    case 1:
        thread = &gEffectState->threads[FIELD_THREAD_3];
        reset_obj_params_b(owner->ctx, thread, *args, 0, kind, 0xFF);
        break;
    case 2:
        thread = &gEffectState->threads[FIELD_THREAD_EVENT_1];
        if (SCRIPT_THREAD_IDLE(thread))
        {
            struct Room *room;

            reset_obj_params_b(owner->ctx, thread, *args, 0, SCRIPT_RUNNING, 0xFF);
            room = SCRIPT_ROOM(owner);
            if (room->entries[0]->stoppedByObjs)
            {
                gEffectState->brosMarked &= ~1;
                room->entries[0]->stoppedByObjs = 0;
            }
            if (room->entries[1]->stoppedByObjs)
            {
                gEffectState->brosMarked &= ~2;
                room->entries[1]->stoppedByObjs = 0;
            }
            if (!gEffectState->keysSet)
            {
                apply_key_filter(SCRIPT_ROOM(owner), 0x3FF);
            }
            break;
        }
        /* fall through */
    case 3:
    {
        struct FieldScriptState *state = gEffectState;

        event2 = &state->threads[FIELD_THREAD_EVENT_2];
        if (SCRIPT_THREAD_IDLE(event2) && state->eventsOverlap)
        {
            reset_obj_params_b(owner->ctx, event2, *args, 0, SCRIPT_RUNNING, 0xFF);
        }
        break;
    }
    }
    return 1;
}

/* Script command: ends the script of thread args[0] (as register_effect_slot numbers them), along with the
 * scripts it started on other threads, and takes the objects it started one on off it. Always returns 1. */
u32 reset_state_slot_kind(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *other;
    struct Room *room;
    struct FieldObj **entries;
    u8 id;
    s16 i;

    switch (*args)
    {
    case 0:
        id = FIELD_THREAD_ROOM;
        thread = &gEffectState->threads[FIELD_THREAD_ROOM];
        break;
    case 1:
        id = FIELD_THREAD_3;
        thread = &gEffectState->threads[FIELD_THREAD_3];
        break;
    case 2:
        id = FIELD_THREAD_EVENT_1;
        thread = &gEffectState->threads[FIELD_THREAD_EVENT_1];
        break;
    case 3:
        id = FIELD_THREAD_EVENT_2;
        thread = &gEffectState->threads[FIELD_THREAD_EVENT_2];
        break;
    }
    thread->end = thread->pc;
    thread->flags = SCRIPT_RUNNING;
    other = gEffectState->threads;
    for (i = 4; i > 0; i--)
    {
        if (other->caller == id && other->end != 0)
            other->end = other->pc;
        other++;
    }
    room = SCRIPT_ROOM(owner);
    i = room->entryCount;
    entries = room->entries;
    for (; i > 0; i--, entries++)
    {
        u32 mask = 0xFFF7;
        struct FieldObj *entry = *entries;

        if (entry->ai.thread.caller == id)
        {
            entry->ai.thread.caller = 0xFF;
            entry->ai.thread.flags &= mask;
        }
    }
    return 1;
}

/*
 * Script command: args[0] picks one of the object's settings and args[1] is the value to give it
 * (mostly single flag bits at obj+0x20C..+0x217). Objects 0 and 1 (obj[0x54], the bros) also mark
 * themselves in the two-bit mask at gEffectState[0x55A] when their visibility flags change.
 * Always returns 1 (the script goes on).
 */
u32 apply_object_command(struct ScriptTask *owner, struct FieldObj *obj, void *unused, s32 *args)
{
    switch (*args++)
    {
    case 1: /* set active, then the sprite link */
        obj_set_active(obj, *args);
    case 0: /* set the sprite link */
        obj_set_sprite_link(obj, *args);
        break;
    case 2:
        ((struct FieldObjFlagWord *)obj)->stoppedByTiles = *args;
        break;
    case 3: /* 0: index 0xE, 1/2: step the index with that value - 1 */
        switch (*args)
        {
        case 0:
            obj->depthLayer = 0xE;
            break;
        case 1:
            obj_step_index(obj, NULL, 0);
            break;
        case 2:
            obj_step_index(obj, NULL, 1);
            break;
        }
        break;
    case 4: /* turn the flags on as the object's record has them, or all off */
    {
        u8 *table = *(gRecordPtrTable + SCRIPT_ROOM(owner)->unk126);
        u8 *record = table - ((table[7] << 8) | table[6]) + obj->index * 0x14;

        if (obj->index <= 1)
        {
            {
                gEffectState->brosMarked |= 1 << obj->index;
            }
            ((struct FieldObjFlagWord *)obj)->solidToBros = 0;
            ((struct FieldObjFlagWord *)obj)->stoppedByBros = 0;
            ((struct FieldObjFlagWord *)obj)->touchable = 0;
        }
        else
        {
            ((struct FieldObjFlagWord *)obj)->solidToBros = *args ? (record[0x10] >> 5) & 1 : 0;
            ((struct FieldObjFlagWord *)obj)->stoppedByBros = *args ? (record[0x10] >> 6) & 1 : 0;
            ((struct FieldObjFlagWord *)obj)->touchable = *args ? (record[0x10] >> 7) & 1 : 0;
        }
        ((struct FieldObjFlagWord *)obj)->stoppedByObjs = *args ? record[0x11] & 1 : 0;
        ((struct FieldObjFlagWord *)obj)->solidToObjs = *args ? (record[0x11] >> 1) & 1 : 0;
        break;
    }
    case 5: /* set the same flags to the value */
        if (obj->index <= 1)
        {
            gEffectState->brosMarked |= 1 << obj->index;
        }
        ((struct FieldObjFlagWord *)obj)->stoppedByBros = *args;
        ((struct FieldObjFlagWord *)obj)->touchable = *args;
        ((struct FieldObjFlagWord *)obj)->stoppedByObjs = *args;
        ((struct FieldObjFlagWord *)obj)->solidToObjs = *args;
        break;
    case 6:
        ((struct FieldObjFlagWord *)obj)->scriptEnabled = *args;
        break;
    case 7:
        ((struct FieldObjFlagWord *)obj)->followsFloor = *args;
        break;
    case 8:
        ((struct FieldObjFlagWord *)obj)->airborne = *args;
        break;
    case 9:
        ((struct FieldObjFlagWord *)obj)->hasShadow = *args;
        break;
    case 10:
        ((struct FieldObjFlagWord *)obj)->activeOffscreen = *args;
        break;
    case 11:
        obj_set_active(obj, *args);
        break;
    case 12: /* the sprite's priority */
    {
        struct Sprite *sprite = obj->sprite;
        s32 value = args[0];

        sprite->oam.bits.objMode = value & 3;
    }
    break;
    case 13:
        ((struct FieldObjFlagWord *)obj)->climbsInAir = *args;
        break;
    case 14:
        ((struct FieldObjFlagWord *)obj)->savedSolidToBros = *args;
        break;
    case 15:
        ((struct FieldObjFlagWord *)obj)->unk20C_4 = *args;
        break;
    case 16:
        ((struct FieldObjFlagWord *)obj)->unk210_3 = *args;
        break;
    case 17:
        ((struct FieldObjFlagWord *)obj)->alwaysOnScreen = *args;
        break;
    case 18: /* bit 4 of obj+0x33D */
        if (*args != 0)
        {
            obj->u.enemy.unk33D_4 |= 1;
        }
        else
        {
            obj->u.enemy.unk33D_4 &= ~1;
        }
        break;
    }
    return 1;
}

/*
 * Script command on an object: args[0] picks what to do, args[2] is the main operand
 * and args[1] a second one. 0: step the object's index toward the owner's object number
 * args[2] (value args[1]); 1: set its mode (args[1] != 0) or the half at +0x23E from
 * args[2] (bit 6 set: the low 4 bits as they are, else the signed low bits scaled up);
 * 2: set the flags args[2] selects (bits 4..0: +0x20C bits 5-7, +0x20D bits 0-1) to
 * args[1]; 3: the mode bits of +0x20C; 4: the half at +0x270.
 * Always returns 1 (the script goes on).
 */
u32 dispatch_object_command(struct ScriptTask *owner, struct FieldObj *obj, void *unused, u32 *args)
{
    s32 operand = args[2];

    switch (*args++)
    {
    case 0:
        obj_step_index(obj, *(SCRIPT_ROOM(owner)->entries + operand), args[0]);
        break;
    case 1:
        if (*args++ != 0)
        {
            s32 mode = args[0];
            if ((args[0] & 0x40) != 0)
                mode &= 0xF;
            else
            {
                mode <<= 28;
                mode >>= 24;
            }
            flags_obj_set_mode(obj, mode);
        }
        else
        {
            s32 half = args[0];
            if ((args[0] & 0x40) != 0)
            {
                half &= 0xF;
                half <<= 4;
            }
            else
            {
                half <<= 24;
                half >>= 16;
            }
            set_half_23e(obj, half);
        }
        break;
    case 2:
        /* objects 0 and 1 (the bros) mark themselves in gEffectState[0x55A] bits 6-7 */
        if (obj->index <= 1)
        {
            gEffectState->brosMarked |= 1 << obj->index;
        }
        if ((operand >> 4) & 1)
        {
            ((struct FieldObjFlagWord *)obj)->solidToBros = args[0];
        }
        if ((operand >> 3) & 1)
        {
            ((struct FieldObjFlagWord *)obj)->stoppedByBros = args[0];
        }
        if ((operand >> 2) & 1)
        {
            ((struct FieldObjFlagWord *)obj)->touchable = args[0];
        }
        if ((operand >> 1) & 1)
        {
            ((struct FieldObjFlagWord *)obj)->stoppedByObjs = args[0];
        }
        if (operand & 1)
        {
            ((struct FieldObjFlagWord *)obj)->solidToObjs = args[0];
        }
        break;
    case 3:
        ((struct FieldObjFlagWord *)obj)->contactKind = operand;
        break;
    case 4:
        obj->boxOfsY = operand;
        break;
    }
    return 1;
}

/* View of the halfword parameter groups at Entity+0x100; fields are named by their Entity offset. */
struct EntityParams
{
    u16 unk100[4]; /* 8.8 fixed point */
    u16 unk108[4]; /* 12.4 fixed point */
    u16 unk110[4];
    u16 unk118[4];
    u16 unk120[4];
    u16 unk128[4];
    u8 filler130[0x136 - 0x130];
    u16 unk136[4];
    u16 unk13E[4];
};

/* Script arguments for a fixed-point group: either a whole number, or PARAM_FRACTION | n for n/16. */
#define PARAM_FRACTION 0x40
#define PARAM_FRACTION_MASK 0xF

typedef void (*ObjMethod)(void *self, u32 arg);

/* Record.unkA0 flags */
#define REC_MOVE_RUNNING 0x02 /* a move started by a script command is running (set_flag_a0_2) */
#define REC_MOTION_RUNNING 0x40 /* a motion is running (obj_stop_motion ends it) */
#define REC_MODE_SET 0x400 /* unk140 holds a mode from gEntityModeDataTable (set_entity_mode) */
#define REC_ANIM_THEN_IDLE \
    0x200 /* when that animation ends, the entity goes back to state 0 (update_obj_sub_state) */

/* Arguments of set_obj_via_ptr's script command (ListObjArgs without the slot). */
struct ObjStateArgs
{
    u8 methodArg;  /* passed to the entity's virtual method at vtable + 0x90 */
    u8 filler1[3];
    u32 cell;      /* frame index for obj_set_cell_coord */
    u8 flip;       /* XORed into the sprite's flip bit */
    u8 filler9[3];
    u32 wait;      /* nonzero: play the animation once and wait for it to end */
};

#define ENTITY_MODE_COUNT 0x34 /* entries of gEntityModeDataTable */

/* A scripted camera or entity move. flags: bit 0 = x and y are whole pixels (shifted to 1/16 here);
 * bits 1-2 = move type (1 = z is a 1/16 fraction or a whole number of 1/256 units, see start_track_move). */
struct Track
{
    s32 flags;
    u32 mode;      /* which entity list index the camera follows (entity_camera_offset) */
    s32 x;         /* offset from the camera's position, 24.8 fixed point */
    s32 y;
    u32 z;         /* speed or z value, packed as described above */
};

extern void *const gEntityModeDataTable[];

/* Bitfield view of the Entity flag bytes at +0x130 and +0x137 (set_entity_field). */
struct EntityBits130
{
    u8 filler0[0x130];
    u8 lo2_130 : 2;
    u8 bit2_130 : 1;
    u8 rest_130 : 5;
    u8 filler131[0x137 - 0x131];
    u8 lo3_137 : 3;
    u8 rest_137 : 5;
};

void obj_set_stage(void *obj, u32 stage);
#define MOTION_BY_SPEED 3

/* Script command on one entity of the owner's list: args are (slot, op, value).
   op 0: set the entity's sprite link to value.
   op 1: set flag bit 2 at 0x20E.   op 2: set flag bit 4 at 0x20C.
   op 3: value != 0 loads the five flags 0x20C bits 5-7 / 0x20D bits 0-1 from the entity's 0x14-byte
         record (bytes 0x10 and 0x11), value == 0 clears them. Entities 0 and 1 instead get their bit in
         gEffectState[0x55A] bits 6-7 set and 0x20C bits 5-7 cleared.
   op 4: set (value != 0) or clear bit 4 of byte 0x33D.
   Always returns 1. */
u32 command_on_list_entry(struct ScriptTask *owner, void *unused, u32 *args)
{
    u32 slot;
    struct FieldObj *ent;

    slot = *args++;
    ent = *(SCRIPT_ROOM(owner)->entries + slot);
    switch (*args++)
    {
    case 0:
        obj_set_sprite_link(ent, *args);
        break;
    case 1:
        ((struct FieldObjFlagWord *)ent)->activeOffscreen = *args;
        break;
    case 2:
        ((struct FieldObjFlagWord *)ent)->unk20C_4 = *args;
        break;
    case 3:
    {
        u16 record_set = SCRIPT_ROOM(owner)->unk126;
        u8 *records = (u8 *)*(u32 *)((u8 *)gRecordPtrTable + (record_set << 2));
        u8 *rec;

        /* the block's bytes 6-7 hold how far back its record table starts */
        records -= (records[7] << 8) | records[6];
        rec = records + ent->index * 0x14;
        if (ent->index <= 1)
        {
            gEffectState->brosMarked |= 1 << ent->index;
            ((struct FieldObjFlagWord *)ent)->solidToBros = 0;
            ((struct FieldObjFlagWord *)ent)->stoppedByBros = 0;
            ((struct FieldObjFlagWord *)ent)->touchable = 0;
        }
        else
        {
            ((struct FieldObjFlagWord *)ent)->solidToBros = *args ? (rec[0x10] >> 5) & 1 : 0;
            ((struct FieldObjFlagWord *)ent)->stoppedByBros = *args ? (rec[0x10] >> 6) & 1 : 0;
            ((struct FieldObjFlagWord *)ent)->touchable = *args ? (rec[0x10] >> 7) & 1 : 0;
        }
        ((struct FieldObjFlagWord *)ent)->stoppedByObjs = *args ? rec[0x11] & 1 : 0;
        ((struct FieldObjFlagWord *)ent)->solidToObjs = *args ? (rec[0x11] >> 1) & 1 : 0;
        break;
    }
    case 4:
        if (*args)
        {
            ent->u.enemy.unk33D_4 |= 1;
        }
        else
        {
            ent->u.enemy.unk33D_4 &= ~1;
        }
        break;
    }
    return 1;
}

/* Script command: args are (op, slot, value). The slot picks an entity of the owner's list.
   op 0: set the entity's 8.8 speed (set_half_23e) to a whole number or, with PARAM_FRACTION,
         to n/16; a slot with bit 0x40 set means the list's current leader (0x208 bit 2).
   op 1: set the 2-bit field at sub294+0x11 bits 2-3.   op 2: set the 3-bit mode at 0x20C.
   op 3: set the halfword at 0x270.
   op 4: value bit 15 is the new state of the flags picked by bits 4..0 (0x20C bits 5-7,
         0x20D bits 0-1); entities 0 and 1 also mark their bit in gEffectState[0x55A] bits 6-7.
   Always returns 1. */
u32 set_obj_flags_cmd(struct ScriptTask *owner, void *unused, u32 *args)
{
    struct FieldObj *ent;
    u32 slot;

    switch (*args++)
    {
    case 0:
        if (args[0] & 0x40)
            ent = *(SCRIPT_ROOM(owner)->entries + ((struct Flags20D *)&SCRIPT_ROOM(owner)->flags208)->bit2);
        else
            ent = *(SCRIPT_ROOM(owner)->entries + args[0]);
        {
            s32 speed = args[1];
            if ((args[1] & PARAM_FRACTION) != 0)
            {
                speed &= PARAM_FRACTION_MASK;
                speed <<= 4;
            }
            else
            {
                /* signed whole number in the low byte, as 8.8 */
                speed <<= 24;
                speed >>= 16;
            }
            set_half_23e(ent, speed);
        }
        break;
    case 1:
        slot = *args++;
        ent = *(SCRIPT_ROOM(owner)->entries + slot);
        {
            struct Sprite *sub = ent->sprite;
            s32 value = args[0];
            sub->oam.bits.objMode = value & 3;
        }
        break;
    case 2:
        slot = *args++;
        ent = *(SCRIPT_ROOM(owner)->entries + slot);
        {
            s32 value = args[0];
            ent->contactKind = value;
        }
        break;
    case 3:
        slot = *args++;
        ent = *(SCRIPT_ROOM(owner)->entries + slot);
        ent->boxOfsY = args[0];
        break;
    case 4:
        slot = *args++;
        ent = *(SCRIPT_ROOM(owner)->entries + slot);
        {
            u32 on = ((s32)args[0] >> 15) & 1;
            if (ent->index <= 1)
            {
                gEffectState->brosMarked |= 1 << ent->index;
            }
            if (((s32)args[0] >> 4) & 1)
                ent->solidToBros = on;
            if (((s32)args[0] >> 3) & 1)
                ent->stoppedByBros = on;
            if (((s32)args[0] >> 2) & 1)
                ent->touchable = on;
            if (((s32)args[0] >> 1) & 1)
                ent->stoppedByObjs = on;
            if (args[0] & 1)
                ent->solidToObjs = on;
        }
        break;
    }
    return 1;
}

#define SCENE_CAMERA_FOLLOW 0x40 /* Room.flagsF8: the camera follows an object */

/* Camera-target argument meaning "follow the leading brother". */
#define CAMERA_TARGET_LEAD 0xFF

static inline void set_bit6_f8(struct Room *host, u32 v)
{
    ((struct Flags8 *)(((u8 *)host) + 0xF8))->bit6 = v;
}

/* Script command: sets the object the camera follows. args[0] is its entry index (the camera then follows it), or
 * CAMERA_TARGET_LEAD for the leading bro, with args[1] saying whether the camera follows. If it does, the camera
 * moves there now. */
u32 set_host_flags(struct ScriptTask *owner, void *unused1, u32 *args)
{
    if (args[0] != CAMERA_TARGET_LEAD)
    {
        ROOM_CAMERA_TARGET(SCRIPT_ROOM(owner)) = args[0];
        set_flag_f8_40(SCRIPT_ROOM(owner));
    }
    else
    {
        u32 leadIndex = ROOM_LEAD_HERO(SCRIPT_ROOM(owner));
        ROOM_CAMERA_TARGET(SCRIPT_ROOM(owner)) = leadIndex;
        set_bit6_f8(SCRIPT_ROOM(owner), args[1]);
    }
    if ((SCRIPT_ROOM(owner)->flagsF8 & SCENE_CAMERA_FOLLOW) != 0)
        camera_track_entity(SCRIPT_ROOM(owner), ROOM_CAMERA_TARGET(SCRIPT_ROOM(owner)), 0);
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = ROOM_CAMERA_TARGET(SCRIPT_ROOM(owner));
    return 1;
}

/* Resets one entity of the owner's list for reuse: idles it, reloads its record from args[1], clears
 * two flags, and flips bit 6 of its sub-object by args[2]. Returns 1. */
u32 reset_host_entry(struct ScriptTask *owner, void *unused, u32 *args)
{
    u32 index = args[0];
    struct Room *room = SCRIPT_ROOM(owner);
    struct FieldObj *entry = *(room->entries + index);

    obj_set_state(entry, 0);
    obj_load_record(entry->sprite, entry->sprite->anim, args[1], NULL, 0);
    entry->idOverridden = 0;
    entry->hasAnim0 = 0;
    entry->sprite->flags.bits.mode = 0;
    {
        u32 bit = entry->sprite->oam.flip.x;
        bit = bit ^ args[2];
        entry->sprite->oam.flip.x = bit;
    }
    return 1;
}

/* Script command, the running entity's own version of set_list_obj_state: puts obj into state 1,
   syncs its sprite slot, calls its virtual method 0x90 with methodArg and shows frame `cell`.
   With `wait` set, the entity's id218 is saved in unk21C first (flags215 bit 0) and the animation
   plays once while the script waits; the entity then goes back to state 0 (REC_ANIM_THEN_IDLE).
   Returns 1 when the command is done at once. */
u32 set_obj_via_ptr(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                    struct ObjStateArgs *args)
{
    struct MethodEntry *method;
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, args->wait);
    if (args->wait != 0)
    {
        obj->prevSpriteKind = obj->spriteKind;
        {
            obj->prevIdOverridden = 1;
        }
    }
    OBJ_CALL(obj, setTableIdFlag7, args->methodArg);
    obj_set_cell_coord(obj, args->cell, 0);
    thread->flags = thread->flags | REC_ANIM_THEN_IDLE;
    return flags_vars_set_obj_state(owner->ctx, thread, obj->sprite, args->wait, args->flip);
}

/* Arguments of set_list_obj_state's script command. */
struct ListObjArgs
{
    u32 slot;      /* entity of the owner's list */
    u8 methodArg;  /* passed to the entity's virtual method at vtable + 0x90 */
    u8 filler5[3];
    u32 cell;      /* frame index for obj_set_cell_coord */
    u8 flip;       /* XORed into the sprite's flip bit */
    u8 filler[3];
    u32 wait;      /* nonzero: play the animation once and wait for it to end */
};

/* Script command: puts entity `slot` of the owner's list into state 1, saves its current
   animation in slot 0, calls its virtual method 0x90 with methodArg and shows frame `cell`.
   With `wait` set, the entity's id218 is saved in unk21C first (flags215 bit 0) and the
   animation plays once while the script waits; returns 1 when the command is done at once. */
u32 set_list_obj_state(struct ScriptTask *owner, void *unused1, struct ListObjArgs *args)
{
    u32 slot = args->slot;
    struct FieldObj *obj = *(SCRIPT_ROOM(owner)->entries + slot);
    obj_set_state(obj, 1);
    obj_sync_sub_slot(obj, 0);
    if (args->wait != 0)
    {
        obj->prevSpriteKind = obj->spriteKind;
        obj->prevIdOverridden = 1;
    }
    OBJ_CALL(obj, setTableIdFlag7, args->methodArg);
    obj_set_cell_coord(obj, args->cell, 0);
    obj->ai.thread.flags = obj->ai.thread.flags | 0x200; /* flags of the script record at +0x58 */
    return flags_vars_set_obj_state(owner->ctx, &obj->ai.thread, obj->sprite, args->wait, args->flip);
}

/* Script command: args = { slot, entry, frame, unk3, unk4, flip }. Sets party sprite record `slot`
   (gPartySpriteRecs) to sprite `entry` of the owner list's record set (gRecordPtrTable), decodes `frame`
   into that sprite's record and flip (decode_coord_mode) and flips it again when `flip` bit 0 is set.
   Always returns 1 (go on with the script). */
u32 set_record_from_args(struct ScriptTask *owner, void *unused, u32 *args)
{
    u8 record;
    u8 flipped;
    struct PartySpriteRec **recordsPtr = &gPartySpriteRecs;
    u32 slot = *args++;
    struct PartySpriteRec *rec = &(*recordsPtr)[slot];
    u16 recordSet = SCRIPT_ROOM(owner)->unk126;
    u8 *block = (u8 *)*(u32 *)((u8 *)gRecordPtrTable + (recordSet << 2));
    /* the block's bytes 2-3 hold how far back its sprite id table starts */
    u8 *spriteIds = block - ((block[3] << 8) | block[2]);
    u32 entry = *args++;
    rec->spriteId = ((u16 *)spriteIds)[entry];
    record = *args++;
    decode_coord_mode((rec->spriteId >> 12) - 1, rec->spriteId & 0xFFF, record, &record, &flipped);
    rec->record = record;
    rec->frame = *args++;
    rec->hud = *args++;
    rec->flipped = (*args ^ flipped) & 1;
    rec->bit1 = 0;
    return 1;
}

/* Script command: allows only the keys in args[0] (0: all again), for everything (args[1] = 0) or until this thread
 * ends (1). */
u32 set_effect_key(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 *args)
{
    u32 slot = args[1];

    gEffectState->keys[slot] = args[0];
    if (args[0] != 0)
    {
        apply_key_filter(SCRIPT_ROOM(owner), args[0]);
        if (slot == 1)
        {
            if (ent != NULL)
            {
                gEffectState->keysThread = ent->index + FIELD_THREAD_OBJECT;
            }
            else
            {
                gEffectState->keysThread = gEffectState->curThread;
            }
        }
        gEffectState->keysForAll = (slot == 0);
        gEffectState->keysSet = 1;
    }
    else
    {
        apply_key_filter(SCRIPT_ROOM(owner), gEffectState->keys[0]);
        gEffectState->keysSet = -gEffectState->keys[0] >> 31;
        gEffectState->keysThread = (u32)-gEffectState->keys[0] >> 31;
    }
    return 1;
}

/* Script command: args = { entry index, test, address }. test >> 1 asks something about the object: 0 whether it is
   visible, 1 whether it runs a script, 2 whether it touches another object, 3 or a blocking map cell, 4 whether a bro
   touches it, 5 whether it is active. If the answer is bit 0 of test, the script goes on at the address. Returns
   1. */
u32 cmd_test_and_store(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    struct FieldObj *entity;
    struct ScriptThread *entityThread;
    u32 *test;
    u8 passed;
    u32 index = *args++;

    test = args;
    entity = *(SCRIPT_ROOM(owner)->entries + index);
    entityThread = &entity->ai.thread;
    switch ((s32)test[0] >> 1)
    {
    case 0:
        passed = (test[0] & 1) == entity->visible;
        break;
    case 1:
        passed = (entityThread->flags & SCRIPT_RUNNING) ? test[0] & 1 : (test[0] ^ 1) & 1;
        break;
    case 2:
        passed = (entity->objSides | entity->objContact) ? test[0] & 1 : (test[0] ^ 1) & 1;
        break;
    case 3:
        passed = (FIELD_OBJ_BYTE(entity, 0x25) & 0x78) ? test[0] & 1 : (test[0] ^ 1) & 1;
        break;
    case 4:
        passed = (SCRIPT_ROOM(owner)->subA->u.bro.contactIndex == entity->index ||
                  SCRIPT_ROOM(owner)->subB->u.bro.contactIndex == entity->index)
                     ? test[0] & 1
                     : (test[0] ^ 1) & 1;
        break;
    case 5:
        passed = (test[0] & 1) == entity->active;
        break;
    }
    if (passed)
        thread->pc = test[1];
    return 1;
}

/* Arguments of cmd_move_toward. */
struct MoveTowardArgs
{
    /* bit 0: arc sign +1 (else -1); bit 1: first/second are relative to the entity;
       bits 2-3: motion mode - MOTION_BY_SPEED; bit 4: first/second are in 16-pixel tiles */
    u32 flags;
    s32 fixed_axis; /* 0 x, 1 y, 2 z: the axis that keeps its value */
    s32 first;      /* target on the first other axis (y, or x) */
    s32 second;     /* target on the second other axis (z, or y) */
    u16 unk10;
    u16 filler12;
    u32 speed; /* MOTION_BY_SPEED: whole pixels or PARAM_FRACTION | n for n/16, 0 keeps the entity's */
};

/* Script command: start moving the entity to a point, keeping its position on args->fixed_axis
   (or not moving on it, when the targets are relative). Speed mode sets the entity's speed first.
   Returns 0 (and marks the record's move as running) when a move started, 1 when it is already there. */
u32 cmd_move_toward(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                    struct MoveTowardArgs *args)
{
    s32 x;
    s32 y;
    s32 z;
    u32 skip_x;
    u32 skip_y;
    u32 skip_z;
    s32 fixed_axis;
    u8 started;

    if ((((s32)args->flags >> 4) & 1) != 0)
    {
        /* tiles to pixels */
        args->first = args->first << 4;
        args->second = args->second << 4;
    }
    fixed_axis = args->fixed_axis;
    switch (fixed_axis)
    {
    case 0:
        if (((((u8)(args->flags >> 1)) ^ 1) & 1) != 0)
            x = ent->posX / 0x100;
        else
            x = 0;
        y = args->first;
        z = args->second;
        skip_x = 1;
        skip_y = 0;
        skip_z = 0;
        break;
    case 1:
        x = args->first;
        if (((((u8)(args->flags >> 1)) ^ 1) & 1) != 0)
            y = ent->posY / 0x100;
        else
            y = 0;
        z = args->second;
        skip_x = 0;
        skip_y = 1;
        skip_z = 0;
        break;
    case 2:
        x = args->first;
        y = args->second;
        if (((((u8)(args->flags >> 1)) ^ 1) & 1) != 0)
            z = (ent->posZ + ent->zOffset) / 0x100;
        else
            z = 0;
        skip_x = 0;
        skip_y = 0;
        skip_z = 1;
        break;
    }
    if ((((s32)args->flags >> 2) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        if ((args->speed & PARAM_FRACTION) != 0)
            args->speed = (args->speed & PARAM_FRACTION_MASK) << 4;
        else
            args->speed = args->speed << 8;
        if (args->speed != 0)
            set_half_23e(ent, (s16)args->speed);
    }
    started = cell_motion_obj_move_toward_target(ent, (((s32)args->flags >> 2) & 3) + MOTION_BY_SPEED,
                                                 ((s32)args->flags >> 1) & 1, x, y, z, skip_x << 8,
                                                 skip_y << 8, skip_z << 8, 0x100, 0x100, 0x100, args->unk10,
                                                 args->speed, (args->flags & 1) ? 1 : -1, -1);
    if (started != 0)
    {
        set_flag_a0_2(owner, ent, thread, 0);
        return 0;
    }
    return 1;
}

/* Arguments of cmd_move_slot. */
struct MoveToSlotArgs
{
    /* bit 0: arc sign +1 (else -1); bits 1-2: motion mode - MOTION_BY_SPEED */
    u32 flags;
    s32 fixed_axis; /* 0 x, 1 y, 2 z: the axis on which the entity keeps its own position */
    u32 slot;       /* the entity of the owner's list to move to */
    u16 unkC;
    u16 fillerE;
    u32 speed; /* MOTION_BY_SPEED: whole pixels or PARAM_FRACTION | n for n/16, 0 keeps the entity's */
};

/* Script command: start moving the entity to another entity of the owner's list (args->slot),
   keeping its own position on args->fixed_axis. Speed mode first converts args->speed to 8.8 and,
   if it isn't 0, sets the entity's speed - from the low half of args->slot, as the game does.
   Returns 0 (and marks the record's move as running) when a move started, 1 when it is already there. */
u32 cmd_move_slot(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                  struct MoveToSlotArgs *args)
{
    struct FieldObj *target;
    s32 x;
    s32 y;
    s32 z;
    u32 skip_x;
    u32 skip_y;
    u32 skip_z;
    s32 fixed_axis;
    u8 started;

    target = *(SCRIPT_ROOM(owner)->entries + args->slot);
    fixed_axis = args->fixed_axis;
    switch (fixed_axis)
    {
    case 0:
        x = ent->posX / 0x100;
        y = target->posY / 0x100;
        z = (target->posZ + target->zOffset) / 0x100;
        skip_x = 1;
        skip_y = 0;
        skip_z = 0;
        break;
    case 1:
        x = target->posX / 0x100;
        y = ent->posY / 0x100;
        z = (target->posZ + target->zOffset) / 0x100;
        skip_x = 0;
        skip_y = 1;
        skip_z = 0;
        break;
    case 2:
        x = target->posX / 0x100;
        y = target->posY / 0x100;
        z = (ent->posZ + ent->zOffset) / 0x100;
        skip_x = 0;
        skip_y = 0;
        skip_z = 1;
        break;
    }
    if ((((s32)args->flags >> 1) & 3) == 0)
    {
        /* MOTION_BY_SPEED: the speed becomes 8.8 fixed point */
        if ((args->speed & PARAM_FRACTION) != 0)
            args->speed = (args->speed & PARAM_FRACTION_MASK) << 4;
        else
            args->speed = args->speed << 8;
        if (args->speed != 0)
            set_half_23e(ent, *(s16 *)&args->slot);
    }
    started = cell_motion_obj_move_toward_target(
        ent, (((s32)args->flags >> 1) & 3) + MOTION_BY_SPEED, 0, x, y, z, skip_x << 8, skip_y << 8,
        skip_z << 8, 0x100, 0x100, 0x100, args->unkC, args->speed, (args->flags & 1) ? 1 : -1, args->slot);
    if (started != 0)
    {
        set_flag_a0_2(owner, ent, thread, 0);
        return 0;
    }
    return 1;
}

/* Script command: turns obj to face one of 8 directions (obj_set_stage), after finishing any move
 * or motion the script left running. args are (op, value):
 *   op 0: face direction value.        op 1: turn by value (wraps at 8).
 *   op 2: face the owner's list entry value (-1: the lead hero).
 *   op 3: face a random direction.
 * Always returns 1. */
u32 apply_stage_command(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args)
{
    u32 dir;
    struct FieldObj *target;
    if ((thread->flags & REC_MOVE_RUNNING) != 0)
    {
        obj_finish_move_step(obj);
        thread->flags = thread->flags & ~REC_MOVE_RUNNING;
    }
    if ((thread->flags & REC_MOTION_RUNNING) != 0)
    {
        obj_stop_motion(obj);
        thread->flags = thread->flags & ~REC_MOTION_RUNNING;
    }
    switch ((s32)*args++)
    {
    case 0:
        dir = *(u8 *)args;
        break;
    case 1:
        dir = (obj->dir + *args) & 7; /* unk24 bits 0-2: current direction */
        break;
    case 2:
        if (*args == -1)
            *args = ROOM_LEAD_HERO(SCRIPT_ROOM(owner));
        target = *(SCRIPT_ROOM(owner)->entries + *args);
        dir = (u8)direction_octant(owner->ctx, obj->posX, obj->posY, target->posX, target->posY);
        break;
    case 3:
        dir = (u8)rand_below(8, mt19937_next());
        break;
    }
    obj_set_stage(obj, dir);
    return 1;
}

/* Script command: sets the entity's box, the halfwords at Entity+0x138 (top, bottom, left, right).
 * cmds[0] bit 0: cmds[1..4] (left, top, right, bottom) are 16-px tiles, measured to the tile's
 * centre; bit 1: they are relative to the entity's position (24.8 fixed point, rounded toward 0).
 * Returns 1. */
u32 set_entity_box(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds)
{
    u8 *base = (u8 *)entity + 0x100;
    s16 scale;
    s16 centre;
    s16 originY;
    s32 originX;
    s32 d;
    s32 left, top, right, bottom;

    scale = (*cmds & 1) ? 16 : 1;
    centre = (*cmds & 1) ? 8 : 0;
    originY = ((*cmds & 2) ? entity->posY / 256 : 0) + centre;
    originX = centre + ((*cmds++ & 2) ? entity->posX / 256 : 0);
    d = scale * *cmds++;
    left = (s16)originX + d;
    *(s16 *)(base + 0x3C) = left;
    d = scale * *cmds++;
    top = originY + d;
    *(s16 *)(base + 0x38) = top;
    d = scale * *cmds++;
    right = (s16)originX + d;
    *(s16 *)(base + 0x3E) = right;
    d = scale * *cmds;
    bottom = originY + d;
    *(s16 *)(base + 0x3A) = bottom;
    return 1;
}

u32 step_entity_track(void *unused0, struct FieldObj *entity, void *unused2, struct Track *track)
{
    u8 *base = (u8 *)entity + 0x100;
    s32 kind;
    u32 slot;

    if ((track->flags & 1) != 0)
    {
        u32 z;

        track->x <<= 4;
        track->y <<= 4;
        z = track->z;
        if (z != 0x8000)
            z <<= 4;
        track->z = z;
    }
    kind = track->flags >> 1;
    slot = track->mode;
    if (kind == 1)
    {
        if (slot != 0)
        {
            u8 *xs = base + 0x32;
            u8 *ys = base + 0x52;
            u8 *zs = base + 0x72;
            s32 i = (s16)(slot - 1) * 2;
            u32 z;

            track->x += *(s16 *)(xs + i);
            track->y += *(s16 *)(ys + i);
            z = track->z;
            if (z != 0x8000)
                z += *(s16 *)(zs + i);
            track->z = z;
        }
        else
        {
            u32 z;

            track->x += entity->posX / 256;
            track->y += entity->posY / 256;
            z = track->z;
            if (z != 0x8000)
                z += (entity->posZ + entity->zOffset) / 256;
            track->z = z;
        }
    }
    {
        u8 *xs = base + 0x32;
        u8 *ys = base + 0x52;
        u8 *zs = base + 0x72;
        s32 i = (s16)slot * 2;

        *(s16 *)(xs + i) = track->x;
        *(s16 *)(ys + i) = track->y;
        *(s16 *)(zs + i) = (track->z != 0x8000) ? track->z : (entity->posZ + entity->zOffset) / 256;
    }
    return 1;
}

/* Script command: reads a flags word and eight halfwords from the script args and stores the
 * halfwords in the entity's quad coordinates (unk146). Bit 1 of the flags word picks the entity's
 * linked partner (link344) instead of the entity itself. */
u32 set_quad_coords(struct ScriptTask *owner, struct FieldObj *entity, struct ScriptThread *thread, u32 *cmds)
{
    struct FieldObj *target;
    if ((*cmds++ & 2) != 0)
        target = entity->u.enemy.body;
    else
        target = entity;
    target->ai.params.path.x[10] = *cmds++;
    target->ai.params.path.x[11] = *cmds++;
    target->ai.params.path.x[12] = *cmds++;
    target->ai.params.path.x[13] = *cmds++;
    target->ai.params.path.x[14] = *cmds++;
    target->ai.params.path.x[15] = *cmds++;
    target->ai.params.path.y[0] = *cmds++;
    target->ai.params.path.y[1] = *cmds;
    return 1;
}

/*
 * Script command: cmds[0] != 0 picks the entity's linked partner (link344) instead of the entity itself;
 * cmds[1] selects the field and cmds[2] is the value stored in it (see the switch for each field).
 * Always returns 1.
 */
u32 set_entity_field(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds)
{
    if (*cmds++ != 0)
        entity = entity->u.enemy.body;
    switch (*cmds++)
    {
    case 0:
        entity->ai.params.path.count = *cmds;
        break;
    case 1:
        entity->arcPos = *cmds;
        break;
    case 2:
        entity->arcStep = *cmds;
        break;
    case 3:
        entity->ai.params.wander.edgeMargin = *cmds;
        break;
    case 4:
        ((struct EntityBits130 *)entity)->lo3_137 = *cmds;
        break;
    case 5:
        ((struct EntityBits130 *)entity)->lo2_130 = *cmds;
        break;
    case 6:
        ((struct EntityBits130 *)entity)->bit2_130 = *cmds;
        break;
    case 7:
        entity->ai.params.wander.linkIndex = *cmds;
        break;
    }
    return 1;
}

/* Script command: cmds[0] picks the entity (0) or its linked entity, cmds[1] picks one of its
 * four-halfword parameter groups, and cmds[2..5] are stored into it. */
u32 set_box_fields(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds)
{
    struct FieldObj *target;
    struct EntityParams *params;
    struct EntityParams *paramsAlt;
    u32 *arg = cmds;
    u32 v;
    u32 w;

    if (*arg++ != 0)
        target = entity->u.enemy.body;
    else
        target = entity;
    params = (struct EntityParams *)((u8 *)target + 0x100);
    paramsAlt = params;
    switch (*arg++)
    {
    case 0:
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk108[0] = v & PARAM_FRACTION_MASK;
        else
            params->unk108[0] = v << 4;
        arg++;
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk108[1] = v & PARAM_FRACTION_MASK;
        else
            params->unk108[1] = v << 4;
        arg++;
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk108[2] = v & PARAM_FRACTION_MASK;
        else
            params->unk108[2] = v << 4;
        v = arg[1];
        if (v & PARAM_FRACTION)
            params->unk108[3] = v & PARAM_FRACTION_MASK;
        else
            params->unk108[3] = v << 4;
        break;
    case 1:
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk100[0] = (v & PARAM_FRACTION_MASK) << 4;
        else
            params->unk100[0] = v << 8;
        arg++;
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk100[1] = (v & PARAM_FRACTION_MASK) << 4;
        else
            params->unk100[1] = v << 8;
        arg++;
        v = *arg;
        if (v & PARAM_FRACTION)
            params->unk100[2] = (v & PARAM_FRACTION_MASK) << 4;
        else
            params->unk100[2] = v << 8;
        v = arg[1];
        if (v & PARAM_FRACTION)
            params->unk100[3] = (v & PARAM_FRACTION_MASK) << 4;
        else
            params->unk100[3] = v << 8;
        break;
    case 2:
        params->unk128[0] = *arg++;
        params->unk128[1] = *arg++;
        params->unk128[2] = *arg++;
        params->unk128[3] = *arg;
        break;
    case 3:
        arg[0] <<= 4;
        arg[1] <<= 4;
        arg[2] <<= 4;
        arg[3] <<= 4;
        /* fall through */
    case 4:
        params->unk120[0] = *arg++;
        params->unk120[1] = *arg++;
        params->unk120[2] = *arg++;
        params->unk120[3] = *arg;
        break;
    case 5:
        params->unk110[0] = *arg++;
        params->unk110[1] = *arg++;
        params->unk110[2] = *arg++;
        params->unk110[3] = *arg;
        break;
    case 6:
        params->unk118[0] = *arg++;
        params->unk118[1] = *arg++;
        params->unk118[2] = *arg++;
        params->unk118[3] = *arg;
        break;
    case 7:
        paramsAlt->unk13E[0] = *arg++;
        v = *arg++;
        paramsAlt->unk13E[1] = v;
        w = *arg++;
        paramsAlt->unk13E[2] = w;
        v = *arg;
        paramsAlt->unk13E[3] = v;
        break;
    case 8:
        paramsAlt->unk136[0] = *arg++;
        paramsAlt->unk136[1] = *arg++;
        paramsAlt->unk136[2] = *arg++;
        paramsAlt->unk136[3] = *arg;
        break;
    case 9:
        params->unk108[0] = *arg++;
        params->unk108[1] = *arg++;
        params->unk108[2] = *arg++;
        params->unk108[3] = *arg;
        break;
    case 10:
        params->unk100[0] = *arg++;
        params->unk100[1] = *arg++;
        params->unk100[2] = *arg++;
        params->unk100[3] = *arg;
        break;
    }
    return 1;
}

/* Script command: picks the entity's mode from gEntityModeDataTable (cmds[0] is the index).
 * Indices past the table set REC_MODE_SET off instead. Always returns 1. */
u32 set_entity_mode(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds)
{
    struct Record *rec = (struct Record *)((u8 *)entity + 0x58);
    entity->moveStopsAtTiles = 1;

    switch (cmds[0])
    {
    case 0:
        entity->moveStopsAtObjs = 1;
        break;
    case 1:
        entity->moveStopsAtObjs = 0;
        break;
    }
    if ((s32)cmds[0] <= 0x33)
    {
        rec->unk140 = gEntityModeDataTable[cmds[0]];
        rec->unkA0 = rec->unkA0 | REC_MODE_SET;
        rec->unk17E.bits.b1 = 0;
        rec->unk17E.bits.bit0 = 0;
    }
    else
    {
        rec->unkA0 = rec->unkA0 & 0xFBFF;
    }
    return 1;
}

/* Script command, set_entity_mode plus two words: args[0] is the mode (0 and 1 also set and clear
 * bit 6 of unk2B6; a mode past the table clears REC_MODE_SET), args[1] and args[2] go to the
 * entity's unk1B0/unk1B4 (Record unk158/unk15C) and to those of the entity linked at link344. */
u32 set_entity_mode_and_link(void *unused0, struct FieldObj *entity, void *unused2, u32 *args)
{
    struct FieldObjAi *ai = &entity->ai;
    struct FieldObj *body;
    entity->moveStopsAtTiles = 1;
    switch (args[0])
    {
    case 0:
        entity->moveStopsAtObjs = 1;
        break;
    case 1:
        entity->moveStopsAtObjs = 0;
        break;
    }
    if ((s32)args[0] < ENTITY_MODE_COUNT)
    {
        ai->state = gEntityModeDataTable[args[0]];
        ai->thread.flags |= REC_MODE_SET;
        ai->flags.bits.b1 = 0;
        ai->flags.bits.b0 = 0;
    }
    else
    {
        ai->thread.flags &= ~REC_MODE_SET;
    }
    args++;
    ai->rec = (void *)*args++;
    ai->sensor = (void *)*args;
    body = entity->u.enemy.body;
    if (body != NULL)
    {
        body->ai.rec = ai->rec;
        body->ai.sensor = ai->sensor;
    }
    return 1;
}

/* Starts a scripted camera move to a track's offset from the camera. Whole-pixel values are shifted to
 * 1/16 units, and a packed speed is unpacked, then the move is handed to the sprite list. */
u32 start_track_move(struct ScriptTask *owner, struct ScriptThread *thread, struct Track *track)
{
    s32 camX;
    s32 camY;
    if ((track->flags & 1) != 0)
    {
        track->x = track->x << 4;
        track->y = track->y << 4;
    }
    if (((track->flags >> 1) & 3) == 1)
    {
        u32 packed = track->z;
        u32 speed;

        if ((packed & 0x40) != 0)
            speed = (packed & 0xF) << 4;
        else
            speed = packed << 8;
        track->z = speed;
    }
    entity_camera_offset(SCRIPT_ROOM(owner), track->mode, &camX, &camY);
    sprites_obj_set_move_target(SCRIPT_ROOM(owner), (track->flags >> 1) & 3, 1, camX + track->x - 0x78,
                                camY + track->y - 0x70, *(s16 *)&track->z);
    thread->flags = thread->flags | 0x100;
    return 0;
}

/* Script command: starts motion cmd[0] by (cmd[2], cmd[3]). cmd[1]: bit 0 set means that is in cells, bits 1-2 = 1
   that cmd[4] is the speed in pixels per frame (0x40 | n: n/16) instead of the number of frames. Returns 1. */
u32 set_motion_slot(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmd)
{
    u32 *p = cmd;
    struct MotionSlot *slot = &gEffectState->motions[*p];
    u32 k = *p++;

    gEffectState->motionMask |= 1 << k;

    p[1] = -p[1];
    p[2] = -p[2];
    if ((p[0] & 1) != 0)
    {
        p[1] = p[1] << 4;
        p[2] = p[2] << 4;
    }
    if (((s32)p[0] >> 1 & 3) == 1)
    {
        s32 magnitude = ((s32 (*)(s32))gMathRoutines)((p[1] * p[1] + p[2] * p[2]) << 4);
        if ((p[3] & 0x40) != 0)
            p[3] = (p[3] & 0xF) << 2;
        else
            p[3] = p[3] << 6;
        slot->vx = (s32)((p[3] * p[1]) << 4) / magnitude;
        slot->vy = (s32)((p[3] * p[2]) << 4) / magnitude;
    }
    else
    {
        slot->vx = (s32)(p[1] << 8) / (s32)p[3];
        slot->vy = (s32)(p[2] << 8) / (s32)p[3];
    }
    slot->yBase = 0;
    slot->xBase = 0;
    slot->y = 0;
    slot->x = 0;
    if (obj != NULL)
        slot->owner = obj->index + FIELD_THREAD_OBJECT;
    else
        slot->owner = gEffectState->curThread;
    slot->xLim = p[1];
    slot->yLim = p[2];
    return 1;
}

/* Script command: shakes the scene. args: 1 to shake it up and down (0: sideways), how far, the step per frame and
   the number of swings. Returns 1. */
u32 set_effect_flags(void *unused0, void *unused1, s32 *args)
{
    gEffectState->shakeVertical = *args++;
    gEffectState->shakeAmp = *args++;
    gEffectState->shakeStep = *args++;
    gEffectState->shakeCount = *args;
    gEffectState->shakeMode = SHAKE_ON;
    return 1;
}
