#ifndef GUARD_FIELD_MAP_PICTURE_H
#define GUARD_FIELD_MAP_PICTURE_H

#include "global.h"

struct MapPicture;

struct MapPicture *map_picture_init(struct MapPicture *picture, u8 prio, const u8 *tag, u16 areaIndex,
                                    u16 palette);
void map_picture_step(struct MapPicture *picture);
void map_picture_draw_layers(struct MapPicture *picture);
void map_picture_draw_metatile(struct MapPicture *picture, u16 layer, s16 col, s16 row, u16 tile);
void map_picture_load_layouts(struct MapPicture *picture);
void map_picture_load_metatiles(struct MapPicture *picture, u32 unused);
void map_picture_load_palettes(struct MapPicture *picture);
void map_picture_draw(struct MapPicture *picture);
void map_picture_destroy(struct MapPicture *picture, u32 flags);

#endif /* GUARD_FIELD_MAP_PICTURE_H */
