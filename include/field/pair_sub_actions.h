#ifndef GUARD_FIELD_PAIR_SUB_ACTIONS_H
#define GUARD_FIELD_PAIR_SUB_ACTIONS_H

#include "global.h"

struct FieldObj;
struct Room;

/* What the scripts ask about the bros and tell them, and the way into a battle: the bros end what they are
 * doing. */

void bros_stop_surf(struct Room *obj);
u8 bros_dashing(struct Room *pair);
u8 bros_in_whirl(struct Room *obj);
u8 bros_on_peg(struct Room *pair);
u8 bros_pair_jumping(struct Room *pair);
u8 bros_in_technique(struct Room *pair);
void bros_end_pair_move_unstuck(struct Room *pair, u32 phase);
u32 hammer_level(void *obj);
void bros_step_change_places(struct Room *obj);
void room_set_joins_on_touch(struct Room *obj, u32 value);
void bros_stop_hand_sounds(struct Room *obj);
void front_bro_end_tool(struct Room *obj);
u8 bro_button_value(struct Room *obj, u32 idx);
void bros_refresh_buttons(struct Room *obj, u32 subMask);
void bros_reset_buttons(struct Room *obj, u32 unitMask);
void bro_load_button_icon(struct Room *room, struct FieldObj *sub);
void room_mark_link(struct Room *room, struct FieldObj *bro);
void bro_check_dig_out(struct Room *pair, struct FieldObj *sub);
void bros_set_pair_move_unstuck(struct Room *obj, u32 mode);
void room_start_battle_transition(struct Room *obj, u32 unused, u32 flag);
void room_step_battle_transition(struct Room *obj);
void bros_step_battle_start(struct Room *pair);
void bro_step_battle_start(struct Room *obj, struct FieldObj *sub);
void bros_step_joined_battle_start(struct Room *pair);

#endif /* GUARD_FIELD_PAIR_SUB_ACTIONS_H */
