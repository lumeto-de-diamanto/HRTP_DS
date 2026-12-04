#pragma once
#include "main/scores.hpp"
#include "eeprom.hpp"

namespace score_backup {
// Raw 8KiB .sav image: four independently validated 2KiB banks.
// Unused bytes are left alone. Damaged nonblank banks and the newest verified
// bank are NEVER chosen for writing. No automatic repair, erase or migration.
constexpr unsigned bank_count=4,bank_size=capacity/bank_count;
static_assert(score_file_size<bank_size,"score record must fit one bank");
enum class Load : uint32_t {Blank,Loaded,Recovered,Corrupt,IoError};
template<class Device> class Journal {
    enum class State {Blank,Valid,Damaged};
    State states_[bank_count]{};
    uint32_t generations_[bank_count]{};
    uint32_t generation_=0;
    int active_=-1;
    bool ready_=false;
    Error error_=Error::None;
    static bool newer(uint32_t a,uint32_t b) {return a!=b && uint32_t(a-b)<0x80000000u;}
public:
    uint32_t generation() const {return generation_;}
    Error error() const {return error_;}
    Load load(Device &device,ScoreBook &book) {
        book.defaults();active_=-1;generation_=0;ready_=false;error_=Error::None;
        bool damaged=false;
        for(unsigned i=0;i<bank_count;++i) {
            uint8_t data[bank_size];
            if(!device.read(i*bank_size,data,sizeof(data))) {error_=device.error();return Load::IoError;}
            bool blank=true;for(auto byte:data) blank&=byte==0xff;
            ScoreBook candidate;uint32_t sequence;
            if(blank) states_[i]=State::Blank;
            else if(score_decode(data,score_file_size,candidate,sequence)) {
                states_[i]=State::Valid;generations_[i]=sequence;
                if(active_<0 || newer(sequence,generation_)) {book=candidate;generation_=sequence;active_=i;}
            } else {states_[i]=State::Damaged;damaged=true;}
        }
        ready_=true;
        if(active_<0 && damaged) {ready_=false;error_=Error::Invalid;return Load::Corrupt;}
        if(active_<0) return Load::Blank;
        return damaged ? Load::Recovered : Load::Loaded;
    }
    bool save(Device &device,const ScoreBook &book) {
        error_=Error::None;if(!ready_) {error_=Error::Unavailable;return false;}
        int next=-1;
        for(unsigned i=0;i<bank_count;++i) if(states_[i]==State::Blank) {next=i;break;}
        if(next<0) for(unsigned i=0;i<bank_count;++i)
            if(states_[i]==State::Valid && int(i)!=active_ && (next<0 || newer(generations_[next],generations_[i]))) next=i;
        if(next<0) {error_=Error::Protected;return false;}
        uint8_t encoded[score_file_size],checked[score_file_size];
        score_encode(book,generation_+1,encoded);
        ScoreBook valid;uint32_t sequence;
        if(!score_decode(encoded,sizeof(encoded),valid,sequence)) {error_=Error::Invalid;return false;}
        // Treat any interrupted/failed attempt as occupied until reloaded.
        states_[next]=State::Damaged;
        if(!device.write(next*bank_size,encoded,sizeof(encoded)) || !device.read(next*bank_size,checked,sizeof(checked))) {
            error_=device.error();return false;
        }
        if(std::memcmp(encoded,checked,sizeof(encoded)) || !score_decode(checked,sizeof(checked),valid,sequence)) {
            error_=Error::Verify;return false;
        }
        states_[next]=State::Valid;generations_[next]=sequence;generation_=sequence;active_=next;return true;
    }
};
}
