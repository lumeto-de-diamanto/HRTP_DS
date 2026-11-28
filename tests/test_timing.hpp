#pragma once
#include <chrono>
#include <cstdio>

// Diagnostic only: always run the case and all assertions. No cached results.
class TestTiming {
    const char *name_;
    std::chrono::steady_clock::time_point start_=std::chrono::steady_clock::now();
public:
    explicit TestTiming(const char *name):name_(name) {}
    ~TestTiming() {
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start_).count();
        if(seconds>=0.05) std::fprintf(stderr,"  case time: %s %.3fs\n",name_,seconds);
    }
};
