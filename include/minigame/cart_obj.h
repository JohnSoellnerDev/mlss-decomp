#ifndef GUARD_MINIGAME_CART_OBJ_H
#define GUARD_MINIGAME_CART_OBJ_H

#include "global.h"

struct CartObj;
struct CartSpawn;
struct Sprite;
struct Vec2;

struct CartObj *cart_obj_init(struct CartObj *obj, const struct CartSpawn *spawn);
void cart_obj_create_sprite(struct CartObj *obj, u32 unused);
struct Sprite *cart_obj_get_sprite(struct CartObj *obj);
void cart_obj_hide_sprite(struct CartObj *obj);
void cart_obj_show_sprite(struct CartObj *obj);

void cart_obj_nop(void);
void cart_obj_init_class(struct CartObj *obj);
void cart_obj_set_anim(struct CartObj *obj, s16 kind);
void cart_obj_place_sprite(struct CartObj *obj, struct Vec2 *cam);

void cart_obj_update_speed(struct CartObj *obj);
void cart_obj_move_by_speed(struct CartObj *obj, s32 extraY);
void cart_obj_free_sprite(struct CartObj *obj);
void cart_obj_destroy(struct CartObj *obj, u32 flags);

void cart_obj_clear_flag_2(struct CartObj *obj);
void cart_obj_set_flag_2(struct CartObj *obj);
u8 cart_obj_test_flag_2(struct CartObj *obj);
void cart_obj_clear_near(struct CartObj *obj);
void cart_obj_set_near(struct CartObj *obj);
u32 cart_obj_is_near(struct CartObj *obj);

#endif /* GUARD_MINIGAME_CART_OBJ_H */
