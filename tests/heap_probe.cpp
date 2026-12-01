#include "heap_probe.hpp"
#include <cassert>
#include <cstdio>

size_t test_heap_bytes, test_heap_count, test_heap_attempts;
size_t test_file_read_limit=size_t(-1);
size_t test_heap_limit=size_t(-1);
int test_heap_fail_after = -1;
namespace {
struct Block { void *pointer; size_t bytes; };
Block blocks[256];
}
extern "C" void *__real_malloc(size_t);
extern "C" void __real_free(void *);
extern "C" size_t __real_fread(void *,size_t,size_t,FILE *);
extern "C" size_t __wrap_fread(void *out,size_t size,size_t count,FILE *file)
{
    if(test_file_read_limit!=size_t(-1)) {
        const auto limit=test_file_read_limit;test_file_read_limit=size_t(-1);
        if(count>limit) count=limit;
    }
    return __real_fread(out,size,count,file);
}
#ifdef __GLIBC__
// Fortified libc redirects reads with a known stack destination through this
// entry point, including the new streamed background rows in sanitizer builds.
extern "C" size_t __real___fread_chk(void *,size_t,size_t,size_t,FILE *);
extern "C" size_t __wrap___fread_chk(void *out,size_t capacity,size_t size,size_t count,FILE *file)
{
    if(test_file_read_limit!=size_t(-1)) {
        const auto limit=test_file_read_limit;test_file_read_limit=size_t(-1);
        if(count>limit) count=limit;
    }
    return __real___fread_chk(out,capacity,size,count,file);
}
#endif
extern "C" void *__wrap_malloc(size_t bytes)
{
    ++test_heap_attempts;
    if (test_heap_fail_after == 0) return nullptr;
    if (test_heap_fail_after > 0) --test_heap_fail_after;
    if (test_heap_bytes>test_heap_limit || bytes>test_heap_limit-test_heap_bytes) return nullptr;
    void *pointer = __real_malloc(bytes);
    if (!pointer) return nullptr;
    for (auto &block : blocks) if (!block.pointer) {
        block = {pointer, bytes};
        test_heap_bytes += bytes; ++test_heap_count;
        return pointer;
    }
    assert(false && "heap probe capacity exceeded");
    return nullptr;
}
extern "C" void __wrap_free(void *pointer)
{
    if (!pointer) return;
    for (auto &block : blocks) if (block.pointer == pointer) {
        test_heap_bytes -= block.bytes; --test_heap_count;
        block = {};
        __real_free(pointer);
        return;
    }
    assert(false && "untracked/double free");
}
void *test_heap_reserve(size_t bytes) {return __wrap_malloc(bytes);}
void test_heap_release(void *pointer) {__wrap_free(pointer);}
