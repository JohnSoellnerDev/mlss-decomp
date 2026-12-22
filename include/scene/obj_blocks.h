#ifndef GUARD_SCENE_OBJ_BLOCKS_H
#define GUARD_SCENE_OBJ_BLOCKS_H

#include "global.h"
#include "struct/anim_set.h"

struct Sprite;
struct UnpackJob;

/* What sprite_find_sharer compares */
enum SpriteShare
{
    SHARES_TILES, /* tilesId */
    SHARES_TILE_MAP, /* animSetId */
    SHARES_PALETTE, /* shown with the same shared palette */
    SHARES_VRAM, /* vramOffset */
    SHARES_FIXED_VRAM /* the same tiles, all of them in VRAM */
};

/* obj_palettes_load */
enum PaletteLoad
{
    PALETTES_LOADED,
    PALETTES_NO_ROOM,
    PALETTES_FOUND /* they were there already */
};

/* Sprites: making and freeing them, the heap for their tiles and tile maps, and the OBJ palettes they
 * share. */

void sprite_turn_on(struct Sprite *obj);
void sprite_delist(struct Sprite *obj);
struct Sprite *sprite_new(u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 vramTiles, s32 mapSize,
                          s32 paletteId);
void sprite_change(struct Sprite *obj, u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 unused,
                   s32 mapSize, s32 paletteId);
void sprite_delete(struct Sprite *obj);
struct UnpackJob *sprite_load_tiles(u32 bank, u32 index, s32 tiles, u8 reuse);
void *sprite_load_tile_map(u32 bank, u32 index, s32 mapSize, u8 reuse);
u32 obj_palettes_load(u32 bank, u32 index, u32 own, u32 noCopy, u32 freed, u16 *outMask, s32 slot);
u16 obj_palettes_free_at(u32 slotIndex);
struct Sprite *sprite_find_sharer(struct Sprite *obj, u32 mode);
void sprite_alloc_blocks(struct Sprite *obj, const u8 *tileSrc, const struct AnimSet *set, u16 *palettes,
                         s32 tileBytes, s32 mapSize, s32 unpacked, s32 keepsVram);
void sprite_free_blocks(struct Sprite *obj);
void *sprite_block_alloc(s32 kind, u32 payloadSize, u8 sub, u16 id);
void sprite_block_free(void *node);
void *sprite_block_find(u32 kind, u8 sub, u16 id);
u16 obj_palettes_free(u32 bank, u32 id);
struct SpriteEntry *sprite_entry(u32 bank, u32 index);
void sprite_enlist(struct Sprite *obj);
void sprite_turn_off(struct Sprite *obj);
void sprites_step_anims(void);

#endif /* GUARD_SCENE_OBJ_BLOCKS_H */
