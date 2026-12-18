#ifndef GUARD_STRUCT_CT_ANIM_H
#define GUARD_STRUCT_CT_ANIM_H

#include "global.h"

struct CtAnim
{
    u8 unk0;
    u8 filler1[0x10 - 0x1];
    u8 unk10;
    u8 filler11[0x14 - 0x11];
    s8 unk14;
    u8 filler15;
    u8 bits16; /* bits 0-6: 0x7F or 0 */
};

#endif // GUARD_STRUCT_CT_ANIM_H
