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
    obj_set_or_add_pos(obj, x, y, z, 1, 0);
    enabled = entry[0x10] & 1;
    ((struct FieldObjFlagWord *)obj)->active = enabled;
    ((struct FieldObjFlagWord *)obj)->visible = enabled;
    ((struct FieldObjFlagWord *)obj)->contactKind = (entry[0x10] >> 1) & 7;
    ((struct FieldObjFlagWord *)obj)->unk20C_4 = (entry[0x10] >> 4) & 1;
    ((struct FieldObjFlagWord *)obj)->solidToBros = (entry[0x10] >> 5) & 1;
    ((struct FieldObjFlagWord *)obj)->stoppedByBros = (entry[0x10] >> 6) & 1;
    ((struct FieldObjFlagWord *)obj)->touchable = (entry[0x10] >> 7) & 1;
    ((struct FieldObjFlagWord *)obj)->stoppedByObjs = entry[0x11] & 1;
    ((struct FieldObjFlagWord *)obj)->solidToObjs = (entry[0x11] >> 1) & 1;
    ((struct FieldObjFlagWord *)obj)->stoppedByTiles = (entry[0x11] >> 2) & 1;
    ((struct FieldObjFlagWord *)obj)->autoPriority = (entry[0x11] >> 3) & 1;
    ((struct FieldObjFlagWord *)obj)->unk20D_2 = (entry[0x12] >> 7) & 1;
    ((struct FieldObjFlagWord *)obj)->airborne = (entry[0x11] >> 4) & 1;
    ((struct FieldObjFlagWord *)obj)->followsFloor = (entry[0x11] >> 5) & 1;
    ((struct FieldObjFlagWord *)obj)->activeOffscreen = (entry[0x11] >> 6) & 1;
    ((struct FieldObjFlagWord *)obj)->type = (entry[0x12] >> 3) & 7;
    ((struct FieldObjFlagWord *)obj)->ownEntry = (entry[0x11] >> 7) & 1;
    ((struct FieldObjFlagWord *)obj)->unk20E_7 = (entry[0x12] >> 6) & 1;
    v = entry[5] & 0x7F;
    obj->spriteKindIndex = (v == 0x7F) ? 0xFF : v;
    v = entry[6] & 0x3F;
    obj->spriteExtraIndex = (v == 0x3F) ? 0xFF : v;
    obj->unk216_1 = (entry[2] >> 7) & 1;
    obj->defaultRecord = entry[7];
    obj->defWord0 = (entry[0xB] << 24) | (entry[0xA] << 16) | (entry[9] << 8) | entry[8];
    obj->defWord1.word = (entry[0xF] << 24) | (entry[0xE] << 16) | (entry[0xD] << 8) | entry[0xC];
    if ((obj->shadowKind = entry[0x12] & 7) == 0)
    {
        obj->shadowKind = 1;
        ((struct FieldObjFlagWord *)obj)->hasShadow = 0;
    }
    else
    {
        ((struct FieldObjFlagWord *)obj)->hasShadow = 1;
    }
    ((struct FieldObjFlagWord *)obj)->scriptEnabled = 1;
    return obj;
}

/* Sets obj up from definition entry `index` (9 bytes per entry in the table): six box limits in
   bytes 2-7 (each << 8), and the layer count in byte 0x12 (0 means one layer, not overlaid).
   The flags and values that don't come from the table are copied from `source`. */
void init_object_from_def(u8 index, struct FieldObj *source, struct FieldObj *obj)
{
    const u8 *entry;

    entry = gTeeheeValleyRodsAndOrbsAnim + 0x15E1E + index * 9;
    ((struct FieldObjFlagWord *)obj)->active = 0;
    ((struct FieldObjFlagWord *)obj)->visible = 0;
    obj->tileBoxWidth = entry[5] << 8;
    obj->tileBoxHeight = entry[6] << 8;
    obj->tileBoxDepth = entry[7] << 8;
    obj->boxWidth = entry[2] << 8;
    obj->boxHeight = entry[3] << 8;
    obj->boxDepth = entry[4] << 8;
    ((struct FieldObjFlagWord *)obj)->contactKind = ((struct FieldObjFlagWord *)source)->contactKind;
    ((struct FieldObjFlagWord *)obj)->unk20C_4 = ((struct FieldObjFlagWord *)source)->unk20C_4;
    ((struct FieldObjFlagWord *)obj)->solidToBros = ((struct FieldObjFlagWord *)source)->solidToBros;
    ((struct FieldObjFlagWord *)obj)->stoppedByBros = ((struct FieldObjFlagWord *)source)->stoppedByBros;
    ((struct FieldObjFlagWord *)obj)->touchable = ((struct FieldObjFlagWord *)source)->touchable;
    ((struct FieldObjFlagWord *)obj)->stoppedByObjs = ((struct FieldObjFlagWord *)source)->stoppedByObjs;
    ((struct FieldObjFlagWord *)obj)->solidToObjs = ((struct FieldObjFlagWord *)source)->solidToObjs;
    ((struct FieldObjFlagWord *)obj)->stoppedByTiles = ((struct FieldObjFlagWord *)source)->stoppedByTiles;
    ((struct FieldObjFlagWord *)obj)->autoPriority = ((struct FieldObjFlagWord *)source)->autoPriority;
    ((struct FieldObjFlagWord *)obj)->unk20D_2 = ((struct FieldObjFlagWord *)source)->unk20D_2;
    ((struct FieldObjFlagWord *)obj)->airborne = ((struct FieldObjFlagWord *)source)->airborne;
    ((struct FieldObjFlagWord *)obj)->followsFloor = ((struct FieldObjFlagWord *)source)->followsFloor;
    ((struct FieldObjFlagWord *)obj)->activeOffscreen = ((struct FieldObjFlagWord *)source)->activeOffscreen;
    ((struct FieldObjFlagWord *)obj)->type = ((struct FieldObjFlagWord *)source)->type;
    ((struct FieldObjFlagWord *)obj)->ownEntry = ((struct FieldObjFlagWord *)source)->ownEntry;
    ((struct FieldObjFlagWord *)obj)->unk20E_7 = ((struct FieldObjFlagWord *)source)->unk20E_7;
    obj->spriteKindIndex = source->spriteKindIndex;
    obj->spriteExtraIndex = source->spriteExtraIndex;
    obj->unk216_1 = source->unk216_1;
    obj->defaultRecord = source->defaultRecord;
    obj->defWord0 = source->defWord0;
    obj->defWord1.word = source->defWord1.word;
    if ((obj->shadowKind = entry[0x12] & 7) == 0)
    {
        obj->shadowKind = 1;
        ((struct FieldObjFlagWord *)obj)->hasShadow = 0;
    }
    else
    {
        ((struct FieldObjFlagWord *)obj)->hasShadow = 1;
    }
    ((struct FieldObjFlagWord *)obj)->scriptEnabled = ((struct FieldObjFlagWord *)source)->scriptEnabled;
}

extern const u32 gEffectArgTable[];
extern const u32 gSceneObjDataPtrTable[];

/* Looks up the object's def key (the halfword at its record's table, indexed by the object's byte
   0x222) in the 9-byte rows of gTeeheeValleyRodsAndOrbsAnim from 0x15E1E, up to a zero row. Returns
   1 with the row number in *index when the key is found, 0 otherwise. */
u32 find_def_index(u16 bank, u8 *index, struct FieldObj *obj)
{
    u8 *header;
    u8 *base;
    u8 *entry;
    u16 key;
    u16 cur;

    header = *(gRecordPtrTable + bank);
    base = header - ((header[3] << 8) | header[2]);
    entry = (u8 *)(gTeeheeValleyRodsAndOrbsAnim + 0x15E1E);
    key = *(u16 *)(base + ((u8 *)obj)[0x222] * 2);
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
