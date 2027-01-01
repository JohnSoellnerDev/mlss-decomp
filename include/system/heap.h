#ifndef GUARD_SYSTEM_HEAP_H
#define GUARD_SYSTEM_HEAP_H

#include "global.h"

/* The pool of operator new and heap_alloc_block */
enum HeapPool
{
    HEAP_IWRAM = 0,
    HEAP_EWRAM = 1
};

void init_heaps(void);
void heap_free(void *p);
void *heap_alloc_block(u32 pool, u32 size, const char *tag);
/* Memory of a heap (pool), with a tag for the memory viewer; clear: filled with zeros */
void *operator new(size_t size, u32 pool, const char *tag, u8 clear);
void *operator new[](size_t size, u32 pool, const char *tag, u8 clear);

#endif /* GUARD_SYSTEM_HEAP_H */
