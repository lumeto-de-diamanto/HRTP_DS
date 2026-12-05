#pragma once
#include <stddef.h>

// Validation does not mutate video/audio state. Borrowed input must be aligned
// to a halfword (the file loader's heap buffer is suitably aligned).
bool konngara_intro_asset_valid(const void *data, size_t size);

// Actual Stage20 entrance: source timing with no final clear.
// Downsampling and syllable colors are baked; black-in uses native BG2 light.
// ALICE continues into combat; caller keeps a foreground mask through the first
// coherent combat presentation so the final intro image cannot expose old BG3.
bool konngara_intro_play();
