/* Lookups in the object definition banks: start positions, box limits and modes. */

#include "global.h"
#include "field/obj_flags.h"
#include "scene/object_defs.h"

/* A field object as load_object_def fills it from its record and init_object_from_def copies it
   from another object: the flag bytes at 0x20C-0x20F (with a 3-bit field in bits 15-17 of the
   word) and the box sizes (8.8) from a gTeeheeValleyRodsAndOrbsAnim + 0x15E1E row. */
struct DefObj
{
    u8 filler0[0x55];
    u8 unk55;
    u8 filler56[0x20C - 0x56];
    u32 active : 1; /* 0x20C */
    u32 f20C_1 : 3;
    u32 f20C_4 : 1;
    u32 f20C_5 : 1;
    u32 f20C_6 : 1;
    u32 f20C_7 : 1;
    u32 f20D_0 : 1; /* 0x20D */
    u32 f20D_1 : 1;
    u32 f20D_2 : 1;
    u32 f20D_3 : 1;
    u32 f20D_4 : 1;
    u32 f20D_5 : 1;
    u32 f20D_6 : 1;
    u32 layers : 3; /* bits 15-17 */
    u32 f20E_2 : 1;
    u32 f20E_3 : 3;
    u32 f20E_6 : 1;
    u32 f20E_7 : 1;
    u32 f20F_0 : 1; /* 0x20F */
    u32 f20F_1 : 1;
    u32 f20F_2 : 1;
    u32 f20F_3 : 5;
    u8 filler210[0x216 - 0x210];
    u32 f216_0 : 1;
    u32 f216_1 : 1;
    u32 f216_2 : 6;
    u8 filler217[0x222 - 0x217];
    u8 unk222;
    u8 unk223;
    u8 filler224[0x228 - 0x224];
    u32 unk228;
    u32 unk22C;
    u8 filler230[0x272 - 0x230];
    u16 box272[6];
};

extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

extern const u32 gRecordPtrTable[];
/* Fill an object from entry `index` of object definition `def`: its start position (each axis is a 4.8 fixed-point value: 11 bits of tile and 5 of fraction, with a sign bit), its flags and its layer count. */
struct DefObj *load_object_def(u16 def, u8 index, struct DefObj *obj)
{
    u8 *table_hdr;
    u8 *entry;
    s32 frac_x;
    s32 frac_y;
    s32 frac_z;
    s32 x;
    s32 y;
    s32 z;
    u32 enabled;
    u32 v;

    table_hdr = (u8 *)*(gRecordPtrTable + def);
    entry = table_hdr - ((table_hdr[7] << 8) | table_hdr[6]) + index * 20;
    frac_x = entry[3] & 0x1F;
    x = ((entry[0] << 4) + ((entry[3] & 0x10) ? (frac_x | ~0x1F) : frac_x)) << 8;
    frac_y = entry[4] & 0x1F;
    y = ((entry[1] << 4) + ((entry[4] & 0x10) ? (frac_y | ~0x1F) : frac_y)) << 8;
    frac_z = ((entry[4] >> 2) & 0x18) | (entry[3] >> 5);
    z = (((entry[2] & 0x7F) << 3) + ((entry[4] & 0x40) ? (frac_z | ~0x1F) : frac_z)) << 8;
    obj_set_or_add_pos((struct FieldObj *)obj, x, y, z, 1, 0);
    enabled = entry[0x10] & 1;
    obj->active = enabled;
    obj->f20F_1 = enabled;
    obj->f20C_1 = (entry[0x10] >> 1) & 7;
    obj->f20C_4 = (entry[0x10] >> 4) & 1;
    obj->f20C_5 = (entry[0x10] >> 5) & 1;
    obj->f20C_6 = (entry[0x10] >> 6) & 1;
    obj->f20C_7 = (entry[0x10] >> 7) & 1;
    obj->f20D_0 = entry[0x11] & 1;
    obj->f20D_1 = (entry[0x11] >> 1) & 1;
    obj->f20D_3 = (entry[0x11] >> 2) & 1;
    obj->f20D_4 = (entry[0x11] >> 3) & 1;
    obj->f20D_2 = (entry[0x12] >> 7) & 1;
    obj->f20D_5 = (entry[0x11] >> 4) & 1;
    obj->f20D_6 = (entry[0x11] >> 5) & 1;
    obj->f20E_2 = (entry[0x11] >> 6) & 1;
    obj->f20E_3 = (entry[0x12] >> 3) & 7;
    obj->f20E_6 = (entry[0x11] >> 7) & 1;
    obj->f20E_7 = (entry[0x12] >> 6) & 1;
    v = entry[5] & 0x7F;
    obj->unk222 = (v == 0x7F) ? 0xFF : v;
    v = entry[6] & 0x3F;
    obj->unk223 = (v == 0x3F) ? 0xFF : v;
    obj->f216_1 = (entry[2] >> 7) & 1;
    obj->unk55 = entry[7];
    obj->unk228 = (entry[0xB] << 24) | (entry[0xA] << 16) | (entry[9] << 8) | entry[8];
    obj->unk22C = (entry[0xF] << 24) | (entry[0xE] << 16) | (entry[0xD] << 8) | entry[0xC];
    if ((obj->layers = entry[0x12] & 7) == 0)
    {
        obj->layers = 1;
        obj->f20F_2 = 0;
    }
    else
    {
        obj->f20F_2 = 1;
    }
    obj->f20F_0 = 1;
    return obj;
}

/* Sets obj up from definition entry `index` (9 bytes per entry in the table): six box limits in
   bytes 2-7 (each << 8), and the layer count in byte 0x12 (0 means one layer, not overlaid).
   The flags and values that don't come from the table are copied from `source`. */
void init_object_from_def(u8 index, struct DefObj *source, struct DefObj *obj)
{
    const u8 *entry;

    entry = gTeeheeValleyRodsAndOrbsAnim + 0x15E1E + index * 9;
    obj->active = 0;
    obj->f20F_1 = 0;
    obj->box272[3] = entry[5] << 8;
    obj->box272[4] = entry[6] << 8;
    obj->box272[5] = entry[7] << 8;
    obj->box272[0] = entry[2] << 8;
    obj->box272[1] = entry[3] << 8;
    obj->box272[2] = entry[4] << 8;
    obj->f20C_1 = source->f20C_1;
    obj->f20C_4 = source->f20C_4;
    obj->f20C_5 = source->f20C_5;
    obj->f20C_6 = source->f20C_6;
    obj->f20C_7 = source->f20C_7;
    obj->f20D_0 = source->f20D_0;
    obj->f20D_1 = source->f20D_1;
    obj->f20D_3 = source->f20D_3;
    obj->f20D_4 = source->f20D_4;
    obj->f20D_2 = source->f20D_2;
    obj->f20D_5 = source->f20D_5;
    obj->f20D_6 = source->f20D_6;
    obj->f20E_2 = source->f20E_2;
    obj->f20E_3 = source->f20E_3;
    obj->f20E_6 = source->f20E_6;
    obj->f20E_7 = source->f20E_7;
    obj->unk222 = source->unk222;
    obj->unk223 = source->unk223;
    obj->f216_1 = source->f216_1;
    obj->unk55 = source->unk55;
    obj->unk228 = source->unk228;
    obj->unk22C = source->unk22C;
    if ((obj->layers = entry[0x12] & 7) == 0)
    {
        obj->layers = 1;
        obj->f20F_2 = 0;
    }
    else
    {
        obj->f20F_2 = 1;
    }
    obj->f20F_0 = source->f20F_0;
}

extern const u32 gEffectArgTable[];
extern const u32 gSceneObjDataPtrTable[];
/* Looks up the object's def key (the halfword at its record's table, indexed by the object's byte
   0x222) in the 9-byte rows of gTeeheeValleyRodsAndOrbsAnim from 0x15E1E, up to a zero row. Returns
   1 with the row number in *index when the key is found, 0 otherwise. */
u32 find_def_index(u16 bank, u8 *index, u8 *obj)
{
    u8 *header;
    u8 *base;
    u8 *entry;
    u16 key;
    u16 cur;

    header = (u8 *)*(gRecordPtrTable + bank);
    base = header - ((header[3] << 8) | header[2]);
    entry = (u8 *)(gTeeheeValleyRodsAndOrbsAnim + 0x15E1E);
    key = *(u16 *)(base + obj[0x222] * 2);
    cur = entry[1] << 8 | entry[0];
    for (*index = 0; cur != 0; (*index)++)
    {
        if (cur == key)
        {
            return 1;
        }
        entry += 9;
        cur = entry[1] << 8 | entry[0];
    }
    return 0;
}

/* Returns the mode (bits 3-5 of byte 0x12) of object definition `index` in record bank `bank`. Indices 0 and 1
   are reserved and have mode 0. The bank header holds the offset back to its table of 20-byte definitions. */
u32 object_def_mode(u16 bank, u8 index)
{
    u8 *header;
    u8 *defs;
    u8 *def;

    if (index <= 1)
    {
        return 0;
    }
    header = (u8 *)*(gRecordPtrTable + bank);
    defs = header - ((header[7] << 8) | header[6]);
    def = defs + index * 20;
    return (def[0x12] >> 3) & 7;
}

/* Looks up record bank `bank`: stores its 5-bit count (header bits 11-15, the top of byte 1) in *out
   and returns it. */
u8 bank_byte1_high(u16 bank, u8 *out)
{
    u8 *header = (u8 *)*(gRecordPtrTable + bank);

    *out = header[1] >> 3;
    return *out;
}

/* Looks up record bank `bank`: stores its 5-bit count (header bits 6-10) in *count and returns the
 * start of the bank's data, which the header's 16-bit offset (bytes 4-5) points back from. */
u8 *bank_data_5bit(u16 bank, u8 *count)
{
    u8 *header = (u8 *)*(gRecordPtrTable + bank);

    *count = ((header[1] << 2) | (header[0] >> 6)) & 0x1F;
    return header - ((header[5] << 8) | header[4]);
}

/* Looks up record bank `bank`: stores its 6-bit count (header bits 0-5) in *count and returns the
 * start of the bank's data, which the header's 16-bit offset (bytes 2-3) points back from. */
u8 *bank_data_6bit(u16 bank, u8 *count)
{
    u8 *header = (u8 *)*(gRecordPtrTable + bank);

    *count = header[0] & 0x3F;
    return header - ((header[3] << 8) | header[2]);
}

// Returns entry `index` of gEffectArgTable (a table of u32 argument words).
u32 table_083d8e28(u16 index)
{
    return *(gEffectArgTable + index);
}

/* Returns entry index of the scene object data pointer table (gSceneObjDataPtrTable). */
u32 table_085213d0(u16 index)
{
    return *(gSceneObjDataPtrTable + index);
}
