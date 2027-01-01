#ifndef GUARD_SYSTEM_RAM_ROUTINES_H
#define GUARD_SYSTEM_RAM_ROUTINES_H

#include "global.h"
#include "struct/unpack_job.h"

/* The copies in fast RAM of system/mem_routines.s and math/math_routines.s. A block is copied in one piece
 * and has one pointer, to its first routine. The other routines are as far behind the first one as they are
 * in the ROM. */
void iwram_fill(u32 value, void *dst, u32 size);
void iwram_copy(const void *src, void *dst, u32 size);
s32 iwram_sqrt(s32 x);
s32 iwram_div(s32 num, s32 den);
s32 iwram_modulo(s32 num, s32 den);

/* Fills size bytes at dst with a 32-bit value. */
extern void (*gMemFill)(u32 value, void *dst, u32 size);

/* The square root, rounded down */
extern s32 (*gSqrt)(s32 x);

#define MEM_COPY(src, dst, size)                                                                           \
    ((void (*)(const void *, void *, u32))((u32)gMemFill + ((u32)iwram_copy - (u32)iwram_fill)))(src, dst, \
                                                                                                 size)

#define DIV(num, den) ((s32 (*)(s32, s32))((u32)gSqrt + ((u32)iwram_div - (u32)iwram_sqrt)))(num, den)
#define MOD(num, den) ((s32 (*)(s32, s32))((u32)gSqrt + ((u32)iwram_modulo - (u32)iwram_sqrt)))(num, den)

/* A full turn in the angles of arc_tan2, vector_angle and Sprite.rotation */
#define FULL_TURN 0x10000

/* Sine and cosine over 256 steps (1.0 = SINE_ONE). The two tables overlap in ROM (the cosine
 * table starts 64 entries into the sine table) but the code always uses them by name. */
extern s16 gSineTable[];
extern s16 gCosineTable[];

#define SINE_ONE 0x4000

/* Unpacks what is in the queue (gUnpackQueue), in the time a frame has left. As long as it is the
   gUnpackTask, submit_unpack_job queues its jobs; without one it unpacks them at once. */
void unpack_queue_run(void);

/* Routines of a block are called as copy + (routine - block). The block and its first routine have a name
   each, although both are the same place: rope_routines and rope_move, tile_canvas_routines and
   fill_rect_4bpp_clip, dialog_frame_routine and dialog_frame_draw. */
extern u8 rope_routines[];
extern u8 rope_routines_end[];
extern u8 rope_move[];
extern u8 rope_stop_points_near[];
extern u8 fill_rect_4bpp_clip[];
extern u8 dialog_frame_routine[];
extern u8 dialog_frame_routine_end[];
extern u8 dialog_frame_draw[];

/* Start-up helpers (system/ram_routines.cpp). */
u8 *mem_routines_init(u8 *buf);
u8 vcount_store(u8 *scanline);
u32 atan2_angle(s32 dx, s32 dy);
u8 *math_routines_init(u8 *buf);

#endif /* GUARD_SYSTEM_RAM_ROUTINES_H */
