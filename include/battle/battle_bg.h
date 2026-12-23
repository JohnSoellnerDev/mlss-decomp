#ifndef GUARD_BATTLE_BATTLE_BG_H
#define GUARD_BATTLE_BATTLE_BG_H

#include "global.h"

struct BattleMap;
struct PaletteFader;

/* Old-style definition: callers pass the arguments as full words. */
struct BattleMap *battle_bg_init(struct BattleMap *map, u8 prio, const u8 *tag, u16 selector, s16 x, s16 y,
                                 struct PaletteFader *fader);
void battle_bg_step(struct BattleMap *map);
void battle_bg_draw(struct BattleMap *map);
void battle_bg_load_layouts(struct BattleMap *map);
void battle_bg_draw_layers(struct BattleMap *map);
void battle_bg_draw_metatile(struct BattleMap *map, u16 layer, s16 col, s16 row, u16 tile);
void battle_bg_load_metatiles(struct BattleMap *map);
void battle_bg_move(struct BattleMap *map, s32 x, s32 y);
void battle_bg_write_scroll(struct BattleMap *map);
void battle_bg_destroy(struct BattleMap *map, u32 flags);
void battle_bg_load_rect_anims(struct BattleMap *map);
void battle_bg_step_rect_anims(struct BattleMap *map);
void battle_bg_put_rect(struct BattleMap *const map, u16 layer, u16 *rect);
void battle_bg_step_tile_anims(struct BattleMap *map);
void battle_bg_load_tile_anims(struct BattleMap *map);
void battle_bg_start_palette_anims(struct BattleMap *map);
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset);

#endif /* GUARD_BATTLE_BATTLE_BG_H */
