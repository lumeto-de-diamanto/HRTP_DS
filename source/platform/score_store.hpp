#pragma once
#include "main/scores.hpp"

ScoreBook &score_book();
// Compile-time backend: emulator Slot-1 EEPROM or flashcart FAT. No automatic
// SPI fallback. Failures retain the in-memory book and nonmodal visible status.
void score_store_init(const char *rom_path);
// True when persistence is unavailable (including after a failed commit).
bool score_store_stubbed();
const char *score_store_status(); // null when healthy; RAM ONLY / RECOVERED
// Legacy explicit backend, retained for compatibility/failure regressions only.
void score_store_open(const char *rom_path);
#ifdef HRTP_HOST_TEST
void score_store_open_image(const char *filename);
#endif
bool score_store_save();
const char *score_store_warning();
bool score_store_warning_pending();
void score_store_ack_warning();
