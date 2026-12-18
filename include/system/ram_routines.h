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
extern u8 iwram_math_08199424[];  // (a, b) -> a % b

#define MEM_ROUTINE(type, name) ((type)(gMemRoutines + ((u32)name - (u32)iwram_fill)))
#define MATH_ROUTINE_AT(base, type, name) ((type)((base) + ((u32)name - (u32)iwram_sqrt)))
#define MATH_ROUTINE(type, name) MATH_ROUTINE_AT(gMathRoutines, type, name)

// Sine and cosine over 256 steps (1.0 = 0x1000). The two tables overlap in ROM (the cosine
// table starts 64 entries into the sine table) but the code always uses them by name. Not const:
// the original reads the entries again after stores instead of keeping them in registers.
extern s16 gSineTable[];
extern s16 gCosineTable[];

/* Start-up helpers (system/ram_routines.c). */
u8 *mem_routines_init(u8 *buf);
u8 vcount_store(u8 *scanline);
/* Old-style definition: callers pass the arguments as full words. */
u32 atan2_angle(s32 dx, s32 dy);
u8 *math_routines_init(u8 *buf);

#endif // GUARD_SYSTEM_RAM_ROUTINES_H
