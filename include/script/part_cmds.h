#ifndef GUARD_SCRIPT_PART_CMDS_H
#define GUARD_SCRIPT_PART_CMDS_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct HeapOwner;
struct ScriptThread;
struct SlotTable;
struct TileHeap;

/* Script commands on owner parts and slot nodes, with small text-entry and slot helpers. */

u32 cmd_slot_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_slot_set_stream(struct BattleScript *script, struct BattleThread *node, u32 *args);
u32 cmd_wait_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_owner_flag_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u8 cmd_restore_word0(struct BattleScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_owner_set_var(struct BattleScript *script, struct BattleThread *node, u32 *args, u32 *vars);
u32 cmd_owner_part_copy(struct BattleScript *script, struct BattleThread *thread, u32 *args);
u32 cmd_owner_part_reset(struct BattleScript *script, struct BattleThread *node, u32 *args);
u32 cmd_reset_obj_part(struct BattleScript *script, struct BattleThread *unused, u32 *args, u8 slot);
u32 cmd_part_shift(struct BattleScript *script, void *unused, u32 *args);
u32 cmd_find_part_copy(struct BattleScript *script, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_part_flag4(struct BattleScript *script, void *unused, u32 *args);
u32 cmd_node_stream(struct BattleScript *script, struct BattleThread *node);
void cmd_slot_clear_flag2(struct BattleScript *script, struct BattleThread *thread, u8 slot);
void cmd_part_scan(struct BattleScript *script, struct BattleThread *node, u8 idx);
void clear_node_bit9(struct BattleScript *script, struct BattleThread *node);
void slot_clear_flag800_if_idle(struct BattleScript *script, struct BattleThread *node);
void setup_bg_entry(struct BattleScript *script, u8 idx, u8 layer, u8 pal, void *gfx, u16 bgArg,
                    u16 timerTile, u8 timerPalette);
struct TileHeap *create_text_entry(struct BattleScript *script, u8 idx, u32 regionBase, u32 regionSize,
                                   u32 recordCount);
u16 read_entry_half_1a0(struct BattleScript *script, u8 idx);
void set_state_word_1784(struct BattleScript *script, u8 value);
void owner_set_slot_number(struct BattleScript *script, u8 value);
void set_state_word_1780(struct BattleScript *script, u8 value);
void owner_set_flags_both(struct BattleScript *script, u32 mask);
void owner_clear_flags_1788(struct BattleScript *script, u32 mask);
void owner_set_flags_1788(struct BattleScript *script, u32 mask);
void owner_clear_slot_buffers(struct BattleScript *script, u8 idx);
void reset_entry_part(struct BattleScript *script, u8 idx, u32 pc);
void reset_root_params(struct BattleScript *script, u32 pc);
void slot_place_sprite(struct SlotTable *table, u8 idx);
u32 slot_countdown_step(struct SlotTable *table, u8 idx);
void slot_detach_entry(struct SlotTable *table, u8 idx);
void heap_free_owner(struct HeapOwner *owner, u32 flags);

#endif /* GUARD_SCRIPT_PART_CMDS_H */
