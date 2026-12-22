#ifndef GUARD_GFX_SPRITE_PARTS_H
#define GUARD_GFX_SPRITE_PARTS_H

#include "global.h"

struct Sprite;
struct OamNode;

/* Sprite object-list setup, E400 record decoding, sprite stepping and the OAM writers for sprite parts. */

void setup_sprite_buffers(u8 mask);
void obj_load_record(struct Sprite *obj, u32 id, s32 cell, void (*cb)(void *, s32), s32 cbArg);
void decode_e400(u8 *out, u8 *src);
void sprite_step_e6a0(void *spr);
struct OamNode *obj_gfx_step(struct Sprite *obj, struct OamNode *node, u8 *count);
u32 draw_parts_rec6(struct OamNode *node, struct Sprite *obj, u32 **stream, s32 count, u8 *tilePtr,
                    s8 *slotTable, u32 slotNext, u8 *ctr);
u32 draw_parts_rec5(struct OamNode *node, struct Sprite *obj, u32 **stream, s32 count, u8 *tilePtr,
                    s8 *slotTable, u32 slotNext, u8 *keyCounter);
u32 draw_parts_rec4(struct OamNode *node, struct Sprite *obj, u32 **stream, s32 count, u8 *tilePtr,
                    s8 *slotTable, u32 slotNext, u8 *ctr);
u32 draw_parts_one_pal(struct OamNode *node, struct Sprite *obj, u32 **stream, s32 count, u8 *tilePtr,
                       s8 *slotTable, u32 slotNext, u8 *ctr);
u32 draw_parts_one_pal_rec3(struct OamNode *node, struct Sprite *obj, u32 **streamIn, s32 count, u8 *tilePtr,
                            s8 *slotTable, u32 slotNext, u8 *ctr);
u32 draw_parts_one_pal_rec3_plain(struct OamNode *nodeIn, struct Sprite *obj, u32 **streamIn, s32 countIn,
                                  u8 *tilePtr, s8 *slotTable, u32 slotNext, u8 *ctr);

#endif /* GUARD_GFX_SPRITE_PARTS_H */
