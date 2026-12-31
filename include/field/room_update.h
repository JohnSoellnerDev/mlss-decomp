#ifndef GUARD_FIELD_ROOM_UPDATE_H
#define GUARD_FIELD_ROOM_UPDATE_H

#include "global.h"

struct Room;

/* What the player can ask for; the switch keys (L, R) change what a bro's button does. */
enum RoomKeys
{
    KEYS_FRONT_BUTTON = 0,
    KEYS_BACK_BUTTON = 1,
    KEYS_FRONT_SWITCH = 2,
    KEYS_BACK_SWITCH = 3,
    KEYS_CHANGE_PLACES = 4,     /* Start */
    KEYS_MENU = 5,              /* Select */
    KEYS_SHOULDERS_PRESSED = 6, /* L while R is held, or the reverse */
    KEYS_SHOULDERS_HELD = 7,
};

#endif /* GUARD_FIELD_ROOM_UPDATE_H */
