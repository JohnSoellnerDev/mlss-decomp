#ifndef GUARD_SYSTEM_HEAP_H
#define GUARD_SYSTEM_HEAP_H

#include "global.h"

void init_heaps(void);
void heap_free(void *p);
void *heap_alloc_block(u32 pool, u32 size, const u8 *tag);
void heap_delete_array(void *block);
void heap_delete(void *block);
void *heap_new_array(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_new(u32 size, u32 pool, const u8 *tag, u8 clear);

/* dest = object, a new heap block or object; the address of dest is taken before object is made. */
#define STORE_NEW(dest, object)          \
    {                                    \
        void **slot_ = (void **)&(dest); \
        *slot_ = object;                 \
    }

#endif /* GUARD_SYSTEM_HEAP_H */
