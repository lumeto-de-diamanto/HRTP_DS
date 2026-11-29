#pragma once
#include <cassert>

inline bool test_nitrofs_available=true;
inline unsigned test_nitrofs_attempts=0;
inline bool nitroFSInit(const char *path)
{
    assert(!path);
    ++test_nitrofs_attempts;
    return test_nitrofs_available;
}
