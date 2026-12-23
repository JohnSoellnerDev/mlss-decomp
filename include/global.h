#ifndef GUARD_GLOBAL_H
#define GUARD_GLOBAL_H

#include "gba/gba.h"

/* A truth value in one byte, like the bool of C++: a function that returns one does not narrow it to a byte
 * first, as it does with a u8. */
typedef enum
{
    false,
    true
} __attribute__((packed)) bool;

#define ALIGNED(n) __attribute__((aligned(n)))
#define ALIGN_UP(address, n) (((u32)(address) + (n) - 1) & ~((n) - 1))
#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define OFFSET_OF(type, member) ((u32) & ((type *)0)->member)

#endif /* GUARD_GLOBAL_H */
