#include "score_store.hpp"
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#if defined(__NDS__) && (defined(HRTP_SAVE_EMULATOR) == defined(HRTP_SAVE_FLASHCART))
#error "Select exactly one score storage backend for the native ROM"
#endif
#include "save/journal.hpp"
#if defined(HRTP_SAVE_EMULATOR)
#include "save/native_bus.hpp"
#else
#include "save/file.hpp"
#ifdef __NDS__
#include <fat.h>
#endif
#endif

namespace {
ScoreBook book;
bool initialized=false,ready=false,pending=false;
bool stubbed=false;
bool production=false,recovered=false;
char path[2][512]{},warning[128]{};
int active=-1;
uint32_t generation=0;
// Production failures are nonmodal: preserve the registration -> Continue flow.
void notify(const char *text) {std::snprintf(warning,sizeof(warning),"%s",text);pending=!production;}
#if defined(HRTP_SAVE_EMULATOR)
score_backup::NativeBus bus;
score_backup::Eeprom<score_backup::NativeBus> device(bus);
#else
score_backup::File device;
char directories[2][512]{};
#endif
score_backup::Journal<decltype(device)> journal;
void load_image() {
    const auto state=journal.load(device,book);
    recovered=state==score_backup::Load::Recovered;
    stubbed=state==score_backup::Load::IoError || state==score_backup::Load::Corrupt;
    if(stubbed) notify(state==score_backup::Load::Corrupt ? "Damaged save preserved. Scores stay in RAM." : "Score storage unavailable. Scores stay in RAM.");
    else if(recovered) notify("Recovered score backup. Damaged banks are preserved.");
    else warning[0]=0;
}
enum class Read {Missing,Valid,Damaged,Unavailable};
int inspect_path(const char *name,struct stat *st) {
#ifdef __NDS__
    return stat(name,st); // FAT has no symlinks/hardlinks.
#else
    return lstat(name,st);
#endif
}
Read read_slot(int slot,ScoreBook &out,uint32_t &sequence) {
    struct stat st;errno=0;
    if(inspect_path(path[slot],&st)) return errno==ENOENT ? Read::Missing : Read::Unavailable;
    if(!S_ISREG(st.st_mode)) return Read::Unavailable;
#ifndef __NDS__
    if(st.st_nlink!=1) return Read::Unavailable;
#endif
    errno=0;FILE *f=std::fopen(path[slot],"rb");
    if(!f) return errno==ENOENT ? Read::Missing : Read::Unavailable;
    uint8_t data[score_file_size];
    bool valid=std::fread(data,1,sizeof(data),f)==sizeof(data);
    bool io_error=std::ferror(f);
    if(valid) {valid=std::fgetc(f)==EOF;io_error|=std::ferror(f);}
    if(std::fclose(f)) io_error=true;
    if(io_error) return Read::Unavailable;
    return valid && score_decode(data,sizeof(data),out,sequence) ? Read::Valid : Read::Damaged;
}
bool preserve(int slot) {
    ScoreBook candidate;uint32_t sequence;
    const auto state=read_slot(slot,candidate,sequence);
    if(state==Read::Missing || state==Read::Valid) return true;
    if(state==Read::Unavailable) return false;
    // Keep damaged bytes, never overwrite an existing archive. No broad paths
    // are removed and the latest verified valid slot is never written here.
    char archive[544];struct stat st;
    for(unsigned i=0;i<100;++i) {
        std::snprintf(archive,sizeof(archive),"%s.corrupt%u",path[slot],i);
        errno=0;
        if(!inspect_path(archive,&st)) continue;
        if(errno!=ENOENT || std::rename(path[slot],archive)) return false;
        return true;
    }
    return false;
}
}

ScoreBook &score_book() {if(!initialized) {book.defaults();initialized=true;}return book;}
void score_store_open(const char *rom_path) {
    production=false;recovered=false;
    book.defaults();initialized=true;ready=false;stubbed=false;active=-1;generation=0;pending=false;warning[0]=0;
    if(!rom_path || !rom_path[0] || !std::strncmp(rom_path,"nitro:",6)) {notify("No writable ROM path. Scores stay in RAM.");return;}
    for(unsigned i=0;i<2;++i) {
        const int n=std::snprintf(path[i],sizeof(path[i]),"%s.scores%u",rom_path,i);
        if(n<0 || unsigned(n)>=sizeof(path[i])) {notify("ROM path too long. Scores stay in RAM.");return;}
    }
    ready=true;
    bool damaged=false,unavailable=false;
    for(int i=0;i<2;++i) {
        ScoreBook candidate;uint32_t sequence=0;
        const auto state=read_slot(i,candidate,sequence);
        if(state==Read::Valid && (active<0 || (sequence!=generation && uint32_t(sequence-generation)<0x80000000u))) {
            book=candidate;generation=sequence;active=i;
        }
        damaged|=state==Read::Damaged;unavailable|=state==Read::Unavailable;
    }
    if(damaged) notify(active>=0 ? "Recovered score backup. Damaged data will be preserved." : "Damaged score files kept. Using starter records in RAM.");
    else if(unavailable) notify("Score storage unavailable. Scores stay in RAM.");
}
void score_store_init(const char *rom_path) {
    (void)rom_path;
    score_store_open(nullptr);production=true;stubbed=true;pending=false;
    notify("Score storage unavailable. Scores stay in RAM.");
#if defined(HRTP_SAVE_EMULATOR)
    load_image();
#elif defined(__NDS__)
    directories[0][0]=directories[1][0]=0;
    if(!fatInitDefault()) return; // NEVER fall back to physical cartridge SPI.
    const char *drive=fatGetDefaultDrive();
    if(!drive || (std::strcmp(drive,"fat:/") && std::strcmp(drive,"sd:/"))) return;
    std::snprintf(directories[0],sizeof(directories[0]),"%s_nds",drive);
    std::snprintf(directories[1],sizeof(directories[1]),"%s_nds/hrtp_ds",drive);
    char filename[512];std::snprintf(filename,sizeof(filename),"%s_nds/hrtp_ds/scores.sav",drive);
    if(!device.open(filename)) {notify("Save image unavailable or wrong size. Existing data preserved; scores stay in RAM.");return;}
    load_image();
#endif
}
bool score_store_stubbed() {return stubbed;}
const char *score_store_status() {return stubbed ? "RAM ONLY" : production && recovered ? "RECOVERED" : nullptr;}
#if defined(HRTP_HOST_TEST)
void score_store_open_image(const char *filename) {
    score_store_init(nullptr);directories[0][0]=directories[1][0]=0;
    if(device.open(filename)) load_image();
}
#endif
bool score_store_save() {
    if(production) {
        if(stubbed) return false;
#if !defined(HRTP_SAVE_EMULATOR)
        for(const auto &directory:directories) if(directory[0]) {
            struct stat st;
            if(stat(directory,&st) ? mkdir(directory,0777)!=0 : !S_ISDIR(st.st_mode)) {
                stubbed=true;notify("Cannot create save directory. New score kept in RAM.");return false;
            }
        }
#endif
        if(!journal.save(device,book)) {
            stubbed=true;notify("Score write/verification failed. Save preserved; new score kept in RAM.");return false;
        }
        recovered=false;warning[0]=0;pending=false;return true;
    }
    if(stubbed) return false; // RAM book already updated; no modal interrupts.
    if(!ready) {notify("No writable ROM path. New score kept in RAM only.");return false;}
    const int next=active==0 ? 1 : 0;
    if(!preserve(next)) {notify("Cannot preserve old score data. New score kept in RAM.");return false;}
    uint8_t data[score_file_size];score_encode(score_book(),generation+1,data);
    FILE *f=std::fopen(path[next],"wb");
    if(!f) {notify("Cannot write scores. New score kept in RAM only.");return false;}
    bool okay=std::fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(std::fflush(f) || std::ferror(f)) okay=false;
    if(std::fclose(f)) okay=false;
    ScoreBook verified;uint32_t sequence=0;
    if(!okay || read_slot(next,verified,sequence)!=Read::Valid || sequence!=generation+1) {
        notify("Score write/verification failed. New score kept in RAM.");return false;
    }
    uint8_t checked[score_file_size];score_encode(verified,sequence,checked);
    if(std::memcmp(data,checked,sizeof(data))) {notify("Score readback differs. New score kept in RAM.");return false;}
    active=next;generation=sequence;warning[0]=0;pending=false;return true;
}
const char *score_store_warning() {return warning;}
bool score_store_warning_pending() {return pending;}
void score_store_ack_warning() {pending=false;}
