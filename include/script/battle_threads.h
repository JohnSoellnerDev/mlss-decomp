#ifndef GUARD_SCRIPT_BATTLE_THREADS_H
#define GUARD_SCRIPT_BATTLE_THREADS_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct Emotes;
struct TileHeap;

bool battle_script_run_thread(struct BattleScript *script, struct BattleThread *node);

void battle_script_check_move(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void battle_script_check_level(struct BattleScript *script, struct BattleThread *node, u8 idx);
void battle_script_check_attack(struct BattleScript *script, struct BattleThread *node);
void battle_script_check_slot(struct BattleScript *script, struct BattleThread *node);

void battle_script_init_text_layer(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx,
                                   u16 bgArg, u16 timerTile, u8 timerPalette);
struct TileHeap *battle_script_create_text(struct BattleScript *script, u8 idx, u32 regionBase,
                                           u32 regionSize, u32 recordCount);

u16 battle_script_part_flags(struct BattleScript *script, u8 idx);
void battle_script_set_var_49(struct BattleScript *script, u8 value);
void battle_script_set_slot_var(struct BattleScript *script, u8 value);
void battle_script_set_enemies_left(struct BattleScript *script, u8 value);
void battle_script_raise_events(struct BattleScript *script, u32 mask);
void battle_script_clear_events(struct BattleScript *script, u32 mask);
void battle_script_set_events(struct BattleScript *script, u32 mask);
void battle_script_clear_slot(struct BattleScript *script, u8 idx);
void battle_script_start_part(struct BattleScript *script, u8 idx, u32 pc);
void battle_script_start_main(struct BattleScript *script, u32 pc);

void battle_emote_place(struct Emotes *table, u8 idx);
bool battle_emote_countdown(struct Emotes *table, u8 idx);
void battle_emote_hide(struct Emotes *table, u8 idx);
void battle_emotes_destroy(struct Emotes *table, u32 flags);

#endif /* GUARD_SCRIPT_BATTLE_THREADS_H */
