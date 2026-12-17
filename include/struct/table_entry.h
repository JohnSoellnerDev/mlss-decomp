#ifndef GUARD_STRUCT_TABLE_ENTRY_H
#define GUARD_STRUCT_TABLE_ENTRY_H

#include "global.h"

/* One sprite slot of a MenuTable (obj->entries2C[count24]); filled by sprite_alloc,
 * cleared by menu_entry_refresh. */
struct TableEntry
{
    u8 byte0;     /* struct TableBits0 */
    u8 byte1;     /* struct TableNib: lo4 = palette row, hi4 = second palette row */
    u8 byte2;     /* struct TableNib: lo4 = alternate palette row */
    u8 used3;     /* nonzero while the slot holds a sprite */
    u8 byte4;
    u8 byte5;
    u16 unk6;
    u16 unk8;
    u8 filler0A[0xC - 0xA];
    void *tiles0C; /* the 16 colours (0x20 bytes) the palette row held before the sprite took it */
    void *buf10;   /* alternate palette (0x20 bytes) when mid3 & 6 */
    void *buf14;   /* second alternate palette (0x20 bytes), may be NULL */
    u8 byte18;
    u8 byte19;
    u8 filler1A[0x1C - 0x1A];
};

/* TableEntry.byte0 */
struct TableBits0
{
    u8 lo2 : 2;  /* slot state, 0 = free */
    u8 bit2 : 1; /* 1: OBJ palette, 0: BG palette */
    u8 mid3 : 3; /* palette mode; bits 1-2 set: the slot has alternate palettes */
    u8 hi2 : 2;
};

struct TableNib
{
    u8 lo4 : 4;
    u8 hi4 : 4;
};

struct TableBits0Packed
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 mid3 : 3;
    u8 hi2 : 2;
} __attribute__((packed));

struct TableNibPacked
{
    u8 lo4 : 4;
    u8 hi4 : 4;
} __attribute__((packed));

/* Bit views of the bytes of a struct TableEntry *e */
#define ENTRY_BITS0(e) ((struct TableBits0 *)&(e)->byte0)
#define ENTRY_BITS0_R(e) ((struct TableBits0Packed *)&(e)->byte0)
#define ENTRY_NIB(e, field) ((struct TableNib *)&(e)->field)
#define ENTRY_NIB_R(e, field) ((struct TableNibPacked *)&(e)->field)

#endif // GUARD_STRUCT_TABLE_ENTRY_H
