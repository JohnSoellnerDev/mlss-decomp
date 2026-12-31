#ifndef GUARD_BATTLE_BATTLE_SETUP_H
#define GUARD_BATTLE_BATTLE_SETUP_H

#include "global.h"

struct Actor;
struct TaskNode;

void battle_setup_start(struct TaskNode *task);

void load_all_slot_effects(void);

void world_slot_cmd_nop(void);
void load_attack_sprites(struct Actor *obj);
void load_actor_sprites(struct Actor *obj);
void load_attack_nop(void);
void load_flee_sprites(void);
void load_item_sprites(u32 index);
void load_slot_effects(s32 slot);

void battle_setup_load_effects(struct TaskNode *task);
void battle_setup_swap_sprite(struct TaskNode *task);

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

#endif /* GUARD_BATTLE_BATTLE_SETUP_H */
