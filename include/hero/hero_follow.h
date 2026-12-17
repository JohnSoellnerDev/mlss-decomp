#ifndef GUARD_HERO_HERO_FOLLOW_H
#define GUARD_HERO_HERO_FOLLOW_H

#include "global.h"

struct CtObj;
struct CtPair;
struct FollowObj;
struct PairObj;
struct SceneObj;
struct SubPart;

/* Brother follow motion: room contacts, the follower step, facing and anchors, sub-object states, pair ring movement and the test-level check. */

void obj_update_contacts(struct CtPair *room, struct CtObj *bro, u8 skipEntities);
u32 obj_follow_step(struct FollowObj *obj);
void set_dir_and_offsets(struct FollowObj *obj, u8 dir);
void follow_obj_move_step(struct FollowObj *obj, u16 *keys);
void anchor_frame_update(struct FollowObj *obj);
void step_offset_244(struct FollowObj *obj);
void obj_anim_tick_queue_tiles(struct FollowObj *obj, u32 idx, s32 count);
void update_pair_facing(struct FollowObj *obj, u8 stopLead, u8 stopFollower);
void obj_state_tick(struct FollowObj *obj, struct FollowObj *sub);
void update_sub_state(struct FollowObj *obj, struct FollowObj *sub);
void reset_sub_object(struct FollowObj *obj, struct FollowObj *sub);
void obj_step_if_ready(struct FollowObj *obj, u32 animFlag);
void entity_update_obj_update_stage(struct SceneObj *obj, u32 active);
void setup_obj_rates(struct SceneObj *obj);
void dispatch_sub_state(struct SceneObj *obj);
u8 overlaps_entry_lists(struct SceneObj *obj, struct SubPart *sub);
void advance_anim_frame(struct SceneObj *obj, struct SubPart *sub, u32 part, u32 animate);
void pair_turn_and_sample(struct SceneObj *pair, u32 leadB);
void queue_sub_motion(struct SceneObj *obj);
void follow_anchor(struct SceneObj *obj, u32 allowMove);
u8 anchor_tile_matches(struct SceneObj *obj, u32 mode);
void set_sub_pair_mode(struct SceneObj *obj, u8 a, u8 b, u8 c);
void swap_sub_pair(struct SceneObj *obj, s32 mode);
void select_sub_pair(struct SceneObj *obj);
void start_sub_pair_step(struct SceneObj *obj, s32 mode);
void pair_ring_pair_step(struct PairObj *obj);
void update_sub_pair(struct PairObj *obj);
void update_sub_bounds(struct PairObj *obj);
void apply_test_level(struct SceneObj *obj);

#endif /* GUARD_HERO_HERO_FOLLOW_H */
