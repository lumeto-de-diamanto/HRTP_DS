#pragma once
#include <cassert>

inline bool test_nitrofs_available=true;
inline unsigned test_nitrofs_attempts=0;
inline void (*test_nitrofs_hook)()=nullptr;
inline bool nitroFSInit(const char *path)
{
    assert(!path);
    ++test_nitrofs_attempts;
    if(test_nitrofs_hook) test_nitrofs_hook();
    return test_nitrofs_available;
}
