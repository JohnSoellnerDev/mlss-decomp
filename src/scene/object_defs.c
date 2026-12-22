/* Lookups in the object definition banks: start positions, box limits and modes. */

#include "global.h"
#include "field/obj_flags.h"
#include "scene/object_defs.h"
#include "globals.h"
#include "struct/field_obj.h"

extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

/* Fill an object from entry `index` of object definition `def`: its start position (each axis is a 4.8
 * fixed-point value: 11 bits of tile and 5 of fraction, with a sign bit), its flags and its layer count. */
struct FieldObj *load_object_def(u16 def, u8 index, struct FieldObj *obj)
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

    table_hdr = *(gRecordPtrTable + def);
    entry = table_hdr - ((table_hdr[7] << 8) | table_hdr[6]) + index * 20;
    frac_x = entry[3] & 0x1F;
    x = ((entry[0] << 4) + ((entry[3] & 0x10) ? (frac_x | ~0x1F) : frac_x)) << 8;
    frac_y = entry[4] & 0x1F;
    y = ((entry[1] << 4) + ((entry[4] & 0x10) ? (frac_y | ~0x1F) : frac_y)) << 8;
    frac_z = ((entry[4] >> 2) & 0x18) | (entry[3] >> 5);
    z = (((entry[2] & 0x7F) << 3) + ((entry[4] & 0x40) ? (frac_z | ~0x1F) : frac_z)) << 8;
    obj_set_or_add_pos((struct FieldObj *)obj, x, y, z, 1, 0);
    enabled = entry[0x10] & 1;
    obj->flags.word.active = enabled;
    obj->flags.word.visible = enabled;
    obj->flags.word.contactKind = (entry[0x10] >> 1) & 7;
    obj->flags.word.unk20C_4 = (entry[0x10] >> 4) & 1;
    obj->flags.word.solidToBros = (entry[0x10] >> 5) & 1;
    obj->flags.word.stoppedByBros = (entry[0x10] >> 6) & 1;
    obj->flags.word.touchable = (entry[0x10] >> 7) & 1;
    obj->flags.word.stoppedByObjs = entry[0x11] & 1;
    obj->flags.word.solidToObjs = (entry[0x11] >> 1) & 1;
    obj->flags.word.stoppedByTiles = (entry[0x11] >> 2) & 1;
    obj->flags.word.autoPriority = (entry[0x11] >> 3) & 1;
    obj->flags.word.unk20D_2 = (entry[0x12] >> 7) & 1;
    obj->flags.word.airborne = (entry[0x11] >> 4) & 1;
    obj->flags.word.unk20D_6 = (entry[0x11] >> 5) & 1;
    obj->flags.word.unk20E_2 = (entry[0x11] >> 6) & 1;
    obj->flags.word.type = (entry[0x12] >> 3) & 7;
    obj->flags.word.ownEntry = (entry[0x11] >> 7) & 1;
    obj->flags.word.unk20E_7 = (entry[0x12] >> 6) & 1;
    v = entry[5] & 0x7F;
    obj->spriteKindIndex = (v == 0x7F) ? 0xFF : v;
    v = entry[6] & 0x3F;
    obj->spriteExtraIndex = (v == 0x3F) ? 0xFF : v;
    obj->flags.bits.unk216_1 = (entry[2] >> 7) & 1;
    obj->defaultRecord = entry[7];
    obj->defWord0 = (entry[0xB] << 24) | (entry[0xA] << 16) | (entry[9] << 8) | entry[8];
    obj->defWord1.word = (entry[0xF] << 24) | (entry[0xE] << 16) | (entry[0xD] << 8) | entry[0xC];
    if ((obj->flags.bits.priority = entry[0x12] & 7) == 0)
    {
        obj->flags.bits.priority = 1;
        obj->flags.word.fixedPriority = 0;
    }
    else
    {
        obj->flags.word.fixedPriority = 1;
    }
    obj->flags.word.unk20F_0 = 1;
    return obj;
}

/* Sets obj up from definition entry `index` (9 bytes per entry in the table): six box limits in
   bytes 2-7 (each << 8), and the layer count in byte 0x12 (0 means one layer, not overlaid).
   The flags and values that don't come from the table are copied from `source`. */
void init_object_from_def(u8 index, struct FieldObj *source, struct FieldObj *obj)
{
    const u8 *entry;

    entry = gTeeheeValleyRodsAndOrbsAnim + 0x15E1E + index * 9;
    obj->flags.word.active = 0;
    obj->flags.word.visible = 0;
    obj->tileBoxWidth = entry[5] << 8;
    obj->tileBoxHeight = entry[6] << 8;
    obj->tileBoxDepth = entry[7] << 8;
    obj->boxWidth = entry[2] << 8;
    obj->boxHeight = entry[3] << 8;
    obj->boxDepth = entry[4] << 8;
    obj->flags.word.contactKind = source->flags.word.contactKind;
    obj->flags.word.unk20C_4 = source->flags.word.unk20C_4;
    obj->flags.word.solidToBros = source->flags.word.solidToBros;
    obj->flags.word.stoppedByBros = source->flags.word.stoppedByBros;
    obj->flags.word.touchable = source->flags.word.touchable;
    obj->flags.word.stoppedByObjs = source->flags.word.stoppedByObjs;
    obj->flags.word.solidToObjs = source->flags.word.solidToObjs;
    obj->flags.word.stoppedByTiles = source->flags.word.stoppedByTiles;
    obj->flags.word.autoPriority = source->flags.word.autoPriority;
    obj->flags.word.unk20D_2 = source->flags.word.unk20D_2;
    obj->flags.word.airborne = source->flags.word.airborne;
    obj->flags.word.unk20D_6 = source->flags.word.unk20D_6;
    obj->flags.word.unk20E_2 = source->flags.word.unk20E_2;
    obj->flags.word.type = source->flags.word.type;
    obj->flags.word.ownEntry = source->flags.word.ownEntry;
    obj->flags.word.unk20E_7 = source->flags.word.unk20E_7;
    obj->spriteKindIndex = source->spriteKindIndex;
    obj->spriteExtraIndex = source->spriteExtraIndex;
    obj->flags.bits.unk216_1 = source->flags.bits.unk216_1;
    obj->defaultRecord = source->defaultRecord;
    obj->defWord0 = source->defWord0;
    obj->defWord1.word = source->defWord1.word;
    if ((obj->flags.bits.priority = entry[0x12] & 7) == 0)
    {
        obj->flags.bits.priority = 1;
        obj->flags.word.fixedPriority = 0;
    }
    else
    {
        obj->flags.word.fixedPriority = 1;
    }
    obj->flags.word.unk20F_0 = source->flags.word.unk20F_0;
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

    header = *(gRecordPtrTable + bank);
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
    header = *(gRecordPtrTable + bank);
    defs = header - ((header[7] << 8) | header[6]);
    def = defs + index * 20;
    return (def[0x12] >> 3) & 7;
}

/* Looks up record bank `bank`: stores its 5-bit count (header bits 11-15, the top of byte 1) in *out
   and returns it. */
u8 bank_byte1_high(u16 bank, u8 *out)
{
    u8 *header = *(gRecordPtrTable + bank);

    *out = header[1] >> 3;
    return *out;
}

/* Looks up record bank `bank`: stores its 5-bit count (header bits 6-10) in *count and returns the
 * start of the bank's data, which the header's 16-bit offset (bytes 4-5) points back from. */
u8 *bank_data_5bit(u16 bank, u8 *count)
{
    u8 *header = *(gRecordPtrTable + bank);

    *count = ((header[1] << 2) | (header[0] >> 6)) & 0x1F;
    return header - ((header[5] << 8) | header[4]);
}

/* Looks up record bank `bank`: stores its 6-bit count (header bits 0-5) in *count and returns the
 * start of the bank's data, which the header's 16-bit offset (bytes 2-3) points back from. */
u8 *bank_data_6bit(u16 bank, u8 *count)
{
    u8 *header = *(gRecordPtrTable + bank);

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
