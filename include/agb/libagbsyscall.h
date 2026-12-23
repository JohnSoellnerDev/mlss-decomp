#ifndef GUARD_AGB_LIBAGBSYSCALL_H
#define GUARD_AGB_LIBAGBSYSCALL_H

#include "global.h"

/* bg_affine_set's source and result (BgAffineSet). */
struct BgAffineSrc
{
    s32 texX;
    s32 texY;
    s16 scrX;
    s16 scrY;
    s16 sx;
    s16 sy;
    u16 alpha;
    u8 filler12[2];
};

struct BgAffineDst
{
    s16 pa;
    s16 pb;
    s16 pc;
    s16 pd;
    s32 dx;
    s32 dy;
};

/* BIOS call wrappers from the SDK's libagbsyscall: each passes its arguments on to the BIOS
   function of the same name. */

u16 arc_tan2(s16 x, s16 y);
void bg_affine_set(struct BgAffineSrc *src, struct BgAffineDst *dst, u32 count);
void cpu_fast_set(const void *src, void *dst, u32 control);
void cpu_set(const void *src, void *dst, u32 control);
void intr_wait(u32 discardOld, u32 flags);
void obj_affine_set(void *src, void *dst, u32 count, u32 stride);
void register_ram_reset(u32 flags); /* RESET_* */
#define RESET_SIO_REGS 0x20
void sound_bias_off(void);
void sound_bias_on(void);
void vblank_intr_wait(void);
void soft_reset(u32 resetFlags);

/* only in Mario Bros. */
void huff_uncomp(const void *src, void *dst);
void lz77_uncomp_vram(const void *src, void *dst);
s32 multi_boot(void *param);

#endif /* GUARD_AGB_LIBAGBSYSCALL_H */
