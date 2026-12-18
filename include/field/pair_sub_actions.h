#ifndef GUARD_FIELD_PAIR_SUB_ACTIONS_H
#define GUARD_FIELD_PAIR_SUB_ACTIONS_H

#include "global.h"

struct Obj;
struct Room;
struct PairSub;
struct SceneObj;
struct TileCtx;

/* Pair state checks and helpers, sub-action start and stop, the pair's animation update and the step of both members. */

void set_sub_pair_state_b2(struct Room *obj);
u32 test_sub_a_kind_1c_15(struct Room *pair);
u32 wait_sub_a_state_2a_2b(struct Room *obj);
u32 wait_sub_a_state_27_28(struct Room *pair);
u32 is_pair_mid_jump(struct Room *pair);
u32 is_either_sub_above_12(struct Room *pair);
void call_faf8_pair(struct Room *pair, u32 phase);
u32 test_flag_stage(void *obj);
void refresh_sub_pair_lists(struct Room *obj);
void set_flags_208_bit3(struct Room *obj, u32 value);
void reset_pair_slots(struct SceneObj *obj);
void advance_sub_a_state(struct Room *obj);
u32 entry_table_value(struct Room *obj, u32 idx);
void shift_and_advance_pair_subs(struct Room *obj, u32 subMask);
void advance_pair_frames(struct Room *obj, u32 unitMask);
void dma_tile_frame(struct TileCtx *ctx, struct PairSub *sub);
void mark_link_entry(struct Room *obj, struct Obj *idx);
void scan_ledge_contact(struct Room *pair, struct PairSub *sub);
void call_9a20_pair(struct Room *obj, u32 mode);
void set_sub_pair_action(struct Room *obj, u32 unused, u32 flag);
void update_obj_pair_anim(struct Room *obj);
void step_sub_pair(struct Room *pair);
void step_pair_member(struct Room *obj, struct PairSub *sub);
void update_sub_pair_d6ec(struct Room *pair);

#endif /* GUARD_FIELD_PAIR_SUB_ACTIONS_H */
