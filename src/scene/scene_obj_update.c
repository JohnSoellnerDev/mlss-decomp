/* Per-frame update of the scene object, and the save and restore of its state. */

#include "global.h"
#include "struct/room.h"
#include "struct/vt_slot.h"
#include "structs.h"
#include "effect/effect_state.h"
#include "field/hit_block.h"
#include "field/map_loader.h"
#include "field/obj_collision.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_ab_step.h"
#include "field/pair_moves.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "field/obj_boxes.h"
#include "scene/scene_obj_update.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "scene/scene_modes.h"
#include "struct/field_obj.h"

struct AttrBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct PackObj
{
    u8 filler0[0x20];
    u8 *attrPtr;
    u8 filler24[0x208 - 0x24];
    struct AttrBits attrs;
};

/* a sprite of a scene part (ScenePart.sprite294 / sprite368 / sprite36C) */
struct ScenePartSprite
{
    u8 filler0[0x4];
    u16 half4;
    u16 half6;
    u8 filler8[0xE - 0x8];
    u16 depthE;
    u8 frame10;
    u8 filler11[0x14 - 0x11];
    s8 frame14;
    u8 filler15[0x1F - 0x15];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

struct PartClass
{
    u8 filler0[0x30];
    s16 refreshThisAdj;
    u8 filler32[0x34 - 0x32];
    void (*refresh)(void *self, u32 arg);
};

struct SceneBits8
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

/* Room.flags246: the pair formation */
struct SceneField246
{
    u8 lo2 : 2;
    u8 field : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct SceneBits2A8
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct SceneBits2A9
{
    u8 lo2 : 2;
    u8 field : 3;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

struct SceneBitsFA
{
    u32 lo5 : 5;
    u32 field : 5;
    u32 hi6 : 6;
} __attribute__((packed));

struct SceneBitsF8
{
    u16 lo6 : 6;
    u16 b6 : 1;
    u16 b7 : 1;
    u16 b8 : 1;
    u16 b9 : 1;
    u16 hi6 : 6;
} __attribute__((packed));

/* Room.flags208 read as a word and masked to the field that says which lead is in front
   (bits 15-16): 0x8000 means lead 1, 0x10000 means lead 2 */
#define SCENE_LEAD_BITS(obj) (*(u32 *)&(obj)->flags208 & 0x18000)

/* the bytes at offset off of o seen as a struct type, accessed as a member of a padded struct
   (so the address is formed at the access, after the value is computed) */
#define MEMBER(o, off, type) \
    (((struct {              \
         u8 pad[off];        \
         struct type t;      \
     } *)(o))                \
         ->t)

static inline void dma_cnt_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

/* returns 1 when bits 0-1 of flagsF9 are set, else 0; the result is wider than a byte, so a
   caller that only tests it narrows it to u8 first */
void obj_update_mode(struct FieldObj *part);
void write_oam_entry(struct FieldObj *part, s32 x, s32 y);

/* Per-frame update of the scene object. */
void scene_obj_update(struct Room *obj)
{
    s32 lvl;
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    s32 a;
    s32 b;
    struct FieldObj *linked;
    struct FieldObj **p; /* walks obj->heapBufs (the advance and the OAM loops) */

    if (obj->slot != -1)
    {
        unload_scene(obj);
        return;
    }
    if (obj->flags2A8 & 0x40)
    {
        obj_start_battle(obj);
        return;
    }
    if ((obj->state12C & 0xFC) != 0xF8)
    {
        object_start_kind(obj);
        return;
    }
    if (obj->state12C & 1)
    {
        object_start_flag(obj);
        return;
    }
    if (obj->state12C & 2)
    {
        object_start_sign(obj);
        return;
    }
    if (obj->flags12D & 1)
    {
        obj_start_scene_mode2(obj);
        return;
    }
    if (obj->flags12D & 0x10)
    {
        scene_transition_step(obj);
        return;
    }
    if (obj->flags12D & 0x20)
    {
        scene_end_begin(obj);
        return;
    }

    if ((s8)obj->byte10A > 0)
    {
        obj->byte10A--;
        if (obj->phase12A >= 1 && obj->phase12A <= 5 && obj->byte10A == 0)
            MEMBER(obj, 0xFC, SceneBits8).b2 = 1;
    }
    /* copy bit 3 of flags20A into bit 4, through the word-typed view */
    MEMBER(obj, 0x20A, SceneBitsW).b4 = MEMBER(obj, 0x20A, SceneBitsW).b3;
    if (!MEMBER(obj, 0x291, SceneBits8).b0 && (obj->flags2A9 & 0x40))
    {
        sprites_obj_step_move(obj);
        MEMBER(obj, 0x2A9, SceneBits8).b6 = obj_has_pending_bits(obj);
    }

    switch (obj->phase12A)
    {
    case 0:
        break;
    case 1:
        if ((u8)object_mode_check(obj))
            break;
        if (obj->flags2B8 & 0x10)
            break;
        obj->phase12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        MEMBER(obj, 0xF9, SceneBits8).b5 = 0;
        break;
    case 2:
        if ((obj->flagsFD & 8) && !(u8)object_mode_check(obj))
        {
            gBgPalette15Color9Shadow = obj->half0FE;
            MEMBER(obj, 0xFD, SceneBits8).b3 = 0;
            gSys.bgPalDirty |= 0x8000;
        }
        update_link_slot();
        obj_sequence_step(obj);
        if (!(((struct FieldObj *)obj->subA)->u.bro.flags.bytes.b358 & 8) && obj_test_mode(obj, 6))
            advance_pair_frames(obj, 3);
        if (*(u32 *)&obj->flags208 & 0x10000100)
            break;
        entity_update_obj_update_stage(obj, (u32)obj->keys);
        obj_step_if_ready((struct FollowObj *)obj, (u32)obj->keys);
        break;
    case 3:
        advance_obj_motion((struct FieldObj *)obj->subB, (struct ShapeRef **)obj->entries);
        if (obj_flags_2b5_07_set((struct FieldObj *)obj->subB))
            break;
        ((struct FieldObj *)obj->subA)->speedX = ((struct FieldObj *)obj->subA)->speedY =
            ((struct FieldObj *)obj->subB)->speedX = ((struct FieldObj *)obj->subB)->speedY = 0;
        MEMBER(obj->subA, 0x2B6, SceneBits8).b6 = MEMBER(obj->subA, 0x2B6, SceneBits8).b7 =
            MEMBER(obj->subB, 0x2B6, SceneBits8).b6 = MEMBER(obj->subB, 0x2B6, SceneBits8).b7 = 0;
        MEMBER(obj->subA, 0x351, SceneBits8).b6 = MEMBER(obj->subB, 0x351, SceneBits8).b6 = 0;
        ((struct FieldObj *)obj->subB)->moveSpeed = ((struct FieldObj *)obj->subA)->moveSpeed =
            ((u16)((struct FieldObj *)obj->subA)->walkSpeed);
        MEMBER(obj, 0x208, SceneBitsW).b4 = 1;
        pair_turn_and_sample(obj, 0);
        switch (MEMBER(obj, 0x246, SceneField246).field)
        {
        case 2:
            if (((struct FieldObj *)obj->subB)->index == 0)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                pair_ab_jump_start(obj);
            }
            break;
        case 3:
            if (((struct FieldObj *)obj->subB)->index == 1)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                pair_sub_jump_state_3e(obj, obj->subB);
            }
            break;
        case 4:
            if (((struct FieldObj *)obj->subB)->index == 1)
            {
                MEMBER(obj, 0x20B, SceneBits8).b4 = 1;
                pair_part_start_move(obj, obj->subB);
                MEMBER(obj->subA, 0x351, SceneBits8).b6 = 1;
            }
            break;
        }
        obj->phase12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        break;
    case 4:
        sprites_obj_step_move(obj);
        if ((u8)obj_has_pending_bits(obj))
            break;
        if (((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame14 != -1)
        {
            ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame10 =
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame14;
            ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame14 = -1;
        }
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame14 =
            ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame10;
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame10 = 0;
        if (MEMBER(obj, 0xFA, SceneBitsFA).field == MEMBER(obj, 0x208, SceneBitsW).b2)
            MEMBER(obj, 0xFA, SceneBitsFA).field ^= 1;
        MEMBER(obj, 0x208, SceneBitsW).b2 ^= 1;
        {
            u8 *es = gEffectState;

            *(u32 *)(es + 0x528) = MEMBER(obj, 0x208, SceneBitsW).b2;
            *(u32 *)(es + 0x530) = MEMBER(obj, 0xFA, SceneBitsFA).field;
        }
        obj->subA = obj->entries[MEMBER(obj, 0x208, SceneBitsW).b2];
        obj->subB = obj->entries[MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
        MEMBER(obj->subA, 0x352, SceneBits8).b7 = 1;
        MEMBER(obj->subB, 0x352, SceneBits8).b7 = 0;
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->half4 = 1;
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->half6 = 0x100;
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->half4 = 2;
        ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->half6 = 0x200;
        MEMBER(obj->subA, 0x351, SceneBits8).b6 = 0;
        MEMBER(obj->subB, 0x351, SceneBits8).b6 = 0;
        advance_anim_frame(obj, obj->subA, 0, 0);
        advance_anim_frame(obj, obj->subB, 0, 0);
        {
            u32 t = obj->unkE8;
            obj->unkE8 = obj->unkEC;
            obj->unkEC = t;
        }
        obj->phase12A = 2;
        MEMBER(obj, 0xF9, SceneBits8).b4 = 0;
        break;
    case 5:
        if (--obj->timer26E > 0)
            break;
        pair_set_mode(obj, 1, 0);
        MEMBER(obj->subA, 0x351, SceneBits8).b6 = 0;
        MEMBER(obj->subB, 0x351, SceneBits8).b6 = 0;
        obj->phase12A = 2;
        break;
    case 6:
    case 7:
    case 8:
    case 9:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
        if (!(obj->flagsF9 & 0x40))
        {
            if ((u8)object_mode_check(obj))
                break;
            set_0d80_slot(NULL, 0);
            dma_cnt_stop((u8 *)0x040000B0);
            MEMBER(obj, 0xF9, SceneBits8).b6 = 1;
            break;
        }
        switch (obj->phase12A)
        {
        case 7:
        case 8:
            if (MEMBER(obj, 0x246, SceneField246).field == 7 && obj->phase12A != 8)
            {
                obj->byte2BB = ((struct FieldObj *)obj->subA)->touch.bits.dir;
                obj->byte2BA = ((struct FieldObj *)obj->subA)->heading;
            }
            MEMBER(obj->subA, 0x351, SceneBits8).b6 = 0;
            draw_entity_sprite(obj);
            MEMBER(obj, 0x2B8, SceneBits8).b6 = (obj->phase12A == 8);
            break;
        case 9:
            set_scene_slot(obj, 0);
            unload_scene(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 11:
            set_obj_12c_field(obj, -1);
            object_start_kind(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 12:
            set_obj_flags_12c_bit0(obj);
            object_start_flag(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 13:
            set_obj_flags_12c_bit1(obj);
            object_start_sign(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 14:
            set_scene_state(obj, 0, 0);
            obj_start_scene_mode2(obj);
            MEMBER(obj, 0xF9, SceneBits8).b4 = 1;
            break;
        case 15:
            set_scene_loaded(obj);
            scene_transition_step(obj);
            return;
        case 16:
            set_scene_flag_20(obj);
            scene_end_begin(obj);
            return;
        case 17:
        {
            u8 one[1];

            advance_anim_frame(obj, obj->subA, 0, 0);
            advance_anim_frame(obj, obj->subB, 0, 0);
            one[0] = 1;
            MEMBER(obj, 0x208, SceneBitsW).b2 ^= 1;
            *(u32 *)(gEffectState + 0x528) = MEMBER(obj, 0x208, SceneBitsW).b2;
            obj->subB = obj->entries[MEMBER(obj, 0x208, SceneBitsW).b2 ^ 1];
            {
                u16 id = obj->unk2DA;
                u8 dir = MEMBER(obj, 0x2D8, SceneBits2D8).hi3;
                s32 x = obj->unk2DC;
                s32 y = obj->unk2E0;
                s32 z = obj->unk2E4;
                s32 zb = obj->unk2E8;

                MEMBER(obj, 0x2D8, SceneBits2D8).lo5 = one[0] ^ MEMBER(obj, 0x208, SceneBitsW).b2;
                obj->unk2DA = obj->room;
                MEMBER(obj, 0x2D8, SceneBits2D8).hi3 = ((struct FieldObj *)obj->subB)->touch.bits.dir;
                obj->unk2DC = ((struct FieldObj *)obj->subB)->posX;
                obj->unk2E0 = ((struct FieldObj *)obj->subB)->posY;
                obj->unk2E4 = ((struct FieldObj *)obj->subB)->posZ;
                obj->unk2E8 = ((struct FieldObj *)obj->subB)->zOffset;
                MEMBER(obj->subA, 0x351, SceneBits8).b6 = 0;
                MEMBER(obj->subB, 0x351, SceneBits8).b6 = 0;
                obj_reinit(obj, id, 0, dir, x, y, z + zb, 0, 0, -1, (u8)1);
                MEMBER(obj->subA, 0x352, SceneBits8).b7 = 1;
                MEMBER(obj->subB, 0x352, SceneBits8).b7 = 0;
            }
            break;
        }
        }
        obj->phase12A = 0;
        return;
    case 10:
        if (obj->flagsF9 & 0x40)
            break;
        update_obj_pair_anim(obj);
        if (obj_flag_291_bit0(obj))
            break;
        MEMBER(obj, 0xF9, SceneBits8).b6 = 1;
        if (!(obj->flags291 & 4))
            break;
        obj_set_draw_attrs(obj, obj->half2AA, MEMBER(obj, 0x2A8, SceneBits2A8).lo5, (obj->flags2A8 >> 5) & 1,
                           MEMBER(obj, 0x2A9, SceneBits2A9).field, -1, -1, 0, 0, 0,
                           MEMBER(obj, 0x2A9, SceneBits2A9).b5);
        obj_start_battle(obj);
        obj->phase12A = 0;
        return;
    }

    update_sub_objects((struct SyncPair *)obj);
    step_offset_244((struct FollowObj *)obj);
    if (obj->phase12A == 2)
    {
        if (obj_test_mode(obj, 4) && !(obj->flags209 & 1) &&
            ((struct FieldObj *)obj->subA)->jumpFrame == -1 &&
            ((struct FieldObj *)obj->subB)->jumpFrame == -1 &&
            ((s16)((struct FieldObj *)obj->subA)->action) <= 1 &&
            ((s16)((struct FieldObj *)obj->subB)->action) <= 1)
        {
            if (obj->flags208 & 1)
            {
                if (obj->flags208 & 0x10)
                {
                    if (obj_compare_depth((struct FieldObj *)obj->subA, (struct FieldObj *)obj->subB) == 0)
                    {
                        set_slot_value(!(obj->flags208 & 4) ? 0x1B : 9, -1);
                        swap_sub_pair(obj, 0);
                    }
                }
                else
                {
                    if (MEMBER(obj, 0x2D8, SceneBits2D8).lo5 == 0x1F)
                        set_slot_value(!(obj->flags208 & 4) ? 0x1B : 9, -1);
                    else if (((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)
                                 ->frame14 != -1)
                    {
                        ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame10 =
                            ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame14;
                        ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.slot)->frame14 = -1;
                    }
                    start_sub_pair_step(obj, 0);
                    if (MEMBER(obj, 0x2D8, SceneBits2D8).lo5 != 0x1F)
                    {
                        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame14 =
                            ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame10;
                        ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.slot)->frame10 = 0;
                    }
                }
            }
            else
                reset_slot_50(obj);
        }
        if (obj_test_mode(obj, 5) && test_flag(gSaveData + 0x38C, NULL, 0x224))
        {
            if (!(obj->flags20B & 0x80))
            {
                set_object_mode(obj, 2, 8, 0, 0xFFFF, 0xFFFF);
                set_slot_value(0x54, -1);
                obj->phase12A = 11;
            }
            else
                reset_slot_50(obj);
        }
    }

    if (!(obj->flags291 & 1) || (s8)obj->gfxState < 0)
    {
        parts = (struct FieldObj **)obj->entries;
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                if (*parts != NULL)
                {
                    {
                        struct VtSlot *entry =
                            (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x58);

                        entry->fn((u8 *)(*parts) + entry->offset);
                    }
                    {
                        struct VtSlot *entry =
                            (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x88);

                        entry->fn((u8 *)(*parts) + entry->offset);
                    }
                }
            }
        }
        if (obj->animStart != 0)
        {
            struct FieldObj **list = (struct FieldObj **)&obj->entries[obj->animStart];
            s32 j = obj->animCount;

            for (; j != 0; j--, list++)
            {
                if (!((*list)->flags.bytes.b216 & 0x20))
                    obj_step_anim((u8 *)(*list), obj->task.runCount);
            }
        }
        if (obj->motionStart != 0)
        {
            s32 j;

            parts = (struct FieldObj **)&obj->entries[obj->motionStart];
            j = obj->motionCount;
            for (; j != 0; j--, parts++)
            {
                if (!((*parts)->move.bytes.b2B5 & 8))
                    motion_obj_step_motion((struct FieldObj *)(*parts));
            }
        }
        if (obj->flags209 & 1)
            refresh_sub_pair_lists(obj);
        if (!(obj->flags2A9 & 0x40))
        {
            if (obj->flags291 & 1)
                step_sub_pair(obj);
            else if (((struct FieldObj *)obj->subA)->u.bro.flags.bytes.b358 & 8)
                obj_pair_tick(obj);
            else
                pair_frame_update((struct CtPair *)obj);
        }
        update_sub_pair_layers(obj);
        obj_select_state_code((struct FieldObj *)obj->subA, MEMBER(obj, 0x246, SceneField246).field);
        obj_select_state_code((struct FieldObj *)obj->subB, MEMBER(obj, 0x246, SceneField246).field);
        if (obj->modeCount != 0)
        {
            struct FieldObj **list = (struct FieldObj **)&obj->entries[obj->modeStart];
            s32 j = obj->modeCount;

            for (; j != 0; j--, list++)
                obj_update_mode(*list);
        }
        {
            s32 i;

            p = (struct FieldObj **)obj->heapBufs;
            for (i = 0; i < 8; i++, p++)
                obj_advance_step((struct TileObj *)(*p), obj->entries, obj->entryCount);
        }
    }

    if (!(obj->flags291 & 1) || (s8)obj->gfxState <= 0)
    {
        if (obj->phase12A != 7 && obj->phase12A != 8 && MEMBER(obj, 0xF8, SceneBitsF8).b6 &&
            !MEMBER(obj, 0xF8, SceneBitsF8).b8 && !MEMBER(obj, 0xF8, SceneBitsF8).b9)
            camera_update(obj, MEMBER(obj, 0xFA, SceneBitsFA).field);
        obj->camX = obj->scrollX + obj->half12E;
        obj->camY = obj->scrollY + obj->half130;
        if (obj->camX < 0)
            obj->camX = 0;
        else if (obj->camX > obj->mapWidth - 0xF0)
            obj->camX = obj->mapWidth - 0xF0;
        if (obj->camY < 0)
            obj->camY = 0;
        else if (obj->camY > obj->mapHeight - 0xA0)
            obj->camY = obj->mapHeight - 0xA0;
        parts = (struct FieldObj **)obj->entries;
        if (!(obj->flags291 & 1))
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                {
                    struct VtSlot *entry =
                        (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x40);

                    entry->fn((u8 *)(*parts) + entry->offset, obj->camX, obj->camY, obj->entries);
                }
                ((struct PartClass *)(*parts)->klass)
                    ->refresh((u8 *)(*parts) + ((struct PartClass *)(*parts)->klass)->refreshThisAdj, 0);
                {
                    struct VtSlot *entry =
                        (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x48);

                    entry->fn((u8 *)(*parts) + entry->offset);
                }
            }
        }
        else
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                {
                    struct VtSlot *entry =
                        (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x40);

                    entry->fn((u8 *)(*parts) + entry->offset, obj->camX, obj->camY, obj->entries);
                }
                {
                    struct VtSlot *entry =
                        (struct VtSlot *)((u8 *)((struct PartClass *)(*parts)->klass) + 0x48);

                    entry->fn((u8 *)(*parts) + entry->offset);
                }
            }
        }
        {
            s32 j;

            p = (struct FieldObj **)obj->heapBufs;
            j = 8;
            for (; j != 0; j--, p++)
            {
                write_oam_entry(*p, obj->camX, obj->camY);
                update_footprint_level((struct TileObj *)(*p));
            }
        }
    }

    if (!(obj->flags291 & 1) || (s8)obj->gfxState < 0)
    {
        if ((obj->flags208 & 0x10) &&
            ((struct FieldObj *)obj->subA)->posY == ((struct FieldObj *)obj->subB)->posY)
        {
            if (SCENE_LEAD_BITS(obj) == 0x8000)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->depthE--;
            else if (SCENE_LEAD_BITS(obj) == 0x10000)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->depthE--;
        }
        if (((struct FieldObj *)obj->subA)->standingOn != -1)
        {
            linked = obj->entries[((struct FieldObj *)obj->subA)->standingOn];
            lvl = (u8)(((struct ScenePartSprite *)linked->sprite)->mid2 >
                               ((struct ScenePartSprite *)linked->sprite)->lo2
                           ? ((struct ScenePartSprite *)linked->sprite)->lo2
                           : ((struct ScenePartSprite *)linked->sprite)->mid2);
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->lo2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->lo2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->mid2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->mid2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->lo2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->lo2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->mid2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->mid2 = lvl;
            if (((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->depthE >=
                ((struct ScenePartSprite *)linked->sprite)->depthE)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->sprite)->depthE =
                    ((struct ScenePartSprite *)linked->sprite)->depthE - 1;
            if (((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->depthE >=
                ((struct ScenePartSprite *)linked->sprite)->depthE)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subA)->u.bro.attached)->depthE =
                    ((struct ScenePartSprite *)linked->sprite)->depthE - 1;
        }
        if (((struct FieldObj *)obj->subB)->standingOn != -1)
        {
            linked = obj->entries[((struct FieldObj *)obj->subB)->standingOn];
            lvl = (u8)(((struct ScenePartSprite *)linked->sprite)->mid2 >
                               ((struct ScenePartSprite *)linked->sprite)->lo2
                           ? ((struct ScenePartSprite *)linked->sprite)->lo2
                           : ((struct ScenePartSprite *)linked->sprite)->mid2);
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->lo2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->lo2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->mid2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->mid2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->lo2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->lo2 = lvl;
            if (lvl < ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->mid2)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->mid2 = lvl;
            if (((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->depthE >=
                ((struct ScenePartSprite *)linked->sprite)->depthE)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->sprite)->depthE =
                    ((struct ScenePartSprite *)linked->sprite)->depthE - 1;
            if (((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->depthE >=
                ((struct ScenePartSprite *)linked->sprite)->depthE)
                ((struct ScenePartSprite *)((struct FieldObj *)obj->subB)->u.bro.attached)->depthE =
                    ((struct ScenePartSprite *)linked->sprite)->depthE - 1;
        }
        if ((a = ((struct FieldObj *)obj->subA)->posY) / 256 <
                (b = ((struct FieldObj *)obj->subB)->posY) / 256 ||
            (a / 256 == b / 256 && SCENE_LEAD_BITS(obj) == 0x10000))
        {
            sync_levels_with_list((struct FieldObj *)obj->subA, (struct FieldObj **)obj->entries,
                                  obj->entryCount);
            sync_levels_with_list((struct FieldObj *)obj->subB, (struct FieldObj **)obj->entries,
                                  obj->entryCount);
        }
        else
        {
            sync_levels_with_list((struct FieldObj *)obj->subB, (struct FieldObj **)obj->entries,
                                  obj->entryCount);
            {
                struct FieldObj **list = (struct FieldObj **)obj->entries;

                sync_levels_with_list(
                    (struct FieldObj *)obj->subA,
                    (struct FieldObj **)(MEMBER(obj, 0x246, SceneField246).field == 3 ? list + 1 : list),
                    MEMBER(obj, 0x246, SceneField246).field == 3 ? obj->entryCount - 1 : obj->entryCount);
            }
        }
        update_entry_sprites(obj);
        update_obj_list();
        if (((struct FieldObj *)obj->subA)->u.bro.touch.bytes.b350 & 0x3F)
            obj->half11E = *obj->keys;
    }

    clamp_camera_to_map(obj->map304, obj->camX, obj->camY);
    if (obj->flagsFC & 4)
    {
        u8 *text = (u8 *)obj->table + 0x27C;

        show_text_window((u32)obj->effect31C, !(obj->flagsFC & 2) ? 4 : 0x74, text, 0);
        MEMBER(obj, 0xFC, SceneBits8).b2 = 0;
    }
}

/* Saves the scene object's state into its save block (attrPtr): copies the 0x574-byte work buffer
   at gSaveData (cpu_set, 0x15D words) to attrPtr + 4, puts attrs bits 0-4 into the block's
   flag byte as bits 1-5 (bits 6 and 7 stay where they are) and sets bit 0 to mark the block as
   holding a copy. obj_pack_attrs does the reverse. */
void scene_obj_return_copy(struct PackObj *obj)
{
    cpu_set(gSaveData, obj->attrPtr + 4, 0x0400015D);
    ((struct AttrBits *)obj->attrPtr)->b1 = obj->attrs.b0;
    ((struct AttrBits *)obj->attrPtr)->b2 = obj->attrs.b1;
    ((struct AttrBits *)obj->attrPtr)->b3 = obj->attrs.b2;
    ((struct AttrBits *)obj->attrPtr)->b4 = obj->attrs.b3;
    ((struct AttrBits *)obj->attrPtr)->b5 = obj->attrs.b4;
    ((struct AttrBits *)obj->attrPtr)->b6 = (u8)(*(u8 *)&obj->attrs << 1) >> 7;
    ((struct AttrBits *)obj->attrPtr)->b7 = obj->attrs.b7;
    ((struct AttrBits *)obj->attrPtr)->b0 = 1;
}

/* Restores the scene object's state from its save block (attrPtr), the reverse of
   scene_obj_return_copy: copies the 0x15D words at attrPtr + 4 back into the work buffer at
   gSaveData, takes the block's flag bits 1-5 back into attrs bits 0-4 and its bits 6-7 into
   attrs bits 6-7, and clears bit 0: the block no longer holds a copy. */
void obj_pack_attrs(struct PackObj *obj)
{
    cpu_set(obj->attrPtr + 4, gSaveData, 0x0400015D); /* 32-bit words, 0x15D of them */
    obj->attrs.b0 = (*obj->attrPtr << 30) >> 31;
    obj->attrs.b1 = (*obj->attrPtr << 29) >> 31;
    obj->attrs.b2 = (*obj->attrPtr << 28) >> 31;
    obj->attrs.b3 = (*obj->attrPtr << 27) >> 31;
    obj->attrs.b4 = (*obj->attrPtr << 26) >> 31;
    obj->attrs.b6 = (u8)(*obj->attrPtr << 1) >> 7;
    obj->attrs.b7 = ((u32)*obj->attrPtr << 24) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b0 = 0;
}
