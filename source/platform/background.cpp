#include "background.hpp"
#include "nds/arm9/background.h"
#include <nds.h>
#include <stdio.h>

#include "backgrounds/st0.h"
#include "backgrounds/st1.h"
#include "backgrounds/st2.h"
#include "backgrounds/st3.h"
#include "backgrounds/st4.h"
#include "backgrounds/st5.h"
#include "backgrounds/st6.h"
#include "backgrounds/boss1.h"
#include "backgrounds/boss3.h"

#include "asset_file.hpp"
#include "video.hpp"
#include "camera.hpp"
static bool boss_background;
static char error[160];
const char *background_error() {return error;}

int background_scroll_x() { return camera.background_x(boss_background); }
void background_set_boss_scroll() { boss_background=true; }

static const unsigned short *const scene_palettes[7] = {
    st0_palette, st1_palette, st2_palette, st3_palette,
    st4_palette, st5_palette, st6_palette,
};

static const size_t scene_palette_sizes[7] = {
    sizeof(st0_palette), sizeof(st1_palette), sizeof(st2_palette),
    sizeof(st3_palette), sizeof(st4_palette), sizeof(st5_palette),
    sizeof(st6_palette),
};

static bool load_named_background(const char *file_name, const unsigned short *palette, size_t palette_size, bool boss) {
    error[0]=0;
    AssetFile input;
    auto fail=[&](const char *why=nullptr) {
        snprintf(error,sizeof(error),"%s\n%s",file_name,why ? why : input.error());
        bgHide(g_bg_id_background); // never display stale or partial scenery
        return false;
    };
    if(!input.open(file_name,BACKGROUND_W*VIEW_H,BACKGROUND_W*VIEW_H)) return fail();
    // Stream one row to a HIDDEN bitmap using halfword-safe CPU writes. This
    // removes the 60KiB heap staging allocation and never DMAs from DTCM.
    bgHide(g_bg_id_background);
    auto *dst = reinterpret_cast<u16 *>(bgGetGfxPtr(g_bg_id_background));
    dmaFillHalfWords(0, dst, 512 * 256);
    u8 row[BACKGROUND_W];
    for (int y = 0; y < VIEW_H; ++y) {
        if(!input.read(row,sizeof(row))) return fail();
        for (int x = 0; x < BACKGROUND_W; x += 2) {
            if(row[x]>=palette_size/2 || row[x+1]>=palette_size/2) return fail("Background palette index out of range");
            dst[(y * 512 + x) / 2] = row[x] | (row[x+1] << 8);
        }
    }
    if(!input.finish()) return fail();
    // Palette budget: backgrounds use entries 0..207 only (palette.hpp).
    // Publish palette, scroll ownership and visibility only after close succeeds.
    memcpy(BG_PALETTE, palette, palette_size);
    boss_background = boss;
    video_apply_camera();
    bgShow(g_bg_id_background);
    return true;
}

bool load_background(int scene) {
    if (scene < 0 || scene > 6)
        scene = 0;
    char file_name[32];
    snprintf(file_name, sizeof(file_name), "nitro:/st%d.bin", scene);
    return load_named_background(file_name, scene_palettes[scene], scene_palette_sizes[scene], false);
}

bool load_boss_background() {
    return load_named_background("nitro:/boss1.bin", boss1_palette, sizeof(boss1_palette), true);
}

bool load_mima_background() {
    return load_named_background("nitro:/boss3.bin",boss3_palette,sizeof(boss3_palette),true);
}
