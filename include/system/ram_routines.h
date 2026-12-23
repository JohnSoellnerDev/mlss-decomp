#ifndef GUARD_SYSTEM_RAM_ROUTINES_H
#define GUARD_SYSTEM_RAM_ROUTINES_H

// Routines that are copied from ROM into IWRAM at start-up and called through a pointer to
// the copy. The offset of a routine inside its block is taken from the ROM addresses.

// copy of the block starting with iwram_fill: +0 fill(value, dst, bytes), +0x7C copy(src, dst, bytes)
extern u8 *gMemRoutines;
extern u8 iwram_fill[];
extern u8 iwram_copy[];

// copy of the block starting with iwram_sqrt: +0 square root, +0x10C division
extern u8 *gMathRoutines;
extern u8 iwram_sqrt[];
extern u8 iwram_div[];            // (a, b) -> a / b
extern u8 iwram_modulo[];  // (a, b) -> a % b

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

// Sine and cosine over 256 steps (1.0 = 0x4000). The two tables overlap in ROM (the cosine
// table starts 64 entries into the sine table) but the code always uses them by name. Not const:
// the original reads the entries again after stores instead of keeping them in registers.
extern s16 gSineTable[];
extern s16 gCosineTable[];

/* The same with 1.0 = 0x100 */
#define SINE(angle) (gSineTable[(angle) & 0xFF] / 64)
#define COSINE(angle) (gCosineTable[(angle) & 0xFF] / 64)

/* ARM routines in the block at the start of the ROM. The game copies them to RAM and calls the
   copies; the names here mark where each routine starts inside its block. */

/* From now on data is unpacked in the frame task, not at once. */
#define QUEUE_UNPACKING()    \
    if (gUnpackMode == NULL) \
    gUnpackMode = decompress_routine_tail

/* The end of the RAM decompress routine. As the load mode of submit_unpack_job (gUnpackMode)
   it queues the blocks it gets for loading later; 0 decompresses each one at once. */
void decompress_routine_tail(void);

/* The original code subtracts two names that sit at the same ROM address, so each of these has a
   second name: path_step_main_routine, fill_rect_4bpp_clip_routine (= fill_rect_4bpp_clip) and
   frame_9slice_tiles_routine. */
void path_step_main(void);
void path_step_main_routine(void);
void path_step_loop(void);
void fill_rect_4bpp_clip_routine(void);
void frame_9slice_tiles(void);
void frame_9slice_tiles_routine(void);

/* Start-up helpers (system/ram_routines.c). */
u8 *mem_routines_init(u8 *buf);
u8 vcount_store(u8 *scanline);
/* Old-style definition: callers pass the arguments as full words. */
u32 atan2_angle(s32 dxArg, s32 dyArg);
u8 *math_routines_init(u8 *buf);

#endif // GUARD_SYSTEM_RAM_ROUTINES_H
