#ifndef GUARD_STRUCT_PART_TEMPLATE_H
#define GUARD_STRUCT_PART_TEMPLATE_H

#include "global.h"

/* A 0x2C-byte part template (gPartTemplates); placing a part copies it to gWorkBuf + 0x33E0. */
struct PartTemplate
{
    u8 filler0[0x8 - 0x0];
    u16 *tiles;
    u8 fillerC[0x24 - 0xC];
    u16 unk24; /* added to gWorld->unk16 at the end of a won battle */
    u16 unk26; /* added to gWorld->unk18 */
    u8 filler28[0x2C - 0x28];
};

#endif // GUARD_STRUCT_PART_TEMPLATE_H
