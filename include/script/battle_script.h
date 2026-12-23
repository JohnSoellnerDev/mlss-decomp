#ifndef GUARD_SCRIPT_BATTLE_SCRIPT_H
#define GUARD_SCRIPT_BATTLE_SCRIPT_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct Emotes;

/* Arguments of cmd_start_slot_script. */
struct SlotStartCmd
{
    u32 mode; /* bit 0: this script waits for the slot's; bit 1: the slot's script is at pc, else it is what comes up
               * to pc and this script goes on there; bit 2: it is queued if the slot's thread runs one */
    s32 slot;
    u32 pc;
};

struct Emotes *battle_emotes_init(struct Emotes *table);
u8 battle_emote_show(struct Emotes *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY,
                     u8 lifetime);

struct BattleScript *battle_script_init(struct BattleScript *script, u8 prio, const u8 *tag);
void battle_script_destroy(struct BattleScript *script, u32 flags);
void battle_script_update(struct BattleScript *script);
void battle_script_interrupt_part(struct BattleScript *script, u8 slot, u32 pc);
void battle_script_update_waits(struct BattleScript *script);
void battle_script_count_anim(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void battle_script_step_scroll(struct BattleScript *script, struct BattleThread *thread);
void battle_script_step_shake(struct BattleScript *script);
bool battle_script_next_command(struct BattleScript *script, struct BattleThread *thread);
s8 battle_script_run_command(struct BattleScript *script, struct BattleThread *thread, u32 *args);

#endif /* GUARD_SCRIPT_BATTLE_SCRIPT_H */
