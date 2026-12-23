#ifndef GUARD_FIELD_ROOM_CHANGE_H
#define GUARD_FIELD_ROOM_CHANGE_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

void room_restore_display(struct Room *obj);
/* Old-style definition: callers pass the arguments as full words. */
void room_start_fade(struct Room *obj, u32 mode, u32 drawArgA, s32 drawArgBArg, s32 blockMaskLoArg,
                     s32 blockMaskHiArg);
/* Old-style definition: callers pass the arguments as full words. */
void room_start_circle_wipe(struct Room *obj, u32 mode, u32 duration, s16 x, s16 y);
u32 room_fade_running(struct Room *obj);
void room_tear_down(struct Room *obj);
void room_open_menu(struct Room *obj);
void room_open_save_menu(struct Room *obj);
void room_open_map(struct Room *obj);
void room_open_shop(struct Room *obj);
void room_meet_enemy(struct Room *obj, u32 mode, struct FieldObj *lead, struct FieldObj *other, ByteArg flag);
void room_set_battle(struct Room *obj, s32 idArg, u8 index, s32 bodyArg, u32 start, u32 background, u32 music,
                     u32 staysAfterWin, u32 staysAfterFlight, u32 mayLose, u32 bro);
void room_start_battle(struct Room *obj);
void room_take_exit(struct Room *obj);
void room_change_room(struct Room *obj, u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset,
                      s32 script, s8 music, ByteArg leavesBro);
void room_start_game_over(struct Room *obj);

#endif /* GUARD_FIELD_ROOM_CHANGE_H */
