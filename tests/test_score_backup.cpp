// Production EEPROM protocol and score-journal behavior under portable faults.
#include <array>
#include <cassert>
#include <algorithm>
#include <cstdio>
#include "save/journal.hpp"

using namespace score_backup;
namespace {
struct Spi {
    std::array<uint8_t,capacity> memory;
    unsigned begins=0,ends=0,calls=0,programs=0,position=0,address=0,start=0;
    int fail=-1;
    uint8_t command=0;
    bool selected=false,enabled=false,available=true,protect=false,busy=false,acquire=true,deny_enable=false,busy_after_program=false;
    Spi() {memory.fill(0xff);}
    bool begin() {++begins;return acquire;}
    void end() {++ends;selected=false;}
    bool transfer(uint8_t value,bool hold,uint8_t &reply) {
        if(int(calls++)==fail) return false;
        reply=0;
        if(!selected) {
            command=value;position=0;address=0;selected=true;
            if(command==6 && !deny_enable) enabled=true;
        } else if(command==5) reply=!available ? 0xff : (enabled ? 2 : 0)|(protect ? 12 : 0)|(busy ? 1 : 0);
        else if(command==3 || command==2) {
            if(position<2) {address=(address<<8)|value;if(position==1) start=address;}
            else {
                assert(address<capacity);
                if(command==3) reply=memory[address++];
                else {
                    assert(enabled);
                    memory[address]=value;
                    // Real EEPROM wraps within a page: a missing driver split
                    // corrupts the observed image rather than passing silently.
                    address=(start&~31u)|((address+1)&31u);
                }
            }
            ++position;
        }
        if(!hold) {selected=false;if(command==2) {enabled=false;++programs;if(busy_after_program) busy=true;}}
        return true;
    }
};
struct Memory {
    std::array<uint8_t,capacity> bytes;
    int cut=-1;
    unsigned reads=0,writes=0;
    bool read_fail=false,readback_damage=false;
    Memory() {bytes.fill(0xff);}
    Error error() const {return Error::BusTimeout;}
    bool read(uint32_t at,uint8_t *out,uint32_t size) {
        ++reads;assert(at<=capacity && size<=capacity-at);
        if(read_fail) return false;
        std::copy_n(bytes.data()+at,size,out);
        if(readback_damage && writes) out[40]^=1;
        return true;
    }
    bool write(uint32_t at,const uint8_t *data,uint32_t size) {
        ++writes;assert(at<=capacity && size<=capacity-at);
        const unsigned n=cut<0 ? size : std::min(size,unsigned(cut));
        std::copy_n(data,n,bytes.data()+at);return n==size;
    }
};
ScoreBook scores(uint32_t leader) {ScoreBook b;b.defaults();b.entries[RANK_NORMAL][0].score=leader;return b;}
void protocol() {
    Spi bus;Eeprom<Spi> device(bus);
    std::array<uint8_t,capacity> data{},read{};
    for(unsigned i=0;i<capacity;++i) data[i]=uint8_t(i*37+i/32);
    assert(device.write(0,data.data(),data.size()));assert(bus.programs==capacity/page_size);
    assert(device.read(0,read.data(),read.size()) && read==data);
    for(unsigned start:{1u,30u,31u,32u,33u,capacity-35}) {
        bus.memory.fill(0xff);bus.programs=0;
        assert(device.write(start,data.data(),35));
        assert(std::equal(data.begin(),data.begin()+35,bus.memory.begin()+start));
        assert(std::all_of(bus.memory.begin(),bus.memory.begin()+start,[](auto b){return b==0xff;}));
        assert(std::all_of(bus.memory.begin()+start+35,bus.memory.end(),[](auto b){return b==0xff;}));
    }
    const auto before=bus.calls;
    assert(!device.write(capacity-1,data.data(),2) && device.error()==Error::Range);
    assert(!device.read(0,nullptr,1));assert(!device.read(~0u,read.data(),1));
    assert(device.read(capacity,nullptr,0) && device.write(capacity,nullptr,0));assert(bus.calls==before);
    for(unsigned kind=0;kind<5;++kind) {
        Spi bad;Eeprom<Spi> d(bad);
        if(kind==0) bad.available=false;
        if(kind==1) bad.protect=true;
        if(kind==2) bad.busy=true;
        if(kind==3) bad.acquire=false;
        if(kind==4) bad.deny_enable=true;
        assert(!d.write(0,data.data(),1));assert(bad.programs==0 && bad.begins==bad.ends);
        const Error expected[]={Error::Unavailable,Error::Protected,Error::WriteTimeout,Error::BusTimeout,Error::Protected};
        assert(d.error()==expected[kind]);assert(bad.calls<=8192);
    }
    Spi stuck;stuck.busy_after_program=true;Eeprom<Spi> completion(stuck);
    assert(!completion.write(31,data.data(),35) && completion.error()==Error::WriteTimeout);
    assert(stuck.programs==1 && stuck.begins==stuck.ends); // never sends the next page
    // Every transport failure releases the session and stops further traffic.
    Spi count;Eeprom<Spi> count_device(count);assert(count_device.write(31,data.data(),35));
    for(unsigned i=0;i<count.calls;++i) {
        Spi broken;broken.fail=i;Eeprom<Spi> d(broken);
        assert(!d.write(31,data.data(),35) && d.error()==Error::BusTimeout);
        assert(broken.calls==i+1 && broken.begins==broken.ends && !broken.selected);
    }
    Spi read_count;Eeprom<Spi> reader(read_count);assert(reader.read(0,read.data(),35));
    for(unsigned i=0;i<read_count.calls;++i) {
        Spi broken;broken.fail=i;Eeprom<Spi> d(broken);
        assert(!d.read(0,read.data(),35) && d.error()==Error::BusTimeout);
        assert(broken.calls==i+1 && broken.begins==broken.ends && !broken.selected);
    }
}
void journal() {
    Memory memory;Journal<Memory> j;ScoreBook book;
    assert(j.load(memory,book)==Load::Blank && memory.writes==0);
    // Rotation recovers all scores, not only the leading entry.
    for(unsigned i=1;i<=12;++i) {
        auto next=scores(1000+i*1234);next.entries[RANK_LUNATIC][3].name[0]=0x2341;
        assert(j.save(memory,next) && j.generation()==i);
        Journal<Memory> restart;ScoreBook loaded;
        assert(restart.load(memory,loaded)==Load::Loaded && restart.generation()==i);
        uint8_t a[score_file_size],b[score_file_size];score_encode(next,i,a);score_encode(loaded,i,b);
        assert(!std::memcmp(a,b,sizeof(a)));
    }
    // Every byte boundary of an interrupted write preserves the last good bank.
    Memory base;Journal<Memory> initial;assert(initial.load(base,book)==Load::Blank);
    assert(initial.save(base,scores(2234)));
    for(unsigned cut=0;cut<score_file_size;++cut) {
        Memory fault=base;fault.cut=cut;Journal<Memory> live;assert(live.load(fault,book)==Load::Loaded);
        assert(!live.save(fault,scores(3468)) && live.generation()==1);
        assert(std::equal(base.bytes.begin(),base.bytes.begin()+bank_size,fault.bytes.begin()));
        fault.cut=-1;Journal<Memory> restarted;ScoreBook recovered;
        const auto load=restarted.load(fault,recovered);assert(load==Load::Loaded || load==Load::Recovered);
        assert(restarted.generation()==1 && recovered.entries[RANK_NORMAL][0].score==2234);
        const auto damaged=fault.bytes;
        assert(restarted.save(fault,scores(4702)));
        if(load==Load::Recovered) assert(std::equal(damaged.begin()+bank_size,damaged.begin()+2*bank_size,fault.bytes.begin()+bank_size));
    }
    Memory corrupt=base;corrupt.bytes[bank_size*2+bank_size-1]=0; // erased prefix alone isn't a blank bank
    Journal<Memory> recovery;assert(recovery.load(corrupt,book)==Load::Recovered);
    const auto saved=corrupt.bytes;assert(recovery.save(corrupt,scores(3468)));
    assert(std::equal(saved.begin()+2*bank_size,saved.begin()+3*bank_size,corrupt.bytes.begin()+2*bank_size));
    Memory damaged;damaged.bytes.back()=0;Journal<Memory> refuse;
    assert(refuse.load(damaged,book)==Load::Corrupt && !refuse.save(damaged,scores(2234)) && damaged.writes==0);
    Memory io;io.read_fail=true;Journal<Memory> unavailable;
    assert(unavailable.load(io,book)==Load::IoError && !unavailable.save(io,scores(2234)) && io.writes==0);
    Memory verify=base;Journal<Memory> checked;assert(checked.load(verify,book)==Load::Loaded);
    verify.readback_damage=true;
    assert(!checked.save(verify,scores(3468)) && checked.error()==Error::Verify && checked.generation()==1);
    verify.readback_damage=false;const auto rejected=verify.bytes;
    assert(checked.save(verify,scores(4702)) && checked.generation()==2);
    assert(std::equal(rejected.begin()+bank_size,rejected.begin()+2*bank_size,verify.bytes.begin()+bank_size));
    // Also interrupt recycling an old valid bank in a full journal.
    for(unsigned cut=0;cut<score_file_size;++cut) {
        Memory fault=memory;fault.cut=cut;Journal<Memory> live;assert(live.load(fault,book)==Load::Loaded);
        assert(!live.save(fault,scores(20000)) && live.generation()==12);
        Journal<Memory> restart;const auto state=restart.load(fault,book);
        assert(state==Load::Loaded || state==Load::Recovered);
        // A recycled bank's unchanged suffix can already complete the new
        // checksummed record before the final transfer acknowledges success.
        // Either old or fully valid new data is recoverable; never a mixture.
        assert(restart.generation()==12 || restart.generation()==13);
        assert(book.entries[RANK_NORMAL][0].score==(restart.generation()==12 ? 1000+12*1234 : 20000));
    }
    Memory full;
    for(unsigned i=0;i<bank_count;++i) full.bytes[i*bank_size]=0;
    score_encode(scores(2234),9,full.bytes.data());Journal<Memory> protected_bank;
    assert(protected_bank.load(full,book)==Load::Recovered);
    assert(!protected_bank.save(full,scores(3468)) && full.writes==0);
    Memory wrap;score_encode(scores(2234),0xffffffffu,wrap.bytes.data());Journal<Memory> sequence;
    assert(sequence.load(wrap,book)==Load::Loaded && sequence.save(wrap,scores(3468)) && sequence.generation()==0);
    Journal<Memory> reboot;assert(reboot.load(wrap,book)==Load::Loaded && reboot.generation()==0 && book.entries[RANK_NORMAL][0].score==3468);
    Memory invalid;Journal<Memory> valid_only;assert(valid_only.load(invalid,book)==Load::Blank);
    book.entries[0][0].name[0]=0;assert(!valid_only.save(invalid,book) && valid_only.error()==Error::Invalid && invalid.writes==0);
}
}
int main() {protocol();journal();std::puts("Score backup: EEPROM protocol and journal fault recovery passed");}
