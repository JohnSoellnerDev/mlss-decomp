#ifndef GUARD_GFX_MODEL_PARTS_H
#define GUARD_GFX_MODEL_PARTS_H

#include "global.h"

struct FrameObj;
struct ObjNode;
struct PartObj;

/* Part sprite placement, text and number drawing, the active part list in the model context, and spawning a part object by id. */

void part_set_screen_position(struct PartObj *obj, s32 x, s32 y);
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void vram_slots_draw_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font);
s32 find_frame_entry(struct FrameObj *obj, s32 index);
void refresh_sprite_state(void);
void sprite_refresh_display(void);
s32 signed_byte_e4(struct PartObj *part);
void apply_offset_row(struct PartObj *obj, u32 row);
s32 state_bits(struct PartObj *obj, s32 kind);
s32 measure_text(u32 index, const u8 *text, s32 spacing);
s32 to_bcd(s32 value);
s32 draw_decimal_digits(s32 value, void (*put_digit)(s32, s32, u32), u32 arg);
void sprite_set_camera_offset(struct PartObj *obj, s32 x, s32 y, s32 h);
u32 block_flag_byte(struct PartObj *obj);
void list_replace_active(struct ObjNode *node, struct ObjNode *replacement);
void list_insert_before_active(struct ObjNode *node, struct ObjNode *other);
void list_append_active(struct ObjNode *node);
void list_push_active(struct ObjNode *node);
void list_remove_active(struct ObjNode *node);
struct PartObj *spawn_obj_by_id(u16 id, u32 variant, u32 attr, u32 mode);

#endif /* GUARD_GFX_MODEL_PARTS_H */
