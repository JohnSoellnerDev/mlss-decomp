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

#define RESET_EWRAM       0x01
#define RESET_IWRAM       0x02 /* but not the last 0x200 bytes */
#define RESET_PALETTE     0x04
#define RESET_VRAM        0x08
#define RESET_OAM         0x10
#define RESET_SIO_REGS    0x20
#define RESET_SOUND_REGS  0x40
#define RESET_REGS        0x80 /* the other ones */
#define RESET_ALL_BUT_RAM 0xFC

void sound_bias_off(void);
void sound_bias_on(void);
void vblank_intr_wait(void);
void soft_reset(u32 resetFlags); /* RESET_* */

/* only in Mario Bros. */
void huff_uncomp(const void *src, void *dst);
void lz77_uncomp_vram(const void *src, void *dst);
s32 multi_boot(void *param);

#endif /* GUARD_AGB_LIBAGBSYSCALL_H */
