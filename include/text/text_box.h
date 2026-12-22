#ifndef GUARD_TEXT_TEXT_BOX_H
#define GUARD_TEXT_TEXT_BOX_H

#include "global.h"

struct BoxEnt;
struct ObjWithState;
struct TextSlot;
struct TextHolder;

/* Text object and text box setup, drawing, and the animated box sprites. */

struct TextHolder *init_text_obj(struct TextHolder *holder, u32 regionBase, u32 regionSize, u32 recordCount);
void release_obj_parts(struct TextHolder *holder, u32 keep);
void flags_vars_setup_bg_layer(struct TextHolder *holder, u8 layer, u8 palette, u16 *tileMap, u8 a4, u16 a5,
                               u32 a6, u32 a7, u32 a8);
/* Old-style definition: callers pass the arguments as full words. */
void draw_text_prim(struct TextHolder *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height,
                    s32 a6, s32 flags, s32 sound, u8 **langTable);
void draw_text_box(struct TextHolder *holder, u8 index, s16 x, s16 y, u8 width, u8 height, u16 a6, u16 flags,
                   u8 sound, u8 *text);
u16 text_layer_step(struct TextHolder *holder);
void clear_active_slot_rects(struct ObjWithState *obj);
void clear_slot_rect(struct ObjWithState *obj, u16 slot);
void copy_map_rects(struct ObjWithState *obj, u8 mask);
void set_box_and_flags(struct ObjWithState *obj, u8 mode, s16 x, s16 y, s16 speed);
void update_box_and_scroll(struct ObjWithState *obj);
void emit_box_oam(struct ObjWithState *obj, struct BoxEnt *box);
void emit_oam_entry(struct ObjWithState *obj, struct TextSlot *ent, u16 index);

#endif /* GUARD_TEXT_TEXT_BOX_H */
