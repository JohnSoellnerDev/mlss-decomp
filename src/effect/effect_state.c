/* Effect-script state: starting and stepping effects, screen shake, motion slots and list-text
 * placement. */

#include "global.h"
#include "struct/flags8.h"
#include "struct/area_entry.h"
#include "struct/layer3_info.h"
#include "struct/script.h"
#include "struct/task.h"
#include "struct/bit1_bits.h"
#include "struct/flag_bits5.h"
#include "struct/sys.h"
#include "text/text_window.h"
#include "scene/scene_modes.h"
#include "structs.h"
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
#include "stack_arg.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "field/obj_tweens.h"
#include "text/text_box.h"
#include "struct/room.h"
#include "struct/task_node.h"
#include "struct/slot_entry.h"
#include "struct/text_obj.h"
#include "struct/field_obj.h"
#include "struct/field_obj.h"

/* Room.flags208 bit 2: which of the two heroes (room entries 0 and 1) leads. */
#define ROOM_LEAD_HERO(room) (((u32)(room)->flags208 << 29) >> 31)

/* Places a text box for a list script command above (or beside) the speaking entity: picks the side
 * the tail points to, keeps the box inside the screen, then draws it in the text holder gEffectTextHolder. */
u32 place_list_text(struct ScriptTask *owner, void *unused, u32 *args)
{
    struct FieldObj *speaker;
    s32 tmp;
    s32 boxX;
    s32 boxY;
    s32 leadX;
    s32 leadY;
    u16 tailX;
    u8 boxH;
    u32 flags;
    u16 tiles;
    u8 width;
    s32 side;
    s16 shift;
    s32 tailPos;
    s32 wrapX;
    s32 span;
    s32 left;

    speaker = SCRIPT_ROOM(owner)->entries[args[1]];
    entity_camera_offset(SCRIPT_ROOM(owner), args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextWidthTable[(u8)args[2]];
    flags = (u16)((args[3] & 0x1F) | ((args[3] << 1) & 0x3C0) | ((args[3] << 2) & 0x800));
    if ((flags & 3) == 2)
    {
        if (boxH <= 3)
            boxH = 4;
        else
            boxH = (boxH + 1) & ~1;
    }
    if ((flags & 0x300) == 0)
    {
        struct Room *room = SCRIPT_ROOM(owner);
        u32 leadIdx = ROOM_LEAD_HERO(room);
        struct FieldObj *partner = *(room->entries + leadIdx);

        entity_camera_offset(room, leadIdx, &leadX, &leadY);
        if ((speaker->spriteHeight >> 1) + 0x50 < boxY)
        {
            side = 2;
            if (boxY - speaker->spriteHeight + partner->spriteHeight > leadY)
            {
                side = 0x82;
                if (0xA0 - boxY > (boxH + 3) << 3)
                    side = 1;
            }
        }
        else
        {
            side = 1;
            if (boxY < leadY)
            {
                side = 0x81;
                if (boxY - speaker->spriteHeight > (boxH + 3) << 3)
                    side = 2;
            }
        }
        if (side & 0x80)
        {
            s32 dx = leadX - boxX;

            if (dx >= 0)
            {
                if (dx <= 0xF)
                {
                    s32 v;

                    flags |= 0xC0;
                    v = (s16)tailX;
                    v -= 0x18;
                    tailX = v;
                }
            }
            else if (dx > -0x10)
            {
                s32 v;

                flags = (u16)(flags | 0x40);
                v = (s16)tailX;
                v += 0x18;
                tailX = v;
            }
        }
        flags |= (u16)((side << 8) & 0x300);
    }
    else if (flags & 0x40)
    {
        s32 v;

        shift = (flags & 0x80) ? -0x18 : 0x18;
        v = (s16)tailX;
        v += shift;
        tailX = v;
    }
    if ((flags & 0x300) == 0x200)
        boxY = boxY - ((((boxH + 2) << 3) + speaker->spriteHeight) + 0xD);
    else
        boxY -= 2;
    if (boxY < 0)
    {
        boxY = 0;
        if (flags & 0x100)
        {
            boxY = 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    else if (boxY + (boxH << 3) + 0x14 > 0x9F)
    {
        boxY = 0x90 - (boxH << 3);
        if (flags & 0x200)
        {
            boxY -= 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    tiles = ((s32)args[2] >> 8) & 0xFF;
    if (tiles == 0)
        tiles = (lang_table_pair(gEffectTextHolder, (u8 **)args[5]) >> 16) & 0xFF;
    if ((flags & 3) == 2)
    {
        tiles = ((tiles + 2) / 3) * 3;
        if (tiles & 1)
            boxX += 4;
    }
    width = tiles;
    if (width == 0)
    {
        tiles = 2;
        width = 2;
    }
    if (boxX < 0)
    {
        tailX = 0x20;
        flags &= 0xFF7F;
        flags |= 0x40;
    }
    else if (boxX > 0xEF)
    {
        tailX = 0xD0;
        flags |= 0xC0;
    }
    boxX = boxX - ((tiles << 2) + 0x10);
    if (boxX + 0x18 > (s16)tailX)
        boxX = (s16)tailX - 0x18;
    else if (boxX + (tiles << 3) + 8 < (s16)tailX)
        boxX = (s16)tailX - ((tiles << 3) + 8);
    tailPos = (s16)tailX;
    if (tailPos <= 0x17)
    {
        if ((u16)(flags & 0xC0) == 0xC0)
            tailX = tailPos + 0x30;
        else
            tailX = 0x18;
        boxX = 0;
        flags &= 0xFF7F;
        flags |= 0x40;
        if (boxX < (s16)tailX - (tiles << 1) - 0x18)
            boxX = (s16)tailX - (tiles << 1) - 0x18;
    }
    else if (tailPos > 0xD7)
    {
        if ((u16)(flags & 0xC0) == 0x40)
            tailX = tailPos - 0x30;
        else
            tailX = 0xC8;
        boxX = 0xD0 - (tiles << 3);
        flags |= 0xC0;
        if (boxX > (s16)tailX - 0x18)
            boxX = (s16)tailX - 0x18;
    }
    if (boxX < 0)
    {
        if ((flags & 3) == 2)
            boxX = ((s16)tailX % 8);
        else
            boxX = 0;
    }
    else
    {
        tmp = tiles << 3;
        if (boxX + tmp + 0x20 > 0xF0)
        {
            tmp = 0xD0 - tmp;
            if ((flags & 3) == 2)
                wrapX = tmp + (((s16)tailX % 8) - 8);
            else
                wrapX = tmp;
            boxX = wrapX;
        }
    }
    left = boxX;
    span = (s16)tailX - left;
    flags = (u16)(flags - 0x100);
    draw_text_prim(gEffectTextHolder, (u8)args[0], (s16)left, (s16)boxY, width, boxH, (u16)span, flags,
                   (u8)args[4], (u8 **)args[5]);
    return 1;
}

extern const u8 gEffectPoolTag[];
extern const struct TaskDesc gTaskTemplate;

struct EffectPoolBits
{
    u8 lo : 2;
    u8 mode : 4;
    u8 hi : 2;
};

typedef u32 (*KindHandler)(struct Room *room, struct ScriptWatch *watch);
extern const KindHandler gKindHandlerTable[];

extern const u8 gBgLayerTag[];
extern const u8 gBgBufferTag[];

/* Script command: shows a sprite over the text box or a field object (gEffectSlotTable). args[0] is the entry
 * index of an object, args[1] the sprite's record, args[2] nonzero to follow that object (above its head),
 * args[3], args[4] the position and args[5] the lifetime (0xFF: the record's default from gClaimKindTable).
 * Always returns 1 (done). */
u32 claim_effect_slot(struct ScriptTask *owner, void *unused, u32 *args)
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
    slot = claim_table_slot(gEffectSlotTable, (u8)args[0], (u8)args[1], (u8)args[2], (s16)args[3],
                            (s16)args[4], (u8)args[5]);
    /* 0x3F: no free slot */
    if (slot != 0x3F)
    {
        struct SlotTable *table = gEffectSlotTable;
        struct SlotEntry *entry = &table->entries[slot];

        entry->offsetX = offsetX;
        entry->offsetY = offsetY;
        update_slot_bounds(table, slot);
    }
    return 1;
}

/* Script command for the bros' formation: waits while one of them is on his way (phase12A 3-5), then: 0-3
 * set_sub_pair_mode with bits 0 and 1 of the command, 4 / 7 follow_anchor (0 / 1), 5 lets them stand apart, 6
 * and 5 set flags208 bit 3 to command - 5. Returns 1 once done. */
u32 apply_anchor_command(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 cmd;

    if ((u8)(room->phase12A - 3) <= 2)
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
        set_sub_pair_mode(SCRIPT_ROOM(owner), cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case 4:
        follow_anchor(SCRIPT_ROOM(owner), 0);
        break;
    case 5:
        ((struct Flags8 *)&SCRIPT_ROOM(owner)->flags208)->bit4 = 0;
        /* fall through */
    case 6:
    {
        struct Room *target = SCRIPT_ROOM(owner);
        u32 bit = cmds[0] - 5;
        ((struct Flags8 *)&target->flags208)->bit3 = bit & 1;
        break;
    }
    case 7:
        follow_anchor(SCRIPT_ROOM(owner), 1);
        break;
    }
    return 1;
}

/* Script command "branch if": tests condition `cmds[0]` on the owner's bros pair and, if it holds,
 * sets *next to the target in cmds[1]. 0-4: pair_slot_kind is nonzero / above 1 / 2 / 4 / 3;
 * 5: either bro's state byte (+0x368) is 9; 6: pair flag 0xF8 bit 1 (cleared afterwards);
 * 7: pair flag 0x2B8 bit 6; 8/9: test_sub_a_kind_1c_15 / is_pair_mid_jump; 10/11: pair flag 0xF8 bit 2 set /
 * clear. Unknown conditions do nothing. Always returns 1 (go on with the script). */
u32 check_object_condition(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds)
{
    u32 cond = *cmds++;

    if (cond > 0xB)
    {
        return 1;
    }
    switch (cond)
    {
    case 0:
        if (pair_slot_kind(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 1:
        if (pair_slot_kind(SCRIPT_ROOM(owner)) > 1)
        {
            thread->pc = *cmds;
        }
        break;
    case 2:
        if (pair_slot_kind(SCRIPT_ROOM(owner)) == 2)
        {
            thread->pc = *cmds;
        }
        break;
    case 3:
        if (pair_slot_kind(SCRIPT_ROOM(owner)) == 4)
        {
            thread->pc = *cmds;
        }
        break;
    case 4:
        if (pair_slot_kind(SCRIPT_ROOM(owner)) == 3)
        {
            thread->pc = *cmds;
        }
        break;
    case 5:
        if (*(*(u8 **)(*(u8 **)((u8 *)SCRIPT_ROOM(owner) + 0x200) + 0x368)) == 9 ||
            *(*(u8 **)(*(u8 **)((u8 *)SCRIPT_ROOM(owner) + 0x204) + 0x368)) == 9)
        {
            thread->pc = *cmds;
        }
        break;
    case 6:
        if ((*((u8 *)SCRIPT_ROOM(owner) + 0xF8) & 2) != 0)
        {
            thread->pc = *cmds;
        }
        ((struct Bit1Bits *)((u8 *)SCRIPT_ROOM(owner) + 0xF8))->bit1 = 0;
        break;
    case 7:
        if ((*((u8 *)SCRIPT_ROOM(owner) + 0x2B8) & 0x40) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 8:
        if ((u8)test_sub_a_kind_1c_15(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 9:
        if ((u8)is_pair_mid_jump(SCRIPT_ROOM(owner)) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 10:
        if ((*((u8 *)SCRIPT_ROOM(owner) + 0xF8) & 4) != 0)
        {
            thread->pc = *cmds;
        }
        break;
    case 11:
        if ((*((u8 *)SCRIPT_ROOM(owner) + 0xF8) & 4) == 0)
        {
            thread->pc = *cmds;
        }
        break;
    }
    return 1;
}

/* Script command (area, record, value): sets the "done" flag of one of an area's object records,
   flag 0x960 + the record's id, to value; only records of kind 3 (byte 0x12 bits 3-5) have one.
   Area 0x3FF means every area: all 2048 of those flags (gSaveData + 0x14C..0x24C, which is
   flags 0x960..0x115F) are set (value != 0) or cleared. */
u32 apply_record_setting(void *unused0, void *unused1, u32 *cmds)
{
    if (cmds[0] != 0x3FF)
    {
        u32 area = cmds[0];
        const struct AreaEntry *areaEntry = &gAreaEntryTable[area];
        u8 *recordSet;
        u8 *records;
        u8 *record;

        cmds++;
        recordSet = *(u8 **)(areaEntry->recordSet * 4 + (u32)gRecordPtrTable);
        /* the set's bytes 6-7 hold how far back its 20-byte records start */
        records = recordSet - ((recordSet[7] << 8) | recordSet[6]);
        record = records + *cmds++ * 20;

        if (((record[0x12] >> 3) & 7) == 3)
        {
            u32 id =
                (((u32)record[0xF] << 24) | (record[0xE] << 16) | (record[0xD] << 8) | record[0xC]) >> 10;

            set_flag(NULL, NULL, (id + 0x960), *cmds);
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
        ((void (*)(u32, void *, u32))gMemRoutines)(cmds[0], flagWord, 0xFC);
        flagWord = &vars->flags[0x960 / 32 + 63];
        *flagWord = cmds[0];
    }
    return 1;
}

struct FlagBits6
{
    u16 lo6 : 6;
    u16 bit6 : 1;
};

/* Script command: sets one flag on an object of the room, or one of the room's own. cmds[0] is the object's entry
 * index, cmds[1] the kind (0: its onlyMeetsType2, 1-3: the room's bit 6 of flags209, bit 5 of flags20B and bit 6 of
 * unk26A), and the value follows. Always returns 1 (done). */
u32 entity_setup_set_flag_bit(struct ScriptTask *owner, void *unused, u32 *cmds)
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
        obj->u.bro.onlyMeetsType2 = value;
        break;
    }
    case 1:
    {
        u32 value = *cmds;
        ((struct FlagBits6 *)&room->flags209)->bit6 = value;
        break;
    }
    case 2:
    {
        u32 value = *cmds;
        ((struct FlagBits5 *)&room->flags20B)->bit5 = value;
        break;
    }
    case 3:
        ((struct FlagBits6 *)&room->slotUse)->bit6 = *cmds;
        break;
    }
    return 1;
}

/* Script command: stores one value of the room in script variable cmd[0]. The word at cmd + 4 picks it: 0 the room
 * number, 1, 2 the camera's position, 3 the number of heapBufs in use, 4 timer26E. */
u32 set_var_from_entry(struct ScriptTask *owner, struct ScriptThread *thread, s16 *cmd, u32 *vars)
{
    switch (*(u32 *)((u8 *)cmd + 4))
    {
    case 0:
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->room);
        break;
    case 1:
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->camX);
        break;
    case 2:
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->camY);
        break;
    case 3:
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->slotUse.bytes[1] >> 5);
        break;
    case 4:
        set_var(gEffectState->vars, thread->vars, gSaveData->roomFlags, NULL, cmd[0],
                SCRIPT_ROOM(owner)->timer26E);
        break;
    }
    return 1;
}

/* Script command: read one property of a field entity into a script variable */
struct EntityPropCmd
{
    s16 var;      /* variable to set */
    u8 filler2[2];
    u32 property; /* enum EntityProperty */
    u32 entity;   /* index into the room's entries */
};

enum EntityProperty
{
    ENTITY_PROP_X,              /* world x, pixels */
    ENTITY_PROP_Y,              /* world y, pixels */
    ENTITY_PROP_HEIGHT,         /* height plus its offset, pixels */
    ENTITY_PROP_FACING,         /* one of 8 */
    ENTITY_PROP_TOUCHED_BY,     /* the bro who touches it, else 0xFF */
    ENTITY_PROP_TOUCHED_INDEX,
    ENTITY_PROP_MOVE_SPEED,     /* in pixels, below 1 in quarters: (n << 2) | 0x40 */
    ENTITY_PROP_SCREEN_X,
    ENTITY_PROP_SCREEN_Y,
    ENTITY_PROP_ANIM_FRAME,
    ENTITY_PROP_TABLE_VALUE,    /* entry_table_value */
    ENTITY_PROP_COLLISION_MASK, /* obj_collision_mask */
};

/* Script command: stores one property of a field entity (position, facing, ...) in a script variable. */
u32 set_var_from_source(struct ScriptTask *owner, struct ScriptThread *thread, struct EntityPropCmd *cmd,
                        u32 *vars)
{
    struct FieldObj *entity = SCRIPT_ROOM(owner)->entries[cmd->entity];
    u32 property = cmd->property;
    s32 value;
    s32 other;

    switch (property)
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
        struct FieldObj *subA = SCRIPT_ROOM(owner)->subA;
        struct FieldObj *subB = SCRIPT_ROOM(owner)->subB;
        if (subA->u.bro.contactIndex == cmd->entity)
        {
            value = subA->index;
        }
        else if (subB->u.bro.contactIndex == cmd->entity)
        {
            value = subB->index;
        }
        else
        {
            value = 0xFF;
        }
        break;
    }
    case ENTITY_PROP_TOUCHED_INDEX:
        value = *(u8 *)&entity->touchedIndex;
        break;
    case ENTITY_PROP_MOVE_SPEED:
    {
        s32 raw = (*(u16 *)&entity->moveSpeed) << 16;

        value = raw >> 24;
        if (value == 0)
        {
            value = ((raw >> 20) & 0xC) | 0x40;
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
        value = (u8)entry_table_value(SCRIPT_ROOM(owner), cmd->entity);
        break;
    case ENTITY_PROP_COLLISION_MASK:
        value = obj_collision_mask(SCRIPT_ROOM(owner), cmd->entity);
        break;
    }
    set_var(vars, thread->vars, gSaveData->roomFlags, NULL, cmd->var, value);
    return 1;
}

/* Script command: sets the four edges of one of a watch's boxes. args: the watch, flags (bit 0 picks the box, bit 1
 * means the values are in tiles), then left, back, right and front. */
u32 set_state_rect(void *unused0, void *unused1, u32 *args)
{
    struct FieldScriptState **state = &gEffectState;
    u32 slot = *args++;
    struct ScriptWatch *watch = &(*state)->watches[slot];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
    }
    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args;
    return 1;
}

/* Script command: like set_state_rect, with the height too: left, back, above, right, front and below. */
u32 set_state_rect_ext(void *unused0, void *unused1, u32 *args)
{
    struct FieldScriptState **state = &gEffectState;
    u32 slot = *args++;
    struct ScriptWatch *watch = &(*state)->watches[slot];
    u32 flags = *args++;
    struct WatchBox *box = &watch->boxes[flags & 1];

    if (flags & 2)
    {
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
        args[4] <<= 4;
        args[5] <<= 4;
    }
    box->box[0] = *args++;
    box->box[3] = *args++;
    box->box[4] = *args++;
    box->box[1] = *args++;
    box->box[2] = *args++;
    box->box[5] = *args;
    return 1;
}

/* Script command: sets up a watch and turns it on. cmds holds its index, then its kind, mode, expect flag, delay
 * and script. obj, when not 0, is the object it is for. Always returns 1 (done). */
u32 set_state_slot(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *cmds)
{
    struct FieldScriptState *state = gEffectState;
    struct ScriptWatch *watch;

    state->watchMask |= 1 << *cmds;
    watch = &state->watches[*cmds++];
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

/* Steps script thread 3 for one frame: updates its waits, and if it is running and not waiting, runs its script
 * commands until one yields or fails. While it waits for the camera, the camera keeps moving instead. */
void step_object_effects(struct FieldScript *script)
{
    u8 *curThread = &gEffectState->curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;
    step_status_1f8(script);
    *curThread = FIELD_THREAD_3;
    thread = &gEffectState->threads[FIELD_THREAD_3];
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
    done = (u8)step_effect_slot(owner, NULL, thread);
    while (done == 0)
    {
        decode_stream_run(thread, cmd, gSaveData, gEffectState->vars, gSaveData->roomFlags, (u32 *)done);
        if (((u8)obj_command_dispatch(owner, NULL, thread, cmd)) == 0)
        {
            break;
        }
        done = (u8)step_effect_slot(owner, NULL, thread);
    }
}

extern const u8 gEffectStateTag[];

/* Constructor of the field's script task. With inCharge set it also builds the base (the task at script->task); then
 * it installs the class's table, or, when a derived constructor owns the base, a stack copy whose offset is adjusted
 * to this subobject. It allocates and clears gEffectState, selects the field's script commands, and clears the text
 * layer (gEffectTextHolder), the slot table (gEffectSlotTable) and gCurObj bytes 0x26-0x27. */
struct FieldScript *init_effect_state(struct FieldScript *script, u32 inCharge, u32 kind, u8 *data)
{
    struct TaskDesc vtblCopy;
    struct Task *baseTask;
    struct Task *task;
    u8 *copy;
    u8 *taskStart;
    struct GameVars *vars;
    u8 *curObj;
    u8 prio;

    prio = kind;
    if (inCharge != 0)
    {
        baseTask = &script->task.task;
        script->base = (struct ScriptTask *)baseTask;
        task_insert(baseTask, prio, data);
        baseTask->vtable = &gDefaultTaskDesc;
    }
    task = &script->base->task;
    task->vtable = &gTaskTemplate;
    if (inCharge == 0)
    {
        vtblCopy = gTaskTemplate;
        task->vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)task - 4;
        *(u16 *)(copy + 8) = ((u32)script - (u32)taskStart + gTaskTemplate.thisOffset);
    }

    gEffectState = heap_alloc_raw(1, sizeof(struct FieldScriptState), gEffectStateTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gEffectState, sizeof(struct FieldScriptState));
    vars = gSaveData;
    vars->cmdHasExtraArg = gTextExtraFlagPtrs[SCRIPT_COMMANDS_FIELD];
    vars->cmdArgCount = gTextCountPtrs[SCRIPT_COMMANDS_FIELD];
    vars->cmdArgWidth = gTextKindPtrs[SCRIPT_COMMANDS_FIELD];
    vars->cmdArgSigned = gTextModePtrs[SCRIPT_COMMANDS_FIELD];
    vars->cmdFirstArg = gTextHalfPtrs[SCRIPT_COMMANDS_FIELD];

    gEffectTextHolder = NULL;
    gEffectSlotTable = NULL;
    curObj = gCurObj;
    curObj[0x27] = 0;
    curObj[0x26] = 0;
    return script;
}

/* Runs the field's scripts for one frame: the waits and watches, threads 0-2, the objects' own threads, then the
 * scene's shake, the motions and the text. */
void update_object_effects(struct FieldScript *script)
{
    u8 *curThread;
    struct ScriptThread *thread;
    struct ScriptTask *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;

    curThread = &gEffectState->curThread;
    update_object_states(script);
    *curThread = 0;
    thread = gEffectState->threads;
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
                done = (u8)step_effect_slot(owner, NULL, thread);
                while (done == 0)
                {
                    decode_stream_run(thread, cmd, gSaveData, gEffectState->vars, gSaveData->roomFlags,
                                      (u32 *)done);
                    if ((u8)obj_command_dispatch(owner, NULL, thread, cmd) == 0)
                    {
                        break;
                    }
                    done = (u8)step_effect_slot(owner, NULL, thread);
                }
            }
        }
        (*curThread)++;
        thread++;
    } while (*curThread <= FIELD_THREAD_EVENT_2);
    update_owner_objects(script->base);
    step_bobbing_offset(script);
    advance_motion_slots(script);
    if (gEffectTextHolder->obj->visibleSlots != 0)
    {
        gEffectTextHolder->obj->visibleSlots = text_layer_step(gEffectTextHolder);
        update_box_and_scroll(gEffectTextHolder);
    }
}

void show_text_window(u32 unused, u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = gTextWidthTable[0];
    s32 x;
    const u8 *pal;

    if (width == 0)
    {
        width = (((text_run_layout(gEffectTextHolder, text, 0) >> 16) & 0xFF) + 7) >> 3;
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
    if (gSys.linkMode != 0)
    {
        pal += 0x20;
    }
    cpu_fast_set(pal, gBgPalette15Shadow, 8);
    gSys.bgPalDirty |= 0x8000;
    draw_text_box(gEffectTextHolder, 4, x, top, width, lines, 0, 0x803, 0, text - 2);
}

/* Updates the sprites shown over the text box (gEffectSlotTable): one that follows an object is placed above its
 * head. */
void update_effect_slots(struct FieldScript *script)
{
    struct SlotEntry *slot;
    s16 i;
    s32 x;
    s32 y;
    u8 idx;

    i = 0;
    slot = gEffectSlotTable->entries;
    for (; i < SLOT_TABLE_COUNT; i++, slot++)
    {
        if ((u8)slot_countdown(gEffectSlotTable, (idx = i)) != 0)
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
            update_slot_bounds(gEffectSlotTable, idx);
        }
    }
}

/* Starts the field's scripts for a new room: clears the key filters, holds the watches back for 16 frames, restarts
 * the script of each of the room's objects, calls the task's run method and starts `pc` in thread 0. */
void start_effect(struct FieldScript *script, u32 pc)
{
    struct Room *room;
    struct FieldObj **entry;
    s16 left;
    const struct TaskDesc *vtbl;

    gEffectState->keysSet = 0;
    gEffectState->keysThread = 0;
    {
        struct FieldScriptState *state = gEffectState;

        state->keys[2] = 0;
        state->keys[1] = 0;
        state->keys[0] = 0;
        state->watchDelay = 16;
    }
    ((void (*)(struct Room *))apply_key_filter)(SCRIPT_ROOM(script->base)); /* called without its key mask */
    room = SCRIPT_ROOM(script->base);
    left = room->entryCount;
    entry = room->entries;
    if (left != 0)
    {
        do
        {
            struct FieldObj *obj = *entry;

            reset_obj_params_b(script->base->ctx, &(*entry)->ai.thread, (*entry)->defWord0, 0, SCRIPT_RUNNING,
                               0xFF);
            entry++;
            left--;
        } while (left > 0);
    }
    vtbl = script->base->task.vtable;
    vtbl->run((u8 *)script->base + vtbl->thisOffset);
    reset_obj_params_b(script->base->ctx, &gEffectState->threads[FIELD_THREAD_ROOM], pc, 0, SCRIPT_RUNNING,
                       0xFF);
}

/* register_effect_slot kind: event thread 1, else 2 */
#define START_THREAD_1_OR_2 2

/* Starts script `pc` for entry `index` of the room on an event thread (the second one only when the first is busy
 * and eventsOverlap is set). The object waits meanwhile, and its new stage, or varArg + 7, goes to
 * FIELD_VAR_STAGE. */
void register_effect_entry(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg, u8 stageMask,
                           u16 scriptId)
{
    struct FieldObj *obj;
    u32 startArgs[2];
    struct FieldScriptState *state;
    s32 held;
    u16 zero;
    u16 flags;

    obj = *(SCRIPT_ROOM(script->base)->entries + index);
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    state = gEffectState;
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
    zero = 0;
    gEffectState->heldHeading[held] = obj->heading;
    flags = SCRIPT_SUSPENDED | obj->ai.thread.flags;
    obj->ai.thread.flags = flags;
    obj->speedY = zero;
    obj->speedX = zero;
    if (varArg != 0)
    {
        set_var(gEffectState->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_STAGE, varArg + 7);
    }
    else
    {
        if ((((u32)FIELD_OBJ_BYTE(obj, 0x20C) << 27) >> 31) & stageMask)
        {
            obj_set_stage(obj, stage);
        }
        set_var(gEffectState->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_STAGE, stage);
    }
    set_var(gEffectState->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_START_ARG, index);
    register_effect_slot(script->base, &gEffectState->threads[FIELD_THREAD_EVENT_1], startArgs);
    gEffectState->scriptId = scriptId;
}

/* Sets BG0 up as the text layer: zeroes its scroll, points BG0CNT at the given screen and
   character blocks (VRAM offsets), creates the text object (gEffectTextHolder) on those tiles, fills
   the VRAM map and a new map buffer with tile 0x180, clears the first tile and hands everything to
   flags_vars_setup_bg_layer. */
void update_setup_bg_layer(struct FieldScript *script, u16 screenOfs, u16 charOfs)
{
    struct FieldScriptState *state = gEffectState;
    u32 screen = screenOfs;
    u32 chars = charOfs;
    vu16 *reg = &gBg0HOfsShadow; /* BG0HOFS shadow */
    u16 *mapBuf;
    u32 zero = 0;

    *reg = zero;
    reg++;
    *reg = zero; /* BG0VOFS */
    reg -= 5;
    /* BG0CNT shadow: screen base block in bits 8-12, character base block in bits 2-3 */
    *reg = (((screen >> 11) & 0x1F) << 8) | (((chars >> 14) & 3) << 2);
    gEffectTextHolder = init_text_obj(heap_alloc2(8, 0, gBgLayerTag, zero), 0x06000020 + chars, 0x4AE0, 6);
    ((void (*)(u32, void *, u32))gMemRoutines)(0x01800180, (void *)(0x06000000 + screen), 0x800);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(0x06000000 + chars), 0x20);
    mapBuf = heap_alloc_raw(1, 0x800, gBgBufferTag);
    gEffectState->mapBuf = mapBuf;
    ((void (*)(u32, void *, u32))gMemRoutines)(0x01800180, mapBuf, 0x800);
    flags_vars_setup_bg_layer(gEffectTextHolder, 0, 0xF, gEffectState->mapBuf, 2, 0x180,
                              (u32)&state->vars[SCRIPT_VAR(52)], (u32)&state->vars[SCRIPT_VAR(50)],
                              (u32)&state->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)]);
}

/* CpuSet control: fill `count` halfwords with the value at src (bit 24: fixed source). */
#define CPU_SET_FILL_16(count) (0x01000000 | (count))

/* Clears the script state for a new room: threads 0-2, the held objects, the room's flags and 8-bit variables, the
   watches, the motions and the shake. */
void reset_effect_state(struct FieldScript *script)
{
    struct ScriptThread *thread = gEffectState->threads;
    s16 i;
    vu16 zero;

    for (i = 0; i <= 3; i++)
    {
        if (i != FIELD_THREAD_3)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, thread, sizeof(struct ScriptThread));
        }
        thread++;
    }
    zero = 0;
    cpu_set((void *)&zero, gEffectState->heldObj, CPU_SET_FILL_16(1));
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gSaveData->roomFlags, 8);
    zero = 0;
    cpu_set((void *)&zero, gSaveData->roomVars8, CPU_SET_FILL_16(0x10));
    gEffectState->eventsOverlap = 0;
    gEffectState->brosMarked = 0;
    {
        struct FieldScriptState *state = gEffectState;
        state->heldMask = 0;
        state->watchMask = 0;
        state->watchDelay = 0;
    }
    gEffectState->unk55B_5 = 0;
    gEffectState->shakeMode = SHAKE_OFF;
}

/* Updates the script threads and the room's objects: clears the wait flags whose conditions no longer hold, ticks
   their timers, and once the watch delay runs out, starts the script of each watch whose condition is met. */
void update_object_states(struct FieldScript *script)
{
    s16 i = 3;
    struct ScriptThread *thread = gEffectState->threads;
    u16 *flags = &thread->flags;
    struct ScriptThread *objThread;
    struct Room *room;
    struct FieldObj **entry;
    struct FieldScriptState *state;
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
            if ((objThread->flags & SCRIPT_WAIT_MOVE) && obj_flags_2b5_07_set(*entry) == 0)
                objThread->flags ^= SCRIPT_WAIT_MOVE;
            if ((objThread->flags & SCRIPT_WAIT_MOTION) && (u8)flag_2b5_bit3(*entry) == 0)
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

    state = gEffectState;
    if (state->watchDelay != 0)
    {
        state->watchDelay--;
        return;
    }
    next = state->watches;
    mask = state->watchMask;
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            watch = next;
            obj = watch->obj;
            if (obj == NULL || obj->type != FIELD_OBJ_ENEMY || (FIELD_OBJ_BYTE(obj, 0x33C) & 7) == 1)
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if ((u8)gKindHandlerTable[watch->kind](SCRIPT_ROOM(script->base), next) ==
                             watch->expect &&
                         (obj == NULL || (!obj->ai.flags.bits.b1 && obj->active)))
                {
                    set_obj_mode(script->base, obj, watch->mode, watch->script);
                    gEffectState->watchMask &= ~(1 << i);
                    obj->ai.thread.flags &= 0xF3FF;
                }
            }
        }
        mask >>= 1;
        next++;
    }
}

/* Shakes the scene for one frame: moves its x (or y) offset by shakeStep, bounces it back at +-shakeAmp (counting
 * the swings down), and in SHAKE_SETTLE ends the shake once the offset is within one step of 0. */
void step_bobbing_offset(struct FieldScript *script)
{
    u16 edge;
    u16 magnitude;
    s16 *offset;
    s16 value;

    if (gEffectState->shakeCount == 0 && gEffectState->shakeMode == SHAKE_OFF)
        return;
    if (gEffectState->shakeVertical)
        offset = &SCRIPT_ROOM(script->base)->shakeY;
    else
        offset = &SCRIPT_ROOM(script->base)->shakeX;
    *offset += gEffectState->shakeStep;
    if (*offset >= 0)
    {
        magnitude = *offset;
        edge = gEffectState->shakeAmp;
    }
    else
    {
        magnitude = -*offset;
        edge = -gEffectState->shakeAmp;
    }
    if ((s16)magnitude >= gEffectState->shakeAmp)
    {
        if (gEffectState->shakeCount != 0)
        {
            if (--gEffectState->shakeCount == 0)
            {
                gEffectState->shakeMode = SHAKE_SETTLE;
            }
        }
        do
        {
            *offset = edge;
        } while (0);
        gEffectState->shakeStep *= -1;
    }
    /* the same variable holds the offset of the mode's byte */
    edge = 0x55F;
    if ((((u8 *)gEffectState)[edge] & (3 << 5)) == SHAKE_SETTLE << 5)
    {
        edge = gEffectState->shakeStep;
        magnitude = *offset;
        value = *offset;
        if (value < 0)
            magnitude = value * -1;
        if ((s16)edge < 0)
            edge = (s16)edge * -1;
        if ((s16)magnitude - (s16)edge <= 0)
        {
            SCRIPT_ROOM(script->base)->shakeY = 0;
            SCRIPT_ROOM(script->base)->shakeX = 0;
            (*(struct FieldScriptState *volatile *)&gEffectState)->shakeMode = SHAKE_OFF;
        }
    }
}

/* Moves each running motion one step toward its target, axis by axis; one that has arrived on both axes stops.
 * Motions 1 and 2 scroll the map's layers along. */
void advance_motion_slots(struct FieldScript *script)
{
    struct MotionSlot *slot;
    s32 i;
    s16 arrived;
    s32 pixelMask;
    s32 running;

    slot = gEffectState->motions;
    i = 0;
    pixelMask = ~0xFF;
    for (; i <= 3; slot++, i++)
    {
        running = gEffectState->motionMask;
        if (((running >> i) & 1) != 0)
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
                    arrived = (arrived | 2);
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
                    arrived = (arrived | 2);
                }
            }
            switch (i)
            {
            case 1:
            case 2:
            {
                struct Room *room = SCRIPT_ROOM(script->base);
                void *map = room->map304;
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
                offset_obj_pos_by_mode(map, kind, dxPixels, dyPixels);
            }
            }
            if (arrived == 3)
            {
                gEffectState->motionMask &= ~(1 << i);
            }
        }
    }
}

/* Frees what update_setup_bg_layer and init_effect_pool allocated: the map buffer, the text layer
   (gEffectTextHolder) and the slot table (gEffectSlotTable). */
void free_effect_state(struct FieldScript *script)
{
    heap_free(gEffectState->mapBuf);
    gEffectState->mapBuf = NULL;
    if (gEffectTextHolder != NULL)
    {
        release_obj_parts(gEffectTextHolder, 3);
        gEffectTextHolder = NULL;
    }
    if (gEffectSlotTable != NULL)
    {
        free_ptr_pair((void **)gEffectSlotTable, 3);
        gEffectSlotTable = NULL;
    }
}

/* Sets the current object's word at +0x20 and the mode bits at +0x28, and allocates the slot table
   (gEffectSlotTable). */
void init_effect_pool(struct FieldScript *script, u16 value, u8 flags)
{
    u8 *pool = gCurObj;

    *(u16 *)(pool + 0x20) = value;
    ((struct EffectPoolBits *)(pool + 0x28))->mode = flags;
    gEffectSlotTable = init_slot_table(heap_alloc2(4, 0, gEffectPoolTag, 0));
}

/* Ends what entry idx of the room is doing for its script (move, motion, animation) and starts script `pc` in its
 * thread. */
void owner_table_apply_flags(struct FieldScript *script, u8 idx, u32 pc)
{
    struct FieldObj *obj = *(SCRIPT_ROOM(script->base)->entries + idx);
    struct ScriptThread *thread = &obj->ai.thread;

    if (thread->flags & SCRIPT_WAIT_MOVE)
    {
        obj_finish_move_step(obj);
    }
    if (thread->flags & SCRIPT_WAIT_MOTION)
    {
        obj_stop_motion(obj);
    }
    if (thread->flags & SCRIPT_WAIT_ANIM)
    {
        obj_apply_state_a(obj);
    }
    reset_obj_params_b(script->base->ctx, thread, pc, 0, SCRIPT_RUNNING, 0xFF);
}

/* Starts script `pc` on an event thread (the second one only when the first is busy and eventsOverlap is set), with
 * `arg` in FIELD_VAR_START_ARG. Does nothing if no thread can take it. */
void start_effect_slot(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId)
{
    struct FieldScriptState **pstate = &gEffectState;
    struct FieldScriptState *state = *pstate;
    u32 startArgs[2];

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
    }
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = pc;
    set_var(state->vars, NULL, gSaveData->roomFlags, NULL, FIELD_VAR_START_ARG, arg);
    register_effect_slot(script->base, &(*pstate)->threads[FIELD_THREAD_EVENT_1], startArgs);
    (*pstate)->scriptId = scriptId;
}

/* Clears text box 4 and copies its part of the tile map to VRAM. */
void refresh_bg_layer(struct FieldScript *script)
{
    clear_slot_rect(gEffectTextHolder, 4);
    copy_map_rects(gEffectTextHolder, 0x10);
}

/* Destructor of the field's script task: closes the text window and frees gEffectState. Bit 1 of flags also destroys
 * the base (the task), bit 0 frees the object; with flags == 0 a derived destructor owns the base (see
 * init_effect_state). */
void teardown_effect_task(struct FieldScript *script, u32 flags)
{
    struct Task *task = &script->base->task;
    struct TaskDesc vtblCopy;
    struct Task *owner;
    u8 *taskStart;
    u8 *copy;

    task->vtable = &gTaskTemplate;
    if (flags == 0)
    {
        vtblCopy = gTaskTemplate;
        task->vtable = &vtblCopy;
        copy = (u8 *)&vtblCopy;
        taskStart = (u8 *)task - 4;
        *(u16 *)(copy + 8) = ((u8 *)script - taskStart + gTaskTemplate.thisOffset);
    }

    text_window_close();
    heap_free(gEffectState);
    if (flags & 2)
    {
        owner = &script->base->task;
        owner->vtable = &gDefaultTaskDesc;
        task_remove(owner, 0);
    }
    if (flags & 1)
    {
        heap_free_b(script);
    }
}

struct Bit2Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

/* Parameter block of the reinit script commands. flags: bit 0 is obj_reinit's flag, bit 1 its keep
 * argument. */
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

extern const struct TaskDesc gTaskDescA;
extern void *gLastTaskSlot;

#define SCENE_CAMERA_FOLLOW 0x40 /* Room.flagsF8: the camera follows an object */

/* Arguments of place_object_scaled's script command. */
struct PlaceArgs
{
    s32 inTiles; /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unk10;
    s32 warp; /* obj_set_or_add_pos's copy flag: the position becomes the object's base too */
    s32 relative; /* add to the object's position instead of setting it */
};

/* Updates the waits of script thread 3 for one frame: for the camera, and for its timer. */
void step_status_1f8(struct FieldScript *script)
{
    struct ScriptThread *thread = &gEffectState->threads[FIELD_THREAD_3];

    if ((thread->flags & SCRIPT_WAIT_SCROLL) && (u8)obj_has_pending_bits(SCRIPT_ROOM(script->base)) == 0)
        thread->flags ^= SCRIPT_WAIT_SCROLL;
    if (thread->flags & SCRIPT_WAIT_TIMER)
        tick_obj_timer(script->base->ctx, thread);
}

/* Releases a task slot. The node in the slot first takes descriptor A. When flags is 0 it gets a stack copy
   of that descriptor instead, with its 16-bit offset field (index 4) rebased to the slot. flags & 2 points the
   node at the default descriptor and removes the task; flags & 1 frees the slot's memory. */
void task_slot_release(u8 *slot, u32 flags)
{
    struct Task *node = *(struct Task **)slot;
    node->vtable = &gTaskDescA;
    if (flags == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        node->vtable = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)node - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    if (flags & 2)
    {
        (*(struct Task **)slot)->vtable = &gDefaultTaskDesc;
        task_remove(*(struct Task **)slot, 0);
    }
    if (flags & 1)
        heap_free_b(slot);
}

/* Attaches a task to a slot. With attach != 0 the slot holds a new node inside its own memory, linked to the
 * task list with the given kind and data. Either way the node takes descriptor A; without attach it gets a
 * stack copy of that descriptor, with its 16-bit offset field (index 4) rebased to the slot. Remembers the
 * slot in gLastTaskSlot and returns it. */
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, u8 *data)
{
    u8 kind_byte = kind;
    if (attach != 0)
    {
        struct Task *node = (struct Task *)(slot + 4);
        *(struct Task **)slot = node;
        task_insert(node, kind_byte, data);
        node->vtable = &gDefaultTaskDesc;
    }
    (*(struct Task **)slot)->vtable = &gTaskDescA;
    if (attach == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        (*(struct Task **)slot)->vtable = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)*(struct Task **)slot - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    gLastTaskSlot = slot;
    return slot;
}

/* The thread waits until its object's move ends. Called when a script command has started one. */
void set_flag_a0_2(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 unused)
{
    thread->flags |= SCRIPT_WAIT_MOVE;
}

/* Script command "if": asks condition block[0] of gKindHandlerTable, with obj (when not 0) as the object it is about,
   and jumps to block[2] if the answer is block[1]. Always returns 1. */
u32 dispatch_kind_handler(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                          u32 *block)
{
    struct ScriptWatch *watch = &gEffectState->query;
    KindHandler *table;
    u32 result;
    if (obj != NULL)
        watch->obj = obj;
    table = (KindHandler *)gKindHandlerTable;
    result = table[block[0]](SCRIPT_ROOM(owner), watch);
    if ((u8)result == block[1])
        thread->pc = block[2];
    return 1;
}

/* Script command: when the first argument is 0, turns off the watch the second one names. Always returns 1. */
u32 clear_effect_bit_54a(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                         u32 *args)
{
    u32 flag = *args++;
    if (flag == 0)
    {
        gEffectState->watchMask &= ~(1 << *args);
    }
    return 1;
}

/* Script command: names an object of a watch. args: the watch, flags, the entry index. Flag bit 1: the index goes to
 * box (flags bit 0); one past the room's entries stands for the active bro, or the leading one when it is odd.
 * Without bit 1 it is the object the watch is for. */
u32 setup_effect_record(struct ScriptTask *owner, void *unused, s32 *args)
{
    struct FieldScriptState **state = &gEffectState;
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

        watch->obj = (void *)*(SCRIPT_ROOM(owner)->entries + entryId);
    }
    return 1;
}

/* Script command: stores the room's half11E in script variable args[0]. Returns 1. */
u32 set_var_from_halfwords(struct ScriptTask *owner, struct ScriptThread *thread, s16 *args, u32 *vars)
{
    u32 *threadVars = thread->vars;
    u32 *flags = gSaveData->roomFlags;
    set_var(vars, threadVars, flags, NULL, args[0], SCRIPT_ROOM(owner)->half11E);
    return 1;
}

/* Script command: stores the map cell at the point (args[2], args[3]) in script variable args[0]. The point is in
   pixels when args[1] is set, else in cells. */
u32 set_var_from_point(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    u32 *flags;
    void *tile;
    u32 *threadVars;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = (void *)tile_ptr_at(SCRIPT_ROOM(owner)->map304, ((s16 *)args)[4], ((s16 *)args)[6]);
    threadVars = thread->vars;
    flags = gSaveData->roomFlags;
    set_var(vars, threadVars, flags, NULL, args[0], (u32)tile);
    return 1;
}

/* Script command args for cmd_set_var_direction: from and to are entry indexes in the owner's list. */
struct VarDirCmd
{
    s16 var;
    u16 unk2;
    u32 flag;
    u32 from;
    u32 to;
};

/* Stores the octant of the line from entry cmd->from to entry cmd->to in script variable cmd->var. The octant is only
 * computed when cmd->flag is 0. */
u32 cmd_set_var_direction(struct ScriptTask *owner, struct ScriptThread *thread, struct VarDirCmd *cmd,
                          u32 *vars)
{
    struct FieldObj *from = SCRIPT_ROOM(owner)->entries[cmd->from];
    struct FieldObj *to = SCRIPT_ROOM(owner)->entries[cmd->to];
    u32 direction;
    u32 *threadVars;
    u32 *flags;
    if (cmd->flag == 0)
    {
        direction = (u8)direction_octant(owner->ctx, from->posX, from->posY, to->posX, to->posY);
    }
    threadVars = thread->vars;
    flags = gSaveData->roomFlags;
    set_var(vars, threadVars, flags, NULL, cmd->var, direction);
    return 1;
}

/* Script command: while the word at flag_ref is clear (0), runs the owner's item list
 * (process_obj_item_list). Returns 1 either way, so the script goes on. */
u32 process_list_if_idle(struct ScriptTask *owner, void *unused, u32 *flag_ref)
{
    if (*flag_ref == 0)
        process_obj_item_list(SCRIPT_ROOM(owner));
    return 1;
}

/* Returns 1 when neither pair sub of the owner's list is busy (state past 12). Otherwise copies
 * record word 5 into word 0 and returns 0. */
u32 list_query_copy_word(struct ScriptTask *owner, struct ScriptThread *thread)
{
    u32 result;
    if ((u8)is_either_sub_above_12(SCRIPT_ROOM(owner)) == 0)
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

/* Returns 1 when the owner's list has its flag bit 0 clear (nothing to copy). Otherwise copies dst[5]
   into dst[0] and returns 0. */
u32 list_probe_copy_word(struct ScriptTask *owner, struct ScriptThread *thread)
{
    u32 result;
    if (obj_flag_291_bit0(SCRIPT_ROOM(owner)) == 0)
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

/* Script command 167: runs one fc sub-command on the owner's object list. Op 0 sets the
 * sub-pair action from the next argument, op 1 resets fc, op 2 finishes it. */
u32 obj_fc_command(struct ScriptTask *owner, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        set_sub_pair_action(SCRIPT_ROOM(owner), *args, 0);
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

/* Command handler: passes the command's mode to the owner's object list, except for mode 5 (which is
 * skipped). Always returns 1. */
u32 obj_mode_notify(struct ScriptTask *owner, void *unused, u32 *cmd)
{
    u32 mode = *cmd;
    if (mode != 5)
        call_9a20_pair(SCRIPT_ROOM(owner), mode);
    return 1;
}

/* Script command on an owner's sub-pair list. args[0] picks the operation: 5 shifts the frames, 6 resets,
 * 7 clears, 8 probes the target at level 1, 9 applies the test level, 10 advances sub A's state, 11 sets
 * state B2; any other value is the pair mode. Returns 1. */
u32 obj_list_command(struct ScriptTask *owner, void *unused, u32 *args)
{
    u32 mode = *args;
    switch (mode)
    {
    case 5:
        shift_sub_pair_frames(SCRIPT_ROOM(owner));
        break;
    case 6:
        reset_sub_pair(SCRIPT_ROOM(owner));
        break;
    case 7:
        clear_sub_pair(SCRIPT_ROOM(owner));
        break;
    case 8:
        probe_sub_pair_target(SCRIPT_ROOM(owner), 1);
        break;
    case 9:
        apply_test_level(SCRIPT_ROOM(owner));
        break;
    case 10:
        advance_sub_a_state(SCRIPT_ROOM(owner));
        break;
    case 11:
        set_sub_pair_state_b2(SCRIPT_ROOM(owner));
        break;
    default:
        pair_set_mode(SCRIPT_ROOM(owner), mode, 0);
        break;
    }
    return 1;
}

/* Runs one object mode command. Mode 0 and 1 start a pair state (0x27 or 0x2A) on the owner's list,
 * or, once the pair has left that state, copy out[5] to out[0] and finish (return 0).
 * Any other command returns 1 and leaves the thread running. */
u32 obj_mode_dispatch(struct ScriptTask *owner, struct ScriptThread *thread, s32 *cmd)
{
    s32 cmd_word = *cmd;
    s32 mode = (cmd_word >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (cmd_word & 1)
        {
        case 0:
            pair_start_state_27(SCRIPT_ROOM(owner));
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if ((u8)wait_sub_a_state_27_28(SCRIPT_ROOM(owner)) != 0)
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
            pair_start_state_2a(SCRIPT_ROOM(owner));
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if ((u8)wait_sub_a_state_2a_2b(SCRIPT_ROOM(owner)) != 0)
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

/* Script command: waits (returns 1) while the pair moves together (Room.flags208 bit 4). Otherwise copies
 * out[5] to out[0] and finishes (returns 0). */
u32 obj_bit4_copy_word(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    u32 result;
    if (SCRIPT_ROOM(owner)->flags208 & 0x10)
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

/* Script command: stores the flag at *flag (0 or 1) in bit 0 of the room's flags208, then finishes
 * (returns 1). */
u32 obj_set_bit0_208(struct ScriptTask *owner, void *unused, u32 *flag)
{
    struct Room *room = SCRIPT_ROOM(owner);
    u32 value = *flag;
    ((struct Bit0Only *)&room->flags208)->b0 = value;
    return 1;
}

// Script command 158. Checks whether the three menu queries (build_menu_list over mask 3, then
// both char_menu_list calls) all come back empty: match is 1 then, else 0. If match equals
// args[0], stores args[1] in *dst. Always returns 1.
u32 obj_status_check_copy(void *unused0, struct ScriptThread *thread, u32 *args)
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

// Script command: args[0] picks the scene flag to set on the owner's object. 0 sets the loaded flag (0x10),
// 1 sets flag 0x20. Other values do nothing. Always returns 1.
u32 scene_mode_command(struct ScriptTask *owner, void *unused, u32 *args)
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

/* Script command: args[0] is the value for the object's state12C field, except -0x20, which sets its bit 0
 * instead. */
u32 obj_12c_command(struct ScriptTask *owner, void *unused, s32 *args)
{
    s32 value = *args;
    if (value != -0x20)
        set_obj_12c_field(SCRIPT_ROOM(owner), value);
    else
        set_obj_flags_12c_bit0(SCRIPT_ROOM(owner));
    return 0;
}

/* Script command: the block's value picks the list object's fc mode. 0 or 1 sets it through
 * set_obj_fc_state; 2 runs the object's step (call_7380_for_state). Always returns 1. */
u32 obj_fc_state_command(struct ScriptTask *owner, void *unused, s32 *args)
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

/* Command handler: if object_mode_check() reports 1 for the owner's list, copies args[5] to args[0] and
 * returns 0; otherwise returns 1. */
u32 obj_mode_check_copy(struct ScriptTask *owner, struct ScriptThread *thread)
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

/* Script command for set_object_mode. A nonzero block[0] picks mode 2 (else 1). block[1] is the first
 * draw argument; block[2], block[3] << 5 and block[4] << 10 pack the second one (kept to 16 bits). The
 * u16s at bytes 0x14 and 0x18 are the two block masks. */
u32 set_object_mode_block(struct ScriptTask *owner, void *unused, u32 *block)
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
    set_object_mode(room, mode, drawArgA, drawArgB, ((u16 *)block)[10], ((u16 *)block)[12]);
    return 1;
}

/* Script command for set_object_mode: bit 0 of block[0] picks mode 2 (else 1), and bit 1 sets the
 * limit to 0x7FFF (else 0). block[1] is the draw argument; the u16s at byte 8 and 12 are the masks. */
u32 set_object_mode_limit(struct ScriptTask *owner, void *unused, u32 *block)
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
    set_object_mode(room, mode, block[1], limit, ((u16 *)block)[4], ((u16 *)block)[6]);
    return 1;
}

/* Script command for the display: its first arg picks the display mode and limit (0-3); 4 and 5 start a
 * wipe at the entity's screen position, and any other value is used as the mode itself. */
u32 obj_display_command(struct ScriptTask *owner, void *unused, u32 *args)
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
        entity_camera_offset(SCRIPT_ROOM(owner), SCRIPT_ROOM(owner)->subA->index, &x, &y);
        object_setup_wipe(SCRIPT_ROOM(owner), mode + 6, *args, (s16)x, (s16)(y - 16));
        return 1;
    default:
        mode = *args;
        break;
    }
    set_object_mode(SCRIPT_ROOM(owner), mode, *args, limit, 0xFFFF, 0xFFFF);
    return 1;
}

/* Command handler: copies bit 0 of args[0] into bit 2 of the list's flag byte at +0xF9, unless bit 1 of
 * args[0] is set (then nothing changes). Returns 1. */
u32 obj_set_bit2_f9(struct ScriptTask *owner, void *unused, u32 *args)
{
    if ((((s32)*args >> 1) & 1) == 0)
    {
        ((struct Bit2Field *)&SCRIPT_ROOM(owner)->flagsF9)->b2 = *args & 1;
    }
    return 1;
}

/* Script command: sets the event flag of row args[0] in the current map's layer 3 change list
   (gLayer3Table, picked by map variant gAreaLayerCfg[0xA]) to the byte at args + 4. The flag is
   0x720 + the row's flags field (bits 0-14). Returns 1. */
u32 set_flag_from_row(void *unused0, void *unused1, s32 *args)
{
    const struct Layer3Info *layer3Table = gLayer3Table;
    const struct Layer3Info *entry;
    u8 *row;
    u32 index;
    u32 flags;
    u32 flag;
    entry = &layer3Table[gAreaLayerCfg[0xA]];
    index = args[0];
    row = (u8 *)entry->list;
    flags = *(u16 *)(row + index * 20 + 0x10);
    flags = flags << 17;
    flags = flags >> 1;
    flag = flags + (0x720 << 16);
    flag = flag >> 16;
    set_flag(NULL, NULL, flag, *((u8 *)args + 4));
    return 1;
}

/* Script command: waits until the shake is over. */
u32 effect_idle_copy_word(void *unused, struct ScriptThread *thread, u32 *args)
{
    if (gEffectState->shakeCount != 0 || gEffectState->shakeMode != SHAKE_OFF)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: lets the shake settle: it stops once the offset is back near 0. Returns 1. */
u32 effect_flag_55f_set(void *unused0, void *unused1, u32 *args)
{
    gEffectState->shakeMode = SHAKE_SETTLE;
    return 1;
}

/* Script command: sets state sprite slot args[0] of the owner's table to args[4]. */
u32 call_table_two_bytes(struct ScriptTask *owner, void *unused, u8 *args)
{
    set_state_sprite_value(SCRIPT_ROOM(owner)->map304, args[0], args[4]);
    return 1;
}

/* Command handler: creates the state sprite for the entry whose index is the command's first byte. */
u32 call_table_byte(struct ScriptTask *owner, void *unused, u8 *args)
{
    create_state_sprite(SCRIPT_ROOM(owner)->map304, args[0]);
    return 1;
}

/* Script command: starts map animation args[0] on the room's map (map304). Returns 0. */
u32 call_table_half_a(struct ScriptTask *owner, void *unused, u16 *args)
{
    map_anim2_start_0805BCCC(SCRIPT_ROOM(owner)->map304, args[0]);
    return 0;
}

/* Script command: runs layer-3 entry args[0] of the room's map (map304). Returns 0. */
u32 call_table_half_b(struct ScriptTask *owner, void *unused, u16 *args)
{
    map_layer3_entry(SCRIPT_ROOM(owner)->map304, args[0]);
    return 0;
}

/* Script command: waits while a motion started by this object's thread runs. */
u32 find_motion_slot(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    struct MotionSlot *slot = gEffectState->motions;
    s32 i;
    for (i = 0; i < 4; i++)
    {
        if ((gEffectState->motionMask >> i) & 1)
        {
            if (obj != NULL)
            {
                if (obj->index + FIELD_THREAD_OBJECT == slot->owner)
                {
                    thread->pc = thread->cmdStart;
                    return 0;
                }
            }
            else if (gEffectState->curThread == slot->owner)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
        }
        slot++;
    }
    return 1;
}

/* Script command: moves the owner's list object toward the camera-relative point (x - 0x78, y - 0x64)
   as move type args[0] + 1, at the speed in args[2]. When args[0] is 0, args[1] is the speed in
   1/16 px (low nibble, if bit 0x40 is set) or in px (<< 8 otherwise). Then flags the thread's word
   at 0xA0 with 0x100 and returns 0. */
u32 start_move_to_target(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    s32 x;
    s32 y;
    u32 bit;
    if (args[0] == 0)
        args[1] = (args[1] & 0x40) ? ((args[1] & 0xF) << 4) : (args[1] << 8);
    bit = ((u32)SCRIPT_ROOM(owner)->flags208 << 29) >> 31;
    entity_camera_offset(SCRIPT_ROOM(owner), bit, &x, &y);
    sprites_obj_set_move_target(SCRIPT_ROOM(owner), args[0] + 1, 1, x - 0x78, y - 0x64, ((s16 *)args)[2]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

static inline u16 packed_top_bits(s32 b)
{
    return (b << 6) | 0xE000;
}

static inline u16 packed_mid_bits(s32 a)
{
    return a << 8;
}

/* Packs a move command into the u16 at +0xC of the list's record. args[1] gives the mid field
   (bits 8-9) and args[2] the top field (bits 6-7, plus 0xE000). A field with bit 6 set holds its
   value in bits 2-5; otherwise it's 3 when above 1, else 0. args[0] sets bit 0 and bit 3. */
u32 write_packed_entry(struct ScriptTask *owner, void *unused, s32 *args)
{
    s32 mid;
    s32 top;
    u8 *record;

    mid = args[1];
    if (mid & 0x40)
    {
        mid &= 0x3F;
        mid = (u32)mid >> 2;
    }
    else
    {
        mid = (mid > 1) ? 3 : 0;
    }
    top = args[2];
    if (top & 0x40)
    {
        top &= 0x3F;
        top = (u32)top >> 2;
    }
    else
    {
        top = (top > 1) ? 3 : 0;
    }
    record = *(u8 **)((u8 *)SCRIPT_ROOM(owner) + 0xD4);
    *(u16 *)(record + 12) = (packed_mid_bits(mid) | packed_top_bits(top)) | (args[0] << 3) | args[0];
    return 0;
}

/* Applies a move command's argument block to the owner's object list: when block[0] is set the
 * x and y are scaled by 16, block[1] packs the move mode (bits 1-2) and the relative flag (bit 0),
 * a mode 1 speed is unpacked from block[4] (4 bits shifted by 4 when bit 6 is set, else shifted by 8),
 * and the record's flags get 0x100 so the move is picked up. */
u32 start_move_params(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args)
{
    s32 *block = args;
    s32 flags;
    s32 bits;
    u32 mode;
    if (block[0] != 0)
    {
        block[2] <<= 4;
        block[3] <<= 4;
    }
    bits = block[1];
    mode = (bits >> 1) & 3;
    flags = bits;
    if (mode == 1)
    {
        u32 packed = block[4];
        u32 speed;
        if (packed & 0x40)
            speed = (packed & 0xF) << 4;
        else
            speed = packed << 8;
        block[4] = speed;
    }
    sprites_obj_set_move_target(SCRIPT_ROOM(owner), (flags >> 1) & 3, flags & 1, block[2], block[3],
                                ((s16 *)block)[8]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* Script command: re-initialises an object from a parameter block. Shifts the position (x, y, z) left by 8
 * bits, turns a w of -1 into 0, and passes the block's flags on to obj_reinit: bit 0 as its flag, bit 1 as
 * its keep argument. Returns 0. */
u32 reinit_object_block(struct ScriptTask *owner, void *unused, struct ReinitBlock *block)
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

/* Script command: re-initialises an object from a parameter block, like reinit_object_block but with
   the position in 12-bit fixed point (z scaled by 2048 / 5). A w of -1 becomes 0. The block's flags
   bit 0 is passed as obj_reinit's flag argument and bit 1 as its last argument. Returns 0. */
u32 reinit_object_block_scaled(struct ScriptTask *owner, void *unused, struct ReinitBlock *block)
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

/* Script command: copies a parameter block into the fields of the object's move. Block words: [0] nonzero: into its
   body's instead; [1] kind, where bit 0 set means the words after it are shifted left 4 first; kinds 0, 1 fill the
   start (x, y, offset), kinds 2, 3 the destination (x, y). */
u32 store_param_block(void *unused0, struct FieldObj *ent, void *unused2, u32 *block)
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

/* Script command: sets the two move lengths an enemy picks from, each multiplied by 16 when bit 0 of the block's
   first word is set. Bit 1 of that word means: those of its body instead. */
u32 store_scaled_pair(void *unused0, struct FieldObj *ent, void *unused2, u32 *block)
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

/* Script command 104: clears the entity's 2b5/2b6 flags for opcodes 2, 4, 6 and 16. The test opcodes
 * (3, 5, 7, 17) check one of them: when it is set, thread[0] takes thread[5] and the command returns 0
 * (the script branches). Opcode 6 clears the 2b5 flags of both kinds (it falls through to 2). */
u32 obj_flags_command(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, s32 *args)
{
    switch (args[0])
    {
    case 6:
        obj_clear_flags_2b5_c0(ent);
    case 2:
        obj_clear_flags_2b5_30(ent);
        break;
    case 4:
        obj_clear_flags_2b5_c0(ent);
        break;
    case 16:
        obj_clear_flags_2b6_30(ent);
        break;
    case 7:
        if (!obj_flags_2b5_c0_set(ent))
            break;
    case 3:
        if (obj_flags_2b5_30_set(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 5:
        if (obj_flags_2b5_c0_set(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 17:
        if (obj_flags_2b6_30_set(ent))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: starts an object move from a parameter block. Block: flags word (bit 0 set = move
 * the other way, bit 1 picks mode 1 or 2), u16 angle at +4, u16 step or frame count at +8. */
u32 set_move_params_block(void *unused0, struct FieldObj *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    u32 mode = ((flags >> 1) & 1) + 1;
    u32 angle = ((u16 *)block)[2];
    s32 dir = (flags & 1) ? -1 : 1;
    obj_set_move_params(obj, mode, angle, dir, ((u16 *)block)[4]);
    return 1;
}

/* Runs the motion command block of a script call on obj: bit 2 of its first word starts motion A,
   bit 3 starts motion B. Bit 1 picks the motion mode (1 or 2), bit 0 whether the target is relative,
   the s16 at +4 is the target value and the u16 at +8 the speed. Always returns 1. */
u32 set_motion_channels(void *unused0, struct FieldObj *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    if (flags & 4)
        obj_set_motion_a_08046AA4(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2],
                                  ((u16 *)block)[4]);
    flags = block[0];
    if (flags & 8)
        obj_set_motion_b(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2], ((u16 *)block)[4]);
    return 1;
}

/* Script command: if entry args[0] of the room is jumping (args[1] = 1) or not (0), jumps to args[2]. Always
 * returns 1. */
u32 obj_top_bit_check(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args)
{
    u32 index = *args++;
    struct FieldObj *obj = *(SCRIPT_ROOM(owner)->entries + index);
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *args++;
    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: if the object is jumping (block[0] = 1) or not (0), jumps to block[1]. Always returns 1. */
u32 obj_top_bit_store(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *block)
{
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *block++;
    if (jumping == expect)
        thread->pc = *block;
    return 1;
}

/* Script command for a motion: a mode without bit 1 starts a move to block[0] and waits for it;
 * mode 2 sets the limit from the halfword in block; any other mode stops the object's motion.
 * Returns 1 so the script continues. */
u32 obj_motion_command(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 mode = *args++;
    if ((mode & 2) == 0)
    {
        obj_set_move(obj, mode, args[0]);
        thread->flags |= SCRIPT_WAIT_MOTION | SCRIPT_WAIT_MOVE;
    }
    else if (mode == 2)
    {
        obj_set_limit(obj, *(s16 *)args);
    }
    else
    {
        obj_stop_motion(obj);
    }
    return 1;
}

/* Script command: starts a one-frame move of ent to entry block[0] of the room, shifted by block[1..3] pixels. If it
 * started, the script waits for it (returns 0); otherwise it returns 1. */
u32 probe_object_entry(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                       s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 2, 0, (entry->posX >> 8) + block[1],
                                          (entry->posY >> 8) + block[2], (entry->posZ >> 8) + block[3], 1);
    if (started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, thread, 0);
        result = 0;
    }
    return result;
}

/* Script command: puts an object where entry block[0] of the room is. The camera goes along if it follows the
 * object. */
u32 place_object_track(struct ScriptTask *owner, struct FieldObj *entity, void *unused2, s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    obj_set_or_add_pos(entity, entry->posX, entry->posY, entry->posZ + entry->zOffset, 1, 0);
    {
        struct Room *room = SCRIPT_ROOM(owner);
        if (room->flagsF8 & SCENE_CAMERA_FOLLOW)
        {
            u32 half = *(u16 *)&room->linkFA;
            u32 field = (half << 22) >> 27;
            if (field == entity->index)
                camera_track_entity(room, field, 0);
        }
    }
    return 0;
}

/* Places an object from a script block (struct PlaceArgs). A nonzero inTiles means x, y and z
 * are in 16-pixel tiles, converted to 1/256-pixel positions; with the tile-centre flag clear,
 * the position lands on the centre of its tile. If the object is the camera's target and the
 * block says so (warp), the camera moves to it at once. */
u32 place_object_scaled(struct ScriptTask *owner, struct FieldObj *obj, void *unused2, s32 *block)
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
    obj_set_or_add_pos(obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (SCRIPT_ROOM(owner)->flagsF8 & SCENE_CAMERA_FOLLOW)
    {
        u32 field = ((u32) * (u16 *)((u8 *)SCRIPT_ROOM(owner) + 0xFA) << 22) >> 27;
        if (field == obj->index)
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_track_entity(SCRIPT_ROOM(owner), obj->index, 0);
    return 0;
}

/* Script command: starts a move of ent to where entry block[0] of the room is. If it started, the script waits for it
 * (returns 0); otherwise it returns 1. */
u32 probe_object_entry_plain(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                             s32 *block)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(owner)->entries + block[0]);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 1, 0, entry->posX >> 8, entry->posY >> 8, entry->posZ >> 8, 0);
    if (started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, thread, 0);
        result = 0;
    }
    return result;
}

/* Reads one start-move command from a stream: three position values (from owner + 0x1C), a move kind
 * in the low 2 bits of the next word, and the speed or frame count after it. Kind 1 takes a short
 * speed (bit 6 set: 4 bits, shifted by 4; otherwise shifted by 8). Then starts obj's move and sets its flag. */
u32 unpack_and_set_flags(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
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
        *block = (speed & 0x40) ? ((speed & 0xF) << 4) : (speed << 8);
        if (*block != 0)
            set_half_23e(obj, *block);
    }
    contacts_obj_start_move(obj, flags & 3, 1, x, y, z, block[0]);
    set_flag_a0_2(owner, obj, thread, 0);
    return 0;
}

/* Script move block: if block[0] is set, its three positions are scaled by 16. Mode 1 decodes block[5]
 * into a half-word value. Starts the move on obj; returns 1 when the contact probe is clear, otherwise
 * sets flag a0 bit 2 on the owner and returns 0. */
u32 scale_and_probe_block(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                          s32 *block)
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
        block[5] = (value & 0x40) ? ((value & 0xF) << 4) : (value << 8);
        if (block[5] != 0)
            set_half_23e(obj, block[5]);
    }
    hit = contacts_obj_start_move(obj, (block[1] >> 1) & 3, block[1] & 1, block[2], block[3], block[4],
                                  ((u16 *)block)[10]);
    if (hit == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, obj, thread, 0);
        result = 0;
    }
    return result;
}
