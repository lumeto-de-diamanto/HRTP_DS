// Exercise the actual bounded NitroFS reader with deterministic I/O failures.
// The fake close really closes its stream, even when reporting a close error.
#include <stdio.h>
#include <stdlib.h>
#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <unistd.h>

namespace {
enum Failure {None,Open,SeekEnd,Tell,Empty,TooLarge,SeekStart,Read,ReadSecond,Stream,Trailing,Close,Overread,Incomplete,Abandon};
Failure failure;
int handles,closes,reads;
FILE *open_file(const char *,const char *) {
    if(failure==Open) {errno=ENOENT;return nullptr;}
    // Real close/seek/read semantics, but never libc's external temp directory.
    char path[]="asset-reader-XXXXXX";const int fd=mkstemp(path);assert(fd>=0);
    FILE *file=fdopen(fd,"w+b");assert(file);assert(unlink(path)==0);
    assert(std::fwrite("fixture!",1,8,file)==8);++handles;return file;
}
int seek_file(FILE *file,long offset,int origin) {
    if((origin==SEEK_END && failure==SeekEnd) || (origin==SEEK_SET && failure==SeekStart)) {errno=EIO;return -1;}
    return std::fseek(file,offset,origin);
}
long tell_file(FILE *file) {
    if(failure==Tell) {errno=EIO;return -1;}
    return failure==Empty ? 0 : failure==TooLarge ? 4097 : std::ftell(file);
}
size_t read_file(void *out,size_t size,size_t count,FILE *file) {
    ++reads;
    if(failure==Read || (failure==ReadSecond && reads==2)) {errno=EIO;return 0;}
    return std::fread(out,size,count,file);
}
int stream_error(FILE *file) {return failure==Stream ? 1 : std::ferror(file);}
int get_byte(FILE *file) {return failure==Trailing ? '!' : std::fgetc(file);}
int close_file(FILE *file) {
    assert(handles==1);--handles;++closes;
    const int result=std::fclose(file);
    if(failure==Close) {errno=EIO;return EOF;}
    return result;
}
}

#define fopen open_file
#define fseek seek_file
#define ftell tell_file
#define fread read_file
#define ferror stream_error
#define fgetc get_byte
#define fclose close_file
#include "../source/platform/asset_file.hpp"
#undef fopen
#undef fseek
#undef ftell
#undef fread
#undef ferror
#undef fgetc
#undef fclose

int main() {
    for(Failure scenario:{Open,SeekEnd,Tell,Empty,TooLarge,SeekStart,Read,ReadSecond,Stream,Trailing,Close,Overread,Incomplete,Abandon,None}) {
        failure=scenario;closes=reads=0;
        bool loaded=false;
        {
            AssetFile input;char out[8]{};
            if(input.open("fixture.bin",1,sizeof(out))) {
                assert(input.size()==sizeof(out));
                if(scenario==Overread) assert(!input.read(out,sizeof(out)+1));
                else if(scenario==Incomplete) assert(input.read(out,4) && !input.finish());
                else if(scenario!=Abandon)
                    loaded=input.read(out,4) && input.read(out+4,4) && input.finish();
            }
            assert(loaded==(scenario==None));
            if(loaded) assert(!std::memcmp(out,"fixture!",8));
            else if(scenario!=Abandon) assert(input.error()[0]);
        }
        assert(!handles && closes==(scenario==Open ? 0 : 1));
        if(scenario==Tell || scenario==Empty || scenario==TooLarge || scenario==SeekStart || scenario==SeekEnd || scenario==Open)
            assert(!reads);
    }
    failure=None;
    for(int repeat=0;repeat<200;++repeat) {
        AssetFile input;char out[8];
        assert(input.open("fixture.bin",8,8) && input.read(out,8) && input.finish());
        assert(!handles && !std::memcmp(out,"fixture!",8));
    }
    std::puts("NitroFS reader: bounded open/seek/tell/size, chunked/short/stream/trailing/close failures, overread/incomplete reads and abandoned scopes close once; repeated reads release every handle passed");
}
