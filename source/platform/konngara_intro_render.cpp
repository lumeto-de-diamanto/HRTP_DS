#include <nds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "konngara_intro_render.hpp"
#include "asset_file.hpp"
#include "main/boss/konngara_intro.hpp"
#include "canvas.hpp"
#include "camera.hpp"
#include "music.hpp"
#include "sound_effects.hpp"
#include "video.hpp"

namespace {
constexpr int width = 320, height = 200, page_pixels = width * height;
constexpr size_t fixed_size = 16, palette_count = 17;
constexpr size_t max_size = fixed_size + palette_count*3876*2 + page_pixels*3*2;
unsigned le16(const u8 *p) { return p[0] | (p[1] << 8); }
unsigned le32(const u8 *p) { return le16(p) | (le16(p + 2) << 16); }

class Artwork {
public:
    const u16 *palettes, *pages;
    int count;
    explicit Artwork(const u8 *data) : palettes(reinterpret_cast<const u16 *>(data + fixed_size)),
        pages(palettes + palette_count*le16(data + 10)), count(le16(data + 10)) {}

    void draw(const KonngaraIntroFrame &frame) const {
        const u16 *colors=palettes+(frame.syllable_step+1)*count;
        for (int y = 0; y < VIEW_H; ++y) {
            // Snap source scroll positions to the standard half-resolution
            // rows, retaining the centered viewport and vertical wrapping.
            const int row = (8 + y + frame.line_on_top/2) % height;
            const int page = frame.syllable_step >= 0 ? 2 : row*2 >= frame.arena_from ? 1 : 0;
            const u16 *src = pages + page * page_pixels + row * width + VIEW_MAX_LEFT / 2;
            u16 *dst = canvas_at(0, y);
            // CPU halfword writes: no cache-unsafe DMA or byte stores to VRAM.
            for (int x = 0; x < VIEW_W; ++x) dst[x] = colors[src[x]];
        }
    }
};

class IntroFade {
    const u16 control=REG_BLDCNT, amount=video_fade(), window_in=REG_WININ, window_out=REG_WINOUT;
public:
    void set(int ramp) {
        // BG2 owns the opaque intro, including the upper HUD band. Do not fade
        // the bottom screen or the gameplay layers beneath it. Only the native
        // light coefficient changes; RGB555 artwork is never shaded at runtime.
        REG_WININ=window_in|0x2020;REG_WINOUT=window_out|0x20;
        REG_BLDCNT=BLEND_FADE_BLACK|BLEND_SRC_BG2;
        video_set_fade(16-(ramp*16+7)/15);
    }
    ~IntroFade() {
        REG_BLDCNT=control;video_set_fade(amount);
        REG_WININ=window_in;REG_WINOUT=window_out;
    }
};
}

bool konngara_intro_asset_valid(const void *data, size_t size)
{
    if (!data || reinterpret_cast<uintptr_t>(data) % 2 || size < fixed_size) return false;
    const auto *bytes = static_cast<const u8 *>(data);
    if (std::memcmp(bytes, "KGI3", 4) || le16(bytes + 4) != width ||
        le16(bytes + 6) != height || le16(bytes + 8) != 3 || le32(bytes + 12) != size) return false;
    const unsigned count = le16(bytes + 10);
    if (!count || count > 3876 || size != fixed_size + palette_count*count*2 + page_pixels*3*2) return false;
    const Artwork art(bytes);
    for (unsigned i=0;i<palette_count*count;++i) if(!(art.palettes[i]&0x8000)) return false;
    for (int i = 0; i < page_pixels * 3; ++i) if (art.pages[i] >= count) return false;
    return true;
}

bool konngara_intro_play()
{
    if(g_canvas_target) return false;
    // Bound the read/allocation even for a damaged input file. Do not disturb
    // the current screen or song until all data and allocation checks pass.
    AssetFile input;
    if(!input.open("nitro:/konngara_intro.bin",fixed_size,max_size)) return false;
    const size_t size=input.size();
    u8 header[16];
    if(!input.read(header,sizeof(header)) || std::memcmp(header,"KGI3",4) || le32(header+12)!=size) return false;
    auto *data = static_cast<u8 *>(std::malloc(size));
    if (!data) return false;
    std::memcpy(data,header,sizeof(header));
    const bool loaded=input.read(data+sizeof(header),size-sizeof(header)) && input.finish();
    if (!loaded || !konngara_intro_asset_valid(data, size)) { std::free(data); return false; }
    const Artwork art(data);
    {
        CanvasForegroundScope foreground;
        canvas_playfield_clip(false);
        canvas_fill_rect(0, 0, VIEW_W, VIEW_H, 0);
        sfx_stop();
        music_stop();
        const bool playing = music_play_track(NATIVE_ALICE);
        if (!playing) {
            canvas_clear(); std::free(data); return false;
        }
        IntroFade fade;
        KonngaraIntro timeline;
        KonngaraIntroFrame frame{}, previous{KI_DONE, -1, -1, -1, -2, false};
        while (timeline.next(frame)) {
            const bool first_frame=previous.phase==KI_DONE;
            if (frame.line_on_top != previous.line_on_top || frame.arena_from != previous.arena_from ||
                frame.syllable_step != previous.syllable_step)
                art.draw(frame);
            if (frame.shake_sound) mdrv2_se_play(9);
            previous = frame;
            swiWaitForVBlank();
            fade.set(frame.ramp);
            // The outgoing stage stays black through loading and the first
            // complete opaque image. Reuse this frame's VBlank, preserving all
            // 711 source intro frames and the single ALICE start.
            if(first_frame) video_stage_reveal(true);
        }
    }
    std::free(data);
    return true;
}
