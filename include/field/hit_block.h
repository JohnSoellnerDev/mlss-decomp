#ifndef GUARD_FIELD_HIT_BLOCK_H
#define GUARD_FIELD_HIT_BLOCK_H

#include "global.h"

struct FieldObj;

/* An entry of the room's block table: a block, or a place where a bean is buried. All in bytes, as it need not
 * be aligned. */
struct BlockDef
{
    /* 00 */ u8 kind; /* enum BlockKind */
    /* 01 */ u8 cellX;
    /* 02 */ u8 cellY;
    /* 03 */ u8 cellZ; /* bits 0-6: in half cells, 7: the lowest bit of the offset along x */
    /* 04 */ u8
        offsets[2]; /* in pixels from the cell: the other bits for x, y and z, 5 with a sign for each */
    /* 06 */ u8 drops[2]; /* the argument of drop_roll */
};

/* BlockDef.kind; 0: a block with the usual look that gives both the same */
enum BlockKind
{
    BLOCK_HIDDEN = 0x10, /* with one of the others: out of sight until it is hit */
    BLOCK_PER_BRO = 0x20, /* gives Mario one thing and Luigi another (drop_roll) */
    BLOCK_SECOND_LOOK = 0x40,
    BEAN_SPOT = 0xA0,
    BEAN_SPOT_HIDDEN = 0xC0
};

struct FieldObj *block_init(struct FieldObj *block, u32 def, u32 index);
struct FieldObj *block_init_from_map(struct FieldObj *block, struct BlockDef *def, u16 blockId, u32 unused,
                                     u32 index);
void block_create_sprites(struct FieldObj *block, const u16 *spriteIds, const u16 *animIds, void *codes);
void block_save_sprite(struct FieldObj *block);
bool block_roll_drop(struct FieldObj *block, u32 broIndex);
void block_refill(struct FieldObj *block);
void block_use_up(struct FieldObj *block);
void block_step_anim(struct FieldObj *block, u32 frame);
void block_start_bump(struct FieldObj *block);
void block_show_sprite(struct FieldObj *block);

#endif /* GUARD_FIELD_HIT_BLOCK_H */
