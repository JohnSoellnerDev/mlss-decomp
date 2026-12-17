#ifndef GUARD_SCRIPT_OBJECT_CMDS_H
#define GUARD_SCRIPT_OBJECT_CMDS_H

#include "global.h"

struct Entity;
struct ListEntryArgs;
struct OwnerObj;

/* Script commands on object-list entries, object modes and thread flags. */

u32 obj_entry_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_request_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_entry_mode(void *unused0, void *obj, void *unused2, s32 *args);
u32 obj_request_halfword(void *unused0, void *obj, void *unused2, u16 *args);
u32 obj_state_entry(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_state_direct(struct OwnerObj *owner, struct Entity *obj, u8 *dst, s32 *block);
u32 obj_reset_command(struct OwnerObj *owner, u32 unused, u32 *args);
u32 obj_state_entry_plain(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_routine_entry(struct OwnerObj *owner, void *unused, s32 *args);
u32 cmd_place_list_entry(struct OwnerObj *owner, void *unused, struct ListEntryArgs *args);
u32 obj_set_state_entry(struct OwnerObj *owner, void *unused, u32 *block);
u32 cmd_apply_list_entry(struct OwnerObj *owner, void *unused, u32 *cmd);
u32 obj_sub_pair_command(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_state_read_command(void *unused0, struct Entity *obj, void *unused2, u32 *block);
u32 cmd_set_obj_state(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args);
u32 cmd_place_object_toggle(struct OwnerObj *owner, struct Entity *obj, u8 *dst, u32 *args);
u32 cmd_set_obj_state_b(u8 *owner, u8 *obj, u32 *dst, u32 *args);
u32 cmd_commit_or_activate(void *unused0, void *obj, void *unused2, u32 *kind);
u32 cmd_toggle_flag(struct OwnerObj *owner, struct Entity *obj, void *unused, volatile u32 *block);
u32 cmd_set_sprite_slot(struct OwnerObj *owner, void *obj, void *unused, volatile u32 *block);
u32 cmd_set_obj_bit(void *owner, u8 *obj, void *thread, u32 *block);
u32 copy_word(void *unused, u32 *dst, u32 *src);
u32 cmd_copy_if_equal(void *ctx, u32 *out, u32 *args);
u32 cmd_set_var_from_flag(void *unused0, u8 *dst, s32 *args, u8 *value);
u32 cmd_copy_if_flag(struct OwnerObj *owner, u32 *dst, s32 *args);
u32 cmd_set_global_flag(u32 unused0, u32 unused1, u8 *args);
u32 cmd_stop_move(u8 *owner, u32 unused, u32 *cmd);
u32 cmd_find_slot(u8 *owner, u8 *objRef, u32 *out, u32 *rec, u32 kindArg, u32 countArg);
u32 cmd_set_clear_flag4(u8 *owner, u32 unused, u32 *cmd);
u32 unknown_thumb_080f2570(u32 unused, u8 *obj);
void sub_080F25D0(u8 *owner, u8 *state);
void sub_080F2610(u32 unused, u8 *obj, u8 *thread);
void sub_080F2634(u32 unused, u8 *obj, u8 *thread);
void sub_080F2658(u8 *owner, u32 unused, u8 *thread);
u32 sub_080F2680(u8 *owner, u8 *arg, u8 *thread);
void sub_080F26F4(u8 *task, u32 flags);
u8 *sub_080F2708(u8 *obj, u8 kind, u8 *data);
void *init_obj_slot_table(u8 **out);
u8 cmd_spawn_obj(void *table, u8 objIndex, u8 record, u8 follow, u16 baseX, u16 baseY, u8 lifetime);

#endif /* GUARD_SCRIPT_OBJECT_CMDS_H */
