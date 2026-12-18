#ifndef GUARD_AGB_LIBAGBSYSCALL_H
#define GUARD_AGB_LIBAGBSYSCALL_H

#include "global.h"

struct BgAffineSrc;
struct BgAffineDst;

/* BIOS call wrappers from the SDK's libagbsyscall: each passes its arguments on to the BIOS
   function of the same name. */

u32 arc_tan2(s32 x, s32 y);
void bg_affine_set(struct BgAffineSrc *src, struct BgAffineDst *dst, u32 count);
void cpu_fast_set(const void *src, void *dst, u32 control);
void cpu_set(const void *src, void *dst, u32 control);
void intr_wait(u32 discardOld, u32 flags);
void obj_affine_set(void *src, void *dst, u32 count, u32 stride);
void register_ram_reset(u32 flags);
void sound_bias_off(void);
void sound_bias_on(void);
void vblank_intr_wait(void);
void sub_081DB79C(u32 resetFlags);

#endif /* GUARD_AGB_LIBAGBSYSCALL_H */
