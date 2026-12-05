#include "mima_combat_render.hpp"
#include "main/boss/mima_defeat.hpp"
#include "main/player/orb.hpp"
#include "canvas.hpp"
#include "camera.hpp"
#include "video.hpp"
#include "boss_gfx.hpp"
#include "music.hpp"
#include "player_render.hpp"
#include "orb_render.hpp"
#include "shot_render.hpp"
#include "pellet_render.hpp"
#include "backgrounds/MimaPaletteFx.h"

bool MimaCombatView::defeat(const MimaPhase1State &s)
{
    if(!active_ || defeated_ || s.phase!=3 || !s.checkpoint || s.health.hp!=0 ||
       s.darkness<0 || s.darkness>16 || s.darkness%4 ||
       s.flash_darkness<0 || s.flash_darkness>16 || s.flash_darkness%4) return false;
    // ARM7 owns the native-tick fade, independently of this blocking effect.
    // No ACK/VBlank wait, note restart or per-frame audio IPC on the render path.
    music_fade_out_nonblock();video_bomb_reset();
    MainWhiteFadeScope light;
    const u16 *colors=Mima_palette_fx[s.darkness/4][s.flash ? 1+s.flash_darkness/4 : 0];
    int center=orb_get_state().y_position+ORB_H/2;
    if(center<0) center=0;
    if(center>399) center=399;
    MimaDefeat timeline(center);MimaDefeatFrame f;
    MimaPhase1State visual=s;for(auto &laser:visual.lasers) laser={};
    MissilePool empty;
    struct Foreground {
        bool entered=false;
        ~Foreground() { if(entered) video_canvas_foreground_end(); }
    } foreground;
    bool first=true,normal=false;
    while(timeline.next(f)) {
        canvas_begin_frame();canvas_playfield_clip(false);
        if(f.phase==MD_FADE) {
            // Source page1 -> page0 removes every transient and the orb, then
            // player_put_default() draws the fixed left-facing idle cel.
            player_render_default();
            for(int slot=1;slot<48;++slot) oamSetHidden(&oamMain,slot,true);
        } else {
            if(!compose(visual,empty,colors)) return false;
            player_render_frame();shots_render_frame();orb_render_frame();orb_indicator_render();
            pellet_render_colored(colors[7]);
            // Halving the source's2px row spacing made adjacent DS rows solid.
            // Keep every second mapped line so the original alternating-row
            // appearance survives downscaling; the source timeline is unchanged.
            for(int step=0;step<f.line_steps;step+=2) {
                const int top=center-step*2,bottom=center+step*2;
                if(top>=0) canvas_hline(0,Camera::y(top),VIEW_W,colors[7]);
                if(bottom<=399) canvas_hline(0,Camera::y(bottom),VIEW_W,colors[7]);
            }
        }
        canvas_buffer_prepare();
        do { swiWaitForVBlank(); } while(REG_VCOUNT<192 || REG_VCOUNT>=200);
        if(!foreground.entered) { video_canvas_foreground_begin();foreground.entered=true; }
        if(first || (f.phase==MD_FADE && !normal)) {
            // Change from the lethal hit's dark/flash palette back to the
            // normal arena only under full native white. No RGB arithmetic or
            // four-source-pixel averaging belongs in this runtime transition.
            if(f.phase==MD_FADE) { light.set(16);normal=true;colors=Mima_palette_fx[0][0]; }
            for(int i=0;i<MIMA_BG_COLORS;++i) BG_PALETTE[i]=colors[i];
            for(int i=0;i<16;++i) SPRITE_PALETTE[i]=player_palette_[i];
        }
        oamSetHidden(&oamMain,BOSS_OAM_SLOT,true);oamSetHidden(&oamMain,BOSS_OAM_SLOT+1,true);
        oamSetHidden(&oamMain,OAM_SLOT_BOSS_ARROW,true);
        video_apply_death_shake(0,false);
        oamUpdate(&oamMain);video_stage_reveal(true);
        const int steps=f.phase==MD_FADE ? 15-f.fade_steps : f.white_steps;
        light.set((steps*16+7)/15);
        if(!canvas_buffer_present(true)) return false;
        first=false;
    }
    pending_=false;defeated_=true;
    return true;
}
