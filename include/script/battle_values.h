#ifndef GUARD_SCRIPT_BATTLE_VALUES_H
#define GUARD_SCRIPT_BATTLE_VALUES_H

#include "global.h"

struct ActorPart;
struct BattleScript;

u32 battle_change_goods(u16 id, u16 amount);
u32 battle_change_item_count(u8 index, s16 amount);

void battle_raise_events_and_pause(u32 bits);
void battle_clear_events(u32 bits);
void battle_set_events(u32 bits);
void battle_raise_events(u32 bits);
void battle_allow_dodge(u8 active);

void slot_start_motion(s16 index, u8 moveHome);
void slot_set_move_time(s16 index, u32 time);
void slot_set_target(s16 idx, s32 x, s32 y, s32 z, u8 absolute);
void part_interrupt_script(struct ActorPart *obj);
void part_start_script(struct ActorPart *obj);

#endif /* GUARD_SCRIPT_BATTLE_VALUES_H */
