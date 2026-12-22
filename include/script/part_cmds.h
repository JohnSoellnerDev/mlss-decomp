#ifndef GUARD_SCRIPT_PART_CMDS_H
#define GUARD_SCRIPT_PART_CMDS_H

#include "global.h"

struct HeapOwner;
struct OwnerObj;
struct SlotTable;

/* Script commands on owner parts and slot nodes, with small text-entry and slot helpers. */

u32 cmd_slot_flag_copy(struct OwnerObj *obj, u32 *out, u32 *args);
u32 cmd_slot_set_stream(struct OwnerObj *obj, u8 *node, u32 *stream);
u32 cmd_wait_flag_copy(struct OwnerObj *obj, u32 *rec, u32 *p);
u32 cmd_owner_flag_copy(struct OwnerObj *owner, u32 *dst, u32 *args);
u8 cmd_restore_word0(void *owner, void *rec, u32 *args);
u32 cmd_owner_set_var(struct OwnerObj *obj, u8 *vars, u32 *args, u8 *ctx);
u32 cmd_owner_part_copy(struct OwnerObj *owner, u32 *dst, u32 *args);
u32 cmd_owner_part_reset(struct OwnerObj *obj, u8 *addr, u32 *args);
u32 cmd_reset_obj_part(struct OwnerObj *obj, u8 *state, u32 *params, u8 slot);
u32 cmd_part_shift(struct OwnerObj *obj, void *unused, u32 *p);
u32 cmd_find_part_copy(struct OwnerObj *obj, u32 *dst, u32 *args, u8 key);
u32 cmd_part_flag4(struct OwnerObj *obj, void *unused, u32 *args);
u32 cmd_node_stream(struct OwnerObj *obj, u8 *rec);
void cmd_slot_clear_flag2(struct OwnerObj *owner, u8 *node, u8 idx);
void cmd_part_scan(struct OwnerObj *obj, u8 *node, u8 idx);
void clear_node_bit9(struct OwnerObj *obj, u8 *node);
void slot_clear_flag800_if_idle(struct OwnerObj *obj, u8 *node);
void setup_bg_entry(struct OwnerObj *obj, u8 idx, u8 layer, u8 pal, void *gfx, u16 bgArg, u16 curWord20,
                    u8 curMid4);
u32 create_text_entry(u8 *owner, u8 idx, u32 regionBase, u32 regionSize, u32 recordCount);
u16 read_entry_half_1a0(struct OwnerObj *owner, u8 idx);
void set_state_word_1784(struct OwnerObj *owner, u8 value);
void owner_set_slot_number(struct OwnerObj *obj, u8 value);
void set_state_word_1780(struct OwnerObj *obj, u8 value);
void owner_set_flags_both(struct OwnerObj *obj, u32 mask);
void owner_clear_flags_1788(struct OwnerObj *obj, u32 mask);
void owner_set_flags_1788(struct OwnerObj *obj, u32 mask);
void owner_clear_slot_buffers(struct OwnerObj *obj, u8 idx);
void reset_entry_part(struct OwnerObj *obj, u8 idx, u32 arg);
void reset_root_params(struct OwnerObj *owner, u32 arg);
void slot_place_sprite(struct SlotTable *table, u8 idx);
u32 slot_countdown_step(struct SlotTable *table, u8 idx);
void slot_detach_entry(struct SlotTable *table, u8 idx);
void heap_free_owner(struct HeapOwner *owner, u32 flags);

#endif /* GUARD_SCRIPT_PART_CMDS_H */
