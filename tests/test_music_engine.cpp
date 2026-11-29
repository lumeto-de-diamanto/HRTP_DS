// Production sequencer behavior, not a frozen arrangement or PCM comparison.
#include "native_audio/engine.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <vector>

struct Hardware {
    bool silent=false;
    struct Voice {bool enabled=false,loop=false;uint16_t period=1,gain=0;uint64_t phase=0,end=0;};
    Voice voices[NS_SLOTS];unsigned starts=0;
    unsigned channel(unsigned slot) const {return slot;}
    bool busy(unsigned slot) const {return voices[slot].enabled;}
    void stop(unsigned slot) {voices[slot].enabled=false;}
    void stopAll() {for(auto &voice:voices) voice.enabled=false;}
    void start(unsigned slot,const NsSample &sample,uint32_t offset,uint16_t period) {
        auto &voice=voices[slot];voice.enabled=true;voice.loop=sample.flags;
        voice.phase=uint64_t(offset)<<16;voice.end=uint64_t(sample.length)<<16;voice.period=period;++starts;
    }
    void control(unsigned slot,uint16_t period,uint16_t gain,uint8_t) {voices[slot].period=period;voices[slot].gain=gain;}
    void elapse(unsigned tempo) {
        for(auto &voice:voices) if(voice.enabled && !voice.loop) {
            voice.phase+=((uint64_t(16756991)*60)<<16)/(uint64_t(voice.period)*tempo*48);
            if(voice.phase>=voice.end) voice.enabled=false;
        }
    }
};

static void exercise(const char *path)
{
    std::ifstream input(path,std::ios::binary);
    std::vector<char> blob((std::istreambuf_iterator<char>(input)),{});assert(!blob.empty());
    Hardware hardware;native_audio::Engine<Hardware> engine(hardware);
    assert(!engine.load(blob.data(),20));assert(engine.load(blob.data(),blob.size()));
    const char magic=blob[0];blob[0]='?';assert(!engine.load(blob.data(),blob.size()));blob[0]=magic;
    assert(engine.load(blob.data(),blob.size()));engine.reset();
    const unsigned ticks=engine.header->commonIntro+engine.header->commonPeriod*2+1;
    assert(ticks>0 && ticks<1000000);
    for(unsigned i=0;i<ticks;++i) {
        hardware.elapse(engine.tempo);engine.step();assert(!engine.errors && engine.tempo>0);
    }
    assert(engine.notes>0 && hardware.starts==engine.notes && engine.loops>0);
    const auto tick=engine.tick,starts=hardware.starts;
    engine.setMask(0);for(const auto &voice:hardware.voices) assert(!voice.enabled || !voice.gain);
    assert(engine.tick==tick && hardware.starts==starts);
    engine.setMask(0x7fff);assert(hardware.starts==starts);
    assert(engine.beginFadeOut());
    for(int i=0;i<254;++i) {hardware.elapse(engine.tempo);engine.step();assert(!engine.errors);}
    assert(engine.fade.finished);
    for(const auto &voice:hardware.voices) assert(!voice.enabled);
    engine.reset();assert(!engine.fade.active && !engine.tick && !engine.errors);
}

int main(int argc,char **argv)
{
    assert(argc>1);
    for(int i=1;i<argc;++i) exercise(argv[i]);
    native_audio::Clock clock;uint64_t delivered=0;
    constexpr uint32_t interrupts=100000;
    for(unsigned i=0;i<interrupts;++i) delivered+=clock.interrupt(76);
    assert(delivered==uint64_t(interrupts)*76*48*32768/clock.denominator);
    unsigned previous=0;const unsigned divider[]={1,2,4,16};
    for(unsigned gain=0;gain<=65535;++gain) {
        const unsigned bits=native_audio::hardware_gain(gain);
        const unsigned multiplier=(bits&127)==127 ? 128 : bits&127;
        const unsigned actual=multiplier*65535/(128*divider[(bits>>8)&3]);
        assert(actual>=previous && std::abs(int(actual)-int(gain/2))<=256);previous=actual;
    }
    std::puts("Music runtime: valid/malformed loading, clocks, looping, mute/resume, fade/reset and gain bounds for every packaged song passed");
}
