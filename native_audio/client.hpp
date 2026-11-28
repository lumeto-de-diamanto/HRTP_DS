// ARM9 native playback client. The ARM7 ACK is the blob lifetime boundary.
#pragma once
#include <nds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <cerrno>
#include "format.h"
#include "load_diagnostics.hpp"

namespace native_audio {
class Client {
public:
    bool init() {
        if (shared) return healthy;
        allocation = static_cast<NsShared *>(memalign(32, (sizeof(NsShared) + 31) & ~31u));
        if (!allocation) return false;
        std::memset(allocation, 0, sizeof(NsShared));
        DC_FlushRange(allocation, sizeof(NsShared));
        shared = static_cast<volatile NsShared *>(memUncached(allocation));
        healthy = fifoSendAddress(FIFO_USER_01, allocation);
        return healthy;
    }
    bool send(unsigned op, uint32_t arg = 0) {
        lastResult = 0;
        acknowledged = false;
        if (!healthy || !shared || !fifoSendValue32(FIFO_USER_01, (op << 24) | (arg & 0xffffff))) {
            healthy = false; return false;
        }
        for (unsigned frames = 0; !fifoCheckValue32(FIFO_USER_01); ++frames) {
            if (frames >= 180) {
                // Outcome is unknown: never free/reuse the DMA buffer or accept
                // a late ACK as the response to some later command.
                healthy = false; return false;
            }
            swiWaitForVBlank();
        }
        lastResult = fifoGetValue32(FIFO_USER_01);
        acknowledged = true;
        return lastResult == 0;
    }
    bool stop() {
        if (!send(NS_RELEASE)) return false;
        playGeneration = 0;
        return true;
    }
    bool unload() {
        if (!stop()) return false;
        std::free(blob); blob = nullptr; bytes = 0;
        shared->blobAddress = 0;
        shared->blobBytes = 0;
        return true;
    }
    bool load(const char *path) {
        load_diagnostics={};std::snprintf(load_diagnostics.path,sizeof(load_diagnostics.path),"%s",path);
        auto fail=[&](LoadFailure failure,int error=0) {
            load_diagnostics.failure=failure;load_diagnostics.error_number=error;
            load_diagnostics.acknowledged=acknowledged;load_diagnostics.healthy=healthy;
            load_diagnostics.ack_result=lastResult;
#ifdef __NDS__
            const auto info=mallinfo();load_diagnostics.heap_available=true;
            load_diagnostics.heap_start=reinterpret_cast<uintptr_t>(getHeapStart());
            load_diagnostics.heap_end=reinterpret_cast<uintptr_t>(getHeapEnd());
            load_diagnostics.heap_limit=reinterpret_cast<uintptr_t>(getHeapLimit());
            load_diagnostics.heap_used=info.uordblks;load_diagnostics.heap_free=info.fordblks;
#endif
            return false;
        };
        if (!unload()) return fail(LoadFailure::Release);
        errno=0;
        FILE *file = std::fopen(path, "rb");
        if (!file) return fail(LoadFailure::Open,errno);
        auto file_fail=[&](LoadFailure failure,int error) {
            load_diagnostics.stream_error=std::ferror(file);load_diagnostics.stream_eof=std::feof(file);
            fail(failure,error);std::fclose(file);std::free(blob);blob=nullptr;return false;
        };
        errno=0;if(std::fseek(file,0,SEEK_END)) return file_fail(LoadFailure::SeekEnd,errno);
        errno=0;const long size=std::ftell(file);load_diagnostics.file_bytes=size;
        if(size<0) return file_fail(LoadFailure::Tell,errno);
        if (size < long(sizeof(NsHeader)) || size > 3 * 1024 * 1024) {
            return file_fail(LoadFailure::Size,0);
        }
        errno=0;if(std::fseek(file,0,SEEK_SET)) return file_fail(LoadFailure::SeekStart,errno);
        errno=0;
        blob = static_cast<uint8_t *>(memalign(32, size));
        if(!blob) return file_fail(LoadFailure::Allocation,errno);
        errno=0;load_diagnostics.read_bytes=std::fread(blob,1,size,file);
        if(load_diagnostics.read_bytes!=size_t(size)) return file_fail(LoadFailure::Read,errno);
        errno=0;
        const bool closed = std::fclose(file) == 0;
        if(!closed) {fail(LoadFailure::Close,errno);std::free(blob);blob=nullptr;return false;}
        bytes = size;
        DC_FlushRange(blob, bytes);
        shared->blobAddress = uint32_t(reinterpret_cast<uintptr_t>(blob));
        shared->blobBytes = bytes;
        return true;
    }
    bool play() {
        if (!blob) return false;
        nextGeneration = (nextGeneration + 1) & NS_PLAY_GENERATION_MASK;
        if (!nextGeneration) nextGeneration = 1;
        playGeneration = 0;
        if (!send(NS_PLAY, nextGeneration)) return false;
        playGeneration = nextGeneration;
        return true;
    }
    bool fadeOut() {
        return healthy && shared && blob && playGeneration &&
            fifoSendValue32(FIFO_USER_03, playGeneration);
    }
    bool loadSfx(const char *path) {
        if (!healthy || !shared) return false;
        FILE *file = std::fopen(path, "rb");
        if (!file) return false;
        const bool seekOK = std::fseek(file, 0, SEEK_END) == 0;
        const long size = seekOK ? std::ftell(file) : -1;
        std::rewind(file);
        if (size < long(sizeof(NsSfxHeader)) || size > 3 * 1024 * 1024) {
            std::fclose(file); return false;
        }
        auto *candidate = static_cast<uint8_t *>(memalign(32, size));
        const bool readOK = candidate && std::fread(candidate, 1, size, file) == unsigned(size);
        const bool closed = std::fclose(file) == 0;
        if (!readOK || !closed) { std::free(candidate); return false; }
        DC_FlushRange(candidate, size);
        shared->sfxAddress = uint32_t(reinterpret_cast<uintptr_t>(candidate));
        shared->sfxBytes = size;
        if (!send(NS_SFX_LOAD)) {
            if (acknowledged) {
                // A rejection is transactional on ARM7: it retained the old
                // acknowledged bank, never this candidate's DMA pointers.
                shared->sfxAddress = uint32_t(reinterpret_cast<uintptr_t>(sfxBlob));
                shared->sfxBytes = sfxBytes;
                std::free(candidate);
            } else {
                // Either bank may still be referenced by DMA. Keep both and
                // prohibit later commands from confusing a late ACK.
                uncertainSfx = candidate;
            }
            return false;
        }
        std::free(sfxBlob);
        sfxBlob = candidate; sfxBytes = size;
        return true;
    }
    bool playSfx(unsigned id) {
        return healthy && shared && sfxBlob && fifoSendValue32(FIFO_USER_02, id);
    }
    bool stopSfx() { return playSfx(0); }
    bool stopSfx(unsigned id) {
        return id && id <= 256 && playSfx(NS_SFX_STOP_ID_FLAG | id);
    }
    bool readStatus(NsStatus &out) const {
        if (!shared) return false;
        for (unsigned retry = 0; retry < 4; ++retry) {
            const uint32_t before = shared->status.serial;
            if (before & 1) continue;
            auto *src = reinterpret_cast<const volatile uint32_t *>(&shared->status);
            auto *dst = reinterpret_cast<uint32_t *>(&out);
            for (unsigned i = 0; i < sizeof(out) / 4; ++i) dst[i] = src[i];
            asm volatile("" ::: "memory");
            if (before == shared->status.serial) return true;
        }
        return false;
    }
    const uint8_t *data() const { return blob; }
    uint32_t size() const { return bytes; }
    const LoadDiagnostics &loadDiagnostics() const { return load_diagnostics; }
    volatile NsShared *shared = nullptr;
    bool healthy = false;
    uint32_t lastResult = 0;
private:
    NsShared *allocation = nullptr;
    uint8_t *blob = nullptr;
    uint32_t bytes = 0;
    uint8_t *sfxBlob = nullptr, *uncertainSfx = nullptr;
    uint32_t sfxBytes = 0;
    bool acknowledged = false;
    uint32_t nextGeneration = 0, playGeneration = 0;
    LoadDiagnostics load_diagnostics{};
};
} // namespace native_audio
