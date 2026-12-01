// Tests the actual gameplay music layer with a fake acknowledged ARM9 client.
#include "music.hpp"
#include "sound_effects.hpp"
#include "client.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    using namespace native_audio;
    assert(music_init());
    unsigned tick=123;
    assert(!music_playback_tick(tick) && tick==123);
    assert(sfx_init());
    assert(calls.back() == "nitro:/audio/sfx.bin");
    calls.clear();
    mdrv2_se_play(SFX_SHOT); mdrv2_se_play(SFX_PICKUP);
    assert(calls.size() == 2 && calls[0] == "sfx:1" && calls[1] == "sfx:15");
    mdrv2_se_play(0); mdrv2_se_play(18);
    assert(calls.size() == 2);
    sfx_stop(); assert(calls.back() == "sfx:stop");
    sfx_stop(SFX_ATTACK_10); assert(calls.back() == "sfx:stop:10");
    const auto count = calls.size();sfx_stop(0);sfx_stop(18);assert(calls.size() == count);
    calls.clear();
    music_play_scene(0);
    assert(calls.size() == 2 && calls[0] == "nitro:/audio/native/st0.nsq" && calls[1] == "play");
    calls.clear();
    status.native=1;status.tick=909;
    assert(music_playback_tick(tick) && tick==909 && calls.empty());
    statusOK=false;tick=123;
    assert(!music_playback_tick(tick) && tick==123 && calls.empty());statusOK=true;
    status.native=0;assert(!music_playback_tick(tick) && tick==123);status.native=1;
    status.paused=1;assert(!music_playback_tick(tick) && tick==123);status.paused=0;
    music_play_scene(0); // adjacent regular stages retain the running song
    assert(calls.empty());
    music_pause(); music_pause();
    assert(!music_playback_tick(tick) && tick==123);
    assert(calls.size() == 1 && calls[0] == std::to_string(NS_PAUSE));
    music_play_scene(0); // an idempotent play also resumes a paused scene
    assert(calls.size() == 2 && calls[1] == std::to_string(NS_RESUME));
    calls.clear(); music_fade_out_nonblock(); music_fade_out_nonblock();
    assert(calls.size()==1 && calls[0]=="fade"); // no stop/load or per-frame IPC
    music_pause(); music_resume();
    assert(calls.size()==3 && calls[1]==std::to_string(NS_PAUSE) && calls[2]==std::to_string(NS_RESUME));
    calls.clear();music_play_scene(0);
    assert(calls.size()==1 && calls[0]=="play"); // restart even when same track was fading/finished
    calls.clear();music_play_scene(0);assert(calls.empty());
    music_stop(); calls.clear(); music_play_scene(0);
    assert(calls.size() == 1 && calls[0] == "play"); // game-over restarts without reloading PCM
    calls.clear(); music_play_scene(1);
    assert(calls.size() == 2 && calls[0] == "nitro:/audio/native/st1.nsq");
    calls.clear(); music_play_scene(6);
    assert(calls.size() == 2 && calls[0] == "nitro:/audio/native/st0.nsq");
    for (int track = 0; track < NATIVE_TRACK_COUNT; ++track)
        assert(music_play_track(NativeTrackId(track)));
    assert(music_play_track(NATIVE_TENSI));music_stop();calls.clear();
    assert(music_prepare_track(NATIVE_SHUGEN));
    assert(calls.size()==1 && calls[0]=="nitro:/audio/native/shugen.nsq");
    assert(!music_playback_tick(tick)); // preloading never starts playback
    assert(music_prepare_track(NATIVE_SHUGEN) && calls.size()==1);
    assert(music_play_track(NATIVE_SHUGEN) && calls.size()==2 && calls[1]=="play");
    calls.clear();assert(music_prepare_track(NATIVE_SHUGEN) && calls.empty());
    music_stop();
    loadOK = false;
    load_diagnostics.failure=LoadFailure::Allocation;load_diagnostics.file_bytes=762260;
    std::snprintf(load_diagnostics.path,sizeof(load_diagnostics.path),"nitro:/audio/native/shugen.nsq");
    load_diagnostics.error_number=12;load_diagnostics.acknowledged=load_diagnostics.healthy=true;
    assert(!music_play_track(NATIVE_ST1));
    assert(std::strstr(music_error(),"shugen.nsq") && std::strstr(music_error(),"aligned allocation errno 12") && std::strstr(music_error(),"762260/0 B"));
    loadOK = true;
    assert(music_play_track(NATIVE_ST1));
    assert(!music_error()[0]);
    calls.clear();sendOK=false;music_fade_out_nonblock();
    assert(calls.size()==1 && calls[0]=="fade" && music_error()[0]);
    sendOK=true;music_fade_out_nonblock();assert(calls.size()==2 && calls[1]=="fade");
    calls.clear();assert(music_play_track(NATIVE_ST1));assert(calls.size()==1 && calls[0]=="play");
    sendOK = false;
    music_pause();
    assert(music_error()[0]);
    sendOK = true;
    // Muting BGM must keep the playback clock alive (Kikuri's entrance uses
    // it), preserve SFX and persist across acknowledged song replacements.
    assert(music_play_track(NATIVE_REIMU));calls.clear();
    assert(music_set_enabled(false));
    assert(calls.size()==1 && calls[0]=="mask:0");
    status.native=1;status.paused=0;status.tick=456;
    assert(music_playback_tick(tick) && tick==456);
    music_stop();calls.clear();
    assert(music_play_track(NATIVE_ST0));
    assert(calls.size()==2 && calls[1]=="play");
    calls.clear();assert(music_set_enabled(true));
    assert(calls.size()==1 && calls[0]=="mask:32767");
    music_play_scene(-1); // invalid scenes stop, not an out-of-bounds catalog read
    assert(calls.back() == "stop");
    const auto dropped = sfx_dropped_requests();
    sendOK = false; mdrv2_se_play(SFX_CARD); sfx_stop(); sfx_stop(SFX_ATTACK_10); sendOK = true;
    assert(sfx_dropped_requests() == dropped + 3);
    std::puts("Gameplay native music: all tracks, scene alias, continuity, nonblocking/idempotent fade, pause/resume, same-track full-volume restart, TENSI->SHUGEN preload without playback/reload+deferred handoff and precise failed-load diagnostics/reset passed");
}
