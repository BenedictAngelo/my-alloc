# my-alloc

A small, educational, `mmap()`-backed memory allocator written in C.

This project provides a separate `my_`-prefixed allocation API that can be
used by other C libraries and data structures, such as a Vector or String
implementation. It is intentionally compact enough to study and extend.

## Features

- `my_malloc()` — first-fit allocation and block splitting.
- `my_free()` — validates exact payload pointers, marks blocks free, and
  coalesces adjacent free blocks.
- `my_calloc()` — checks multiplication overflow and zero-initializes memory.
- `my_realloc()` — reuses an allocation when shrinking; allocates and copies
  when growing.
- Multiple memory regions obtained from Linux `mmap()`.
- Payload alignment suitable for types with fundamental alignment.
- Basic statistics and a block-layout diagnostic dump.
- A focused test suite and one Makefile.

## Project structure

```text
my-alloc/
├── src/
│   └── my_alloc.c
├── include/
│   └── my_alloc.h
├── tests/
│   └── test_allocator.c
├── build/
├── docs/
│   └── DESIGN.md
├── compile_flags.txt
├── Makefile
├── README.md
├── LICENSE
└── .gitignore
```

## Requirements

- Linux (uses `mmap()` and `munmap()`-family interfaces).
- A C11 compiler such as GCC or Clang.
- GNU Make.

## Build and test

```sh
make
make test
```

The static library is produced at:

```text
build/libmyalloc.a
```

Clean generated build outputs:

```sh
make clean
```

## Use it in another C project

Include the public header and link the static library:

```c
#include "my_alloc.h"

int main(void)
{
    int *values = my_malloc(10 * sizeof(*values));
    if (values == NULL)
        return 1;

    values[0] = 42;
    my_free(values);
    return 0;
}
```

Compile:

```sh
cc -std=c11 -Iinclude your_program.c build/libmyalloc.a -o your_program
```

For a Vector or String library, pass the required byte count to `my_malloc()`
and release owned storage with `my_free()`.

## API

| Function | Purpose |
|---|---|
| `my_malloc(size)` | Allocate at least `size` bytes. |
| `my_free(ptr)` | Release a pointer returned by this allocator. |
| `my_calloc(count, size)` | Allocate and zero `count * size` bytes. |
| `my_realloc(ptr, size)` | Resize an existing allocation. |
| `my_alloc_get_stats(&stats)` | Collect basic allocation statistics. |
| `my_alloc_dump()` | Print regions and block metadata for debugging. |

`my_malloc(0)` is treated as a request for a small, non-zero allocation.
`my_realloc(NULL, n)` behaves like `my_malloc(n)`. `my_realloc(p, 0)` frees
`p` and returns `NULL`.

## Important limitations

This is a learning allocator, not a production replacement for the system
allocator.

- It is **not thread-safe**. Do not call it concurrently from multiple threads.
- It does not override libc `malloc()`; the API is deliberately prefixed.
- Regions remain mapped until process termination. Empty-region reclamation
  has not been implemented.
- Invalid or foreign pointers passed to `my_free()` are ignored when detected.
  Passing arbitrary corrupted pointers is not made safe.
- It uses a simple linked list and first-fit search. Search time grows with
  the number of blocks.
- It does not include guard pages, canaries, hardened metadata, or allocator
  security mitigations.
- `my_realloc()` does not yet expand into an adjacent free block in place.
- The implementation is intended for Linux because it uses anonymous `mmap()`.

Use the system allocator for production, security-sensitive, or multithreaded
programs.

## Suggested next improvements

1. Add tests for allocation failure and integer-overflow boundaries.
2. Implement in-place `realloc()` growth into a neighboring free block.
3. Release fully empty regions with `munmap()`.
4. Add randomized stress tests and sanitizer builds.
5. Explore segregated free lists, bins, and faster allocation strategies.

See [`docs/DESIGN.md`](docs/DESIGN.md) for the memory layout and invariants.

## License

MIT. See [`LICENSE`](LICENSE).
