#include <nds.h>
#include <cstdio>

#include "client.hpp"
#include "music.hpp"
#include "sound_effects.hpp"

namespace {

bool initialized;
bool playing;
bool paused;
bool fading;
int loaded_track = -1;
native_audio::Client player;
const char *error_message = "";
char load_error[384];
bool effects_ready;
uint32_t dropped_effects;
bool music_enabled=true;
unsigned applied_mask=0x7fff;

// ReC98's default regular-stage filename is ST<scene>.MDT. ST6.MDT is
// byte-identical to ST0.MDT, so scene 6 intentionally reuses that sequence.
const NativeTrackId scene_tracks[] = {
    NATIVE_ST0, NATIVE_ST1, NATIVE_ST2, NATIVE_ST3,
    NATIVE_ST4, NATIVE_ST5, NATIVE_ST0,
};

bool fail(const char *message)
{
    error_message = message;
    playing = false;
    paused = false;
    fading = false;
    return false;
}

}

bool music_init()
{
    if (initialized)
        return true;
    initialized = player.init();
    if (!initialized)
        return fail("Native audio IPC initialization failed");

    return true;
}

void music_stop()
{
    if (initialized && !player.stop())
        error_message = "Native audio stop failed; buffer retained";
    playing = false;
    paused = false;
    fading = false;
}

void music_fade_out_nonblock()
{
    if (!initialized || !playing || fading) return;
    if (player.fadeOut()) fading = true;
    else error_message = "Native music fade request failed";
}

bool music_prepare_track(NativeTrackId track)
{
    if (!initialized)
        return fail("Native audio not initialized");
    if (track < 0 || track >= NATIVE_TRACK_COUNT) {
        music_stop();
        return fail("Invalid native track");
    }
    if (loaded_track != track) {
        char path[80];
        std::snprintf(path, sizeof(path), "nitro:/audio/native/%s.nsq", nativeTracks[track].id);
        loaded_track = -1;
        playing = paused = false;
        if (!player.load(path)) {
            const auto &d=player.loadDiagnostics();
            const size_t grow=d.heap_limit>d.heap_end ? d.heap_limit-d.heap_end : 0;
            std::snprintf(load_error,sizeof(load_error),
                "Native sequence/PCM load failed\n%s\nStep: %s errno %d\nSize/read: %ld/%lu B\nACK/healthy: %u/%u result %lu\nEOF/error: %u/%u\nHeap%s used/free/grow: %lu/%lu/%lu B",
                d.path,native_audio::load_failure_name(d.failure),d.error_number,d.file_bytes,(unsigned long)d.read_bytes,
                unsigned(d.acknowledged),unsigned(d.healthy),(unsigned long)d.ack_result,unsigned(d.stream_eof),unsigned(d.stream_error),
                d.heap_available ? "" : " unavailable",(unsigned long)d.heap_used,(unsigned long)d.heap_free,(unsigned long)grow);
            return fail(load_error);
        }
        loaded_track = track;
    }
    error_message="";return true;
}

bool music_play_track(NativeTrackId track)
{
    if (playing && loaded_track == track && !fading) {
        if (paused)
            music_resume();
        return playing && !paused;
    }
    if(!music_prepare_track(track)) return false;
    if (!player.play())
        return fail("ARM7 rejected native playback");
    const unsigned mask=music_enabled ? 0x7fff : 0;
    if(mask!=applied_mask) {
        if(!player.send(NS_MASK,mask)) return fail("Native music mute command failed");
        applied_mask=mask;
    }
    playing = true;
    paused = false;
    fading = false;
    error_message = "";
    return true;
}

bool music_set_enabled(bool enabled)
{
    const unsigned mask=enabled ? 0x7fff : 0;
    if(initialized && playing && mask!=applied_mask) {
        if(!player.send(NS_MASK,mask)) return fail("Native music mute command failed");
        applied_mask=mask;
    }
    music_enabled=enabled;error_message="";return true;
}

void music_play_scene(int scene)
{
    if (scene < 0 || scene >= int(sizeof(scene_tracks) / sizeof(scene_tracks[0]))) {
        music_stop();
        return;
    }
    music_play_track(scene_tracks[scene]);
}

bool music_playback_tick(unsigned &tick)
{
    if(!initialized || !playing || paused) return false;
    NsStatus status{};
    if(!player.readStatus(status) || !status.native || status.paused) return false;
    tick=status.tick;return true;
}

void music_pause()
{
    if (initialized && playing && !paused) {
        if (player.send(NS_PAUSE))
            paused = true;
        else
            error_message = "Native audio pause failed";
    }
}

void music_resume()
{
    if (initialized && playing && paused) {
        if (player.send(NS_RESUME))
            paused = false;
        else
            error_message = "Native audio resume failed";
    }
}

const char *music_error() { return error_message; }

bool sfx_init()
{
    if (effects_ready)
        return true;
    if (!initialized || !player.loadSfx("nitro:/audio/sfx.bin")) {
        error_message = "Native SFX bank load failed";
        return false;
    }
    effects_ready = true;
    return true;
}

void mdrv2_se_play(int id)
{
    if (!effects_ready || id <= 0 || id > SFX_HURRY_UP)
        return;
    if (!player.playSfx(unsigned(id)))
        ++dropped_effects; // never wait/stall the game or retry old effects later
}

void sfx_stop()
{
    if (effects_ready && !player.stopSfx())
        ++dropped_effects;
}

void sfx_stop(int id)
{
    if (effects_ready && id > 0 && id <= SFX_HURRY_UP && !player.stopSfx(unsigned(id)))
        ++dropped_effects;
}

uint32_t sfx_dropped_requests() { return dropped_effects; }
