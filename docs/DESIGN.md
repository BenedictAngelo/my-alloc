# Design notes

## 1. Region layout

The allocator obtains memory from the operating system using anonymous
`mmap()`. Each mapping is called a region.

The beginning of each mapping stores a private region descriptor. After
alignment padding comes the first block header.

```text
One mmap region
+------------------------------+
| region descriptor            |
|   mapping_size               |
|   first block pointer        |
|   next region pointer        |
+------------------------------+
| alignment padding            |
+------------------------------+
| block header                 |
|   payload size               |
|   free flag                  |
|   next block pointer         |
+------------------------------+
| payload bytes                |
+------------------------------+
| next block header (if split) |
+------------------------------+
| next payload                 |
+------------------------------+
```

A block's `size` describes its payload only. It does not include the block
header. The header is a union containing `max_align_t`, which gives the header
sufficient alignment and ensures that the payload immediately after it is
properly aligned. Requested sizes are rounded up to `_Alignof(max_align_t)`.

## 2. Allocation and first-fit search

`my_malloc()` normalizes the requested size, then visits regions and their
block lists. It chooses the first free block whose payload is large enough.

If the block has enough leftover space for another header and at least one
alignment unit of payload, `split_block()` creates a remainder block.

```text
Before:
+---------+----------------------------------------+
| header  |              free payload              |
+---------+----------------------------------------+

After:
+---------+-------------+---------+---------------+
| header  | allocated   | header  | free payload  |
+---------+-------------+---------+---------------+
```

The new header is placed after the allocated payload. The old block's size is
updated to the requested aligned size.

If no existing free block can satisfy the request, the allocator maps another
region. Large requests receive a region large enough for that request.

## 3. Freeing and coalescing

`my_free()` first finds the region containing the supplied address. It then
checks whether the pointer exactly matches the payload start of a known block.
A pointer into the middle of a payload is not accepted.

After marking a block free, `coalesce()` merges adjacent free blocks.

When two neighboring blocks are merged, the second header becomes usable
payload space:

```text
Before:
[free header][free payload][free header][free payload]

After:
[free header][          combined free payload          ]
```

Therefore, the merged payload size increases by the size of the second header
plus the second block's payload size.

## 4. Reallocation

`my_realloc()` implements these cases:

- `ptr == NULL`: same behavior as `my_malloc(size)`.
- `size == 0`: free the old pointer and return `NULL`.
- New size fits the old block: keep the same pointer; a sufficiently large
  tail may be split into a new free block.
- New size is larger: allocate a new block, copy the old payload, then free
  the old block.

Growing in place by consuming a neighboring free block is a future improvement.

## 5. Invariants

Assuming allocator metadata has not been corrupted:

1. Every block header is aligned to `_Alignof(max_align_t)`.
2. Every returned payload pointer is suitably aligned.
3. `block.size` counts payload bytes only.
4. `block.next` points to the next block header in the same region.
5. Blocks are linked in increasing address order within a region.
6. `my_free()` coalesces adjacent free blocks before returning.

## 6. Scope

The implementation deliberately avoids libc symbol interposition. It does not
define `malloc`, `free`, `calloc`, or `realloc`; it exports `my_malloc`,
`my_free`, `my_calloc`, and `my_realloc`.

The allocator is single-threaded, first-fit, and intended for learning and
small experiments. It does not implement thread caches, arenas, segregated
free lists, guard pages, memory poisoning, or metadata hardening.
