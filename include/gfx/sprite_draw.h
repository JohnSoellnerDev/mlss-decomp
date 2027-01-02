#ifndef GUARD_GFX_SPRITE_DRAW_H
#define GUARD_GFX_SPRITE_DRAW_H

#include "global.h"
#include "gfx/sprite.h"
#include "struct/obj_list_head.h"

struct OamSlot;
struct Sprite;

OamSlot *oam_nodes_write(OamNode *head, OamSlot *dst);
void oam_nodes_sort(OamNode *list, OamNode *stop);
void oam_nodes_clear(OamNode *first, s32 nodeCount);
void oam_nodes_link(OamNode *node, u32 count);
void sprite_init_unpack_job(Sprite *src);
void sprite_routines_free(void);
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines);
void sprites_draw(void);

/* The routines that run in RAM (gfx/oam_nodes.s) */
extern u8 oam_nodes_sort_arm[];
extern u8 oam_nodes_sort_arm_end[];
extern u8 oam_nodes_write_arm[];
extern u8 oam_nodes_write_arm_end[];
extern u8 oam_nodes_clear_arm[];
extern u8 oam_nodes_clear_arm_end[];

#endif /* GUARD_GFX_SPRITE_DRAW_H */
