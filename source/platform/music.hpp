#pragma once

#include "native_catalog.h"

// Native MDT-tick BGM lifecycle. All soundtrack entries are available for
// forthcoming title/boss/ending flows; current regular stages select by scene.
bool music_init();
bool music_play_track(NativeTrackId track);
// Mute only BGM voices; the sequencer clock and SFX remain live for entrances.
bool music_set_enabled(bool enabled);
// Select/load PCM without starting it; scene transitions can do large audio
// allocations while the outgoing renderer is released and before rebuilding it.
bool music_prepare_track(NativeTrackId track);
// Read-only ARM7 playback position (48 ticks/beat), with no FIFO wait or I/O.
// False if stopped/paused or a consistent status snapshot is unavailable.
bool music_playback_tick(unsigned &tick);
void music_play_scene(int scene);
void music_pause();
void music_resume();
void music_stop();
// Fire-and-forget original two-native-tick fade; no VBlank/ACK or SFX changes.
void music_fade_out_nonblock();
const char *music_error();
