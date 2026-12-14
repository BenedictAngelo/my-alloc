#define _DEFAULT_SOURCE

#include "my_alloc.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdalign.h>
#include <unistd.h>
#include <sys/mman.h>

#define REGION_MIN_BYTES (64u * 1024u)

typedef union block block;
union block {
    struct {
        size_t size;       /* Payload bytes only; excludes this header. */
        bool is_free;
        block *next;
    } meta;
    max_align_t alignment_member;
};

typedef struct region region;
struct region {
    size_t mapping_size;
    block *first;
    region *next;
};

static region *region_list;

static bool add_overflow(size_t a, size_t b)
{
    return a > SIZE_MAX - b;
}

static size_t align_up(size_t value, size_t alignment)
{
    size_t remainder = value % alignment;
    size_t extra;

    if (remainder == 0)
        return value;

    extra = alignment - remainder;
    if (add_overflow(value, extra))
        return 0;

    return value + extra;
}

static size_t normalized_size(size_t size)
{
    if (size == 0)
        size = 1;
    return align_up(size, alignof(max_align_t));
}

static size_t page_round_up(size_t size)
{
    long page_result = sysconf(_SC_PAGESIZE);
    size_t page_size;

    if (page_result <= 0)
        return 0;

    page_size = (size_t)page_result;
    if (size > SIZE_MAX - (page_size - 1))
        return 0;

    return ((size + page_size - 1) / page_size) * page_size;
}

static size_t first_block_offset(void)
{
    return align_up(sizeof(region), alignof(block));
}

static region *create_region(size_t wanted)
{
    size_t offset = first_block_offset();
    size_t needed;
    size_t mapping_size;
    void *mapping;
    region *r;
    block *first;

    if (offset == 0 ||
        add_overflow(offset, sizeof(block)) ||
        add_overflow(offset + sizeof(block), wanted))
        return NULL;

    needed = offset + sizeof(block) + wanted;
    if (needed < REGION_MIN_BYTES)
        needed = REGION_MIN_BYTES;

    mapping_size = page_round_up(needed);
    if (mapping_size == 0)
        return NULL;

    mapping = mmap(NULL, mapping_size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapping == MAP_FAILED)
        return NULL;

    r = (region *)mapping;
    first = (block *)((unsigned char *)mapping + offset);

    r->mapping_size = mapping_size;
    r->first = first;
    r->next = region_list;
    region_list = r;

    first->meta.size = mapping_size - offset - sizeof(block);
    first->meta.is_free = true;
    first->meta.next = NULL;

    return r;
}

static void split_block(block *b, size_t wanted)
{
    size_t minimum_remainder = sizeof(block) + alignof(max_align_t);
    block *remainder;

    if (b->meta.size < wanted)
        return;

    if (b->meta.size - wanted < minimum_remainder)
        return;

    remainder = (block *)((unsigned char *)(b + 1) + wanted);
    remainder->meta.size = b->meta.size - wanted - sizeof(block);
    remainder->meta.is_free = true;
    remainder->meta.next = b->meta.next;

    b->meta.size = wanted;
    b->meta.next = remainder;
}

static block *find_block(region *r, const void *payload)
{
    block *b;

    for (b = r->first; b != NULL; b = b->meta.next) {
        if ((const void *)(b + 1) == payload)
            return b;
    }

    return NULL;
}

static region *find_region(const void *ptr)
{
    region *r;
    uintptr_t address = (uintptr_t)ptr;

    for (r = region_list; r != NULL; r = r->next) {
        uintptr_t start = (uintptr_t)r;
        uintptr_t end = start + r->mapping_size;

        if (address >= start && address < end)
            return r;
    }

    return NULL;
}

static void coalesce(region *r)
{
    block *b = r->first;

    while (b != NULL && b->meta.next != NULL) {
        block *next = b->meta.next;

        if (b->meta.is_free && next->meta.is_free) {
            b->meta.size += sizeof(block) + next->meta.size;
            b->meta.next = next->meta.next;
        } else {
            b = next;
        }
    }
}

void *my_malloc(size_t size)
{
    size_t wanted = normalized_size(size);
    region *r;
    block *b;

    if (wanted == 0)
        return NULL;

    for (r = region_list; r != NULL; r = r->next) {
        for (b = r->first; b != NULL; b = b->meta.next) {
            if (b->meta.is_free && b->meta.size >= wanted) {
                split_block(b, wanted);
                b->meta.is_free = false;
                return (void *)(b + 1);
            }
        }
    }

    r = create_region(wanted);
    if (r == NULL)
        return NULL;

    b = r->first;
    split_block(b, wanted);
    b->meta.is_free = false;
    return (void *)(b + 1);
}

void my_free(void *ptr)
{
    region *r;
    block *b;

    if (ptr == NULL)
        return;

    r = find_region(ptr);
    if (r == NULL)
        return;

    b = find_block(r, ptr);
    if (b == NULL || b->meta.is_free)
        return;

    b->meta.is_free = true;
    coalesce(r);
}

void *my_calloc(size_t count, size_t size)
{
    size_t total;
    void *ptr;

    if (count != 0 && size > SIZE_MAX / count)
        return NULL;

    total = count * size;
    ptr = my_malloc(total);
    if (ptr != NULL)
        memset(ptr, 0, total);

    return ptr;
}

void *my_realloc(void *ptr, size_t size)
{
    region *r;
    block *old_block;
    size_t wanted;
    void *new_ptr;

    if (ptr == NULL)
        return my_malloc(size);

    if (size == 0) {
        my_free(ptr);
        return NULL;
    }

    r = find_region(ptr);
    if (r == NULL)
        return NULL;

    old_block = find_block(r, ptr);
    if (old_block == NULL || old_block->meta.is_free)
        return NULL;

    wanted = normalized_size(size);
    if (wanted == 0)
        return NULL;

    if (wanted <= old_block->meta.size) {
        split_block(old_block, wanted);
        coalesce(r);
        return ptr;
    }

    new_ptr = my_malloc(size);
    if (new_ptr == NULL)
        return NULL;

    memcpy(new_ptr, ptr, old_block->meta.size);
    my_free(ptr);
    return new_ptr;
}

void my_alloc_get_stats(struct my_alloc_stats *out)
{
    region *r;

    if (out == NULL)
        return;

    memset(out, 0, sizeof(*out));

    for (r = region_list; r != NULL; r = r->next) {
        block *b;

        out->region_count++;
        out->mapped_bytes += r->mapping_size;

        for (b = r->first; b != NULL; b = b->meta.next) {
            if (b->meta.is_free) {
                out->free_blocks++;
                out->free_bytes += b->meta.size;
            } else {
                out->allocated_blocks++;
                out->allocated_bytes += b->meta.size;
            }
        }
    }
}

void my_alloc_dump(void)
{
    region *r;
    size_t region_number = 0;

    for (r = region_list; r != NULL; r = r->next, region_number++) {
        block *b;
        size_t block_number = 0;

        printf("region %zu: %zu mapped bytes at %p\n",
               region_number, r->mapping_size, (void *)r);

        for (b = r->first; b != NULL; b = b->meta.next, block_number++) {
            printf("  block %zu: header=%p payload=%p size=%zu state=%s\n",
                   block_number, (void *)b, (void *)(b + 1),
                   b->meta.size, b->meta.is_free ? "free" : "allocated");
        }
    }
}
