// Exercise the actual shared NitroFS loader with deterministic I/O failures.
// The fake close really closes its stream, even when reporting a close error.
#include <stdio.h>
#include <stdlib.h>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace {
enum Failure {None,Open,SeekEnd,Tell,Empty,SeekStart,Allocation,Read,Stream,Close};
Failure failure;
int handles,allocations,closes,allocation_attempts;
FILE *open_file(const char *,const char *) {
    if(failure==Open) {errno=ENOENT;return nullptr;}
    FILE *file=std::tmpfile();assert(file);
    assert(std::fwrite("fixture!",1,8,file)==8);++handles;return file;
}
int seek_file(FILE *file,long offset,int origin) {
    if((origin==SEEK_END && failure==SeekEnd) || (origin==SEEK_SET && failure==SeekStart)) {errno=EIO;return -1;}
    return std::fseek(file,offset,origin);
}
long tell_file(FILE *file) {
    if(failure==Tell) {errno=EIO;return -1;}
    return failure==Empty ? 0 : std::ftell(file);
}
size_t read_file(void *out,size_t size,size_t count,FILE *file) {
    if(failure==Read) {errno=EIO;return 0;}
    return std::fread(out,size,count,file);
}
int stream_error(FILE *file) {return failure==Stream ? 1 : std::ferror(file);}
int close_file(FILE *file) {
    assert(handles==1);--handles;++closes;
    const int result=std::fclose(file);
    if(failure==Close) {errno=EIO;return EOF;}
    return result;
}
void *allocate(size_t size) {
    ++allocation_attempts;
    if(failure==Allocation) return nullptr;
    void *memory=std::malloc(size);assert(memory);++allocations;return memory;
}
void release(void *memory) {assert(memory && allocations==1);--allocations;std::free(memory);}
}

#define fopen open_file
#define fseek seek_file
#define ftell tell_file
#define fread read_file
#define ferror stream_error
#define fclose close_file
#define malloc allocate
#define free release
#include "../source/platform/file_load.c"
#undef fopen
#undef fseek
#undef ftell
#undef fread
#undef ferror
#undef fclose
#undef malloc
#undef free

int main() {
    for(Failure scenario:{Open,SeekEnd,Tell,Empty,SeekStart,Allocation,Read,Stream,Close,None}) {
        failure=scenario;closes=allocation_attempts=0;
        void *out=reinterpret_cast<void*>(1);size_t size=123;
        const bool loaded=file_load("fixture.bin",&out,&size);
        assert(loaded==(scenario==None) && handles==0 && closes==(scenario==Open ? 0 : 1));
        if(loaded) {assert(size==8 && !std::memcmp(out,"fixture!",8));release(out);}
        else assert(!out && !size);
        assert(!allocations);
        if(scenario==Tell || scenario==Empty || scenario==SeekStart || scenario==SeekEnd || scenario==Open)
            assert(!allocation_attempts);
    }
    failure=None;
    for(int repeat=0;repeat<200;++repeat) {
        void *out=nullptr;size_t size=0;
        assert(file_load("fixture.bin",&out,&size));release(out);assert(!handles && !allocations);
    }
    std::puts("NitroFS loader: open/seek/tell/empty/allocation/read/stream/close failures close once, publish no dangling ownership; repeated loads have flat file/heap counts passed");
}
