#ifndef GUARD_GFX_SPRITE_PARTS_H
#define GUARD_GFX_SPRITE_PARTS_H

#include "global.h"
#include "struct/anim_set.h"

struct Sprite;
struct OamNode;

/* Animations of sprites, and the routines that turn a sprite's picture into OBJs. */

void sprite_routines_init(u8 mask);
void sprite_set_anim(struct Sprite *sprite, u32 id, s32 frame, void (*cb)(struct Sprite *, s32), s32 cbArg);
void sprite_make_tile_map(u8 *out, const struct AnimSet *set);
void sprite_step_anim(struct Sprite *sprite);
struct OamNode *sprite_draw(struct Sprite *sprite, struct OamNode *node, u8 *count);

/* A routine that adds the parts of a cell to the OAM list at `node`, those that are on screen: one for each
 * of the formats the parts come in. *cells ends up behind the parts. `tiles` has the tile of each part when
 * they were placed one by one (Sprite.tileMap), else it is NULL. `matrices` has the affine matrix for each way
 * of mirroring (-1: none yet), nextMatrix is the next free one. *drawn counts the parts drawn, for the
 * sort key. Returns the next free node. */
typedef struct OamNode *DrawPartsFn(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count,
                                    u8 *tiles, s8 *matrices, u32 nextMatrix, u8 *drawn);

#define SPRITE_CMD_HANDLER_COUNT 6 /* formats: entries of gDrawPartsRoutines */
#define THUMB_BIT 1 /* set in the address of a Thumb routine */

DrawPartsFn draw_parts_format0;
DrawPartsFn draw_parts_format1;
DrawPartsFn draw_parts_format2;
DrawPartsFn draw_parts_format3;
DrawPartsFn draw_parts_format4;
DrawPartsFn draw_parts_format5;

/* The object-list routines copied into a heap block: gSortOamNodes is the block itself and its
 * first routine (sorts the OAM nodes between the first and the last), gWriteOamNodes writes
 * the objects to OAM and returns the next OAM entry, gClearOamNodes a third routine. */
extern void (*gSortOamNodes)(struct OamNode *first, struct OamNode *last);
extern u16 *(*gWriteOamNodes)(struct OamNode *list, u16 *oam);
extern void (*gClearOamNodes)(struct OamNode *nodes, u32 count);
/* The routines that draw the parts of a cell (DrawPartsFn), by the format of the parts */
extern struct OamNode *(*gDrawPartsRoutines[])(struct OamNode *node, struct Sprite *obj, u8 **cells,
                                               s32 count, u8 *tiles, s8 *matrices, u32 nextMatrix, u8 *drawn);
/* Bit i set: sprite-command handler i (gDrawPartsRoutines[i]) has been loaded into its own heap block. */
extern u8 gDrawPartsInRam;
extern u8 oam_nodes_clear_routine[];
extern u8 gRamRoutinesRomEnd[];

#endif /* GUARD_GFX_SPRITE_PARTS_H */
