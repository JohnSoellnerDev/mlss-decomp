#ifndef GUARD_FIELD_ROOM_UPDATE_H
#define GUARD_FIELD_ROOM_UPDATE_H

#include "global.h"

struct Room;

void room_update(struct Room *room);
void room_save_backup(struct Room *room);
void room_restore_backup(struct Room *room);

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

void room_step_contacts(struct Room *room);
void room_step_entries(struct Room *room);
u32 room_bros_touching(struct Room *owner, u32 idx);
bool room_test_keys(struct Room *room, u32 which);
bool room_step_konami_code(struct Room *room);

#endif /* GUARD_FIELD_ROOM_UPDATE_H */
