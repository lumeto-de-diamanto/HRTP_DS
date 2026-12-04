#pragma once
#include <cstddef>
#include "main/verdict.hpp"

// Owns both screens through a skippable reveal and fresh acknowledgment.
// Uses only the exclusive fixed scene workspace and main/sub bitmap VRAM.
bool verdict_run(const VerdictRun &run,unsigned family,bool keep_visible=false);
const char *verdict_error();
bool verdict_art_asset_valid(const void *data,size_t size);
