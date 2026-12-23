#ifndef GUARD_FIELD_ROOM_CHANGE_H
#define GUARD_FIELD_ROOM_CHANGE_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

void room_restore_display(struct Room *room);
/* Old-style definition: callers pass the arguments as full words. */
void room_start_fade(struct Room *room, u32 mode, u32 drawArgA, u16 colour, u16 bgRows, u16 objRows);
/* Old-style definition: callers pass the arguments as full words. */
void room_start_circle_wipe(struct Room *room, u32 mode, u32 duration, s16 x, s16 y);
bool room_fade_running(struct Room *room);
void room_tear_down(struct Room *room);
void room_open_menu(struct Room *room);
void room_open_save_menu(struct Room *room);
void room_open_map(struct Room *room);
void room_open_shop(struct Room *room);
void room_meet_enemy(struct Room *room, u32 mode, struct FieldObj *lead, struct FieldObj *other,
                     BoolArg scrollsArg);
void room_set_battle(struct Room *room, u32 battle, u8 index, u8 body, u32 start, u32 background, u32 music,
                     u32 staysAfterWin, u32 staysAfterFlight, u32 mayLose, u32 bro);
void room_start_battle(struct Room *room);
void room_take_exit(struct Room *room);
void room_change_room(struct Room *room, u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset,
                      s32 script, s8 music, BoolArg leavesBro);
void room_start_game_over(struct Room *room);

#endif /* GUARD_FIELD_ROOM_CHANGE_H */
