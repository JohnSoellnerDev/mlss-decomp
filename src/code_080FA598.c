#include "global.h"

struct OwnerState
{
    u8 filler0[0x888];
    u32 handles[0x46];
    u8 cur9A0;
    u8 mode9A1;
    u8 busy9A2;
    u8 flags9A3;
};

struct Slot
{
    u8 *obj;
    u8 filler4[0x14 - 4];
    s32 xFix;
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 moveSpeed; /* tween_move_to's speed (8.8 pixels per frame) when a move gives none */
    u8 flags;
    u8 unk3D;
    u8 filler3E[0x40 - 0x3E];
};

struct ObjList
{
    u8 filler0[0x158];
    struct Slot *slots;
};

struct Owner
{
    u8 filler0[0x14];
    struct ObjList *list;
    u32 type;
    u8 filler1C[0x20 - 0x1C];
    u32 aux;
    struct OwnerState *state;
    u8 *entry;
};

/* One sprite slot of the owner's aux slot table (claim_table_slot, update_slot_bounds). */
struct SlotEntry
{
    void *sprite;
    u16 baseX;   /* screen position the script asked for */
    u16 baseY;
    u16 offsetX; /* added to it: the followed slot's position, or 0 */
    u16 offsetY;
};

struct CmdRec
{
    u8 filler0[0xA0];
    u16 flagsA0;
};

/* Size of one script slot (CmdRec / ScriptObj); OwnerState holds them back to back. */
#define SCRIPT_SLOT_SIZE 0xA8

/* CmdRec.flagsA0 bit: the script is waiting for a slot it started; its command returns 0. */
#define CMD_FLAG_WAITING 4

extern u8 gUnk_03000C80[];
extern u8 gClaimKindTable[];
extern u8 gTextWidthTable[];

void unpack_stream_values(u8 *a, u32 *stream, u32 *p1, u32 *p2, u32 *p3);
void tween_move_to(struct ObjList *list, u32 index, u32 flags, u32 one, u32 v1, u32 v2, s32 v3);
u32 claim_table_slot(u32 table, u32 a, u32 b, u32 c, s32 d, s32 e, u32 f);
void update_slot_bounds(u32 table, u32 index);

struct SprBits11
{
    u8 lo : 6;
    u8 b6 : 1;
    u8 b7 : 1;
};

/* A Slot with its flags byte (0x3C) seen as bits. */
struct SlotFlagBits
{
    u8 filler0[0x3C];
    u8 b0 : 1;
    u8 rest : 7;
};

/* OwnerState.busy9A2: bit 0 set while handles are pushed, bits 1-7 the number of handles (cmd_push_handle). */
struct HandleCount
{
    u8 busy : 1;
    u8 count : 7;
} __attribute__((packed));

struct SprBits12
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 hi : 3;
};

struct SprBits1F
{
    u8 lo : 2;
    u8 mid : 2;
    u8 hi : 4;
};

// Sets the mirror bit (bit 6 of the sprite byte at +0x11).
static inline void spr_set_b6(u8 *spr, u32 flag)
{
    ((struct SprBits11 *)(spr + 0x11))->b6 = flag;
}

void set_tween_anim(struct ObjList *list, u32 a, u32 b, u32 c);
void slot_load_object(struct Owner *owner, u32 index);
void slot_store_object(struct Owner *owner, u32 index);
void ensure_tween_sprite(struct ObjList *list, u32 a, u32 b);
u8 flags_vars_set_obj_state(u8 *owner1C, u32 a2, u8 *obj, u32 b, u32 c);
u32 sub_08122768(struct ObjList *list);
void start_sub_obj(struct ObjList *list);
void start_sub_obj_display(struct ObjList *list);
void release_obj_slots(struct ObjList *list);
void update_sprite_obj(struct ObjList *list);
u32 restore_obj_word0(u8 *obj, u32 arg);
void reset_obj_params_b(u8 *obj, u8 *state, u32 arg, u32 zero, u32 one, u32 ff);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);

void reset_obj_params_a(u8 *obj, u8 *state, u32 arg, u32 zero, u32 one, u32 ff);
void draw_text_prim(void *a, u32 b, s32 c, s32 d, u32 e, u32 f, u32 g, u32 h, u32 i, u32 j);
u32 lang_table_pair(u8 *entry, u32 lo);

/*
 * Script command: starts script slot args[1] + 1 of the owner at address args[2]
 * (reset_obj_params_b sets the slot's main pair, reset_obj_params_a its alternate one).
 * Ops 0-1 and 4-5 also hand the running script's position to the slot and continue the
 * running script at args[2]; ops 4-7 use the alternate pair when the slot's flags bit 0
 * is set. Odd ops make the running script wait for the slot (CMD_FLAG_WAITING, slot mode 9
 * instead of 1). Returns 1 to go on with the next command, 0 while waiting.
 */
u32 cmd_set_value(struct Owner *owner, struct CmdRec *rec, u32 *args, u8 cur)
{
    u8 *slot = (u8 *)owner->state + args[1] * SCRIPT_SLOT_SIZE + SCRIPT_SLOT_SIZE;
    u32 mode = 1;

    if (args[0] & 1)
    {
        rec->flagsA0 = rec->flagsA0 | CMD_FLAG_WAITING;
        mode = 9;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        reset_obj_params_b((u8 *)owner + 0x1C, slot, *(u32 *)rec, args[2], mode, cur);
        *(u32 *)rec = args[2];
        break;
    case 2:
    case 3:
        reset_obj_params_b((u8 *)owner + 0x1C, slot, args[2], 0, mode, cur);
        break;
    case 4:
    case 5:
        if ((((slot[0xA0] ^ 1) & 1)))
            reset_obj_params_b((u8 *)owner + 0x1C, slot, *(u32 *)rec, args[2], mode, cur);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, slot, *(u32 *)rec, args[2], mode, cur);
        *(u32 *)rec = args[2];
        break;
    case 6:
    case 7:
        if ((((slot[0xA0] ^ 1) & 1)))
            reset_obj_params_b((u8 *)owner + 0x1C, slot, args[2], 0, mode, cur);
        else
            reset_obj_params_a((u8 *)owner + 0x1C, slot, args[2], 0, mode, cur);
        break;
    default:
        break;
    }
    return !(rec->flagsA0 & CMD_FLAG_WAITING);
}

/* Script command on the running script's slot (cur9A0 - 1): kind 0 or 1 sets the slot's flag bit 0 to
   the kind, kinds 2-4 store 0, 0xF000 or 0x8000 in the u16 at +0xE of the slot's object. Returns 1. */
u32 cmd_slot_value_by_kind(struct Owner *owner, u32 unused, u32 *args)
{
    u8 *obj;

    switch (args[0])
    {
    case 0:
    case 1:
        ((struct SlotFlagBits *)&owner->list->slots[owner->state->cur9A0 - 1])->b0 = args[0] & 1;
        break;
    case 2:
        obj = owner->list->slots[owner->state->cur9A0 - 1].obj;
        {
            u32 value = 0;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    case 3:
        obj = owner->list->slots[owner->state->cur9A0 - 1].obj;
        {
            u32 value = 0xF000;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    case 4:
        obj = owner->list->slots[owner->state->cur9A0 - 1].obj;
        {
            u32 value = 0x8000;
            *(u16 *)(obj + 0xE) = value;
        }
        break;
    }
    return 1;
}

// Script command on the current slot (cur9A0 - 1), chosen by its first word: 0 sets the move speed,
// 1 sets obj+0x20 from the low or high nibble, 2 counts obj+0xE down and 3 counts it up (each taking
// the counter from another slot), 4 sets unk3D, 5 sets the two-bit fields at obj+0x1F. Returns 1.
u32 cmd_slot_op(struct Owner *owner, u32 unused, u32 *args)
{
    u8 slot = owner->state->cur9A0 - 1;
    u32 op = *args++;
    u16 frames;

    switch (op)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            owner->list->slots[slot].moveSpeed = (value & 0xF) << 4;
        else
            owner->list->slots[slot].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            u8 *obj = owner->list->slots[slot].obj;
            u32 low = value & 0xF;

            obj[0x20] = low;
        }
        else
        {
            u8 *obj = owner->list->slots[slot].obj;
            u32 high = value << 4;

            obj[0x20] = high;
        }
        break;
    }
    case 2:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u8 *src = owner->list->slots[*args].obj;

        frames = *(u16 *)(src + 0xE);
        if (frames != 0)
            *(u16 *)(obj + 0xE) = frames - 1;
        break;
    }
    case 3:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u8 *src = owner->list->slots[*args].obj;

        frames = *(u16 *)(src + 0xE);
        if (frames > 0xF000)
            *(u16 *)(obj + 0xE) = frames + 1;
        break;
    }
    case 4:
        owner->list->slots[slot].unk3D = *args;
        break;
    case 5:
    {
        u8 *obj = owner->list->slots[slot].obj;
        u32 value = *args & 3;

        ((struct SprBits1F *)(obj + 0x1F))->mid = value;
        ((struct SprBits1F *)(obj + 0x1F))->lo = value;
        break;
    }
    }
    return 1;
}

/* Script command on one slot of the owner's object list. args[0] is the slot index, args[1] the field:
   0 sets the slot's move speed, 1 sets the byte at obj+0x20. In args[2], bit 6 picks the 4-bit form
   (low nibble, moved up 4 bits); without it the value is a whole byte (speed in 8.8 form). */
u32 cmd_slot_field(struct Owner *owner, u32 unused, u32 *args)
{
    u8 index = *args++;
    u32 kind = *args++;

    switch (kind)
    {
    case 0:
    {
        u32 value = *args;

        if (value & 0x40)
            owner->list->slots[index].moveSpeed = (value & 0xF) << 4;
        else
            owner->list->slots[index].moveSpeed = value << 8;
        break;
    }
    case 1:
    {
        u32 value = *args;

        if (value & 0x40)
        {
            u8 *obj = owner->list->slots[index].obj;
            u32 low = value & 0xF;

            obj[0x20] = low;
        }
        else
        {
            u8 *obj = owner->list->slots[index].obj;
            u32 high = value << 4;

            obj[0x20] = high;
        }
        break;
    }
    }
    return 1;
}

/* Script command: puts an object into the given slot of the owner's list (loading it and its
   tween sprite), sets its tween animation and sprite parameters, and updates the owner's object state. */
u8 cmd_place_object(struct Owner *owner, u32 a2, u32 *args)
{
    u8 *sprite;

    slot_load_object(owner, (u8)args[0]);
    ensure_tween_sprite(owner->list, (u8)args[0], args[1]);
    set_tween_anim(owner->list, (u8)args[0], args[2], 0);
    slot_store_object(owner, (u8)args[0]);
    sprite = owner->list->slots[args[0]].obj;
    ((struct SprBits12 *)(sprite + 0x12))->b4 = 0;
    spr_set_b6(sprite, args[3]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, a2, sprite, (u8)args[4], 0);
}

/* Script command: moves the current slot's object (cur9A0 - 1) to (data[2], data[3]) pixels, in units
 * of 16 pixels when data[0] is nonzero, relative to where it is when data[1] bit 0 is set
 * (tween_move_to). data[1] bits 1-2 are the move mode: in mode 1, data[4] is the speed in whole
 * pixels per frame, or with bit 0x40 set its low 4 bits in sixteenths of a pixel, and a nonzero speed
 * becomes the slot's moveSpeed; in the other modes data[4] goes to tween_move_to as it is. Sets the
 * script record's flag 2 and returns 0. */
u32 cmd_start_move_list(struct Owner *owner, struct CmdRec *rec, s32 *data)
{
    s32 mode = (data[1] >> 1) & 3;
    s32 relative = data[1] & 1;
    u8 index = owner->state->cur9A0 - 1;

    if (data[0] != 0)
    {
        data[2] = data[2] << 4;
        data[3] = data[3] << 4;
    }
    if (mode == 1)
    {
        if (data[4] & 0x40)
            data[4] = (data[4] & 0xF) << 4;
        else
            data[4] = data[4] << 8;
        if (data[4] != 0)
            owner->list->slots[index].moveSpeed = data[4];
    }
    tween_move_to(owner->list, index, mode, relative, data[2], data[3], (s16)data[4]);
    rec->flagsA0 = rec->flagsA0 | 2;
    return 0;
}

/* Script command: sets the current slot's position from data[1] (x) and data[2] (y). Flag bit 1
 * means the values are in tiles (centred, +8, unless bit 0 is clear); bit 0 makes the move relative
 * to the slot's previous fixed-point position. The integer part goes to the slot's object. */
u32 cmd_set_position(struct Owner *owner, u32 unused, u32 *data)
{
    u8 index = owner->state->cur9A0 - 1;
    u32 flags;
    s32 baseX;
    s32 baseY;

    flags = data[0];
    if (flags & 2)
    {
        data[1] <<= 4;
        data[2] <<= 4;
        if ((flags & 1) == 0)
        {
            data[1] += 8;
            data[2] += 8;
        }
    }
    if (data[0] & 1)
    {
        baseX = owner->list->slots[index].xFix;
        baseY = owner->list->slots[index].yFix;
    }
    else
    {
        baseY = 0;
        baseX = 0;
    }
    owner->list->slots[index].xFix = (data[1] << 8) + baseX;
    owner->list->slots[index].yFix = (data[2] << 8) + baseY;
    *(u16 *)owner->list->slots[index].obj = data[1] + baseX / 0x100;
    *(u16 *)((*(struct ObjList *volatile *)&owner->list)->slots[index].obj + 2) = data[2] + baseY / 0x100;
    return 0;
}

/*
 * Script command: places a text box next to the slot args[1] (the box's x and y follow the slot's
 * position) and draws it with the text in args[0]. The box's size comes from args[2] (height from
 * gTextWidthTable, width from args[2] >> 8 or from the language table when that is 0). attr (args[3])
 * picks the frame style and the side and vertical placement; the box is moved to stay on screen.
 * Returns 1 to go on with the next command.
 */
u32 cmd_place_sprite(struct Owner *owner, u32 unused1, u32 unused2, u32 *args)
{
    s32 t;
    s32 x;
    s32 y;
    s32 slotOfs;
    u16 boxX;
    u8 tileH;
    u32 attr;
    u32 mode;
    s32 packedSize;
    u16 width;
    u8 tileW;
    s32 dir;
    s16 shift;
    s32 limX;
    s32 x2;
    s32 drawW;

    x = owner->list->slots[args[1]].xFix / 0x100;
    y = owner->list->slots[args[1]].yFix / 0x100;
    slotOfs = owner->list->slots[args[1]].unk3D;
    boxX = x;
    tileH = gTextWidthTable[(u8)args[2] << 1];
    attr = (u16)((args[3] & 0x1F) | ((args[3] << 1) & 0x3C0) | ((args[3] << 2) & 0x800));
    mode = attr & 3;
    packedSize = args[2];
    if (mode == 2)
    {
        if (tileH <= 3)
            tileH = 4;
        else
            tileH = (tileH + 1) & ~1;
    }
    if ((attr & 0x300) == 0)
    {
        dir = 2;
        if (y - slotOfs - ((s16)(tileH + 3) << 3) < 0)
            dir = 1;
        attr |= (dir << 8) & 0x300;
    }
    else if (attr & 0x40)
    {
        s32 v;

        shift = (attr & 0x80) ? -0x18 : 0x18;
        v = (s16)boxX;
        v += shift;
        boxX = v;
    }
    if ((attr & 0x300) == 0x200)
        y = y - ((((tileH + 2) << 3) + slotOfs) + 0xD);
    else
        y -= 2;
    if (y < 0)
    {
        y = 0;
        if (attr & 0x100)
        {
            y = 0x10;
            attr = (u16)(attr | 0x40);
        }
    }
    else if (y + (tileH << 3) + 0x14 > 0x9F)
    {
        y = 0x90 - (tileH << 3);
        if (attr & 0x200)
        {
            y -= 0x10;
            attr = (u16)(attr | 0x40);
        }
    }
    width = (packedSize >> 8) & 0xFF;
    if (width == 0)
        width = (lang_table_pair(owner->entry, args[5]) >> 16) & 0xFF;
    if ((attr & 3) == 2)
    {
        width = ((width + 2) / 3) * 3;
        if (width & 1)
            x += 4;
    }
    tileW = width;
    if (tileW == 0)
    {
        width = 2;
        tileW = 2;
    }
    if (x < 0)
    {
        boxX = 0x20;
        attr &= 0xFF7F;
        attr |= 0x40;
    }
    else if (x > 0xEF)
    {
        boxX = 0xD0;
        attr |= 0xC0;
    }
    x = x - ((width << 2) + 0x10);
    if (x + 0x18 > (s16)boxX)
        x = (s16)boxX - 0x18;
    else if (x + (width << 3) + 8 < (s16)boxX)
        x = (s16)boxX - ((width << 3) + 8);
    limX = (s16)boxX;
    if (limX <= 0x17)
    {
        if ((u16)(attr & 0xC0) == 0xC0)
            boxX = limX + 0x30;
        else
            boxX = 0x18;
        x = 0;
        attr &= 0xFF7F;
        attr |= 0x40;
        if (x < (s16)boxX - (width << 1) - 0x18)
            x = (s16)boxX - (width << 1) - 0x18;
    }
    else if (limX > 0xD7)
    {
        if ((u16)(attr & 0xC0) == 0x40)
            boxX = limX - 0x30;
        else
            boxX = 0xD8;
        x = 0xD0 - (width << 3);
        attr |= 0xC0;
        if (x > (s16)boxX - 0x18)
            x = (s16)boxX - 0x18;
    }
    if (x < 0)
    {
        if ((attr & 3) == 2)
            x = (s16)((s16)boxX % 8);
        else
            x = 0;
    }
    else
    {
        t = width << 3;
        if (x + t + 0x20 > 0xF0)
        {
            t = 0xD0 - t;
            if ((attr & 3) == 2)
                x2 = t + ((s16)((s16)boxX % 8) - 8);
            else
                x2 = t;
            x = x2;
        }
    }
    drawW = (s16)boxX - x;
    attr = (u16)(attr - 0x100);
    draw_text_prim(owner->entry, (u8)args[0], (s16)x, (s16)y, tileW, tileH, (u16)drawW, attr,
                   (u8)args[4], args[5]);
    return 1;
}

/* Script command: claims an aux slot for the current object's entry in data. When data[2] is set, the aux
   entry follows the object's position (its whole-pixel x and y, the y less its unk3D offset). A data[5] of
   0xFF takes the claim kind from gClaimKindTable. */
u32 cmd_aux_entry(struct Owner *owner, u32 unused, u32 *data)
{
    u8 slot;
    u8 index = owner->state->cur9A0 - 1;
    u32 offY = 0;
    u32 offX = 0;

    if (data[2] != 0)
    {
        s32 t = owner->list->slots[index].xFix;

        if (t < 0)
            t += 0xFF;
        offX = t >> 8;
        t = owner->list->slots[index].yFix;
        if (t < 0)
            t += 0xFF;
        offY = (t >> 8) - owner->list->slots[index].unk3D;
    }
    if (data[5] == 0xFF)
        data[5] = gClaimKindTable[data[1]];
    slot = claim_table_slot(owner->aux, *(u8 *)data, (u8)data[1], *(u8 *)&data[2],
                            *(s16 *)&data[3], *(s16 *)&data[4], *(u8 *)&data[5]);
    if (slot != 0x3F)
    {
        struct SlotEntry *entry = (struct SlotEntry *)(*(u8 **)owner->aux + (slot << 4));

        entry->offsetX = offX;
        entry->offsetY = offY;
        update_slot_bounds(owner->aux, slot);
    }
    return 1;
}

// Script command: waits until the list's object is busy (sub_08122768 nonzero). Then it copies cmd[5] into
// cmd[0] and returns 0 (done). Until then it returns 1 so the script keeps waiting.
u32 cmd_latch_when_ready(struct Owner *owner, u32 *cmd)
{
    if ((u8)sub_08122768(owner->list) != 0)
    {
        cmd[0] = cmd[5];
        return 0;
    }
    return 1;
}

/* Script command: bit 0 of args[0] picks the variant that starts the owner's list: set runs
   start_sub_obj, clear runs start_sub_obj_display. Always returns 1. */
u32 cmd_list_toggle(struct Owner *owner, u32 unused, u32 *args)
{
    if (*args & 1)
        start_sub_obj(owner->list);
    else
        start_sub_obj_display(owner->list);
    return 1;
}

u32 stub_return_0(struct ObjList *list);

/* Command handler. If the owner's list check (stub_return_0, a placeholder that returns 0)
 * isn't 1, copies cmd[5] into cmd[0] and returns 0. Otherwise sets the owner state's mode9A1
 * to 2 and returns 1. */
u32 cmd_set_mode2_or_latch(struct Owner *owner, u32 *cmd)
{
    if ((u8)stub_return_0(owner->list) != 1)
    {
        cmd[0] = cmd[5];
        return 0;
    }
    owner->state->mode9A1 = 2;
    return 1;
}

/* Script command start-move: reads x, y and h from the stream, then the mode (low 2 bits of the next word)
 * and a 16-bit speed, starts a relative tween of the current object to (x, y) in the list, and sets flag 2
 * in the command record. Returns 0. */
u32 cmd_start_move(struct Owner *owner, struct CmdRec *rec, u32 *data)
{
    u32 x;
    u32 y;
    u32 h;
    u8 index = owner->state->cur9A0 - 1;

    unpack_stream_values(owner->filler1C, data, &x, &y, &h);
    data += 3;
    tween_move_to(owner->list, index, data[0] & 3, 1, x, y, *(s16 *)&data[1]);
    rec->flagsA0 = rec->flagsA0 | 2;
    return 0;
}

/* Script command: args[0] picks the list mode. 0 releases the list's slots, 1 updates its sprite objects. Returns 1 to go on with the next command. */
u32 cmd_list_mode(struct Owner *owner, u32 unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        release_obj_slots(owner->list);
        break;
    case 1:
        update_sprite_obj(owner->list);
        break;
    }
    return 1;
}

/* Script command: sets the owner's mode9A1 to 1, then restores the saved word0 of the owner's
 * script object (at +0x1C) from rec. Returns restore_obj_word0's result. */
u8 cmd_set_mode_1(struct Owner *owner, u32 rec)
{
    owner->state->mode9A1 = 1;
    return restore_obj_word0(owner->filler1C, rec);
}

/*
 * Script command: goes on (returns 1) only when the unpack queue is empty (gUnk_03000C80, the
 * number of jobs waiting) and the owner has no handles pending (OwnerState.busy9A2 bit 0). Otherwise
 * the script jumps back to the position saved in rec[5] and the command returns 0 to wait.
 */
u32 cmd_latch_when_free(struct Owner *owner, u32 *rec)
{
    u32 handles_busy = ((u32)owner->state->busy9A2 << 31) >> 31;

    if ((gUnk_03000C80[0] | handles_busy) != 0)
    {
        rec[0] = rec[5];
        return 0;
    }
    return 1;
}

/*
 * Script command: creates an object of kind args[0], loads its record and appends its handle to
 * the owner's handle list (OwnerState.handles, counted in busy9A2 bits 1-7). Sets the list's busy bit.
 * Returns 0.
 */
u32 cmd_push_handle(struct Owner *owner, u32 unused, u32 *args)
{
    struct OwnerState *state;
    u32 handle;

    handle = (u32)create_obj_de4(0, args[0], 1, -1, -1, -1, -1);
    obj_load_record((void *)handle, 0, -1, 0, 0);
    state = owner->state;
    state->handles[((struct HandleCount *)&state->busy9A2)->count++] = handle;
    ((struct HandleCount *)&owner->state->busy9A2)->busy = 1;
    return 0;
}
