#include "my_alloc.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_basic_allocation(void)
{
    char *message = my_malloc(32);

    assert(message != NULL);
    strcpy(message, "hello from my-alloc");
    assert(strcmp(message, "hello from my-alloc") == 0);
    my_free(message);
    my_free(NULL);
}

static void test_alignment(void)
{
    void *ptr = my_malloc(1);

    assert(ptr != NULL);
    assert((uintptr_t)ptr % _Alignof(max_align_t) == 0);
    my_free(ptr);
}

static void test_calloc(void)
{
    unsigned char *bytes = my_calloc(64, sizeof(*bytes));
    size_t i;

    assert(bytes != NULL);
    for (i = 0; i < 64; i++)
        assert(bytes[i] == 0);
    my_free(bytes);
}

static void test_realloc(void)
{
    char *text = my_malloc(8);
    char *grown;

    assert(text != NULL);
    strcpy(text, "hello");
    grown = my_realloc(text, 256);
    assert(grown != NULL);
    assert(strcmp(grown, "hello") == 0);

    grown = my_realloc(grown, 4);
    assert(grown != NULL);
    assert(memcmp(grown, "hell", 4) == 0);
    my_free(grown);
}

static void test_coalescing(void)
{
    void *a = my_malloc(128);
    void *b = my_malloc(128);
    void *c = my_malloc(128);
    struct my_alloc_stats before;
    struct my_alloc_stats after;
    void *large;

    assert(a != NULL && b != NULL && c != NULL);

    my_alloc_get_stats(&before);
    my_free(a);
    my_free(b);
    my_free(c);
    my_alloc_get_stats(&after);

    assert(after.free_bytes >= before.free_bytes);
    large = my_malloc(300);
    assert(large != NULL);
    my_free(large);
}

static void test_large_allocation(void)
{
    unsigned char *bytes = my_malloc(200000);
    assert(bytes != NULL);
    bytes[0] = 0xA5;
    bytes[199999] = 0x5A;
    assert(bytes[0] == 0xA5);
    assert(bytes[199999] == 0x5A);
    my_free(bytes);
}

int main(void)
{
    test_basic_allocation();
    test_alignment();
    test_calloc();
    test_realloc();
    test_coalescing();
    test_large_allocation();

    puts("All my-alloc tests passed.");
    my_alloc_dump();
    return 0;
}
