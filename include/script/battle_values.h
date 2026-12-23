#ifndef GUARD_SCRIPT_BATTLE_VALUES_H
#define GUARD_SCRIPT_BATTLE_VALUES_H

#include "global.h"

struct ActorPart;
struct BattleScript;

void slot_set_speed_or_time(void *unused0, s16 idx, u32 value, u8 mode);
s32 slot_get_value(void *unused0, s16 slotIdx, s32 field);
u32 battle_chosen_entry(struct BattleScript *script);
u32 battle_chosen_bros_level(struct BattleScript *script);
u32 battle_change_goods(u16 id, u16 amount);
u32 battle_change_item_count(u8 index, s16 amount);
void battle_count_beaten(struct ActorPart *slot);
void battle_raise_events_and_pause(u32 bits);
void battle_clear_events(u32 bits);
void battle_set_events(u32 bits);
void battle_raise_events(u32 bits);
void battle_allow_dodge(u8 active);
void slot_start_motion(s16 index, u8 moveHome);
void slot_set_move_time(s16 index, u32 time);
void slot_set_target(s32 idxArg, s32 x, s32 y, s32 z, u8 absolute);
void part_interrupt_script(struct ActorPart *obj);
void part_start_script(struct ActorPart *obj);
u32 slot_find_most_hurt(void *unused0, s32 threshold);
u32 slot_find_lowest_hp(void *unused0, s32 threshold);
u32 slot_find_highest_hp(void *unused0, s32 threshold);
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_flip(void *unused0, s16 idx, s8 flag);
void slot_set_ofs_z(void *unused0, s16 idx, s32 biasArg);
void slot_screen_pos(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ);

#endif /* GUARD_SCRIPT_BATTLE_VALUES_H */
