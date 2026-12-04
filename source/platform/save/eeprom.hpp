#pragma once
#include <cstdint>

// Bus supplies bounded
// begin()/end()/transfer(byte,hold,reply); it never accesses firmware or Slot-2.
namespace score_backup {
enum class Error : uint32_t {None,Range,BusTimeout,WriteTimeout,Unavailable,Protected,Invalid,Verify};
constexpr uint32_t capacity=8192,page_size=32;
template<class Bus> class Eeprom {
    Bus &bus_;
    Error error_=Error::None;
    struct Session {
        Bus &bus;bool okay;
        explicit Session(Bus &b):bus(b),okay(b.begin()) {}
        ~Session() {bus.end();}
    };
    bool byte(uint8_t value,bool hold,uint8_t &reply) {
        if(bus_.transfer(value,hold,reply)) return true;
        error_=Error::BusTimeout;return false;
    }
    bool send(uint8_t value,bool hold) {uint8_t ignored;return byte(value,hold,ignored);}
    bool status(uint8_t &out) {
        if(!send(0x05,true) || !byte(0,false,out)) return false;
        if(out==0xff) {error_=Error::Unavailable;return false;}
        return true;
    }
    bool ready(uint8_t &out) {
        for(unsigned poll=0;poll<4096;++poll) {
            if(!status(out)) return false;
            if(!(out&1)) return true;
        }
        error_=Error::WriteTimeout;return false;
    }
    bool range(uint32_t address,uint32_t size,const void *buffer) {
        if(address>capacity || size>capacity-address || (size && !buffer)) {error_=Error::Range;return false;}
        return true;
    }
public:
    explicit Eeprom(Bus &bus):bus_(bus) {}
    Error error() const {return error_;}
    bool read(uint32_t address,uint8_t *out,uint32_t size) {
        error_=Error::None;if(!range(address,size,out)) return false;if(!size) return true;
        Session session(bus_);if(!session.okay) {error_=Error::BusTimeout;return false;}
        uint8_t state;if(!ready(state)) return false;
        if(!send(0x03,true) || !send(address>>8,true) || !send(address&255,true)) return false;
        for(uint32_t i=0;i<size;++i) if(!byte(0,i+1<size,out[i])) return false;
        return true;
    }
    bool write(uint32_t address,const uint8_t *data,uint32_t size) {
        error_=Error::None;if(!range(address,size,data)) return false;if(!size) return true;
        Session session(bus_);if(!session.okay) {error_=Error::BusTimeout;return false;}
        while(size) {
            uint8_t state;if(!ready(state)) return false;
            if(state&0x0c) {error_=Error::Protected;return false;}
            if(!send(0x06,false) || !status(state)) return false;
            if(!(state&2)) {error_=Error::Protected;return false;}
            uint32_t chunk=page_size-address%page_size;if(chunk>size) chunk=size;
            if(!send(0x02,true) || !send(address>>8,true) || !send(address&255,true)) return false;
            for(uint32_t i=0;i<chunk;++i) if(!send(data[i],i+1<chunk)) return false;
            if(!ready(state)) return false;
            address+=chunk;data+=chunk;size-=chunk;
        }
        return true;
    }
};
}
