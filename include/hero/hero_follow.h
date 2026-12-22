#ifndef GUARD_HERO_HERO_FOLLOW_H
#define GUARD_HERO_HERO_FOLLOW_H

#include "global.h"

struct FieldObj;
struct KeyRecord;
struct Room;

/* Brother follow motion: room contacts, the follower step, facing and anchors, sub-object states, pair
 * ring movement and the test-level check. */

void obj_update_contacts(struct Room *room, struct FieldObj *bro, u8 skipEntities);
u32 obj_follow_step(struct Room *obj);
void set_dir_and_offsets(struct Room *obj, u8 dir);
void follow_obj_move_step(struct Room *obj, struct KeyRecord *keys);
void anchor_frame_update(struct Room *obj);
void step_offset_244(struct Room *obj);
void obj_anim_tick_queue_tiles(struct Room *obj, u32 idx, s32 count);
void update_pair_facing(struct Room *obj, u8 stopLead, u8 stopFollower);
void obj_state_tick(struct Room *obj, struct FieldObj *sub);
void update_sub_state(struct Room *obj, struct FieldObj *sub);
void reset_sub_object(struct Room *obj, struct FieldObj *sub);
void obj_step_if_ready(struct Room *obj, u32 animFlag);
void entity_update_obj_update_stage(struct Room *obj, u32 active);
void setup_obj_rates(struct Room *obj);
void dispatch_sub_state(struct Room *obj);
u8 overlaps_entry_lists(struct Room *obj, struct FieldObj *sub);
void advance_anim_frame(struct Room *obj, struct FieldObj *sub, u32 part, u32 animate);
void pair_turn_and_sample(struct Room *pair, u32 leadB);
void queue_sub_motion(struct Room *obj);
void follow_anchor(struct Room *obj, u32 allowMove);
u8 anchor_tile_matches(struct Room *obj, u32 mode);
void set_sub_pair_mode(struct Room *obj, u8 a, u8 b, u8 c);
void swap_sub_pair(struct Room *obj, s32 mode);
void select_sub_pair(struct Room *obj);
void start_sub_pair_step(struct Room *obj, s32 mode);
void pair_ring_pair_step(struct Room *obj);
void update_sub_pair(struct Room *obj);
void update_sub_bounds(struct Room *obj);
void apply_test_level(struct Room *obj);

#endif /* GUARD_HERO_HERO_FOLLOW_H */
