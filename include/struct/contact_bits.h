#ifndef GUARD_STRUCT_CONTACT_BITS_H
#define GUARD_STRUCT_CONTACT_BITS_H

#include "global.h"

/* The bit fields obj_resolve_contacts uses, laid over a ContactObj. */
struct ContactBits
{
    u8 b0 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 : 4;
    u8 linked : 1;
    u8 filler1[0x24 - 0x1];
    u16 dir : 3; /* dir24: facing, 0-7 */
    u16 sides : 4; /* sides blocked this frame: 1, 2, 4, 8 */
    u16 kind : 2; /* 1 stands under, 2 stands on another object */
    u16 rest24 : 7;
    u8 filler26[0x20C - 0x26];
    u32 active : 1; /* flags20C bit 0 */
    u32 unk20C_1 : 4;
    u32 pushesLow : 1; /* bit 5: pushes objects whose flags20E & 0x38 is clear */
    u32 blockedLow : 1; /* bit 6 */
    u32 unk20C_7 : 1;
    u32 blocked : 1; /* flags20D bit 0 */
    u32 pushes : 1; /* flags20D bit 1 */
    u32 unk20D_2 : 22;
    u32 unk210 : 29;
    u32 change213_5 : 1; /* change213 bit 5, cleared when it lands on another object */
    u32 unk213_6 : 2;
};

#endif // GUARD_STRUCT_CONTACT_BITS_H
