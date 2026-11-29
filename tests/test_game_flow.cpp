// Real game/controller/render code on a register model. No image/audio goldens.
#include <nds.h>
#include <filesystem.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <type_traits>
#include <vector>
#include "heap_probe.hpp"
#include "music.hpp"
#include "sound_effects.hpp"
#include "mima_render.hpp"
#include "video.hpp"
#include "canvas.hpp"
#include "main/startup_logo.hpp"

std::vector<int> test_effects;
void mdrv2_se_play(int id) { test_effects.push_back(id); }
void sfx_stop(int) {}
void sfx_stop() {}
static bool playing,paused;
static NativeTrackId active_track=NATIVE_ST0;
static unsigned music_origin;
static bool model_music_heap;
static void *music_heap;
bool music_init() { return true; }
bool music_prepare_track(NativeTrackId track) {
    if(model_music_heap && (!music_heap || track!=active_track)) {
        test_heap_release(music_heap);music_heap=nullptr;
        if(track==NATIVE_TENSI || track==NATIVE_SHUGEN) {
            if(track==NATIVE_SHUGEN) {
                // Model slow file/IPC work: the complete transition image,
                // including the masked HUD, must survive until the safe commit.
                assert((REG_WININ&0x1515)==0x0404);
                for(int i=0;i<256*192;++i) assert(BG_BMP_RAM(CANVAS_BMP_BLOCK)[i]&0x8000);
                swiWaitForVBlank();REG_VCOUNT=260;
            }
            std::ifstream file(track==NATIVE_TENSI ? "nitro:/audio/native/tensi.nsq" :
                "nitro:/audio/native/shugen.nsq",std::ios::binary|std::ios::ate);
            assert(file && file.tellg()>0);
            music_heap=test_heap_reserve(size_t(file.tellg()));
            if(!music_heap) {
                std::fprintf(stderr,"PCM allocation failed for %s: %zu resident bytes, %zu requested, %zu heap budget\n",
                    track==NATIVE_TENSI ? "TENSI" : "SHUGEN",test_heap_bytes,size_t(file.tellg()),test_heap_limit);
                playing=paused=false;return false;
            }
        }
        active_track=track;playing=paused=false;
    }
    return true;
}
bool music_play_track(NativeTrackId track) {
    if(!music_prepare_track(track)) return false;
    if(!playing || track!=active_track) music_origin=test_vblank_count;
    active_track=track;playing=true;paused=false;return true;
}
bool music_playback_tick(unsigned &tick) {
    if(!playing || paused) return false;
    tick=(test_vblank_count-music_origin)*100;return true;
}
void music_play_scene(int) { music_play_track(NATIVE_ST0); }
void music_pause() { paused=true; }
void music_resume() { paused=false; }
void music_stop() { playing=paused=false; }
void music_fade_out_nonblock() {}
const char *music_error() { return ""; }

#define HRTP_GAME_FLOW_TEST
#include "../source/main.cpp"
extern PlayerState player;
extern bool invincible;
#include "test_player_transitions.cpp"

static void startup_filesystem_flow()
{
    const auto modes=test_video_mode_changes,attempts=test_nitrofs_attempts;
    const auto ticks=test_vblank_count,heap=test_heap_attempts,objects=test_obj_attempts;
    assert(startup_filesystem_init());
    assert(test_nitrofs_attempts==attempts+1 && test_video_mode_changes==modes);
    assert(test_vblank_count==ticks);

    // No mounted resource directory and no available heap: the complete screen
    // must still be visible, and only START may release the caller.
    assert(std::rename("nitro:","nitro-unmounted")==0);
    test_nitrofs_available=false;test_heap_fail_after=0;test_file_read_limit=0;
    static size_t first_tick;
    first_tick=test_vblank_count;
    test_vblank_hook=[](){
        const auto elapsed=test_vblank_count-first_tick;
        assert(elapsed<=4);
        assert(test_main_on_top && test_vram_a_mode==VRAM_A_MAIN_BG_0x06000000);
        assert(test_vram_c_mode==VRAM_C_SUB_BG);
        assert(test_bgs[2].type==BgType_Bmp16 && test_bgs[6].type==BgType_Bmp16);
        assert(test_bgs[2].size==BgSize_B16_256x256 && test_bgs[6].size==BgSize_B16_256x256);
        // Visible illustration and readable text through the final prompt;
        // check occupied regions/bounds, never a reference bitmap or hash.
        int artwork=0,text=0,prompt=0;
        bool bottom_ink=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) {
            if(BG_BMP_RAM(0)[y*256+x]!=0x8000) {
                ++artwork;bottom_ink|=y==191;
                assert(x>=8 && x<248 && y>=8);
            }
            if(BG_BMP_RAM_SUB(0)[y*256+x]!=0x8000) {
                ++text;prompt+=y>=152;
                assert(x>=8 && x<248 && y>=8 && y<184);
            }
        }
        assert(artwork && bottom_ink && text && prompt);
        if(elapsed>=2) assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
        test_keys_down=elapsed==4 ? KEY_START : KEY_A|KEY_B|KEY_SELECT|KEY_X|KEY_Y;
    };
    assert(!startup_filesystem_init());
    test_vblank_hook=nullptr;test_keys_down=0;
    assert(test_vblank_count-first_tick==4 && test_nitrofs_attempts==attempts+2);
    assert(test_heap_attempts==heap && test_obj_attempts==objects && test_file_read_limit==0);
    test_file_read_limit=size_t(-1);test_heap_fail_after=-1;test_nitrofs_available=true;
    assert(std::rename("nitro-unmounted","nitro:")==0);
}

static void startup_logo_flow()
{
    const auto wrapped=StartupLogoAnimation::display_point({639,398},{3,2},true,true);
    const auto backward=StartupLogoAnimation::display_point({3,2},{639,398},true,true);
    const auto exact=StartupLogoAnimation::display_point({639,398},{3,2},false,true);
    const auto halfway=StartupLogoAnimation::display_point({128,320},{120,328},true);
    assert(wrapped.x==2 && wrapped.y==0 && backward.x==2 && backward.y==0);
    assert(exact.x==6 && exact.y==4 && halfway.x==248 && halfway.y==648);
    const auto heap=test_heap_attempts,objects=test_obj_attempts;
    const auto random=irand_state();
    const auto sounds=test_effects.size();
    static size_t origin;
    static int commits,last_page;
    static bool full_brightness,left_edge,right_edge;
    static bool partial_brightness;
    static bool alpha_full,alpha_in,alpha_out,alpha_gone,text_seen;
    static u16 first_logo_inks;
    static u16 last_brightness;
    origin=test_vblank_count;commits=0;last_page=-1;full_brightness=left_edge=right_edge=false;
    partial_brightness=false;last_brightness=0;
    alpha_full=alpha_in=alpha_out=alpha_gone=text_seen=false;first_logo_inks=0;
    test_bg_update_hook=[](){
        assert(REG_MASTER_BRIGHT_SUB==REG_MASTER_BRIGHT);
        const auto *page=static_cast<const u16*>(bgGetGfxPtr(2));
        bool ink=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) if(page[y*256+x]) {
            assert(y>=39 && y<153);
            ink|=(page[y*256+x]&0x7fff)!=0;
            if(page[y*256+x]&0x7fff) {left_edge|=x==0;right_edge|=x==255;}
        }
        if(!ink) return; // setup/cleanup publish black, not an animation step
        assert(test_bgs[2].map==0 || test_bgs[2].map==8);
        assert(test_vram_d_mode==VRAM_D_MAIN_BG_0x06040000);
        assert(test_bgs[3].visible && test_bgs[3].type==BgType_Bmp8 && test_bgs[3].size==BgSize_B8_256x256);
        assert(test_bgs[3].map==16+(test_bgs[2].map/8)*4);
        assert(test_bgs[3].priority<test_bgs[2].priority);
        assert(REG_BLDCNT==(BLEND_ALPHA|BLEND_SRC_BG3|BLEND_DST_BG2) && !REG_BLDCNT_SUB);
        const int opacity=REG_BLDALPHA&31,background_weight=(REG_BLDALPHA>>8)&31;
        assert(opacity<=16 && background_weight==16-opacity);
        const auto *letters=static_cast<const u8*>(bgGetGfxPtr(3));
        bool logo_ink=false;
        u16 logo_inks=0;
        for(int y=0;y<256;++y) for(int x=0;x<256;++x) if(letters[y*256+x]) {
            assert(letters[y*256+x]<16 && y>=88 && y<104);
            logo_ink=true;logo_inks|=u16(1)<<letters[y*256+x];
        }
        if(logo_ink && opacity>0 && !alpha_full) {
            if(!first_logo_inks) first_logo_inks=logo_inks;
            // Native alpha must reveal the SAME ink through the fade-in,
            // not quietly combine the ramp with the old darkened cels.
            assert(logo_inks==first_logo_inks);
        }
        if(logo_ink && opacity>0 && opacity<16 && !REG_MASTER_BRIGHT) {
            if(alpha_full) alpha_out=true;else alpha_in=true;
        }
        text_seen|=logo_ink && opacity>0;
        alpha_full|=logo_ink && opacity==16;
        alpha_gone|=text_seen && opacity==0 && !REG_MASTER_BRIGHT;
        assert(test_bgs[2].map!=last_page);last_page=test_bgs[2].map;
        ++commits;assert(test_vblank_count-origin==size_t(commits));
        assert(REG_VCOUNT>=192 && REG_VCOUNT<263);
        assert(!BG_PALETTE_SUB[0]);
        bool original_credit=false,port_credit=false;
        for(int y=0;y<192;++y) for(int x=0;x<256;++x) if(BG_BMP_RAM_SUB(0)[y*256+x]) {
            assert(x>=8 && x<248 && y>=28 && y<164);
            original_credit|=y<96;port_credit|=y>=96;
        }
        assert(original_credit && port_credit);
        full_brightness|=REG_MASTER_BRIGHT==0;
        partial_brightness|=(REG_MASTER_BRIGHT&31)>0 && (REG_MASTER_BRIGHT&31)<16;
        last_brightness=REG_MASTER_BRIGHT;
    };
    startup_logo_play(1234);
    test_bg_update_hook=nullptr;
    assert(commits==462 && test_vblank_count-origin==462 && full_brightness && left_edge && right_edge);
    assert(partial_brightness && last_brightness==((2<<14)|16));
    assert(alpha_in && alpha_full && alpha_out && alpha_gone);
    assert(!REG_MASTER_BRIGHT && !REG_MASTER_BRIGHT_SUB);
    assert(!REG_BLDCNT && !REG_BLDALPHA && !test_bgs[3].visible);
    for(int page:{0,8}) for(int i=0;i<256*256;++i) assert(!BG_BMP_RAM(page)[i]);
    for(int i=0;i<256*256;++i) assert(!BG_BMP_RAM_SUB(0)[i]);
    for(int i=0;i<128*1024/2;++i) assert(!BG_BMP_RAM(16)[i]);
    for(unsigned button:{KEY_A,KEY_B,KEY_X,KEY_Y,KEY_START,KEY_SELECT,KEY_L,KEY_R,
                         KEY_UP,KEY_DOWN,KEY_LEFT,KEY_RIGHT}) {
        origin=test_vblank_count;commits=0;
        test_bg_update_hook=[](){
            const auto *page=static_cast<const u16*>(bgGetGfxPtr(2));
            for(int i=0;i<256*192;++i) if(page[i]&0x7fff) {++commits;break;}
        };
        static unsigned skip_button;skip_button=button;
        test_vblank_hook=[](){
            assert(REG_MASTER_BRIGHT_SUB==REG_MASTER_BRIGHT);
            test_keys_held=test_vblank_count-origin<5 ? skip_button : 0;
        };
        startup_logo_play(1234);test_vblank_hook=nullptr;test_bg_update_hook=nullptr;
        assert(test_vblank_count-origin==5 && !test_keys_held && commits==1);
        assert(!REG_BLDCNT && !REG_BLDALPHA && !test_bgs[3].visible);
    }
    const auto after_random=irand_state();
    assert(test_heap_attempts==heap && test_obj_attempts==objects);
    assert(!std::memcmp(&random,&after_random,sizeof(random)));
    assert(test_effects.size()==sounds);
    std::puts("Startup: timed silent ZUN Soft sequence, full-width double-buffered animation/native fades, bottom credits, all-button skip/release, cleanup and no heap/OAM/game RNG changes passed");
}

static void input_and_miss_flow()
{
    start_new_game();
    const auto before=orb_get_state();const auto timer=stage_timer;
    gameplay_tick(0,0);
    assert(wait_for_shot && !frame && stage_timer==timer);
    assert(orb_get_state().x_position==before.x_position && orb_get_state().y_position==before.y_position);
    gameplay_tick(KEY_B,KEY_B);assert(!wait_for_shot && frame==1);
    const auto frozen_frame=frame,frozen_timer=stage_timer;
    const auto frozen_player=player_get_state();
    test_vblank_hook=[](){test_keys_down=KEY_B;};
    assert(!pause_menu_run());test_vblank_hook=nullptr;test_keys_down=0;
    assert(frame==frozen_frame && stage_timer==frozen_timer);
    assert(player_get_state().x_position==frozen_player.x_position);
    lives=3;stage_timer=100;player_is_hit=true;invincible=false;
    gameplay_tick(0,0);
    assert(lives==2 && !player_is_hit && player_is_invincible() && stage_timer>=300);
    stage_score=399999;score_extends.reset();lives=3;
    assert(!score_extend_update());++stage_score;
    assert(score_extend_update() && lives==4 && !score_extend_update());
    stage_load(0,1,false,true);assert(stage_score==400000 && lives==4);
    assert(stage_navigate(KEY_SELECT,KEY_RIGHT) && current_stage==2);
    check_player_transitions();
}

static void visible_title_mask()
{
    if(test_bgs[g_bg_id_canvas].sy!=32) return;
    const int x=test_bgs[g_bg_id_canvas].x;
    bool window=false,mask=false;
    for(int y=0;y<24;++y) for(int col=0;col<32;++col) {
        const u16 pixel=*canvas_at(x+col,CANVAS_H+y);
        window|=pixel==0;mask|=pixel!=0;
    }
    assert(window && mask);
}

static void intro_continuity()
{
    start_new_game();
    static int holds,commits;
    holds=commits=0;
    test_bg_update_hook=[](){
        if(test_bgs[g_bg_id_canvas].sy!=32) return;
        // A completed mask must already contain a window onto scenery. This
        // catches an intervening all-black frame without freezing glyph art.
        visible_title_mask();++commits;
    };
    // Observe between clear/put operations too, not only the completed frame:
    // preparing the NEXT glyph must never blank the CURRENT visible window.
    test_dma_fill_hook=visible_title_mask;
    test_vblank_hook=[](){
        if(test_bgs[g_bg_id_canvas].sy==32) {
            visible_title_mask();
            assert(test_bgs[g_bg_id_background].visible);
            assert(++holds<=48);
        } else if(holds==48) {
            // The black boss banner must hide scenery before retiring the
            // last kanji mask, not flash a complete old background in between.
            assert(!test_bgs[g_bg_id_background].visible);
        }
    };
    stage_entrance_animate(15,true,true);
    test_vblank_hook=nullptr;test_bg_update_hook=nullptr;test_dma_fill_hook=nullptr;
    assert(holds==48 && commits>=6);
    assert(REG_WININ==0x1919 && !g_canvas_target);
    start_new_game();
}

static void sariel_hud_handoff()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count;
    static int seen,hud_commits;
    static u16 strip[256*UPPER_HUD_H];
    seen=hud_commits=0;
    test_oam_update_hook=[](){
        if(seen<761 || (REG_WININ&0x0404)==0x0404) return;
        assert(sariel_view.work().background_bytes>0 && test_bgs[3].visible);
        assert(REG_WININ==0x1919 && REG_VCOUNT>=192 && REG_VCOUNT<263);
        ++hud_commits;
    };
    test_vblank_hook=[](){
        if(current_scene!=5 || current_stage!=4 || !playing || active_track!=NATIVE_TENSI) return;
        assert(++seen<800 && !sariel.state().frame && !frame);
        if(seen==761) {
            std::copy(BG_BMP_RAM(CANVAS_BMP_BLOCK),BG_BMP_RAM(CANVAS_BMP_BLOCK)+256*UPPER_HUD_H,strip);
            REG_VCOUNT=260;
        } else if(seen>=762) {
            assert((REG_WININ&0x0404)==0x0404 && !test_bgs[3].visible && !hud_commits);
            // Targeted regression exception: keep the CURRENT intro strip
            // intact until combat can publish; no saved frame/golden image.
            assert(std::equal(std::begin(strip),std::end(strip),BG_BMP_RAM(CANVAS_BMP_BLOCK)));
            if(seen==762) REG_VCOUNT=205;
        }
    };
    stage_load(5,4);test_vblank_hook=nullptr;test_oam_update_hook=nullptr;
    assert(seen==763 && hud_commits==1 && REG_WININ==0x1919);
    assert(!sariel.state().checkpoint && sariel.state().health.hp>0);
    stage_load(0,0);
    assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks);
}

static void boss_scene_lifetimes()
{
    start_new_game();const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    for(int scene:{0,1,2,3,4,5,6}) {
        stage_load(scene,4);invincible=true;orb_set_position(10000,10000);
        for(int tick=0;tick<3;++tick) gameplay_tick(0,0);
        const auto f=frame,timer=stage_timer;
        test_vblank_hook=[](){test_keys_down=KEY_B;};
        assert(!pause_menu_run());test_vblank_hook=nullptr;test_keys_down=0;
        assert(frame==f && stage_timer==timer);
        stage_load(0,0);
        assert(!g_canvas_target && test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
}

static void sariel_form_change_lifetimes()
{
    start_new_game();
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    // Include actual packaged PCM sizes, unlike the ordinary no-allocation
    // music fake. Both forms must work under a DS-sized shared heap budget.
    model_music_heap=true;test_heap_limit=heap+2100000;
    size_t second_form_heap=0,second_form_blocks=0;
    for(int arena=0;arena<4;++arena) {
        stage_load(5,4);
        const auto first_form_heap=test_heap_bytes;
        auto &s=const_cast<SarielOpeningState&>(sariel.state());
        s.arena=arena;s.phase=arena*2+1;s.checkpoint=false;s.health.hp=0;
        gameplay_tick(0,0); // real lethal checkpoint -> movie/music -> form2
        assert(s.phase==100 && !s.checkpoint && active_track==NATIVE_SHUGEN && playing);
        assert(test_heap_bytes+300000<first_form_heap);
        if(arena) assert(test_heap_bytes==second_form_heap && test_heap_count==second_form_blocks);
        second_form_heap=test_heap_bytes;second_form_blocks=test_heap_count;
        assert(test_bgs[3].type==BgType_Bmp8 && REG_WININ==0x1919);
        for(int tick=0;tick<3;++tick) gameplay_tick(0,0);
        if(arena==3) {
            s.health.hp=0;gameplay_tick(0,0);
            assert(s.phase==101 && jigoku_cleared);
        }
        // The next iteration retries Sariel DIRECTLY, still holding SHUGEN.
        // Its preloaded TENSI must replace that PCM before new artwork loads.
    }
    stage_load(0,0);
    assert(!g_canvas_target && !music_heap);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    // Allocation and short-read failures must release a candidate cache and
    // allow a later load or normal stage cleanup without dangling ownership.
    for(bool allocation:{true,false}) {
        stage_load(5,4);
        auto &s=const_cast<SarielOpeningState&>(sariel.state());
        s.phase=99;s.checkpoint=true;s.health.hp=0;
        assert(sariel_view.form_change(s));sariel.start_form2();
        const auto before=test_heap_bytes,count=test_heap_count;
        if(allocation) test_heap_fail_after=0;else test_file_read_limit=0;
        assert(!sariel_view.enable_form2());
        test_heap_fail_after=-1;test_file_read_limit=size_t(-1);
        assert(sariel_view.asset_diagnostics().failure==
            (allocation ? SarielAssetFailure::Allocation : SarielAssetFailure::Read));
        assert(test_heap_bytes==before && test_heap_count==count);
        assert(sariel_view.enable_form2());render_frame();
        stage_load(0,0);
        assert(!g_canvas_target && !music_heap);
        assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    }
    // A failed music allocation happens AFTER retiring the old art. Cleanup
    // must not try to restore its freed scratch or free its buffers twice.
    stage_load(5,4);
    auto &s=const_cast<SarielOpeningState&>(sariel.state());
    s.phase=99;s.checkpoint=true;s.health.hp=0;
    test_heap_fail_after=0;assert(!sariel_view.form_change(s));test_heap_fail_after=-1;
    assert(!std::strcmp(sariel_view.error(),"Cannot start second-form music"));
    stage_load(0,0);
    assert(!g_canvas_target && !music_heap);
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    test_heap_limit=size_t(-1);model_music_heap=false;
    std::puts("Sariel memory: four-arena lethal handoffs/retries with resident PCM under 2.1MB, hidden staging through slow audio, compact form2/defeat and allocation/read/music failure cleanup passed");
}

template<class Boss> static void complete_controller()
{
    player_initialize();invincible=true;orb_set_position(10000,10000);shots_initialize();
    Boss boss;boss.reset_full();bool done=false;
    for(int tick=0;tick<30000 && !done;++tick) {
        Pellets.init();boss.update(tick>500 && tick%100==0);
        const auto &state=boss.state();
        assert(state.health.hp>=0 && state.health.hp<=state.health.total);
        if constexpr(std::is_same_v<Boss,SarielOpening>) {
            if(state.checkpoint && state.phase==99) {assert(!state.health.hp);boss.start_form2();continue;}
        }
        if(state.checkpoint) {assert(!state.health.hp);done=true;}
    }
    assert(done);
    const auto phase=boss.state().phase,frame=boss.state().frame,score=stage_score;
    boss.update(true);
    assert(!boss.state().health.hp && boss.state().phase==phase && boss.state().frame==frame && stage_score==score);
}

static void missile_behavior()
{
    player_initialize();invincible=true;MissilePool missiles;
    for(int i=0;i<MISSILE_COUNT;++i) assert(missiles.add(100,100,0,0));
    assert(!missiles.add(100,100,0,0) && missiles.alive_count()==MISSILE_COUNT);
    missiles.reset();assert(!missiles.alive_count());
    assert(missiles.add(100,100,0.25,-0.5));
    for(unsigned tick=0;tick<4;++tick) {
        assert(!missiles.update(tick));
        assert(missiles.at(0).x==1600+int(tick+1)*4 && missiles.at(0).y==1600-int(tick+1)*8);
    }
    for(int dx:{-8,-7,23,24}) {
        missiles.reset();invincible=false;
        assert(missiles.add(player_get_state().x_position+dx,player_top,0,0));
        assert(missiles.update(0)==(dx>-8 && dx<24));
    }
    invincible=true;
}

static void controller_progression()
{
    for(int difficulty=0;difficulty<4;++difficulty) {
        rank=rank_t(difficulty);initialize_irand(600+difficulty);
        complete_controller<MimaPhase1>();complete_controller<KikuriPhase1>();
        complete_controller<YuugenMaganPhase1>();complete_controller<ElisPhase1>();
        complete_controller<SarielOpening>();
    }
    rank=RANK_NORMAL;start_new_game();
}

static void rejected_assets_release_ownership()
{
    const auto heap=test_heap_bytes,blocks=test_heap_count,objects=test_obj_count;
    MimaView view;
    test_heap_fail_after=0;assert(!view.begin());test_heap_fail_after=-1;
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
    const char *path="nitro:/mima_art.bin";
    std::ifstream input(path,std::ios::binary);
    std::vector<char> asset((std::istreambuf_iterator<char>(input)),{});input.close();assert(!asset.empty());
    auto write=[&](){std::ofstream output(path,std::ios::binary);output.write(asset.data(),asset.size());assert(output.good());};
    const char magic=asset[0];asset[0]='?';write();assert(!view.begin());
    asset[0]=magic;write();assert(view.begin());view.end();view.end();
    assert(test_heap_bytes==heap && test_heap_count==blocks && test_obj_count==objects);
}

int main()
{
    startup_filesystem_flow();
    startup_logo_flow();
    video_init();text_layer_init();subscreen_init();tiles_init();
    assert(player_render_init() && shots_render_init() && orb_render_init());
    assert(item_render_init() && boss_render_init() && upper_hud_init());
    initialize_irand(1234);rank=RANK_NORMAL;
    input_and_miss_flow();intro_continuity();sariel_hud_handoff();
    boss_scene_lifetimes();sariel_form_change_lifetimes();missile_behavior();controller_progression();rejected_assets_release_ownership();
    assert(test_vram.before==0xDEADBEEF && test_vram.after==0xDEADBEEF);
    assert(test_sub_vram.before==0xC0FFEE11 && test_sub_vram.after==0xC0FFEE11);
    std::puts("Game flow: input/serve/miss/extend, full boss controllers, all boss resource handoffs, rejected assets, kanji continuity and Sariel HUD-strip regressions passed");
}
