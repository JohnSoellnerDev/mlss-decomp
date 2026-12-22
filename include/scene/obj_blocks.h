#ifndef GUARD_SCENE_OBJ_BLOCKS_H
#define GUARD_SCENE_OBJ_BLOCKS_H

#include "global.h"

struct Sprite;

/* Object list slots and data blocks: allocation, lookup, release and the per-frame object update. */

void sprite_update_cd0(struct Sprite *obj);
void unlink_d54(struct Sprite *obj);
struct Sprite *create_obj_de4(u32 bank, u32 index, u32 withSize, s32 tiles, s32 frames, s32 size, s32 index2);
void setup_obj_10bc(struct Sprite *obj, u32 bank, u32 index, u32 withSize, s32 tiles, s32 unused, s32 size,
                    s32 index2);
void release_obj_131c(struct Sprite *obj);
void *lookup_or_alloc_13b4(u32 bank, u32 index, s32 tiles, u8 reuse);
void *lookup_or_alloc_14b8(u32 bank, u32 index, s32 size, u8 reuse);
u32 find_or_alloc_obj_slots(u32 bank, u32 index, u32 shared, u32 noCopy, u32 flag, void *outMask, s32 slot);
u16 free_matching_slots_1930(u32 slotIndex);
struct Sprite *find_obj_1a2c(struct Sprite *obj, u32 mode);
void obj_setup_blocks(struct Sprite *obj, u32 dataSrc, u8 *table, u16 *partList, s32 tileBytes, s32 linkBytes,
                      s32 inPlace, s32 noRange);
void obj_release_blocks(struct Sprite *obj);
void *alloc_list_entry(s32 kind, u32 payloadSize, u8 sub, u16 id);
void release_block(void *node);
void *find_list_entry(u32 kind, u8 sub, u16 id);
u16 obj_lists_fill_free(u32 kind, u32 id);
u32 rom_table_ptr(u32 bank, u32 index);
void obj_queue_update(struct Sprite *obj);
void obj_release_slots(struct Sprite *obj);
void update_obj_list(void);

#endif /* GUARD_SCENE_OBJ_BLOCKS_H */
