#ifndef GUARD_GFX_MODEL_PARTS_H
#define GUARD_GFX_MODEL_PARTS_H

#include "global.h"

struct Actor;
struct ActorPart;
struct Sprite;
struct OamNode;

/* Helpers for single OBJs, texts and numbers in tiles, the boxes and palettes of battlers, and the list of the
 * sprites that are drawn (gModelCtx). */

void oam_node_set_position(struct OamNode *node, s32 x, s32 y);
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void draw_text_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font);
s32 actor_load_touch_box(struct Actor *obj, s32 index);
void menu_palette_give_back(void);
void menu_palette_borrow(void);
s32 part_height(struct ActorPart *part);
void sprite_move_tiles(struct Sprite *sprite, u32 row);
s32 part_reaction_to(struct ActorPart *part, s32 kind);
s32 measure_text(u32 index, const u8 *text, s32 spacing);
s32 to_bcd(s32 value);
s32 draw_decimal_digits(s32 value, void (*put_digit)(s32, s32, u32), u32 arg);
void oam_node_place_at(struct OamNode *node, s32 x, s32 y, s32 h);
u32 sprite_count_parts(struct Sprite *sprite);
void sprite_list_replace(struct Sprite *node, struct Sprite *replacement);
void sprite_list_insert_before(struct Sprite *node, struct Sprite *other);
void sprite_list_append(struct Sprite *node);
void sprite_list_push(struct Sprite *node);
void sprite_list_remove(struct Sprite *node);
struct Sprite *sprite_create(u16 id, u32 variant, u32 attr, u32 mode);

extern s16 gLightShapePoints[];

#endif /* GUARD_GFX_MODEL_PARTS_H */
