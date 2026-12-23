#ifndef GUARD_FIELD_OBJ_STATE_H
#define GUARD_FIELD_OBJ_STATE_H

#include "global.h"

struct FieldObj;

void obj_set_dir_anim(struct FieldObj *obj, s32 index, u32 loadFlags);
void obj_save_anim(struct FieldObj *obj, s32 slot);
void obj_set_depth_layer(struct FieldObj *obj, struct FieldObj *src, u32 advance);
void obj_set_state(struct FieldObj *obj, u8 state);
void obj_undo_override_0(struct FieldObj *obj);
void obj_undo_override_1(struct FieldObj *obj);
void obj_set_palette_slot(struct FieldObj *obj, u32 slot);

void obj_set_visible(struct FieldObj *obj, u32 visible);
void obj_set_active(struct FieldObj *obj, u32 on);
void obj_set_auto_priority(struct FieldObj *obj);
void obj_set_priority(struct FieldObj *obj, u32 low, u32 high);
void obj_set_table_sprite(struct FieldObj *obj, u8 tableIdx);
void obj_override_table_sprite(struct FieldObj *obj, u8 kindIndex);
void obj_set_dir(struct FieldObj *obj, u8 dir);
/* Old-style definition: callers pass the arguments as full words. */
void obj_set_anim_speed(struct FieldObj *obj, s8 speed);
void obj_reload_anim(struct FieldObj *obj);
void obj_set_move_speed(struct FieldObj *obj, s16 speed);
void obj_stop_rotation_tween(struct FieldObj *obj);
void obj_stop_stretch_y_tween(struct FieldObj *obj);
void obj_stop_stretch_x_tween(struct FieldObj *obj);
void obj_stop_scale_y_tween(struct FieldObj *obj);
/* Stops the horizontal scale tween */
void obj_stop_scale_x_tween(struct FieldObj *obj);
bool obj_rotation_tween_running(struct FieldObj *obj);
bool obj_stretch_y_tween_running(struct FieldObj *obj);
bool obj_stretch_x_tween_running(struct FieldObj *obj);
bool obj_scale_y_tween_running(struct FieldObj *obj);
/* Nonzero while the horizontal scale tween runs */
bool obj_scale_x_tween_running(struct FieldObj *obj);
/* Old-style definition: callers pass the arguments as full words. */
bool obj_tween_rotation(struct FieldObj *obj, u32 mode, u16 angle, s32 turn, u16 stepOrFrames);
bool obj_jump_running(struct FieldObj *obj);
void obj_start_jump(struct FieldObj *obj, u32 mode, u32 speedOrHeight);
void obj_set_jump_gravity(struct FieldObj *obj, s32 gravity);
bool obj_move_running(struct FieldObj *obj);
void obj_start_blink(struct FieldObj *obj, u32 blinkMode);
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b);
void obj_update_depth(struct FieldObj *obj, struct FieldObj **list, u8 index);
void obj_clear_contacts(struct FieldObj *obj);
void obj_palette_anim_resume(struct FieldObj *obj);
void obj_palette_anim_pause(struct FieldObj *obj);
void obj_palette_anim_stop(struct FieldObj *obj, u8 restorePalette);
void obj_palette_anim_start(struct FieldObj *obj, u8 useSlot);
void obj_palette_anim_set(struct FieldObj *obj, u32 anim);
u32 obj_move_angle(struct FieldObj *obj);
void obj_reset_jump(struct FieldObj *obj);
void obj_set_speeds(struct FieldObj *obj, u16 speed, u32 airSpeed, u32 jumpSpeed, u32 gravity);
void obj_place(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 forgetPrev, u32 relative);
void obj_show_sprite(struct FieldObj *obj);
void obj_destroy(struct FieldObj *obj, u32 flags);
struct FieldObj *bro_init(struct FieldObj *bro, s32 def, u32 index);
void bro_update_doing(struct FieldObj *bro, u32 move);
void bro_end_frame(struct FieldObj *bro);
void bro_place_sprite(struct FieldObj *bro, s16 camX, s16 camY, void *objs);
void bro_create_sprites(struct FieldObj *bro, const u16 *ids, const u16 *extras, void *table);
void bro_save_sprites(struct FieldObj *bro);
void bro_update_anim(struct FieldObj *bro, u8 force);
void bro_set_sprite(struct FieldObj *bro, u16 spriteId);
void bro_update_action(struct FieldObj *bro, u8 underwater);
void bro_swim_up(struct FieldObj *bro);
void bro_end_exhausted(struct FieldObj *bro);
void bro_swing_hammer(struct FieldObj *bro, u8 underwater);
void bro_charge_hand(struct FieldObj *bro);
void bro_end_hand(struct FieldObj *bro);

/* The places of the glow of Firebrand and Thunderhand: at the hand of a bro alone, of one who carries mini
 * Mario (ACTIONS_MINI) and of the one behind the other */
enum GlowPlace
{
    GLOW_IN_FRONT,
    GLOW_IN_FRONT_MINI,
    GLOW_BEHIND
};

void bro_attach_glow(struct FieldObj *bro, u32 place);
void bro_attach_barrel_debris(struct FieldObj *bro);
void bro_attach_bean_sign(struct FieldObj *bro);
void bro_attach_sign_unused(struct FieldObj *bro);
void bro_attach_hit_star(struct FieldObj *bro);

/* What bro_show_battle_hit shows */
enum BattleHit
{
    BATTLE_HIT_STAR,
    BATTLE_HIT_HURTS
};

void bro_show_battle_hit(struct FieldObj *bro, u32 what, u32 anim);
void bro_set_action_set(struct FieldObj *bro, u32 actionSet);

#endif /* GUARD_FIELD_OBJ_STATE_H */
