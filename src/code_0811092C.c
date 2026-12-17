#include "global.h"
#include "ram_routines.h"
#include "struct/action_record.h"
#include "struct/action_obj.h"
#include "struct/layout_node.h"
#include "struct/layout_offsets.h"
#include "struct/action_part.h"
#include "battle/action_part_states.h"
#include "gfx/sprite_objects.h"

u32 lookup_link_slot(struct ActionObj *obj);
void set_motion_start(struct ActionObj *obj, s32 speed);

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
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
    obj->link = slot;
    return 0;
}
