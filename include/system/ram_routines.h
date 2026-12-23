#ifndef GUARD_SYSTEM_RAM_ROUTINES_H
#define GUARD_SYSTEM_RAM_ROUTINES_H

#include "global.h"
#include "struct/unpack_job.h"

/* copy of the block starting with iwram_fill: +0 fill(value, dst, bytes), +0x7C copy(src, dst, bytes) */
extern u8 *gMemRoutines;
extern u8 iwram_fill[];
extern u8 iwram_copy[];

/* copy of the block starting with iwram_sqrt: +0 square root, +0x10C division */
extern u8 *gMathRoutines;
extern u8 iwram_sqrt[];
extern u8 iwram_div[];            /* (a, b) -> a / b */
extern u8 iwram_modulo[];  /* (a, b) -> a % b */

#define MEM_ROUTINE(type, name) ((type)(gMemRoutines + ((u32)name - (u32)iwram_fill)))
#define MATH_ROUTINE_AT(base, type, name) ((type)((base) + ((u32)name - (u32)iwram_sqrt)))
#define MATH_ROUTINE(type, name) MATH_ROUTINE_AT(gMathRoutines, type, name)

/* Fills size bytes at dst with a 32-bit value. */
#define MEM_FILL(value, dst, size) MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(value, dst, size)
#define MEM_COPY(src, dst, size) MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(src, dst, size)

/* Division, remainder and square root. The U variants return an unsigned result. */
#define DIV(num, den) MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(num, den)
#define MOD(num, den) MATH_ROUTINE(s32 (*)(s32, s32), iwram_modulo)(num, den)
#define SQRT(x) MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(x)
#define UDIV(num, den) MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(num, den)
#define UMOD(num, den) MATH_ROUTINE(u32 (*)(u32, u32), iwram_modulo)(num, den)
#define USQRT(x) MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(x)

/* Sine and cosine over 256 steps (1.0 = 0x4000). The two tables overlap in ROM (the cosine
 * table starts 64 entries into the sine table) but the code always uses them by name. Not const:
 * the original reads the entries again after stores instead of keeping them in registers. */
extern s16 gSineTable[];
extern s16 gCosineTable[];

/* The same with 1.0 = 0x100 */
#define SINE(angle) (gSineTable[(angle) & 0xFF] / 64)
#define COSINE(angle) (gCosineTable[(angle) & 0xFF] / 64)

/* From now on data is unpacked in the frame task, not at once. */
#define QUEUE_UNPACKING()    \
    if (gUnpackTask == NULL) \
    gUnpackTask = unpack_queue_run

/* Unpacks what is in the queue (gUnpackQueue), in the time a frame has left. As long as it is the
   gUnpackTask, submit_unpack_job queues its jobs; without one it unpacks them at once. */
void unpack_queue_run(void);

/* Routines of a block are called as copy + (routine - block). The block and its first routine have a name
   each, although both are the same place: rope_routines and rope_move, tile_canvas_routines and
   fill_rect_4bpp_clip, dialog_frame_routine and dialog_frame_draw. */
void rope_routines(void);
void rope_routines_end(void);
void rope_move(void);
void rope_stop_points_near(void);
void fill_rect_4bpp_clip(void);
void dialog_frame_routine(void);
void dialog_frame_routine_end(void);
void dialog_frame_draw(void);

/* Start-up helpers (system/ram_routines.c). */
u8 *mem_routines_init(u8 *buf);
u8 vcount_store(u8 *scanline);
/* Old-style definition: callers pass the arguments as full words. */
u32 atan2_angle(s32 dxArg, s32 dyArg);
u8 *math_routines_init(u8 *buf);

#endif /* GUARD_SYSTEM_RAM_ROUTINES_H */
