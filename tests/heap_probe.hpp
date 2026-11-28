#pragma once
#include <cstddef>

// Link-time probes for direct malloc/free calls from the host-linked game
// sources. Not a census of libc internals, C++ new, or DS audio-service heaps.
extern size_t test_heap_bytes, test_heap_count, test_heap_attempts;
// One-shot host I/O fault injection; size_t(-1) leaves reads untouched.
extern size_t test_file_read_limit;
extern int test_heap_fail_after;
extern size_t test_heap_limit; // total direct allocations, including simulated resident audio
// Explicit calls avoid compiler builtin-malloc assumptions about probe globals.
void *test_heap_reserve(size_t bytes);
void test_heap_release(void *pointer);
