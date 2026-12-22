#ifndef GUARD_FIELD_OBJ_CHILD_FORWARD_H
#define GUARD_FIELD_OBJ_CHILD_FORWARD_H

#include "global.h"

struct ChildObj;
struct FieldObj;
struct FieldObj;
struct FieldObj;
struct WaterShot;

/* Base object helpers (OAM, links, positions) and the forwarding of object updates to an attached child. */

void write_oam_entry(struct WaterShot *obj, u16 camX, u16 camY);
void obj_release_oam(struct WaterShot *obj);
void save_prev_position(struct WaterShot *obj);
struct WaterShot *set_low3_bits(struct WaterShot *obj, u32 lo3);
s32 obj_link_index(struct FieldObj *obj);
void update_linked_pos(struct FieldObj *obj, struct FieldObj **entries, u32 a, u32 b);
u8 update_if_active(struct FieldObj *obj);
void update_facing_bits(struct FieldObj *obj);
void obj_shift_state_slots(struct FieldObj *obj);
void obj_start_state(struct FieldObj *obj);
void obj_start_state_4(struct FieldObj *obj);
void obj_set_state_flags(struct FieldObj *obj, u8 table_id);
void obj_set_state_flags_alt(struct FieldObj *obj, u8 value);
void child_forward_obj_step_motion(struct FieldObj *obj, struct FieldObj **entries);
struct FieldObj *obj_init_with_child(struct FieldObj *obj, u32 defId, u32 childArg);
void obj_reset_movement(struct FieldObj *obj);
void obj_update_mode(struct FieldObj *obj);
void obj_refresh_child_sprite(struct FieldObj *obj);
void obj_set_mode_4(struct FieldObj *obj);
void obj_update_flags_from_child(struct FieldObj *obj);
struct FieldObj *obj_attach_child(struct FieldObj *obj, u32 def, u32 index, u32 defIndex,
                                  struct FieldObj *linked);
void forward_child_70(struct FieldObj *obj, struct FieldObj **entries, u32 cellStep);
u32 forward_child_68(struct FieldObj *obj);
void forward_child_60(struct FieldObj *obj, struct FieldObj **entries, s32 count, u32 flag);
void forward_child_58(struct FieldObj *obj);
struct OamNode *forward_child_50(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **entries);
void forward_child_88(struct FieldObj *obj);
void forward_child_48(struct FieldObj *obj);
void forward_child_40(struct FieldObj *obj, u32 camX, u32 camY, struct FieldObj **entries);
void forward_child_flag_20(struct FieldObj *obj);
void forward_child_28(struct FieldObj *obj);
void forward_child_30(struct FieldObj *obj, u32 force);
void forward_child_18(struct FieldObj *obj);
void forward_child_10(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table);
void obj_update_child(struct FieldObj *obj);
void obj_teardown(struct FieldObj *obj, u32 flags);

#endif /* GUARD_FIELD_OBJ_CHILD_FORWARD_H */
