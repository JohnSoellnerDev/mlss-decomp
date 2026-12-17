/* Effect-script state: starting and stepping effects, screen shake, motion slots and list-text
 * placement. */

#include "global.h"
#include "struct/entity.h"
#include "struct/owner_obj.h"
#include "struct/task_desc.h"
#include "struct/bit1_bits.h"
#include "struct/motion_slot.h"
#include "struct/flag_bits5.h"
#include "struct/sys.h"
#include "struct/task_node.h"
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

/* ObjList.unk208 bit 2: which of the two heroes (list entries 0 and 1) leads. */
#define LIST_LEAD_HERO(list) (((u32)(list)->unk208 << 29) >> 31)

struct ObjList
{
    u8 filler0[0x28 - 0x0];
    struct Entity *entries[120];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};

extern u8 gTextWidthTable[];
extern u8 *gUnk_03000FCC;
struct TextHolder;
void draw_text_prim(struct TextHolder *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height, s32 a6, s32 flags, s32 sound, u8 **langTable);
/* Places a text box for a list script command above (or beside) the speaking entity: picks the side
 * the tail points to, keeps the box inside the screen, then draws it in the text holder gUnk_03000FCC. */
u32 place_list_text(struct OwnerObj *owner, void *unused, u32 *args)
{
    struct Entity *speaker;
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

    speaker = owner->list->entries[args[1]];
    entity_camera_offset((struct SceneObj *)owner->list, args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextWidthTable[(u8)args[2] << 1];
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
        struct ObjList *list = owner->list;
        u32 leadIdx = LIST_LEAD_HERO(list);
        struct Entity *partner = *(struct Entity **)((u8 *)list + leadIdx * 4 + 0x28);

        entity_camera_offset((struct SceneObj *)list, leadIdx, &leadX, &leadY);
        if ((speaker->unk283 >> 1) + 0x50 < boxY)
        {
            side = 2;
            if (boxY - speaker->unk283 + partner->unk283 > leadY)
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
                if (boxY - speaker->unk283 > (boxH + 3) << 3)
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
        boxY = boxY - ((((boxH + 2) << 3) + speaker->unk283) + 0xD);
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
        tiles = (lang_table_pair((u32)gUnk_03000FCC, (u8 **)args[5]) >> 16) & 0xFF;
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
            boxX = (s16)((s16)tailX % 8);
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
                wrapX = tmp + ((s16)((s16)tailX % 8) - 8);
            else
                wrapX = tmp;
            boxX = wrapX;
        }
    }
    left = boxX;
    span = (s16)tailX - left;
    flags = (u16)(flags - 0x100);
    draw_text_prim((struct TextHolder *)gUnk_03000FCC, (u8)args[0], (s16)left, (s16)boxY, width, boxH, (u16)span, flags,
                   (u8)args[4], (u8 **)args[5]);
    return 1;
}

extern struct Sys gSys;

extern u8 *gEffectState;
extern u8 *gUnk_03000FC0;
extern u8 *gUnk_03000FC8;
extern u8 *gCurObj;
extern const u8 gEffectPoolTag[];
extern u8 gTaskTemplate[];
extern u8 gClaimKindTable[];
extern const struct TaskDesc gDefaultTaskDesc;

/* The part of gEffectState that register_effect_entry fills in, per effect thread (1, 2): the
   scene member it was started for and that member's byte +2. */
struct EffectState
{
    u8 filler0[0x148];
    u16 busy148;         /* bit 0: thread 0 is taken */
    u8 filler14A[0x1F0 - 0x14A];
    u16 busy1F0;         /* bit 0: thread 1 is blocked */
    u8 filler1F2[0x544 - 0x1F2];
    u8 member[2];
    u8 memberByte2[2];
    u8 filler548[0x54C - 0x548];
    u16 scriptId;
    u8 filler54E[0x550 - 0x54E];
    u32 threadMask;      /* bit n: thread n has an entry running */
    u8 filler554[0x55A - 0x554];
    u8 broMask;          /* two-bit mask of the bro objects, see code_080EC304.c */
};

struct TaskCopy
{
    u32 words[4];
};

struct EffectPoolBits
{
    u8 lo:2;
    u8 mode:4;
    u8 hi:2;
};

struct EffectStateMask
{
    u8 filler0[0x54A];
    u16 slotMask;
};

/* One of the 16 watch entries at gEffectState + 0x320 (bit i of slotMask: entry i is active):
   after `delay` frames, when gKindHandlerTable[kind] returns `expect` for it, its object (if any)
   is put in mode `mode` (set_obj_mode) and the entry is turned off. */
struct EffectWatch
{
    u8 *obj;
    u32 arg;
    u8 delay;
    u8 kind;
    u8 mode;
    u8 expect : 1;
    u8 rest : 7;
    u8 fillerC[0x2C - 0xC];
};

struct SceneObj;
u16 obj_has_pending_bits(struct SceneObj *obj);
struct ScriptObj;
void tick_obj_timer(void *ctx, struct ScriptObj *obj);
struct ObjSubState;
void update_obj_sub_state(void *ctx, struct ObjSubState *obj, struct ScriptObj *other);
void set_obj_mode(u8 *owner, u8 *obj, u8 mode, u32 arg);
extern u32 (*const gKindHandlerTable[])(u8 *list, struct EffectWatch *watch);

void clear_slot_rect(u8 *rect, u32 n);
void copy_map_rects(u8 *rects, u32 n);
void release_obj_parts(u8 *p, u32 n);
void free_ptr_pair(void **slot, u32 flags);
void reset_obj_params_b(void *ctx, struct ScriptObj *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4);
void set_var(u8 *midSlots, u8 *lowSlots, u8 *flagsA, u8 *flagsB, s16 varIndex, u32 value);
void text_window_close(void);
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY);
u8 claim_table_slot(void *table, s32 objIndex, s32 record, s32 follow, s32 x, s32 y, s32 lifetime);
void update_slot_bounds(u8 **table, u8 idx);
void *init_slot_table(void **tablePtr);
extern const u8 gBgLayerTag[];
extern const u8 gBgBufferTag[];
extern u16 gUnk_02000010[];
struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount);
void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u32 a3, u8 a4, u16 a5, u32 a6, u32 a7, u32 a8);
u16 text_layer_step(struct TextHolder *holder);
void update_box_and_scroll(u8 *owner);
void update_owner_objects(u8 *owner);

/* Script command: shows an overlay sprite in the effect slot table (gUnk_03000FC8). args[0] is an
 * entity of the owner's scene, args[1] the sprite kind, args[2] nonzero to follow that entity
 * (offset by its camera position, raised by its +0x283 byte), args[3]/args[4] the x/y position and
 * args[5] the lifetime (0xFF: the kind's default from gClaimKindTable). Always returns 1 (done). */
u32 claim_effect_slot(u8 *owner, u32 unused, u32 *args)
{
    s32 offsetX;
    s32 offsetY;
    u32 entity = args[0];
    u8 *scene = *(u8 **)(owner + 0x14);
    u8 *entityObj = *(u8 **)(scene + entity * 4 + 0x28);
    u32 slot;

    offsetY = 0;
    offsetX = 0;
    if (args[2] != 0)
    {
        entity_camera_offset((struct SceneObj *)scene, entity, &offsetX, &offsetY);
        offsetY = offsetY - entityObj[0x283];
    }
    if (args[5] == 0xFF)
    {
        args[5] = gClaimKindTable[args[1]];
    }
    slot = (u8)claim_table_slot(gUnk_03000FC8, (u8)args[0], (u8)args[1], (u8)args[2],
                                *(s16 *)((u8 *)args + 0xC), *(s16 *)((u8 *)args + 0x10), (u8)args[5]);
    /* 0x3F: no free slot */
    if (slot != 0x3F)
    {
        u8 *table = gUnk_03000FC8;
        u8 *entry = *(u8 **)table + (slot << 4);

        *(s16 *)(entry + 8) = offsetX;
        *(s16 *)(entry + 0xA) = offsetY;
        update_slot_bounds((u8 **)table, slot);
    }
    return 1;
}

/* The bros pair (struct PairObj) a script owner works on: subA/subB at +0x200/+0x204. */
#define OWNER_PAIR(owner) (*(u8 **)((owner) + 0x14))

/* The pair's state byte (+0x12A); follow_anchor sets 3 while the bros walk to the anchor,
 * and states 3-5 mean the pair is still busy with such a move. */
#define PAIR_STATE(pair) (*(u8 *)((pair) + 0x12A))

/* Pair flags byte at +0x208: bit 3 and bit 4 (bit 4: the pair has reached its anchor). */
#define PAIR_FLAGS_208 0x208
struct AnchorBits4 { u8 lo4 : 4; u8 b4 : 1; u8 top : 3; };
struct AnchorBits3 { u8 lo3 : 3; u8 b3 : 1; u8 top : 4; };

/* Script command "anchor": while the owner's bros pair is still busy with a move (state 3-5),
 * rewinds the script to this command and yields (returns 0). Otherwise cmds[0] picks:
 * 0-3: set_sub_pair_mode with bit 0 and bit 1 of the command; 4 / 7: follow the anchor
 * (follow_anchor 0 / 1); 5: clear flag bit 4, then set flag bit 3 to 0; 6: set flag bit 3.
 * Unknown commands do nothing. Returns 1 (go on with the script). */
u32 apply_anchor_command(u8 *owner, u8 *script, u32 *cmds)
{
    u8 *pair = OWNER_PAIR(owner);
    u32 cmd;

    if ((u8)(PAIR_STATE(pair) - 3) <= 2)
    {
        *(u32 *)script = *(u32 *)(script + 0x14);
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
        set_sub_pair_mode((struct SceneObj *)OWNER_PAIR(owner), cmd & 1, ((s32)cmd >> 1) & 1, 0);
        break;
    case 4:
        follow_anchor((struct SceneObj *)OWNER_PAIR(owner), 0);
        break;
    case 5:
        ((struct AnchorBits4 *)(OWNER_PAIR(owner) + PAIR_FLAGS_208))->b4 = 0;
        /* fall through */
    case 6:
    {
        u8 *target = OWNER_PAIR(owner);
        u32 bit = cmds[0] - 5;
        ((struct AnchorBits3 *)(target + PAIR_FLAGS_208))->b3 = bit & 1;
        break;
    }
    case 7:
        follow_anchor((struct SceneObj *)OWNER_PAIR(owner), 1);
        break;
    }
    return 1;
}


/* Script command "branch if": tests condition `cmds[0]` on the owner's bros pair and, if it holds,
 * sets *next to the target in cmds[1]. 0-4: pair_slot_kind is nonzero / above 1 / 2 / 4 / 3;
 * 5: either bro's state byte (+0x368) is 9; 6: pair flag 0xF8 bit 1 (cleared afterwards);
 * 7: pair flag 0x2B8 bit 6; 8/9: sub_0803C454 / sub_0803C4EC; 10/11: pair flag 0xF8 bit 2 set /
 * clear. Unknown conditions do nothing. Always returns 1 (go on with the script). */
u32 check_object_condition(u8 *owner, u32 *next, u32 *cmds)
{
    u32 cond = *cmds++;

    if (cond > 0xB)
    {
        return 1;
    }
    switch (cond)
    {
    case 0:
        if (pair_slot_kind((struct PairObj *)OWNER_PAIR(owner)) != 0)
        {
            *next = *cmds;
        }
        break;
    case 1:
        if (pair_slot_kind((struct PairObj *)OWNER_PAIR(owner)) > 1)
        {
            *next = *cmds;
        }
        break;
    case 2:
        if (pair_slot_kind((struct PairObj *)OWNER_PAIR(owner)) == 2)
        {
            *next = *cmds;
        }
        break;
    case 3:
        if (pair_slot_kind((struct PairObj *)OWNER_PAIR(owner)) == 4)
        {
            *next = *cmds;
        }
        break;
    case 4:
        if (pair_slot_kind((struct PairObj *)OWNER_PAIR(owner)) == 3)
        {
            *next = *cmds;
        }
        break;
    case 5:
        if (*(u8 *)(*(u8 **)(*(u8 **)(OWNER_PAIR(owner) + 0x200) + 0x368)) == 9
            || *(u8 *)(*(u8 **)(*(u8 **)(OWNER_PAIR(owner) + 0x204) + 0x368)) == 9)
        {
            *next = *cmds;
        }
        break;
    case 6:
        if ((*(u8 *)(OWNER_PAIR(owner) + 0xF8) & 2) != 0)
        {
            *next = *cmds;
        }
        ((struct Bit1Bits *)(OWNER_PAIR(owner) + 0xF8))->bit1 = 0;
        break;
    case 7:
        if ((*(u8 *)(OWNER_PAIR(owner) + 0x2B8) & 0x40) != 0)
        {
            *next = *cmds;
        }
        break;
    case 8:
        if ((u8)sub_0803C454((struct PairObj *)OWNER_PAIR(owner)) != 0)
        {
            *next = *cmds;
        }
        break;
    case 9:
        if ((u8)sub_0803C4EC((struct PairObj *)OWNER_PAIR(owner)) != 0)
        {
            *next = *cmds;
        }
        break;
    case 10:
        if ((*(u8 *)(OWNER_PAIR(owner) + 0xF8) & 4) != 0)
        {
            *next = *cmds;
        }
        break;
    case 11:
        if ((*(u8 *)(OWNER_PAIR(owner) + 0xF8) & 4) == 0)
        {
            *next = *cmds;
        }
        break;
    }
    return 1;
}

extern u8 *gMemRoutines;
extern const u8 gAreaEntryTable[];
extern u8 *const gRecordPtrTable[];
void set_flag(u8 *table, u8 *tableB, u16 flag, u8 value);

/* Script command (area, record, value): sets the "done" flag of one of an area's object records,
   flag 0x960 + the record's id, to value; only records of kind 3 (byte 0x12 bits 3-5) have one.
   Area 0x3FF means every area: all 2048 of those flags (gUnk_03000FC0 + 0x14C..0x24C, which is
   flags 0x960..0x115F) are set (value != 0) or cleared. */
u32 apply_record_setting(u32 unused0, u32 unused1, u32 *cmds)
{
    if (cmds[0] != 0x3FF)
    {
        u32 area = cmds[0];
        const u8 *areaEntry = gAreaEntryTable + area * 24;
        u8 *recordSet;
        u8 *records;
        u8 *record;

        cmds++;
        /* areaEntry +0x10: the area's record set in gRecordPtrTable */
        recordSet = *(u8 **)(*(u16 *)(areaEntry + 0x10) * 4 + (u32)gRecordPtrTable);
        /* the set's bytes 6-7 hold how far back its 20-byte records start */
        records = recordSet - ((recordSet[7] << 8) | recordSet[6]);
        record = records + *cmds++ * 20;

        if (((record[0x12] >> 3) & 7) == 3)
        {
            u32 id = (((u32)record[0xF] << 24) | (record[0xE] << 16) | (record[0xD] << 8) | record[0xC]) >> 10;

            set_flag(0, 0, (u16)(id + 0x960), *(u8 *)cmds);
        }
    }
    else
    {
        register u8 *vars asm("r4") = gUnk_03000FC0;
        u32 *flagWord;
        u32 fill;

        flagWord = (u32 *)(vars + 0x14C);
        if (cmds[2] != 0)
            fill = -1;
        else
            fill = 0;
        cmds[0] = fill;
        *flagWord = fill;
        flagWord = (u32 *)(vars + 0x150);
        ((void (*)(u32, void *, u32))gMemRoutines)(cmds[0], flagWord, 0xFC);
        flagWord = (u32 *)(vars + 0x248);
        *flagWord = cmds[0];
    }
    return 1;
}

struct FlagBits7 { u8 lo7 : 7; u8 b7 : 1; };
static inline void set_flag_bit5(u8 *p, u32 v)
{
    ((struct FlagBits5 *)p)->bit5 = v;
}

static inline void set_flag_bit7(u8 *p, u32 v)
{
    ((struct FlagBits7 *)p)->b7 = v;
}

/* Script command: sets one flag bit on an entity of the owner's scene, or a bit in the scene's own flag bytes.
 * cmds[0] is the entity index, cmds[1] the kind (0: bit 7 of the entity's +0x351 byte, 1: bit 6 of +0x209 set
 * to the low bit of the value, 2: bit 5 of +0x20B, 3: bit 6 of +0x26A set from the value's low bit), and the
 * value follows. Always returns 1 (done). */
u32 entity_setup_set_flag_bit(u8 *owner, u32 unused, u32 *cmds)
{
    u8 *scene = *(u8 **)(owner + 0x14);
    u32 entityIndex;
    u32 entityOffset;
    u8 *entityTable;
    u8 *entity;
    s32 kind;

    entityIndex = *cmds++;
    entityOffset = entityIndex << 2;
    entityTable = scene + 0x28;
    entity = *(u8 **)(entityTable + entityOffset);
    kind = *cmds++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *cmds;
        set_flag_bit7(entity + 0x351, value);
        break;
    }
    case 1:
    {
        u32 value = *cmds;
        u8 *flagByte = scene + 0x209;
        register u8 mask asm("r0") = 1;
        u32 bit = (mask & value) << 6;
        u32 flags = *flagByte;
        s32 cleared = ~0x40;

        cleared &= flags;
        cleared |= bit;
        *flagByte = cleared;
        break;
    }
    case 2:
    {
        u32 value = *cmds;
        set_flag_bit5(scene + 0x20B, value);
        break;
    }
    case 3:
    {
        u8 *flagByte = scene + 0x26A;
        register u8 mask asm("r0") = 1;
        u32 bit = (mask & *(u8 *)cmds) << 6;
        u32 flags = *flagByte;
        s32 cleared = ~0x40;

        cleared &= flags;
        cleared |= bit;
        *flagByte = cleared;
        break;
    }
    }
    return 1;
}

/* Script command: stores one field of the owner's field scene (owner + 0x14, the one whose
 * entity list set_var_from_source reads) in script variable cmd[0]. The word at cmd + 4
 * picks the field: 0 = u16 +0x124, 1 = s16 +0x27E, 2 = s16 +0x280, 3 = top 3 bits of
 * +0x26B, 4 = s16 +0x26E. */
u32 set_var_from_entry(u8 *owner, u8 *thread, s16 *cmd)
{
    switch (*(u32 *)((u8 *)cmd + 4))
    {
    case 0:
        set_var(gEffectState + 0x4B0, thread + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd[0], *(u16 *)(*(u8 **)(owner + 0x14) + 0x124));
        break;
    case 1:
        set_var(gEffectState + 0x4B0, thread + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd[0], *(s16 *)(*(u8 **)(owner + 0x14) + 0x27E));
        break;
    case 2:
        set_var(gEffectState + 0x4B0, thread + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd[0], *(s16 *)(*(u8 **)(owner + 0x14) + 0x280));
        break;
    case 3:
        set_var(gEffectState + 0x4B0, thread + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd[0], *(u8 *)(*(u8 **)(owner + 0x14) + 0x26B) >> 5);
        break;
    case 4:
        set_var(gEffectState + 0x4B0, thread + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd[0], *(s16 *)(*(u8 **)(owner + 0x14) + 0x26E));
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
    u32 entity;   /* index into the owner's entity list (list + 0x28) */
};

enum EntityProperty
{
    ENTITY_PROP_X,              /* world x, pixels */
    ENTITY_PROP_Y,              /* world y, pixels */
    ENTITY_PROP_HEIGHT,         /* height plus its offset, pixels */
    ENTITY_PROP_FACING,         /* one of 8 */
    ENTITY_PROP_HERO_BYTE54,    /* byte 0x54 of the hero (list + 0x200 / 0x204) with this id, else 0xFF */
    ENTITY_PROP_BYTE0,
    ENTITY_PROP_UNK23E,         /* high byte of +0x23E, or (bits 6-7 of its low byte >> 4) | 0x40 */
    ENTITY_PROP_SCREEN_X,
    ENTITY_PROP_SCREEN_Y,
    ENTITY_PROP_SPRITE_UNK23,   /* the sprite's byte 0x23 */
    ENTITY_PROP_TABLE_VALUE,    /* entry_table_value */
    ENTITY_PROP_COLLISION_MASK, /* obj_collision_mask */
};

/* Script command: stores one property of a field entity (position, facing, ...) in a script variable. */
u32 set_var_from_source(u8 *owner, u8 *dst, struct EntityPropCmd *cmd, u8 *vars)
{
    u8 *list = *(u8 **)(owner + 0x14);
    u32 off = cmd->entity << 2;
    u8 *entities = list + 0x28;
    u8 *entity = *(u8 **)(entities + off);
    u32 property = cmd->property;
    s32 value;
    s32 other;

    switch (property)
    {
    case ENTITY_PROP_X:
        value = *(s32 *)(entity + 0xC) / 0x100;
        break;
    case ENTITY_PROP_Y:
        value = *(s32 *)(entity + 0x10) / 0x100;
        break;
    case ENTITY_PROP_HEIGHT:
        value = (*(s32 *)(entity + 0x14) + *(s32 *)(entity + 0x18)) / 0x100;
        break;
    case ENTITY_PROP_FACING:
        value = ((u32)*(u8 *)(entity + 0x24) << 29) >> 29;
        break;
    case ENTITY_PROP_HERO_BYTE54:
    {
        u8 *heroA = *(u8 **)(*(u8 **)(owner + 0x14) + 0x200);
        u8 *heroB = *(u8 **)(*(u8 **)(owner + 0x14) + 0x204);
        if (((struct SignedId7 *)(heroA + 0x33C))->id == cmd->entity)
        {
            value = heroA[0x54];
        }
        else if (((struct SignedId7 *)(heroB + 0x33C))->id == cmd->entity)
        {
            value = heroB[0x54];
        }
        else
        {
            value = 0xFF;
        }
        break;
    }
    case ENTITY_PROP_BYTE0:
        value = *(u8 *)entity;
        break;
    case ENTITY_PROP_UNK23E:
    {
        s32 raw = ((s32)*(u16 *)(entity + 0x23E)) << 16;

        value = raw >> 24;
        if (value == 0)
        {
            value = ((raw >> 20) & 0xC) | 0x40;
        }
        break;
    }
    case ENTITY_PROP_SCREEN_X:
        entity_camera_offset((struct SceneObj *)(*(u8 **)(owner + 0x14)), cmd->entity, &value, &other);
        break;
    case ENTITY_PROP_SCREEN_Y:
        entity_camera_offset((struct SceneObj *)(*(u8 **)(owner + 0x14)), cmd->entity, &other, &value);
        break;
    case ENTITY_PROP_SPRITE_UNK23:
        value = *(u8 *)(*(u8 **)(entity + 0x294) + 0x23);
        break;
    case ENTITY_PROP_TABLE_VALUE:
        value = (u8)entry_table_value((struct PairObj *)(*(u8 **)(owner + 0x14)), cmd->entity);
        break;
    case ENTITY_PROP_COLLISION_MASK:
        value = obj_collision_mask((struct Obj *)(*(u8 **)(owner + 0x14)), cmd->entity);
        break;
    }
    set_var(vars, dst + 0x18, gUnk_03000FC0 + 0x38C, 0, cmd->var, value);
    return 1;
}

/* Script command: sets one of an effect slot's two rectangles (chosen by flags bit 0) from
 * the command args: slot index, flags (bit 1 scales the four values by 16), then four
 * halfwords. */
u32 set_state_rect(u32 unused0, u32 unused1, u32 *args)
{
    u8 **effect = &gEffectState;
    u32 slot = *args++;
    u8 *slotEntry = *effect + (slot * 0x2C + 0x320);
    u32 flags = *args++;
    u8 *rect = slotEntry + (((flags & 1) << 4) + 0xC);

    if (flags & 2)
    {
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
    }
    *(u16 *)rect = *args++;
    *(u16 *)(rect + 6) = *args++;
    *(u16 *)(rect + 2) = *args++;
    *(u16 *)(rect + 4) = *args;
    return 1;
}

// Script command: sets the six 16-bit values of a rectangle in effect entry `index` (44 bytes each,
// after the 0x320-byte header of gEffectState). Bit 0 of `flags` picks the second rectangle slot
// (+0x1C instead of +0xC); bit 1 means the stream gives the values in units of 16, so each one is
// shifted left by 4 first. Returns 1.
u32 set_state_rect_ext(u32 unused0, u32 unused1, u32 *args)
{
    u8 **state = &gEffectState;
    u32 index = *args++;
    u8 *entry = *state + (index * 0x2C + 0x320);
    u32 flags = *args++;
    u8 *rect = entry + (((flags & 1) << 4) + 0xC);

    if (flags & 2)
    {
        args[0] <<= 4;
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
        args[4] <<= 4;
        args[5] <<= 4;
    }
    *(u16 *)rect = *args++;
    *(u16 *)(rect + 6) = *args++;
    *(u16 *)(rect + 8) = *args++;
    *(u16 *)(rect + 2) = *args++;
    *(u16 *)(rect + 4) = *args++;
    *(u16 *)(rect + 0xA) = *args;
    return 1;
}

/* Script command: sets up one of the 16 watch entries (struct EffectWatch) at gEffectState + 0x320
 * and turns it on in the slot mask. cmds holds the entry index, then its kind, mode, expect flag,
 * delay and arg. obj, when not 0, is the object the entry watches. Always returns 1 (done). */
u32 set_state_slot(u8 *owner, u8 *obj, u8 *thread, u32 *cmds)
{
    u8 *state = gEffectState;
    struct EffectWatch *watch;

    ((struct EffectStateMask *)state)->slotMask |= 1 << *cmds;
    watch = (struct EffectWatch *)(state + (*cmds++ * 0x2C + 0x320));
    watch->kind = *cmds++;
    watch->mode = *cmds++;
    watch->expect = *cmds++;
    watch->delay = *cmds++;
    watch->arg = *cmds;
    if (obj != 0)
    {
        watch->obj = obj;
    }
    return 1;
}

/* gEffectState holds 4 script threads of EFFECT_SLOT_SIZE bytes; their u16 flags sit at +0xA0 */
#define SCRIPT_THREAD_RUNNING    0x0001 /* the thread is executing its script */
#define SCRIPT_THREAD_WAIT_TIMER 0x0010 /* waits until its countdown at +0x9C reaches 0 */
#define SCRIPT_THREAD_WAIT_OWNER 0x0100 /* waits until the owner's sprites have no pending bits */
#define SCRIPT_THREAD_3_OFFSET   0x1F8  /* the fourth thread, 3 * EFFECT_SLOT_SIZE */
#define EFFECT_CUR_THREAD        0x548  /* u8: index of the thread being stepped */

void sprites_obj_step_move(struct SceneObj *obj);
u8 *decode_stream_run(u8 *rec, u32 *out, u8 *block, u8 *vars, u8 *extra, u32 kind);
struct ScriptThread;
u32 obj_command_dispatch(u8 *owner, u8 *ent, struct ScriptThread *thread, u32 *args);
u32 step_effect_slot(u8 *owner, u32 zero, u8 *record);

/* Steps script thread 3 (the fourth one in gEffectState) for one frame: updates its waits, and if
 * it is running and not waiting, runs its script commands until one yields or fails. While it
 * waits on the owner, the owner's sprites keep moving instead. */
void step_object_effects(u8 **obj)
{
  u8 *curThread = gEffectState + EFFECT_CUR_THREAD;
  u8 *thread;
  u8 *owner;
  u32 flags;
  u32 cmd[13];
  u32 done;
  step_status_1f8((struct OwnerObj **)obj);
  *curThread = 3;
  thread = gEffectState + SCRIPT_THREAD_3_OFFSET;
  flags = *((u16 *) (gEffectState + SCRIPT_THREAD_3_OFFSET + 0xA0));
  if ((flags & SCRIPT_THREAD_WAIT_OWNER) != 0)
  {
    sprites_obj_step_move((struct SceneObj *)(*((u8 **) ((*obj) + 0x14))));
    return;
  }
  if ((flags & (SCRIPT_THREAD_WAIT_TIMER | 0x4)) != 0)
  {
    return;
  }
  owner = *obj;
  {
    /* not running? */
    register u16 one asm("r1") = SCRIPT_THREAD_RUNNING;
    register u16 stopped asm("r0") = one ^ (u16)flags;
    if ((stopped & one) != 0)
    {
      return;
    }
  }
  done = (u8) step_effect_slot(owner, 0, thread);
  while (done == 0)
  {
    decode_stream_run(thread, cmd, gUnk_03000FC0, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, done);
    if (((u8) obj_command_dispatch(owner, (u8 *)0, (struct ScriptThread *)thread, cmd)) == 0)
    {
      break;
    }
    done = (u8) step_effect_slot(owner, 0, thread);
  }
}

extern const u8 gEffectStateTag[];
extern u32 gTextExtraFlagPtrs[];
extern u32 gTextCountPtrs[];
extern u32 gTextKindPtrs[];
extern u32 gTextModePtrs[];
extern u32 gTextHalfPtrs[];
/*
 * Constructor of the effect-script task (C++-style, with the task as a virtual base: self[0] points
 * to it). With inCharge set it also builds that base task (task_insert, at self + 4); then it installs
 * gTaskTemplate as the task's handler table, or, when a derived constructor owns the base, a stack
 * copy whose offset (+8) is adjusted to this subobject. It allocates and clears gEffectState (0x560
 * bytes), selects the default text tables (entry 0) in the var block, and clears the text layer
 * (gUnk_03000FCC), the slot table (gUnk_03000FC8) and gCurObj bytes 0x26-0x27.
 */
u8 *init_effect_state(u8 *self, u32 inCharge, u32 kind, u8 *data)
{
    u32 vtblCopy[4];
    u8 *baseTask;
    u8 *task;
    u8 *copy;
    u8 *taskStart;
    u8 *vars;
    u8 *curObj;
    u8 prio;

    prio = kind;
    if (inCharge != 0)
    {
        baseTask = self + 4;
        *(u8 **)self = baseTask;
        task_insert((struct ListNode *)baseTask, prio, data);
        *(const struct TaskDesc **)(baseTask + 0x18) = &gDefaultTaskDesc;
    }
    task = *(u8 **)self;
    *(u8 **)(task + 0x18) = gTaskTemplate;
    if (inCharge == 0)
    {
        *(struct TaskCopy *)vtblCopy = *(struct TaskCopy *)gTaskTemplate;
        *(u8 **)(task + 0x18) = (u8 *)vtblCopy;
        copy = (u8 *)vtblCopy;
        taskStart = task - 4;
        *(u16 *)(copy + 8) = (u16)((u32)self - (u32)taskStart + *(u16 *)(gTaskTemplate + 8));
    }

    gEffectState = heap_alloc_raw(1, 0x560, gEffectStateTag);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gEffectState, 0x560);

    /* the default text tables */
    vars = gUnk_03000FC0;
    *(u32 *)(vars + 0x55C) = gTextExtraFlagPtrs[0];
    *(u32 *)(vars + 0x560) = gTextCountPtrs[0];
    *(u32 *)(vars + 0x564) = gTextKindPtrs[0];
    *(u32 *)(vars + 0x568) = gTextModePtrs[0];
    *(u32 *)(vars + 0x56C) = gTextHalfPtrs[0];

    gUnk_03000FCC = 0;
    gUnk_03000FC8 = 0;
    curObj = gCurObj;
    curObj[0x27] = 0;
    curObj[0x26] = 0;
    return self;
}

void update_object_effects(u8 **obj)
{
    u8 *curThread;
    u8 *thread;
    u8 *owner;
    u32 cmd[13];
    u32 done;
    u8 idle;

    curThread = gEffectState + EFFECT_CUR_THREAD;
    update_object_states(obj);
    *curThread = 0;
    thread = gEffectState;
    do
    {
        if (*(u16 *)(thread + 0xA0) & SCRIPT_THREAD_WAIT_OWNER)
        {
            sprites_obj_step_move((struct SceneObj *)(*(u8 **)(*obj + 0x14)));
        }
        else if ((*(u16 *)(thread + 0xA0) & (SCRIPT_THREAD_WAIT_TIMER | 0x4)) == 0)
        {
            owner = *obj;
            idle = (*(u16 *)(thread + 0xA0) ^ SCRIPT_THREAD_RUNNING) & SCRIPT_THREAD_RUNNING;
            if (!idle)
            {
                done = (u8)step_effect_slot(owner, 0, thread);
                while (done == 0)
                {
                    decode_stream_run(thread, cmd, gUnk_03000FC0, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, done);
                    if ((u8)obj_command_dispatch(owner, (u8 *)0, (struct ScriptThread *)thread, cmd) == 0)
                    {
                        break;
                    }
                    done = (u8)step_effect_slot(owner, 0, thread);
                }
            }
        }
        (*curThread)++;
        thread += 0xA8;
    } while (*curThread <= 2);
    update_owner_objects(*obj);
    step_bobbing_offset(obj);
    advance_motion_slots(obj);
    if (*(u8 *)(*(u8 **)(gUnk_03000FCC + 4) + 0x1B2) != 0)
    {
        *(u8 *)(*(u8 **)(gUnk_03000FCC + 4) + 0x1B2) = text_layer_step((struct TextHolder *)gUnk_03000FCC);
        update_box_and_scroll(gUnk_03000FCC);
    }
}
extern const u8 gRomPaletteStatus[];
extern u8 gUnk_02000260[];

struct SlotState;
u32 text_run_layout(struct SlotState *state, void *data, u32 mode);
void draw_text_box(u8 *obj, u32 kind, s16 x, s16 y, u8 w, u8 h, u32 a, u32 attr, u32 b, u8 *text);
void cpu_fast_set(const void *src, void *dst, u32 control);
void show_text_window(u32 unused, u16 y, u8 *text, u16 width)
{
    s32 top = y;
    u16 lines = *(u16 *)gTextWidthTable;
    s32 x;
    const u8 *pal;

    if (width == 0)
    {
        width = (((text_run_layout((struct SlotState *)gUnk_03000FCC, text, 0) >> 16) & 0xFF) + 7) >> 3;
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
    cpu_fast_set(pal, gUnk_02000260, 8);
    gSys.bgPalDirty |= 0x8000;
    draw_text_box(gUnk_03000FCC, 4, x, top, width, lines, 0, 0x803, 0, text - 2);
}

u32 slot_countdown(u8 **table, u32 idx);

struct EffectSlotPos
{
    u8 filler0[8];
    s16 x;
    s16 y;
};

/*
 * Updates the four effect slots in gUnk_03000FC8. For each active slot whose follow flag is set, it
 * places the slot at the screen position of its entity, raised by the entity's height, then updates
 * the slot's bounds.
 */
void update_effect_slots(u8 **task)
{
    u8 *slot;
    s16 i;
    s32 x;
    s32 y;
    u8 idx;
    struct EffectSlotPos *pos;

    i = 0;
    slot = *(u8 **)gUnk_03000FC8;
    for (; i <= 3; i++, slot += 0x10)
    {
        if ((u8)slot_countdown((u8 **)gUnk_03000FC8, (idx = i)) != 0)
        {
            if (slot[0xE] != 0)
            {
                u8 *scene = *(u8 **)(*task + 0x14);
                u32 entityOff = slot[0xC] << 2;
                u8 *entityTable = scene + 0x28;
                u8 *entity = *(u8 **)(entityTable + entityOff);
                entity_camera_offset((struct SceneObj *)scene, slot[0xC], &x, &y);
                y = y - entity[0x283];
                pos = (struct EffectSlotPos *)slot;
                pos->x = x;
                pos->y = y;
            }
            update_slot_bounds((u8 **)gUnk_03000FC8, idx);
        }
    }
}

/* Starts effect script `script` for a task: clears gEffectState's flag bits 1 and 3-5 (+0x55A),
 * zeroes its halfwords at +0x554/+0x556/+0x558 and sets the counter at +0x549 to 16, applies the
 * key filter to the task's scene, restarts each of the scene's members on its own script (member +0x58,
 * script pointer at +0x228), calls the task's virtual hook (vtable +8: this offset, +0xC: function)
 * and finally starts `script` in gEffectState. */
void start_effect(u8 **task, u32 script)
{
    u8 *scene;
    u8 **member;
    s16 left;
    u8 *vtbl;

    ((s8 *)gEffectState)[0x55A] &= ~0x02;
    ((s8 *)gEffectState)[0x55A] &= ~0x38;
    {
        u8 *state = gEffectState;
        *(u16 *)(state + 0x558) = 0;
        *(u16 *)(state + 0x556) = 0;
        *(u16 *)(state + 0x554) = 0;
        state[0x549] = 0x10;
    }
    ((void (*)(u8 *))apply_key_filter)(*(u8 **)(*task + 0x14)); /* called without its key mask */
    scene = *(u8 **)(*task + 0x14);
    left = scene[0x10B]; /* member count */
    member = (u8 **)(scene + 0x28);
    if (left != 0)
    {
        do
        {
            reset_obj_params_b(*task + 0x1C, (struct ScriptObj *)(*member + 0x58), *(u32 *)(*member + 0x228), 0, 1, 0xFF);
            member++;
            left--;
        } while (left > 0);
    }
    vtbl = *(u8 **)(*task + 0x18);
    ((void (*)(u8 *))(*(u32 *)(vtbl + 0xC)))(*task + *(s16 *)(vtbl + 8));
    reset_obj_params_b(*task + 0x1C, (struct ScriptObj *)gEffectState, script, 0, 1, 0xFF);
}

/* Starts a script thread for scene member `memberIdx` of the owner's list. The thread is taken from
   the two effect threads (thread 1 only when thread 0 is busy and the bro mask allows it), the
   member's entry is flagged active, its stage or varArg is stored in the thread's variables, and
   the thread is started on `script`. */
void register_effect_entry(u32 *owner, u8 memberIdx, u32 script, u8 stage, u8 varArg, u8 stageMask, u16 scriptId)
{
    u8 *entry;
    u32 startArgs[2];
    u8 *state;
    s32 thread;
    u16 zero;
    u16 flags;

    entry = *(u8 **)(*(u8 **)(*owner + 0x14) + memberIdx * 4 + 0x28);
    startArgs[0] = 2;
    startArgs[1] = script;
    state = gEffectState;
    thread = 0;
    if (((struct EffectState *)state)->busy148 & 1)
    {
        if (((struct EffectState *)state)->busy1F0 & 1)
        {
            return;
        }
        if ((((struct EffectState *)state)->broMask & 1) == 0)
        {
            return;
        }
        thread = 1;
    }
    ((struct EffectState *)state)->threadMask |= 1 << thread;
    ((struct EffectState *)state)->member[thread] = memberIdx;
    zero = 0;
    ((struct EffectState *)gEffectState)->memberByte2[thread] = entry[2];
    flags = 0x80 | *(u16 *)(entry + 0xF8);
    *(u16 *)(entry + 0xF8) = flags;
    *(u16 *)(entry + 0x244) = zero;
    *(u16 *)(entry + 0x242) = zero;
    if (varArg != 0)
    {
        set_var(gEffectState + 0x4B0, 0, gUnk_03000FC0 + 0x38C, 0, 0x31, varArg + 7);
    }
    else
    {
        if ((((u32)entry[0x20C] << 27) >> 31) & stageMask)
        {
            obj_set_stage((struct FieldObj *)entry, stage);
        }
        set_var(gEffectState + 0x4B0, 0, gUnk_03000FC0 + 0x38C, 0, 0x31, stage);
    }
    set_var(gEffectState + 0x4B0, 0, gUnk_03000FC0 + 0x38C, 0, 0x2F, memberIdx);
    register_effect_slot((u8 *)(*owner), (u32)(gEffectState + 0xA8), startArgs);
    ((struct EffectState *)gEffectState)->scriptId = scriptId;
}

/* Sets BG0 up as the text layer: zeroes its scroll, points BG0CNT at the given screen and
   character blocks (VRAM offsets), creates the text object (gUnk_03000FCC) on those tiles, fills
   the VRAM map and a new 0x800-byte map buffer (gEffectState + 0x4AC) with tile 0x180, clears the
   first tile and hands everything to flags_vars_setup_bg_layer. */
void update_setup_bg_layer(u32 unused, u16 screenOfs, u16 charOfs)
{
    u8 *state = gEffectState;
    u32 screen = screenOfs;
    u32 chars = charOfs;
    u16 *reg = gUnk_02000010; /* BG0HOFS shadow */
    u8 *mapBuf;
    u32 zero = 0;

    *reg = zero;
    reg++;
    *reg = zero; /* BG0VOFS */
    reg -= 5;
    /* BG0CNT shadow: screen base block in bits 8-12, character base block in bits 2-3 */
    *reg = (((screen >> 11) & 0x1F) << 8) | (((chars >> 14) & 3) << 2);
    gUnk_03000FCC = (u8 *)init_text_obj(heap_alloc2(8, 0, gBgLayerTag, zero), 0x06000020 + chars, 0x4AE0, 6);
    ((void (*)(u32, void *, u32))gMemRoutines)(0x01800180, (void *)(0x06000000 + screen), 0x800);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(0x06000000 + chars), 0x20);
    mapBuf = heap_alloc_raw(1, 0x800, gBgBufferTag);
    *(u8 **)(gEffectState + 0x4AC) = mapBuf;
    ((void (*)(u32, void *, u32))gMemRoutines)(0x01800180, mapBuf, 0x800);
    flags_vars_setup_bg_layer((struct TextHolder *)gUnk_03000FCC, 0, 0xF, (u32)(*(u8 **)(gEffectState + 0x4AC)), 2, 0x180, (u32)(state + 0x540), (u32)(state + 0x538), (u32)(state + 0x528));
}

void cpu_set(const void *src, void *dst, u32 ctl);
/* CpuSet control: fill `count` halfwords with the value at src (bit 24: fixed source). */
#define CPU_SET_FILL_16(count) (0x01000000 | (count))

#define EFFECT_SLOT_SIZE 0xA8 /* gEffectState holds 3 effect-script slots of this size */

/* Clears the effect-script state for a new run: the three script slots (the loop's fourth pass only
   steps past them), the halfword at +0x544, 8 bytes of the var block at +0x38C and its 16 halfwords
   at +0x53C, the counters at +0x549/+0x54A/+0x550, flags 0x55A bits 0 and 6-7, and bits 5-6 of
   0x55B and of 0x55F (the screen shake's mode, BobbingState.mode). */
void reset_effect_state(void *effect)
{
    u8 *slot = gEffectState;
    s16 i;
    vu16 zero;

    for (i = 0; i <= 3; i++)
    {
        if (i != 3)
        {
            ((void (*)(u32, void *, u32))gMemRoutines)(0, slot, EFFECT_SLOT_SIZE);
        }
        slot += EFFECT_SLOT_SIZE;
    }
    zero = 0;
    cpu_set((void *)&zero, gEffectState + 0x544, CPU_SET_FILL_16(1));
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gUnk_03000FC0 + 0x38C, 8);
    zero = 0;
    cpu_set((void *)&zero, gUnk_03000FC0 + 0x53C, CPU_SET_FILL_16(0x10));
    ((s8 *)gEffectState)[0x55A] &= ~0x01;
    ((s8 *)gEffectState)[0x55A] &= 0x3F;
    {
        u8 *state = gEffectState;
        *(u32 *)(state + 0x550) = 0;
        *(u16 *)(state + 0x54A) = 0;
        state[0x549] = 0;
    }
    ((s8 *)gEffectState)[0x55B] &= ~0x60;
    ((s8 *)gEffectState)[0x55F] &= ~0x60;
}

#define BOB_MODE_SETTLE 1 /* stop once the offset is back within one step of 0 */

/* The byte at gEffectState+0x55F, holding BobbingState.mode. */
struct BobbingModeByte
{
    u8 low5 : 5;
    u8 mode : 2;
    u8 high : 1;
};

/* Shake offsets of the scene (the object at *task + 0x14). */
struct BobOffsets
{
    u8 filler0[0x12E];
    s16 x;
    s16 y;
};

/* Updates the effect threads and the task's objects: clears the flags whose conditions no longer
   hold, ticks their timers and sub-states, and once the watch delay runs out, fires each armed
   watch whose handler reports its condition as met. */
void update_object_states(u8 **task)
{
    s16 i = 3;
    u8 *thread = gEffectState;
    u16 *thread_flags = (u16 *)(thread + 0xA0);
    u8 *list;
    u8 **obj_slot;
    u8 *obj_thread;
    u8 *state;
    u8 *watch_slot;
    struct EffectWatch *watch;
    u32 mask;
    u8 *obj;
    u32 delay;

    for (; i > 0; i--, thread_flags += 0xA8 / 2, thread += 0xA8)
    {
        if ((*thread_flags & 0x100) && (u8)obj_has_pending_bits((struct SceneObj *)(*(u8 **)(*task + 0x14))) == 0)
            *thread_flags ^= 0x100;
        if (*thread_flags & 0x10)
            tick_obj_timer(*task + 0x1C, (struct ScriptObj *)thread);
    }

    list = *(u8 **)(*task + 0x14);
    i = list[0x10B];
    obj_slot = (u8 **)(list + 0x28);
    for (; i > 0; i--, obj_slot++)
    {
        obj_thread = *obj_slot + 0x58;
        if ((*(u16 *)(obj_thread + 0xA0) & 0x84) == 0)
        {
            if ((*(u16 *)(obj_thread + 0xA0) & 2) && (u8)obj_flags_2b5_07_set((struct FieldObj *)(*obj_slot)) == 0)
                *(u16 *)(obj_thread + 0xA0) ^= 2;
            if ((*(u16 *)(obj_thread + 0xA0) & 0x40) && (u8)flag_2b5_bit3((struct FieldObj *)(*obj_slot)) == 0)
                *(u16 *)(obj_thread + 0xA0) ^= 0x40;
            if (*(u16 *)(obj_thread + 0xA0) & 0x20)
                update_obj_sub_state(*task, (struct ObjSubState *)(*obj_slot), (struct ScriptObj *)obj_thread);
            if ((*(u16 *)(obj_thread + 0xA0) & 0x100) && (u8)obj_has_pending_bits((struct SceneObj *)(*(u8 **)(*task + 0x14))) == 0)
                *(u16 *)(obj_thread + 0xA0) ^= 0x100;
            if (*(u16 *)(obj_thread + 0xA0) & 0x10)
                tick_obj_timer(*task + 0x1C, (struct ScriptObj *)obj_thread);
        }
    }

    state = gEffectState;
    delay = state[0x549];
    if ((s8)delay != 0)
    {
        state[0x549] = delay - 1;
        return;
    }
    watch_slot = state + 0x320;
    mask = *(u16 *)(state + 0x54A);
    for (i = 0; mask != 0; i++)
    {
        if (mask & 1)
        {
            watch = (struct EffectWatch *)watch_slot;
            obj = watch->obj;
            if (obj == NULL || (obj[0x20E] & 0x38) != 0x18 || (obj[0x33C] & 7) == 1)
            {
                if (watch->delay != 0)
                {
                    watch->delay--;
                }
                else if ((u8)gKindHandlerTable[watch->kind](*(u8 **)(*task + 0x14), (struct EffectWatch *)watch_slot) == watch->expect
                         && (obj == NULL || ((obj[0x1D6] & 2) == 0 && (obj[0x20C] & 1))))
                {
                    set_obj_mode(*task, obj, watch->mode, watch->arg);
                    *(u16 *)(gEffectState + 0x54A) &= ~(1 << i);
                    *(u16 *)(obj + 0xF8) &= 0xF3FF;
                }
            }
        }
        mask >>= 1;
        watch_slot += sizeof(struct EffectWatch);
    }
}

/* Advance the screen shake by one frame: move the scene's x (or y) offset by step, bounce it
 * back at +-amp (counting the swings down), and in BOB_MODE_SETTLE end the shake once the
 * offset is within one step of 0. */
void step_bobbing_offset(u8 **task)
{
    u16 edge;
    u16 magnitude;
    s16 *offset;
    s16 value;

    if (((struct BobbingState *)gEffectState)->count == 0 && ((struct BobbingState *)gEffectState)->mode == 0)
        return;
    if (((struct BobbingState *)gEffectState)->useAlt)
        offset = &(*(struct BobOffsets **)(*task + 0x14))->y;
    else
        offset = &(*(struct BobOffsets **)(*task + 0x14))->x;
    *offset += ((struct BobbingState *)gEffectState)->step;
    if (*offset >= 0)
    {
        magnitude = *offset;
        edge = ((struct BobbingState *)gEffectState)->amp;
    }
    else
    {
        magnitude = -*offset;
        edge = -((struct BobbingState *)gEffectState)->amp;
    }
    if ((s16)magnitude >= ((struct BobbingState *)gEffectState)->amp)
    {
        if (((struct BobbingState *)gEffectState)->count != 0)
        {
            if (--((struct BobbingState *)gEffectState)->count == 0)
            {
                ((struct BobbingState *)gEffectState)->mode = BOB_MODE_SETTLE;
            }
        }
        do
        {
            *offset = edge;
        } while (0);
        ((struct BobbingState *)gEffectState)->step *= -1;
    }
    /* the same variable holds the offset of the mode byte */
    edge = 0x55F;
    if (((struct BobbingModeByte *)&gEffectState[edge])->mode == BOB_MODE_SETTLE)
    {
        edge = ((struct BobbingState *)gEffectState)->step;
        magnitude = *offset;
        value = *offset;
        if (value < 0)
            magnitude = value * -1;
        if ((s16)edge < 0)
            edge = (s16)edge * -1;
        if ((s16)magnitude - (s16)edge <= 0)
        {
            (*(struct BobOffsets **)(*task + 0x14))->y = 0;
            (*(struct BobOffsets **)(*task + 0x14))->x = 0;
            ((struct BobbingState *)*(u8 *volatile *)&gEffectState)->mode = 0;
        }
    }
}


/*
 * Moves each running motion slot one step toward its target, axis by axis, stopping
 * at it. Slots 1 and 2 move the owner's objects (list + 0x304) by the whole pixels
 * moved since their base; a slot that has reached its target on both axes stops.
 */
void advance_motion_slots(u8 **task)
{
    struct MotionSlot *slot;
    s32 i;
    s16 arrived;
    s32 pixelMask;
    s32 running;

    slot = (struct MotionSlot *)(gEffectState + 0x2A0);
    i = 0;
    pixelMask = ~0xFF;
    for (; i <= 3; slot++, i++)
    {
        running = ((u32)gEffectState[0x55B] << 27) >> 28;   /* bits 1-4 */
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
                if (((s32)slot->xLim << 8) <= slot->x)
                {
                    slot->x = (s32)slot->xLim << 8;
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
                if (((s32)slot->xLim << 8) >= slot->x)
                {
                    slot->x = (s32)slot->xLim << 8;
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
                if (((s32)slot->yLim << 8) <= slot->y)
                {
                    slot->y = (s32)slot->yLim << 8;
                    arrived = (s16)(arrived | 2);
                }
            }
            else
            {
                if (slot->yBase - slot->y > 0xFF)
                {
                    slot->yBase = slot->y & pixelMask;
                }
                slot->y = slot->y + slot->vy;
                if (((s32)slot->yLim << 8) >= slot->y)
                {
                    slot->y = (s32)slot->yLim << 8;
                    arrived = (s16)(arrived | 2);
                }
            }
            switch (i)
            {
            case 1:
            case 2:
            {
                u8 *list = *(u8 **)(*task + 0x14);
                u32 obj = *(u32 *)(list + 0x304);
                u8 kind = i - 1;
                s32 dx = slot->x - slot->xBase;
                s32 dy;
                s32 dxPixels;
                s32 dyPixels;
                if (dx < 0)
                {
                    dx += 0xFF;
                }
                dxPixels = ((s32)((u32)dx << 8)) >> 16;   /* (s16)(dx / 0x100) */
                dy = slot->y - slot->yBase;
                if (dy < 0)
                {
                    dy += 0xFF;
                }
                dyPixels = ((s32)((u32)dy << 8)) >> 16;
                offset_obj_pos_by_mode((struct TrackObj *)obj, kind, dxPixels, dyPixels);
            }
            }
            if (arrived == 3)
            {
                /* clear this slot's running bit */
                s32 bits = gEffectState[0x55B];
                s32 slots = ((u32)bits << 27) >> 28;
                s32 left = slots & ~(1 << i);
                s32 field = left << 1;
                gEffectState[0x55B] = (bits & ~0x1E) | field;
            }
        }
    }
}

/* Frees what init_effect_state allocated: the buffer at gEffectState + 0x4AC, then the text layer
   (gUnk_03000FCC) and the effect slot table (gUnk_03000FC8), clearing each pointer after freeing it. */
void free_effect_state(void *p)
{
    heap_free(*(u8 **)(gEffectState + 0x4AC));
    *(u32 *)(gEffectState + 0x4AC) = 0;
    if (gUnk_03000FCC != 0)
    {
        release_obj_parts(gUnk_03000FCC, 3);
        gUnk_03000FCC = 0;
    }
    if (gUnk_03000FC8 != 0)
    {
        free_ptr_pair((void **)gUnk_03000FC8, 3);
        gUnk_03000FC8 = 0;
    }
}

/* Sets up the effect pool of the current object: stores value at +0x20, the
   mode bits at +0x28, and allocates the pool's slot table into gUnk_03000FC8. */
void init_effect_pool(u32 unused, u16 value, u8 flags)
{
    u8 *pool = gCurObj;

    *(u16 *)(pool + 0x20) = value;
    ((struct EffectPoolBits *)(pool + 0x28))->mode = flags;
    gUnk_03000FC8 = init_slot_table(heap_alloc2(4, 0, gEffectPoolTag, 0));
}

/* Applies the pending flags of entry idx of owner's object table (flags at +0xF8): 0x02 finishes the
 * object's move step, 0x40 stops its motion, 0x20 applies its state. Then its state block (+0x58) is
 * reset with arg. */
void unknown_thumb_080f0a54(u8 **owner, u8 idx, u32 arg)
{
    u8 *table = *(u8 **)(*owner + 0x14);
    u8 *obj = *(u8 **)(table + idx * 4 + 0x28);
    u8 *state = obj + 0x58;
    u16 *flags = (u16 *)(obj + 0xF8);

    if (*flags & 2)
    {
        obj_finish_move_step((struct FieldObj *)obj);
    }
    if (*flags & 0x40)
    {
        obj_stop_motion((struct FieldObj *)obj);
    }
    if (*flags & 0x20)
    {
        obj_apply_state_a((struct FieldObj *)obj);
    }
    reset_obj_params_b(*owner + 0x1C, (struct ScriptObj *)state, arg, 0, 1, 0xFF);
}

/* Offsets into gEffectState used by start_effect_slot */
#define EFFECT_THREAD_FLAGS(n)   ((n) * EFFECT_SLOT_SIZE + 0xA0) /* u16 flags of script thread n */
#define EFFECT_SCRIPT_VARS       0x4B0 /* the effect scripts' variable block */
#define EFFECT_SCRIPT_ID         0x54C /* u16: id of the last started script (cmd_copy_if_equal tests it) */
#define EFFECT_FLAGS_55A         0x55A /* u8: bit 0 lets thread 2 take a script when thread 1 is busy */
#define EFFECT_VAR_START_ARG     0x2F  /* script variable that receives the start argument */
#define START_THREAD_1_OR_2      2     /* register_effect_slot kind: thread 1, else thread 2 */

/* Starts effect script `script` on effect thread 1 (thread 2 if 1 is busy and 0x55A bit 0 allows it),
 * after putting `arg` in script variable 0x2F; records `scriptId` at +0x54C. Does nothing if no
 * thread can take it. */
void start_effect_slot(u32 *owner, u32 script, u8 arg, u16 scriptId)
{
    u8 **pstate = &gEffectState;
    u8 *state = *pstate;
    u32 startArgs[2];

    if (*(u16 *)(state + EFFECT_THREAD_FLAGS(1)) & SCRIPT_THREAD_RUNNING)
    {
        if (*(u16 *)(state + EFFECT_THREAD_FLAGS(2)) & SCRIPT_THREAD_RUNNING)
        {
            return;
        }
        if ((*(u8 *)(state + EFFECT_FLAGS_55A) & 1) == 0)
        {
            return;
        }
    }
    startArgs[0] = START_THREAD_1_OR_2;
    startArgs[1] = script;
    set_var(state + EFFECT_SCRIPT_VARS, 0, gUnk_03000FC0 + 0x38C, 0, EFFECT_VAR_START_ARG, arg);
    register_effect_slot((u8 *)(*owner), (u32)(*pstate + EFFECT_SLOT_SIZE), startArgs);
    *(u16 *)(*pstate + EFFECT_SCRIPT_ID) = scriptId;
}

/* Clears the background layer's slot rectangle 4 of the text holder (gUnk_03000FCC), then copies
   the map rectangles selected by mask 0x10 into it. */
void refresh_bg_layer(u32 arg)
{
    clear_slot_rect(gUnk_03000FCC, 4);
    copy_map_rects(gUnk_03000FCC, 0x10);
}

void teardown_effect_task(u8 *handle, u32 flags)
{
    /* Stops an effect task. Its record's task pointer (+0x18) goes to the template, or with flags == 0
       to a private copy whose offset points back at handle. Closes the text window and frees the
       effect state. Bit 1 of flags removes the owner's task; bit 0 frees handle. */
    u8 *record = *(u8 **)handle;
    u32 localTask[4];
    u8 *owner;
    u8 *base;
    u8 *dst;

    *(u8 **)(record + 0x18) = gTaskTemplate;
    if (flags == 0)
    {
        *(struct TaskCopy *)localTask = *(struct TaskCopy *)gTaskTemplate;
        *(u8 **)(record + 0x18) = (u8 *)localTask;
        dst = (u8 *)localTask;
        base = record - 4;
        *(u16 *)(dst + 8) = (u16)((u32)handle - (u32)base + *(u16 *)(gTaskTemplate + 8));
    }

    text_window_close();
    heap_free(gEffectState);
    if (flags & 2)
    {
        owner = *(u8 **)handle;
        *(const struct TaskDesc **)(owner + 0x18) = &gDefaultTaskDesc;
        task_remove((struct ListNode *)owner, 0);
    }
    if (flags & 1)
    {
        heap_free_b(handle);
    }
}

struct Bit2Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 rest : 5;
};

void obj_reinit(void *list, u16 id, u32 flag, u8 b, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v, ByteArg f);

/* Parameter block of the reinit script commands. flags: bit 0 is obj_reinit's flag, bit 1 its keep argument. */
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


struct ObjEntry
{
    u8 filler0[0x25C];
    u32 unk25C;
};

extern const struct TaskDesc gTaskDescA;
extern void *gUnk_03000FD4;


struct FieldObj;
u32 object_mode_check(struct SceneObj *obj);
void set_scene_loaded(struct SceneObj *obj);
void set_scene_flag_20(struct SceneObj *obj);
u32 obj_set_move_params(struct FieldObj *obj, u32 mode, s32 angle, s32 dir, s32 stepOrFrames);
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, s32 drawArgB, s32 blockMaskLo, s32 blockMaskHi);
void obj_set_motion_a_08046AA4(void *obj, u32 a, u32 b, s32 c, u32 d);
void obj_set_motion_b(void *obj, u32 a, u32 b, s32 c, u32 d);
void obj_set_move(struct FieldObj *obj, u32 mode, u32 value);
void obj_set_limit(struct FieldObj *obj, s32 limit);
void obj_set_or_add_pos(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 copyPos, u32 addOffset);
void camera_track_entity(struct SceneObj *obj, s32 idx, u32 snap);

#define SCENE_CAMERA_FLAGS 0xF8  /* u8: bit 6 (SCENE_CAMERA_FOLLOW) makes the camera follow an entity */
#define SCENE_CAMERA_FOLLOW 0x40
#define SCENE_CAMERA_TARGET 0xFA /* u16: bits 5-9 are the index of the entity the camera follows */
#define ENTITY_LIST_INDEX 0x54   /* u8: the entity's index in its owner's list */

/* Arguments of place_object_scaled's script command. */
struct PlaceArgs
{
    s32 inTiles;   /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unk10;
    s32 warp;      /* obj_set_or_add_pos's copy flag: the position becomes the object's base too */
    s32 relative;  /* add to the object's position instead of setting it */
};
void set_half_23e(struct FieldObj *obj, s16 speed);
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed);
void object_setup_wipe(struct SceneObj *obj, u32 mode, u32 duration, s32 x, s32 y);

typedef u32 (*KindHandler)(struct ObjList *list, void *slot);
struct EffectWatch;
extern u8 gUnk_03000DD0[];
extern const u8 gLayer3Table[];

void obj_clear_flags_2b5_30(struct FieldObj *obj);
void obj_clear_flags_2b5_c0(struct FieldObj *obj);
void obj_clear_flags_2b6_30(struct FieldObj *obj);
u8 obj_flags_2b5_30_set(struct FieldObj *obj);
u8 obj_flags_2b5_c0_set(struct FieldObj *obj);
u8 obj_flags_2b6_30_set(struct FieldObj *obj);

/* One frame of the effect thread at gEffectState + 0x1f8: drops its 0x100 wait flag once the owner's list has no pending bits, and counts its wait timer down while the 0x10 flag is set. */
void step_status_1f8(struct OwnerObj **self)
{
    u8 *effectState = gEffectState;
    u8 *thread = effectState + 0x1f8;
    u16 *threadFlags = (u16 *)(thread + 0xa0);
    if ((*threadFlags & 0x100) && (u8)obj_has_pending_bits((struct SceneObj *)(*self)->list) == 0)
        *threadFlags ^= 0x100;
    if (*(u16 *)(thread + 0xa0) & 0x10)
        tick_obj_timer((u8 *)*self + 0x1c, (struct ScriptObj *)thread);
}

/* Releases a task slot. The node in the slot first takes descriptor A. When flags is 0 it gets a stack copy
   of that descriptor instead, with its 16-bit offset field (index 4) rebased to the slot. flags & 2 points the
   node at the default descriptor and removes the task; flags & 1 frees the slot's memory. */
void task_slot_release(u8 *slot, u32 flags)
{
    struct TaskNode *node = *(struct TaskNode **)slot;
    node->desc = (void *)&gTaskDescA;
    if (flags == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        node->desc = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)node - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    if (flags & 2)
    {
        (*(struct TaskNode **)slot)->desc = (void *)&gDefaultTaskDesc;
        task_remove((struct ListNode *)(*(struct TaskNode **)slot), 0);
    }
    if (flags & 1)
        heap_free_b(slot);
}

/* Attaches a task to a slot. With attach != 0 the slot holds a new node inside its own memory, linked to the
 * task list with the given kind and data. Either way the node takes descriptor A; without attach it gets a
 * stack copy of that descriptor, with its 16-bit offset field (index 4) rebased to the slot. Remembers the
 * slot in gUnk_03000FD4 and returns it. */
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, u8 *data)
{
    u8 kind_byte = kind;
    if (attach != 0)
    {
        struct TaskNode *node = (struct TaskNode *)(slot + 4);
        *(struct TaskNode **)slot = node;
        task_insert((struct ListNode *)node, kind_byte, data);
        node->desc = (void *)&gDefaultTaskDesc;
    }
    (*(struct TaskNode **)slot)->desc = (void *)&gTaskDescA;
    if (attach == 0)
    {
        struct TaskDesc local_desc = gTaskDescA;
        u16 *desc_words;
        u8 *node_base;
        (*(struct TaskNode **)slot)->desc = &local_desc;
        desc_words = (u16 *)&local_desc;
        node_base = (u8 *)*(struct TaskNode **)slot - 4;
        desc_words[4] = (slot - node_base + gTaskDescA.thisOffset);
    }
    gUnk_03000FD4 = slot;
    return slot;
}

/* Marks the record's move as running: sets REC_MOVE_RUNNING (0x02) in the flags at +0xA0. Called when a script command starts a move. */
void set_flag_a0_2(void *owner, void *ent, u8 *rec, u32 unused)
{
    struct { u8 pad[0xA0]; u16 flags; } *obj = (void *)rec;
    obj->flags |= 2;
}

/* Stores value into the effect state's slot at +0x480 (when nonzero), calls the kind handler that
   block[0] selects with the owner's list and that slot, and if the handler's low byte equals
   block[1], writes block[2] to *dst. Always returns 1. */
u32 dispatch_kind_handler(struct OwnerObj *owner, u32 value, u32 *dst, u32 *block)
{
    u32 *slot = (u32 *)(gEffectState + 0x480);
    KindHandler *table;
    u32 result;
    if (value != 0)
        *slot = value;
    table = (KindHandler *)gKindHandlerTable;
    result = table[block[0]](owner->list, slot);
    if ((u8)result == block[1])
        *dst = block[2];
    return 1;
}

/* Script command: when the first argument is 0, clears the bit named by the second argument in the
 * effect state's flag halfword at +0x54A. The owner, entity and thread parameters are unused. Always returns 1. */
u32 clear_effect_bit_54a(void *owner, void *ent, void *thread, u32 *args)
{
    u32 flag = *args++;
    if (flag == 0)
    {
        u16 *flags = (u16 *)((u8 *)gEffectState + 0x54A);
        u32 mask = 1 << *args;
        *flags &= ~mask;
    }
    return 1;
}

/* Script command: sets up one 44-byte effect record in gEffectState (records start at +0x320).
 * The first arg picks the record; the flags arg says where its entry goes. Flag bit 0 picks the
 * slot (+12 or +28) that takes the entry id. Flag bit 1 looks the id up in the owner's list:
 * an id at or past the list's entry count is stored as 255 and its low bit goes into the
 * record's byte 11 (bit 1). Without bit 1 the record points straight at list entry `index`. */
u32 setup_effect_record(struct OwnerObj *owner, void *unused, s32 *args)
{
    struct OwnerObj *self = owner;
    register s32 *cursor asm("r3") = args;
    u8 **state = &gEffectState;
    s32 offset = *cursor++ * 44 + 800;
    u8 *baseState = *state;
    u8 *record = baseState + offset;
    u32 flags = *cursor++;
    u32 one = 1;
    u8 *slot = record + ((flags & one) * 16 + 12);

    if (flags & 2)
    {
        u8 *listBytes = (u8 *)self->list;
        u32 countOffset = 0x10B;
        u8 *countByte = listBytes + countOffset;
        register s32 entryId asm("r0") = *cursor;
        if (entryId >= *countByte)
        {
            u32 newBits;
            u32 oldBits;
            register u32 updated asm("r0");
            entryId &= one;
            newBits = entryId << 1;
            oldBits = record[11];
            updated = -3;
            updated &= oldBits;
            updated |= newBits;
            record[11] = updated;
            entryId = 255;
        }
        slot[12] = entryId;
    }
    else
    {
        s32 index = *cursor;
        *(void **)record = ((struct ObjList *)((u8 *)self->list + index * 4))->entries[0];
    }
    return 1;
}

/* VM command helper: stores into the script variable named by the halfword args[0] (in the global
   variable block gUnk_03000FC0 + 0x38C) through the thread's variable slot at dst + 0x18, taking the
   value from the owner's list (+0x11E). Returns 1. */
u32 set_var_from_halfwords(struct OwnerObj *owner, u8 *dst, s16 *args, u8 *value)
{
    u8 *target = dst + 0x18;
    u8 *vars = gUnk_03000FC0 + 0x38C;
    set_var(value, target, vars, (u8 *)0, args[0], *(u16 *)((u8 *)owner->list + 0x11E));
    return 1;
}

/* VM command 181: stores the map tile at the point (args[2], args[3]) of the owner's tile table
   in variable args[0]. The point is shifted down 4 bits first when args[1] is set. `state` is the
   effect state that set_var works on. */
u32 set_var_from_point(struct OwnerObj *owner, u8 *thread, s32 *args, u8 *state)
{
    u8 *vars;
    void *tile;
    u8 *slot;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = (void *)tile_ptr_at(owner->list->table304, ((s16 *)args)[4], ((s16 *)args)[6]);
    slot = thread + 0x18;
    vars = gUnk_03000FC0 + 0x38C;
    set_var(state, slot, vars, (u8 *)0, ((s16 *)args)[0], (u32)tile);
    return 1;
}

struct ObjPos
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
};

/* Script command args for cmd_set_var_direction: from and to are entry indexes in the owner's list. */
struct VarDirCmd
{
    s16 var;
    u16 unk2;
    u32 flag;
    u32 from;
    u32 to;
};

/* Stores the octant of the line from entry cmd->from to entry cmd->to (both in the owner's list) in
 * the save variable cmd->var, through set_var at var_mid. The octant is only computed when cmd->flag is 0. */
u32 cmd_set_var_direction(struct OwnerObj *owner, u8 *dst, struct VarDirCmd *cmd, u8 *var_mid)
{
    struct ObjPos *from = (struct ObjPos *)owner->list->entries[cmd->from];
    struct ObjPos *to = (struct ObjPos *)owner->list->entries[cmd->to];
    u32 direction;
    u8 *slot;
    u8 *saveFlags;
    if (cmd->flag == 0)
    {
        direction = (u8)direction_octant((u8 *)owner + 0x1C, from->x, from->y, to->x, to->y);
    }
    slot = dst + 0x18;
    saveFlags = gUnk_03000FC0 + 0x38C;
    set_var(var_mid, slot, saveFlags, (u8 *)0, cmd->var, direction);
    return 1;
}

/* Script command: while the word at flag_ref is clear (0), runs the owner's item list
 * (process_obj_item_list). Returns 1 either way, so the script goes on. */
u32 process_list_if_idle(struct OwnerObj *owner, void *unused, u32 *flag_ref)
{
    if (*flag_ref == 0)
        process_obj_item_list((struct SceneObj *)owner->list);
    return 1;
}

/* Returns 1 when neither pair sub of the owner's list is busy (state past 12). Otherwise copies
 * record word 5 into word 0 and returns 0. */
u32 list_query_copy_word(struct OwnerObj *owner, u32 *record)
{
    u32 result;
    if ((u8)sub_0803C51C((struct PairObj *)owner->list) == 0)
    {
        result = 1;
    }
    else
    {
        record[0] = record[5];
        result = 0;
    }
    return result;
}

/* Returns 1 when the owner's list has its flag bit 0 clear (nothing to copy). Otherwise copies dst[5]
   into dst[0] and returns 0. */
u32 list_probe_copy_word(struct OwnerObj *owner, u32 *dst)
{
    u32 result;
    if ((u8)obj_flag_291_bit0((struct PairObj *)owner->list) == 0)
    {
        result = 1;
    }
    else
    {
        dst[0] = dst[5];
        result = 0;
    }
    return result;
}

/* Script command 167: runs one fc sub-command on the owner's object list. Op 0 sets the
 * sub-pair action from the next argument, op 1 resets fc, op 2 finishes it. */
u32 obj_fc_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        set_sub_pair_action((struct PairObj *)owner->list, *args, 0);
        break;
    case 1:
        reset_obj_fc((struct SceneObj *)owner->list, 0);
        break;
    case 2:
        finish_obj_fc((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Command handler: passes the command's mode to the owner's object list, except for mode 5 (which is skipped). Always returns 1. */
u32 obj_mode_notify(struct OwnerObj *owner, void *unused, u32 *cmd)
{
    u32 mode = *cmd;
    if (mode != 5)
        call_9a20_pair((struct PairObj *)owner->list, mode);
    return 1;
}

/* Script command on an owner's sub-pair list. args[0] picks the operation: 5 shifts the frames, 6 resets,
 * 7 clears, 8 probes the target at level 1, 9 applies the test level, 10 advances sub A's state, 11 sets
 * state B2; any other value is the pair mode. Returns 1. */
u32 obj_list_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    u32 mode = *args;
    switch (mode)
    {
    case 5:
        shift_sub_pair_frames((struct PairObj *)owner->list);
        break;
    case 6:
        reset_sub_pair((struct PairObj *)owner->list);
        break;
    case 7:
        clear_sub_pair((struct PairObj *)owner->list);
        break;
    case 8:
        probe_sub_pair_target((struct PairObj *)owner->list, 1);
        break;
    case 9:
        apply_test_level((struct SceneObj *)owner->list);
        break;
    case 10:
        advance_sub_a_state((struct PairObj *)owner->list);
        break;
    case 11:
        set_sub_pair_state_b2((struct PairObj *)owner->list);
        break;
    default:
        pair_set_mode((struct SceneObj *)owner->list, mode, 0);
        break;
    }
    return 1;
}

/* Runs one object mode command. Mode 0 and 1 start a pair state (0x27 or 0x2A) on the owner's list,
 * or, once the pair has left that state, copy out[5] to out[0] and finish (return 0).
 * Any other command returns 1 and leaves the thread running. */
u32 obj_mode_dispatch(struct OwnerObj *owner, u32 *out, s32 *cmd)
{
    s32 cmd_word = *cmd;
    s32 mode = (cmd_word >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (cmd_word & 1)
        {
        case 0:
            pair_start_state_27((struct PairObj *)owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if ((u8)sub_0803C4B4((struct PairObj *)owner->list) != 0)
            {
                out[0] = out[5];
                return 0;
            }
            break;
        }
        break;
    case 1:
        switch (mode & cmd_word)
        {
        case 0:
            pair_start_state_2a((struct PairObj *)owner->list);
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if ((u8)sub_0803C47C((struct PairObj *)owner->list) != 0)
            {
                out[0] = out[5];
                return 0;
            }
            break;
        }
        break;
    }
    return 1;
}

/* Script command: waits (returns 1) while the pair moves together (ObjList.unk208 bit 4). Otherwise copies
 * out[5] to out[0] and finishes (returns 0). */
u32 obj_bit4_copy_word(struct OwnerObj *owner, u32 *out)
{
    u32 result;
    if (owner->list->unk208 & 0x10)
    {
        result = 1;
    }
    else
    {
        out[0] = out[5];
        result = 0;
    }
    return result;
}

/* Script command: stores the flag at *flag (0 or 1) in bit 0 of the owner's list unk208, then finishes (returns 1). */
u32 obj_set_bit0_208(struct OwnerObj *owner, u32 unused, u32 *flag)
{
    struct ObjList *list = owner->list;
    u32 value = *flag;
    ((struct Bit0Only *)&list->unk208)->b0 = value;
    return 1;
}

// Script command 158. Checks whether the three menu queries (build_menu_list over mask 3, then
// both char_menu_list calls) all come back empty: match is 1 then, else 0. If match equals
// args[0], stores args[1] in *dst. Always returns 1.
u32 obj_status_check_copy(void *unused0, u32 *dst, u32 *args)
{
    u32 found = (u8)build_menu_list(0, 3, 0);
    u32 match;
    u32 expect;
    if (found == 0)
    {
        found = (u8)char_menu_list(0, 0, 1);
        if (found == 0)
            found = (u8)char_menu_list(1, 0, 1);
    }
    match = 0;
    if (found == 0)
        match = 1;
    expect = *args++;
    if (match == expect)
        *dst = *args;
    return 1;
}

// Script command: args[0] picks the scene flag to set on the owner's object. 0 sets the loaded flag (0x10),
// 1 sets flag 0x20. Other values do nothing. Always returns 1.
u32 scene_mode_command(struct OwnerObj *owner, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        set_scene_loaded((struct SceneObj *)owner->list);
        break;
    case 1:
        set_scene_flag_20((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Script command: args[0] is the value for the object's state12C field, except -0x20, which sets its bit 0 instead. */
u32 obj_12c_command(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 value = *args;
    if (value != -0x20)
        set_obj_12c_field((struct SceneObj *)owner->list, value);
    else
        set_obj_flags_12c_bit0((struct SceneObj *)owner->list);
    return 0;
}

/* Script command: the block's value picks the list object's fc mode. 0 or 1 sets it through
 * set_obj_fc_state; 2 runs the object's step (call_7380_for_state). Always returns 1. */
u32 obj_fc_state_command(struct OwnerObj *owner, void *unused, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case 0:
    case 1:
        set_obj_fc_state((struct SceneObj *)owner->list, mode);
        break;
    case 2:
        call_7380_for_state((struct SceneObj *)owner->list);
        break;
    }
    return 1;
}

/* Command handler: if object_mode_check() reports 1 for the owner's list, copies args[5] to args[0] and
 * returns 0; otherwise returns 1. */
u32 obj_mode_check_copy(struct OwnerObj *owner, u32 *args)
{
    u32 result;
    if ((u8)object_mode_check((struct SceneObj *)owner->list) != 1)
    {
        result = 1;
    }
    else
    {
        args[0] = args[5];
        result = 0;
    }
    return result;
}

/* Script command for set_object_mode. A nonzero block[0] picks mode 2 (else 1). block[1] is the first
 * draw argument; block[2], block[3] << 5 and block[4] << 10 pack the second one (kept to 16 bits). The
 * u16s at bytes 0x14 and 0x18 are the two block masks. */
u32 set_object_mode_block(struct OwnerObj *owner, void *unused, u32 *block)
{
    struct ObjList *list = owner->list;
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
    set_object_mode((struct SceneObj *)list, mode, drawArgA, drawArgB, ((u16 *)block)[10], ((u16 *)block)[12]);
    return 1;
}

/* Script command for set_object_mode: bit 0 of block[0] picks mode 2 (else 1), and bit 1 sets the
 * limit to 0x7FFF (else 0). block[1] is the draw argument; the u16s at byte 8 and 12 are the masks. */
u32 set_object_mode_limit(struct OwnerObj *owner, void *unused, u32 *block)
{
    u32 flags = block[0];
    u32 limitFlag = flags & 2;
    u32 modeFlag;
    u32 limit = 0;
    u32 mode;
    struct ObjList *list;
    if (limitFlag)
        limit = 0x7FFF;
    list = owner->list;
    modeFlag = flags & 1;
    mode = 1;
    if (modeFlag)
        mode = 2;
    set_object_mode((struct SceneObj *)list, mode, block[1], limit, ((u16 *)block)[4], ((u16 *)block)[6]);
    return 1;
}

/* Script command for the display: its first arg picks the display mode and limit (0-3); 4 and 5 start a
 * wipe at the entity's screen position, and any other value is used as the mode itself. */
u32 obj_display_command(struct OwnerObj *owner, void *unused, u32 *args)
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
        entity_camera_offset((struct SceneObj *)owner->list, (*(u8 **)((u8 *)owner->list + 0x200))[ENTITY_LIST_INDEX], &x, &y);
        object_setup_wipe((struct SceneObj *)owner->list, mode + 6, *args, (s16)x, (s16)(y - 16));
        return 1;
    default:
        mode = *args;
        break;
    }
    set_object_mode((struct SceneObj *)owner->list, mode, *args, limit, 0xFFFF, 0xFFFF);
    return 1;
}

/* Command handler: copies bit 0 of args[0] into bit 2 of the list's flag byte at +0xF9, unless bit 1 of args[0] is set (then nothing changes). Returns 1. */
u32 obj_set_bit2_f9(struct OwnerObj *owner, u32 unused, u32 *args)
{
    if ((((s32)*args >> 1) & 1) == 0)
    {
        ((struct Bit2Field *)((u8 *)owner->list + 0xF9))->b2 = *args & 1;
    }
    return 1;
}

/* Script command: sets the event flag of row args[0] in the current map's layer 3 change list
   (gLayer3Table, picked by map variant gUnk_03000DD0[0xA]) to the byte at args + 4. The flag is
   0x720 + the row's flags field (bits 0-14). Returns 1. */
u32 set_flag_from_row(void *unused0, void *unused1, s32 *args)
{
    const u8 *layer3Table = gLayer3Table;
    u8 *entry;
    u8 *row;
    u32 index;
    u32 flags;
    u32 flag;
    entry = (u8 *)layer3Table + (gUnk_03000DD0[0xA] << 3);
    index = args[0];
    row = *(u8 **)entry;
    flags = *(u16 *)(row + index * 20 + 0x10);
    flags = flags << 17;
    flags = flags >> 1;
    flag = flags + (0x720 << 16);
    flag = flag >> 16;
    set_flag(0, 0, flag, *((u8 *)args + 4));
    return 1;
}

/* Effect idle check: while any of the effect state's flags at 0x55E (mask 0x603F) are set, copies dst[5]
 * into dst[0] and returns 0; otherwise returns 1. */
u32 effect_idle_copy_word(void *unused, u32 *dst)
{
    if ((*(u16 *)((u8 *)gEffectState + 0x55E) & 0x603F) != 0)
    {
        dst[0] = dst[5];
        return 0;
    }
    return 1;
}

/* Sets the screen shake's mode (BobbingState.mode, bits 5-6 of the byte at gEffectState+0x55F) to
 * settle (1): the shake stops once the offset is back near 0. Returns 1. */
u32 effect_flag_55f_set(void)
{
    u8 *modeByte = gEffectState + 0x55F;
    u32 mode = *modeByte;
    mode = (mode & -0x61) | 0x20;
    *modeByte = mode;
    return 1;
}

/* Script command: sets state sprite slot args[0] of the owner's table to args[4]. */
u32 call_table_two_bytes(struct OwnerObj *owner, void *unused, u8 *args)
{
    set_state_sprite_value(owner->list->table304, args[0], args[4]);
    return 1;
}

/* Command handler: creates the state sprite for the entry whose index is the command's first byte. */
u32 call_table_byte(struct OwnerObj *owner, void *unused, u8 *args)
{
    create_state_sprite(owner->list->table304, args[0]);
    return 1;
}

/* Script command: starts map animation args[0] on the owner's table (table304). Returns 0. */
u32 call_table_half_a(struct OwnerObj *owner, void *unused, u16 *args)
{
    map_anim2_start_0805BCCC(owner->list->table304, args[0]);
    return 0;
}

/* Script command: runs layer-3 entry args[0] of the owner's table (table304). Returns 0. */
u32 call_table_half_b(struct OwnerObj *owner, void *unused, u16 *args)
{
    map_layer3_entry(owner->list->table304, args[0]);
    return 0;
}

/* Finds the motion slot in use (gEffectState's motion mask at 0x55B, bits 1-4) that moves obj (or
 * the scene's target when obj is NULL). Its value goes to dst[0] and 0 is returned; 1 when no slot
 * moves it. */
u32 find_motion_slot(void *unused, u8 *obj, u32 *dst)
{
    struct MotionSlot *slot = (struct MotionSlot *)(gEffectState + 0x2A0);
    s32 i;
    for (i = 0; i < 4; i++)
    {
        if (((s32)((u32)(gEffectState[0x55B] << 27) >> 28) >> i) & 1)
        {
            if (obj != NULL)
            {
                if (obj[ENTITY_LIST_INDEX] + 4 == slot->unk1C)
                {
                    dst[0] = dst[5];
                    return 0;
                }
            }
            else if (gEffectState[0x548] == slot->unk1C)
            {
                dst[0] = dst[5];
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
u32 start_move_to_target(struct OwnerObj *owner, u8 *thread, s32 *args)
{
    s32 x;
    s32 y;
    u32 bit;
    if (args[0] == 0)
        args[1] = (args[1] & 0x40) ? ((args[1] & 0xF) << 4) : (args[1] << 8);
    bit = ((u32)owner->list->unk208 << 29) >> 31;
    entity_camera_offset((struct SceneObj *)owner->list, bit, &x, &y);
    sprites_obj_set_move_target((struct SceneObj *)owner->list, args[0] + 1, 1, x - 0x78, y - 0x64, ((s16 *)args)[2]);
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)thread;
        fo->flags |= 0x100;
    }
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
u32 write_packed_entry(struct OwnerObj *owner, void *unused, s32 *args)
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
    record = *(u8 **)((u8 *)owner->list + 0xD4);
    *(u16 *)(record + 12) = (packed_mid_bits(mid) | packed_top_bits(top)) | (args[0] << 3) | args[0];
    return 0;
}

/* Applies a move command's argument block to the owner's object list: when block[0] is set the
 * x and y are scaled by 16, block[1] packs the move mode (bits 1-2) and the relative flag (bit 0),
 * a mode 1 speed is unpacked from block[4] (4 bits shifted by 4 when bit 6 is set, else shifted by 8),
 * and the record's flags get 0x100 so the move is picked up. */
u32 start_move_params(struct OwnerObj *owner, u8 *rec, s32 *args)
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
    sprites_obj_set_move_target((struct SceneObj *)owner->list, (flags >> 1) & 3, flags & 1,
        block[2], block[3], ((s16 *)block)[8]);
    {
        struct { u8 pad[0xA0]; u16 flags; } *fo = (void *)rec;
        fo->flags |= 0x100;
    }
    return 0;
}

/* Script command: re-initialises an object from a parameter block. Shifts the position (x, y, z) left by 8 bits, turns a w of -1 into 0, and passes the block's flags on to obj_reinit: bit 0 as its flag, bit 1 as its keep argument. Returns 0. */
u32 reinit_object_block(struct OwnerObj *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;

    block->x = block->x << 8;
    block->y = block->y << 8;
    block->z = block->z << 8;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(owner->list, block->id, (flags = block->flags) & (one = 1), block->b8, block->x, block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command: re-initialises an object from a parameter block, like reinit_object_block but with
   the position in 12-bit fixed point (z scaled by 2048 / 5). A w of -1 becomes 0. The block's flags
   bit 0 is passed as obj_reinit's flag argument and bit 1 as its last argument. Returns 0. */
u32 reinit_object_block_scaled(struct OwnerObj *owner, void *unused, struct ReinitBlock *block)
{
    s32 flags;
    s32 one;
    block->x = block->x << 12;
    block->y = block->y << 12;
    block->z = (block->z << 11) / 5;
    if (block->w == -1)
        block->w = 0;
    obj_reinit(owner->list, block->id, (flags = block->flags) & (one = 1), block->b8, block->x, block->y, block->z, 0, block->w, block->v, (u8)((flags >> 1) & one));
    return 0;
}

/* Script command 132: copies a parameter block into the entity's fields at +0x2BC..+0x2D0. Block words:
   [0] nonzero: write into the entity linked at +0x344 instead; [1] kind, where bit 0 set means the three
   words after it are shifted left 4 first; kinds 0/1 fill +0x2BC, +0x2C0 and +0x2C8, kinds 2/3 fill
   +0x2CC and +0x2D0. */
u32 store_param_block(void *unused0, u8 *ent, void *unused2, u32 *block)
{
    if (*block++ != 0)
        ent = *(u8 **)(ent + 0x344);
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
        *(u32 *)(ent + 0x2BC) = *block++;
        *(u32 *)(ent + 0x2C0) = *block++;
        *(u32 *)(ent + 0x2C8) = *block;
        break;
    case 2:
    case 3:
        *(u32 *)(ent + 0x2CC) = *block++;
        *(u32 *)(ent + 0x2D0) = *block;
        break;
    }
    return 1;
}

struct ScaledPair
{
    u8 filler0[0x30];
    u16 unk30;
    u16 unk32;
};

/* Script command: writes two values into the pair at +0x130 of an entity, each multiplied by 16 when bit 0 of
   the block's first word is set. Bit 1 of that word means: write into the entity linked at +0x344 instead. */
u32 store_scaled_pair(void *unused0, u8 *ent, void *unused2, u32 *block)
{
    u32 flags = block[0];
    u32 scale;
    register u32 mult asm("r1");
    struct ScaledPair *pair;

    if ((flags & 2) != 0)
        ent = *(u8 **)(ent + 0x344);
    scale = 1;
    flags &= 1;
    block++;
    if (flags != 0)
        scale = 0x10;
    pair = (struct ScaledPair *)(ent + 0x100);
    mult = scale;
    pair->unk30 = *block++ * mult;
    pair->unk32 = *block * mult;
    return 1;
}

/* Script command 104: clears the entity's 2b5/2b6 flags for opcodes 2, 4, 6 and 16. The test opcodes
 * (3, 5, 7, 17) check one of them: when it is set, thread[0] takes thread[5] and the command returns 0
 * (the script branches). Opcode 6 clears the 2b5 flags of both kinds (it falls through to 2). */
u32 obj_flags_command(void *owner, void *ent, u32 *thread, s32 *args)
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
            thread[0] = thread[5];
            return 0;
        }
        break;
    case 5:
        if (obj_flags_2b5_c0_set(ent))
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    case 17:
        if (obj_flags_2b6_30_set(ent))
        {
            thread[0] = thread[5];
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: starts an object move from a parameter block. Block: flags word (bit 0 set = move
 * the other way, bit 1 picks mode 1 or 2), u16 angle at +4, u16 step or frame count at +8. */
u32 set_move_params_block(void *unused0, void *obj, void *unused2, s32 *block)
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
u32 set_motion_channels(void *unused0, void *obj, void *unused2, s32 *block)
{
    s32 flags = block[0];
    if (flags & 4)
        obj_set_motion_a_08046AA4(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2], ((u16 *)block)[4]);
    flags = block[0];
    if (flags & 8)
        obj_set_motion_b(obj, ((flags >> 1) & 1) + 1, flags & 1, ((s16 *)block)[2], ((u16 *)block)[4]);
    return 1;
}

/* Script command 100. args: the entry's index in the owner's list, the bit the test expects (0 or 1), and the
 * word to store. If bit 31 of the entry's unk25C equals the expected bit, the word is stored in *dst.
 * Always returns 1 so the script goes on. */
u32 obj_top_bit_check(struct OwnerObj *owner, u32 *dst, u32 *args)
{
    u32 index = *args++;
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    struct ObjEntry *obj = *(struct ObjEntry **)(base + 0x28);
    u32 bit = (~obj->unk25C) >> 31;
    u32 expect = *args++;
    if (bit == expect)
        *dst = *args;
    return 1;
}

/* Reads a (flag, value) pair from block. When the inverted top bit of obj->unk25C equals flag, stores
 * value in *dst. Always returns 1. */
u32 obj_top_bit_store(void *unused0, struct ObjEntry *obj, u32 *dst, u32 *block)
{
    u32 topBit = (~obj->unk25C) >> 31;
    u32 flag = *block++;
    if (topBit == flag)
        *dst = *block;
    return 1;
}

/* Script command for a motion: a mode without bit 1 starts a move to block[0] and sets 0x42 in the thread's
 * flags; mode 2 sets the limit from the halfword in block; any other mode stops the object's motion.
 * Returns 1 so the script continues. */
u32 obj_motion_command(void *unused0, void *obj, void *thread, u32 *args)
{
    u32 mode = *args++;
    if ((mode & 2) == 0)
    {
        obj_set_move(obj, mode, args[0]);
        {
            u16 *thread_flags = (u16 *)((u8 *)thread + 0xA0);
            s16 bits = 0x42;
            bits |= *thread_flags;
            *thread_flags = bits;
        }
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

/* Starts a one-frame move of ent to the list entry at block[0], shifted by block[1..3] pixels. If the move
 * started, rec is marked as moving and this returns 0; otherwise it returns 1. */
u32 probe_object_entry(struct OwnerObj *owner, void *ent, void *rec, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 2, 0, (entry[3] >> 8) + block[1], (entry[4] >> 8) + block[2], (entry[5] >> 8) + block[3], 1);
    if ((u8)started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, rec, 0);
        result = 0;
    }
    return result;
}

/* Places an entity at the position of the list entry its place block names (block[0] indexes
 * owner->list->entries), at that entry's x, y and height plus its offset. If the scene camera
 * follows an entity and this one is that entity, the camera tracks it. */
u32 place_object_track(struct OwnerObj *owner, void *entity, void *unused2, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    obj_set_or_add_pos(entity, entry[3], entry[4], entry[5] + entry[6], 1, 0);
    {
        u32 cur = (u32)owner->list;
        if (*(u8 *)(cur + SCENE_CAMERA_FLAGS) & SCENE_CAMERA_FOLLOW)
        {
            u32 half = *(u16 *)(cur + SCENE_CAMERA_TARGET);
            u32 field = (half << 22) >> 27;
            if (field == *((u8 *)entity + ENTITY_LIST_INDEX))
                camera_track_entity((void *)cur, field, 0);
        }
    }
    return 0;
}

/* Places an object from a script block (struct PlaceArgs). A nonzero inTiles means x, y and z
 * are in 16-pixel tiles, converted to 1/256-pixel positions; with the tile-centre flag clear,
 * the position lands on the centre of its tile. If the object is the camera's target and the
 * block says so (warp), the camera moves to it at once. */
u32 place_object_scaled(struct OwnerObj *owner, u8 *obj, void *unused2, s32 *block)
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
    obj_set_or_add_pos((struct FieldObj *)obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (*((u8 *)owner->list + 0xF8) & 0x40)
    {
        u32 field = ((u32)*(u16 *)((u8 *)owner->list + 0xFA) << 22) >> 27;
        if (field == *(obj + ENTITY_LIST_INDEX))
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_track_entity((struct SceneObj *)owner->list, *(obj + ENTITY_LIST_INDEX), 0);
    return 0;
}

/* Starts a move of ent to the list entry at block[0], to that entry's x, y and height in pixels (no
 * offset). If the move started, rec is marked as moving and this returns 0; otherwise it returns 1. */
u32 probe_object_entry_plain(struct OwnerObj *owner, void *ent, void *rec, s32 *block)
{
    u32 index = block[0];
    u32 list = (u32)owner->list;
    u32 base = index * 4 + list;
    s32 *entry = *(s32 **)(base + 0x28);
    u32 result;
    u32 started = contacts_obj_start_move(ent, 1, 0, entry[3] >> 8, entry[4] >> 8, entry[5] >> 8, 0);
    if ((u8)started == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, ent, rec, 0);
        result = 0;
    }
    return result;
}

/* Reads one start-move command from a stream: three position values (from owner + 0x1C), a move kind
 * in the low 2 bits of the next word, and the speed or frame count after it. Kind 1 takes a short
 * speed (bit 6 set: 4 bits, shifted by 4; otherwise shifted by 8). Then starts obj's move and sets its flag. */
u32 unpack_and_set_flags(struct OwnerObj *owner, void *obj, void *third, s32 *block)
{
    s32 x;
    s32 y;
    s32 z;
    s32 flags;
    unpack_stream_values((u8 *)owner + 0x1C, block, &x, &y, &z);
    block += 3;
    flags = *block++;
    if ((flags & 3) == 1)
    {
        s32 speed = *block;
        *block = (speed & 0x40) ? ((speed & 0xF) << 4) : (speed << 8);
        if (*block != 0)
            set_half_23e(obj, (s16)*block);
    }
    contacts_obj_start_move(obj, flags & 3, 1, x, y, z, ((u16 *)block)[0]);
    set_flag_a0_2(owner, obj, third, 0);
    return 0;
}

/* Script move block: if block[0] is set, its three positions are scaled by 16. Mode 1 decodes block[5] into a half-word value. Starts the move on obj; returns 1 when the contact probe is clear, otherwise sets flag a0 bit 2 on the owner and returns 0. */
u32 scale_and_probe_block(struct OwnerObj *owner, void *obj, void *rec, s32 *block)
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
            set_half_23e(obj, (s16)block[5]);
    }
    hit = contacts_obj_start_move(obj, (block[1] >> 1) & 3, block[1] & 1, block[2], block[3], block[4], ((u16 *)block)[10]);
    if ((u8)hit == 0)
    {
        result = 1;
    }
    else
    {
        set_flag_a0_2(owner, obj, rec, 0);
        result = 0;
    }
    return result;
}
