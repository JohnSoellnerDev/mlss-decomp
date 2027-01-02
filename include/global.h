#ifndef GUARD_GLOBAL_H
#define GUARD_GLOBAL_H

#include "gba/gba.h"

#ifndef __cplusplus
/* The bool of C++ for the parts that are C: a truth value in one byte. */
typedef enum
{
    BOOL_FALSE,
    BOOL_TRUE
} __attribute__((packed)) bool;

#define false ((bool)0)
#define true  ((bool)1)
#endif

#define U16_MAX 0xFFFF
#define S16_MAX 0x7FFF
#define S32_MAX 0x7FFFFFFF
#define S32_MIN (-0x80000000)
#define U32_MAX 0xFFFFFFFF

/* A number in 8.8 fixed point: a factor, a scale or a speed in pixels per frame. It is cut off, not rounded. */
#define Q8(number) ((s32)((number) * 0x100))

/* Where a script is. The scripts are read byte by byte and their commands hold addresses as numbers, so the script system
 * handles them as numbers too. */
typedef u32 ScriptAddr;
typedef u8 UnalignedScriptAddr[4]; /* in records that were put together from bytes */

#ifdef __cplusplus
/* The compiler has both built in. */
extern "C" int abs(int number);
extern "C" void *memcpy(void *dst, const void *src, size_t size);
#endif

#endif /* GUARD_GLOBAL_H */
