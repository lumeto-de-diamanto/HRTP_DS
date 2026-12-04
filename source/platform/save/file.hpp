#pragma once
#include "eeprom.hpp"
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>

namespace score_backup {
// Fixed-size raw image; no truncation, replacement, repair or legacy migration.
// Missing images stay virtual/erased until the first explicit score commit.
class File {
    char path_[512]{};
    bool missing_=true,ready_=false;
    Error error_=Error::None;
    bool fail(Error error=Error::Unavailable) {error_=error;return false;}
    bool inspect(bool &missing) {
        struct stat st;errno=0;
#ifdef __NDS__
        const int result=stat(path_,&st);
#else
        const int result=lstat(path_,&st);
#endif
        if(result) {missing=errno==ENOENT;return missing || fail();}
        missing=false;
        if(!S_ISREG(st.st_mode)) return fail();
#ifndef __NDS__
        if(st.st_nlink!=1) return fail();
#endif
        return st.st_size==capacity || fail(Error::Invalid);
    }
    bool finish(FILE *f,bool okay,bool writing=false) {
        if(writing && (std::fflush(f) || std::ferror(f))) okay=false;
        if(std::fclose(f)) okay=false;
        return okay || fail();
    }
public:
    Error error() const {return error_;}
    bool open(const char *path) {
        ready_=false;missing_=true;error_=Error::None;path_[0]=0;
        if(!path || !path[0] || !std::strncmp(path,"nitro:",6) || std::strlen(path)>=sizeof(path_)) return fail();
        std::strcpy(path_,path);
        if(!inspect(missing_)) return false;
        ready_=true;return true;
    }
    bool read(uint32_t address,uint8_t *out,uint32_t size) {
        error_=Error::None;
        if(!ready_) return fail();
        if(address>capacity || size>capacity-address || (size && !out)) return fail(Error::Range);
        if(!size) return true;
        bool missing;
        if(!inspect(missing) || missing!=missing_) return fail();
        if(missing) {if(size) std::memset(out,0xff,size);return true;}
        FILE *f=std::fopen(path_,"rb");if(!f) return fail();
        const bool okay=!std::fseek(f,address,SEEK_SET) && std::fread(out,1,size,f)==size && !std::ferror(f);
        return finish(f,okay);
    }
    bool write(uint32_t address,const uint8_t *data,uint32_t size) {
        error_=Error::None;
        if(!ready_) return fail();
        if(address>capacity || size>capacity-address || (size && !data)) return fail(Error::Range);
        if(!size) return true;
        bool missing;
        if(!inspect(missing) || missing!=missing_) return fail();
        if(missing_) {
            // Exclusive create: never truncate an image that appeared since
            // load. An incomplete creation is preserved and refused next boot.
            FILE *f=std::fopen(path_,"wbx");if(!f) return fail();
            uint8_t erased[256];std::memset(erased,0xff,sizeof(erased));bool okay=true;
            for(unsigned i=0;i<capacity/sizeof(erased) && okay;++i) okay=std::fwrite(erased,1,sizeof(erased),f)==sizeof(erased);
            missing_=false;
            if(!finish(f,okay,true)) {ready_=false;return false;}
        }
        if(!inspect(missing) || missing) return fail();
        FILE *f=std::fopen(path_,"r+b");if(!f) return fail();
        const bool okay=!std::fseek(f,address,SEEK_SET) && std::fwrite(data,1,size,f)==size;
        return finish(f,okay,true);
    }
};
}
