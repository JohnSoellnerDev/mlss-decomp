#ifndef GUARD_FIELD_ROOM_BUILD_H
#define GUARD_FIELD_ROOM_BUILD_H

#include "global.h"

struct FieldObj;
struct Room;

/* What comes out of a block or the ground: 1 to 15 is also one more than the animation of the popup. */
enum DropKind
{
    DROP_NOTHING,
    DROP_COIN,
    DROP_COINS,
    DROP_MANY_COINS,

    DROP_MUSHROOM, /* from here on something with a name, see Room::build_item_message */
    DROP_NUTS,
    DROP_SYRUP,
    DROP_1UP_MUSHROOM,
    DROP_GOLDEN_MUSHROOM,
    DROP_HERB,
    DROP_RED_PEPPER,
    DROP_GREEN_PEPPER,
    DROP_BEAN /* 12 to 15: the four beans */
};

/* The result of drop_roll */
#define DROP_GIVEN 0x10 /* there is something */

#define SPRITE_POPUPS 0x8009

#endif /* GUARD_FIELD_ROOM_BUILD_H */
