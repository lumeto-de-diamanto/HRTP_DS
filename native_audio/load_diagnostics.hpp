#pragma once
#include <cstddef>
#include <cstdint>

namespace native_audio {
enum class LoadFailure { None,Release,Open,SeekEnd,Tell,Size,SeekStart,Allocation,Read,Close };
inline const char *load_failure_name(LoadFailure failure) {
    switch(failure) {
    case LoadFailure::None: return "none";
    case LoadFailure::Release: return "ARM7 release/ACK";
    case LoadFailure::Open: return "file open";
    case LoadFailure::SeekEnd: return "seek end";
    case LoadFailure::Tell: return "file size";
    case LoadFailure::Size: return "size bounds";
    case LoadFailure::SeekStart: return "seek start";
    case LoadFailure::Allocation: return "aligned allocation";
    case LoadFailure::Read: return "file read";
    case LoadFailure::Close: return "file close";
    }
    return "unknown";
}
struct LoadDiagnostics {
    LoadFailure failure=LoadFailure::None;
    char path[80]{};
    int error_number=0;
    long file_bytes=-1;
    size_t read_bytes=0;
    bool stream_error=false,stream_eof=false,acknowledged=false,healthy=false,heap_available=false;
    uint32_t ack_result=0;
    uintptr_t heap_start=0,heap_end=0,heap_limit=0;
    size_t heap_used=0,heap_free=0;
};
}
