#include "global.h"
#include "ram_routines.h"
#include "struct/entry.h"
#include "struct/slot.h"
#include "struct/owner.h"
#include "struct/owner_state.h"
#include "gfx/sprite_objects.h"
#include "script/scene_task.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct Obj
{
    u8 filler0[0x12];
    u8 status;
    u8 filler13[0x1F - 0x13];
    u8 unk1F;
    u8 unk20;
    u8 unk21;
    u8 filler22[0xA0 - 0x22];
    u16 unkA0;
    u8 fillerA2[0xFD - 0xA2];
    u8 unkFD;
};

struct Cmd
{
    u32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
};

/* Arguments of cmd_slot_set_flags. */
struct SlotActionCmd
{
    u32 anim;
    s32 action;
    s16 record;
    u8 filler0A[0x0C - 0x0A];
    s8 flag6;
};

/* Arguments of cmd_slot_reset_record. */
struct SlotRecordCmd
{
    u32 action;     /* SLOT_ACTION_CURRENT: the object's current action (Obj.unk21) */
    s16 record;
    u8 filler06[0x08 - 0x06];
    s8 flag6;
};
#define SLOT_ACTION_CURRENT 0xFF

/* Arguments of cmd_slot_apply_state. */
struct SlotActionWaitCmd
{
    u32 action;
    s8 flag6;
    u8 filler05[0x08 - 0x05];
    u8 wait;        /* nonzero: the script waits on the object (flags_vars_set_obj_state) */
};

struct Words7
{
    s32 w[7];
};

struct StatusBits
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

/* Byte 0xFD of a slot's 0x100-byte script record (owner->state + 0x700 + slot * 0x100): the
 * record's own slot in the low nibble, the slot it is linked to in the high one. */
struct ScriptSlotNibbles
{
    u8 filler0[0xFD];
    u8 ownSlot : 4;
    u8 linkedSlot : 4;
};

/* Arguments of cmd_slot_set_cmd_state. */
struct SlotStateCmd
{
    u32 slot;
    s32 action;
    s8 flag6;
    u8 filler9[3];
    s32 state;
};

/* Arguments of cmd_slot_reload_flagged. */
struct SlotReloadCmd
{
    u32 slot;
    s32 action;
    s16 record;
    u8 filler0A[0x0C - 0x0A];
    s8 flag6;
};

struct ObjBits1F
{
    u8 filler0[0x1F];
    u8 c : 2;
    u8 b : 2;
    u8 a : 2;
    u8 hi : 2;
};

struct FlagBit0At79
{
    u8 filler0[0x79];
    u8 bit0 : 1;
    u8 hi7 : 7;
};

struct FlagBit7At110
{
    u8 filler0[0x110];
    u8 lo7 : 7;
    u8 bit7 : 1;
};

extern u8 *gWorkBuf;

/* The Entry of slot idx: slots 0-7 keep it at +8 of gWorld->slots[idx], slots 8-15 in an
 * array of 0xD0-byte records at gWorkBuf + 0x980. */
struct WorkSlot
{
    u8 data[0xD0];
};
#define WORLD_SLOT_ENTRY(idx) ((struct Entry *)((u8 *)gWorld->slots[idx] + 8))
#define WORK_SLOT_ENTRY(idx) ((struct Entry *)((struct WorkSlot *)(gWorkBuf + 0x980) + (idx) - 8))

/* The slot a script owner runs on: slot codes 1-6 are slots 0-5, codes 7 and up slots 0 and up. */
#define OWNER_SLOT(owner) ((owner)->unk2C->slotCode - ((owner)->unk2C->slotCode <= 6 ? 1 : 7))

/* Script arguments for a fixed-point value: either a whole number, or ARG_FRACTION | n for n/16. */
#define ARG_FRACTION 0x40
#define ARG_FRACTION_MASK 0xF

void set_var(u8 *mid, u8 *low, u8 *flagsA, u8 *flagsB, s16 index, u32 value);
u32 world_frame_index(struct Owner *owner);
u32 world_frame_index_b(struct Owner *owner);

void slot_set_value(void *unused0, s16 idx, u32 value, u8 mode);
void slot_set_vec(u32 idx, s32 x, s32 y, s32 z, u32 flag);
void slot_start_motion(u32 idx, u32 flag);
void slot_set_pos_rel(struct Owner *owner, u32 idx, s32 x, s32 y, s32 z);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void refresh_slot_view(void *unused0, s16 idx);

struct ScriptObj;
struct FlagRec;
u8 flags_vars_set_obj_state(void *ctx, struct ScriptObj *obj, struct FlagRec *sub, u8 wait, u8 flip);
void slot_reload_record(void *unused0, s32 idx, s32 record);
void slot_set_flag6(struct Owner *owner, s32 idx, s32 flag);
void slot_set_bias(struct Owner *owner, u32 idx, s32 value);
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);
struct ScriptObj;
void reset_obj_params_a(void *ctx, struct ScriptObj *obj, u32 first, u32 second, u16 halfA2Value, u8 byteA5Value);
void reset_obj_params_b(void *ctx, struct ScriptObj *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4);

/* Script command: cmd[0] is a slot, cmd[1] what to set from cmd[2]: 0 the entry's 8.8 value
 * at +0x90, 1 its object's 12.4 value at +0x20, 2 the object's three 2-bit fields at +0x1F
 * (slots 16-19 are the world's extra entries and object), 3 the slot's bias. */
u32 entry_flag_store(struct Owner *owner, void *unused, u32 *cmd)
{
    u8 idx;
    s32 what;
    u32 value;

    idx = *cmd++;
    what = *cmd++;
    switch (what)
    {
    case 1:
    {
        struct Entry *entry;

        if (idx <= 7)
            entry = WORLD_SLOT_ENTRY(idx);
        else
            entry = WORK_SLOT_ENTRY(idx);
        if (entry->obj8 != 0)
        {
            value = *cmd;
            if (value & ARG_FRACTION)
                value &= ARG_FRACTION_MASK;
            else
                value <<= 4;
            entry->obj8->unk20 = value;
        }
        break;
    }
    case 0:
        if ((*cmd & ARG_FRACTION) != 0)
        {
            struct Entry *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            entry->unk90 = (*cmd & ARG_FRACTION_MASK) << 4;
        }
        else
        {
            struct Entry *entry;

            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            entry->unk90 = *cmd << 8;
        }
        break;
    case 2:
    {
        struct Obj *obj;
        struct Entry *entry;

        if (idx <= 0xF)
        {
            if (idx <= 7)
                entry = WORLD_SLOT_ENTRY(idx);
            else
                entry = WORK_SLOT_ENTRY(idx);
            obj = entry->obj8;
        }
        else if (idx == 0x10)
        {
            entry = (struct Entry *)gWorld->obj278;
            obj = entry->obj8;
        }
        else if (idx <= 0x12)
        {
            entry = (struct Entry *)gWorld->slotObjs[idx - 0x11];
            obj = entry->obj8;
        }
        else if (idx == 0x13)
        {
            obj = (struct Obj *)gWorld->marker368;
        }
        else
        {
            obj = 0;
        }
        if (obj != 0)
        {
            value = *cmd & 3;
            ((struct ObjBits1F *)obj)->a = value;
            ((struct ObjBits1F *)obj)->b = value;
            ((struct ObjBits1F *)obj)->c = value;
        }
        break;
    }
    case 3:
        slot_set_bias(owner, idx, (s8)*cmd);
        break;
    }
    return 1;
}

/* Script command: starts a motion on the owner's slot. Whole-pixel coordinates (cmd->unk0 set) are
 * scaled to 1/16 pixel, then the slot gets its value (cmd->unk14), its position (cmd->unk8, unkC, unk10),
 * and the motion starts; the object is flagged by bit 1 of its unkA0. */
u32 owner_entry_cmds_cmd_slot_set_motion(struct Owner *owner, struct Obj *obj, struct Cmd *cmd)
{
    u8 idx;
    u32 valueFlag;
    s32 value;

    if (owner->unk2C->slotCode <= 6)
        idx = owner->unk2C->slotCode - 1;
    else
        idx = owner->unk2C->slotCode - 7;
    if (cmd->unk0 != 0)
    {
        cmd->unk8 = cmd->unk8 << 4;
        cmd->unkC = cmd->unkC << 4;
        cmd->unk10 = cmd->unk10 << 4;
    }
    value = cmd->unk14;
    valueFlag = 0;
    if (((cmd->unk4 >> 1) & 3) == 1)
        valueFlag = 1;
    slot_set_value(owner, idx, value, valueFlag);
    slot_set_vec(idx, cmd->unk8, cmd->unkC, cmd->unk10, ((u8)cmd->unk4 ^ 1) & 1);
    slot_start_motion(idx, 1);
    obj->unkA0 |= 2;
    return 0;
}

/* Sets a slot's position from a position command. cmd->unk0 bit 1 means the values are integers
   that are scaled up by 16 (4 fraction bits), and an absolute position then gets +8 to centre it.
   Bit 0 makes the position relative to the owner's current one, otherwise it is absolute. */
u32 cmd_slot_set_position(struct Owner *owner, u32 unused, struct Cmd *cmd)
{
    u8 slot;
    slot = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    if ((cmd->unk0 & 2) != 0)
    {
        cmd->unk4 = cmd->unk4 << 4;
        cmd->unk8 = cmd->unk8 << 4;
        cmd->unkC = cmd->unkC << 4;
        if ((((u8)cmd->unk0 ^ 1) & 1) != 0)
        {
            cmd->unk4 += 8;
            cmd->unk8 += 8;
        }
    }
    if ((cmd->unk0 & 1) != 0)
        slot_set_pos_rel(owner, slot, cmd->unk4, cmd->unk8, cmd->unkC);
    else
        slot_set_pos_abs(owner, slot, cmd->unk4, cmd->unk8, cmd->unkC);
    return 0;
}

/*
 * Script command: starts the owner's slot moving at args[0] (1/16 px per frame) and sets the
 * deceleration that brings it to a stop after args[1] pixels (rounded: (D/2 - v*v) / D with
 * D = v + 2 * distance in 8.8), then waits for it to stop (task_spawn_wait_idle).
 */
u32 cmd_slot_set_step(struct Owner *owner, void *dst, s32 *args)
{
    struct Entry *entry;
    s32 divisor;
    s32 speed;
    s32 distance;

    if (OWNER_SLOT(owner) <= 7)
        entry = WORLD_SLOT_ENTRY(OWNER_SLOT(owner));
    else
        entry = WORK_SLOT_ENTRY(OWNER_SLOT(owner));
    args[0] = args[0] << 4; /* 1/16 px -> 8.8 */
    entry->unk92 = args[0];
    distance = args[1];
    speed = args[0];
    divisor = speed + distance * 512;
    entry->unk94 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-speed * speed + divisor / 2, divisor);
    task_spawn_wait_idle((struct SpriteObj *)entry);
    return 1;
}

/* Script branch on the running script's own slot: stopped is 1 once the slot's move has ended
 * (Entry.unk94 is 0). If that differs from args[0], the script jumps to args[1] (*jump). */
u32 cmd_copy_slot_flag(struct Owner *owner, u32 *jump, u32 *args)
{
    u32 stopped = 0;
    struct Entry *entry;

    if (OWNER_SLOT(owner) <= 7)
        entry = WORLD_SLOT_ENTRY(OWNER_SLOT(owner));
    else
        entry = WORK_SLOT_ENTRY(OWNER_SLOT(owner));
    if (entry->unk94 == 0)
        stopped = 1;
    if (stopped != *args++)
        *jump = *args;
    return 1;
}

/* Restarts the slot a script owner runs on: copies the entry's base speed (unk90) into its
 * current speed (unk7C), clears unk7A, moves the slot to the position read from the command's
 * first argument and starts its motion. Sets bit 1 of dst's unkA0 flags. Returns 0. */
u32 cmd_slot_restart(struct Owner *owner, struct Obj *dst, struct Cmd *cmd)
{
    u8 slot;
    struct Entry *entry;
    s16 posX;
    s16 posY;
    s16 posZ;
    u16 speed;

    slot = OWNER_SLOT(owner);
    if (slot <= 7)
        entry = WORLD_SLOT_ENTRY(slot);
    else
        entry = WORK_SLOT_ENTRY(slot);
    speed = entry->unk90;
    entry->unk7C = speed;
    entry->unk7A = 0;
    slot_read_pos(owner, *(s16 *)cmd, &posX, &posY, &posZ);
    slot_set_vec(slot, posX, posY, posZ, 1);
    slot_start_motion(slot, 1);
    dst->unkA0 |= 2;
    return 0;
}


/* Script command: applies a state to the slot a script owner runs on. Sets the slot's sprite
 * action and flag6, then the object's state; the object keeps its previous unk20 value
 * (the default 0x10 when it has no object). */
u32 cmd_slot_set_object_state(struct Owner *owner, void *dst, struct SlotStateCmd *cmd)
{
    u8 slot;
    u16 prevShade;
    struct Entry *slotEntry;
    struct Obj *obj;

    slot = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    refresh_slot_view(owner, slot);
    if (slot <= 7)
        slotEntry = WORLD_SLOT_ENTRY(slot);
    else
        slotEntry = WORK_SLOT_ENTRY(slot);
    obj = slotEntry->obj8;
    if (obj != NULL)
        prevShade = (s8)obj->unk20;
    else
        prevShade = 0x10;
    if (slot <= 7)
        slotEntry = WORLD_SLOT_ENTRY(slot);
    else
        slotEntry = WORK_SLOT_ENTRY(slot);
    sprite_set_action((struct SpriteObj *)slotEntry, cmd->action, cmd->slot, 0);
    slot_set_flag6(owner, slot, cmd->flag6);
    if (slot <= 7)
        slotEntry = WORLD_SLOT_ENTRY(slot);
    else
        slotEntry = WORK_SLOT_ENTRY(slot);
    obj = slotEntry->obj8;
    obj->unk20 = prevShade;
    ((struct StatusBits *)&obj->status)->bit4 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, dst, (struct FlagRec *)obj, *(u8 *)&cmd->state, 0);
}

/* Script command on the running script's own slot: sets the slot's sprite action, reloads its
 * record and sets its flag 6, keeping the object's byte at +0x20 across the action change, and
 * sets the object's status bit 4. */
u32 cmd_slot_set_flags(struct Owner *owner, void *unused, struct SlotActionCmd *cmd)
{
    u8 idx;
    u16 savedUnk20;
    struct Entry *entry;
    struct Obj *obj;

    idx = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    refresh_slot_view(owner, idx);
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    obj = entry->obj8;
    if (obj != NULL)
        savedUnk20 = (s8)obj->unk20;
    else
        savedUnk20 = 0x10;
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    sprite_set_action((struct SpriteObj *)entry, cmd->action, cmd->anim, 0);
    slot_reload_record(owner, idx, cmd->record);
    slot_set_flag6(owner, idx, cmd->flag6);
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    obj = entry->obj8;
    obj->unk20 = savedUnk20;
    ((struct StatusBits *)&obj->status)->bit4 = 1;
    return 1;
}

/* Script command on the running script's own slot: refreshes its view, sets its sprite action and
 * its flag 6 and clears the object's status bit 4; with a nonzero cmd->wait the script then waits
 * on the object (returns 0), otherwise it goes on (returns 1). */
u32 cmd_slot_apply_state(struct Owner *owner, void *script, struct SlotActionWaitCmd *cmd)
{
    u8 idx;
    struct Entry *entry;
    struct Obj *obj;

    idx = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    refresh_slot_view(owner, idx);
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    sprite_set_action((struct SpriteObj *)entry, cmd->action, 0, 0);
    slot_set_flag6(owner, idx, cmd->flag6);
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    obj = entry->obj8;
    ((struct StatusBits *)&obj->status)->bit4 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, script, (struct FlagRec *)obj, cmd->wait, 0);
}


/* Script command on the running script's own slot: refreshes its view, sets its sprite action
 * (SLOT_ACTION_CURRENT re-runs the object's current one, written back into the command), reloads
 * its record and sets its flag 6, then sets the object's status bit 4. */
u32 cmd_slot_reset_record(struct Owner *owner, void *dst, struct SlotRecordCmd *cmd)
{
    u8 idx;
    struct Entry *entry;
    struct Obj *obj;

    idx = owner->unk2C->slotCode <= 6 ? owner->unk2C->slotCode - 1 : owner->unk2C->slotCode - 7;
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    obj = entry->obj8;
    refresh_slot_view(owner, idx);
    if (cmd->action == SLOT_ACTION_CURRENT)
    {
        if (obj != NULL)
            cmd->action = obj->unk21;
        else
            cmd->action = (u32)obj; /* no object: action 0 */
    }
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    sprite_set_action((struct SpriteObj *)entry, cmd->action, 0, 0);
    slot_reload_record(owner, idx, cmd->record);
    slot_set_flag6(owner, idx, cmd->flag6);
    if (obj != NULL)
        ((struct StatusBits *)&obj->status)->bit4 = 1;
    return 1;
}


/* Script command: moves the slot cmd->unk0 onto its sprite action (cmd->unk8, cmd->unk4), keeps the object's
 * shade (unk20) and clears its bit4 status, then sets its object state with cmd->unk10. When cmd->unk10 is set
 * the script's record is also linked to that slot (unkA0 bit 11). */
u32 cmd_slot_set_record_state(struct Owner *owner, u8 *dst, struct Cmd *cmd)
{
    struct Entry *entry;
    struct Obj *obj;
    u16 savedShade;

    if (cmd->unk10 != 0)
    {
        ((struct Obj *)dst)->unkA0 |= 0x800;
        ((struct ScriptSlotNibbles *)dst)->linkedSlot = cmd->unk0;
    }
    dst = (u8 *)owner->unk2C + ((cmd->unk0 << 8) + 0x700);
    refresh_slot_view(owner, (s16)cmd->unk0);
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY(cmd->unk0);
    obj = entry->obj8;
    if (obj != NULL)
        savedShade = (s8)obj->unk20;
    else
        savedShade = 0x10;
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY(cmd->unk0);
    sprite_set_action((struct SpriteObj *)entry, cmd->unk8, cmd->unk4, 0);
    slot_set_flag6(owner, (s16)cmd->unk0, (s8)cmd->unkC);
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY(cmd->unk0);
    obj = entry->obj8;
    obj->unk20 = savedShade;
    ((struct StatusBits *)&obj->status)->bit4 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)dst, (struct FlagRec *)obj, (u8)cmd->unk10, 0);
}
/* Script command, like cmd_slot_set_flags but on slot cmd->unk0: sets the slot's sprite action
 * (cmd->unk8, with anim cmd->unk4), reloads its record (s16 at +0xC) and sets its flag 6 (s8 at
 * +0x10), keeping the object's byte at +0x20 across the action change, and sets the object's
 * status bit 4. */
u32 cmd_slot_reload_object(struct Owner *owner, void *unused, struct Cmd *cmd)
{
    struct Entry *entry;
    struct Obj *obj;
    u16 savedUnk20;

    refresh_slot_view(owner, *(s16 *)cmd);
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->unk0);
    obj = entry->obj8;
    if (obj != NULL)
        savedUnk20 = (s8)obj->unk20;
    else
        savedUnk20 = 0x10;
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->unk0);
    sprite_set_action((struct SpriteObj *)entry, cmd->unk8, cmd->unk4, 0);
    slot_reload_record(owner, *(s16 *)cmd, *(s16 *)((u8 *)cmd + 0xC));
    slot_set_flag6(owner, *(s16 *)cmd, *(s8 *)((u8 *)cmd + 0x10));
    if ((s32)cmd->unk0 <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->unk0);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->unk0);
    obj = entry->obj8;
    obj->unk20 = savedUnk20;
    ((struct StatusBits *)&obj->status)->bit4 = 1;
    return 1;
}

/* Script command on slot cmd->slot: if cmd->state is set, links the running script to the slot
 * (flag 0x800, slot in the high nibble of byte 0xFD). Then sets the slot's sprite action and its
 * flag 6, clears its object's status bit 4 and sets the state of the slot's script record. */
u32 cmd_slot_set_cmd_state(struct Owner *owner, u8 *script, struct SlotStateCmd *cmd)
{
    struct Entry *entry;
    struct Obj *obj;

    if (cmd->state != 0)
    {
        ((struct Obj *)script)->unkA0 |= 0x800;
        ((struct ScriptSlotNibbles *)script)->linkedSlot = cmd->slot;
    }
    script = (u8 *)owner->unk2C + 0x700 + (cmd->slot << 8);
    refresh_slot_view(owner, (s16)cmd->slot);
    if ((s32)cmd->slot <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->slot);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->slot);
    sprite_set_action((struct SpriteObj *)entry, cmd->action, 0, 0);
    slot_set_flag6(owner, *(s16 *)&cmd->slot, cmd->flag6);
    if ((s32)cmd->slot <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->slot);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->slot);
    obj = entry->obj8;
    ((struct StatusBits *)&obj->status)->bit4 = 0;
    return (u8)flags_vars_set_obj_state((u8 *)owner + 0x1C, (struct ScriptObj *)script, (struct FlagRec *)obj, *(u8 *)&cmd->state, 0);
}

/* Script command on slot cmd->slot: sets the slot's sprite action, reloads its record and sets
 * its flag 6, then sets the status bit 4 of the slot's object. */
u32 cmd_slot_reload_flagged(struct Owner *owner, void *unused, struct SlotReloadCmd *cmd)
{
    struct Entry *entry;

    refresh_slot_view(owner, *(s16 *)&cmd->slot);
    if ((s32)cmd->slot <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->slot);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->slot);
    sprite_set_action((struct SpriteObj *)entry, cmd->action, 0, 0);
    slot_reload_record(owner, *(s16 *)&cmd->slot, cmd->record);
    slot_set_flag6(owner, *(s16 *)&cmd->slot, cmd->flag6);
    if ((s32)cmd->slot <= 7)
        entry = WORLD_SLOT_ENTRY(cmd->slot);
    else
        entry = WORK_SLOT_ENTRY((s32)cmd->slot);
    ((struct StatusBits *)&entry->obj8->status)->bit4 = 1;
    return 1;
}

/* Script command on the owner's current slot (slotCode - 7), like cmd_slot_mode_cmd: cmd->unk0
 * 0 sets and 1 clears status bit 4 of the slot's object (slots 0-15, 16: gWorld->entry278,
 * 17-18: gWorld->entries284, 19: gWorld->obj368); 2 applies the pose to the slot entry's parts. */
u32 cmd_slot_mode_owner(struct Owner *owner, void *unused, struct Cmd *cmd)
{
    u8 slot;
    s32 mode;
    struct Obj *obj;
    struct Entry *entry;

    slot = owner->unk2C->slotCode - 7;
    mode = cmd->unk0;
    switch (mode)
    {
    case 0:
        if (slot <= 15)
        {
            if (slot <= 7)
                entry = WORLD_SLOT_ENTRY(slot);
            else
                entry = WORK_SLOT_ENTRY(slot);
            obj = entry->obj8;
        }
        else if (slot == 16)
        {
            obj = ((struct Entry *)gWorld->obj278)->obj8;
        }
        else if (slot <= 18)
        {
            obj = ((struct Entry *)gWorld->slotObjs[slot - 17])->obj8;
        }
        else if (slot == 19)
        {
            obj = (struct Obj *)gWorld->marker368;
        }
        else
        {
            obj = 0;
        }
        if (obj != 0)
            ((struct StatusBits *)&obj->status)->bit4 = 1;
        break;
    case 1:
        if (slot <= 15)
        {
            if (slot <= 7)
                entry = WORLD_SLOT_ENTRY(slot);
            else
                entry = WORK_SLOT_ENTRY(slot);
            obj = entry->obj8;
        }
        else if (slot == 16)
        {
            obj = ((struct Entry *)gWorld->obj278)->obj8;
        }
        else if (slot <= 18)
        {
            obj = ((struct Entry *)gWorld->slotObjs[slot - 17])->obj8;
        }
        else if (slot == 19)
        {
            obj = (struct Obj *)gWorld->marker368;
        }
        else
        {
            obj = 0;
        }
        if (obj != 0)
            ((struct StatusBits *)&obj->status)->bit4 = 0;
        break;
    case 2:
        if (slot <= 7)
            entry = WORLD_SLOT_ENTRY(slot);
        else
            entry = WORK_SLOT_ENTRY(slot);
        apply_pose_to_parts((struct SpriteObj *)entry);
        break;
    }
    return 1;
}
/* Script command on the slot given in args[1], like cmd_slot_mode_owner: args[0] 0 sets and 1 clears
 * status bit 4 of the slot's object (slots 0-15, 16: gWorld->entry278, 17-18: gWorld->entries284,
 * 19: gWorld->obj368); 2 applies the pose to the slot entry's parts. */
u32 cmd_slot_mode_cmd(struct Owner *owner, void *unused, s32 *args)
{
    s32 mode;
    struct Obj *obj;
    struct Entry *entry;

    mode = *args++;
    switch (mode)
    {
    case 0:
    {
        s32 slot = *args;

        if (slot <= 15)
        {
            if (slot <= 7)
                entry = WORLD_SLOT_ENTRY(slot);
            else
                entry = WORK_SLOT_ENTRY(slot);
            obj = entry->obj8;
        }
        else if (slot == 16)
        {
            obj = ((struct Entry *)gWorld->obj278)->obj8;
        }
        else if (slot <= 18)
        {
            obj = ((struct Entry *)gWorld->slotObjs[slot - 17])->obj8;
        }
        else if (slot == 19)
        {
            obj = (struct Obj *)gWorld->marker368;
        }
        else
        {
            obj = 0;
        }
        if (obj != 0)
            ((struct StatusBits *)&obj->status)->bit4 = 1;
        break;
    }
    case 1:
    {
        s32 slot = *args;

        if (slot <= 15)
        {
            if (slot <= 7)
                entry = WORLD_SLOT_ENTRY(slot);
            else
                entry = WORK_SLOT_ENTRY(slot);
            obj = entry->obj8;
        }
        else if (slot == 16)
        {
            obj = ((struct Entry *)gWorld->obj278)->obj8;
        }
        else if (slot <= 18)
        {
            obj = ((struct Entry *)gWorld->slotObjs[slot - 17])->obj8;
        }
        else if (slot == 19)
        {
            obj = (struct Obj *)gWorld->marker368;
        }
        else
        {
            obj = 0;
        }
        if (obj != 0)
            ((struct StatusBits *)&obj->status)->bit4 = 0;
        break;
    }
    case 2:
    {
        s32 slot = *args;

        if (slot <= 7)
            entry = WORLD_SLOT_ENTRY(slot);
        else
            entry = WORK_SLOT_ENTRY(slot);
        apply_pose_to_parts((struct SpriteObj *)entry);
        break;
    }
    }
    return 1;
}
extern u8 gUnk_02000280[];
extern const u16 gTileHalfTable[];
extern const u8 gUnk_089F46B0[];
u32 cmd_slot_copy_tile(struct Owner *owner, struct Obj *dst, struct Cmd *cmd)
{
    struct Entry *entry;
    s32 idx;
    s32 paletteMask;
    s32 palette;
    u16 archiveEntry;
    u8 *src;
    void (*copy)(u8 *, u8 *, u32);
    u32 *args = (u32 *)cmd;

    if (args[0] == 0x3F)
        args[0] = ((struct ScriptSlotNibbles *)dst)->ownSlot;
    idx = args[0];
    if (idx <= 7)
        entry = WORLD_SLOT_ENTRY(idx);
    else
        entry = WORK_SLOT_ENTRY(idx);
    paletteMask = *(u16 *)((u8 *)entry->obj8 + 0x14);
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;
    palette += idx;
    args++;
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    archiveEntry = gTileHalfTable[*args + (gSys.linkMode != 0)];
    src = (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (archiveEntry << 2));
    copy(src, gUnk_02000280 + (palette << 5), 0x20);
    gSys.objPalDirty |= 1 << palette;
    return 1;
}

/* Script command: stores the distance in pixels between the battle objects in slots cmd->unk8 and
 * cmd->unkC into script variable *(s16 *)cmd (see cmd_set_var_from_source). Only mode 0
 * (cmd->unk4) exists; any other leaves the value unset. Positions are 24.8 fixed point: each is
 * brought down to 1/16 pixel first so the squares don't overflow. */
u32 cmd_set_var_distance(struct Owner *owner, u8 *thread, struct Cmd *cmd, u8 *frame)
{
    s32 distance;
    s32 pos[14];  /* the 7 words at +0x14 of each slot: [1..3] are x, y, z */
    s32 *posB;

    if (cmd->unk4 == 0)
    {
        *(struct Words7 *)pos = *(struct Words7 *)((u8 *)gWorld->slots[cmd->unk8] + 0x14);
        posB = &pos[7];
        *(struct Words7 *)posB = *(struct Words7 *)((u8 *)gWorld->slots[cmd->unkC] + 0x14);
        pos[1] = pos[1] / 0x10;
        pos[2] = pos[2] / 0x10;
        pos[3] = pos[3] / 0x10;
        posB[1] = posB[1] / 0x10;
        posB[2] = posB[2] / 0x10;
        posB[3] = posB[3] / 0x10;
        distance = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(
            (posB[1] - pos[1]) * (posB[1] - pos[1]) + (posB[2] - pos[2]) * (posB[2] - pos[2]) + (posB[3] - pos[3]) * (posB[3] - pos[3])) / 0x10;
    }
    set_var(frame, thread + 0x18, (u8 *)owner->unk2C + 0x1794, thread + 0xA8, *(s16 *)cmd, distance);
    return 1;
}
/* Script command: stores a value from one of ten battle sources (cmd->unk4) into script
 * variable *(s16 *)cmd (set_var: <= 60 a local word, then a flag, then a global var).
 * gWorld->cur is the acting battle object; its +0xEC is >= 0 for an enemy and ~party
 * index for a hero. */
u32 cmd_set_var_from_source(struct Owner *owner, u8 *thread, struct Cmd *cmd, u8 *frame)
{
    s32 value;

    switch (cmd->unk4)
    {
    case 0:
        value = gWorld->unk2BB;
        break;
    case 1: /* the actor's id: an enemy's own, a hero's party index + 6 */
        {
            s16 *actorIndex = (s16 *)((u8 *)gWorld->active + 0xEC);
            if (*actorIndex >= 0)
                value = *actorIndex;
            else
                value = 5 - *actorIndex;
        }
        break;
    case 2: /* a hero's low 5 bits at +0x110, -1 for an enemy */
        if (*(s16 *)((u8 *)gWorld->active + 0xEC) < 0)
            value = ((u32)*((u8 *)gWorld->active + 0x110) << 27) >> 27;
        else
            value = -1;
        break;
    case 3: /* byte +0xF4 of the object linked at +0x34 (through its +0x28), or -1 */
        if (*(u8 **)((u8 *)gWorld->active + 0x34) != 0)
            value = *(*(u8 **)(*(u8 **)((u8 *)gWorld->active + 0x34) + 0x28) + 0xF4);
        else
            value = -1;
        break;
    case 4:
        value = *((u8 *)gWorld->active + 0xF4);
        break;
    case 5:
        value = gWorld->unk2B6;
        break;
    case 6:
        value = world_frame_index(owner);
        break;
    case 7:
        value = world_frame_index_b(owner);
        break;
    case 8:
        value = *((u8 *)gWorld->active + 0x113);
        break;
    case 9: /* bit 1 of gWorld's contact flags at +0x2C1 */
        value = ((u32)gWorld->flags2C1.byte << 30) >> 31;
        break;
    }
    set_var(frame, thread + 0x18, (u8 *)owner->unk2C + 0x1794, thread + 0xA8, *(s16 *)cmd, value);
    return 1;
}
