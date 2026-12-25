#ifndef GUARD_MENU_MENU_MAP_H
#define GUARD_MENU_MENU_MAP_H

#include "global.h"

struct MenuMap;

struct MenuMap *menu_map_init(struct MenuMap *map, u8 prio, const u8 *tag, u16 selector, u16 x, u16 y,
                              void *menu);
void menu_map_step(struct MenuMap *map);
void menu_map_load_palettes(struct MenuMap *map);
void menu_map_load_layouts(struct MenuMap *map);
void menu_map_draw_layers(struct MenuMap *map);
void menu_map_draw_metatile(struct MenuMap *map, u16 layer, s16 col, s16 row, u16 tile);

void menu_map_step_tile_anims(struct MenuMap *map);
void menu_map_clear_tile_anims(struct MenuMap *map);
void menu_map_load_tile_anims(struct MenuMap *map);
void menu_map_start_tile_anim(struct MenuMap *map, u16 entryId);
void menu_map_upload_tiles(struct MenuMap *map, u16 tileSlot, u8 tileCount, u16 tileset);

void menu_map_load_area(struct MenuMap *map, u16 areaIdx);
void menu_map_load_metatiles(struct MenuMap *map, u32 unused);
void menu_map_draw(struct MenuMap *map);
void menu_map_change(struct MenuMap *map, u16 selector);
void menu_map_destroy(struct MenuMap *map, u32 flags);

#endif /* GUARD_MENU_MENU_MAP_H */
