#ifndef GUARD_FIELD_BROS_H
#define GUARD_FIELD_BROS_H

#include "global.h"
#include "field/obj_child_forward.h"
#include "hero/hero_follow.h"
#include "struct/field_obj.h"
#include "struct/room.h"

/* What the techniques of the two bros have in common. */

/* The gravity of a bro who jumps over to the other one; half of it under water */
#define BRO_JUMP_GRAVITY 0xEE

/* Gives the buttons of the bros (bit 0 the one in front, bit 1 the one behind) back their actions and icons. */
static inline void bros_update_buttons(struct Room *room, u32 which)
{
    if ((which & 1) != 0)
    {
        bro_restore_action_set(room->front);
        bro_update_button(room, room->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(room->back);
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* The start of a technique: both stand still, the one behind turns to the other. */
static inline void bros_halt(struct Room *room)
{
    bros_stop(room, 1, 1);
    bro_restore_action_set(room->front);
    bro_update_button(room, room->front, 0, 0);
}

#endif /* GUARD_FIELD_BROS_H */
