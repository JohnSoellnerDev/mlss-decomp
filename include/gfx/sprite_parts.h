#ifndef GUARD_GFX_SPRITE_PARTS_H
#define GUARD_GFX_SPRITE_PARTS_H

#include "global.h"
#include "struct/anim_set.h"

struct Sprite;
struct OamNode;

/* Sprite object-list setup, tile maps, sprite stepping and the OAM writers for sprite parts. */

void setup_sprite_buffers(u8 mask);
void obj_load_record(struct Sprite *obj, u32 id, s32 cell, void (*cb)(struct Sprite *, s32), s32 cbArg);
void decode_e400(u8 *out, const struct AnimSet *set);
void sprite_step_e6a0(struct Sprite *s);
struct OamNode *obj_gfx_step(struct Sprite *obj, struct OamNode *node, u8 *count);

/* A routine that adds the parts of a cell to the OAM list at `node`, those that are on screen: one for each
 * of the formats the parts come in. *cells ends up behind the parts. `tiles` has the tile of each part when
 * they were placed one by one (Sprite.tileMap), else it is NULL. `matrices` has the affine matrix for each way
 * of mirroring (-1: none yet), nextMatrix is the next free one. *drawn counts the parts drawn, for the
 * sort key. Returns the next free node. */
typedef struct OamNode *DrawPartsFn(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count,
                                    u8 *tiles, s8 *matrices, u32 nextMatrix, u8 *drawn);

#define SPRITE_CMD_HANDLER_COUNT 6 /* formats: entries of gSpriteCmdHandlers */
#define THUMB_BIT 1 /* set in the address of a Thumb routine */

DrawPartsFn draw_parts_rec6;
DrawPartsFn draw_parts_rec5;
DrawPartsFn draw_parts_rec4;
DrawPartsFn draw_parts_one_pal;
DrawPartsFn draw_parts_one_pal_rec3;
DrawPartsFn draw_parts_one_pal_rec3_plain;

#endif /* GUARD_GFX_SPRITE_PARTS_H */
