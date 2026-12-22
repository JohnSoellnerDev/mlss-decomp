#ifndef GUARD_SCENE_SCENE_MODES_H
#define GUARD_SCENE_SCENE_MODES_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct Room;

/* Scene display modes, circle wipe, teardown, screen starts for party, flag, sign and battle, and the
 * camera and scroll code. */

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
void room_place_bros(struct Room *obj);
void camera_jump_to_entry(struct Room *obj, s32 idx, u32 snap);
void camera_update(struct Room *obj, s32 focus_idx);
void room_start_obj_script(struct Room *room, struct FieldObj *bro, struct FieldObj *other);
void room_start_scroll(struct Room *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed);
void room_step_scroll(struct Room *obj);
void room_block_keys(struct Room *obj, u16 keepMask);
void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot);
void room_stop_scroll(struct Room *obj);
u16 room_is_scrolling(struct Room *obj);
void room_entry_screen_pos(struct Room *obj, u32 index, s32 *screenX, s32 *screenY);
void camera_stop_following(struct Room *obj);
void camera_start_following(struct Room *obj);
void room_start_ending(struct Room *scene);
void room_request_ending(struct Room *obj);
void room_request_game_over(struct Room *obj);
void room_start_next_battle(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_MODES_H */
