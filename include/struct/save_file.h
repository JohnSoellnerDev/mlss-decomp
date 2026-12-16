#ifndef GUARD_STRUCT_SAVE_FILE_H
#define GUARD_STRUCT_SAVE_FILE_H

#include "global.h"
#include "struct/save_opts.h"
#include "struct/save_slot.h"

/* The EEPROM save image. */
struct SaveFile
{
    u8 magic[6];
    u8 valid;
    u8 unk7;
    struct SaveOpts opts;
    struct SaveSlot slots[3];
};

#endif // GUARD_STRUCT_SAVE_FILE_H
