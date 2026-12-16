#include "global.h"
#include "ram_routines.h"
#include "struct/action_record.h"
#include "struct/action_obj.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"

struct ActionPart
{
    u8 filler0[0x14];
    struct LayoutOffsets offs;
    u8 filler24[0x38 - 0x24];
    struct LayoutNode *unk38;
    u8 filler3C[0x7D - 0x3C];
    u8 unk7D;
    u8 filler7E[0xD8 - 0x7E];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler0E4[0xEC - 0xE4];
    s16 kind;
    u8 filler0EE[0x113 - 0xEE];
    u8 animFlag113;
    u8 filler114[0x11E - 0x114];
    u16 flags;
};

u32 lookup_link_slot(struct ActionObj *obj);
void set_motion_start(struct ActionObj *obj, s32 speed);
void sprite_set_action(struct ActionObj *obj, s32 action, u32 arg, u32 extra);

/* Action handler that ignores its object and returns -1 (no result). start_part_offset_effect installs it while the object's offset effect runs. */
u32 action_handler_return_minus1(void)
{
    return -1;
}

/* Looks up the link slot for obj. If it has one, returns it. Otherwise starts the 0x300 move
 * with action 1, clears obj->link and returns 0. */
s32 link_to_slot(struct ActionObj *obj)
{
    register s32 slot asm("r4") = lookup_link_slot(obj);
    if (slot != 0)
        return slot;
    set_motion_start(obj, 0x300);
    sprite_set_action(obj, 1, 0, 0);
    obj->link = slot;
    return 0;
}
