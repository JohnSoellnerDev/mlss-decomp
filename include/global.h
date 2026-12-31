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

#define ALIGN_UP(address, n) (((u32)(address) + (n) - 1) & ~((n) - 1))

/* All bits of a u16 but these */
#define ALL_BUT(bits)           (0xFFFF & ~(bits))
#define U16_MAX                 0xFFFF
#define S16_MAX                 0x7FFF
#define S32_MAX                 0x7FFFFFFF
#define S32_MIN                 (-0x80000000)
#define U32_MAX                 0xFFFFFFFF
#define OFFSET_OF(type, member) ((u32) & ((type *)0)->member)

#ifdef __cplusplus
/* The compiler has both built in. */
extern "C" int abs(int number);
extern "C" void *memcpy(void *dst, const void *src, size_t size);
#endif

#endif /* GUARD_GLOBAL_H */
