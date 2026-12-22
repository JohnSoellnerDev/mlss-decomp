/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-
 * object. */

#include "global.h"
#include "struct/room.h"
#include "struct/lo3_bits.h"
#include "struct/bro_stats.h"
#include "struct/sys_keys78.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/pair_sub_actions.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "scene/entity_update.h"
#include "scene/pair_frame.h"
#include "scene/scene_sprites.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_tile_collide.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/ct_link.h"
#include "struct/ct_mid.h"
#include "struct/ct_sprite.h"
#include "struct/ct_anim.h"
#include "struct/ct_aux.h"
#include "struct/ct_list_method.h"
#include "struct/ct_method.h"
#include "struct/ct_vtable.h"
#include "struct/ct_pair.h"
#include "struct/sub_sprite.h"
#include "struct/sub_anim.h"
#include "struct/party.h"
#include "struct/bro_slot.h"
#include "struct/field_obj.h"

/* A flag byte bit by bit (packed, so it is read and written with ldrb/strb). */
struct PairBits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

/* Sets the unit's animation state, or the state that follows while it is in state 1 or 2. */
#define SUB_ANIM_SET_STATE(anim, s)               \
    if ((anim)->state == 1 || (anim)->state == 2) \
        (anim)->nextState = (s);                  \
    else                                          \
        (anim)->state = (s)

static inline void unit_set_speed(struct FieldObj *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

/* Puts the unit's sprite back to its normal size. */
static inline void unit_reset_scale(struct SubSprite *sprite)
{
    sprite->scale6 = 0x100;
    sprite->scale4 = 0x100;
}

void pair_set_mode(struct Room *obj, u32 mode, u32 flag)
{
    struct FieldObj *unit0;
    struct FieldObj *unit1;
    u32 slots;
    u32 b4;

    obj->state246.bits.mode = mode;
    b4 = ((struct PairBits8 *)&obj->flags208)->b4;
    ((struct PairBits8 *)&obj->flags208)->b0 = b4 ^ 1;
    ((struct PairBits8 *)&obj->flags20B)->b7 = 0;
    ((struct PairBits8 *)&obj->flags209)->b5 = 0;
    obj->subA->u.bro.touch.bits.unk352_6 = 0;
    if (obj->subA->index == 0)
    {
        unit0 = obj->subA;
        unit1 = obj->subB;
    }
    else
    {
        unit1 = obj->subA;
        unit0 = obj->subB;
    }
    obj->slotUse.bits.count = 0;
    reset_pair_slots(obj);
    switch (mode)
    {
    case 0:
        if (flag != 0 && overlaps_entry_lists(obj, obj->subB))
        {
            obj->subB->posX = obj->subA->posX;
            obj->subB->posY = obj->subA->posY;
            obj->subB->posZ = obj->subA->posZ;
            obj->subB->zOffset = obj->subA->zOffset;
            obj->subB->prev.posX = obj->subA->prev.posX;
            obj->subB->prev.posY = obj->subA->prev.posY;
            obj->subB->prev.posZ = obj->subA->prev.posZ;
            obj->subB->prev.zOffset = obj->subA->prev.zOffset;
        }
        SUB_ANIM_SET_STATE((struct SubAnim *)obj->subA->u.bro.slot, 0);
        {
            struct FieldObj *sub = obj->subA;
            sub->savedMoveSpeed = obj->move100;
            sub->moveSpeed = obj->move100;
            sub->walkSpeed = obj->move100;
        }
        obj->subA->u.bro.flags.bits.unk358_3 = 0;
        obj->subA->u.bro.touch.bits.unk351_6 = 0;
        obj->subA->flags.bits.unk210_1 = 1;
        obj->subA->flags.bits.passesLedges = 1;
        obj->subA->flags.bits.airborne = 0;
        obj->subA->flags.bits.unk20D_6 = 1;
        obj_set_id((struct FieldObj *)obj->subA, obj->subA->index == 0 ? 0x1001 : 0x1002);
        unit_reset_scale((struct SubSprite *)((struct PairSprite *)obj->subA->sprite));
        obj->subA->flags.bits.unk212_6 = 0;
        obj->subA->spriteOfsY = 0;
        obj->subA->u.bro.flags.bits.unk35B_3 = 0;
        obj->subA->u.bro.flags.bits.unk35B_4 = 0;
        obj->subA->u.bro.flags.bits.unk35B_5 = 0;
        obj->subA->u.bro.flags.bits.unk35B_6 = 0;
        obj->subA->u.bro.touch.bits.unk351_7 = 0;
        obj->subB->u.bro.flags.bits.unk35A_0 = 0;
        obj->subB->u.bro.flags.bits.onTileCorners = 0;
        if (((struct SubAnim *)((u8 *)obj->subA->u.bro.slot))->unk12 != -1)
        {
            obj->subA->u.bro.slot->unk10 = obj->subA->u.bro.slot->unk12[0];
            obj->subA->u.bro.slot->unk12[0] = -1;
        }
        ((struct PairBits8 *)&obj->flags208)->b0 = 1;
        ((struct PairBits8 *)&obj->flags20B)->b4 = 0;
        SUB_ANIM_SET_STATE((struct SubAnim *)obj->subB->u.bro.slot, 0);
        obj->subB->u.bro.flags.bits.unk358_3 = 0;
        obj->subB->u.bro.touch.bits.unk351_6 = 0;
        obj->subB->flags.bits.airborne = 0;
        obj->subB->flags.bits.unk20D_6 = 1;
        obj_set_id((struct FieldObj *)obj->subB, obj->subB->index == 0 ? 0x1001 : 0x1002);
        unit_reset_scale((struct SubSprite *)((struct PairSprite *)obj->subB->sprite));
        obj->subB->flags.bits.unk212_6 = 0;
        obj->subB->spriteOfsY = 0;
        obj->subB->u.bro.flags.bits.onTileCorners = 0;
        if (obj->flags208 & 0x10)
        {
            if (((struct SubAnim *)((u8 *)obj->subB->u.bro.slot))->unk12 != -1)
            {
                obj->subB->u.bro.slot->unk10 = obj->subB->u.bro.slot->unk12[0];
                obj->subB->u.bro.slot->unk12[0] = -1;
            }
        }
        else
        {
            if (((struct SubAnim *)((u8 *)obj->subB->u.bro.slot))->unk12 != -1)
            {
                obj->subB->u.bro.slot->unk12[2] = obj->subB->u.bro.slot->unk12[0];
                obj->subB->u.bro.slot->unk12[0] = -1;
            }
        }
        obj->subB->u.bro.flags.bits.unk35B_3 = 0;
        obj->subB->u.bro.flags.bits.unk35B_4 = 0;
        obj->subB->u.bro.flags.bits.unk35B_5 = 0;
        obj->subB->u.bro.flags.bits.unk35B_6 = 0;
        obj->subB->u.bro.touch.bits.unk351_7 = 0;
        if (obj->flags208 & 0x10)
        {
            struct FieldObj *sub = obj->subB;
            sub->savedMoveSpeed = obj->move100;
            sub->moveSpeed = obj->move100;
            sub->walkSpeed = obj->move100;
        }
        break;
    case 1:
        if (unit0->u.bro.flags.bits.unk35A_2)
            obj_update_stage3_id((struct FieldObj *)unit0);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        SUB_ANIM_SET_STATE((struct SubAnim *)unit0->u.bro.slot, 5);
        unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        unit0->u.bro.flags.bits.unk35B_3 = 0;
        unit0->u.bro.flags.bits.unk35B_5 = 1;
        obj_set_id((struct FieldObj *)unit0, 0x102E);
        if (obj->slotUse.bits.count == 0)
            obj->slotUse.bits.count = 3;
        if (!(obj->flags208 & 0x10) && (obj->flags2D8 & 0x1F) == 0x1F)
            follow_anchor(obj, 0);
        if (((struct SubAnim *)((u8 *)unit0->u.bro.slot))->unk12 == -1)
            unit0->u.bro.slot->unk12[0] = unit0->u.bro.slot->unk10;
        unit0->u.bro.slot->unk10 = 0;
        SUB_ANIM_SET_STATE((struct SubAnim *)unit1->u.bro.slot, 5);
        unit1->u.bro.flags.bits.unk35B_4 = 0;
        unit1->u.bro.flags.bits.unk35B_6 = 0;
        unit1->u.bro.touch.bits.unk351_7 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 2:
        if (unit0->u.bro.flags.bits.unk35A_2)
            obj_update_stage3_id((struct FieldObj *)unit0);
        SUB_ANIM_SET_STATE((struct SubAnim *)unit0->u.bro.slot, 0xB);
        unit_set_speed(unit0, 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        unit0->u.bro.flags.bits.unk35B_3 = 1;
        unit0->u.bro.flags.bits.unk35B_5 = 0;
        obj_set_id((struct FieldObj *)unit0, 0x1028);
        SUB_ANIM_SET_STATE((struct SubAnim *)unit1->u.bro.slot, 0xB);
        unit1->u.bro.flags.bits.unk35B_4 = 0;
        unit1->u.bro.flags.bits.unk35B_6 = 0;
        unit1->u.bro.touch.bits.unk351_7 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit1, 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 3:
        if (unit1->u.bro.flags.bits.unk35A_2)
            obj_update_stage3_id((struct FieldObj *)unit1);
        SUB_ANIM_SET_STATE((struct SubAnim *)unit1->u.bro.slot, 6);
        unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        obj_set_id((struct FieldObj *)unit1, 0x1043);
        unit1->u.bro.flags.bits.unk35B_4 = 1;
        unit1->u.bro.flags.bits.unk35B_6 = 0;
        unit1->flags.bits.airborne = 1;
        unit1->flags.bits.unk210_1 = 0;
        unit1->flags.bits.passesLedges = 0;
        unit1->u.bro.touch.bits.unk352_6 = 1;
        unit1->u.bro.touch.bits.unk351_7 = 0;
        if ((obj->flags208 & 0x10) || (unit1->u.bro.touch.bits.unk352_7))
        {
            if (((struct SubAnim *)((u8 *)unit1->u.bro.slot))->unk12 == -1)
                unit1->u.bro.slot->unk12[0] = unit1->u.bro.slot->unk10;
        }
        else
        {
            if (((struct SubAnim *)((u8 *)unit1->u.bro.slot))->unk14 != -1)
                unit1->u.bro.slot->unk12[0] = unit1->u.bro.slot->unk12[2];
            unit1->u.bro.slot->unk12[2] = unit1->u.bro.slot->unk10;
        }
        unit1->u.bro.slot->unk10 = 0;
        SUB_ANIM_SET_STATE((struct SubAnim *)unit0->u.bro.slot, 6);
        unit0->u.bro.flags.bits.unk35B_3 = 0;
        unit0->u.bro.flags.bits.unk35B_5 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 4:
        if (unit1->u.bro.flags.bits.unk35A_2)
            obj_update_stage3_id((struct FieldObj *)unit1);
        SUB_ANIM_SET_STATE((struct SubAnim *)unit1->u.bro.slot, 9);
        unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        unit1->u.bro.flags.bits.unk35B_4 = 0;
        unit1->u.bro.flags.bits.unk35B_6 = 1;
        unit1->u.bro.touch.bits.unk351_7 = 1;
        obj_set_id((struct FieldObj *)unit1, 0x1046);
        if ((obj->flags208 & 0x10) || (unit1->u.bro.touch.bits.unk352_7))
        {
            if (((struct SubAnim *)((u8 *)unit1->u.bro.slot))->unk12 == -1)
                unit1->u.bro.slot->unk12[0] = unit1->u.bro.slot->unk10;
        }
        else
        {
            if (((struct SubAnim *)((u8 *)unit1->u.bro.slot))->unk14 != -1)
                unit1->u.bro.slot->unk12[0] = unit1->u.bro.slot->unk12[2];
            unit1->u.bro.slot->unk12[2] = unit1->u.bro.slot->unk10;
        }
        unit1->u.bro.slot->unk10 = 0;
        SUB_ANIM_SET_STATE((struct SubAnim *)unit0->u.bro.slot, 9);
        unit0->u.bro.flags.bits.unk35B_3 = 0;
        unit0->u.bro.flags.bits.unk35B_5 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    }
    ((struct PairBits8 *)&obj->flags20A)->b3 = 0;
    obj->subA->action = 0;
    obj->subA->flags.bits.state = 3;
    if ((obj->flags208 & 0x10) || (s16)obj->subB->action > 12)
    {
        obj->subB->action = 0;
        obj->subB->flags.bits.state = 3;
    }
    unlink_d54((struct Sprite *)((struct PairSprite *)obj->subA->u.bro.attached));
    unlink_d54((struct Sprite *)((struct PairSprite *)obj->subB->u.bro.attached));
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, ((struct PairBits8 *)&obj->flags208)->b4, 0);
    pair_turn_and_sample(obj, 0);
}

struct SyncPair
{
    u8 filler0[0x200];
    struct FieldObj *subs[2];
};

struct SyncMode
{
    u8 lo5 : 5;
    u8 mode : 3;
} __attribute__((packed));

struct SyncPose
{
    u8 lo2 : 2;
    u8 pose : 2;
    u8 hi4 : 4;
} __attribute__((packed));

struct SyncSel
{
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

struct SyncSubSel
{
    u8 filler0[0x353];
    u8 lo4 : 4;
    u8 sel : 2;
    u8 hi2 : 2;
} __attribute__((packed));

/* Sets the second sub-object's sel (+0x353 bits 4-5) from the first one's. A first with sel 1-3
 * that isn't in pose 3 (+0x26 bits 2-3) passes its sel on unchanged. Otherwise, if the second is
 * in pose 3, it gets a base (0 for sel 0, or sel 1 with unk25C == -1; 1 for the rest) plus 1
 * unless it faces direction 2 or 6 (+2 bits 5-7, 8-way); if not, it gets 0 for sel 0-1 and 1
 * for sel 2-3. */
void sync_mode_353(struct SyncPair *pair)
{
    struct FieldObj *second;
    struct FieldObj *first;
    u16 sel;
    u8 facing;

    second = pair->subs[1];
    facing = ((struct SyncMode *)&second->heading)->mode;
    first = pair->subs[0];
    if (((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel != 0)
    {
        if (((struct SyncPose *)&first->touch.bytes.b26)->pose == 3)
        {
            if (((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel == 1)
            {
                if (((struct SyncPose *)&second->touch.bytes.b26)->pose == 3)
                {
                    if (first->jumpFrame == -1)
                    {
                        if (facing == 6 || facing == 2)
                            ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 0;
                        else
                            ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 1;
                    }
                    else
                    {
                        if (facing == 6 || facing == 2)
                        {
                            sel = ((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel;
                            ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = sel;
                        }
                        else
                            ((struct SyncSubSel *)second)->sel =
                                ((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel + 1;
                    }
                }
                else
                {
                    ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 0;
                }
            }
            else
            {
                if (((struct SyncPose *)&second->touch.bytes.b26)->pose == 3)
                {
                    if (facing == 6 || facing == 2)
                        ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 1;
                    else
                        ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 2;
                }
                else
                {
                    ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 1;
                }
            }
        }
        else
        {
            sel = ((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel;
            ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = sel;
        }
    }
    else
    {
        if (((struct SyncPose *)&second->touch.bytes.b26)->pose == 3)
        {
            if (facing == 6 || facing == 2)
            {
                sel = ((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel;
                ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = sel;
            }
            else
                ((struct SyncSubSel *)second)->sel =
                    ((struct SyncSel *)&first->u.bro.touch.bytes.b353)->sel + 1;
        }
        else
        {
            ((struct SyncSel *)&second->u.bro.touch.bytes.b353)->sel = 0;
        }
    }
}

struct CtLo7
{
    u8 lo7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

struct CtBit2
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
} __attribute__((packed));

struct CtBit5
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
} __attribute__((packed));

struct CtLo3
{
    u8 lo3 : 3;
    u8 hi5 : 5;
} __attribute__((packed));

static inline void anim_set_lo7(struct CtAnim *anim, u8 value)
{
    struct CtLo7 bits = *(struct CtLo7 *)&anim->bits16;

    bits.lo7 = value;
    *(struct CtLo7 *)&anim->bits16 = bits;
}

// Per-frame step for the pair's two sub-objects. While flags358 bit 3 is clear and the A, B and
// D-pad keys are all enabled in gSys, a sub-object that is idle (flags35B bits 3-6 clear, unk4 0,
// party member unkE <= 1) is put into state 4. Any other sub-object with flags35A bit 2 set gets
// its stage-3 id update instead.
void update_sub_objects(struct SyncPair *pair)
{
    if ((pair->subs[0]->u.bro.flags.bytes.b358 & 8) ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) !=
            (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->subs[0]->u.bro.flags.bytes.b35A & 4)
            obj_update_stage3_id((struct FieldObj *)pair->subs[0]);
        if (pair->subs[1]->u.bro.flags.bytes.b35A & 4)
            obj_update_stage3_id((struct FieldObj *)pair->subs[1]);
    }
    else
    {
        if ((pair->subs[0]->u.bro.flags.bytes.b35B & 0x78) == 0 && ((s16)pair->subs[0]->action) == 0 &&
            gParty->bros[pair->subs[0]->index].hp <= 1)
            obj_start_state_4((struct FieldObj *)pair->subs[0]);
        else if (pair->subs[0]->u.bro.flags.bytes.b35A & 4)
            obj_update_stage3_id((struct FieldObj *)pair->subs[0]);
        if ((pair->subs[1]->u.bro.flags.bytes.b35B & 0x78) == 0 && ((s16)pair->subs[1]->action) == 0 &&
            gParty->bros[pair->subs[1]->index].hp <= 1)
            obj_start_state_4((struct FieldObj *)pair->subs[1]);
        else if (pair->subs[1]->u.bro.flags.bytes.b35A & 4)
            obj_update_stage3_id((struct FieldObj *)pair->subs[1]);
    }
}

u8 try_engage_pair(struct CtPair *room, struct FieldObj *sub, ByteArg engage, u8 zoneFlag, ByteArg flag2);

void pair_frame_update(struct CtPair *room)
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct FieldObj **entries;

    if (test_flag(gSaveData + 0x38C, NULL, 0x2A2))
    {
        anim_set_lo7(((struct CtAnim *)room->subs[0]->u.bro.slot), 0x7F);
        anim_set_lo7(((struct CtAnim *)room->subs[1]->u.bro.slot), 0x7F);
    }
    else
    {
        anim_set_lo7(((struct CtAnim *)room->subs[0]->u.bro.slot), 0);
        anim_set_lo7(((struct CtAnim *)room->subs[1]->u.bro.slot), 0);
    }
    locked = room->flags2B8 >> 4;
    locked &= 1;
    if (room->action != 0)
    {
        if (room->flags2B8 & 0x10)
        {
            update_sub_pair((struct Room *)room);
            if (!(room->subs[0]->u.bro.touch.bytes.b353 & 2))
                update_linked_pos((struct FieldObj *)room->subs[0], (void **)room->entries, 0,
                                  ((room->flagsFB >> 2) ^ 1) & 1);
            if ((room->flags208 & 0x10) && !(room->subs[1]->u.bro.touch.bytes.b353 & 2))
                update_linked_pos((struct FieldObj *)room->subs[1], (void **)room->entries, 0,
                                  ((room->flagsFB >> 2) ^ 1) & 1);
            if (room->subs[1]->prev.zOffset < 0 && room->subs[1]->zOffset == 0)
                room->subs[1]->zOffset = room->subs[0]->zOffset;
        }
        for (i = 2, entries = room->entries; i < room->count10B; i++)
            obj_try_ride_platform((struct FieldObj *)room->entries[i], (struct FieldObj **)room->entries);
        obj_update_entities((struct EntObj *)room);
        process_obj_entries((struct EntObj *)room);
        obj_try_ride_platform((struct FieldObj *)entries[0], (struct FieldObj **)entries);
        obj_try_ride_platform((struct FieldObj *)entries[1], (struct FieldObj **)entries);
    }
    if (room->flagsFB & 4)
    {
        if (!(room->subs[0]->move.bytes.b2B5 & 0xF) && !(room->subs[1]->move.bytes.b2B5 & 0xF))
        {
            if (((s16)room->subs[0]->action) <= 1)
                room->subs[0]->u.bro.maxZ = room->subs[0]->posZ + 0x1E00;
            if (((s16)room->subs[1]->action) <= 1)
                room->subs[1]->u.bro.maxZ = room->subs[1]->posZ + 0x1E00;
            if (((s16)room->subs[0]->action) == 4 && ((s16)room->subs[1]->action) == 4)
            {
                room->subs[0]->walkSpeed = 0x200;
                room->subs[1]->walkSpeed = 0x200;
            }
            else if (((s16)room->subs[0]->action) <= 1 || ((s16)room->subs[1]->action) <= 1)
            {
                room->subs[0]->walkSpeed = 0x100;
                room->subs[1]->walkSpeed = 0x100;
            }
            if (room->subs[0]->moveSpeed < room->subs[0]->walkSpeed)
            {
                room->subs[0]->moveSpeed += 0x10;
                if (room->subs[0]->moveSpeed > room->subs[0]->walkSpeed)
                    room->subs[0]->moveSpeed = room->subs[0]->walkSpeed;
            }
            else if (room->subs[0]->moveSpeed > room->subs[0]->walkSpeed)
            {
                room->subs[0]->moveSpeed -= 8;
                if (room->subs[0]->moveSpeed < room->subs[0]->walkSpeed)
                    room->subs[0]->moveSpeed = room->subs[0]->walkSpeed;
            }
            room->subs[1]->moveSpeed = room->subs[0]->moveSpeed;
        }
    }
    if ((room->action >= 1 && room->action <= 5) || room->action == 10 || room->action == 11 ||
        room->action == 12 || room->action == 13 || room->action == 14)
    {
        switch (((s16)room->subs[0]->action))
        {
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 58:
        case 62:
        case 63:
        case 70:
        case 71:
        case 72:
            update_sub_state((struct FollowObj *)room, (struct FollowObj *)room->subs[0]);
            break;
        default:
            follow_obj_move_step((struct FollowObj *)room, (u16 *)room->followD0);
            {
                struct FieldObj *s = room->subs[0];

                if (((s16)s->action) == 3 || ((s16)s->action) == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion((struct FieldObj *)room->subs[0], room->entries);
            if (((s16)room->subs[0]->action) == 4 && !(room->subs[0]->move.bytes.b2B5 & 0xF))
            {
                if (((struct CtLo3 *)(u16 *)&room->subs[0]->flags.bytes.b214)->lo3 == 4 &&
                    (((struct CtSprite *)room->subs[0]->sprite)->flags12 & 8) &&
                    --room->subs[0]->u.bro.counter == 0)
                    ((struct CtLo3 *)(u16 *)&room->subs[0]->flags.bytes.b214)->lo3 = 5;
                if (room->subs[0]->posZ + room->subs[0]->zOffset > room->subs[0]->u.bro.maxZ)
                    room->subs[0]->zOffset = room->subs[0]->u.bro.maxZ - room->subs[0]->posZ;
            }
            break;
        }
        if (!(room->flags2B8 & 0x10))
            update_sub_frame(room, room->subs[0]);
        if ((room->subs[0]->u.bro.flags.bytes.b35B & 8) && ((s16)room->subs[0]->action) <= 4)
        {
            hit = obj_find_hit_entry((struct Room *)room, (struct Desc *)room->subs[0]);
            if (hit != -1)
            {
                if ((((struct CtAux *)room->subs[0]->u.bro.attached)->flags12 & 0x20) ||
                    ((struct CtAux *)room->subs[0]->u.bro.attached)->kind16 != 0x54)
                {
                    obj_setup_aux_1054((struct FieldObj *)room->subs[0]);
                    serial_schedule(0, 0x1E, 0);
                }
                if (hit & 0x80)
                {
                    ((struct CtAux *)room->subs[0]->u.bro.attached)->unk4 = 0xB3;
                    ((struct CtAux *)room->subs[0]->u.bro.attached)->unk6 = 0xB3;
                }
                else
                {
                    ((struct CtAux *)room->subs[0]->u.bro.attached)->unk4 = 0x100;
                    ((struct CtAux *)room->subs[0]->u.bro.attached)->unk6 = 0x100;
                }
            }
            else
            {
                struct CtAux *aux = (struct CtAux *)room->subs[0]->u.bro.attached;

                if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
                {
                    unlink_d54((struct Sprite *)aux);
                    serial_enter_phase_1();
                }
            }
        }
        mark_link_entry((struct Room *)room, (struct FieldObj *)room->subs[0]);
        if (!(room->flags2B8 & 0x10))
        {
            if (!locked)
                queue_sub_motion((struct Room *)room);
            if (!(room->flags2B8 & 0x10) && (room->subs[0]->u.bro.touch.bytes.b353 & 8) &&
                room->subs[0]->jumpFrame == -1 && !(room->subs[0]->move.bytes.b2B5 & 7))
                update_facing_bits((struct FieldObj *)room->subs[0]);
        }
        if (room->flags208 & 0x10)
        {
            struct FieldObj *s = room->subs[1];

            if (!((*(u16 *)&s->flags.bytes.b214) & 0x180))
            {
                struct CtSprite *spr = (struct CtSprite *)s->sprite;

                s->animSpeed = spr->frame20 =
                    (((s16)s->action) == 1) ? (s->moveSpeed / 32) : (room->flagsFB >> 3);
            }
        }
        switch (((s16)room->subs[1]->action))
        {
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 58:
        case 62:
        case 63:
        case 70:
        case 71:
        case 72:
            update_sub_state((struct FollowObj *)room, (struct FollowObj *)room->subs[1]);
            break;
        default:
            anchor_frame_update((struct FollowObj *)room);
            {
                struct FieldObj *s = room->subs[1];

                if (((s16)s->action) == 3 || ((s16)s->action) == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->speedZ < floor)
                        s->speedZ = floor;
                }
            }
            child_forward_obj_step_motion((struct FieldObj *)room->subs[1], room->entries);
            if (((s16)room->subs[1]->action) == 4 && !(room->subs[1]->move.bytes.b2B5 & 0xF))
            {
                if (((struct CtLo3 *)(u16 *)&room->subs[1]->flags.bytes.b214)->lo3 == 4 &&
                    (((struct CtSprite *)room->subs[1]->sprite)->flags12 & 8) &&
                    --room->subs[1]->u.bro.counter == 0)
                    ((struct CtLo3 *)(u16 *)&room->subs[1]->flags.bytes.b214)->lo3 = 5;
                if (room->subs[1]->posZ + room->subs[1]->zOffset > room->subs[1]->u.bro.maxZ)
                    room->subs[1]->zOffset = room->subs[1]->u.bro.maxZ - room->subs[1]->posZ;
            }
            break;
        }
        if (!(room->flags208 & 0x10))
        {
            update_sub_frame(room, room->subs[1]);
            if (!(room->flags2B8 & 0x10) && (room->subs[1]->u.bro.touch.bytes.b353 & 8))
                update_facing_bits((struct FieldObj *)room->subs[1]);
            scan_ledge_contact((struct Room *)room, (struct FieldObj *)room->subs[0]);
            scan_ledge_contact((struct Room *)room, (struct FieldObj *)room->subs[1]);
        }
        else if (!(room->flags2B8 & 0x10))
        {
            if (room->subs[1]->flags.bytes.b20C & 0x60)
            {
                struct FieldObj *s = room->subs[1];
                struct CtListMethod *m = &((struct CtVtable *)s->klass)->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[((struct CtBit2 *)&room->flags208)->bit2], 1,
                      0);
            }
            if (((struct CtMid *)&room->state246)->mid == 3 && room->pStart != 0)
            {
                struct FieldObj *s = room->subs[1];
                struct CtListMethod *m = &((struct CtVtable *)s->klass)->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
            }
            if (room->aStart != 0)
            {
                struct FieldObj *s = room->subs[1];
                struct CtListMethod *m = &((struct CtVtable *)s->klass)->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[room->aStart], room->aCount, 0);
            }
            if (room->eStart != 0)
                first = room->eStart;
            else if (room->fStart != 0)
                first = room->fStart;
            else if (room->dStart != 0)
                first = room->dStart;
            else
                first = 0;
            if (first > 0)
            {
                struct FieldObj *s = room->subs[1];
                struct CtListMethod *m = &((struct CtVtable *)s->klass)->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[first], room->count10B - first, 0);
            }
            if ((room->subs[1]->move.bytes.b2B5 & 8) && room->subs[1]->jumpFrame == -1)
            {
                obj_stop_motion((struct FieldObj *)room->subs[1]);
                room->subs[1]->moveSpeed = room->subs[0]->moveSpeed;
            }
            {
                struct FieldObj *s = room->subs[1];
                struct CtMethod *step = &((struct CtVtable *)s->klass)->step68;
                step->fn((u8 *)s + step->thisOffset);
            }
            fell = obj_follow_step((struct FollowObj *)room);
            update_linked_pos((struct FieldObj *)room->subs[1], (void **)room->entries, 0, 0);
            if (!(room->subs[0]->touch.bytes.b26 & 0xC) && !(room->subs[1]->touch.bytes.b26 & 0xC) &&
                ((room->subs[0]->prev.touch.bytes.b26 & 0xC) == 0xC ||
                 (room->subs[1]->prev.touch.bytes.b26 & 0xC) == 0xC))
            {
                room->subs[1]->posX = room->subs[1]->prev.posX;
                room->subs[1]->posY = room->subs[1]->prev.posY;
                pair_turn_and_sample((struct Room *)room, 0);
            }
            sync_mode_353((struct SyncPair *)room);
            if (fell)
                room->subs[1]->zOffset = 0;
            if ((room->flags208 & 0x20) &&
                ((room->subs[1]->prev.zOffset == 0 && room->subs[1]->zOffset > 0 &&
                  room->subs[1]->posZ + room->subs[1]->zOffset <= room->subs[1]->prev.posZ) ||
                 room->subs[0]->posZ == room->subs[1]->posZ))
                ((struct CtBit5 *)&room->flags208)->bit5 = 0;
            if ((room->flags208 & 0x10) && !(room->subs[0]->u.bro.flags.bytes.b359 & 0x10) &&
                room->subs[1]->jumpFrame == -1 &&
                room->subs[0]->posZ + room->subs[0]->zOffset < room->subs[1]->posZ + room->subs[1]->zOffset &&
                obj_compare_depth((struct FieldObj *)room->subs[0], (struct FieldObj *)room->subs[1]))
                ((struct CtBit5 *)&room->flags208)->bit5 = 1;
            scan_ledge_contact((struct Room *)room, (struct FieldObj *)room->subs[0]);
        }
        if (!(room->flagsF9 & 0x30))
        {
            obj_update_contacts(room, room->subs[0], room->flags209 & 1);
            obj_update_contacts(room, room->subs[1], room->flags209 & 1);
        }
        if (room->action == 2 && (room->flags208 & 0x18) == 8 &&
            ((struct CtMid *)&room->state246)->mid != 3 && !obj_on_tile_18((struct TileObj *)room->subs[1]) &&
            (room->subs[0]->zOffset == 0 || room->subs[0]->standingOn != -1) &&
            (room->subs[1]->zOffset == 0 || room->subs[1]->standingOn != -1) &&
            (room->subs[0]->posZ + room->subs[0]->zOffset == room->subs[1]->posZ + room->subs[1]->zOffset ||
             (((struct SyncSel *)&room->subs[0]->touch.bytes.b26)->sel &
              ((struct SyncSel *)&room->subs[1]->touch.bytes.b26)->sel) != 0))
        {
            s32 other;

            link = ((struct CtLink *)&room->subs[0]->u.bro.contact.byte)->idx;
            other = ((struct CtBit2 *)&room->flags208)->bit2;
            if (link == (other ^ 1) &&
                ((struct CtLink *)&room->subs[0]->u.bro.prevContact.byte)->idx == link &&
                room->subs[0]->u.bro.unk342 == -1)
            {
                obj_shift_state_slots((struct FieldObj *)room->subs[0]);
                ((struct CtAnim *)room->subs[1]->u.bro.slot)->unk0 =
                    ((struct CtAnim *)room->subs[0]->u.bro.slot)->unk0;
                if (((struct CtAnim *)room->subs[0]->u.bro.slot)->unk14 != -1)
                {
                    ((struct CtAnim *)room->subs[0]->u.bro.slot)->unk10 =
                        ((struct CtAnim *)room->subs[0]->u.bro.slot)->unk14;
                    ((struct CtAnim *)room->subs[0]->u.bro.slot)->unk14 = 0xFF;
                }
                if (((struct CtAnim *)room->subs[1]->u.bro.slot)->unk14 != -1)
                {
                    ((struct CtAnim *)room->subs[1]->u.bro.slot)->unk10 =
                        ((struct CtAnim *)room->subs[1]->u.bro.slot)->unk14;
                    ((struct CtAnim *)room->subs[1]->u.bro.slot)->unk14 = 0xFF;
                }
                update_pair_facing((struct FollowObj *)room, 1, 1);
                follow_anchor((struct Room *)room, 0);
            }
        }
        if (!(room->flags209 & 1) &&
            try_engage_pair(room, room->subs[0], (u8)1, ((room->flagsFB >> 2) ^ 1) & 1, (u8)0))
        {
            struct FieldObj *a = room->subs[0];
            struct FieldObj *b;

            a->speedY = 0;
            a->speedX = 0;
            b = room->subs[1];
            b->speedY = 0;
            b->speedX = 0;
        }
    }
    else
    {
        process_obj_entries((struct EntObj *)room);
        obj_shift_state_slots((struct FieldObj *)room->subs[0]);
        obj_shift_state_slots((struct FieldObj *)room->subs[1]);
    }
    if (((s16)room->subs[0]->action) <= 4)
        flags_obj_update_stage((struct FieldObj *)room->subs[0], (room->flagsFB >> 2) & 1);
    if (((s16)room->subs[1]->action) <= 4)
        flags_obj_update_stage((struct FieldObj *)room->subs[1], (room->flagsFB >> 2) & 1);
    if ((room->flagsFB & 4) && (room->flags208 & 0x10) && !(room->subs[0]->move.bytes.b2B5 & 0xF) &&
        !(room->subs[1]->move.bytes.b2B5 & 0xF) && ((s16)room->subs[0]->action) <= 1 &&
        ((s16)room->subs[1]->action) <= 1 &&
        (room->subs[0]->prev.action == 4 || room->subs[1]->prev.action == 4))
        pair_turn_and_sample((struct Room *)room, 0);
}

/* Refreshes one sub-object of a room for the frame: hands it the room's entry lists to
 * process (the held object first, when it's holding one), advances its motion and step,
 * then snaps it to the tile edge and updates its linked position. */
void update_sub_frame(struct CtPair *room, struct FieldObj *bro)
{
    s32 firstIndex;

    if (bro->u.bro.flags.bytes.b35B & 0x10)
    {
        if (bro->u.bro.partner != NULL)
        {
            struct CtListMethod *m = &((struct CtVtable *)bro->klass)->list60;
            m->fn((u8 *)bro + m->thisOffset, &bro->u.bro.partner, 1, 0);
        }
        {
            struct CtListMethod *m = &((struct CtVtable *)bro->klass)->list60;
            m->fn((u8 *)bro + m->thisOffset, room->entries, room->count10B, 1);
        }
    }
    else
    {
        if (!(room->flags209 & 1) && room->pStart != 0)
        {
            struct CtListMethod *m = &((struct CtVtable *)bro->klass)->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
        }
        if (room->aStart != 0)
        {
            struct CtListMethod *m = &((struct CtVtable *)bro->klass)->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->aStart], room->aCount, 0);
        }
        if (room->cStart != 0 && bro->index == 1 && ((struct CtMid *)&room->state246)->mid == 4)
            firstIndex = room->cStart;
        else if (room->eStart != 0)
            firstIndex = room->eStart;
        else if (room->fStart != 0)
            firstIndex = room->fStart;
        else if (room->dStart != 0)
            firstIndex = room->dStart;
        else
            firstIndex = 0;
        if (firstIndex > 0)
        {
            struct CtListMethod *m = &((struct CtVtable *)bro->klass)->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[firstIndex], room->count10B - firstIndex, 0);
        }
    }
    obj_advance_motion((struct FieldObj *)bro);
    {
        struct CtMethod *step = &((struct CtVtable *)bro->klass)->step68;
        step->fn((u8 *)bro + step->thisOffset);
    }
    snap_to_tile_edge((struct TileObj *)bro);
    update_linked_pos((struct FieldObj *)bro, (void **)room->entries, 0, 0);
}
