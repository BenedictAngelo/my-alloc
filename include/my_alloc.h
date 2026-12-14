#ifndef MY_ALLOC_H
#define MY_ALLOC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Educational mmap-backed allocator.
 *
 * Returned pointers are aligned for any type with fundamental alignment.
 * This allocator is not thread-safe and is not a replacement for libc malloc.
 */
void *my_malloc(size_t size);
void my_free(void *ptr);
void *my_calloc(size_t count, size_t size);
void *my_realloc(void *ptr, size_t size);

struct my_alloc_stats {
    size_t region_count;
    size_t mapped_bytes;
    size_t allocated_blocks;
    size_t free_blocks;
    size_t allocated_bytes;
    size_t free_bytes;
};

void my_alloc_get_stats(struct my_alloc_stats *out);
void my_alloc_dump(void);

#ifdef __cplusplus
}
#endif

#endif
