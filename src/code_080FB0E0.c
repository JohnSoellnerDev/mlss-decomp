#include "global.h"
#include "struct/owner.h"
#include "struct/obj_list.h"
#include "struct/spr_bits12.h"
#include "struct/owner_state.h"
#include "struct/spr_bits11.h"
#include "gfx/sprite_parts.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/script_owner.h"
#include "system/agb_main.h"
#include "text/text_box.h"
#include "text/text_window.h"

struct ScriptObj;

struct Slot
{
    u8 *obj;
    u8 filler4[0x14 - 4];
    s32 xFix;
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 scale;
    u8 flags;
    u8 unk3D;
    u8 filler3E[0x40 - 0x3E];
};

extern u8 *gUnk_03000FC0;
extern u8 gOwnerTypeCreateDestroy[];
extern u8 gStateTag[];
extern u32 gTextExtraFlagPtrs[];
extern u32 gTextCountPtrs[];
extern u32 gTextKindPtrs[];
extern u32 gTextModePtrs[];
extern u32 gTextHalfPtrs[];
extern u8 *gEffectState;
extern u8 *gMemRoutines;
extern u8 gUnk_03000C80[];
extern u8 gClaimKindTable[];


// Sets the mirror bit (bit 6 of the sprite byte at +0x11).
static inline void spr_set_b6(u8 *spr, u32 flag)
{
    ((struct SprBits11 *)(spr + 0x11))->b6 = flag;
}


/* Script command: for the slot cmd[0] in the owner's object list, keeps its current animation (the object's
 * +0x24 value) and sets the tween argument to cmd[1], sets the mirror bit from cmd[2], and marks bit 0x10 of
 * its flag byte at 0x12. Returns 1. */
u32 cmd_set_object_flags_list(struct Owner *owner, u32 unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], owner->list->slots[cmd[0]].obj[0x24], cmd[1]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[2]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: starts a tween on slot cmd[0] of the owner's object list (with cmd[1] and cmd[2]), sets that slot's
 * b6 flag from cmd[3], and sets bit 4 of the slot object's byte 0x12. Returns 1. */
u32 cmd_set_obj_flags_list2(struct Owner *owner, u32 unused, u32 *cmd)
{
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1], cmd[2]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[3]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the object in slot cmd[0] to tween animation cmd[1], sets its mirror bit from
 * cmd[2], clears bit 4 of its flag byte at 0x12, then sets its flags state from cmd[3] and returns
 * that result (the script waits on the object when it is nonzero). */
u32 cmd_obj_op_ae49(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 *spr;

    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1], 0);
    spr = owner->list->slots[cmd[0]].obj;
    spr_set_b6(spr, cmd[2]);
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[3], 0);
}

/* Script command: loads slot cmd[0] into the owner's working object, makes sure it has a tween sprite,
   sets its tween animation (cmd[2], cmd[3]), stores the object back, then sets the sprite's b6 flag
   (cmd[4]) and bit 0x10 of byte 0x12. Returns 1. */
u32 cmd_place_slot_flags(struct Owner *owner, u32 unused, u32 *cmd)
{
    slot_load_object(owner, (u8)cmd[0]);
    ensure_tween_sprite((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[1]);
    set_tween_anim((struct StatsCtx *)owner->list, (u8)cmd[0], cmd[2], cmd[3]);
    slot_store_object(owner, (u8)cmd[0]);
    spr_set_b6(owner->list->slots[cmd[0]].obj, cmd[4]);
    owner->list->slots[cmd[0]].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the current slot's object to tween animation cmd[0] with argument cmd[1],
 * sets its mirror bit from cmd[2] and marks bit 0x10 of its flag byte at 0x12. Returns 1. */
u32 cmd_set_pos_for_current(struct Owner *owner, u32 unused, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;

    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[0], cmd[1]);
    spr_set_b6(owner->list->slots[slot].obj, cmd[2]);
    owner->list->slots[slot].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: sets the current slot's object to the animation cmd[0], clears its 0x10 flag bit, sets the
 * mirror bit from cmd[1] and then sets its flags state from cmd[2]. */
u32 cmd_object_op_cur(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;
    u8 *spr;

    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[0], 0);
    spr = owner->list->slots[slot].obj;
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    spr_set_b6(spr, cmd[1]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[2], 0);
}

/* Places the current slot's object at the position and animation given by cmd[0..3]: loads it, sets up
 * its tween sprite and animation, stores it back, and marks its +0x12 flag bit 4. Returns 1. */
u32 cmd_place_obj_sync(struct Owner *owner, u32 unused, u32 *cmd)
{
    u8 index = owner->unk24->cur9A0 - 1;

    slot_load_object(owner, index);
    ensure_tween_sprite((struct StatsCtx *)owner->list, index, cmd[0]);
    set_tween_anim((struct StatsCtx *)owner->list, index, cmd[1], cmd[2]);
    slot_store_object(owner, index);
    spr_set_b6(owner->list->slots[index].obj, cmd[3]);
    owner->list->slots[index].obj[0x12] |= 0x10;
    return 1;
}

/* Script command: loads the current object into its slot, sets its tween sprite and animation,
 * clears its 0x10 flag, sets the mirror bit from cmd[2] and then sets its flags state from cmd[3]. */
u32 cmd_place_obj_flags3(struct Owner *owner, struct ScriptObj *rec, u32 *cmd)
{
    u8 slot = owner->unk24->cur9A0 - 1;
    u8 *spr;

    slot_load_object(owner, slot);
    ensure_tween_sprite((struct StatsCtx *)owner->list, slot, cmd[0]);
    set_tween_anim((struct StatsCtx *)owner->list, slot, cmd[1], 0);
    slot_store_object(owner, slot);
    spr = owner->list->slots[slot].obj;
    ((struct SprBits12 *)(spr + 0x12))->b4 = 0;
    spr_set_b6(spr, cmd[2]);
    return flags_vars_set_obj_state((u8 *)owner + 0x1C, rec, (struct FlagRec *)spr, (u8)cmd[3], 0);
}

/* Script command: resets the global effect slot at gEffectState + 0x1F8 with the object word cmd[1] (flags 1, mask 0xFF). */
u32 cmd_obj_setup_global(struct Owner *owner, u32 unused, u32 *cmd)
{
    reset_obj_params_b((u8 *)owner + 0x1C, (struct ScriptObj *)(gEffectState + 0x1F8), cmd[1], 0, 1, 0xFF);
    return 1;
}

/* Script command: for slot cmd[0] it clears the u16 at +0x148 of that slot's 0xA8-byte record and copies the
 * next record's second word into its first word. It also sets bit 1 of the slot object's flag byte at 0x12
 * and clears bits 0-2. Returns 1. */
u32 cmd_reset_next_record(struct Owner *owner, u32 unused, u32 *cmd)
{
    u32 idx = cmd[0];
    u8 *rec = (u8 *)owner->unk24 + idx * 0xA8;
    u8 *nextRec = rec + 0xA8;
    u8 *obj = owner->list->slots[idx].obj;
    s32 v;

    *(u16 *)(rec + 0x148) = 0;
    *(u32 *)nextRec = *(u32 *)(nextRec + 4);
    v = obj[0x12];
    v = (-7 & v) | 2;
    obj[0x12] = v;
    return 1;
}
