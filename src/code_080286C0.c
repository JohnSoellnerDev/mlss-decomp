#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/lo3_bits.h"
#include "struct/entity.h"
#include "struct/bit1_bits.h"
#include "struct/anim_obj.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "menu/menu_objects.h"
#include "menu/menu_screen.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_setup.h"
#include "scene/world_task.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/pair_sub_actions.h"
#include "struct/sys.h"

extern struct Sys gSys;

struct ByteBit5
{
    u8 lo : 5;
    u8 bit5 : 1;
    u8 hi : 2;
};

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

struct DmaSource
{
    u8 filler0[8];
    void *data;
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
    u8 filler1[0x1C - 0x1];
    struct SceneTable *table;
    u8 filler20[0x24 - 0x20];
    u8 *blocks;
    void *entities[32];
    void *sub0A8[8];
    u16 *idTable;
    u8 fillerCC[0xE4 - 0xCC];
    void *sub0E4;
    u8 fillerE8[0xF0 - 0xE8];
    u32 unkF0;
    u16 unkF4;
    u16 unkF6;
    u8 flagsF8;
    u8 pending;
    u8 fillerFA;
    u8 flagsFB;
    u8 flagsFC;
    u8 flagsFD;
    u16 half0FE;
    u16 half100;
    u16 half102;
    u16 half104;
    u16 half106;
    u16 half108;
    u8 byte10A;
    u8 childCount;
    u8 idCount;
    u8 filler10D[0x112 - 0x10D];
    u8 itemFlag;
    u8 itemCount;
    u8 filler114[0x120 - 0x114];
    u16 half120;
    u8 filler122[0x124 - 0x122];
    u16 half124;
    u8 filler126[0x128 - 0x126];
    u16 half128;
    u8 flags12A;
    s8 slot; // 0x12B: the object's scene slot (set_scene_slot)
    u8 state12C;
    u8 flags12D;
    u16 half12E;
    u16 half130;
    u8 filler132[0x1FA - 0x132];
    u16 timer1FA;
    void *sub1FC;
    struct Sub200 *sub200;
    void *sub204;
    u8 flags208;
    u8 flags209;
    u16 half20A;
    u8 filler20C[0x244 - 0x20C];
    u16 half244;
    u8 flags246;
    u8 filler247[0x261 - 0x247];
    s8 byte261;
    u8 filler262[0x26B - 0x262];
    u8 flags26B;
    u8 filler26C[0x274 - 0x26C];
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX; // view's top-left corner on the map, pixels
    u16 scrollY;
    u16 half27E;
    u16 half280;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth; // pixels
    u16 mapHeight;
    u8 byte28A;
    u8 byte28B;
    u8 byte28C;
    u8 byte28D;
    u8 unk28E;
    u8 unk28F;
    u8 filler290;
    u8 flags291;
    u8 filler292[0x294 - 0x292];
    u16 half294;
    u8 filler296[0x2A8 - 0x296];
    u8 flags2A8;
    u8 flags2A9;
    u16 half2AA;
    u16 half2AC;
    u8 byte2AE;
    u8 byte2AF;
    u8 byte2B0; /* flags2A9's 3-bit field, handed to the battle (obj_start_battle) */
    u8 flags2B1;
    u8 filler2B2[0x2B4 - 0x2B2];
    u16 half2B4;
    u8 filler2B6[0x2B8 - 0x2B6];
    u8 flags2B8;
    u8 byte2B9;
    u8 byte2BA;
    u8 byte2BB;
    s32 unk2BC;
    s32 unk2C0;
    s32 unk2C4;
    s32 unk2C8;
    s32 unk2CC;
    u32 unk2D0;
    u32 unk2D4;
    u8 flags2D8;
    u8 filler2D9;
    u16 half2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u16 scrollFromX; // a scroll move (see sprites_obj_set_move_target): start,
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX; // target,
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime; // frames done,
    u16 scrollDuration; // frames in all,
    u8 scrollAngle; // direction (256 to a turn)
    u8 filler2FF[0x304 - 0x2FF];
    void *sub304;
    void *sub308;
    void *sub30C;
    void *sub310;
    void *sub314;
    void *sub318;
    void *sub31C;
    void *sub320;
};

struct PendingBits
{
    u8 low2 : 2;
    u8 unk2 : 6;
};

struct KeyFlagBits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct SceneStateBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 mode : 2;
    u8 unk4 : 4;
};

struct StateByteBits
{
    u8 low2 : 2;
    u8 field : 6;
};

struct FcByteBits
{
    u8 unk0 : 3;
    u8 mode : 4;
    u8 unk7 : 1;
};

struct FcHalfBits
{
    u16 unk0 : 7;
    u16 field : 4;
    u16 unk11 : 5;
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

struct KeyRegs
{
    u8 filler0[0x28];
    u16 raw28;
    u16 raw2A;
    u16 raw2C;
    u16 raw2E;
    u8 filler30[0x3C - 0x30];
    u16 held3C;
    u16 held3E;
    u16 held40;
    u16 held42;
    u8 filler44[0x78 - 0x44];
    u16 enable78 : 10;
};

extern void (*gUnk_03000D80[])(void);

struct EntryProc
{
    u8 filler0[8];
    s16 offset;
    u8 fillerA[0xC - 0xA];
    void (*fn)(void *, u32);
};

struct SpriteEntry
{
    u16 posX;       // on screen, pixels
    u16 posY;
    u8 filler4[0x12 - 0x4];
    u8 flags12;
};

#define SPRITE_ENTRY_UNLINKED 0x20 // SpriteEntry.flags12: taken off the sprite list (unlink_d54)

extern u8 gFlowState;
/* Load mode of table_register: sub_0800063C (the end of the RAM decompress routine) queues the
   blocks it gets for loading later; 0 decompresses each one at once. */
extern u32 gUnk_03000C78;
void sub_0800063C(void);
extern u8 gUnk_02000080[];
extern const u8 gTagBtl[];
extern const u8 gTagEndd[];
extern const u16 gLookup13b4Ids[];
extern u16 gUnk_02000008;
extern u32 gUnk_03000E00;
extern u32 gUnk_03000E04;
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
void obj_draw_desc_entries(void *a0, u8 *p1, u32 p2, u32 p3, u32 x5, u32 p6, ByteArg p7, ByteArg p8);
extern void *gSlotInitPtrPairs[];
extern const u16 gLookup14b8Ids[];
void cpu_fast_set(const void *src, void *dst, u32 control);
u32 arc_tan2(s32 x, s32 y);

/* Scroll the map so the focus entity stays inside the camera's dead zone (the window's edges, set per scene): the view moves only when the entity crosses an edge, and is clamped to the map. */
void camera_update(struct SceneObj *obj, s32 focus_idx)
{
    struct Entity *focus;
    s16 prev_cell_x;
    s32 prev_y;
    u16 rel_x;
    u16 rel_right;
    u8 dead_left;
    u8 dead_right;
    s32 top_y;
    s32 base_y;
    s32 low_y;
    u16 rel_y;
    u16 dead_top;
    u16 dead_bottom;
    s32 scrolled_y;

    if (focus_idx >= 0)
    {
        focus = obj->entities[focus_idx];
        prev_cell_x = obj->unk274;
        obj->unk274 = focus->unkC / 256;
        rel_x = obj->unk274 - obj->scrollX - focus->width / 2;
        rel_right = focus->width;
        rel_right += rel_x;
        dead_left = (obj->pending & 4) == 0 ? obj->byte28A : 0x78;
        dead_right = (obj->pending & 4) == 0 ? obj->byte28B : 0x78;
        if ((s16)rel_x < dead_left)
        {
            if (obj->unk274 < prev_cell_x)
                obj->scrollX -= prev_cell_x - obj->unk274;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (obj->unk274 > prev_cell_x)
                obj->scrollX += obj->unk274 - prev_cell_x;
        }

        prev_y = obj->unk276;
        top_y = focus->unk25C >= 0 ? focus->unk24C : focus->unk14 + focus->unk18;
        base_y = focus->unk25C >= 0 ? focus->unk24C : focus->unk3C + focus->unk40;
        low_y = (focus->unk38 - base_y) / 256;
        obj->unk278 = (focus->unk10 - top_y) / 256;
        obj->unk276 = obj->unk278 - (focus->unk14 + focus->unk18 - top_y) / 256;
        rel_y = obj->unk276 - obj->scrollY;
        if (focus->unk25C >= 0)
        {
            dead_top = obj->unk28E;
            dead_bottom = obj->unk28F;
            rel_y -= focus->unk283;
        }
        else
        {
            dead_top = (obj->pending & 4) == 0 ? obj->byte28C : 100;
            dead_bottom = (obj->pending & 4) == 0 ? obj->byte28D : 100;
        }
        scrolled_y = 0;
        if ((s16)rel_y < (s16)dead_top && obj->unk276 < prev_y)
        {
            obj->scrollY -= prev_y - obj->unk276;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->unk10 > focus->unk38)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                {
                    if (focus->unk18 > 0)
                        obj->scrollY += obj->unk276 - prev_y;
                    else
                        obj->scrollY += obj->unk278 - low_y;
                }
                else if (focus->unk25C >= 0 && focus->unk14 == focus->unk24C)
                {
                    if ((s16)(obj->unk278 - obj->scrollY) > (s16)dead_bottom)
                        obj->scrollY += obj->unk278 - low_y;
                }
            }
            else if (focus->unk14 + focus->unk18 < focus->unk3C + focus->unk40)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                    obj->scrollY += obj->unk276 - prev_y;
            }
        }
    }
    if ((s16)obj->scrollX < 0)
        obj->scrollX = 0;
    else if ((s16)obj->scrollX > obj->mapWidth - 240)
        obj->scrollX = obj->mapWidth - 240;
    if ((s16)obj->scrollY < 0)
        obj->scrollY = 0;
    else if ((s16)obj->scrollY > obj->mapHeight - 160)
        obj->scrollY = obj->mapHeight - 160;
}

struct AnimActor
{
    u8 filler0[0x31C];
    u32 anim;
};

struct AnimSrc
{
    u8 filler0[0x22C];
    u32 word;
};

/* Sets effect vars 0x2F (index) and 0x31 (facing, or altFacing + 7 when altFacing isn't 0) for
 * the owner's object `index`, turning it to `facing` if `turn` and it allows that, then registers
 * the slot with `arg` and keeps `action`. */
void register_effect_entry(u32 *owner, u8 memberIdx, u32 script, u8 stage, u8 varArg, u8 stageMask, u16 scriptId);

/* Starts an effect entry for `obj` through register_effect_entry: the entry index is the signed
 * 7-bit field in animC, the one-hot direction in mode's low 4 bits (1, 2, 4, 8) becomes facing 4,
 * 6, 0 or 2 (obj_set_stage's 0-7), and mode's bits 4-5 (1, 2) become the alternative 2 or 1. animB
 * is passed along as the action: when animA is 3 it becomes 0x19, and when animA is -1 actions 7,
 * 9 and 10 become 0, and 12 and 14 become 11. Action 0x10 doesn't turn the entry's object. */
void apply_anim_state(struct AnimActor *actor, struct AnimObj *obj, struct AnimSrc *src)
{
    u8 facing = 0;
    u8 altFacing = 0;

    switch (((u32)obj->mode << 28) >> 28)
    {
    case 1:
        facing = 4;
        break;
    case 2:
        facing = 6;
        break;
    case 4:
        break;
    case 8:
        facing = 2;
        break;
    }

    switch (((u32)obj->mode << 26) >> 30)
    {
    case 1:
        altFacing = 2;
        break;
    case 2:
        altFacing = 1;
        break;
    }

    if (obj->animA == 3)
    {
        obj->animB = 0x19;
    }
    else
    {
        switch ((s8)(obj->animB - 7))
        {
        case 0:
        case 2:
        case 3:
            if (obj->animA == -1)
                obj->animB = 0;
            break;
        case 5:
        case 7:
            if (obj->animA == -1)
                obj->animB = 0xB;
            break;
        }
    }

    register_effect_entry((u32 *)actor->anim, (s8)(obj->animC << 1) >> 1, src->word, facing, altFacing, (s8)obj->animB != 0x10, (s8)obj->animB);
}

/* Starts scrolling the view to (targetX, targetY), relative to the current scroll when relative is 1,
   clamped so the screen stays on the map. Mode 1 moves at `speed` (8.8 pixels a frame, so the
   duration is distance / speed + 1 frames); other modes take `speed` as the duration itself. */
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed)
{
    u16 spd = speed;

    if (relative == 1)
    {
        targetX += (s16)obj->scrollX;
        targetY += (s16)obj->scrollY;
    }
    if (targetX < 0)
    {
        targetX = 0;
    }
    else if (targetX > obj->mapWidth - SCREEN_WIDTH)
    {
        targetX = obj->mapWidth - SCREEN_WIDTH;
    }
    if (targetY < 0)
    {
        targetY = 0;
    }
    else if (targetY > obj->mapHeight - SCREEN_HEIGHT)
    {
        targetY = obj->mapHeight - SCREEN_HEIGHT;
    }
    obj->scrollFromX = obj->scrollX;
    obj->scrollFromY = obj->scrollY;
    obj->scrollToX = targetX;
    obj->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)obj->scrollToX - (s16)obj->scrollFromX;
        s32 dy = (s16)obj->scrollToY - (s16)obj->scrollFromY;
        s32 dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy); /* square root */
        s32 frames;
        u16 *duration;

        frames = (dist << 8) / (s16)spd;
        duration = &obj->scrollDuration;
        *duration = (u16)(frames + 1);
    }
    else
    {
        obj->scrollDuration = spd;
    }
    obj->scrollTime = 0;
    obj->scrollAngle = arc_tan2((s16)(obj->scrollFromY - obj->scrollToY), (s16)(obj->scrollToX - obj->scrollFromX)) >> 8;
    ((struct PendingBits *)&obj->pending)->low2 = mode;
}

static inline s32 move_reached(s32 end, s32 start, s32 cur)
{
    if (end >= start)
    {
        if (end <= cur)
            return 1;
        if (end > start)
            return 0;
    }
    return !(end < cur);
}

/* Advances the object's scroll one frame while either axis is pending (bits 0-1 of pending).
 * Each axis is interpolated from scrollFrom to scrollTo over scrollDuration frames and snaps
 * to its target once it passes it. arrived gets bit 0 for X and bit 1 for Y; when both have
 * arrived the scroll state is cleared. */
void sprites_obj_step_move(struct SceneObj *obj)
{
    u32 arrived;

    if (obj->pending & 3)
    {
        obj->scrollTime++;
        obj->scrollX = obj->scrollFromX + ((s16)obj->scrollToX - (s16)obj->scrollFromX) * obj->scrollTime / obj->scrollDuration;
        obj->scrollY = obj->scrollFromY + ((s16)obj->scrollToY - (s16)obj->scrollFromY) * obj->scrollTime / obj->scrollDuration;
        arrived = 0;
        if (((s16)obj->scrollToX >= (s16)obj->scrollFromX && (s16)obj->scrollToX <= (s16)obj->scrollX)
         || ((s16)obj->scrollToX <= (s16)obj->scrollFromX && (s16)obj->scrollToX >= (s16)obj->scrollX))
        {
            obj->scrollX = obj->scrollToX;
            arrived = 1;
        }
        if (((s16)obj->scrollToY >= (s16)obj->scrollFromY && (s16)obj->scrollToY <= (s16)obj->scrollY)
         || ((s16)obj->scrollToY <= (s16)obj->scrollFromY && (s16)obj->scrollToY >= (s16)obj->scrollY))
        {
            obj->scrollY = obj->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            clear_obj_state_2f8(obj);
    }
}

/* Sets the pad keys this object keeps: enable78 becomes the blocked keys (the ones not in keepMask).
   Without the object's keyFlags bit 5, the kept keys are added to the held state and the keys are
   polled; the held words 3E-42 then keep only the keys that were enabled and are blocked now.
   With bit 5 set, the held words are copied from the raw key state for the blocked keys. Sets bit 5. */
void apply_key_filter(struct SceneObj *obj, u16 keepMask)
{
  u16 blockMask;
  u16 oldEnableBlocked;
  struct Sys *keys;
  blockMask = (~keepMask) & 0x3FF;
  keys = &gSys;
  oldEnableBlocked = keys->keyMask & blockMask;
  keys->keyMask = (~keepMask) & 0x3FF;
  if ((obj->flagsF8 & 0x20) == 0)
  {
    keys->keys[1].held |= keepMask;
    poll_keys();
    keys->keys[1].pressed &= oldEnableBlocked;
    keys->keys[1].released &= oldEnableBlocked;
    keys->keys[1].fired &= oldEnableBlocked;
  }
  else
  {
    keys->keys[1].held = keys->keys[0].held & blockMask;
    keys->keys[1].pressed = keys->keys[0].pressed & blockMask;
    keys->keys[1].released = keys->keys[0].released & blockMask;
    keys->keys[1].fired = keys->keys[0].fired & blockMask;
  }
  ((struct ByteBit5 *) (&obj->flagsF8))->bit5 = 1;
}

/* Frees the given slot if there is one (slot != -1), then finds or allocates the object slots for bank and index. */
void free_slot_and_call_1588(s32 unused, u32 bank, u32 index, s32 slot)
{
    u32 slotMask;

    if (slot != -1)
        free_matching_slots_1930(slot);
    find_or_alloc_obj_slots(bank, index, 0, 0, 0, &slotMask, slot);
}

/* Clears the object's scroll state: unk2F8, the scroll duration, and the scroll mode in the low 2 bits of pending. */
void clear_obj_state_2f8(struct SceneObj *obj)
{
    obj->unk2F8 = 0;
    obj->scrollDuration = 0;
    ((struct PendingBits *)&obj->pending)->low2 = 0;
}

/* Returns 1 when the object's scroll is still pending on an axis (bits 0-1 of pending), else 0. */
u16 obj_has_pending_bits(struct SceneObj *obj)
{
    u32 pendingAxes = obj->pending & 0x3;
    s32 result = (u8)pendingAxes;
    while (pendingAxes != 0)
    {
        result = 1;
        break;
    }
    return result;
}

/* Gives the entity's position on screen: its x and y (8.8 fixed point, rounded toward zero for negatives,
   with yAdj1 and yAdj2 taken off y) minus the camera position. */
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY)
{
    struct Entity *entity = (struct Entity *)obj->entities[index];
    s32 x = entity->unkC;
    s32 y;

    if (x < 0)
        x += 0xFF;
    *screenX = (x >> 8) - (s16)obj->half27E;
    y = entity->unk10 - entity->unk14 - entity->unk18;
    if (y < 0)
        y += 0xFF;
    *screenY = (y >> 8) - (s16)obj->half280;
}

/* Clears bit 6 of obj->keyFlags (the scene object's keyFlags byte, at +0xF8). */
void clear_flags_f8_41(struct SceneObj *obj)
{
    ((struct KeyFlagBits *)&obj->flagsF8)->bit6 = 0;
}

/* Sets bit 6 (0x40) of the scene object's keyFlags (KeyFlagBits.bit6). */
void set_flag_f8_40(struct SceneObj *obj)
{
    s32 v = obj->flagsF8;
    v |= 0x40;
    obj->flagsF8 = v;
}

/* Starts the ending: turns the serial link off, tears down the scene object that is running (if any),
 * and makes the end-screen status object (tag gTagEndd, 0x4AC bytes) that takes over. */
void scene_end_begin(struct SceneObj *scene)
{
    void *endObj;

    serial_link_disable();
    if (scene != 0)
        obj_teardown_subs(scene, 3);
    endObj = heap_alloc2(0x4AC, 0, gTagEndd, 0);
    status_obj_init(endObj, 8, (u8 *)gTagEndd);
}

/* Sets bit 5 (0x20) of the scene object's flags12D byte. Other bits of the byte are left as they are. */
void set_scene_flag_20(struct SceneObj *obj)
{
    s32 flags = obj->flags12D;
    flags |= 0x20;
    obj->flags12D = flags;
}

/* Marks the scene as loaded: sets bit 4 (0x10) of its flags12D byte. */
void set_scene_loaded(struct SceneObj *obj)
{
    s32 v = obj->flags12D;
    v |= 0x10;
    obj->flags12D = v;
}

/* Starts a battle block: saves the scene's pending value (half2B4) into saved2AC and clears half2B4, sets
 * up the scene's 2-2 flag, switches the scene to state 2 and the flow to battle (gFlowState 1), makes sure
 * block loads are queued, and starts the battle tag's effect with the saved value. */
void start_battle_block(struct SceneObj *obj)
{
    obj->half2AC = obj->half2B4;
    obj->half2B4 = 0xFFFF;
    set_flag_2_2((u8 *)obj);
    obj->state = 2;
    gFlowState = 1;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    {
        void *effect = heap_alloc2(0x1C, 0, gTagBtl, 0);
        effect_start(effect, 8, (void *)gTagBtl, (u8 *)(&obj->half2AC));
    }
}

struct BdObj
{
    u8 filler0[6];
    s16 unk6;
};

struct DrawDesc
{
    u8 filler0[0xC];
    u8 *p0C;
    u32 p10;
    u32 p14;
    u32 p18;
};
