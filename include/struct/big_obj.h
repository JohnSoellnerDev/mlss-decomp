#ifndef GUARD_STRUCT_BIG_OBJ_H
#define GUARD_STRUCT_BIG_OBJ_H

#include "global.h"

/* An object with one sprite (obj_init_big, 0x6C bytes), as the time bar uses it. */
struct BigObj
{
    u32 unk0;
    u32 unk4;
    u32 unk8;
    u32 unkC;
    u32 unk10;
    u32 unk14;
    u32 unk18; /* 1/0x100 px */
    u32 unk1C;
    u32 unk20;
    u32 unk24;
    u32 unk28;
    u32 unk2C;
    u32 unk30;
    u32 unk34;
    u32 unk38;
    u32 unk3C; /* jump height offset (1/256 px, negative is up) */
    u32 unk40;
    u32 unk44;
    u16 unk48;
    u16 jumpLength; /* frames the jump lasts */
    u16 jumpFrame; /* frames into the jump */
    u16 unk4E;
    u16 unk50;
    u16 unk52;
    u16 unk54;
    u16 unk56; /* animation mode (BIGOBJ_ANIM_*), indexes the frame table at unk64 */
    u16 unk58; /* last frame's animMode (obj_copy_mode_fields) */
    u16 jumpFlags; /* BIGOBJ_JUMP_* */
    u32 jumpPeak; /* height offset at the top of the arc (1/256 px) */
    u32 jumpCurve; /* (half the arc's length)^2 * 256 / its height: unk3C = peak -/+ t^2 * 65536 / jumpCurve */
    u32 unk64;
    u32 unk68;
};

#endif // GUARD_STRUCT_BIG_OBJ_H
