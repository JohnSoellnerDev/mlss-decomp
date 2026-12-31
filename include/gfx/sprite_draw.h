#ifndef GUARD_GFX_SPRITE_DRAW_H
#define GUARD_GFX_SPRITE_DRAW_H

#include "global.h"
#include "gfx/sprite.h"
#include "struct/obj_list_head.h"

struct OamSlot;
struct Sprite;

struct OamSlot *oam_nodes_write(struct OamNode *head, struct OamSlot *dst);
void oam_nodes_sort(struct OamNode *list, struct OamNode *stop);
void oam_nodes_clear(struct OamNode *first, s32 nodeCount);
void oam_nodes_link(struct OamNode *node, u32 count);
void sprite_init_unpack_job(struct Sprite *src);
void sprite_routines_free(void);
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines);
void sprites_draw(void);

#endif /* GUARD_GFX_SPRITE_DRAW_H */
