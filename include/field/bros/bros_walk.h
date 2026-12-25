#ifndef GUARD_FIELD_BROS_BROS_WALK_H
#define GUARD_FIELD_BROS_BROS_WALK_H

#include "global.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct KeyRecord;
struct Room;

void bro_update_contacts(struct Room *room, struct FieldObj *bro, u8 skipEntities);
u32 bros_limit_distance(struct Room *room);
void front_bro_set_heading(struct Room *room, u8 dir);
void front_bro_steer(struct Room *room, struct KeyRecord *keys);
void back_bro_follow_trail(struct Room *room);
void room_slide_buttons(struct Room *room);
void bro_select_button(struct Room *room, u32 idx, s32 count);
void bros_stop(struct Room *room, u8 stopLead, u8 stopFollower);
void bro_press_button(struct Room *room, struct FieldObj *sub);
void bro_step_action(struct Room *room, struct FieldObj *sub);

void bro_end_barrel(struct Room *room, struct FieldObj *sub);
void front_bro_check_button(struct Room *room, u32 animFlag);
void back_bro_check_button(struct Room *room, u32 active);
void bros_approach(struct Room *room);
void bros_start_tool_technique(struct Room *room);
bool bro_is_stuck(struct Room *room, struct FieldObj *sub);
void bro_update_button(struct Room *room, struct FieldObj *bro, u32 list, u32 switchable);

void bros_line_up(struct Room *room, u32 backLeads);
void bros_extend_trail(struct Room *room);
void bros_join(struct Room *room, u32 atOnce);
bool front_bro_at_passage(struct Room *room, u32 underground);
void bros_part(struct Room *room, u8 switching, u8 shrinksOtherButton, u8 joinsOnLeave);
void bros_change_places(struct Room *room, s32 mode);
void bros_switch_leader(struct Room *room);
void room_switch_bro(struct Room *room, s32 mode);
bool bro_check_exit(struct Room *room, struct FieldObj *bro, u8 engage, u8 grounded, BoolArg useDirArg);

/* The same with a constant useDir (struct/stack_arg.h) */
#define BRO_CHECK_EXIT ((bool (*)(struct Room *, struct FieldObj *, u8, u8, BoolSlotArg))bro_check_exit)

void bros_enter_room(struct Room *room);
void bros_step_entering(struct Room *room);
void bros_check_on_map(struct Room *room);
void room_set_hammer_color(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_WALK_H */
