/* Script commands that move, set, release and spawn the sprite slots of an owner. */

#include "global.h"
#include "struct/entry.h"
#include "struct/owner.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/owner_state.h"
#include "struct/slot_entry.h"
#include "struct/slot_sprite.h"
#include "struct/part_template.h"
#include "struct/slot_pos.h"
#include "struct/script_thread.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "gfx/sprite_objects.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "menu/menu_objects.h"
#include "menu/result_screen.h"
#include "scene/obj_blocks.h"
#include "text/text_window.h"
#include "world_shake.h"
#include "gfx/sprite_parts.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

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

u32 world_frame_index(struct Owner *owner);
u32 world_frame_index_b(struct Owner *owner);

void slot_set_value(void *unused0, s16 idx, u32 value, u8 mode);
void slot_set_vec(s32 idx, s32 x, s32 y, s32 z, s32 flag);
s32 anim_dispatch(struct AnimObj *obj, u32 mask, s32 value, u32 extra);
void slot_start_motion(s16 index, u8 refresh_ring);
void slot_set_pos_rel(struct Owner *owner, u32 idx, s32 x, s32 y, s32 z);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void refresh_slot_view(void *unused0, s16 idx);
u8 flags_vars_set_obj_state(void *ctx, struct ScriptObj *obj, struct FlagRec *sub, u8 wait, u8 flip);
void slot_reload_record(void *unused0, s32 idx, s32 record);
void slot_set_flag6(void *unused0, s32 idx, s32 flag);
void slot_set_bias(void *unused0, s32 idx, s32 bias);
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);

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
    task_spawn_wait_idle((struct Actor *)entry);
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

void slot_pos_offset(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ);

struct WorldView
{
    u8 filler0[4];
    u8 unk4;
    u8 filler5[0xC - 5];
    u8 unkC; /* bit 7: two heroes */
    u8 fillerD[0x18 - 0xD];
    u16 unk18;
    u8 filler1A[0x1C - 0x1A];
    u8 *unk1C;
    u8 filler20[0x24 - 0x20];
    void (*callback24)(void);
    u8 filler28[0x30 - 0x28];
    u16 unk30; /* frames for callback24 */
    u8 filler32[0x58 - 0x32];
    u8 *slots[8];
    u8 *unk78;
    u8 *curObj;
    u8 *fig1; /* the two battle figures (SlotObj; hp at +0xF6, sprite object at +8) */
    u8 *fig2;
    u8 filler88[0x248 - 0x88];
    u8 *unk248; /* the screen's palette fader (the object sub_08115F54 starts a fade on) */
    void *focus; /* the map object the camera follows */
    u8 filler250[0x2B4 - 0x250];
    u16 unk2B4;
    u8 filler2B6[0x2BF - 0x2B6];
    u8 unk2BF;
    u8 unk2C0; /* bits 0-1: knock-out state, bit 4: a slot spawn ran */
    u8 filler2C1[0x2E0 - 0x2C1];
    u32 partGfx[3]; /* graphics blocks cmd_world_slot loaded (lookup_or_alloc_13b4) */
    u16 unk2EC;
    u16 unk2EE;
    u8 filler2F0[0x310 - 0x2F0];
    u8 *statusObj; /* the status display's owner (state_status_release) */
    u8 filler314[0x346 - 0x314];
    u8 unk346;
    u8 filler347[0x350 - 0x347];
    u8 unk350;
    u8 unk351;
    u8 filler352[0x354 - 0x352];
    /* Camera scroll, run by world_scroll_step: the focus moves from (scrollStartX, scrollStartY)
     * by (scrollDX, -scrollDY), scrollSpeed sixteenths of a pixel per frame. */
    s16 scrollStartX;
    s16 scrollStartY;
    s16 scrollDX;
    s16 scrollDY;
    u16 scrollSpeed;
    u16 scrollProgress; /* distance covered so far, in sixteenths of a pixel */
};


/* The object in one of gWorld's slots (0x130 bytes; its sprite object starts at +8). */
struct SlotObj
{
    u8 filler0[0x10];
    u8 *sprite;
    u8 filler14[0x18 - 0x14];
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    u8 filler24[0x7E - 0x24];
    u8 flags7E; /* bits 1-2 (SLOT_LOCK_MASK): both set = scripts can't change its fields */
    u8 filler7F[0xA4 - 0x7F];
    u32 unkA4;
    u32 unkA8;
    u32 unkAC;
    u8 fillerB0[0xBC - 0xB0];
    u32 unkBC;
    u16 unkC0;
    u16 unkC2;
    u16 pointX; /* a point in whole pixels; slot_follow_source offsets it */
    u16 pointY;
    u16 pointZ;
    u8 fillerCA[0xCB - 0xCA];
    s8 unkCB; /* copied from bytes 4-6 of partData */
    s8 unkCC;
    s8 unkCD;
    u8 fillerCE[0xD8 - 0xCE];
    s32 homeX; /* where place_part_in_slot put it, in 1/256 pixels */
    s32 homeY;
    s32 homeZ;
    u8 *partData; /* a gPartTemplates entry's data (cmd_slot_table) */
    u8 fillerE8[0xEC - 0xE8];
    s16 partId; /* gPartTemplates index, or < 0 for a party member */
    u8 fillerEE[0xF0 - 0xEE];
    u32 unkF0;
    u8 fillerF4[0xF6 - 0xF4];
    u16 hp;
    u16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    u16 unkFC;
    u8 fillerFE[0x102 - 0xFE];
    u16 unk102;
    u16 defense;
    u16 unk106;
    u8 filler108[0x10E - 0x108];
    u16 unk10E;
    u8 flags110lo : 6;
    u8 placeFlag : 1; /* the flag place_part_in_slot was given */
    u8 flags110hi : 1;
    u8 status; /* bit 1 (SLOT_STATUS_BUSY): it can't be stopped this frame */
    u8 filler112[0x11E - 0x112];
    u16 motionFlags; /* which anim_set_motion_* moves are running */
};

#define SLOT_STATUS_BUSY 2
#define SLOT_LOCK_MASK 6 /* SlotObj.flags7E bits 1-2 */

/* Which field cmd_slot_set_field writes (cmd[2]). */
enum SlotField
{
    SLOT_FIELD_HP = 8,
    SLOT_FIELD_102 = 9,       /* party members only */
    SLOT_FIELD_106 = 10,
    SLOT_FIELD_FC = 11,       /* party members only */
    SLOT_FIELD_DEFENSE = 15,
    SLOT_FIELD_ANIM = 17,     /* runs anim_dispatch instead */
    SLOT_FIELD_A4 = 18,
    SLOT_FIELD_A8 = 19,
    SLOT_FIELD_AC = 20,
    SLOT_FIELD_10E = 24,
    SLOT_FIELD_LOCK = 25,     /* SlotObj.flags7E bits 1-2 */
    SLOT_FIELD_WORLD_18 = 0x1F /* gWorld->unk18, no slot */
};

/* Flags in the u16 at +0xA0 of a script object. */
#define SCRIPT_OBJ_SCROLLING 0x100 /* world_scroll_step moves the camera each frame */

/* Three 10-bit fields packed in the word at gWorld+0x2EC: which graphics entry cmd_world_slot loads
 * into gWorld->partGfx[0-2]. */
struct WorldBits2EC
{
    u8 filler0[0x2EC];
    u32 partGfxIndex0 : 10;
    u32 partGfxIndex1 : 10;
    u32 partGfxIndex2 : 10;
    u32 rest : 2;
};

struct SlotByteFD
{
    u8 filler0[0xFD];
    u8 lo : 4;
    u8 hi : 4;
};

struct SlotBits7F
{
    u8 filler0[0x7F];
    u8 lo7 : 7;
    u8 bit7 : 1;
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

struct SlotBits7E
{
    u8 filler0[0x7E];
    u8 bit0 : 1;
    u8 side : 2; /* SLOT_LOCK_MASK bits; cmd_slot_spawn_b picks a slot by them */
    u8 hi5 : 5;
};

/* Inline copy of owner_set_flags_1788 (code_080F8900.c): sets `mask` in the owner state's word at 0x1788. */
static inline void owner_state_set_flags(struct Owner *owner, u32 mask)
{
    *(u32 *)((u8 *)owner->unk2C + 0x1788) |= mask;
}

/* Moves entry idx's sprite to its base position plus its offset. */
static inline void slot_entry_place_sprite(u8 **table, u8 idx)
{
    u32 off = (u8)idx << 4;
    u8 *base = *table;
    struct SlotPos *sprite;
    struct SlotEntry *entry;
    u32 y;

    base += off;
    entry = (struct SlotEntry *)base;
    sprite = (struct SlotPos *)entry->obj;
    sprite->x = entry->baseX + entry->offsetX;
    y = entry->offsetY;
    base = (u8 *)(u32)entry->baseY;
    y += (u32)base;
    sprite->y = y;
    sprite->depth = 0x7FFF - y;
}
extern u8 gUnk_02000080[];
extern u8 gClaimKindTable[];
s32 cmd_spawn_obj(u8 *table, u32 art, u32 sub, u32 width, s32 a, s32 b, s32 c);
extern const struct PartTemplate gPartTemplates[];

static inline u8 *slot_entity(s32 idx)
{
    if (idx < 8)
        return ((u8 *)gWorld->slots[idx]) + 8;
    return (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + idx - 8);
}

extern const struct MotionEntry gRomMotionTable[][6];

/*
 * Script command: sets variable cmd[0] (set_var) to a value of slot cmd[2], picked by cmd[1]:
 * 0-2: its entity's x, y or height in whole pixels (slots 0-7 are gWorld's, 8 and up gWorkBuf's),
 * 3: the halfword at +0xEC of the slot, 4-6: its x, y or z in gRomMotionTable for the current
 * layout (gWorld->unk1C[1]), 7-9: the same plus the slot's offsets (bytes 4-6 of its data at +0xE4).
 */
u32 cmd_set_var_from_slot_field(struct Owner *owner, u8 *dst, s32 *cmd, u8 *extra)
{
    u16 value;
    u8 *entity;

    switch (cmd[1])
    {
    case 0:
        if (cmd[2] <= 7)
            entity = ((u8 *)gWorld->slots[cmd[2]]) + 8;
        else
            entity = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + cmd[2] - 8);
        value = *(s32 *)(entity + 0x10) / 0x100;
        break;
    case 1:
        if (cmd[2] <= 7)
            entity = ((u8 *)gWorld->slots[cmd[2]]) + 8;
        else
            entity = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + cmd[2] - 8);
        value = *(s32 *)(entity + 0x14) / 0x100;
        break;
    case 2:
        if (cmd[2] <= 7)
            entity = ((u8 *)gWorld->slots[cmd[2]]) + 8;
        else
            entity = (u8 *)((struct { u8 data[0xD0]; } *)(gWorkBuf + 0x980) + cmd[2] - 8);
        value = *(s32 *)(entity + 0x18) / 0x100;
        break;
    case 3:
        value = *(u16 *)(((u8 *)gWorld->slots[cmd[2]]) + 0xEC);
        break;
    case 4:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].x;
        break;
    case 5:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].y;
        break;
    case 6:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].z;
        break;
    case 7:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].x
              + *(s8 *)(*(u8 **)(((u8 *)gWorld->slots[cmd[2]]) + 0xE4) + 4);
        break;
    case 8:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].y
              + *(s8 *)(*(u8 **)(((u8 *)gWorld->slots[cmd[2]]) + 0xE4) + 5);
        break;
    case 9:
        value = gRomMotionTable[gWorld->unk1C[1]][cmd[2]].z
              + *(s8 *)(*(u8 **)(((u8 *)gWorld->slots[cmd[2]]) + 0xE4) + 6);
        break;
    }
    set_var(extra, dst + 0x18, (u8 *)owner->unk2C + 0x1794, dst + 0xA8, *(s16 *)cmd, (s16)value);
    return 1;
}

/*
 * Script command: sets field cmd[2] (enum SlotField) of slot cmd[0] to cmd[1]. Field 0x1F sets
 * gWorld->unk18 instead; a slot whose lock bits are both set is left alone, and fields 9 and 11
 * are only written for party members.
 */
u32 cmd_slot_set_field(u32 unused0, u32 unused1, u32 *cmd)
{
    struct SlotObj *slot;
    s32 field;
    u8 *flags;
    u32 bits;
    s32 mask;

    mask = ~SLOT_LOCK_MASK;
    field = cmd[2];
    if (field == SLOT_FIELD_WORLD_18)
    {
        gWorld->unk18 = cmd[1];
        return 1;
    }
    slot = (struct SlotObj *)gWorld->slots[cmd[0]];
    if ((slot->flags7E & SLOT_LOCK_MASK) == SLOT_LOCK_MASK)
    {
        return 1;
    }
    switch (field)
    {
    case SLOT_FIELD_HP:
        {
            u32 value = cmd[1];
            slot->hp = value;
        }
        break;
    case SLOT_FIELD_102:
        if (slot->partId < 0)
        {
            {
                u32 value = cmd[1];
                slot->unk102 = value;
            }
        }
        break;
    case SLOT_FIELD_106:
        {
            u32 value = cmd[1];
            slot->unk106 = value;
        }
        break;
    case SLOT_FIELD_FC:
        if (slot->partId < 0)
        {
            {
                u32 value = cmd[1];
                slot->unkFC = value;
            }
        }
        break;
    case SLOT_FIELD_DEFENSE:
        {
            u32 value = cmd[1];
            slot->defense = value;
        }
        break;
    case SLOT_FIELD_A4:
        slot->unkA4 = cmd[1];
        break;
    case SLOT_FIELD_A8:
        slot->unkA8 = cmd[1];
        break;
    case SLOT_FIELD_AC:
        slot->unkAC = cmd[1];
        break;
    case SLOT_FIELD_10E:
        {
            u32 value = cmd[1];
            slot->unk10E = value;
        }
        break;
    case SLOT_FIELD_LOCK:
        {
            u32 value = cmd[1];

            flags = &slot->flags7E;
            bits = (value & 3) << 1;
            *flags = (*flags & mask) | bits;
        }
        break;
    case SLOT_FIELD_ANIM:
        anim_dispatch((struct AnimObj *)slot, cmd[1], 0xC8, 0);
        break;
    }
    return 1;
}

/* Runs one slot command from a script: the first argument picks the world slot, the second is the
   operation. 0 spawns effect `arg` at the slot's object position (and moves bit 2 of the slot flags into
   bit 3, then sets bit 2); 1 links the slot's list with the list of slot `arg`; 2 stores `arg` in the
   slot's u16 at 0x124. Returns 1. */
u32 cmd_slot_link_list(u32 unused0, u32 unused1, u32 *cmd)
{
    u32 *cursor;
    u8 *obj;
    u8 *entry;
    s32 mode;
    s32 value;

    cursor = cmd;
    entry = (u8 *)gWorld->slots[*cursor++];
    obj = entry + 8;
    mode = *cursor++;
    switch (mode)
    {
    case 0:
        ((struct SlotBits7F *)entry)->bit3 = ((struct SlotBits7F *)entry)->bit2;
        ((struct SlotBits7F *)entry)->bit2 = 1;
        effect_spawn_at(*cursor, *(s32 *)(obj + 0x38) / 0x100, *(s32 *)(obj + 0x3C) / 0x100,
                        *(s32 *)(obj + 0x40) / 0x100, (struct Actor *)obj);
        break;
    case 1:
        list_splice_pair((struct RingNode *)entry, (struct RingNode *)gWorld->slots[*cursor]);
        break;
    case 2:
        value = *cursor;
        *(u16 *)(entry + 0x124) = value;
        break;
    }
    return 1;
}

/* Script command: args are { slot, stat, factor }. Clears the battler's raised/lowered state of
 * stat change `stat` (0: A, 1: B, 2: C, bits 0x0C/0x30/0xC0 at +0x11E) and applies it again with
 * the 8.8 `factor` through anim_set_motion_a/b/c, with a chance that always passes. Returns 1. */
u32 slot_cmds_cmd_slot_set_motion(u32 unused0, u32 unused1, u32 *args)
{
    struct WorldView *world;
    u32 *arg;
    u8 *battler;
    s32 stat;

    arg = args;
    world = (struct WorldView *)gWorld;
    battler = world->slots[*arg++];
    stat = *arg++;
    switch (stat)
    {
    case 0:
        *(u16 *)(battler + 0x11E) = *(u16 *)(battler + 0x11E) & 0xFFF3;
        anim_set_motion_a((struct AnimObj *)battler, *(u16 *)arg, 0x7FFFFFFF);
        break;
    case 1:
        *(u16 *)(battler + 0x11E) = *(u16 *)(battler + 0x11E) & 0xFFCF;
        anim_set_motion_b((struct AnimObj *)battler, *(u16 *)arg, 0x7FFFFFFF);
        break;
    case 2:
        *(u16 *)(battler + 0x11E) = *(u16 *)(battler + 0x11E) & 0xFF3F;
        anim_set_motion_c((struct AnimObj *)battler, *(u16 *)arg, 0x7FFFFFFF);
        break;
    }
    return 1;
}

/* Script command 0x71: attaches the thread's slot object to slot cmd[0] at attach index cmd[1]
 * (cmd[2]: 1 sets flag 0x200 on the thread, 2 attaches as an entry). When cmd[0] > 8 it picks a
 * random slot on a side instead: side 1 for 15, side 2 otherwise. cmd[3..5] set the slot's unkA4,
 * unkA8 and unkAC unless they are -0x10000. The thread waits (its pc goes back to cmdStart) while
 * the slot is busy or a ko is pending; otherwise the owner gets flag 0x200 and the world's
 * countdown starts (unless the hero markers are running). */
u32 cmd_slot_spawn_a(struct Owner *owner, struct ScriptThread *thread, u32 *cmd)
{
    u8 *slot;
    u8 *attachObj;
    s32 koState;
    s32 target;
    s32 wantSide;
    s16 i;
    s16 matches;
    struct WorldView *world;

    gWorld->active = (u8 *)gWorld->slots[((struct SlotByteFD *)thread)->lo];
    slot = gWorld->active;
    if ((cmd[2] & 4) == 0 && *(u32 *)(slot + 0x54) != 0)
    {
        thread->start = (u8 *)thread->cmdStart;
        return 0;
    }
    if (cmd[6] != 0 && (gWorld->figMode2C0.byte & 0x10) == 0 && (koState = gWorld->figMode2C0.byte & 3) != 0
        && (gWorld->flagsC.byte & 0x80) == 0
        && ((((struct SlotObj *)((u8 *)gWorld->fig[0]))->motionFlags | ((struct SlotObj *)((u8 *)gWorld->fig[1]))->motionFlags) & 0x300) == 0)
    {
        if (koState != 3)
        {
            task_create_list_4c(state_setup_menu, 0);
            gWorld->figMode2C0.bits.mode = 3;
        }
        thread->start = (u8 *)thread->cmdStart;
        return 0;
    }
    target = cmd[0];
    attachObj = slot + 8;
    if (target > 8)
    {
        wantSide = 2;
        if (target == 15)
            wantSide = 1;
        i = 0;
        matches = 0;
        do
        {
            u8 *other = (u8 *)gWorld->slots[i];

            if (other != NULL && ((struct SlotBits7E *)other)->side == wantSide)
            {
                matches++;
                if (rand_below(matches, mt19937_next()) == 0)
                    cmd[0] = i;
            }
            i++;
        } while (i < 8);
    }
    gWorld->figMode2C0.bits.spawned = 1;
    if (cmd[2] & 2)
        obj_attach_entry((struct Actor *)attachObj, (struct Actor *)(((u8 *)gWorld->slots[cmd[0]]) + 8), cmd[1]);
    else
        obj_attach((struct Actor *)attachObj, (struct Actor *)(((u8 *)gWorld->slots[cmd[0]]) + 8), cmd[1]);
    if (cmd[2] & 1)
    {
        u16 *flags = (u16 *)((u8 *)thread + 0xA0);
        target = *flags | 0x200;
        *flags = target;
    }
    if ((s32)cmd[3] > -0x10000)
        ((struct SlotObj *)slot)->unkA4 = cmd[3];
    if ((s32)cmd[4] > -0x10000)
        ((struct SlotObj *)slot)->unkA8 = cmd[4];
    if ((s32)cmd[5] > -0x10000)
        ((struct SlotObj *)slot)->unkAC = cmd[5];
    world = (struct WorldView *)gWorld;
    if (world->callback24 != (void (*)(void))state_update_hero_markers)
    {
        owner_state_set_flags(owner, 0x200);
        world->unk30 = 10;
        world->callback24 = (void (*)(void))state_countdown_then_clear;
    }
    return 0;
}

/*
   * Script command: spawns a fighter into a world slot. Waits (rewinds the thread to its start) while the
 * slot's object is still busy, or while a KO is pending with the fighters not moving. A target of 9 or
 * more picks a random living slot on one side (1 or 2). Then it attaches the object to the target slot,
 * sets the thread's flag if asked, copies the three optional values and starts the 10-frame countdown.
 */
u32 cmd_slot_spawn_b(struct Owner *owner, struct ScriptThread *thread, u32 *cmd)
{
    struct WorldView *world;
    u32 *args;
    u8 *slot;
    u8 *obj;
    s32 koState;
    s32 target;
    s32 sideFilter;
    s16 i;
    s16 count;
    u32 flag;

    args = cmd;
    slot = gWorld->active = (u8 *)gWorld->slots[*args++];
    if ((args[2] & 4) == 0 && *(u32 *)(slot + 0x54) != 0)
    {
        thread->start = (u8 *)thread->cmdStart;
        return 0;
    }
    if (args[6] != 0 && (gWorld->figMode2C0.byte & 0x10) == 0 && (koState = gWorld->figMode2C0.byte & 3) != 0
        && (gWorld->flagsC.byte & 0x80) == 0
        && ((((struct SlotObj *)((u8 *)gWorld->fig[0]))->motionFlags | ((struct SlotObj *)((u8 *)gWorld->fig[1]))->motionFlags) & 0x300) == 0)
    {
        if (koState != 3)
        {
            task_create_list_4c(state_setup_menu, 0);
            gWorld->figMode2C0.bits.mode = 3;
        }
        thread->start = (u8 *)thread->cmdStart;
        return 0;
    }
    target = args[0];
    obj = slot + 8;
    if (target > 8)
    {
        sideFilter = 2;
        if (target == 15)
            sideFilter = 1;
        i = 0;
        count = 0;
        do
        {
            u8 *other = (u8 *)gWorld->slots[i];

            if (other != NULL && ((struct SlotBits7E *)other)->side == sideFilter)
            {
                count++;
                if (rand_below(count, mt19937_next()) == 0)
                    args[0] = i;
            }
            i++;
        } while (i < 8);
    }
    gWorld->figMode2C0.bits.spawned = 1;
    if (args[2] & 2)
        obj_attach_entry((struct Actor *)obj, (struct Actor *)(((u8 *)gWorld->slots[args[0]]) + 8), args[1]);
    else
        obj_attach((struct Actor *)obj, (struct Actor *)(((u8 *)gWorld->slots[args[0]]) + 8), args[1]);
    if (args[2] & 1)
    {
        u16 *flags = (u16 *)((u8 *)thread + 0xA0);
        target = *flags | 0x200;
        *flags = target;
    }
    if ((s32)args[3] > -0x10000)
        ((struct SlotObj *)slot)->unkA4 = args[3];
    if ((s32)args[4] > -0x10000)
        ((struct SlotObj *)slot)->unkA8 = args[4];
    if ((s32)args[5] > -0x10000)
        ((struct SlotObj *)slot)->unkAC = args[5];
    world = (struct WorldView *)gWorld;
    if (world->callback24 != (void (*)(void))state_update_hero_markers)
    {
        flag = 0x200;
        *(u32 *)((u8 *)owner->unk2C + 0x1788) |= flag;
        world->unk30 = 10;
        world->callback24 = (void (*)(void))state_countdown_then_clear;
    }
    return 0;
}

/* Script command: cmd[0] picks what to do with the object in slot cmd[1]:
   0: place its part again at its home position and rerun its script, 1: stop it, 2: release it and
   take it off the task list, 3: release_object_data, 4: release_object, 5: stop it and every object
   linked in its ring (process_record_ring). 1 and 5 wait (run the command again next frame) while
   it is busy; returns 0 then, 1 when done. */
u32 cmd_slot_release(u32 unused0, struct ScriptThread *thread, u32 *cmd)
{
    u32 *args;
    u32 action;
    struct SlotObj *slot;
    struct SlotObj *home;
    u8 busy;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        home = (struct SlotObj *)gWorld->slots[args[0]];
        place_part_in_slot(args[0], home->partId, home->homeX / 0x100, home->homeY / 0x100,
                           home->homeZ / 0x100, home->placeFlag, 0);
        run_slot_script(args[0]);
        sprite_entry_update((struct SpriteEnt *)home->sprite);
        break;
    case 1:
        slot = (struct SlotObj *)gWorld->slots[args[0]];
        busy = slot->status & SLOT_STATUS_BUSY;
        if (busy != 0)
        {
            thread->start = (u8 *)thread->cmdStart;
            return 0;
        }
        obj_stop((struct Actor *)((u8 *)slot + 8));
        slot->motionFlags = busy;
        break;
    case 3:
        release_object_data((struct ActorPart *)gWorld->slots[args[0]]);
        break;
    case 2:
        slot = (struct SlotObj *)gWorld->slots[args[0]];
        release_object((struct SpriteEntry *)slot);
        task_list_remove((struct RingNode *)slot);
        break;
    case 4:
        release_object((struct SpriteEntry *)gWorld->slots[args[0]]);
        break;
    case 5:
        slot = (struct SlotObj *)gWorld->slots[args[0]];
        busy = slot->status & SLOT_STATUS_BUSY;
        if (busy != 0)
        {
            thread->start = (u8 *)thread->cmdStart;
            return 0;
        }
        process_record_ring((struct Actor *)((u8 *)slot + 8));
        slot->motionFlags = busy;
        break;
    }
    return 1;
}

/* Script command: changes the HP of the object in slot cmd[0]. cmd[1] 0: takes cmd[2] HP off;
   if that leaves none, stops it and sets its HP to 0 (waits, running the command again next frame,
   while it is busy). cmd[1] 1: gives cmd[2] HP back, up to its maximum. Then shows the amount on
   its sprite (kind 0: damage, 3: healing). Returns 0 while waiting, 1 when done. */
u32 cmd_slot_move_step(u32 unused0, struct ScriptThread *thread, u32 *cmd)
{
    struct SlotObj *slot;
    s32 op;
    s32 amount;
    s32 kind;
    s32 hp;
    s32 maxHp;

    slot = (struct SlotObj *)gWorld->slots[*cmd++];
    op = *cmd++;
    switch (op)
    {
    case 0:
        amount = *cmd;
        kind = 0;
        if ((s16)slot->hp <= amount)
        {
            if (slot->status & SLOT_STATUS_BUSY)
            {
                thread->start = (u8 *)thread->cmdStart;
                return 0;
            }
            obj_stop((struct Actor *)((u8 *)slot + 8));
            slot->hp = kind;
            slot->motionFlags = kind;
        }
        else
        {
            slot->hp = slot->hp - amount;
        }
        break;
    case 1:
        amount = *cmd;
        kind = 3;
        hp = (s16)slot->hp;
        if (hp + amount > (maxHp = (s16)slot->maxHp))
        {
            amount = maxHp - hp;
        }
        slot->hp = slot->hp + amount;
        break;
    }
    obj_draw_part((struct SpriteObj *)((u8 *)slot + 8), amount, kind, 0, 0, 0);
    return 1;
}

/* Script command: cmd[0] 0 or 2 sets, 1 or 3 clears flag 0x10 on the current object (gWorld->curObj).
 * The object's sprite object starts at +8, so +0x80 is that sprite object's flags byte (+0x78) and
 * +0x10 its pose (+8), whose flags byte is at +0x12; +0x38 is the sprite object's child (+0x30), which
 * gets the same flag on its own flags byte and pose. Returns 1 (done). */
u32 cmd_slot_set_bits(u32 unused0, u32 unused1, u32 *cmd)
{
    u8 *cur;
    u8 *child;
    s32 mode;

    cur = gWorld->active;
    child = *(u8 **)(cur + 0x38);
    mode = *cmd;
    switch (mode)
    {
    case 0:
    case 2:
    {
        u8 *pose;

        cur[0x80] |= 0x10;
        pose = *(u8 **)(cur + 0x10);
        if (pose != 0)
        {
            pose[0x12] |= 0x10;
        }
        if (child != 0)
        {
            child[0x78] |= 0x10;
            pose = *(u8 **)(child + 8);
            if (pose != 0)
            {
                pose[0x12] |= 0x10;
            }
        }
    }
        break;
    case 1:
    case 3:
    {
        s8 *pose;

        ((s8 *)cur)[0x80] &= ~0x10;
        pose = *(s8 **)(cur + 0x10);
        if (pose != 0)
        {
            pose[0x12] &= ~0x10;
        }
        if (child != 0)
        {
            ((s8 *)child)[0x78] &= ~0x10;
            pose = *(s8 **)(child + 8);
            if (pose != 0)
            {
                pose[0x12] &= ~0x10;
            }
        }
    }
        break;
    }
    return 1;
}

/* Script command: sets flag bits in a slot's bytes 0x7F-0x80. cmd[0] is the slot index (0x3F means
 * "the low nibble of dst's byte 0xFD"), cmd[1] packs the value in bit 0 and the mode in bit 1.
 * Mode 0 writes bit 7 of 0x7F and bits 0-1 of 0x80; mode 1 writes bits 2-3 of 0x80. Always returns 1. */
u32 cmd_slot_set_bit_pair(u32 unused0, u8 *dst, u32 *cmd)
{
    u8 *slot;
    s32 arg;
    s32 mode;

    if (cmd[0] == 0x3F)
    {
        cmd[0] = ((struct SlotByteFD *)dst)->lo;
    }
    slot = (u8 *)gWorld->slots[*cmd++];
    arg = *cmd;
    mode = arg >> 1;
    switch (mode)
    {
    case 0:
    {
        u8 *flags7F;
        u8 *flags80;
        s32 bit;
        s32 hi;
        s32 lo;
        s32 flags;

        bit = arg & 1;
        flags7F = slot + 0x7F;
        hi = bit << 7;
        *flags7F = (*flags7F & 0x7F) | hi;
        flags80 = slot + 0x80;
        flags = *flags80;
        flags = (flags & -2) | bit;
        lo = bit << 1;
        flags = (flags & -3) | lo;
        *flags80 = flags;
    }
        break;
    case 1:
    {
        s32 flags;
        s32 old;
        s32 both;
        s32 hi;

        both = arg & mode;
        slot += 0x80;
        hi = both << 2;
        old = *slot;
        {
            s32 mask = -5;

            mask &= old;
            flags = mask | hi;
        }
        both <<= 3;
        flags = (flags & -9) | both;
        *slot = flags;
    }
        break;
    }
    return 1;
}

/* Script command on the world's slots, by cmd[0]:
   0: (re)loads graphics block args[0] (0-2): entry partGfxIndex<n> of part args[1]'s sprite bank,
      releasing the block loaded there before;
   1: nothing (when args[0] >= 0);
   2: places part args[0] in slot args[1] at the slot's home position (place flag 1, last
      argument args[2] == 0) and runs the slot's script. Always returns 1. */
u32 cmd_world_slot(u32 unused0, u32 unused1, u32 *cmd)
{
    s32 value;
    u32 *args;
    s32 action;
    u32 old;
    u32 block;
    struct SlotObj *home;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        if (args[0] == 0)
            value = ((struct WorldBits2EC *)gWorld)->partGfxIndex0;
        else if (args[0] == 1)
            value = ((struct WorldBits2EC *)gWorld)->partGfxIndex1;
        else
            value = ((struct WorldBits2EC *)gWorld)->partGfxIndex2;
        old = gWorld->partGfx[args[0]];
        if (old != 0)
        {
            release_block((void *)old);
        }
        block = (u32)lookup_or_alloc_13b4(*(u16 *)gPartTemplates[args[1]].tiles, value, -1, 1);
        gWorld->partGfx[args[0]] = block;
        break;
    case 1:
        if ((s32)args[0] >= 0)
        {
            noop_callback_0808261C();
        }
        break;
    case 2:
        home = (struct SlotObj *)gWorld->slots[args[1]];
        /* value: the place flag */
        place_part_in_slot(args[1], args[0], home->homeX / 0x100, home->homeY / 0x100,
                           home->homeZ / 0x100, 1, value = (args[2] == 0));
        run_slot_script(args[1]);
        break;
    }
    return 1;
}

/*
 * Runs one command from a script's command list, cmd[0] being the opcode and the rest its arguments:
 * 0 makes sure and allocates the code entry named by its argument; 1 loads the table entries (plain and
 * typed); 2 swaps the parts of two world slots (part data, part id, sprite and their timers and positions),
 * re-syncing each side's sprite action if one of them was active; 3 gives a slot the sprite of a part
 * template. Always returns 1.
 */
u32 cmd_slot_table(u32 unused0, u32 unused1, u32 *cmd)
{
    u32 *args;
    s32 action;
    struct SlotObj *a;
    struct SlotObj *b;
    struct SlotObj *obj;
    u8 *spriteA;
    u8 *spriteB;
    u32 activeA;
    u32 activeB;
    s32 tmp;
    s32 pos;

    args = cmd;
    action = *args++;
    switch (action)
    {
    case 0:
        ensure_code_entry(args[0]);
        alloc_code_entry(args[0]);
        break;
    case 1:
        load_table_entries(args[0]);
        load_table_entries_typed(args[0]);
        break;
    case 2:
        a = (struct SlotObj *)gWorld->slots[args[0]];
        b = (struct SlotObj *)gWorld->slots[args[1]];
        tmp = (s32)a->partData;
        a->partData = b->partData;
        b->partData = (u8 *)tmp;
        tmp = a->partId;
        a->partId = b->partId;
        b->partId = tmp;
        tmp = a->unkCB;
        a->unkCB = b->unkCB;
        b->unkCB = tmp;
        tmp = a->unkCC;
        a->unkCC = b->unkCC;
        b->unkCC = tmp;
        tmp = a->unkCD;
        a->unkCD = b->unkCD;
        b->unkCD = tmp;
        tmp = a->unkF0;
        a->unkF0 = b->unkF0;
        b->unkF0 = tmp;
        spriteA = a->sprite;
        spriteB = b->sprite;
        a->sprite = spriteB;
        b->sprite = spriteA;
        activeA = ((u32)spriteA[0x12] << 26) >> 31;
        activeB = ((u32)spriteB[0x12] << 26) >> 31;
        if (activeA)
        {
            if (!activeB)
                sprite_set_action((struct SpriteObj *)((u8 *)b + 8), -1, -1, 0);
        }
        else if (activeB)
        {
            obj_detach_active(spriteA);
        }
        if (activeB)
        {
            if (!activeA)
                sprite_set_action((struct SpriteObj *)((u8 *)a + 8), -1, -1, 0);
        }
        else if (activeA)
        {
            obj_detach_active(spriteB);
        }
        pos = a->unk18;
        a->unk18 = b->unk18;
        b->unk18 = pos;
        pos = a->unk1C;
        a->unk1C = b->unk1C;
        b->unk1C = pos;
        pos = a->unk20;
        a->unk20 = b->unk20;
        b->unk20 = pos;
        break;
    case 3:
        obj = (struct SlotObj *)gWorld->slots[args[0]];
        obj->partData = (u8 *)gPartTemplates[args[1]].tiles;
        obj->unkCB = obj->partData[4];
        obj->unkCC = obj->partData[5];
        obj->unkCD = obj->partData[6];
        break;
    }
    return 1;
}

/* Script command: makes slot cmd[0] take over another slot's motion. The source is the slot in the
   low nibble of the object's byte 0xFD while the owner's slot code is 0-6, else slot code - 7. Copies
   the source's fields 0xBC-0xC2, sets the point to the source's moved by the distance between the two
   sprites (unk38-unk40, in whole pixels), then clears unkBC. Always returns 1. */
u32 slot_follow_source(struct Owner *owner, u8 *obj, u32 *cmd)
{
    u8 srcIdx;
    struct SlotObj *dst;
    struct SlotObj *src;
    struct SlotSprite *dstSprite;
    struct SlotSprite *srcSprite;
    s32 dist;
    u16 v;
    u16 t;
    u16 *field;

    if (owner->unk2C->slotCode <= 6)
    {
        srcIdx = ((struct SlotByteFD *)obj)->lo;
    }
    else
    {
        srcIdx = owner->unk2C->slotCode - 7;
    }
    dst = (struct SlotObj *)gWorld->slots[*cmd];
    dstSprite = (struct SlotSprite *)((u8 *)dst + 8);
    src = (struct SlotObj *)gWorld->slots[srcIdx];
    srcSprite = (struct SlotSprite *)((u8 *)src + 8);
    dst->unkBC = src->unkBC;
    v = src->unkC0;
    dst->unkC0 = v;
    t = src->unkC2;
    dst->unkC2 = t;
    field = &src->pointX;
    dist = dstSprite->unk38 - srcSprite->unk38;
    if (dist < 0)
    {
        dist += 0xFF;
    }
    v = (dist >> 8) + *field;
    dst->pointX = v;
    field = &src->pointY;
    dist = dstSprite->unk3C - srcSprite->unk3C;
    if (dist < 0)
    {
        dist += 0xFF;
    }
    v = (dist >> 8) + *field;
    field = &dst->pointY;
    *field = v;
    field = &src->pointZ;
    dist = dstSprite->unk40 - srcSprite->unk40;
    if (dist < 0)
    {
        dist += 0xFF;
    }
    v = (dist >> 8) + *field;
    dst->pointZ = v;
    dst->unkBC = 0;
    return 1;
}

/* Script command: starts the world shake from its four args (vertical flag, length, amplitude, swings).
 * A negative length is made positive; the frames per swing are length / amplitude. */
u32 cmd_set_ctx_fields(struct Owner *owner, u8 *unused, s32 *args)
{
    owner->unk2C->shakeCtrl.vertical = *args++;
    if (*args < 0)
    {
        *args = -*args;
    }
    owner->unk2C->shake.timer = owner->unk2C->shake.period = args[0] / args[1];
    args++;
    owner->unk2C->shake.amplitude = *args++;
    owner->unk2C->shakeCtrl.swings = *args;
    owner->unk2C->shakeCtrl.stop = 2;
    return 1;
}

/* Script command: scroll the camera cmd[1] pixels in direction cmd[0] (0-7, the odd ones
 * diagonal, where each axis gets distance * sqrt(2) / 2). cmd[2] is the speed: whole pixels per
 * frame, or sixteenths of a pixel with bit 0x40 set. */
u32 cmd_world_scroll(u32 unused0, u8 *obj, u32 *cmd)
{
    s32 sqrt512;
    s32 scaled;
    s32 diagonal;

    sqrt512 = ((s32 (*)(s32))gMathRoutines)(0x200);
    scaled = sqrt512 * cmd[1];
    if (scaled < 0)
    {
        scaled += 0x1F;
    }
    diagonal = scaled >> 5;
    gWorld->scrollDY = 0;
    gWorld->scrollDX = 0;
    switch (cmd[0])
    {
    case 0:
        gWorld->scrollDY = -cmd[1];
        break;
    case 1:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    case 2:
        gWorld->scrollDX = cmd[1];
        break;
    case 3:
        gWorld->scrollDX = diagonal;
        gWorld->scrollDY = diagonal;
        break;
    case 4:
        gWorld->scrollDY = cmd[1];
        break;
    case 5:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = diagonal;
        break;
    case 6:
        gWorld->scrollDX = -cmd[1];
        break;
    case 7:
        gWorld->scrollDX = -diagonal;
        gWorld->scrollDY = -diagonal;
        break;
    }
    gWorld->scrollStartX = obj_last_x(gWorld->focus24C);
    gWorld->scrollStartY = obj_last_y(gWorld->focus24C);
    gWorld->scrollSpeed = (cmd[2] & 0x40) ? (cmd[2] & 0xF) : (cmd[2] << 4);
    gWorld->scrollProgress = 0;
    {
        register u16 *flags asm("r0") = (u16 *)(obj + 0xA0);
        *flags |= cmd[3] ? (SCRIPT_OBJ_SCROLLING | 0x400) : SCRIPT_OBJ_SCROLLING;
    }
    return 0;
}

/* Script command: scrolls the camera from the focus object's position by (cmd[0], -cmd[1]) pixels.
 * cmd[2] is the speed, in whole pixels per frame, or with bit 0x40 set, its low 4 bits in sixteenths of
 * a pixel. Starts world_scroll_step on the script object (SCRIPT_OBJ_SCROLLING), with flag 0x400 too
 * when cmd[3] is nonzero. */
u32 cmd_set_scroll(u32 unused0, u8 *obj, u32 *cmd)
{
    struct WorldView *world;
    u32 *arg;

    gWorld->scrollStartX = obj_last_x(gWorld->focus24C);
    gWorld->scrollStartY = obj_last_y(gWorld->focus24C);
    world = (struct WorldView *)gWorld;
    arg = cmd;
    world->scrollDX = *arg++;
    world->scrollDY = *arg++;
    world->scrollSpeed = (*arg & 0x40) ? (*arg & 0xF) : (*arg << 4);
    gWorld->scrollProgress = 0;
    {
        register u16 *flags asm("r0") = (u16 *)(obj + 0xA0);
        *flags |= arg[1] ? (SCRIPT_OBJ_SCROLLING | 0x400) : SCRIPT_OBJ_SCROLLING;
    }
    return 0;
}

/* Script command: cmd[0] bit 0 clear only sets gWorld bit 0x2BF.5. With it set, when bit 2 is set or
   gWorld->unk4 is nonzero, saves both palette shadows (0x400 bytes) at gWorkBuf + 0x3AF0, sets bit
   0x2BF.3 and fades the whole screen out over 16 frames, to white with bit 1 or else to black;
   otherwise opens the menu (menu_open_setup). */
u32 cmd_flags_show(u32 unused0, u32 unused1, u32 *cmd)
{
    u32 flags;
    s32 colour;
    u8 *fader;

    flags = *cmd;
    if ((flags & 1) != 0)
    {
        if ((flags & 4) != 0 || gWorld->unk4 != 0)
        {
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gUnk_02000080, gWorkBuf + 0x3AF0, 0x400);
            gWorld->flags2BF.bits.bit3 = 1;
            fader = (u8 *)gWorld->menu248;
            if ((*cmd & 2) != 0)
            {
                colour = 0x7FFF;
            }
            else
            {
                colour = 0;
            }
            sub_08115F54((struct MenuTable *)fader, 4 /* PALETTE_FADE_OUT */, colour, 0x10, 0xFFFF, 0xFFFF, 0, 0);
        }
        else
        {
            menu_open_setup();
        }
    }
    else
    {
        gWorld->flags2BF.bits.bit5 = 1;
    }
    return 1;
}

/* Script command: cmd[0] picks what to do. 0 sets gWorld bytes 0x350/0x351 to 0x80. 1 ends the
 * current turn's display: releases the status display and the marker, respawns the linked and
 * timer children, resets the active object's sprite, sends each battle figure that still has hp
 * back to its home spot (obj_track_target) and hands gWorld back to state_update_hero_markers.
 * 2 clears gWorld->unk2B4 and bit 3 of the byte at 0x2C1. Always returns 1 (done). */
u32 list_slot_ops_cmd_world_mode(u32 unused0, u32 unused1, s32 *cmd)
{
    u8 *fig;

    switch (*cmd)
    {
    case 0:
        gWorld->slot350[0] = gWorld->slot350[1] = 0x80;
        break;
    case 1:
        state_status_release((struct Owner *)((u8 *)gWorld->statusObj));
        release_marker_object();
        spawn_linked_children();
        spawn_timer_child();
        sprite_set_action((struct SpriteObj *)(gWorld->active + 8), 0, 0, 0);
        gWorld->mode346 = 0xFF;
        fig = (u8 *)gWorld->fig[0];
        if (fig != 0 && *(s16 *)(fig + 0xF6) != 0)
        {
            obj_track_target((struct Actor *)(fig + 8));
        }
        fig = (u8 *)gWorld->fig[1];
        if (fig != 0 && *(s16 *)(fig + 0xF6) != 0)
        {
            obj_track_target((struct Actor *)(fig + 8));
        }
        gWorld->callback24 = (void (*)(void))state_update_hero_markers;
        break;
    case 2:
        gWorld->unk2B4 = 0;
        *((s8 *)gWorld + 0x2C1) &= -9;
        break;
    }
    return 1;
}

struct TextHolder;
void draw_text_prim(struct TextHolder *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height, s32 a6, s32 flags, s32 sound, u8 **langTable);
extern u8 gTextWidthTable[];
/* Draws one list entry, data[0..5]: data[0] the text, data[1] the slot it sits by, data[2] its width
   index and column count, data[3] its attribute bits, data[4] and data[5] the language text. The box
   goes beside its slot, or above/below it when there is no room, and is kept on screen. */
u32 draw_list_item(u8 *owner, u32 unused1, u32 unused2, u32 *data)
{
    s32 span;
    s32 left;
    s32 top;
    s16 slotOfs;
    u16 boxX;
    u8 tileW;
    u32 flags;
    u32 align;
    s32 info;
    u16 cols;
    u8 colsByte;
    s32 side;
    s16 nudge;
    s32 lim;
    s32 alt;
    s32 boxW;
    s32 drawX;

    slot_pos_offset(owner, *(s16 *)&data[1], &left, &top, 0);
    slotOfs = (s8)slot_entity(data[1])[0xC5];
    boxX = left;
    tileW = gTextWidthTable[(u8)data[2] << 1];
    flags = (u16)((data[3] & 0x1F) | ((data[3] << 1) & 0x3C0) | ((data[3] << 2) & 0x800));
    align = flags & 3;
    info = data[2];
    if (align == 2)
    {
        if (tileW <= 3)
            tileW = 4;
        else
            tileW = (tileW + 1) & ~1;
    }
    if ((flags & 0x300) == 0)
    {
        side = 2;
        if (top - slotOfs - ((s16)(tileW + 3) << 3) < 0)
            side = 1;
        flags |= (side << 8) & 0x300;
    }
    else if (flags & 0x40)
    {
        s32 tmp;

        nudge = (flags & 0x80) ? -0x18 : 0x18;
        tmp = (s16)boxX;
        tmp += nudge;
        boxX = tmp;
    }
    if ((flags & 0x300) == 0x200)
        top = top - ((((tileW + 2) << 3) + slotOfs) + 0xD);
    else
        top -= 2;
    if (top < 0)
    {
        top = 0;
        if (flags & 0x100)
        {
            top = 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    else if (top + (tileW << 3) + 0x14 > 0x9F)
    {
        top = 0x90 - (tileW << 3);
        if (flags & 0x200)
        {
            top -= 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    cols = (info >> 8) & 0xFF;
    if (cols == 0)
        cols = (lang_table_pair((u32)(*(u8 **)(owner + 0x30)), (u8 **)data[5]) >> 16) & 0xFF;
    if ((flags & 3) == 2)
    {
        cols = ((cols + 2) / 3) * 3;
        if (cols & 1)
            left += 4;
    }
    colsByte = cols;
    if (colsByte == 0)
    {
        cols = 2;
        colsByte = 2;
    }
    if (left < 0)
    {
        boxX = 0x20;
        flags &= 0xFF7F;
        flags |= 0x40;
    }
    else if (left > 0xEF)
    {
        boxX = 0xD0;
        flags |= 0xC0;
    }
    left = left - ((cols << 2) + 0x10);
    if (left + 0x18 > (s16)boxX)
        left = (s16)boxX - 0x18;
    else if (left + (cols << 3) + 8 < (s16)boxX)
        left = (s16)boxX - ((cols << 3) + 8);
    lim = (s16)boxX;
    if (lim <= 0x17)
    {
        if ((u16)(flags & 0xC0) == 0xC0)
            boxX = lim + 0x30;
        else
            boxX = 0x18;
        left = 0;
        flags &= 0xFF7F;
        flags |= 0x40;
        if (left < (s16)boxX - (cols << 1) - 0x18)
            left = (s16)boxX - (cols << 1) - 0x18;
    }
    else if (lim > 0xD7)
    {
        if ((u16)(flags & 0xC0) == 0x40)
            boxX = lim - 0x30;
        else
            boxX = 0xD8;
        left = 0xD0 - (cols << 3);
        flags |= 0xC0;
        if (left > (s16)boxX - 0x18)
            left = (s16)boxX - 0x18;
    }
    if (left < 0)
    {
        if ((flags & 3) == 2)
            left = (s16)((s16)boxX % 8);
        else
            left = 0;
    }
    else
    {
        span = cols << 3;
        if (left + span + 0x20 > 0xF0)
        {
            span = 0xD0 - span;
            if ((flags & 3) == 2)
                alt = span + ((s16)((s16)boxX % 8) - 8);
            else
                alt = span;
            left = alt;
        }
    }
    drawX = left;
    boxW = (s16)boxX - drawX;
    flags = (u16)(flags - 0x100);
    draw_text_prim((struct TextHolder *)(*(u8 **)(owner + 0x30)), (u8)data[0], (s16)drawX, (s16)top, colsByte, tileW, (u16)boxW, flags,
                   (u8)data[4], (u8 **)data[5]);
    return 1;
}

/* Script command: shows an overlay sprite. args[0] is an entity index, args[1] the sprite kind,
 * args[2] nonzero to place it relative to that entity (its pixel position, raised by its 0xC5
 * byte), args[3]/args[4] the x/y position and args[5] the duration (0xFF: the kind's default
 * from gClaimKindTable). Claims a free entry of the owner's sprite table (owner + 0x28) and
 * places its sprite. Always returns 1 (done). */
u32 cmd_spawn_item(u8 *owner, u32 unused, s32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u8 slot;

    offsetY = 0;
    offsetX = 0;
    if (args[2] != 0)
    {
        slot_pos_offset(owner, *(s16 *)args, &offsetX, &offsetY, 0);
        offsetY -= (s8)slot_entity(args[0])[0xC5];
    }
    if (args[5] == 0xFF)
    {
        args[5] = gClaimKindTable[args[1]];
    }
    slot = cmd_spawn_obj(*(u8 **)(owner + 0x28), (u8)args[0], (u8)args[1], (u8)args[2],
                         *(s16 *)((u8 *)args + 0xC), *(s16 *)((u8 *)args + 0x10), (u8)args[5]);
    if (slot != 0x3F)
    {
        struct SlotEntry *entry = (struct SlotEntry *)(**(u8 ***)(owner + 0x28) + (slot << 4));

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        slot_entry_place_sprite(*(u8 ***)(owner + 0x28), slot);
    }
    return 1;
}

/* A slot index below WORLD_SLOT_COUNT is an object of gWorld->slots; the others are objects of
   gWorkBuf, WORK_SLOT_OBJ_SIZE bytes each, indexed from gWorkBuf + WORK_SLOT_OBJS. */
#define WORLD_SLOT_COUNT 8
#define WORK_SLOT_OBJS 0x300
#define WORK_SLOT_OBJ_SIZE 0xD0

// SlotObj.state76 bit 0: the slot's flip flag, saved by refresh_slot_view
struct SlotState76
{
    u8 filler0[0x76];
    u8 savedFlip : 1;
    u8 rest : 7;
};

// Slot.flag110 bit 6: the slot faces the other way (mirrored)
struct SlotFlag110
{
    u8 filler0[0x110];
    u8 lo6 : 6;
    u8 flip : 1;
    u8 bit7 : 1;
};
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);

/* Saves slot idx's current animation set and action (and, for a gWorld slot, its flip flag) in its
   object, so that slot_apply_anim can put them back later. Slots 0-7 are gWorld->slots' objects,
   higher ones objects of gWorkBuf. */
void refresh_slot_view(void *unused0, s16 idx)
{
    s32 index = idx;
    struct Actor *obj;
    struct SlotSprite *sprite;
    if (index <= WORLD_SLOT_COUNT - 1)
    {
        struct World *world = gWorld;
        u32 offset = index * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = WORK_SLOT_OBJ_SIZE * index;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + WORK_SLOT_OBJS);
    }
    sprite = (struct SlotSprite *)obj->sprite;
    if (sprite != NULL)
    {
        obj->unk70 = ((sprite->animBank << 12) + 0x1000) | sprite->animId;
        obj->unk72 = ((struct SlotSprite *)obj->sprite)->action;
        if (idx <= WORLD_SLOT_COUNT - 1)
            ((struct SlotState76 *)obj)->savedFlip = ((struct SlotFlag110 *)gWorld->slots[idx])->flip;
    }
}
/* Puts back what refresh_slot_view saved for slot idx (0-7: a slot's object in gWorld->slots,
   otherwise object idx of gWorkBuf): its flip flag on the slot and its sprite, and its animation
       set (savedAnimSet) and action (savedAction), which are then cleared. */
void slot_apply_anim(void *unused0, s16 idx)
{
    s32 index = idx;
    struct Actor *obj;
    if (index <= 7)
    {
        struct World *world = gWorld;
        u32 offset = index * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **work = &gWorkBuf;
        offset = 0xD0 * index;
        offset += (u32)*work;
        obj = (struct Actor *)(offset + 0x300);
    }
    if (idx <= 7)
        ((struct SlotFlag110 *)gWorld->slots[idx])->flip = ((struct SlotState76 *)obj)->savedFlip;
    if (obj->sprite != NULL)
    {
        ((struct SlotSprite *)obj->sprite)->flip = ((struct SlotState76 *)obj)->savedFlip;
        sprite_set_action((struct SpriteObj *)obj, obj->unk72, obj->unk70, 0);
        obj->unk72 = 0;
        obj->unk70 = 0;
    }
}

/* Reloads the animation record of a slot's sprite (slot 0-7 in the world's slot table, 8 and up in the object pool)
   and keeps the sprite's flip, callback and flag state across the reload. */
void slot_reload_record(unused0, idx, record)
    void *unused0;
    s16 idx;
    u16 record;
{
    s32 slot = idx;
    struct Actor *obj;
    struct SlotSprite *sprite;
    if (slot <= 7)
    {
        struct World *world = gWorld;
        u32 offset = slot * sizeof(struct ActorPart *);
        u32 slots = (u32)world->slots;
        slots += offset;
        obj = (struct Actor *)(*(u8 **)slots + 8);
    }
    else
    {
        u32 offset;
        u8 **pool = &gWorkBuf;
        offset = 0xD0 * slot;
        offset += (u32)*pool;
        obj = (struct Actor *)(offset + 0x300);
    }
    sprite = (struct SlotSprite *)obj->sprite;
    if (sprite != NULL)
    {
        u8 flip = sprite->flip;
        u16 savedE = sprite->unkE;
        u32 saved5C = sprite->unk5C;
        u32 saved60 = sprite->unk60;
        u8 bit29 = sprite->bit1_29;
        obj_load_record((struct RecObj *)sprite, sprite->action, (s16)record, (void (*)(void *, s32))0, 0);
        sprite->flip = flip;
        sprite->unkE = savedE;
        sprite->unk5C = saved5C;
        sprite->unk60 = saved60;
        sprite->bit1_29 = bit29;
    }
}
