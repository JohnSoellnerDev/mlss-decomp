#ifndef GUARD_BATTLE_BATTLE_SETUP_H
#define GUARD_BATTLE_BATTLE_SETUP_H

#include "global.h"

struct Actor;
struct TaskNode;

/* Where Mario and Luigi stand in battle, in pixels */
#define BRO_PLACE_X(isMario) ((isMario) ? 54 : 40)
#define BRO_PLACE_Y(isMario) ((isMario) ? 92 : 124)

/* and where the one stands who fights alone */
#define LONE_BRO_PLACE 47, 115, 0

void battle_setup_start(struct TaskNode *task);

void battle_setup_load_map(struct TaskNode *task);
void battle_setup_pick_battle(struct TaskNode *task);
void battle_setup_place_parts(struct TaskNode *task);
void battle_setup_init_parts(struct TaskNode *task);
void battle_setup_make_shadows(struct TaskNode *task);
void battle_setup_load_sprites(struct TaskNode *task);
void battle_setup_start_script(struct TaskNode *task);
void battle_opening_start(struct TaskNode *task);

void load_all_slot_effects(void);
void actor_move_above_enemies(struct Actor *obj);
void opening_hit_enemies(struct Actor *obj);
void opening_stun_start(struct TaskNode *task);
void opening_hurt_start(struct TaskNode *task);
void opening_hurt_hop_home(struct TaskNode *task);
void opening_hurt_arrive(struct TaskNode *task);
void opening_trip_start(struct TaskNode *task);
void opening_hurt_wait_ko(struct TaskNode *task);
void opening_hurt_fade_in(struct TaskNode *task);
void opening_stun_fade_in(struct TaskNode *task);
void opening_jump_start(struct TaskNode *task);

void load_template_sprites(s32 index);
void world_slot_cmd_nop(void);
void load_attack_sprites(struct Actor *obj);
void load_actor_sprites(struct Actor *obj);
void load_attack_nop(void);
void load_flee_sprites(void);
void load_item_sprites(u32 index);
void load_slot_effects(s32 slot);
void battle_opening_end(struct TaskNode *task);

void battle_setup_load_effects(struct TaskNode *task);
void battle_setup_wait_script(struct TaskNode *task);
void battle_setup_swap_sprite(struct TaskNode *task);
void battle_setup_make_sprites(struct TaskNode *task);
void battle_setup_wait_part(struct TaskNode *task);

void opening_trip_fade_in(struct TaskNode *task);
void opening_stun_wait(struct TaskNode *task);
void opening_jump_fade_in(struct TaskNode *task);
void opening_trip_wait(struct TaskNode *task);
void opening_jump_rise(struct TaskNode *task);
void opening_jump_fall(struct TaskNode *task);
void opening_jump_land(struct TaskNode *task);
void opening_jump_wait_numbers(struct TaskNode *task);
void battle_create_sprites(void);
void battle_update_vram(u8 startLine);

void load_listed_tile_maps(u16 *list);
void queue_tile_upload(u32 mode, void *packed, void *dst, s32 size, void *unpackBuf, u32 srcOffset);
void load_effect_sprites(u16 code);
void load_effect_tile_maps(u16 code);
void release_added_tiles(void);
s32 always_true(void);
bool release_sprite_tiles(u32 code);
bool mark_loaded_tiles(void);
void load_sprite_tile_map(u32 code);
void load_sprite_tiles(u32 key);
u32 is_unpacking(void);

#endif /* GUARD_BATTLE_BATTLE_SETUP_H */
