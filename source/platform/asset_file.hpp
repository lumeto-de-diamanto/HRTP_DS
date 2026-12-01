#pragma once
#include <cstdio>
#include <cstddef>

// Bounded NitroFS input with no payload allocation. Callers own the destination (RAM or
// a hidden VRAM layer) and publish it only after finish() succeeds.
class AssetFile {
    FILE *file_=nullptr;
    size_t size_=0,remaining_=0;
    const char *error_="";
    bool fail(const char *why) {
        error_=why;
        if(file_) {fclose(file_);file_=nullptr;}
        return false;
    }
public:
    AssetFile()=default;
    AssetFile(const AssetFile &)=delete;
    AssetFile &operator=(const AssetFile &)=delete;
    ~AssetFile() {if(file_) fclose(file_);}
    bool open(const char *path,size_t minimum,size_t maximum) {
        if(file_) return fail("Asset already open");
        error_="";size_=remaining_=0;
        file_=fopen(path,"rb");
        if(!file_) return fail("Cannot open asset");
        if(fseek(file_,0,SEEK_END)) return fail("Asset end seek failed");
        const long length=ftell(file_);
        if(length<0) return fail("Asset length read failed");
        if(minimum>maximum || size_t(length)<minimum || size_t(length)>maximum) return fail("Invalid asset size");
        if(fseek(file_,0,SEEK_SET)) return fail("Asset start seek failed");
        size_=remaining_=size_t(length);return true;
    }
    bool read(void *out,size_t bytes) {
        if(!file_) return fail("Asset not open");
        if(bytes>remaining_) return fail("Asset read exceeds size");
        if(fread(out,1,bytes,file_)!=bytes || ferror(file_)) return fail("Asset read failed");
        remaining_-=bytes;return true;
    }
    bool finish() {
        if(!file_) return fail("Asset not open");
        if(remaining_) return fail("Incomplete asset read");
        if(fgetc(file_)!=EOF || ferror(file_)) return fail("Invalid asset end/read");
        FILE *closing=file_;file_=nullptr;
        if(fclose(closing)) return fail("Asset close failed");
        return true;
    }
    size_t size() const {return size_;}
    const char *error() const {return error_;}
};
