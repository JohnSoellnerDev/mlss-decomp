/* Pair object mode setting and the per-frame update of its two sub-objects and of one room sub-
 * object. */

#include "global.h"
#include "struct/lo3_bits.h"
#include "struct/party_member.h"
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

extern struct Sys gSys;

/* What a pair unit's sprite (SubObjA.sprite) holds at 4 and 6. */
struct SubSprite
{
    u8 filler0[4];
    u16 scale4; /* 0x100: 1.0 */
    u16 scale6;
};

/* SubObjA.anim368. */
struct SubAnim
{
    u8 state;
    u8 nextState; /* set instead of state while state is 1 or 2 */
    u8 filler2[0x10 - 0x2];
    s8 unk10;
    u8 filler11;
    s8 unk12;
    u8 filler13;
    s8 unk14;
};

/* One of the pair's two units (SceneObj.subA / subB). */
struct SubObjA
{
    u8 filler0[4];
    s16 unk4;
    u8 filler6[0xC - 0x6];
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x34 - 0x1C];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54; /* 0 for the first of the pair */
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 flags214;
    u8 filler215[0x23B - 0x215];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 half23E;
    u16 half240;
    u8 filler242[0x260 - 0x242];
    u16 half260;
    u8 filler262[0x294 - 0x262];
    struct SubSprite *sprite;
    u8 filler298[0x351 - 0x298];
    u8 flags351;
    u8 flags352;
    u8 filler353[0x358 - 0x353];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SubAnim *anim368;
    void *aux36C;
};

struct ObjSlot
{
    u8 unk0;
    u8 filler1;
    u8 unk2;
    u8 filler3[8 - 3];
    void *ptrA;
    void *ptrB;
    u8 unk10;
    u8 unk11;
    u8 unk12[4];
    u8 unk16 : 7;
    u8 flag16 : 1;
    u8 filler17;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x1C - 0x01];
    struct SceneTable *table;
    u8 filler20[0x24 - 0x20];
    u8 *blocks;
    void *entities[32];
    void *heapBufs[8];
    u16 *idTable;
    u8 filler0CC[0xF0 - 0xCC];
    u32 dirtyMask;
    u16 unkF4;
    u16 unkF6;
    u8 keyFlags;
    u8 pending;
    u8 filler0FA;
    u8 flagsFB;
    u16 fc;
    u8 filler0FE[0x100 - 0xFE];
    u16 half100;
    u8 filler102[0x10B - 0x102];
    u8 childCount;
    u8 idCount;
    u8 filler10D[0x112 - 0x10D];
    u8 itemFlag;
    u8 itemCount;
    u8 filler114[0x12B - 0x114];
                s8 slot; // 0x12B: the object's scene slot (set_scene_slot)
      u8 state12C;
    u8 flags12D;
    u8 filler12E[0x200 - 0x12E];
    struct SubObjA *subA;
    struct SubObjA *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    struct ObjSlot slots[2];
    u8 filler23C[0x246 - 0x23C];
    u8 mode246;
    u8 filler247[0x26B - 0x247];
    u8 flags26B;
    u8 filler26C[0x274 - 0x26C];
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX;        // view's top-left corner on the map, pixels
    u16 scrollY;
    s16 camX;
    s16 camY;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth;       // pixels
    u16 mapHeight;
    u8 unk28A;
    u8 unk28B;
    u8 unk28C;
    u8 unk28D;
    u8 unk28E;
    u8 unk28F;
    u8 filler290[0x2AC - 0x290];
    u16 saved2AC;
    u8 filler2AE[0x2B4 - 0x2AE];
    u16 half2B4;
    u8 filler2B6[0x2D8 - 0x2B6];
    u8 flags2D8;
    u8 filler2D9[0x2EC - 0x2D9];
    u16 scrollFromX;    // a scroll move (see sprites_obj_set_move_target): start,
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX;      // target,
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime;     // frames done,
    u16 scrollDuration; // frames in all,
    u8 scrollAngle;     // direction (256 to a turn)
    u8 filler2FF[0x304 - 0x2FF];
    void *resource;
    u8 filler308[0x314 - 0x308];
    void *child;
};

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

/* SceneObj.mode246: bits 2-4 hold the pair's mode (pair_set_mode). */
struct Mode246Bits
{
    u8 lo2 : 2;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

/* Sets the unit's animation state, or the state that follows while it is in state 1 or 2. */
#define SUB_ANIM_SET_STATE(anim, s)                       \
    if ((anim)->state == 1 || (anim)->state == 2)         \
        (anim)->nextState = (s);                          \
    else                                                  \
        (anim)->state = (s)

static inline void unit_set_speed(struct SubObjA *sub, s32 speed)
{
    sub->half240 = speed;
    sub->half23E = speed;
    sub->half260 = speed;
}

/* Puts the unit's sprite back to its normal size. */
static inline void unit_reset_scale(struct SubSprite *sprite)
{
    sprite->scale6 = 0x100;
    sprite->scale4 = 0x100;
}

void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag)
{
    struct SubObjA *unit0;
    struct SubObjA *unit1;
    u32 slots;
    u32 b4;

    ((struct Mode246Bits *)&obj->mode246)->mode = mode;
    b4 = ((struct PairBits8 *)&obj->flags208)->b4;
    ((struct PairBits8 *)&obj->flags208)->b0 = b4 ^ 1;
    ((struct PairBits8 *)&obj->flags20B)->b7 = 0;
    ((struct PairBits8 *)&obj->flags209)->b5 = 0;
    ((struct PairBits8 *)&obj->subA->flags352)->b6 = 0;
    if (obj->subA->unk54 == 0)
    {
        unit0 = obj->subA;
        unit1 = obj->subB;
    }
    else
    {
        unit1 = obj->subA;
        unit0 = obj->subB;
    }
    ((struct Hi3Bits *)&obj->flags26B)->hi3 = 0;
    reset_pair_slots(obj);
    switch (mode)
    {
    case 0:
        if (flag != 0 && overlaps_entry_lists(obj, (struct SubPart *)obj->subB))
        {
            obj->subB->unkC = obj->subA->unkC;
            obj->subB->unk10 = obj->subA->unk10;
            obj->subB->unk14 = obj->subA->unk14;
            obj->subB->unk18 = obj->subA->unk18;
            obj->subB->unk34 = obj->subA->unk34;
            obj->subB->unk38 = obj->subA->unk38;
            obj->subB->unk3C = obj->subA->unk3C;
            obj->subB->unk40 = obj->subA->unk40;
        }
        SUB_ANIM_SET_STATE(obj->subA->anim368, 0);
        {
            struct SubObjA *sub = obj->subA;
            sub->half240 = obj->half100;
            sub->half23E = obj->half100;
            sub->half260 = obj->half100;
        }
        ((struct PairBits8 *)&obj->subA->flags358)->b3 = 0;
        ((struct PairBits8 *)&obj->subA->flags351)->b6 = 0;
        ((struct PairBits8 *)&obj->subA->flags210)->b1 = 1;
        ((struct PairBits8 *)&obj->subA->flags210)->b2 = 1;
        ((struct PairBits8 *)&obj->subA->flags20D)->b5 = 0;
        ((struct PairBits8 *)&obj->subA->flags20D)->b6 = 1;
        obj_set_id((struct UnitObj *)obj->subA, obj->subA->unk54 == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subA->sprite);
        ((struct PairBits8 *)&obj->subA->flags212)->b6 = 0;
        obj->subA->unk23B = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b3 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b4 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b5 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b6 = 0;
        ((struct PairBits8 *)&obj->subA->flags351)->b7 = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b0 = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b1 = 0;
        if (obj->subA->anim368->unk12 != -1)
        {
            obj->subA->anim368->unk10 = obj->subA->anim368->unk12;
            obj->subA->anim368->unk12 = -1;
        }
        ((struct PairBits8 *)&obj->flags208)->b0 = 1;
        ((struct PairBits8 *)&obj->flags20B)->b4 = 0;
        SUB_ANIM_SET_STATE(obj->subB->anim368, 0);
        ((struct PairBits8 *)&obj->subB->flags358)->b3 = 0;
        ((struct PairBits8 *)&obj->subB->flags351)->b6 = 0;
        ((struct PairBits8 *)&obj->subB->flags20D)->b5 = 0;
        ((struct PairBits8 *)&obj->subB->flags20D)->b6 = 1;
        obj_set_id((struct UnitObj *)obj->subB, obj->subB->unk54 == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subB->sprite);
        ((struct PairBits8 *)&obj->subB->flags212)->b6 = 0;
        obj->subB->unk23B = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b1 = 0;
        if (obj->flags208 & 0x10)
        {
            if (obj->subB->anim368->unk12 != -1)
            {
                obj->subB->anim368->unk10 = obj->subB->anim368->unk12;
                obj->subB->anim368->unk12 = -1;
            }
        }
        else
        {
            if (obj->subB->anim368->unk12 != -1)
            {
                obj->subB->anim368->unk14 = obj->subB->anim368->unk12;
                obj->subB->anim368->unk12 = -1;
            }
        }
        ((struct PairBits8 *)&obj->subB->flags35B)->b3 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b4 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b5 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b6 = 0;
        ((struct PairBits8 *)&obj->subB->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
        {
            struct SubObjA *sub = obj->subB;
            sub->half240 = obj->half100;
            sub->half23E = obj->half100;
            sub->half260 = obj->half100;
        }
        break;
    case 1:
        if (unit0->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)unit0);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        SUB_ANIM_SET_STATE(unit0->anim368, 5);
        unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 1;
        obj_set_id((struct UnitObj *)unit0, 0x102E);
        if (((struct Hi3Bits *)&obj->flags26B)->hi3 == 0)
            ((struct Hi3Bits *)&obj->flags26B)->hi3 = 3;
        if (!(obj->flags208 & 0x10) && (obj->flags2D8 & 0x1F) == 0x1F)
            follow_anchor(obj, 0);
        if (unit0->anim368->unk12 == -1)
            unit0->anim368->unk12 = unit0->anim368->unk10;
        unit0->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit1->anim368, 5);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 2:
        if (unit0->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)unit0);
        SUB_ANIM_SET_STATE(unit0->anim368, 0xB);
        unit_set_speed(unit0, 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 1;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        obj_set_id((struct UnitObj *)unit0, 0x1028);
        SUB_ANIM_SET_STATE(unit1->anim368, 0xB);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit1, 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 3:
        if (unit1->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)unit1);
        SUB_ANIM_SET_STATE(unit1->anim368, 6);
        unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        obj_set_id((struct UnitObj *)unit1, 0x1043);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 1;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags20D)->b5 = 1;
        ((struct PairBits8 *)&unit1->flags210)->b1 = 0;
        ((struct PairBits8 *)&unit1->flags210)->b2 = 0;
        ((struct PairBits8 *)&unit1->flags352)->b6 = 1;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if ((obj->flags208 & 0x10) || (unit1->flags352 & 0x80))
        {
            if (unit1->anim368->unk12 == -1)
                unit1->anim368->unk12 = unit1->anim368->unk10;
        }
        else
        {
            if (unit1->anim368->unk14 != -1)
                unit1->anim368->unk12 = unit1->anim368->unk14;
            unit1->anim368->unk14 = unit1->anim368->unk10;
        }
        unit1->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit0->anim368, 6);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    case 4:
        if (unit1->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)unit1);
        SUB_ANIM_SET_STATE(unit1->anim368, 9);
        unit_set_speed(unit1, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 1;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 1;
        obj_set_id((struct UnitObj *)unit1, 0x1046);
        if ((obj->flags208 & 0x10) || (unit1->flags352 & 0x80))
        {
            if (unit1->anim368->unk12 == -1)
                unit1->anim368->unk12 = unit1->anim368->unk10;
        }
        else
        {
            if (unit1->anim368->unk14 != -1)
                unit1->anim368->unk12 = unit1->anim368->unk14;
            unit1->anim368->unk14 = unit1->anim368->unk10;
        }
        unit1->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit0->anim368, 9);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        if (obj->flags208 & 0x10)
        {
            unit_set_speed(unit0, 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2);
        }
        break;
    }
    ((struct PairBits8 *)&obj->flags20A)->b3 = 0;
    obj->subA->unk4 = 0;
    ((struct Lo3Bits *)&obj->subA->flags214)->lo3 = 3;
    if ((obj->flags208 & 0x10) || obj->subB->unk4 > 12)
    {
        obj->subB->unk4 = 0;
        ((struct Lo3Bits *)&obj->subB->flags214)->lo3 = 3;
    }
    unlink_d54(obj->subA->aux36C);
    unlink_d54(obj->subB->aux36C);
    advance_anim_frame(obj, (struct SubPart *)obj->subA, 0, 0);
    advance_anim_frame(obj, (struct SubPart *)obj->subB, ((struct PairBits8 *)&obj->flags208)->b4, 0);
    pair_turn_and_sample(obj, 0);
}

struct SyncSub
{
    u8 filler0[2];
    u8 modeBits;
    u8 filler3;
    s16 unk4;
    u8 filler6[0x26 - 6];
    u8 poseBits;
    u8 filler27[0x54 - 0x27];
    u8 group;
    u8 filler55[0x25C - 0x55];
    s32 unk25C;
    u8 filler260[0x353 - 0x260];
    u8 selBits;
    u8 filler354[0x358 - 0x354];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
};

struct Party
{
    struct PartyMember members[2];
};

extern u8 *gParty;

struct SyncPair
{
    u8 filler0[0x200];
    struct SyncSub *subs[2];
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
    struct SyncSub *second;
    struct SyncSub *first;
    u16 sel;
    u8 facing;

    second = pair->subs[1];
    facing = ((struct SyncMode *)&second->modeBits)->mode;
    first = pair->subs[0];
    if (((struct SyncSel *)&first->selBits)->sel != 0)
    {
        if (((struct SyncPose *)&first->poseBits)->pose == 3)
        {
            if (((struct SyncSel *)&first->selBits)->sel == 1)
            {
                if (((struct SyncPose *)&second->poseBits)->pose == 3)
                {
                    if (first->unk25C == -1)
                    {
                        if (facing == 6 || facing == 2)
                            ((struct SyncSel *)&second->selBits)->sel = 0;
                        else
                            ((struct SyncSel *)&second->selBits)->sel = 1;
                    }
                    else
                    {
                        if (facing == 6 || facing == 2)
                        {
                            sel = ((struct SyncSel *)&first->selBits)->sel;
                            ((struct SyncSel *)&second->selBits)->sel = sel;
                        }
                        else
                            ((struct SyncSubSel *)second)->sel = ((struct SyncSel *)&first->selBits)->sel + 1;
                    }
                }
                else
                {
                    ((struct SyncSel *)&second->selBits)->sel = 0;
                }
            }
            else
            {
                if (((struct SyncPose *)&second->poseBits)->pose == 3)
                {
                    if (facing == 6 || facing == 2)
                        ((struct SyncSel *)&second->selBits)->sel = 1;
                    else
                        ((struct SyncSel *)&second->selBits)->sel = 2;
                }
                else
                {
                    ((struct SyncSel *)&second->selBits)->sel = 1;
                }
            }
        }
        else
        {
            sel = ((struct SyncSel *)&first->selBits)->sel;
            ((struct SyncSel *)&second->selBits)->sel = sel;
        }
    }
    else
    {
        if (((struct SyncPose *)&second->poseBits)->pose == 3)
        {
            if (facing == 6 || facing == 2)
            {
                sel = ((struct SyncSel *)&first->selBits)->sel;
                ((struct SyncSel *)&second->selBits)->sel = sel;
            }
            else
                ((struct SyncSubSel *)second)->sel = ((struct SyncSel *)&first->selBits)->sel + 1;
        }
        else
        {
            ((struct SyncSel *)&second->selBits)->sel = 0;
        }
    }
}

// CtObj.link: which of the room's entities the object touches (obj_push_out records it).
struct CtLink
{
    s8 idx : 7;     // the entity's index in CtPair.entries, CT_NO_CONTACT for none
    u8 contact : 1; // 1: it is that entity's partner that is touched
} __attribute__((packed));

struct CtMid
{
    u8 lo2 : 2;
    u8 mid : 3;
    u8 hi : 3;
} __attribute__((packed));

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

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

struct CtSprite
{
    u8 filler0[0x12];
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
};

struct CtAnim
{
    u8 unk0;
    u8 filler1[0x10 - 1];
    u8 unk10;
    u8 filler11[0x14 - 0x11];
    s8 unk14;
    u8 filler15;
    u8 bits16;  // bits 0-6: 0x7F or 0
};

struct CtAux
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x12 - 8];
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 kind16;
};

static inline void anim_set_lo7(struct CtAnim *anim, u8 value)
{
    struct CtLo7 bits = *(struct CtLo7 *)&anim->bits16;

    bits.lo7 = value;
    *(struct CtLo7 *)&anim->bits16 = bits;
}

struct CtObj
{
    u8 filler0;
    s8 unk1;
    u8 unk2;
    u8 filler3;
    s16 mode4;
    u8 filler6[0xC - 6];
    s32 x;
    s32 y;
    s32 z;
    s32 zStep;
    u8 filler1C[0x26 - 0x1C];
    u8 bits26;
    u8 filler27[0x2C - 0x27];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 zVel;
    u8 filler44[0x4E - 0x44];
    u8 bits4E;
    u8 filler4F[0x54 - 0x4F];
    u8 group;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 type20E;
    u8 flags20F;
    u8 filler210[0x214 - 0x210];
    u16 bits214;
    u8 flags216;
    u8 filler217[0x239 - 0x217];
    u8 unk239;
    u8 filler23A[0x23E - 0x23A];
    s16 unk23E;
    u8 filler240[0x242 - 0x240];
    u16 unk242;
    u16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 unk25C;
    s16 unk260;
    u8 filler262[0x270 - 0x262];
    s16 offsetY;
    u16 width;
    u8 filler274[2];
    u16 height;
    u8 filler278[0x284 - 0x278];
    s32 boxX;
    s32 boxY;
    s32 boxZ;
    u8 filler290[0x294 - 0x290];
    struct CtSprite *sprite294;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 filler2B6[0x338 - 0x2B6];
    struct CtVtable *vt338;
    u8 link;
    u8 link33D;
    u8 filler33E[2];
    u8 state;
    u8 prevState;
    s8 unk342;
    u8 filler343;
    struct CtObj *partner;
    u8 filler348[0x350 - 0x348];
    u8 mask350;
    u8 filler351;
    u8 mode352;
    u8 flags353;
    u8 filler354;
    u8 count355;
    u8 filler356[0x358 - 0x356];
    u8 flags358;
    u8 flags359;
    u8 filler35A;
    u8 flags35B;
    s32 unk35C;
    u8 filler360[0x368 - 0x360];
    struct CtAnim *anim368;
    struct CtAux *aux36C;
    u8 filler370[0x388 - 0x370];
    struct CtObj *held388;
};

// A method slot of CtObj.vt338: the adjustment for `this`, then the function.
struct CtListMethod
{
    s16 thisOffset;
    u8 filler2[2];
    void (*fn)(void *self, struct CtObj **list, s32 count, s32 flag);
};

struct CtMethod
{
    s16 thisOffset;
    u8 filler2[2];
    void (*fn)(void *self);
};

struct CtVtable
{
    u8 filler0[0x60];
    struct CtListMethod list60;
    struct CtMethod step68;
};

struct CtPair
{
    u8 filler0[0x28];
    struct CtObj *entries[42];
    struct CtObj *followD0;
    u8 fillerD4[0xF9 - 0xD4];
    u8 flagsF9;
    u8 fillerFA;
    u8 flagsFB;
    u8 fillerFC[0x10B - 0xFC];
    u8 count10B;
    u8 filler10C[2];
    u8 pStart;
    u8 pCount;
    u8 aStart;
    u8 aCount;
    u8 cStart;
    u8 cCount;
    u8 eStart;
    u8 eCount;
    u8 fStart;
    u8 fCount;
    u8 filler118[0x11A - 0x118];
    u8 dStart;
    u8 dCount;
    u8 filler11C[0x12A - 0x11C];
    u8 action;
    u8 filler12B[0x200 - 0x12B];
    struct CtObj *subs[2];
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x246 - 0x20A];
    u8 state246;
    u8 filler247[0x2B8 - 0x247];
    u8 flags2B8;
};

// Per-frame step for the pair's two sub-objects. While flags358 bit 3 is clear and the A, B and
// D-pad keys are all enabled in gSys, a sub-object that is idle (flags35B bits 3-6 clear, unk4 0,
// party member unkE <= 1) is put into state 4. Any other sub-object with flags35A bit 2 set gets
// its stage-3 id update instead.
void update_sub_objects(struct SyncPair *pair)
{
    if ((pair->subs[0]->flags358 & 8)
        || (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
               != (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN))
    {
        if (pair->subs[0]->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)pair->subs[0]);
        if (pair->subs[1]->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)pair->subs[1]);
    }
    else
    {
        if ((pair->subs[0]->flags35B & 0x78) == 0 && pair->subs[0]->unk4 == 0
            && ((struct Party *)gParty)->members[pair->subs[0]->group].hp <= 1)
            obj_start_state_4((struct Obj *)pair->subs[0]);
        else if (pair->subs[0]->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)pair->subs[0]);
        if ((pair->subs[1]->flags35B & 0x78) == 0 && pair->subs[1]->unk4 == 0
            && ((struct Party *)gParty)->members[pair->subs[1]->group].hp <= 1)
            obj_start_state_4((struct Obj *)pair->subs[1]);
        else if (pair->subs[1]->flags35A & 4)
            obj_update_stage3_id((struct UnitObj *)pair->subs[1]);
    }
}

extern u8 *gUnk_03000FC0;
u8 try_engage_pair(struct CtPair *room, struct CtObj *sub, ByteArg engage, u8 zoneFlag, ByteArg flag2);
void pair_frame_update(struct CtPair *room)
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct CtObj **entries;

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x2A2))
    {
        anim_set_lo7(room->subs[0]->anim368, 0x7F);
        anim_set_lo7(room->subs[1]->anim368, 0x7F);
    }
    else
    {
        anim_set_lo7(room->subs[0]->anim368, 0);
        anim_set_lo7(room->subs[1]->anim368, 0);
    }
    locked = room->flags2B8 >> 4;
    locked &= 1;
    if (room->action != 0)
    {
        if (room->flags2B8 & 0x10)
        {
            update_sub_pair((struct PairObj *)room);
            if (!(room->subs[0]->flags353 & 2))
                update_linked_pos((struct Obj *)room->subs[0], (struct Obj **)room->entries, 0, ((room->flagsFB >> 2) ^ 1) & 1);
            if ((room->flags208 & 0x10) && !(room->subs[1]->flags353 & 2))
                update_linked_pos((struct Obj *)room->subs[1], (struct Obj **)room->entries, 0, ((room->flagsFB >> 2) ^ 1) & 1);
            if (room->subs[1]->zVel < 0 && room->subs[1]->zStep == 0)
                room->subs[1]->zStep = room->subs[0]->zStep;
        }
        for (i = 2, entries = room->entries; i < room->count10B; i++)
            obj_try_ride_platform((struct ContactObj *)room->entries[i], (struct ContactObj **)room->entries);
        obj_update_entities((struct EntObj *)room);
        process_obj_entries((struct EntObj *)room);
        obj_try_ride_platform((struct ContactObj *)entries[0], (struct ContactObj **)entries);
        obj_try_ride_platform((struct ContactObj *)entries[1], (struct ContactObj **)entries);
    }
    if (room->flagsFB & 4)
    {
        if (!(room->subs[0]->flags2B5 & 0xF) && !(room->subs[1]->flags2B5 & 0xF))
        {
            if (room->subs[0]->mode4 <= 1)
                room->subs[0]->unk35C = room->subs[0]->z + 0x1E00;
            if (room->subs[1]->mode4 <= 1)
                room->subs[1]->unk35C = room->subs[1]->z + 0x1E00;
            if (room->subs[0]->mode4 == 4 && room->subs[1]->mode4 == 4)
            {
                room->subs[0]->unk260 = 0x200;
                room->subs[1]->unk260 = 0x200;
            }
            else if (room->subs[0]->mode4 <= 1 || room->subs[1]->mode4 <= 1)
            {
                room->subs[0]->unk260 = 0x100;
                room->subs[1]->unk260 = 0x100;
            }
            if (room->subs[0]->unk23E < room->subs[0]->unk260)
            {
                room->subs[0]->unk23E += 0x10;
                if (room->subs[0]->unk23E > room->subs[0]->unk260)
                    room->subs[0]->unk23E = room->subs[0]->unk260;
            }
            else if (room->subs[0]->unk23E > room->subs[0]->unk260)
            {
                room->subs[0]->unk23E -= 8;
                if (room->subs[0]->unk23E < room->subs[0]->unk260)
                    room->subs[0]->unk23E = room->subs[0]->unk260;
            }
            room->subs[1]->unk23E = room->subs[0]->unk23E;
        }
    }
    if ((room->action >= 1 && room->action <= 5) || room->action == 10 || room->action == 11
        || room->action == 12 || room->action == 13 || room->action == 14)
    {
        switch (room->subs[0]->mode4)
        {
        case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12:
        case 58: case 62: case 63: case 70: case 71: case 72:
            update_sub_state((struct FollowObj *)room, (struct FollowObj *)room->subs[0]);
            break;
        default:
            follow_obj_move_step((struct FollowObj *)room, (u16 *)room->followD0);
            {
                struct CtObj *s = room->subs[0];

                if (s->mode4 == 3 || s->mode4 == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->unk258 < floor)
                        s->unk258 = floor;
                }
            }
            child_forward_obj_step_motion((struct Obj *)room->subs[0], room->entries);
            if (room->subs[0]->mode4 == 4 && !(room->subs[0]->flags2B5 & 0xF))
            {
                if (((struct CtLo3 *)&room->subs[0]->bits214)->lo3 == 4 && (room->subs[0]->sprite294->flags12 & 8)
                    && --room->subs[0]->count355 == 0)
                    ((struct CtLo3 *)&room->subs[0]->bits214)->lo3 = 5;
                if (room->subs[0]->z + room->subs[0]->zStep > room->subs[0]->unk35C)
                    room->subs[0]->zStep = room->subs[0]->unk35C - room->subs[0]->z;
            }
            break;
        }
        if (!(room->flags2B8 & 0x10))
            update_sub_frame(room, room->subs[0]);
        if ((room->subs[0]->flags35B & 8) && room->subs[0]->mode4 <= 4)
        {
            hit = obj_find_hit_entry((struct Obj *)room, (struct Desc *)room->subs[0]);
            if (hit != -1)
            {
                if ((room->subs[0]->aux36C->flags12 & 0x20) || room->subs[0]->aux36C->kind16 != 0x54)
                {
                    obj_setup_aux_1054((struct UnitObj *)room->subs[0]);
                    serial_schedule(0, 0x1E, 0);
                }
                if (hit & 0x80)
                {
                    room->subs[0]->aux36C->unk4 = 0xB3;
                    room->subs[0]->aux36C->unk6 = 0xB3;
                }
                else
                {
                    room->subs[0]->aux36C->unk4 = 0x100;
                    room->subs[0]->aux36C->unk6 = 0x100;
                }
            }
            else
            {
                struct CtAux *aux = room->subs[0]->aux36C;

                if (!(aux->flags12 & 0x20) && aux->kind16 == 0x54)
                {
                    unlink_d54((struct ObjNode *)aux);
                    serial_enter_phase_1();
                }
            }
        }
        mark_link_entry((struct PairObj *)room, (struct Obj *)room->subs[0]);
        if (!(room->flags2B8 & 0x10))
        {
            if (!locked)
                queue_sub_motion((struct SceneObj *)room);
            if (!(room->flags2B8 & 0x10) && (room->subs[0]->flags353 & 8) && room->subs[0]->unk25C == -1
                && !(room->subs[0]->flags2B5 & 7))
                update_facing_bits((struct Obj *)room->subs[0]);
        }
        if (room->flags208 & 0x10)
        {
            struct CtObj *s = room->subs[1];

            if (!(s->bits214 & 0x180))
            {
                struct CtSprite *spr = s->sprite294;

                s->unk239 = spr->frame20 = (s->mode4 == 1) ? (u8)(s->unk23E / 32) : (u8)(room->flagsFB >> 3);
            }
        }
        switch (room->subs[1]->mode4)
        {
        case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12:
        case 58: case 62: case 63: case 70: case 71: case 72:
            update_sub_state((struct FollowObj *)room, (struct FollowObj *)room->subs[1]);
            break;
        default:
            anchor_frame_update((struct FollowObj *)room);
            {
                struct CtObj *s = room->subs[1];

                if (s->mode4 == 3 || s->mode4 == 4)
                {
                    s32 floor = (room->flagsFB & 4) ? -0x200 : 0;

                    if (floor != 0 && s->unk258 < floor)
                        s->unk258 = floor;
                }
            }
            child_forward_obj_step_motion((struct Obj *)room->subs[1], room->entries);
            if (room->subs[1]->mode4 == 4 && !(room->subs[1]->flags2B5 & 0xF))
            {
                if (((struct CtLo3 *)&room->subs[1]->bits214)->lo3 == 4 && (room->subs[1]->sprite294->flags12 & 8)
                    && --room->subs[1]->count355 == 0)
                    ((struct CtLo3 *)&room->subs[1]->bits214)->lo3 = 5;
                if (room->subs[1]->z + room->subs[1]->zStep > room->subs[1]->unk35C)
                    room->subs[1]->zStep = room->subs[1]->unk35C - room->subs[1]->z;
            }
            break;
        }
        if (!(room->flags208 & 0x10))
        {
            update_sub_frame(room, room->subs[1]);
            if (!(room->flags2B8 & 0x10) && (room->subs[1]->flags353 & 8))
                update_facing_bits((struct Obj *)room->subs[1]);
            scan_ledge_contact((struct PairObj *)room, (struct PairSub *)room->subs[0]);
            scan_ledge_contact((struct PairObj *)room, (struct PairSub *)room->subs[1]);
        }
        else if (!(room->flags2B8 & 0x10))
        {
            if (room->subs[1]->flags20C & 0x60)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[((struct CtBit2 *)&room->flags208)->bit2], 1, 0);
            }
            if (((struct CtMid *)&room->state246)->mid == 3 && room->pStart != 0)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
            }
            if (room->aStart != 0)
            {
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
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
                struct CtObj *s = room->subs[1];
                struct CtListMethod *m = &s->vt338->list60;
                m->fn((u8 *)s + m->thisOffset, &room->entries[first], room->count10B - first, 0);
            }
            if ((room->subs[1]->flags2B5 & 8) && room->subs[1]->unk25C == -1)
            {
                obj_stop_motion((struct FieldObj *)room->subs[1]);
                room->subs[1]->unk23E = room->subs[0]->unk23E;
            }
            {
                struct CtObj *s = room->subs[1];
                struct CtMethod *step = &s->vt338->step68;
                step->fn((u8 *)s + step->thisOffset);
            }
            fell = obj_follow_step((struct FollowObj *)room);
            update_linked_pos((struct Obj *)room->subs[1], (struct Obj **)room->entries, 0, 0);
            if (!(room->subs[0]->bits26 & 0xC) && !(room->subs[1]->bits26 & 0xC)
                && ((room->subs[0]->bits4E & 0xC) == 0xC || (room->subs[1]->bits4E & 0xC) == 0xC))
            {
                room->subs[1]->x = room->subs[1]->unk34;
                room->subs[1]->y = room->subs[1]->unk38;
                pair_turn_and_sample((struct SceneObj *)room, 0);
            }
            sync_mode_353((struct SyncPair *)room);
            if (fell)
                room->subs[1]->zStep = 0;
            if ((room->flags208 & 0x20)
                && ((room->subs[1]->zVel == 0 && room->subs[1]->zStep > 0
                     && room->subs[1]->z + room->subs[1]->zStep <= room->subs[1]->unk3C)
                    || room->subs[0]->z == room->subs[1]->z))
                ((struct CtBit5 *)&room->flags208)->bit5 = 0;
            if ((room->flags208 & 0x10) && !(room->subs[0]->flags359 & 0x10) && room->subs[1]->unk25C == -1
                && room->subs[0]->z + room->subs[0]->zStep < room->subs[1]->z + room->subs[1]->zStep
                && obj_compare_depth((struct FieldObj *)room->subs[0], (struct FieldObj *)room->subs[1]))
                ((struct CtBit5 *)&room->flags208)->bit5 = 1;
            scan_ledge_contact((struct PairObj *)room, (struct PairSub *)room->subs[0]);
        }
        if (!(room->flagsF9 & 0x30))
        {
            obj_update_contacts(room, room->subs[0], room->flags209 & 1);
            obj_update_contacts(room, room->subs[1], room->flags209 & 1);
        }
        if (room->action == 2 && (room->flags208 & 0x18) == 8 && ((struct CtMid *)&room->state246)->mid != 3
            && !obj_on_tile_18((struct TileObj *)room->subs[1])
            && (room->subs[0]->zStep == 0 || room->subs[0]->unk1 != -1)
            && (room->subs[1]->zStep == 0 || room->subs[1]->unk1 != -1)
            && (room->subs[0]->z + room->subs[0]->zStep == room->subs[1]->z + room->subs[1]->zStep
                || (((struct SyncSel *)&room->subs[0]->bits26)->sel & ((struct SyncSel *)&room->subs[1]->bits26)->sel) != 0))
        {
            s32 other;

            link = ((struct CtLink *)&room->subs[0]->link)->idx;
            other = ((struct CtBit2 *)&room->flags208)->bit2;
            if (link == (other ^ 1)
                && ((struct CtLink *)&room->subs[0]->link33D)->idx == link && room->subs[0]->unk342 == -1)
            {
                obj_shift_state_slots((struct Obj *)room->subs[0]);
                room->subs[1]->anim368->unk0 = room->subs[0]->anim368->unk0;
                if (room->subs[0]->anim368->unk14 != -1)
                {
                    room->subs[0]->anim368->unk10 = room->subs[0]->anim368->unk14;
                    room->subs[0]->anim368->unk14 = 0xFF;
                }
                if (room->subs[1]->anim368->unk14 != -1)
                {
                    room->subs[1]->anim368->unk10 = room->subs[1]->anim368->unk14;
                    room->subs[1]->anim368->unk14 = 0xFF;
                }
                update_pair_facing((struct FollowObj *)room, 1, 1);
                follow_anchor((struct SceneObj *)room, 0);
            }
        }
        if (!(room->flags209 & 1)
            && try_engage_pair(room, room->subs[0], (u8)1, ((room->flagsFB >> 2) ^ 1) & 1, (u8)0))
        {
            struct CtObj *a = room->subs[0];
            struct CtObj *b;

            a->unk244 = 0;
            a->unk242 = 0;
            b = room->subs[1];
            b->unk244 = 0;
            b->unk242 = 0;
        }
    }
    else
    {
        process_obj_entries((struct EntObj *)room);
        obj_shift_state_slots((struct Obj *)room->subs[0]);
        obj_shift_state_slots((struct Obj *)room->subs[1]);
    }
    if (room->subs[0]->mode4 <= 4)
        flags_obj_update_stage((struct UnitObj *)room->subs[0], (room->flagsFB >> 2) & 1);
    if (room->subs[1]->mode4 <= 4)
        flags_obj_update_stage((struct UnitObj *)room->subs[1], (room->flagsFB >> 2) & 1);
    if ((room->flagsFB & 4) && (room->flags208 & 0x10)
        && !(room->subs[0]->flags2B5 & 0xF) && !(room->subs[1]->flags2B5 & 0xF)
        && room->subs[0]->mode4 <= 1 && room->subs[1]->mode4 <= 1
        && (room->subs[0]->unk2C == 4 || room->subs[1]->unk2C == 4))
        pair_turn_and_sample((struct SceneObj *)room, 0);
}

/* Refreshes one sub-object of a room for the frame: hands it the room's entry lists to
 * process (the held object first, when it's holding one), advances its motion and step,
 * then snaps it to the tile edge and updates its linked position. */
void update_sub_frame(struct CtPair *room, struct CtObj *bro)
{
    s32 firstIndex;

    if (bro->flags35B & 0x10)
    {
        if (bro->held388 != NULL)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &bro->held388, 1, 0);
        }
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, room->entries, room->count10B, 1);
        }
    }
    else
    {
        if (!(room->flags209 & 1) && room->pStart != 0)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->pStart], room->pCount, 0);
        }
        if (room->aStart != 0)
        {
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[room->aStart], room->aCount, 0);
        }
        if (room->cStart != 0 && bro->group == 1 && ((struct CtMid *)&room->state246)->mid == 4)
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
            struct CtListMethod *m = &bro->vt338->list60;
            m->fn((u8 *)bro + m->thisOffset, &room->entries[firstIndex], room->count10B - firstIndex, 0);
        }
    }
    obj_advance_motion((struct FieldObj *)bro);
    {
        struct CtMethod *step = &bro->vt338->step68;
        step->fn((u8 *)bro + step->thisOffset);
    }
    snap_to_tile_edge((struct TileObj *)bro);
    update_linked_pos((struct Obj *)bro, (struct Obj **)room->entries, 0, 0);
}
