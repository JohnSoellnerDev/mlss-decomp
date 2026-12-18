#ifndef GUARD_SCENE_SCENE_MODES_H
#define GUARD_SCENE_SCENE_MODES_H

#include "global.h"
#include "stack_arg.h"

struct AnimActor;
struct AnimObj;
struct AnimSrc;
struct PartObj;
struct SceneObj;

/* Scene display modes, circle wipe, teardown, screen starts for party, flag, sign and battle, and the camera and scroll code. */

void apply_display_state(struct SceneObj *obj);
/* Old-style definition: callers pass the arguments as full words. */
void set_object_mode(struct SceneObj *obj, u32 mode, u32 drawArgA, s32 drawArgB, s32 blockMaskLo, s32 blockMaskHi);
/* Old-style definition: callers pass the arguments as full words. */
void object_setup_wipe(struct SceneObj *obj, u32 mode, u32 duration, s32 x, s32 y);
u32 object_mode_check(struct SceneObj *obj);
void object_teardown(struct SceneObj *obj);
void object_start_kind(struct SceneObj *obj);
void object_start_flag(struct SceneObj *obj);
void object_start_sign(struct SceneObj *obj);
void obj_start_scene_mode2(struct SceneObj *obj);
void obj_reset_sprites_and_state(struct SceneObj *obj, u32 mode, struct PartObj *lead, struct PartObj *other, ByteArg flag);
void obj_set_draw_attrs(struct SceneObj *obj, s32 id, s32 index, s32 bit5, u32 field2, u32 byte2AE, u32 byte2AF, u32 bit7, u32 bit1, u32 bit0, u32 bit5Of2A9);
void obj_start_battle(struct SceneObj *obj);
void draw_entity_sprite(struct SceneObj *obj);
void obj_reinit(struct SceneObj *obj, u16 id, s32 flag, u8 dir, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v, ByteArg f);
void scene_transition_step(struct SceneObj *obj);
void update_entity_render(struct SceneObj *obj);
void camera_track_entity(struct SceneObj *obj, s32 idx, u32 snap);
void camera_update(struct SceneObj *obj, s32 focus_idx);
void apply_anim_state(struct AnimActor *actor, struct AnimObj *obj, struct AnimSrc *src);
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed);
void sprites_obj_step_move(struct SceneObj *obj);
void apply_key_filter(struct SceneObj *obj, u16 keepMask);
void free_slot_and_call_1588(s32 unused, u32 bank, u32 index, s32 slot);
void clear_obj_state_2f8(struct SceneObj *obj);
u16 obj_has_pending_bits(struct SceneObj *obj);
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY);
void clear_flags_f8_41(struct SceneObj *obj);
void set_flag_f8_40(struct SceneObj *obj);
void scene_end_begin(struct SceneObj *scene);
void set_scene_flag_20(struct SceneObj *obj);
void set_scene_loaded(struct SceneObj *obj);
void start_battle_block(struct SceneObj *obj);

#endif /* GUARD_SCENE_SCENE_MODES_H */
