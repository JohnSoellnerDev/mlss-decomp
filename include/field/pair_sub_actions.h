#ifndef GUARD_FIELD_PAIR_SUB_ACTIONS_H
#define GUARD_FIELD_PAIR_SUB_ACTIONS_H

#include "global.h"

struct FieldObj;
struct Room;

/* What the scripts ask about the bros and tell them, and the way into a battle: the bros end what they are
 * doing. */

void bros_stop_surf(struct Room *room);
u8 bros_dashing(struct Room *room);
u8 bros_in_whirl(struct Room *room);
u8 bros_on_peg(struct Room *room);
u8 bros_pair_jumping(struct Room *room);
u8 bros_in_technique(struct Room *room);
void bros_end_pair_move_unstuck(struct Room *room, u32 miniOnly);
u32 hammer_level(void *obj);
void bros_step_change_places(struct Room *room);
void room_set_joins_on_touch(struct Room *room, u32 value);
void bros_stop_hand_sounds(struct Room *room);
void front_bro_end_tool(struct Room *room);
u8 bro_button_value(struct Room *room, u32 broIndex);
void bros_refresh_buttons(struct Room *room, u32 which);
void bros_reset_buttons(struct Room *room, u32 which);
void bro_load_button_icon(struct Room *room, struct FieldObj *bro);
void room_mark_link(struct Room *room, struct FieldObj *bro);
void bro_check_dig_out(struct Room *room, struct FieldObj *bro);
void bros_set_pair_move_unstuck(struct Room *room, u32 mode);
void room_start_battle_transition(struct Room *room, u32 unused, u32 toBattleArg);
void room_step_battle_transition(struct Room *room);
void bros_step_battle_start(struct Room *room);
void bro_step_battle_start(struct Room *room, struct FieldObj *bro);
void bros_step_joined_battle_start(struct Room *room);

#endif /* GUARD_FIELD_PAIR_SUB_ACTIONS_H */
