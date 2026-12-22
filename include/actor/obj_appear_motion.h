#ifndef GUARD_ACTOR_OBJ_APPEAR_MOTION_H
#define GUARD_ACTOR_OBJ_APPEAR_MOTION_H

#include "global.h"

struct ShadowSprite;
struct Actor;
struct ObjListNode;
struct Sprite;
struct ScreenFade;
struct ObjList;

/* The spin of Ludwig and Roy in their shells, and after it a part of a small library that nothing in the game
 * uses: moves of an actor, a list of objects, a sprite with a shadow, fades and interpolation. */

u32 koopaling_spin(struct Actor *obj);
void koopaling_spin_there_and_back(struct Actor *obj);
void koopaling_spin_round_heroes(struct Actor *obj);
void koopaling_spin_round_field(struct Actor *obj);
s32 unused_motion_step(struct Actor *obj);
void unused_motion_start(struct Actor *m);
u32 unused_fall_step(struct Actor *obj);
void unused_other_hero_go_home(struct Actor *obj);
void shadow_sprite_create_sprite(struct ShadowSprite *self, u32 bank, u32 index, u32 with_size, u32 anim,
                                 u32 prio);
void shadow_sprite_update_frame(struct ShadowSprite *self);
void shadow_sprite_place(struct ShadowSprite *self, s32 off_x, s32 off_y);
void node_list_update_all(struct ObjList *head);
u32 node_list_count(struct ObjList *list);
struct ObjListNode *node_list_tail(struct ObjList *list);
struct ObjListNode *node_list_head(struct ObjList *list);
u32 node_list_contains(struct ObjList *list, struct ObjListNode *node);
void node_list_clear(struct ObjList *list);
void node_list_remove(struct ObjList *list, struct ObjListNode *node);
void node_list_append(struct ObjList *list, struct ObjListNode *node);
void node_list_destroy(struct ObjList *obj, u32 flags);
void node_list_init(struct ObjList *list);
u32 shadow_sprite_is_idle(struct ShadowSprite *self);
void shadow_sprite_update_shadow(struct ShadowSprite *self);
u32 shadow_sprite_update(struct ShadowSprite *self);
u32 shadow_sprite_update_method(struct ShadowSprite *self);
u8 shadow_sprite_mode(struct ShadowSprite *self);
void shadow_sprite_set_callback(struct ShadowSprite *self, void (*callback)(struct Sprite *, s32),
                                s32 callbackArg);
void shadow_sprite_set_mode(struct ShadowSprite *self, u8 value);
u32 shadow_sprite_screen_y(struct ShadowSprite *self);
u32 shadow_sprite_z(struct ShadowSprite *self);
u32 shadow_sprite_y(struct ShadowSprite *self);
u32 shadow_sprite_x(struct ShadowSprite *self);
void shadow_sprite_get_pos(struct ShadowSprite *self, u32 *out);
void shadow_sprite_set_pos(struct ShadowSprite *self, u32 x, u32 y, u32 z);
u16 shadow_sprite_frame_pos(struct ShadowSprite *self);
u32 shadow_sprite_frame(struct ShadowSprite *self);
void shadow_sprite_set_frame_pos(struct ShadowSprite *self, u16 value);
void shadow_sprite_set_frame(struct ShadowSprite *self, u32 value);
void shadow_sprite_set_frames(struct ShadowSprite *self, const u8 *frames);
void shadow_sprite_set_record_bases(struct ShadowSprite *self, const u8 *recordBases);
void shadow_sprite_release_shadow(struct ShadowSprite *self);
void shadow_sprite_release_sprite(struct ShadowSprite *self);
void shadow_sprite_create_shadow(struct ShadowSprite *self, u32 bank, u32 index, u32 withSize, u32 recordId,
                                 u32 flags);
void shadow_sprite_clear(struct ShadowSprite *self);
void shadow_sprite_destroy(struct ShadowSprite *self, u32 flags);
struct ShadowSprite *shadow_sprite_init_with_sprite(struct ShadowSprite *self, u32 bank, u32 index,
                                                    u32 with_size, u32 anim, u32 prio);
struct ShadowSprite *shadow_sprite_init(struct ShadowSprite *self);
s8 screen_fade_step(struct ScreenFade *obj);
s8 screen_fade_is_done(struct ScreenFade *obj);
void screen_fade_start(struct ScreenFade *obj, u16 mode, u16 frames);
void screen_fade_reset(struct ScreenFade *obj);
void screen_fade_destroy(struct ScreenFade *obj, u32 flags);
struct ScreenFade *screen_fade_init_started(struct ScreenFade *obj, u16 mode, u16 frames);
struct ScreenFade *screen_fade_init(struct ScreenFade *obj);
s32 lerp_steps(s32 from, s32 to, s32 steps, s32 step);
s32 smoothstep_steps(s32 from, s32 to, s32 steps, s32 step);

#endif /* GUARD_ACTOR_OBJ_APPEAR_MOTION_H */
