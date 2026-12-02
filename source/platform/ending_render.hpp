#pragma once
#include <cstddef>
#include "main/ending.hpp"

// Owns both displays until a fresh A/B/START/touch acknowledgment. Caller must
// retire gameplay renderers first. Reuses fixed scene RAM and resident OAM;
// no artwork heap/OBJ allocation or gameplay update occurs during playback.
bool ending_run(EndingRoute route,bool good);
const char *ending_error();
bool ending_art_asset_valid(const void *data,size_t size);
