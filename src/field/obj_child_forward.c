/* Base object helpers (OAM, links, positions) and the forwarding of object updates to an
 * attached child. */

#include "global.h"
#include "struct/lo3_bits.h"
#include "struct/sprite_rec.h"
#include "struct/half_bit0.h"
#include "struct/bit6_bits.h"
#include "struct/bit5.h"
#include "struct/bit0.h"
#include "struct/half_bit4.h"
#include "struct/bits33_e.h"
#include "struct/slot_state.h"
#include "struct/vt_entry.h"
#include "struct/obj_vtable.h"
#include "struct/vt_slot.h"
#include "struct/child_obj.h"
#include "struct/bit1.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_motion.h"
#include "structs.h"
#include "field/obj_settle_on_tiles.h"
#include "globals.h"

/* Obj.unk33C as bits: bit 3 set once obj_reset_movement saved the 3-bit state of unk214 in bits 4-6,
   for the end of the spin-and-recover sequence. */
struct SpinRecoverBits
{
    u8 b0 : 1;
    u8 mid12 : 2;
    u8 b3 : 1;
    u8 bits4 : 3;
    u8 b7 : 1;
};

struct Bit1Field
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Bits33CByte
{
    u8 b0 : 1;
    u8 mid12 : 2;
    u8 b3 : 1;
    u8 bits4 : 3;
    u8 b7 : 1;
} __attribute__((packed));

struct ObjBits214
{
    u8 filler0[0x214];
    u8 lo3 : 3;
    u8 rest : 5;
};

struct ObjBits33D
{
    u8 filler0[0x33D];
    u8 lo3 : 3;
    u8 rest : 5;
};

struct OamEntry
{
    u16 attr0;
    u16 attr1;
    u8 filler4[0xA];
    u16 attrE;
};

struct Obj
{
    u8 flags0;
    u8 unk1;
    u8 flags2;
    u8 unk3;
    u16 unk4;
    u8 filler6[2];
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    u32 unk20;
    s32 unk24;
    u8 filler28;
    u8 unk29;
    u8 filler2A[0x32 - 0x2A];
    u16 unk32;
    u16 unk34;
    u16 unk36;
    u8 filler38[0x40 - 0x38];
    u8 *map40;
    struct OamEntry *oam44;
    u8 filler48[0x54 - 0x48];
    u8 unk54;
    u8 filler55[0x20C - 0x55];
    u16 unk20C;
    u8 filler20E;
    u8 unk20F;
    u8 unk210;
    u8 filler211;
    u8 unk212;
    u8 filler213;
    u8 unk214;
    u8 filler215[0x22C - 0x215];
    u32 unk22C;
    u8 filler230[0x238 - 0x230];
    s8 unk238;
    u8 filler239[0x23A - 0x239];
    u8 unk23A;
    u8 filler23B[0x242 - 0x23B];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x25C - 0x246];
    s32 unk25C;
    u8 filler260[0x274 - 0x260];
    u16 unk274;
    u8 filler276[0x294 - 0x276];
    struct SpriteRec *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 unk2B5;
    u8 filler2B6[0x338 - 0x2B6];
    struct ObjVtable *vtable338;
    u8 unk33C;
    u8 unk33D;
    u8 unk33E;
    u8 unk33F;
    u8 unk340;
    u8 filler341[0x344 - 0x341];
    struct Obj *child344;
    s32 unk348;
    s32 unk34C;
    u8 filler350[2];
    u8 unk352;
    u8 unk353;
    u8 filler354[0x35A - 0x354];
    u8 unk35A;
    u8 unk35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotState *slots;
};

struct ObjSel353
{
    u8 filler0[0x353];
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

extern const u8 gObjForwardChildClass[];
extern const u8 gObjInitChildTag[];
extern const u8 gFacingTable[];

/* Writes the OAM entry of obj (obj->oam44) from its position: attr0 and attr1 get the screen X and Y
   (the position in 8.8 fixed point, less the camera scroll cam_x and cam_y), attrE gets the palette
   bank from flags0 and the sprite's priority from its Y position. */
void write_oam_entry(struct Obj *obj, u16 cam_x, u16 cam_y)
{
    obj->oam44->attr0 = (obj->unk8 / 0x100) - ((s32)((u32)cam_x << 16) >> 16);
    obj->oam44->attr1 = ((obj->unkC - obj->unk10 - obj->unk14) / 0x100) - ((s32)((u32)cam_y << 16) >> 16);
    obj->oam44->attrE = ((((u32)*(u16 *)obj << 21) >> 28) << 12) | (0x800 - (obj->unkC / 0x100));
}

/* Releases the object's OAM block: takes it off the sprite list and clears flag bit 6 of flags0. */
void obj_release_oam(struct Obj *obj)
{
    unlink_d54((struct ObjNode *)obj->oam44);
    ((struct Bit6Bits *)&obj->flags0)->bit6 = 0;
}

/* Saves the object's current position (x, y, z and height) in its previous-position fields, before the position is moved, so the sweep can compare the two. */
void save_prev_position(struct Obj *obj)
{
    obj->unk18 = obj->unk8;
    obj->unk1C = obj->unkC;
    obj->unk20 = obj->unk10;
    obj->unk24 = obj->unk14;
}

/* Stores the value in the low three bits (lo3) of the byte at field and returns field, so a call can wrap an allocation. */
u8 *set_low3_bits(u8 *field, u32 lo3)
{
    ((struct Lo3Bits *)field)->lo3 = lo3;
    return field;
}

/* Returns the link index (bits 29-30 of the linked object's first word, 0-3), or -1 when that object's flags say it has no link. obj->unk20 points at the linked object. */
s32 obj_link_index(struct Obj *obj)
{
    struct Obj *linked = (struct Obj *)obj->unk20;

    if ((linked->flags0 & 7) == 3 || (linked->flags2 & 0xF) == 3) {
        return (*(u32 *)linked << 1) >> 30;
    }
    return -1;
}

/* Steps the object's tile collision, then sets its draw position (unk1C) from its own position (unk14), plus the
 * extent of the entry it is linked to (unk238 indexes entries). The link is dropped once the object reaches the
 * end of that entry. */
void update_linked_pos(struct Obj *obj, struct Obj **entries, u32 a, u32 b)
{
    struct Obj *link;
    s32 pos;

    obj_step_tile_collide((struct StepObj *)obj, a, b);
    link = 0;
    if (obj->unk238 != -1) {
        link = entries[obj->unk238];
        if (obj->unk14 >= link->unk14 + link->unk18 + link->unk274) {
            obj->unk29 = 0xFF;
            obj->unk1 = -1;
            obj->unk238 = -1;
            link = 0;
        }
    }
    pos = obj->unk14;
    if (link != 0) {
        pos += link->unk18 + link->unk274;
    }
    obj->unk1C = pos;
}

/* Saves the object's position (unkC, unk10) into unk348/unk34C, then takes one step toward its goal when the object
 * is active (bits 0 and 11 of unk20C set) and not frozen (bit 1 of unk35A clear). Returns 1 if it moved. */
u8 update_if_active(struct Obj *obj)
{
    u8 moved = 0;

    if ((obj->unk20C & 0x801) == 0x801 && (obj->unk35A & 2) == 0) {
        obj->unk348 = obj->unkC;
        obj->unk34C = obj->unk10;
        moved = obj_step_toward_goal((struct ContactObj *)obj);
    }
    return moved;
}

/* While the object has no target (unk25C == -1), every 8th frame (unk2B5 & 7 == 0) sets its
 * 2-bit facing selector from gFacingTable, indexed by flags2's top bits and byte 0x26's bits 2-3. */
void update_facing_bits(struct Obj *obj)
{
    if (obj->unk25C == -1 && (obj->unk2B5 & 7) == 0)
    {
        u32 facing = gFacingTable[((obj->flags2 >> 5) << 2) + (((u32)((u8 *)obj)[0x26] << 28) >> 30)];
        ((struct ObjSel353 *)obj)->sel = facing;
    }
}

/* Shifts the state history when a value is pending: the current state takes the previous one, the
   pending value is stored in the half of the pair the object's select bit (unk352 bit 7) doesn't use,
   and pending is cleared to -1. */
void obj_shift_state_slots(struct Obj *obj)
{
    if (obj->slots->unk13 != -1) {
        obj->slots->unk0 = obj->slots->unk1;
        obj->slots->unk10[(obj->unk352 >> 7) ^ 1] = obj->slots->unk13;
        obj->slots->unk13 = -1;
    }
}

/* Enters stage 3 and sets the sprite: variant 0 gets 0x1001 (0x1028 when flags35B bit 3 is set),
   any other variant gets 0x1002. Then clears the timer unk4 and the bit 6 flag of unk212. */
void obj_start_state(struct Obj *obj)
{
    u32 spriteId;

    ((struct Lo3Bits *)&obj->unk214)->lo3 = 3;
    if (obj->unk54 == 0) {
        if (obj->unk35B & 8) {
            spriteId = 0x1028;
        } else {
            spriteId = 0x1001;
        }
    } else {
        spriteId = 0x1002;
    }
    obj_set_id((struct UnitObj *)obj, spriteId);
    obj->unk4 = 0;
    ((struct Bit6Bits *)&obj->unk212)->bit6 = 0;
}

/* Starts state 4: sets the state bits at 0x214 to 4, gives the object sprite 0x1053 (0x103E when
 * unk54 is 0), and sets bit 2 of unk35A. */
void obj_start_state_4(struct Obj *obj)
{
    u32 spriteId;

    ((struct Lo3Bits *)&obj->unk214)->lo3 = 4;
    if (obj->unk54 != 0) {
        spriteId = 0x1053;
    } else {
        spriteId = 0x1053;
        spriteId -= 0x15;
    }
    obj_set_id((struct UnitObj *)obj, spriteId);
    obj->unk35A |= 4;
}

// Sets the table id, after restoring the stage (unk214 bits 0-2) and facing (unk24 bits 0-2)
// that the kind's own entry code may have changed. Kinds 5-9 and 10-12 run that entry code first.
void obj_set_state_flags(struct Obj *obj, u8 table_id)
{
    u32 stage = ((u32)obj->unk214 << 29) >> 29;
    u32 facing = ((u32)((u8 *)obj)[0x24] << 29) >> 29;
    u16 kind = obj->unk4;

    if ((u16)(kind - 5) <= 4) {
        obj_start_state(obj);
    } else if ((u16)(kind - 10) <= 2) {
        obj_enter_stage3_unlink((struct UnitObj *)obj);
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = stage;
    ((struct Lo3Bits *)&obj->unk24)->lo3 = facing;
    obj_set_table_id((struct FieldObj *)obj, table_id);
}

/* Keeps the object's 3-bit state (unk214) and direction (unk24) fields, runs the start step for
 * kinds 5-9 or the stage-3 unlink for kinds 10-12, then sets the table id with flag 7 to value. */
void obj_set_state_flags_alt(struct Obj *obj, u8 value)
{
    u32 state = ((u32)obj->unk214 << 29) >> 29;
    u32 dir = ((u32)((u8 *)obj)[0x24] << 29) >> 29;
    u16 kind = obj->unk4;

    if ((u16)(kind - 5) <= 4) {
        obj_start_state(obj);
    } else if ((u16)(kind - 10) <= 2) {
        obj_enter_stage3_unlink((struct UnitObj *)obj);
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = state;
    ((struct Lo3Bits *)&obj->unk24)->lo3 = dir;
    obj_set_table_id_flag7((struct FieldObj *)obj, value);
}

/* Moves an object that forwards to a child, while its bit 0 of unk20C is set: unless unk2B5's low three bits are set,
 * the position advances by the velocity (unk242 on x, unk244 on y); then motion_obj_step_motion runs, unless unk2B5
 * bit 3 is set. */
void child_forward_obj_step_motion(struct Obj *obj, struct CtObj **entries)
{
    if (((struct Bit0 *)&obj->unk20C)->b0 != 0) {
        if ((obj->unk2B5 & 7) == 0) {
            obj->unkC += obj->unk242;
            obj->unk10 += obj->unk244;
        }
        if ((obj->unk2B5 & 8) == 0) {
            motion_obj_step_motion((struct FieldObj *)obj);
        }
    }
}

/* Sets up an object that forwards to a child: inits it, sets its class, and when definition defId
 * is found allocates and attaches the child object (child344). If the object's one-time story flag
 * (0x960 + the 12-bit index in bits 10-21 of unk22C, set by obj_refresh_child_sprite) is already
 * set, the object and its child start inactive (0x20C bit 0) and hidden (0x20F bit 1). */
struct Obj *obj_init_with_child(struct Obj *obj, u32 defId, u32 childArg)
{
    u8 defIndex;

    obj_init((struct FieldObj *)obj, defId, childArg);
    obj->vtable338 = (struct ObjVtable *)gObjForwardChildClass;
    ((struct Bit0 *)&obj->unk210)->b0 = 0;
    if ((u8)find_def_index((u16)defId, &defIndex, (u8 *)obj) != 0) {
        struct Obj **childSlot = &obj->child344;
        void *block = heap_alloc2(0x348, 1, gObjInitChildTag, 1);

        *childSlot = (struct Obj *)obj_attach_child(block, -1, childArg, defIndex, (u8 *)obj);
    }
    ((struct SpinRecoverBits *)&obj->unk33C)->b0 = 1;
    ((struct SpinRecoverBits *)&obj->unk33C)->mid12 = 0;
    if (test_flag(gSaveData + 0x38C, 0, ((obj->unk22C << 10) >> 20) + 0x960) == 1) {
        ((struct Bit0 *)&obj->unk20C)->b0 = 0;
        ((struct Bit1Field *)&obj->unk20F)->b1 = 0;
        if (obj->child344 != NULL) {
            ((struct Bit0 *)&obj->child344->unk20C)->b0 = 0;
            ((struct Bit1Field *)&obj->child344->unk20F)->b1 = 0;
        }
    }
    return obj;
}

/* Starts the spin-and-recover sequence that obj_update_mode steps (mode 1 in unk33E): saves what
   the sequence changes and puts back at its end (0x20D bit 5 in unk33E bit 2, the facing flags2 in
   unk33F, and once the 3-bit state of unk214 in unk33C bits 4-6, bit 3 marking it saved), clears
   0x20D bit 5 and unk33C bit 0, sets state 5 and makes the object hop (height 0x40, gravity 0x20). */
void obj_reset_movement(struct Obj *obj)
{
    ((struct Bits33E *)&obj->unk33E)->mode = 1;
    ((struct Bits33E *)&obj->unk33E)->b2 = (((u32)((u8 *)obj)[0x20D] << 26) >> 31) & 1;
    ((struct Bit5 *)((u8 *)obj + 0x20D))->bit5 = 0;
    ((struct SpinRecoverBits *)&obj->unk33C)->b0 = 0;
    obj->unk33F = obj->flags2;
    if (((struct SpinRecoverBits *)&obj->unk33C)->b3 == 0) {
        ((struct SpinRecoverBits *)&obj->unk33C)->b3 = 1;
        ((struct SpinRecoverBits *)&obj->unk33C)->bits4 = ((u32)obj->unk214 << 29) >> 29;
    }
    ((struct Lo3Bits *)&obj->unk214)->lo3 = 5;
    motion_obj_set_move_target((struct FieldObj *)obj, 0x40, 0x20, -1);
}

/*
 * Steps the spin-and-recover sequence obj_reset_movement starts (mode in the low 2 bits of
 * unk33E), while both bits of the mask gDispCntHiShadow (0x02000001, an address used as a constant)
 * are set in the word at unk20C:
 *   1: spin (flags2's top bits are the facing, +0x10 a frame) until unk18 reaches 0, then face
 *      0x80 and wait 3 frames;
 *   2: wait, then wobble for 60 frames;
 *   3: unk23A wobbles 0, -1, 0, +1; at the end everything obj_reset_movement saved is put back
 *      (0x20D bit 5, flags2, the 3-bit state in unk33D or unk214) and the sequence ends.
 */
void obj_update_mode(struct Obj *obj)
{
    u32 mode;

    if ((*(u32 *)&obj->unk20C & (u32)gDispCntHiShadow) == (u32)gDispCntHiShadow) {
        mode = ((u32)obj->unk33E << 30) >> 30;
        switch (mode) {
        case 1:
            if ((s32)obj->unk18 <= 0) {
                obj->flags2 = 0x80;
                obj->unk18 = 0;
                obj->unk340 = 3;
                ((struct Bits33E *)&obj->unk33E)->mode = 2;
            } else {
                obj->flags2 += 0x10;
            }
            break;
        case 2: {
            u32 timer = obj->unk340 - 1;

            obj->unk340 = timer;
            if ((timer << 24) == 0) {
                obj->unk340 = 60;
                ((struct Bits33E *)&obj->unk33E)->mode = 3;
            }
            break;
        }
        case 3: {
            u32 timer = obj->unk340 - 1;
            s32 left;

            obj->unk340 = timer;
            left = (s8)timer;
            if (left == 0) {
                u32 savedBit5 = ((u32)obj->unk33E << 29) >> 31;

                ((struct Bit5 *)((u8 *)obj + 0x20D))->bit5 = savedBit5;
                obj->flags2 = obj->unk33F;
                obj->unk23A = left;
                ((struct Bits33CByte *)&obj->unk33C)->b0 = 1;
                if (((struct Bits33CByte *)&obj->unk33C)->b7) {
                    ((struct ObjBits33D *)obj)->lo3 = ((struct Bits33CByte *)&obj->unk33C)->bits4;
                } else {
                    ((struct ObjBits214 *)obj)->lo3 = ((struct Bits33CByte *)&obj->unk33C)->bits4;
                }
                ((struct SpinRecoverBits *)&obj->unk33C)->b3 = 0;
                ((struct Bits33E *)&obj->unk33E)->mode = 0;
            } else {
                s32 wobble = timer & mode; /* mode is 3 here */

                switch (wobble) {
                case 0:
                case 2:
                    obj->unk23A = 0;
                    break;
                case 1:
                    obj->unk23A = 0xFF;
                    break;
                case 3:
                    obj->unk23A = 1;
                    break;
                }
            }
            break;
        }
        }
    }
}

/* Puts the object's sprite into its refresh state (and the attached child's too, when the child
 * has flag 2 set), then marks the sprite slot for the object's 12-bit index as in use. */
void obj_refresh_child_sprite(struct Obj *obj)
{
    struct Obj *child;
    struct VtEntry *refreshSlot;

    ((struct HalfBit0 *)&*((u8 *)obj + 0x20C))->bit0 = 0;
    ((struct SpinRecoverBits *)((u8 *)obj + 0x33C))->mid12 = 1;
    ((struct HalfBit4 *)&obj->sprite294->bits12)->bit4 = 1;
    refreshSlot = (struct VtEntry *)((u8 *)obj->vtable338 + 0x80);
    refreshSlot->fn((u8 *)obj + refreshSlot->off, 2);
    child = obj->child344;
    if (child != NULL && (child->unk20F & 2) != 0) {
        struct Obj *linked;
        struct VtEntry *childRefresh;

        ((struct HalfBit0 *)((u8 *)child + 0x20C))->bit0 = 0;
        ((struct HalfBit4 *)&obj->child344->sprite294->bits12)->bit4 = 1;
        linked = obj->child344;
        childRefresh = (struct VtEntry *)((u8 *)linked->vtable338 + 0x80);
        childRefresh->fn((u8 *)linked + childRefresh->off, 2);
    }
    set_flag(gSaveData + 0x38C, 0, ((obj->unk22C << 10) >> 20) + 0x960, 1);
}

struct Mid2At1
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};


/* state bits of an object and the link flags that update them */
struct ObjLink33C
{
    u8 filler0[0x214];
    u8 state : 3;
    u8 rest214 : 5;
    u8 filler215[0x33C - 0x215];
    u8 b0 : 1;
    u8 b1 : 1;
    u8 childState : 3;
    u8 rest : 2;
    u8 restore : 1;
    u8 saved : 3;
    u8 rest33D : 5;
};

extern const u8 gObjAttachedChildClass[];

/* Suspends the object: deactivates it (0x20C bit 0) and puts it in link mode 2, which
   obj_update_flags_from_child later undoes. A move still running (0x33E bits 0-1) is ended first:
   the object lands (0x18 = 0) and the state to restore is saved. Then vtable slot 0x80 is called
   with 1 on the object and, if one is linked to it (0x20F bit 1), on its child, deactivated too. */
void obj_set_mode_4(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u32 flag;
    u32 savedState;

    ((struct Bit0 *)(obj + 0x20C))->b0 = 0;
    ((struct Mid2At1 *)(obj + 0x33C))->mode = 2;
    if ((obj[0x33E] & 3) != 0)
    {
        ((struct Lo4Bits *)(obj + 0x33E))->lo2 = 0;
        *(u32 *)(obj + 0x18) = 0;
        flag = ((u32)obj[0x33E] << 29) >> 31;
        ((struct Bits8 *)(obj + 0x20D))->b5 = flag;
        obj[2] = obj[0x33F];
        obj[0x23A] = 0;
        savedState = ((u32)obj[0x33C] << 25) >> 29;
        ((struct ObjLink33C *)obj)->saved = savedState;
        ((struct Bits8 *)(obj + 0x33C))->b3 = 0;
    }
    slot = (struct VtSlot *)((u8 *)((struct ChildObj *)obj)->unk338 + 0x80);
    ((u32 (*)())slot->fn)(obj + slot->offset, 1);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL && (((u8 *)child)[0x20F] & 2))
    {
        struct ChildObj *linked;
        struct VtSlot *childSlot;

        ((struct Bit0 *)((u8 *)child + 0x20C))->b0 = 0;
        linked = ((struct ChildObj *)obj)->child;
        childSlot = (struct VtSlot *)((u8 *)linked->unk338 + 0x80);
        ((u32 (*)())childSlot->fn)((u8 *)linked + childSlot->offset, 1);
    }
}

/* Ends the object's link mode (0x33C bits 1-2) unless it is busy (0x212 bits 7-8). From mode 2,
   which obj_set_mode_4 suspends the object with, it is resumed first: it and its linked child
   (0x20F bit 1) are reactivated (0x20C bit 0), the child takes its pending state (0x33C bit 1), the
   object gets back the state obj_set_mode_4 saved (0x33D bit 7), and 0x33C bit 0 is set. */
void obj_update_flags_from_child(u8 *obj)
{
    u8 **pChild;
    u32 linkMode;

    linkMode = obj[0x33C] & 6;
    if (linkMode != 0)
    {
        if ((*(u16 *)(obj + 0x212) & 0x180) == 0)
        {
            if (linkMode == 4)
            {
                ((struct Bit0 *)(obj + 0x20C))->b0 = 1;
                pChild = (u8 **)(obj + 0x344);
                if (*pChild != NULL)
                {
                    if ((*pChild)[0x20F] & 2)
                    {
                        ((struct Bit0 *)((*pChild) + 0x20C))->b0 = 1;
                        /* a linked child takes over its pending state */
                        if (((struct ObjLink33C *)*pChild)->b1)
                        {
                            ((struct ObjLink33C *)*pChild)->state = ((struct ObjLink33C *)*pChild)->childState;
                            ((struct ObjLink33C *)*pChild)->b1 = 0;
                        }
                    }
                }
                if (((struct ObjLink33C *)obj)->restore)
                {
                    ((struct ObjLink33C *)obj)->state = ((struct ObjLink33C *)obj)->saved;
                    ((struct ObjLink33C *)obj)->restore = 0;
                }
                ((struct Bit0 *)(obj + 0x33C))->b0 = 1;
            }
            ((struct Mid2At1 *)(obj + 0x33C))->mode = 0;
        }
    }
}

/* Turns obj into an attached child object: runs obj_init on it, sets the attached-child vtable, loads the
 * object definition defIndex into it, clears its flags 20C bit 0 and 20F bit 1, and links it to `linked`.
 * Returns obj. */
u32 obj_attach_child(u8 *obj, u32 a, u32 b, u32 defIndex, u8 *linked)
{
    u8 d8;

    d8 = defIndex;
    obj_init((struct FieldObj *)obj, a, b);
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjAttachedChildClass;
    init_object_from_def(d8, (struct DefObj *)linked, (struct DefObj *)obj);
    ((struct Bit0 *)(obj + 0x20C))->b0 = 0;
    ((struct Bit1 *)(obj + 0x20F))->b1 = 0;
    ((struct ChildObj *)obj)->child = (struct ChildObj *)linked;
    return (u32)obj;
}

/* Updates the link position of obj, then runs the attached child's update: the child's vtable slot
 * at 0x70 is called with the child and the same arguments (b as a byte). */
void forward_child_70(u8 *obj, u32 a, u32 b)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u8 b8;

    b8 = b;
    obj_update_link_pos((struct FieldObj *)obj, (struct FieldObj **)a, b8);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        slot = (struct VtSlot *)((u8 *)child->unk338 + 0x70);
        ((u32 (*)())slot->fn)((u8 *)child + slot->offset, a, b8);
    }
}

/* Steps obj toward its goal, then calls the attached child's vtable slot at 0x68 with the child
 * and returns that result (the step's result if there is no child). */
u32 forward_child_68(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *slot;
    u32 result;

    result = obj_step_toward_goal((struct ContactObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        slot = (struct VtSlot *)((u8 *)child->unk338 + 0x68);
        result = ((u32 (*)())slot->fn)((u8 *)child + slot->offset);
    }
    return result;
}

/* Resolves obj's contacts against the list of objects (obj_resolve_contacts), then passes the same
 * call to the attached child through the child's vtable slot at 0x60. */
void forward_child_60(u8 *obj, u32 list, u32 count, u32 flag)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    u8 flag8;

    flag8 = flag;
    obj_resolve_contacts((struct ContactObj *)obj, (struct ContactObj **)list, count, flag8);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x60);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset, list, count, flag8);
    }
}

/* Clears obj's link fields, then passes the event on to its child through the child's vtable
 * slot at 0x58. */
void forward_child_58(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_reset_link_fields((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x58);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Runs obj's own entry step (obj_emit_entry) with a and b, then passes the same call to the attached child
 * through the child's vtable slot at 0x50. If there is a child, its result is returned instead. */
u32 forward_child_50(u8 *obj, u32 a, u32 b)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    u32 result;

    result = (u32)obj_emit_entry((struct ContactObj *)obj, (struct OamNode *)a, (struct ContactObj **)b);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x50);
        result = ((u32 (*)())entry->fn)((u8 *)child + entry->offset, a, b);
    }
    return result;
}

/* Steps obj's animation sequence (obj_step_sequence), then passes the update to the attached child
   through the child's vtable slot at 0x88. */
void forward_child_88(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_step_sequence((struct LedgeObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x88);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Updates obj's cell levels, then, if obj has a child, calls the child's routine in its vtable at
   0x48 (through the slot's offset) on the child. */
void forward_child_48(u8 *obj)
{
    struct ChildObj *child;
    struct VtSlot *entry;

    obj_update_cell_levels((struct ContactObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = &child->unk338->slot48;
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset);
    }
}

/* Moves obj to the camera position (camX, camY) and passes the same update to its attached child
 * through the child's vtable slot at 0x40. */
void forward_child_40(u8 *obj, u32 camX, u32 camY, u32 objs)
{
    struct ChildObj *child;
    struct VtSlot *entry;
    s32 x;
    s32 y;

    x = (s16)camX;
    y = (s16)camY;
    obj_update_screen_pos((struct FieldObj *)obj, x, y, (struct FieldObj **)objs);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        entry = (struct VtSlot *)((u8 *)child->unk338 + 0x40);
        ((u32 (*)())entry->fn)((u8 *)child + entry->offset, x, y, objs);
    }
}

// Syncs obj's sprite link, then runs the update of its attached child if the child is active.
void forward_child_flag_20(u8 *obj)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_sync_sprite_link((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        if (child->activeFlags & 1)
        {
            vt = child->unk338;
            vt->update((u8 *)child + vt->thisOffset);
        }
    }
}

/* Refreshes obj's dirty state, then calls the child's slot28 method (through the child's vtable). */
void forward_child_28(u8 *obj)
{
    struct ChildObj *child;
    struct ObjVtable *vtable;

    obj_refresh_dirty((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vtable = child->unk338;
        ((u32 (*)())vtable->slot28.fn)((u8 *)child + vtable->slot28.offset);
    }
}

/* Refreshes obj's motion state with force, then passes the same call on to its child through the
 * child's vtable slot at 0x30. */
void forward_child_30(u8 *obj, u32 force)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_refresh_motion_state((struct FieldObj *)obj, force);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot30.fn)((u8 *)child + vt->slot30.offset, force);
    }
}

/* Saves the object's sub-sprite fields, then calls the attached child's slot 0x18 method on the child. */
void forward_child_18(u8 *obj)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_copy_sub_fields((struct FieldObj *)obj);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot18.fn)((u8 *)child + vt->slot18.offset);
    }
}

// Initialises obj with obj_create_sub, then passes the same arguments on to the child object's slot-10 method.
void forward_child_10(u8 *obj, u32 a, u32 b, u32 d)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    obj_create_sub((struct FieldObj *)obj, (const u16 *)a, (const u16 *)b, (void *)d);
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot10.fn)((u8 *)child + vt->slot10.offset, a, b, d);
    }
}

/* Clears the object's game flag (its unk22C_10 id, offset 0x960). When the object's 0x10 flag is set,
   the child is marked active (bit 0 of its byte 0x20C) and the vtable's update runs on the object
   at vtable->thisOffset. */
void obj_update_child(struct ChildObj *obj)
{
    struct ObjVtable *vtable;

    set_flag(gSaveData + 0x38C, 0, obj->unk22C_10 + 0x960, 0);
    if (obj->flags & 0x10)
    {
        ((u8 *)obj->child)[0x20C] |= 1;
        vtable = obj->unk338;
        vtable->update((u8 *)obj + vtable->thisOffset);
    }
}

static inline void obj_base_teardown(u8 *obj, u32 flags)
{
    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjBaseClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/*
 * Tears down an object that forwards to a child: switches it to the forward class,
 * tears the child down through the child's slot8 hook (mode 3), then does the base
 * teardown, which frees the object when flags bit 0 is set.
 */
void obj_teardown(u8 *obj, u32 flags)
{
    struct ChildObj *child;
    struct ObjVtable *vt;

    ((struct ChildObj *)obj)->unk338 = (struct ObjVtable *)gObjForwardChildClass;
    child = ((struct ChildObj *)obj)->child;
    if (child != NULL)
    {
        vt = child->unk338;
        ((u32 (*)())vt->slot8.fn)((u8 *)child + vt->slot8.offset, 3);
    }
    obj_base_teardown(obj, flags);
}
