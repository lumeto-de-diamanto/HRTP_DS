// Synthetic assets only: portable allocator/parser plus real ARM9 client.
#include "native_audio/sfx.hpp"
#include "native_audio/client.hpp"
#include <cassert>
#include <vector>
#include <fstream>
#include <string>
#include <unistd.h>
#include <cerrno>
#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/asan_interface.h>
#endif

static size_t fail_aligned_bytes;
static bool short_music_read;
extern "C" void *__real_memalign(size_t,size_t);
extern "C" size_t __real_fread(void *,size_t,size_t,FILE *);
extern "C" void *__wrap_memalign(size_t alignment,size_t bytes) {
    if(fail_aligned_bytes==bytes) {fail_aligned_bytes=0;errno=ENOMEM;return nullptr;}
    return __real_memalign(alignment,bytes);
}
extern "C" size_t __wrap_fread(void *out,size_t size,size_t count,FILE *file) {
    if(short_music_read && count) {short_music_read=false;const auto read=__real_fread(out,size,count-1,file);errno=EIO;return read;}
    return __real_fread(out,size,count,file);
}

struct FakeSfxHardware {
    struct Voice {
        bool enabled = false;
        const uint8_t *pcm = nullptr;
        uint32_t bytes = 0;
        uint16_t period = 0, gain = 0;
        unsigned starts = 0;
    } voices[2];
    unsigned writes = 0;
    bool busy(unsigned i) const { assert(i < 2); return voices[i].enabled; }
    void stop(unsigned i) { assert(i < 2); ++writes; voices[i].enabled = false; }
    void start(unsigned i, const uint8_t *pcm, uint32_t bytes, uint16_t period, uint16_t gain) {
        assert(i < 2); ++writes;
        auto &v = voices[i];
        v.enabled = true; v.pcm = pcm; v.bytes = bytes; v.period = period; v.gain = gain; ++v.starts;
    }
};

static std::vector<uint32_t> bank(unsigned count = 17) {
    std::vector<uint32_t> data((32 + count * 8 + count * 16) / 4);
    auto *h = reinterpret_cast<NsSfxHeader *>(data.data());
    std::memcpy(h->magic, "HRNSFX1\0", 8);
    h->version = 1; h->bytes = data.size() * 4; h->count = count;
    h->tableOffset = 32; h->period = 760; h->gain = 46079;
    auto *samples = reinterpret_cast<NsSfxSample *>(data.data() + 8);
    for (unsigned i = 0; i < count; ++i) {
        samples[i] = NsSfxSample{32 + count * 8 + i * 16, 16};
        auto *pcm = reinterpret_cast<int16_t *>(reinterpret_cast<char *>(data.data()) + samples[i].offset);
        for (unsigned j = 0; j < 8; ++j) pcm[j] = (j & 1) ? -int(i + j) : int(i + j);
    }
    return data;
}

static void portableTests() {
    FakeSfxHardware hw;
    native_audio::SfxPlayer<FakeSfxHardware> player(hw);
    assert(!player.ready() && !player.play(1) && hw.writes == 0);
    auto data = bank();
    auto *h = reinterpret_cast<NsSfxHeader *>(data.data());
    auto *samples = reinterpret_cast<NsSfxSample *>(data.data() + 8);
    const auto *base = reinterpret_cast<const uint8_t *>(data.data());
    assert(player.load(data.data(), data.size() * 4));
    assert(player.ready() && player.play(1) && player.play(9));
    assert(hw.voices[0].pcm == base + samples[0].offset);
    assert(hw.voices[1].pcm == base + samples[8].offset); // mixed layers stay one PCM/voice
    assert(hw.voices[0].bytes == 16 && hw.voices[0].period == 760 && hw.voices[0].gain == 46079);
    assert(player.play(1)); // same ID restarts existing DS voice, not a duplicate
    assert(hw.voices[0].starts == 2 && hw.voices[1].starts == 1);
    assert(player.play(17)); // 9 is now oldest
    assert(hw.voices[0].pcm == base + samples[0].offset && hw.voices[1].pcm == base + samples[16].offset);
    assert(player.play(2)); // 1 is oldest
    assert(hw.voices[0].pcm == base + samples[1].offset);
    hw.voices[1].enabled = false; // natural hardware completion
    assert(player.play(3));
    assert(hw.voices[0].pcm == base + samples[1].offset && hw.voices[1].pcm == base + samples[2].offset);
    const auto writes = hw.writes;
    assert(!player.play(18) && !player.play(0xffffffff) && hw.writes == writes);
    assert(player.play(0) && !hw.voices[0].enabled && !hw.voices[1].enabled);
    assert(player.play(9) && hw.voices[0].pcm == base + samples[8].offset);

    auto reject = [&](const void *ptr, uint32_t size) {
        const auto before = hw.writes;
        assert(!player.load(ptr, size) && player.ready() && hw.writes == before);
        // Every rejection leaves the previously valid bank usable.
        assert(player.play(9) && hw.voices[0].pcm == base + samples[8].offset);
    };
    reject(nullptr, 0);
    reject(base + 1, h->bytes - 1);
    for (unsigned size = 0; size < sizeof(NsSfxHeader); ++size) reject(base, size);
    auto malformed = [&](auto mutation) {
        auto bad = data;
        mutation(*reinterpret_cast<NsSfxHeader *>(bad.data()), reinterpret_cast<NsSfxSample *>(bad.data() + 8));
        reject(bad.data(), bad.size() * 4);
    };
    malformed([](auto &x, auto *) { x.magic[0] = 'X'; });
    malformed([](auto &x, auto *) { x.version = 2; });
    malformed([](auto &x, auto *) { --x.bytes; });
    malformed([](auto &x, auto *) { x.count = 0; });
    malformed([](auto &x, auto *) { x.count = 257; });
    malformed([](auto &x, auto *) { x.tableOffset = 0; });
    malformed([](auto &x, auto *) { x.tableOffset = 33; });
    malformed([](auto &x, auto *) { x.tableOffset = x.bytes - 4; });
    malformed([](auto &x, auto *) { x.tableOffset = 0xfffffffc; });
    malformed([](auto &x, auto *) { x.period = 0; });
    malformed([](auto &x, auto *) { x.period = 65536; });
    malformed([](auto &x, auto *) { x.gain = 65536; });
    malformed([](auto &, auto *s) { ++s[0].offset; });
    malformed([](auto &, auto *s) { s[0].offset = 0; });
    malformed([](auto &, auto *s) { s[0].offset = 32; });
    malformed([](auto &x, auto *s) { s[0].offset = x.bytes; });
    malformed([](auto &, auto *s) { s[0].offset = 0xfffffffc; });
    malformed([](auto &, auto *s) { s[0].length = 0; });
    malformed([](auto &, auto *s) { s[0].length = 12; });
    malformed([](auto &, auto *s) { s[0].length = 17; });
    malformed([](auto &, auto *s) { s[0].length = 0xfffffffc; });
    malformed([](auto &, auto *s) { s[1].offset = s[0].offset; });
    malformed([](auto &, auto *s) { s[1].offset = s[0].offset + 4; });
    malformed([](auto &, auto *s) { s[16].length += 4; });
    for (const auto count : {1u, 256u}) {
        auto replacement = bank(count);
        auto *rh = reinterpret_cast<NsSfxHeader *>(replacement.data());
        rh->gain = count == 1 ? 0 : 65535;
        rh->period = count == 1 ? 1 : 65535;
        assert(player.load(replacement.data(), replacement.size() * 4));
        assert(!hw.voices[0].enabled && !hw.voices[1].enabled);
        assert(player.play(count));
        assert(hw.voices[0].gain == rh->gain && hw.voices[0].period == rh->period);
        player.unload(); // before this local replacement goes out of scope
    }
    assert(!player.ready() && !player.play(1));
}

static void selectiveStopTests() {
    for (bool second : {false, true}) {
        FakeSfxHardware hw;
        native_audio::SfxPlayer<FakeSfxHardware> player(hw);
        assert(!player.stop(10) && !hw.writes);
        auto data = bank(); assert(player.load(data.data(), data.size() * 4));
        assert(player.play(second ? 1 : 10) && player.play(second ? 10 : 1));
        const auto other = hw.voices[!second];
        const auto writes = hw.writes;
        assert(!player.stop(0) && !player.stop(18) && !player.stop(0xffffffff));
        assert(player.stop(6) && hw.writes == writes); // absent effect is a no-op
        assert(player.stop(10) && !hw.voices[second].enabled);
        assert(hw.voices[!second].enabled && hw.voices[!second].pcm == other.pcm && hw.voices[!second].starts == other.starts);
        assert(player.stop(10) && hw.writes == writes + 1); // repeated stop is inert
        assert(player.play(6) && hw.voices[second].enabled); // freed voice is reusable
        const auto replaced = hw.writes;
        assert(player.stop(10) && hw.writes == replaced); // never stop its replacement
        player.stop();
        assert(player.play(10)); hw.voices[0].enabled = false;
        assert(player.stop(10)); // natural completion is harmless too
    }
}

static void assertFreed(const void *pointer) {
#if defined(__SANITIZE_ADDRESS__)
    assert(__asan_address_is_poisoned(pointer));
#else
    (void)pointer;
#endif
}

static void clientTests() {
    char path[] = "native-sfx-test-XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *file = fdopen(fd, "wb");
    const auto data = bank();
    assert(file && std::fwrite(data.data(), 4, data.size(), file) == data.size() && std::fclose(file) == 0);
    native_audio::Client client;
    assert(client.init());
    void *sharedAllocation = testSharedAddress;
    assert(!client.playSfx(1));
    testReply = 2;
    assert(!client.loadSfx(path) && client.healthy);
    assertFreed(testLastFlush);
    assert(!client.shared->sfxAddress && !client.shared->sfxBytes && !client.playSfx(1));
    testReply = 0;
    assert(client.loadSfx(path));
    const void *first = testLastFlush;
    assert(!(reinterpret_cast<uintptr_t>(first) & 31) && testFlushedBytes == data.size() * 4);
    assert(client.shared->sfxAddress == uint32_t(reinterpret_cast<uintptr_t>(first)));
    assert(testAck == uint32_t(NS_SFX_LOAD << 24));
    const unsigned sends = testSends[FIFO_USER_01], waits = testWaits;
    assert(client.playSfx(1) && testSfxValue == 1);
    assert(client.playSfx(9) && testSfxValue == 9);
    assert(client.stopSfx(10) && testSfxValue == (NS_SFX_STOP_ID_FLAG | 10));
    assert(!client.stopSfx(0) && !client.stopSfx(257));
    assert(client.stopSfx() && testSfxValue == 0);
    assert(testSends[FIFO_USER_01] == sends && testWaits == waits);
    assert(client.loadSfx(path));
    const void *second = testLastFlush;
    assertFreed(first); // successful replacement frees only after its ACK
    testReply = 2;
    assert(!client.loadSfx(path) && client.healthy);
    assertFreed(testLastFlush);
    assert(client.shared->sfxAddress == uint32_t(reinterpret_cast<uintptr_t>(second)));
    assert(client.shared->sfxBytes == data.size() * 4 && client.playSfx(17));
    testReply = 0; testAutoAck = false;
    assert(!client.loadSfx(path) && !client.healthy && testWaits == waits + 180);
    const void *uncertain = testLastFlush;
#if defined(__SANITIZE_ADDRESS__)
    assert(!__asan_address_is_poisoned(second) && !__asan_address_is_poisoned(uncertain));
#endif
    assert(!client.playSfx(1) && !client.loadSfx(path));
    // Test backend has no DMA: simulate shutdown to reclaim intentionally
    // retained unknown-outcome buffers and keep the sanitizer leak check useful.
    std::free(const_cast<void *>(second)); std::free(const_cast<void *>(uncertain));
    std::free(sharedAllocation);
    testAutoAck = true;

    native_audio::Client failedSend;
    assert(failedSend.init());
    sharedAllocation = testSharedAddress;
    testSendOK = false;
    const unsigned beforeWait = testWaits;
    assert(!failedSend.loadSfx(path) && !failedSend.healthy && testWaits == beforeWait);
#if defined(__SANITIZE_ADDRESS__)
    assert(!__asan_address_is_poisoned(testLastFlush));
#endif
    // Even an unsuccessful send conservatively retains a published buffer.
    std::free(const_cast<void *>(testLastFlush)); std::free(sharedAllocation);
    testSendOK = true;
    assert(unlink(path) == 0);
}

static void fadeClientTests() {
    char path[]="native-fade-test-XXXXXX";
    const int fd=mkstemp(path);assert(fd>=0);
    FILE *file=fdopen(fd,"wb");
    // This test models transport/lifetime only; ARM7 parser/real-song tests
    // separately validate music containers and fade DSP semantics.
    const auto data=bank();assert(file && std::fwrite(data.data(),4,data.size(),file)==data.size() && std::fclose(file)==0);
    native_audio::Client client;assert(client.init());void *sharedAllocation=testSharedAddress;
    assert(!client.fadeOut());assert(client.load(path));assert(!client.fadeOut());assert(client.play());
    const void *blob=client.data();const auto bytes=client.size();
    const auto generation=testAck&NS_PLAY_GENERATION_MASK;
    assert(generation && testAck>>24==NS_PLAY);
    const auto sends=testSends[FIFO_USER_01],waits=testWaits;
    testAutoAck=false;
    assert(client.fadeOut() && testFadeValue==generation);
    assert(client.fadeOut() && testFadeValue==generation);
    assert(testSends[FIFO_USER_01]==sends && testWaits==waits && client.healthy);
    assert(client.data()==blob && client.size()==bytes);
    testSendOK=false;assert(!client.fadeOut() && client.healthy && testWaits==waits);testSendOK=true;
    testAutoAck=true;assert(client.play());
    const auto next=testAck&NS_PLAY_GENERATION_MASK;assert(next && next!=generation);
    assert(client.fadeOut() && testFadeValue==next);
    assert(client.stop());const auto messages=testSends[FIFO_USER_03];
    assert(!client.fadeOut() && testSends[FIFO_USER_03]==messages);
    assert(client.data()==blob); // stop/fade never free an acknowledged loaded song
    assert(client.unload());assertFreed(blob);
    std::free(sharedAllocation);assert(unlink(path)==0);
}

static void musicLoadDiagnosticsTests() {
    using native_audio::LoadFailure;
    char path[]="native-load-test-XXXXXX";
    const int fd=mkstemp(path);assert(fd>=0);FILE *file=fdopen(fd,"wb");
    const auto data=bank();const size_t bytes=data.size()*4;
    assert(file && std::fwrite(data.data(),4,data.size(),file)==data.size() && std::fclose(file)==0);
    native_audio::Client client;assert(client.init());void *shared=testSharedAddress;
    const auto missing=std::string(path)+".missing.nsq";
    assert(!client.load(missing.c_str()));
    assert(client.loadDiagnostics().failure==LoadFailure::Open && client.loadDiagnostics().error_number==ENOENT);
    assert(client.load(path));const void *old=client.data();
    fail_aligned_bytes=bytes;assert(!client.load(path));
    const auto allocation=client.loadDiagnostics();
    assert(allocation.failure==LoadFailure::Allocation && allocation.error_number==ENOMEM && allocation.file_bytes==long(bytes) && !allocation.read_bytes);
    assert(allocation.healthy && allocation.acknowledged && !allocation.ack_result && !std::strcmp(allocation.path,path));
    assert(!client.data() && !client.size() && !client.shared->blobAddress && !client.shared->blobBytes);assertFreed(old);
    short_music_read=true;assert(!client.load(path));
    const auto read=client.loadDiagnostics();
    assert(read.failure==LoadFailure::Read && read.error_number==EIO && read.read_bytes==bytes-1 && read.file_bytes==long(bytes));
    assert(!client.data() && !client.size() && !client.shared->blobAddress);
    assert(client.load(path) && client.loadDiagnostics().failure==LoadFailure::None);
    assert(client.unload());std::free(shared);
    // Explicit rejection and unknown ACK both retain the old DMA blob; do not
    // retry unknown-outcome transport or free it until this no-DMA test ends.
    for(bool timeout:{false,true}) {
        native_audio::Client retained;assert(retained.init());shared=testSharedAddress;
        assert(retained.load(path));const auto *blob=retained.data();const auto address=retained.shared->blobAddress;
        testReply=timeout ? 0 : 7;testAutoAck=!timeout;const auto waits=testWaits;
        assert(!retained.load(path));const auto diagnostic=retained.loadDiagnostics();
        assert(diagnostic.failure==LoadFailure::Release && diagnostic.acknowledged==!timeout && diagnostic.healthy==!timeout);
        assert(diagnostic.ack_result==(timeout ? 0u : 7u) && diagnostic.file_bytes==-1 && !diagnostic.read_bytes);
        assert(retained.data()==blob && retained.size()==bytes && retained.shared->blobAddress==address && testWaits==waits+(timeout ? 180 : 0));
#if defined(__SANITIZE_ADDRESS__)
        assert(!__asan_address_is_poisoned(blob));
#endif
        std::free(const_cast<uint8_t*>(blob));std::free(shared);testReply=0;testAutoAck=true;
    }
    assert(unlink(path)==0);
    std::puts("Native music loader: real open/allocation/short-read faults identified with path/errno/size/read/ACK snapshots, published pointers cleared on safe failures, successful reset, rejected+unknown release retains DMA blob/no retry passed");
}

int main(int argc, char **argv) {
    portableTests();
    selectiveStopTests();
    clientTests();
    fadeClientTests();
    musicLoadDiagnosticsTests();
    if (argc == 2) {
        std::ifstream file(argv[1], std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
        FakeSfxHardware hw;
        native_audio::SfxPlayer<FakeSfxHardware> player(hw);
        assert(!bytes.empty() && player.load(bytes.data(), bytes.size()));
        const auto *h = reinterpret_cast<const NsSfxHeader *>(bytes.data());
        assert(h->count == 17 && h->period == 760 && h->gain == 46079);
        for (unsigned id = 1; id <= h->count; ++id) assert(player.play(id));
        assert(hw.voices[0].enabled && hw.voices[1].enabled);
        player.unload();
    }
    std::puts("Native SFX: strict parser, two voices, retrigger/oldest/completion, resident client and ACK lifetime checks passed");
}
